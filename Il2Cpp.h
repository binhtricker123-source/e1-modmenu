#pragma once
// Minimal IL2CPP runtime resolver: no hard dependency on game headers.
// Resolves exported il2cpp_* symbols from UnityFramework at runtime.
#include <cstdint>
#include <cstddef>
struct Vec3 { float x,y,z; };
struct Il2Cpp {
    static bool Init();                 // dlopen UnityFramework, resolve symbols
    static void* Domain();
    static void* Image(const char* assembly);
    static void* Class(const char* assembly, const char* ns, const char* name);
    static void* Method(void* klass, const char* name, int argc);
    static void* Field(void* klass, const char* name);
    static uintptr_t Base();            // UnityFramework slide base
    static void* AtRva(uintptr_t rva);  // Base() + rva, for dump.cs RVAs
};
// RVA table from Il2CppDumper dump.cs (Evil Lands 4.5.6). Re-verify per build.
namespace rva {
    constexpr uintptr_t kCertValidate   = 0x48E3760; // daflabheopi.ValidateCertificate
    constexpr uintptr_t kBoolConvert    = 0x48ED7DC; // oNYIVoJcXh -> bool
    constexpr uintptr_t kObfStrValue    = 0x48E9798; // fdASFefasdx.get_Value
}
// Added: search every assembly, and get System.Type object for a class.
namespace il2cpp_extra {
    void* ClassAny(const char* ns, const char* name);
    void* TypeObject(void* klass);
}
