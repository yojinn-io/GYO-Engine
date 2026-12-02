// Watching the content and the World side of reloads (render-pipeline declaration section 20, judgements W1 to W5;
// AS-15, asset.zh-Hant.md section 8). Waiting for a file system event is a loop over frames until it has come, with
// no sleep, given up after 20 s with a "[waited]" failure naming what did not come. Where the test decides what
// changed, the change comes from an author's source (AssetWatchOptions::source, Q-B3-5), the public way in.
#include "WorldAssetSupport.hpp"

#include "engine/os/FileWatch.hpp"
#include "engine/os/Files.hpp"
#include "engine/world_asset/AssetModified.hpp"
#include "engine/world_asset/AssetWatch.hpp"

#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

using namespace WorldAssetTest;

namespace {

// What a World's reader of AssetModified got (the author's Resource; not hashed).
struct Received {
    std::vector<std::string> ids;
};
inline void HashValue(K::Hasher&, const Received&) {}

K::SystemResult Receive(K::MessageReader<WA::AssetModified> reader, K::ResMut<Received> received) {
    for (const WA::AssetModified* message : reader.Read()) received->ids.push_back(message->id.Text());
    return {};
}

// A reader run once, before the reloads, in a schedule no frame runs: its cursor (made at its first run) stays
// there, so the records written later are kept for World::Summary.
K::SystemResult KeepRecords(K::MessageReader<WA::AssetModified> reader) {
    (void)reader;
    return {};
}

O::WorldDescription ReceivingWorld(std::string name, const bool keepRecords = false) {
    O::WorldDescription world = AuthorWorld(std::move(name), [keepRecords](O::WorldSetup& s) {
        K::Registrar& r = s.Registrar();
        r.Resource<Received>({.name = "Received"});
        r.AddSystem<&Receive>(InMain("Receive", O::DefaultSchedules::update));
        if (keepRecords) {
            r.Schedule(Once("Keep"));
            r.AddSystem<&KeepRecords>(At("KeepRecords", "Keep", "S"));
        }
    });
    world.prepare.push_back([](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        w.SetResource(Received{});
        return {};
    });
    return world;
}

std::vector<std::string>& ReceivedOf(O::Product& product, std::string_view world) {
    Received* received = WorldOf(product, world).ResourceMut<Received>();
    REQUIRE(received != nullptr);
    return received->ids;
}

// An author's source of changes: what the test queues, one drain per call (nothing queued: an empty drain).
class TestSource final {
public:
    void Queue(GYO::Engine::OS::FileWatchDrain drain) {
        const std::lock_guard guard(state_->mutex);
        state_->queued.push_back(std::move(drain));
    }
    void Changed(std::vector<std::string> paths) {
        GYO::Engine::OS::FileWatchDrain drain;
        for (std::string& path : paths) drain.changes.push_back({std::move(path), GYO::Engine::OS::FileChangeKind::Changed});
        Queue(std::move(drain));
    }
    [[nodiscard]] int Calls() const {
        const std::lock_guard guard(state_->mutex);
        return state_->calls;
    }
    [[nodiscard]] WA::AssetWatchOptions Options() const {
        WA::AssetWatchOptions options;
        options.enabled = true;
        options.source = [state = state_] {
            const std::lock_guard guard(state->mutex);
            ++state->calls;
            if (state->queued.empty()) return GYO::Engine::OS::FileWatchDrain{};
            GYO::Engine::OS::FileWatchDrain drain = std::move(state->queued.front());
            state->queued.pop_front();
            return drain;
        };
        return options;
    }

private:
    struct State {
        mutable std::mutex mutex;
        std::deque<GYO::Engine::OS::FileWatchDrain> queued;
        int calls = 0;
    };
    std::shared_ptr<State> state_ = std::make_shared<State>();
};

const WA::AssetWatchDiagnostics& WatchOf(O::Product& product) {
    const auto* diagnostics = std::as_const(product.Buffer()).Find<WA::AssetWatchDiagnostics>();
    REQUIRE(diagnostics != nullptr);
    return *diagnostics;
}

std::string TextOf(const WA::AssetView& view, const TextHandle& handle) {
    const Text* text = view.Get(handle);
    return text != nullptr ? text->Bytes() : std::string("<none>");
}

// The assembler's way (asset processing declaration 4.5): a sibling file, then one rename over the old one. Its
// modification time is moved a few seconds on, so the store's stamp sees a change even where the file system's clock
// is coarse and the size is the same.
void ReplaceFile(const Content& content, const std::string& path, const std::string& bytes) {
    content.WriteFile(path + ".tmp", bytes);
    const std::string root = content.Root();
    const std::filesystem::path temporary = std::filesystem::path(root) / (path + ".tmp");
    std::filesystem::last_write_time(temporary, std::filesystem::last_write_time(temporary) + std::chrono::seconds{5});
    REQUIRE(GYO::Engine::OS::Files::RenameReplacing(root + "/" + path + ".tmp", root + "/" + path));
}

std::unique_ptr<O::Product> WatchedProduct(const std::string& name, const Content& content, Asset::AssetExecutor& executor,
                                           const WA::AssetWatchOptions watch, const std::vector<std::string>& worlds = {"W"},
                                           const bool keepRecords = false) {
    O::ProductDescription description;
    description.name = name;
    WA::AssetOptions options;
    options.contentRoot = content.Root();
    options.executor = &executor;
    options.watch = watch;
    description.options.Set(options);
    for (const std::string& world : worlds) description.worlds.push_back(ReceivingWorld(world, keepRecords));
    return Build(std::move(description), Units());
}

// Runs frames until done holds; after 20 s, fails naming what did not happen.
template <class Done>
void FramesUntil(O::Product& product, Done done, const std::string& what) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20};
    while (!done()) {
        if (std::chrono::steady_clock::now() > until) {
            FAIL("[waited] " << what);
        }
        Frame(product);
        std::this_thread::yield();
    }
}


} // namespace

