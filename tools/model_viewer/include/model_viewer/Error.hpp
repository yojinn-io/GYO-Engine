#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstdint>

// The model viewer's Runtime Error. Codes exist only for distinctions a caller branches on or a test asserts; the
// cause from an engine module is kept in the detail (Base::CauseDetail).
namespace model_viewer {

enum class ErrorCode : std::uint8_t {
    ReadFailed = 1,   // a file could not be read
    WriteFailed,      // a file could not be written or replaced
    InvalidDocument,  // text that is not a gyo.model_events document this viewer reads, or events it does not save
    InvalidModel,     // a model file the FBX loader refuses
    InvalidSound,     // a sound file the WAV loader refuses
    InvalidReference, // a path the document cannot hold (not relative to the document, another drive)
    ChangedOnDisk,    // the document's file is no longer what was opened or last saved
    UnknownFileKind,  // a path that is neither a document nor a model by its extension
};

[[nodiscard]] constexpr const char* ToString(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::ReadFailed: return "ReadFailed";
    case ErrorCode::WriteFailed: return "WriteFailed";
    case ErrorCode::InvalidDocument: return "InvalidDocument";
    case ErrorCode::InvalidModel: return "InvalidModel";
    case ErrorCode::InvalidSound: return "InvalidSound";
    case ErrorCode::InvalidReference: return "InvalidReference";
    case ErrorCode::ChangedOnDisk: return "ChangedOnDisk";
    case ErrorCode::UnknownFileKind: return "UnknownFileKind";
    }
    return "Unknown";
}

using Error = GYO::Engine::Base::Error<ErrorCode>;

// The error with where it happened (a file, a member) put before its detail.
[[nodiscard]] inline Error At(std::string_view where, Error error) {
    error.detail = std::string(where) + ": " + error.detail;
    return error;
}
static_assert(GYO::Engine::Base::CodedError<Error>);

template <class T>
using Result = GYO::Engine::Base::Result<T, Error>;

} // namespace model_viewer
