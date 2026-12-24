// A document names files by paths relative to its folder: written from absolute host paths when it is saved
// (engine/io's NativeReferenceTo), resolved again when it is opened (ResolveNativeReference), and a folder moved with
// its files still opens. The document may be anywhere: whether its files are content is AssetBuilder's to check. A
// reference that names no file is kept as written, so the document still opens.
#include "TestSupport.hpp"

#include "model_viewer/References.hpp"

#include <filesystem>
#include <string>

using namespace model_viewer;
using namespace model_viewer_tests;

namespace {

// A document naming one model and one sound.
ModelEvents Naming(const std::string& model, const std::string& sound) {
    ModelEvents events;
    events.clips.push_back({.model = model, .clip = "Take", .events = {{.seconds = 0.0, .name = "e"}}});
    events.sounds.push_back({.event = "e", .sound = {.sound = sound}});
    return events;
}

} // namespace

TEST_CASE("A file below, beside or above the document's folder gets a relative path with '/'") {
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string document = root + "/weapons/nailer/viewmodel/viewmodel.model_events.json";
    auto written = ReferencesTo(Naming(root + "/weapons/nailer/viewmodel/models/Nailer.fbx", root + "/audio/gun_reload.wav"),
                                document);
    REQUIRE(written);
    CHECK(written->clips[0].model == "models/Nailer.fbx");
    CHECK(written->sounds[0].sound.sound == "../../../audio/gun_reload.wav");
    auto beside = ReferencesTo(Naming(root + "/weapons/nailer/viewmodel/a.fbx", root + "/weapons/nailer/b.wav"), document);
    REQUIRE(beside);
    CHECK(beside->clips[0].model == "a.fbx");
    CHECK(beside->sounds[0].sound.sound == "../b.wav");
}

TEST_CASE("A reference resolves against the document's folder and back") {
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string document = root + "/weapons/nailer/viewmodel/viewmodel.model_events.json";
    auto resolved = ResolveReferences(Naming("./models/../a.fbx", "../../../audio/gun_reload.wav"), document);
    REQUIRE(resolved);
    CHECK(resolved->broken.Empty());
    CHECK(resolved->events.clips[0].model == root + "/weapons/nailer/viewmodel/a.fbx");
    CHECK(resolved->events.sounds[0].sound.sound == root + "/audio/gun_reload.wav");
    auto back = ReferencesTo(resolved->events, document);
    REQUIRE(back);
    CHECK(back->clips[0].model == "a.fbx"); // written again as NativeReferenceTo gives it
    CHECK(back->sounds[0].sound.sound == "../../../audio/gun_reload.wav");
}

TEST_CASE("A reference that is absolute on some platform or above the root is kept as written and told") {
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string document = root + "/a.model_events.json";
    std::string up;
    for (const char name : root) {
        if (name == '/') up += "../";
    }
    // As many '..' as root has names reaches the file system's root; one more goes above it.
    auto top = ResolveReferences(Naming("a.fbx", up + "a.wav"), document);
    REQUIRE(top);
    CHECK(top->broken.Empty());
    CHECK(top->events.sounds[0].sound.sound.ends_with("/a.wav"));
    // Absolute on every platform alike: "C:/" on POSIX too, "/" on Windows too; a '\\' is a separator on Windows only.
    for (const std::string& reference : {up + "../a.wav", root + "/a.wav", std::string("/a.wav"), std::string("\\a.wav"),
                                         std::string("C:/a.wav"), std::string("c:a.wav"), std::string("audio\\a.wav")}) {
        auto resolved = ResolveReferences(Naming("a.fbx", reference), document);
        REQUIRE_MESSAGE(resolved, reference);
        const auto broken = BrokenReferencesOf(resolved->events, resolved->broken);
        REQUIRE(broken.size() == 1);
        CHECK(broken[0].where == "sounds.e.sound");
        CHECK(broken[0].reference == reference);
        CHECK_FALSE(broken[0].problem.empty());
        CHECK(resolved->events.sounds[0].sound.sound == reference); // kept as written
        CHECK(resolved->events.clips[0].model == root + "/a.fbx");   // the others resolved
    }
}

