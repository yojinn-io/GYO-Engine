// The store at the store layer, without a World (declaration 5.4 to 5.8, section 10 "引用計數與救回",
// "在飛上限", "BadSettings 的兩條路", "(B)5", "持鎖不做的事", "原始位元組雜湊", AS-10 (b) (c); step 2 of
// section 9). Executors are the controlled one (X-5) unless a case needs real threads.
#include "StoreSupport.hpp"

#include "AssertTestSupport.hpp"
#include "engine/base/Sha256.hpp"

using namespace AssetTest;
using Asset::AssetId;
using Asset::AssetLoadFailureCode;
using Asset::AssetState;

TEST_CASE("store: a request is refused at the request level without the lock and without an info") {
    Fresh fresh;
    TestContent content("request-level");
    content.Add("x", "probe", "x.probe", "x");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);

    const Asset::Handle<Probe> unknown = store.Request<Probe>(AssetId("nope"));
    REQUIRE(unknown.RequestFailure() != nullptr);
    CHECK(unknown.RequestFailure()->code == AssetLoadFailureCode::UnknownId);
    CHECK(Asset::Detail::HandleAccess::Life(unknown) == Asset::kNoLife);
    // No loader is registered: the type name alone decides (section 10 "型別名").
    const Asset::Handle<Linked> mismatch = store.Request<Linked>(AssetId("x"));
    REQUIRE(mismatch.RequestFailure() != nullptr);
    CHECK(mismatch.RequestFailure()->code == AssetLoadFailureCode::TypeMismatch);
    CHECK(mismatch.Id() == AssetId("x"));
    CHECK_MESSAGE(StateOf(store, "x") == AssetState::NotRequested, "a request-level failure touched the info");
    const auto counts = store.Counts();
    CHECK(counts.requests == 2);
    CHECK(counts.requestFailures == 2);
    CHECK(executor.Submitted() == 0);
    CheckEquations(counts);
}

TEST_CASE("store: a request-level Handle holds no core") {
    Fresh fresh;
    TestContent content("request-level-no-core");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    const Asset::Handle<Probe> held = store.Request<Probe>(AssetId("x")); // "World A"
    executor.RunAll();
    {
        const Asset::Handle<Linked> wrong = store.Request<Linked>(AssetId("x")); // "World B", wrong type
        CHECK(wrong.RequestFailure() != nullptr);
    }
    store.Pump();
    CHECK_MESSAGE(store.Read(held) != nullptr, "dropping a request-level Handle removed the asset another holds");
    CHECK(store.Probe(AssetId("x")).dropsToSkip == 0);
    CHECK(store.Counts().removals == 0);
}

TEST_CASE("store: a request after the last Handle went and before maintenance revives the asset") {
    Fresh fresh;
    TestContent content("revive");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    std::shared_ptr<const Probe> first;
    {
        const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
        executor.RunAll();
        first = store.Read(handle);
        REQUIRE(first != nullptr);
    }
    const Asset::Handle<Probe> again = store.Request<Probe>(AssetId("x"));
    CHECK(store.Probe(AssetId("x")).dropsToSkip == 1);
    CHECK(store.Read(again) == first);
    CHECK(store.Counts().revives == 1);
    CHECK(store.Counts().fileReads == 1);
    store.Pump();
    // The drop of the old core used up the skip: the asset stays.
    CHECK_MESSAGE(store.Read(again) == first, "the value went after a revival");
    CHECK(store.Probe(AssetId("x")).dropsToSkip == 0);
    CHECK(store.Counts().dropsSkipped == 1);
    CHECK(store.Counts().fileReads == 1);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a revived asset dropped again is removed") {
    Fresh fresh;
    TestContent content("revive-drop");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    {
        const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
        executor.RunAll();
    }
    {
        const Asset::Handle<Probe> revived = store.Request<Probe>(AssetId("x"));
        CHECK(store.Probe(AssetId("x")).dropsToSkip == 1);
    }
    store.Pump(); // two drops: the first uses up the skip, the second removes
    const auto probe = store.Probe(AssetId("x"));
    CHECK_MESSAGE(probe.state == AssetState::NotRequested, "a revived asset dropped again was kept");
    CHECK(probe.life == 2);
    CHECK(store.Counts().dropsSkipped == 1);
    CHECK(store.Counts().removals == 1);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a request after maintenance starts a new life and reads again") {
    Fresh fresh;
    TestContent content("new-life");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    {
        const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
        CHECK(Asset::Detail::HandleAccess::Life(handle) == 1);
        executor.RunAll();
    }
    store.Pump();
    const Asset::Handle<Probe> again = store.Request<Probe>(AssetId("x"));
    CHECK(Asset::Detail::HandleAccess::Life(again) == 2);
    CHECK(StateOf(store, "x") == AssetState::Queued);
    executor.RunAll();
    CHECK(store.Read(again) != nullptr);
    CHECK(store.Counts().fileReads == 2);
    CHECK(store.Counts().newLives == 2);
    CheckEquations(store.Counts());
}

TEST_CASE("store: two requests of an id not loaded queue one job") {
    Fresh fresh;
    TestContent content("one-job");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    const Asset::Handle<Probe> first = store.Request<Probe>(AssetId("x"));
    const Asset::Handle<Probe> second = store.Request<Probe>(AssetId("x"));
    CHECK(first == second);
    CHECK(executor.Submitted() == 1);
    CHECK(store.Counts().hits == 1);
    executor.RunAll();
    CHECK(store.Read(first) == store.Read(second));
    CHECK(store.Counts().fileReads == 1);
    CheckEquations(store.Counts());
}

TEST_CASE("store: the result of an old life arriving late is cancelled") {
    Fresh fresh;
    TestContent content("late-result");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    TheScript().FailNext("x"); // the old job's result is a failure, the new one's a value
    TheScript().Gate("x");

    std::optional<Asset::Handle<Probe>> old = store.Request<Probe>(AssetId("x"));
    std::thread oldJob = executor.StartNext();
    REQUIRE(TheScript().WaitForCalls(1));
    CHECK(StateOf(store, "x") == AssetState::Loading);
    old.reset();
    store.Pump(); // removed while its job is decoding
    CHECK(StateOf(store, "x") == AssetState::NotRequested);
    const Asset::Handle<Probe> fresh2 = store.Request<Probe>(AssetId("x")); // new life; its job is held
    TheScript().Open("x");
    oldJob.join();
    // After the old job finished and before the new one runs:
    const AssetState between = StateOf(store, "x");
    CHECK_MESSAGE((between == AssetState::Queued || between == AssetState::Loading),
                  "the old life's result was written into the new life");
    CHECK(store.Counts().jobsCancelled == 1);
    executor.RunAll();
    CHECK(StateOf(store, "x") == AssetState::Loaded);
    REQUIRE(store.Read(fresh2) != nullptr);
    CHECK(store.Read(fresh2)->Bytes() == "x-bytes");
    CheckEquations(store.Counts());
}