// ---- W1 through an author's source (Q-B3-5): no OS watch, so these run in a build without GYO_FILE_WATCH too ----

TEST_CASE("watch: an author's source replaces the OS watch; its changes reload at the apply point") {
    Fresh fresh;
    Content content("watch-source");
    content.Add("a.one", "text", "a/one.txt", "one").Add("b.two", "text", "b/two.txt", "two").Write();
    AssetTest::ControlledExecutor executor;
    TestSource source;
    auto product = WatchedProduct("watch-source", content, executor, source.Options());
    O::Product& p = *product;
    const WA::AssetWatchStatus status = WatchOf(p).Status();
    CHECK(status.requested);
    CHECK_FALSE(status.backend); // the OS layer watches nothing
    CHECK_FALSE(status.failure);
    const TextHandle a = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    const TextHandle b = RequestsOf(p, "W").Load<Text>(Asset::AssetId("b.two"));
    HeldOf(p, "W").handles = {a, b};
    executor.RunAll();
    Frame(p);
    REQUIRE(TextOf(ViewOf(p, "W"), b) == "two");
    const int calls = source.Calls();
    CHECK(calls >= 1);

    ReplaceFile(content, "b/two.txt", "two, changed");
    source.Changed({"b/two.txt", "notes/unlisted.txt"});
    CHECK(StoreOf(p).Counts().reloads == 0); // queued in the source, not taken yet
    Frame(p);
    CHECK(source.Calls() == calls + 1);
    CHECK(StoreOf(p).Counts().reloads == 1);
    executor.RunAll();
    Frame(p);
    CHECK(TextOf(ViewOf(p, "W"), b) == "two, changed");
    CHECK(TextOf(ViewOf(p, "W"), a) == "one");
    CHECK(WatchOf(p).Counts().matched == 1);
    CHECK(WatchOf(p).Counts().ignored == 1);
    CHECK(WatchOf(p).Counts().changes == 2);
}

