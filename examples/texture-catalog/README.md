# Growing texture catalogue

This probe loads 80 PNG files, yielding after each file. It submits 160
instances in one frame, then displays five pages of 16 rotating tiles over
360 game frames and completes naturally. A second
Load Now checks retained IDs. The runtime cancels queued sprites on completion
or Kill while retaining cached textures for later runs.

The example requires the current runtime for the expanded texture catalogue
and draw queue. Build the NRO with:

```powershell
python tools/build_mod.py --project examples/texture-catalog/project.json --output out/texture-catalog --devkitpro C:/devkitPro
python tools/create_texture_demo.py --catalogue --output out/texture-catalog-assets
```

The combined candidate kit supplies `tile00.png` through `tile79.png` under
`switch/gtav-scripthook/assets/texture-catalog-example/`. Each file is a small
generated RGBA palette. Copy the generated tiles to that asset directory and the
NRO to `plugins/texture-catalog.nro.manual`. The project does not include game assets.

## Combined acceptance

The earlier 16-tile workload has [physical Switch acceptance](../../docs/verification/SERVICE-BATCH7.md).
The checklist below records its normal/visual results; modified artifacts require
their own acceptance. Cancellation and broader measurements remain separate.

- [x] With the candidate runtime installed, run the manual probe to completion.
- [x] Confirm five distinct tile palettes, rotation, transparency and no stale sprites.
- [x] Load again; confirm the same appearance and natural completion.
- [x] Preserve `settings/texture-catalog-example/result.txt` and `loader-report.txt`.
- [ ] Verify `run=2`, `failed=0`, `loaded=80`, `completed_frames=360`,
      `simultaneous_queued=160`, both ID checks equal 1, and `stop_count=2`
      after final cleanup on Switch.
- [ ] Check Kill during loading/display and restart within the same consolidated
      session; the cancelled run may legitimately have fewer than 360 frames.

The library-services workload completed in the same accepted batch. The
probe changes no entities or game saves. GPU allocation, visual output, physical
timing and long-session behavior remain hardware acceptance requirements. Local
ARM64 tests exercise decoding and catalogue behavior with modeled GPU operations.

See [texture verification](../../docs/verification/TEXTURE-CATALOG1.md).

## Startup rollback

To exercise failed startup, place a one-byte `reject.txt` containing `1` in
`settings/texture-catalog-example/` before loading the NRO. The initializer
uploads one image, queues it, records `queued` in `startup-texture.txt`, and
rejects startup. The loader should report `plugin_initialization_failed` with
zero resident mapping, cached textures and texture memory for this plugin.
Remove `reject.txt` and use **Load Now** to run the normal workload.
