#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstddef>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/asset/AssetStore.hpp"
#include "engine/asset/TextLoader.hpp"
#include "engine/timeline/TimelineCodec.hpp"
#include "engine/timeline/TimelineLoader.hpp"

// The gyo.timeline Data Contract, version 1 (timeline.zh-Hant.md section 3):
// reading, writing, every refusal, the references the loader declares, and the
// loader through the asset store, on documents written here and the example
// contract/shot.json.

using namespace GYO::Engine;
using Timeline::TimelineFileCode;

namespace {

std::string ReadExample() {
    std::ifstream in(std::string(GYO_TIMELINE_CONTRACT_DIR) + "/shot.json", std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// A document of version 1 with the given tracks and markers.
std::string Document(const std::string& tracks, const std::string& markers = "[]", const std::string& more = "") {
    return R"({"schema":"gyo.timeline","version":1,"duration":2.0,"tracks":)" + tracks + R"(,"markers":)" + markers +
           more + "}";
}

std::string Curve(const std::string& type, const std::string& keys) {
    return R"([{"kind":"k","binding":"b","type":")" + type + R"(","keys":)" + keys + "}]";
}

TimelineFileCode CodeOf(const std::string& text) {
    const auto parsed = Timeline::ParseTimeline(text);
    REQUIRE_FALSE(parsed);
    return parsed.error().code;
}

std::string PointerOf(const std::string& text) {
    const auto parsed = Timeline::ParseTimeline(text);
    REQUIRE_FALSE(parsed);
    return parsed.error().detail;
}

// Field by field: every value bit for bit (a round trip keeps -0 and every digit), every key, segment and marker.
bool Same(const float a, const float b) { return std::memcmp(&a, &b, sizeof a) == 0; }
bool Same(const Math::Vec3 a, const Math::Vec3 b) { return Same(a.x, b.x) && Same(a.y, b.y) && Same(a.z, b.z); }
bool Same(const Math::Quaternion a, const Math::Quaternion b) {
    return Same(a.x, b.x) && Same(a.y, b.y) && Same(a.z, b.z) && Same(a.w, b.w);
}
bool Same(const Timeline::Color a, const Timeline::Color b) {
    return Same(a.x, b.x) && Same(a.y, b.y) && Same(a.z, b.z) && Same(a.w, b.w);
}
bool Same(const bool a, const bool b) { return a == b; }
bool Same(const std::string& a, const std::string& b) { return a == b; }
// Structured bindings name every field: a field added to Segment or Marker stops these compiling.
bool Same(const Timeline::Segment& a, const Timeline::Segment& b) {
    const auto& [aStart, aEnd, aAsset, aClip, aOffset, aSpeed, aPayload] = a;
    const auto& [bStart, bEnd, bAsset, bClip, bOffset, bSpeed, bPayload] = b;
    return Same(aStart, bStart) && Same(aEnd, bEnd) && aAsset == bAsset && aClip == bClip && Same(aOffset, bOffset) &&
           Same(aSpeed, bSpeed) && aPayload == bPayload;
}
bool Same(const Timeline::Marker& a, const Timeline::Marker& b) {
    const auto& [aTime, aName, aPayload, aOnSkip] = a;
    const auto& [bTime, bName, bPayload, bOnSkip] = b;
    return Same(aTime, bTime) && aName == bName && aPayload == bPayload && aOnSkip == bOnSkip;
}
template <class T>
bool SameList(const std::vector<T>& a, const std::vector<T>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!Same(a[i], b[i])) return false;
    }
    return true;
}
template <class T>
bool SameKeys(const Timeline::CurveKeys<T>& a, const Timeline::CurveKeys<T>& b) {
    if (a.times.size() != b.times.size() || a.interps != b.interps) return false;
    for (std::size_t i = 0; i < a.times.size(); ++i) {
        if (!Same(a.times[i], b.times[i]) || !Same(a.values[i], b.values[i])) return false;
    }
    return true;
}
bool SameData(const Timeline::TimelineData& a, const Timeline::TimelineData& b) {
    if (!Same(a.duration, b.duration) || a.wrap != b.wrap || !SameList(a.markers, b.markers) || a.tracks.size() != b.tracks.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.tracks.size(); ++i) {
        const Timeline::Track& x = a.tracks[i];
        const Timeline::Track& y = b.tracks[i];
        if (x.kind != y.kind || x.binding != y.binding || x.body.index() != y.body.index()) return false;
        if (const auto* segments = std::get_if<Timeline::Segments>(&x.body)) {
            if (!SameList(*segments, std::get<Timeline::Segments>(y.body))) return false;
            continue;
        }
        const auto& cx = std::get<Timeline::CurveValues>(x.body);
        const auto& cy = std::get<Timeline::CurveValues>(y.body);
        if (cx.index() != cy.index()) return false;
        const bool same = std::visit(
            [&](const auto& keys) { return SameKeys(keys, std::get<std::decay_t<decltype(keys)>>(cy)); }, cx);
        if (!same) return false;
    }
    return true;
}

class InlineExecutor final : public Asset::AssetExecutor {
public:
    void Submit(Job job) override {
        queue_.push_back(std::move(job));
        if (running_) return;
        running_ = true;
        while (!queue_.empty()) {
            Job next = std::move(queue_.front());
            queue_.pop_front();
            next();
        }
        running_ = false;
    }

private:
    std::deque<Job> queue_;
    bool running_ = false;
};

// Runs jobs one at a time, when told.
class QueuedExecutor final : public Asset::AssetExecutor {
public:
    void Submit(Job job) override { queue_.push_back(std::move(job)); }

