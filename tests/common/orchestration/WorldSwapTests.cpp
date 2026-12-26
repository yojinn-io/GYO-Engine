// WorldSwap (O-8; world-generation-gate declaration revision 2, 2.1a): a World is not the one in its place while its
// prepare functions and a replacement's beforeSwap run on it, and a replacement that fails never puts it there. Cases
// are tagged [o-worldswap-...].

#include "SaveGame.hpp"

#include "engine/orchestration/WorldSwap.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace GYO::Test::Orchestration;
using namespace GYO::Test::Orchestration::Save;

namespace {

// "<where> <swappedIn>", or "<where> none" when the World has no WorldSwap.
std::string SwapText(const K::World& world) {
    const O::WorldSwap* swap = world.Resource<O::WorldSwap>();
    return swap == nullptr ? "none" : (swap->swappedIn ? "1" : "0");
}

O::PrepareFn NotePrepare() {
    return [](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        Log().push_back("prepare " + SwapText(world));
        return {};
    };
}

// In Load (a beforeSwap schedule): what the World says while it is built aside.
K::SystemResult NoteLoad(K::ExclusiveWorld<> world) {
    const auto swapped = world.Read<O::WorldSwap>([](const O::WorldSwap& swap) { return swap.swappedIn; });
    Log().push_back(std::string("load ") + (swapped && swapped->has_value() ? (**swapped ? "1" : "0") : "none"));
    return {};
}

O::ProductDescription NotingGame() {
    O::ProductDescription d = Game();
    d.worlds[0].build = [](O::WorldSetup& s) {
        Register(s);
        s.Registrar().AddSystem<&NoteLoad>(In("NoteLoad", "Load"));
    };
    return d;
}

} // namespace

TEST_CASE("O-8: WorldSwap: the World a Product starts with is the one in its place [o-worldswap-start]") {
    auto built = O::Product::Build(NotingGame(), Units().Take());
    ORCH_REQUIRE_BUILT(built);
    CHECK_MESSAGE(SwapText((*built)->World("Main").GetWorld()) == "1", "[o-worldswap-start] "
                                                                           << SwapText((*built)->World("Main").GetWorld()));
}

TEST_CASE("O-8: WorldSwap: a replacement is not in its place in its prepare functions and beforeSwap, then is [o-worldswap-before]") {
    auto built = O::Product::Build(NotingGame(), Units().Take());
    ORCH_REQUIRE_BUILT(built);
    O::Product& p = **built;
    REQUIRE(static_cast<bool>(p.RunFrame()));
    Log().clear();
    REQUIRE(static_cast<bool>(p.ReplaceWorld("Main", O::ReplaceRequest{NotePrepare(), {"Load"}})));
    CHECK_MESSAGE(Logged("prepare 0"), "[o-worldswap-before] " << Joined());
    CHECK_MESSAGE(Logged("load 0"), "[o-worldswap-before] " << Joined());
    CHECK_MESSAGE(SwapText(p.World("Main").GetWorld()) == "1", "[o-worldswap-after] once swapped in: "
                                                                    << SwapText(p.World("Main").GetWorld()));
}

TEST_CASE("O-8: WorldSwap: a replacement that fails never is in its place; the old World stays in it [o-worldswap-failed]") {
    auto built = O::Product::Build(NotingGame(), Units().Take());
    ORCH_REQUIRE_BUILT(built);
    O::Product& p = **built;
    REQUIRE(static_cast<bool>(p.RunFrame()));
    SaveData broken = TheSave();
    broken.unreadable = true;
    Log().clear();
    REQUIRE_FALSE(static_cast<bool>(p.ReplaceWorld("Main", O::ReplaceRequest{LoadInto(broken), {"Load"}})));
    CHECK_MESSAGE(!Logged("load 1"), "[o-worldswap-failed] the dropped World: " << Joined());
    CHECK_MESSAGE(SwapText(p.World("Main").GetWorld()) == "1", "[o-worldswap-failed] the old World: "
                                                                    << SwapText(p.World("Main").GetWorld()));
}
