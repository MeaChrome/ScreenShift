#pragma once
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include "controls.h"
#include "language.h"
#include "glyphs.h"
#include "paint_buffer.h"
#include "system_theme.h"

// Native controls keep their mouse, keyboard and accessibility behavior.
class Appearance : public SystemTheme {
public:
    struct Card {
        std::wstring name,device,mode,role;
        bool active=false,tv=false;
        int sync=-1;
        bool operator==(const Card &) const =default;
    };
    Card cards[2];
    bool tabTv[2]{false,true};
private:
    HBRUSH background{}, list{}, activePanel{}, footerBrush{}, tileBrush{};
    HWND hot=nullptr;
    bool material=false,ready=false,mainWindow=false;
    void releaseBrushes() {
        for (auto brush:{background,list,activePanel,footerBrush,tileBrush}) if (brush) DeleteObject(brush);
    }
    static bool isToggle(int id) {
        return id==ID_OFFICE+ID_HDR || id==ID_LOUNGE+ID_HDR || id==ID_MOVE || id==ID_CHANGE ||
            id==ID_AUTO || id==ID_CENTER_MOUSE || id==ID_START_TRAY || id==ID_REMEMBER;
    }
    static bool isCombo(int id) {
        return id==ID_AUDIO || id==ID_MONITOR1 || id==ID_OUTPUT1 || id==ID_RES || id==ID_HZ || id==ID_POSITION || id==ID_LANG_COMBO;
    }
    static bool isProfile(int id) {return id==ID_OFFICE+ID_SWITCH || id==ID_LOUNGE+ID_SWITCH;}
    static bool isPen(int id) {return id==ID_OFFICE+ID_RENAME || id==ID_LOUNGE+ID_RENAME;}
    COLORREF surface(int id) const {
        if (id==ID_TITLE || id==ID_OPTIONS || id==ID_MINIMIZE || id==ID_HIDE || id==ID_GATHER)
            return mainWindow ? footer : bg;
        if (id>=ID_AUDIO && id<=ID_SOUND_LABEL) return footer;
        if (id==ID_OFFICE+ID_HDR || id==ID_LOUNGE+ID_HDR || isPen(id))
            return cards[id>=ID_LOUNGE].active && !contrast ? selected : face;
        return panel;
    }
    static Gdiplus::Color rgb(COLORREF value) {
        Gdiplus::Color c;
        c.SetFromCOLORREF(value);
        return c;
    }
    void toggle(HWND w,HDC dc,RECT r,PCWSTR label,bool checked,bool hover,bool pressed,bool focus) const {
        const int id=GetDlgCtrlID(w);
        const bool enabled=IsWindowEnabled(w);
        const float dpi=GetDpiForWindow(w)/96.f;
        const auto foreground=ink;
        const auto muted=disabled;
        fill(dc,r,surface(id));
        SetTextColor(dc,enabled ? foreground : muted);
        RECT caption=r;
        caption.right-=scale(w,50);
        DrawTextW(dc,label,-1,&caption,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        if (focus) DrawFocusRect(dc,&r);
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.TranslateTransform(float(r.right)-21*dpi,r.bottom/2.f);
        g.ScaleTransform(dpi*.84f,dpi*.84f);
        const auto on=accent;
        const auto off=surface(id);
        const auto body=!enabled ? off : checked ? on : off;
        const auto outline=!enabled ? muted : checked ? on : hover ? foreground : subtle;
        const auto knob=!enabled ? muted : checked ? onAccent : foreground;
        Gdiplus::GraphicsPath track;
        track.AddArc(-23,-12,24,24,90,180);
        track.AddArc(-1,-12,24,24,270,180);
        track.CloseFigure();
        Gdiplus::SolidBrush surface(rgb(body)), thumb(rgb(knob));
        Gdiplus::Pen edge(rgb(outline),1.25f);
        g.FillPath(&surface,&track);
        g.DrawPath(&edge,&track);
        const int radius=pressed ? 7 : hover ? 9 : 8;
        g.FillEllipse(&thumb,(checked ? 11 : -11)-radius,-radius,2*radius,2*radius);
    }
    static int scale(HWND h,int n) { return MulDiv(n,int(GetDpiForWindow(h)),96); }
    static void fill(HDC dc,const RECT &r,COLORREF color) {
        SetDCBrushColor(dc,color);
        FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    }
    static void box(HDC dc,RECT r,int radius,COLORREF edge,COLORREF body) {
        SelectObject(dc,GetStockObject(DC_PEN));
        SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCPenColor(dc,edge);
        SetDCBrushColor(dc,body);
        RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
    }
    static void line(HDC dc,POINT a,POINT b,POINT c,COLORREF color,int width) {
        HPEN pen=CreatePen(PS_SOLID,width,color);
        HGDIOBJ old=SelectObject(dc,pen);
        POINT path[]={a,b,c};
        Polyline(dc,path,3);
        SelectObject(dc,old);
        DeleteObject(pen);
    }
    static HFONT font(HWND w,int size,int weight=FW_NORMAL) {
        return CreateFontW(-scale(w,size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    }
    static int labelWidth(HWND w,const std::wstring &name) {
        HDC dc=GetDC(w);
        auto f=font(w,18,FW_SEMIBOLD);
        auto old=SelectObject(dc,f);
        SIZE s{};
        GetTextExtentPoint32W(dc,name.c_str(),int(name.size()),&s);
        SelectObject(dc,old);DeleteObject(f);ReleaseDC(w,dc);
        return s.cx;
    }
    void badge(HDC dc,int x,int y,int radius,int state,bool large) const {
        using namespace Gdiplus;
        const COLORREF color=state<0 ? disabled : state ? success : danger;
        auto back=large && !contrast ? mix(face,color,14) : color;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(float(x),float(y)); g.ScaleTransform(radius/10.f,radius/10.f);
        SolidBrush b(rgb(back)); g.FillEllipse(&b,-10,-10,20,20);
        if (large && !contrast) {
            Pen rim(rgb(mix(face,color,48)),.8f);
            g.DrawEllipse(&rim,-10,-10,20,20);
        }
        Pen pen(rgb(large && !contrast ? color : bg),large ? 1.8f : 2.4f);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        if (state>0) {
            Point path[]={{-5,0},{-1,4},{5,-4}}; g.DrawLines(&pen,path,3);
        } else if (state==0) {
            g.DrawLine(&pen,-4,-4,4,4); g.DrawLine(&pen,-4,4,4,-4);
        } else g.DrawLine(&pen,-4,0,4,0);
    }
    static void caption(HWND w,HDC dc,const std::wstring &s,RECT area,int size,COLORREF color,int weight=FW_NORMAL) {
        auto f=font(w,size,weight);
        auto old=SelectObject(dc,f);
        SetTextColor(dc,color);
        DrawTextW(dc,s.c_str(),-1,&area,DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        SelectObject(dc,old);DeleteObject(f);
    }
    void card(HWND w,HDC dc,RECT r,bool hover,bool focus,bool pressed) const {
        const auto &v=cards[GetDlgCtrlID(w)>=ID_LOUNGE];
        auto px=[w](int n){return scale(w,n);};
        const auto body=v.active && !contrast ? selected : face;
        auto fg=ink,muted=subtle;
        auto edge=focus || v.active ? accent : hover ? subtle : border;
        fill(dc,r,bg);
        box(dc,r,px(10),edge,body);
        if (focus || (contrast && v.active)) {
            RECT inside=r;InflateRect(&inside,-px(1),-px(1));box(dc,inside,px(8),edge,body);
        }
        if (pressed) { InflateRect(&r,-px(3),-px(3));box(dc,r,px(8),edge,body); }
        const int right=r.right, bottom=r.bottom;
        if (v.active) {
            RECT activeMark{right/2-px(15),bottom-px(4),right/2+px(15),bottom-px(1)};
            box(dc,activeMark,px(3),accent,accent);
        }
        int pad=px(16),y=bottom*15/100;
        switcherIcon(dc,(v.tv?ID_LOUNGE:ID_OFFICE)+ID_SWITCH,float(pad+px(14)),float(y),1.32f*GetDpiForWindow(w)/96.f,fg);
        caption(w,dc,v.name,{px(54),y-px(15),right-px(90),y+px(15)},18,fg,FW_SEMIBOLD);
        badge(dc,right-px(31),y,px(15),v.active,true);
        caption(w,dc,v.device,{pad,bottom*26/100,right-pad,bottom*42/100},14,muted);
        const int spec=bottom*54/100;
        const int syncX=right-px(135);
        caption(w,dc,v.mode,{pad,spec-px(14),v.mode.empty()?right-pad:syncX-px(13),spec+px(14)},14,fg);
        if (!v.mode.empty()) {
            badge(dc,syncX,spec,px(7),v.sync,false);
            caption(w,dc,L"G-Sync/FreeSync",{syncX+px(12),spec-px(13),right-px(8),spec+px(13)},12,muted);
        }
        fill(dc,{pad,bottom*70/100,right-pad,bottom*70/100+px(1)},border);
        caption(w,dc,v.role,{pad,bottom*71/100,right*46/100,bottom*96/100},13,fg,FW_SEMIBOLD);
    }
    void paint(HWND w,HDC dc) const {
        RECT r{};
        GetClientRect(w,&r);
        const int id=GetDlgCtrlID(w);
        const bool combo=isCombo(id);
        const bool enabled=IsWindowEnabled(w);
        auto state=combo || id==ID_TITLE || id==ID_SOUND_LABEL ? 0 : SendMessageW(w,BM_GETSTATE,0,0);
        const bool checked=state&BST_CHECKED, pressed=state&BST_PUSHED;
        const bool hover=enabled && hot==w;
        const bool focus=GetFocus()==w && !(SendMessageW(w,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS);
        auto px=[w](int n){return scale(w,n);};
        const int mid=r.bottom/2;
        int saved=SaveDC(dc);
        SelectObject(dc,(HFONT)SendMessageW(w,WM_GETFONT,0,0));
        SetBkMode(dc,TRANSPARENT);
        const auto fg=ink;
        SetTextColor(dc,enabled ? fg : disabled);
        wchar_t label[512]{};
        GetWindowTextW(w,label,512);
        constexpr UINT format=DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS;
        if (id==ID_TITLE) {
            fill(dc,r,surface(id));
            drawAppIcon(dc,0,mid-px(13),px(26));
            auto f=font(w,17,FW_SEMIBOLD);
            auto old=SelectObject(dc,f);
            r.left=px(35);
            DrawTextW(dc,L"ScreenShift",-1,&r,format);
            SelectObject(dc,old);DeleteObject(f);
            if (GetDlgItem(GetParent(w),ID_TAB_GENERAL)) {
                r.left=px(146);
                caption(w,dc,std::wstring(L"│   ")+i18n::options(),r,14,subtle);
            }
        } else if (isProfile(id)) card(w,dc,r,hover,focus,pressed);
        else if (isToggle(id)) toggle(w,dc,r,label,checked,hover,pressed,focus);
        else if (isPen(id)) {
            fill(dc,r,surface(id));
            if (hover || focus) box(dc,r,px(8),focus ? accent : border,hoverFill);
            const int x=r.right/2;
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.TranslateTransform(float(x),float(mid));
            g.ScaleTransform(GetDpiForWindow(w)/96.f,GetDpiForWindow(w)/96.f);
            Gdiplus::Color color;
            color.SetFromCOLORREF(hover || focus ? ink : subtle);
            Gdiplus::Pen pen(color,1.5f);
            Gdiplus::Point path[]={{-7,7},{-6,3},{4,-7},{7,-4},{-3,6}};
            g.DrawPolygon(&pen,path,5);
            g.DrawLine(&pen,2,-5,5,-2);
        } else if (id==ID_OPTIONS || id==ID_MINIMIZE || id==ID_HIDE) {
            const auto back=surface(id);
            const bool close=id==ID_HIDE;
            const bool highlight=hover || pressed;
            const auto shade=close && !contrast ? RGB(196,43,35) : face;
            fill(dc,r,back);
            if (highlight || focus) {
                const auto body=highlight ? shade : back;
                box(dc,r,px(14),focus ? accent : body,body);
            }
            const auto color=highlight && close && !contrast ? RGB(255,255,255) : ink;
            const int x=r.right/2, arm=px(6);
            if (id==ID_OPTIONS) {
                switcherIcon(dc,id,float(x),float(mid),GetDpiForWindow(w)/96.f,enabled ? ink : disabled);
            } else if (close) {
                line(dc,{x-arm,mid-arm},{x,mid},{x+arm+1,mid+arm+1},color,px(2));
                line(dc,{x-arm,mid+arm},{x,mid},{x+arm+1,mid-arm-1},color,px(2));
            } else line(dc,{x-arm,mid},{x,mid},{x+arm+1,mid},color,px(2));
        } else if (id==ID_SOUND || id==ID_SOUND_LABEL) {
            fill(dc,r,surface(id));
            if (id==ID_SOUND_LABEL) {
                switcherIcon(dc,id,float(px(11)),float(mid),GetDpiForWindow(w)/96.f,ink);
                r.left+=px(31); DrawTextW(dc,label,-1,&r,format);
            } else {
                if (hover || focus) box(dc,r,px(8),focus ? accent : border,hoverFill);
                switcherIcon(dc,id,r.right/2.f,float(mid),GetDpiForWindow(w)/96.f,ink);
            }
        } else if ((GetWindowLongPtrW(w,GWL_STYLE)&BS_TYPEMASK)!=BS_GROUPBOX || combo) {
            const bool tab=id>=ID_TAB_GENERAL && id<=ID_TAB_LOUNGE;
            const bool icon=id==ID_ICON_MONITOR || id==ID_ICON_TV;
            const bool segment=id==ID_STEREO || id==ID_SURROUND || (id>=ID_KEEP_HDR && id<=ID_ON_HDR);
            const bool action=enabled && id==IDOK;
            const bool gather=id==ID_GATHER;
            const auto back=(gather || id==ID_AUDIO || id==ID_STEREO || id==ID_SURROUND) ? surface(id) :
                (combo || segment) ? panel : bg;
            fill(dc,r,back);
            const bool active=action || checked;
            auto body=active ? accent : hover ? hoverFill : face;
            if (pressed && !contrast) body=mix(body,active ? onAccent : ink,7);
            const auto edge=focus ? ink : active ? accent : border;
            box(dc,r,px(9),edge,body);
            if (active) SetTextColor(dc,onAccent);
            else if (!enabled) SetTextColor(dc,disabled);
            if (gather || tab || icon) {
                int symbol=ID_GATHER;
                if (tab || icon) {
                    if (id==ID_TAB_GENERAL) symbol=ID_SOUND;
                    else {
                        bool tv=icon ? id==ID_ICON_TV : tabTv[id-ID_TAB_OFFICE];
                        symbol=(tv?ID_LOUNGE:ID_OFFICE)+ID_SWITCH;
                    }
                }
                SIZE size{};
                GetTextExtentPoint32W(dc,label,lstrlenW(label),&size);
                int x=std::max(px(15),int(r.right-size.cx-px(29))/2+px(11));
                switcherIcon(dc,symbol,float(x),float(mid),GetDpiForWindow(w)/96.f,GetTextColor(dc));
                r.left=x+px(17);r.right-=px(4);
            }
            if (combo) {
                const int x=r.right-px(16);
                line(dc,{x-px(4),mid-px(2)},{x,mid+px(2)},{x+px(4),mid-px(2)},subtle,px(1));
                r.left+=px(9); r.right-=px(30);
            }
            DrawTextW(dc,label,-1,&r,format|((combo || gather || tab || icon) ? DT_LEFT : DT_CENTER));
        }
        RestoreDC(dc,saved);
    }
    static LRESULT CALLBACK control(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        auto &theme=*reinterpret_cast<Appearance *>(data);
        if (msg==WM_NCDESTROY) RemoveWindowSubclass(w,control,1);
        const int id=GetDlgCtrlID(w);
        // The entire card is painted here. Store its accessible caption without
        // asking the standard push button to repaint over our pen and HDR switch.
        if (msg==WM_SETTEXT && isProfile(id)) {
            auto result=DefWindowProcW(w,msg,wp,lp);
            if (result) NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,w,OBJID_CLIENT,CHILDID_SELF);
            return result;
        }
        if (msg==WM_SETCURSOR && (isProfile(id) || isPen(id)) && IsWindowEnabled(w)) {
            SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;
        }
        if (msg==WM_PAINT || msg==WM_PRINTCLIENT || msg==WM_PRINT) {
            PAINTSTRUCT ps{};
            HDC dc=msg==WM_PAINT ? BeginPaint(w,&ps) : (HDC)wp;
            if (dc && msg==WM_PAINT) {
                RECT r{};
                GetClientRect(w,&r);
                paintBuffered(dc,r,[&](HDC buffer){theme.paint(w,buffer);},theme.material ? theme.bg : CLR_INVALID);
            } else if (dc) theme.paint(w,dc);
            if (msg==WM_PAINT) EndPaint(w,&ps);
            return 0;
        }
        if (msg==WM_ERASEBKGND) return TRUE;
        if (msg==WM_MOUSEMOVE && theme.hot!=w) {
            if (theme.hot) InvalidateRect(theme.hot,nullptr,FALSE);
            theme.hot=w;
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,w,0};
            TrackMouseEvent(&track);
            InvalidateRect(w,nullptr,FALSE);
        }
        if (msg==WM_MOUSELEAVE && theme.hot==w) {
            theme.hot=nullptr;
            InvalidateRect(w,nullptr,FALSE);
        }
        LRESULT result=DefSubclassProc(w,msg,wp,lp);
        if (msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==WM_ENABLE || msg==WM_SETTEXT ||
            msg==BM_SETSTATE || msg==BM_SETCHECK || msg==CB_SETCURSEL || msg==CB_RESETCONTENT)
            InvalidateRect(w,nullptr,FALSE);
        return result;
    }
public:
    ~Appearance() { releaseBrushes(); }
    void install(HWND dialog) {
        mainWindow=GetDlgItem(dialog,ID_AUDIO_GROUP)!=nullptr;
        for (auto w=GetWindow(dialog,GW_CHILD);w;w=GetWindow(w,GW_HWNDNEXT)) {
            wchar_t name[32]{};
            GetClassNameW(w,name,32);
            if (!_wcsicmp(name,L"Button") || !_wcsicmp(name,L"ComboBox") || GetDlgCtrlID(w)==ID_SOUND_LABEL ||
                (GetDlgCtrlID(w)==ID_TITLE && !GetDlgItem(dialog,ID_INPUT)))
                SetWindowSubclass(w,control,1,reinterpret_cast<DWORD_PTR>(this));
        }
        apply(dialog,preferred());
    }
    void apply(HWND dialog,bool on,bool force=false) {
        const auto next=SystemTheme::read(on);
        if (!force && ready && next==static_cast<const SystemTheme&>(*this)) return;
        ready=true;
        static_cast<SystemTheme&>(*this)=next;
        releaseBrushes();
        background=CreateSolidBrush(bg);
        list=CreateSolidBrush(panel);
        activePanel=CreateSolidBrush(selected);
        footerBrush=CreateSolidBrush(footer);
        tileBrush=CreateSolidBrush(face);
        hot=nullptr;
        if (auto group=GetDlgItem(dialog,ID_AUDIO_GROUP)) ShowWindow(group,SW_HIDE);
        material=applyFrame(dialog,mainWindow);
        RedrawWindow(dialog,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_ALLCHILDREN);
    }
    HBRUSH brush() const { return background; }
    bool hasMaterial() const {return material;}
    void canvas(HWND dialog,HDC dc,bool snapshot=false) const {
        RECT area{};
        GetClientRect(dialog,&area);
        if (material && !snapshot)
            paintBuffered(dc,area,[&](HDC buffer){drawCanvas(dialog,buffer,area);},bg);
        else drawCanvas(dialog,dc,area);
    }
private:
    void drawCanvas(HWND dialog,HDC dc,RECT area) const {
        FillRect(dc,&area,brush());
        auto bounds=[dialog](int id) {
            RECT r{};
            GetWindowRect(GetDlgItem(dialog,id),&r);
            MapWindowPoints(nullptr,dialog,reinterpret_cast<POINT*>(&r),2);
            return r;
        };
        if (mainWindow || GetDlgItem(dialog,ID_TAB_GENERAL)) {
            RECT band=area;
            const LONG footerTop=mainWindow ? bounds(ID_AUDIO_GROUP).top : area.bottom;
            band.bottom=mainWindow ? area.bottom-footerTop : bounds(ID_TITLE).bottom+scale(dialog,8);
            fill(dc,band,surface(ID_TITLE));
            fill(dc,{0,band.bottom-1,area.right,band.bottom},border);
            auto group=[&](RECT r){
                box(dc,r,scale(dialog,12),border,panel);
            };
            auto save=SaveDC(dc);
            if (mainWindow) {
                fill(dc,{0,footerTop,area.right,area.bottom},footer);
                fill(dc,{0,footerTop,area.right,footerTop+1},border);
            }
            else {
                fill(dc,{0,bounds(ID_DEVICE_HINT).top,area.right,area.bottom},bg);
                RECT top=bounds(ID_TAB_GENERAL);
                top.right=bounds(ID_TAB_LOUNGE).right;
                top.top=bounds(ID_CHANGE).top-scale(dialog,8);
                auto general=GetWindowLongPtrW(GetDlgItem(dialog,ID_CHANGE),GWL_STYLE)&WS_VISIBLE;
                top.bottom=bounds(general ? ID_CENTER_MOUSE : ID_LABEL_HDR).bottom+scale(dialog,5);
                group(top);
                top.top=bounds(general ? ID_AUTO : ID_LABEL_SOUND).top-scale(dialog,5);
                top.bottom=bounds(general ? ID_POSITION_LABEL : ID_LABEL_SOUND).bottom+scale(dialog,9);
                group(top);

                auto rule=[&](int y){
                    fill(dc,{top.left+scale(dialog,14),y,top.right-scale(dialog,14),y+1},
                        border);
                };
                if (general) {
                    for (int id:{ID_MOVE,ID_REMEMBER,ID_CENTER_MOUSE,ID_START_TRAY,ID_LANGUAGE,ID_POSITION_LABEL}) rule(bounds(id).top-1);
                } else for (int id:{ID_LABEL_RES,ID_LABEL_HZ,ID_LABEL_HDR}) rule(bounds(id).top-scale(dialog,10));
            }
            RestoreDC(dc,save);
            return;
        }
        if (HWND edit=GetDlgItem(dialog,ID_INPUT)) {
            RECT field=bounds(ID_INPUT);
            InflateRect(&field,scale(dialog,12),scale(dialog,14));
            const bool focused=GetFocus()==edit;
            const auto edge=focused ? accent : border;
            int saved=SaveDC(dc);
            box(dc,field,scale(dialog,10),edge,panel);
            RestoreDC(dc,saved);
            return;
        }
    }
public:
    INT_PTR colors(UINT msg,HDC dc,HWND child) const {
        const int id=GetDlgCtrlID(child);
        // Native button state changes may request a brush before our buffered paint.
        const bool buttonSurface=msg==WM_CTLCOLORBTN && (isToggle(id) || isPen(id) || id==ID_HIDE ||
            id==ID_MINIMIZE || id==ID_OPTIONS || id==ID_GATHER || id==ID_SOUND || id==ID_STEREO ||
            id==ID_SURROUND || (id>=ID_KEEP_HDR && id<=ID_ON_HDR));
        const bool inGroup=msg==WM_CTLCOLORLISTBOX || msg==WM_CTLCOLOREDIT || id==ID_LANGUAGE ||
            id==ID_POSITION_LABEL || (id>=ID_LABEL_SCREEN && id<=ID_LABEL_SOUND);
        const auto color=buttonSurface ? surface(id) : inGroup ? panel : bg;
        SetBkColor(dc,color);
        SetTextColor(dc,id==ID_COUNT || id==ID_MESSAGE ? subtle : id==ID_DEVICE_HINT ? danger : ink);
        return (INT_PTR)(color==selected ? activePanel : color==footer ? footerBrush : color==face ? tileBrush : color==panel ? list : background);
    }
    void updateCard(HWND button,bool syncOnly) const {
        if (!syncOnly) {InvalidateRect(button,nullptr,FALSE);return;}
        RECT r{};
        GetClientRect(button,&r);
        const int x=r.right-scale(button,135),y=r.bottom*54/100,radius=scale(button,11);
        RECT badgeArea{x-radius,y-radius,x+radius,y+radius};
        InvalidateRect(button,&badgeArea,FALSE);
    }
    void positionPen(HWND dialog,int base) const {
        auto button=GetDlgItem(dialog,base+ID_SWITCH);
        RECT r{};
        GetWindowRect(button,&r);MapWindowPoints(nullptr,dialog,(POINT*)&r,2);
        const int x=std::min(int(r.right)-scale(dialog,86),
            int(r.left)+scale(dialog,59)+labelWidth(button,cards[base==ID_LOUNGE].name));
        const int y=r.top+(r.bottom-r.top)*15/100;
        SetWindowPos(GetDlgItem(dialog,base+ID_RENAME),nullptr,x,y-scale(dialog,15),scale(dialog,29),
            scale(dialog,30),SWP_NOACTIVATE|SWP_NOZORDER);
    }
};
