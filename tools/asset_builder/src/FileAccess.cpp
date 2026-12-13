#include "FileAccess.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"
#include "engine/os/Files.hpp"

#include <string_view>
#include <utility>

namespace asset_builder::detail {
namespace {

namespace Io = GYO::Engine::IO;
namespace Base = GYO::Engine::Base;

template <class E>
Error FileError(const ErrorCode code, std::string message, const E& cause, const std::string_view path) {
    return Error::Make(code, std::move(message), Base::CauseDetail(cause, path));
}

} // namespace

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

Result<std::string> Absolute(const std::string& path) {
    auto absolute = GYO::Engine::OS::Files::MakeAbsolute(path);
    if (!absolute) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot make absolute", absolute.error(), path));
    return std::move(*absolute);
}

Result<std::string> Resolved(const std::string& path) {
    auto resolved = GYO::Engine::OS::Files::ResolvedPath(path);
    if (!resolved) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot resolve", resolved.error(), path));
    return std::move(*resolved);
}

Result<std::string> PathAsStored(const std::string& path) {
    auto stored = GYO::Engine::OS::Files::PathAsStored(path);
    if (!stored) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot read the stored spelling", stored.error(), path));
    return std::move(*stored);
}

Result<std::vector<std::string>> ListDirectory(const std::string& path) {
    auto names = GYO::Engine::OS::Files::ListDirectory(path);
    if (!names) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot list", names.error(), path));
    return std::move(*names);
}

Result<void> RemoveIfPresent(const std::string& path) {
    auto removed = GYO::Engine::OS::Files::RemoveFile(path);
    if (!removed && removed.error().code != GYO::Engine::OS::OSErrorCode::NotFound) {
        return Base::Err(FileError(ErrorCode::WriteFailed, "cannot remove", removed.error(), path));
    }
    return {};
}

Result<bool> Exists(const std::string& path) {
    auto exists = GYO::Engine::OS::Files::Exists(path);
    if (!exists) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot tell whether it exists", exists.error(), path));
    return *exists;
}

} // namespace asset_builder::detail
