#pragma once
#include <windows.h>
#include <dwmapi.h>

// Per-window snapshot. No account-specific colors are stored in the app.
struct SystemTheme {
    bool dark=false, contrast=false, transparency=false, tint=false;
    COLORREF baseAccent{}, accent{}, onAccent{}, bg{}, panel{}, face{}, border{}, selected{}, footer{};
    COLORREF ink{}, subtle{}, disabled{}, success{}, danger{}, hoverFill{};
    bool operator==(const SystemTheme &) const =default;
    static bool preferred();
    static SystemTheme read(bool night);
    bool applyFrame(HWND window,bool flyout) const;
    static COLORREF mix(COLORREF a,COLORREF b,int amount) {
        auto channel=[&](int x,int y){return (x*(100-amount)+y*amount+50)/100;};
        return RGB(channel(GetRValue(a),GetRValue(b)),channel(GetGValue(a),GetGValue(b)),
                   channel(GetBValue(a),GetBValue(b)));
    }
};
