// The macOS steps of engine/os's shared implementation (sys/Platform.hpp).
#include "../Platform.hpp"
#include "../../common/Paths.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <sys/attr.h>
#include <sys/syslimits.h>
#include <fcntl.h>
#include <unistd.h>

namespace GYO::Engine::OS::Detail {
namespace {

// $HOME when it is an absolute path, else null.
const char* Home() noexcept {
    const char* home = std::getenv("HOME");
    return home != nullptr && home[0] == '/' ? home : nullptr;
}

class MacOSPlatform final : public Platform {
public:
    const timespec& ModifiedTimespec(const struct stat& status) const noexcept override { return status.st_mtimespec; }

    std::vector<std::string> FontDirectoryCandidates() const override {
        std::vector<std::string> candidates;
        candidates = {"/System/Library/Fonts", "/Library/Fonts"};
        if (const char* home = Home()) candidates.push_back(std::string(home) + "/Library/Fonts");
        return candidates;
    }

    bool CaseSensitivePaths() const noexcept override { return false; }

    // getattrlist's ATTR_CMN_NAME without following a link: the name as the
    // directory stores it (case and Unicode normalization as created).
    int StoredName(const std::string& path, std::string_view, std::string& stored) const override {
        // A name is at most NAME_MAX UTF-16 units on HFS+, each up to 3 bytes of UTF-8, and its NUL.
        constexpr std::size_t kMaxNameBytes = (NAME_MAX * 3) + 1;
        struct NameAttributes {
            std::uint32_t length;
            attrreference_t name;
            char bytes[kMaxNameBytes];
        } __attribute__((aligned(4), packed));
        attrlist request{};
        request.bitmapcount = ATTR_BIT_MAP_COUNT;
        request.commonattr = ATTR_CMN_NAME;
        NameAttributes answer{};
        if (::getattrlist(path.c_str(), &request, &answer, sizeof(answer), FSOPT_NOFOLLOW) != 0) return errno;
        // The name's bytes start attr_dataoffset bytes after the reference itself and must lie in the answer.
        const std::size_t room = sizeof(answer) - offsetof(NameAttributes, name);
        if (answer.name.attr_dataoffset < 0 || static_cast<std::size_t>(answer.name.attr_dataoffset) > room ||
            answer.name.attr_length > room - static_cast<std::size_t>(answer.name.attr_dataoffset)) {
            return EOVERFLOW;
        }
        const char* name = reinterpret_cast<const char*>(&answer.name) + answer.name.attr_dataoffset;
        // attr_length counts the terminating NUL.
        stored.assign(name, answer.name.attr_length > 0 ? answer.name.attr_length - 1 : 0);
        return 0;
    }

    // No pipe2 on macOS: FD_CLOEXEC is set right after. Process::Run holds its
    // start lock across this and the spawn; a child something else starts in
    // between still inherits the ends.
    int OpenPipe(int (&ends)[2]) const override {
        if (::pipe(ends) != 0) return errno;
        for (const int end : ends) {
            if (::fcntl(end, F_SETFD, FD_CLOEXEC) != 0) {
                const int error = errno;
                ::close(ends[0]);
                ::close(ends[1]);
                return error;
            }
        }
        return 0;
    }

    Base::Result<std::string, OSError> NativeExecutablePath() const override {
        std::vector<char> buffer(1024);
        auto size = static_cast<std::uint32_t>(buffer.size());
        if (::_NSGetExecutablePath(buffer.data(), &size) != 0) {
            // size now holds the length needed.
            buffer.resize(size);
            if (::_NSGetExecutablePath(buffer.data(), &size) != 0) {
                return Base::Err(OSError::Make(OSErrorCode::IOFailed, "cannot locate the executable"));
            }
        }
        const std::unique_ptr<char, decltype(&std::free)> resolved(::realpath(buffer.data(), nullptr), &std::free);
        if (!resolved) {
            const int error = errno;
            return Base::Err(MakeOSError(OSErrorCode::IOFailed, "cannot resolve the executable path",
                {NativeErrorDomain::Errno, error}));
        }
        return std::string(resolved.get());
    }

    Base::Result<std::uint64_t, OSError> ResidentMemoryBytes() const override {
        mach_task_basic_info_data_t info{};
        mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
        const kern_return_t result =
            ::task_info(::mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count);
        if (result != KERN_SUCCESS) {
            return Base::Err(OSError::Make(OSErrorCode::IOFailed,
                "cannot read the resident memory (task_info " + std::to_string(result) + ")"));
        }
        return static_cast<std::uint64_t>(info.resident_size);
    }

    Base::Result<std::string, OSError> UserDataBase() const override {
        const char* home = Home();
        if (home == nullptr) {
            return Base::Err(OSError::Make(OSErrorCode::IOFailed,
                "cannot name the user data directory: HOME is not an absolute path"));
        }
        return std::string(WithoutTrailingSlashes(home)) + "/Library/Application Support";
    }
};

} // namespace

const Platform& CurrentPlatform() noexcept {
    static const MacOSPlatform platform;
    return platform;
}

} // namespace GYO::Engine::OS::Detail
