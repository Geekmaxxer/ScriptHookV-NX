#include "script.h"
#include "shv/ini_file.h"
#include "shv/input.h"
#include "shv/managed.h"
#include "shv/text.h"

namespace {
struct Sprite {
    int id;
    float aspect;

    bool Load(const char* name) {
        ScriptHook::Util::TextBuffer<80> path;
        path.Add("skins/default/").Add(name).Add(".png");
        id = path.Complete() ? createTexture(path.CStr()) : 0;
        ShvNxTextureInfo info{};
        if (!scriptGetTextureInfo(id, &info, sizeof(info)) || !info.width || !info.height) return false;
        aspect = float(info.height) / float(info.width);
        return true;
    }

    bool Draw(int index, int layer, float x, float width, float scale) const {
        const ShvNxTextureDraw draw{id, index, layer, 0, width, width * aspect, .5f, .5f,
            x, .845f, 0.f, scale, 1.f, 1.f, 1.f, 1.f};
        return drawTextureChecked(&draw);
    }
};

Sprite panel, digits[10], units[2];
bool miles, vehicle_only;
unsigned frames, rejected, vehicle_frames;
bool running;

bool LoadSkin() {
    if (!scriptAssetsAvailable() || !(getScriptHookCapabilities() & SHV_NX_CAP_TEXTURE_INFO)) return false;
    auto config = ScriptHook::Memory::Managed<ScriptHook::Ini::FileLoadTask>::TryMake();
    ScriptHook::Ini::Limits limits;
    limits.input_bytes = 4096;
    if (!config || !config.Get()->Begin("skins/default/layout.ini", limits, 1024,
                                        ScriptHook::Data::ReadSource::Assets)) return false;
    using State = ScriptHook::Ini::LoadState;
    for (;;) {
        const auto state = config.Get()->Step();
        if (state == State::Complete) break;
        if (state != State::Reading && state != State::Parsing) return false;
        WAIT(0);
    }
    const auto& layout = config.Get()->Current();
    if (!layout.TryBool("display", "vehicle_only", vehicle_only) ||
        !layout.TryBool("display", "miles", miles)) return false;
    char preference = 0;
    size_t bytes = 0;
    if (scriptReadFile("units.txt", &preference, 1, &bytes) && bytes == 1 &&
        (preference == '0' || preference == '1')) miles = preference == '1';

    if (!panel.Load("panel")) return false;
    for (unsigned i = 0; i < 10; ++i) {
        WAIT(0);
        const char name[] = {char('0' + i), 0};
        if (!digits[i].Load(name)) return false;
    }
    return units[0].Load("kmh") && units[1].Load("mph");
}

void Render(const ShvNxRenderFrame* frame) {
    if (!frame->height || HUD::IS_PAUSE_MENU_ACTIVE()) return;
    const auto player = PLAYER::PLAYER_PED_ID();
    if (!player || getNativeCallStatus() != NativeCall_Ok) return;
    const auto vehicle = PED::GET_VEHICLE_PED_IS_IN(player, false);
    if (getNativeCallStatus() != NativeCall_Ok || (!vehicle && vehicle_only)) return;
    const float speed = ENTITY::GET_ENTITY_SPEED(vehicle ? vehicle : player);
    if (getNativeCallStatus() != NativeCall_Ok || !__builtin_isfinite(speed) || speed < 0.f) return;
    const float value = speed * (miles ? 2.2369363f : 3.6f);
    unsigned number = value >= 999.f ? 999 : unsigned(value + .5f);
    const float scale = float(frame->width) / float(frame->height);
    // Submit the backing panel last. The lower level places it behind the readout.
    bool queued = units[miles].Draw(0, 0, .904f, .044f, scale);
    for (int column = 0; column < 3; ++column) {
        queued &= digits[number % 10].Draw(column, 0, .851f - .029f * column, .025f, scale);
        number /= 10;
    }
    queued &= panel.Draw(0, -1, .855f, .17f, scale);
    ++frames;
    if (vehicle) ++vehicle_frames;
    if (!queued) ++rejected;
}

void Stop() {
    // Load Now should rebuild the listener only after all dependencies are ready.
    if (!running) return;
    running = false;
    renderCallbackUnregister(Render);
    ScriptHook::Util::TextBuffer<128> report;
    report.Add("frames=").UInt(frames).Add("\nvehicle_frames=").UInt(vehicle_frames)
        .Add("\nqueue_failures=").UInt(rejected).Add("\n");
    scriptSaveFile("status.txt", report.CStr(), report.Size());
}

void Run() {
    frames = rejected = vehicle_frames = 0;
    if (!LoadSkin() || !renderCallbackRegister(Render)) {
        constexpr char message[] = "Check the runtime and skins/default installation.\n";
        scriptSaveFile("status.txt", message, sizeof(message) - 1);
        return;
    }
    running = true;
    ScriptHook::Input::ShoulderChord toggle(ScriptHook::Input::Button::Up);
    for (;;) {
        if (toggle.Poll()) {
            miles = !miles;
            const char preference = miles ? '1' : '0';
            scriptSaveFile("units.txt", &preference, 1);
        }
        WAIT(0);
    }
}
}

SHV_NX_PLUGIN_WITH_STOP("speedometer", Run, Stop)