TEST_CASE("store: a Failed asset loads again when requested; BadSettings stays Failed") {
    Fresh fresh;
    TestContent content("failed-reload");
    content.Add("x", "probe", "x.probe");
    content.Add("bad", "probe", "bad.probe", "b", std::string(R"({"bad":1})"));
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    const Asset::Handle<Probe> first = store.Request<Probe>(AssetId("x"));
    executor.RunAll();
    CHECK(FailureOf(store, "x") == AssetLoadFailureCode::NotFound);
    content.WriteFile("x.probe", "x-bytes");
    const Asset::Handle<Probe> second = store.Request<Probe>(AssetId("x")); // first still held
    CHECK(StateOf(store, "x") == AssetState::Queued);
    CHECK(store.Counts().hitsReloading == 1);
    executor.RunAll();
    CHECK(store.Read(first) != nullptr);
    CHECK(store.Probe(AssetId("x")).attempts == 2);
    const auto failures = store.Snapshot().Failures();
    CHECK(failures.empty());

    const Asset::Handle<Probe> bad = store.Request<Probe>(AssetId("bad"));
    CHECK(FailureOf(store, "bad") == AssetLoadFailureCode::BadSettings);
    const auto queued = store.Counts().jobsQueued;
    const Asset::Handle<Probe> badAgain = store.Request<Probe>(AssetId("bad"));
    CHECK(FailureOf(store, "bad") == AssetLoadFailureCode::BadSettings);
    CHECK_MESSAGE(store.Counts().jobsQueued == queued, "a BadSettings entry queued a job");
    CheckEquations(store.Counts());
}

TEST_CASE("store: BadSettings both ways") {
    Fresh fresh;
    TestContent content("bad-settings");
    content.Add("a", "image", "a.png", "a", std::string(R"({"bad":true})"));
    content.Add("b", "image", "b.png", "b", std::string(R"({"bad":true})"));
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);

    SUBCASE("(a) preregistered, waiting, then a loader whose settings fail") {
        REQUIRE(store.Loaders().Preregister<PngLoader>({"png"}));
        const Asset::Handle<Image> handle = store.Request<Image>(AssetId("a"));
        CHECK(StateOf(store, "a") == AssetState::WaitingForLoader);
        CHECK(store.Loaders().Register<PngLoader>());
        CHECK(FailureOf(store, "a") == AssetLoadFailureCode::BadSettings);
    }
    SUBCASE("(b) NoLoader, then a loader whose settings fail, then a request") {
        const Asset::Handle<Image> handle = store.Request<Image>(AssetId("b"));
        CHECK(FailureOf(store, "b") == AssetLoadFailureCode::NoLoader);
        CHECK(store.Loaders().Register<PngLoader>());
        CHECK(FailureOf(store, "b") == AssetLoadFailureCode::NoLoader);
        const Asset::Handle<Image> again = store.Request<Image>(AssetId("b"));
        CHECK(FailureOf(store, "b") == AssetLoadFailureCode::BadSettings);
    }
    CHECK_MESSAGE(store.Counts().jobsQueued == 0, "BadSettings queued a job");
    CHECK(executor.Submitted() == 0);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a loader can come after a request failed with NoLoader") {
    Fresh fresh;
    TestContent content("late-loader");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const Asset::Handle<Probe> first = store.Request<Probe>(AssetId("x"));
    CHECK(FailureOf(store, "x") == AssetLoadFailureCode::NoLoader);
    REQUIRE(store.Loaders().Register<ProbeLoader>());
    CHECK(FailureOf(store, "x") == AssetLoadFailureCode::NoLoader); // judged again only on a request
    const Asset::Handle<Probe> second = store.Request<Probe>(AssetId("x"));
    CHECK(StateOf(store, "x") == AssetState::Queued);
    executor.RunAll();
    CHECK(store.Read(first) != nullptr);
    CheckEquations(store.Counts());
}

TEST_CASE("store: preregistration makes requests wait; formats the loader does not take become NoLoader") {
    Fresh fresh;
    TestContent content("preregister");
    content.Add("p", "image", "p.png", "p").Add("j", "image", "j.jpg", "j");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    REQUIRE(store.Loaders().Preregister<PngLoader>({"png", "jpg"}));
    REQUIRE(store.Loaders().Preregister<PngLoader>({"png", "jpg"})); // the same loader type again
    const Asset::Handle<Image> png = store.Request<Image>(AssetId("p"));
    const Asset::Handle<Image> jpg = store.Request<Image>(AssetId("j"));
    CHECK(StateOf(store, "p") == AssetState::WaitingForLoader);
    CHECK(StateOf(store, "j") == AssetState::WaitingForLoader);
    CHECK(store.Snapshot().WaitingForLoader().size() == 2);
    CHECK(store.Counts().newLivesWaiting == 2);

    REQUIRE(store.Loaders().Register<PngLoader>()); // takes png only
    CHECK(StateOf(store, "p") == AssetState::Queued);
    CHECK_MESSAGE(FailureOf(store, "j") == AssetLoadFailureCode::NoLoader,
                  "a waiter of a format the loader does not take still waits");
    executor.RunAll();
    CHECK(store.Read(png) != nullptr);
    // Another loader may still take jpg.
    CHECK(store.Loaders().Register<JpgLoader>());
    const Asset::Handle<Image> jpgAgain = store.Request<Image>(AssetId("j"));
    executor.RunAll();
    CHECK(store.Read(jpg) != nullptr);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a Failed(NoLoader) asset waits once its loader is preregistered and it is requested again") {
    Fresh fresh;
    TestContent content("noloader-then-waits");
    content.Add("j", "image", "j.jpg", "j");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const Asset::Handle<Image> first = store.Request<Image>(AssetId("j"));
    CHECK(FailureOf(store, "j") == AssetLoadFailureCode::NoLoader);
    REQUIRE(store.Loaders().Preregister<JpgLoader>({"jpg"}));
    CHECK(FailureOf(store, "j") == AssetLoadFailureCode::NoLoader); // judged again only on a request
    const Asset::Handle<Image> again = store.Request<Image>(AssetId("j"));
    CHECK_MESSAGE(StateOf(store, "j") == AssetState::WaitingForLoader,
                  "[as-store-noloader-then-waits] a Failed(NoLoader) asset requested after its loader was "
                  "preregistered did not wait for it");
    REQUIRE(store.Loaders().Register<JpgLoader>());
    CHECK(StateOf(store, "j") == AssetState::Queued);
    executor.RunAll();
    CHECK(store.Read(first) != nullptr);
    CheckEquations(store.Counts());
}

TEST_CASE("store: preregistering a format its registered loader does not take is refused") {
    Fresh fresh;
    TestContent content("preregister-not-taken");
    content.Add("j", "image", "j.jpg", "j");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    REQUIRE(store.Loaders().Register<PngLoader>()); // takes png only
    const auto refused = store.Loaders().Preregister<PngLoader>({"jpg"});
    CHECK_FALSE_MESSAGE(static_cast<bool>(refused), "[as-store-preregister-not-taken] a registered loader was "
                                                    "preregistered for a format it does not take");
    if (!refused) CHECK(refused.error().code == Asset::LoaderRegistrationFailureCode::FormatNotTaken);
    CHECK_FALSE(store.Loaders().Preregister<PngLoader>({"png", "jpg"})); // nothing recorded when one is refused
    CHECK(store.Loaders().Preregister<PngLoader>({"png"}));              // a format it takes: nothing to wait for
    // jpg does not wait for a loader that will not come, and is still free for another loader.
    const Asset::Handle<Image> jpg = store.Request<Image>(AssetId("j"));
    CHECK(FailureOf(store, "j") == AssetLoadFailureCode::NoLoader);
    CHECK(store.Loaders().Register<JpgLoader>());
    const Asset::Handle<Image> again = store.Request<Image>(AssetId("j"));
    executor.RunAll();
    CHECK(store.Read(jpg) != nullptr);
    CheckEquations(store.Counts());
}

