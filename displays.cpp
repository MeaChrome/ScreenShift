#include "devices.h"
#include "language.h"
#include <windows.h>
#include "amd.h"
#include <optional>
#include <cmath>
#include <map>
#include <tuple>
#include <dwmapi.h>
#include <algorithm>
#include <vector>

namespace {
// NV_GET_VRR_INFO_V1::bIsDisplayInVRRMode is bit 4. The other flags
// (including bIsVRREnabled at bit 0) do not determine the displayed mode.
constexpr int displayInVrrMode(unsigned flags) {
    return (flags & (1u << 4)) != 0;
}
static_assert(displayInVrrMode(0x12) == 1 && displayInVrrMode(0x10) == 1);
static_assert(displayInVrrMode(0x0f) == 0 && displayInVrrMode(0x01) == 0);
struct NvApi {
    // Public NVAPI interface IDs and NV_GET_VRR_INFO_V1 (NVIDIA nvapi_interface.h / nvapi.h).
    struct Info { unsigned version, flags, reserved[4]; };
    using Query = void *(__cdecl *)(unsigned);
    using Init = int (__cdecl *)();
    using ByName = int (__cdecl *)(const char *, unsigned *);
    using Vrr = int (__cdecl *)(unsigned, Info *);
    HMODULE lib = LoadLibraryExW(L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    ByName byName = nullptr;
    Vrr vrr = nullptr;
    Init unload = nullptr;
    NvApi() {
        if (!lib) return;
        auto get = reinterpret_cast<Query>(GetProcAddress(lib, "nvapi_QueryInterface"));
        if (!get) return;
        auto init = reinterpret_cast<Init>(get(0x0150e828));
        if (!init || init()) return;
        unload = reinterpret_cast<Init>(get(0xd22bdd7e));
        byName = reinterpret_cast<ByName>(get(0xae457190));
        vrr = reinterpret_cast<Vrr>(get(0xdf8fda57));
    }
    int read(const std::wstring &gdi) const {
        Info info{};
        info.version = sizeof(info) | (1u << 16);
        unsigned id = 0;
        char device[64]{};
        if (!vrr || !byName || !WideCharToMultiByte(CP_ACP,0,gdi.c_str(),-1,device,sizeof(device),nullptr,nullptr)
            || byName(device,&id) || vrr(id,&info)) return -1;
        return displayInVrrMode(info.flags);
    }
    ~NvApi() {
        if (unload) unload();
        if (lib) FreeLibrary(lib);
    }
};

struct Config {
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    Config() {
        constexpr UINT32 flags = QDC_ONLY_ACTIVE_PATHS | QDC_VIRTUAL_MODE_AWARE | QDC_VIRTUAL_REFRESH_RATE_AWARE;
        for (int i = 0; i < 4; ++i) {
            UINT32 np = 0, nm = 0;
            if (GetDisplayConfigBufferSizes(flags, &np, &nm)) break;
            paths.resize(np);
            modes.resize(nm);
            LONG result = QueryDisplayConfig(flags, &np, paths.data(), &nm, modes.data(), nullptr);
            if (result == ERROR_INSUFFICIENT_BUFFER) continue;
            if (result) break;
            paths.resize(np);
            modes.resize(nm);
            return;
        }
        paths.clear();
        modes.clear();
    }
    DISPLAYCONFIG_SOURCE_MODE *source(const DISPLAYCONFIG_PATH_INFO &p) {
        // QDC_VIRTUAL_MODE_AWARE also returns a split index for ordinary paths
        // on this driver (e.g. 0x0001ffff with PATH_ACTIVE only).
        UINT32 i = p.sourceInfo.sourceModeInfoIdx;
        if (p.sourceInfo.modeInfoIdx < modes.size()) i = p.sourceInfo.modeInfoIdx;
        if (i >= modes.size() || modes[i].infoType != DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) return nullptr;
        return &modes[i].sourceMode;
    }
};
DISPLAYCONFIG_TARGET_DEVICE_NAME targetName(const DISPLAYCONFIG_PATH_INFO &p) {
    DISPLAYCONFIG_TARGET_DEVICE_NAME n{};
    n.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(n), p.targetInfo.adapterId, p.targetInfo.id};
    DisplayConfigGetDeviceInfo(&n.header);
    return n;
}
std::wstring errorText(LONG code) {
    return i18n::displayError() + std::to_wstring(code) + i18n::checkSettings();
}
}

