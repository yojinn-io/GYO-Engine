#pragma once

#include <memory>
#include <string>

#include "engine/io/fs/IFileSystem.hpp"

namespace GYO::Engine::IO::FS {

    /// The file:// backend of IFileSystem (docs/architecture/io.md).
    /// - Every OS call goes to engine/os; this class has no OS code.
    /// - A URI names a native path through the file:// mapping (Path::NativePathFromFileUri).
    /// - Open reads, or writes a file it creates when missing (Write | CreateIfMissing with Truncate or
    ///   Append; Text for the platform's line endings). Exists, Stat, CreateDirectories, Move (one rename on
    ///   one volume that replaces a file already at the target, OS::Files::RenameReplacing), Remove (a file;
    ///   a directory is InvalidPath) and ToNativePathString work.
    /// - It keeps no state, so any number of threads may call it at once (Design Invariant 6).
    /// - An engine/os failure keeps its code name and native detail (Base::CauseDetail).
    class NativeFileSystem final : public IFileSystem {
    public:
        NativeFileSystem() = default;

        const char* Name() const noexcept override { return "NativeFS"; }

        IOResult<std::unique_ptr<Stream::IStream>>
        Open(const Path::Uri& uri, Stream::FileOpenMode mode) override;
        IOResult<bool> Exists(const Path::Uri& uri) override;
        IOResult<FileInfo> Stat(const Path::Uri& uri) override;
        IOResult<std::string> ToNativePathString(const Path::Uri& uri) override;

        IOResult<void> CreateDirectories(const Path::Uri& uri) override;
        IOResult<void> Remove(const Path::Uri& uri) override;
        IOResult<void> Move(const Path::Uri& from, const Path::Uri& to) override;
    };

    /// The file URI of a native path in UTF-8, for this backend. A relative path is made absolute against the
    /// current directory first (OS::Files::MakeAbsolute), as the OS would resolve it.
    IOResult<Path::Uri> NativeFileUri(std::string_view utf8Path);

    /// Whether a file written at the native path a person named lands in root, or is root (docs/architecture/
    /// io.md, "User files"). The candidate's parent is resolved by the OS (OS::Files::MakeAbsolute, then
    /// OS::Files::ResolvedPath: links before '..') and its last name kept as written, since an atomic save
    /// renames over that name, a link or not; root is resolved whole. A trailing separator names the directory
    /// before it. Names are compared with OS::Files::SamePathComponent. A path the OS cannot resolve (no
    /// permission) is compared with '.' and '..' removed as written. It decides containment only and changes no
    /// path; it is not a sandbox: a link named inside root counts as inside, wherever it leads. An empty path is
    /// false; a path that is not UTF-8, or that has a Win32 namespace prefix ("//?/", "//./"), is InvalidPath.
    IOResult<bool> IsNativePathWithin(std::string_view utf8Candidate, std::string_view utf8Root);

    /// The path from baseDirectory to target, '/' separated: "../" for each name of baseDirectory that target does
    /// not share, then target's other names as written ("." when target is baseDirectory). Both are made absolute
    /// (OS::Files::MakeAbsolute) and their '.' and '..' removed as written (Path::RemoveDotSegments; '..' at a root
    /// stays there); links are not resolved, so that Path::RemoveDotSegments(baseDirectory + "/" + result) names
    /// target again. Names are compared with OS::Files::SamePathComponent; a Windows share ("//server/share") is part
    /// of the root. Neither needs to exist. InvalidPath when there is no such path (different drives or shares), for
    /// an empty path, a Win32 namespace prefix ("//?/", "//./"), or a path or name with no UTF-8 form.
    IOResult<std::string> RelativeNativePath(std::string_view utf8Target, std::string_view utf8BaseDirectory);

    /// The native path made absolute (OS::Files::MakeAbsolute) with its '.' and '..' removed as written
    /// (Path::RemoveDotSegments; '..' at a root stays there), '/' separated. Links are not resolved and it need not
    /// exist. InvalidPath for an empty path, a Win32 namespace prefix ("//?/", "//./"), or one the OS cannot make
    /// absolute.
    IOResult<std::string> AbsoluteNativePath(std::string_view utf8Path);

    /// A document's references name files relative to its folder, '/' separated (glTF's URIs). The reference a
    /// document at utf8Document writes for the file at utf8Target: the path from the document's folder
    /// (RelativeNativePath), so that ResolveNativeReference(utf8Document, result) names AbsoluteNativePath(utf8Target)
    /// again. InvalidPath as RelativeNativePath (different drives or shares), for an empty document, and when the
    /// result would not read back as a reference on every platform (on POSIX: a folder named "C:", a name with '\').
    IOResult<std::string> NativeReferenceTo(std::string_view utf8Target, std::string_view utf8Document);

    /// The native path a reference in the document at utf8Document names: the document's folder joined with
    /// reference, '.' and '..' removed as written (as AbsoluteNativePath). A reference names the same path on every
    /// platform: empty, starting with '/' or a drive ("C:", "c:x"), or with a '\' anywhere (a separator on Windows, a
    /// name's character elsewhere), it is InvalidPath on every platform; PathEscapesRoot when its '..' go
    /// above the file system's root (a drive, a share, "/"). Whether it names a file, or content, is not judged.
    IOResult<std::string> ResolveNativeReference(std::string_view utf8Document, std::string_view reference);

} // namespace GYO::Engine::IO::FS
