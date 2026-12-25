#include "Hooks.h"
#include "Config.h"
#include "Il2Cpp.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
ModConfig g_cfg;
static Vec3 g_saved{0,0,0}; static bool g_hasSaved=false;
// Entity snapshot filled by the game-specific provider (see README):
// local player transform + nearby entities for ESP/Radar/Combat.
struct Entity { Vec3 pos; float hp, hpMax; int kind; }; // 0 player 1 mob 2 chest
extern "C" int EL_CollectEntities(Entity* out,int max,Vec3* localPos);
extern "C" void EL_SetLocalPosition(Vec3 p);
extern "C" void EL_ApplyPlayerConfig(const ModConfig& c);
extern "C" int EL_DumpHealth(char* buf,int bufSize);
extern "C" int EL_DumpHealthPage(char* buf,int bufSize,int start);
extern "C" int EL_FindValue(char* buf,int bufSize,float target);
extern "C" bool EL_HealFull();
extern "C" bool EL_TeleportNearest();
extern "C" int EL_DumpMovement(char* buf,int bufSize);
extern "C" int EL_DumpSkill(char* buf,int bufSize);
bool hooks::Install(){ return Il2Cpp::Init(); }
void hooks::Tick(){ EL_ApplyPlayerConfig(g_cfg); }
void hooks::Teleport(float x,float y,float z){ EL_SetLocalPosition({x,y,z}); }
void hooks::SavePosition(){
    Entity buf[1]; Vec3 local{0,0,0};
    if(EL_CollectEntities(buf,0,&local)>=0){ g_saved=local; g_hasSaved=true; }
}
void hooks::LoadPosition(){ if(g_hasSaved) EL_SetLocalPosition(g_saved); }
const char* hooks::ConsoleExec(const char* line){
    static char reply[1024]; // hp list must not truncate at 256
    char cmd[64]={0}; float a=0,b=0,c=0;
    if(std::sscanf(line,"%63s %f %f %f",cmd,&a,&b,&c)>=1){
        if(!std::strcmp(cmd,"tp")){ Teleport(a,b,c); std::snprintf(reply,sizeof reply,"tp %.1f %.1f %.1f",a,b,c); return reply; }
        if(!std::strcmp(cmd,"speed")){ g_cfg.moveSpeed=a; std::snprintf(reply,sizeof reply,"moveSpeed=%.2f",a); return reply; }
        if(!std::strcmp(cmd,"dmg")){ g_cfg.damageMul=a; std::snprintf(reply,sizeof reply,"damageMul=%.2f",a); return reply; }
        if(!std::strcmp(cmd,"god")){ g_cfg.godMode=!g_cfg.godMode; std::snprintf(reply,sizeof reply,"god=%d",g_cfg.godMode); return reply; }
        if(!std::strcmp(cmd,"esp")){ g_cfg.espPlayer=!g_cfg.espPlayer; std::snprintf(reply,sizeof reply,"esp=%d",g_cfg.espPlayer); return reply; }
        if(!std::strcmp(cmd,"hp")){
            static char buf[1024];
            int n=EL_DumpHealthPage(buf,sizeof buf,(int)a);
            std::snprintf(reply,sizeof reply,"%s",n>0?buf:"no health controller");
            return reply;
        }
        if(!std::strcmp(cmd,"find")){
            static char buf[1024];
            int n=EL_FindValue(buf,sizeof buf,a);
            std::snprintf(reply,sizeof reply,"%s",n>0?buf:"find fail");
            return reply;
        }
        if(!std::strcmp(cmd,"heal")){
            std::snprintf(reply,sizeof reply,"%s",EL_HealFull()?"healed":"heal fail");
            return reply;
        }
        if(!std::strcmp(cmd,"tpnear")){
            std::snprintf(reply,sizeof reply,"%s",EL_TeleportNearest()?"tp nearest ok":"no entity");
            return reply;
        }
        if(!std::strcmp(cmd,"move")){
            EL_DumpMovement(reply,sizeof reply); return reply;
        }
        if(!std::strcmp(cmd,"skill")){
            EL_DumpSkill(reply,sizeof reply); return reply;
        }
        if(!std::strcmp(cmd,"pos")){
            Entity buf[1]; Vec3 p{0,0,0}; EL_CollectEntities(buf,0,&p);
            std::snprintf(reply,sizeof reply,"pos %.2f %.2f %.2f",p.x,p.y,p.z); return reply;
        }
    }
    std::snprintf(reply,sizeof reply,"cmds: tp x y z | speed n | dmg n | god | esp | pos | hp [n] | find <v> | heal | tpnear | move | skill");
    return reply;
}
