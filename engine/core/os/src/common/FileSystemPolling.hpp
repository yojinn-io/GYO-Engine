#pragma once

#include <cstdint>
#include <string_view>

// Internal to engine/os: which file systems FileWatch's Auto polls on, as pure
// functions of what each platform reports, so tests check the table on any OS.
// A network share, 9P (WSL's Windows drives, some container mounts), FUSE and
// virtiofs deliver no native notifications for changes made elsewhere.

namespace GYO::Engine::OS::Detail {

// Linux: statfs's f_type (linux/magic.h values).
[[nodiscard]] bool LinuxFileSystemNeedsPolling(std::int64_t fileSystemType) noexcept;
// macOS: statfs's MNT_LOCAL flag and f_fstypename.
[[nodiscard]] bool MacFileSystemNeedsPolling(bool local, std::string_view typeName) noexcept;
// Windows: GetDriveTypeW's result.
[[nodiscard]] bool WindowsDriveNeedsPolling(std::uint32_t driveType) noexcept;

} // namespace GYO::Engine::OS::Detail
