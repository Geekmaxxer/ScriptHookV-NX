# Changelog

## Unreleased

- Load read-only plugin assets from nested folders and query cached PNG dimensions and memory charges.
- Add a skinnable speedometer example with a generated skin and saved unit selection.
- Suppress pending callbacks and queued sprites as soon as a plugin stop is requested.
- Add shared model leases and temporary Story Mode props with automatic cleanup and restart checks.
- Grow callback registrations within the plugin memory budget and report retained metadata by service.
- Add frame-consistent USB keyboard polling with held, pressed, and released flags.
- Reclaim uploaded textures and their memory budget when an unpublished plugin fails to load.
- Grow the shared texture draw queue within the plugin memory budget.
- Add opt-in resident C++ static initialization, including ordered construction and rollback on failed load.
- Release rejected NRO mappings using the target SDK's unload contract.
- Preserve keyboard modifier events and reset stale key state after the last listener stops.
- Provide the PC SDK's cooperative `TERMINATE()` helper and guide Mod Porter users to audited target identity checks.

- Expose the verified game title and executable build ID to plugins.
- Expose runtime version and scheduler diagnostics through the optional extension table, with fallback on earlier runtimes.
- Package the stream, INI and target identity examples with a matching runtime build.
- Verify the examples and earlier runtime compatibility in Eden.

## Unreleased mutable INI configuration - 2026-11-02

- Add owner-backed sections, repeated values, multiline UTF-8 text, typed edits and explicit data limits alongside the fixed startup reader.
- Preserve prior complete documents/output after rejected parsing, copying, editing and serialization.
- Add chunked file loading with retained prior results after transfer, parse or cancellation failure.
- Store key/value pairs in one owned block, reuse erased records and grow metadata geometrically.
- Verify 305 ARM64 checks, 44 portable tests, 1,024-record independent parsing, failure retention and exact two-probe coexistence locally.
- Combine a complete 264-entry preset workflow with writable-stream testing in the existing Batch 9, retaining the exact pending runtime and earlier probe.

## Unreleased writable C streams - 2026-11-02

- Add optional checked resizing through a backward-compatible sized mutation-table tail using existing audited filesystem bindings.
- Provide binary/text output, update/append modes, exclusive creation, explicit zero-filled holes and synchronous flushed writes.
- Add checked formatted file output and direct XML save_file with owner cleanup and no retained OS handles.
- Keep new-SDK read streams usable on older runtimes; output reports an unavailable capability before modifying files.
- Pass 440 ARM64 and 44 portable checks, including exact five-probe coexistence, byte models, failure cleanup and legacy mutation callbacks.
- Consolidate output and broader pending observations in one manual Batch 9 candidate.

## Service batch 8 hardware acceptance - 2026-11-02

- Match the installed kernel, NPDM and four probes against the exact prepared kit.
- Accept normal resource/stream/action/JSON completion and zero final reported owner allocations/resources under explicit 16/48/16/3/3 settings.
- Independently verify stream fixtures and restored JSON bytes, with no prepared or backup JSON remaining.
- Record normal gameplay as an operator observation; retain cancellation, transitions, profiles and measured performance as separate gates.

## Unreleased JSON configuration and presets - 2026-11-01

- Add an opt-in JSON profile with pinned, unmodified yyjson 0.13.0 and preserved MIT notices/provenance.
- Provide owner-accounted documents, mutable copies, typed fields and serialized buffers with failure preservation and explicit memory limits.
- Preserve prior complete data across malformed input, UTF-8/depth errors, budget refusal and platform allocation failures.
- Add cooperative file loading that retains the last complete document through cancellation, parse or transfer failure.
- Verify independent JSON/type/byte models, numeric limits, 2,000 records, context moves and combined profile behavior locally.
- Add a complete verified JSON publication/restoration workload to the existing deferred Batch 8, preserving its kernel and earlier three probe binaries.

## Unreleased captured-action queues - 2026-11-01

