// The file primitives on macOS and Linux; the steps that differ between them
// are the platform's (Platform.hpp).
#include "engine/os/Files.hpp"

#include "Platform.hpp"
#include "../common/PathAsStored.hpp"
#include "../common/Paths.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace GYO::Engine::OS::Files {

namespace {

// One read asks for at most this much: macOS refuses reads above INT_MAX bytes.
constexpr std::size_t kMaximumRead = std::size_t{1} << 30;
// The whole seconds std::chrono::nanoseconds (64-bit) can hold with room for the fraction.
constexpr std::int64_t kMaximumSeconds = (std::numeric_limits<std::int64_t>::max)() / 1'000'000'000 - 1;

OSErrorCode CodeFromErrno(const int error) noexcept {
    switch (error) {
    case ENOENT:
    case ENOTDIR:
        return OSErrorCode::NotFound;
    case EACCES:
    case EPERM:
        return OSErrorCode::AccessDenied;
    case EISDIR:
    case ENAMETOOLONG:
    case ELOOP:
    case EINVAL:
        return OSErrorCode::InvalidPath;
    case EFBIG:
    case EOVERFLOW:
        return OSErrorCode::TooLarge;
    default:
        return OSErrorCode::IOFailed;
    }
}

// The error is passed in, read from errno right after the failing call, before
// any string is built.
OSError FromErrno(const int error, std::string message, const std::string_view path) {
    return MakeOSError(CodeFromErrno(error), std::move(message), {NativeErrorDomain::Errno, error}, path.size());
}

std::chrono::nanoseconds ModifiedTime(const struct stat& status) noexcept {
    const timespec& time = Detail::CurrentPlatform().ModifiedTimespec(status);
    const auto seconds = static_cast<std::int64_t>(time.tv_sec);
    if (seconds > kMaximumSeconds) return (std::chrono::nanoseconds::max)();
    if (seconds < -kMaximumSeconds) return (std::chrono::nanoseconds::min)();
    return std::chrono::seconds(seconds) + std::chrono::nanoseconds(time.tv_nsec);
}

FileKind KindOf(const mode_t mode) noexcept {
    if (S_ISREG(mode)) return FileKind::Regular;
    if (S_ISDIR(mode)) return FileKind::Directory;
    return FileKind::Other;
}

} // namespace

struct FileReader::Impl {
    int descriptor = -1;
    std::string path;

    Impl(const int fd, std::string utf8Path) : descriptor(fd), path(std::move(utf8Path)) {}
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    ~Impl() {
        if (descriptor >= 0) ::close(descriptor);
    }
};