TEST_CASE("watch: a rescan compares stamps on the executor and reloads at the next apply point") {
    Fresh fresh;
    Content content("watch-rescan");
    content.Add("a.one", "text", "a/one.txt", "one").Add("b.two", "text", "b/two.txt", "two").Write();
    AssetTest::ControlledExecutor executor;
    TestSource source;
    auto product = WatchedProduct("watch-rescan", content, executor, source.Options());
    O::Product& p = *product;
    const TextHandle a = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    const TextHandle b = RequestsOf(p, "W").Load<Text>(Asset::AssetId("b.two"));
    HeldOf(p, "W").handles = {a, b};
    executor.RunAll();
    Frame(p);
    REQUIRE(TextOf(ViewOf(p, "W"), a) == "one");
    REQUIRE(executor.Pending() == 0);

    ReplaceFile(content, "b/two.txt", "two, changed");
    GYO::Engine::OS::FileWatchDrain lost;
    lost.rescan = true;
    source.Queue(std::move(lost));
    Frame(p);
    // The comparison is the store's job; nothing is reloaded until a later apply point.
    CHECK(StoreOf(p).Counts().reloads == 0);
    REQUIRE(executor.RunNext());
    CHECK(StoreOf(p).Counts().reloads == 0);
    Frame(p);
    CHECK(StoreOf(p).Counts().reloads == 1);
    executor.RunAll();
    Frame(p);
    CHECK(TextOf(ViewOf(p, "W"), b) == "two, changed");
    CHECK(TextOf(ViewOf(p, "W"), a) == "one");
    CHECK(WatchOf(p).Counts().rescans == 1);
    CHECK(WatchOf(p).Counts().rescanReloads == 1);
}

TEST_CASE("watch: a failure from the author's source stops it; what it brought with the failure is applied") {
    Fresh fresh;
    Content content("watch-source-failure");
    content.Add("a.one", "text", "a/one.txt", "one").Write();
    AssetTest::ControlledExecutor executor(AssetTest::ControlledExecutor::Mode::RunNow);
    TestSource source;
    auto product = WatchedProduct("watch-source-failure", content, executor, source.Options());
    O::Product& p = *product;
    const TextHandle a = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    HeldOf(p, "W").handles = {a};
    Frame(p);
    REQUIRE(TextOf(ViewOf(p, "W"), a) == "one");

    ReplaceFile(content, "a/one.txt", "two");
    GYO::Engine::OS::FileWatchDrain last;
    last.changes.push_back({"a/one.txt", GYO::Engine::OS::FileChangeKind::Changed});
    last.failure = GYO::Engine::OS::OSError::Make(GYO::Engine::OS::OSErrorCode::IOFailed, "the editor went away");
    source.Queue(std::move(last));
    Frame(p);
    const int calls = source.Calls();
    for (int frame = 0; frame < 5; ++frame) Frame(p);
    CHECK(source.Calls() == calls);
    CHECK(TextOf(ViewOf(p, "W"), a) == "two");
    const WA::AssetWatchStatus status = WatchOf(p).Status();
    CHECK(status.requested);
    REQUIRE(status.failure);
    CHECK(status.failure->code == GYO::Engine::OS::OSErrorCode::IOFailed);
}

#if GYO_TEST_FILE_WATCH

namespace {

void CheckWatchCounts(const WA::AssetWatchCounts& counts) {
    CHECK(counts.changes == counts.matched + counts.ignored);
}

// The OS layer's FileWatch on the content root, with this backend and a short polling period.
WA::AssetWatchOptions Watching(const GYO::Engine::OS::FileWatchBackend backend) {
    WA::AssetWatchOptions options;
    options.enabled = true;
    options.watch = {backend, std::chrono::milliseconds{10}};
    return options;
}

} // namespace

