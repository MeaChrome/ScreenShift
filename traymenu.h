#pragma once
#include <windowsx.h>
#include "glyphs.h"
#include "language.h"
#include "paint_buffer.h"
#include "system_theme.h"

// A tool window with real buttons keeps the native focus and accessibility
// behavior while allowing padded, rounded menu entries.
class TrayMenu : private SystemTheme {
    HWND h{}, owner{}, hot{};
    HBRUSH background{};
    bool material=false;
    int primary=0;
    bool tv1=false,tv2=true;
    COLORREF base() const { return contrast ? GetSysColor(COLOR_MENU) : bg; }
    static LRESULT CALLBACK hover(HWND child,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        auto &menu=*reinterpret_cast<TrayMenu*>(data);
        if (msg==WM_ERASEBKGND) return TRUE;
        if (msg==WM_MOUSEMOVE && menu.hot!=child) {
            if (menu.hot) InvalidateRect(menu.hot,nullptr,FALSE);
            menu.hot=child;
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,child,0};
            TrackMouseEvent(&t);
            InvalidateRect(child,nullptr,FALSE);
        }
        if (msg==WM_MOUSELEAVE && menu.hot==child) {
            menu.hot=nullptr;
            InvalidateRect(child,nullptr,FALSE);
        }
        if (msg==WM_NCDESTROY) RemoveWindowSubclass(child,hover,1);
        return DefSubclassProc(child,msg,wp,lp);
    }
    void draw(const DRAWITEMSTRUCT &d,HDC dc) const {
        RECT r=d.rcItem;
        const int id=int(d.CtlID);
        int saved=SaveDC(dc);
        FillRect(dc,&r,background);
        const float scale=GetDpiForWindow(h)/96.f;
        const auto px=[scale](int n){ return LONG(n*scale+0.5f); };
        const bool inactive=d.itemState&(ODS_DISABLED|ODS_GRAYED);
        const bool hovered=!inactive && (hot==d.hwndItem || (d.itemState&ODS_SELECTED) ||
            ((d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT) && !hot));
        if (id==ID_RULE1 || id==ID_RULE2) {
            r.bottom=r.top+px(1);
            SetDCBrushColor(dc,contrast ? GetSysColor(COLOR_MENUTEXT) : border);
            FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        } else {
            if (hovered) {
                SelectObject(dc,GetStockObject(NULL_PEN));
                SelectObject(dc,GetStockObject(DC_BRUSH));
                SetDCBrushColor(dc,contrast ? GetSysColor(COLOR_HIGHLIGHT) : hoverFill);
                RoundRect(dc,0,0,r.right,r.bottom,px(8),px(8));
            }
            COLORREF color=inactive ? disabled : id==ID_QUIT ? danger : ink;
            if (contrast) color=GetSysColor(inactive ? COLOR_GRAYTEXT : hovered ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT);
            const float mid=r.bottom/2.f;
            int glyph=id;
            if (id==ID_OFFICE+ID_SWITCH || id==ID_LOUNGE+ID_SWITCH)
                glyph=((id==ID_OFFICE+ID_SWITCH ? tv1 : tv2) ? ID_LOUNGE : ID_OFFICE)+ID_SWITCH;
            if (id==ID_OPEN) {
                drawAppIcon(dc,px(11),int(mid)-px(12),px(24));
            } else switcherIcon(dc,glyph,23*scale,mid,scale,color);
            if (id==primary) switcherIcon(dc,0,float(r.right)-21*scale,mid,scale,contrast ? color : success);
            SelectObject(dc,(HFONT)SendMessageW(d.hwndItem,WM_GETFONT,0,0));
            SetTextColor(dc,color);
            SetBkMode(dc,TRANSPARENT);
            wchar_t name[128]{};
            GetWindowTextW(d.hwndItem,name,128);
            r.left+=px(46); r.right-=px(36);
            DrawTextW(dc,name,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
        }
        RestoreDC(dc,saved);
    }
    static INT_PTR CALLBACK procedure(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<TrayMenu*>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (msg==WM_INITDIALOG) {
            self=reinterpret_cast<TrayMenu*>(lp);
            SetWindowLongPtrW(dialog,DWLP_USER,lp);
            self->h=dialog;
            for (auto child=GetWindow(dialog,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT))
                SetWindowSubclass(child,hover,1,lp);
            return TRUE;
        }
        if (!self) return FALSE;
        switch (msg) {
        case WM_ERASEBKGND: {
            if (!self->material) return FALSE;
            RECT r{};
            GetClientRect(dialog,&r);
            paintBuffered((HDC)wp,r,[&](HDC dc){FillRect(dc,&r,self->background);},self->base());
            SetWindowLongPtrW(dialog,DWLP_MSGRESULT,TRUE);
            return TRUE;
        }
        case WM_CTLCOLORDLG: case WM_CTLCOLORBTN: case WM_CTLCOLORSTATIC:
            SetBkColor((HDC)wp,self->base());
            return (INT_PTR)self->background;
        case WM_DRAWITEM: {
            const auto &d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            paintBuffered(d.hDC,d.rcItem,[&](HDC dc){self->draw(d,dc);},self->material ? self->base() : CLR_INVALID);
            return TRUE;
        }
        case WM_COMMAND: {
            const int id=LOWORD(wp);
            if (id==IDCANCEL) { self->hide(); return TRUE; }
            if (id==IDOK) {
                HWND focused=GetFocus();
                if (IsChild(dialog,focused)) SendMessageW(focused,BM_CLICK,0,0);
                return TRUE;
            }
            auto button=GetDlgItem(dialog,id);
            if (HIWORD(wp)==BN_CLICKED && button && IsWindowEnabled(button)) {
                self->hide();
                PostMessageW(self->owner,WM_COMMAND,id,0);
            }
            return TRUE;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp)==WA_INACTIVE) self->hide();
            return FALSE;
        case WM_CLOSE: case WM_CANCELMODE:
            self->hide(); return TRUE;
        case WM_NCDESTROY: self->h=nullptr; break;
        }
        return FALSE;
    }
