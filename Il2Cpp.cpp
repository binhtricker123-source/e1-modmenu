#include "Il2Cpp.h"
#include <dlfcn.h>
#include <cstring>
static void* g_handle=nullptr;
static uintptr_t g_base=0;
template<typename T> static T sym(const char* n){ return (T)dlsym(g_handle,n); }
bool Il2Cpp::Init(){
    if(g_handle) return true;
    const char* paths[]={"@executable_path/Frameworks/UnityFramework.framework/UnityFramework",
                         "UnityFramework", nullptr};
    for(int i=0;paths[i];i++){ g_handle=dlopen(paths[i],RTLD_NOW|RTLD_GLOBAL); if(g_handle) break; }
    if(!g_handle) return false;
    Dl_info info{}; if(dladdr((void*)sym<void*>("il2cpp_domain_get"),&info))
        g_base=(uintptr_t)info.dli_fbase;
    return true;
}
uintptr_t Il2Cpp::Base(){ return g_base; }
void* Il2Cpp::AtRva(uintptr_t r){ return (void*)(g_base+r); }
void* Il2Cpp::Domain(){
    auto f=sym<void*(*)()>("il2cpp_domain_get"); return f?f():nullptr;
}
void* Il2Cpp::Image(const char* assembly){
    auto getAssemblies=sym<void**(*)(void*,size_t*)>("il2cpp_domain_get_assemblies");
    auto getImage=sym<void*(*)(void*)>("il2cpp_assembly_get_image");
    auto getName=sym<const char*(*)(void*)>("il2cpp_image_get_name");
    if(!getAssemblies||!getImage||!getName) return nullptr;
    size_t n=0; void** as=getAssemblies(Domain(),&n);
    for(size_t i=0;i<n;i++){ void* img=getImage(as[i]);
        if(img && std::strcmp(getName(img),assembly)==0) return img; }
    return nullptr;
}
void* Il2Cpp::Class(const char* assembly,const char* ns,const char* name){
    auto f=sym<void*(*)(void*,const char*,const char*)>("il2cpp_class_from_name");
    void* img=Image(assembly); return (f&&img)?f(img,ns,name):nullptr;
}
void* Il2Cpp::Method(void* klass,const char* name,int argc){
    auto f=sym<void*(*)(void*,const char*,int)>("il2cpp_class_get_method_from_name");
    return f?f(klass,name,argc):nullptr;
}
void* Il2Cpp::Field(void* klass,const char* name){
    auto f=sym<void*(*)(void*,const char*)>("il2cpp_class_get_field_from_name");
    return f?f(klass,name):nullptr;
}
void* il2cpp_extra::ClassAny(const char* ns,const char* name){
    auto getAssemblies=sym<void**(*)(void*,size_t*)>("il2cpp_domain_get_assemblies");
    auto getImage=sym<void*(*)(void*)>("il2cpp_assembly_get_image");
    auto fromName=sym<void*(*)(void*,const char*,const char*)>("il2cpp_class_from_name");
    if(!getAssemblies||!getImage||!fromName) return nullptr;
    size_t n=0; void** as=getAssemblies(Il2Cpp::Domain(),&n);
    if(!as) return nullptr;
    for(size_t i=0;i<n;i++){ void* img=getImage(as[i]); if(!img) continue;
        if(void* k=fromName(img,ns,name)) return k; }
    return nullptr;
}
void* il2cpp_extra::TypeObject(void* klass){
    auto getType=sym<void*(*)(void*)>("il2cpp_class_get_type");
    auto typeObj=sym<void*(*)(void*)>("il2cpp_type_get_object");
    if(!klass||!getType||!typeObj) return nullptr;
    void* t=getType(klass); return t?typeObj(t):nullptr;
}
