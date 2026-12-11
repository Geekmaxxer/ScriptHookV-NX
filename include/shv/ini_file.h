#pragma once
#include "ini_document.h"
#include "file_transfer.h"

namespace ScriptHook::Ini {
enum class LoadState : uint32_t { Idle, Reading, Parsing, Complete, Failed, Cancelled };

// Explicit Step boundaries for input transfer and one synchronous parse. Current
// remains the last complete document after failed/cancelled replacement loads.
class FileLoadTask final {
    Data::FileReadTask reader_;
    Document current_;
    Limits limits_{};
    Error error_{};
    LoadState state_ = LoadState::Idle;
    uint64_t transferred_ = 0;
public:
    FileLoadTask() noexcept = default;
    FileLoadTask(const FileLoadTask&) = delete;
    FileLoadTask& operator=(const FileLoadTask&) = delete;
    bool Begin(const char* path, Limits limits = {}, size_t chunk = 16384,
               Data::ReadSource source = Data::ReadSource::Settings) noexcept {
        if (state_ == LoadState::Reading || state_ == LoadState::Parsing || !reader_.Reset()) return false;
        limits_ = limits; error_ = {}; transferred_ = 0;
        if (!reader_.Begin(path, limits.input_bytes, chunk, source)) { state_ = LoadState::Failed; return false; }
        state_ = LoadState::Reading; return true;
    }
    LoadState Step() noexcept {
        if (state_ == LoadState::Reading) {
            const auto result = reader_.Step(); transferred_ = reader_.Transferred();
            if (result == Data::TransferState::Complete) state_ = LoadState::Parsing;
            else if (result == Data::TransferState::Failed) state_ = LoadState::Failed;
        } else if (state_ == LoadState::Parsing) {
            Document candidate;
            const bool parsed = candidate.Parse(reader_.Text(), size_t(reader_.Size()), limits_);
            error_ = candidate.LastError();
            if (!reader_.Reset()) { state_ = LoadState::Failed; return state_; }
            if (parsed) { current_ = std::move(candidate); state_ = LoadState::Complete; }
            else state_ = LoadState::Failed;
        }
        return state_;
    }
    bool Cancel() noexcept {
        if (!reader_.Cancel()) return false;
        state_ = LoadState::Cancelled; return true;
    }
    bool Reset() noexcept {
        if (!reader_.Reset()) return false;
        current_.Reset(); error_ = {}; state_ = LoadState::Idle; transferred_ = 0; return true;
    }
    const Document& Current() const noexcept { return current_; }
    LoadState State() const noexcept { return state_; }
    Error LastError() const noexcept { return error_; }
    Data::TransferError TransferError() const noexcept { return reader_.Error(); }
    ShvNxFileStatus FileStatus() const noexcept { return reader_.FileStatus(); }
    uint64_t Transferred() const noexcept { return transferred_; }
};
}
