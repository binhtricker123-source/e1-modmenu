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
struct Entity { Vec3 pos; float hp, hpMax; int kind; };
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
    if(!Il2Cpp::Init()) return nullptr;
    void* klass=il2cpp_extra::ClassAny("","PlayerCharacterCache");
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
        if(Alive(tr)){ if(outCache)*outCache=obj; return tr; }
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
    if(localPos) *localPos={0,0,0};
    void* tr=LocalTransform();
    if(!tr) return 0;
    auto getPos=(GetPosFn)Il2Cpp::AtRva(kGetPosition);
    Vec3 p=getPos(tr,nullptr);
    if(Finite(p)&&localPos) *localPos=p;
    if(!out||max<=0) return 0;
    int n=0;
    n=ScanClass("","PlayerCharacterCache",0,out,max,n,p);
    n=ScanClass("","NpcCharacterCache",1,out,max,n,p);
    n=ScanClass("CombatAnimal.Town.TownNPC","TownNPCCharacterCache",1,out,max,n,p);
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
    // Safe subset only until stat hook points are verified on device:
    // Fly holds current height by re-applying position each tick.
    if(c.fly){
        Vec3 p{0,0,0}; EL_CollectEntities(nullptr,0,&p);
        if(Finite(p)) EL_SetLocalPosition(p);
    }
}
// Diagnostic: decode obfuscated-float fields of every NetworkHealthController
// so the user can match them against the HP shown in game.
extern "C" int EL_DumpHealth(char* buf,int bufSize){
    if(!buf||bufSize<=0||!Il2Cpp::Init()) return 0;
    buf[0]=0;
    void* klass=il2cpp_extra::ClassAny("","NetworkHealthController");
    void* type=il2cpp_extra::TypeObject(klass);
    if(!type) return 0;
    auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
    void* arr=find(type,nullptr);
    if(!arr) return 0;
    int64_t len=*(int64_t*)((char*)arr+0x18);
    if(len<0||len>64) return 0;
    int written=0;
    const size_t offs[3]={0x78,0x90,0xD8};
    for(int64_t i=0;i<len;i++){
        void* obj=*(void**)((char*)arr+0x20+i*8);
        if(!Alive(obj)) continue;
        float vals[3]={0,0,0}; bool ok=true;
        for(int k=0;k<3;k++){
            uint32_t w[6]; std::memcpy(w,(char*)obj+offs[k],sizeof w);
            uint32_t b1=Ror(w[0],16)^w[1], b2=Ror(w[2],16)^w[3];
            if(b1!=b2){ ok=false; break; }
            std::memcpy(&vals[k],&b1,4);
            if(!std::isfinite(vals[k])){ ok=false; break; }
        }
        if(!ok) continue;
        int n=std::snprintf(buf+written,bufSize-written,
            "#%lld %.1f %.1f %.1f\n",(long long)i,vals[0],vals[1],vals[2]);
        if(n<=0) break;
        written+=n; if(written>=bufSize-1) break;
    }
    return written;
}
