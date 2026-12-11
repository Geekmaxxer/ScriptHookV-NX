#include "script.h"
#include "shv/text.h"

namespace {
void Run() {
    unsigned samples = 0, down = 0, pressed = 0, released = 0, alt = 0, failures = 0;
    const bool supported = (getScriptHookCapabilities() & SHV_NX_CAP_KEYBOARD_POLLING) != 0;
    uint32_t sentinel = 123;
    const bool invalid_rejected = !scriptGetKeyState(256, &sentinel) && sentinel == 123;
    for (unsigned block = 0; block < (supported ? 30u : 1u); ++block) {
        for (unsigned frame = 0; frame < 60; ++frame) {
            uint32_t state = 0, repeated = 0, menu = 0, left = 0, right = 0;
            if (scriptGetKeyState('A', &state)) {
                ++samples;
                down += (state & ShvNxKey_Down) != 0;
                pressed += (state & ShvNxKey_Pressed) != 0;
                released += (state & ShvNxKey_Released) != 0;
                if (!scriptGetKeyState('A', &repeated) || repeated != state ||
                    !scriptGetKeyState(0x12, &menu) || !scriptGetKeyState(0xa4, &left) ||
                    !scriptGetKeyState(0xa5, &right) ||
                    ((menu ^ (left | right)) & ShvNxKey_Down)) ++failures;
                alt += (menu & ShvNxKey_Down) != 0;
            }
            WAIT(0);
        }
        ScriptHook::Util::TextBuffer<256> report;
        report.Add("supported=").UInt(supported).Add("\ninvalid_rejected=").UInt(invalid_rejected)
            .Add("\nsamples=").UInt(samples).Add("\ndown=").UInt(down)
            .Add("\npressed=").UInt(pressed).Add("\nreleased=").UInt(released)
            .Add("\nalt=").UInt(alt).Add("\nfailures=").UInt(failures)
            .Add("\ncompleted=").UInt(!supported || block == 29).Add("\n");
        if (report.Complete()) (void)scriptSaveFile("result.txt", report.CStr(), report.Size());
    }
}
}

SHV_NX_PLUGIN("keyboard-polling", Run)
