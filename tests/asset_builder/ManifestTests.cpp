// The build manifest, gyo.asset_build version 1: what it reads and every rule it refuses by.
#include "TestSupport.hpp"

#include "asset_builder/Manifest.hpp"

#include <string>
#include <string_view>

using namespace asset_builder;

namespace {

constexpr std::string_view kManifest = R"({
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": "weapons/w/viewmodel.model_events.json",
      "outputs": {
        "anim_events": { "id": "game.anim_events.w", "path": "weapons/w/viewmodel.anim_events.json", "format": "gyo.anim_events", "version": 2 },
        "event_sounds": { "id": "game.event_sounds.w", "path": "weapons/w/viewmodel.event_sounds.json", "format": "gyo.event_sounds", "version": 2 }
      },
      "params": { "sound_settings": "audio/sfx.json" }
    },
    {
      "source": "weapons/v/viewmodel.model_events.json",
      "outputs": {
        "anim_events": { "id": "game.anim_events.v", "path": "weapons/v/viewmodel.anim_events.json", "format": "gyo.anim_events", "version": 2 }
      },
      "params": {}
    }
  ]
}
)";

std::string Replaced(std::string text, const std::string_view from, const std::string_view to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    text.replace(at, from.size(), to);
    return text;
}

// The refusal of the manifest with one change, and where it says the fault is.
std::string Refused(const std::string_view from, const std::string_view to) {
    const auto manifest = ParseManifest(Replaced(std::string(kManifest), from, to));
    REQUIRE_FALSE(manifest.has_value());
    CHECK(manifest.error().code == ErrorCode::InvalidManifest);
    return manifest.error().detail;
}

} // namespace

TEST_CASE("AB-1: a manifest is read with its builds, outputs and parameters in order") {
    const auto manifest = ParseManifest(kManifest);
    REQUIRE(manifest.has_value());
    REQUIRE(manifest->builds.size() == 2);
    const BuildEntry& first = manifest->builds[0];
    CHECK(first.source == "weapons/w/viewmodel.model_events.json");
    REQUIRE(first.outputs.size() == 2);
    CHECK(first.outputs[0] == BuildOutput{"anim_events", "game.anim_events.w", "weapons/w/viewmodel.anim_events.json",
                                          "gyo.anim_events", 2});
    CHECK(first.Output("event_sounds")->id == "game.event_sounds.w");
    CHECK(first.Output("nothing") == nullptr);
    REQUIRE(first.Parameter("sound_settings") != nullptr);
    CHECK(*first.Parameter("sound_settings") == "audio/sfx.json");
    CHECK(manifest->Find("weapons/v/viewmodel.model_events.json") == &manifest->builds[1]);
    CHECK(manifest->Find("weapons/x.json") == nullptr);
    CHECK(ParseManifest(R"({"schema": "gyo.asset_build", "version": 1, "builds": []})").has_value());
}

TEST_CASE("AB-1: the schema and version are this one's") {
    CHECK(Refused("\"gyo.asset_build\"", "\"gyo.asset_builds\"").find("schema") == 0);
    CHECK(Refused("\"version\": 1,\n  \"builds\"", "\"version\": 2,\n  \"builds\"").find("version") == 0);
    CHECK(Refused("\"version\": 1,\n  \"builds\"", "\"version\": \"1\",\n  \"builds\"") == "version");
    CHECK(Refused("\"version\": 1,\n  \"builds\"", "\"builds\"") == "version");
}

TEST_CASE("AB-1: a member this version does not have is refused, wherever it is") {
    CHECK(Refused("\"builds\": [", "\"notes\": \"x\",\n  \"builds\": [") == "notes");
    CHECK(Refused("\"params\": {}", "\"params\": {}, \"cache\": true") == "builds[1].cache");
    CHECK(Refused("\"format\": \"gyo.anim_events\", \"version\": 2 }\n      },\n      \"params\": {}",
                  "\"format\": \"gyo.anim_events\", \"version\": 2, \"kind\": \"x\" }\n      },\n      \"params\": {}") ==
          "builds[1].outputs.anim_events.kind");
}

TEST_CASE("AB-1: every member of a build and of an output is there and of its kind") {
    CHECK(Refused("\"params\": {}", "\"x\": {}") == "builds[1].x");
    CHECK(Refused("\"params\": {}\n", "\"params\": []\n") == "builds[1].params");
    CHECK(Refused("\"params\": { \"sound_settings\": \"audio/sfx.json\" }", "\"params\": { \"sound_settings\": 1 }") ==
          "builds[0].params.sound_settings");
    CHECK(Refused("\"builds\": [", "\"builds\": {\"a\": 1}, \"x\": [") == "x");
    CHECK(Refused("\"id\": \"game.anim_events.v\", ", "") == "builds[1].outputs.anim_events.id");
    CHECK(Refused("\"version\": 2 }\n      },\n      \"params\": {}", "\"version\": -2 }\n      },\n      \"params\": {}") ==
          "builds[1].outputs.anim_events.version");
}

TEST_CASE("AB-1: sources and output paths are content paths of assets, ids are asset ids") {
    CHECK(Refused("\"weapons/v/viewmodel.model_events.json\"", "\"/weapons/v.json\"").find("builds[1].source") == 0);
    CHECK(Refused("\"weapons/v/viewmodel.model_events.json\"", "\"content.json\"").find("builds[1].source") == 0);
    CHECK(Refused("\"weapons/v/viewmodel.anim_events.json\"", "\"asset_build.json\"")
              .find("builds[1].outputs.anim_events.path") == 0);
    CHECK(Refused("\"weapons/v/viewmodel.anim_events.json\"", "\"weapons\\\\v.json\"")
              .find("builds[1].outputs.anim_events.path") == 0);
    CHECK(Refused("\"game.anim_events.v\"", "\"Game.Anim\"").find("builds[1].outputs.anim_events.id") == 0);
}

TEST_CASE("AB-1: sources, output paths and ids each name one thing") {
    CHECK(Refused("\"weapons/v/viewmodel.model_events.json\"", "\"weapons/w/viewmodel.model_events.json\"")
              .find("builds[1].source") == 0);
    CHECK(Refused("\"game.anim_events.v\"", "\"game.anim_events.w\"").find("builds[1].outputs.anim_events.id") == 0);
    CHECK(Refused("\"weapons/v/viewmodel.anim_events.json\"", "\"weapons/w/viewmodel.anim_events.json\"")
              .find("builds[1].outputs.anim_events.path") == 0);
    CHECK(Refused("\"weapons/v/viewmodel.anim_events.json\"", "\"weapons/w/viewmodel.model_events.json\"")
              .find("builds[1].outputs.anim_events.path") == 0);
    // An output's path that is a later build's source is refused as well.
    CHECK(Refused("\"weapons/w/viewmodel.anim_events.json\"", "\"weapons/v/viewmodel.model_events.json\"")
              .find("builds[0].outputs.anim_events.path") == 0);
}

TEST_CASE("AB-1: text that is not JSON or not an object is refused") {
    CHECK(ParseManifest("{").error().code == ErrorCode::InvalidManifest);
    CHECK(ParseManifest("[]").error().code == ErrorCode::InvalidManifest);
}
