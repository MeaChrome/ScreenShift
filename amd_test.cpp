#include "amd.h"
#include <new>

// Simulate the read-only ADL calls, including allocation by the caller.
namespace {
struct Fake {
    int flags=4, result=0, closed=0;
    bool clone=false;
    amd::Alloc alloc=nullptr;
} fake;

int create(amd::Alloc alloc,int,void **c) {
    fake.alloc=alloc;
    *c=&fake;
    return 0;
}
int destroy(void *) { ++fake.closed; return 0; }
int adapters(void *,int index,int *count,amd::Adapter **out) {
    if (index!=-1) return -1;
    *count=2;
    auto p=new(fake.alloc(sizeof(amd::Adapter)*2)) amd::Adapter[2]{};
    p[0].index=8; p[1].index=3;
    p[0].present=p[1].present=1;
    strcpy_s(p[0].displayName,R"(\\.\DISPLAY2)");
    strcpy_s(p[1].displayName,R"(\\.\DISPLAY1)");
    *out=p;
    return 0;
}
int outputs(void *,int adapter,int *count,amd::Output **out,int force) {
    if (force || (adapter!=8 && adapter!=3)) return -1;
    *count=3;
    auto p=new(fake.alloc(sizeof(amd::Output)*3)) amd::Output[3]{};
    p[0].logicalAdapter=adapter; p[0].flags=fake.clone ? 3 : 1;
    p[1].logicalAdapter=adapter; p[1].logicalIndex=12; p[1].flags=3;
    p[2].logicalAdapter=42; p[2].flags=3;
    *out=p;
    return 0;
}
int state(void *,int adapter,int index,int *current,int *defaults,int *,int *) {
    if (index!=12) return -1;
    *current=adapter==3 ? fake.flags : 0;
    *defaults=4;
    return fake.result;
}
}

int main() {
    constexpr auto first=LR"(\\.\DISPLAY1)";
    if (amd::Snapshot({}).read(first)!=-1) return 1;
    {
        amd::Snapshot reader({create,destroy,adapters,outputs,state});
        if (reader.read(first)!=1 || reader.read(LR"(\\.\display2)")!=0) return 2;
        if (reader.read(LR"(\\.\DISPLAY3)")!=-1 || reader.read(L"")!=-1) return 3;
        for (int flags=0;flags<8;++flags) {
            fake.flags=flags;
            if (reader.read(first)!=(flags>=4)) return 4;
        }
        fake.clone=true;
        if (reader.read(first)!=-1) return 5;
        fake.clone=false; fake.result=-1;
        if (reader.read(first)!=-1) return 6;
    }
    return fake.closed==1 ? 0 : 7;
}
