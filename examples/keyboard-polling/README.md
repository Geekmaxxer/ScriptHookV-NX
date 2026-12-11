# Keyboard polling

This example polls the USB keyboard without registering an event callback.
Build it with the current SDK and install the NRO as `keyboard-polling.nro`.

```powershell
python tools/build_mod.py --project examples/keyboard-polling/project.json --output out/keyboard-polling
```

In Eden, enable keyboard passthrough before launching GTA. Press, hold, and
release **A**, then press and release **Alt**. Check
`switch/gtav-scripthook/settings/keyboard-polling/result.txt` after the probe
completes. It should show nonzero `down`, `pressed`, `released`, and `alt`,
with `supported=1`, `invalid_rejected=1`, and `failures=0`. The example also
checks that repeated reads return the same flags and that generic Alt
matches the two sided keys.

For a PC source port, use the held flag for code that reads the high bit of
`GetAsyncKeyState`. Use the pressed or released flag for frame-based
shortcuts. Win32 toggle state and message-queue timing are outside this
interface. See [keyboard polling](../../docs/reference/EXTENSIONS.md#keyboard-polling)
for the runtime contract.