FileReader::FileReader(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
FileReader::FileReader(FileReader&& other) noexcept = default;
FileReader& FileReader::operator=(FileReader&& other) noexcept = default;
FileReader::~FileReader() = default;

Base::Result<FileReader, OSError> FileReader::Open(const std::string_view utf8Path) {
    if (auto checked = Detail::CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    std::string path(utf8Path);
    int fd = -1;
    // O_NONBLOCK so that opening a FIFO does not wait for a writer; it does not change reads of regular files.
    do {
        fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot open file", utf8Path));
    }
    auto impl = std::make_unique<Impl>(fd, std::move(path));
    struct stat status {};
    if (::fstat(fd, &status) != 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot read file status", utf8Path));
    }
    // A directory, FIFO or device opens on POSIX; only regular files are files here, as on Windows.
    if (!S_ISREG(status.st_mode)) {
        return Base::Err(Detail::RefusedArgument(OSErrorCode::InvalidPath, "not a regular file", utf8Path.size()));
    }
    return FileReader(std::move(impl));
}

Base::Result<std::size_t, OSError> FileReader::Read(const std::span<std::byte> into) {
    GYO_ASSERT(impl_ != nullptr);
    if (into.empty()) return std::size_t{0};
    const std::size_t asked = std::min(into.size(), kMaximumRead);
    ssize_t got = -1;
    do {
        got = ::read(impl_->descriptor, into.data(), asked);
    } while (got < 0 && errno == EINTR);
    if (got < 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot read file", impl_->path));
    }
    return static_cast<std::size_t>(got);
}

Base::Result<std::uint64_t, OSError> FileReader::Size() const {
    GYO_ASSERT(impl_ != nullptr);
    struct stat status {};
    if (::fstat(impl_->descriptor, &status) != 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot read file status", impl_->path));
    }
    return static_cast<std::uint64_t>(status.st_size);
}

Base::Result<void, OSError> FileReader::Seek(const std::uint64_t offset) {
    GYO_ASSERT(impl_ != nullptr);
    if (offset > static_cast<std::uint64_t>((std::numeric_limits<off_t>::max)())) {
        return Base::Err(Detail::RefusedArgument(OSErrorCode::TooLarge, "seek offset is too large", impl_->path.size()));
    }
    if (::lseek(impl_->descriptor, static_cast<off_t>(offset), SEEK_SET) < 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot seek in file", impl_->path));
    }
    return {};
}

Base::Result<std::uint64_t, OSError> FileReader::Tell() const {
    GYO_ASSERT(impl_ != nullptr);
    const off_t position = ::lseek(impl_->descriptor, 0, SEEK_CUR);
    if (position < 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot read file position", impl_->path));
    }
    return static_cast<std::uint64_t>(position);
}

struct FileWriter::Impl {
    int descriptor = -1;
    std::string path;

    Impl(const int fd, std::string utf8Path) : descriptor(fd), path(std::move(utf8Path)) {}
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    ~Impl() {
        if (descriptor >= 0) ::close(descriptor);
    }
};

FileWriter::FileWriter(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
FileWriter::FileWriter(FileWriter&& other) noexcept = default;
FileWriter& FileWriter::operator=(FileWriter&& other) noexcept = default;
FileWriter::~FileWriter() = default;

// '\n' is the line ending here, so Native writes the bytes as given.
Base::Result<FileWriter, OSError> FileWriter::Open(const std::string_view utf8Path, const WriteMode mode,
                                                   LineEndings /*endings*/) {
    if (auto checked = Detail::CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    std::string path(utf8Path);
    // As a C++ file stream opens it (fopen "w" or "a"): created with 0666 less the umask.
    const int flags = O_WRONLY | O_CREAT | O_CLOEXEC | (mode == WriteMode::Append ? O_APPEND : O_TRUNC);
    int fd = -1;
    do {
        fd = ::open(path.c_str(), flags, 0666);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot open file for writing", utf8Path));
    }
    return FileWriter(std::make_unique<Impl>(fd, std::move(path)));
}

Base::Result<void, OSError> FileWriter::Write(const std::span<const std::byte> bytes) {
    GYO_ASSERT(impl_ != nullptr);
    std::size_t done = 0;
    while (done < bytes.size()) {
        const std::size_t chunk = (std::min)(bytes.size() - done, kMaximumRead);
        const ssize_t wrote = ::write(impl_->descriptor, bytes.data() + done, chunk);
        if (wrote < 0) {
            const int error = errno;
            if (error == EINTR) continue;
            return Base::Err(FromErrno(error, "cannot write file", impl_->path));
        }
        done += static_cast<std::size_t>(wrote);
    }
    return {};
}

Base::Result<void, OSError> FileWriter::Close() {
    GYO_ASSERT(impl_ != nullptr);
    const int fd = std::exchange(impl_->descriptor, -1);
    const std::string path = std::move(impl_->path);
    impl_.reset();
    // EINTR still closed the descriptor (Linux, macOS); retrying could close another one.
    if (::close(fd) != 0 && errno != EINTR) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot close file", path));
    }
    return {};
}

Base::Result<void, OSError> CreateDirectories(const std::string_view utf8Path) {
    return Detail::CreateDirectories(utf8Path, Detail::NewDirectoryAccess::Default);
}


Base::Result<void, OSError> RenameReplacing(const std::string_view utf8From, const std::string_view utf8To) {
    if (auto checked = Detail::CheckPath(utf8From); !checked) return Base::Err(std::move(checked.error()));
    if (auto checked = Detail::CheckPath(utf8To); !checked) return Base::Err(std::move(checked.error()));
    const std::string from(utf8From);
    const std::string to(utf8To);
    if (std::rename(from.c_str(), to.c_str()) != 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot rename the file over its target", utf8To));
    }
    return {};
}

Base::Result<std::vector<std::string>, OSError> ListDirectory(const std::string_view utf8Path) {
    if (auto checked = Detail::CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    const std::string path(utf8Path);
    const std::unique_ptr<DIR, int (*)(DIR*)> folder(::opendir(path.c_str()), &::closedir);
    if (!folder) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot open the folder", utf8Path));
    }
    std::vector<std::string> names;
    for (;;) {
        errno = 0;
        const dirent* entry = ::readdir(folder.get());
        if (entry == nullptr) {
            if (const int error = errno; error != 0) return Base::Err(FromErrno(error, "cannot read the folder", utf8Path));
            break;
        }
        const std::string_view name(entry->d_name);
        if (name == "." || name == "..") continue;
        if (!Detail::IsValidUtf8(name)) {
            return Base::Err(Detail::RefusedArgument(OSErrorCode::InvalidEncoding, "a name in the folder is not valid UTF-8",
                                                     utf8Path.size()));
        }
        names.emplace_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

Base::Result<void, OSError> RemoveFile(const std::string_view utf8Path) {
    if (auto checked = Detail::CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    const std::string path(utf8Path);
    if (::unlink(path.c_str()) != 0) {
        const int error = errno;
        // unlink refuses a directory with EPERM (macOS) or EISDIR (Linux): one code for both.
        struct stat status {};
        if (::lstat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode)) {
            return Base::Err(MakeOSError(OSErrorCode::InvalidPath, "is a directory, not a file",
                                         {NativeErrorDomain::Errno, error}, utf8Path.size()));
        }
        return Base::Err(FromErrno(error, "cannot remove file", utf8Path));
    }
    return {};
}

Base::Result<FileStatus, OSError> Stat(const std::string_view utf8Path) {
    if (auto checked = Detail::CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    const std::string path(utf8Path);
    struct stat status {};
    if (::stat(path.c_str(), &status) != 0) {
        const int error = errno;
        return Base::Err(FromErrno(error, "cannot read file status", utf8Path));
    }
    FileStatus out;
    out.kind = KindOf(status.st_mode);
    out.sizeBytes = out.kind == FileKind::Regular ? static_cast<std::uint64_t>(status.st_size) : 0;
    out.modifiedSinceUnixEpoch = ModifiedTime(status);
    return out;
}

Base::Result<bool, OSError> Exists(const std::string_view utf8Path) {
    if (auto checked = Detail::CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    const std::string path(utf8Path);
    struct stat status {};
    if (::stat(path.c_str(), &status) == 0) return true;
    const int error = errno;
    if (error == ENOENT || error == ENOTDIR) return false;
    return Base::Err(FromErrno(error, "cannot read file status", utf8Path));
}

Base::Result<std::string, OSError> MakeAbsolute(const std::string_view utf8Path) {
    if (auto checked = Detail::CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    if (utf8Path.front() == '/') return std::string(utf8Path);
    std::vector<char> buffer(256);
    while (::getcwd(buffer.data(), buffer.size()) == nullptr) {
        const int error = errno;
        if (error != ERANGE) return Base::Err(FromErrno(error, "cannot read the current directory", utf8Path));
        buffer.resize(buffer.size() * 2);
    }
    std::string out(buffer.data());
    // The current directory is bytes; a result that is not UTF-8 would not be a UTF-8 path (D43).
    if (!Detail::IsValidUtf8(out)) {
        return Base::Err(Detail::RefusedArgument(OSErrorCode::InvalidEncoding,
                                                 "the current directory is not valid UTF-8", utf8Path.size()));
    }
    if (out.empty() || out.back() != '/') out.push_back('/');
    out.append(utf8Path);
    return out;
}

Base::Result<std::string, OSError> ResolvedPath(const std::string_view utf8Path) {
    auto absolute = MakeAbsolute(utf8Path);
    if (!absolute) return absolute;
    const std::string& path = absolute.value();
    // The longest prefix that exists (stat, as the standard library's existence
    // check reads it), dropping one component at a time from the end: only a
    // missing component (or a file used as a directory) shortens it. That
    // prefix is then resolved by realpath; "/" always exists.
    std::size_t end = path.size();
    while (true) {
        const std::string prefix = path.substr(0, end);
        struct stat status {};
        if (::stat(prefix.c_str(), &status) == 0) {
            char* resolved = ::realpath(prefix.c_str(), nullptr);
            if (resolved == nullptr) {
                const int error = errno;
                return Base::Err(FromErrno(error, "cannot resolve the path", utf8Path));
            }
            std::string out(resolved);
            std::free(resolved);
            if (!Detail::IsValidUtf8(out)) {
                return Base::Err(Detail::RefusedArgument(OSErrorCode::InvalidEncoding,
                                                         "the resolved path is not valid UTF-8", utf8Path.size()));
            }
            out.append(path, end, std::string::npos);
            return std::filesystem::path(out).lexically_normal().generic_string();
        }
        const int error = errno;
        if ((error != ENOENT && error != ENOTDIR) || end <= 1) {
            return Base::Err(FromErrno(error, "cannot resolve the path", utf8Path));
        }
        const std::size_t slash = path.rfind('/', end - 1);
        end = slash == 0 || slash == std::string::npos ? 1 : slash;
    }
}

Base::Result<std::string, OSError> PathAsStored(const std::string_view utf8Path) {
    if (auto checked = Detail::CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    return Detail::WalkPathAsStored(
        utf8Path, utf8Path.front() == '/' ? 1 : 0,
        [&](const std::string& entry, const std::string_view written)
            -> Base::Result<std::optional<std::string>, OSError> {
            std::string stored;
            const int error = Detail::CurrentPlatform().StoredName(entry, written, stored);
            if (error == ENOENT || error == ENOTDIR) return std::optional<std::string>{};
            if (error != 0) return Base::Err(FromErrno(error, "cannot read the name stored on disk", utf8Path));
            if (!Detail::IsValidUtf8(stored)) {
                return Base::Err(Detail::RefusedArgument(OSErrorCode::InvalidEncoding,
                                                         "the name stored on disk is not valid UTF-8", utf8Path.size()));
            }
            return std::optional<std::string>(std::move(stored));
        });
}

Base::Result<bool, OSError> SamePathComponent(const std::string_view utf8Left, const std::string_view utf8Right) {
    for (const std::string_view text : {utf8Left, utf8Right}) {
        if (!Detail::IsValidUtf8(text)) {
            return Base::Err(
                Detail::RefusedArgument(OSErrorCode::InvalidEncoding, "path component is not valid UTF-8", text.size()));
        }
    }
    return utf8Left == utf8Right;
}

bool IsAbsolutePath(const std::string_view utf8Path) noexcept {
    return !utf8Path.empty() && utf8Path.front() == '/';
}

Base::Result<std::string, OSError> PathToUtf8(const std::filesystem::path& path) {
    // POSIX paths are bytes; they are UTF-8 only if the bytes are.
    const std::u8string text = path.generic_u8string();
    std::string out(text.begin(), text.end());
    if (!Detail::IsValidUtf8(out)) {
        return Base::Err(Detail::RefusedArgument(OSErrorCode::InvalidEncoding, "path is not valid UTF-8", out.size()));
    }
    return out;
}

std::string PathForMessage(const std::filesystem::path& path) {
    // Each well-formed sequence is copied; each byte that starts none becomes U+FFFD.
    const std::string& bytes = path.native();
    std::string out;
    out.reserve(bytes.size());
    std::size_t i = 0;
    while (i < bytes.size()) {
        const auto lead = static_cast<unsigned char>(bytes[i]);
        const std::size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        if (i + length <= bytes.size() && Detail::IsValidUtf8(std::string_view(bytes).substr(i, length))) {
            out.append(bytes, i, length);
            i += length;
        } else {
            out += "\xEF\xBF\xBD";
            ++i;
        }
    }
    return out;
}

Base::Result<std::vector<std::string>, OSError> FontDirectories() {
    std::vector<std::string> candidates = Detail::CurrentPlatform().FontDirectoryCandidates();
    std::vector<std::string> out;
    for (auto& candidate : candidates) {
        if (!Detail::IsValidUtf8(candidate)) continue;
        struct stat status {};
        if (::stat(candidate.c_str(), &status) == 0 && S_ISDIR(status.st_mode)) out.push_back(std::move(candidate));
    }
    return out;
}

bool DefaultCaseSensitivePaths() noexcept { return Detail::CurrentPlatform().CaseSensitivePaths(); }

} // namespace GYO::Engine::OS::Files

namespace GYO::Engine::OS::Detail {

Base::Result<void, OSError> CreateDirectories(const std::string_view utf8Path, const NewDirectoryAccess access) {
    if (auto checked = CheckPath(utf8Path); !checked) return Base::Err(std::move(checked.error()));
    const mode_t mode = access == NewDirectoryAccess::OwnerOnly ? 0700 : 0777;
    const std::string path(utf8Path);
    // Every prefix that ends at a '/' or at the end, from the outermost: each
    // either is a directory already or is made one.
    for (std::size_t end = 1; end <= path.size(); ++end) {
        if (end != path.size() && path[end] != '/') continue;
        const std::string prefix = path.substr(0, end);
        if (prefix.back() == '/') continue;
        if (::mkdir(prefix.c_str(), mode) == 0) continue;
        const int error = errno;
        if (error == EEXIST) {
            struct stat status {};
            if (::stat(prefix.c_str(), &status) == 0 && S_ISDIR(status.st_mode)) continue;
            return Base::Err(MakeOSError(OSErrorCode::InvalidPath, "exists and is not a directory",
                                         {NativeErrorDomain::Errno, error}, utf8Path.size()));
        }
        return Base::Err(Files::FromErrno(error, "cannot create directory", utf8Path));
    }
    return {};
}

} // namespace GYO::Engine::OS::Detail