- Add owner-backed ring deques with fallible growth, both-ended operations and explicit transactional copying.
- Preserve wrapped order and self-borrowed inputs across relocation; verify independent sequence models and 6,144 retained values.
- Add move-only void callables with inline/over-aligned heap targets, explicit cloning, RTTI-free target queries and allocation-failure preservation.
- Verify cross-source identity, move-only string captures, target lifetime accounting and compile-time type-policy refusals.
- Add a complete 768-action ownership/cancellation workload to the existing deferred Batch 8.
- Keep its kernel and both earlier probe binaries unchanged; preserve previous kits and shared configuration.

## Unreleased read-only C streams - 2026-11-01

- Add an opt-in stdio profile with buffered namespaced reads, line input, checked seeking and per-stream EOF/error indicators.
- Reclaim unclosed streams through registered cleanup on completion, Kill and rejected initialization; retain no OS handles across waits.
- Verify exact binary/position behavior, short/error reads, changed extents, ownership, metadata failure and 100 simultaneous streams locally.
- Support the pinned XML DOM's load_file through the same read-only interface and verify combined C/numeric/C++/math profile linkage.
- Add a complete binary/text/XML probe to the pending resource-registry Batch 8 without changing its kernel or the original probe binary.
- Preserve the earlier one-probe kit, accepted artifacts, shared configuration and published releases.

## Unreleased growing resource registrations - 2026-11-01

- Replace the fixed per-owner cleanup-registration limit with stable, budget-accounted record pages.
- Preserve handle identity, pinning and reverse order through growth, record reuse and nested child release.
- Track pins directly in heap records and drain the newest entry without repeated registry-wide selection scans.
- Preserve a 64-call cleanup nesting bound before consuming deferred child registrations.
- Verify metadata/budget failure recovery, 1,024 pinned contexts, 256 peer registrations and rejected-initialization cleanup locally.
- Package a complete 512-object resource probe in deferred batch 8; preserve accepted Batch 7 artifacts and configuration.

## Service batch 7 hardware acceptance - 2026-11-01

- Verify the exact kernel, NPDM, four manual NROs and all 80 PNGs on the mounted physical Switch card.
- Accept completed library, hash-registry, 4,096-buffer heap and 80-image visual workloads under explicit 16/48/16/3/3 settings.
- Confirm final owner cleanup, retained texture IDs, visual rotation/transparency and no reported loader/resource failures.
- Keep cancellation, transitions, rollback, default/larger profiles and measured performance separately open.

## Unreleased growing heap metadata and service batch 7 - 2026-11-01

- Grow stable allocation/arena records and the pointer index through checked shared-budget admission.
- Preserve live pointers during reindexing, return failed mapping reservations and reclaim all admitted records after rejected initialization.
- Report retained heap metadata and admitted capacities separately from owned payload statistics.
- Verify 8,000 simultaneous allocations across two owners, 160 arenas, failure/retry, reuse, realloc and cancellation locally.
- Add a cooperative 4,096-buffer probe and consolidate all pending library, registry and texture hardware checks in deferred batch 7.
- Preserve defaults, public ABI, audited target bindings, published releases and historical kits.

## Unreleased hash-map registries and service batch 6 - 2026-11-01

- Add fallible owner-backed hash maps with move-only records and explicit-byte string lookup.
- Preserve contents on allocation failure; refuse unsafe insertion aliases and repair wrapped collision chains after erasure.
- Verify dictionary-model behavior, large registries, alignment, nested cleanup and cancellation/restart locally.
- Add a complete cooperative registry workload and combine it with pending texture and parsing/math/formatter probes in deferred batch 6.
- Keep the texture runtime byte-identical, preserve historical kits and require one later combined hardware session.

## Unreleased growing texture cache - 2026-11-01

- Replace fixed per-plugin/global PNG cache counts with stable records admitted through budget-accounted metadata pages.
- Preserve positive texture IDs and owner isolation through growth and Kill/Load; retain explicit refusal when resources are unavailable.
- Report cached image counts and retained metadata bytes without changing public ABI layouts or audited engine bindings.
- Verify 160-image caching, allocation/upload failures, budget recovery and concurrent owners locally.
- Add an 80-image visual example and generated palettes; combine its candidate runtime with the pending library-services probe for hardware acceptance.
- Preserve the published runtime, original service batch 5, accepted evidence and MG Menu distribution.

