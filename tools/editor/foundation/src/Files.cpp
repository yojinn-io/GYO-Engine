#include "editor/foundation/Files.hpp"

#include "engine/base/Fnv1a.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"
#include "engine/os/Files.hpp"

#include <cstddef>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Io = GYO::Engine::IO;
namespace Os = GYO::Engine::OS;

// Every file the editor reads is a JSON text people keep in a repository; a larger one is not.
constexpr std::size_t kMaxReadBytes = std::size_t{64} * 1024U * 1024U;

template <class E>
auto Fail(const ErrorCode code, std::string message, const E& cause, const std::string& path) {
    return Base::Err(Error::Make(code, std::move(message), Base::CauseDetail(cause, path)));
}

} // namespace

FileVersion VersionOf(const std::string_view text) {
    return Base::Fnv1a64(text);
}

Result<FileVersion> VersionOfFile(const std::string& path) {
    auto text = ReadTextIfPresent(path);
    if (!text) return Base::Err(std::move(text).error());
    return *text ? VersionOf(**text) : FileVersion{};
}

Result<std::string> ReadText(const std::string& path) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Fail(ErrorCode::ReadFailed, "cannot open", uri.error(), path);
    Io::Helpers::ReadAllOptions read;
    read.maxBytes = kMaxReadBytes;
    auto bytes = Io::Helpers::ReadAllBytes(files, uri.value(), read);
    if (!bytes) return Fail(ErrorCode::ReadFailed, "cannot read", bytes.error(), path);
    return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

Result<std::optional<std::string>> ReadTextIfPresent(const std::string& path) {
    auto present = Os::Files::Exists(path);
    if (!present) return Fail(ErrorCode::ReadFailed, "cannot look at", present.error(), path);
    if (!present.value()) return std::optional<std::string>{};
    auto text = ReadText(path);
    if (!text) return Base::Err(std::move(text).error());
    return std::optional<std::string>(std::move(*text));
}

Result<void> WriteTextReplacing(const std::string& path, const std::string_view text) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Fail(ErrorCode::WriteFailed, "cannot write", uri.error(), path);
    const auto* bytes = reinterpret_cast<const std::byte*>(text.data());
    auto written = Io::Helpers::WriteFileAtomically(files, uri.value(), Base::ConstSpan<std::byte>(bytes, text.size()),
                                                    {.createParentDirectories = true});
    if (!written) return Fail(ErrorCode::WriteFailed, "cannot write", written.error(), path);
    return {};
}

Result<void> RemoveIfPresent(const std::string& path) {
    auto removed = Os::Files::RemoveFile(path);
    if (removed || removed.error().code == Os::OSErrorCode::NotFound) return {};
    return Fail(ErrorCode::WriteFailed, "cannot remove", removed.error(), path);
}

} // namespace editor