TEST_CASE("watch: an atomic replace of a catalog file reloads it, and the same Handle reads the new value") {
    for (const auto backend : {GYO::Engine::OS::FileWatchBackend::Native, GYO::Engine::OS::FileWatchBackend::Polling}) {
        CAPTURE(GYO::Engine::OS::ToString(backend));
        Fresh fresh;
        Content content(std::string("watch-replace-") + GYO::Engine::OS::ToString(backend));
        content.Add("a.one", "text", "a/one.txt", "one").Write();
        AssetTest::PoolExecutor executor(2);
        auto product = WatchedProduct("watch-replace", content, executor, Watching(backend));
        O::Product& p = *product;
        CHECK(WatchOf(p).Status().backend == backend);
        const TextHandle handle = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
        HeldOf(p, "W").handles.push_back(handle);
        FramesUntil(p, [&] { return TextOf(ViewOf(p, "W"), handle) == "one"; }, "the first value");

        ReplaceFile(content, "a/one.txt", "two, longer");
        FramesUntil(p, [&] { return TextOf(ViewOf(p, "W"), handle) == "two, longer"; }, "the reloaded value");
        CHECK(ViewOf(p, "W").Revision(handle) == 2);
        CHECK(StoreOf(p).Counts().reloadsReplaced == 1);
        CHECK(WatchOf(p).Counts().matched >= 1);
        CheckWatchCounts(WatchOf(p).Counts());
        AssetTest::CheckEquations(StoreOf(p).Counts());
    }
}

TEST_CASE("watch: a change to a file outside the catalog is ignored; a removed one is a reload failure") {
    Fresh fresh;
    Content content("watch-ignored");
    content.Add("a.one", "text", "a/one.txt", "one").Write();
    AssetTest::PoolExecutor executor(2);
    auto product = WatchedProduct("watch-ignored", content, executor,
                                  Watching(GYO::Engine::OS::FileWatchBackend::Native));
    O::Product& p = *product;
    const TextHandle handle = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    HeldOf(p, "W").handles.push_back(handle);
    FramesUntil(p, [&] { return TextOf(ViewOf(p, "W"), handle) == "one"; }, "the first value");

    content.WriteFile("notes/unlisted.txt", "x");
    FramesUntil(p, [&] { return WatchOf(p).Counts().ignored > 0; }, "the unlisted change ignored");
    // No value replaced. (FSEvents may also report a/one.txt, written before the watch opened: that reload finds
    // the file's stamp unchanged and reads nothing.)
    CHECK(StoreOf(p).Counts().reloadsReplaced == 0);
    CHECK(ViewOf(p, "W").Revision(handle) == 1);

    std::filesystem::remove(std::filesystem::path(content.Root()) / "a/one.txt");
    FramesUntil(p, [&] { return !ViewOf(p, "W").ReloadFailures().empty(); }, "the reload failure");
    CHECK(ViewOf(p, "W").ReloadFailures()[0].code == Asset::AssetLoadFailureCode::NotFound);
    CHECK(ViewOf(p, "W").Failures().empty());
    CHECK(TextOf(ViewOf(p, "W"), handle) == "one");
    CheckWatchCounts(WatchOf(p).Counts());
}

