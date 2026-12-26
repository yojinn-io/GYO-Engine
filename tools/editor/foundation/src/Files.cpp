#include "editor/foundation/Files.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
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

} // namespace editor