TEST_CASE("store: preregistration conflicts in three directions") {
    Fresh fresh;
    TestContent content("preregister-conflicts");
    content.Add("p", "image", "p.png", "p");
    ControlledExecutor executor;

    SUBCASE("a loader registers a pair another loader type preregistered") {
        Asset::AssetStore store(content.Entries(), content.Options(), &executor);
        REQUIRE(store.Loaders().Preregister<PngLoader>({"png"}));
        const Asset::Handle<Image> waiting = store.Request<Image>(AssetId("p"));
        const auto refused = store.Loaders().Register<OtherPngLoader>();
        REQUIRE_FALSE_MESSAGE(refused, "a loader registered a pair another loader type preregistered");
        CHECK(refused.error().code == Asset::LoaderRegistrationFailureCode::FormatPreregistered);
        // The failed registration leaves the preregistration and its waiter.
        CHECK(StateOf(store, "p") == AssetState::WaitingForLoader);
        REQUIRE(store.Loaders().Register<PngLoader>());
        CHECK(StateOf(store, "p") == AssetState::Queued);
    }
    SUBCASE("a loader type preregisters a pair another loader has") {
        Asset::AssetStore store(content.Entries(), content.Options(), &executor);
        REQUIRE(store.Loaders().Register<PngLoader>());
        const auto refused = store.Loaders().Preregister<OtherPngLoader>({"png"});
        REQUIRE_FALSE_MESSAGE(refused, "a loader type preregistered a pair another loader has");
        CHECK(refused.error().code == Asset::LoaderRegistrationFailureCode::FormatTaken);
        CHECK(store.Loaders().Preregister<PngLoader>({"png"})); // its own pair
    }
    SUBCASE("two loader types preregister one pair") {
        Asset::AssetStore store(content.Entries(), content.Options(), &executor);
        REQUIRE(store.Loaders().Preregister<PngLoader>({"png"}));
        const auto refused = store.Loaders().Preregister<OtherPngLoader>({"gif", "png"});
        REQUIRE_FALSE_MESSAGE(refused, "two loader types preregistered one pair");
        CHECK(refused.error().code == Asset::LoaderRegistrationFailureCode::FormatPreregistered);
        // Nothing of the refused list was recorded: gif has no preregistration.
        REQUIRE_MESSAGE(store.Loaders().Preregister<PngLoader>({"gif"}), "a refused preregistration recorded part of its list");
    }
}

TEST_CASE("store: registration refuses a taken pair and a taken type name; the same loader again is idempotent") {
    Fresh fresh;
    TestContent content("registration");
    content.Add("t", "text", "t.txt", "hello");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    REQUIRE(store.Loaders().Register<Asset::TextLoader>());
    REQUIRE_MESSAGE(store.Loaders().Register<Asset::TextLoader>(), "registering the same loader again failed");
    const auto taken = store.Loaders().Register<OtherTextLoader>();
    REQUIRE_FALSE_MESSAGE(taken, "a second loader took a pair another loader has");
    CHECK(taken.error().code == Asset::LoaderRegistrationFailureCode::FormatTaken);
    REQUIRE(store.Loaders().Register<GyoTextLoader>()); // another format of the same type
    REQUIRE(store.Loaders().Register<ProbeLoader>());
    const auto twin = store.Loaders().Register<ProbeTwinLoader>();
    REQUIRE_FALSE_MESSAGE(twin, "a second C++ type took a type name");
    CHECK(twin.error().code == Asset::LoaderRegistrationFailureCode::TypeNameTaken);
    const Asset::Handle<Asset::Text> text = store.Request<Asset::Text>(AssetId("t"));
    executor.RunAll();
    REQUIRE(store.Read(text) != nullptr);
    CHECK(store.Read(text)->Bytes() == "hello"); // the text loader, not the refused one
}

TEST_CASE("store: the same id moved to an engine format gives the same value") {
    Fresh fresh;
    TestContent original("format-original");
    original.Add("t", "text", "t.txt", "hello");
    TestContent converted("format-converted");
    converted.Add("t", "text", "t.bin", "GYOTXT\nhello", std::nullopt, std::string("gyotxt"));
    ControlledExecutor executor;
    std::string values[2];
    int index = 0;
    for (const TestContent* content : {&original, &converted}) {
        Asset::AssetStore store(content->Entries(), content->Options(), &executor);
        REQUIRE(store.Loaders().Register<Asset::TextLoader>());
        REQUIRE(store.Loaders().Register<GyoTextLoader>());
        const Asset::Handle<Asset::Text> handle = store.Request<Asset::Text>(AssetId("t")); // the same code
        executor.RunAll();
        REQUIRE(store.Read(handle) != nullptr);
        values[index++] = store.Read(handle)->Bytes();
    }
    CHECK(values[0] == values[1]);
}

TEST_CASE("store: the in-flight limit keeps request order and passes on the slot of a job removed before it starts") {
    Fresh fresh;
    TestContent content("in-flight");
    for (const char* id : {"a", "b", "c", "d", "e"}) content.Add(id, "probe", std::string(id) + ".probe", id);
    ControlledExecutor executor;
    Asset::AssetStoreOptions options = content.Options();
    options.maxInFlight = 2;
    Asset::AssetStore store(content.Entries(), options, &executor);
    RegisterTestLoaders(store);

    std::map<std::string, std::optional<Asset::Handle<Probe>>> handles;
    for (const char* id : {"a", "b", "c", "d", "e"}) handles[id] = store.Request<Probe>(AssetId(id));
    CHECK(executor.Pending() == 2);
    CHECK(store.Counts().jobsWaiting == 3);
    // a's job is in the executor, not started; a is removed and requested again.
    handles["a"].reset();
    store.Pump();
    handles["a"] = store.Request<Probe>(AssetId("a"));
    CHECK(executor.RunNext()); // a's old job: cancelled before it reads, and gives its slot to c
    CHECK_MESSAGE(store.Counts().fileReads == 0, "a job removed before it started read its file");
    CHECK(store.Counts().jobsCancelled == 1);
    CHECK(executor.Pending() == 2); // b, c
    executor.RunAll();
    CHECK(TheScript().Calls() == std::vector<std::string>{"b", "c", "d", "e", "a"});
    CHECK(store.Counts().fileReads == 5);
    CHECK(Idle(store.Counts()));
    CheckEquations(store.Counts());
}

TEST_CASE("store: a cancelled job keeps its slot until it finishes; a dependency gets a slot") {
    Fresh fresh;
    TestContent content("in-flight-cancelled");
    content.Add("a", "probe", "a.probe", "a").Add("b", "probe", "b.probe", "b");
    content.Add("p", "linked", "p.links", "probe:d").Add("d", "probe", "d.probe", "d");
    ControlledExecutor executor;
    Asset::AssetStoreOptions options = content.Options();
    options.maxInFlight = 1;
    Asset::AssetStore store(content.Entries(), options, &executor);
    RegisterTestLoaders(store);
    TheScript().Gate("a");
    std::optional<Asset::Handle<Probe>> a = store.Request<Probe>(AssetId("a"));
    const Asset::Handle<Probe> b = store.Request<Probe>(AssetId("b"));
    std::thread running = executor.StartNext();
    REQUIRE(TheScript().WaitForCalls(1));
    a.reset();
    store.Pump(); // removed while decoding
    CHECK(executor.Pending() == 0);
    CHECK(store.Counts().jobsInFlight == 1);
    TheScript().Open("a");
    running.join();
    CHECK(store.Counts().jobsCancelled == 1);
    CHECK(executor.Pending() == 1); // b, only now
    executor.RunAll();
    const Asset::Handle<Linked> parent = store.Request<Linked>(AssetId("p"));
    executor.RunAll();
    CHECK(StateOf(store, "d") == AssetState::Loaded);
    CHECK(Idle(store.Counts()));
    CheckEquations(store.Counts());
}

