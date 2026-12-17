#include "FileAccess.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"
#include "engine/os/Files.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <utility>

namespace ui_editor::detail {
namespace {

namespace Io = GYO::Engine::IO;
namespace Base = GYO::Engine::Base;

template <class E>
Error FileError(const ErrorCode code, std::string message, const E& cause, const std::string_view path) {
    return Error::Make(code, std::move(message), Base::CauseDetail(cause, path));
}

} // namespace

bool EndsWith(const std::string_view path, const std::string_view suffix) noexcept {
    if (path.size() < suffix.size()) return false;
    return std::equal(suffix.begin(), suffix.end(), path.end() - static_cast<std::ptrdiff_t>(suffix.size()),
                      [](const char a, const char b) {
                          return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
                      });
}

bool FileExists(const std::string& path) {
    const auto exists = GYO::Engine::OS::Files::Exists(path);
    return exists && *exists;
}

Result<std::vector<std::byte>> ReadFile(const std::string& path) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot open", uri.error(), path));
    Io::Helpers::ReadAllOptions read;
    read.maxBytes = kMaxReadBytes;
    auto bytes = Io::Helpers::ReadAllBytes(files, uri.value(), read);
    if (!bytes) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot read", bytes.error(), path));
    return std::move(bytes).value();
}

Result<void> WriteFileReplacing(const std::string& path, const std::span<const std::byte> bytes) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Base::Err(FileError(ErrorCode::WriteFailed, "cannot write", uri.error(), path));
    auto written = Io::Helpers::WriteFileAtomically(files, uri.value(), Base::ConstSpan<std::byte>(bytes.data(), bytes.size()),
                                                    {.createParentDirectories = true});
    if (!written) return Base::Err(FileError(ErrorCode::WriteFailed, "cannot write", written.error(), path));
    return {};
}

Result<Io::Helpers::FileStamp> StampOf(const std::string& path) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot open", uri.error(), path));
    Io::Helpers::ReadAllOptions read;
    read.maxBytes = kMaxReadBytes;
    auto stamp = Io::Helpers::ProbeFileStamp(files, uri.value(), read);
    if (!stamp) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot read", stamp.error(), path));
    return *stamp;
}

} // namespace ui_editor::detail
