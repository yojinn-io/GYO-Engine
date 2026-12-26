#include "editor/foundation/Files.hpp"

#include "engine/asset/ReadWholeFile.hpp"

#include <cstddef>

namespace editor {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

// Every file the editor reads is a JSON text people keep in a repository; a larger one is not.
constexpr std::size_t kMaxReadBytes = std::size_t{64} * 1024U * 1024U;

auto CannotRead(const Asset::FileReadFailure& failure, const std::string& path) {
    return Base::Err(Error::Make(ErrorCode::ReadFailed, "cannot read", Base::CauseDetail(failure, path)));
}

} // namespace

Result<std::string> ReadText(const std::string& path) {
    const auto bytes = Asset::ReadWholeFile(path, kMaxReadBytes);
    if (!bytes) return CannotRead(bytes.error(), path);
    return std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

Result<std::optional<std::string>> ReadTextIfPresent(const std::string& path) {
    const auto bytes = Asset::ReadWholeFile(path, kMaxReadBytes);
    if (!bytes && bytes.error().code == Asset::FileReadFailureCode::NotFound) return std::optional<std::string>{};
    if (!bytes) return CannotRead(bytes.error(), path);
    return std::optional(std::string(reinterpret_cast<const char*>(bytes->data()), bytes->size()));
}

} // namespace editor
