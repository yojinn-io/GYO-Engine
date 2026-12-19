#include "doctest/doctest.h"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/base/Fnv1a.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/io/helpers/UserFiles.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"
#include "engine/io/path/Uri.hpp"
#include "engine/os/Files.hpp"

using namespace GYO::Engine::IO;

// engine/io's helpers for files a person names (docs/architecture/io.md, "User files"). Files are set up with
// the standard library; the helpers are reached through file URIs and UTF-8 native paths.

namespace {

class UserTree final {
public:
    UserTree() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        root_ = std::filesystem::temp_directory_path() / ("gyo-user-files-" + std::to_string(stamp));
        std::filesystem::create_directories(root_);
    }
    UserTree(const UserTree&) = delete;
    UserTree& operator=(const UserTree&) = delete;
    ~UserTree() {
        std::error_code ignored;
        std::filesystem::remove_all(root_, ignored);
    }

    void Write(const std::string& relative, const std::string& bytes) const {
        const auto file = Path(relative);
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }
    std::filesystem::path Path(const std::string& relative = {}) const {
        return relative.empty() ? root_ : root_ / std::filesystem::path(std::u8string(relative.begin(), relative.end()));
    }
    std::string Native(const std::string& relative = {}) const {
        const std::u8string text = Path(relative).generic_u8string();
        return std::string(text.begin(), text.end());
    }
    Path::Uri Uri(const std::string& relative = {}) const {
        auto uri = FS::NativeFileUri(Native(relative));
        REQUIRE(uri);
        return uri.value();
    }

private:
    std::filesystem::path root_;
};

Helpers::ReadAllOptions AnySize() {
    Helpers::ReadAllOptions options;
    options.maxBytes = (std::numeric_limits<std::size_t>::max)();
    return options;
}

bool Within(const std::string& candidate, const std::string& root) {
    auto within = FS::IsNativePathWithin(candidate, root);
    REQUIRE(within);
    return within.value();
}

} // namespace

TEST_CASE("ProbeFileStamp reports a missing file, a file and what is not a file") {
    const UserTree tree;
    FS::NativeFileSystem files;
    auto missing = Helpers::ProbeFileStamp(files, tree.Uri("none.json"), AnySize());
    REQUIRE(missing);
    CHECK_FALSE(missing.value().exists);

    tree.Write("名前/doc.json", "{\"a\":1}");
    auto stamp = Helpers::ProbeFileStamp(files, tree.Uri("名前/doc.json"), AnySize());
    REQUIRE(stamp);
    CHECK(stamp.value().exists);
    CHECK(stamp.value().sizeBytes == 7);
    CHECK(stamp.value().contentHash == GYO::Engine::Base::Fnv1a64("{\"a\":1}"));
    CHECK(stamp.value().mtimeNs != 0);

    tree.Write("名前/doc.json", "{\"a\":2}");
    auto changed = Helpers::ProbeFileStamp(files, tree.Uri("名前/doc.json"), AnySize());
    REQUIRE(changed);
    CHECK(changed.value().contentHash != stamp.value().contentHash);

    auto directory = Helpers::ProbeFileStamp(files, tree.Uri("名前"), AnySize());
    REQUIRE_FALSE(directory);
    CHECK(directory.error().code == IOErrorCode::InvalidPath);
    // Refused from its status, before anything is opened.
    CHECK(std::string_view(directory.error().message).find("not a regular file") != std::string_view::npos);
}

TEST_CASE("ProbeFileStamp reads no more than the caller allows") {
    const UserTree tree;
    tree.Write("big.bin", std::string(64, 'x'));
    FS::NativeFileSystem files;
    Helpers::ReadAllOptions small;
    small.maxBytes = 16;
    const auto refused = Helpers::ProbeFileStamp(files, tree.Uri("big.bin"), small);
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == IOErrorCode::TooLarge);
    CHECK(Helpers::ProbeFileStamp(files, tree.Uri("big.bin"), AnySize()));
}