std::vector<Display> displays() {
    Config cfg;
    std::vector<Display> result;
    std::optional<amd::Snapshot> radeon;
    for (auto &p : cfg.paths) {
        auto src = cfg.source(p);
        if (!src) continue;
        auto n = targetName(p);
        DISPLAYCONFIG_SOURCE_DEVICE_NAME sn{};
        sn.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(sn), p.sourceInfo.adapterId, p.sourceInfo.id};
        DisplayConfigGetDeviceInfo(&sn.header);
        Display d;
        d.name = std::wstring(n.monitorFriendlyDeviceName);
        d.path = std::wstring(n.monitorDevicePath);
        d.gdi = std::wstring(sn.viewGdiDeviceName);
        d.primary = src->position.x == 0 && src->position.y == 0;
        d.width = int(src->width);
        d.height = int(src->height);
        auto hz = p.targetInfo.refreshRate;
        if (hz.Denominator) d.hz = double(hz.Numerator) / hz.Denominator;
        DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 info{};
        info.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2, sizeof(info), p.targetInfo.adapterId, p.targetInfo.id};
        if (!DisplayConfigGetDeviceInfo(&info.header)) {
            d.hdrKnown = true;
            d.supported = info.highDynamicRangeSupported;
            d.restricted = info.advancedColorLimitedByPolicy;
            d.enabled = info.highDynamicRangeUserEnabled;
            d.active = info.activeColorMode == DISPLAYCONFIG_ADVANCED_COLOR_MODE_HDR;
        }
        DISPLAYCONFIG_ADAPTER_NAME adapter{};
        adapter.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADAPTER_NAME, sizeof(adapter), p.targetInfo.adapterId, 0};
        d.amd = !DisplayConfigGetDeviceInfo(&adapter.header) &&
            uppercase(adapter.adapterDevicePath).find(L"PCI#VEN_1002&") != std::wstring::npos;
        if (d.amd) {
            if (!radeon) radeon.emplace(amd::driver());
            d.vrr = radeon->read(d.gdi);
        } else {
            static NvApi nv;
            d.vrr = nv.read(d.gdi);
        }
        for (auto &other : result) {
            if (other.gdi == d.gdi) {
                other.cloned = d.cloned = true;
                other.vrr = d.vrr = -1;
            }
        }
        result.push_back(d);
    }
    return result;
}

static std::wstring primaryLayout(const Display &target, bool apply) {
    Config cfg;
    if (target.path.empty()) return i18n::displayUnavailable();
    for (auto &p : cfg.paths) {
        if (std::wstring(targetName(p).monitorDevicePath) != target.path) continue;
        auto *src = cfg.source(p);
        if (!src) break;
        auto offset = src->position;
        if (apply && !offset.x && !offset.y) return {};
        // Move the entire desktop so the selected source starts at (0,0).
        for (auto &mode : cfg.modes) {
            if (mode.infoType != DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) continue;
            mode.sourceMode.position.x -= offset.x;
            mode.sourceMode.position.y -= offset.y;
        }
        auto submit = [&](UINT32 op) {
            return SetDisplayConfig(UINT32(cfg.paths.size()), cfg.paths.data(), UINT32(cfg.modes.size()),
              cfg.modes.data(), SDC_USE_SUPPLIED_DISPLAY_CONFIG | SDC_VIRTUAL_MODE_AWARE |
              SDC_VIRTUAL_REFRESH_RATE_AWARE | op);
        };
        LONG rc = submit(SDC_VALIDATE);
        if (!rc && apply) rc = submit(SDC_APPLY | SDC_SAVE_TO_DATABASE);
        return rc ? errorText(rc) : std::wstring();
    }
    return i18n::displayGone();
}

std::wstring validatePrimary(const Display &target) { return primaryLayout(target,false); }
std::wstring setPrimary(const Display &target) { return primaryLayout(target,true); }

std::wstring setHdr(const Display &target, bool enabled) {
    Config cfg;
    for (auto &p : cfg.paths) {
        if (target.path.empty() || std::wstring(targetName(p).monitorDevicePath) != target.path) continue;
        DISPLAYCONFIG_SET_HDR_STATE state{};
        state.header = {DISPLAYCONFIG_DEVICE_INFO_SET_HDR_STATE, sizeof(state), p.targetInfo.adapterId, p.targetInfo.id};
        state.enableHdr = enabled;
        LONG rc = DisplayConfigSetDeviceInfo(&state.header);
        return rc ? errorText(rc) : std::wstring();
    }
    return i18n::displayGone();
}

