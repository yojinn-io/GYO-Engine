// Reloading at the store layer (render-pipeline declaration section 20, judgement R1; AS-10 (b), AS-15, AS-13,
// AS-8). Executors are the controlled one: when a job reads and when it finishes is the test's.
#include "StoreSupport.hpp"

#include <chrono>
#include <filesystem>

using namespace AssetTest;
using Asset::AssetId;
using Asset::AssetLoadFailureCode;
using Asset::AssetState;

namespace {

// A copy: a reference into the snapshot reads as dangling to GCC's -Wdangling-reference when the snapshot is a
// temporary.
Asset::AssetRecord RecordOf(const Asset::AssetSnapshot& snapshot, const std::string& id) {
    const Asset::AssetRecord* record = snapshot.Find(AssetId(id));
    REQUIRE(record != nullptr);
    return *record;
}

// Writes a file of the content again with a modification time later than any before (a coarse file system clock
// would otherwise leave a same-size rewrite looking unchanged to the store's stamp).
void Rewrite(const TestContent& content, const std::string& path, const std::string& bytes) {
    static int seconds = 10;
    content.WriteFile(path, bytes);
    const std::filesystem::path file = std::filesystem::path(content.Root()) / path;
    std::filesystem::last_write_time(file, std::filesystem::last_write_time(file) + std::chrono::seconds{seconds});
    seconds += 10;
}

std::string ProbeText(const Asset::AssetStore& store, const Asset::Handle<Probe>& handle) {
    const std::shared_ptr<const Probe> value = store.Read(handle);
    return value ? value->Bytes() : std::string("<none>");
}

} // namespace

TEST_CASE("store: a reload keeps the life and gives the same Handle the new value") {
    Fresh fresh;
    TestContent content("reload-replace");
    content.Add("x", "probe", "x.probe", "one");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
    executor.RunAll();
    REQUIRE(ProbeText(store, handle) == "one");
    const std::uint64_t life = store.Probe(AssetId("x")).life;
    CHECK(RecordOf(store.Snapshot(), "x").revision == 1);

    Rewrite(content, "x.probe", "two");
    store.Reload(AssetId("x"));
    // Until the job is published the item stays Loaded with its value.
    CHECK(StateOf(store, "x") == AssetState::Loaded);
    CHECK(ProbeText(store, handle) == "one");
    executor.RunAll();

    CHECK(ProbeText(store, handle) == "two");
    CHECK(store.Probe(AssetId("x")).life == life);
    CHECK(RecordOf(store.Snapshot(), "x").revision == 2);
    const Asset::AssetStoreCounts counts = store.Counts();
    CHECK(counts.reloads == 1);
    CHECK(counts.reloadsQueued == 1);
    CHECK(counts.reloadsReplaced == 1);
    CheckEquations(counts);
}

TEST_CASE("store: a reload whose file has not changed since it was read replaces nothing") {
    // One change can come twice (two events, two drains), and a watch can report a file written before it opened:
    // the reload job compares the file's stamp with the one its last read saw, and reads nothing when they agree.
    Fresh fresh;
    TestContent content("reload-unchanged");
    content.Add("x", "probe", "x.probe", "one");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
    executor.RunAll();
    const std::uint64_t reads = store.Counts().fileReads;
    const std::uint64_t version = store.Version();

    store.Reload(AssetId("x"));
    executor.RunAll();
    CHECK(RecordOf(store.Snapshot(), "x").revision == 1);
    CHECK(store.Counts().reloadsUnchanged == 1);
    CHECK(store.Counts().fileReads == reads);
    CHECK(store.Version() == version);
    Rewrite(content, "x.probe", "two");
    store.Reload(AssetId("x"));
    executor.RunAll();
    CHECK(ProbeText(store, handle) == "two");
    CHECK(RecordOf(store.Snapshot(), "x").revision == 2);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a reload of an id that is unknown, not alive or waiting for a loader is ignored") {
    Fresh fresh;
    TestContent content("reload-ignored");
    content.Add("x", "probe", "x.probe", "one").Add("w", "image", "w.png", "w");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    REQUIRE(store.Loaders().Preregister<PngLoader>({"png"}));

    store.Reload(AssetId("nobody"));
    store.Reload(AssetId("x"));
    const Asset::Handle<Image> waiting = store.Request<Image>(AssetId("w"));
    REQUIRE(StateOf(store, "w") == AssetState::WaitingForLoader);
    store.Reload(AssetId("w"));

    const Asset::AssetStoreCounts counts = store.Counts();
    CHECK(counts.reloads == 3);
    CHECK(counts.reloadsIgnored == 3);
    CHECK(executor.Pending() == 0);
    CheckEquations(counts);
}

