#pragma once
#include <cstdint>
struct ModConfig {
    // Player
    bool godMode=false, unlimitedStamina=false, fly=false, noclip=false;
    float moveSpeed=1.0f, attackSpeed=1.0f, jumpHeight=1.0f;
    // Combat
    bool noCooldown=false, aimAssist=false, showHitbox=false, dpsMeter=false;
    float damageMul=1.0f, critRate=-1.0f; // -1 = untouched
    // ESP / Radar
    bool espPlayer=false, espMob=false, espChest=false, radar=false;
    float espRange=80.0f;
    // Teleport
    float tpX=0, tpY=0, tpZ=0;
};
extern ModConfig g_cfg;
