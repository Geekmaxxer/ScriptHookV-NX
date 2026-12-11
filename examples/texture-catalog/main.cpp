#include "script.h"
#include "shv/text.h"

namespace {
constexpr unsigned TextureCount = 80;
int textures[TextureCount];
unsigned run, loaded, failed, frames, stop_count, simultaneous;
bool duplicates_verified, retained_verified;

void Filename(unsigned index, char (&name)[11]) {
    const char pattern[] = "tile00.png";
    for (unsigned i = 0; i < sizeof(pattern); ++i) name[i] = pattern[i];
    name[4] = char('0' + index / 10);
    name[5] = char('0' + index % 10);
}

void Report() {
    ScriptHook::Util::TextBuffer<384> report;
    report.Add("run=").UInt(run).Add("\nfailed=").UInt(failed)
        .Add("\nloaded=").UInt(loaded).Add("\ncompleted_frames=").UInt(frames)
        .Add("\nduplicate_ids_verified=").UInt(duplicates_verified)
        .Add("\nretained_ids_verified=").UInt(retained_verified)
        .Add("\nstop_count=").UInt(stop_count)
        .Add("\nsimultaneous_queued=").UInt(simultaneous).Add("\n");
    if (report.Complete()) (void)scriptSaveFile("result.txt", report.CStr(), report.Size());
}

void Main() {
    ++run;
    loaded = failed = frames = simultaneous = 0;
    duplicates_verified = retained_verified = true;
    if (!(getScriptHookCapabilities() & SHV_NX_CAP_CUSTOM_TEXTURES)) {
        failed = 1;
        Report();
        return;
    }
    for (unsigned i = 0; i < TextureCount; ++i) {
        char name[11]{};
        Filename(i, name);
        const int previous = textures[i];
        const int texture = createTexture(name);
        if (!texture) { ++failed; break; }
        if (createTexture(name) != texture) duplicates_verified = false;
        if (previous && previous != texture) retained_verified = false;
        textures[i] = texture;
        ++loaded;
        WAIT(0);
    }
    if (loaded == TextureCount) {
        // Queue every image twice in one frame, including the highest valid
        // per-texture index. Subsequent frames reuse the released slots.
        for (unsigned i = 0; i < TextureCount * 2; ++i) {
            const ShvNxTextureDraw tile = {
                textures[i % TextureCount], i < TextureCount ? 0 : 63, int32_t(i % 5), 0,
                .035f, .046f, .5f, .5f,
                .16f + float(i % 16) * .045f, .19f + float(i / 16) * .066f,
                .125f, 1.f, 1.f, 1.f, 1.f, .75f
            };
            if (drawTextureChecked(&tile)) ++simultaneous;
            else ++failed;
        }
        WAIT(0);
        for (; frames < 360; ++frames) {
            const unsigned first = ((frames / 36) % 5) * 16;
            for (unsigned cell = 0; cell < 16; ++cell) {
                const ShvNxTextureDraw draw = {
                    textures[first + cell], 0, int32_t(cell), 0,
                    .065f, .065f, .5f, .5f,
                    .36f + float(cell % 4) * .09f, .28f + float(cell / 4) * .12f,
                    float(frames % 120) / 120.f, 1.f, 1.f, 1.f, 1.f, .75f
                };
                if (!drawTextureChecked(&draw)) ++failed;
            }
            WAIT(0);
        }
    }
    if (!duplicates_verified || !retained_verified) ++failed;
    Report();
}

void Stop() {
    ++stop_count;
    Report();
}

bool Initialize() {
    char reject = 0;
    size_t read = 0;
    if (!scriptReadFile("reject.txt", &reject, 1, &read) || read != 1 || reject != '1') return true;
    const int texture = createTexture("tile00.png");
    if (texture) {
        const ShvNxTextureDraw draw = {
            texture, 0, 0, 0, .15f, .15f, .5f, .5f, .5f, .5f, 0.f, 1.f, 1.f, 1.f, 1.f, 1.f
        };
        if (drawTextureChecked(&draw)) scriptSaveFile("startup-texture.txt", "queued\n", 7);
    }
    return false;
}
}

SHV_NX_PLUGIN_WITH_LIFECYCLE("texture-catalog-example", Main, Initialize, Stop)