TEST_CASE("WriteFileAtomically creates missing parents only when asked") {
    const UserTree tree;
    FS::NativeFileSystem files;
    const std::string text = "saved";
    const GYO::Engine::Base::ConstSpan<std::byte> bytes(reinterpret_cast<const std::byte*>(text.data()), text.size());
    CHECK_FALSE(Helpers::WriteFileAtomically(files, tree.Uri("a/b/out.txt"), bytes));
    CHECK_FALSE(std::filesystem::exists(tree.Path("a")));

    Helpers::WriteAtomicallyOptions options;
    options.createParentDirectories = true;
    REQUIRE(Helpers::WriteFileAtomically(files, tree.Uri("a/b/out.txt"), bytes, options));
    auto read = Helpers::ReadAllBytes(files, tree.Uri("a/b/out.txt"));
    REQUIRE(read);
    CHECK(std::string(reinterpret_cast<const char*>(read.value().data()), read.value().size()) == "saved");
    // An existing parent is fine, as is writing over the file.
    REQUIRE(Helpers::WriteFileAtomically(files, tree.Uri("a/b/out.txt"), bytes, options));
}

TEST_CASE("WriteFileAtomically with createParentDirectories writes a file at a volume's root") {
    // A file right under "/" or "C:/" has a parent with no name; that root exists and is left alone. The write
    // may still be refused by the OS (no permission), but never as an invalid path.
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path file = std::filesystem::temp_directory_path().root_path() /
                                       ("gyo-io-root-" + std::to_string(stamp) + ".txt");
    const std::u8string text = file.generic_u8string();
    auto uri = FS::NativeFileUri(std::string(text.begin(), text.end()));
    REQUIRE(uri);
    FS::NativeFileSystem files;
    const std::string data = "root";
    Helpers::WriteAtomicallyOptions options;
    options.createParentDirectories = true;
    auto written = Helpers::WriteFileAtomically(
        files, uri.value(), GYO::Engine::Base::ConstSpan<std::byte>(reinterpret_cast<const std::byte*>(data.data()), data.size()),
        options);
    if (written) {
        std::error_code ignored;
        std::filesystem::remove(file, ignored);
    } else {
        CHECK(written.error().code != IOErrorCode::InvalidPath);
    }
}

TEST_CASE("IsNativePathWithin compares whole components of absolute paths") {
    const UserTree tree;
    tree.Write("root/inside/doc.json", "");
    tree.Write("rootx/doc.json", "");
    CHECK(Within(tree.Native("root"), tree.Native("root")));
    CHECK(Within(tree.Native("root/inside/doc.json"), tree.Native("root")));
    CHECK(Within(tree.Native("root/not-yet/new.json"), tree.Native("root")));
    CHECK_FALSE(Within(tree.Native("rootx/doc.json"), tree.Native("root")));
    CHECK_FALSE(Within(tree.Native("root/../rootx/doc.json"), tree.Native("root")));
    CHECK(Within(tree.Native("root/./inside/../inside/doc.json"), tree.Native("root")));
    CHECK_FALSE(Within(tree.Native("root"), tree.Native("root/inside")));
    CHECK_FALSE(Within("", tree.Native("root")));
    CHECK_FALSE(Within(tree.Native("root"), ""));
}

namespace {

// Where the OS puts a file written at path: its parent resolved by the OS (std::filesystem::weakly_canonical:
// the existing part through the OS, links before '..'), then the last name as written (an atomic save renames
// over that name, link or not). Independent of engine/io.
std::filesystem::path WhereItLands(const std::filesystem::path& path) {
    return std::filesystem::weakly_canonical(path.parent_path()) / path.filename();
}

bool Under(const std::filesystem::path& path, const std::filesystem::path& root) {
    auto part = path.begin();
    for (auto rootPart = root.begin(); rootPart != root.end(); ++rootPart, ++part) {
        if (part == path.end() || *part != *rootPart) return false;
    }
    return true;
}

} // namespace

