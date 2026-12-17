#pragma once

#include "engine/base/Result.hpp"
#include "engine/os/OSError.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The native file primitives of the OS layer (docs/architecture/os.md). Paths
// are UTF-8: on Windows they become UTF-16 for the wide APIs, never the ANSI
// code page. An argument the layer refuses itself (empty, a NUL, invalid
// UTF-8, a value out of range) fails before any OS call. engine/io's native
// file system is built on them.

namespace GYO::Engine::OS::Files {

enum class FileKind : std::uint8_t { None = 0, Regular, Directory, Other };

struct FileStatus final {
    FileKind kind = FileKind::None;
    // Meaningful for regular files; 0 otherwise.
    std::uint64_t sizeBytes = 0;
    // Saturates outside the range std::chrono::nanoseconds can hold; 0 when
    // the file system keeps no write time.
    std::chrono::nanoseconds modifiedSinceUnixEpoch{};
};

// A native file open for reading. Move-only; the file is closed when the
// object is destroyed. Only regular files open: a directory, a FIFO or a
// device is InvalidPath. A moved-from FileReader may only be destroyed or
// assigned to; calling anything else on it is a Programmer Error.
class FileReader final {
public:
    [[nodiscard]] static Base::Result<FileReader, OSError> Open(std::string_view utf8Path);

    FileReader(FileReader&& other) noexcept;
    FileReader& operator=(FileReader&& other) noexcept;
    FileReader(const FileReader&) = delete;
    FileReader& operator=(const FileReader&) = delete;
    ~FileReader();