bool modeMatches(const Display &d,VideoMode m) {
    if (m.width && (m.width!=d.width || m.height!=d.height)) return false;
    if (!m.hz || std::lround(d.hz)==m.hz) return true;
    // Some drivers expose the fractional 119.88 Hz timing as 119 in DEVMODE.
    // Accept that exact driver selection as well as the rounded label.
    DEVMODEW current{};
    current.dmSize=sizeof(current);
    return !d.gdi.empty() && EnumDisplaySettingsExW(d.gdi.c_str(),ENUM_CURRENT_SETTINGS,&current,0) &&
           int(current.dmDisplayFrequency)==m.hz && std::abs(d.hz-m.hz)<1;
}
std::vector<VideoMode> availableModes(const Display &d) {
    std::vector<VideoMode> result;
    if (d.gdi.empty() || d.cloned) return result;
    DEVMODEW mode{};
    mode.dmSize=sizeof(mode);
    for (DWORD i=0;EnumDisplaySettingsExW(d.gdi.c_str(),i,&mode,0);++i) {
        if (mode.dmBitsPerPel!=32 || mode.dmDisplayFrequency<=1 || (mode.dmDisplayFlags&DM_INTERLACED)) continue;
        result.push_back({int(mode.dmPelsWidth),int(mode.dmPelsHeight),int(mode.dmDisplayFrequency)});
    }
    std::sort(result.begin(),result.end(),[](auto a,auto b){
        return std::tie(a.width,a.height,a.hz)>std::tie(b.width,b.height,b.hz);
    });
    result.erase(std::unique(result.begin(),result.end()),result.end());
    return result;
}
std::wstring configureMode(const Display &d,VideoMode m,bool apply) {
    if (d.gdi.empty() || d.cloned) return i18n::displayUnavailable();
    if (apply && modeMatches(d,m)) return {};
    DEVMODEW dev{};
    dev.dmSize=sizeof(dev);
    if (!EnumDisplaySettingsExW(d.gdi.c_str(),ENUM_CURRENT_SETTINGS,&dev,0)) return i18n::displayGone();
    if (!m.width) { m.width=d.width; m.height=d.height; }
    if (!m.hz) m.hz=int(dev.dmDisplayFrequency);
    auto modes=availableModes(d);
    if (std::find(modes.begin(),modes.end(),m)==modes.end()) return i18n::badMode();
    dev.dmFields=DM_PELSWIDTH|DM_PELSHEIGHT|DM_DISPLAYFREQUENCY|DM_BITSPERPEL|DM_DISPLAYFLAGS;
    dev.dmPelsWidth=m.width;
    dev.dmPelsHeight=m.height;
    dev.dmDisplayFrequency=m.hz;
    dev.dmDisplayFlags=0;
    auto change=[&](DWORD flags){return ChangeDisplaySettingsExW(d.gdi.c_str(),&dev,nullptr,flags,nullptr);};
    if (change(CDS_TEST)!=DISP_CHANGE_SUCCESSFUL || (apply && change(0)!=DISP_CHANGE_SUCCESSFUL))
        return i18n::badMode();
    return {};
}

