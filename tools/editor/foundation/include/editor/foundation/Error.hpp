#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstdint>

// The editor's Runtime Error. Codes exist only for distinctions a caller branches on or a test asserts; the cause from
// an engine module is kept in the detail (Base::CauseDetail).
namespace editor {

enum class ErrorCode : std::uint8_t {
    ReadFailed = 1, // a file could not be read
    WriteFailed,    // a file could not be written or replaced
    InvalidFormat,  // text that is not the format it should be, or not a version this editor reads
    NotAProject,    // a folder without a description of its game
    NotBuilt,       // no build of the game has the program asked for
    ProgramFailed,  // the game's program did not start, or ended without its answer
    TimedOut,       // the game's program did not answer in time
    Unknown,        // no such map, object, kind or field
    Busy,           // the same is being done already
    CannotPlace,    // no place, no id or no first value for a thing
    CannotConnect,  // two things that cannot be connected, or not in this way
    ChangedOutside, // someone else's version is where one's own would go
};

[[nodiscard]] constexpr const char* ToString(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::ReadFailed: return "ReadFailed";
    case ErrorCode::WriteFailed: return "WriteFailed";
    case ErrorCode::InvalidFormat: return "InvalidFormat";
    case ErrorCode::NotAProject: return "NotAProject";
    case ErrorCode::NotBuilt: return "NotBuilt";
    case ErrorCode::ProgramFailed: return "ProgramFailed";
    case ErrorCode::TimedOut: return "TimedOut";
    case ErrorCode::Unknown: return "Unknown";
    case ErrorCode::Busy: return "Busy";
    case ErrorCode::CannotPlace: return "CannotPlace";
    case ErrorCode::CannotConnect: return "CannotConnect";
    case ErrorCode::ChangedOutside: return "ChangedOutside";
    }
    return "Unknown";
}

using Error = GYO::Engine::Base::Error<ErrorCode>;
static_assert(GYO::Engine::Base::CodedError<Error>);

template <class T>
using Result = GYO::Engine::Base::Result<T, Error>;

} // namespace editor