    bool RunNext() {
        if (queue_.empty()) return false;
        Job next = std::move(queue_.front());
        queue_.pop_front();
        next();
        return true;
    }

private:
    std::deque<Job> queue_;
};

std::span<const std::byte> BytesOf(const std::string& text) { return std::as_bytes(std::span(text.data(), text.size())); }

// A content root of its own under the build directory, with these files (path, bytes).
std::string ContentRoot(const std::string& name, const std::vector<std::pair<std::string, std::string>>& files) {
    const std::filesystem::path root = std::filesystem::path(GYO_TIMELINE_TEST_BINARY_DIR) / "store" / name;
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    for (const auto& [path, bytes] : files) {
        std::ofstream out(root / path, std::ios::binary | std::ios::trunc);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }
    return root.string();
}

Asset::CatalogEntry Entry(const std::string& id, const std::string& type, const std::string& path) {
    Asset::CatalogEntry entry;
    entry.id = Asset::AssetId(id);
    entry.type = type;
    entry.path = path;
    return entry;
}

} // namespace

TEST_CASE("Timeline contract reads the example with every field and default") {
    const auto parsed = Timeline::ParseTimeline(ReadExample());
    REQUIRE(parsed);
    const Timeline::TimelineData& data = parsed->Data();
    CHECK(data.duration == 6.0F);
    CHECK(data.wrap == Timeline::Wrap::Clamp);
    REQUIRE(data.tracks.size() == 4);
    CHECK(data.tracks[0].kind == "transform.translation");
    CHECK(data.tracks[0].binding == "shot_camera");
    const auto& path = std::get<Timeline::CurveKeys<Math::Vec3>>(std::get<Timeline::CurveValues>(data.tracks[0].body));
    REQUIRE(path.times.size() == 3);
    CHECK(path.values[1].y == 4.0F);
    CHECK(path.interps[0] == Timeline::Interp::Smooth);
    // A key without "interp": Linear for a number, Step for a Bool.
    CHECK(path.interps[2] == Timeline::Interp::Linear);
    const auto& active = std::get<Timeline::CurveKeys<bool>>(std::get<Timeline::CurveValues>(data.tracks[1].body));
    CHECK(active.interps[0] == Timeline::Interp::Step);
    const auto& segments = std::get<Timeline::Segments>(data.tracks[3].body);
    REQUIRE(segments.size() == 1);
    CHECK(segments[0].asset == "sounds.wind");
    CHECK(segments[0].clip.empty());
    CHECK(segments[0].payload.empty());
    CHECK(segments[0].offset == 0.0F);
    CHECK(segments[0].speed == 1.0F);
    REQUIRE(data.markers.size() == 2);
    CHECK(data.markers[0].payload.empty());
    CHECK_FALSE(data.markers[0].onSkip);
    CHECK(data.markers[1].name == "done");
    CHECK(data.markers[1].payload == "next");
    CHECK(data.markers[1].onSkip);
}

