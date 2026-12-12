// gyo.model_events: what the viewer writes reads back the same, a hand-written file in its layout comes back byte for
// byte, and the rules of a document on its own (README, "The document").
#include "TestSupport.hpp"

#include "model_viewer/ModelEvents.hpp"
#include "model_viewer/References.hpp"

#include <cmath>
#include <limits>
#include <string>
#include <utility>

using namespace model_viewer;
using namespace model_viewer_tests;

namespace {

ModelEvents Sample() {
    ModelEvents events;
    events.previewMesh = "models/Nailer_FPS.fbx";
    events.clips.push_back({.model = "animations/Nailer_FPS_Reload.fbx",
                            .clip = "Armature|Reload",
                            .events = {{.seconds = 1.8870078722635908, .name = "magazine_in"}}});
    events.sounds.push_back({.event = "magazine_in",
                             .sound = {.sound = "../../../audio/gun_reload.wav", .syncSeconds = 0.33, .gain = 0.8,
                                       .group = "effects"}});
    events.sounds.push_back({.event = "shoot", .sound = {.sound = "../../../audio/gun_shoot.wav", .gain = 1.0,
                                                         .group = "effects"}});
    return events;
}

ErrorCode CodeOf(const std::string& text) {
    auto parsed = ParseModelEvents(text);
    REQUIRE_FALSE(parsed);
    return parsed.error().code;
}

std::string DetailOf(const std::string& text) {
    auto parsed = ParseModelEvents(text);
    REQUIRE_FALSE(parsed);
    return parsed.error().detail;
}

// The sample's text with one piece replaced.
std::string SampleWith(const std::string& from, const std::string& to) {
    std::string text = *ModelEventsText(Sample());
    const auto at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
}

} // namespace

TEST_CASE("A document reads back as written, every number bit for bit") {
    const ModelEvents events = Sample();
    const std::string text = *ModelEventsText(events);
    auto parsed = ParseModelEvents(text);
    REQUIRE(parsed);
    CHECK(*parsed == events);
    CHECK(Bits(parsed->clips[0].events[0].seconds) == Bits(1.8870078722635908));
    CHECK(Bits(*parsed->sounds[0].sound.syncSeconds) == Bits(0.33));
    CHECK_FALSE(parsed->sounds[1].sound.syncSeconds);
    CHECK(parsed->sounds[1].event == "shoot");
}

TEST_CASE("The fixture in the viewer's layout comes back byte for byte") {
    // tests/model_viewer/fixtures/nailer_v2.model_events.json: the game's nailer_v2 viewmodel events and sounds
    // written as a document (fixtures/README.md).
    const std::string text = ReadText(kFixtures / "nailer_v2.model_events.json");
    auto parsed = ParseModelEvents(text);
    REQUIRE(parsed);
    CHECK(*ModelEventsText(*parsed) == text);
    CHECK(*parsed == Sample());
}

TEST_CASE("-0.0 is 0 and keeps its sign; a number JSON has no text for is not written") {
    ModelEvents events = Sample();
    events.clips[0].events[0].seconds = -0.0;
    events.sounds[0].sound.syncSeconds = -0.0;
    CHECK(CheckModelEvents(events)); // at or after 0
    auto parsed = ParseModelEvents(*ModelEventsText(events));
    REQUIRE(parsed);
    CHECK(std::signbit(parsed->clips[0].events[0].seconds));
    CHECK(std::signbit(*parsed->sounds[0].sound.syncSeconds));
    events.clips[0].events[0].seconds = std::numeric_limits<double>::quiet_NaN();
    auto written = ModelEventsText(events);
    REQUIRE_FALSE(written);
    CHECK(written.error().code == ErrorCode::InvalidDocument);
}

TEST_CASE("Another format, version or member is refused") {
    CHECK(CodeOf("[]") == ErrorCode::InvalidDocument);
    CHECK(CodeOf("not json") == ErrorCode::InvalidDocument);
    CHECK(DetailOf(SampleWith("gyo.model_events", "gyo.anim_events")) == "schema");
    CHECK(DetailOf(SampleWith("\"version\": 1", "\"version\": 2")) == "version");
    CHECK(DetailOf(SampleWith("\"clips\": [", "\"note\": 1,\n  \"clips\": [")) == "the document.note");
    CHECK(DetailOf(SampleWith("\"gain\": 0.8", "\"gain\": 0.8,\n      \"author\": \"x\"")) ==
          "sounds.magazine_in.author");
    CHECK(DetailOf(SampleWith("\"event\": \"magazine_in\"", "\"name\": \"magazine_in\"")) ==
          "clips[0].events[0].name");
}

TEST_CASE("clips and sounds must be there and may be empty") {
    const std::string empty = "{\"schema\": \"gyo.model_events\", \"version\": 1, \"clips\": [], \"sounds\": {}}";
    auto parsed = ParseModelEvents(empty);
    REQUIRE(parsed);
    CHECK(parsed->clips.empty());
    CHECK(parsed->sounds.empty());
    CHECK(CodeOf("{\"schema\": \"gyo.model_events\", \"version\": 1, \"sounds\": {}}") == ErrorCode::InvalidDocument);
    CHECK(CodeOf("{\"schema\": \"gyo.model_events\", \"version\": 1, \"clips\": []}") == ErrorCode::InvalidDocument);
}

