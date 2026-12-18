// The build manifest, gyo.asset_build version 1: what it reads and every rule it refuses by, per-record outputs
// included; and the output record, gyo.asset_build_outputs version 1, as AssetBuilder reads and writes it.
#include "TestSupport.hpp"

#include "asset_builder/Manifest.hpp"
#include "asset_builder/OutputRecord.hpp"

#include <string>
#include <string_view>

using namespace asset_builder;
using asset_builder_tests::Replaced;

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

namespace {

// A manifest whose one build has an output made once and one made per record.
constexpr std::string_view kItems = R"({
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": "items/items.item_db.json",
      "outputs": {
        "list": { "id": "game.items", "path": "items/items.json", "format": "game.items", "version": 1 },
        "item": { "id": "game.item.{id}", "path": "items/{id}/item.json", "format": "game.item", "version": 4 }
      },
      "params": {}
    }
  ]
}
)";

std::string RefusedItems(const std::string_view from, const std::string_view to) {
    const auto manifest = ParseManifest(Replaced(std::string(kItems), from, to));
    REQUIRE_FALSE(manifest.has_value());
    CHECK(manifest.error().code == ErrorCode::InvalidManifest);
    return manifest.error().detail;
}

} // namespace

TEST_CASE("AB-items: a per-record output has {id} in its id and path, and each record's key is put in its place") {
    const auto manifest = ParseManifest(kItems);
    REQUIRE(manifest.has_value());
    const BuildOutput& list = *manifest->builds[0].Output("list");
    const BuildOutput& item = *manifest->builds[0].Output("item");
    CHECK_FALSE(list.PerRecord());
    REQUIRE(item.PerRecord());
    CHECK(item.id == "game.item.{id}");
    const BuildOutput expanded = item.Expanded("nail_ammo");
    CHECK(expanded == BuildOutput{"item", "game.item.nail_ammo", "items/nail_ammo/item.json", "game.item", 4});
    CHECK_FALSE(expanded.PerRecord());
    // Every {id} is replaced; text around it is kept.
    CHECK(BuildOutput{"r", "a.{id}.{id}", "{id}/x-{id}.json", "f", 1}.Expanded("k") == BuildOutput{"r", "a.k.k", "k/x-k.json", "f", 1});
    CHECK(list.Expanded("k") == list);
}

TEST_CASE("AB-items: {id} in one of an output's id and path and not the other is refused") {
    CHECK(RefusedItems("\"game.item.{id}\"", "\"game.item\"") == "builds[0].outputs.item.id: game.item");
    CHECK(RefusedItems("\"items/{id}/item.json\"", "\"items/item.json\"") == "builds[0].outputs.item.path: items/item.json");
}

TEST_CASE("AB-items: a per-record id and path are held to the rules with a key put in, the text as written in the refusal") {
    CHECK(RefusedItems("\"game.item.{id}\"", "\"Game.item.{id}\"") == "builds[0].outputs.item.id: Game.item.{id}");
    CHECK(RefusedItems("\"game.item.{id}\"", "\"game.item.{id}.{x}\"") == "builds[0].outputs.item.id: game.item.{id}.{x}");
    CHECK(RefusedItems("\"items/{id}/item.json\"", "\"/items/{id}/item.json\"") ==
          "builds[0].outputs.item.path: /items/{id}/item.json");
    CHECK(RefusedItems("\"items/{id}/item.json\"", "\"items/../{id}.json\"") == "builds[0].outputs.item.path: items/../{id}.json");
    // A path that is one of the builder's own files is refused, the output record included.
    CHECK(RefusedItems("\"items/items.json\"", "\"asset_build.outputs.json\"") ==
          "builds[0].outputs.list.path: asset_build.outputs.json");
    CHECK(RefusedItems("\"items/items.item_db.json\"", "\"asset_build.outputs.json\"").find("builds[0].source") == 0);
}

TEST_CASE("AB-items: two per-record outputs written alike are refused as one") {
    CHECK(RefusedItems("\"game.items\", \"path\": \"items/items.json\"", "\"game.item.{id}\", \"path\": \"items/{id}.json\"") ==
          "builds[0].outputs.item.id: game.item.{id}");
}

