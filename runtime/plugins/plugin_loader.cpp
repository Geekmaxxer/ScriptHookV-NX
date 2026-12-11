#include "plugin_loader.hpp"
#include "../core/runtime_config.hpp"
#include "../core/slot_store.hpp"
#include "../core/user_profile.hpp"
#include "../core/engine_api.hpp"
#include "target_identity.hpp"
#include "plugin.h"
#include "extensions.h"
#include "plugin_file_mutations.h"
#include "plugin_callbacks.hpp"
#include "plugin_textures.hpp"
#include "plugin_heap.hpp"
#include "plugin_resources.hpp"
#include "plugin_models.hpp"
#include "plugin_objects.hpp"
#include "../../include/nativeCaller.h"
#include "../core/storage.hpp"
#include "../script/native_table.hpp"
#include "../script/native_manifest.hpp"
#include "../script/script_manager.hpp"
namespace ScriptHook {
namespace {
enum Policy : uint32_t { Disabled, Manual, Auto };
struct Nro {uint32_t start,mod,reserved[2],magic,version,size,flags,text,text_bytes,ro,ro_bytes,data,data_bytes,bss,reserved2;uint8_t rest[64];};
static_assert(sizeof(Nro)==0x80);
struct alignas(8) Plugin {
    uint8_t module[0x140],registration[0x20];
    uintptr_t image,bss,nrr,base,tls;size_t image_bytes,bss_bytes,text_bytes;
    ShvNxApi api;
    ShvNxExtensions extensions;
    ShvNxMemory memory;
    ShvNxFiles files;
    ShvNxCatalog catalog;
    ShvNxFileMutations mutations;
    ShvNxResources resources;
    ShvNxProfile profile;
    ScriptFunction run,cleanup;
    ShvNxResourceCleanup finish_static_initialization;
    SlotStore<ScriptFunction,16> additional;
    uint32_t additional_count;
    uint32_t cleanup_calls,cleanup_failures;
    struct Timing { uint64_t calls,total,worst; } timing[4];
    char filename[64],canonical[55],id[32];
    CustomNativeEntry pending[32];uint32_t pending_count;
    uint32_t step,error;
    uint32_t policy,loaded_policy;
    bool loaded,registered,active,published,queued,present,conflict,kill_queued,stopped,stopping,cleanup_done,data_directory_ready,reported_running;
};
struct Candidate { char filename[64],canonical[55]; uint32_t policy; bool conflict; };
SlotStore<Plugin,16> plugins;size_t count;
SlotStore<Candidate,16> candidates;size_t candidate_count;
DirectoryEntry directory[16];
alignas(8) uint8_t manifest_buffer[65536];
uint32_t stage,error,skipped,last_action_error;
uint32_t scan_generation,scan_error;
uint32_t discovered,disabled;
size_t plugin_entries,binding_entries;
uint32_t last_frame;bool frame_seen,reported;
uintptr_t owner_tls;
bool rescan_requested,ro_ready;
uint32_t policy_slot=UINT32_MAX,policy_requested=UINT32_MAX,policy_previous=UINT32_MAX,policy_effective=UINT32_MAX;
uint32_t policy_rename_result=UINT32_MAX,policy_postcheck;
bool policy_rename_attempted;
size_t extra_memory;
bool basename(const char* s,size_t maximum,bool dot) {
    if(!s)return false;
    for(size_t i=0;i<maximum;++i){char c=0;if(!Memory::Read(reinterpret_cast<uintptr_t>(s)+i,c))return false;if(!c)return i>0;
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||(dot&&i&&c=='.'&&s[i-1]!='.')))return false;}
    return false;
}
void copy(char* to,const char* from){while((*to++=*from++)){};}
bool same_id(const char* a,const char* b){
    for(;;){char left=*a++,right=*b++;
        if(left>='A'&&left<='Z')left+=('a'-'A');
        if(right>='A'&&right<='Z')right+=('a'-'A');
        if(left!=right)return false;
        if(!left)return true;
    }
}
bool less(const char* a,const char* b){while(*a&&*a==*b){++a;++b;}return uint8_t(*a)<uint8_t(*b);}
bool suffix(const char* name,const char* ending){
    size_t n=0,m=0;while(name[n])++n;while(ending[m])++m;if(n<=m)return false;
    for(size_t i=0;i<m;++i){char c=name[n-m+i];if(c>='A'&&c<='Z')c+=('a'-'A');if(c!=ending[i])return false;}return true;
}
size_t length(const char* name){size_t n=0;while(name[n])++n;return n;}
bool parse_name(const char* name,char (&canonical)[55],uint32_t& policy){
    if(!basename(name,64,true))return false;
    policy=suffix(name,".nro.disabled")?Disabled:suffix(name,".nro.manual")?Manual:Auto;
    if(policy==Auto&&!suffix(name,".nro"))return false;
    const auto bytes=length(name)-(policy==Disabled?9:policy==Manual?7:0);
    if(bytes>=sizeof(canonical))return false;
    for(size_t i=0;i<bytes;++i)canonical[i]=name[i];
    canonical[bytes]=0;return true;
}
bool own_thread(){return owner_tls&&owner_tls==sh_get_thread_pointer();}
bool reject(uint32_t reason){last_action_error=reason;reported=false;return false;}
size_t resident_count(){size_t value=0;for(const auto& p:plugins)if(p.loaded)++value;return value;}
size_t memory_cost(const Plugin& p){return (p.image?2*p.image_bytes:0)+(p.bss?2*p.bss_bytes:0)+(p.nrr?4096:0);}
size_t memory_used(){size_t value=extra_memory;for(const auto& p:plugins)value+=memory_cost(p);return value;}
bool running(const Plugin& p){
    if(PluginCallbacks::Active(const_cast<Plugin*>(&p)))return true;
    if(PluginTextures::Active(const_cast<Plugin*>(&p)))return true;
    if(ScriptManager::Contains(p.run))return true;
    for(uint32_t i=0;i<p.additional_count;++i)if(ScriptManager::Contains(p.additional[i]))return true;
    return false;
}
void stop_scripts(Plugin& p){
    ScriptManager::Unregister(p.run);
    for(uint32_t i=0;i<p.additional_count;++i)ScriptManager::Unregister(p.additional[i]);
}
bool running_changed(){
    for(size_t i=0;i<count;++i){const auto& p=plugins[i];
        if((p.loaded&&p.active&&running(p))!=p.reported_running)return true;
    }
    return false;
}
const char* error_name(uint32_t value,uint32_t step){
    switch(value){
        case 0:return "none";
        case 0x10001:return "invalid_file_size";
        case 0x10002:return "allocation_failed";
        case 0x10003:return "incomplete_file_read";
        case 0x10004:return "invalid_nro_header";
        case 0x10005:return "invalid_plugin_entry";
        case 0x10006:return "incompatible_plugin_descriptor";
        case 0x10007:return "duplicate_plugin_id";
        case 0x10008:return "plugin_initialization_failed";
        case 0x10009:return "script_capacity_exhausted";
        case 0x1000a:return "invalid_native_manifest";
        case 0x1000b:return "sdk_loader_unavailable";
        case 0x1000c:return "unsupported_implicit_initialization";
        case 0x1000e:return "custom_native_registration_failed";
        case 0x1000f:return "directory_entry_limit_exceeded";
        case 0x10010:return "invalid_directory_scan";
        case 0x10011:return "invalid_directory_read_result";
        case 0x10012:return "invalid_plugin_slot";
        case 0x10013:return "wrong_thread_or_loader_not_ready";
        case 0x10014:return "plugin_disabled_select_manual_or_auto";
        case 0x10015:return "resident_plugin_limit_reached";
        case 0x10016:return "plugin_memory_budget_exceeded";
        case 0x10023:return "module_image_limit_exceeded";
        case 0x10024:return "module_bss_limit_exceeded";
        case 0x10025:return "model_cleanup_incomplete";
        case 0x10026:return "object_cleanup_incomplete";
        case 0x10017:return "duplicate_plugin_policy_files";
        case 0x10018:return "plugin_file_missing";
        case 0x10019:return "invalid_startup_policy";
        case 0x1001a:return "resident_mapping_retained_after_error";
        case 0x1001b:return "unfinished_native_call_in_plugin_startup";
        case 0x1001c:return "plugin_not_running";
        case 0x1001d:return "policy_rename_readback_failed";
        default:return step==2?"sdk_registration_failed":step==3?"sdk_module_load_failed":step==4?"sdk_symbol_lookup_failed":"filesystem_error";
    }
}
const char* step_name(uint32_t value){
    switch(value){case 0:return "not_started";case 1:return "read_and_validate";case 2:return "register_module";
        case 3:return "load_module";case 4:return "query_plugin";case 5:return "initialize_plugin";
        case 6:return "schedule_script";case 7:return "loaded";default:return "unknown";}
}
void filename(char (&out)[128],const char* prefix,const char* name){size_t n=0;while(*prefix)out[n++]=*prefix++;while(*name&&n+1<sizeof(out))out[n++]=*name++;out[n]=0;}
bool allocate(uintptr_t& address,size_t bytes){return !sdk_call<uint32_t(*)(uintptr_t*,size_t)>(binding::allocate_pages)(&address,bytes)&&address&&!(address%4096);}
void free_pages(uintptr_t& address,size_t bytes){if(!address)return;(void)sdk_call<uint32_t(*)(uintptr_t,size_t)>(binding::free_pages)(address,bytes);sdk_call<void(*)(uintptr_t)>(binding::free_address)(address);address=0;}
void discard(Plugin& p){
    // Published handlers and suspended fiber return addresses can point into
    // this image for the lifetime of the game. Never invalidate them.
    if(p.published||p.active)return;
    const bool stopping=p.stopping;p.stopping=true;
    const bool drained=PluginResources::Drain(&p);p.stopping=stopping;
    if(!drained&&PluginResources::Count(&p))return;
    if(PluginObjects::Count(&p)||PluginModels::Count(&p))return;
    if(!PluginTextures::Discard(&p)){++p.cleanup_failures;return;}
    if(!PluginHeap::Discard(&p))return;
    if(p.loaded){
        // The target SDK completes the unload or aborts. It has no Result return.
        sdk_call<void(*)(void*)>(binding::ro_unload)(p.module);
        p.loaded=false;
        p.data_directory_ready=false;
    }
    if(p.registered){sdk_call<void(*)(void*)>(binding::ro_unregister)(p.registration);p.registered=false;}
    free_pages(p.nrr,4096);free_pages(p.bss,p.bss_bytes);free_pages(p.image,p.image_bytes);
}
bool own(Plugin* p){for(auto& candidate:plugins)if(p==&candidate)return candidate.loaded&&candidate.tls==sh_get_thread_pointer();return false;}
void* heap_allocate(void* p,size_t n,size_t a,uint32_t flags){return own(static_cast<Plugin*>(p))?PluginHeap::Allocate(p,n,a,flags):nullptr;}
void* heap_reallocate(void* p,void* ptr,size_t n){return own(static_cast<Plugin*>(p))?PluginHeap::Reallocate(p,ptr,n):nullptr;}
bool heap_free(void* p,void* ptr){return own(static_cast<Plugin*>(p))&&PluginHeap::Free(p,ptr);}
size_t heap_size(void* p,const void* ptr){return own(static_cast<Plugin*>(p))?PluginHeap::Size(p,ptr):0;}
bool heap_stats(void* p,ShvNxMemoryStats* out){
    if(!own(static_cast<Plugin*>(p))||!Memory::IsWritable(reinterpret_cast<uintptr_t>(out),sizeof(*out)))return false;
    ShvNxMemoryStats info{};if(!PluginHeap::Stats(p,info))return false;*out=info;return true;
}
bool heap_trim(void* p){return own(static_cast<Plugin*>(p))&&PluginHeap::Trim(p);}
bool target_info(void* token, ShvNxTargetInfo* out, uint32_t bytes) {
    if (!own(static_cast<Plugin*>(token)) || !Memory::s_mainBase ||
        bytes != sizeof(*out) || !Memory::IsWritable(reinterpret_cast<uintptr_t>(out), bytes)) return false;
    ShvNxTargetInfo result{};
    result.size = sizeof(result);
    result.abi = SHV_NX_TARGET_INFO_ABI_VERSION;
    result.title_id = binding::title_id;
    static_assert(sizeof(result.main_build_id) == sizeof(binding::main_build_id));
    for (size_t i = 0; i < sizeof(result.main_build_id); ++i) result.main_build_id[i] = binding::main_build_id[i];
    *out = result;
    return true;
}
bool runtime_info(void* token, ScriptRuntimeInfo* out, uint32_t bytes) {
    return own(static_cast<Plugin*>(token)) && ScriptManager::Info(out, bytes);
}
bool key_state(void* token,uint32_t key,uint32_t* flags){
    if(!own(static_cast<Plugin*>(token))||!Memory::IsWritable(reinterpret_cast<uintptr_t>(flags),sizeof(*flags)))return false;
    return PluginCallbacks::KeyState(key,*flags);
}
bool request_model(void* token,Hash model,ShvNxModelLease* lease){
    auto* p=static_cast<Plugin*>(token);
    return own(p)&&!p->stopping&&!p->kill_queued&&!(p->active&&p->cleanup_done)&&
        Memory::IsWritable(reinterpret_cast<uintptr_t>(lease),sizeof(*lease))&&PluginModels::Request(p,model,*lease);
}
ShvNxModelState model_status(void* token,ShvNxModelLease lease){
    return own(static_cast<Plugin*>(token))?PluginModels::Status(token,lease):ShvNxModel_Unavailable;
}
bool release_model(void* token,ShvNxModelLease lease){
    return own(static_cast<Plugin*>(token))&&PluginModels::Release(token,lease);
}
ShvNxLocalObject create_object(void* token, ShvNxModelLease lease, Vector3 position) {
    auto* p = static_cast<Plugin*>(token);
    if (!own(p) || p->stopping || p->kill_queued || (p->active && p->cleanup_done) ||
        !(p->extensions.capabilities & SHV_NX_CAP_LOCAL_OBJECTS)) return 0;
    return PluginObjects::Create(p, lease, position);
}
Object object_handle(void* token, ShvNxLocalObject id) {
    return own(static_cast<Plugin*>(token)) ? PluginObjects::Handle(token, id) : 0;
}
bool delete_object(void* token, ShvNxLocalObject id) {
    return own(static_cast<Plugin*>(token)) && PluginObjects::Delete(token, id);
}
bool code(Plugin& p,uintptr_t address){return address>=p.base+0x80&&address-p.base<p.text_bytes&&Memory::IsExecutable(address);}
ShvNxResourceHandle resource_register(void* token, ShvNxResourceCleanup cleanup, void* context) {
    auto* p = static_cast<Plugin*>(token);
    if (!own(p) || p->stopping || p->kill_queued || (p->active && (p->stopped || p->cleanup_done)) ||
        !code(*p, reinterpret_cast<uintptr_t>(cleanup))) return 0;
    const auto handle = PluginResources::Register(p, cleanup, context);
    reported = false;
    return handle;
}
bool resource_release(void* token, ShvNxResourceHandle handle) { if(!own(static_cast<Plugin*>(token)))return false;reported=false;return PluginResources::Release(token,handle); }
bool resource_forget(void* token, ShvNxResourceHandle handle) { if(!own(static_cast<Plugin*>(token)))return false;reported=false;return PluginResources::Forget(token,handle); }
bool resource_active(void* token, ShvNxResourceHandle handle) { return own(static_cast<Plugin*>(token)) && PluginResources::Active(token, handle); }
bool resource_pinned(void* token, const void* pointer) { return own(static_cast<Plugin*>(token)) && PluginResources::Pinned(token, pointer); }
uint32_t resource_count(void* token) { return own(static_cast<Plugin*>(token)) ? PluginResources::Count(token) : 0; }
ShvNxProfileStatus profile_get(void* token, ShvNxUserProfile* out, uint32_t bytes) {
    if (!own(static_cast<Plugin*>(token))) return ShvNxProfile_WrongThread;
    if (bytes != sizeof(*out) || !Memory::IsWritable(reinterpret_cast<uintptr_t>(out), bytes)) return ShvNxProfile_InvalidArgument;
    return UserProfile::Read(*out);
}
bool register_script(void* token,ScriptFunction function){
    auto* p=static_cast<Plugin*>(token);
    if(!own(p)||p->stopping||p->kill_queued||(p->active&&(p->stopped||p->cleanup_done))||!code(*p,reinterpret_cast<uintptr_t>(function)))return false;
    if(function==p->run)return !p->active||ScriptManager::Register(function);
    for(uint32_t i=0;i<p->additional_count;++i)if(p->additional[i]==function)
        return !p->active||ScriptManager::Register(function);
    if(p->additional_count==ScriptManager::MaxScripts||!p->additional.Ensure(p->additional_count))return false;
    if(p->active&&!ScriptManager::Register(function))return false;
    p->additional[p->additional_count++]=function;return true;
}
void queue_stop(Plugin& p) {
    // An entry may request a stop between input and rendering, or during
    // callback dispatch. Suppress later callbacks and draws in this frame.
    // Script cancellation and cleanup still run at the next loader boundary.
    p.kill_queued = true;
    PluginCallbacks::Enable(&p, false);
    PluginTextures::Stop(&p);
    reported = false;
}
bool unregister_script(void* token,ScriptFunction function){
    auto* p=static_cast<Plugin*>(token);
    if(!own(p))return false;
    if (!function) {
        if (p->stopping) return false;
        queue_stop(*p);
        return true;
    }
    if(function==p->run){ScriptManager::Unregister(function);return true;}
    for(uint32_t i=0;i<p->additional_count;++i)if(p->additional[i]==function){
        ScriptManager::Unregister(function);
        for(uint32_t j=i+1;j<p->additional_count;++j)p->additional[j-1]=p->additional[j];
        p->additional[--p->additional_count]=nullptr;return true;
    }
    return false;
}
int enumerate(void* token,uint32_t kind,int32_t* out,uint32_t capacity){
    return own(static_cast<Plugin*>(token))?EngineApi::Enumerate(kind,out,capacity):0;
}
uint64_t* global_ptr(void* token,uint32_t index){return own(static_cast<Plugin*>(token))?EngineApi::Global(index):nullptr;}
uintptr_t entity_ptr(void* token,int32_t handle){return own(static_cast<Plugin*>(token))?EngineApi::EntityAddress(handle):0;}
bool callback(void* token,uint32_t kind,uintptr_t function,uint32_t group,uint32_t control,bool add){
    auto* p=static_cast<Plugin*>(token);
    if(!own(p)||!code(*p,function)||(add&&(p->stopping||p->kill_queued||(p->active&&(p->stopped||p->cleanup_done)))))return false;
    const bool result=PluginCallbacks::Register(p,kind,function,group,control,add,last_frame);
    if(result&&!p->active)PluginCallbacks::Enable(p,false);
    return result;
}
enum class Root { Settings, Assets };

