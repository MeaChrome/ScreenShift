#pragma once
#include "appearance.h"

class ProfileEditor {
    HWND h{}, edit{};
    Appearance theme;
    std::wstring name() const {
        wchar_t input[21]{};
        GetWindowTextW(edit,input,21);
        std::wstring s=input;
        auto first=s.find_first_not_of(L" \t\r\n");
        if (first==s.npos) return {};
        return s.substr(first,s.find_last_not_of(L" \t\r\n")-first+1);
    }
    void command(int id,int event) {
        if (id==ID_INPUT) {
            if (event==EN_CHANGE) {
                EnableWindow(GetDlgItem(h,IDOK),!name().empty());
                auto count=std::to_wstring(GetWindowTextLengthW(edit))+L" / 20";
                SetDlgItemTextW(h,ID_COUNT,count.c_str());
            }
            if (event==EN_SETFOCUS || event==EN_KILLFOCUS) InvalidateRect(h,nullptr,TRUE);
            return;
        }
        if (id==ID_ICON_MONITOR || id==ID_ICON_TV) {
            tv=id==ID_ICON_TV;
            CheckRadioButton(h,ID_ICON_MONITOR,ID_ICON_TV,id);
            return;
        }
        if (id==IDOK) {
            auto s=name();
            if (!s.empty()) {value=s;EndDialog(h,IDOK);}
            return;
        }
        if (id==IDCANCEL) {EndDialog(h,IDCANCEL);return;}
    }
    static INT_PTR CALLBACK procedure(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<ProfileEditor*>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (msg==WM_INITDIALOG) {
            self=reinterpret_cast<ProfileEditor*>(lp);
            SetWindowLongPtrW(dialog,DWLP_USER,lp);
            self->h=dialog;
            self->edit=GetDlgItem(dialog,ID_INPUT);
            SetWindowTextW(dialog,i18n::rename());
            SetDlgItemTextW(dialog,ID_TITLE,i18n::profileName());
            SetDlgItemTextW(dialog,IDCANCEL,i18n::cancel());
            SetDlgItemTextW(dialog,IDOK,i18n::save());
            SendMessageW(self->edit,EM_SETLIMITTEXT,20,0);
            SetWindowTextW(self->edit,self->value.c_str());
            if (HWND owner=GetWindow(dialog,GW_OWNER); IsWindowVisible(owner)) {
                RECT r{},o{};
                GetWindowRect(owner,&o);
                GetWindowRect(dialog,&r);
                SetWindowPos(dialog,nullptr,(o.left+o.right-r.right+r.left)/2,
                    (o.top+o.bottom-r.bottom+r.top)/2,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
            }
            CheckRadioButton(dialog,ID_ICON_MONITOR,ID_ICON_TV,self->tv ? ID_ICON_TV : ID_ICON_MONITOR);
            self->theme.install(dialog);
            SetFocus(self->edit);
            SendMessageW(self->edit,EM_SETSEL,0,-1);
            return FALSE;
        }
        if (!self) return FALSE;
        switch(msg) {
        case WM_ERASEBKGND:
            self->theme.canvas(dialog,(HDC)wp);
            SetWindowLongPtrW(dialog,DWLP_MSGRESULT,TRUE);
            return TRUE;
        case WM_CTLCOLORDLG: case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT:
            return self->theme.colors(msg,(HDC)wp,(HWND)lp);
        case WM_COMMAND: self->command(LOWORD(wp),HIWORD(wp)); return TRUE;
        case WM_CLOSE: EndDialog(dialog,IDCANCEL); return TRUE;
        case WM_SETTINGCHANGE: case WM_THEMECHANGED: case WM_SYSCOLORCHANGE:
        case WM_DWMCOLORIZATIONCOLORCHANGED: case WM_DWMCOMPOSITIONCHANGED:
            self->theme.apply(dialog,Appearance::preferred(),msg==WM_DWMCOMPOSITIONCHANGED); break;
        }
        return FALSE;
    }
public:
    const Appearance &appearance() const { return theme; }
    std::wstring value;
    bool tv;
    explicit ProfileEditor(const std::wstring &initial,bool television=false) : value(initial),tv(television) {}
    bool open(HWND owner) {
        return DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(ID_EDITOR),owner,procedure,(LPARAM)this)==IDOK;
    }
    HWND preview(HWND owner) {
        return CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(ID_EDITOR),owner,procedure,(LPARAM)this);
    }
    bool check(HWND owner) {
        if (!preview(owner)) return false;
        SendDlgItemMessageW(h,ID_ICON_TV,BM_CLICK,0,0);
        if (!tv || !IsDlgButtonChecked(h,ID_ICON_TV)) return false;
        DWORD start=0,end=0;
        SendMessageW(edit,EM_GETSEL,(WPARAM)&start,(LPARAM)&end);
        bool ok=start==0 && end==value.size() && name()==value;
        ok=ok && !(GetWindowLongPtrW(h,GWL_STYLE)&(WS_BORDER|WS_DLGFRAME))
              && !(GetWindowLongPtrW(h,GWL_EXSTYLE)&(WS_EX_DLGMODALFRAME|WS_EX_CLIENTEDGE))
              && !(GetWindowLongPtrW(edit,GWL_STYLE)&WS_BORDER)
              && !(GetWindowLongPtrW(edit,GWL_EXSTYLE)&WS_EX_CLIENTEDGE);
        SendMessageW(edit,EM_REPLACESEL,TRUE,(LPARAM)L"  Küche  ");
        ok=ok && name()==L"Küche" && IsWindowEnabled(GetDlgItem(h,IDOK));
        SetWindowTextW(edit,L"   ");
        ok=ok && name().empty() && !IsWindowEnabled(GetDlgItem(h,IDOK));
        SendMessageW(edit,EM_SETSEL,0,-1);
        SendMessageW(edit,EM_REPLACESEL,TRUE,(LPARAM)L"123456789012345678901");
        wchar_t count[16]{};
        GetDlgItemTextW(h,ID_COUNT,count,16);
        ok=ok && name().size()==20 && !wcscmp(count,L"20 / 20") && IsWindowEnabled(GetDlgItem(h,IDOK));
        DestroyWindow(h);
        return ok;
    }
};
