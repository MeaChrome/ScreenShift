#pragma once
#include "profile_devices.h"
#include "appearance.h"

class DeviceEditor {
    using Device=profiles::Device;
    using Mapping=profiles::Mapping;
    using String=std::wstring;
    struct Choice { Device device; String label; };
    HWND h{};
    Appearance theme;
    Room page=Room::Other;
    std::vector<Choice> monitors,audio;
    std::vector<VideoMode> resolutions;
    std::vector<int> rates;
    HWND item(int id) const {return GetDlgItem(h,id);}
    void label(int id,const String &s) {
        wchar_t current[256]{};
        GetDlgItemTextW(h,id,current,256);
        if (s!=current) SetDlgItemTextW(h,id,s.c_str());
    }
    void check(int id,bool on) {
        if ((IsDlgButtonChecked(h,id)==BST_CHECKED)!=on)
            CheckDlgButton(h,id,on ? BST_CHECKED : BST_UNCHECKED);
    }
    void radio(int first,int last,int selected) {
        for (int id=first;id<=last;++id) check(id,id==selected);
    }
    void enable(int id,bool on) {
        if (bool(IsWindowEnabled(item(id)))!=on) EnableWindow(item(id),on);
    }
    void show(int id,bool visible) {
        // Check the child style even during WM_INITDIALOG, before the parent is visible.
        if (bool(GetWindowLongPtrW(item(id),GWL_STYLE)&WS_VISIBLE)!=visible)
            ShowWindow(item(id),visible ? SW_SHOWNA : SW_HIDE);
    }
    int index(int id) const {return int(SendDlgItemMessageW(h,id,CB_GETCURSEL,0,0));}
    void add(int id,const String &s) {SendDlgItemMessageW(h,id,CB_ADDSTRING,0,(LPARAM)s.c_str());}
    Device selected(int id,const std::vector<Choice> &list) const {
        auto i=size_t(SendDlgItemMessageW(h,id,CB_GETCURSEL,0,0));
        return i<list.size() ? list[i].device : Device{};
    }
    // Retain unplugged devices when the user edits another setting.
    static void keep(std::vector<Choice> &list,const Device &device) {
        if (device.id.empty()) return;
        for (auto &row:list) if (device.matches(row.device.id)) return;
        list.push_back({device,String(i18n::disconnected())+L" · "+device.name});
    }
    void populate(int id,const std::vector<Choice> &list,const Device &device) {
        HWND combo=GetDlgItem(h,id);
        SendMessageW(combo,CB_RESETCONTENT,0,0);
        int index=0;
        for (size_t i=0;i<list.size();++i) {
            SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)list[i].label.c_str());
            if (device.matches(list[i].device.id)) index=int(i);
        }
        SendMessageW(combo,CB_SETDROPPEDWIDTH,MulDiv(570,GetDpiForWindow(h),96),0);
        SendMessageW(combo,CB_SETCURSEL,index,0);
    }
    void fill(const std::vector<Display> &screens,const std::vector<Output> &sounds) {
        monitors={{Device{},i18n::unassigned()}};
        audio={{Device{},i18n::noAudioChange()}};
        for (auto &d:screens) {
            if (d.path.empty()) continue;
            const auto name=profiles::displayName(d);
            String label=name;
            auto at=d.gdi.find(L"DISPLAY");
            if (at!=String::npos) label=d.gdi.substr(at+7)+L" · "+name;
            label+=L"  ·  "+std::to_wstring(d.width)+L" × "+std::to_wstring(d.height);
            if (d.cloned) label+=L"  ·  "+String(i18n::duplicate());

            monitors.push_back({{d.path,name},label});
        }
        for (auto &o:sounds) {
            if (o.id.empty()) continue;
            String label=o.name;
            if (std::count_if(sounds.begin(),sounds.end(),[&](const Output &other){return other.name==o.name;})>1)
                label=L"["+o.id.substr(o.id.size()>7 ? o.id.size()-7 : 0,6)+L"] "+label;
            audio.push_back({{o.id,o.name},label});
        }
        for (auto *p:{&value.office,&value.lounge}) {
            keep(monitors,p->monitor);
            keep(audio,p->sound);
        }
        auto &p=value.forRoom(page);
        populate(ID_MONITOR1,monitors,p.monitor);
        populate(ID_OUTPUT1,audio,p.sound);
        updateModes(value.resolve(page,screens));
    }
    void updateRates(const Display &d,const std::vector<VideoMode> &list,bool preserveMissing) {
        auto &mode=value.forRoom(page).mode;
        const int width=mode.width ? mode.width : d.width;
        const int height=mode.height ? mode.height : d.height;
        rates={0};
        for (auto m:list) if (m.width==width && m.height==height) rates.push_back(m.hz);
        if (std::find(rates.begin(),rates.end(),mode.hz)==rates.end()) {
            if (preserveMissing) rates.push_back(mode.hz);
            else mode.hz=0;
        }
        SendDlgItemMessageW(h,ID_HZ,CB_RESETCONTENT,0,0);
        add(ID_HZ,i18n::keep());
        for (auto hz:rates) if (hz) add(ID_HZ,std::to_wstring(hz)+L" Hz");
        SendDlgItemMessageW(h,ID_HZ,CB_SETCURSEL,std::find(rates.begin(),rates.end(),mode.hz)-rates.begin(),0);
        enable(ID_HZ,rates.size()>1);
    }
    void updateModes(const Display &d) {
        auto &p=value.forRoom(page);
        auto list=availableModes(d);
        resolutions={{}};
        for (auto m:list) {
            m.hz=0;
            if (resolutions.back()!=m) resolutions.push_back(m);
        }
        // Keep disconnected selections visible, without offering new modes for absent displays.
        VideoMode res{p.mode.width,p.mode.height,0};
        if (std::find(resolutions.begin(),resolutions.end(),res)==resolutions.end()) resolutions.push_back(res);
        SendDlgItemMessageW(h,ID_RES,CB_RESETCONTENT,0,0);
        add(ID_RES,i18n::keep());
        for (auto m:resolutions) if (m.width) add(ID_RES,std::to_wstring(m.width)+L" × "+std::to_wstring(m.height));
        SendDlgItemMessageW(h,ID_RES,CB_SETCURSEL,std::find(resolutions.begin(),resolutions.end(),res)-resolutions.begin(),0);
        enable(ID_RES,resolutions.size()>1);
        updateRates(d,list,true);
        radio(ID_KEEP_HDR,ID_ON_HDR,ID_KEEP_HDR+p.hdr);
        for (int id:{ID_OFF_HDR,ID_ON_HDR}) enable(id,d.supported && !d.restricted && !d.cloned);
    }
    void updateHint() {
        label(ID_DEVICE_HINT,value.duplicate() ? i18n::uniqueDisplay() : L"");
        enable(IDOK,!value.duplicate());
    }
    void translate() {
        SetWindowTextW(h,i18n::options());
        label(ID_HIDE,i18n::close()); label(ID_TAB_GENERAL,i18n::general());
        label(ID_TAB_OFFICE,value.label(Room::Office));label(ID_TAB_LOUNGE,value.label(Room::Lounge));
        theme.tabTv[0]=value.office.tv;theme.tabTv[1]=value.lounge.tv;
        InvalidateRect(item(ID_TITLE),nullptr,FALSE);
        label(IDOK,i18n::save());label(IDCANCEL,i18n::cancel());
        label(ID_CHANGE,i18n::changeAudio());label(ID_MOVE,i18n::move());
        label(ID_REMEMBER,i18n::remember());label(ID_CENTER_MOUSE,i18n::center());
        label(ID_AUTO,i18n::startup());label(ID_START_TRAY,i18n::trayStart());
        label(ID_POSITION_LABEL,i18n::position());
        SendDlgItemMessageW(h,ID_POSITION,CB_RESETCONTENT,0,0);
        add(ID_POSITION,i18n::centered());add(ID_POSITION,i18n::lowerRight());
        SendDlgItemMessageW(h,ID_POSITION,CB_SETCURSEL,value.corner,0);
        label(ID_LANGUAGE,i18n::language());label(ID_LABEL_SCREEN,i18n::screen());
        label(ID_LABEL_RES,i18n::resolution());label(ID_LABEL_HZ,i18n::frequency());
        label(ID_LABEL_SOUND,i18n::output());
        label(ID_KEEP_HDR,i18n::keep());label(ID_OFF_HDR,i18n::off());label(ID_ON_HDR,i18n::on());
    }
    void initialize() {
        translate();
        check(ID_CHANGE,value.follow);check(ID_MOVE,value.move);check(ID_REMEMBER,value.remember);
        check(ID_CENTER_MOUSE,value.center);check(ID_AUTO,startup);check(ID_START_TRAY,value.trayStart);
        enable(ID_REMEMBER,value.move);
        SendDlgItemMessageW(h,ID_LANG_COMBO,CB_SETCURSEL,value.english,0);
        showPage(page);
    }
    void showPage(Room next) {
        const bool general=next==Room::Other;
        const bool layoutChanged=(page==Room::Other)!=general;
        page=next;
        if (!general) fill(displays(),outputs());
        radio(ID_TAB_GENERAL,ID_TAB_LOUNGE,ID_TAB_GENERAL+int(page));
        for (int id:{ID_CHANGE,ID_MOVE,ID_REMEMBER,ID_CENTER_MOUSE,ID_AUTO,ID_START_TRAY,ID_LANGUAGE,ID_LANG_COMBO,ID_POSITION_LABEL,ID_POSITION})
            show(id,general);
        for (int id:{ID_LABEL_SCREEN,ID_LABEL_RES,ID_LABEL_HZ,ID_LABEL_HDR,ID_LABEL_SOUND,ID_MONITOR1,ID_OUTPUT1,
                     ID_RES,ID_HZ,ID_KEEP_HDR,ID_OFF_HDR,ID_ON_HDR})
            show(id,!general);
        updateHint();
        // Only the two different page layouts require a new parent background.
        if (layoutChanged) InvalidateRect(h,nullptr,TRUE);
    }
    void command(int id,int event) {
        if (id==ID_HIDE || id==IDCANCEL) {EndDialog(h,IDCANCEL);return;}
        if (id==IDOK && !value.duplicate()) {
            auto screens=displays();
            for (Room r:{Room::Office,Room::Lounge}) {
                auto &profile=value.forRoom(r);
                auto display=value.resolve(r,screens);
                if (display.path.empty() || display.cloned || modeMatches(display,profile.mode)) continue;
                auto error=configureMode(display,profile.mode,false);
                if (!error.empty()) {
                    showPage(r);label(ID_DEVICE_HINT,error);return;
                }
            }
            EndDialog(h,IDOK);return;
        }
        if (event==CBN_SELCHANGE) {
            const int i=index(id);
            if (i<0) return;
            if (id==ID_POSITION) {value.corner=i==1;return;}
            if (id==ID_LANG_COMBO) {
                i18n::english=value.english=i==1;
                translate();
                updateHint();
                return;
            }
            auto &p=value.forRoom(page);
            if (id==ID_MONITOR1) {
                auto selectedDisplay=selected(id,monitors);
                if (selectedDisplay.id==p.monitor.id) return;
                p.monitor=selectedDisplay;
                p.mode={};
                p.hdr=0;
                updateModes(value.resolve(page,displays()));
                updateHint();
            } else if (id==ID_OUTPUT1) {p.sound=selected(id,audio);return;}
            else if (id==ID_RES && size_t(i)<resolutions.size()) {
                p.mode.width=resolutions[i].width;
                p.mode.height=resolutions[i].height;
                auto d=value.resolve(page,displays());
                updateRates(d,availableModes(d),false);
                updateHint();
            }
            else if (id==ID_HZ && size_t(i)<rates.size()) {p.mode.hz=rates[i];updateHint();}
        } else if (event==BN_CLICKED) {
            const bool on=IsDlgButtonChecked(h,id)==BST_CHECKED;
            if (id>=ID_TAB_GENERAL && id<=ID_TAB_LOUNGE) {
                const auto next=Room(id-ID_TAB_GENERAL);
                if (next!=page) showPage(next);
            } else if (id>=ID_KEEP_HDR && id<=ID_ON_HDR) {
                value.forRoom(page).hdr=id-ID_KEEP_HDR;
                radio(ID_KEEP_HDR,ID_ON_HDR,id);
            } else if (id==ID_MOVE) {
                value.move=on;
                enable(ID_REMEMBER,on);
            } else if (id==ID_CHANGE) value.follow=on;
            else if (id==ID_REMEMBER) value.remember=on;
            else if (id==ID_CENTER_MOUSE) value.center=on;
            else if (id==ID_AUTO) startup=on;
            else if (id==ID_START_TRAY) value.trayStart=on;
        }
    }
    static INT_PTR CALLBACK procedure(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<DeviceEditor *>(GetWindowLongPtrW(dlg,DWLP_USER));
        if (msg==WM_INITDIALOG) {
            self=reinterpret_cast<DeviceEditor *>(lp);
            SetWindowLongPtrW(dlg,DWLP_USER,lp);
            self->h=dlg;
            self->add(ID_LANG_COMBO,L"Deutsch");self->add(ID_LANG_COMBO,L"English");
            self->theme.install(dlg);self->initialize();
            SetFocus(self->item(ID_TAB_GENERAL+int(self->page)));
            return FALSE;
        }
        if (!self) return FALSE;
        switch (msg) {
        case WM_COMMAND:self->command(LOWORD(wp),HIWORD(wp));return TRUE;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL);return TRUE;
        case WM_ERASEBKGND:
            self->theme.canvas(dlg,(HDC)wp);
            SetWindowLongPtrW(dlg,DWLP_MSGRESULT,TRUE);return TRUE;
        case WM_CTLCOLORDLG:case WM_CTLCOLORSTATIC:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:
            return self->theme.colors(msg,(HDC)wp,(HWND)lp);
        case WM_SETTINGCHANGE: case WM_THEMECHANGED: case WM_SYSCOLORCHANGE:
        case WM_DWMCOLORIZATIONCOLORCHANGED: case WM_DWMCOMPOSITIONCHANGED:
            self->theme.apply(dlg,Appearance::preferred(),msg==WM_DWMCOMPOSITIONCHANGED);
            break;
        }
        return FALSE;
    }