TEST_CASE("IsNativePathWithin agrees with where the OS puts a file, through links") {
    const UserTree tree;
    tree.Write("real/root/doc.json", "");
    tree.Write("real/root/inside/doc.json", "");
    tree.Write("real/root/sub/keep.txt", "");
    tree.Write("elsewhere/target.json", "");
    tree.Write("outside/dir/keep.txt", "");
    std::error_code error;
    const auto link = [&](const std::string& target, const std::string& name, bool directory) {
        if (error) return;
        if (directory) std::filesystem::create_directory_symlink(tree.Path(target), tree.Path(name), error);
        else std::filesystem::create_symlink(tree.Path(target), tree.Path(name), error);
    };
    link("real", "alias", true);
    link("real/root", "rootlink", true);
    link("elsewhere/target.json", "real/root/link.json", false);
    link("elsewhere", "real/root/dirlink", true);
    link("real/root/sub", "outside/dir/up", true);
    link("outside", "real/root/esc", true);
    if (error) {
        // Windows needs Developer Mode or a privilege to create links (as in tests/common/os/FilesTests.cpp).
        MESSAGE("symbolic links unavailable here: " << error.message());
        return;
    }
    const std::pair<const char*, const char*> cases[] = {
        {"alias/root/doc.json", "real/root"},          // a link above the candidate
        {"real/root/doc.json", "alias/root"},          // a link above the root
        {"real/root/link.json", "real/root"},          // a link named inside the root
        {"rootlink/new.json", "rootlink"},             // the root is itself a link
        {"real/root/new.json", "rootlink"},
        {"rootlink/new.json", "real/root"},
        {"real/root/dirlink/../inside/doc.json", "real/root"},  // '..' after a link
        {"outside/dir/up/../x.json", "real/root"},
        {"real/root/esc/../secret.json", "real/root"},
    };
    for (const auto& [candidate, root] : cases) {
        const bool expected = Under(WhereItLands(tree.Path(candidate)), std::filesystem::canonical(tree.Path(root)));
        CHECK_MESSAGE(Within(tree.Native(candidate), tree.Native(root)) == expected,
                      std::string(candidate) << " within " << std::string(root) << ": the OS says " << expected);
    }
}

TEST_CASE("IsNativePathWithin follows the volume's own rule for names that differ in case") {
    // Where the volume ignores case, "root" is the directory "Root" and the file lands inside it; where it
    // does not, "root" is another, missing directory.
    const UserTree tree;
    tree.Write("Root/doc.json", "");
    const bool expected = Under(WhereItLands(tree.Path("Root/doc.json")), std::filesystem::weakly_canonical(tree.Path("root")));
    CHECK(Within(tree.Native("Root/doc.json"), tree.Native("root")) == expected);
}

TEST_CASE("IsNativePathWithin keeps a root written as the disk does not spell it") {
    // On a volume that ignores case the root resolves to the disk's spelling, and so do the candidate's parents.
    const UserTree tree;
    tree.Write("Assets/ui/doc.json", "");
    CHECK(Within(tree.Native("ASSETS/ui/new.json"), tree.Native("ASSETS")));
    CHECK(Within(tree.Native("ASSETS/new.json"), tree.Native("ASSETS")));
}

namespace {

std::string Relative(const std::string& target, const std::string& base) {
    auto relative = FS::RelativeNativePath(target, base);
    REQUIRE_MESSAGE(relative, target << " from " << base);
    return relative.value();
}

} // namespace

TEST_CASE("RelativeNativePath walks from a directory to a file by the names they do not share") {
    const UserTree tree;
    CHECK(Relative(tree.Native("doc/a.wav"), tree.Native("doc")) == "a.wav");
    CHECK(Relative(tree.Native("doc/audio/a.wav"), tree.Native("doc")) == "audio/a.wav");
    CHECK(Relative(tree.Native("audio/a.wav"), tree.Native("weapons/nailer/viewmodel")) == "../../../audio/a.wav");
    CHECK(Relative(tree.Native("weapons/x.fbx"), tree.Native("weapons/nailer")) == "../x.fbx");
    CHECK(Relative(tree.Native("doc"), tree.Native("doc")) == ".");
    CHECK(Relative(tree.Native("doc"), tree.Native("doc/sub")) == "..");
    // Whole names: "docs" is not inside "doc".
    CHECK(Relative(tree.Native("docs/a.wav"), tree.Native("doc")) == "../docs/a.wav");
    // A trailing separator names the directory before it; '.' and '..' go as written; nothing needs to exist.
    CHECK(Relative(tree.Native("doc/a.wav"), tree.Native("doc/")) == "a.wav");
    CHECK(Relative(tree.Native("doc/./x/../a.wav"), tree.Native("doc/sub/..")) == "a.wav");
}