    // Reads up to into.size() bytes at the current position. A read may
    // return fewer bytes than asked; 0 for a non-empty span is the end of the
    // file. An empty span returns 0 without calling the OS.
    [[nodiscard]] Base::Result<std::size_t, OSError> Read(std::span<std::byte> into);
    [[nodiscard]] Base::Result<std::uint64_t, OSError> Size() const;
    // Moves the position to offset bytes from the start; past the end is
    // allowed (a later read returns 0).
    [[nodiscard]] Base::Result<void, OSError> Seek(std::uint64_t offset);
    [[nodiscard]] Base::Result<std::uint64_t, OSError> Tell() const;

private:
    struct Impl;
    explicit FileReader(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// How a FileWriter opens its file; both create a missing file.
enum class WriteMode : std::uint8_t {
    Truncate = 1, // an existing file starts empty
    Append,       // every write goes to the end of the file
};

// What a FileWriter does with '\n'.
enum class LineEndings : std::uint8_t {
    AsWritten = 1, // the bytes as given, on every platform
    Native,        // each '\n' becomes the platform's line ending ("\r\n" on
                   // Windows, '\n' elsewhere), as a C++ text-mode stream writes it
};

// A native file open for writing. Move-only; the file is closed when the
// object is destroyed (Close reports a failure the destructor cannot). Other
// processes may read and write the file while it is open. Nothing is
// buffered: each Write hands its bytes to the OS (not to the disk). A
// moved-from or closed FileWriter may only be destroyed or assigned to;
// calling anything else on it is a Programmer Error.
class FileWriter final {
public:
    [[nodiscard]] static Base::Result<FileWriter, OSError> Open(std::string_view utf8Path, WriteMode mode,
                                                                LineEndings endings);

    FileWriter(FileWriter&& other) noexcept;
    FileWriter& operator=(FileWriter&& other) noexcept;
    FileWriter(const FileWriter&) = delete;
    FileWriter& operator=(const FileWriter&) = delete;
    ~FileWriter();

    // Writes all the bytes, or fails. An empty span calls no OS.
    [[nodiscard]] Base::Result<void, OSError> Write(std::span<const std::byte> bytes);
    // Closes the file; the writer is closed afterwards even when it fails.
    [[nodiscard]] Base::Result<void, OSError> Close();

private:
    struct Impl;
    explicit FileWriter(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// Creates the directory and its missing parents, as
// std::filesystem::create_directories does; an existing directory is fine. A
// path (or a parent) that exists as anything else is InvalidPath.
[[nodiscard]] Base::Result<void, OSError> CreateDirectories(std::string_view utf8Path);

// Renames utf8From to utf8To in one step, replacing a file already at utf8To:
// a reader of utf8To sees the old file or the new one, never a part of either.
// Both must be on one volume. POSIX: rename. Windows: MoveFileExW with
// MOVEFILE_REPLACE_EXISTING and MOVEFILE_WRITE_THROUGH, so it returns once the
// rename is on the disk. A missing utf8From is NotFound. A directory at utf8To
// is an error; on any failure the file at utf8To, if any, is unchanged. An
// error's path_bytes is utf8To's.
[[nodiscard]] Base::Result<void, OSError> RenameReplacing(std::string_view utf8From, std::string_view utf8To);

// The names in a folder, one level, sorted by their UTF-8 bytes; not "." or "..". A name is the entry's own
// (a link is listed, not followed). NotFound when the folder is not there; a path that is not a folder, or a folder
// that cannot be read, is the native error's code; a name with no UTF-8 form is InvalidEncoding (POSIX names are bytes).
// Windows refuses the wildcard characters * ? < > " in the path (InvalidPath), which its search would take as a
// pattern. As Godot's DirAccess and Bevy's AssetReader::read_directory; not recursive.
[[nodiscard]] Base::Result<std::vector<std::string>, OSError> ListDirectory(std::string_view utf8Path);

// Removes a file. A directory is not removed: InvalidPath on every platform. A
// missing file is NotFound.
[[nodiscard]] Base::Result<void, OSError> RemoveFile(std::string_view utf8Path);

// Both follow symbolic links, so they describe the file a FileReader opens.
// A missing path is NotFound.
[[nodiscard]] Base::Result<FileStatus, OSError> Stat(std::string_view utf8Path);
// A missing path (or a missing parent directory, or a dangling link) is false.
[[nodiscard]] Base::Result<bool, OSError> Exists(std::string_view utf8Path);

// The path resolved against the current directory the platform's own way, in
// '/' form. On Windows GetFullPathNameW also removes dot segments and trailing
// dots and spaces; on POSIX the current directory is joined as it is and an
// absolute path comes back unchanged. A relative path under a current directory
// with no UTF-8 form (bytes that are not UTF-8 on POSIX) is InvalidEncoding.
[[nodiscard]] Base::Result<std::string, OSError> MakeAbsolute(std::string_view utf8Path);

// MakeAbsolute's path with symbolic links resolved in its longest prefix that
// exists, followed by the rest as written; then '.' and '..' are removed
// lexically, as std::filesystem::weakly_canonical does. '/' form. A root with
// nothing existing after it stays as written. POSIX: the longest prefix stat
// finds, resolved by realpath. Windows: GetFinalPathNameByHandleW on the
// longest prefix that opens, which also gives it the case it has on disk; the
// \\?\ and \\?\UNC\ forms it returns are removed (Design Invariant 5). A failure
// other than a missing component (no permission, a volume with no drive
// letter) is an error.
[[nodiscard]] Base::Result<std::string, OSError> ResolvedPath(std::string_view utf8Path);

// The path with each name that exists spelled as its directory stores it: what
// a lookup that ignores case found, in the case (and on macOS the Unicode
// normalization) it was created with, so a caller can tell a name that only
// works where lookups ignore case. '/' form, with the components, the
// separators and their count as written: the root, empty components, '.' and
// '..' are kept, and from the first name that does not exist on, the rest is
// kept. Each name is looked up under the path written before it, which the OS
// resolves as usual; the name itself is not followed when it is a link.
// Windows: FindFirstFileExW per name (an 8.3 short name answers the long one;
// a name with a wildcard, * ? < > ", is InvalidPath; a \\?\ or \\.\ path is
// InvalidPath). macOS: getattrlist's ATTR_CMN_NAME per name. Elsewhere: the
// path as written, without asking the OS, since names compare byte for byte
// (DefaultCaseSensitivePaths; a volume may differ). A failure other than a
// missing name (no permission) is an error.
[[nodiscard]] Base::Result<std::string, OSError> PathAsStored(std::string_view utf8Path);

// Whether two path components (names, no separator) name the same entry under
// this layer's comparison. Windows: as NTFS compares names, ignoring case by
// the OS's uppercase table (CompareStringOrdinal). Elsewhere: byte for byte,
// on macOS as well although its default volumes ignore case (os-subsystem
// D56). Invalid UTF-8 is InvalidEncoding.
[[nodiscard]] Base::Result<bool, OSError> SamePathComponent(std::string_view utf8Left, std::string_view utf8Right);

// Whether the path is absolute on this platform: "/x" on POSIX; "C:/x",
// "C:\x" or a "\\" or "//" prefix on Windows. Pure string rules, no OS call.
[[nodiscard]] bool IsAbsolutePath(std::string_view utf8Path) noexcept;

// A std::filesystem::path as UTF-8 in '/' form, and back, without the ANSI
// code page. A path that has no UTF-8 form (an unpaired surrogate on Windows,
// bytes that are not UTF-8 on POSIX) and text that is not UTF-8 are
// InvalidEncoding.
[[nodiscard]] Base::Result<std::string, OSError> PathToUtf8(const std::filesystem::path& path);
[[nodiscard]] Base::Result<std::filesystem::path, OSError> PathFromUtf8(std::string_view utf8);

// A path as UTF-8 text for messages and logs, in the platform's own form: the
// separators stay as the path holds them ('\' on Windows when it has them).
// Never fails and never uses the ANSI code page: what has no UTF-8 form (an
// unpaired surrogate on Windows, a byte that is not UTF-8 on POSIX) becomes
// U+FFFD. Not for naming a file again: use PathToUtf8.
[[nodiscard]] std::string PathForMessage(const std::filesystem::path& path);

// The directories where this platform keeps installed fonts, the system's
// first, then the user's; only those that exist as directories. Windows: Fonts
// in the system Windows directory, then %LOCALAPPDATA%\Microsoft\Windows\Fonts.
// macOS: /System/Library/Fonts, /Library/Fonts, ~/Library/Fonts. Other POSIX:
// /usr/share/fonts, /usr/local/share/fonts, then fonts in $XDG_DATA_HOME
// (~/.local/share when it is unset). A user directory whose path has no UTF-8
// form is left out. Which font to use is the caller's choice.
[[nodiscard]] Base::Result<std::vector<std::string>, OSError> FontDirectories();

// This user's data directory for one application, created when missing:
// <base>/<organization>/<application>, or <base>/<application> when
// organization is empty. base is $HOME/Library/Application Support on macOS,
// the Roaming AppData known folder (%APPDATA%) on Windows, and $XDG_DATA_HOME
// (ignored unless absolute) or $HOME/.local/share elsewhere. Directories it
// makes are 0700 on POSIX. Answers an absolute UTF-8 path in '/' form without a
// trailing separator, read from the OS on every call. Each name is one path
// component: an empty application, ".", ".." or a name with '/' or '\' is
// InvalidPath; IOFailed when the platform names no base (POSIX: no absolute
// HOME). What goes in the directory is the caller's.
[[nodiscard]] Base::Result<std::string, OSError> UserDataDirectory(std::string_view organization,
                                                                   std::string_view application);

// The platform default (false on Windows and macOS, true elsewhere); a volume
// may differ.
[[nodiscard]] bool DefaultCaseSensitivePaths() noexcept;

} // namespace GYO::Engine::OS::Files