## Plugin catalogue revision - 2026-11-01

- Separate installed-plugin catalogue growth from resident-module admission and remove the fixed directory-entry cutoff from loader scans.
- Reconcile complete scan snapshots, preserve owners on directory failure, and expose scan generations, pending/error status and row visibility to NSC managers.
- Reuse missing unpublished rows while retaining removed resident mappings and stable owner tokens.
- Ignore null script unregistration during failed loads so reserved slots cannot decrement unrelated active-script accounting.
- Verify 160-entry catalogues with default resident settings, failed-scan recovery and the exact paged NSC persistence record sizes locally.
- Prepare local v1.4.1 Preview catalogue revision 1 packages for MEGATARD Menu v1.1; physical acceptance of the revised binary remains open.

## Unreleased numeric parsing and consolidated library acceptance - 2026-10-31

- Add C-profile signed/unsigned integer parsing with bases, end pointers, saturation and shared per-NRO errno state.
- Add numeric-profile decimal strtod/strtof/atof with explicit prefix/range behavior and direct binary32 conversion.
- Consolidate the former math-only error hook into the C parser and remove its redundant source unit.
- Merge pending formatter/math checks with parsing in one manual service batch 5, including complete binary-kit notices; hardware testing remains deferred.
- Preserve runtime binaries, accepted archives and historical evidence; new plugin builds require their own acceptance.

## Unreleased math profile - 2026-10-31

- Add explicit NRO math support through the selected devkitA64 libm, with recorded archive identity and no bundled archive.
- Provide NRO-local errno state and verify float/double geometry, numerical functions, error paths and owner isolation in ARM64.
- Keep strict linking and lifecycle checks while permitting the compiler's math header declarations.
- Combine math and pending formatter checks in one complete example for a later hardware batch.
- Preserve runtime binaries, accepted artifacts and existing project defaults.

## Unreleased buffer formatting - 2026-10-30

- Add allocation-free C-profile `snprintf`/`vsnprintf` with checked count/truncation behavior and target-width integer arguments.
- Add numeric-profile decimal float formatting through the pinned Ryu dependency, with explicit unsupported-format and precision failures.
- Preserve C-only XML floating-setter rejection and test existing library/numeric behavior separately.
- Provide a complete standalone example for a later combined hardware batch; retain accepted batch 4 artifacts.
- Shorten the repository introduction and refresh the compatibility matrix without rewriting historical evidence.

## Service batch 4 hardware acceptance - 2026-10-30

- Accept the exact combined preset/XML probe on the unchanged Test1 runtime, with two naturally completing runs and final owner cleanup.
- Independently verify all 262,144 input bytes, 98,376 serialized output bytes, the restored original and all 13 preset files.
- Record four-page mixed catalog traversal, sorted selection and filtered metadata with no reported runtime/plugin errors.
- Close the consolidated normal-operation gates while retaining separate media-error, interruption, transition and performance requirements.

## Unreleased cooperative preset catalogs - 2026-10-30

- Add caller-bounded catalog tasks with suffix filtering, cooperative name sorting and checked relative selection paths.
- Conceal incomplete results; report duplicate names, entry limits, unaddressable paths and allocation/I/O failures explicitly.
- Verify cancellation and Kill/Load during traversal, sorting and validation locally.
- Extend the XML save/recovery example with multi-page preset selection; retain all pending checks in deferred service batch 4.
- Keep the runtime binary, shared configuration and earlier hardware evidence unchanged.

## Unreleased merged XML workflow - 2026-10-30

- Defer the standalone batch 2 hardware check and merge its large XML transfers with new save/recovery features in batch 3.
- Add caller-bounded growable XML serialization with complete-output publication and explicit allocation failures.
- Add chunked file-byte verification with bounded scratch storage and explicit mismatch/extent statuses.
- Exercise verified prepared output, publication, original backup restoration, retained replacement and interruption preservation locally on the unchanged runtime.

