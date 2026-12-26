#include <windows.h>
#include <roapi.h>
#include <commctrl.h>
#include <shellapi.h>
#include <gdiplus.h>
#include <algorithm>
#include <cstdio>
#include <functional>
#include <cmath>
#include "devices.h"
#include "controls.h"
#include "appearance.h"
#include "traymenu.h"
#include "profile_editor.h"
#include "device_editor.h"

#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {
using std::wstring;
using std::to_wstring;
constexpr wchar_t title[] = L"ScreenShift";
constexpr wchar_t prefs[] = L"Software\\MonitorTVSwitcher\\MonitorTVSwitcher";
constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t runName[] = L"ScreenShift";
constexpr wchar_t windowTag[] = L"ScreenShift.Native.Main";
constexpr UINT trayEvent = WM_APP+1, reopen = WM_APP+2;
constexpr UINT poll = 1, deferred = 2;

wstring executable() {
    wchar_t file[32768]{};
    GetModuleFileNameW(nullptr,file,32768);
    return file;
}
wstring startupCommand() { return L"\"" + executable() + L"\" --startup"; }
wstring regString(PCWSTR key, PCWSTR value) {
    wchar_t text[2048]{};
    DWORD size = sizeof(text);
    if (RegGetValueW(HKEY_CURRENT_USER,key,value,RRF_RT_REG_SZ,nullptr,text,&size)) return {};
    return text;
}
bool writeString(PCWSTR key, PCWSTR value, const wstring &s) {
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,value,REG_SZ,s.c_str(),DWORD((s.size()+1)*sizeof(wchar_t))) == ERROR_SUCCESS;
}
bool automatic() { return _wcsicmp(regString(runKey,runName).c_str(),startupCommand().c_str())==0; }
bool option(PCWSTR name) {
    DWORD v = 1, bytes = sizeof(v);
    if (!RegGetValueW(HKEY_CURRENT_USER,prefs,name,RRF_RT_REG_DWORD,nullptr,&v,&bytes)) return v!=0;
    auto s = uppercase(regString(prefs,name));
    return s!=L"FALSE" && s!=L"0";
}
wstring mode(const Display &d) {
    auto s=to_wstring(d.width)+L" × "+to_wstring(d.height);
    if (d.hz>0) s+=L"   ·   "+to_wstring(std::lround(d.hz))+L" Hz";
    return s;
}
profiles::Mapping loadProfiles() {
    DWORD bytes=0;
    if (!RegGetValueW(HKEY_CURRENT_USER,prefs,profiles::Mapping::key,RRF_RT_REG_MULTI_SZ,nullptr,nullptr,&bytes))
        return profiles::Mapping::load(prefs);
    auto m=profiles::Mapping::load(prefs,L"profileDevices");
    m.move=option(L"moveWindows");
    m.follow=option(L"changeAudio");
    m.english=regString(prefs,L"language")==L"en";
    m.office.name=regString(prefs,L"officeName").substr(0,20);
    m.lounge.name=regString(prefs,L"loungeName").substr(0,20);
    return m;
}
POINT windowLocation(RECT work,LONG width,LONG height,bool corner,int dpi) {
    const auto gap=MulDiv(20,dpi,96);
    return {std::max(work.left,corner ? work.right-width-gap : work.left+(work.right-work.left-width)/2),
            std::max(work.top,corner ? work.bottom-height-gap : work.top+(work.bottom-work.top-height)/2)};
}
struct Panel {
    int base;
    Room room;
    Display data;
    bool available() const { return !data.path.empty() && !data.cloned; }
};
struct Window {
    Appearance theme, noticeTheme;
    HWND notice{};
    TrayMenu popup;
    bool editing=false;
    HWND h{};
    NOTIFYICONDATAW tray{sizeof(tray)};
    HICON smallIcon=nullptr;
    ~Window() { if (smallIcon) DestroyIcon(smallIcon); }
    UINT taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    bool hasTray=false, busy=false, test=false, trayTest=false;
    Panel office{ID_OFFICE,Room::Office,{}}, lounge{ID_LOUNGE,Room::Lounge,{}};
    profiles::Mapping devices=loadProfiles();
    wstring roomName(Room r) const {return devices.label(r);}
    wstring testedOutput;
    bool supportsSurround=false;
    std::vector<Output> choices;
    Output current;

    std::function<void()> pending;