TEST_CASE("A path another member resolves to is not broken there") {
    // The sound written absolute is broken; the preview mesh resolves to the very same text and is not.
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string document = root + "/a.model_events.json";
    ModelEvents written = Naming("a.fbx", root + "/e.wav");
    written.previewMesh = "e.wav";
    auto resolved = ResolveReferences(written, document);
    REQUIRE(resolved);
    CHECK(*resolved->events.previewMesh == root + "/e.wav");
    const auto broken = BrokenReferencesOf(resolved->events, resolved->broken);
    REQUIRE(broken.size() == 1);
    CHECK(broken[0].where == "sounds.e.sound");
    auto back = ReferencesTo(resolved->events, document, resolved->broken);
    REQUIRE(back);
    CHECK(*back->previewMesh == "e.wav");                 // written from the folder
    CHECK(back->sounds[0].sound.sound == root + "/e.wav"); // as it was
}

TEST_CASE("A broken reference is written back as it was") {
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string document = root + "/docs/a.model_events.json";
    const ModelEvents written = Naming("C:/a.fbx", "../audio/e.wav");
    auto resolved = ResolveReferences(written, document);
    REQUIRE(resolved);
    REQUIRE(BrokenReferencesOf(resolved->events, resolved->broken).size() == 1);
    auto back = ReferencesTo(resolved->events, document, resolved->broken);
    REQUIRE(back);
    CHECK(*back == written);
    // Saved elsewhere, it is still as it was; the others are written from there.
    auto elsewhere = ReferencesTo(resolved->events, root + "/a.model_events.json", resolved->broken);
    REQUIRE(elsewhere);
    CHECK(elsewhere->clips[0].model == "C:/a.fbx");
    CHECK(elsewhere->sounds[0].sound.sound == "audio/e.wav");
}

TEST_CASE("A document's paths go relative to where it is saved, wherever that is") {
    const std::string root = Utf8(WorkDirectory("references"));
    const ModelEvents events = Naming(root + "/models/a.fbx", root + "/audio/e.wav");
    auto here = ReferencesTo(events, root + "/docs/a.model_events.json");
    REQUIRE(here);
    CHECK(here->clips[0].model == "../models/a.fbx");
    CHECK(here->sounds[0].sound.sound == "../audio/e.wav");
    auto elsewhere = ReferencesTo(events, root + "/a.model_events.json");
    REQUIRE(elsewhere);
    CHECK(elsewhere->clips[0].model == "models/a.fbx");
    auto back = ResolveReferences(*here, root + "/docs/a.model_events.json");
    REQUIRE(back);
    CHECK(back->events == events);
}

TEST_CASE("A document at the file system's root names its files from the root") {
    // The root is the document's folder on both sides: written, then read back.
    const std::string top = Utf8(WorkDirectory("references").root_path());
    const std::string document = top + "x.model_events.json";
    const ModelEvents events = Naming(top + "a.fbx", top + "audio/e.wav");
    auto written = ReferencesTo(events, document);
    REQUIRE(written);
    CHECK(written->clips[0].model == "a.fbx");
    CHECK(written->sounds[0].sound.sound == "audio/e.wav");
    auto back = ResolveReferences(*written, document);
    REQUIRE(back);
    CHECK(back->events == events);
}

TEST_CASE("One model named two ways is one model once resolved") {
    const std::string root = Utf8(WorkDirectory("references"));
    ModelEvents events = Naming("models/a.fbx", "e.wav");
    events.clips.push_back({.model = "models/./x/../a.fbx", .clip = "Take", .events = {{.seconds = 0.0, .name = "f"}}});
    auto resolved = ResolveReferences(events, root + "/a.model_events.json");
    REQUIRE_FALSE(resolved);
    CHECK(resolved.error().code == ErrorCode::InvalidDocument);
}

TEST_CASE("A file the author gives is held absolute, without '.' or '..'") {
    const std::string root = Utf8(WorkDirectory("references"));
    CHECK(*AbsolutePath(root + "/a/./b/../c.fbx") == root + "/a/c.fbx");
    auto relative = AbsolutePath("x/../y.fbx");
    REQUIRE(relative);
    CHECK(std::filesystem::path(*relative).is_absolute());
    CHECK(relative->ends_with("/y.fbx"));
    CHECK(relative->find("..") == std::string::npos);
    auto empty = AbsolutePath("");
    REQUIRE_FALSE(empty);
    CHECK(empty.error().code == ErrorCode::InvalidReference);
}

TEST_CASE("A file on another drive has no path from the document's folder") {
    // Only Windows has drives (asked at run time: "C:/x" is an absolute path there alone).
    if (!std::filesystem::path("C:/x").is_absolute()) return;
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string other = std::string(1, root.front() == 'Q' ? 'R' : 'Q') + ":/audio/e.wav";
    auto written = ReferencesTo(Naming(root + "/a.fbx", other), root + "/a.model_events.json");
    REQUIRE_FALSE(written);
    CHECK(written.error().code == ErrorCode::InvalidReference);
}