TEST_CASE("RelativeNativePath gives a path that leads from the directory back to the file") {
    // Joined to the directory and normalized as written (std::filesystem, independent of engine/io), the path names
    // the file again.
    const UserTree tree;
    const std::pair<const char*, const char*> cases[] = {
        {"a.wav", "."},           {"x/y/z.wav", "x"},      {"x/y/z.wav", "x/y/z"},  {"a.wav", "p/q/r/s"},
        {"p/q/a.wav", "p/r/s"},   {"p/./q/../a.wav", "p"}, {"p", "p/q/r"},          {"same/dir", "same/dir"},
    };
    for (const auto& [target, base] : cases) {
        const std::filesystem::path relative(Relative(tree.Native(target), tree.Native(base)));
        // A name after both, so that "p/q/.." and "p" compare the same (lexically_normal keeps the separator).
        CHECK_MESSAGE((tree.Path(base) / relative / "f").lexically_normal() == (tree.Path(target) / "f").lexically_normal(),
                      target << " from " << base << ": " << relative.generic_string());
    }
}

TEST_CASE("RelativeNativePath does not follow links") {
    // The way back is taken as written; a link on the way is a name like any other.
    const UserTree tree;
    tree.Write("real/doc/keep.txt", "");
    std::error_code error;
    std::filesystem::create_directory_symlink(tree.Path("real/doc"), tree.Path("alias"), error);
    if (error) {
        MESSAGE("symbolic links unavailable here: " << error.message());
        return;
    }
    CHECK(Relative(tree.Native("real/doc/a.wav"), tree.Native("alias")) == "../real/doc/a.wav");
    CHECK(Relative(tree.Native("alias/a.wav"), tree.Native("alias")) == "a.wav");
}

TEST_CASE("RelativeNativePath resolves a relative path against the current directory") {
    CHECK(Relative("a/b.wav", ".") == "a/b.wav");
    CHECK(Relative("b.wav", "a") == "../b.wav");
    const std::u8string current = std::filesystem::current_path().generic_u8string();
    CHECK(Relative(std::string(current.begin(), current.end()) + "/a/b.wav", "a") == "b.wav");
}

namespace {

// Windows' paths: drives, shares, names compared as NTFS does (engine/os's rules, asked at run time).
bool WindowsPaths() { return GYO::Engine::OS::Files::IsAbsolutePath("C:/x"); }

} // namespace

TEST_CASE("RelativeNativePath compares names as the platform's paths do") {
    if (WindowsPaths()) {
        // NTFS names ignore case, so the folders are the same ones; the names come back as the file spells them.
        CHECK(Relative("C:/Assets/Audio/a.wav", "c:/assets/doc") == "../Audio/a.wav");
        CHECK(Relative("//server/share/a/x.wav", "//SERVER/Share/b") == "../a/x.wav");
    } else {
        CHECK(Relative("/Assets/a.wav", "/assets/doc") == "../../Assets/a.wav");
    }
}

TEST_CASE("RelativeNativePath refuses what has no path between them and what is not a path") {
    std::vector<std::pair<std::string, std::string>> refused = {
        {"", "/x"}, {"/x", ""}, {"//?/C:/x/a.wav", "C:/x"}, {"C:/x/a.wav", "//./C:/x"},
    };
    if (WindowsPaths()) {
        refused.push_back({"D:/x/a.wav", "C:/x"});                    // another drive
        refused.push_back({"//server/one/a.wav", "//server/two/doc"}); // another share
        refused.push_back({"//other/share/a.wav", "//server/share"});  // another server
    }
    for (const auto& [target, base] : refused) {
        const auto relative = FS::RelativeNativePath(target, base);
        REQUIRE_MESSAGE(!relative, target << " from " << base);
        CHECK(relative.error().code == IOErrorCode::InvalidPath);
    }
}

