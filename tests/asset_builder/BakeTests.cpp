// asset.bake (tools/asset_builder/include/asset_builder/Bake.hpp): bake.json's command is run in a build directory the
// test makes, the build being the probe (BakeProbe.cpp), which writes the report it is given.
#include "asset_builder/Bake.hpp"
#include "asset_builder/Operations.hpp"

#include "TestSupport.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <filesystem>
#include <string>
#include <vector>

using namespace asset_builder;
using namespace asset_builder_tests;

namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

constexpr std::string_view kReport = R"({"version": 1, "product": "sample", "succeeded": true, "entries": [
  {"path": "shaders/tint.hlsl", "ids": ["sample.shader.tint"], "result": "processed", "processor": "gpu.shader", "cached": false},
  {"path": "shaders/bloom.hlsl", "ids": ["sample.shader.bloom"], "result": "cached", "processor": "gpu.shader", "cached": true},
  {"path": "ui/title.png", "ids": ["sample.image.title", "sample.image.title_alt"], "result": "kept", "processor": "tex", "cached": true},
  {"path": "a.txt", "ids": ["sample.a"], "result": "copied", "processor": null},
  {"path": "b.txt", "ids": ["sample.b"], "result": "copied", "processor": null}],
 "failure": null}
)";

constexpr std::string_view kFailedReport = R"({"version": 1, "product": "sample", "succeeded": false, "entries": [],
 "failure": {"path": "shaders/tint.hlsl", "ids": ["sample.shader.tint"], "processor": "gpu.shader",
             "problem": "failed with exit status 3", "log": "tint.hlsl(4): error: missing ;\n"}}
)";

struct Fixture final {
    std::filesystem::path build;
    std::filesystem::path report;
};

// A build directory whose bake.json runs the probe: it writes the texts, writes report (none when empty) and exits.
Fixture BuildDirectory(const std::string& name, const std::string_view report, const int exit,
                       const std::vector<std::string>& lines = {}) {
    Fixture fixture;
    fixture.build = WorkDirectory("bake-" + name);
    const auto folder = fixture.build / "content" / "sample";
    // Not beside bake.json: bake reads the report where bake.json says the assembly writes it.
    fixture.report = fixture.build / "reports" / "sample.json";
    std::filesystem::create_directories(fixture.report.parent_path());
    std::string given = "-";
    if (!report.empty()) {
        WriteText(fixture.build / "given-report.json", std::string(report));
        given = Utf8(fixture.build / "given-report.json");
    }
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    writer.Key("version");
    writer.Int(1);
    writer.Key("product");
    writer.String("sample");
    writer.Key("command");
    writer.BeginArray();
    for (const std::string& part : std::vector<std::string>{GYO_ASSET_BUILDER_BAKE_PROBE, Utf8(fixture.report), given,
                                                            std::to_string(exit)}) {
        writer.String(part);
    }
    for (const std::string& line : lines) writer.String(line);
    writer.EndArray();
    writer.Key("report");
    writer.String(Utf8(fixture.report));
    writer.EndObject();
    REQUIRE(writer.Finish().has_value());
    WriteText(folder / "bake.json", text);
    return fixture;
}

BakeRequest RequestFor(const Fixture& fixture) { return {.buildDirectory = Utf8(fixture.build), .product = "sample"}; }

Error Refused(const BakeRequest& request) {
    auto baked = Bake(request);
    REQUIRE_FALSE(baked.has_value());
    return std::move(baked).error();
}

} // namespace

TEST_CASE("[ab-bake] bake runs bake.json's command and reads what became of each file from the report") {
    const Fixture fixture = BuildDirectory("ok", kReport, 0, {"building;", "assembling;"});
    auto baked = Bake(RequestFor(fixture));
    REQUIRE_MESSAGE(baked.has_value(), (baked ? "" : Base::Describe(baked.error())));
    CHECK(baked->product == "sample");
    REQUIRE(baked->entries.size() == 5);
    CHECK(baked->entries[0].path == "shaders/tint.hlsl");
    CHECK(baked->entries[0].result == BakeResult::Processed);
    CHECK(baked->entries[1].result == BakeResult::Cached);
    CHECK(baked->entries[2].result == BakeResult::Kept);
    CHECK(baked->entries[3].result == BakeResult::Copied);
    CHECK(baked->entries[0].cached == false);
    CHECK(baked->entries[2].ids == std::vector<std::string>{"sample.image.title", "sample.image.title_alt"});
    CHECK(baked->entries[2].cached == true);
    CHECK_FALSE(baked->entries[3].processor);
    CHECK_FALSE(baked->entries[3].cached);
    CHECK(baked->output == "building;assembling;");
}

TEST_CASE("[ab-bake-failed] bake fails with the file, ids, processor and output the report names") {
    const Fixture fixture = BuildDirectory("failed", kFailedReport, 1, {"FAILED: gyo_sample--content"});
    const Error error = Refused(RequestFor(fixture));
    CHECK(error.code == ErrorCode::BakeFailed);
    CHECK(error.detail ==
          "shaders/tint.hlsl (sample.shader.tint) with gpu.shader: failed with exit status 3\ntint.hlsl(4): error: missing ;\n");
}