bool bounded_data_path(Plugin& p, const char* name, char (&out)[128], Root root) {
    static_assert(sizeof("settings/") - 1 + 31 + 1 + SHV_NX_FILE_MAX_PATH < sizeof(out));
    if (!name) return false;
    size_t at = 0;
    const char* prefix = root == Root::Assets ? "assets/" : "settings/";
    while (*prefix) out[at++] = *prefix++;
    for (const char* id = p.id; *id; ++id) out[at++] = *id;
    out[at++] = '/';
    size_t component = 0;
    unsigned components = 1;
    char previous = 0;
    for (size_t i = 0; i <= SHV_NX_FILE_MAX_PATH; ++i) {
        char c = 0;
        if (!Memory::Read(reinterpret_cast<uintptr_t>(name) + i, c)) return false;
        if (!c) { out[at] = 0; return component && previous != '.'; }
        if (i == SHV_NX_FILE_MAX_PATH) return false;
        if (root == Root::Assets && c == '\\') c = '/';
        if (c == '/') {
            if (!component || component > 31 || previous == '.' || ++components > 4) return false;
            component = 0;
        } else {
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return false;
            // Preserve 63-byte leaf names accepted by the original texture API.
            const size_t limit = root == Root::Assets ? 63 : 31;
            if (++component > limit || (c == '.' && (component == 1 || previous == '.'))) return false;
        }
        out[at++] = c;
        previous = c;
    }
    return false;
}
int create_texture(void* token,const char* name){
    auto* p=static_cast<Plugin*>(token);
    char path[128]{};
    if (!own(p) || p->stopping || p->kill_queued || (p->active && (p->stopped || p->cleanup_done)) ||
        !bounded_data_path(*p, name, path, Root::Assets)) return 0;
    return PluginTextures::Create(p, path, path + sizeof("assets/") + length(p->id));
}
bool texture_info(void* token, int id, ShvNxTextureInfo* info, uint32_t bytes) {
    return own(static_cast<Plugin*>(token)) && bytes == sizeof(*info) &&
        Memory::IsWritable(reinterpret_cast<uintptr_t>(info), bytes) && PluginTextures::Info(token, id, *info);
}
bool draw_texture(void* token,const ShvNxTextureDraw* draw){
    auto* p=static_cast<Plugin*>(token);
    return own(p)&&!p->stopping&&!p->kill_queued&&!(p->active&&(p->stopped||p->cleanup_done))&&PluginTextures::Draw(p,draw);
}
bool register_native(void* token,uint64_t hash,NativeHandler handler){
    auto* p=static_cast<Plugin*>(token);
    if(!own(p)||p->stopping||!hash||!code(*p,reinterpret_cast<uintptr_t>(handler)))return false;
    if(p->active)return NativeTable::RegisterCustom(hash,handler);
    if(NativeTable::GetHandler(hash))return false;
    for(uint32_t i=0;i<p->pending_count;++i)if(p->pending[i].hash==hash)return p->pending[i].handler==handler;
    if(p->pending_count==32)return false;
    p->pending[p->pending_count++]={hash,handler};return true;
}
bool data_path(Plugin* p,const char* name,char (&out)[128]){
    if(!own(p)||!basename(name,64,true))return false;
    size_t n=0;const char* prefix="settings/";while(*prefix)out[n++]=*prefix++;
    for(const char* s=p->id;*s;++s)out[n++]=*s;
    out[n++]='/';for(const char* s=name;*s;++s)out[n++]=*s;out[n]=0;return true;
}
bool prepare_data(Plugin& p,Storage& disk,const char* current){
    if(!disk.mounted)return false;
    char directory_path[128]{};filename(directory_path,"settings/",p.id);
    if(!p.data_directory_ready){if(!disk.Directory(directory_path))return false;p.data_directory_ready=true;}
    char legacy[128]{};copy(legacy,current);legacy[length(directory_path)]='-';
    return disk.MigrateFile(legacy,current);
}
bool write_data(void* token,const char* name,const void* data,size_t bytes){
    auto* p=static_cast<Plugin*>(token);char path[128]{};
    if(!data_path(p,name,path)||!bytes||bytes>65536||!Memory::IsReadable(reinterpret_cast<uintptr_t>(data),bytes))return false;
    Storage disk;return prepare_data(*p,disk,path)&&disk.Write(path,data,bytes);
}
bool read_data(void* token,const char* name,void* data,size_t bytes,size_t* got){
    auto* p=static_cast<Plugin*>(token);char path[128]{};
    if(!Memory::IsWritable(reinterpret_cast<uintptr_t>(got),sizeof(*got))||!data_path(p,name,path))return false;
    *got=0;if(!bytes||!Memory::IsWritable(reinterpret_cast<uintptr_t>(data),bytes))return false;
    Storage disk;return prepare_data(*p,disk,path)&&disk.Read(path,data,bytes,*got);
}
ShvNxFileStatus file_owner(void* token, const char* name, char (&path)[128], Root root = Root::Settings) {
    auto* p = static_cast<Plugin*>(token);
    if (!own(p)) return ShvNxFile_WrongOwner;
    return bounded_data_path(*p, name, path, root) ? ShvNxFile_Ok : ShvNxFile_InvalidArgument;
}
bool file_root(Plugin& p, Storage& disk) {
    char path[128]{};
    filename(path, "settings/", p.id);
    return disk.mounted && disk.DirectoryChecked(path);
}
template<Root root>
ShvNxFileStatus file_size(void* token, const char* name, uint64_t* bytes) {
    if (!Memory::IsWritable(reinterpret_cast<uintptr_t>(bytes), sizeof(*bytes))) return ShvNxFile_InvalidArgument;
    *bytes = 0;
    char path[128]{};
    const auto status = file_owner(token, name, path, root);
    if (status != ShvNxFile_Ok) return status;
    Storage disk;
    if (root == Root::Settings && !file_root(*static_cast<Plugin*>(token), disk)) return ShvNxFile_IoError;
    size_t size = 0;
    if (!disk.Size(path, size)) return disk.error == 0x202 ? ShvNxFile_NotFound : ShvNxFile_IoError;
    if (size > SHV_NX_FILE_MAX_BYTES) return ShvNxFile_OutOfRange;
    *bytes = size;
    return ShvNxFile_Ok;
}
template<Root root>
ShvNxFileStatus file_read(void* token, const char* name, uint64_t offset, void* out, size_t capacity, size_t* bytes) {
    if (!Memory::IsWritable(reinterpret_cast<uintptr_t>(bytes), sizeof(*bytes))) return ShvNxFile_InvalidArgument;
    *bytes = 0;
    char path[128]{};
    const auto status = file_owner(token, name, path, root);
    if (status != ShvNxFile_Ok) return status;
    Storage disk;
    if (root == Root::Settings && !file_root(*static_cast<Plugin*>(token), disk)) return ShvNxFile_IoError;
    return disk.ReadRange(path, offset, out, capacity, *bytes);
}
ShvNxFileStatus file_write(void* token, const char* name, uint64_t offset, const void* data, size_t bytes) {
    char path[128]{};
    const auto status = file_owner(token, name, path);
    if (status != ShvNxFile_Ok) return status;
    Storage disk;
    if (!file_root(*static_cast<Plugin*>(token), disk)) return ShvNxFile_IoError;
    return disk.WriteRange(path, offset, data, bytes);
}
ShvNxFileStatus file_create(void* token, const char* name, uint64_t bytes) {
    char path[128]{};
    const auto status = file_owner(token, name, path);
    if (status != ShvNxFile_Ok) return status;
    Storage disk;
    if (!file_root(*static_cast<Plugin*>(token), disk)) return ShvNxFile_IoError;
    return disk.CreateSized(path, bytes);
}
ShvNxFileStatus file_directory(void* token, const char* name) {
    char path[128]{};
    const auto status = file_owner(token, name, path);
    if (status != ShvNxFile_Ok) return status;
    Storage disk;
    if (!file_root(*static_cast<Plugin*>(token), disk)) return ShvNxFile_IoError;
    if (disk.DirectoryChecked(path)) return ShvNxFile_Ok;
    return disk.error == 0x202 ? ShvNxFile_NotFound : ShvNxFile_IoError;
}
ShvNxFileStatus file_resize(void* token, const char* name, uint64_t bytes) {
    char path[128]{};
    const auto status = file_owner(token, name, path);
    if (status != ShvNxFile_Ok) return status;
    Storage disk;
    if (!file_root(*static_cast<Plugin*>(token), disk)) return ShvNxFile_IoError;
    return disk.ResizeBounded(path, bytes);
}
ShvNxFileStatus file_rename(void* token, const char* from, const char* to) {
    char source[128]{}, destination[128]{};
    auto status = file_owner(token, from, source);
    if (status != ShvNxFile_Ok) return status;
    status = file_owner(token, to, destination);
    if (status != ShvNxFile_Ok) return status;
    if (same_id(source, destination)) return ShvNxFile_InvalidArgument;
    Storage disk;
    if (!file_root(*static_cast<Plugin*>(token), disk)) return ShvNxFile_IoError;
    return disk.RenameBounded(source, destination);
}
ShvNxFileStatus file_delete(void* token, const char* name) {
    char path[128]{};
    const auto status = file_owner(token, name, path);
    if (status != ShvNxFile_Ok) return status;
    Storage disk;
    if (!file_root(*static_cast<Plugin*>(token), disk)) return ShvNxFile_IoError;
    return disk.DeleteBounded(path);
}
template<Root root>
ShvNxFileStatus catalog_list(void* token, const char* name, uint32_t offset,
    ShvNxDirectoryEntry* entries, uint32_t capacity, ShvNxDirectoryPage* page) {
    if (!Memory::IsWritable(reinterpret_cast<uintptr_t>(page), sizeof(*page))) return ShvNxFile_InvalidArgument;
    *page = {};
    auto* p = static_cast<Plugin*>(token);
    if (!own(p)) return ShvNxFile_WrongOwner;
    if (!capacity || capacity > SHV_NX_CATALOG_PAGE_ENTRIES ||
        !Memory::IsWritable(reinterpret_cast<uintptr_t>(entries), capacity * sizeof(*entries))) return ShvNxFile_InvalidArgument;
    const auto start = reinterpret_cast<uintptr_t>(entries), result = reinterpret_cast<uintptr_t>(page);
    if (result >= start ? result - start < capacity * sizeof(*entries) : start - result < sizeof(*page))
        return ShvNxFile_InvalidArgument;
    if (offset > SHV_NX_CATALOG_MAX_ENTRIES) return ShvNxFile_OutOfRange;
    char first = 0;
    if (!name || !Memory::Read(reinterpret_cast<uintptr_t>(name), first)) return ShvNxFile_InvalidArgument;
    char path[128]{};
    if (!first) filename(path, root == Root::Assets ? "assets/" : "settings/", p->id);
    else if (!bounded_data_path(*p, name, path, root)) return ShvNxFile_InvalidArgument;
    Storage disk;
    if (root == Root::Settings && !file_root(*p, disk)) return ShvNxFile_IoError;
    return disk.CatalogPage(path, offset, entries, capacity, *page);
}
void fail(Plugin& p,uint32_t reason){
    stop_scripts(p);PluginCallbacks::Forget(&p);PluginTextures::Stop(&p);
    const bool stopping=p.stopping;p.stopping=true;
    if(p.finish_static_initialization){
        if(!ScriptManager::RunResourceCleanup(p.finish_static_initialization,nullptr))++p.cleanup_failures;
        p.finish_static_initialization=nullptr;
    }
    (void)PluginResources::Drain(&p);
    if(!PluginObjects::Drain(&p))++p.cleanup_failures;
    if(!PluginModels::Drain(&p))++p.cleanup_failures;
    p.stopping=stopping;
    p.error=reason;discard(p);
}
void load(Plugin& p){
    if(p.loaded){
        if(!p.active||!p.run){p.error=0x1001a;return;}
        if(running(p))return;
        if(!PluginObjects::Drain(&p)){p.error=0x10026;++p.cleanup_failures;return;}
        if(!PluginModels::Drain(&p)){p.error=0x10025;++p.cleanup_failures;return;}
        if(!ScriptManager::Register(p.run)){p.error=0x10009;return;}
        for(uint32_t i=0;i<p.additional_count;++i)if(!ScriptManager::Register(p.additional[i])){
            stop_scripts(p);p.error=0x10009;return;
        }
        PluginCallbacks::Enable(&p,true);
        p.error=0;p.stopped=false;p.cleanup_done=false;p.step=7;return;
    }
    p.error=0;p.pending_count=0;p.additional_count=0;
    if(resident_count()>=RuntimeConfig::Residents()){p.error=0x10015;return;}
    struct Reservation {
        uint32_t token=ScriptManager::ReserveSlot();
        SlotStore<uint32_t,16> extra{};uint32_t count=0;
        ~Reservation(){ScriptManager::ReleaseReserved(token);for(uint32_t i=0;i<count;++i)ScriptManager::ReleaseReserved(extra[i]);}
    } reservation;
    if(!reservation.token){p.error=0x10009;return;}
    p.step=1;Nro h{};
    { Storage disk;if(!disk.mounted){p.error=disk.error;return;}
    char path[128]{};filename(path,"plugins/",p.filename);size_t size=0;
    if(!disk.Size(path,size)||size<0x1000||size%4096){p.error=disk.error?disk.error:0x10001;return;}
    if(size>RuntimeConfig::ModuleImageBytes()){p.error=0x10023;return;}
    if(memory_used()+2*(size+4096)+4096>RuntimeConfig::MemoryBytes()){p.error=0x10016;return;}
    p.image_bytes=size;
    if(!allocate(p.image,size)){p.error=0x10002;return;}
    size_t got=0;if(!disk.Read(path,reinterpret_cast<void*>(p.image),size,got)||got!=size){fail(p,disk.error?disk.error:0x10003);return;}
    h=*reinterpret_cast<const Nro*>(p.image);
    if(h.magic!=0x304f524e||h.version||h.flags||h.size!=size||h.text||h.text_bytes<0x1000||h.text_bytes%4096||
       h.ro!=h.text_bytes||h.ro_bytes%4096||uint64_t(h.ro)+h.ro_bytes!=h.data||h.data_bytes%4096||uint64_t(h.data)+h.data_bytes!=size||
       h.bss%4096||h.mod<0x80||uint64_t(h.mod)+28>size||*reinterpret_cast<const uint32_t*>(p.image+h.mod)!=0x30444f4d){fail(p,0x10004);return;}
    if(h.bss>RuntimeConfig::ModuleBssBytes()){fail(p,0x10024);return;}
    } // Close/unmount the input file session before plugin initialization.
    const auto* raw=reinterpret_cast<const uint8_t*>(p.image);
    const int64_t dynamic=int64_t(h.mod)+*reinterpret_cast<const int32_t*>(raw+h.mod+4);
    if(dynamic<0||uint64_t(dynamic)>p.image_bytes-16){fail(p,0x1000c);return;}
    bool ended=false;
    for(size_t at=size_t(dynamic);at+16<=p.image_bytes;at+=16){
        const auto* tag=reinterpret_cast<const uint64_t*>(raw+at);
        if(!tag[0]){ended=true;break;}
        if((tag[0]==12||tag[0]==13||tag[0]==25||tag[0]==26||tag[0]==32)&&tag[1]){fail(p,0x1000c);return;}
    }
    if(!ended){fail(p,0x1000c);return;}
    p.bss_bytes=h.bss?h.bss:4096;p.text_bytes=h.text_bytes;
    if(memory_used()+2*p.bss_bytes+4096>RuntimeConfig::MemoryBytes()){fail(p,0x10016);return;}
    if(!allocate(p.bss,p.bss_bytes)||!allocate(p.nrr,4096)){fail(p,0x10002);return;}
    auto* nrr=reinterpret_cast<uint8_t*>(p.nrr);for(size_t i=0;i<4096;++i)nrr[i]=0;
    *reinterpret_cast<uint32_t*>(nrr)=0x3052524e;*reinterpret_cast<uint64_t*>(nrr+0x330)=0x0100b00b51230000ULL;
    *reinterpret_cast<uint32_t*>(nrr+0x338)=4096;*reinterpret_cast<uint32_t*>(nrr+0x340)=0x350;*reinterpret_cast<uint32_t*>(nrr+0x344)=1;
    sdk_call<void(*)(void*,size_t,const void*,size_t)>(binding::sha256)(nrr+0x350,32,reinterpret_cast<void*>(p.image),p.image_bytes);
    p.step=2;p.error=sdk_call<uint32_t(*)(void*,const void*)>(binding::ro_register)(p.registration,nrr);
    if(p.error){discard(p);return;}p.registered=true;
    p.step=3;p.error=sdk_call<uint32_t(*)(void*,const void*,void*,size_t,int)>(binding::ro_load)(p.module,reinterpret_cast<void*>(p.image),reinterpret_cast<void*>(p.bss),p.bss_bytes,1);
    if(p.error){discard(p);return;}p.loaded=true;
    uintptr_t symbol=0;p.step=4;p.error=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol)(&symbol,p.module,"shvPluginQuery");
    MemoryInfo mi{};uint32_t mempage=0;
    if(p.error||!symbol||sh_query_memory(&mi,&mempage,symbol)||!Memory::IsExecutable(symbol)){fail(p,p.error?p.error:0x10005);return;}
    p.base=mi.address;
    uint32_t mapped_magic=0,mapped_size=0;
    if(!code(p,symbol)||!Memory::Read(p.base+0x10,mapped_magic)||mapped_magic!=0x304f524e||!Memory::Read(p.base+0x18,mapped_size)||mapped_size!=p.image_bytes){fail(p,0x10005);return;}
    const auto* descriptor=reinterpret_cast<const ShvNxPlugin*(*)()>(symbol)();
    if(!NativeInvoker::CanYield()){
        NativeInvoker::AbandonCalls();fail(p,0x1001b);return;
    }
    if(!Memory::IsReadable(reinterpret_cast<uintptr_t>(descriptor),sizeof(*descriptor))||descriptor->size!=sizeof(*descriptor)||descriptor->abi!=SHV_NX_PLUGIN_ABI_VERSION||descriptor->caller_abi!=SHV_NX_CALLER_ABI_VERSION||descriptor->runtime_abi!=SHV_NX_RUNTIME_ABI_VERSION||!basename(descriptor->id,32,false)||!code(p,reinterpret_cast<uintptr_t>(descriptor->initialize))||!code(p,reinterpret_cast<uintptr_t>(descriptor->run))){fail(p,0x10006);return;}
    copy(p.id,descriptor->id);p.run=descriptor->run;
    for(auto& other:plugins)if(&other!=&p&&other.loaded&&other.id[0]&&same_id(p.id,other.id)){fail(p,0x10007);return;}
    p.tls=sh_get_thread_pointer();
    p.api={sizeof(ShvNxApi),SHV_NX_PLUGIN_ABI_VERSION,SHV_NX_CALLER_ABI_VERSION,SHV_NX_RUNTIME_ABI_VERSION,&p,
        ::nativeInvokeContext,::getNativeCallStatus,::getLastNativeHash,::nativeIsAvailable,::scriptWait,register_native,write_data,read_data,
        ::nativeInit,::nativePush64,::nativeCall,::nativeGetCallContext,::nativeCallChecked,::getNativeHandler};
    p.memory={sizeof(ShvNxMemory),SHV_NX_MEMORY_ABI_VERSION,heap_allocate,heap_reallocate,heap_free,heap_size,heap_stats,heap_trim};
    p.files={sizeof(ShvNxFiles),SHV_NX_FILES_ABI_VERSION,file_size<Root::Settings>,file_read<Root::Settings>,file_write,file_create,file_directory};
    p.catalog={sizeof(ShvNxCatalog),SHV_NX_CATALOG_ABI_VERSION,catalog_list<Root::Settings>,
        file_size<Root::Assets>,file_read<Root::Assets>,catalog_list<Root::Assets>};
    p.mutations={sizeof(ShvNxFileMutations),SHV_NX_FILE_MUTATIONS_ABI_VERSION,file_rename,file_delete,file_resize};
    p.resources={sizeof(ShvNxResources),SHV_NX_RESOURCES_ABI_VERSION,resource_register,resource_release,resource_forget,resource_active,resource_pinned,resource_count};
    p.profile={sizeof(ShvNxProfile),SHV_NX_PROFILE_ABI_VERSION,profile_get};
    uintptr_t bind_profile=0;
    const auto profile_result=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol)(&bind_profile,p.module,"shvPluginBindProfile");
    if(!profile_result&&bind_profile){
        if(!code(p,bind_profile)||!reinterpret_cast<bool(*)(const ShvNxProfile*)>(bind_profile)(&p.profile)){
            fail(p,0x10006);return;
        }
        if(!NativeInvoker::CanYield()){NativeInvoker::AbandonCalls();fail(p,0x1001b);return;}
    }
    uintptr_t bind_resources=0;
    const auto resources_result=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol)(&bind_resources,p.module,"shvPluginBindResources");
    if(!resources_result&&bind_resources){
        if(!code(p,bind_resources)||!reinterpret_cast<bool(*)(const ShvNxResources*)>(bind_resources)(&p.resources)){
            fail(p,0x10006);return;
        }
        if(!NativeInvoker::CanYield()){NativeInvoker::AbandonCalls();fail(p,0x1001b);return;}
    }
    uintptr_t bind_mutations=0;
    const auto mutations_result=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol)(&bind_mutations,p.module,"shvPluginBindFileMutations");
    if(!mutations_result&&bind_mutations){
        if(!code(p,bind_mutations)||!reinterpret_cast<bool(*)(const ShvNxFileMutations*)>(bind_mutations)(&p.mutations)){
            fail(p,0x10006);return;
        }
        if(!NativeInvoker::CanYield()){NativeInvoker::AbandonCalls();fail(p,0x1001b);return;}
    }
    uintptr_t bind_catalog=0;
    const auto catalog_result=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol)(&bind_catalog,p.module,"shvPluginBindCatalog");
    if(!catalog_result&&bind_catalog){
        if(!code(p,bind_catalog)||!reinterpret_cast<bool(*)(const ShvNxCatalog*)>(bind_catalog)(&p.catalog)){
            fail(p,0x10006);return;
        }
        if(!NativeInvoker::CanYield()){NativeInvoker::AbandonCalls();fail(p,0x1001b);return;}
    }
    uintptr_t bind_files=0;
    const auto files_result=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol)(&bind_files,p.module,"shvPluginBindFiles");
    if(!files_result&&bind_files){
        if(!code(p,bind_files)||!reinterpret_cast<bool(*)(const ShvNxFiles*)>(bind_files)(&p.files)){
            fail(p,0x10006);return;
        }
        if(!NativeInvoker::CanYield()){NativeInvoker::AbandonCalls();fail(p,0x1001b);return;}
    }
    uintptr_t bind_memory=0;
    const auto memory_result=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol)(&bind_memory,p.module,"shvPluginBindMemory");
    if(!memory_result&&bind_memory){
        if(!code(p,bind_memory)||!reinterpret_cast<bool(*)(const ShvNxMemory*)>(bind_memory)(&p.memory)){
            fail(p,0x10006);return;
        }
        if(!NativeInvoker::CanYield()){NativeInvoker::AbandonCalls();fail(p,0x1001b);return;}
    }
    uint64_t capabilities=SHV_NX_CAP_MULTIPLE_SCRIPTS|SHV_NX_CAP_CONTROL_CALLBACKS|SHV_NX_CAP_RENDER_CALLBACKS|SHV_NX_CAP_PLUGIN_MEMORY|
        SHV_NX_CAP_TARGET_IDENTITY|SHV_NX_CAP_RUNTIME_DIAGNOSTICS|SHV_NX_CAP_STATIC_INITIALIZATION;
    if(EngineApi::Verified())capabilities|=SHV_NX_CAP_ENTITY_ENUMERATION|SHV_NX_CAP_SCRIPT_GLOBALS|SHV_NX_CAP_ENTITY_POINTERS|SHV_NX_CAP_CUSTOM_TEXTURES|SHV_NX_CAP_TEXTURE_INFO;
    if(EngineApi::KeyboardSupported())capabilities|=SHV_NX_CAP_KEYBOARD_CALLBACKS|SHV_NX_CAP_KEYBOARD_POLLING;
    if(PluginModels::Supported())capabilities|=SHV_NX_CAP_MODEL_LEASES;
    if((capabilities&SHV_NX_CAP_MODEL_LEASES)&&PluginObjects::Supported())capabilities|=SHV_NX_CAP_LOCAL_OBJECTS;
    p.extensions={sizeof(ShvNxExtensions),SHV_NX_EXTENSIONS_ABI_VERSION,capabilities,register_script,unregister_script,enumerate,global_ptr,entity_ptr,callback,create_texture,draw_texture,
        target_info,::getScriptHookVersion,::getScriptRuntimeStatus,runtime_info,key_state,
        request_model,model_status,release_model,create_object,object_handle,delete_object,texture_info};
    uintptr_t bind_extensions=0;
    const auto extensions_result=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol)(&bind_extensions,p.module,"shvPluginBindExtensions");
    if(!extensions_result&&bind_extensions){
        if(!code(p,bind_extensions)||!reinterpret_cast<bool(*)(const ShvNxExtensions*)>(bind_extensions)(&p.extensions)){
            fail(p,0x10006);return;
        }
        if(!NativeInvoker::CanYield()){NativeInvoker::AbandonCalls();fail(p,0x1001b);return;}
    }
    uintptr_t finish_static=0, check_static=0;
    const auto resolve=sdk_call<uint32_t(*)(uintptr_t*,const void*,const char*)>(binding::ro_symbol);
    const bool has_finish=!resolve(&finish_static,p.module,"shvPluginFinishStaticInitialization")&&finish_static;
    const bool has_check=!resolve(&check_static,p.module,"shvPluginStaticInitializationSucceeded")&&check_static;
    if(has_finish!=has_check||(has_finish&&(!code(p,finish_static)||!code(p,check_static)))){fail(p,0x10006);return;}
    if(has_finish)p.finish_static_initialization=reinterpret_cast<ShvNxResourceCleanup>(finish_static);
    uintptr_t stop=0;
    if(!resolve(&stop,p.module,"shvPluginStop")&&stop){
        if(!code(p,stop)){fail(p,0x10006);return;}
        p.cleanup=reinterpret_cast<ScriptFunction>(stop);
    }else p.cleanup=nullptr;
    p.step=5;
    // Stage custom handlers until initialization succeeds. A failed initializer
    // cannot publish a dangling callback into any script's native table.
    const auto initialize_start=sh_get_tick();
    const bool initialized=descriptor->initialize(&p.api);
    PluginLoader::RecordTime(&p,3,sh_get_tick()-initialize_start);
    if(!NativeInvoker::CanYield()){
        NativeInvoker::AbandonCalls();fail(p,0x1001b);return;
    }
    const bool static_ready=!has_check||reinterpret_cast<bool(*)()>(check_static)();
    if(!NativeInvoker::CanYield()){NativeInvoker::AbandonCalls();fail(p,0x1001b);return;}
    if(!initialized||!static_ready){fail(p,0x10008);return;}
    for(uint32_t i=0;i<p.additional_count;++i){
        if(!reservation.extra.Ensure(reservation.count)){fail(p,0x10002);return;}
        const auto token=ScriptManager::ReserveSlot();
        if(!token){fail(p,0x10009);return;}
        reservation.extra[reservation.count++]=token;
    }
    if(NativeTable::s_customNativeCount+p.pending_count>NativeTable::MaxCustomNatives){fail(p,0x1000e);return;}
    for(uint32_t i=0;i<p.pending_count;++i)if(NativeTable::GetHandler(p.pending[i].hash)){fail(p,0x1000e);return;}
    // Keep the image resident from the first published pointer onward, even
    // if a later registration unexpectedly fails.
    if(p.pending_count)p.published=true;
    for(uint32_t i=0;i<p.pending_count;++i)if(!NativeTable::RegisterCustom(p.pending[i].hash,p.pending[i].handler)){fail(p,0x1000e);return;}
    p.run=descriptor->run;
    p.step=6;if(!ScriptManager::CommitReserved(reservation.token,p.run)){fail(p,0x10009);return;}
    for(uint32_t i=0;i<p.additional_count;++i)if(!ScriptManager::CommitReserved(reservation.extra[i],p.additional[i])){
        fail(p,0x10009);return;
    }
    if(p.finish_static_initialization){
        uint8_t committed=1;
        if(!ScriptManager::RunResourceCleanup(p.finish_static_initialization,&committed)){
            p.finish_static_initialization=nullptr;fail(p,0x10008);return;
        }
        p.finish_static_initialization=nullptr;
    }
    p.active=true;PluginCallbacks::Enable(&p,!p.kill_queued);p.loaded_policy=p.policy;p.step=7;
}
bool better(const Candidate& a,const Candidate& b){
    if(a.policy!=b.policy)return a.policy>b.policy;
    return less(a.canonical,b.canonical);
}
void discover_plugin(const DirectoryEntry& entry,void*){
    Candidate next{};if(!parse_name(entry.name,next.canonical,next.policy))return;
    copy(next.filename,entry.name);++discovered;if(next.policy==Disabled)++disabled;
    // Build a separate snapshot. A directory failure must not make the live
    // catalogue appear deleted or apply only part of a suffix change.
    for(size_t i=0;i<candidate_count;++i)if(same_id(candidates[i].canonical,next.canonical)){
        candidates[i].conflict=true;return;
    }
    size_t at=candidate_count;
    if(!candidates.Ensure(candidate_count)){error=0x10002;return;}
    ++candidate_count;
    while(at&&better(next,candidates[at-1])){candidates[at]=candidates[at-1];--at;}
    candidates[at]=next;
}
void discover_binding(const DirectoryEntry& entry,void* context){
    const char* name=entry.name;if(!basename(name,64,true)||!suffix(name,".snb"))return;
    auto& disk=*static_cast<Storage*>(context);char path[128]{};filename(path,"bindings/",name);size_t bytes=0;
    if(!disk.Read(path,manifest_buffer,sizeof(manifest_buffer),bytes)||!NativeManifest::Import(manifest_buffer,bytes))error=0x1000a;
}
bool any_queued(){for(const auto& p:plugins)if(p.queued||p.kill_queued)return true;return false;}
void scan(){
    error=0;discovered=disabled=skipped=0;plugin_entries=binding_entries=0;candidate_count=0;
    {
        Storage disk;if(!disk.mounted){error=disk.error;return;}
        size_t bytes=0;if(disk.Read("native-bindings.bin",manifest_buffer,sizeof(manifest_buffer),bytes)){
            if(!NativeManifest::Import(manifest_buffer,bytes))error=0x1000a;
        }
        if(!disk.Scan("bindings",directory,16,discover_binding,&disk,binding_entries)){error=disk.error;return;}
        if(!disk.Scan("plugins",directory,16,discover_plugin,nullptr,plugin_entries)){error=disk.error;return;}
    }
    if(error==0x10002)return;
    for(size_t i=0;i<count;++i){plugins[i].present=false;plugins[i].conflict=false;}
    // Reconcile every existing owner before looking for reusable rows. Resident
    // objects keep their addresses and catalogue indices across rescans.
    for(size_t i=0;i<candidate_count;++i){auto& next=candidates[i];
        for(size_t j=0;j<count;++j){auto& p=plugins[j];
            if(!same_id(p.canonical,next.canonical))continue;
            p.present=true;p.policy=next.policy;p.conflict=next.conflict;
            copy(p.filename,next.filename);next.canonical[0]=0;break;
        }
    }
    for(size_t i=0;i<candidate_count;++i){
        if(!candidates[i].canonical[0])continue;
        size_t slot=count;
        // Reuse missing, unpublished rows at any catalogue size. Published
        // owner tokens never move, including after removal from the SD card.
        for(size_t j=0;j<count;++j){const auto& p=plugins[j];
            if(!p.present&&!p.loaded&&!p.registered&&!p.published&&!p.image&&!p.queued){slot=j;break;}
        }
        if(slot==count){if(!plugins.Ensure(count)){error=0x10002;return;}++count;}
        auto& p=plugins[slot];auto retained=p.additional;p={};p.additional=retained;for(auto& fn:p.additional)fn=nullptr;copy(p.filename,candidates[i].filename);copy(p.canonical,candidates[i].canonical);
        p.policy=candidates[i].policy;p.present=true;p.conflict=candidates[i].conflict;
        p.queued=p.policy==Auto&&!p.conflict;
    }
    for(size_t i=0;i<count;++i){auto& p=plugins[i];
        if(p.conflict){p.error=0x10017;p.queued=false;}
        else if(!p.present){p.error=0x10018;p.queued=false;}
        else if(p.error==0x10017||p.error==0x10018)p.error=0;
    }
}
}
uint32_t PluginLoader::Loaded(){return uint32_t(resident_count());}
void PluginLoader::InvalidateReport(){reported=false;}
bool PluginLoader::Pending(){return stage!=3||!reported||rescan_requested||any_queued()||PluginCallbacks::Active()||PluginTextures::Active()||running_changed();}
void PluginLoader::Tick(){
    if(!Memory::ResolveSdk())return;
    const auto tls=sh_get_thread_pointer();if(owner_tls&&owner_tls!=tls)return;owner_tls=tls;
    uint32_t frame=0;if(!Memory::Read(Memory::s_mainBase+binding::game_frame_counter,frame))return;
    if(frame_seen&&frame==last_frame)return;
    frame_seen=true;last_frame=frame;
    RuntimeConfig::LoadOnce();
    // This callback runs before scheduler dispatch, after the previous native
    // invocation has returned. Cancel only this plugin's cooperative entry;
    // its module, published handlers and other plugins remain untouched.
    for(auto& p:plugins)if(p.kill_queued||(p.active&&!p.cleanup_done&&!running(p))){
        const bool killed=p.kill_queued;
        p.kill_queued=false;p.stopping=true;stop_scripts(p);PluginCallbacks::Enable(&p,false);PluginTextures::Stop(&p);p.stopped=killed;p.cleanup_done=true;
        if(p.cleanup){const auto started=sh_get_tick();++p.cleanup_calls;if(!ScriptManager::RunCleanup(p.cleanup))++p.cleanup_failures;RecordTime(&p,2,sh_get_tick()-started);}
        if(!PluginResources::Drain(&p))++p.cleanup_failures;
        if(!PluginObjects::Drain(&p))++p.cleanup_failures;
        if(!PluginModels::Drain(&p))++p.cleanup_failures;
        p.stopping=false;reported=false;
    }
    if(!stage||rescan_requested){
        rescan_requested=false;scan();scan_error=error;
        if(++scan_generation==0)++scan_generation;
        reported=false;stage=any_queued()?1:3;
        if(stage==3)Report();
        return;
    }
    if(stage==3&&any_queued())stage=ro_ready?2:1;
    if(stage==1){
        if(!ro_ready){uintptr_t client=0;
            if(!Memory::Read(Memory::s_sdkBase+binding::ro_client,client)){error=0x1000b;stage=3;}
            else {
                if(!client)sdk_call<void(*)()>(binding::ro_initialize)();
                if(!Memory::Read(Memory::s_sdkBase+binding::ro_client,client)||!Memory::IsReadable(client,0x20)){error=0x1000b;stage=3;}
                else ro_ready=true;
            }
            if(!ro_ready){for(auto& p:plugins)if(p.queued){p.queued=false;p.error=error;}Report();return;}
        }
        stage=2;return;
    }
    if(stage==2){
        for(size_t i=0;i<count;++i){auto& p=plugins[i];if(!p.queued)continue;
            p.queued=false;
            if(!p.present)p.error=0x10018;
            else if(p.conflict)p.error=0x10017;
            else if(p.policy==Disabled)p.error=0x10014;
            else load(p);
            (void)NativeTable::EnsureEngineRegistration();reported=false;break;
        }
        if(!any_queued()){stage=3;Report();}
        return;
    }
    if(stage==3&&running_changed())reported=false;
    if(stage==3&&!reported)Report();
}
void PluginLoader::Report(){
    if(reported)return;
    // Only the owner thread writes reports. Keep catalogue storage off the game stack.
    static char report[16384];
    size_t n=0;bool clipped=false;
    auto append=[&](const char* s){while(*s){if(n+32>=sizeof(report)){clipped=true;return;}report[n++]=*s++;}};
    auto field=[&](const char* key,uint64_t v){append(key);append("=0x");char tmp[16];unsigned at=0;do{tmp[at++]="0123456789abcdef"[v&15];v>>=4;}while(v);while(at){char digit[2]={tmp[--at],0};append(digit);}append("\n");};
    append("ScriptHookV-NX runtime completion test 1\n");field("loader_stage",stage);
    field("extension_abi",SHV_NX_EXTENSIONS_ABI_VERSION);field("engine_api_verified",EngineApi::Verified());
    field("settings_layout",2);
    append("loader_stage_name=");append(stage==3?"complete":stage==2?"loading_plugins":stage==1?"initializing_loader":"discovering_plugins");append("\n");
    field("loader_error",error);append("loader_error_name=");append(error_name(error,0));append("\n");
    field("plugins_found",count);field("plugins_discovered",discovered);field("plugins_loaded",resident_count());field("plugins_skipped",skipped);field("plugins_disabled",disabled);
    field("plugin_scan_generation",scan_generation);field("plugin_scan_error",scan_error);
    field("plugin_directory_entries",plugin_entries);field("binding_directory_entries",binding_entries);field("native_manifests",NativeManifest::Count());
    field("resident_limit",RuntimeConfig::Residents());field("plugin_memory_budget",RuntimeConfig::MemoryBytes());field("plugin_memory_accounted",memory_used());field("last_action_error",last_action_error);
    field("textures_cached",PluginTextures::Count());field("texture_metadata_bytes",PluginTextures::MetadataBytes());
    field("callback_bindings",PluginCallbacks::Count());field("callback_metadata_bytes",PluginCallbacks::MetadataBytes());
    field("model_leases",PluginModels::Count());field("model_metadata_bytes",PluginModels::MetadataBytes());
    field("local_objects",PluginObjects::Count());field("object_metadata_bytes",PluginObjects::MetadataBytes());
    field("resource_metadata_bytes",PluginResources::MetadataBytes());
    field("heap_metadata_bytes",PluginHeap::MetadataBytes());field("heap_block_capacity",PluginHeap::BlockCapacity());
    field("heap_arena_capacity",PluginHeap::ArenaCapacity());field("heap_lookup_capacity",PluginHeap::LookupCapacity());
    field("module_image_limit",RuntimeConfig::ModuleImageBytes());field("module_bss_limit",RuntimeConfig::ModuleBssBytes());
    uint32_t cleanup_count=0,cleanup_errors=0;for(const auto& p:plugins){cleanup_count+=p.cleanup_calls;cleanup_errors+=p.cleanup_failures;}
    field("cleanup_callbacks",cleanup_count);field("cleanup_failures",cleanup_errors);
    field("script_slot_limit",ScriptManager::SlotLimit());field("script_stack_bytes",ScriptManager::StackBytes);
    field("runtime_config_state",RuntimeConfig::State());field("runtime_config_error",RuntimeConfig::Error());
    field("runtime_config_applied_mask",RuntimeConfig::AppliedMask());field("runtime_config_invalid_mask",RuntimeConfig::InvalidMask());
    field("runtime_config_automatic_mask",RuntimeConfig::AutomaticMask());field("runtime_metadata_bytes",RuntimeConfig::MetadataBytes());field("runtime_metadata_error",RuntimeConfig::MetadataError());
    field("runtime_config_stack_error",RuntimeConfig::StackError());field("script_stack_allocated_bytes",ScriptManager::StackAllocationBytes());
    field("default_resident_limit",SHVNX_DEFAULT_RESIDENT_PLUGINS);field("default_script_slots",SHVNX_DEFAULT_SCRIPT_SLOTS);field("default_plugin_memory_mib",SHVNX_DEFAULT_PLUGIN_MEMORY_MIB);
    field("resident_limit_ceiling",SHVNX_MAX_RESIDENT_PLUGINS);field("script_slots_ceiling",SHVNX_MAX_SCRIPT_SLOTS);field("plugin_memory_mib_ceiling",SHVNX_MAX_PLUGIN_MEMORY_MIB);
    field("default_module_image_mib",SHVNX_DEFAULT_MODULE_IMAGE_MIB);field("default_module_bss_mib",SHVNX_DEFAULT_MODULE_BSS_MIB);
    field("module_image_mib_ceiling",SHVNX_MAX_MODULE_IMAGE_MIB);field("module_bss_mib_ceiling",SHVNX_MAX_MODULE_BSS_MIB);
    field("policy_request_slot",policy_slot);field("policy_requested",policy_requested);field("policy_previous",policy_previous);field("policy_effective",policy_effective);
    field("policy_rename_attempted",policy_rename_attempted);field("policy_rename_result",policy_rename_result);field("policy_readback_flags",policy_postcheck);
    uint32_t running_count=0;for(size_t i=0;i<count;++i)if(IsRunning(uint32_t(i)))++running_count;
    field("plugins_running",running_count);
    for(size_t i=0;i<count;++i){const auto& p=plugins[i];append("plugin=");append(p.filename);append("\n");field("slot",i);field("policy",p.policy);field("resident",p.loaded);field("running",IsRunning(uint32_t(i)));field("kill_queued",p.kill_queued);field("stopped",p.stopped);field("queued",p.queued);field("present",p.present);
        field("step",p.step);append("step_name=");append(step_name(p.step));append("\n");field("error",p.error);append("error_name=");append(error_name(p.error,p.step));append("\n");
        field("additional_entries",p.additional_count);field("callbacks_active",PluginCallbacks::Active(const_cast<Plugin*>(&p)));
        field("callback_bindings",PluginCallbacks::Count(const_cast<Plugin*>(&p)));
        field("callback_failures",PluginCallbacks::Failures(const_cast<Plugin*>(&p)));field("texture_memory_bytes",PluginTextures::Bytes(const_cast<Plugin*>(&p)));
        field("textures_cached",PluginTextures::Count(const_cast<Plugin*>(&p)));
        field("model_leases",PluginModels::Count(const_cast<Plugin*>(&p)));
        field("local_objects",PluginObjects::Count(const_cast<Plugin*>(&p)));
        field("resource_count",PluginResources::Count(const_cast<Plugin*>(&p)));field("resource_failures",PluginResources::Failures(const_cast<Plugin*>(&p)));
        field("resource_capacity",PluginResources::Capacity(const_cast<Plugin*>(&p)));}
    // Leave room for a complete clipping field even when the body reaches its cap.
    const char* tail=clipped?"report_clipped=1\n":"report_clipped=0\n";while(*tail&&n+1<sizeof(report))report[n++]=*tail++;
    // A persistent SD failure must not mount/write every game frame. A new
    // scan or manager action explicitly requests another bounded attempt.
    for(auto& p:plugins)p.reported_running=p.loaded&&p.active&&running(p);
    reported=true;Storage disk;(void)disk.Write("loader-report.txt",report,n);
}
uint32_t PluginLoader::Count(){return uint32_t(count);}
bool PluginLoader::IsListed(uint32_t idx){return idx<count&&(plugins[idx].present||plugins[idx].loaded||plugins[idx].registered||plugins[idx].published||plugins[idx].image);}
uint32_t PluginLoader::ScanGeneration(){return scan_generation;}
uint32_t PluginLoader::ScanError(){return scan_error;}
bool PluginLoader::ScanPending(){return rescan_requested||!stage;}
void PluginLoader::RecordTime(void* owner,uint32_t kind,uint64_t ticks){
    if(kind>=4)return;
    for(auto& p:plugins)if(owner==&p){
        auto& t=p.timing[kind];if(t.calls!=UINT64_MAX)++t.calls;
        t.total=ticks>UINT64_MAX-t.total?UINT64_MAX:t.total+ticks;
        if(ticks>t.worst)t.worst=ticks;
        return;
    }
}
void PluginLoader::RecordScriptTime(ScriptFunction function,uint64_t ticks){
    const auto address=reinterpret_cast<uintptr_t>(function);
    for(auto& p:plugins)if(p.loaded&&address>=p.base+0x80&&address-p.base<p.text_bytes){RecordTime(&p,0,ticks);return;}
}
bool PluginLoader::GetTiming(uint32_t idx,uint32_t kind,uint64_t& calls,uint64_t& totalUs,uint64_t& worstUs){
    if(!own_thread()||idx>=count||kind>=4)return false;
    const auto& t=plugins[idx].timing[kind];calls=t.calls;
    // 19.2 MHz Horizon counter; avoid overflow when converting saturated totals.
    totalUs=(t.total/96)*5+((t.total%96)*5)/96;
    worstUs=(t.worst/96)*5+((t.worst%96)*5)/96;
    return true;
}
void PluginLoader::CallbackFailed(){reported=false;}
const char* PluginLoader::GetFilename(uint32_t idx){return idx<count?plugins[idx].filename:"";}
const char* PluginLoader::GetId(uint32_t idx){if(idx>=count)return "";return plugins[idx].id[0]?plugins[idx].id:plugins[idx].canonical;}
bool PluginLoader::GetInfo(uint32_t idx,uint32_t& status,uint32_t& memKb,uint32_t& step,uint32_t& err){
    if(idx>=count)return false;
    const auto& p=plugins[idx];
    if(p.queued||p.kill_queued)status=3;
    else if(p.error)status=2;
    else if(p.loaded&&p.active&&!IsRunning(idx))status=p.stopped?6:7;
    else if(p.loaded&&p.active)status=p.policy==p.loaded_policy?1:5;
    else if(p.loaded)status=5;
    else if(p.policy==Disabled)status=0;
    else status=4;
    memKb=uint32_t((memory_cost(p)+PluginTextures::Bytes(const_cast<Plugin*>(&p)))/1024);step=p.step;err=p.error;return true;
}
const char* PluginLoader::GetStatusText(uint32_t idx){
    if(idx>=count)return "UNKNOWN";
    const auto& p=plugins[idx];
    if(p.kill_queued)return "STOP QUEUED - CODE STAYS RESIDENT";
    if(p.queued)return p.loaded?"RESTART QUEUED":"LOAD QUEUED";
    if(p.error)return error_name(p.error,p.step);
    if(p.loaded&&p.active&&!IsRunning(idx))return p.stopped?"STOPPED - LOAD NOW TO RESTART":"FINISHED - LOAD NOW TO RESTART";
    if(p.loaded)return p.policy!=p.loaded_policy?"LOADED - POLICY APPLIES NEXT LAUNCH":"LOADED - RESIDENT UNTIL EXIT";
    return p.policy==Disabled?"DISABLED":p.policy==Manual?"MANUAL - SELECT LOAD NOW":"AUTO - SELECT LOAD NOW OR RESTART";
}
uint32_t PluginLoader::GetPolicy(uint32_t idx){return idx<count?plugins[idx].policy:UINT32_MAX;}
uint32_t PluginLoader::LastActionError(){return last_action_error;}
bool PluginLoader::SetPolicy(uint32_t idx,uint32_t policy){
    if(!own_thread())return reject(0x10013);
    policy_slot=idx;policy_requested=policy;policy_previous=policy_effective=UINT32_MAX;
    policy_rename_attempted=false;policy_rename_result=UINT32_MAX;policy_postcheck=0;reported=false;
    if(idx>=count)return reject(0x10012);
    policy_previous=policy_effective=plugins[idx].policy;
    if(policy>Auto)return reject(0x10019);
    auto& p=plugins[idx];
    if(!p.present)return reject(0x10018);
    if(p.conflict)return reject(0x10017);
    if(p.policy==policy){
        Storage disk;size_t bytes=0;char path[128]{};filename(path,"plugins/",p.filename);
        if(!disk.mounted||!disk.Size(path,bytes))return reject(disk.error?disk.error:0x1001d);
        policy_postcheck=1;last_action_error=0;return true;
    }
    char next[64]{};copy(next,p.canonical);size_t at=length(next);
    const char* ending=policy==Disabled?".disabled":policy==Manual?".manual":"";
    while(*ending)next[at++]=*ending++;
    next[at]=0;
    char old_path[128]{},new_path[128]{};filename(old_path,"plugins/",p.filename);filename(new_path,"plugins/",next);
    {
        Storage disk;if(!disk.mounted)return reject(disk.error?disk.error:0x10013);
        const bool renamed=disk.Rename(old_path,new_path);
        policy_rename_attempted=disk.rename_attempted;policy_rename_result=disk.rename_result;policy_postcheck=disk.rename_postcheck;
        if(!renamed)return reject(disk.error?disk.error:0x1001d);
    }
    if(p.policy==Disabled&&disabled)--disabled;
    if(policy==Disabled)++disabled;
    copy(p.filename,next);p.policy=policy;if(policy==Disabled)p.queued=false;
    policy_effective=policy;
    reported=false;last_action_error=0;return true;
}
bool PluginLoader::Toggle(uint32_t idx){
    if(!own_thread())return reject(0x10013);
    if(idx>=count)return reject(0x10012);
    return SetPolicy(idx,(plugins[idx].policy+1)%3);
}
bool PluginLoader::RequestLoad(uint32_t idx){
    if(!own_thread())return reject(0x10013);
    if(idx>=count)return reject(0x10012);
    auto& p=plugins[idx];
    if(p.stopping)return reject(0x10013);
    if(p.policy==Disabled)return reject(0x10014);
    if(p.loaded){
        if(!p.active||!p.run)return reject(p.error?p.error:0x1001a);
        if(!p.kill_queued&&IsRunning(idx)){last_action_error=0;return true;}
        p.queued=true;p.error=0;reported=false;last_action_error=0;return true;
    }
    if(!p.present)return reject(0x10018);
    if(p.conflict)return reject(0x10017);
    if(resident_count()>=RuntimeConfig::Residents())return reject(0x10015);
    p.queued=true;p.error=0;p.step=0;reported=false;last_action_error=0;return true;
}
bool PluginLoader::IsRunning(uint32_t idx){
    return own_thread()&&idx<count&&plugins[idx].loaded&&plugins[idx].active&&running(plugins[idx]);
}
bool PluginLoader::Kill(uint32_t idx){
    if(!own_thread())return reject(0x10013);
    if(idx>=count)return reject(0x10012);
    if(plugins[idx].stopping)return reject(0x10013);
    if(!IsRunning(idx))return reject(0x1001c);
    queue_stop(plugins[idx]);
    last_action_error = 0;
    return true;
}
bool PluginLoader::RescanAndReload(){
    if(!own_thread())return reject(0x10013);
    rescan_requested=true;reported=false;last_action_error=0;return true;
}
bool PluginLoader::ReserveExtraMemory(size_t bytes){
    if(!own_thread()||bytes>RuntimeConfig::MemoryBytes()||memory_used()>RuntimeConfig::MemoryBytes()-bytes)return false;
    extra_memory+=bytes;reported=false;return true;
}
void PluginLoader::ReleaseExtraMemory(size_t bytes){if(own_thread()&&bytes<=extra_memory){extra_memory-=bytes;reported=false;}}
}
