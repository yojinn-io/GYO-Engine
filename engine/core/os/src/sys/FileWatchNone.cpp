#include "../common/FileWatchQueue.hpp"

// FileWatch on a platform with no native backend here (neither Linux, Apple nor
// Windows): native is Unsupported, so Auto polls (Design Invariant 10).

namespace GYO::Engine::OS::Detail {

Base::Result<std::unique_ptr<FileWatchRunner>, OSError> OpenNativeWatch(const std::string&, std::shared_ptr<FileWatchQueue>) {
    return Base::Err(MakeOSError(OSErrorCode::Unsupported, "this platform has no native file watch",
                                 {NativeErrorDomain::Errno, 0}));
}

bool RootNeedsPolling(const std::string&) noexcept {
    return false;
}

} // namespace GYO::Engine::OS::Detail
