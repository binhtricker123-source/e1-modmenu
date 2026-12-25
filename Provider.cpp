// Game-specific provider — anti-crash first:
//  * every pointer null-checked, Unity native ptr (+0x10) verified
//  * IsMe obfuscated-bool decoded with duplicate-pair validation;
//    on mismatch the object is skipped, never trusted
//  * coordinates finite-checked and clamped before any write
//  * entity scan throttled + capped; failures return 0, never throw
#include "Config.h"
#include "Il2Cpp.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <ctime>
struct Entity { Vec3 pos; float hp, hpMax; int kind; };
static bool DecodeObfFloat(void* obj,size_t off,float* out);
namespace {
constexpr uintptr_t kFindObjectsOfType = 0x54F97CC; // UnityEngine.Object
constexpr uintptr_t kGetTransform      = 0x54E9310; // UnityEngine.Component
constexpr uintptr_t kGetPosition       = 0x550934C; // UnityEngine.Transform
constexpr uintptr_t kSetPosition       = 0x5509460;
constexpr size_t    kIsMeOffset        = 0x50;      // PlayerCharacterCache.hkdmedoobnd
using FindFn  = void*(*)(void* type, void* method);
using GetTrFn = void*(*)(void* self, void* method);
using GetPosFn= Vec3 (*)(void* self, void* method);
using SetPosFn= void (*)(void* self, Vec3 v, void* method);
bool Alive(void* obj){ // UnityEngine.Object native pointer at +0x10
    return obj && *(void**)((char*)obj+0x10)!=nullptr;
}
uint32_t Ror(uint32_t v,int n){ return (v>>n)|(v<<(32-n)); }
bool DecodeIsMe(void* obj,bool* out){
    if(!obj||!out) return false;
    uint32_t w[6]; std::memcpy(w,(char*)obj+kIsMeOffset,sizeof w);
    uint32_t v1=Ror(w[0],16)^w[1], v2=Ror(w[2],16)^w[3];
    if(v1!=v2 || v1>1) return false;      // corrupted/foreign object: skip
    *out=(v1!=0); return true;
}
bool Finite(Vec3 p){
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)
        && std::fabs(p.x)<100000 && std::fabs(p.y)<100000 && std::fabs(p.z)<100000;
}
void* LocalTransform(void** outCache=nullptr){
    static void* cachedTr=nullptr; static void* cachedObj=nullptr;
    static std::time_t cachedAt=0;
    if(cachedTr && Alive(cachedTr) && std::time(nullptr)-cachedAt<5){
        if(outCache)*outCache=cachedObj; return cachedTr;
    }
    if(!Il2Cpp::Init()) return nullptr;
    void* klass=il2cpp_extra::ClassAny("CombatAnimal.CommonNetworking.Character","PlayerCharacterCache");
    void* type=il2cpp_extra::TypeObject(klass);
    if(!type) return nullptr;
    auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
    void* arr=find(type,nullptr);
    if(!arr) return nullptr;
    int64_t len=*(int64_t*)((char*)arr+0x18);
    if(len<0||len>512) return nullptr;
    auto getTr=(GetTrFn)Il2Cpp::AtRva(kGetTransform);
    for(int64_t i=0;i<len;i++){
        void* obj=*(void**)((char*)arr+0x20+i*8);
        if(!Alive(obj)) continue;
        bool isMe=false;
        if(!DecodeIsMe(obj,&isMe)||!isMe) continue;
        void* tr=getTr(obj,nullptr);
        if(Alive(tr)){ cachedTr=tr; cachedObj=obj; cachedAt=std::time(nullptr);
            if(outCache)*outCache=obj; return tr; }
    }
    return nullptr;
}
} // namespace
static int ScanClass(const char* ns,const char* name,int kind,Entity* out,int max,int count,Vec3 local){
    void* klass=il2cpp_extra::ClassAny(ns,name);
    void* type=il2cpp_extra::TypeObject(klass);
    if(!type) return count;
    auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
    void* arr=find(type,nullptr);
    if(!arr) return count;
    int64_t len=*(int64_t*)((char*)arr+0x18);
    if(len<0||len>512) return count;
    auto getTr=(GetTrFn)Il2Cpp::AtRva(kGetTransform);
    auto getPos=(GetPosFn)Il2Cpp::AtRva(kGetPosition);
    for(int64_t i=0;i<len && count<max;i++){
        void* obj=*(void**)((char*)arr+0x20+i*8);
        if(!Alive(obj)) continue;
        if(kind==0){ bool isMe=false; if(DecodeIsMe(obj,&isMe)&&isMe) continue; }
        void* tr=getTr(obj,nullptr);
        if(!Alive(tr)) continue;
        Vec3 p=getPos(tr,nullptr);
        if(!Finite(p)) continue;
        float dx=p.x-local.x, dy=p.y-local.y, dz=p.z-local.z;
        if(dx*dx+dy*dy+dz*dz<0.25f) continue; // self / duplicate
        out[count++]={p,0,0,kind};
    }
    return count;
}
extern "C" int EL_CollectEntities(Entity* out,int max,Vec3* localPos){
    static Entity cache[128]; static int cacheN=0; static Vec3 cacheLocal{0,0,0};
    static std::time_t cacheAt=0;
    if(out && max>0 && std::time(nullptr)-cacheAt<1 && cacheN>0){
        int n=cacheN<max?cacheN:max;
        std::memcpy(out,cache,n*sizeof(Entity));
        if(localPos)*localPos=cacheLocal;
        return n;
    }
    if(localPos) *localPos={0,0,0};
    void* tr=LocalTransform();
    if(!tr) return 0;
    auto getPos=(GetPosFn)Il2Cpp::AtRva(kGetPosition);
    Vec3 p=getPos(tr,nullptr);
    if(Finite(p)&&localPos) *localPos=p;
    if(!out||max<=0) return 0;
    int n=0;
    n=ScanClass("CombatAnimal.CommonNetworking.Character","PlayerCharacterCache",0,out,max,n,p);
    n=ScanClass("CombatAnimal.CommonNetworking.Character","NpcCharacterCache",1,out,max,n,p);
    n=ScanClass("CombatAnimal.CommonControllers.Characters","TownNPCCharacterCache",1,out,max,n,p);
    if(n>0){ std::memcpy(cache,out,(n<128?n:128)*sizeof(Entity));
        cacheN=n<128?n:128; cacheLocal=p; cacheAt=std::time(nullptr); }
    return n;
}
extern "C" bool EL_ProjectToScreen(Vec3 world,float* sx,float* sy,float* depth){
    if(!sx||!sy||!depth||!Il2Cpp::Init()) return false;
    using GetMainFn=void*(*)(void*);
    using W2SFn=Vec3(*)(void*,Vec3,void*);
    auto getMain=(GetMainFn)Il2Cpp::AtRva(0x54602C8);   // Camera.get_main
    auto w2s=(W2SFn)Il2Cpp::AtRva(0x545EFFC);           // Camera.WorldToScreenPoint
    void* cam=getMain(nullptr);
    if(!Alive(cam)) return false;
    Vec3 s=w2s(cam,world,nullptr);
    if(!Finite(s)) return false;
    *sx=s.x; *sy=s.y; *depth=s.z;
    return s.z>0;
}
extern "C" void EL_SetLocalPosition(Vec3 p){
    if(!Finite(p)) return;
    void* tr=LocalTransform();
    if(!tr) return;
    auto setPos=(SetPosFn)Il2Cpp::AtRva(kSetPosition);
    setPos(tr,p,nullptr);
}
extern "C" void EL_ApplyPlayerConfig(const ModConfig& c){
    if(c.godMode){
        // Verified on device 2026-12-25: find 774 ->
        // NetworkHealthController +0x78 = 774, +0x90 = 774 (current/max).
        void* type=il2cpp_extra::TypeObject(il2cpp_extra::ClassAny(
            "CombatAnimal.CommonNetworking.Health","NetworkHealthController"));
        Vec3 local{0,0,0}; EL_CollectEntities(nullptr,0,&local);
        if(type){
            auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
            void* arr=find(type,nullptr);
            if(arr){
                int64_t len=*(int64_t*)((char*)arr+0x18);
                auto getTr=(GetTrFn)Il2Cpp::AtRva(kGetTransform);
                auto getPos=(GetPosFn)Il2Cpp::AtRva(kGetPosition);
                void* best=nullptr; float bestD=1e18f;
                for(int64_t i=0;i<len&&len<=512;i++){
                    void* obj=*(void**)((char*)arr+0x20+i*8);
                    if(!Alive(obj)) continue;
                    float cur=0,mx=0;
                    if(!DecodeObfFloat(obj,0x78,&cur)) continue;
                    if(!DecodeObfFloat(obj,0x90,&mx)) continue;
                    if(mx<=50) continue; // skip mobs/sentinels
                    void* tr=getTr(obj,nullptr);
                    if(!Alive(tr)) continue;
                    Vec3 p=getPos(tr,nullptr); if(!Finite(p)) continue;
                    float dx=p.x-local.x,dy=p.y-local.y,dz=p.z-local.z;
                    float d=dx*dx+dy*dy+dz*dz;
                    if(d<bestD){bestD=d;best=obj;}
                }
                if(best && bestD<25.0f){
                    float mx=0;
                    if(DecodeObfFloat(best,0x90,&mx)&&mx>0){
                        using CtorFn=void(*)(void*,float,void*);
                        auto ctor=(CtorFn)Il2Cpp::AtRva(0x48E83A8); // OitEqlxBtT.ctor(float)
                        ctor((char*)best+0x78,mx,nullptr);
                    }
                }
            }
        }
    }
    if(c.fly){
        Vec3 p{0,0,0}; EL_CollectEntities(nullptr,0,&p);
        if(Finite(p)) EL_SetLocalPosition(p);
    }
}
// Diagnostic: decode obfuscated-float fields of every NetworkHealthController
// so the user can match them against the HP shown in game.
extern "C" int EL_DumpHealth(char* buf,int bufSize){
    if(!buf||bufSize<=0) return 0;
    buf[0]=0;
    auto fail=[&](const char* stage){
        return std::snprintf(buf,bufSize,"hp fail: %s",stage);
    };
    if(!Il2Cpp::Init()) return fail("il2cpp init");
    void* klass=il2cpp_extra::ClassAny("CombatAnimal.CommonNetworking.Health","NetworkHealthController");
    if(!klass) return fail("class not found");
    void* type=il2cpp_extra::TypeObject(klass);
    if(!type) return fail("type object null");
    auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
    void* arr=find(type,nullptr);
    if(!arr) return fail("FindObjectsOfType null");
    int64_t len=*(int64_t*)((char*)arr+0x18);
    if(len<0||len>512) return fail("bad array length");
    // Header first: a screenshot then shows found vs decoded even when
    // every field fails to decode. '?' marks a field whose duplicate
    // pair disagreed, instead of silently dropping the whole object.
    int written=std::snprintf(buf,bufSize,"found=%lld\n",(long long)len);
    const size_t offs[3]={0x78,0x90,0xD8};
    for(int64_t i=0;i<len;i++){
        void* obj=*(void**)((char*)arr+0x20+i*8);
        if(!Alive(obj)) continue;
        char fields[3][24];
        for(int k=0;k<3;k++){
            uint32_t w[6]; std::memcpy(w,(char*)obj+offs[k],sizeof w);
            uint32_t b1=Ror(w[0],16)^w[1], b2=Ror(w[2],16)^w[3];
            float v=0; std::memcpy(&v,&b1,4);
            if(b1==b2&&std::isfinite(v))
                std::snprintf(fields[k],sizeof fields[k],"%.1f",v);
            else
                std::snprintf(fields[k],sizeof fields[k],"?%08x/%08x",b1,b2);
        }
        int n=std::snprintf(buf+written,bufSize-written,
            "#%lld %s %s %s\n",(long long)i,fields[0],fields[1],fields[2]);
        if(n<=0) break;
        written+=n; if(written>=bufSize-1) break;
    }
    return written;
}

