// A document names files by content paths relative to itself (engine/asset's ContentPath): written from content paths
// when it is saved, resolved again when it is opened, and a content root moved with its files still opens. A file the
// author gives becomes a content path once, under the content root.
#include "TestSupport.hpp"

#include "model_viewer/References.hpp"

#include <filesystem>
#include <string>

using namespace model_viewer;
using namespace model_viewer_tests;

TEST_CASE("A file the author gives is named by its content path under the content root") {
    const auto root = WorkDirectory("references");
    std::filesystem::create_directories(root / "assets" / "weapons");
    std::filesystem::create_directories(root / "outside");
    const std::string content = Utf8(root / "assets");
    CHECK(*ContentPathOf(content, Utf8(root / "assets" / "weapons" / "a.fbx")) == "weapons/a.fbx");
    CHECK(*ContentPathOf(content, Utf8(root / "assets" / "weapons" / "." / ".." / "b.wav")) == "b.wav");
    CHECK(FileOf(content, "weapons/a.fbx") == content + "/weapons/a.fbx");
    for (const std::string& file : {Utf8(root / "outside" / "a.fbx"), Utf8(root / "assets"), Utf8(root / "assets" / "a:b.wav"),
                                    std::string("//?/C:/assets/a.fbx"), std::string()}) {
        CAPTURE(file);
        auto refused = ContentPathOf(content, file);
        REQUIRE_FALSE(refused);
        CHECK(refused.error().code == ErrorCode::InvalidReference);
    }
    auto none = ContentPathOf("", Utf8(root / "assets" / "a.fbx"));
    REQUIRE_FALSE(none);
    CHECK(none.error().code == ErrorCode::InvalidReference);
}

TEST_CASE("A document's paths go relative to where it is saved, and resolve back") {
    ModelEvents events;
    events.clips.push_back({.model = "models/a.fbx", .clip = "Take", .events = {{.seconds = 0.0, .name = "e"}}});
    events.sounds.push_back({.event = "e", .sound = {.sound = "audio/e.wav"}});
    auto here = ReferencesTo(events, "docs/a.model_events.json");
    REQUIRE(here);
    CHECK(here->clips[0].model == "../models/a.fbx");
    CHECK(here->sounds[0].sound.sound == "../audio/e.wav");
    auto top = ReferencesTo(events, "a.model_events.json");
    REQUIRE(top);
    CHECK(top->clips[0].model == "models/a.fbx");
    auto back = ResolveReferences(*here, "docs/a.model_events.json");
    REQUIRE(back);
    CHECK(*back == events);
}

TEST_CASE("A reference that leaves the content root does not resolve; where it is is told") {
    ModelEvents events;
    events.sounds.push_back({.event = "e", .sound = {.sound = "../../outside.wav"}});
    auto resolved = ResolveReferences(events, "weapons/x.model_events.json");
    REQUIRE_FALSE(resolved);
    CHECK(resolved.error().code == ErrorCode::InvalidReference);
    CHECK(resolved.error().detail.find("sounds.e.sound") != std::string::npos);
    events.sounds[0].sound.sound = "../inside.wav";
    REQUIRE(ResolveReferences(events, "weapons/x.model_events.json"));
}

TEST_CASE("One model written two ways is one model once resolved") {
    ModelEvents events;
    events.clips.push_back({.model = "a.fbx", .clip = "Take", .events = {{.seconds = 0.0, .name = "e"}}});
    events.clips.push_back({.model = "./x/../a.fbx", .clip = "Take", .events = {{.seconds = 0.0, .name = "e"}}});
    REQUIRE(CheckModelEvents(events)); // written, the two differ
    auto resolved = ResolveReferences(events, "doc.model_events.json");
    REQUIRE_FALSE(resolved);
    CHECK(resolved.error().code == ErrorCode::InvalidDocument);
    CHECK(resolved.error().detail == "clips[1]");
}
