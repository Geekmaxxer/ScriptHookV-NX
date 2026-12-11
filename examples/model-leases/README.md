# Model leases

This example acquires two leases for one stock model. It releases the first and
waits for the model using the second, with a 300-frame timeout. It leaves the
second lease for the runtime to clean up when the script returns. No entities
are spawned.

```powershell
python tools/build_mod.py --project examples/model-leases/project.json --output out/model-leases
```

Install `model-leases.nro` with the current runtime. Check
`switch/gtav-scripthook/settings/model-leases/result.txt` in story mode.
On the first run, all fields other than `run` should equal `1`. After the
entry completes, select **Load Now** in the plugin manager. Verify that
`run=2` and all checks still equal `1`, including `prior_cleanup`, which
checks that the previous lease is no longer usable.

See [the streaming contract](../../docs/reference/EXTENSIONS.md#model-leases)
for ownership and cleanup rules.
