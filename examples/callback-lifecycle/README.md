# Callback registration during rendering

This example registers 128 render callbacks and adds a presentation callback
during the first render pass. It replaces a listener before its turn, then
checks that the replacement and presentation callbacks start on the next
frame. Registering the first callback twice must leave one binding.

```powershell
python tools/build_mod.py --project examples/callback-lifecycle/project.json --output out/callback-lifecycle
```

Install the NRO with the current runtime. In Story Mode, check
`switch/gtav-scripthook/settings/callback-lifecycle/result.txt`.
Expect at least four frames and a value of 1 for `registered`, `consistent`,
`removed` and `deferred`. **Load Now** should increment `run` and repeat
the checks. The example unregisters all listeners before returning.

Use a single callback for ordinary HUD work. This example deliberately
exercises the [registration limits](../../docs/reference/EXTENSIONS.md#controller-and-keyboard-callbacks).
