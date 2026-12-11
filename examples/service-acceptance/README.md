# Runtime and SDK verification

Build a runtime and package its verification plugins in one archive.

```powershell
python tools/build.py --output out/core --devkitpro C:/devkitPro
python tools/build_service_acceptance.py --runtime out/core/subsdk5 --output out/verification --devkitpro C:/devkitPro
```

The package includes the runtime, four manual NROs and an artifact manifest.
Use `RUNTIME-CANDIDATE/SD-ACCESS.md` for NPDM installation or preservation.
Close Eden before replacing the title's `exefs/subsdk5`. Save the original
runtime and NPDM outside the installation before changing either one. Copy the
probe files from `INSTALL/switch/` under the emulator's SD root.

Load the probes from the plugin manager. For a startup test, use the
`.nro` suffix in place of `.nro.manual`. Each probe eventually stops and writes
its result in its directory under `switch/gtav-scripthook/settings/`.

| Settings directory | Expected result |
| --- | --- |
| `write-streams-example` | Binary, update, append, hole, formatted output and XML checks equal 1. |
| `ini-presets-example` | Verify 264 entries with typed edits, repeated values, multiline text and readback. |
| `target-identity` | Compare the full build ID with the target profile. Availability, initialization, buffer rejection and scheduler resume checks equal 1. |
| `static-initialization` | Check that `first.txt` contains `pass`. Use **Load Now** after it completes and check `restart.txt` for `pass`. |

Both file probes must report `completed=1`, `failed=0`, `owner_cleanup_complete=1`
and zero final allocations and registrations. Test cancellation on a later run,
after the initial INI input has been created. Store only disposable test files
in the probe settings directories. Capture both the probe results and the
loader report before relaunching. Restore the original ExeFS files and remove
the probes with Eden closed.

See the [Eden verification record](../../docs/verification/EDEN-VALIDATION.md).
