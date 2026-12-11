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
    char hold = 0;
    size_t read = 0;
    if (runs == 1 && scriptReadFile("hold.txt", &hold, 1, &read) && read == 1 && hold == '1') {
        // Leave the lease active while exercising Kill Process.
        for (unsigned frames = 0; frames < 1800; ++frames) WAIT(0);
    }
    // Natural completion drains the remaining lease.
}

bool Initialize() {
    char reject = 0;
    size_t read = 0;
    if (!scriptReadFile("reject.txt", &reject, 1, &read) || read != 1 || reject != '1') return true;
    ShvNxModelLease lease = 0;
    if (scriptRequestModel(Hash(MISC::GET_HASH_KEY("prop_roadcone02a")), &lease))
        scriptSaveFile("startup.txt", "requested\n", 10);
    return false;
}
}

SHV_NX_PLUGIN_WITH_INIT("model-leases", Run, Initialize)
