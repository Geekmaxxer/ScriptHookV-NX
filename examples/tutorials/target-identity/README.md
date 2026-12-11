# Checking the game build

Read the runtime's audited executable identity before selecting build-specific
data. A script can also inspect the runtime version and cooperative scheduler
counters for diagnostics.

```powershell
python tools/build_plugin.py --source examples/tutorials/target-identity/main.cpp --output out/target-identity --devkitpro C:/devkitPro
```

Install the NRO as `target-identity.nro.manual` and load it in the plugin
manager. It records the full NSO build ID, ScriptHook runtime version and the result of
reading scheduler counters after a cooperative wait in
`switch/gtav-scripthook/settings/target-identity/result.txt`. Runtimes that
predate the optional queries record zero for availability and version.

See the [extension reference](../../../docs/reference/EXTENSIONS.md).
