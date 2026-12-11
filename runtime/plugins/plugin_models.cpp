#include "plugin_models.hpp"
#include "plugin_loader.hpp"
#include "../core/engine_api.hpp"
#include "../core/slot_store.hpp"
#include "natives.h"

namespace ScriptHook {
namespace {
using namespace Natives::STREAMING;
struct Lease {
    void* owner;
    ShvNxModelLease id;
    Hash model;
};
SlotStore<Lease,32,64> leases;
size_t used;
ShvNxModelLease next_id=1;

Lease* find(void* owner,ShvNxModelLease id){
    if(id)for(size_t i=0;i<used;++i){
        auto& lease=leases[i];
        if(lease.owner==owner&&lease.id==id)return &lease;
    }
    return nullptr;
}

bool release(Lease& lease){
    for(size_t i=0;i<used;++i){
        const auto& other=leases[i];
        if(&other!=&lease&&other.owner&&other.model==lease.model){
            lease={};
            return true;
        }
    }
    SET_MODEL_AS_NO_LONGER_NEEDED(lease.model);
    if(getNativeCallStatus()!=NativeCall_Ok)return false;
    lease={};
    return true;
}
}

bool PluginModels::Supported(){
    return EngineApi::Verified()&&nativeIsAvailable(0xd69a0c3662175e68ULL)&&
        nativeIsAvailable(0x0152aa00fa3130f1ULL)&&nativeIsAvailable(0xf1a23b343dfedfd0ULL)&&
        nativeIsAvailable(0x51046eee00e2bbdaULL)&&nativeIsAvailable(0x61adf697df551da6ULL);
}

bool PluginModels::Request(void* owner,Hash model,ShvNxModelLease& result){
    if(!next_id||!model||!EngineApi::Context())return false;
    size_t slot=used;
    bool requested=false;
    for(size_t i=0;i<used;++i){
        const auto& lease=leases[i];
        if(!lease.owner&&slot==used)slot=i;
        if(lease.owner&&lease.model==model)requested=true;
    }
    if(!requested&&(!IS_MODEL_IN_CDIMAGE(model)||getNativeCallStatus()!=NativeCall_Ok||
       !IS_MODEL_VALID(model)||getNativeCallStatus()!=NativeCall_Ok))return false;
    if(slot==leases.Capacity()){
        constexpr size_t bytes=(sizeof(decltype(leases)::Page)+4095)&~size_t(4095);
        if(!PluginLoader::ReserveExtraMemory(bytes))return false;
        const auto before=RuntimeConfig::MetadataBytes();
        const bool ready=leases.Ensure(slot);
        if(RuntimeConfig::MetadataBytes()==before)PluginLoader::ReleaseExtraMemory(bytes);
        if(!ready)return false;
    }
    if(!requested){
        REQUEST_MODEL(model);
        if(getNativeCallStatus()!=NativeCall_Ok)return false;
    }
    if(slot==used)++used;
    leases[slot]={owner,next_id++,model};
    result=leases[slot].id;
    return true;
}

ShvNxModelState PluginModels::Status(void* owner,ShvNxModelLease id){
    const auto* lease=find(owner,id);
    if(!lease||!EngineApi::Context())return ShvNxModel_Unavailable;
    const bool loaded=HAS_MODEL_LOADED(lease->model);
    if(getNativeCallStatus()!=NativeCall_Ok)return ShvNxModel_Unavailable;
    return loaded?ShvNxModel_Ready:ShvNxModel_Loading;
}

bool PluginModels::Release(void* owner,ShvNxModelLease id){
    auto* lease=find(owner,id);
    return lease&&EngineApi::Context()&&release(*lease);
}

bool PluginModels::Drain(void* owner){
    bool complete=true;
    for(size_t i=0;i<used;++i){
        auto& lease=leases[i];
        if(lease.owner==owner&&(!EngineApi::Context()||!release(lease)))complete=false;
    }
    return complete;
}

size_t PluginModels::Count(void* owner){
    size_t count=0;
    for(size_t i=0;i<used;++i){
        const auto& lease=leases[i];
        if(lease.owner&&(!owner||lease.owner==owner))++count;
    }
    return count;
}
}