TEST_CASE("watch: a change taken at the apply point starts its reload there, never before") {
    Fresh fresh;
    Content content("watch-apply-point");
    content.Add("a.one", "text", "a/one.txt", "one").Write();
    AssetTest::PoolExecutor executor(2);
    auto product = WatchedProduct("watch-apply-point", content, executor,
                                  Watching(GYO::Engine::OS::FileWatchBackend::Native));
    O::Product& p = *product;
    const TextHandle handle = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    HeldOf(p, "W").handles.push_back(handle);
    FramesUntil(p, [&] { return TextOf(ViewOf(p, "W"), handle) == "one"; }, "the first value");

    const std::uint64_t before = StoreOf(p).Counts().reloadsReplaced;
    ReplaceFile(content, "a/one.txt", "two");
    // No apply point runs for a while: whatever the OS reported waits in the watch's queue.
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds{300};
    while (std::chrono::steady_clock::now() < until) std::this_thread::yield();
    CHECK(StoreOf(p).Counts().reloadsReplaced == before);
    CHECK(TextOf(ViewOf(p, "W"), handle) == "one");
    FramesUntil(p, [&] { return TextOf(ViewOf(p, "W"), handle) == "two"; }, "the reload at an apply point");
    CHECK(StoreOf(p).Counts().reloadsReplaced == before + 1);
}

TEST_CASE("watch: with the default options nothing is watched and a changed file is not reloaded") {
    Fresh fresh;
    Content content("watch-off");
    content.Add("a.one", "text", "a/one.txt", "one").Write();
    AssetTest::PoolExecutor executor(2);
    auto product = WatchedProduct("watch-off", content, executor, {});
    O::Product& p = *product;
    CHECK_FALSE(WatchOf(p).Status().requested);
    CHECK_FALSE(WatchOf(p).Status().backend);
    const TextHandle handle = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    HeldOf(p, "W").handles.push_back(handle);
    FramesUntil(p, [&] { return TextOf(ViewOf(p, "W"), handle) == "one"; }, "the first value");
    ReplaceFile(content, "a/one.txt", "two");
    for (int frame = 0; frame < 50; ++frame) Frame(p);
    CHECK(StoreOf(p).Counts().reloads == 0);
    CHECK(TextOf(ViewOf(p, "W"), handle) == "one");
    CHECK(WatchOf(p).Counts().changes == 0);
    CHECK(ReceivedOf(p, "W").empty());
}

#else // GYO_TEST_FILE_WATCH

TEST_CASE("watch: without GYO_FILE_WATCH a Product asking for watching runs without it and says so") {
    Fresh fresh;
    Content content("watch-unbuilt");
    content.Add("a.one", "text", "a/one.txt", "one").Write();
    AssetTest::PoolExecutor executor(2);
    WA::AssetWatchOptions watch;
    watch.enabled = true;
    auto product = WatchedProduct("watch-unbuilt", content, executor, watch);
    O::Product& p = *product;
    const WA::AssetWatchStatus status = WatchOf(p).Status();
    CHECK(status.requested);
    CHECK_FALSE(status.backend);
    REQUIRE(status.failure);
    CHECK(status.failure->code == GYO::Engine::OS::OSErrorCode::Unsupported);
    const TextHandle handle = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    HeldOf(p, "W").handles.push_back(handle);
    FramesUntil(p, [&] { return TextOf(ViewOf(p, "W"), handle) == "one"; }, "the first value");
    ReplaceFile(content, "a/one.txt", "two");
    for (int frame = 0; frame < 20; ++frame) Frame(p);
    CHECK(StoreOf(p).Counts().reloads == 0);
}

#endif

// ---- W2: the view after a reload ----

