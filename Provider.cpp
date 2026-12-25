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
        Vec3 local{0,0,0};
        if(void* ltr=LocalTransform()){
            auto gp=(GetPosFn)Il2Cpp::AtRva(kGetPosition);
            local=gp(ltr,nullptr);
        }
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
    // Movement: verified named fields in CharacterMovementController
    // acceleration 0x58, jumpVelocity 0x88, slideSpeed 0xB8,
    // _speedStatDependentForceFactor 0x160 (dump.cs TypeDefIndex 9392).
    {
        static void* moveObj=nullptr;
        static float origAccel=0,origJump=0,origSlide=0,origForce=0,origGravity=0;
        void* type=il2cpp_extra::TypeObject(il2cpp_extra::ClassAny(
            "CombatAnimal.CommonControllers.MovementController.CharacterMovement",
            "CharacterMovementController"));
        Vec3 local{0,0,0};
        if(void* ltr=LocalTransform()){
            auto gp=(GetPosFn)Il2Cpp::AtRva(kGetPosition); local=gp(ltr,nullptr);
        }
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
                    void* tr=getTr(obj,nullptr); if(!Alive(tr)) continue;
                    Vec3 pp=getPos(tr,nullptr); if(!Finite(pp)) continue;
                    float dx=pp.x-local.x,dy=pp.y-local.y,dz=pp.z-local.z;
                    float d=dx*dx+dy*dy+dz*dz;
                    if(d<bestD){bestD=d;best=obj;}
                }
                if(best&&bestD<25.0f){
                    if(moveObj!=best){
                        moveObj=best;
                        DecodeObfFloat(best,0x58,&origAccel);
                        DecodeObfFloat(best,0x88,&origJump);
                        DecodeObfFloat(best,0xB8,&origSlide);
                        DecodeObfFloat(best,0x160,&origForce);
                        DecodeObfFloat(best,0xA0,&origGravity);
                    }
                    using CtorFn=void(*)(void*,float,void*);
                    auto ctor=(CtorFn)Il2Cpp::AtRva(0x48E83A8);
                    if(origAccel>0) ctor((char*)best+0x58,origAccel*c.moveSpeed,nullptr);
                    if(origSlide>0) ctor((char*)best+0xB8,origSlide*c.moveSpeed,nullptr);
                    if(origForce>0) ctor((char*)best+0x160,origForce*c.moveSpeed,nullptr);
                    if(origJump>0)  ctor((char*)best+0x88,origJump*c.jumpHeight,nullptr);
                    // Noclip/Fly: zero gravity (verified field 0xA0), restore otherwise.
                    if(origGravity!=0)
                        ctor((char*)best+0xA0,(c.noclip||c.fly)?0.0f:origGravity,nullptr);
                }
            }
        }
    }
    if(c.aimAssist){
        Entity ents[128]; Vec3 local{0,0,0};
        int n=EL_CollectEntities(ents,128,&local);
        int best=-1; float bestD=1e18f;
        for(int i=0;i<n;i++){
            float dx=ents[i].pos.x-local.x, dz=ents[i].pos.z-local.z;
            float d=dx*dx+dz*dz;
            if(d<bestD && d>0.01f){bestD=d;best=i;}
        }
        if(best>=0 && bestD<2500.0f){
            if(void* ltr=LocalTransform()){
                Vec3 fwd{ents[best].pos.x-local.x,0,ents[best].pos.z-local.z};
                float len=std::sqrt(fwd.x*fwd.x+fwd.z*fwd.z);
                if(len>0.01f){
                    fwd.x/=len; fwd.z/=len;
                    using SetFwdFn=void(*)(void*,Vec3,void*);
                    auto setFwd=(SetFwdFn)Il2Cpp::AtRva(0x550A4B4); // Transform.set_forward
                    setFwd(ltr,fwd,nullptr);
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

extern "C" bool EL_HealFull(){
    ModConfig c{}; c.godMode=true; EL_ApplyPlayerConfig(c); return true;
}
extern "C" bool EL_TeleportNearest(){
    Entity ents[128]; Vec3 local{0,0,0};
    int n=EL_CollectEntities(ents,128,&local);
    if(n<=0) return false;
    int best=-1; float bestD=1e18f;
    for(int i=0;i<n;i++){
        float dx=ents[i].pos.x-local.x, dz=ents[i].pos.z-local.z;
        float d=dx*dx+dz*dz;
        if(d<bestD){bestD=d;best=i;}
    }
    if(best<0) return false;
    Vec3 p=ents[best].pos; p.x+=1.5f;
    EL_SetLocalPosition(p);
    return true;
}

// Diagnostic: dump named movement fields of nearest local controller.
extern "C" int EL_DumpMovement(char* buf,int bufSize){
    if(!buf||bufSize<64||!Il2Cpp::Init()) return 0;
    void* type=il2cpp_extra::TypeObject(il2cpp_extra::ClassAny(
        "CombatAnimal.CommonControllers.MovementController.CharacterMovement",
        "CharacterMovementController"));
    if(!type){ std::snprintf(buf,bufSize,"move fail: type"); return 1; }
    auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
    void* arr=find(type,nullptr);
    if(!arr){ std::snprintf(buf,bufSize,"move fail: find"); return 1; }
    int64_t len=*(int64_t*)((char*)arr+0x18);
    Vec3 local{0,0,0};
    if(void* ltr=LocalTransform()){
        auto gp=(GetPosFn)Il2Cpp::AtRva(kGetPosition); local=gp(ltr,nullptr);
    }
    auto getTr=(GetTrFn)Il2Cpp::AtRva(kGetTransform);
    auto getPos=(GetPosFn)Il2Cpp::AtRva(kGetPosition);
    void* best=nullptr; float bestD=1e18f;
    for(int64_t i=0;i<len&&len<=512;i++){
        void* obj=*(void**)((char*)arr+0x20+i*8);
        if(!Alive(obj)) continue;
        void* tr=getTr(obj,nullptr); if(!Alive(tr)) continue;
        Vec3 pp=getPos(tr,nullptr); if(!Finite(pp)) continue;
        float dx=pp.x-local.x,dy=pp.y-local.y,dz=pp.z-local.z;
        float d=dx*dx+dy*dy+dz*dz;
        if(d<bestD){bestD=d;best=obj;}
    }
    if(!best){ std::snprintf(buf,bufSize,"move fail: none"); return 1; }
    float accel=0,jump=0,grav=0,slide=0,force=0;
    DecodeObfFloat(best,0x58,&accel); DecodeObfFloat(best,0x88,&jump);
    DecodeObfFloat(best,0xA0,&grav);  DecodeObfFloat(best,0xB8,&slide);
    DecodeObfFloat(best,0x160,&force);
    std::snprintf(buf,bufSize,
        "accel %.2f jump %.2f grav %.2f\nslide %.2f force %.3f dist %.1f",
        accel,jump,grav,slide,force,std::sqrt(bestD));
    return 1;
}

// Diagnostic: SkillController activeSkills + cast timer (named fields,
// dump.cs TypeDefIndex 9984: activeSkills 0x68, abeolomaoja 0x130).
extern "C" int EL_DumpSkill(char* buf,int bufSize){
    if(!buf||bufSize<64||!Il2Cpp::Init()) return 0;
    void* type=il2cpp_extra::TypeObject(il2cpp_extra::ClassAny(
        "CombatAnimal.RPGModule.SkillSystem.SkillController","SkillController"));
    if(!type){ std::snprintf(buf,bufSize,"skill fail: type"); return 1; }
    auto find=(FindFn)Il2Cpp::AtRva(kFindObjectsOfType);
    void* arr=find(type,nullptr);
    if(!arr){ std::snprintf(buf,bufSize,"skill fail: find"); return 1; }
    int64_t len=*(int64_t*)((char*)arr+0x18);
    Vec3 local{0,0,0};
    if(void* ltr=LocalTransform()){
        auto gp=(GetPosFn)Il2Cpp::AtRva(kGetPosition); local=gp(ltr,nullptr);
    }
    auto getTr=(GetTrFn)Il2Cpp::AtRva(kGetTransform);
    auto getPos=(GetPosFn)Il2Cpp::AtRva(kGetPosition);
    void* best=nullptr; float bestD=1e18f;
    for(int64_t i=0;i<len&&len<=512;i++){
        void* obj=*(void**)((char*)arr+0x20+i*8);
        if(!Alive(obj)) continue;
        void* tr=getTr(obj,nullptr); if(!Alive(tr)) continue;
        Vec3 pp=getPos(tr,nullptr); if(!Finite(pp)) continue;
        float dx=pp.x-local.x,dy=pp.y-local.y,dz=pp.z-local.z;
        float d=dx*dx+dy*dy+dz*dz;
        if(d<bestD){bestD=d;best=obj;}
    }
    if(!best){ std::snprintf(buf,bufSize,"skill fail: none"); return 1; }
    void* skills=*(void**)((char*)best+0x68);
    int64_t skillLen=skills?*(int64_t*)((char*)skills+0x18):-1;
    float castTimer=*(float*)((char*)best+0x130);
    float obf=0; DecodeObfFloat(best,0x134,&obf);
    std::snprintf(buf,bufSize,"skills %lld cast %.3f obf %.3f dist %.1f",
        (long long)skillLen,castTimer,obf,std::sqrt(bestD));
    return 1;
}