    HWND item(int id) const { return GetDlgItem(h,id); }
    bool checked(int id) const { return IsDlgButtonChecked(h,id)==BST_CHECKED; }
    void check(int id,bool on) {
        if (checked(id)!=on) CheckDlgButton(h,id,on ? BST_CHECKED : BST_UNCHECKED);
    }
    void enable(int id,bool on) { if (bool(IsWindowEnabled(item(id)))!=on) EnableWindow(item(id),on); }
    void text(int id,const wstring &s) {
        wchar_t old[512]{};
        GetDlgItemTextW(h,id,old,512);
        if (s!=old) SetDlgItemTextW(h,id,s.c_str());
    }
    static INT_PTR CALLBACK noticeProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
        if (msg==WM_INITDIALOG) {
            SetWindowLongPtrW(dlg,DWLP_USER,lp);
            return FALSE;
        }
        auto self=reinterpret_cast<Window*>(GetWindowLongPtrW(dlg,DWLP_USER));
        if (!self) return FALSE;
        if (msg==WM_CTLCOLORDLG || msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORBTN)
            return self->noticeTheme.colors(msg,(HDC)wp,(HWND)lp);
        if (msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==ID_HIDE ||
            LOWORD(wp)==IDCANCEL || LOWORD(wp)==ID_MESSAGE))) {
            ShowWindow(dlg,SW_HIDE);
            return TRUE;
        }
        if (msg==WM_NCDESTROY) self->notice=nullptr;
        return FALSE;
    }
    void positionNotice() {
        RECT r{};
        GetWindowRect(h,&r);
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);
        const auto &work=mi.rcWork;
        // Move to the owner's display before measuring at the destination DPI.
        for (int i=0;i<2;++i) {
            RECT n{};
            GetWindowRect(notice,&n);
            const LONG height=n.bottom-n.top, gap=MulDiv(8,GetDpiForWindow(h),96);
            const LONG x=test ? r.left : std::clamp(r.left,work.left,std::max(work.left,work.right-(n.right-n.left)));
            LONG y=r.bottom+gap;
            if (y+height>work.bottom) y=std::max(work.top,r.top-gap-height);
            SetWindowPos(notice,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
        }
    }
    void status(const wstring &s) {
        if (s.empty() || !IsWindowVisible(h)) {
            if (notice) ShowWindow(notice,SW_HIDE);
            return;
        }
        if (!notice) {
            notice=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(ID_NOTICE),h,noticeProc,(LPARAM)this);
            if (!notice) return;
            noticeTheme.install(notice);
        }
        SetDlgItemTextW(notice,ID_MESSAGE,s.c_str());
        SetDlgItemTextW(notice,ID_HIDE,i18n::dismiss());
        positionNotice();
        ShowWindow(notice,SW_SHOWNOACTIVATE);
    }
    void installTray() {
        tray.hWnd=h; tray.uID=1; tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
        tray.uCallbackMessage=trayEvent;
        tray.hIcon=(HICON)SendMessageW(h,WM_GETICON,ICON_SMALL,0);
        wcscpy_s(tray.szTip,title);
        hasTray = Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
        if (!hasTray && !test) ShowWindow(h,SW_SHOW);
    }
    void alignSoundRow() const {
        // A combo's resource height includes the open list. Only resize
        // its closed selection field, accounting for the current DPI border.
        HWND combo=GetDlgItem(h,ID_AUDIO);
        RECT field{},button{};
        GetWindowRect(combo,&field);
        GetWindowRect(GetDlgItem(h,ID_STEREO),&button);
        const int delta=(button.bottom-button.top)-(field.bottom-field.top);
        const int currentHeight=int(SendMessageW(combo,CB_GETITEMHEIGHT,WPARAM(-1),0));
        if (delta && currentHeight!=CB_ERR && currentHeight+delta>0)
            SendMessageW(combo,CB_SETITEMHEIGHT,WPARAM(-1),currentHeight+delta);
    }
    void init() {
        SetWindowTextW(h,title);
        const auto instance=GetModuleHandleW(nullptr);
        auto icon = LoadIconW(instance,MAKEINTRESOURCEW(1));
        // Full-width, high-contrast monitor for the notification area.
        LoadIconMetric(instance,MAKEINTRESOURCEW(2),LIM_SMALL,&smallIcon);
        SendMessageW(h,WM_SETICON,ICON_SMALL,(LPARAM)(smallIcon ? smallIcon : icon));
        SendMessageW(h,WM_SETICON,ICON_BIG,(LPARAM)icon);

        mainLabels();
        theme.install(h);
        alignSoundRow();
        if (!test || trayTest) installTray();
        if (!test) SetPropW(h,windowTag,(HANDLE)1);
        refresh();
    }
    void render(Panel &p) {
        const auto &d=p.data;
        int b=p.base;
        const auto &profile=devices.forRoom(p.room);
        const bool online=!d.path.empty(), unassigned=!online && profile.monitor.id.empty();
        const auto label=roomName(p.room);
        const bool primary=p.available() && d.primary;
        Appearance::Card card{label,online ? profiles::displayName(d) : profile.monitor.name,
            online ? mode(d) : L"",unassigned ? i18n::assign() : !online ? i18n::disconnected() :
            d.cloned ? i18n::duplicate() : primary ? i18n::primary() : i18n::secondary(),primary,profile.tv,online ? d.vrr : -1};
        auto &old=theme.cards[b==ID_LOUNGE];
        if (old!=card) {
            const bool nameChanged=old.name!=card.name;
            const bool surfaceChanged=old.active!=card.active;
            old.sync=card.sync;
            const bool syncOnly=old==card;
            old=card;
            if (nameChanged) theme.positionPen(h,b);
            theme.updateCard(item(b+ID_SWITCH),syncOnly);
            if (surfaceChanged) {
                InvalidateRect(item(b+ID_RENAME),nullptr,FALSE);
                InvalidateRect(item(b+ID_HDR),nullptr,FALSE);
            }
        }
        text(b+ID_RENAME,wstring(i18n::rename())+L" · "+label);
        enable(b+ID_RENAME,!busy);
        const auto sync=card.sync<0 ? i18n::syncUnknown() : card.sync ? i18n::syncOn() : i18n::syncOff();
        text(b+ID_SWITCH,(unassigned ? wstring(i18n::assign()) : primary ? wstring(i18n::reapply()) :
            i18n::activate(label))+L" · "+label+L" · "+card.device+L" · "+card.mode+L" · "+card.role+L" · "+sync);
        enable(b+ID_SWITCH,(unassigned || p.available()) && !busy);
        text(b+ID_HDR,!d.hdrKnown ? L"Windows HDR" : d.restricted ? i18n::hdrLocked() :
                !d.supported ? i18n::hdrUnsupported() : d.enabled && !d.active ? i18n::hdrInactive() : L"Windows HDR");
        check(b+ID_HDR,d.enabled);
        enable(b+ID_HDR,p.available() && d.hdrKnown && d.supported && !d.restricted && !busy);
    }
    void refresh() {
        auto all=displays();
        for (Panel *p : {&office,&lounge}) {
            p->data=devices.resolve(p->room,all);
            render(*p);
        }
        auto combo=item(ID_AUDIO);
        if (!SendMessageW(combo,CB_GETDROPPEDSTATE,0,0)) {
            auto list=outputs();
            bool changed=!std::equal(list.begin(),list.end(),choices.begin(),choices.end(),
                [](auto &a,auto &b){return a.id==b.id && a.name==b.name;});
            if (changed) SendMessageW(combo,CB_RESETCONTENT,0,0);
            choices=std::move(list);
            current={};
            int selected=-1;
            for (size_t i=0;i<choices.size();i++) {
                auto &o=choices[i];
                if (changed) SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)o.name.c_str());
                if (o.current) { current=o; selected=int(i); }
            }
            if (SendMessageW(combo,CB_GETCURSEL,0,0)!=selected) SendMessageW(combo,CB_SETCURSEL,selected,0);
        }
        const int n=current.channels;
        check(ID_STEREO,n==2); check(ID_SURROUND,n==6);
        enable(ID_AUDIO,!busy && !choices.empty());
        enable(ID_STEREO,!busy && !current.id.empty() && n!=2);
        if (testedOutput!=current.id) {
            testedOutput=current.id;
            supportsSurround=!current.id.empty() && (n==6 || checkChannels(current.id,6).empty());
        }
        enable(ID_SURROUND,!busy && supportsSurround && n!=6);
        enable(ID_OPTIONS,!busy);
        enable(ID_GATHER,!busy);
    }
    void position() {
        RECT a{},r{};
        SystemParametersInfoW(SPI_GETWORKAREA,0,&a,0);
        // Crossing displays may change DPI and dialog dimensions.
        for (int i=0;i<2;++i) {
            GetWindowRect(h,&r);
            auto pt=windowLocation(a,r.right-r.left,r.bottom-r.top,devices.corner,GetDpiForWindow(h));
            SetWindowPos(h,nullptr,pt.x,pt.y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
    void present() {
        theme.apply(h,Appearance::preferred());
        refresh();
        if (IsIconic(h)) ShowWindow(h,SW_RESTORE);
        position();
        ShowWindow(h,SW_SHOW);
        SetForegroundWindow(h);
        if (!hasTray && !test) status(i18n::noTray());
    }
    void later(UINT delay,std::function<void()> fn) {
        pending=std::move(fn);
        if (!SetTimer(h,deferred,delay,nullptr)) {pending={}; finish(i18n::verificationFailed());}
    }
    void begin() {
        if (busy) return;
        busy=true;
        status(L"");
        // Preserve the user's just-selected HDR and audio values until readback.
        for (auto *p:{&office,&lounge})
            for (int part:{ID_SWITCH,ID_RENAME,ID_HDR}) enable(p->base+part,false);
        for (int id:{ID_GATHER,ID_OPTIONS,ID_AUDIO,ID_STEREO,ID_SURROUND}) enable(id,false);
    }
    void finish(const wstring &error={}) { busy=false; refresh(); status(error); }
    void changeOutput(wstring id,int channels,wstring warning={}) {
        begin();
        auto err=channels ? setChannels(id,channels) : setOutput(id);
        if (!err.empty()) {finish(warning+err);return;}
        later(900,[this,id,channels,warning] {
            refresh();
            bool ok=current.id==id && (!channels || current.channels==channels);
            finish(ok ? warning : warning+i18n::soundFailed());
        });
    }
    void waitAudio(Room room,wstring warning,int attempts) {
        for (auto &o:outputs()) {
            if (!devices.forRoom(room).sound.matches(o.id)) continue;
            if (o.current) finish(warning);
            else changeOutput(o.id,0,warning);
            return;
        }
        if (!attempts) {finish(warning+i18n::missingOutput());return;}
        later(500,[this,room,warning,attempts] {waitAudio(room,warning,attempts-1);});
    }
    void verifyRoom(Display target,int attempts,bool hdrRequested=false) {
        refresh();
        auto &d=target.room==Room::Office ? office.data : lounge.data;
        auto &profile=devices.forRoom(target.room);
        if (d.path!=target.path || !d.primary || d.cloned || !modeMatches(d,profile.mode)) {
            if (attempts) later(350,[this,target,attempts,hdrRequested] {verifyRoom(target,attempts-1,hdrRequested);});
            else finish(d.primary && !modeMatches(d,profile.mode) ? i18n::badMode() : i18n::displayFailed());
            return;
        }
        wstring warning;
        if (profile.hdr) {
            bool enabled=profile.hdr==2;
            if (!d.hdrKnown || !d.supported || d.restricted) warning=i18n::hdrUnconfirmed();
            else if (!hdrRequested && d.enabled!=enabled) {
                warning=setHdr(d,enabled);
                if (warning.empty()) {
                    later(1500,[this,target]{verifyRoom(target,5,true);});
                    return;
                }
            } else if (d.enabled!=enabled || d.active!=enabled) warning=i18n::hdrUnconfirmed();
        }
        present();
        if (devices.move) {
            auto error=gatherWindows(devices.remember && !target.primary ? target.path : L"");
            if (!error.empty()) warning+=L" "+error;
        }
        if (devices.center && !SetCursorPos(GetSystemMetrics(SM_CXSCREEN)/2,GetSystemMetrics(SM_CYSCREEN)/2))
            warning+=wstring(L" ")+i18n::mouseFailed();
        if (devices.follow && !profile.sound.id.empty()) {
            if (!warning.empty()) warning+=L" ";
            waitAudio(target.room,warning,20);
        } else finish(warning);
    }
    void switchRoom(Display d) {
        begin();
        // Resolve again after hotplug and before changing any mode.
        const auto screens=displays();
        auto live=devices.resolve(d.room,screens);
        if (live.path.empty() || live.cloned || d.path!=live.path) {finish(i18n::displayUnavailable());return;}
        const auto &profile=devices.forRoom(d.room);
        auto err=live.primary ? wstring{} : validatePrimary(live);
        if (!err.empty()) {finish(err);return;}
        if (devices.move && devices.remember && !live.primary)
            for (auto &s:screens) if (s.primary && !s.cloned) rememberWindows(s.path);
        err=configureMode(live,profile.mode,true);
        if (err.empty()) err=setPrimary(live);
        if (!err.empty()) {finish(err);return;}
        later(500,[this,live] {verifyRoom(live,10);});
    }
    void hdr(Display d,bool enabled) {
        begin();
        auto err=setHdr(d,enabled);
        if (!err.empty()) {finish(err);return;}
        later(1500,[this,d,enabled] {
            refresh();
            auto &check=d.room==Room::Office ? office.data : lounge.data;
            if (check.path!=d.path || !check.hdrKnown || check.enabled!=enabled || check.active!=enabled)
                finish(i18n::hdrUnconfirmed());
            else finish();
        });
    }
    HWND prepareMenu() {
        return popup.prepare(h,theme,roomName(Room::Office),roomName(Room::Lounge),
            office.available() && !busy,lounge.available() && !busy,!busy,
            office.data.primary ? ID_OFFICE+ID_SWITCH : lounge.data.primary ? ID_LOUNGE+ID_SWITCH : 0,
            devices.office.tv,devices.lounge.tv);
    }
    RECT trayAnchor() const {
        // Capture the click before querying devices or activating another window.
        POINT click{};
        const bool gotClick=GetCursorPos(&click)!=FALSE;
        NOTIFYICONIDENTIFIER id{sizeof(id)};
        id.hWnd=tray.hWnd;id.uID=tray.uID;
        RECT icon{};
        if (Shell_NotifyIconGetRect(&id,&icon)==S_OK && !IsRectEmpty(&icon) &&
            MonitorFromRect(&icon,MONITOR_DEFAULTTONULL)) return icon;
        // Explorer can lack a usable rectangle for an overflow icon.
        if (!gotClick) {
            const DWORD point=GetMessagePos();
            click={GET_X_LPARAM(point),GET_Y_LPARAM(point)};
        }
        return {click.x,click.y,click.x+1,click.y+1};
    }
    void menu() {
        const RECT anchor=trayAnchor();
        theme.apply(h,Appearance::preferred());
        refresh();
        if (prepareMenu()) popup.show(anchor);
    }
    void rename(Panel &p) {
        editing=true;
        ProfileEditor editor(roomName(p.room),devices.forRoom(p.room).tv);
        if (editor.open(h)) {
            auto changed=devices;
            auto &profile=changed.forRoom(p.room);
            if (editor.value!=roomName(p.room)) profile.name=editor.value;
            profile.tv=editor.tv;
            if (changed.save(prefs)) {
                devices=changed;
                render(p);
                status(L"");
            } else status(i18n::saveNameFailed());
        }
        editing=false;
    }
    void showOptions(Room page=Room::Other) {
        if (busy || editing) return;
        editing=true;
        const bool oldStartup=automatic();
        DeviceEditor editor(devices,oldStartup,page);
        bool save=editor.open(h);
        editing=false;
        if (!save) return;
        if (!editor.value.save(prefs)) {status(i18n::saveFailed());return;}
        if (!editor.value.remember || !editor.value.move) forgetWindows();
        devices=editor.value;
        i18n::english=devices.english;
        mainLabels();
        present();
        if (oldStartup!=editor.startup) {
            if (editor.startup) writeString(runKey,runName,startupCommand());
            else if (automatic()) RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,runName);
        }
        status(automatic()==editor.startup ? L"" : i18n::startupFailed());
    }
    void mainLabels() {
        text(ID_OPTIONS,i18n::options());
        text(ID_GATHER,i18n::gather());
        text(ID_MINIMIZE,i18n::minimize());
        text(ID_HIDE,i18n::close());
        text(ID_SOUND,i18n::windowsSound());
    }
    void command(int id,int event) {
        if (id==ID_MINIMIZE) {SendMessageW(h,WM_SYSCOMMAND,SC_MINIMIZE,0);return;}
        if (id==ID_HIDE) {SendMessageW(h,WM_CLOSE,0,0);return;}
        if (id==ID_QUIT) {DestroyWindow(h);return;}
        if (id==ID_OPEN) {present();return;}
        if (id==IDCANCEL) {SendMessageW(h,WM_CLOSE,0,0);return;}
        if (busy) return;
        for (auto *p:{&office,&lounge}) {
            if (id==p->base+ID_RENAME) {rename(*p);return;}
            if (id==p->base+ID_SWITCH) {
                if (p->available()) switchRoom(p->data);
                else if (devices.forRoom(p->room).monitor.id.empty()) showOptions(p->room);
                return;
            }
            if (id==p->base+ID_HDR && p->available()) hdr(p->data,checked(id));
        }
        switch (id) {
        case ID_GATHER: present(); status(gatherWindows()); break;
        case ID_OPTIONS: showOptions(); break;
        case ID_AUDIO:
            if (event==CBN_SELCHANGE) {
                size_t index=size_t(SendMessageW(item(ID_AUDIO),CB_GETCURSEL,0,0));
                if (index<choices.size()) changeOutput(choices[index].id,0);
            }
            break;
        case ID_STEREO: case ID_SURROUND: changeOutput(current.id,id==ID_STEREO ? 2 : 6); break;
        case ID_SOUND: {
            wchar_t folder[MAX_PATH]{};
            GetSystemDirectoryW(folder,MAX_PATH);
            ShellExecuteW(h,L"open",(wstring(folder)+L"\\control.exe").c_str(),L"mmsys.cpl",folder,SW_SHOW);
            break;
        }
        }
    }
    INT_PTR handle(UINT msg,WPARAM wp,LPARAM lp) {
        if (msg==taskbar && !test) {installTray();return TRUE;}
        switch(msg) {
        case WM_ERASEBKGND:
            theme.canvas(h,(HDC)wp);
            SetWindowLongPtrW(h,DWLP_MSGRESULT,TRUE);
            return TRUE;
        case WM_SETTINGCHANGE: case WM_THEMECHANGED: case WM_SYSCOLORCHANGE:
        case WM_DWMCOLORIZATIONCOLORCHANGED: case WM_DWMCOMPOSITIONCHANGED:
            if (msg==WM_SETTINGCHANGE && wp==SPI_SETWORKAREA && devices.corner && !test) PostMessageW(h,WM_APP+4,0,0);
            theme.apply(h,Appearance::preferred(),msg==WM_DWMCOMPOSITIONCHANGED);
            if (notice) noticeTheme.apply(notice,theme.dark,msg==WM_DWMCOMPOSITIONCHANGED);
            popup.updateTheme(theme,msg==WM_DWMCOMPOSITIONCHANGED);
            return FALSE;
        case WM_CTLCOLORDLG: case WM_CTLCOLORSTATIC: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN:
            return theme.colors(msg,(HDC)wp,(HWND)lp);
        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            ScreenToClient(h,&pt);
            RECT top{};
            GetWindowRect(item(ID_GATHER),&top);
            MapWindowPoints(nullptr,h,(POINT*)&top,2);
            if (!devices.corner && pt.y>=0 && pt.y<top.bottom && pt.x>=0 && pt.x<top.left) {
                SetWindowLongPtrW(h,DWLP_MSGRESULT,HTCAPTION);
                return TRUE;
            }
            return FALSE;
        }
        case WM_MOVE:
            if (notice && IsWindowVisible(notice)) positionNotice();
            return FALSE;
        case WM_SHOWWINDOW:
            if (!wp && notice) ShowWindow(notice,SW_HIDE);
            if (wp) SetTimer(h,poll,2000,nullptr); else KillTimer(h,poll);
            return FALSE;
        case WM_TIMER:
            if (wp==poll && !busy && !editing && IsWindowVisible(h)) refresh();
            if (wp==deferred) {
                KillTimer(h,deferred);
                auto fn=std::move(pending);
                pending={};
                if (fn) fn();
            }
            return TRUE;
        case WM_DPICHANGED: PostMessageW(h,WM_APP+3,0,0); return FALSE;
        case WM_APP+3:
            alignSoundRow();
            theme.positionPen(h,ID_OFFICE);theme.positionPen(h,ID_LOUNGE);
            return TRUE;
        case WM_DISPLAYCHANGE:
            if (!busy && !editing && !test && IsWindowVisible(h)) PostMessageW(h,WM_APP+4,0,0);
            return FALSE;
        case WM_APP+4:
            if (!busy && !editing && IsWindowVisible(h)) { refresh(); position(); }
            return TRUE;
        case WM_COMMAND: command(LOWORD(wp),HIWORD(wp)); return TRUE;
        case reopen:
            if (editing) SetForegroundWindow(GetLastActivePopup(h)); else present();
            return TRUE;
        case trayEvent:
            if (editing) {SetForegroundWindow(GetLastActivePopup(h));return TRUE;}
            if (lp==WM_LBUTTONUP) present();
            if (lp==WM_RBUTTONUP) menu();
            return TRUE;
        case WM_SYSCOMMAND:
            if ((wp&0xfff0)==SC_MINIMIZE && hasTray) {ShowWindow(h,SW_HIDE); return TRUE;}
            return FALSE;
        case WM_CLOSE:
            if (hasTray) ShowWindow(h,SW_HIDE); else DestroyWindow(h);
            return TRUE;
        case WM_DESTROY:
            if (hasTray) Shell_NotifyIconW(NIM_DELETE,&tray);
            RemovePropW(h,windowTag);
            PostQuitMessage(0);
            return TRUE;
        }
        return FALSE;
    }
    static INT_PTR CALLBACK procedure(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<Window *>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (msg==WM_INITDIALOG) {
            self=reinterpret_cast<Window *>(lp);
            self->h=dialog;
            SetWindowLongPtrW(dialog,DWLP_USER,lp);
            self->init();
            return TRUE;
        }
        return self ? self->handle(msg,wp,lp) : FALSE;
    }
    int check() {
        if (trayTest && !hasTray) return 7;
        if (!smallIcon || (trayTest && tray.hIcon!=smallIcon)) return 26;
        ICONINFO ii{};
        if (!GetIconInfo(smallIcon,&ii)) return 27;
        BITMAP bitmap{};
        GetObjectW(ii.hbmColor,sizeof(bitmap),&bitmap);
        DeleteObject(ii.hbmColor);
        DeleteObject(ii.hbmMask);
        if (bitmap.bmWidth!=GetSystemMetrics(SM_CXSMICON) || bitmap.bmHeight!=GetSystemMetrics(SM_CYSMICON)) return 28;
        if (GetWindowLongPtrW(h,GWL_STYLE)&(WS_CAPTION|WS_THICKFRAME|WS_MAXIMIZEBOX)) return 12;
        RECT row{};
        GetWindowRect(item(ID_STEREO),&row);
        for (int id:{ID_SOUND_LABEL,ID_AUDIO,ID_SURROUND,ID_SOUND}) {
            RECT control{};
            GetWindowRect(item(id),&control);
            if (abs(row.top-control.top)>1 || abs(row.bottom-control.bottom)>1) return 80;
        }
        RECT gear{},minimize{},closeButton{},surround{};
        GetWindowRect(item(ID_OPTIONS),&gear);
        GetWindowRect(item(ID_MINIMIZE),&minimize);
        GetWindowRect(item(ID_HIDE),&closeButton);
        GetWindowRect(item(ID_SURROUND),&surround);
        if (gear.top!=minimize.top || gear.bottom!=minimize.bottom || gear.right>minimize.left ||
            minimize.right>closeButton.left || gear.bottom>=row.top ||
            abs((minimize.left-gear.right)-(closeButton.left-minimize.right))>1) return 81;
        if (abs((row.right-row.left)-(surround.right-surround.left))>1) return 82;
        POINT header{26,25}; ClientToScreen(h,&header);
        if ((SendMessageW(h,WM_NCHITTEST,0,MAKELPARAM(header.x,header.y))==HTCAPTION)==devices.corner) return 13;
        if (!ProfileEditor(L"Büro").check(h)) return 14;
        if (!item(ID_OPTIONS) || item(ID_MOVE) || !DeviceEditor(devices,automatic()).check(h)) return 31;
        const auto initial=i18n::english;
        for (bool english:{!initial,initial}) {
            i18n::english=english;
            mainLabels();
            auto win=prepareMenu();
            wchar_t name[100]{};
            GetDlgItemTextW(win,ID_QUIT,name,100);
            if (!win || wcscmp(name,english ? L"Close" : L"Schließen")) return 45;
            Display d;d.width=3840;d.height=2160;d.hz=119.88;
            if (mode(d)!=L"3840 × 2160   ·   120 Hz" || !modeMatches(d,{3840,2160,120}) ||
                modeMatches(d,{0,0,60}) || !i18n::moveResult(0,0).empty()) return 47;
        }
        auto data=devices;
        data.office.monitor={L"sample1",L"Monitor"};
        data.lounge.monitor={L"sample2",L"TV"};
        data.office.mode={2560,1440,0};data.lounge.mode={3840,2160,120};
        data.office.tv=true;data.lounge.hdr=2;data.corner=true;
        data.lounge.name=L"Test";data.follow=false;
        if (profiles::Mapping::decode(data.encode()).encode()!=data.encode()) return 52;
        data.lounge.monitor=data.office.monitor;
        if (!data.duplicate() || !profiles::Mapping::decode(data.encode()).office.monitor.id.empty()) return 53;
        auto point=windowLocation({0,0,3840,2100},1200,600,true,144);
        if (point.x!=2610 || point.y!=1470) return 54;
        point=windowLocation({0,0,2560,1392},784,415,true,96);
        if (point.x!=1756 || point.y!=957) return 55;
        point=windowLocation({40,0,1920,1080},800,400,false,96);
        if (point.x!=580 || point.y!=340) return 56;
        HWND testMenu=prepareMenu();
        if (!testMenu || !GetDlgItem(testMenu,ID_GATHER)) return 15;
        if (bool(IsWindowEnabled(GetDlgItem(testMenu,ID_LOUNGE+ID_SWITCH)))!=lounge.available()) return 16;
        if (!(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_COMPOSITED) ||
            !(GetWindowLongPtrW(testMenu,GWL_EXSTYLE)&WS_EX_COMPOSITED)) return 58;
        const auto corner=TrayMenu::location({2470,1400,2494,1424},{0,0,2560,1392},386,325,96);
        if (corner.x!=2108 || corner.y!=1061) return 59;
        const auto tv=TrayMenu::location({-150,2100,-114,2136},{-3840,0,0,2088},579,488,144);
        if (tv.x!=-693 || tv.y!=1591) return 60;
        const auto top=TrayMenu::location({5,4,29,28},{0,40,1920,1080},386,325,96);
        if (top.x!=0 || top.y!=46) return 61;
        HIGHCONTRASTW hc{sizeof(hc),0,nullptr};
        if (SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && !(hc.dwFlags&HCF_HIGHCONTRASTON)) {
            const auto open=GetDlgItem(testMenu,ID_OPEN);
            for (int i=0;i<5;++i)
                if (prepareMenu()!=testMenu || GetDlgItem(testMenu,ID_OPEN)!=open) return 62;
        }
        wchar_t menuLabel[64]{};
        GetDlgItemTextW(testMenu,ID_LOUNGE+ID_SWITCH,menuLabel,64);
        if (roomName(Room::Lounge)!=menuLabel) return 17;
        GetDlgItemTextW(testMenu,ID_GATHER,menuLabel,64);
        wchar_t mainLabel[64]{};
        GetDlgItemTextW(h,ID_GATHER,mainLabel,64);
        if (!*mainLabel || wcscmp(mainLabel,menuLabel)) return 37;
        SendDlgItemMessageW(testMenu,ID_OPEN,BM_CLICK,0,0);
        MSG received{};
        if (!PeekMessageW(&received,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) || received.wParam!=ID_OPEN) return 18;
        const bool original=theme.dark;
        theme.apply(h,!original);
        if (theme.dark==original) return 10;
        SendMessageW(h,WM_SETTINGCHANGE,0,0);
        if (theme.dark!=original) return 11;
        // Simulate a stale accent without changing the user's Windows settings.
        const SystemTheme actual=theme;
        theme.baseAccent^=0x00FFFFFF;
        theme.accent^=0x00FFFFFF;
        popup.updateTheme(theme);
        SendMessageW(h,WM_DWMCOLORIZATIONCOLORCHANGED,0,0);
        if (actual!=theme || actual!=popup.palette()) return 63;
        if (!current.id.empty()) {
            auto index=size_t(SendMessageW(item(ID_AUDIO),CB_GETCURSEL,0,0));
            if (index>=choices.size() || choices[index].id!=current.id) return 8;
            wchar_t name[512]{};
            GetDlgItemTextW(h,ID_AUDIO,name,512);
            if (name!=current.name) return 9;
        }
        Display testDisplay;
        testDisplay.path=L"test"; testDisplay.name=L"Test-AVR";
        testDisplay.primary=testDisplay.hdrKnown=testDisplay.supported=testDisplay.enabled=testDisplay.active=true;
        testDisplay.vrr=1;
        lounge.data=testDisplay; render(lounge);
        const auto &v=theme.cards[1];
        if (v.device!=testDisplay.name || !v.active || v.sync!=1 || !checked(ID_LOUNGE+ID_HDR)) return 2;
        if (v.role!=i18n::primary() || !IsWindowEnabled(item(ID_LOUNGE+ID_SWITCH))) return 23;
        lounge.data.primary=lounge.data.enabled=false;
        lounge.data.vrr=0; render(lounge);
        if (v.sync || v.active || v.role!=i18n::secondary() || checked(ID_LOUNGE+ID_HDR)) return 24;
        lounge.data={}; render(lounge);
        if (!v.mode.empty() || v.active || bool(IsWindowEnabled(item(ID_LOUNGE+ID_SWITCH)))!=devices.lounge.monitor.id.empty()) return 3;
        if (trayTest) {
            SetWindowPos(h,nullptr,-32000,-32000,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
            ShowWindow(h,SW_SHOWNOACTIVATE);
            // The pen and HDR switch must receive clicks above the full-card button.
            for (int base:{ID_OFFICE,ID_LOUNGE}) {
                for (int part:{ID_RENAME,ID_HDR,ID_SWITCH}) {
                    RECT box{};GetWindowRect(item(base+part),&box);
                    POINT pt{(box.left+box.right)/2,(box.top+box.bottom)/2};
                    ScreenToClient(h,&pt);
                    if (ChildWindowFromPointEx(h,pt,CWP_SKIPINVISIBLE)!=item(base+part)) return 57;
                }
            }
            auto anchor=trayAnchor();
            popup.position(anchor);
            RECT menuRect{};
            MONITORINFO area{sizeof(area)};
            if (!GetWindowRect(testMenu,&menuRect) ||
                !GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&area)) return 63;
            auto at=TrayMenu::location(anchor,area.rcWork,menuRect.right-menuRect.left,
                                       menuRect.bottom-menuRect.top,GetDpiForWindow(testMenu));
            if (menuRect.left!=at.x || menuRect.top!=at.y) return 64;
            // A stable HDR setting must not request a repaint, including offline panels.
            HWND hdrSwitch=item(ID_LOUNGE+ID_HDR);
            for (bool connected : {false,true}) {
                lounge.data=connected ? testDisplay : Display{};
                render(lounge);
                ValidateRect(hdrSwitch,nullptr);
                render(lounge);
                if (GetUpdateRect(hdrSwitch,nullptr,FALSE)) return 29;
            }
            auto pen=item(ID_LOUNGE+ID_RENAME);
            ValidateRect(pen,nullptr);
            lounge.data.vrr=0;
            render(lounge);
            if (GetUpdateRect(hdrSwitch,nullptr,FALSE)) return 65;
            if (GetUpdateRect(pen,nullptr,FALSE)) return 66;
            lounge.data.enabled=lounge.data.active=false;
            render(lounge);
            if (!GetUpdateRect(hdrSwitch,nullptr,FALSE) || checked(ID_LOUNGE+ID_HDR)) return 30;
            UpdateWindow(hdrSwitch);
            RECT before{},after{};
            GetWindowRect(h,&before);
            begin();
            finish();
            if (notice || !i18n::moveResult(3,0).empty() || i18n::moveResult(0,1).empty()) return 38;
            status(L"Test");
            if (!notice || !IsWindowVisible(notice)) return 39;
            GetWindowRect(h,&after);
            if (!EqualRect(&before,&after)) return 40;
            status(L"");
            if (IsWindowVisible(notice)) return 41;
            status(L"Test");
            SendDlgItemMessageW(notice,ID_HIDE,BM_CLICK,0,0);
            if (IsWindowVisible(notice)) return 42;
            SendDlgItemMessageW(h,ID_MINIMIZE,BM_CLICK,0,0);
            if (IsWindowVisible(h)) return 4;
            ShowWindow(h,SW_SHOWNOACTIVATE);
            SendDlgItemMessageW(h,ID_HIDE,BM_CLICK,0,0);
            if (!IsWindow(h) || IsWindowVisible(h)) return 5;
        }
        return 0;
    }
    // WM_PRINT skips composition. Check actual on-screen colors against a
    // contrasting surface, without taking a screenshot or changing preferences.
    int checkColors() {
        HWND menuWindow=prepareMenu();
        if (!menuWindow) return 70;
        RECT rect{};
        GetWindowRect(h,&rect);
        HWND back=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",
            WS_POPUP|SS_NOTIFY|SS_WHITERECT,rect.left,rect.top,
            rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!back) return 71;
        auto show=[&](HWND window) {
            BOOL disable=TRUE;
            DwmSetWindowAttribute(window,DWMWA_TRANSITIONS_FORCEDISABLED,&disable,sizeof(disable));
            SetWindowPos(window,HWND_TOPMOST,rect.left,rect.top,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
            RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
            // Wait for the test window to reach the front before sampling.
            // A fixed two frames can be too early during the taskbar animation.
            if (window!=back) {
                POINT pt{rect.left+50,rect.top+50};
                for (int i=0;i<48;++i) {
                    DwmFlush();
                    if (GetAncestor(WindowFromPoint(pt),GA_ROOT)==window) break;
                }
            }
            DwmFlush();
        };
        FILE *log=nullptr;
        _wfopen_s(&log,L"color-test.txt",L"wt");
        auto matches=[&](const char *name,HWND window,int x,int y,COLORREF expected,int tolerance) {
            RECT r{};
            GetClientRect(window,&r);
            POINT pt{r.right*x/100,r.bottom*y/100};
            ClientToScreen(window,&pt);
            HWND hit=WindowFromPoint(pt);
            if (!hit || GetAncestor(hit,GA_ROOT)!=GetAncestor(window,GA_ROOT)) {
                if (log) fprintf(log,"%s occluded\n",name);
                return false;
            }
            HDC dc=GetDC(nullptr);
            auto value=GetPixel(dc,pt.x,pt.y);
            ReleaseDC(nullptr,dc);
            if (log) fprintf(log,"%s #%02X%02X%02X expected #%02X%02X%02X tolerance %d\n",name,
                GetRValue(value),GetGValue(value),GetBValue(value),
                GetRValue(expected),GetGValue(expected),GetBValue(expected),tolerance);
            return value!=CLR_INVALID && abs(GetRValue(value)-GetRValue(expected))<=tolerance &&
                abs(GetGValue(value)-GetGValue(expected))<=tolerance &&
                abs(GetBValue(value)-GetBValue(expected))<=tolerance;
        };
        auto split=[&](HWND window){
            RECT area{};
            GetClientRect(window,&area);
            HDC dc=GetDC(back);
            FillRect(dc,&area,(HBRUSH)GetStockObject(WHITE_BRUSH));
            area.left=area.right/2;
            FillRect(dc,&area,(HBRUSH)GetStockObject(BLACK_BRUSH));
            ReleaseDC(back,dc);
            DwmFlush();
        };
        show(back);
        split(h);
        show(h);
        int result=0;
        // The backdrop is system-composed. Check both ends of a split
        // black/white surface, allowing for the system's solid fallback.
        constexpr int maxShift=40;
        const int range=theme.hasMaterial() ? maxShift : 3;
        if (!matches("Header",h,35,8,theme.footer,3)) result=72;
        if (!matches("Main over white",h,25,17,theme.bg,range)) result=77;
        if (!matches("Main over black",h,75,17,theme.bg,range)) result=78;
        for (int i=0;i<2;++i) {
            const auto body=theme.cards[i].active && !theme.contrast ? theme.selected : theme.face;
            if (!matches(i ? "Right" : "Left",item((i ? ID_LOUNGE : ID_OFFICE)+ID_SWITCH),85,44,body,3)) result=73+i;
        }
        if (!matches("Footer",h,65,92,theme.footer,3)) result=75;
        ShowWindow(h,SW_HIDE);
        split(menuWindow);
        show(menuWindow);
        const auto menuBase=theme.contrast ? GetSysColor(COLOR_MENU) : theme.bg;
        if (!matches("Tray over white",menuWindow,25,20,menuBase,range)) result=76;
        if (!matches("Tray over black",menuWindow,75,20,menuBase,range)) result=79;
        ShowWindow(menuWindow,SW_HIDE);
        if (log) fclose(log);
        DestroyWindow(back);
        return result;
    }
    void report() {
        FILE *out=nullptr;
        if (_wfopen_s(&out,L"diagnose.txt",L"wt, ccs=UTF-8")!=0) return;
        fwprintf(out,L"Windows accent #%02X%02X%02X, controls #%02X%02X%02X, transparency %d, tint %d, backdrop %d, contrast %d\n",
            GetRValue(theme.baseAccent),GetGValue(theme.baseAccent),GetBValue(theme.baseAccent),
            GetRValue(theme.accent),GetGValue(theme.accent),GetBValue(theme.accent),
            theme.transparency,theme.tint,theme.hasMaterial(),theme.contrast);
        fwprintf(out,L"Dark mode %d\nStart with Windows %d\nOutput %ls\n",theme.dark,automatic(),current.name.c_str());
        for (auto &d:displays()) {
            auto result=validatePrimary(d);
            for (auto m:availableModes(d)) {
                if ((m.width==3840 && m.height==2160) || (m.width==d.width && m.height==d.height)) {
                    const auto valid=configureMode(d,m,false);
                    fwprintf(out,L"Mode %dx%d %d Hz %ls\n",m.width,m.height,m.hz,valid.empty() ? L"OK" : valid.c_str());
                }
            }
            fwprintf(out,L"%ls %ls primary %d HDR %d/%d %ls %d validation %ls\n",d.name.c_str(),
                mode(d).c_str(),d.primary,d.enabled,d.active,d.syncSource(),d.vrr,result.empty() ? L"OK" : result.c_str());
        }
        for (auto &o:choices) {
            fwprintf(out,L"%ls %dch current %d\n",o.name.c_str(),o.channels,o.current);
            if (devices.lounge.sound.matches(o.id) || devices.office.sound.matches(o.id))
                for (int n:{2,6}) fwprintf(out,L"PCM %dch supported %d\n",n,checkChannels(o.id,n).empty());
        }
        fclose(out);
        preview(h,theme.brush(),L"preview.png",&theme);
        ProfileEditor editor(roomName(Room::Office));
        if (auto dialog=editor.preview(h)) {
            preview(dialog,editor.appearance().brush(),L"rename.png",&editor.appearance());
            DestroyWindow(dialog);
        }
        for (Room page:{Room::Other,Room::Office,Room::Lounge}) {
            DeviceEditor editorPage(devices,automatic(),page);
            if (auto dialog=editorPage.preview(h)) {
                preview(dialog,editorPage.appearance().brush(),page==Room::Other ? L"options.png" :
                    page==Room::Office ? L"office.png" : L"living.png",&editorPage.appearance());
                DestroyWindow(dialog);
            }
        }
        if (auto menuWindow=prepareMenu()) preview(menuWindow,popup.brush(),L"menu.png");
    }
    // Render just the dialog and its own child controls, without a desktop capture.
    static void preview(HWND h,HBRUSH brush,PCWSTR filename,const Appearance *appearance=nullptr) {
        SetWindowPos(h,nullptr,-32000,-32000,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
        ShowWindow(h,SW_SHOWNOACTIVATE);
        UpdateWindow(h);
        RECT rect{};
        GetClientRect(h,&rect);
        HDC screen=GetDC(h), mem=CreateCompatibleDC(screen);
        HBITMAP image=CreateCompatibleBitmap(screen,rect.right,rect.bottom);
        auto old=SelectObject(mem,image);
        if (appearance) appearance->canvas(h,mem,true);
        else FillRect(mem,&rect,brush);
        for (auto child=GetWindow(GetWindow(h,GW_CHILD),GW_HWNDLAST);child;child=GetWindow(child,GW_HWNDPREV)) {
            if (!(GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE)) continue;
            RECT r{};
            GetWindowRect(child,&r);
            MapWindowPoints(nullptr,h,reinterpret_cast<POINT *>(&r),2);
            int dc=SaveDC(mem);
            SetViewportOrgEx(mem,r.left,r.top,nullptr);
            IntersectClipRect(mem,0,0,r.right-r.left,r.bottom-r.top);
            SendMessageW(child,WM_PRINT,(WPARAM)mem,PRF_CLIENT|PRF_NONCLIENT|PRF_ERASEBKGND|PRF_CHILDREN);
            RestoreDC(mem,dc);
        }
        ShowWindow(h,SW_HIDE);
        SelectObject(mem,old);
        DeleteDC(mem); ReleaseDC(h,screen);
        {
            CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
            Gdiplus::Bitmap bitmap(image,nullptr);
            bitmap.Save(filename,&png);
        }
        DeleteObject(image);
    }
};

BOOL CALLBACK findRunning(HWND h,LPARAM result) {
    if (!GetPropW(h,windowTag)) return TRUE;
    *reinterpret_cast<HWND *>(result)=h;
    return FALSE;
}
int run(HINSTANCE instance, const wstring &arg) {
    const bool diagnose=arg==L"--diagnose" || arg==L"--diagnose-en" || arg==L"--diagnose-de";
    Window app;
    const bool hidden=arg==L"--tray" || ((arg.empty() || arg==L"--startup") && app.devices.trayStart);
    i18n::english=arg==L"--diagnose-en" || (arg!=L"--diagnose-de" && app.devices.english);
    if (diagnose) app.devices.english=i18n::english;
    app.trayTest=arg==L"--test-tray";
    const bool colors=arg==L"--test-colors";
    app.test=colors || diagnose || app.trayTest || arg==L"--test";
    HANDLE single=nullptr;
    if (!app.test) {
        single=CreateMutexW(nullptr,FALSE,L"Local\\ScreenShift.Native.Instance");
        if (single && GetLastError()==ERROR_ALREADY_EXISTS) {
            HWND other=nullptr;
            for (int i=0;i<40 && !other;i++) {
                EnumWindows(findRunning,(LPARAM)&other);
                if (!other) Sleep(50);
            }
            if (other && arg!=L"--tray" && arg!=L"--startup") {
                DWORD pid=0; GetWindowThreadProcessId(other,&pid);
                AllowSetForegroundWindow(pid);
                PostMessageW(other,reopen,0,0);
            }
            CloseHandle(single);
            return other ? 0 : 1;
        }
    }
    if (!CreateDialogParamW(instance,MAKEINTRESOURCEW(ID_MAIN),nullptr,Window::procedure,(LPARAM)&app)) return 10;
    if (app.test) {
        int result=0;
        if (diagnose) app.report(); else result=colors ? app.checkColors() : app.check();
        DestroyWindow(app.h);
        return result;
    }
    if (!hidden || !app.hasTray) app.present();
    else ShowWindow(app.h,SW_HIDE);
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (!app.popup.route(msg) && !IsDialogMessageW(app.h,&msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    if (single) CloseHandle(single);
    return 0;
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&init);
    auto hr=RoInitialize(RO_INIT_SINGLETHREADED);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    Gdiplus::GdiplusStartup(&token,&input,nullptr);
    int rc=run(instance,args);
    if (token) Gdiplus::GdiplusShutdown(token);
    if (SUCCEEDED(hr)) RoUninitialize();
    return rc;
}
