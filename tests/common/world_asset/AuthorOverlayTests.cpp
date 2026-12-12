// The value a Module reads from data (AuthorOverlay.hpp): the engine's, the author's file over it, again after each
// reload. The author's file is a text asset; the value keeps the engine's head and takes the file as its body.
#include "WorldAssetSupport.hpp"

#include "engine/os/Files.hpp"
#include "engine/world_asset/AssetWatch.hpp"
#include "engine/world_asset/AuthorOverlay.hpp"

#include <chrono>
#include <deque>
#include <memory>
#include <mutex>

using namespace WorldAssetTest;

namespace {

struct Greeting final {
    static constexpr bool kInSummary = false;
    std::string head;
    std::string body;
};

Greeting ApplyGreeting(const Greeting& base, const Text& patch) { return Greeting{base.head, patch.Bytes()}; }

using Status = WA::AuthorOverlayStatus;
using GreetingState = WA::AuthorOverlayState<Greeting>;
using GreetingSource = WA::AuthorOverlaySource<Greeting, Text>;

const Greeting kEngine{"engine head", "engine body"};

// A World reading Greeting: from the engine's alone (asset empty), or with the author's file of that id over it.
O::WorldDescription GreetingWorld(std::string asset) {
    O::WorldDescription world = AuthorWorld("W", [asset](O::WorldSetup& s) {
        K::Registrar& r = s.Registrar();
        r.Resource<Greeting>({.name = "Greeting"});
        r.Resource<GreetingState>({.name = "GreetingState"});
        if (asset.empty()) return;
        r.Resource<GreetingSource>({.name = "GreetingSource"});
        r.AddSystem<&WA::LoadAuthorOverlay<Greeting, Text, &ApplyGreeting>>(
            InMain("LoadGreeting", O::DefaultSchedules::update));
    });
    world.prepare.push_back([asset](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        w.SetResource(kEngine);
        w.SetResource(GreetingState{.status = asset.empty() ? Status::EngineOnly : Status::Waiting, .failure = {}});
        if (!asset.empty()) w.SetResource(GreetingSource{kEngine, asset});
        return {};
    });
    return world;
}

// A source of changes the test queues (no OS watch).
class Changes final {
public:
    void Changed(std::string path) {
        GYO::Engine::OS::FileWatchDrain drain;
        drain.changes.push_back({std::move(path), GYO::Engine::OS::FileChangeKind::Changed});
        const std::lock_guard guard(state_->mutex);
        state_->queued.push_back(std::move(drain));
    }
    [[nodiscard]] WA::AssetWatchOptions Options() const {
        WA::AssetWatchOptions options;
        options.enabled = true;
        options.source = [state = state_] {
            const std::lock_guard guard(state->mutex);
            if (state->queued.empty()) return GYO::Engine::OS::FileWatchDrain{};
            GYO::Engine::OS::FileWatchDrain drain = std::move(state->queued.front());
            state->queued.pop_front();
            return drain;
        };
        return options;
    }

private:
    struct State {
        std::mutex mutex;
        std::deque<GYO::Engine::OS::FileWatchDrain> queued;
    };
    std::shared_ptr<State> state_ = std::make_shared<State>();
};

std::unique_ptr<O::Product> GreetingProduct(const std::string& name, const Content& content,
                                            Asset::AssetExecutor& executor, const std::string& asset,
                                            const WA::AssetWatchOptions watch = {}) {
    O::ProductDescription description;
    description.name = name;
    WA::AssetOptions options;
    options.contentRoot = content.Root();
    options.executor = &executor;
    options.watch = watch;
    description.options.Set(options);
    description.worlds.push_back(GreetingWorld(asset));
    return Build(std::move(description), Units());
}

const Greeting& GreetingOf(O::Product& product) {
    const Greeting* greeting = std::as_const(WorldOf(product, "W")).Resource<Greeting>();
    REQUIRE(greeting != nullptr);
    return *greeting;
}
const GreetingState& StateOf(O::Product& product) {
    const GreetingState* state = std::as_const(WorldOf(product, "W")).Resource<GreetingState>();
    REQUIRE(state != nullptr);
    return *state;
}

// As the assembler writes a file: a sibling, then one rename; its time moved on so the store sees a change.
void ReplaceFile(const Content& content, const std::string& path, const std::string& bytes) {
    content.WriteFile(path + ".tmp", bytes);
    const std::filesystem::path temporary = std::filesystem::path(content.Root()) / (path + ".tmp");
    std::filesystem::last_write_time(temporary, std::filesystem::last_write_time(temporary) + std::chrono::seconds{5});
    REQUIRE(GYO::Engine::OS::Files::RenameReplacing(content.Root() + "/" + path + ".tmp", content.Root() + "/" + path));
}

} // namespace