public:
    Mapping value;
    bool startup;
    DeviceEditor(const Mapping &data,bool automatic,Room initial=Room::Other):page(initial),value(data),startup(automatic){}
    const Appearance &appearance() const {return theme;}
    bool open(HWND owner) {
        auto language=i18n::english;
        auto result=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(ID_SETTINGS),owner,procedure,(LPARAM)this);
        i18n::english=language;
        return result==IDOK;
    }
    HWND preview(HWND owner) {
        return CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(ID_SETTINGS),owner,procedure,(LPARAM)this);
    }
    // Watch unrelated controls during the smoke test. Native buttons can repaint
    // synchronously on WM_SETTEXT/BM_SETCHECK, bypassing normal WM_PAINT buffering.
    static LRESULT CALLBACK watchReset(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        if (msg==WM_SETTEXT || msg==BM_SETCHECK || msg==CB_RESETCONTENT)
            ++*reinterpret_cast<int*>(data);
        return DefSubclassProc(w,msg,wp,lp);
    }
    bool check(HWND owner) {
        if (!preview(owner)) return false;
        const bool language=i18n::english;
        SendDlgItemMessageW(h,ID_LANG_COMBO,CB_SETCURSEL,!language,0);
        command(ID_LANG_COMBO,CBN_SELCHANGE);
        bool ok=i18n::english!=language && value.english!=language;
        SendDlgItemMessageW(h,ID_LANG_COMBO,CB_SETCURSEL,language,0);
        command(ID_LANG_COMBO,CBN_SELCHANGE);
        ok=ok && i18n::english==language && value.english==language;
        auto click=[&](int id){SendDlgItemMessageW(h,id,BM_CLICK,0,0);};
        int tabResets=0;
        for (int id:{IDOK,IDCANCEL,ID_HIDE,ID_POSITION})
            if (!SetWindowSubclass(item(id),watchReset,2,reinterpret_cast<DWORD_PTR>(&tabResets))) ok=false;
        click(ID_TAB_OFFICE);
        ok=ok && page==Room::Office && index(ID_RES)>=0 && index(ID_HZ)>=0;
        if (monitors.size()>1) {
            value.office.mode={};
            SendDlgItemMessageW(h,ID_MONITOR1,CB_SETCURSEL,1,0);
            command(ID_MONITOR1,CBN_SELCHANGE);
            if (resolutions.size()>1) {
                SendDlgItemMessageW(h,ID_RES,CB_SETCURSEL,1,0);
                command(ID_RES,CBN_SELCHANGE);
                ok=ok && value.office.mode.width==resolutions[1].width && index(ID_HZ)==0;
                if (rates.size()>1) {
                    SendDlgItemMessageW(h,ID_HZ,CB_SETCURSEL,1,0);
                    command(ID_HZ,CBN_SELCHANGE);
                    ok=ok && value.office.mode.hz==rates[1];
                }
            }
        }
        click(ID_TAB_LOUNGE);
        ok=ok && page==Room::Lounge && index(ID_OUTPUT1)>=0;
        click(ID_TAB_GENERAL);
        for (int id:{IDOK,IDCANCEL,ID_HIDE,ID_POSITION})
            RemoveWindowSubclass(item(id),watchReset,2);
        ok=ok && tabResets==0;
        SendDlgItemMessageW(h,ID_POSITION,CB_SETCURSEL,1,0);
        command(ID_POSITION,CBN_SELCHANGE);
        ok=ok && value.corner;
        int resets=0;
        for (int id:{ID_AUTO,ID_CHANGE,ID_TAB_GENERAL,ID_POSITION,IDOK}) {
            if (!SetWindowSubclass(item(id),watchReset,2,reinterpret_cast<DWORD_PTR>(&resets))) ok=false;
        }
        bool center=value.center;
        for (int i=0;i<15;++i) click(ID_CENTER_MOUSE);
        ok=ok && page==Room::Other && value.center!=center;
        click(ID_MOVE);
        ok=ok && (IsWindowEnabled(item(ID_REMEMBER))!=FALSE)==value.move;
        click(ID_MOVE);
        ok=ok && (IsWindowEnabled(item(ID_REMEMBER))!=FALSE)==value.move;
        for (int id:{ID_AUTO,ID_CHANGE,ID_TAB_GENERAL,ID_POSITION,IDOK})
            RemoveWindowSubclass(item(id),watchReset,2);
        ok=ok && resets==0;
        DestroyWindow(h);
        return ok;
    }
};
