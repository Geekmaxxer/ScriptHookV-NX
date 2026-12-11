#include "plugin_objects.hpp"
#include "plugin_metadata.hpp"
#include "plugin_models.hpp"
#include "../core/engine_api.hpp"
#include "natives.h"

namespace ScriptHook {
namespace {
using namespace Natives;
struct Record {
    void* owner;
    ShvNxLocalObject id;
    Object handle;
    Hash model;
    uintptr_t identity; // Compare only. Never dereference a saved entity address.
};
SlotStore<Record, 32, 64> objects;
size_t metadata_bytes;
ShvNxLocalObject next_id = UINT64_C(1) << 63;

Record* find(void* owner, ShvNxLocalObject id) {
    if (owner && id) for (auto& object : objects)
        if (object.owner == owner && object.id == id) return &object;
    return nullptr;
}

enum class State { Live, Gone, Unavailable };

State inspect(const Record& object) {
    if (!EngineApi::Context()) return State::Unavailable;
    const bool exists = ENTITY::DOES_ENTITY_EXIST(object.handle);
    if (getNativeCallStatus() != NativeCall_Ok) return State::Unavailable;
    if (!exists) return State::Gone;
    const auto current = EngineApi::EntityAddress(object.handle);
    if (!current) return State::Unavailable;
    if (!object.identity) return State::Unavailable;
    if (current != object.identity) return State::Gone;
    const bool prop = ENTITY::IS_ENTITY_AN_OBJECT(object.handle);
    if (getNativeCallStatus() != NativeCall_Ok) return State::Unavailable;
    if (!prop) return State::Gone;
    const bool managed = ENTITY::IS_ENTITY_A_MISSION_ENTITY(object.handle);
    if (getNativeCallStatus() != NativeCall_Ok) return State::Unavailable;
    if (!managed) return State::Gone;
    const bool belongs = ENTITY::DOES_ENTITY_BELONG_TO_THIS_SCRIPT(object.handle, false);
    if (getNativeCallStatus() != NativeCall_Ok || !belongs) return State::Unavailable;
    const auto model = ENTITY::GET_ENTITY_MODEL(object.handle);
    if (getNativeCallStatus() != NativeCall_Ok) return State::Unavailable;
    return model == object.model ? State::Live : State::Gone;
}

bool remove(Record& object) {
    const auto state = inspect(object);
    if (state == State::Unavailable) return false;
    if (state == State::Live) {
        // Keep the original GUID for verification even if the native clears its argument.
        Object handle = object.handle;
        ENTITY::DELETE_OBJECT(&handle);
        if (getNativeCallStatus() != NativeCall_Ok || inspect(object) != State::Gone) return false;
    }
    object = {};
    return true;
}
}

bool PluginObjects::Supported() {
    return nativeIsAvailable(0x930e64cb0285caecULL) &&
        nativeIsAvailable(0xa6a089369417736eULL) && nativeIsAvailable(0x0a7322c6d0e1a985ULL) &&
        nativeIsAvailable(0x4bda5afd88c085ebULL) && nativeIsAvailable(0xe5965cdf24f93a9fULL) &&
        nativeIsAvailable(0x0086095f1731de17ULL) && nativeIsAvailable(0x15caa6d7b11f1a7cULL) &&
        nativeIsAvailable(0x5a01a43be2689db0ULL) && nativeIsAvailable(0x2886b1bfe0896a9aULL);
}

ShvNxLocalObject PluginObjects::Create(void* owner, ShvNxModelLease lease, Vector3 position) {
    if (!owner || !next_id || !__builtin_isfinite(position.x) ||
        !__builtin_isfinite(position.y) || !__builtin_isfinite(position.z)) return 0;
    Hash model = 0;
    if (PluginModels::Status(owner, lease, &model) != ShvNxModel_Ready ||
        STREAMING::IS_MODEL_A_PED(model) || getNativeCallStatus() != NativeCall_Ok ||
        STREAMING::IS_MODEL_A_VEHICLE(model) || getNativeCallStatus() != NativeCall_Ok) return 0;

    // Reserve tracking space before the first engine side effect.
    size_t slot = 0;
    while (slot < objects.Capacity() && objects[slot].owner) ++slot;
    if (!PluginMetadata::Ensure(objects, slot, metadata_bytes)) return 0;
    const auto handle = OBJECT::CREATE_OBJECT_NO_OFFSET(model, position, false, true, false);
    if (getNativeCallStatus() != NativeCall_Ok || handle <= 0) return 0;
    auto& object = objects[slot];
    const auto identity = EngineApi::EntityAddress(handle);
    if (!identity) {
        // The engine just returned this GUID. Roll it back before yielding.
        Object fresh = handle;
        ENTITY::DELETE_OBJECT(&fresh);
        // Never adopt a later address if immediate rollback could not be confirmed.
        if (ENTITY::DOES_ENTITY_EXIST(handle) || getNativeCallStatus() != NativeCall_Ok)
            object = {owner, next_id++, handle, model, 0};
        return 0;
    }
    object = {owner, next_id++, handle, model, identity};
    return object.id;
}

Object PluginObjects::Handle(void* owner, ShvNxLocalObject id) {
    const auto* object = find(owner, id);
    return object && inspect(*object) == State::Live ? object->handle : 0;
}

bool PluginObjects::Delete(void* owner, ShvNxLocalObject id) {
    auto* object = find(owner, id);
    return object && remove(*object);
}

bool PluginObjects::Drain(void* owner) {
    bool complete = true;
    for (auto& object : objects)
        if (object.owner == owner && !remove(object)) complete = false;
    return complete;
}

size_t PluginObjects::Count(void* owner) {
    size_t count = 0;
    for (const auto& object : objects)
        if (object.owner && (!owner || owner == object.owner)) ++count;
    return count;
}

size_t PluginObjects::MetadataBytes() { return metadata_bytes; }
}