TEST_CASE("overlay: without the author's file the engine's value is used") {
    Fresh fresh;
    Content content("overlay-engine");
    content.Write();
    AssetTest::ControlledExecutor executor;
    auto product = GreetingProduct("overlay-engine", content, executor, "");
    Frame(*product);
    CHECK_MESSAGE(StateOf(*product).status == Status::EngineOnly, "[author-overlay-engine-only]");
    CHECK(StateOf(*product).Usable());
    CHECK(GreetingOf(*product).body == "engine body");
}

TEST_CASE("overlay: the author's file over the engine's once read, again after each reload; a failed reload keeps it") {
    Fresh fresh;
    Content content("overlay-author");
    content.Add("greeting", "text", "greeting.txt", "author body").Write();
    AssetTest::ControlledExecutor executor;
    Changes changes;
    auto product = GreetingProduct("overlay-author", content, executor, "greeting", changes.Options());
    O::Product& p = *product;

    Frame(p);
    CHECK_MESSAGE(StateOf(p).status == Status::Waiting, "[author-overlay-waiting]");
    CHECK_FALSE(StateOf(p).Usable());

    executor.RunAll();
    Frame(p);
    REQUIRE_MESSAGE(StateOf(p).status == Status::Ready, "[author-overlay-ready]");
    CHECK(StateOf(p).Usable());
    CHECK_FALSE(StateOf(p).failure.has_value());
    CHECK_MESSAGE(GreetingOf(p).head == "engine head", "[author-overlay-over-engine] the fields it does not write");
    CHECK_MESSAGE(GreetingOf(p).body == "author body", "[author-overlay-over-engine]");

    // The author's own change holds until the file changes.
    WorldOf(p, "W").ResourceMut<Greeting>()->body = "changed by the author";
    Frame(p);
    CHECK_MESSAGE(GreetingOf(p).body == "changed by the author", "[author-overlay-own-change-holds]");

    ReplaceFile(content, "greeting.txt", "reloaded body");
    changes.Changed("greeting.txt");
    Frame(p);
    executor.RunAll();
    Frame(p);
    CHECK_MESSAGE(GreetingOf(p).body == "reloaded body", "[author-overlay-reload-applied]");
    CHECK(StateOf(p).status == Status::Ready);

    std::filesystem::remove(std::filesystem::path(content.Root()) / "greeting.txt");
    changes.Changed("greeting.txt");
    Frame(p);
    executor.RunAll();
    Frame(p);
    REQUIRE_MESSAGE(StateOf(p).status == Status::ReloadFailed, "[author-overlay-reload-failed]");
    CHECK(StateOf(p).Usable());
    REQUIRE(StateOf(p).failure.has_value());
    CHECK_MESSAGE(StateOf(p).failure->detail.find("greeting") != std::string::npos,
                  "[author-overlay-reload-failed] " << StateOf(p).failure->detail);
    CHECK_MESSAGE(GreetingOf(p).body == "reloaded body", "[author-overlay-reload-failed] the value read before");

    ReplaceFile(content, "greeting.txt", "back again");
    changes.Changed("greeting.txt");
    Frame(p);
    executor.RunAll();
    Frame(p);
    CHECK_MESSAGE(StateOf(p).status == Status::Ready, "[author-overlay-reload-after-failure]");
    CHECK_FALSE(StateOf(p).failure.has_value());
    CHECK(GreetingOf(p).body == "back again");
}

TEST_CASE("overlay: an author's file that cannot be read is Failed, told, and nothing falls back to the engine's") {
    Fresh fresh;
    Content content("overlay-failed");
    content.Write();
    AssetTest::ControlledExecutor executor;
    auto product = GreetingProduct("overlay-failed", content, executor, "not.there");
    Frame(*product);
    executor.RunAll();
    Frame(*product);
    REQUIRE_MESSAGE(StateOf(*product).status == Status::Failed, "[author-overlay-failed]");
    CHECK_MESSAGE(!StateOf(*product).Usable(), "[author-overlay-no-fallback]");
    CHECK(StateOf(*product).failure.has_value());
}