TEST_CASE("store: a reload while the first load is in flight cancels its result and reads again") {
    Fresh fresh;
    TestContent content("reload-in-flight");
    content.Add("x", "probe", "x.probe", "old");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
    // The file changes and its change is seen while the first job still waits: the job may read either bytes.
    TheScript().Gate("x");
    std::thread first = executor.StartNext();
    REQUIRE(TheScript().WaitForCalls(1));
    Rewrite(content, "x.probe", "new");
    store.Reload(AssetId("x"));
    CHECK(StateOf(store, "x") == AssetState::Loading);
    REQUIRE(executor.Pending() == 1);
    TheScript().Open("x");
    first.join();
    // The first job read the old bytes: its result is cancelled, the newer job's is the first value.
    CHECK(ProbeText(store, handle) == "<none>");
    CHECK(store.Counts().jobsCancelled == 1);
    executor.RunAll();
    CHECK(ProbeText(store, handle) == "new");
    CHECK(RecordOf(store.Snapshot(), "x").revision == 1);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a Failed item is judged again by a reload, and loads once its file is there") {
    Fresh fresh;
    TestContent content("reload-failed");
    content.Add("x", "probe", "x.probe");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
    executor.RunAll();
    REQUIRE(FailureOf(store, "x") == AssetLoadFailureCode::NotFound);
    Rewrite(content, "x.probe", "here");
    store.Reload(AssetId("x"));
    executor.RunAll();
    CHECK(StateOf(store, "x") == AssetState::Loaded);
    CHECK(ProbeText(store, handle) == "here");
    CHECK(RecordOf(store.Snapshot(), "x").revision == 1);
    CHECK(store.Counts().reloadsQueued == 1);
    CheckEquations(store.Counts());
}

TEST_CASE("store: an older reload that finishes after a newer one was queued is cancelled") {
    Fresh fresh;
    TestContent content("reload-stale");
    content.Add("x", "probe", "x.probe", "one");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
    executor.RunAll();

    Rewrite(content, "x.probe", "two");
    store.Reload(AssetId("x"));
    TheScript().Gate("x");
    std::thread older = executor.StartNext();
    REQUIRE(TheScript().WaitForCalls(2));
    Rewrite(content, "x.probe", "three");
    store.Reload(AssetId("x"));
    TheScript().Open("x");
    older.join();
    // The older job read "two"; it is not published.
    CHECK(ProbeText(store, handle) == "one");
    CHECK(store.Counts().jobsCancelled == 1);
    executor.RunAll();
    CHECK(ProbeText(store, handle) == "three");
    CHECK(RecordOf(store.Snapshot(), "x").revision == 2);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a reload that fails keeps the value and records the reload's failure") {
    Fresh fresh;
    TestContent content("reload-fails");
    content.Add("x", "probe", "x.probe", "one");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
    executor.RunAll();

    Rewrite(content, "x.probe", "one, rewritten");
    TheScript().FailNext("x");
    store.Reload(AssetId("x"));
    executor.RunAll();
    CHECK(StateOf(store, "x") == AssetState::Loaded);
    CHECK(ProbeText(store, handle) == "one");
    {
        const Asset::AssetSnapshot snapshot = store.Snapshot();
        const Asset::AssetRecord record = RecordOf(snapshot, "x");
        CHECK(record.revision == 1);
        REQUIRE(record.reloadFailure);
        CHECK(record.reloadFailure->code == AssetLoadFailureCode::LoaderFailed);
        CHECK_FALSE(record.failure);
        const std::vector<Asset::FailureRecord> failures = snapshot.ReloadFailures();
        REQUIRE(failures.size() == 1);
        CHECK(failures[0].attempt == record.reloadAttempt);
        CHECK(snapshot.Failures().empty());
    }
    CHECK(store.Counts().reloadsFailed == 1);

    Rewrite(content, "x.probe", "two");
    store.Reload(AssetId("x"));
    executor.RunAll();
    CHECK(ProbeText(store, handle) == "two");
    CHECK_FALSE(RecordOf(store.Snapshot(), "x").reloadFailure);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a reload replaces the edges, new ones first, and lets go of what only the old value held") {
    Fresh fresh;
    TestContent content("reload-edges");
    content.Add("p", "linked", "p.links", "probe:a\nprobe:c")
        .Add("a", "probe", "a.probe", "a")
        .Add("b", "probe", "b.probe", "b")
        .Add("c", "probe", "c.probe", "c");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    const Asset::Handle<Linked> parent = store.Request<Linked>(AssetId("p"));
    executor.RunAll();
    REQUIRE(StateOf(store, "a") == AssetState::Loaded);
    const std::uint64_t cLife = store.Probe(AssetId("c")).life;

    Rewrite(content, "p.links", "probe:b\nprobe:c");
    store.Reload(AssetId("p"));
    executor.RunAll();
    store.Pump();
    // a is no longer held; b is; c, held by both values, was never let go.
    CHECK(StateOf(store, "a") == AssetState::NotRequested);
    CHECK(StateOf(store, "b") == AssetState::Loaded);
    CHECK(StateOf(store, "c") == AssetState::Loaded);
    CHECK(store.Probe(AssetId("c")).life == cLife);
    CHECK(store.Counts().removals == 1);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a cycle a reload breaks holds its edge again") {
    Fresh fresh;
    TestContent content("reload-cycle");
    content.Add("a", "linked", "a.links", "id:b").Add("b", "linked", "b.links", "id:a");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    std::optional<Asset::Handle<Linked>> a = store.Request<Linked>(AssetId("a"));
    const Asset::Handle<Linked> b = store.Request<Linked>(AssetId("b"));
    executor.RunAll();
    {
        const Asset::AssetSnapshot snapshot = store.Snapshot();
        REQUIRE(RecordOf(snapshot, "b").edges.size() == 1);
        REQUIRE(RecordOf(snapshot, "b").edges[0].status == Asset::EdgeStatus::Cyclic);
    }
    const std::uint64_t cyclic = store.Counts().referenceCyclic;

    Rewrite(content, "a.links", "nothing");
    store.Reload(AssetId("a"));
    executor.RunAll();
    {
        const Asset::AssetSnapshot snapshot = store.Snapshot();
        CHECK(RecordOf(snapshot, "b").edges[0].status == Asset::EdgeStatus::Held);
        CHECK_FALSE(RecordOf(snapshot, "b").edges[0].failure);
    }
    CHECK(store.Counts().referenceCyclic == cyclic - 1);
    // b holds a now: a stays while b does, though its own Handle went.
    a.reset();
    store.Pump();
    CHECK(StateOf(store, "a") == AssetState::Loaded);
    CheckEquations(store.Counts());
}