TEST_CASE("view: after a reload the same Handle reads the new value, Modified lists the id once, then nothing") {
    Fresh fresh;
    Content content("view-reload");
    content.Add("a.one", "text", "a/one.txt", "one").Add("b.two", "text", "b/two.txt", "two").Write();
    AssetTest::ControlledExecutor executor(AssetTest::ControlledExecutor::Mode::RunNow);
    TestSource source;
    auto product = WatchedProduct("view-reload", content, executor, source.Options(), {"W", "V"});
    O::Product& p = *product;
    const TextHandle a = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    const TextHandle b = RequestsOf(p, "W").Load<Text>(Asset::AssetId("b.two"));
    HeldOf(p, "W").handles = {a, b};
    Frame(p);
    REQUIRE(TextOf(ViewOf(p, "W"), a) == "one");
    CHECK(ViewOf(p, "W").Modified().empty());
    CHECK(ViewOf(p, "W").Revision(a) == 1);
    REQUIRE(ViewOf(p, "W").TypeOf(Asset::AssetId("a.one")) != nullptr);
    CHECK(*ViewOf(p, "W").TypeOf(Asset::AssetId("a.one")) == "text");
    CHECK(ViewOf(p, "W").TypeOf(Asset::AssetId("nobody")) == nullptr);

    // An author's source may name a path twice: two reloads at one apply point, the second finding the file as
    // the first read it (no second value).
    ReplaceFile(content, "a/one.txt", "one again");
    source.Changed({"a/one.txt", "a/one.txt"});
    Frame(p);
    CHECK(StoreOf(p).Counts().reloads == 2);
    for (const char* world : {"W", "V"}) {
        CAPTURE(world);
        const WA::AssetView& view = ViewOf(p, world);
        REQUIRE(view.Modified().size() == 1);
        CHECK(view.Modified()[0].Text() == "a.one");
        CHECK(view.Revision(a) == 2);
        CHECK(view.Revision(b) == 1);
        CHECK(ReceivedOf(p, world) == std::vector<std::string>{"a.one"});
    }
    CHECK(TextOf(ViewOf(p, "W"), a) == "one again");
    // A second value at the next apply point: the same Handle and an AssetRef read the third revision.
    ReplaceFile(content, "a/one.txt", "one, a third time");
    source.Changed({"a/one.txt"});
    Frame(p);
    for (const char* world : {"W", "V"}) {
        CAPTURE(world);
        const WA::AssetView& view = ViewOf(p, world);
        REQUIRE(view.Modified().size() == 1);
        CHECK(view.Revision(a) == 3);
        CHECK(view.Revision(Asset::AssetRef<Text>(Asset::AssetId("a.one"))) == 3);
        CHECK(ReceivedOf(p, world) == std::vector<std::string>{"a.one", "a.one"});
    }
    CHECK(TextOf(ViewOf(p, "W"), a) == "one, a third time");
    Frame(p);
    CHECK(ViewOf(p, "W").Modified().empty());
    CHECK(ReceivedOf(p, "W") == std::vector<std::string>{"a.one", "a.one"});
}

TEST_CASE("view: a new life is not Modified; a failed reload is in ReloadFailures, not Failures") {
    Fresh fresh;
    Content content("view-new-life");
    content.Add("a.one", "text", "a/one.txt", "one").Write();
    AssetTest::ControlledExecutor executor(AssetTest::ControlledExecutor::Mode::RunNow);
    TestSource source;
    auto product = WatchedProduct("view-new-life", content, executor, source.Options());
    O::Product& p = *product;
    {
        const TextHandle first = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
        Frame(p);
    }
    Frame(p); // the Handle went: maintenance removes the item
    const TextHandle again = RequestsOf(p, "W").Load<Text>(Asset::AssetId("a.one"));
    HeldOf(p, "W").handles = {again};
    Frame(p);
    CHECK(TextOf(ViewOf(p, "W"), again) == "one");
    CHECK(ViewOf(p, "W").Modified().empty());
    CHECK(ReceivedOf(p, "W").empty());

    std::filesystem::remove(std::filesystem::path(content.Root()) / "a/one.txt");
    source.Changed({"a/one.txt"});
    Frame(p);
    REQUIRE(ViewOf(p, "W").ReloadFailures().size() == 1);
    CHECK(ViewOf(p, "W").ReloadFailures()[0].code == Asset::AssetLoadFailureCode::NotFound);
    CHECK(ViewOf(p, "W").Failures().empty());
    CHECK(TextOf(ViewOf(p, "W"), again) == "one");
    CHECK(ViewOf(p, "W").Modified().empty());
}

// ---- W5: AssetModified and the World summary ----

