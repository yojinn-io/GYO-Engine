#include "FileAccess.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"

#include <cstddef>
#include <utility>

namespace item_editor::detail {
namespace {

namespace Io = GYO::Engine::IO;
namespace Base = GYO::Engine::Base;

// A document is a JSON text of records; a larger file is not one.
constexpr std::size_t kMaxReadBytes = std::size_t{16} * 1024U * 1024U;

template <class E>
Error FileError(const ErrorCode code, std::string message, const E& cause, const std::string_view path) {
    return Error::Make(code, std::move(message), Base::CauseDetail(cause, path));
}

Io::Helpers::ReadAllOptions ReadLimit() {
    Io::Helpers::ReadAllOptions read;
    read.maxBytes = kMaxReadBytes;
    return read;
}

} // namespace

Result<std::string> ReadText(const std::string& path) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot open", uri.error(), path));
    auto bytes = Io::Helpers::ReadAllBytes(files, uri.value(), ReadLimit());
    if (!bytes) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot read", bytes.error(), path));
    return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

Result<void> WriteTextReplacing(const std::string& path, const std::string_view text) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Base::Err(FileError(ErrorCode::WriteFailed, "cannot write", uri.error(), path));
    const auto* bytes = reinterpret_cast<const std::byte*>(text.data());
    auto written = Io::Helpers::WriteFileAtomically(files, uri.value(), Base::ConstSpan<std::byte>(bytes, text.size()),
                                                    {.createParentDirectories = true});
    if (!written) return Base::Err(FileError(ErrorCode::WriteFailed, "cannot write", written.error(), path));
    return {};
}

Result<FileStamp> StampOf(const std::string& path) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot open", uri.error(), path));
    auto stamp = Io::Helpers::ProbeFileStamp(files, uri.value(), ReadLimit());
    if (!stamp) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot read", stamp.error(), path));
    return *stamp;
}

Result<bool> Exists(const std::string& path) {
    Io::FS::NativeFileSystem files;
    auto uri = Io::FS::NativeFileUri(path);
    if (!uri) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot look at", uri.error(), path));
    auto exists = files.Exists(uri.value());
    if (!exists) return Base::Err(FileError(ErrorCode::ReadFailed, "cannot look at", exists.error(), path));
    return exists.value();
}

} // namespace item_editor::detail