## Unreleased cooperative file transfers - 2026-10-30

- Accept physical service batch 1: shared-state restart/cleanup, complete publication and nested catalog payloads, and retained backup bytes.
- Add owner-backed read tasks and exclusive prepared-file writes with explicit progress, terminal errors, cancellation and final extent checks.
- Exercise large XML loading/parsing, malformed-input preservation and complete cleanup locally on the unchanged runtime.
- Package service batch 2 with a focused new XML check; repeating accepted batch 1 probes is optional.

## Unreleased shared session state and grouped acceptance - 2026-10-30

- Add explicit per-type/tag C++ session state shared across translation units, with owned cleanup, failure refusal and fresh construction after Kill/Load.
- Accept both physical Test2 workloads and final cleanup. Identify synchronous report-save stalls up to 122.480 ms; retain separate performance and memory acceptance limits.
- Reduce periodic capacity status writes to once per 30 seconds and use one admission snapshot in the separate Test3 source revision.
- Group shared-state, publication and nested catalog probes into one manual service kit on the unchanged Test1 runtime.

## Unreleased capacity restoration verification - 2026-10-30

- Verify original configuration bytes, effective limits and fresh startup with Disarm and Footprints running.
- Record the expected `0x10023` refusal when the oversized capacity probe is loaded under restored limits; clarify that Restore verifies normal gameplay without loading that probe.
- Preserve prior Test1/Test2 artifacts and acceptance records. Further performance, transition and capacity acceptance remains open.

## Unreleased capacity performance diagnostics - 2026-10-30

- Add Test2 operation durations, callback-interval histograms, per-run dispatch deltas and an eight-slot cleanup history on the unchanged Test1 runtime.
- Preserve diagnostic history during profile switches and provide a bounded, read-only report reviewer.
- Verify workload execution and modeled write-stall attribution locally. Physical timing, process memory and extended soak acceptance remain pending.
- Verify restored original configuration bytes and preserved Automatic reports; a fresh normal launch remains pending.

## Unreleased capacity acceptance workflow - 2026-10-30

- Record scoped Switch acceptance of Defaults refusal and the Explicit/Automatic 37-entry large-module workloads, stack/metadata growth and nested final-run cleanup. Configuration restoration remains pending; retain the 78.6/96.4 ms maximum dispatch samples for performance investigation.

- Add a manual probe with image/BSS extents above 2 MiB, 36 additional workers, bounded allocator cycles and nested managed ownership.
- Exercise the existing Test1 runtime under defaults, explicit limits and automatic settings; preserve original configuration, capture phase reports and refuse unrelated edits.
- Respect declared project image/BSS/budget settings when structurally checking examples, while retaining default inspection limits.
- Retain separate local and physical acceptance. The production runtime, ABI and target bindings remain unchanged.

## Unreleased combined acceptance probe - 2026-10-30

- Record scoped physical acceptance of the exact Test1 probe: matching run-2 reports, verified payload/XML, active callbacks and final owner heap/resource reclamation while Disarm and Footprints remain running. Capacity growth, broader transitions and performance/soak acceptance remain open.

- Add a manual combined workload for chunked files, numeric XML, managed containers, paged catalogs, file mutations, a worker, PNG rendering and borrowed entity handles.
- Record run-specific operation and cleanup evidence across cooperative cancellation and restart; preserve unexpected files for inspection.
- Add a reproducible test-kit builder with a manual NRO, generated texture, SD-access tooling and complete notices. The existing runtime and original Test1 demos remain unchanged.
- Verify 24 combined ARM64 scenarios, 57 catalog regressions and 17 example builds locally. Physical combined-workload, performance and capacity acceptance remain pending.

## Unreleased startup diagnostics and DLC recovery - 2026-10-30

