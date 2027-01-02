#include "editor/foundation/Files.hpp"

#include "engine/asset/ReadWholeFile.hpp"
#include "engine/base/Fnv1a.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"
#include "engine/os/Files.hpp"

#include <algorithm>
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

template <class E>
auto Fail(const ErrorCode code, std::string message, const E& cause, const std::string& path) {
    return Base::Err(Error::Make(code, std::move(message), Base::CauseDetail(cause, path)));
}

void AddFilesUnder(const std::string& folder, const std::string& from, std::vector<std::string>& files) {
    const auto names = Os::Files::ListDirectory(from.empty() ? folder : folder + "/" + from);
    if (!names) return;
    for (const std::string& name : *names) {
        const std::string path = from.empty() ? name : from + "/" + name;
        const auto status = Os::Files::Stat(folder + "/" + path);
        if (status && status->kind == Os::Files::FileKind::Directory) AddFilesUnder(folder, path, files);
        if (status && status->kind == Os::Files::FileKind::Regular) files.push_back(path);
    }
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

Result<std::string> ReadText(const std::string& path, const std::size_t maxBytes) {
    const auto bytes = Asset::ReadWholeFile(path, maxBytes);
    if (!bytes) return Fail(ErrorCode::ReadFailed, "cannot read", bytes.error(), path);
    return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

Result<std::optional<std::string>> ReadTextIfPresent(const std::string& path, const std::size_t maxBytes) {
    const auto bytes = Asset::ReadWholeFile(path, maxBytes);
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

Result<void> MoveReplacing(const std::string& from, const std::string& to) {
    if (auto made = Os::Files::CreateDirectories(to.substr(0, to.rfind('/'))); !made) return Fail(ErrorCode::WriteFailed, "cannot move", made.error(), to);
    if (Os::Files::RenameReplacing(from, to)) return {};
    // Perhaps another volume.
    const auto text = ReadText(from);
    if (!text) return Base::Err(text.error());
    if (auto written = WriteTextReplacing(to, *text); !written) return written;
    return RemoveIfPresent(from);
}

Result<void> RemoveIfPresent(const std::string& path) {
    auto removed = Os::Files::RemoveFile(path);
    if (removed || removed.error().code == Os::OSErrorCode::NotFound) return {};
    return Fail(ErrorCode::WriteFailed, "cannot remove", removed.error(), path);
}

std::vector<std::string> FilesUnder(const std::string& folder) {
    std::vector<std::string> files;
    AddFilesUnder(folder, {}, files);
    std::ranges::sort(files);
    return files;
}

} // namespace editor
