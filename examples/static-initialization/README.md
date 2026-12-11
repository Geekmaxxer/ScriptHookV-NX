# Resident C++ static initialization

This example checks global construction order across two translation units,
heap allocation during construction, and persistence of a function-local
static across script restarts. Build it with the [current SDK and runtime](../../docs/development/DEVELOPING.md).

```powershell
python tools/build_mod.py --project examples/static-initialization/project.json --output out/static-initialization
```

Install the NRO as `static-initialization.nro`. In story mode, check
`settings/static-initialization/first.txt` under `switch/gtav-scripthook`.
After the entry returns, use **Load Now** to run it again. Both the first result
and `restart.txt` should contain `pass`.

To check rollback, close GTA and place `reject.txt` containing `1` in that
settings directory. On the next launch the NRO should report
`plugin_initialization_failed`, and `rollback.txt` should contain `pass`.
Remove the rejection fixture before testing normal startup again.

## Use in a plugin

Set `"static_initialization": true` and `"c_runtime": true` in an NRO project,
or pass `--static-initialization --c-runtime` to `build_plugin.py`. Use the
standard SDK descriptor macros so the SDK can initialize the module. The
plugin checks `SHV_NX_CAP_STATIC_INITIALIZATION` before running constructors.

Global constructors run once after SDK services are bound and before the
descriptor's explicit initializer. The linker orders explicit GCC
`init_priority` values first. Keep portable dependencies within a single
translation unit or use explicit initialization. Constructors and rollback
destructors must return without waiting. Completed global objects are
destroyed in reverse order if startup is rejected and their destructors were
registered. Use explicit initialization for setup that can fail.

Successful modules stay resident through **Kill Process**, **Load Now**, and
natural script return. Their global and function-local static objects persist.
Use [session state](../../docs/reference/SESSION-STATE.md) or an explicit stop
callback for resources that must be released after each run. The runtime does
not intercept game exit to run C++ finalizers. Function-local initialization
uses the single-threaded GCC profile. It must not re-enter itself or yield.
Exceptions, an external `atexit` API, and hosted C++ remain unsupported.