TEST_CASE("store: the in-flight limit holds with real threads") {
    Fresh fresh;
    TestContent content("in-flight-threads");
    std::vector<std::string> ids{"a", "b", "c", "d", "e"};
    for (const std::string& id : ids) content.Add(id, "probe", id + ".probe", id);
    PoolExecutor executor(4);
    Asset::AssetStoreOptions options = content.Options();
    options.maxInFlight = 2;
    Asset::AssetStore store(content.Entries(), options, &executor);
    RegisterTestLoaders(store);
    for (const std::string& id : ids) TheScript().Gate(id);
    std::vector<Asset::Handle<Probe>> handles;
    for (const std::string& id : ids) handles.push_back(store.Request<Probe>(AssetId(id)));
    REQUIRE(TheScript().WaitForCalls(2));
    std::this_thread::sleep_for(50ms); // a third start would show here
    CHECK(TheScript().Calls().size() == 2);
    for (const std::string& id : ids) TheScript().Open(id);
    REQUIRE(WaitIdle(store));
    CHECK(TheScript().Peak() <= 2);
    CHECK(store.Counts().jobsLoaded == 5);
    CheckEquations(store.Counts());
    store.Shutdown(Asset::AssetShutdown::Discard);
    executor.Stop();
}

TEST_CASE("store: a job decoding does not block a request") {
    Fresh fresh;
    TestContent content("decoding-does-not-block");
    content.Add("slow", "probe", "slow.probe", "s").Add("other", "probe", "other.probe", "o");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    TheScript().Gate("slow");
    const Asset::Handle<Probe> slow = store.Request<Probe>(AssetId("slow"));
    std::thread job = executor.StartNext();
    REQUIRE(TheScript().WaitForCalls(1));

    std::mutex mutex;
    std::condition_variable done;
    bool returned = false;
    std::thread requester([&] {
        const Asset::Handle<Probe> other = store.Request<Probe>(AssetId("other"));
        const std::lock_guard guard(mutex);
        returned = true;
        done.notify_all();
    });
    bool inTime = false;
    {
        std::unique_lock lock(mutex);
        inTime = done.wait_for(lock, kBound, [&] { return returned; });
    }
    CHECK_MESSAGE(inTime, "a request waited for a job that was decoding");
    // Always let go and join, so a failure here is this check and not a hang.
    TheScript().Open("slow");
    job.join();
    requester.join();
    executor.RunAll();
    CHECK(store.Read(slow) != nullptr);
}

TEST_CASE("store: the store holds no lock while it submits, destroys a value or reads settings") {
    Fresh fresh;
    TestContent content("no-lock-callbacks");
    content.Add("x", "probe", "x.probe", "x-bytes");
    content.Add("p", "linked", "p.links", "probe:d").Add("d", "probe", "d.probe", "d");
    content.Add("t", "text", "t.gyo", "GYOTXT\nt", std::string(R"({"k":1})"), std::string("gyotxt"));
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    TheHooks().store = &store;
    executor.onSubmit = [] { CallStoreFromHook("executor Submit"); };

    SetHookLabel("request");
    std::optional<Asset::Handle<Probe>> x = store.Request<Probe>(AssetId("x"));
    executor.onSubmit = nullptr;
    executor.RunAll();

    executor.onSubmit = [] { CallStoreFromHook("executor Submit"); };
    const Asset::Handle<Linked> parent = store.Request<Linked>(AssetId("p"));
    SetHookLabel("completion");
    executor.RunAll(); // p's job submits d's job when it finishes
    executor.onSubmit = nullptr;
    CHECK(StateOf(store, "d") == AssetState::Loaded);

    SetHookLabel("maintenance");
    TheHooks().destructor = true;
    const int destroyed = TheDestructions().count.load();
    x.reset();
    store.Pump();
    CHECK(TheDestructions().count.load() == destroyed + 1);
    TheHooks().destructor = false;

    SetHookLabel("registration");
    TheHooks().settings = true;
    REQUIRE(store.Loaders().Register<GyoTextLoader>());
    TheHooks().settings = false;
    TheHooks().store = nullptr;
}

TEST_CASE("store: the source digest is the SHA-256 of the bytes read, or not computed") {
    Fresh fresh;
    TestContent content("digest");
    content.Add("a", "probe", "a.probe", "same").Add("b", "probe", "b.probe", "same").Add("c", "probe", "c.probe",
                                                                                           "samf");
    ControlledExecutor executor;
    SUBCASE("on") {
        Asset::AssetStore store(content.Entries(), content.Options(), &executor);
        RegisterTestLoaders(store);
        std::vector<Asset::Handle<Probe>> handles;
        for (const char* id : {"a", "b", "c"}) handles.push_back(store.Request<Probe>(AssetId(id)));
        executor.RunAll();
        const auto snapshot = store.Snapshot();
        const std::string same = "same";
        const std::string expected =
            GYO::Engine::Base::Sha256({reinterpret_cast<const std::byte*>(same.data()), same.size()});
        REQUIRE(snapshot.Find(AssetId("a"))->sourceDigest.has_value());
        CHECK(*snapshot.Find(AssetId("a"))->sourceDigest == expected);
        CHECK(snapshot.Find(AssetId("a"))->sourceDigest == snapshot.Find(AssetId("b"))->sourceDigest);
        CHECK(snapshot.Find(AssetId("a"))->sourceDigest != snapshot.Find(AssetId("c"))->sourceDigest);
    }
    SUBCASE("off") {
        Asset::AssetStoreOptions options = content.Options();
        options.sourceDigest = false;
        Asset::AssetStore store(content.Entries(), options, &executor);
        RegisterTestLoaders(store);
        const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("a"));
        executor.RunAll();
        CHECK(store.Read(handle) != nullptr);
        CHECK_MESSAGE(!store.Snapshot().Find(AssetId("a"))->sourceDigest.has_value(),
                      "the digest is computed although it is off");
    }
}

TEST_CASE("store: id-level failures of a job carry their codes") {
    Fresh fresh;
    TestContent content("job-failures");
    content.Add("missing", "probe", "missing.probe");
    content.Add("large", "probe", "large.probe", std::string(2000, 'x'));
    content.Add("limited", "text", "limited.txt", std::string(20, 'x'));
    content.Add("told", "probe", "told.probe", "t");
    content.Add("throws", "probe", "throws.probe", "throw");
    content.Add("notutf8", "text", "notutf8.txt", "\xff");
    ControlledExecutor executor;
    Asset::AssetStoreOptions options = content.Options();
    options.byteLimits.push_back(Asset::AssetByteLimit{"text", "txt", 10});
    Asset::AssetStore store(content.Entries(), options, &executor);
    RegisterTestLoaders(store);
    TheScript().FailNext("told");
    std::vector<Asset::Handle<Probe>> probes;
    for (const char* id : {"missing", "large", "told", "throws"}) probes.push_back(store.Request<Probe>(AssetId(id)));
    const Asset::Handle<Asset::Text> limited = store.Request<Asset::Text>(AssetId("limited"));
    const Asset::Handle<Asset::Text> notUtf8 = store.Request<Asset::Text>(AssetId("notutf8"));
    executor.RunAll();
    CHECK(FailureOf(store, "missing") == AssetLoadFailureCode::NotFound);
    CHECK(FailureOf(store, "large") == AssetLoadFailureCode::TooLarge);
    CHECK_MESSAGE(FailureOf(store, "limited") == AssetLoadFailureCode::TooLarge, "the byte limit override is ignored");
    CHECK(FailureOf(store, "told") == AssetLoadFailureCode::LoaderFailed);
    CHECK(FailureOf(store, "throws") == AssetLoadFailureCode::LoaderThrew);
    CHECK(FailureOf(store, "notutf8") == AssetLoadFailureCode::LoaderFailed);
    const auto failures = store.Snapshot().Failures();
    CHECK(failures.size() == 6);
    for (const Asset::FailureRecord& failure : failures) CHECK(failure.attempt == 1);
    CHECK(store.Counts().jobsFailed == 6);
    CheckEquations(store.Counts());
}

