#include "system_theme.h"
#include <roapi.h>
#include <windows.ui.viewmanagement.h>
#include <wrl/client.h>
#include <wrl/wrappers/corewrappers.h>
#include <cmath>

namespace {
bool personal(PCWSTR name,bool fallback) {
    constexpr auto path=L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    DWORD v=0,size=sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER,path,name,RRF_RT_REG_DWORD,nullptr,&v,&size)) return fallback;
    return v!=0;
}
double luminance(COLORREF c) {
    auto linear=[](int value) {
        const double x=value/255.;
        return x<=0.04045 ? x/12.92 : std::pow((x+.055)/1.055,2.4);
    };
    return .2126*linear(GetRValue(c))+.7152*linear(GetGValue(c))+.0722*linear(GetBValue(c));
}
}
bool SystemTheme::preferred() {
    // Match the system shell when the app and taskbar preferences differ.
    return !personal(L"SystemUsesLightTheme",personal(L"AppsUseLightTheme",true));
}
SystemTheme SystemTheme::read(bool night) {
    SystemTheme t;
    t.dark=night;
    HIGHCONTRASTW hc{sizeof(hc)};
    t.contrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && (hc.dwFlags&HCF_HIGHCONTRASTON);
    if (t.contrast) {
        t.bg=t.footer=t.panel=GetSysColor(COLOR_BTNFACE);
        t.ink=t.subtle=t.border=t.success=t.danger=GetSysColor(COLOR_BTNTEXT);
        t.face=t.hoverFill=t.panel;
        t.baseAccent=t.accent=t.selected=GetSysColor(COLOR_HIGHLIGHT);
        t.onAccent=GetSysColor(COLOR_HIGHLIGHTTEXT);
        t.disabled=GetSysColor(COLOR_GRAYTEXT);
        return t;
    }
    t.transparency=personal(L"EnableTransparency",true) && !GetSystemMetrics(SM_REMOTESESSION);
    t.tint=personal(L"ColorPrevalence",false);
    t.baseAccent=GetSysColor(COLOR_HIGHLIGHT);
    DWORD argb=0;
    BOOL opaque=FALSE;
    if (SUCCEEDED(DwmGetColorizationColor(&argb,&opaque)))
        t.baseAccent=RGB((argb>>16)&255,(argb>>8)&255,argb&255);
    using namespace ABI::Windows::UI::ViewManagement;
    using Microsoft::WRL::ComPtr;
    using Microsoft::WRL::Wrappers::HStringReference;
    ComPtr<IInspectable> object;
    ComPtr<IUISettings3> colors;
    ComPtr<IUISettings4> effects;
    if (SUCCEEDED(RoActivateInstance(HStringReference(RuntimeClass_Windows_UI_ViewManagement_UISettings).Get(),&object))) {
        object.As(&colors);
        boolean enabled=true;
        if (SUCCEEDED(object.As(&effects)) && SUCCEEDED(effects->get_AdvancedEffectsEnabled(&enabled)))
            t.transparency=t.transparency && enabled;
    }
    auto color=[&](UIColorType type,COLORREF fallback) {
        ABI::Windows::UI::Color c{};
        if (colors && SUCCEEDED(colors->GetColorValue(type,&c))) return COLORREF(RGB(c.R,c.G,c.B));
        return fallback;
    };
    t.baseAccent=color(UIColorType_Accent,t.baseAccent);
    auto fg=color(UIColorType_Foreground,night ? RGB(255,255,255) : RGB(0,0,0));
    // UISettings.Foreground can describe a light application in a dark shell.
    if ((luminance(fg)>.5)!=night) fg=night ? RGB(255,255,255) : RGB(0,0,0);
    t.accent=color(night ? UIColorType_AccentLight2 : UIColorType_AccentDark1,t.baseAccent);
    t.bg=night ? RGB(50,50,50) : RGB(245,245,245);
    if (t.tint) t.bg=mix(t.bg,t.baseAccent,night ? 12 : 5);
    t.ink=night ? fg : mix(fg,t.bg,10);
    t.panel=mix(t.bg,fg,night ? 5 : 3);
    t.face=night ? mix(t.bg,fg,7) : RGB(253,253,253);
    t.footer=mix(t.bg,fg,night ? 0 : 4);
    if (night) t.footer=mix(t.bg,RGB(0,0,0),17);
    t.border=mix(t.bg,fg,night ? 15 : 14);
    t.subtle=mix(t.bg,fg,night ? 78 : 71);
    t.disabled=mix(t.bg,fg,night ? 52 : 50);
    t.hoverFill=mix(t.face,fg,night ? 6 : 5);
    t.selected=mix(t.face,t.accent,13);
    t.success=night ? RGB(108,223,160) : RGB(15,125,65);
    t.danger=night ? RGB(255,144,148) : RGB(181,33,45);
    // Keep an extremely light/dark custom accent distinguishable from the tile.
    for (int n=0;n<10;++n) {
        const double a=luminance(t.accent),b=luminance(t.face);
        if ((night ? (a+.05)/(b+.05) : (b+.05)/(a+.05))>=3.) break;
        t.accent=mix(t.accent,fg,12);
    }
    t.onAccent=luminance(t.accent)>.179 ? RGB(0,0,0) : RGB(255,255,255);
    return t;
}

bool SystemTheme::applyFrame(HWND window,bool flyout) const {
    BOOL useDark=contrast ? luminance(bg)<.5 : dark;
    DwmSetWindowAttribute(window,DWMWA_USE_IMMERSIVE_DARK_MODE,&useDark,sizeof(useDark));
    DWM_WINDOW_CORNER_PREFERENCE corner=DWMWCP_ROUND;
    DwmSetWindowAttribute(window,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
    COLORREF frame=contrast ? DWMWA_COLOR_DEFAULT : border;
    DwmSetWindowAttribute(window,DWMWA_BORDER_COLOR,&frame,sizeof(frame));
    // Only the two flyouts own every pixel. Standard edit and static controls
    // in the settings, rename and notice dialogs cannot guarantee GDI alpha.
    auto kind=flyout && transparency && !contrast ? DWMSBT_TRANSIENTWINDOW : DWMSBT_NONE;
    bool enabled=SUCCEEDED(DwmSetWindowAttribute(window,DWMWA_SYSTEMBACKDROP_TYPE,&kind,sizeof(kind))) &&
                 kind!=DWMSBT_NONE;
    MARGINS margins{};
    if (enabled) margins={-1,-1,-1,-1};
    return SUCCEEDED(DwmExtendFrameIntoClientArea(window,&margins)) && enabled;
}