- Document DLC removal, Atmosphere's RomFS merge, the observed startup recovery and profile limitations.
- Include a read-only game-layout check and explicit, non-replacing optional-path recovery in runtime/plugin install packages.
- Add Mod Porter layout checking/recovery and bounded AFE2 fatal-report decoding with process identification and build-specific symbolization limits.
- Verify recovery against scratch SD fixtures; preserve the separate physical runtime acceptance gate.

## Unreleased platform profile and capacity - 2026-10-30

- Add a guarded, optional profile service for the single open Switch user's UTF-8 nickname, with explicit account-state and platform errors.
- Support automatic capacity and larger explicit settings across runtime.ini, project manifests and build/configuration tools.
- Grow stable catalog, scheduler, additional-entry and heap/resource owner metadata on demand; retain admitted stacks for reuse and report allocation failures.
- Verify larger cooperative workloads, high-index owner cancellation and the complete profile example locally. Further major runtime expansion is gated on physical acceptance of the combined candidate.

## Unreleased owned-resource lifecycle - 2026-10-30

- Add an independent optional resource table with owner-thread validation, exact heap contexts, pinned allocations and at-most-once cleanup.
- Drain registrations in reverse order after explicit stop, natural completion and rejected initialization; preserve existing ABI layouts and retained-code behavior.
- Add move-only managed heap ownership, callback-state diagnostics and a complete string/vector example across cooperative waits. Physical Switch acceptance remains pending.

## Unreleased recoverable file publication - 2026-10-29

- Add an independent file-mutation table with owner/path/extent checks, rename without replacement and explicit deletion with postcondition verification.
- Add a heap-free publication helper that preserves backups, refuses conflicts and supports explicit restoration after inspection.
- Exercise all file-presence states, failed acknowledgements/postchecks and a cooperative 256 KiB preparation/publication example. Physical storage and performance acceptance remain pending.

## Unreleased directory catalog services - 2026-10-29

- Add an independent optional catalog table for bounded file/directory pages, complete names, file sizes and component compatibility metadata.
- Keep directory handles scoped to one call; preserve the file-table layout, validate owner access and report traversal limits or malformed metadata explicitly.
- Review mixed directory modes with IDA Pro 9.5 and extend the cooperative streaming example with catalog verification. Physical Switch acceptance remains pending.

## Unreleased bounded file services - 2026-10-29

- Add an optional independently versioned file table with owner-thread checks, bounded relative paths, exclusive creation and offset reads/writes.
- Support files up to 64 MiB with transfers up to 64 KiB, checked nested directories and no handles retained across calls or lifecycle changes.
- Add a cooperative 256 KiB example and compiled path, error, ownership and interruption checks. Raw settings and published-runtime contracts remain unchanged; Switch storage/performance acceptance is pending.

## Unreleased repository and data-storage refinement - 2026-10-29

- Rename root implementation/application/install directories to runtime, mod-porter and packaging; update source exports, SDK discovery, builds and documentation.
- Remove disposable IDE/compiler/Python caches and archive superseded release-specific maintenance scripts outside the maintained source.
- Replace the introductory information dump with project purpose, entry points, capabilities and repository ownership.
- Group documentation by audience/purpose, separate regressions and fixtures from build tools, and consolidate gameplay examples under examples/mods.
- Expand project/runtime roadmaps into implementation and acceptance checklists; add navigation/layout verification and consistent editor settings.
- Preserve SDK dependency sources/licenses and complete example manifests in curated exports; validate moved workflows and desktop source paths.
- Add bounded checksummed binary/XML records with verified alternating writes, conservative unreadable-slot handling and explicit initialization/repair. Hardware storage acceptance remains pending.

## Unreleased C++ library candidate - 2026-10-29

- Add explicit owner-backed nothrow scalar/array/aligned allocation and sized/unsized deletion through the existing memory service.
- Supply fallible growable vectors, byte strings and sorted maps with explicit copy/move behavior, alias-safe growth and allocation-failure preservation.
- Add typed construction/deletion helpers, trait checks and owner/lifetime tests; keep throwing new, hosted STL and global initialization unsupported.
- Execute mixed container models, a 4,096-entry map, cooperative workloads and a complete numeric XML registry example. Core and accepted release remain unchanged; physical acceptance is pending.