TEST_CASE("AB-items: an expanded output is held to the manifest's rules") {
    CHECK(CheckExpanded({"item", "game.item.a", "items/a/item.json", "f", 1}, "here").has_value());
    const auto id = CheckExpanded({"item", "game.item.A", "items/A/item.json", "f", 1}, "here");
    REQUIRE_FALSE(id.has_value());
    CHECK(id.error().code == ErrorCode::InvalidManifest);
    CHECK(id.error().detail == "here: game.item.A");
    CHECK(CheckExpanded({"item", "game.item.a", "items/../item.json", "f", 1}, "here").error().detail == "here: items/../item.json");
    CHECK(CheckExpanded({"item", "game.item.a", "asset_build.json", "f", 1}, "here").error().detail == "here: asset_build.json");
}

TEST_CASE("AB-items: the output record is read as it is written") {
    const OutputRecord record{{
        {"items/items.item_db.json", {{"game.items", "items/items.json"}, {"game.item.a", "items/a/item.json"}}},
        {"weapons/w/w.model_events.json", {}},
    }};
    const std::string text = OutputRecordText(record);
    CHECK(text == "{\n  \"schema\": \"gyo.asset_build_outputs\",\n  \"version\": 1,\n  \"builds\": [\n    {\n"
                  "      \"source\": \"items/items.item_db.json\",\n      \"outputs\": [\n"
                  "        {\"id\": \"game.items\", \"path\": \"items/items.json\"},\n"
                  "        {\"id\": \"game.item.a\", \"path\": \"items/a/item.json\"}\n      ]\n    },\n    {\n"
                  "      \"source\": \"weapons/w/w.model_events.json\",\n      \"outputs\": []\n    }\n  ]\n}\n");
    const auto read = ParseOutputRecord(text);
    REQUIRE(read.has_value());
    CHECK(*read == record);
    CHECK(read->Find("weapons/w/w.model_events.json") == &read->builds[1]);
    CHECK(read->Find("x.json") == nullptr);
    CHECK(OutputRecordText({}) == "{\n  \"schema\": \"gyo.asset_build_outputs\",\n  \"version\": 1,\n  \"builds\": []\n}\n");
}

TEST_CASE("AB-items: an output record AssetBuilder does not read is refused, naming the record") {
    const std::string text = OutputRecordText({{{"a.json", {{"game.a", "a/a.json"}}}}});
    const auto refused = [&](const std::string_view from, const std::string_view to) {
        const auto record = ParseOutputRecord(Replaced(text, from, to));
        REQUIRE_FALSE(record.has_value());
        CHECK(record.error().code == ErrorCode::InvalidManifest);
        CHECK(record.error().detail.find("asset_build.outputs.json: ") == 0);
        return record.error().detail.substr(std::string_view("asset_build.outputs.json: ").size());
    };
    CHECK(refused("\"gyo.asset_build_outputs\"", "\"gyo.asset_build\"").find("schema") == 0);
    CHECK(refused("\"version\": 1", "\"version\": 2") == "version");
    CHECK(refused("\"builds\": [", "\"x\": 1, \"builds\": [") == "x");
    CHECK(refused("\"source\": \"a.json\"", "\"source\": \"/a.json\"").find("builds[0].source") == 0);
    CHECK(refused("\"id\": \"game.a\"", "\"id\": \"Game.A\"").find("builds[0].outputs[0].id") == 0);
    CHECK(refused("\"path\": \"a/a.json\"", "\"path\": \"../a.json\"").find("builds[0].outputs[0].path") == 0);
    CHECK(refused("\"path\": \"a/a.json\"}", "\"path\": \"a/a.json\", \"x\": 1}") == "builds[0].outputs[0].x");
    CHECK(refused("{\n      \"source\"", "{\"source\": \"a.json\", \"outputs\": []},\n    {\n      \"source\"")
              .find("builds[1].source") == 0);
    CHECK(ParseOutputRecord("{").error().code == ErrorCode::InvalidManifest);
}
