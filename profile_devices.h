#pragma once
#include "devices.h"
#include "language.h"
#include <windows.h>
#include <algorithm>
#include <type_traits>

namespace profiles {
using std::wstring;
struct Device {
    wstring id, name;
    bool matches(const wstring &candidate) const {
        return !id.empty() && _wcsicmp(id.c_str(),candidate.c_str())==0;
    }
};
struct Pair {
    Device monitor, sound;
    VideoMode mode;
    int hdr=0; // 0 keep, 1 off, 2 on
    bool tv=false;
    wstring name;
};
struct Mapping {
    Pair office, lounge;
    bool move=true, follow=true, remember=true, center=true, trayStart=false, english=false, corner=false;
    Mapping() { lounge.tv=true; }
    Pair &forRoom(Room room) { return room==Room::Office ? office : lounge; }
    wstring label(Room room) const {
        auto &name=forRoom(room).name;
        if (!name.empty()) return name;
        return room==Room::Office ? i18n::office() : i18n::lounge();
    }
    const Pair &forRoom(Room room) const { return room==Room::Office ? office : lounge; }
    bool duplicate() const { return office.monitor.matches(lounge.monitor.id); }
    Display resolve(Room room,const std::vector<Display> &list) const {
        const auto &monitor=forRoom(room).monitor;
        for (const auto &d:list) if (monitor.matches(d.path)) {
            auto selected=d;
            selected.room=room;
            return selected;
        }
        return {};
    }
    // A single registry value commits all four selections together. Prefixes
    // represent empty fields without terminating the REG_MULTI_SZ early.
    static constexpr wchar_t key[]=L"screenShiftProfiles";
    std::vector<wchar_t> encode() const {
        std::vector<wchar_t> data;
        auto put=[&](const wstring &s) {
            data.push_back(L'=');
            data.insert(data.end(),s.begin(),s.end());
            data.push_back(0);
        };
        put(L"2");
        for (auto device:{&office.monitor,&office.sound,&lounge.monitor,&lounge.sound}) {
            put(device->id);
            put(device->name);
        }
        for (auto p:{&office,&lounge}) {
            put(p->name);
            for (int n:{p->mode.width,p->mode.height,p->mode.hz,p->hdr,int(p->tv)}) put(std::to_wstring(n));
        }
        for (bool b:{move,follow,remember,center,trayStart,english,corner}) put(b ? L"1" : L"0");
        data.push_back(0);
        return data;
    }
    static Mapping decode(const std::vector<wchar_t> &data) {
        auto cursor=data.begin();
        auto take=[&](wstring &value) {
            if (cursor==data.end() || *cursor++!=L'=') return false;
            auto stop=std::find(cursor,data.end(),wchar_t(0));
            if (stop==data.end()) return false;
            value.assign(cursor,stop);
            cursor=stop+1;
            return true;
        };
        wstring version;
        Mapping result;
        if (!take(version) || (version!=L"1" && version!=L"2")) return {};
        for (auto device:{&result.office.monitor,&result.office.sound,&result.lounge.monitor,&result.lounge.sound})
            if (!take(device->id) || !take(device->name)) return {};
        if (version==L"2") {
            auto number=[&](auto &v,int max) {
                wstring s;
                if (!take(s) || s.empty() || s.size()>6 || s.find_first_not_of(L"0123456789")!=s.npos) return false;
                int n=_wtoi(s.c_str());
                if (n>max) return false;
                v=static_cast<std::remove_reference_t<decltype(v)>>(n);
                return true;
            };
            for (auto p:{&result.office,&result.lounge}) {
                if (!take(p->name) || p->name.size()>20 || !number(p->mode.width,65535) ||
                    !number(p->mode.height,65535) || !number(p->mode.hz,10000) ||
                    !number(p->hdr,2) || !number(p->tv,1) || (!p->mode.width)!=(!p->mode.height)) return {};
            }
            for (auto flag:{&result.move,&result.follow,&result.remember,&result.center,&result.trayStart,&result.english,&result.corner})
                if (!number(*flag,1)) return {};
        }
        if (cursor==data.end() || *cursor || result.duplicate()) return {};
        return result;
    }
    bool save(PCWSTR prefs) const {
        if (duplicate()) return false;
        auto data=encode();
        return RegSetKeyValueW(HKEY_CURRENT_USER,prefs,key,REG_MULTI_SZ,data.data(),
                               DWORD(data.size()*sizeof(wchar_t)))==ERROR_SUCCESS;
    }
    static Mapping load(PCWSTR prefs, PCWSTR entry=key) {
        DWORD bytes=0;
        if (RegGetValueW(HKEY_CURRENT_USER,prefs,entry,RRF_RT_REG_MULTI_SZ,nullptr,nullptr,&bytes) ||
            bytes==0 || bytes>65536 || bytes%sizeof(wchar_t)) return {};
        std::vector<wchar_t> data(bytes/sizeof(wchar_t));
        if (RegGetValueW(HKEY_CURRENT_USER,prefs,entry,RRF_RT_REG_MULTI_SZ,nullptr,data.data(),&bytes)) return {};
        return decode(data);
    }
};
inline wstring displayName(const Display &d) {
    return d.name.empty() ? d.gdi : d.name;
}
} // namespace profiles
