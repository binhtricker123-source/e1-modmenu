#pragma once
// Hook installation points. Each module registers only what it needs;
// everything is off by default and applied on the Unity main thread tick.
namespace hooks {
    bool Install();          // resolve IL2CPP, install tick + module hooks
    void Tick();             // called ~15x/s from CADisplayLink, applies config
    void Teleport(float x,float y,float z);
    void SavePosition();
    void LoadPosition();
    const char* ConsoleExec(const char* line); // returns static reply buffer
}