TEST_CASE("Timeline contract writes a document that reads back to the same timeline, and the same text again") {
    const auto first = Timeline::ParseTimeline(ReadExample());
    REQUIRE(first);
    const auto written = Timeline::SerializeTimeline(*first);
    REQUIRE(written);
    const auto second = Timeline::ParseTimeline(*written);
    REQUIRE(second);
    const auto again = Timeline::SerializeTimeline(*second);
    REQUIRE(again);
    CHECK(*again == *written);
    CHECK_MESSAGE(SameData(first->Data(), second->Data()), "[tc-round-trip] the read-back timeline differs");
    CHECK(written->back() == '\n');
    const auto& a = first->Data();
    const auto& b = second->Data();
    CHECK(a.duration == b.duration);
    REQUIRE(a.tracks.size() == b.tracks.size());
    for (std::size_t i = 0; i < a.tracks.size(); ++i) {
        CAPTURE(i);
        CHECK(a.tracks[i].kind == b.tracks[i].kind);
        CHECK(a.tracks[i].body.index() == b.tracks[i].body.index());
    }
    CHECK(std::get<Timeline::CurveKeys<Math::Vec3>>(std::get<Timeline::CurveValues>(b.tracks[0].body)).values[2].z ==
          0.0F);
    CHECK(b.markers[1].onSkip);
    // Every value type and a loop, with numbers that need all their digits.
    const std::string every = Document(
        R"([{"kind":"f","binding":"b","type":"float","keys":[{"t":0.1,"value":0.30000001192092896,"interp":"smooth"}]},)"
        R"({"kind":"q","binding":"b","type":"quat","keys":[{"t":0,"value":[0,0.70710677,0,0.70710677]}]},)"
        R"({"kind":"c","binding":"b","type":"color","keys":[{"t":0,"value":[1,0.5,0.25,1]}]},)"
        R"({"kind":"s","binding":"b","type":"string","keys":[{"t":0,"value":"line.one"}]},)"
        R"({"kind":"g","binding":"b","segments":[{"start":0,"end":1,"asset":"a","clip":"walk","payload":"Hip","offset":0.25,"speed":-1}]}])",
        "[]", R"(,"wrap":"loop")");
    const auto parsed = Timeline::ParseTimeline(every);
    REQUIRE(parsed);
    const auto text = Timeline::SerializeTimeline(*parsed);
    REQUIRE(text);
    const auto back = Timeline::ParseTimeline(*text);
    REQUIRE(back);
    CHECK(back->WrapMode() == Timeline::Wrap::Loop);
    CHECK(std::get<Timeline::CurveKeys<float>>(std::get<Timeline::CurveValues>(back->Data().tracks[0].body)).values[0] ==
          std::get<Timeline::CurveKeys<float>>(std::get<Timeline::CurveValues>(parsed->Data().tracks[0].body)).values[0]);
    CHECK(std::get<Timeline::Segments>(back->Data().tracks[4].body)[0].speed == -1.0F);
    CHECK_MESSAGE(SameData(parsed->Data(), back->Data()), "[tc-round-trip] every type");
    CHECK(std::get<Timeline::Segments>(back->Data().tracks[4].body)[0].payload == "Hip");
}