// --- Diagnostics toolkit: read real values instead of guessing offsets ---
static bool DecodeObfFloat(void* obj,size_t off,float* out){
    uint32_t w[6]; std::memcpy(w,(char*)obj+off,sizeof w);
    uint32_t b1=Ror(w[0],16)^w[1], b2=Ror(w[2],16)^w[3];
    if(b1!=b2) return false;
    float v; std::memcpy(&v,&b1,4);
    if(!std::isfinite(v)) return false;
    *out=v; return true;
}
extern "C" int EL_DumpHealthPage(char* buf,int bufSize,int start){
    if(!buf||bufSize<=0||!Il2Cpp::Init()) return 0;
    void* klass=il2cpp_extra::ClassAny("CombatAnimal.CommonNetworking.Health","NetworkHealthController");
    void* type=il2cpp_extra::TypeObject(klass);
    if(!type) return std::snprintf(buf,bufSize,"hp fail: type");
    auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
    void* arr=find(type,nullptr);
    if(!arr) return std::snprintf(buf,bufSize,"hp fail: find");
    int64_t len=*(int64_t*)((char*)arr+0x18);
    if(len<0||len>512) return std::snprintf(buf,bufSize,"hp fail: len");
    int written=std::snprintf(buf,bufSize,"found=%lld from=%d\n",(long long)len,start);
    const size_t offs[3]={0x78,0x90,0xD8};
    for(int64_t i=start;i<len && i<start+10;i++){
        void* obj=*(void**)((char*)arr+0x20+i*8);
        if(!Alive(obj)) continue;
        float v[3]={0,0,0};
        for(int k=0;k<3;k++) DecodeObfFloat(obj,offs[k],&v[k]);
        int n=std::snprintf(buf+written,bufSize-written,"#%lld %.1f %.1f %.1f\n",
            (long long)i,v[0],v[1],v[2]);
        if(n<=0) break; written+=n; if(written>=bufSize-1) break;
    }
    return written;
}
// find <value>: search obfuscated-float fields of all health controllers
// and local player cache for an exact value (e.g. find 774).
extern "C" int EL_FindValue(char* buf,int bufSize,float target){
    if(!buf||bufSize<=0||!Il2Cpp::Init()) return 0;
    int written=std::snprintf(buf,bufSize,"find %.1f\n",target);
    struct Cls{const char* ns; const char* name;};
    const Cls classes[]={
        {"CombatAnimal.CommonNetworking.Health","NetworkHealthController"},
        {"CombatAnimal.CommonNetworking.Character","PlayerCharacterCache"},
        {"CombatAnimal.CommonNetworking.Character","NpcCharacterCache"},
    };
    auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
    for(auto c: classes){
        void* type=il2cpp_extra::TypeObject(il2cpp_extra::ClassAny(c.ns,c.name));
        if(!type) continue;
        void* arr=find(type,nullptr); if(!arr) continue;
        int64_t len=*(int64_t*)((char*)arr+0x18);
        if(len<0||len>512) continue;
        for(int64_t i=0;i<len;i++){
            void* obj=*(void**)((char*)arr+0x20+i*8);
            if(!Alive(obj)) continue;
            for(size_t off=0x20;off<=0xF0;off+=8){
                float v; if(!DecodeObfFloat(obj,off,&v)) continue;
                if(std::fabs(v-target)<0.6f){
                    int n=std::snprintf(buf+written,bufSize-written,
                        "%s #%lld +0x%zx = %.1f\n",c.name,(long long)i,off,v);
                    if(n<=0) return written;
                    written+=n; if(written>=bufSize-64) return written;
                }
            }
        }
    }
    if(written<20) written+=std::snprintf(buf+written,bufSize-written,"no match\n");
    return written;
}

extern "C" bool EL_ScreenSize(int* w,int* h){
    if(!w||!h||!Il2Cpp::Init()) return false;
    using GetIntFn=int(*)(void*);
    auto gw=(GetIntFn)Il2Cpp::AtRva(0x54760CC); // Screen.get_width
    auto gh=(GetIntFn)Il2Cpp::AtRva(0x547610C); // Screen.get_height
    *w=gw(nullptr); *h=gh(nullptr);
    return *w>0&&*h>0;
}
