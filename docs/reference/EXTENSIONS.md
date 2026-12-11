# SDK extensions ABI 1

The [memory service](../verification/PLUGIN-MEMORY1.md) binds independently
through `shvPluginBindMemory`. Check `scriptMemoryAvailable()` before using it.

These interfaces retain the original 136-byte
`ShvNxApi` or 40-byte plugin descriptor. Existing ABI 1 NROs remain supported.
New shims expose an optional `shvPluginBindExtensions` export; the runtime binds
it before initialization. Query `getScriptHookCapabilities()` before using an
optional feature. Older runtimes return no extension capabilities through the
new shim. The caller, scheduler and plugin ABI numbers remain 1.

The implementation has local ARM64 regression coverage and [matched Switch
acceptance](../../evidence/sdk-parity-test1-20261022/hardware-20261022/console-acceptance.json).
The combined probe passed smooth PNG rotation/colour, controller input, additional
script execution, Kill/Load, NSC/NRO coexistence and game restart checks. Reports
confirm ped/vehicle/object enumeration and player/global pointer availability.
Dynamic pool counts are confirmed during gameplay. Controller input is the
release requirement; USB keyboard support is optional. Separate alpha/expiry and
instrumented performance measurements remain outside that console acceptance.

## Target identity and runtime diagnostics

Use `scriptGetTargetInfo(&target, sizeof(target))` before selecting a table of
build-specific global indices or entity fields. Call it from the plugin owner
thread, including during initialization after `shvBindApi`. The result identifies
the runtime's fingerprint-verified target profile and includes the title ID and
the full 64-character hexadecimal NSO build ID. Compare the complete build ID
against an explicit allowlist. PC game version enums describe a different
executable and cannot validate these offsets.

`getScriptHookVersion()` returns the packed runtime version. `getScriptRuntimeInfo`
returns the scheduler's shared counters, and `getScriptRuntimeStatus()` returns
the last scheduler status. Read these immediately after the operation of
interest. Counters are shared across plugins and wrap at 32 bits.

The original 80-byte extension prefix remains ABI 1. Capability bits
`SHV_NX_CAP_TARGET_IDENTITY` and `SHV_NX_CAP_RUNTIME_DIAGNOSTICS` describe the
optional suffix. An unavailable query returns false and leaves the result buffer
unchanged. Version returns zero and status returns `ScriptRuntime_NoContext`
when the diagnostics suffix is absent. Size mismatches also leave output
unchanged. Older NROs continue to use the original prefix.

See the [working plugin example](../../examples/tutorials/target-identity/README.md).

## Multiple scripts

`scriptRegisterAdditionalThread(Worker)` registers another `void()` cooperative
entry in the current NRO and returns success. `scriptRegisterChecked` does the
same; `scriptRegister` is the void compatibility form. Each entry has a separate
64 KiB stack and uses `WAIT`. All plugins share the configured script-slot limit
(16 by default); additional entries do not increase that limit. Duplicate active
registration is idempotent. Registering an entry that finished starts it again.

Initialization can stage entries before it returns. Failed initialization rolls
back staged entries. Registrations made during dispatch start on a later frame.
Callbacks must point into the owning NRO's executable text. OS-thread creation
and registering code owned by another plugin are unsupported.

`scriptUnregister(Worker)` / `scriptUnregisterChecked(Worker)` cancel that entry.
`scriptUnregisterAll()` queues a whole-plugin stop. The C++ HMODULE overloads
`scriptRegister(module, Worker)`, `scriptRegisterAdditionalThread(module, Worker)`
and `scriptUnregister(module)` use the owning NRO; the module value is ignored.
Kill Process stops the main entry, all additional entries, callbacks and queued
texture draws, then invokes the optional stop callback once. Load Now restarts
retained entries and callbacks. Returning from the main entry alone does not
stop running children or registered callbacks. Cancellation does not unwind
C++ destructors. Close GTA to replace code or reclaim resident mappings.

## Full world enumeration