TEST_CASE("store: without an executor a request that needs a job is NoExecutor") {
    Fresh fresh;
    TestContent content("no-executor");
    content.Add("x", "probe", "x.probe", "x").Add("img", "image", "img.png", "i");
    content.Add("p", "linked", "p.links", "probe:x");
    Asset::AssetStore store(content.Entries(), content.Options(), nullptr);
    RegisterTestLoaders(store);
    const Asset::Handle<Probe> x = store.Request<Probe>(AssetId("x"));
    CHECK(FailureOf(store, "x") == AssetLoadFailureCode::NoExecutor);
    CHECK(store.Counts().fileReads == 0);
    const Asset::Handle<Probe> again = store.Request<Probe>(AssetId("x"));
    CHECK(FailureOf(store, "x") == AssetLoadFailureCode::NoExecutor);
    // An entry with no loader is still NoLoader.
    const Asset::Handle<Image> image = store.Request<Image>(AssetId("img"));
    CHECK(FailureOf(store, "img") == AssetLoadFailureCode::NoLoader);
    const auto counts = store.Counts();
    CHECK(counts.newLivesNoExecutor == 1);
    CHECK(counts.jobsQueued == 0);
    CheckEquations(counts);
}

TEST_CASE("store: Shutdown discards or drains") {
    Fresh fresh;
    TestContent content("shutdown");
    content.Add("a", "probe", "a.probe", "a").Add("b", "probe", "b.probe", "b").Add("c", "probe", "c.probe", "c");
    SUBCASE("discard") {
        ControlledExecutor executor;
        Asset::AssetStoreOptions options = content.Options();
        options.maxInFlight = 2;
        Asset::AssetStore store(content.Entries(), options, &executor);
        RegisterTestLoaders(store);
        std::vector<Asset::Handle<Probe>> handles;
        for (const char* id : {"a", "b", "c"}) handles.push_back(store.Request<Probe>(AssetId(id)));
        executor.RunNext(); // a loads
        store.Shutdown(Asset::AssetShutdown::Discard);
        auto counts = store.Counts();
        CHECK(counts.jobsDiscarded == 2); // b and c, submitted and not run
        CHECK(counts.jobsLoaded == 1);
        executor.RunAll(); // b's job finds the store shut down
        CHECK(store.Counts().jobsLoaded == 1);
        CHECK(store.Counts().fileReads == 1);
        CheckEquations(store.Counts());
        CHECK(StateOf(store, "a") == AssetState::NotRequested);
        handles.clear(); // pushes go nowhere
        store.Pump();
        CHECK(store.Counts().dropsTaken == 0);
    }
    SUBCASE("drain") {
        TheScript().Gate("a");
        std::thread opener([] {
            std::this_thread::sleep_for(100ms);
            TheScript().Open("a");
        });
        PoolExecutor executor(2);
        Asset::AssetStoreOptions options = content.Options();
        options.maxInFlight = 1;
        Asset::AssetStore store(content.Entries(), options, &executor);
        RegisterTestLoaders(store);
        std::vector<Asset::Handle<Probe>> handles;
        for (const char* id : {"a", "b", "c"}) handles.push_back(store.Request<Probe>(AssetId(id)));
        store.Shutdown(Asset::AssetShutdown::Drain);
        const auto counts = store.Counts();
        CHECK(counts.jobsLoaded == 3);
        CHECK(counts.jobsDiscarded == 0);
        CheckEquations(counts);
        executor.Stop();
        opener.join();
    }
}

TEST_CASE("store: Shutdown waits for a job that is already in its loader, in both modes") {
    // O-15: world_asset's OnDestroy calls Shutdown, and the work it stops must have stopped when it returns. The
    // loader waits at a gate; another thread opens it later; Shutdown must not return before that, and the job's
    // value (kept nowhere) is destroyed before it returns.
    for (const Asset::AssetShutdown mode : {Asset::AssetShutdown::Discard, Asset::AssetShutdown::Drain}) {
        Fresh fresh;
        TestContent content(mode == Asset::AssetShutdown::Discard ? "shutdown-running-discard"
                                                                  : "shutdown-running-drain");
        content.Add("x", "probe", "x.probe", "x-bytes");
        ControlledExecutor executor;
        auto store = std::make_unique<Asset::AssetStore>(content.Entries(), content.Options(), &executor);
        RegisterTestLoaders(*store);
        TheScript().Gate("x");
        std::optional<Asset::Handle<Probe>> handle = store->Request<Probe>(AssetId("x"));
        std::thread job = executor.StartNext();
        REQUIRE(TheScript().WaitForCalls(1)); // the loader is running, held at the gate
        const int before = TheDestructions().count.load();
        std::atomic<bool> opened{false};
        std::thread opener([&opened] {
            std::this_thread::sleep_for(100ms);
            opened = true;
            TheScript().Open("x");
        });
        // Bounded: the gate itself lets go after 10 seconds.
        store->Shutdown(mode);
        const bool openedBeforeReturn = opened.load();
        const int destroyed = TheDestructions().count.load() - before;
        CHECK_MESSAGE(openedBeforeReturn,
                      "[as-shutdown-waits-running] Shutdown returned while a job was still in the loader");
        CHECK(destroyed == 1);
        opener.join();
        job.join();
        const auto counts = store->Counts();
        // Discard: the job in the loader counts as discarded. Drain: it finished before the store closed.
        CHECK(counts.jobsLoaded == (mode == Asset::AssetShutdown::Drain ? 1u : 0u));
        CHECK(counts.jobsDiscarded == (mode == Asset::AssetShutdown::Discard ? 1u : 0u));
        CheckEquations(counts);
        handle.reset();
        store.reset();
    }
}

TEST_CASE("store: the last holder of a value on another thread destroys it, once") {
    Fresh fresh;
    TestContent content("destroy-elsewhere");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    std::shared_ptr<const Probe> value;
    {
        const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("x"));
        executor.RunAll();
        value = store.Read(handle);
    }
    store.Pump();
    CHECK(StateOf(store, "x") == AssetState::NotRequested);
    const int before = TheDestructions().count.load();
    std::thread::id other;
    std::thread holder([&value, &other] {
        other = std::this_thread::get_id();
        value.reset();
    });
    holder.join();
    CHECK(TheDestructions().count.load() == before + 1);
    const std::lock_guard guard(TheDestructions().mutex);
    CHECK(TheDestructions().lastThread == other);
}

TEST_CASE("store: a Handle outlives its store") {
    Fresh fresh;
    TestContent content("handle-outlives");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    std::optional<Asset::Handle<Probe>> handle;
    {
        Asset::AssetStore store(content.Entries(), content.Options(), &executor);
        RegisterTestLoaders(store);
        handle = store.Request<Probe>(AssetId("x"));
        executor.RunAll();
    }
    const Asset::Handle<Probe> copy = *handle;
    CHECK(copy == *handle);
    handle.reset(); // nothing to push to
    CHECK(copy.Id() == AssetId("x"));
}

TEST_CASE("store: the version changes with every info and a pull is skipped when it did not") {
    Fresh fresh;
    TestContent content("version");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    const std::uint64_t start = store.Version();
    CHECK_FALSE(store.PullIfChanged(start).has_value());
    std::optional<Asset::Handle<Probe>> handle = store.Request<Probe>(AssetId("x"));
    const std::uint64_t requested = store.Version();
    CHECK(requested != start);
    executor.RunAll();
    const std::uint64_t loaded = store.Version();
    CHECK(loaded != requested);
    const auto pulled = store.PullIfChanged(requested);
    REQUIRE(pulled.has_value());
    CHECK(pulled->Version() == loaded);
    CHECK(pulled->State(AssetId("x")) == AssetState::Loaded);
    CHECK_MESSAGE(!store.PullIfChanged(loaded).has_value(), "a pull with the current version copied the infos");
    handle.reset();
    store.Pump();
    CHECK_MESSAGE(store.Version() != loaded, "removing an info did not change the version");
}