TEST_CASE("[ab-bake-no-report] a build that does not reach the assembly fails with its exit and output") {
    SUBCASE("it fails") {
        const Fixture fixture = BuildDirectory("unreached", "", 2, {"processor_tool.cpp:3: error;"});
        const Error error = Refused(RequestFor(fixture));
        CHECK(error.code == ErrorCode::BakeFailed);
        CHECK(error.detail == "the build ended with exit status 2\nprocessor_tool.cpp:3: error;");
    }
    SUBCASE("an earlier run's report does not stand for it") {
        const Fixture fixture = BuildDirectory("stale", "", 2);
        WriteText(fixture.report, std::string(kReport));
        CHECK(Refused(RequestFor(fixture)).code == ErrorCode::BakeFailed);
        CHECK_FALSE(std::filesystem::exists(fixture.report));
    }
    SUBCASE("it ends with 0 and writes none") {
        CHECK(Refused(RequestFor(BuildDirectory("silent", "", 0))).code == ErrorCode::BakeFailed);
    }
}

TEST_CASE("[ab-bake-unread] a report naming a result other than the four is not read") {
    std::string report(kReport);
    const std::string copied = R"("result": "copied")";
    report.replace(report.find(copied), copied.size(), R"("result": "skipped")");
    CHECK(Refused(RequestFor(BuildDirectory("unread", report, 0))).code == ErrorCode::BakeFailed);
}

TEST_CASE("[ab-bake-exit] a report that says it succeeded does not hide a build that failed after it") {
    const Error error = Refused(RequestFor(BuildDirectory("after", kReport, 1)));
    CHECK(error.code == ErrorCode::BakeFailed);
    CHECK(error.detail == "the build ended with exit status 1");
}

TEST_CASE("[ab-bake-config] bake needs a bake.json of the product it reads") {
    const Fixture fixture = BuildDirectory("config", kReport, 0);
    SUBCASE("no such product") {
        BakeRequest request = RequestFor(fixture);
        request.product = "other";
        const Error error = Refused(request);
        CHECK(error.code == ErrorCode::NotConfigured);
        CHECK(error.detail == "no bake.json at " + Utf8(fixture.build) + "/content/other/bake.json");
    }
    SUBCASE("a version it does not read") {
        WriteText(fixture.build / "content/sample/bake.json", R"({"version": 2, "command": ["cmake"]})");
        CHECK(Refused(RequestFor(fixture)).code == ErrorCode::NotConfigured);
    }
    SUBCASE("a command that is not strings") {
        WriteText(fixture.build / "content/sample/bake.json",
                  R"({"version": 1, "command": ["cmake", 2], "report": "report.json"})");
        CHECK(Refused(RequestFor(fixture)).code == ErrorCode::NotConfigured);
    }
    SUBCASE("no report path") {
        WriteText(fixture.build / "content/sample/bake.json", R"({"version": 1, "command": ["cmake"]})");
        CHECK(Refused(RequestFor(fixture)).code == ErrorCode::NotConfigured);
    }
}

TEST_CASE("[ab-bake-product] without a product, bake takes the one the build directory has, and only then") {
    const Fixture fixture = BuildDirectory("product", kReport, 0);
    BakeRequest request = RequestFor(fixture);
    request.product.reset();
    SUBCASE("one product") {
        std::filesystem::create_directories(fixture.build / "content/unconfigured");
        auto baked = Bake(request);
        REQUIRE_MESSAGE(baked.has_value(), (baked ? "" : Base::Describe(baked.error())));
        CHECK(baked->product == "sample");
    }
    SUBCASE("two products") {
        // A bake.json this version reads, so only there being two products refuses it.
        WriteText(fixture.build / "content/another/bake.json",
                  R"({"version": 1, "command": ["cmake"], "report": "report.json"})");
        const Error error = Refused(request);
        CHECK(error.code == ErrorCode::NotConfigured);
        CHECK(error.detail == "products: another, sample");
    }
    SUBCASE("none") {
        request.buildDirectory = Utf8(WorkDirectory("bake-product-none"));
        CHECK(Refused(request).code == ErrorCode::NotConfigured);
    }
}

TEST_CASE("[ab-bake-start] a command that cannot start fails the bake") {
    const Fixture fixture = BuildDirectory("start", kReport, 0);
    WriteText(fixture.build / "content/sample/bake.json",
              R"({"version": 1, "command": ["gyo-asset-builder-no-such-cmake"], "report": "report.json"})");
    CHECK(Refused(RequestFor(fixture)).code == ErrorCode::BakeFailed);
}

TEST_CASE("[ab-ops-bake] asset.bake answers one line a processed, cached or kept file and the copied count") {
    const Fixture fixture = BuildDirectory("ops", kReport, 0, {"built;"});
    const OperationTable table = MakeOperationTable();
    Session session;
    std::string arguments;
    Json::Writer writer(arguments);
    writer.BeginObject();
    writer.Key("build_dir");
    writer.String(Utf8(fixture.build));
    writer.Key("product");
    writer.String("sample");
    writer.EndObject();
    REQUIRE(writer.Finish().has_value());
    auto called = table.CallText(session, "asset.bake", arguments);
    REQUIRE(called.has_value());
    REQUIRE(called->has_value());
    CHECK((*called)->text == "processed shaders/tint.hlsl (sample.shader.tint) with gpu.shader\n"
                             "cached    shaders/bloom.hlsl (sample.shader.bloom)\n"
                             "kept      ui/title.png (sample.image.title, sample.image.title_alt) with tex\n"
                             "copied    2 files without a processor\n");
    const auto data = Json::Parse((*called)->data);
    REQUIRE(data.has_value());
    const auto object = data->Root().AsObject();
    REQUIRE(object.has_value());
    CHECK(object->Find("entries")->AsArray()->Size() == 5);
    CHECK(object->Find("output")->AsString().value() == "built;");
}