TEST_CASE("A value of the wrong kind names where it is") {
    CHECK(DetailOf(SampleWith("1.8870078722635908", "\"1.88\"")) == "clips[0].events[0].seconds");
    CHECK(DetailOf(SampleWith("\"gain\": 0.8", "\"gain\": \"loud\"")) == "sounds.magazine_in.gain");
    CHECK(DetailOf(SampleWith("\"group\": \"effects\"", "\"group\": 1")) == "sounds.magazine_in.group");
}

TEST_CASE("The rules of a document on its own") {
    const auto refused = [](ModelEvents events) {
        auto checked = CheckModelEvents(events);
        REQUIRE_FALSE(checked);
        return checked.error().detail;
    };
    REQUIRE(CheckModelEvents(Sample()));

    ModelEvents events = Sample();
    events.clips[0].events.push_back({.seconds = 0.5, .name = "early"});
    CHECK(refused(events) == "clips[0].events[1].seconds"); // not in order

    events = Sample();
    events.clips[0].events[0].seconds = -0.25;
    CHECK(refused(events) == "clips[0].events[0].seconds");
    events.clips[0].events[0].seconds = std::numeric_limits<double>::infinity();
    CHECK(refused(events) == "clips[0].events[0].seconds");

    events = Sample();
    events.clips[0].events[0].name.clear();
    CHECK(refused(events) == "clips[0].events[0].event");

    events = Sample();
    events.clips[0].events.clear();
    CHECK(refused(events) == "clips[0].events");

    events = Sample();
    events.clips.push_back(events.clips[0]);
    CHECK(refused(events) == "clips[1]");
    // The pair is compared as written: another case is another clip.
    events.clips[1].clip = "armature|reload";
    CHECK(CheckModelEvents(events));

    events = Sample();
    events.sounds[0].sound.gain = kMaxGain + 0.5;
    CHECK(refused(events) == "sounds.magazine_in.gain");
    events.sounds[0].sound.gain = -0.1;
    CHECK(refused(events) == "sounds.magazine_in.gain");
    events.sounds[0].sound.gain = kMaxGain; // the mixer's own limit is a gain the document holds
    CHECK(CheckModelEvents(events));

    events = Sample();
    events.sounds[0].sound.syncSeconds = -0.01;
    CHECK(refused(events) == "sounds.magazine_in.sync_seconds");

    events = Sample();
    events.sounds[0].sound.group = "";
    CHECK(refused(events) == "sounds.magazine_in.group");
    events.sounds[0].sound.group.reset(); // a group need not be given: what the game requires is AssetBuilder's
    CHECK(CheckModelEvents(events));
}

TEST_CASE("A sound's event need not be an event of a clip") {
    // The game's nailer_v2 has "shoot" with a sound and no clip event (README, "The document").
    ModelEvents events = Sample();
    REQUIRE(events.FindSound("shoot"));
    CHECK(CheckModelEvents(events));
}

TEST_CASE("A path is resolved by engine/asset: '.' and '..' taken out, refused when it is not under the content root") {
    // Revision 5 (tools-port-declaration 7.7): the document three folders under the root, where its sounds'
    // ../../../audio stay inside.
    const std::string document = "weapons/nailer/viewmodel/x.model_events.json";
    ModelEvents events = Sample();
    const auto resolved = [&](const char* model) {
        events.clips[0].model = model;
        return ResolveReferences(events, document);
    };
    for (const auto& [written, path] :
         {std::pair{"a.fbx", "weapons/nailer/viewmodel/a.fbx"}, std::pair{"./a.fbx", "weapons/nailer/viewmodel/a.fbx"},
          std::pair{"x/./a.fbx", "weapons/nailer/viewmodel/x/a.fbx"}, std::pair{"x/../a.fbx", "weapons/nailer/viewmodel/a.fbx"},
          std::pair{"../x/../a.fbx", "weapons/nailer/a.fbx"}, std::pair{"../../../a.fbx", "a.fbx"}}) {
        CAPTURE(written);
        auto accepted = resolved(written);
        REQUIRE(accepted);
        CHECK(accepted->clips[0].model == path);
    }
    for (const char* refused : {"", "/assets/a.fbx", "C:/assets/a.fbx", "animations\\a.fbx", "animations//a.fbx",
                                "animations/", "sfx/a:b.fbx", "a\x01.fbx", "../../../../a.fbx", "../../.."}) {
        CAPTURE(refused);
        auto result = resolved(refused);
        REQUIRE_FALSE(result);
        CHECK(result.error().code == ErrorCode::InvalidReference);
        CHECK(result.error().detail.starts_with("clips[0].model"));
    }
}