TEST_CASE("store: a Handle of another store reads as null") {
    Fresh fresh;
    TestContent content("other-store");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore first(content.Entries(), content.Options(), &executor);
    Asset::AssetStore second(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(first);
    RegisterTestLoaders(second);
    const Asset::Handle<Probe> mine = first.Request<Probe>(AssetId("x"));
    const Asset::Handle<Probe> theirs = second.Request<Probe>(AssetId("x"));
    executor.RunAll();
    // Same entry index, same life, both Loaded: only the core tells the stores apart.
    REQUIRE(first.Read(mine) != nullptr);
    REQUIRE(second.Read(theirs) != nullptr);
    CHECK_MESSAGE(second.Read(mine) == nullptr, "[as-store-read-other-store] a store read a Handle of another store");
}

TEST_CASE("store: a value of another C++ type with the same type name reads as null") {
    Fresh fresh;
    TestContent content("same-type-name");
    content.Add("twin", "probe", "twin.bin", "t", std::nullopt, std::string("twin"));
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    REQUIRE(store.Loaders().Register<ProbeTwinLoader>()); // only ProbeTwin has a loader for "probe"
    const Asset::Handle<Probe> handle = store.Request<Probe>(AssetId("twin"));
    CHECK(handle.RequestFailure() == nullptr);
    executor.RunAll();
    CHECK(StateOf(store, "twin") == AssetState::Loaded);
    CHECK_MESSAGE(store.Read(handle) == nullptr, "a value read as a C++ type it is not");
    CHECK(store.Snapshot().Find(AssetId("twin"))->Value<ProbeTwin>() != nullptr);
}

// ---- Added values (AssetStore::Add; Bevy's Assets::insert with an AssetId::Uuid) ----

TEST_CASE("store: an added value is Loaded at once under its key's id, with no job, no file and an id no catalog may hold") {
    Fresh fresh;
    TestContent content("add-loaded");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    const std::uint64_t before = store.Version();
    const Asset::Handle<Probe> added = Added(store, "made", Probe("made"));
    CHECK(added.RequestFailure() == nullptr);
    const std::shared_ptr<const Probe> value = store.Read(added);
    REQUIRE_MESSAGE(value != nullptr, "an added value was not Loaded at once");
    CHECK(value->Bytes() == "made");
    CHECK(added.Id() == Asset::AddedAssetId("made"));
    CHECK(Asset::IsAddedAssetId(added.Id().Text()));
    CHECK_MESSAGE(!Asset::IsValidAssetId(added.Id().Text()), "an added value's id is one a catalog may hold: "
                                                                 << added.Id().Text());
    CHECK(store.Version() > before);
    CHECK(executor.Submitted() == 0);
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    const Asset::AssetRecord* record = snapshot.Find(added.Id());
    REQUIRE(record != nullptr);
    CHECK(record->state == AssetState::Loaded);
    CHECK(record->type == "probe");
    CHECK(record->life >= Asset::kFirstLife);
    CHECK(record->revision == 1);
    CHECK(record->Value<Probe>() == value);
    const auto counts = store.Counts();
    CHECK(counts.adds == 1);
    CHECK(counts.addsNew == 1);
    CHECK(counts.addedAlive == 1);
    CHECK(counts.fileReads == 0);
    CHECK(counts.requests == 0);
    CheckEquations(counts);
}

TEST_CASE("store: a request of an added value's id shares it while it is alive; once removed the id is unknown") {
    Fresh fresh;
    TestContent content("add-request");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const AssetId id = Asset::AddedAssetId("made");
    std::shared_ptr<const Probe> value;
    {
        const Asset::Handle<Probe> added = Added(store, "made", Probe("made"));
        value = store.Read(added);
        const Asset::Handle<Probe> requested = store.Request<Probe>(id);
        CHECK(requested.RequestFailure() == nullptr);
        CHECK(store.Read(requested) == value);
        CHECK(store.Counts().hits == 1);
        const Asset::Handle<Linked> wrong = store.Request<Linked>(id);
        REQUIRE(wrong.RequestFailure() != nullptr);
        CHECK(wrong.RequestFailure()->code == AssetLoadFailureCode::TypeMismatch);
    }
    store.Pump();
    {
        const auto counts = store.Counts();
        REQUIRE_MESSAGE(counts.addedRemoved == 1, "[as-store-add-removal-uncounted] the removal was not counted as an "
                                                  "added value's: " << counts.addedRemoved);
        CHECK(counts.removals == 1);
        CHECK(counts.addedAlive == 0);
    }
    CHECK(store.Probe(id).state == AssetState::NotRequested);
    const Asset::Handle<Probe> gone = store.Request<Probe>(id);
    REQUIRE_MESSAGE(gone.RequestFailure() != nullptr, "the id of a removed added value was requested into a new life");
    CHECK(gone.RequestFailure()->code == AssetLoadFailureCode::UnknownId);
    CHECK(store.Snapshot().Find(id) == nullptr);
    const auto counts = store.Counts();
    CHECK(counts.newLives == 0);
    CHECK(executor.Submitted() == 0);
    CheckEquations(counts);
}

TEST_CASE("store: a request after the last Handle of an added value went and before maintenance revives it") {
    Fresh fresh;
    TestContent content("add-revive");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    {
        const Asset::Handle<Probe> added = Added(store, "made", Probe("made"));
    }
    const Asset::Handle<Probe> again = store.Request<Probe>(Asset::AddedAssetId("made"));
    CHECK(store.Counts().revives == 1);
    CHECK(store.Probe(again.Id()).dropsToSkip == 1);
    store.Pump(); // the old body's drop uses up the skip
    const std::shared_ptr<const Probe> value = store.Read(again);
    REQUIRE_MESSAGE(value != nullptr, "an added value went after a revival");
    CHECK(value->Bytes() == "made");
    CHECK(store.Counts().addedRemoved == 0);
    CheckEquations(store.Counts());
}

TEST_CASE("store: an Add of a key alive under the same type replaces its value, and its Handles read the new one") {
    Fresh fresh;
    TestContent content("add-replace");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const Asset::Handle<Probe> first = Added(store, "k", Probe("one"));
    const std::uint64_t life = store.Probe(first.Id()).life;
    const std::uint64_t before = store.Version();
    // The value replaced is destroyed after the lock is released (a destructor that calls the store does not assert).
    TheHooks().store = &store;
    TheHooks().destructor = true;
    SetHookLabel("replacing Add");
    const int destroyed = TheDestructions().count.load();
    const Asset::Handle<Probe> second = Added(store, "k", Probe("two"));
    TheHooks().destructor = false;
    TheHooks().store = nullptr;
    CHECK(TheDestructions().count.load() == destroyed + 1);
    CHECK(second.Id() == first.Id());
    REQUIRE(store.Read(first) != nullptr);
    CHECK_MESSAGE(store.Read(first)->Bytes() == "two",
                  "[as-store-add-replace-new] a Handle of the key reads the value it had: " << store.Read(first)->Bytes());
    CHECK(store.Read(second)->Bytes() == "two");
    CHECK(store.Version() > before);
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    CHECK(snapshot.Records().size() == 1);
    REQUIRE(snapshot.Find(first.Id()) != nullptr);
    CHECK(snapshot.Find(first.Id())->revision == 2);
    CHECK_MESSAGE(snapshot.Find(first.Id())->life == life, "a replaced value changed its life");
    const auto counts = store.Counts();
    CHECK(counts.addsNew == 1);
    CHECK(counts.addsReplaced == 1);
    CHECK(counts.addedAlive == 1);
    CheckEquations(counts);
}

TEST_CASE("store: an Add of a key whose last Handle went before maintenance replaces its value and holds it again") {
    Fresh fresh;
    TestContent content("add-replace-revive");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    {
        const Asset::Handle<Probe> first = Added(store, "k", Probe("one"));
    }
    const Asset::Handle<Probe> second = Added(store, "k", Probe("two"));
    CHECK(store.Probe(second.Id()).dropsToSkip == 1);
    store.Pump(); // the first body's drop uses up the skip
    REQUIRE_MESSAGE(store.Read(second) != nullptr, "a value added again over a dropped one went at maintenance");
    CHECK(store.Read(second)->Bytes() == "two");
    CHECK(store.Counts().addedRemoved == 0);
    CheckEquations(store.Counts());
}

TEST_CASE("store: after the last Handle went and maintenance, an Add of the key is a new value with a life it never "
          "had, whatever other keys were put in between") {
    Fresh fresh;
    TestContent content("add-again");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const AssetId a = Asset::AddedAssetId("a");
    std::uint64_t firstLife = Asset::kNoLife;
    {
        const Asset::Handle<Probe> first = Added(store, "a", Probe("one"));
        firstLife = store.Probe(a).life;
    }
    store.Pump();
    CHECK(store.Probe(a).state == AssetState::NotRequested);
    // Another key is put in where the first value was, then the first key again.
    const Asset::Handle<Probe> other = Added(store, "b", Probe("other"));
    const Asset::Handle<Probe> second = Added(store, "a", Probe("two"));
    CHECK(second.Id() == a);
    REQUIRE(store.Read(second) != nullptr);
    CHECK(store.Read(second)->Bytes() == "two");
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    REQUIRE(snapshot.Find(a) != nullptr);
    REQUIRE(snapshot.Find(other.Id()) != nullptr);
    // (id, life, revision) names one value: the new value of a has revision 1 again, so its life tells it from the
    // first one.
    CHECK(snapshot.Find(a)->revision == 1);
    CHECK_MESSAGE(snapshot.Find(a)->life > firstLife,
                  "[as-store-add-life-reused] a key put in again has a life it had: " << snapshot.Find(a)->life);
    CHECK_MESSAGE(snapshot.Find(a)->life != snapshot.Find(other.Id())->life,
                  "[as-store-add-life-reused] two added values have one life");
    store.Pump(); // nothing of the first value is left to remove the second one
    CHECK(store.Read(second) != nullptr);
    const auto counts = store.Counts();
    CHECK(counts.addsNew == 3);
    CHECK(counts.addsReplaced == 0);
    CHECK(counts.addedRemoved == 1);
    CHECK(counts.addedAlive == 2);
    CheckEquations(counts);
}

TEST_CASE("store: an Add of a key alive under another type name is refused with TypeMismatch") {
    Fresh fresh;
    TestContent content("add-key-type");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const Asset::Handle<Probe> first = Added(store, "k", Probe("one"));
    const auto other = store.Add("k", Linked{"other", {}});
    REQUIRE_MESSAGE(!other,
                    "[as-store-add-key-type-unchecked] a key alive under another type name took a value of another type");
    CHECK(other.error().code == Asset::AssetAddFailureCode::TypeMismatch);
    CHECK(std::string(Asset::ToString(other.error().code)) == "TypeMismatch");
    REQUIRE(store.Read(first) != nullptr);
    CHECK(store.Read(first)->Bytes() == "one");
    CHECK(store.Snapshot().Find(first.Id())->revision == 1);
    const auto counts = store.Counts();
    CHECK(counts.adds == 2);
    CHECK(counts.addsRefused == 1);
    CHECK(counts.requestFailures == 0);
    CheckEquations(counts);
}

TEST_CASE("store: a type name belongs to one C++ type, whether a loader or an Add declared it") {
    Fresh fresh;
    TestContent content("add-type-name");
    ControlledExecutor executor;
    SUBCASE("an Add, then an Add of another C++ type with that type name") {
        Asset::AssetStore store(content.Entries(), content.Options(), &executor);
        const Asset::Handle<Probe> probe = Added(store, "a", Probe("a"));
        const auto twin = store.Add("b", ProbeTwin{"b"});
        REQUIRE_MESSAGE(!twin, "[as-store-add-type-name-unchecked] a type name another C++ type declared took a value");
        CHECK(twin.error().code == Asset::AssetAddFailureCode::TypeNameTaken);
        CHECK(std::string(Asset::ToString(twin.error().code)) == "TypeNameTaken");
        CHECK(store.Probe(Asset::AddedAssetId("b")).state == AssetState::NotRequested);
        CHECK(store.Counts().addsRefused == 1);
        CheckEquations(store.Counts());
    }
    SUBCASE("a loader, then an Add of another C++ type with its type name") {
        Asset::AssetStore store(content.Entries(), content.Options(), &executor);
        REQUIRE(store.Loaders().Register<ProbeTwinLoader>());
        const auto probe = store.Add("a", Probe("a"));
        REQUIRE_MESSAGE(!probe,
                        "[as-store-add-type-name-unchecked] a type name a loader declared took a value of another type");
        CHECK(probe.error().code == Asset::AssetAddFailureCode::TypeNameTaken);
        // One message for the one rule, whether a loader or an Add is refused.
        Asset::AssetStore other(content.Entries(), content.Options(), &executor);
        const Asset::Handle<Probe> first = Added(other, "a", Probe("a"));
        const auto registered = other.Loaders().Register<ProbeTwinLoader>();
        REQUIRE(!registered);
        CHECK(registered.error().message == probe.error().message);
    }
}

TEST_CASE("store: a type name belongs to one C++ type, so an Add's type name refuses a later loader of another") {
    Fresh fresh;
    TestContent content("add-type-name-loader");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const Asset::Handle<Probe> probe = Added(store, "a", Probe("a"));
    const auto registered = store.Loaders().Register<ProbeTwinLoader>();
    REQUIRE_MESSAGE(!registered,
                    "[as-store-add-type-name-undeclared] an Add did not declare its type name for its C++ type");
    CHECK(registered.error().code == Asset::LoaderRegistrationFailureCode::TypeNameTaken);
    CHECK(store.Read(probe) != nullptr);
}

TEST_CASE("store: two stores hold their own values under one key") {
    Fresh fresh;
    TestContent content("add-two-stores");
    ControlledExecutor executor;
    Asset::AssetStore first(content.Entries(), content.Options(), &executor);
    Asset::AssetStore second(content.Entries(), content.Options(), &executor);
    const Asset::Handle<Probe> mine = Added(first, "k", Probe("mine"));
    const Asset::Handle<Probe> theirs = Added(second, "k", Probe("theirs"));
    CHECK(mine.Id() == theirs.Id());
    REQUIRE(first.Read(mine) != nullptr);
    REQUIRE(second.Read(theirs) != nullptr);
    CHECK(first.Read(mine)->Bytes() == "mine");
    CHECK(second.Read(theirs)->Bytes() == "theirs");
    CHECK(first.Read(theirs) == nullptr);
}

TEST_CASE("store: Reload and ChangedSinceRead do not touch an added value") {
    Fresh fresh;
    TestContent content("add-reload");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const Asset::Handle<Probe> added = Added(store, "made", Probe("made"));
    store.Reload(added.Id());
    CHECK(store.Counts().reloadsIgnored == 1);
    CHECK(store.ChangedSinceRead().empty());
    CHECK(executor.Submitted() == 0);
    CHECK(store.Read(added)->Bytes() == "made");
    CHECK(store.Snapshot().Find(added.Id())->revision == 1);
    CheckEquations(store.Counts());
}

TEST_CASE("store: a reference to an added value's id fails at the edge with ReferenceToAddedValue, alive or not") {
    Fresh fresh;
    TestContent content("add-reference");
    content.Add("p", "linked", "p.links", "probe:+k\nprobe:+never\n");
    ControlledExecutor executor(ControlledExecutor::Mode::RunNow);
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);
    const Asset::Handle<Probe> added = Added(store, "k", Probe("made"));
    const Asset::Handle<Linked> parent = store.Request<Linked>(AssetId("p"));
    REQUIRE(StateOf(store, "p") == AssetState::Loaded);
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    const Asset::AssetRecord* record = snapshot.Find(AssetId("p"));
    REQUIRE(record != nullptr);
    REQUIRE(record->edges.size() == 2);
    CHECK(record->edges[0].target == added.Id());
    CHECK(record->edges[1].target == Asset::AddedAssetId("never"));
    for (const Asset::AssetEdge& edge : record->edges) {
        CAPTURE(edge.target.Text());
        CHECK(edge.status == Asset::EdgeStatus::Failed);
        REQUIRE(edge.failure.has_value());
        CHECK_MESSAGE(*edge.failure == AssetLoadFailureCode::ReferenceToAddedValue,
                      "[as-store-edge-added-id] a reference to an added value's id is " << Asset::ToString(*edge.failure));
    }
    CHECK(std::string(Asset::ToString(AssetLoadFailureCode::ReferenceToAddedValue)) == "ReferenceToAddedValue");
    const auto counts = store.Counts();
    CHECK(counts.referenceFailures == 2);
    CHECK(counts.hits == 0);
    CheckEquations(counts);
}

