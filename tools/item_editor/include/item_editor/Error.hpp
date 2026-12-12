#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstdint>

// The item editor's Runtime Error. Codes exist only for distinctions a caller branches on or a test asserts; the cause
// from an engine module is kept in the detail (Base::CauseDetail).
namespace item_editor {

enum class ErrorCode : std::uint8_t {
    ReadFailed = 1, // a file could not be read
    WriteFailed,    // a file could not be written or replaced
    InvalidTable,   // items/items.json, weapons/weapons.json or the character's file is not what the game reads
    InvalidItem,    // an item file is not an item.json of version 4
    UnknownItem,    // no item of that id
    UnknownField,   // no field of that name, or one that cannot be changed
    InvalidValue,   // a value the field does not take
    InvalidContent, // saving refused: the items break a rule the game checks (the detail lists them)
};

[[nodiscard]] constexpr const char* ToString(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::ReadFailed: return "ReadFailed";
    case ErrorCode::WriteFailed: return "WriteFailed";
    case ErrorCode::InvalidTable: return "InvalidTable";
    case ErrorCode::InvalidItem: return "InvalidItem";
    case ErrorCode::UnknownItem: return "UnknownItem";
    case ErrorCode::UnknownField: return "UnknownField";
    case ErrorCode::InvalidValue: return "InvalidValue";
    case ErrorCode::InvalidContent: return "InvalidContent";
    }
    return "Unknown";
}

using Error = GYO::Engine::Base::Error<ErrorCode>;
static_assert(GYO::Engine::Base::CodedError<Error>);

template <class T>
using Result = GYO::Engine::Base::Result<T, Error>;

} // namespace item_editor
