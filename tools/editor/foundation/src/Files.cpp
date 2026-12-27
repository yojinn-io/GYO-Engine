#include "editor/foundation/Files.hpp"

#include "engine/asset/ReadWholeFile.hpp"
#include "engine/base/Fnv1a.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"
#include "engine/os/Files.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <utility>

namespace editor {
namespace {

namespace Asset = GYO::Engine::Asset;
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

std::string UniqueName() {
    static std::atomic<std::uint64_t> next{0};
    const auto time = std::chrono::system_clock::now().time_since_epoch().count();
    return std::to_string(time) + "-" + std::to_string(next++);
}

Result<std::string> ReadText(const std::string& path) {
    const auto bytes = Asset::ReadWholeFile(path, kMaxReadBytes);
    if (!bytes) return Fail(ErrorCode::ReadFailed, "cannot read", bytes.error(), path);
    return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

Result<std::optional<std::string>> ReadTextIfPresent(const std::string& path) {
    const auto bytes = Asset::ReadWholeFile(path, kMaxReadBytes);
    if (!bytes && bytes.error().code == Asset::FileReadFailureCode::NotFound) return std::optional<std::string>{};
    if (!bytes) return Fail(ErrorCode::ReadFailed, "cannot read", bytes.error(), path);
    return std::optional(std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size()));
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
