#pragma once
#include <windows.h>
#include <cstdlib>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>

// Windows ABI subset from GPUOpen-LibrariesAndSDKs/display-library,
// include/adl_structures.h and adl_defines.h. No ADL redistributable needed.
namespace amd {
struct Adapter {
    int size, index;
    char udid[256];
    int bus, device, function, vendor;
    char name[256], displayName[256];
    int present, exists;
    char driver[256], driverExt[256], pnp[256];
    int osIndex;
};
struct Output {
    int logicalIndex, physicalIndex, logicalAdapter, physicalAdapter, controller;
    char name[256], manufacturer[256];
    int type, outputType, connector, mask, flags;
};
static_assert(sizeof(Adapter)==1572 && offsetof(Adapter,displayName)==536);
static_assert(sizeof(Output)==552 && offsetof(Output,flags)==548);

using Context=void *;
using Alloc=void *(__stdcall *)(int);
inline void * __stdcall allocate(int bytes) { return bytes>0 ? std::malloc(bytes) : nullptr; }

struct Api {
    int (*create)(Alloc,int,Context *);
    int (*destroy)(Context);
    int (*adapters)(Context,int,int *,Adapter **);
    int (*outputs)(Context,int,int *,Output **,int);
    int (*state)(Context,int,int,int *,int *,int *,int *);
};

struct Library {
    HMODULE dll=LoadLibraryExW(L"atiadlxx.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    template<class T> T get(const char *name) const {
        return dll ? reinterpret_cast<T>(GetProcAddress(dll,name)) : nullptr;
    }
    Api api{
        get<decltype(Api::create)>("ADL2_Main_Control_Create"),
        get<decltype(Api::destroy)>("ADL2_Main_Control_Destroy"),
        get<decltype(Api::adapters)>("ADL2_Adapter_AdapterInfoX3_Get"),
        get<decltype(Api::outputs)>("ADL2_Display_DisplayInfo_Get"),
        get<decltype(Api::state)>("ADL2_Display_FreeSyncState_Get")
    };
    ~Library() { if (dll) FreeLibrary(dll); }
};

inline const Api &driver() {
    static const Library lib;
    return lib.api;
}

// One snapshot per Windows display enumeration, shared by all Radeon outputs.
// Recreate the ADL context after topology changes to avoid stale adapter IDs.
class Snapshot {
    Api api;
    Context ctx=nullptr;
    int count=0;
    std::unique_ptr<Adapter[],decltype(&std::free)> list{nullptr,std::free};
public:
    explicit Snapshot(const Api &functions):api(functions) {
        if (!api.create || !api.destroy || !api.adapters || !api.outputs || !api.state) return;
        Context c=nullptr;
        if (api.create(allocate,1,&c)!=0 || !c) return;
        ctx=c;
        Adapter *data=nullptr;
        const int rc=api.adapters(ctx,-1,&count,&data);
        list.reset(data);
        if (rc || !list || count<0 || count>1024) count=0;
    }
    ~Snapshot() { list.reset(); if (ctx) api.destroy(ctx); }
    int read(const std::wstring &gdi) const {
        char name[64]{};
        if (!count || gdi.empty() || !WideCharToMultiByte(CP_ACP,0,gdi.c_str(),-1,name,sizeof(name),nullptr,nullptr)) return -1;
        int adapter=-1;
        for (int i=0;i<count;++i) {
            const auto &a=list[i];
            if (!a.present || _strnicmp(name,a.displayName,sizeof(name))) continue;
            if (adapter!=-1 || a.index<0) return -1;
            adapter=a.index;
        }
        if (adapter<0) return -1;
        Output *data=nullptr;
        int n=0;
        const int rc=api.outputs(ctx,adapter,&n,&data,0);
        std::unique_ptr<Output[],decltype(&std::free)> outputs(data,std::free);
        if (rc || !outputs || n<=0 || n>1024) return -1;
        constexpr int connectedAndMapped=0x1|0x2;
        int display=-1;
        for (int i=0;i<n;++i) {
            const auto &d=outputs[i];
            if (d.logicalAdapter!=adapter || (d.flags & connectedAndMapped)!=connectedAndMapped) continue;
            if (display!=-1 || d.logicalIndex<0) return -1;
            display=d.logicalIndex;
        }
        if (display<0) return -1;
        int current=-1, defaults=0, low=0, high=0;
        if (api.state(ctx,adapter,display,&current,&defaults,&low,&high) || current<0) return -1;
        // ADL_FREESYNC_USECASE_GAMING. Static screen and video have separate bits.
        return (current & 0x4)!=0;
    }
};
}