TEST_CASE("Timeline contract refuses text that is not JSON, and another schema or version") {
    CHECK(CodeOf("{") == TimelineFileCode::BadJson);
    CHECK(CodeOf(R"({"schema":"gyo.ui","version":1,"duration":1,"tracks":[]})") == TimelineFileCode::BadVersion);
    CHECK(CodeOf(R"({"schema":"gyo.timeline","version":2,"duration":1,"tracks":[]})") == TimelineFileCode::BadVersion);
    CHECK(CodeOf(R"({"schema":"gyo.timeline","version":1.5,"duration":1,"tracks":[]})") ==
          TimelineFileCode::BadVersion);
    CHECK(Timeline::ParseTimeline(R"({"schema":"gyo.timeline","version":1,"duration":1,"tracks":[]})"));
}

TEST_CASE("Timeline contract refuses a missing, unknown or wrongly typed field, naming it by pointer") {
    CHECK(PointerOf(R"({"schema":"gyo.timeline","version":1,"tracks":[]})") == "/duration");
    CHECK(PointerOf(Document("[]", "[]", R"(,"extra":1)")) == "/extra");
    CHECK(PointerOf(Document(R"([{"kind":"k","binding":"b","type":"float","keys":[{"t":0,"value":1,"ease":"in"}]}])")) ==
          "/tracks/0/keys/0/ease");
    CHECK(PointerOf(Document(Curve("vec3", R"([{"t":0,"value":[1,2]}])"))) == "/tracks/0/keys/0/value");
    CHECK(PointerOf(Document(Curve("float", R"([{"t":"0","value":1}])"))) == "/tracks/0/keys/0/t");
    CHECK(PointerOf(Document(Curve("bool", R"([{"t":0,"value":1}])"))) == "/tracks/0/keys/0/value");
    CHECK(PointerOf(Document(Curve("number", R"([{"t":0,"value":1}])"))) == "/tracks/0/type");
    CHECK(PointerOf(Document(Curve("float", R"([{"t":0,"value":1,"interp":"cubic"}])"))) == "/tracks/0/keys/0/interp");
    CHECK(PointerOf(Document("[]", "[]", R"(,"wrap":"pingpong")")) == "/wrap");
    // A track is a curve or segments, never both.
    CHECK(PointerOf(Document(R"([{"kind":"k","binding":"b","type":"float","keys":[],"segments":[]}])")) ==
          "/tracks/0/segments");
    CHECK(PointerOf(Document(R"([{"kind":"k","binding":"b","segments":[{"start":0,"end":1}]}])")) ==
          "/tracks/0/segments/0/asset");
    CHECK(PointerOf(Document("[]", R"([{"t":0,"name":"m","on_skip":"yes"}])")) == "/markers/0/on_skip");
    CHECK(CodeOf(Document("[]", "[]", R"(,"extra":1)")) == TimelineFileCode::BadField);
}

TEST_CASE("Timeline contract refuses a timeline Validate refuses, with Validate's code in the detail") {
    const auto parsed = Timeline::ParseTimeline(Document(Curve("float", R"([{"t":1,"value":0},{"t":0.5,"value":1}])")));
    REQUIRE_FALSE(parsed);
    CHECK(parsed.error().code == TimelineFileCode::BadTimeline);
    CHECK(parsed.error().detail.find("BadKeys") == 0);
    CHECK(CodeOf(Document(Curve("bool", R"([{"t":0,"value":true,"interp":"linear"}])"))) ==
          TimelineFileCode::BadTimeline);
    CHECK(CodeOf(Document("[]", R"([{"t":3,"name":"late"}])")) == TimelineFileCode::BadTimeline);
}

TEST_CASE("Timeline contract does not write a text field that is not UTF-8") {
    Timeline::TimelineData data;
    data.duration = 1.0F;
    Timeline::CurveKeys<std::string> keys;
    keys.times = {0.0F};
    keys.values = {std::string("\xff")};
    keys.interps = {Timeline::Interp::Step};
    data.tracks.push_back(Timeline::Track{"k", "b", Timeline::CurveValues{keys}});
    auto made = Timeline::Timeline::Make(std::move(data));
    REQUIRE(made);
    const auto written = Timeline::SerializeTimeline(*made);
    REQUIRE_FALSE(written);
    CHECK(written.error().code == TimelineFileCode::BadField);
}