```cpp
int handles[128];
int count = worldGetAllVehicles(handles, 128);
for (int i=0; i<count; ++i) {
    // Revalidate before using a handle; process only bounded work per tick.
}
```

`worldGetAllPeds`, `worldGetAllVehicles`, `worldGetAllObjects` and
`worldGetAllPickups` inspect the target's complete corresponding entity pool.
They write ordinary four-byte script handles, up to the supplied capacity, and
return the number written. Null/read-only buffers, invalid contexts or capacities
outside 1..65536 return zero. Order follows pool slots, not distance. Results
are snapshots; deletion or streaming can invalidate them after the call.

Entities without GUIDs receive them using the guarded stock allocator, only
while its freelist has room. Existing handles remain enumerable with a full
GUID pool. Entries that cannot safely receive a handle are skipped. Use modest
capacities and scan infrequently to avoid consuming the game's GUID pool.

Pickup enumeration returns pickup **entity GUIDs**, not placement IDs accepted
by `GET_PICKUP_COORDS`/`DOES_PICKUP_EXIST`. Use entity operations on these handles.
The nearby-ped scanner in `shv/world.h` remains useful for cheaper local queries.

## Globals and entity pointers

`getGlobalPtr(index)` returns a writable eight-byte script-global slot, or
null. It validates the target's 64 bank pointers, actual allocated bank sizes
and full writable allocation; unloaded or out-of-range globals return null.
The index is a 24-bit script-global index, not a byte offset. No PC-to-Switch
global-index translation is performed. Do not alter a global without verifying
its exact purpose and lifetime on this target.

`getScriptHandleBaseAddress(handle)` returns `BYTE*` to the live entity or null.
It checks the GUID pool, slot allocation and generation byte. It rejects stale
handles. Returned pointers are borrowed: never free them, retain them across
`WAIT`, or assume PC entity layouts. Reacquire and revalidate after waits,
streaming, deletion, character changes and loading transitions. Neither API
makes arbitrary pointer dereferences or writes safe.

## Keyboard polling

Use `scriptGetKeyState(virtual_key, &flags)` inside a script or callback to
read the current USB keyboard sample. `ShvNxKey_Down` indicates a held key.
`ShvNxKey_Pressed` and `ShvNxKey_Released` describe transitions between
consecutive sampled game frames. Poll every frame for transitions. The first
sample and the first sample after a gap report held state without an edge.
Reads in the same game frame share the same sample and do not consume edges.

Use uppercase ASCII for letters or a supported Windows virtual-key code.
Generic Shift, Ctrl, and Alt combine both sides. The service returns false
and preserves the output on invalid arguments, an unavailable sample, or an
earlier runtime. Check `SHV_NX_CAP_KEYBOARD_POLLING` for support and provide
controller bindings for play without a keyboard. See the
[keyboard polling example](../../examples/keyboard-polling/README.md).

## Model leases

Use `scriptRequestModel(hash, &lease)` to start a nonblocking model request.
On success it writes an owner-scoped handle. Failure preserves the output.
Poll `scriptModelStatus(lease)` from a cooperative script and apply a timeout
before creating an entity. Call `scriptReleaseModel(lease)` when the request
is no longer needed. Releasing a model lease does not delete entities made
from that model.

The runtime combines requests for the same model across participating NROs.
It releases the engine request when the last lease ends. Failed plugin startup,
normal script completion, and **Kill Process** release outstanding leases.
During stop, the plugin's cleanup callbacks can still use their leases before
the runtime drains them. Keep a single ownership path for each request. Mixing
the lease API with raw streaming requests or raw releases for the same model
can interfere with engine request state.

The loader report includes the number of live leases globally and per plugin.
A resident plugin can restart after cleanup completes. If the runtime cannot
release an outstanding engine request during restart, the loader reports
`model_cleanup_incomplete`.

Check `SHV_NX_CAP_MODEL_LEASES` when supporting earlier runtimes.
See the [model lease example](../../examples/model-leases/README.md).

## Temporary local objects

