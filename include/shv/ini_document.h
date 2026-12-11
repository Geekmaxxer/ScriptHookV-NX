#pragma once
#include "hash_map.h"
#include "numeric.h"
#include <initializer_list>

namespace ScriptHook::Ini {

enum class Status : uint32_t { Ok, InvalidArgument, InvalidUtf8, Syntax, LimitExceeded, NoMemory };
struct Error { Status status = Status::Ok; size_t line = 0; };
// Data limits, not total allocator charges: container capacity, metadata and
// simultaneous replacement candidates additionally use the plugin heap budget.
struct Limits {
    size_t input_bytes = 1024 * 1024;
    size_t text_bytes = 4 * 1024 * 1024;
    size_t entries = 16384;
    size_t sections = 4096;
};
struct View { const char* data; size_t bytes; };
struct EntryView { const char* section; const char* key; const char* value; size_t value_bytes; };

namespace Detail {
inline char Fold(char c) noexcept { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }
inline View Text(const char* text) noexcept { return {text, text ? strlen(text) : 0}; }
inline View Trim(View value) noexcept {
    while (value.bytes && (value.data[0] == ' ' || value.data[0] == '\t')) { ++value.data; --value.bytes; }
    while (value.bytes && (value.data[value.bytes - 1] == ' ' || value.data[value.bytes - 1] == '\t')) --value.bytes;
    return value;
}
inline bool Same(View a, View b) noexcept {
    if (a.bytes != b.bytes) return false;
    for (size_t i = 0; i < a.bytes; ++i) if (Fold(a.data[i]) != Fold(b.data[i])) return false;
    return true;
}
inline bool Utf8(View value, bool lines = false) noexcept {
    if (!value.data && value.bytes) return false;
    for (size_t i = 0; i < value.bytes;) {
        const auto c = static_cast<unsigned char>(value.data[i]);
        if (c < 0x80) {
            if (!c || (c < 32 && c != '\t' && !(lines && (c == '\n' || c == '\r'))) || c == 127) return false;
            ++i; continue;
        }
        const size_t n = c >= 0xc2 && c <= 0xdf ? 2 : c >= 0xe0 && c <= 0xef ? 3 : c >= 0xf0 && c <= 0xf4 ? 4 : 0;
        if (!n || n > value.bytes - i) return false;
        for (size_t j = 1; j < n; ++j) if ((static_cast<unsigned char>(value.data[i + j]) & 0xc0) != 0x80) return false;
        const auto second = static_cast<unsigned char>(value.data[i + 1]);
        if ((c == 0xe0 && second < 0xa0) || (c == 0xed && second >= 0xa0) ||
            (c == 0xf0 && second < 0x90) || (c == 0xf4 && second >= 0x90)) return false;
        i += n;
    }
    return true;
}
inline bool Name(View value, bool section) noexcept {
    if (!Utf8(value) || (!section && !value.bytes) || Trim(value).bytes != value.bytes) return false;
    if (!section && (value.data[0] == '#' || value.data[0] == ';')) return false;
    for (size_t i = 0; i < value.bytes; ++i)
        if (value.data[i] == '[' || value.data[i] == ']' || value.data[i] == '=' || value.data[i] == '\t') return false;
    return true;
}
inline bool Value(View value) noexcept {
    if (!Utf8(value, true)) return false;
    for (size_t i = 0; i < value.bytes; ++i) if (value.data[i] == '\r') return false;
    return true;
}
inline uint64_t Hash(View section, View key) noexcept {
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < section.bytes; ++i) { h ^= static_cast<unsigned char>(Fold(section.data[i])); h *= UINT64_C(1099511628211); }
    h *= UINT64_C(1099511628211); // NUL separator; names cannot contain NUL.
    for (size_t i = 0; i < key.bytes; ++i) { h ^= static_cast<unsigned char>(Fold(key.data[i])); h *= UINT64_C(1099511628211); }
    return h;
}
inline View Line(View input, size_t& at) noexcept {
    const size_t begin = at;
    while (at < input.bytes && input.data[at] != '\n') ++at;
    size_t end = at;
    if (at < input.bytes) ++at;
    if (end > begin && input.data[end - 1] == '\r') --end;
    return {input.data + begin, end - begin};
}
}

