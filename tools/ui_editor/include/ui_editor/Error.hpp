#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstdint>
#include <string>
#include <string_view>

// The UI editor's Runtime Error. Codes exist only for distinctions a caller branches on or a test asserts; the cause
// from an engine module is kept in the detail (Base::CauseDetail).
namespace ui_editor {

enum class ErrorCode : std::uint8_t {
    ReadFailed = 1,   // a file could not be read
    WriteFailed,      // a file could not be written or replaced
    InvalidDocument,  // text that is neither a gyo.ui_source this editor reads nor a gyo.ui, or a document the codec refuses
    InvalidReference, // a path the document cannot hold (not relative to the document, another drive)
    ChangedOnDisk,    // the document's file is no longer what was opened or last saved
    UnknownElement,   // no canvas, or no element in it, of that id
    InvalidValue,     // a value an edit does not take (an element kind, an id already used, JSON that is no object)
};

[[nodiscard]] constexpr const char* ToString(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::ReadFailed: return "ReadFailed";
    case ErrorCode::WriteFailed: return "WriteFailed";
    case ErrorCode::InvalidDocument: return "InvalidDocument";
    case ErrorCode::InvalidReference: return "InvalidReference";
    case ErrorCode::ChangedOnDisk: return "ChangedOnDisk";
    case ErrorCode::UnknownElement: return "UnknownElement";
    case ErrorCode::InvalidValue: return "InvalidValue";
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

} // namespace ui_editor