namespace {
struct Placement {
    DWORD pid,thread;
    std::wstring cls;
    RECT rect;
    bool maximized;
};
using Layout=std::map<HWND,Placement>;
std::map<std::wstring,Layout> layouts;
struct MoveContext {
    HMONITOR primary;
    RECT work;
    Layout *capture=nullptr, *restore=nullptr;
    int moved = 0, failed = 0;
};
BOOL CALLBACK moveOne(HWND hwnd, LPARAM data) {
    auto &ctx = *reinterpret_cast<MoveContext *>(data);
    DWORD pid = 0, cloaked = 0;
    DWORD thread=GetWindowThreadProcessId(hwnd, &pid);
    if (pid == GetCurrentProcessId() || !IsWindowVisible(hwnd) || hwnd == GetShellWindow() ||
        GetWindow(hwnd, GW_OWNER) || (GetWindowLongPtr(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)) return TRUE;
    wchar_t cls[128]{};
    GetClassNameW(hwnd, cls, 128);
    if (!wcscmp(cls,L"Shell_TrayWnd") || !wcscmp(cls,L"Shell_SecondaryTrayWnd") ||
        !wcscmp(cls,L"WorkerW") || !wcscmp(cls,L"Progman")) return TRUE;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked) return TRUE;
    auto old = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (ctx.capture) {
        if (old!=ctx.primary) return TRUE;
        WINDOWPLACEMENT wp{sizeof(wp)};
        if (GetWindowPlacement(hwnd,&wp)) {
            (*ctx.capture)[hwnd]={pid,thread,cls,wp.rcNormalPosition,
                IsZoomed(hwnd)!=0 || (IsIconic(hwnd) && (wp.flags&WPF_RESTORETOMAXIMIZED)!=0)};
        }
        return TRUE;
    }
    if (ctx.restore) {
        auto it=ctx.restore->find(hwnd);
        if (it!=ctx.restore->end() && it->second.pid==pid && it->second.thread==thread && it->second.cls==cls) {
            WINDOWPLACEMENT wp{sizeof(wp)};
            if (!GetWindowPlacement(hwnd,&wp)) {++ctx.failed;return TRUE;}
            const auto &v=it->second;
            auto &a=ctx.work;
            // Windows stores rcNormalPosition relative to the primary workspace.
            const LONG width=a.right-a.left,height=a.bottom-a.top;
            LONG w=std::clamp(v.rect.right-v.rect.left,1L,width);
            LONG h=std::clamp(v.rect.bottom-v.rect.top,1L,height);
            LONG x=std::clamp(v.rect.left,0L,width-w), y=std::clamp(v.rect.top,0L,height-h);
            wp.rcNormalPosition={x,y,x+w,y+h};
            wp.flags=WPF_ASYNCWINDOWPLACEMENT;
            if (IsIconic(hwnd)) {
                wp.showCmd=SW_SHOWMINNOACTIVE;
                if (v.maximized) wp.flags|=WPF_RESTORETOMAXIMIZED;
            } else wp.showCmd=v.maximized ? SW_SHOWMAXIMIZED : SW_SHOWNOACTIVATE;
            if (SetWindowPlacement(hwnd,&wp)) ++ctx.moved; else ++ctx.failed;
            return TRUE;
        }
    }
    if (old == ctx.primary) return TRUE;
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT r{};
    if (!GetMonitorInfoW(old, &mi) || !GetWindowRect(hwnd, &r) || r.right <= r.left || r.bottom <= r.top) return TRUE;
    auto &a = ctx.work;
    bool ok = false;
    if (IsIconic(hwnd) || IsZoomed(hwnd)) {
        WINDOWPLACEMENT wp{};
        wp.length = sizeof(wp);
        if (GetWindowPlacement(hwnd, &wp)) {
            // WINDOWPLACEMENT uses workspace coordinates for normal top-level windows.
            auto &b = wp.rcNormalPosition;
            LONG w = std::min(b.right - b.left, a.right - a.left);
            LONG h = std::min(b.bottom - b.top, a.bottom - a.top);
            MONITORINFO pi{};
            pi.cbSize = sizeof(pi);
            GetMonitorInfoW(ctx.primary, &pi);
            LONG x = pi.rcMonitor.left + (a.right-a.left-w)/2;
            LONG y = pi.rcMonitor.top + (a.bottom-a.top-h)/2;
            b = {x,y,x+w,y+h};
            wp.flags |= WPF_ASYNCWINDOWPLACEMENT;
            if (IsIconic(hwnd)) wp.showCmd = SW_SHOWMINNOACTIVE;
            ok = SetWindowPlacement(hwnd, &wp);
        }
    } else {
        LONG w = std::min(r.right-r.left, a.right-a.left);
        LONG h = std::min(r.bottom-r.top, a.bottom-a.top);
        LONG x = std::clamp(a.left+r.left-mi.rcWork.left, a.left, a.right-w);
        LONG y = std::clamp(a.top+r.top-mi.rcWork.top, a.top, a.bottom-h);
        ok = SetWindowPos(hwnd, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
    }
    if (ok) ctx.moved++; else ctx.failed++;
    return TRUE;
}
}

void forgetWindows() { layouts.clear(); }
void rememberWindows(const std::wstring &display) {
    if (display.empty()) return;
    auto &layout=layouts[display];
    layout.clear();
    MoveContext ctx{MonitorFromPoint({0,0}, MONITOR_DEFAULTTOPRIMARY),{},&layout};
    EnumWindows(moveOne,reinterpret_cast<LPARAM>(&ctx));
}
std::wstring gatherWindows(const std::wstring &restore) {
    auto primary = MonitorFromPoint({0,0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(primary, &mi)) return i18n::noPrimary();
    MoveContext ctx{primary, mi.rcWork};
    if (auto it=layouts.find(restore); it!=layouts.end()) ctx.restore=&it->second;
    EnumWindows(moveOne, reinterpret_cast<LPARAM>(&ctx));
    return i18n::moveResult(ctx.moved,ctx.failed);
}