namespace {

// A Product holding a, b, c and d whose reloads of the ids given (in that order, from an author's source) complete in
// the order given, all published at one apply point.
std::unique_ptr<O::Product> ReloadedInOrder(const std::string& name, AssetTest::ControlledExecutor& executor,
                                            const std::vector<std::string>& reloaded, const std::vector<std::size_t>& order,
                                            std::vector<TextHandle>& held) {
    Content content(name);
    // Catalog order is not id order: the messages' order is the apply point's sort, not the catalog's.
    for (const char* id : {"c", "a", "d", "b"}) content.Add(id, "text", std::string(id) + ".txt", std::string(id));
    content.Write();
    TestSource source;
    auto product = WatchedProduct(name, content, executor, source.Options(), {"W"}, true);
    O::Product& p = *product;
    for (const char* id : {"a", "b", "c", "d"}) held.push_back(RequestsOf(p, "W").Load<Text>(Asset::AssetId(id)));
    HeldOf(p, "W").handles = held;
    executor.RunAll();
    Frame(p);
    Schedule(p, "W", "Keep");
    std::vector<std::string> paths;
    for (const std::string& id : reloaded) {
        content.WriteFile(id + ".txt", id + "2");
        paths.push_back(id + ".txt");
    }
    // Reloads queued at this apply point in the order given; they complete in the order given, before the next.
    source.Changed(paths);
    Frame(p);
    REQUIRE(executor.Pending() == reloaded.size());
    for (const std::size_t place : order) REQUIRE(executor.RunAt(place));
    Frame(p);
    return product;
}

} // namespace

TEST_CASE("summary: AssetModified is sent in id order at the apply point, so completion order leaves one summary") {
    Fresh fresh;
    AssetTest::ControlledExecutor first;
    AssetTest::ControlledExecutor second;
    std::vector<TextHandle> heldFirst;
    std::vector<TextHandle> heldSecond;
    auto one = ReloadedInOrder("summary-order-1", first, {"c", "a", "b"}, {0, 0, 0}, heldFirst);
    auto two = ReloadedInOrder("summary-order-2", second, {"c", "a", "b"}, {2, 0, 0}, heldSecond);
    const std::vector<std::string> expected{"a", "b", "c"};
    CHECK(ReceivedOf(*one, "W") == expected);
    CHECK(ReceivedOf(*two, "W") == expected);
    const std::vector<Asset::AssetId> modified(ViewOf(*one, "W").Modified().begin(), ViewOf(*one, "W").Modified().end());
    CHECK(Ids(modified) == "a,b,c");
    auto summaryOne = WorldOf(*one, "W").Summary();
    auto summaryTwo = WorldOf(*two, "W").Summary();
    REQUIRE(summaryOne);
    REQUIRE(summaryTwo);
    CHECK(*summaryOne == *summaryTwo);
}

TEST_CASE("summary: AssetModified's records are hashed: as many other ids, another summary") {
    Fresh fresh;
    AssetTest::ControlledExecutor first;
    AssetTest::ControlledExecutor second;
    std::vector<TextHandle> heldFirst;
    std::vector<TextHandle> heldSecond;
    auto abc = ReloadedInOrder("summary-hash-1", first, {"a", "b", "c"}, {0, 0, 0}, heldFirst);
    auto abd = ReloadedInOrder("summary-hash-2", second, {"a", "b", "d"}, {0, 0, 0}, heldSecond);
    CHECK(ReceivedOf(*abc, "W") == std::vector<std::string>{"a", "b", "c"});
    CHECK(ReceivedOf(*abd, "W") == std::vector<std::string>{"a", "b", "d"});
    auto summaryAbc = WorldOf(*abc, "W").Summary();
    auto summaryAbd = WorldOf(*abd, "W").Summary();
    REQUIRE(summaryAbc);
    REQUIRE(summaryAbd);
    CHECK_FALSE(*summaryAbc == *summaryAbd);
}