TEST_CASE("store: ChangedSinceRead names the items whose file changed, appeared or went since it was read") {
    Fresh fresh;
    TestContent content("reload-changed");
    content.Add("same", "probe", "same.probe", "s")
        .Add("edited", "probe", "edited.probe", "e")
        .Add("gone", "probe", "gone.probe", "g")
        .Add("late", "probe", "late.probe");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    std::vector<Asset::Handle<Probe>> handles;
    for (const char* id : {"same", "edited", "gone", "late"}) handles.push_back(store.Request<Probe>(AssetId(id)));
    executor.RunAll();
    CHECK(store.ChangedSinceRead().empty());

    Rewrite(content, "edited.probe", "edited, longer");
    std::filesystem::remove(std::filesystem::path(content.Root()) / "gone.probe");
    Rewrite(content, "late.probe", "here now");
    std::vector<AssetId> changed = store.ChangedSinceRead();
    std::sort(changed.begin(), changed.end(), [](const AssetId& l, const AssetId& r) { return l.Text() < r.Text(); });
    REQUIRE(changed.size() == 3);
    CHECK(changed[0].Text() == "edited");
    CHECK(changed[1].Text() == "gone");
    CHECK(changed[2].Text() == "late");
}

TEST_CASE("store: two completion orders of the same reloads end in the same contents") {
    std::vector<ContentLine> ends[2];
    for (int order = 0; order < 2; ++order) {
        Fresh fresh;
        TestContent content("reload-orders-" + std::to_string(order));
        content.Add("a", "linked", "a.links", "id:b").Add("b", "linked", "b.links", "id:a").Add("x", "probe", "x.probe", "x");
        ControlledExecutor executor;
        Asset::AssetStore store(content.Entries(), content.Options(), &executor);
        RegisterTestLoaders(store);
        const Asset::Handle<Linked> a = store.Request<Linked>(AssetId("a"));
        const Asset::Handle<Probe> x = store.Request<Probe>(AssetId("x"));
        executor.RunAll();
        Rewrite(content, "a.links", "probe:x");
        Rewrite(content, "x.probe", "x2");
        store.Reload(AssetId("a"));
        store.Reload(AssetId("x"));
        if (order == 0) {
            executor.RunAt(0);
            executor.RunAt(0);
        } else {
            executor.RunAt(1);
            executor.RunAt(0);
        }
        executor.RunAll();
        ends[order] = Contents(store.Snapshot());
        CheckEquations(store.Counts());
    }
    const std::string both = Describe(ends[0]) + "--\n" + Describe(ends[1]);
    CHECK_MESSAGE(ends[0] == ends[1], both);
}
