# Skinnable speedometer

This Story Mode example draws a three-digit speed readout from 13 PNGs. It uses
the current vehicle when seated and the player on foot. The pause menu hides
the display. The example requires a runtime with the [asset catalog](../../docs/reference/DIRECTORY-CATALOG.md)
and [texture metadata](../../docs/reference/EXTENSIONS.md#rendering-and-png-textures) services.

## Build and install

Run these commands from the repository root with the Switch toolchain configured.
The generator uses the Python standard library and requires a new output directory.

```sh
python tools/build_mod.py --project examples/speedometer/project.json --output out/speedometer
python examples/speedometer/create_skin.py --output out/assets/speedometer/skins/default
```

Copy the following under `switch/gtav-scripthook/` on the SD card.

| Build output | Destination |
| --- | --- |
| `out/speedometer/plugin.nro` | `plugins/speedometer.nro.manual` |
| `out/assets/speedometer/` | `assets/speedometer/` including `skins/default/` |

Select **Load Now** in the plugin manager. Hold **L + R** and press **D-pad Up**
to switch between km/h and mph. The selection in `settings/speedometer/units.txt`
overrides the skin's `miles` setting. Speeds are rounded and capped at 999.

## Customize and verify

Edit the `[display]` section of `skins/default/layout.ini`. Set `vehicle_only=true`
to hide the readout on foot or `miles=true` to default to mph. Both default to
false. Keep the generated file names when supplying your own PNGs. The renderer
reads each image's aspect ratio from the texture cache. Restart GTA to reload images.

Use **Kill Process** to hide the readout. Inspect `settings/speedometer/status.txt`
for submitted frames, vehicle frames and queue failures. A failed setup writes
a diagnostic there instead. Check the runtime version, skin path, configuration
and memory budget. Load again to verify the saved unit and a single readout.