Check `SHV_NX_CAP_LOCAL_OBJECTS` before creating local Story Mode props.
Supply a ready model lease and a finite world position. Creation uses
`CREATE_OBJECT_NO_OFFSET` with networking disabled. Ped and vehicle models
are rejected. Use a known prop model suitable for the current location.

```cpp
// The caller owns a ready lease and supplies the world position.
ShvNxLocalObject prop = scriptCreateLocalObject(lease, position);
if (Object handle = scriptLocalObjectHandle(prop)) {
    ENTITY::FREEZE_ENTITY_POSITION(handle, true);
}
```

The returned token belongs to the creating plugin. Zero indicates failure.
Releasing the lease leaves the prop intact. Reacquire its game handle after
each wait. The runtime checks the GUID, entity identity, type, model and
script ownership before exposing or deleting the prop. Keep the token while
the handle is unavailable. The service cannot adopt existing game entities.

`scriptDeleteLocalObject(prop)` retires a tracked prop, including one already
removed by the engine. Unknown, retired and foreign tokens return false.
A failed ownership check or an unconfirmed delete can leave cleanup pending.
Avoid transferring or releasing mission ownership through raw natives.

After stop callbacks and registered resource cleanup, the runtime drains
local objects before releasing model leases. A restart retries pending cleanup
and reports `object_cleanup_incomplete` if any record remains unresolved.
The loader report includes global and per-plugin `local_objects` counts.
See the [local prop example](../../examples/local-objects/README.md).

## Rendering and PNG textures

`renderCallbackRegister(fn)` registers `void(const ShvNxRenderFrame*)`; the frame
contains size, game frame number, viewport width/height and Horizon ticks.
`presentCallbackRegister(fn)` provides the familiar `void(void*)` spelling, with
the same NX frame pointer. This is **not a DirectX swap chain**, a Windows render
thread hook or a graphics-device API. Both run in the game script frame after
cooperative entries and may use verified GTA HUD natives or `drawTexture`.
The callback/frame pointer is valid only during the call. Never call `WAIT`.

```cpp
int id=createTexture("badge.png"); // zero on failure
// Call from a running script or render callback. Rotation is in turns.
drawTexture(id,0,0,0, .10f,.10f, .5f,.5f, .8f,.2f, 0.f,1.f, 1.f,1.f,1.f,1.f);
```

