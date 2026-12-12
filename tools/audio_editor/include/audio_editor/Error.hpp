#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstdint>

// The audio editor's Runtime Error. Codes exist only for distinctions a caller branches on or a test asserts; the
// cause from an engine module is kept in the detail (Base::CauseDetail).
namespace audio_editor {

enum class ErrorCode : std::uint8_t {
    ReadFailed = 1,      // a file could not be read
    WriteFailed,         // a file could not be written or replaced
    InvalidWav,          // the source is not a RIFF/WAVE file the editor can decode
    UnsupportedFormat,   // a WAV, but a sample format or channel count the editor does not convert
    InvalidCatalog,      // the content root's content.json or a catalog breaks the catalog's rules
    InvalidRegistration, // the id, path or catalog cannot be registered in that content
    InvalidSettings,     // a trim or gain the editor does not apply
    InvalidProject,      // a project file this editor does not read, or a place it may not be saved
    UnknownFileKind,     // a path that is neither a project nor a source WAV by its extension
};

[[nodiscard]] constexpr const char* ToString(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::ReadFailed: return "ReadFailed";
    case ErrorCode::WriteFailed: return "WriteFailed";
    case ErrorCode::InvalidWav: return "InvalidWav";
    case ErrorCode::UnsupportedFormat: return "UnsupportedFormat";
    case ErrorCode::InvalidCatalog: return "InvalidCatalog";
    case ErrorCode::InvalidRegistration: return "InvalidRegistration";
    case ErrorCode::InvalidSettings: return "InvalidSettings";
    case ErrorCode::InvalidProject: return "InvalidProject";
    case ErrorCode::UnknownFileKind: return "UnknownFileKind";
    }
    return "Unknown";
}

using Error = GYO::Engine::Base::Error<ErrorCode>;
static_assert(GYO::Engine::Base::CodedError<Error>);

template <class T>
using Result = GYO::Engine::Base::Result<T, Error>;

} // namespace audio_editor
