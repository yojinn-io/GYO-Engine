// AssetBuilder's operations (tools/asset_builder/include/asset_builder/Operations.hpp): a call through the table does
// what the function does, its failures are the function's errors, check out of date is data, and every
// operation's arguments have a JSON Schema.
#include "TestSupport.hpp"

#include "asset_builder/Operations.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/Schema.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using namespace asset_builder;
using namespace asset_builder_tests;

namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;

std::string Quoted(const std::string_view text) {
    std::string out;
    Json::Writer writer(out);
    writer.String(text);
    REQUIRE(writer.Finish().has_value());
    return out;
}

Result<Shell::Reply> Call(const std::string_view name, const std::string& arguments) {
    const OperationTable table = MakeOperationTable();
    Session session;
    auto called = table.CallText(session, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    return std::move(called).value();
}

// A content root with an empty catalog and one build of a document with no clips and no sounds.
std::filesystem::path Content(const std::string& name) {
    const auto root = WorkDirectory("operations-" + name);
    WriteContent(root, {{"asset_catalog.json", "{\"version\": 1, \"assets\": []}\n"}});
    WriteText(root / "asset_build.json", R"({"schema": "gyo.asset_build", "version": 1, "builds": [
  {"source": "e.model_events.json",
   "outputs": {"anim_events": {"id": "game.anim_events.e", "path": "e.anim_events.json", "format": "gyo.anim_events", "version": 2},
               "event_sounds": {"id": "game.event_sounds.e", "path": "e.event_sounds.json", "format": "gyo.event_sounds", "version": 2}},
   "params": {"sound_settings": "sfx.json"}}]}
)");
    WriteText(root / "e.model_events.json", R"({"schema": "gyo.model_events", "version": 1, "clips": [], "sounds": {}})");
    WriteText(root / "sfx.json", R"({"groups": {}})");
    WriteText(root / "inbox/notes.txt", "notes\n");
    return root;
}

} // namespace

TEST_CASE("[ab-ops-import] asset.import imports, and says what it did as text and data") {
    const auto root = Content("import");
    const auto reply = Call("asset.import", "{\"content\":" + Quoted(Utf8(root)) + ",\"file\":" +
                                                Quoted(Utf8(root / "inbox/notes.txt")) +
                                                ",\"path\":\"notes.txt\",\"id\":\"game.text.notes\",\"type\":\"text\"}");
    REQUIRE(reply.has_value());
    CHECK(reply->text.find("added game.text.notes in asset_catalog.json") != std::string::npos);
    const auto data = Json::Parse(reply->data);
    REQUIRE(data.has_value());
    CHECK(*data->Root().AsObject()->Find("copied")->AsBool());
    CHECK(ReadText(root / "notes.txt") == "notes\n");

    const auto refused = Call("asset.import", "{\"content\":" + Quoted(Utf8(root)) + ",\"file\":" +
                                                  Quoted(Utf8(root / "inbox/notes.txt")) +
                                                  ",\"path\":\"notes.txt\",\"id\":\"game.text.notes\",\"type\":\"sound\"}");
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidRegistration);
}

TEST_CASE("[ab-ops-import-refs] asset.import says which referenced files came along and which did not") {
    const auto root = Content("import-refs");
    WriteBytes(root / "inbox" / "bar.fbx", ReadBytes(kModelFixture));
    const auto request = "{\"content\":" + Quoted(Utf8(root)) + ",\"file\":" + Quoted(Utf8(root / "inbox/bar.fbx")) +
                         ",\"path\":\"models/bar.fbx\",\"id\":\"game.model.bar\",\"type\":\"model\"}";
    const auto missing = Call("asset.import", request);
    REQUIRE(missing.has_value());
    CHECK(missing->text.find("not imported: textures/paint.png: no file at ") != std::string::npos);
    const auto missingData = Json::Parse(missing->data);
    REQUIRE(missingData.has_value());
    const auto unresolved = missingData->Root().AsObject()->Find("unresolved")->AsArray();
    REQUIRE(unresolved->Size() == 1);
    CHECK(*(*unresolved->begin()).AsObject()->Find("written")->AsString() == "textures/paint.png");

    WriteBytes(root / "inbox" / "textures" / "paint.png", std::vector<std::byte>{std::byte{1}});
    const auto found = Call("asset.import", request);
    REQUIRE(found.has_value());
    CHECK(found->text.find("added game.model.bar.textures.paint (image) at models/textures/paint.png, copied") !=
          std::string::npos);
    const auto foundData = Json::Parse(found->data);
    REQUIRE(foundData.has_value());
    const auto references = foundData->Root().AsObject()->Find("references")->AsArray();
    REQUIRE(references->Size() == 1);
    CHECK(*(*references->begin()).AsObject()->Find("id")->AsString() == "game.model.bar.textures.paint");
    CHECK(foundData->Root().AsObject()->Find("unresolved")->AsArray()->Size() == 0);
}

TEST_CASE("[ab-ops-check] asset.check answers up to date, or what a build would change") {
    const auto root = Content("check");
    const std::string arguments = "{\"content\":" + Quoted(Utf8(root)) + "}";
    const auto stale = Call("asset.check", arguments);
    REQUIRE(stale.has_value());
    CHECK(stale->text == "missing e.anim_events.json\nmissing e.event_sounds.json\n"
                         "unregistered game.anim_events.e\nunregistered game.event_sounds.e\n"
                         "record asset_build.outputs.json is not what a build writes\n");
    CHECK(stale->data == R"({"up_to_date":false,"missing":["e.anim_events.json","e.event_sounds.json"],"different":[],)"
                         R"("unregistered":["game.anim_events.e","game.event_sounds.e"],"stale":[],"stale_entries":[],"record_outdated":true})");
    const auto built = Call("asset.build", arguments);
    REQUIRE(built.has_value());
    CHECK(built->text == "wrote e.anim_events.json\nwrote e.event_sounds.json\nwrote asset_catalog.json\n"
                         "wrote asset_build.outputs.json\nregistered game.anim_events.e\nregistered game.event_sounds.e\n");
    const auto clean = Call("asset.check", arguments);
    REQUIRE(clean.has_value());
    CHECK(clean->text == "up to date\n");
    CHECK(clean->data == R"({"up_to_date":true,"missing":[],"different":[],"unregistered":[],"stale":[],"stale_entries":[],"record_outdated":false})");

    const auto missing = Call("asset.check", "{\"content\":" + Quoted(Utf8(root / "nothing")) + "}");
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().code == ErrorCode::ReadFailed);
    const auto unknown = Call("asset.build", "{\"content\":" + Quoted(Utf8(root)) + ",\"source\":\"x.json\"}");
    REQUIRE_FALSE(unknown.has_value());
    CHECK(unknown.error().code == ErrorCode::InvalidManifest);
}

TEST_CASE("[ab-ops-schema] every operation's arguments have a JSON Schema that reads back") {
    const OperationTable table = MakeOperationTable();
    CHECK(table.Infos().size() == 4);
    for (const Shell::OperationInfo& info : table.Infos()) {
        CAPTURE(info.name);
        CHECK(info.name.rfind("asset.", 0) == 0);
        const auto schema = Shell::InputSchema(info);
        REQUIRE(schema.has_value());
        CHECK(Json::Parse(*schema).has_value());
    }
    for (const std::string_view command : {"import", "build", "check", "bake"}) {
        REQUIRE(table.Find(OperationForCommand(command)) != nullptr);
    }
    CHECK(OperationForCommand("bake-all").empty());
}
