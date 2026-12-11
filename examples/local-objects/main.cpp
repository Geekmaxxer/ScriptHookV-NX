#include "script.h"
#include "shv/text.h"

namespace {
ShvNxLocalObject retained;
Object previous;
unsigned runs;

bool Gone(Object handle) {
    return handle && !ENTITY::DOES_ENTITY_EXIST(handle) && getNativeCallStatus() == NativeCall_Ok;
}

bool Prepare(Object handle) {
    if (!handle) return false;
    ENTITY::FREEZE_ENTITY_POSITION(handle, true);
    if (getNativeCallStatus() != NativeCall_Ok) return false;
    ENTITY::SET_ENTITY_COLLISION(handle, false, false);
    if (getNativeCallStatus() != NativeCall_Ok) return false;
    ENTITY::SET_ENTITY_VISIBLE(handle, false, false);
    return getNativeCallStatus() == NativeCall_Ok;
}

void Run() {
    ++runs;
    const bool clean = runs == 1 || (Gone(previous) && !scriptLocalObjectHandle(retained) &&
        !scriptDeleteLocalObject(retained));
    const bool supported = (getScriptHookCapabilities() & SHV_NX_CAP_LOCAL_OBJECTS) != 0;
    const auto model = Hash(MISC::GET_HASH_KEY("prop_roadcone02a"));
    ShvNxModelLease lease = 0;
    const bool requested = supported && scriptRequestModel(model, &lease);
    for (unsigned frame = 0; requested && frame < 600; ++frame) {
        if (scriptModelStatus(lease) == ShvNxModel_Ready && PLAYER::PLAYER_PED_ID()) break;
        WAIT(0);
    }
    const auto player = PLAYER::PLAYER_PED_ID();
    const bool ready = player && requested && scriptModelStatus(lease) == ShvNxModel_Ready;
    Vector3 position{};
    if (ready) position = ENTITY::GET_ENTITY_COORDS(player, false);
    const bool located = ready && getNativeCallStatus() == NativeCall_Ok;
    position.z += 4.f;
    Vector3 invalid = position;
    invalid.x = __builtin_nanf("");
    const bool rejected = located && !scriptCreateLocalObject(0, position) &&
        !scriptCreateLocalObject(lease, invalid);

    const auto first = located ? scriptCreateLocalObject(lease, position) : 0;
    const Object handle = scriptLocalObjectHandle(first);
    const bool created = Prepare(handle) && ENTITY::GET_ENTITY_MODEL(handle) == model;
    const bool deleted = first && scriptDeleteLocalObject(first) && Gone(handle) &&
        !scriptDeleteLocalObject(first) && !scriptLocalObjectHandle(first);

    const auto external = located ? scriptCreateLocalObject(lease, position) : 0;
    Object other = scriptLocalObjectHandle(external);
    const Object saved = other;
    if (other) ENTITY::DELETE_OBJECT(&other);
    const bool stale = Gone(saved) && !scriptLocalObjectHandle(external) &&
        scriptDeleteLocalObject(external) && !scriptDeleteLocalObject(external);

    retained = located ? scriptCreateLocalObject(lease, position) : 0;
    previous = scriptLocalObjectHandle(retained);
    const bool prepared = Prepare(previous);
    const bool released = scriptReleaseModel(lease) && !scriptCreateLocalObject(lease, position);
    WAIT(0);
    const bool independent = prepared && retained != first && previous == scriptLocalObjectHandle(retained);
    ScriptHook::Util::TextBuffer<256> report;
    report.Add("run=").UInt(runs).Add("\nsupported=").UInt(supported).Add("\nprior_cleanup=").UInt(clean)
        .Add("\nready=").UInt(ready).Add("\ninvalid_rejected=").UInt(rejected)
        .Add("\ncreated=").UInt(created).Add("\ndeleted=").UInt(deleted)
        .Add("\nexternal_delete=").UInt(stale).Add("\nreleased=").UInt(released).Add("\nindependent=").UInt(independent).Add("\n");
    if (report.Complete()) scriptSaveFile("result.txt", report.CStr(), report.Size());
    // Leave the second object managed through a cancellation or natural return.
    for (unsigned frame = 0; frame < 120; ++frame) WAIT(0);
}
}

SHV_NX_PLUGIN("local-objects", Run)
