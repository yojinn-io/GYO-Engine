#include "engine/os/FileWatch.hpp"

#include "Paths.hpp"

// FileWatch in a build with GYO_FILE_WATCH off: no backend is compiled, Open
// says so (Design Invariant 10) and the caller carries on without watching.

namespace GYO::Engine::OS {

struct FileWatch::Impl {};

Base::Result<FileWatch, OSError> FileWatch::Open(const std::string_view utf8Root, const FileWatchOptions) {
    return Base::Err(Detail::RefusedArgument(OSErrorCode::Unsupported,
                                             "file watching is not built in (GYO_FILE_WATCH is off)", utf8Root.size()));
}

FileWatch::FileWatch(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
FileWatch::FileWatch(FileWatch&& other) noexcept = default;
FileWatch& FileWatch::operator=(FileWatch&& other) noexcept = default;
FileWatch::~FileWatch() = default;

FileWatchDrain FileWatch::Drain() {
    return {};
}

FileWatchBackend FileWatch::Backend() const noexcept {
    return FileWatchBackend::Native;
}

} // namespace GYO::Engine::OS
