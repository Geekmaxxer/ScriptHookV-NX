# Eden validation

The public runtime supports GTA V title `0100b00b51230000` with the audited
main executable identified in the [compatibility reference](../reference/COMPATIBILITY.md).
For an Eden test, record the emulator build, title and executable identity,
runtime and NRO hashes, and the loader and probe results. The emulator must
reach story mode and run the NROs in the game process.

## December 10, 2026

Eden development build `5b35610e70-split-xc-dump-support` applied the ExeFS
overrides and loaded story mode with the existing Disarm and Footprints NROs.
The verified runtime used 16 resident slots, 32 script slots, a 10 MiB plugin
budget, and 2 MiB image and BSS limits.

| Check | Result |
| --- | --- |
| Writable C streams | Binary update, append and holes passed. Formatted text and XML matched the expected output. No live allocations or registered resources remained. |
| Editable INI configuration | The 264-entry document saved and reloaded with the expected typed, repeated and multiline values. The source fixture was preserved. No live allocations or registered resources remained. |
| Target identity and diagnostics | The new NRO read the verified game build during initialization, rejected incorrect output sizes and observed scheduler progress after a wait. The earlier two NROs ran on the same runtime. |
| Older runtime | The new NRO loaded with the shorter extension table and reported target identity and diagnostics as unavailable. |

Coverage includes one natural run of each probe per launch. Cancellation, the
MG Menu interface, performance limits and physical Switch execution remain open
for this runtime. The original runtime was restored in Eden after testing.

[Artifact identities and results](../../evidence/eden-validation-20261210/verification.json)

### Input and cooperative termination

A second runtime build verified keyboard press, hold, repeat, release and
Alt state with Eden keyboard passthrough enabled. The presentation callback
continued to receive frame data while a worker was parked by `TERMINATE()`.
The local callback regression covers sided modifier translation, listener
restart and cancelling the parked worker. The Eden frontend did not deliver
distinct Right Alt or Shift events in this session. Focus changes remain open.

## Resident C++ initialization

The same Eden build ran the four verification NROs with Disarm and Footprints.
The [static initialization example](../../examples/static-initialization/README.md)
verified GCC constructor priorities across translation units, access to the
bound plugin heap, and global and function-local static state after a second
entry scheduled through the plugin manager's Load Now operation. A separate
launch rejected initialization, ran the registered destructors in reverse
order, and reported the module as nonresident. The older installed runtime
rejected the profile before its constructors ran.

The failed-load path calls the audited target SDK's `void` unload routine.
In the SDK identified by the target profile, the normal path clears the
loaded state before returning and error branches call the SDK abort handler.
The loader no longer interprets the unused return register as a status code.
Published modules retain their resident lifetime.

[Runtime and probe hashes](../../evidence/eden-validation-20261210/static-initialization.json)

## Expanded texture draw queue

The texture catalogue example loaded 80 PNGs and queued 160 instances in
one frame, including index 63 on each texture. It then completed 360
animation frames and ran its stop callback. Eden reported no loader errors
and 16 KiB of admitted texture metadata. This verifies queue admission,
metadata growth and script completion. GPU frame capture and the expanded
workload's physical Switch acceptance remain open.

| Artifact | SHA-256 |
| --- | --- |
| Runtime `subsdk5` | `3129541aaa43b4d23e1e9e215f8c7c3eb9192e4decfb65b38779ad5220f29925` |
| `texture-catalog.nro` | `97d43f0a6e5664276e3829147fb2e4e0c8b165a2608798dd6c77af0923732cc3` |

### Texture rollback and retry

The texture probe uploaded and queued an image before deliberately rejecting
initialization. The loader reported `plugin_initialization_failed`, an unloaded
module, zero cached textures and zero texture memory for that plugin. In the
same game process, a loader request retried the same entry after removing the
rejection fixture. The retry loaded 80 images, queued 160 instances, completed
360 animation frames and reported zero failures.

| Artifact | SHA-256 |
| --- | --- |
| Runtime `subsdk5` | `8f3ed9b111161295e952267866e511702b8f7ed4f69e54e930e1b4a3340e1ddb` |
| `texture-catalog.nro` | `e56cc1152e569e4fc683018d6963862305040cbc4327bd4c4f16480fd1af7ee8` |

## Keyboard polling

The polling example ran without an event callback. Eden delivered two A
presses and two releases, 93 held samples, and 44 Alt samples across 1,800
game frames. Repeated reads agreed within each frame, generic Alt agreed with
the sided keys, and the invalid-key query preserved its output. The earlier
runtime loaded the same plugin with polling unavailable.

| Artifact | SHA-256 |
| --- | --- |
| Runtime `subsdk5` | `49e3d53ecda96d3d6c494ad40b2b800e20e9a08383aa7f90761eaad49d103c38` |
| `keyboard-polling.nro` | `450fce10cca120cab0c059d09396b11bf722966b56e6383579c54a915a588da3` |

## Managed model streaming

The model lease example acquired two leases for a stock road cone. After
releasing the first, it rejected a duplicate release and observed the second
lease reach the ready state. A loader request restarted the example in the
same process and confirmed that the previous run's lease had been retired.
Both runs passed the invalid-hash check, and the loader reported zero cleanup
failures. The test does not create entities.

| Artifact | SHA-256 |
| --- | --- |
| Runtime `subsdk5` | `ea6bc07fcfad620c5572d6881b6781d88b24356904d9119be421a3b9a317a630` |
| `model-leases.nro` | `820ac9abec3a76e3d40b55deaf27dfb6e7731685c0249e6f2685c3a288594761` |

### Cancellation and rollback

Two plugins held the same model. Cancelling one left the second plugin's
lease ready. The cancelled plugin restarted with its previous lease retired.
After both finished, their lease counts and the global count were zero. In a
separate launch, a plugin requested the model during initialization and then
rejected startup. The loader reported zero remaining leases, no resident
mapping for the rejected plugin and zero cleanup failures.

| Artifact | SHA-256 |
| --- | --- |
| Runtime `subsdk5` | `4cc1e980ced99b5bf17a64d5e021f3cabf10c18476952dd71d00a4c770834d10` |
| `model-leases.nro` | `7a0ccf0eb5fa66be384ebc5acb6747ca5672cd8aaf274167a754c4ea30734e42` |
| Local cancellation driver | `65b460443dbffcde7f0e9876fa0a99f6c6cbd5b1f280ba921507735d68884e25` |

## Reproducing the check

Build the runtime and package the example NROs with the
[verification kit instructions](../../examples/service-acceptance/README.md).
Record outputs from the same launch before replacing the runtime or starting
the game again. Keep saves and unrelated mods outside the test changes.