Use a [relative asset path](DIRECTORY-CATALOG.md#read-only-assets) such as
`skins/default/panel.png`. Both slash styles share the same cache entry.
Older runtimes support flat names only. Use PNG images up
to 1024x1024 and 4 MiB encoded size. PNG CRCs and dimensions are checked;
decoding uses stb_image with bounded allocation. Images are converted to the
target SGA pixel format. Console testing confirmed colours and smooth rotation;
alpha blending has local coverage but still needs a separate console check.
Load once outside callbacks. A missing file returns zero without drawing.

When `SHV_NX_CAP_TEXTURE_INFO` is set, query an uploaded image without reading
or decoding the PNG again. A failed query leaves the output unchanged. The ID
must belong to the calling plugin.

```cpp
ShvNxTextureInfo info{};
if (scriptGetTextureInfo(id, &info, sizeof(info))) {
    // width and height are pixels. encoded_bytes is the PNG length.
    // charged_bytes is the runtime budget reservation for this image.
}
```

`drawTexture` accepts texture ID, instance index (0..63), layer, duration in
milliseconds, normalized width/height, anchor, position, rotation in turns,
height multiplier and RGBA multipliers (0..1). Zero duration means one frame.
Positive duration persists until expiry or stop. Reusing an ID/index updates
that instance; layers sort ascending. `drawTextureChecked` accepts the equivalent
`ShvNxTextureDraw` structure and returns whether it was queued.

The texture cache grows on demand. Sixteen records are inline and
additional pages hold 32 records each. Their page-aligned storage, decode buffers
and conservatively charged GPU resources share the configured plugin budget
(8 MiB by default). Positive signed texture IDs, available memory and allocation
results bound admission. A failed create returns zero and publishes no ID.
Successfully admitted metadata pages remain accounted and reusable after an
upload failure. A rejected allocation does not consume its budget reservation.
The charge is not a measured total GPU footprint.
An unpublished plugin that fails to start releases its uploaded images and
returns their charges to the shared budget. Resident plugins keep their texture
IDs across script stop and restart.

The draw queue holds 128 instances inline and grows in pages of 64 under
the shared plugin budget. The PC SDK's 64 indices per texture still apply.
Redrawing an existing instance updates it in place unless its layer changes.
Completed and expired instances return their slots to the queue. Queue
admission and rendering are separate: the engine can decline a draw when
its shared HUD rectangle buffer fills.
Cached textures stay resident until GTA exits; repeated creates and restarts
reuse them. A stop request immediately disables further callbacks and removes
queued draws for that plugin. Script cleanup follows at the next loader boundary.
Restart GTA to replace a cached image.

Loader reports contain global and per-plugin `textures_cached` counts,
per-plugin `texture_memory_bytes`, and global `texture_metadata_bytes` for the
additional retained pages. Metadata bytes also appear in `runtime_metadata_bytes`
and are already included in `plugin_memory_accounted`; do not add them twice.

## Controller and keyboard callbacks

`controlHandlerRegister(fn, group, control)` subscribes a
`void(const ShvNxInputEvent*)` callback to a verified GTA PAD action (groups 0..2,
controls 0..359). Events include Pressed, Released, Repeat and Analog, current
normalized value and frame. This observes enabled or disabled GTA actions;
it does not itself suppress gameplay controls. Hold-repeat begins at 500 ms,
then repeats every 100 ms while the game host advances.

`keyboardHandlerRegister(fn)` supports a USB keyboard through the target SDK.
The familiar seven arguments are virtual key, repeat count, scan code,
extended flag, Alt state, previous-down state and key-up flag. Letters, digits,
function/navigation/numpad keys and modifiers use US virtual-key translation;
scan code is a USB HID usage. It is not Windows WM_KEY input, an IME, text input,
or a layout-aware character service. Provide controller bindings for handheld
use. Capability availability verifies SDK code, not that a keyboard is connected. It is optional compatibility support, not a Switch
release test requirement.

The runtime uses exact Alt sides and any sided key usages the device supplies.
For aggregate Control, Shift or GUI state with no sided usage, it reports the
left-hand key. Press and release events depend on the input snapshots received
from the platform. With Eden, enable keyboard passthrough and keep a controller
binding for keys that the frontend intercepts.

The matching `*Unregister` calls remove registrations. All callback types
share 128 inline records. Additional records use stable pages charged to the
plugin memory budget. Check the registration result before depending on a
listener. Duplicate active registrations reuse their binding. A newly added
listener waits until a later frame, even when it reuses a slot removed during
dispatch. Removal takes effect before the next call to that listener. See the
[callback example](../../examples/callback-lifecycle/README.md).

Callback
failures caused by attempted waits or incomplete raw native calls are diagnosed
in the loader report. The completion runtime disables the offending registration
after its first failure; other callbacks continue. Load Now or explicit
re-registration can retry it. Arbitrary crashes and infinite callbacks cannot be isolated
or preempted; keep every callback short and use an additional script for work
that must yield.

## Buildable combined example

```powershell
python tools/create_mod.py --template sdk-parity --id sdk-parity-probe --output projects/parity
python tools/build_mod.py --project projects/parity/project.json --output out/parity-test1 --devkitpro C:/devkitPro
python tools/create_texture_demo.py --output out/palette.png
```

Copy the NRO into `plugins/sdk-parity-probe.nro.manual` and the PNG into
`assets/sdk-parity-probe/palette.png` under `switch/gtav-scripthook/`.
Load Now in Story Mode. The overlay shows pool counts, worker progress, pointer
availability and resolution; Nintendo Y toggles it. The example does not register or poll USB keyboard input. It changes no globals or
entity memory. `settings/sdk-parity-probe/status.txt` records state every five
samples and on stop. Kill/Load should remove and restore its overlay/worker,
without increasing cached texture allocations. Pickup counts may legitimately
be zero and every pool count is capped at 128 in this example.