TEST_CASE("TimelineLoader through the asset store: the example loads, a broken file fails with its code") {
    InlineExecutor executor;
    Asset::AssetStoreOptions options;
    options.contentRoot = GYO_TIMELINE_CONTRACT_DIR;
    Asset::CatalogEntry shot;
    shot.id = Asset::AssetId("game.shot");
    shot.type = "timeline";
    shot.path = "shot.json";
    Asset::CatalogEntry broken = shot;
    broken.id = Asset::AssetId("game.broken");
    broken.path = "broken.json";
    const std::vector<Asset::CatalogEntry> entries{shot, broken};
    Asset::AssetStore store(entries, options, &executor);
    REQUIRE(store.Loaders().Register<Timeline::TimelineLoader>().has_value());
    const auto loaded = store.Read(store.Request<Timeline::Timeline>(Asset::AssetId("game.shot")));
    REQUIRE(loaded != nullptr);
    CHECK(loaded->Duration() == 6.0F);
    CHECK(loaded->MarkerTimes().size() == 2);
    CHECK(store.Read(store.Request<Timeline::Timeline>(Asset::AssetId("game.broken"))) == nullptr);
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    const Asset::AssetRecord* const record = snapshot.Find(Asset::AssetId("game.broken"));
    REQUIRE(record != nullptr);
    REQUIRE(record->failure.has_value());
    CHECK(record->failure->code == Asset::AssetLoadFailureCode::LoaderFailed);
    CHECK(record->failure->detail.find("BadVersion") != std::string::npos);
}

TEST_CASE("TimelineLoader declares each segment's asset once, untyped, in track and segment order; curves and markers "
          "declare none") {
    const Timeline::TimelineLoader loader;
    const std::string segments = Document(
        R"([{"kind":"k","binding":"b","type":"float","keys":[{"t":0,"value":1}]},)"
        R"({"kind":"sound","binding":"a","segments":[{"start":0,"end":1,"asset":"s.a"},)"
        R"({"start":1,"end":2,"asset":"s.b"},{"start":1.5,"end":2,"asset":"s.a"}]},)"
        R"({"kind":"model.node","binding":"m","segments":[{"start":0,"end":2,"asset":"s.c"},)"
        R"({"start":0,"end":1,"asset":"s.b"}]}])",
        R"([{"t":0,"name":"m"}])");
    Asset::LoadContext context(Asset::AssetId("game.cut"), "timelines/cut.json", std::size_t{1} << 20);
    REQUIRE(loader.Load(BytesOf(segments), Timeline::TimelineSettings{}, context));
    std::vector<std::string> ids;
    for (const Asset::DeclaredReference& reference : context.References()) {
        CHECK(reference.kind == Asset::ReferenceKind::Id);
        CHECK(reference.typeName.empty());
        CHECK_FALSE(reference.failure.has_value());
        ids.push_back(reference.id.Text());
    }
    CHECK_MESSAGE((ids == std::vector<std::string>{"s.a", "s.b", "s.c"}),
                  "[tl-loader-no-references] [tl-loader-first-segment-only] [tl-loader-duplicates] the declared "
                  "segment assets are not each id once, in track and segment order");

    Asset::LoadContext none(Asset::AssetId("game.curves"), "timelines/curves.json", std::size_t{1} << 20);
    REQUIRE(loader.Load(BytesOf(Document(Curve("float", R"([{"t":0,"value":1}])"), R"([{"t":0,"name":"m"}])")),
                        Timeline::TimelineSettings{}, none));
    CHECK(none.References().empty());
}

