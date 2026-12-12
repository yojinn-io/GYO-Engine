#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstdint>

// The item editor's Runtime Error. Codes exist only for distinctions a caller branches on or a test asserts; the cause
// from an engine module is kept in the detail (Base::CauseDetail).
namespace item_editor {

enum class ErrorCode : std::uint8_t {
    ReadFailed = 1,   // a file could not be read
    WriteFailed,      // a file could not be written or replaced
    InvalidDocument,  // text that is not a gyo.item_db document this editor reads, or records it does not save
    InvalidReference, // a path the document cannot hold (not relative to the document, another drive)
    ChangedOnDisk,    // the document's file is no longer what was opened or last saved
    UnknownItem,      // no record of that id
    UnknownField,     // no field of that name, or one that is not a list where a list is needed
    InvalidValue,     // a value the field, or the database, does not take
};

[[nodiscard]] constexpr const char* ToString(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::ReadFailed: return "ReadFailed";
    case ErrorCode::WriteFailed: return "WriteFailed";
    case ErrorCode::InvalidDocument: return "InvalidDocument";
    case ErrorCode::InvalidReference: return "InvalidReference";
    case ErrorCode::ChangedOnDisk: return "ChangedOnDisk";
    case ErrorCode::UnknownItem: return "UnknownItem";
    case ErrorCode::UnknownField: return "UnknownField";
    case ErrorCode::InvalidValue: return "InvalidValue";
    }
    return "Unknown";
}

using Error = GYO::Engine::Base::Error<ErrorCode>;
static_assert(GYO::Engine::Base::CodedError<Error>);

template <class T>
using Result = GYO::Engine::Base::Result<T, Error>;

} // namespace item_editor