## Unreleased numeric library candidate - 2026-10-29

- Add explicit C/numeric project and CLI profiles with bounded, status-bearing decimal float/double parsing and roundtripping formatting.
- Enable typed pugixml floating attributes/text through scoped bridges to pinned unmodified fast_float and Ryu; preserve default-profile and strict unsupported-import behavior.
- Test IEEE boundaries, halfway rounding, subnormals, independent precision-format oracles, storage guards, owner/lifecycle failure and actual cooperative stacks; report compiler frames separately from whole-stack measurements.
- Add a complete numeric XML/settings example and retain dependency licenses/provenance. Core/accepted release remain unchanged; hardware acceptance remains pending.

## Unreleased plugin library candidate - 2026-10-29

- Add an opt-in owner-heap C allocation/string subset, with required-memory binding and project/CLI flags.
- Pin unmodified pugixml 1.16 with source hashes and MIT notice; provide a text/integer UTF-8 memory DOM and bounded serialization adapter.
- Preserve strict failures for unsupported float conversion, stdio and hosted C++ dependencies; retain constructor arrays so link-time garbage collection cannot hide them.
- Execute real CRT/XML ARM64 workloads, malformed/large data, allocation failure, cross-owner and restart cases; verify an isolated copied SDK. Core binary and accepted release remain unchanged; Switch acceptance is pending.

## Unreleased plugin memory candidate - 2026-10-29

- Add an optional independently versioned owner-thread memory table without changing base/extension ABI 1 layouts.
- Supply pooled aligned allocation, calloc, realloc, exact-pointer free/size, statistics and Trim under the shared plugin budget.
- Preserve live data across Kill/Load; reclaim unpublished failed initialization and retain failed release phases for correct retry/accounting.
- Add mixed-owner allocation, capacity, lifecycle, reentry and OS failure checks. General CRT/STL and Switch acceptance remain open.

## Unreleased runtime capacity candidate - 2026-10-29

- Begin the expanded PC source-port runtime roadmap; full Menyoo porting remains deferred.
- Add independent startup/build image and BSS caps from 1-32 MiB, preserving 2 MiB defaults and the shared accounting limit.
- Report measured module extents/accounting and configuration suggestions; reject contradictory project limits and support explicit large-module preflight.
- Add a real large NRO lifecycle probe and capacity-failure diagnostics. Local checks do not transfer previous Switch acceptance to the new runtime.

## v1.4.1 Preview + Mod Porter 0.9.1 - 2026-10-25

- Audited the runtime and desktop tool; the rebuilt runtime remains identical to the accepted reference.
- Separate DLC workflow steps and collapse optional controls; add clearer navigation from resources to DLC creation.
- Reject structural metadata errors without damaging editor state; add definition recovery and unsaved-ID protection.
- Correct nested asset selection, incomplete-SDK diagnostics and already-registered batch output.
- Expand compiler, asset, workflow, runtime and resize/DPI checks; document scope in docs/verification/QUALITY-AUDIT.md.

## Mod Porter 0.9.0 Preview - 2026-10-25

- Installed-DLC discovery and filtering from the current game/SD folder.
- Complete PED asset-set replacement with preserved metadata and transaction-level Undo.
- Filter-scoped PED movement profile changes and clearer unavailable-pack handling.

## Mod Porter 0.8.0 Preview - 2026-10-25

- Editable DLC collections combine multiple PEDs and vehicles while retaining source data.
- Full PED field/XML editing, resource management, coordinated renames and Undo/Redo.
- Existing registered collections export only their DLC; first installs update registration once.
- Automatic multi-PED bundling, supporting-file handling and safer prepared-asset selection.

## Mod Porter 0.7.0 Preview - 2026-10-25

