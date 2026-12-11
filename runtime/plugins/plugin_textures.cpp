#include "plugin_textures.hpp"
#include "plugin_loader.hpp"
#include "../core/engine_api.hpp"
#include "../core/storage.hpp"
#include "plugin_metadata.hpp"
#include "natives.h"

namespace {
struct Allocation {uintptr_t address;size_t bytes;};
Allocation allocations[64];
void* image_allocate(size_t bytes){
    if(!bytes||bytes>8*1024*1024)return nullptr;
    bytes=(bytes+4095)&~size_t(4095);
    Allocation* slot=nullptr;for(auto& a:allocations)if(!a.address){slot=&a;break;}
    if(!slot||!ScriptHook::PluginLoader::ReserveExtraMemory(bytes))return nullptr;
    uintptr_t address=0;
    if(ScriptHook::sdk_call<uint32_t(*)(uintptr_t*,size_t)>(binding::allocate_pages)(&address,bytes)||!address||address%4096){
        ScriptHook::PluginLoader::ReleaseExtraMemory(bytes);return nullptr;
    }
    *slot={address,bytes};return reinterpret_cast<void*>(address);
}
void image_free(void* pointer){
    if(!pointer)return;
    for(auto& a:allocations)if(a.address==reinterpret_cast<uintptr_t>(pointer)){
        if(ScriptHook::sdk_call<uint32_t(*)(uintptr_t,size_t)>(binding::free_pages)(a.address,a.bytes))return;
        ScriptHook::sdk_call<void(*)(uintptr_t)>(binding::free_address)(a.address);
        ScriptHook::PluginLoader::ReleaseExtraMemory(a.bytes);a={};return;
    }
}
void* image_reallocate(void* pointer,size_t bytes){
    if(!pointer)return image_allocate(bytes);
    for(const auto& a:allocations)if(a.address==reinterpret_cast<uintptr_t>(pointer)){
        if(bytes<=a.bytes)return pointer;
        auto* next=image_allocate(bytes);if(!next)return nullptr;
        auto* out=static_cast<uint8_t*>(next);auto* in=static_cast<const uint8_t*>(pointer);
        for(size_t i=0;i<a.bytes;++i)out[i]=in[i];
        image_free(pointer);return next;
    }
    return nullptr;
}
}
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_THREAD_LOCALS
#define STBI_MAX_DIMENSIONS 1024
#define STBI_ASSERT(x) ((void)0)
#define STBI_MALLOC(n) image_allocate(n)
#define STBI_REALLOC(p,n) image_reallocate(p,n)
#define STBI_FREE(p) image_free(p)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include "../third_party/stb_image.h"
#pragma GCC diagnostic pop

