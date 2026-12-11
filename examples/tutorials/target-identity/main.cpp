#include "script.h"
#include "shv/text.h"

namespace {
bool valid_at_initialize;

bool ReadTarget(ShvNxTargetInfo& target) {
    return scriptGetTargetInfo(&target, sizeof(target)) &&
        target.abi == SHV_NX_TARGET_INFO_ABI_VERSION && target.size == sizeof(target);
}

bool Initialize() {
    ShvNxTargetInfo target{};
    valid_at_initialize = ReadTarget(target);
    return true;
}

void Main() {
    ShvNxTargetInfo target{};
    ScriptRuntimeInfo scheduler{};
    auto version = getScriptHookVersion();
    const bool target_available = ReadTarget(target);
    const bool diagnostics_available = getScriptRuntimeInfo(&scheduler, sizeof(scheduler));
    const bool rejected = !scriptGetTargetInfo(&target, sizeof(target) - 1) &&
        !getScriptRuntimeInfo(&scheduler, sizeof(scheduler) - 1);
    WAIT(0);
    ScriptRuntimeInfo next{};
    const bool resumed = getScriptRuntimeInfo(&next, sizeof(next)) &&
        next.resumes > scheduler.resumes && getScriptRuntimeStatus() == ScriptRuntime_Ok;
    ScriptHook::Util::TextBuffer<384> report;
    report.Add("target_available=").UInt(target_available)
        .Add("\nverified_at_initialize=").UInt(valid_at_initialize)
        .Add("\nmain_build_id=").Add(target.main_build_id)
        .Add("\nhook_version=").UInt(version)
        .Add("\ndiagnostics_available=").UInt(diagnostics_available)
        .Add("\nwrong_size_rejected=").UInt(rejected)
        .Add("\nscheduler_resumed=").UInt(resumed).Add("\n");
    if (report.Complete()) (void)scriptSaveFile("result.txt", report.CStr(), report.Size());
}
}

SHV_NX_PLUGIN_WITH_INIT("target-identity", Main, Initialize)