public:
    const SystemTheme &palette() const { return *this; }
    HBRUSH brush() const { return background; }
    ~TrayMenu() { if (h) DestroyWindow(h); if (background) DeleteObject(background); }
    void hide() {
        if (h && IsWindowVisible(h)) ShowWindow(h,SW_HIDE);
        if (hot) {InvalidateRect(hot,nullptr,FALSE);hot=nullptr;}
    }
    bool route(MSG &m) {
        if (!h || !IsWindowVisible(h)) return false;
        if (m.message==WM_KEYDOWN && (m.wParam==VK_UP || m.wParam==VK_DOWN)) {
            SetFocus(GetNextDlgTabItem(h,GetFocus(),m.wParam==VK_UP));
            return true;
        }
        return IsDialogMessageW(h,&m)!=FALSE;
    }
    void updateTheme(const SystemTheme &next,bool force=false) {
        if (!force && background && next==static_cast<const SystemTheme&>(*this)) return;
        static_cast<SystemTheme&>(*this)=next;
        if (background) DeleteObject(background);
        background=CreateSolidBrush(base());
        if (h) {
            material=applyFrame(h,true);
            RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_ALLCHILDREN);
        }
    }
    HWND prepare(HWND parent,const SystemTheme &theme,const std::wstring &office,const std::wstring &lounge,
                 bool canOffice,bool canLounge,bool canGather,int active,bool firstTv,bool secondTv) {
        // Keep the popup and its native controls alive between right clicks.
        if (h && owner!=parent) {
            hide();
            DestroyWindow(h);
        }
        owner=parent;
        updateTheme(theme);
        const bool create=!h;
        if (create) {
            if (!CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(ID_POPUP),parent,procedure,(LPARAM)this)) return nullptr;
            SetWindowTextW(h,L"ScreenShift");
            material=applyFrame(h,true);
            BOOL disableTransition=TRUE;
            DwmSetWindowAttribute(h,DWMWA_TRANSITIONS_FORCEDISABLED,&disableTransition,sizeof(disableTransition));
        }
        const int oldPrimary=primary;
        const bool firstChanged=tv1!=firstTv, secondChanged=tv2!=secondTv;
        primary=active;tv1=firstTv;tv2=secondTv;
        auto update=[&](int id,PCWSTR name,bool enabled,bool iconChanged=false) {
            HWND child=GetDlgItem(h,id);
            wchar_t old[128]{};
            GetWindowTextW(child,old,128);
            if (wcscmp(old,name)) SetWindowTextW(child,name);
            if (bool(IsWindowEnabled(child))!=enabled) EnableWindow(child,enabled);
            if (iconChanged || (oldPrimary==id)!=(primary==id)) InvalidateRect(child,nullptr,FALSE);
        };
        update(ID_OPEN,i18n::open(),true);
        update(ID_GATHER,i18n::gather(),canGather);
        update(ID_QUIT,i18n::quit(),true);
        update(ID_OFFICE+ID_SWITCH,office.c_str(),canOffice,firstChanged);
        update(ID_LOUNGE+ID_SWITCH,lounge.c_str(),canLounge,secondChanged);
        return h;
    }

    static POINT location(RECT icon,RECT work,LONG width,LONG height,int dpi) {
        const LONG gap=MulDiv(6,dpi,96);
        // Align the bottom right corner to the icon on a bottom taskbar.
        // On a top taskbar or near the top edge, use the space below it.
        const LONG upper=std::min(icon.top,work.bottom),lower=std::max(icon.bottom,work.top);
        const LONG above=upper-work.top,below=work.bottom-lower;
        const LONG y=above>=height+gap || above>=below ? upper-height-gap : lower+gap;
        const LONG x=icon.right-width;
        return {std::clamp(x,work.left,std::max(work.left,work.right-width)),
                std::clamp(y,work.top,std::max(work.top,work.bottom-height))};
    }
    void position(const RECT &icon) {
        MONITORINFO mi{sizeof(mi)};
        if (!GetMonitorInfoW(MonitorFromRect(&icon,MONITOR_DEFAULTTONEAREST),&mi)) return;
        // A hidden move to another display can synchronously resize the dialog
        // through WM_DPICHANGED. Measure again before revealing the menu.
        for (int i=0;i<2;++i) {
            RECT bounds{};
            GetWindowRect(h,&bounds);
            POINT pt=location(icon,mi.rcWork,bounds.right-bounds.left,bounds.bottom-bounds.top,GetDpiForWindow(h));
            if (bounds.left==pt.x && bounds.top==pt.y) break;
            SetWindowPos(h,nullptr,pt.x,pt.y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
    void show(const RECT &icon) {
        if (!h) return;
        position(icon);
        SendMessageW(h,WM_CHANGEUISTATE,MAKEWPARAM(UIS_SET,UISF_HIDEFOCUS),0);
        SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
        SetForegroundWindow(h);
        SetFocus(GetDlgItem(h,ID_OPEN));
    }
};
