// A document names files by paths relative to its folder: made from absolute paths when it is saved, resolved again
// when it is opened, and a folder moved with its files still opens.
#include "TestSupport.hpp"

#include "model_viewer/References.hpp"

#include <string>

using namespace model_viewer;
using namespace model_viewer_tests;

TEST_CASE("A file below, beside or above the document's folder gets a relative path with '/'") {
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string document = root + "/weapons/nailer/viewmodel/viewmodel.model_events.json";
    CHECK(*ReferenceTo(document, root + "/weapons/nailer/viewmodel/models/Nailer.fbx") == "models/Nailer.fbx");
    CHECK(*ReferenceTo(document, root + "/weapons/nailer/viewmodel/a.fbx") == "a.fbx");
    CHECK(*ReferenceTo(document, root + "/audio/gun_reload.wav") == "../../../audio/gun_reload.wav");
    CHECK(*ReferenceTo(document, root + "/weapons/./nailer/../nailer/viewmodel/a.fbx") == "a.fbx");
}

TEST_CASE("A reference resolves against the document's folder and back") {
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string document = root + "/weapons/nailer/viewmodel/viewmodel.model_events.json";
    auto resolved = ResolveReference(document, "../../../audio/gun_reload.wav");
    REQUIRE(resolved);
    CHECK(*resolved == root + "/audio/gun_reload.wav");
    CHECK(*ReferenceTo(document, *resolved) == "../../../audio/gun_reload.wav");
    CHECK_FALSE(ResolveReference(document, "/audio/a.wav"));
}

TEST_CASE("A reference whose '..' go above the root is refused") {
    const std::string root = Utf8(WorkDirectory("references"));
    const std::string document = root + "/a.model_events.json";
    std::string up;
    for (const char name : root) {
        if (name == '/') up += "../";
    }
    // As many '..' as root has names reaches the root; one more goes above it.
    auto top = ResolveReference(document, up + "a.wav");
    REQUIRE(top);
    CHECK(top->ends_with("/a.wav"));
    auto above = ResolveReference(document, up + "../a.wav");
    REQUIRE_FALSE(above);
    CHECK(above.error().code == ErrorCode::InvalidReference);
}

TEST_CASE("A document's paths go relative to where it is saved") {
    const std::string root = Utf8(WorkDirectory("references"));
    ModelEvents events;
    events.clips.push_back({.model = root + "/models/a.fbx", .clip = "Take", .events = {{.seconds = 0.0, .name = "e"}}});
    events.sounds.push_back({.event = "e", .sound = {.sound = root + "/audio/e.wav"}});
    auto here = ReferencesTo(events, root + "/docs/a.model_events.json");
    REQUIRE(here);
    CHECK(here->clips[0].model == "../models/a.fbx");
    CHECK(here->sounds[0].sound.sound == "../audio/e.wav");
    auto elsewhere = ReferencesTo(events, root + "/a.model_events.json");
    REQUIRE(elsewhere);
    CHECK(elsewhere->clips[0].model == "models/a.fbx");
    auto back = ResolveReferences(*here, root + "/docs/a.model_events.json");
    REQUIRE(back);
    CHECK(*back == events);
}