class Document final {
    using String = Containers::String;
    struct Section { String name; bool active = false; };
    struct Entry {
        String text;
        size_t key_bytes = 0, section = SIZE_MAX, next = SIZE_MAX;
        const char* Key() const noexcept { return text.CStr(); }
        const char* Value() const noexcept { return text.CStr() + key_bytes + 1; }
        size_t ValueBytes() const noexcept { return text.Size() - key_bytes - 1; }
    };
    Containers::Vector<Section> sections_;
    Containers::Vector<Entry> entries_;
    Containers::HashMap<uint64_t, size_t> heads_;
    Limits limits_{};
    Error error_{};
    size_t count_ = 0, section_count_ = 0, text_bytes_ = 0, free_ = SIZE_MAX;

    bool Fail(Status status, size_t line = 0) noexcept { error_ = {status, line}; return false; }
    size_t SectionIndex(View name) const noexcept {
        for (size_t i = 0; i < sections_.Size(); ++i) {
            const auto& s = *sections_.At(i);
            if (s.active && Detail::Same(Detail::Text(s.name.CStr()), name)) return i;
        }
        return SIZE_MAX;
    }
    size_t Find(View section, View key) const noexcept {
        const auto* head = heads_.Find(Detail::Hash(section, key));
        for (size_t at = head ? *head : SIZE_MAX; at != SIZE_MAX; at = entries_.At(at)->next) {
            const auto& e = *entries_.At(at);
            if (Detail::Same(Detail::Text(sections_.At(e.section)->name.CStr()), section) &&
                Detail::Same(Detail::Text(e.Key()), key)) return at;
        }
        return SIZE_MAX;
    }
    bool Fits(size_t add, size_t remove = 0) const noexcept {
        return remove <= text_bytes_ && text_bytes_ - remove <= limits_.text_bytes &&
            add <= limits_.text_bytes - (text_bytes_ - remove);
    }
    template<class T> static bool ReserveOne(Containers::Vector<T>& values) noexcept {
        if (values.Size() < values.Capacity()) return true;
        if (values.Size() == SIZE_MAX) return false;
        size_t capacity = values.Capacity() > SIZE_MAX / 2 ? SIZE_MAX : values.Capacity() * 2;
        if (capacity < 8) capacity = 8;
        if (capacity < values.Size() + 1) capacity = values.Size() + 1;
        return values.TryReserve(capacity);
    }
    void EraseAt(size_t at) noexcept {
        auto& e = *entries_.At(at);
        const uint64_t hash = Detail::Hash(Detail::Text(sections_.At(e.section)->name.CStr()), Detail::Text(e.Key()));
        auto* head = heads_.Find(hash);
        size_t* link = head;
        while (*link != at) link = &entries_.At(*link)->next;
        *link = e.next;
        if (*head == SIZE_MAX) (void)heads_.Erase(hash);
        text_bytes_ -= e.key_bytes + e.ValueBytes() + 2;
        e.text.Reset(); e.key_bytes = 0; e.section = SIZE_MAX; e.next = free_; free_ = at; --count_;
    }
    bool Add(View section, View key, View value) noexcept {
        if (!Detail::Name(section, true) || !Detail::Name(key, false) || !Detail::Value(value)) return Fail(Status::InvalidArgument);
        size_t sid = SectionIndex(section), vacant = SIZE_MAX;
        const bool new_section = sid == SIZE_MAX;
        if (count_ >= limits_.entries || (new_section && section_count_ >= limits_.sections)) return Fail(Status::LimitExceeded);
        if (key.bytes > SIZE_MAX - 2 || value.bytes > SIZE_MAX - 2 - key.bytes) return Fail(Status::LimitExceeded);
        size_t added = key.bytes + value.bytes + 2;
        if (new_section) {
            if (section.bytes == SIZE_MAX || added > SIZE_MAX - section.bytes - 1) return Fail(Status::LimitExceeded);
            added += section.bytes + 1;
            for (size_t i = 0; i < sections_.Size(); ++i) if (!sections_.At(i)->active) { vacant = i; break; }
            sid = vacant == SIZE_MAX ? sections_.Size() : vacant;
        }
        if (!Fits(added)) return Fail(Status::LimitExceeded);
        Entry candidate; Section new_name;
        candidate.key_bytes = key.bytes;
        if (!candidate.text.TryReserve(key.bytes + value.bytes + 1) ||
            !candidate.text.TryAssign(key.data, key.bytes) || !candidate.text.TryAppend("\0", 1) ||
            !candidate.text.TryAppend(value.data, value.bytes) ||
            (new_section && !new_name.name.TryAssign(section.data, section.bytes))) return Fail(Status::NoMemory);
        const auto hash = Detail::Hash(section, key);
        if ((free_ == SIZE_MAX && !ReserveOne(entries_)) ||
            (new_section && vacant == SIZE_MAX && !ReserveOne(sections_)) ||
            (!heads_.Find(hash) && !heads_.TryReserve(heads_.Size() + 1))) return Fail(Status::NoMemory);
        // All fallible work precedes publication. Growth moves String objects,
        // while their separately owned character buffers remain stable.
        if (new_section) {
            new_name.active = true;
            if (vacant == SIZE_MAX) (void)sections_.TryPushBack(std::move(new_name));
            else *sections_.At(vacant) = std::move(new_name);
            ++section_count_;
        }
        const auto* head = heads_.Find(hash);
        candidate.section = sid; candidate.next = head ? *head : SIZE_MAX;
        const size_t at = free_ == SIZE_MAX ? entries_.Size() : free_;
        if (free_ == SIZE_MAX) (void)entries_.TryPushBack(std::move(candidate));
        else { free_ = entries_.At(at)->next; *entries_.At(at) = std::move(candidate); }
        if (auto* existing = heads_.Find(hash)) *existing = at;
        else (void)heads_.TryInsert(hash, at);
        ++count_; text_bytes_ += added; error_ = {}; return true;
    }
public:
    Document() noexcept = default;
    explicit Document(Limits limits) noexcept : limits_(limits) {}
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;
    Document(Document&& other) noexcept { Swap(other); }
    Document& operator=(Document&& other) noexcept { if (this != &other) { Reset(); Swap(other); } return *this; }
    void Swap(Document& other) noexcept {
        sections_.Swap(other.sections_); entries_.Swap(other.entries_); heads_.Swap(other.heads_);
        std::swap(limits_, other.limits_); std::swap(error_, other.error_);
        std::swap(count_, other.count_); std::swap(section_count_, other.section_count_);
        std::swap(text_bytes_, other.text_bytes_); std::swap(free_, other.free_);
    }
    void Reset() noexcept {
        heads_.Reset(); entries_.Reset(); sections_.Reset();
        count_ = section_count_ = text_bytes_ = 0; free_ = SIZE_MAX; error_ = {};
    }
    size_t EntryCount() const noexcept { return count_; }
    size_t SectionCount() const noexcept { return section_count_; }
    size_t TextBytes() const noexcept { return text_bytes_; }
    Error LastError() const noexcept { return error_; }
    Limits Bounds() const noexcept { return limits_; }
    const char* SectionAt(size_t index) const noexcept {
        for (const auto& s : sections_) if (s.active && !index--) return s.name.CStr();
        return nullptr;
    }
    bool EntryAt(size_t index, EntryView& output) const noexcept {
        for (const auto& e : entries_) if (e.section != SIZE_MAX && !index--) {
            output = {sections_.At(e.section)->name.CStr(), e.Key(), e.Value(), e.ValueBytes()}; return true;
        }
        return false;
    }
    const char* Get(const char* section, const char* key, const char* fallback = nullptr) const noexcept {
        if (!key) return fallback;
        const size_t at = Find(Detail::Text(section), Detail::Text(key));
        return at == SIZE_MAX ? fallback : entries_.At(at)->Value();
    }
    size_t ValueCount(const char* section, const char* key) const noexcept {
        if (!key) return 0;
        const auto s = Detail::Text(section), k = Detail::Text(key);
        const auto* head = heads_.Find(Detail::Hash(s, k)); size_t count = 0;
        for (size_t at = head ? *head : SIZE_MAX; at != SIZE_MAX; at = entries_.At(at)->next) {
            const auto& e = *entries_.At(at);
            if (Detail::Same(Detail::Text(sections_.At(e.section)->name.CStr()), s) && Detail::Same(Detail::Text(e.Key()), k)) ++count;
        }
        return count;
    }
    // Newest-to-oldest occurrence order, independent of reusable record slots.
    const char* ValueAt(const char* section, const char* key, size_t occurrence) const noexcept {
        if (!key) return nullptr;
        const auto s = Detail::Text(section), k = Detail::Text(key);
        const auto* head = heads_.Find(Detail::Hash(s, k));
        for (size_t at = head ? *head : SIZE_MAX; at != SIZE_MAX; at = entries_.At(at)->next) {
            const auto& e = *entries_.At(at);
            if (Detail::Same(Detail::Text(sections_.At(e.section)->name.CStr()), s) &&
                Detail::Same(Detail::Text(e.Key()), k) && !occurrence--) return e.Value();
        }
        return nullptr;
    }
    bool AddSection(const char* name) noexcept {
        if (!name || !Detail::Name(Detail::Text(name), true)) return Fail(Status::InvalidArgument);
        const auto text = Detail::Text(name);
        if (SectionIndex(text) != SIZE_MAX) { error_ = {}; return true; }
        if (section_count_ >= limits_.sections || text.bytes == SIZE_MAX || !Fits(text.bytes + 1)) return Fail(Status::LimitExceeded);
        Section candidate;
        if (!candidate.name.TryAssign(text.data, text.bytes)) return Fail(Status::NoMemory);
        candidate.active = true; size_t vacant = SIZE_MAX;
        for (size_t i = 0; i < sections_.Size(); ++i) if (!sections_.At(i)->active) { vacant = i; break; }
        if (vacant == SIZE_MAX) { if (!sections_.TryPushBack(std::move(candidate))) return Fail(Status::NoMemory); }
        else *sections_.At(vacant) = std::move(candidate);
        ++section_count_; text_bytes_ += text.bytes + 1; error_ = {}; return true;
    }
    bool Append(const char* section, const char* key, const char* value) noexcept {
        return key && value ? Add(Detail::Text(section), Detail::Text(key), Detail::Text(value)) : Fail(Status::InvalidArgument);
    }
    // Replace only the newest matching value; Append preserves repeated keys.
    bool Set(const char* section, const char* key, const char* value) noexcept {
        if (!key || !value || !Detail::Name(Detail::Text(section), true) || !Detail::Name(Detail::Text(key), false) || !Detail::Value(Detail::Text(value))) return Fail(Status::InvalidArgument);
        const size_t at = Find(Detail::Text(section), Detail::Text(key));
        if (at == SIZE_MAX) return Append(section, key, value);
        auto& e = *entries_.At(at); const size_t bytes = strlen(value);
        if (!Fits(bytes, e.ValueBytes())) return Fail(Status::LimitExceeded);
        String candidate;
        if (bytes > SIZE_MAX - e.key_bytes - 1 || !candidate.TryReserve(e.key_bytes + bytes + 1) ||
            !candidate.TryAssign(e.Key(), e.key_bytes) || !candidate.TryAppend("\0", 1) ||
            !candidate.TryAppend(value, bytes)) return Fail(Status::NoMemory);
        text_bytes_ = text_bytes_ - e.ValueBytes() + bytes;
        e.text = std::move(candidate); error_ = {}; return true;
    }
    size_t Remove(const char* section, const char* key) noexcept {
        if (!key) return 0;
        size_t count = 0, at;
        while ((at = Find(Detail::Text(section), Detail::Text(key))) != SIZE_MAX) { EraseAt(at); ++count; }
        error_ = {}; return count;
    }
    bool RemoveSection(const char* section) noexcept {
        const size_t sid = SectionIndex(Detail::Text(section));
        if (sid == SIZE_MAX) return false;
        for (size_t i = 0; i < entries_.Size(); ++i) if (entries_.At(i)->section == sid) EraseAt(i);
        auto& s = *sections_.At(sid); text_bytes_ -= s.name.Size() + 1; s.name.Reset(); s.active = false;
        --section_count_; error_ = {}; return true;
    }
    bool CopyFrom(const Document& source) noexcept {
        if (this == &source) return true;
        Document candidate(source.limits_);
        for (const auto& s : source.sections_) if (s.active && !candidate.AddSection(s.name.CStr())) return Fail(candidate.error_.status);
        // Reverse hash-chain order is insertion order even after record reuse.
        Containers::Vector<size_t> order;
        for (size_t section = 0; section < source.sections_.Size(); ++section) if (source.sections_.At(section)->active) {
            for (size_t bucket = 0; bucket < source.heads_.BucketCount(); ++bucket) if (const auto* head = source.heads_.ValueAt(bucket)) {
                order.Clear();
                for (size_t at = *head; at != SIZE_MAX; at = source.entries_.At(at)->next)
                    if (source.entries_.At(at)->section == section && !order.TryPushBack(at)) return Fail(Status::NoMemory);
                for (size_t n = order.Size(); n; --n) {
                    const auto& e = *source.entries_.At(*order.At(n - 1));
                    if (!candidate.Append(source.sections_.At(section)->name.CStr(), e.Key(), e.Value())) return Fail(candidate.error_.status);
                }
            }
        }
        Swap(candidate); error_ = {}; return true;
    }
    bool Parse(const char* input, size_t bytes, Limits limits = {}) noexcept {
        if ((!input && bytes) || bytes > limits.input_bytes) return Fail(bytes > limits.input_bytes ? Status::LimitExceeded : Status::InvalidArgument);
        View source{input ? input : "", bytes};
        if (!Detail::Utf8(source, true)) return Fail(Status::InvalidUtf8);
        Document candidate(limits); String section; size_t at = 0, line_number = 0;
        if (bytes >= 3 && !memcmp(source.data, "\xef\xbb\xbf", 3)) at = 3;
        while (at < source.bytes) {
            auto line = Detail::Trim(Detail::Line(source, at)); ++line_number;
            if (!line.bytes || line.data[0] == ';' || line.data[0] == '#') continue;
            if (line.data[0] == '[') {
                size_t end = 1; while (end < line.bytes && line.data[end] != ']') ++end;
                if (end == line.bytes) return Fail(Status::Syntax, line_number);
                auto tail = Detail::Trim({line.data + end + 1, line.bytes - end - 1});
                if (tail.bytes && tail.data[0] != ';' && tail.data[0] != '#') return Fail(Status::Syntax, line_number);
                const auto name = Detail::Trim({line.data + 1, end - 1});
                if (!Detail::Name(name, true)) return Fail(Status::Syntax, line_number);
                if (!section.TryAssign(name.data, name.bytes)) return Fail(Status::NoMemory, line_number);
                if (!candidate.AddSection(section.CStr())) return Fail(candidate.error_.status, line_number);
                continue;
            }
            size_t split = 0; while (split < line.bytes && line.data[split] != '=') ++split;
            if (split == line.bytes) return Fail(Status::Syntax, line_number);
            const auto key = Detail::Trim({line.data, split});
            auto value = Detail::Trim({line.data + split + 1, line.bytes - split - 1});
            if (!Detail::Name(key, false)) return Fail(Status::Syntax, line_number);
            String multiline;
            if (value.bytes >= 3 && !memcmp(value.data, "<<<", 3)) {
                const View tag{value.data + 3, value.bytes - 3};
                if (!tag.bytes || !Detail::Name(tag, false)) return Fail(Status::Syntax, line_number);
                bool closed = false, first = true;
                const size_t begin = at; size_t finish = at, needed = 0;
                while (at < source.bytes) {
                    const size_t line_start = at;
                    const auto content = Detail::Line(source, at); ++line_number;
                    if (content.bytes == tag.bytes && !memcmp(content.data, tag.data, tag.bytes)) { closed = true; finish = line_start; break; }
                    if (!first) { if (needed == limits.text_bytes) return Fail(Status::LimitExceeded, line_number); ++needed; }
                    if (content.bytes > limits.text_bytes || needed > limits.text_bytes - content.bytes) return Fail(Status::LimitExceeded, line_number);
                    needed += content.bytes;
                    first = false;
                }
                if (!closed) return Fail(Status::Syntax, line_number);
                if (!multiline.TryReserve(needed)) return Fail(Status::NoMemory, line_number);
                first = true;
                for (size_t cursor = begin; cursor < finish;) {
                    const auto content = Detail::Line(source, cursor);
                    if (!first) (void)multiline.TryAppend("\n", 1);
                    (void)multiline.TryAppend(content.data, content.bytes); first = false;
                }
                value = {multiline.CStr(), multiline.Size()};
            }
            if (!Detail::Value(value)) return Fail(Status::Syntax, line_number);
            if (!candidate.Add(Detail::Text(section.CStr()), key, value)) return Fail(candidate.error_.status, line_number);
        }
        Swap(candidate); error_ = {}; return true;
    }
    bool TryInt(const char* section, const char* key, int64_t& output) const noexcept {
        const char* text = Get(section, key);
        if (!text || !*text) return false;
        const bool negative = *text == '-'; if (negative || *text == '+') ++text;
        if (!*text) return false;
        const uint64_t bound = negative ? UINT64_C(9223372036854775808) : INT64_MAX;
        uint64_t value = 0;
        while (*text) { const unsigned digit = unsigned(*text++ - '0'); if (digit > 9 || value > (bound - digit) / 10) return false; value = value * 10 + digit; }
        output = negative ? (value == UINT64_C(9223372036854775808) ? INT64_MIN : -int64_t(value)) : int64_t(value); return true;
    }
    bool TryBool(const char* section, const char* key, bool& output) const noexcept {
        const char* text = Get(section, key); if (!text) return false;
        const auto value = Detail::Text(text);
        for (const auto* word : {"true", "yes", "on", "1"}) if (Detail::Same(value, Detail::Text(word))) { output = true; return true; }
        for (const auto* word : {"false", "no", "off", "0"}) if (Detail::Same(value, Detail::Text(word))) { output = false; return true; }
        return false;
    }
    bool TryReal(const char* section, const char* key, double& output) const noexcept {
        const auto* text = Get(section, key); return text && Numeric::ParseDouble(text, strlen(text), output) == Numeric::Status::Ok;
    }
    bool SetInt(const char* section, const char* key, int64_t value) noexcept {
        char buffer[32]; const int n = snprintf(buffer, sizeof(buffer), "%lld", static_cast<long long>(value));
        return n >= 0 && size_t(n) < sizeof(buffer) ? Set(section, key, buffer) : Fail(Status::InvalidArgument);
    }
    bool SetBool(const char* section, const char* key, bool value) noexcept { return Set(section, key, value ? "true" : "false"); }
    bool SetReal(const char* section, const char* key, double value) noexcept {
        char buffer[64]; size_t bytes = 0;
        return Numeric::FormatDouble(value, buffer, sizeof(buffer), bytes) == Numeric::Status::Ok ? Set(section, key, buffer) : Fail(Status::InvalidArgument);
    }