TEST_CASE("store: after shutdown an added value is not kept, its id is unknown and an Add is refused with "
          "StoreClosed") {
    Fresh fresh;
    TestContent content("add-shutdown");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const Asset::Handle<Probe> before = Added(store, "before", Probe("before"));
    store.Shutdown(Asset::AssetShutdown::Discard);
    CHECK(store.Read(before) == nullptr);
    const Asset::Handle<Probe> requested = store.Request<Probe>(before.Id());
    REQUIRE_MESSAGE(requested.RequestFailure() != nullptr, "an added value's id was requested after shutdown");
    CHECK(requested.RequestFailure()->code == AssetLoadFailureCode::UnknownId);
    const auto after = store.Add("after", Probe("after"));
    REQUIRE_MESSAGE(!after, "[as-store-add-closed-accepted] an Add after shutdown was taken");
    CHECK(after.error().code == Asset::AssetAddFailureCode::StoreClosed);
    CHECK(std::string(Asset::ToString(after.error().code)) == "StoreClosed");
    CHECK(store.Probe(Asset::AddedAssetId("after")).state == AssetState::NotRequested);
    const auto counts = store.Counts();
    CHECK(counts.adds == 2);
    CHECK(counts.addsNew == 1);
    CHECK(counts.addsRefused == 1);
    CHECK(counts.addedDiscarded == 1);
    CHECK(counts.addedAlive == 0);
    CHECK(counts.requests == 1);
    CHECK(counts.requestFailures == 1);
    CheckEquations(counts);
}

