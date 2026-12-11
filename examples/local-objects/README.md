# Temporary local props

This Story Mode example requests a road cone model and places temporary props
four units above the player. It freezes the retained prop, hides it and
disables collision. It checks explicit deletion, deletion outside the service
and continued access after releasing the model lease.

```powershell
python tools/build_mod.py --project examples/local-objects/project.json --output out/local-objects
```

Install the NRO with a runtime supporting [local objects](../../docs/reference/EXTENSIONS.md#temporary-local-objects).
Check `switch/gtav-scripthook/settings/local-objects/result.txt`. All fields
except `run` should equal 1. The final object remains registered for 120
frames after the report. Use **Kill Process** in that interval or let the
script finish, then select **Load Now**. From the second run, `prior_cleanup`
checks both the old game handle and the retired runtime token.