namespace {

std::string Utf8Of(const std::filesystem::path& path) {
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

// The root of the volume the tree is on, as engine/io writes it ("/", "C:/").
std::string RootOf(const UserTree& tree) { return Utf8Of(tree.Path().root_path()); }

std::string Absolute(const std::string& path) {
    auto absolute = FS::AbsoluteNativePath(path);
    REQUIRE_MESSAGE(absolute, path);
    return absolute.value();
}

std::string Resolve(const std::string& document, const std::string& reference) {
    auto resolved = FS::ResolveNativeReference(document, reference);
    REQUIRE_MESSAGE(resolved, reference << " in " << document);
    return resolved.value();
}

std::string ReferenceTo(const std::string& target, const std::string& document) {
    auto reference = FS::NativeReferenceTo(target, document);
    REQUIRE_MESSAGE(reference, target << " from " << document);
    return reference.value();
}

} // namespace

TEST_CASE("AbsoluteNativePath makes a path absolute and removes its dots as written") {
    const UserTree tree;
    CHECK(Absolute(tree.Native("a/./b/../c.wav")) == tree.Native("a/c.wav"));
    CHECK(Absolute(tree.Native("a//c.wav")) == tree.Native("a/c.wav"));
    CHECK(Absolute("x/y.wav") == Utf8Of(std::filesystem::current_path()) + "/x/y.wav");
    CHECK(Absolute(RootOf(tree) + "..") == RootOf(tree)); // '..' at a root names the root
    for (const std::string refused : {"", "//?/C:/x", "//./C:/x"}) {
        const auto absolute = FS::AbsoluteNativePath(refused);
        REQUIRE_MESSAGE(!absolute, refused);
        CHECK(absolute.error().code == IOErrorCode::InvalidPath);
    }
}

TEST_CASE("ResolveNativeReference names a file from the document's folder") {
    const UserTree tree;
    const std::string document = tree.Native("doc/a.model_events.json");
    CHECK(Resolve(document, "x.wav") == tree.Native("doc/x.wav"));
    CHECK(Resolve(document, "./sub/x.wav") == tree.Native("doc/sub/x.wav"));
    CHECK(Resolve(document, "sub/../x.wav") == tree.Native("doc/x.wav"));
    CHECK(Resolve(document, "../audio/x.wav") == tree.Native("audio/x.wav"));
    // A document at the root has the root for its folder.
    CHECK(Resolve(RootOf(tree) + "a.json", "audio/x.wav") == RootOf(tree) + "audio/x.wav");
}

TEST_CASE("ResolveNativeReference refuses what is not relative on some platform on every platform") {
    const UserTree tree;
    const std::string document = tree.Native("doc/a.json");
    for (const std::string refused : {"", "/x.wav", "\\x.wav", "\\\\server\\share\\x.wav", "//server/share/x.wav",
                                      "C:/x.wav", "c:x.wav", "Z:", "sub\\x.wav", "..\\..\\x.wav", "a/b\\"}) {
        const auto resolved = FS::ResolveNativeReference(document, refused);
        REQUIRE_MESSAGE(!resolved, refused);
        CHECK(resolved.error().code == IOErrorCode::InvalidPath);
    }
    // A name that only starts like a drive is a name.
    CHECK(Resolve(document, "c.wav") == tree.Native("doc/c.wav"));
    CHECK(Resolve(document, "1:x.wav") == tree.Native("doc/1:x.wav"));
}

TEST_CASE("ResolveNativeReference refuses a reference whose '..' go above the file system's root") {
    const UserTree tree;
    std::string up;
    for (const auto& name : tree.Path("doc/a.json").relative_path()) {
        static_cast<void>(name);
        up += "../";
    }
    for (const auto& [document, reference] : std::vector<std::pair<std::string, std::string>>{
             {tree.Native("doc/a.json"), up + "x.wav"},
             {RootOf(tree) + "a.json", "../x.wav"},
             {RootOf(tree) + "a.json", "sub/../../x.wav"},
         }) {
        const auto resolved = FS::ResolveNativeReference(document, reference);
        REQUIRE_MESSAGE(!resolved, reference << " in " << document);
        CHECK(resolved.error().code == IOErrorCode::PathEscapesRoot);
    }
    if (WindowsPaths()) {
        // A share is a root as a drive is.
        CHECK(Resolve("//server/share/doc/a.json", "../x.wav") == "//server/share/x.wav");
        const auto above = FS::ResolveNativeReference("//server/share/doc/a.json", "../../other/x.wav");
        REQUIRE_FALSE(above);
        CHECK(above.error().code == IOErrorCode::PathEscapesRoot);
    }
}

TEST_CASE("NativeReferenceTo writes what ResolveNativeReference reads back") {
    const UserTree tree;
    const std::pair<std::string, std::string> cases[] = {
        {tree.Native("doc/a.wav"), tree.Native("doc/d.json")},
        {tree.Native("doc/sub/a.wav"), tree.Native("doc/d.json")},
        {tree.Native("audio/a.wav"), tree.Native("weapons/nailer/d.json")},
        {tree.Native("p/./q/../a.wav"), tree.Native("p/r/../d.json")},
        {RootOf(tree) + "a.wav", RootOf(tree) + "d.json"},
        {tree.Native("doc/a.wav"), RootOf(tree) + "d.json"},
        {RootOf(tree) + "a.wav", tree.Native("doc/d.json")},
    };
    for (const auto& [target, document] : cases) {
        const std::string reference = ReferenceTo(target, document);
        CHECK_MESSAGE(Resolve(document, reference) == Absolute(target), target << " from " << document << ": " << reference);
    }
    CHECK(ReferenceTo(tree.Native("doc/sub/a.wav"), tree.Native("doc/d.json")) == "sub/a.wav");
    CHECK(ReferenceTo(tree.Native("audio/a.wav"), tree.Native("doc/d.json")) == "../audio/a.wav");
}

TEST_CASE("NativeReferenceTo refuses what would not read back") {
    const UserTree tree;
    std::vector<std::pair<std::string, std::string>> refused = {{tree.Native("a.wav"), ""}, {"", tree.Native("d.json")}};
    if (WindowsPaths()) {
        refused.push_back({"Q:/a.wav", "R:/doc/d.json"});                     // another drive
        refused.push_back({"//server/one/a.wav", "//server/two/d.json"});     // another share
    } else {
        refused.push_back({tree.Native("C:/a.wav"), tree.Native("d.json")});   // a folder named as a drive
        refused.push_back({tree.Native("sub\\a.wav"), tree.Native("d.json")}); // a name with '\', a separator on Windows
    }
    for (const auto& [target, document] : refused) {
        const auto reference = FS::NativeReferenceTo(target, document);
        REQUIRE_MESSAGE(!reference, target << " from " << document);
        CHECK(reference.error().code == IOErrorCode::InvalidPath);
    }
}

TEST_CASE("IsNativePathWithin resolves a relative path against the current directory") {
    const std::u8string current = std::filesystem::current_path().generic_u8string();
    const std::string here(current.begin(), current.end());
    CHECK(Within("some/relative/file.json", here));
    CHECK(Within("x.json", here));
    CHECK(Within("x.json", "."));
    CHECK(Within("ui/x.json", "./"));
    CHECK_FALSE(Within("../x.json", "."));
}

TEST_CASE("IsNativePathWithin reads a root that ends in a separator as the directory it names") {
    const UserTree tree;
    tree.Write("root/doc.json", "");
    CHECK(Within(tree.Native("root/doc.json"), tree.Native("root") + "/"));
    CHECK(Within(tree.Native("root") + "/", tree.Native("root")));
    CHECK_FALSE(Within(tree.Native("rootx/doc.json"), tree.Native("root") + "/"));
}

TEST_CASE("IsNativePathWithin reads a trailing separator the same way when the OS cannot resolve the root") {
    // A link to itself makes OS::Files::ResolvedPath fail (a loop, not a missing component) for every user, a
    // superuser too, where a directory nobody may read would not: both paths are compared as written.
    const UserTree tree;
    std::error_code error;
    std::filesystem::create_directory_symlink(tree.Path("loop"), tree.Path("loop"), error);
    if (error && WindowsPaths()) {
        // Windows needs Developer Mode or a privilege to create links (as in tests/common/os/FilesTests.cpp).
        MESSAGE("symbolic links unavailable here: " << error.message());
        return;
    }
    REQUIRE_MESSAGE(!error, error.message());
    REQUIRE_MESSAGE(!GYO::Engine::OS::Files::ResolvedPath(tree.Native("loop/root")),
                    "the OS cannot resolve a path through a link to itself");
    CHECK(Within(tree.Native("loop/root/doc.json"), tree.Native("loop/root") + "/"));
    CHECK_FALSE(Within(tree.Native("loop/rootx/doc.json"), tree.Native("loop/root") + "/"));
}

TEST_CASE("IsNativePathWithin refuses a namespace prefix as the file mapping does") {
    for (const char* prefixed : {"//?/C:/x/doc.json", "//./C:/x/doc.json", "\\\\?\\C:\\x\\doc.json"}) {
        auto within = FS::IsNativePathWithin(prefixed, "//?/C:/x");
        REQUIRE_FALSE(within);
        CHECK(within.error().code == IOErrorCode::InvalidPath);
    }
}

TEST_CASE("IsNativePathWithin refuses a path that is not UTF-8") {
    const std::string invalid = "bad\xff/name";
    for (const auto& [candidate, root] : {std::pair<std::string, std::string>{invalid, "/"}, {"/", invalid}}) {
        auto within = FS::IsNativePathWithin(candidate, root);
        REQUIRE_FALSE(within);
        CHECK(within.error().code == IOErrorCode::InvalidPath);
    }
}
