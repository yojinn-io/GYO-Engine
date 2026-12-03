#include "../common/FileWatchQueue.hpp"
#include "../common/Paths.hpp"

// FileWatch on a platform with no native backend here (neither Linux, Apple nor
// Windows): native is Unsupported, so Auto polls (Design Invariant 10).

namespace GYO::Engine::OS::Detail {

Base::Result<std::unique_ptr<FileWatchRunner>, OSError> OpenNativeWatch(const std::string& root, std::shared_ptr<FileWatchQueue>) {
    return Base::Err(RefusedArgument(OSErrorCode::Unsupported, "this platform has no native file watch", root.size()));
}

bool RootNeedsPolling(const std::string&) noexcept {
    return false;
}

} // namespace GYO::Engine::OS::Detail