    // Canonical UTF-8/LF output. Comments/layout are intentionally not retained.
    // Repeated values are emitted oldest first, so reparsing preserves Get/ValueAt.
    bool Serialize(Containers::String& output, size_t maximum_bytes) const noexcept {
        Containers::String candidate;
        size_t needed = 0;
        for (unsigned phase = 0; phase < 2; ++phase) {
            auto add = [&](const char* text, size_t bytes) noexcept {
                if (!phase) { if (needed > maximum_bytes || bytes > maximum_bytes - needed) return false; needed += bytes; return true; }
                return candidate.TryAppend(text, bytes);
            };
            auto emit = [&](const Entry& e) noexcept {
                if (!add(e.Key(), e.key_bytes) || !add("=", 1)) return false;
                const auto value = Detail::Text(e.Value());
                bool block = Detail::Trim(value).bytes != value.bytes || (value.bytes >= 3 && !memcmp(value.data, "<<<", 3));
                for (size_t i = 0; i < value.bytes; ++i) if (value.data[i] == '\n') block = true;
                if (!block) return add(value.data, value.bytes) && add("\n", 1);
                char tag[48]; size_t nonce = 0;
                for (;;) {
                    const int n = snprintf(tag, sizeof(tag), "SHVNX_VALUE_%llu", static_cast<unsigned long long>(nonce));
                    if (n < 0 || size_t(n) >= sizeof(tag)) return false;
                    bool collision = false; size_t at = 0;
                    while (at < value.bytes) { const auto line = Detail::Line(value, at); if (line.bytes == size_t(n) && !memcmp(line.data, tag, size_t(n))) { collision = true; break; } }
                    if (!collision) break;
                    if (nonce == SIZE_MAX) return false;
                    ++nonce;
                }
                const auto n = strlen(tag);
                return add("<<<", 3) && add(tag, n) && add("\n", 1) && add(value.data, value.bytes) && add("\n", 1) && add(tag, n) && add("\n", 1);
            };
            // Global keys must precede named sections, including when added later.
            Containers::Vector<size_t> order;
            for (unsigned pass = 0; pass < 2; ++pass) for (size_t sid = 0; sid < sections_.Size(); ++sid) {
                const auto& section = *sections_.At(sid);
                if (!section.active || bool(section.name.Size()) != bool(pass)) continue;
                if (pass && (!add("[", 1) || !add(section.name.CStr(), section.name.Size()) || !add("]\n", 2))) return false;
                if (!pass && !add("[]\n", 3)) return false;
                for (size_t bucket = 0; bucket < heads_.BucketCount(); ++bucket) if (const auto* head = heads_.ValueAt(bucket)) {
                    order.Clear();
                    for (size_t at = *head; at != SIZE_MAX; at = entries_.At(at)->next)
                        if (entries_.At(at)->section == sid && !order.TryPushBack(at)) return false;
                    for (size_t n = order.Size(); n; --n) if (!emit(*entries_.At(*order.At(n - 1)))) return false;
                }
            }
            if (!phase && !candidate.TryReserve(needed)) return false;
        }
        output = std::move(candidate); return true;
    }
};
}
