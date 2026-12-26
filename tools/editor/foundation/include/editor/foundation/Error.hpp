#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstdint>

// The editor's Runtime Error. Codes exist only for distinctions a caller branches on or a test asserts; the cause from
// an engine module is kept in the detail (Base::CauseDetail).
namespace editor {

enum class ErrorCode : std::uint8_t {
    ReadFailed = 1, // a file could not be read
    InvalidFormat,  // text that is not the format it should be, or not a version this editor reads
    NotAProject,    // a folder without a description of its game
    CannotPlace,    // a new one of the kind needs a value the editor cannot fill in
};

[[nodiscard]] constexpr const char* ToString(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::ReadFailed: return "ReadFailed";
    case ErrorCode::InvalidFormat: return "InvalidFormat";
    case ErrorCode::NotAProject: return "NotAProject";
    case ErrorCode::CannotPlace: return "CannotPlace";
    }
    return "Unknown";
}

using Error = GYO::Engine::Base::Error<ErrorCode>;
static_assert(GYO::Engine::Base::CodedError<Error>);

template <class T>
using Result = GYO::Engine::Base::Result<T, Error>;

} // namespace editor
