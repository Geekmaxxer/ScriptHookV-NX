#include "plugin_callbacks.hpp"
#include "plugin_metadata.hpp"
#include "../script/script_manager.hpp"
#include "../core/engine_api.hpp"
#include "natives.h"
namespace ScriptHook {
namespace {
struct Entry {
    void* owner;
    uintptr_t function;
    uint64_t repeat_at, serial;
    uint32_t kind, group, control, born, failures;
    float value;
    bool down, enabled;
};
constexpr size_t entries_per_page = (4096 - sizeof(void*)) / sizeof(Entry);
SlotStore<Entry, 128, entries_per_page> entries;
static_assert(sizeof(decltype(entries)::Page) <= 4096);
size_t metadata_bytes;
uint64_t next_serial = 1;
struct Call {Entry snapshot;ShvNxInputEvent input;ShvNxRenderFrame render;uint32_t key;uint8_t scan;bool up,was_down,alt,extended;};
Call* current;
void invoke(){
    const auto& c=*current;
    if(c.snapshot.kind==PluginCallbacks::Control)reinterpret_cast<ControlHandler>(c.snapshot.function)(&c.input);
    else if(c.snapshot.kind==PluginCallbacks::Render)reinterpret_cast<RenderCallback>(c.snapshot.function)(&c.render);
    else if(c.snapshot.kind==PluginCallbacks::Present)reinterpret_cast<PresentCallback>(c.snapshot.function)(&current->render);
    else reinterpret_cast<KeyboardHandler>(c.snapshot.function)(c.key,1,c.scan,c.extended,c.alt,c.was_down,c.up);
}
bool dispatch(Entry& entry,Call& call){
    if(!entry.enabled||!entry.function||entry.serial!=call.snapshot.serial)return false;
    current=&call;const auto started=sh_get_tick();const bool ok=ScriptManager::RunCleanup(invoke);current=nullptr;
    PluginLoader::RecordTime(call.snapshot.owner,1,sh_get_tick()-started);
    if(!ok&&entry.serial==call.snapshot.serial){++entry.failures;entry.enabled=false;PluginLoader::CallbackFailed();}
    return ok;
}
uint32_t virtual_key(uint32_t hid){
    if(hid>=4&&hid<=29)return 'A'+hid-4;
    if(hid>=30&&hid<=38)return '1'+hid-30;
    if(hid==39)return '0';
    if(hid>=58&&hid<=69)return 0x70+hid-58;
    if(hid>=104&&hid<=115)return 0x7c+hid-104;
    if(hid>=89&&hid<=97)return 0x61+hid-89;
    constexpr uint8_t specials[]={0x0d,0x1b,0x08,0x09,0x20,0xbd,0xbb,0xdb,0xdd,0xdc,0xdc,0xba,0xde,0xc0,0xbc,0xbe,0xbf,0x14};
    if(hid>=40&&hid<58)return specials[hid-40];
    constexpr uint8_t navigation[]={0x2c,0x91,0x13,0x2d,0x24,0x21,0x2e,0x23,0x22,0x27,0x25,0x28,0x26,0x90,0x6f,0x6a,0x6d,0x6b,0x0d};
    if(hid>=70&&hid<=88)return navigation[hid-70];
    if(hid==98)return 0x60;
    if(hid==99)return 0x6e;
    if(hid==101)return 0x5d;
    constexpr uint8_t modifiers[]={0xa2,0xa0,0xa4,0x5b,0xa3,0xa1,0xa5,0x5c};
    return hid>=224&&hid<=231?modifiers[hid-224]:0;
}
KeyboardState previous_keyboard{};uint64_t key_repeat[256];
KeyboardState sample{}, previous_sample{};
uint32_t input_frame, sampled_frame;
bool attempted_sample, sample_valid, consecutive;

bool key_down(const KeyboardState& state, uint32_t usage) {
    return (state.keys[usage >> 6] & (UINT64_C(1) << (usage & 63))) != 0;
}

void normalize_modifiers(KeyboardState& state) {
    // The HID modifier word has exact Alt sides but only aggregate Control,
    // Shift and GUI bits. Keep any explicit side reported in the key bitmap.
    constexpr uint32_t control = 1u << 0, shift = 1u << 1, left_alt = 1u << 2;
    constexpr uint32_t right_alt = 1u << 3, gui = 1u << 4;
    if (key_down(state, 226)) state.modifiers |= left_alt;
    if (key_down(state, 230)) state.modifiers |= right_alt;
    if (state.modifiers & left_alt) state.keys[3] |= UINT64_C(1) << (226 - 192);
    if (state.modifiers & right_alt) state.keys[3] |= UINT64_C(1) << (230 - 192);
    const auto use_left = [&](uint32_t flag, uint32_t usage) {
        if ((state.modifiers & flag) && !key_down(state, usage) && !key_down(state, usage + 4))
            state.keys[3] |= UINT64_C(1) << (usage - 192);
    };
    use_left(control, 224);
    use_left(shift, 225);
    use_left(gui, 227);
}

bool read_keyboard() {
    if(attempted_sample)return sample_valid;
    attempted_sample=true;
    consecutive=sample_valid&&uint32_t(input_frame-sampled_frame)==1;
    previous_sample=sample;
    sampled_frame=input_frame;
    sample_valid=EngineApi::Keyboard(sample);
    if(sample_valid)normalize_modifiers(sample);
    return sample_valid;
}

bool mapped_state(const KeyboardState& state,uint32_t key) {
    if(key==0x10)return key_down(state,225)||key_down(state,229);
    if(key==0x11)return key_down(state,224)||key_down(state,228);
    if(key==0x12)return key_down(state,226)||key_down(state,230);
    for(uint32_t usage=4;usage<232;++usage)
        if(key_down(state,usage)&&virtual_key(usage)==key)return true;
    return false;
}

bool extended_key(uint32_t usage) {
    // Dedicated navigation, keypad divide/Enter, application key and the
    // right-hand Ctrl/Alt and GUI keys use the extended form on Windows.
    return usage == 70 || (usage >= 73 && usage <= 82) || usage == 84 ||
        usage == 88 || usage == 101 || usage == 227 ||
        usage == 228 || usage == 230 || usage == 231;
}

void reset_keyboard_if_idle() {
    for (const auto& entry : entries)
        if (entry.enabled && entry.kind == PluginCallbacks::Keyboard) return;
    previous_keyboard = {};
    for (auto& deadline : key_repeat) deadline = 0;
}
}
bool PluginCallbacks::Register(void* owner,uint32_t kind,uintptr_t function,uint32_t group,uint32_t control,bool add,uint32_t frame){
    if(!owner||!function||kind>Keyboard||(kind==Control&&(group>2||control>359)))return false;
    if(kind==Keyboard&&!EngineApi::KeyboardSupported())return false;
    Entry* slot = nullptr;
    for (auto& entry : entries) {
        if (!entry.function) {
            if (!slot) slot = &entry;
            continue;
        }
        if (entry.owner != owner || entry.kind != kind || entry.function != function) continue;
        if (kind == Control && (entry.group != group || entry.control != control)) continue;
        if (!add) {
            entry = {};
            if (kind == Keyboard) reset_keyboard_if_idle();
        }
        else if (!entry.enabled) {
            entry.enabled = true;
            entry.born = frame;
        }
        return true;
    }
    if (!add || next_serial == UINT64_MAX) return false;
    if (!slot) {
        const auto index = entries.Capacity();
        if (!PluginMetadata::Ensure(entries, index, metadata_bytes)) return false;
        slot = &entries[index];
    }
    *slot = {owner, function, 0, next_serial++, kind, group, control, frame, 0, 0.f, false, true};
    return true;
}
size_t PluginCallbacks::MetadataBytes() { return metadata_bytes; }
size_t PluginCallbacks::Count(void* owner) {
    size_t count = 0;
    for (const auto& entry : entries)
        if (entry.function && (!owner || owner == entry.owner)) ++count;
    return count;
}
void PluginCallbacks::Enable(void* owner, bool enabled) {
    for (auto& entry : entries) if (entry.owner == owner) {
        entry.enabled = enabled;
        entry.down = false;
        entry.value = 0.f;
        entry.repeat_at = 0;
    }
    if (!enabled) reset_keyboard_if_idle();
}
void PluginCallbacks::Forget(void* owner) {
    for (auto& entry : entries) if (entry.owner == owner) entry = {};
    reset_keyboard_if_idle();
}
bool PluginCallbacks::Active(void* owner){for(const auto& e:entries)if(e.enabled&&e.function&&(!owner||owner==e.owner))return true;return false;}
uint32_t PluginCallbacks::Failures(void* owner){uint32_t n=0;for(const auto& e:entries)if(e.owner==owner)n+=e.failures;return n;}
void PluginCallbacks::BeginInputFrame(uint32_t frame){
    input_frame=frame;
    attempted_sample=false;
}
bool PluginCallbacks::KeyState(uint32_t key,uint32_t& flags){
    if(!key||key>255||!read_keyboard())return false;
    const bool down=mapped_state(sample,key);
    flags=down?uint32_t(ShvNxKey_Down):0;
    if(consecutive&&down!=mapped_state(previous_sample,key))
        flags|=down?ShvNxKey_Pressed:ShvNxKey_Released;
    return true;
}
void PluginCallbacks::TickInput(uint32_t frame){
    const auto ceiling=next_serial;const auto now=sh_get_tick();bool keyboard=false;
    for(auto& e:entries){
        if(!e.enabled||!e.function||e.serial>=ceiling||e.born==frame)continue;
        if(e.kind==Keyboard){keyboard=true;continue;}
        if(e.kind!=Control)continue;
        const auto identity=e.serial;
        const bool down=Natives::PAD::IS_DISABLED_CONTROL_PRESSED(int32_t(e.group),int32_t(e.control));
        const bool pressed_ok=getNativeCallStatus()==NativeCall_Ok;
        const float value=Natives::PAD::GET_DISABLED_CONTROL_NORMAL(int32_t(e.group),int32_t(e.control));
        if(!pressed_ok||getNativeCallStatus()!=NativeCall_Ok||!__builtin_isfinite(value))continue;
        uint32_t kind=0;
        if(down!=e.down){kind=down?ShvNxInput_Pressed:ShvNxInput_Released;e.repeat_at=now+19200*500;}
        else if(down&&now>=e.repeat_at){kind=ShvNxInput_Repeat;e.repeat_at=now+19200*100;}
        else if(value!=e.value)kind=ShvNxInput_Analog;
        e.down=down;e.value=value;
        if(kind&&e.serial==identity){Call call{};call.snapshot=e;call.input={sizeof(ShvNxInputEvent),frame,e.group,e.control,kind,value};dispatch(e,call);}
    }
    if (!keyboard) {
        // A stopped or unregistered listener must not leak an old key state
        // into the next listener's first frame.
        previous_keyboard = {};
        return;
    }
    if(!read_keyboard())return;
    const auto& state=sample;
    for(uint32_t hid=0;hid<256;++hid){
        const auto key=virtual_key(hid);if(!key)continue;
        const bool down = key_down(state, hid);
        const bool before = key_down(previous_keyboard, hid);
        if(down==before&&(!down||now<key_repeat[hid]))continue;
        key_repeat[hid]=now+19200*(down&&!before?500:100);
        for(auto& e:entries)if(e.enabled&&e.function&&e.kind==Keyboard&&e.serial<ceiling&&e.born!=frame){
            Call call{};call.snapshot=e;call.key=key;call.scan=uint8_t(hid);call.up=!down;call.was_down=before;
            call.alt = (state.modifiers & 12) != 0;
            call.extended = extended_key(hid);
            dispatch(e,call);
        }
    }
    previous_keyboard=state;
    reset_keyboard_if_idle();
}
void PluginCallbacks::TickRender(uint32_t frame){
    bool requested=false;
    for(const auto& e:entries)if(e.enabled&&e.function&&(e.kind==Render||e.kind==Present)){requested=true;break;}
    if(!requested)return;
    const auto ceiling=next_serial;int32_t width=0,height=0;
    Natives::GRAPHICS::GET_SCREEN_RESOLUTION(&width,&height);
    if(getNativeCallStatus()!=NativeCall_Ok||width<=0||height<=0)return;
    for(auto& e:entries)if(e.enabled&&e.function&&e.serial<ceiling&&e.born!=frame&&(e.kind==Render||e.kind==Present)){
        Call call{};call.snapshot=e;call.render={sizeof(ShvNxRenderFrame),frame,uint32_t(width),uint32_t(height),sh_get_tick()};dispatch(e,call);
    }
}
}