TEST_CASE("TimelineLoader through the asset store: the timeline is complete with its dependencies only once its "
          "segments' assets are loaded") {
    const std::string cut = Document(R"([{"kind":"sound","binding":"a","segments":[{"start":0,"end":1,"asset":"s.a"},)"
                                     R"({"start":1,"end":2,"asset":"s.b"}]}])");
    Asset::AssetStoreOptions options;
    options.contentRoot = ContentRoot("segments", {{"cut.json", cut}, {"a.txt", "a"}, {"b.txt", "b"}});
    const std::vector<Asset::CatalogEntry> entries{Entry("game.cut", "timeline", "cut.json"),
                                                   Entry("s.a", "text", "a.txt"), Entry("s.b", "text", "b.txt")};
    QueuedExecutor executor;
    Asset::AssetStore store(entries, options, &executor);
    REQUIRE(store.Loaders().Register<Timeline::TimelineLoader>().has_value());
    REQUIRE(store.Loaders().Register<Asset::TextLoader>().has_value());
    const Asset::Handle<Timeline::Timeline> handle = store.Request<Timeline::Timeline>(Asset::AssetId("game.cut"));
    REQUIRE(executor.RunNext());
    CHECK(store.Read(handle) != nullptr);
    CHECK_MESSAGE(store.Snapshot().WithDependencies(Asset::AssetId("game.cut")).state ==
                      Asset::DependencyState::Incomplete,
                  "[tl-loader-no-references] the timeline was complete before its segments' assets loaded");
    REQUIRE(executor.RunNext());
    CHECK(store.Snapshot().WithDependencies(Asset::AssetId("game.cut")).state == Asset::DependencyState::Incomplete);
    REQUIRE(executor.RunNext());
    CHECK_FALSE(executor.RunNext());
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    const Asset::DependencyStatus status = snapshot.WithDependencies(Asset::AssetId("game.cut"));
    CHECK(status.state == Asset::DependencyState::Complete);
    std::vector<std::string> ids;
    for (const Asset::AssetId& id : status.ids) ids.push_back(id.Text());
    CHECK(ids == std::vector<std::string>{"game.cut", "s.a", "s.b"});
    // Whoever plays a segment reads what it names by its own type.
    const Asset::AssetRecord* const a = snapshot.Find(Asset::AssetId("s.a"));
    REQUIRE(a != nullptr);
    REQUIRE(a->Value<Asset::Text>() != nullptr);
}

TEST_CASE("TimelineLoader through the asset store: a segment naming an id the catalog lacks: the timeline Loaded, its "
          "dependencies failed with it as parent") {
    const std::string cut = Document(R"([{"kind":"sound","binding":"a","segments":[{"start":0,"end":1,"asset":"s.a"},)"
                                     R"({"start":1,"end":2,"asset":"s.missing"}]}])");
    Asset::AssetStoreOptions options;
    options.contentRoot = ContentRoot("missing", {{"cut.json", cut}, {"a.txt", "a"}});
    const std::vector<Asset::CatalogEntry> entries{Entry("game.cut", "timeline", "cut.json"),
                                                   Entry("s.a", "text", "a.txt")};
    InlineExecutor executor;
    Asset::AssetStore store(entries, options, &executor);
    REQUIRE(store.Loaders().Register<Timeline::TimelineLoader>().has_value());
    REQUIRE(store.Loaders().Register<Asset::TextLoader>().has_value());
    const Asset::Handle<Timeline::Timeline> handle = store.Request<Timeline::Timeline>(Asset::AssetId("game.cut"));
    CHECK(store.Read(handle) != nullptr);
    const Asset::DependencyStatus status = store.Snapshot().WithDependencies(Asset::AssetId("game.cut"));
    CHECK(status.state == Asset::DependencyState::Failed);
    REQUIRE(status.failures.size() == 1);
    CHECK(status.failures[0] == Asset::DependencyFailure{Asset::AssetId("game.cut"), Asset::AssetId("s.missing"), "",
                                                         Asset::AssetLoadFailureCode::UnknownId});
}
