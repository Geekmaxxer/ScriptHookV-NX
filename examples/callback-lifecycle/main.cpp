#include "script.h"
#include "shv/text.h"
#include <utility>

namespace {
constexpr size_t Count = 128;
unsigned calls[Count], presentations, replacements, runs;
uint32_t first_frame;
bool valid;

void Present(void* data) {
    const auto* frame = static_cast<const ShvNxRenderFrame*>(data);
    ++presentations;
    if (!frame || frame->frame == first_frame || !frame->width || !frame->height) valid = false;
}

void Replacement(const ShvNxRenderFrame* frame) {
    ++replacements;
    if (frame->frame == first_frame) valid = false;
}

template<size_t Index>
void Render(const ShvNxRenderFrame* frame) {
    ++calls[Index];
    if constexpr (Index == 0) {
        if (calls[Index] != 1) return;
        // Force page growth inside dispatch, then reuse a pending listener's slot.
        first_frame = frame->frame;
        if (!presentCallbackRegisterChecked(Present) || !renderCallbackUnregister(Render<Count - 1>) ||
            !renderCallbackRegister(Replacement)) valid = false;
    }
}

template<size_t... I>
bool Register(std::index_sequence<I...>) {
    return (renderCallbackRegister(Render<I>) && ...);
}

template<size_t... I>
void Remove(std::index_sequence<I...>) {
    (renderCallbackUnregister(Render<I>), ...);
    renderCallbackUnregister(Replacement);
    presentCallbackUnregister(Present);
}

void Run() {
    ++runs;
    for (auto& count : calls) count = 0;
    presentations = replacements = 0;
    constexpr auto indices = std::make_index_sequence<Count>{};
    valid = Register(indices) && renderCallbackRegister(Render<0>);
    for (unsigned frame = 0; valid && frame < 30 && calls[0] < 4; ++frame) WAIT(0);
    Remove(indices);
    const unsigned frames = calls[0];
    const auto presented = presentations;
    WAIT(0);
    const bool removed = calls[0] == frames && presentations == presented;
    bool consistent = frames >= 4 && calls[Count - 1] == 0;
    for (size_t i = 1; i < Count - 1; ++i) consistent &= calls[i] == frames;
    ScriptHook::Util::TextBuffer<192> report;
    report.Add("run=").UInt(runs).Add("\nregistered=").UInt(valid).Add("\nframes=").UInt(frames)
        .Add("\nconsistent=").UInt(consistent).Add("\nremoved=").UInt(removed)
        .Add("\ndeferred=").UInt(presentations + 1 == frames && replacements + 1 == frames).Add("\n");
    if (report.Complete()) scriptSaveFile("result.txt", report.CStr(), report.Size());
}
}

SHV_NX_PLUGIN("callback-lifecycle", Run)
