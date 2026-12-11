#include "script.h"
#include "shv/text.h"

namespace {
ShvNxModelLease retained;
unsigned runs;

void Run() {
    ++runs;
    const auto model = Hash(MISC::GET_HASH_KEY("prop_roadcone02a"));
    const bool supported = (getScriptHookCapabilities() & SHV_NX_CAP_MODEL_LEASES) != 0;
    const bool prior_cleanup = !retained || scriptModelStatus(retained) == ShvNxModel_Unavailable;
    uint64_t invalid = 123;
    const bool invalid_rejected = !scriptRequestModel(0, &invalid) && invalid == 123;
    ShvNxModelLease first = 0, second = 0;
    const bool shared = scriptRequestModel(model, &first) && scriptRequestModel(model, &second) && first != second;
    const bool released = shared && scriptReleaseModel(first) && !scriptReleaseModel(first);
    auto state = scriptModelStatus(second);
    for (unsigned frames = 0; frames < 300 && state == ShvNxModel_Loading; ++frames) {
        WAIT(0);
        state = scriptModelStatus(second);
    }
    retained = second;
    ScriptHook::Util::TextBuffer<192> report;
    report.Add("run=").UInt(runs).Add("\nsupported=").UInt(supported)
        .Add("\nprior_cleanup=").UInt(prior_cleanup).Add("\ninvalid_rejected=").UInt(invalid_rejected)
        .Add("\nshared=").UInt(shared).Add("\nreleased=").UInt(released)
        .Add("\nready=").UInt(state == ShvNxModel_Ready).Add("\n");
    if (report.Complete()) scriptSaveFile("result.txt", report.CStr(), report.Size());
    // Natural completion drains the remaining lease.
}
}

SHV_NX_PLUGIN("model-leases", Run)