TEST_CASE("store: Probe reads an added value while it is alive, and nothing for an id in the form never added") {
    Fresh fresh;
    TestContent content("add-probe");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    const AssetId id = Asset::AddedAssetId("made");
    {
        const Asset::Handle<Probe> added = Added(store, "made", Probe("made"));
        const Asset::AssetProbe probe = store.Diagnostics().Probe(id);
        CHECK(probe.state == AssetState::Loaded);
        CHECK(probe.life == store.Snapshot().Find(id)->life);
        CHECK(probe.attempts == 0);
        CHECK(probe.dropsToSkip == 0);
    }
    const Asset::Handle<Probe> again = store.Request<Probe>(id); // a revival: the old body's drop is skipped
    CHECK(store.Probe(id).state == AssetState::Loaded);
    CHECK(store.Probe(id).dropsToSkip == 1);
    CHECK(store.Probe(Asset::AddedAssetId("never")).state == AssetState::NotRequested);
    CHECK(store.Probe(Asset::AddedAssetId("never")).life == Asset::kNoLife);
    CheckEquations(store.Counts());
}

TEST_CASE("store: an added value's id is the mark and its key, any non-empty text, and no catalog id has that form") {
    for (const char* key : {"k", "/content/ui/icon one.png", "C:\\content\\icon.png", "a:b", "\xe7\x94\xbb.png", "+"}) {
        CAPTURE(key);
        const AssetId id = Asset::AddedAssetId(key);
        CHECK(id.Text() == Asset::kAddedAssetIdMark + std::string(key));
        CHECK(Asset::IsAddedAssetId(id.Text()));
        CHECK(!Asset::IsValidAssetId(id.Text()));
    }
    for (const std::string& text :
         {std::string(), std::string(1, Asset::kAddedAssetIdMark), "a" + std::string(1, Asset::kAddedAssetIdMark) + "b",
          std::string("a.b"), " " + std::string(1, Asset::kAddedAssetIdMark) + "k"}) {
        CAPTURE(text);
        CHECK(!Asset::IsAddedAssetId(text));
    }
    GYO_CHECK_ASSERTS(Asset::AddedAssetId(""));
}

TEST_CASE("store: the snapshot lists the catalog's records, then the added values in id order, whatever the order they went in") {
    Fresh fresh;
    TestContent content("add-snapshot-order");
    content.Add("x", "probe", "x.probe", "x-bytes");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    const Asset::Handle<Probe> catalog = store.Request<Probe>(Asset::AssetId("x"));
    const Asset::Handle<Probe> c = Added(store, "c", Probe("c"));
    const Asset::Handle<Probe> a = Added(store, "a", Probe("a"));
    const Asset::Handle<Probe> b = Added(store, "b", Probe("b"));
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    std::vector<std::string> ids;
    for (const Asset::AssetRecord& record : snapshot.Records()) ids.emplace_back(record.id.Text());
    const std::vector<std::string> expected{"x", Asset::AddedAssetId("a").Text(), Asset::AddedAssetId("b").Text(),
                                            Asset::AddedAssetId("c").Text()};
    CHECK_MESSAGE(ids == expected,
                  "[as-store-add-snapshot-order] the added values are not listed in id order after the catalog's");
}

TEST_CASE("store: an Add with an empty key is a Programmer Error that changes nothing of the store") {
    Fresh fresh;
    TestContent content("add-empty-key");
    ControlledExecutor executor;
    Asset::AssetStore store(content.Entries(), content.Options(), &executor);
    RegisterTestLoaders(store);

    const std::uint64_t before = store.Version();
    GYO_CHECK_ASSERTS(store.Add<Probe>("", Probe("x")));
    CHECK_MESSAGE(store.Version() == before, "[as-store-add-empty-key-late] the refused Add changed the store's version");
    const Asset::AssetStoreCounts counts = store.Counts();
    CHECK_MESSAGE(counts.adds == 0, "[as-store-add-empty-key-late] the refused Add was counted: " << counts.adds);
    CHECK(counts.addsNew == 0);
    CheckEquations(counts);
    // The store goes on taking Adds afterwards.
    CHECK(static_cast<bool>(store.Add<Probe>("k", Probe("k"))));
}

TEST_CASE("store: a catalog entry whose id is in the form of an added value's is a Programmer Error") {
    Fresh fresh;
    TestContent content("add-catalog-form");
    content.Add(Asset::AddedAssetId("k").Text(), "probe", "x.probe", "x");
    ControlledExecutor executor;
    GYO_CHECK_ASSERTS(Asset::AssetStore(content.Entries(), content.Options(), &executor));
}
