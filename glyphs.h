#pragma once
#include "controls.h"
#include <commctrl.h>

// Pick the closest embedded frame at the window's current DPI.
inline void drawAppIcon(HDC dc,int x,int y,int size) {
    HICON icon=nullptr;
    auto instance=GetModuleHandleW(nullptr);
    auto resource=MAKEINTRESOURCEW(1);
    if (SUCCEEDED(LoadIconWithScaleDown(instance,resource,size,size,&icon)) && icon) {
        DrawIconEx(dc,x,y,icon,size,size,0,nullptr,DI_NORMAL);
        DestroyIcon(icon);
    } else {
        DrawIconEx(dc,x,y,LoadIconW(instance,resource),size,size,0,nullptr,DI_NORMAL);
    }
}

inline void switcherIcon(HDC dc,int id,float x,float y,float scale,COLORREF color) {
        if (id==ID_OPTIONS) {
            HFONT font=CreateFontW(-int(18*scale+.5f),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,
                DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe Fluent Icons");
            int saved=SaveDC(dc);
            SelectObject(dc,font);
            SetTextColor(dc,color);
            SetBkMode(dc,TRANSPARENT);
            RECT area{LONG(x-12*scale),LONG(y-12*scale),LONG(x+12*scale),LONG(y+12*scale)};
            DrawTextW(dc,L"\uE713",1,&area,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            RestoreDC(dc,saved);
            DeleteObject(font);
            return;
        }
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(x,y);
        g.ScaleTransform(scale,scale);
        Color c; c.SetFromCOLORREF(color);
        Pen pen(c,1.65f);
        pen.SetLineJoin(LineJoinRound);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        auto stroke=[&](int a,int b,int p,int q){ g.DrawLine(&pen,a,b,p,q); };
        auto frame=[&](int a,int b,int width,int height) {
            GraphicsPath path;
            path.AddArc(a,b,4,4,180,90);
            path.AddArc(a+width-4,b,4,4,270,90);
            path.AddArc(a+width-4,b+height-4,4,4,0,90);
            path.AddArc(a,b+height-4,4,4,90,90);
            path.CloseFigure();
            SolidBrush tint(Color(12,c.GetR(),c.GetG(),c.GetB()));
            g.FillPath(&tint,&path);
            g.DrawPath(&pen,&path);
        };
        switch(id) {
        case ID_SOUND_LABEL:
            stroke(-9,-3,-5,-3); stroke(-9,-3,-9,3); stroke(-9,3,-5,3);
            stroke(-5,-3,0,-7); stroke(-5,3,0,7); stroke(0,-7,0,7);
            g.DrawArc(&pen,-5,-5,10,10,-48,96); g.DrawArc(&pen,-9,-9,18,18,-48,96); break;
        case ID_SOUND:
            stroke(-9,-6,-5,-6); stroke(0,-6,9,-6); g.DrawEllipse(&pen,-5,-8,4,4);
            stroke(-9,0,3,0); stroke(7,0,9,0); g.DrawEllipse(&pen,3,-2,4,4);
            stroke(-9,6,-5,6); stroke(0,6,9,6); g.DrawEllipse(&pen,-5,4,4,4); break;
        case ID_OPEN:
            frame(-9,-8,18,16); stroke(-9,-3,9,-3); stroke(-3,-3,-3,8); break;
        case ID_OFFICE+ID_SWITCH:
            frame(-9,-8,18,13); stroke(0,5,0,9); stroke(-4,9,4,9); break;
        case ID_LOUNGE+ID_SWITCH:
            frame(-10,-9,20,13); stroke(-5,4,-9,10); stroke(5,4,9,10); break;
        case ID_GATHER:
            frame(-9,-4,13,12); stroke(-4,-7,-4,-9); stroke(-4,-9,9,-9);
            stroke(9,-9,9,3); stroke(9,3,7,3); break;
        case ID_QUIT:
            pen.SetWidth(2.2f); stroke(-6,-6,6,6); stroke(-6,6,6,-6); break;
        default: stroke(-6,0,-2,4); stroke(-2,4,6,-5); break;
        }
    }