- Four-file human PED DLC creation without external game metadata or a manual base name.
- Automatic names/output folders, male/female movement profiles and optional custom metadata.
- One-step PED creation and registration in copied game files, with folder or ZIP output.
- Four-file drag and drop, remembered game paths and clearer asset validation errors.

## v1.4.1 Public Preview - 2026-10-23

- Include the required shared SD-access `main.npdm` in runtime downloads,
  developer builds and Mod Porter 0.6.0 packaging.
- Provide an installer that backs up customized NPDM files and preserves their
  other permissions and settings.
- Runtime binary, plugin ABI and default limits remain unchanged.

## v1.4 Public Preview - 2026-10-23

- Complete loose-PED DLC wrappers from explicitly selected target metadata.
- Add-on registration/model/shader dependency audits and multi-pack preparation.
- Texture reduction through supported Legacy fragment physics-child drawables.
- Header-only controller UI with measured layout, navigation and persistence demo.
- Public verification command, UI model tests and pinned Windows/Linux CI workflow.
- Mod Porter 0.6.0: folder-only asset/PED/DLC output alongside ZIP packaging,
  selected-game metadata and multi-pack registration checks.
- Ships the unchanged console-accepted v1.3 runtime; new SDK/UI and asset
  preparation features have local build/file validation and require per-mod Switch tests.


## v1.3 Public Preview - 2026-10-23

- Per-plugin diagnostics: per-plugin elapsed-time diagnostics, callback
  isolation after invalid yields, and a controller-only diagnostic/probe workflow.
  Defaults remain 8 resident NROs, 16 script slots and an 8 MiB plugin budget.
- Explicit lifecycle initialization macros and Mod Porter adaptation of
  registration-only multi-script/callback DllMain bodies, with capability and
  registration checks. Custom PC initialization remains explicit.
- NRO builds normalize source/debug paths and are reproducible across output
  locations with the same inputs and toolchain.

- SDK Parity Test 1: optional extension ABI for full ped/vehicle/object/pickup
  enumeration, owned additional scripts, validated script globals/entity pointers,
  custom PNG textures, controller/USB keyboard and HUD rendering callbacks.
  Original API/descriptor ABI 1 remains compatible. Matched Switch checks passed
  smooth PNG rotation/colour, controller input, additional script execution,
  pointer availability, NSC/NRO coexistence, Kill/Load and game restart.
  Controller input is the Switch target; USB keyboard support is optional.
- Combined `sdk-parity` tutorial, generated test texture, capability checks,
  per-plugin cleanup and resource accounting. Mod Porter recognizes the new
  interfaces while keeping PC address/layout and DirectX adaptations explicit.

- Per-plugin settings folders at `settings/<plugin-id>/`, with atomic migration
  of the previous prefixed filenames on access. Existing ABI 1 NROs work without
  rebuilding. Generic NSC journals also have separate namespace folders.
- Optional ABI 1 plugin stop callbacks for owned-effect/entity cleanup. Console
  checks passed with Footprints and MEGATARD's NSC Kill Process/Load Now controls.
- Disarm NX recognizes both upper arms and forearms, the right hand and weapon
  hits. The expanded gameplay behavior passed Switch testing.
- Controller chord, bounded INI and validated nearby-ped helpers for source ports.
- Mod Porter 0.5.0 includes the 0.4.0 archive workflows: prepare updated game-archive copies from selected SD/local
  files; merge DLC registration directly from the installed archive; replace a
  selected existing asset while retaining unrelated entries.
- Compiler-only checks, verified SD NRO installation/restore, diagnostic report
  import, embedded texture reduction and real source-port examples.

Runtime Completion Test 1 passed matched console gameplay acceptance with the
worker/render source port, diagnostics and existing mods running together.
No regressions were observed.

The 0.3.0 desktop workflow passed acceptance. The new 0.4.0 archive updater has
separate local validation and still requires gameplay acceptance for its outputs.
Caller/runtime/plugin ABI versions remain 1. Default limits remain 8 resident
NROs, 16 cooperative scripts and an 8 MiB plugin accounting budget.

Historical release downloads and acceptance records retain their original scope.
