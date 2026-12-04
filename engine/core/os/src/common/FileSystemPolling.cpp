#include "FileSystemPolling.hpp"

#include <array>

namespace GYO::Engine::OS::Detail {

namespace {

// linux/magic.h and the file systems' own sources (the values are the ABI).
constexpr std::array<std::int64_t, 10> kPolledLinuxTypes{
    0x6969,     // NFS_SUPER_MAGIC
    0x517B,     // SMB_SUPER_MAGIC
    0xFF534D42, // CIFS_SUPER_MAGIC
    0xFE534D42, // SMB2_SUPER_MAGIC
    0x01021997, // V9FS_MAGIC: 9P (WSL's Windows drives, container mounts)
    0x65735546, // FUSE_SUPER_MAGIC: FUSE and virtiofs
    0x5346414F, // AFS_FS_MAGIC
    0x00C36400, // CEPH_SUPER_MAGIC
    0x73757245, // CODA_SUPER_MAGIC
    0x564C,     // NCP_SUPER_MAGIC
};

constexpr std::array<std::string_view, 4> kPolledMacTypePrefixes{"macfuse", "osxfuse", "fuse", "webdav"};

// GetDriveTypeW's DRIVE_REMOTE (winbase.h).
constexpr std::uint32_t kDriveRemote = 4;

} // namespace

bool LinuxFileSystemNeedsPolling(const std::int64_t fileSystemType) noexcept {
    // f_type is a signed word on some ABIs: compare the low 32 bits.
    const std::int64_t type = fileSystemType & 0xFFFFFFFF;
    for (const std::int64_t polled : kPolledLinuxTypes) {
        if (type == polled) return true;
    }
    return false;
}

bool MacFileSystemNeedsPolling(const bool local, const std::string_view typeName) noexcept {
    if (!local) return true;
    for (const std::string_view prefix : kPolledMacTypePrefixes) {
        if (typeName.substr(0, prefix.size()) == prefix) return true;
    }
    return false;
}

bool WindowsDriveNeedsPolling(const std::uint32_t driveType) noexcept {
    return driveType == kDriveRemote;
}

} // namespace GYO::Engine::OS::Detail