namespace ScriptHook {
namespace {
struct Texture {
    void* owner;
    uintptr_t texture;
    ShvNxTextureInfo info;
    char path[SHV_NX_FILE_MAX_PATH + 1];
};
struct Instance {
    void* owner;
    uint64_t expires;
    ShvNxTextureDraw draw;
    Instance* next;
};
SlotStore<Texture,16,32> textures;
static_assert(sizeof(decltype(textures)::Page) <= 4096);
size_t texture_count,texture_metadata_bytes;
SlotStore<Instance,128,64> instances;
size_t instance_count;
Instance* pending_instances;
Instance* free_instances;
bool loading;

void recycle(Instance** link){
    auto* instance=*link;
    *link=instance->next;
    instance->next=free_instances;
    free_instances=instance;
}
void expire(uint64_t now){
    auto** link=&pending_instances;
    while(*link){
        const auto* i=*link;
        if(i->draw.time>0&&now>i->expires)recycle(link);
        else link=&(*link)->next;
    }
}
bool same(const char* a,const char* b){while(*a&&*a==*b){++a;++b;}return *a==*b;}
uint32_t big32(const uint8_t* p){return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
bool png(const uint8_t* data,size_t bytes){
    constexpr uint8_t signature[]={137,80,78,71,13,10,26,10};
    if(bytes<33)return false;
    for(size_t i=0;i<8;++i)if(data[i]!=signature[i])return false;
    size_t at=8;bool first=true;
    while(at+12<=bytes){
        const auto n=big32(data+at);if(n>bytes-at-12)return false;
        if(first&&(n!=13||big32(data+at+4)!=0x49484452))return false;
        if(first&&(!big32(data+at+8)||!big32(data+at+12)||big32(data+at+8)>1024||big32(data+at+12)>1024))return false;
        first=false;uint32_t crc=~0u;
        for(size_t i=at+4;i<at+8+n;++i){crc^=data[i];for(unsigned b=0;b<8;++b)crc=(crc>>1)^(0xedb88320u&uint32_t(0-int32_t(crc&1)));}
        if(~crc!=big32(data+at+8+n))return false;
        const bool end=big32(data+at+4)==0x49454e44;
        at+=12+n;if(end)return n==0&&at==bytes;
    }
    return false;
}
int colour(float n){return n<=0.f?0:n>=1.f?255:int(n*255.f+.5f);}
float sine_turns(float turns){
    float t=turns-float(int(turns));
    if(t>.5f)t-=1.f;
    if(t<-.5f)t+=1.f;
    if(t>.25f)t=.5f-t;
    if(t<-.25f)t=-.5f-t;
    const float x=t*6.283185307179586f,z=x*x;
    return x*(1.f-z*(1.f/6.f-z*(1.f/120.f-z*(1.f/5040.f-z*(1.f/362880.f-z/39916800.f)))));
}
}
bool PluginTextures::Info(void* owner, int id, ShvNxTextureInfo& info) {
    if (!owner || id <= 0 || size_t(id) > texture_count || textures[id-1].owner != owner) return false;
    info = textures[id-1].info;
    return true;
}

int PluginTextures::Create(void* owner, const char* path, const char* relative) {
    if (!owner || !path || !relative || loading || !EngineApi::Context()) return 0;
    size_t available=texture_count;
    for(size_t i=0;i<texture_count;++i){const auto& t=textures[i];
        if(!t.owner&&available==texture_count)available=i;
        if(t.owner==owner&&same(t.path,relative))return int(i)+1;
    }
    if(available==texture_count&&texture_count>=INT32_MAX)return 0;
    struct Busy {Busy(){loading=true;}~Busy(){loading=false;}} busy;
    size_t bytes=0;uint8_t* file=nullptr;
    {Storage disk;
        if(!disk.Size(path,bytes)||bytes<33||bytes>4*1024*1024)return 0;
        file=static_cast<uint8_t*>(image_allocate(bytes));if(!file)return 0;
        size_t got=0;
        if(!disk.Read(path,file,bytes,got)||got!=bytes||!png(file,bytes)){image_free(file);return 0;}
    } // Decode/upload after closing the filesystem session.
    int width=0,height=0,channels=0;
    auto* pixels=stbi_load_from_memory(file,int(bytes),&width,&height,&channels,4);image_free(file);
    if(!pixels)return 0;
    const size_t size=size_t(width)*size_t(height)*4;
    const size_t charge=2*((size+4095)&~size_t(4095))+4096;
    if(!PluginLoader::ReserveExtraMemory(charge)){image_free(pixels);return 0;}
    if(available==texture_count&&!PluginMetadata::Ensure(textures,texture_count,texture_metadata_bytes)){
        PluginLoader::ReleaseExtraMemory(charge);image_free(pixels);return 0;
    }
    for(size_t i=0;i<size;i+=4){const auto r=pixels[i];pixels[i]=pixels[i+2];pixels[i+2]=r;}
    const auto texture=EngineApi::CreateTexture(pixels,uint32_t(width),uint32_t(height));image_free(pixels);
    if(!texture){PluginLoader::ReleaseExtraMemory(charge);return 0;}
    auto& record=textures[available];
    record = {};
    record.owner = owner;
    record.texture = texture;
    record.info = {uint32_t(width), uint32_t(height), bytes, charge};
    for (size_t i = 0; relative[i] && i + 1 < sizeof(record.path); ++i) record.path[i] = relative[i];
    if(available==texture_count)++texture_count;
    return int(available)+1;
}
bool PluginTextures::Draw(void* owner,const ShvNxTextureDraw* pointer){
    ShvNxTextureDraw d{};
    if(!owner||!EngineApi::Context()||!Memory::Read(reinterpret_cast<uintptr_t>(pointer),d)||d.id<=0||size_t(d.id)>texture_count||
       textures[d.id-1].owner!=owner||d.index<0||d.index>=64||d.time<0)return false;
    const float values[]={d.sizeX,d.sizeY,d.centerX,d.centerY,d.posX,d.posY,d.rotation,d.heightScale,d.r,d.g,d.b,d.a};
    for(float value:values)if(!__builtin_isfinite(value)||value<-4096.f||value>4096.f)return false;
    if(d.sizeX<=0.f||d.sizeY<=0.f||d.heightScale<=0.f)return false;
    const auto now=sh_get_tick();
    const auto deadline=now+uint64_t(d.time)*19200;
    auto** link=&pending_instances;
    while(*link){
        auto* current=*link;
        if(current->owner==owner&&current->draw.id==d.id&&current->draw.index==d.index){
            if(current->draw.level==d.level){
                current->draw=d;current->expires=deadline;
                return true;
            }
            recycle(link);
            break;
        }
        link=&current->next;
    }
    if(!free_instances&&instance_count==instances.Capacity())expire(now);
    Instance* next=free_instances;
    if(next)free_instances=next->next;
    else {
        if(!PluginMetadata::Ensure(instances,instance_count,texture_metadata_bytes))return false;
        next=&instances[instance_count++];
    }
    auto** at=&pending_instances;
    while(*at&&(*at)->draw.level<=d.level)at=&(*at)->next;
    *next={owner,deadline,d,*at};
    *at=next;
    return true;
}
void PluginTextures::Stop(void* owner){
    if(!owner)return;
    auto** link=&pending_instances;
    while(*link){
        if((*link)->owner==owner)recycle(link);
        else link=&(*link)->next;
    }
}
bool PluginTextures::Discard(void* owner){
    Stop(owner);
    bool released=true;
    for(size_t i=0;i<texture_count;++i){
        auto& texture=textures[i];
        if(texture.owner!=owner)continue;
        if(!EngineApi::DestroyTexture(texture.texture)){released=false;continue;}
        PluginLoader::ReleaseExtraMemory(texture.info.charged_bytes);
        texture={};
    }
    return released;
}
bool PluginTextures::Active(void* owner){
    if(!owner)return pending_instances!=nullptr;
    for(const auto* i=pending_instances;i;i=i->next)if(i->owner==owner)return true;
    return false;
}
size_t PluginTextures::Bytes(void* owner){size_t bytes=0;for(size_t i=0;i<texture_count;++i)if(textures[i].owner==owner)bytes+=textures[i].info.charged_bytes;return bytes;}
size_t PluginTextures::Count(void* owner){size_t count=0;for(size_t i=0;i<texture_count;++i)if(textures[i].owner&&(!owner||textures[i].owner==owner))++count;return count;}
size_t PluginTextures::MetadataBytes(){return texture_metadata_bytes;}
void PluginTextures::Frame(){
    if(!pending_instances)return;
    expire(sh_get_tick());
    if(!pending_instances)return;
    int32_t screen_x=0,screen_y=0;Natives::GRAPHICS::GET_SCREEN_RESOLUTION(&screen_x,&screen_y);
    const float aspect=getNativeCallStatus()==NativeCall_Ok&&screen_x>0&&screen_y>0?float(screen_x)/float(screen_y):1.f;
    auto** link=&pending_instances;
    while(*link){
        const auto* i=*link;
        const auto& d=i->draw;
        float dx=(.5f-d.centerX)*d.sizeX,dy=(.5f-d.centerY)*d.sizeY*d.heightScale;
        if(d.rotation!=0.f){
            const float sine=sine_turns(d.rotation),cosine=sine_turns(d.rotation+.25f);
            const auto x=dx;dx=x*cosine-dy*sine/aspect;dy=x*sine*aspect+dy*cosine;
        }
        (void)EngineApi::Sprite(textures[d.id-1].texture,d.posX+dx,d.posY+dy,d.sizeX,d.sizeY*d.heightScale,d.rotation*360.f,colour(d.r),colour(d.g),colour(d.b),colour(d.a));
        if(!d.time)recycle(link);
        else link=&(*link)->next;
    }
}
}
