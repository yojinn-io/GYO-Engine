#include "client/FixtureView.hpp"

#include "client/BoxModel.hpp"
#include "client/GameOrigin.hpp"
#include "client/GroundView.hpp"
#include "client/InteractionView.hpp"
#include "client/SceneLight.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

namespace object_fps_pvp::client {

namespace Math = GYO::Engine::Math;
namespace N = GYO::Engine::Net;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

std::optional<std::string> DeployPrompt(const present::UiLines& lines, const world::DeployState& state, const sim::DepartureRules& departure,
                                        const bool alone) {
    const std::string key(kInteractKey.name);
    if (alone) return present::Say(lines, present::UiLine::DeployAlone, {{"key", key}});
    if (!departure.together) return present::Say(lines, present::UiLine::Deploy, {{"key", key}});
    return present::Say(lines, present::UiLine::DeployTogether,
                        {{"key", key}, {"ready", std::to_string(state.ready)}, {"needed", std::to_string(state.needed)}});
}

namespace {

R::Color8 FixtureColor(const PW::FixtureShape& shape) {
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    return R::Color8{byte(shape.color.x), byte(shape.color.y), byte(shape.color.z), 255};
}

// Frame World, Main/Update, in FocusPromptSet: when the focus is a deploy gate the Match is sending, what the interaction key
// would do.
K::SystemResult PromptDeploy(K::Query<K::Read<ShownFixture>> shown, K::Res<PW::GameRules> rules, K::Res<InterfaceLines> lines,
                             K::Res<GameOrigin> origin, K::ResMut<FocusCard> card) {
    if (!card.Read().target) return {};
    const ShownFixture* found = shown.Get<ShownFixture>(*card.Read().target);
    if (found == nullptr || found->fixture.kind != FixtureKind::Deploy) return {};
    const std::optional<std::string> action =
        found->fixture.deploy ? DeployPrompt(lines->lines, *found->fixture.deploy, rules->tables.departure, origin->afterMulti) : std::nullopt;
    WriteCard(card, action.value_or(std::string()), {});
    return {};
}

// When the focus is a fixture of the kind, the card's action is the line (what the interaction key does there).
void PromptAt(K::Query<K::Read<ShownFixture>>& shown, const InterfaceLines& lines, K::ResMut<FocusCard>& card, const FixtureKind kind,
              const present::UiLine line) {
    if (!card.Read().target) return;
    const ShownFixture* found = shown.Get<ShownFixture>(*card.Read().target);
    if (found == nullptr || found->fixture.kind != kind) return;
    WriteCard(card, present::Say(lines.lines, line, {{"key", std::string(kInteractKey.name)}}).value_or(std::string()), {});
}

// Frame World, Main/Update, in FocusPromptSet: when the focus is a merchant, what the interaction key does (opens its talk:
// OpenTalk).
K::SystemResult PromptMerchants(K::Query<K::Read<ShownFixture>> shown, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    PromptAt(shown, *lines, card, FixtureKind::Merchant, present::UiLine::Merchant);
    return {};
}

// Frame World, Main/Update, in FocusPromptSet: when the focus is a stash chest, what the interaction key does (opens the
// stash page: OpenStash).
K::SystemResult PromptStash(K::Query<K::Read<ShownFixture>> shown, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    PromptAt(shown, *lines, card, FixtureKind::Stash, present::UiLine::Stash);
    return {};
}

// Frame World, Main/Update, in FocusPromptSet: when the focus is an extraction point, what the interaction key does (ends the
// round, taking out what the player carries).
K::SystemResult PromptExtract(K::Query<K::Read<ShownFixture>> shown, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    PromptAt(shown, *lines, card, FixtureKind::Extract, present::UiLine::Extract);
    return {};
}

// Frame World, Main/Update, in FocusPromptSet: when the focus is a loot chest, what the interaction key does (searches it
// and opens the inventory at it: OpenInventory; nothing where a search may not be done). While it is searched too: the key
// opens the inventory again.
K::SystemResult PromptChests(K::Query<K::Read<ShownFixture>> shown, K::Res<PW::GameRules> rules, K::Res<ClientView> view, K::Res<InterfaceLines> lines,
                             K::ResMut<FocusCard> card) {
    if (PW::JudgeAction({.action = PW::PlayerAction::Search, .rules = *rules, .playing = view->begun, .alive = true})) return {};
    PromptAt(shown, *lines, card, FixtureKind::Chest, present::UiLine::Search);
    return {};
}

template <typename Own>
void Gather(K::World& world, const FixtureKind kind, const bool net, std::vector<FixtureSnapshot>& fixtures) {
    if (!world.Types().ComponentIdOf<Own>()) return;
    for (const K::EntityId id : world.Keys<Own>()) {
        const Own& own = *world.Get<Own>(id);
        FixtureSnapshot fixture;
        fixture.id = id;
        fixture.kind = kind;
        fixture.shape = own.shape;
        if constexpr (std::is_same_v<Own, PW::MerchantStand>) fixture.merchant = own.merchant;
        if constexpr (std::is_same_v<Own, PW::DeployGate>) {
            const PW::DeployState* state = world.Get<PW::DeployState>(id);
            if (state != nullptr && (!net || world.Get<N::NotReceiving>(id) == nullptr)) fixture.deploy = *state;
        }
        fixtures.push_back(std::move(fixture));
    }
}

} // namespace

std::vector<FixtureSnapshot> FixturesOf(K::World& world) {
    std::vector<FixtureSnapshot> fixtures;
    const bool net = world.Types().ResourceIdOf<N::NetWorldLink>() && world.Resource<N::NetWorldLink>() != nullptr;
    Gather<PW::MerchantStand>(world, FixtureKind::Merchant, net, fixtures);
    Gather<PW::StashChest>(world, FixtureKind::Stash, net, fixtures);
    Gather<PW::DeployGate>(world, FixtureKind::Deploy, net, fixtures);
    Gather<PW::ExtractPoint>(world, FixtureKind::Extract, net, fixtures);
    Gather<PW::LootChest>(world, FixtureKind::Chest, net, fixtures);
    std::sort(fixtures.begin(), fixtures.end(), [](const FixtureSnapshot& a, const FixtureSnapshot& b) { return a.id < b.id; });
    return fixtures;
}

void ApplyFixtures(K::World& world, const WorldSnapshot& snapshot) {
    std::set<K::EntityId> pictured;
    for (const FixtureSnapshot& fixture : snapshot.fixtures) {
        pictured.insert(fixture.id);
        if (world.Get<ShownFixture>(fixture.id) == nullptr) {
            // Its box from its bottom's centre, where the scene stands it (a fixture does not move). A World's own insert
            // takes no hook: the GlobalTransform mesh_render draws by is put with the Transform.
            const T::Transform at{fixture.shape.at, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, fixture.shape.yaw)};
            world.Insert(fixture.id, at);
            world.Insert(fixture.id, T::GlobalTransform{T::ToMatrix(at)});
            R::Mesh3d mesh;
            mesh.model = BoxModel(fixture.shape.size, Math::Vec3{0.5F, 0.0F, 0.5F});
            mesh.color = FixtureColor(fixture.shape);
            world.Insert(fixture.id, MaterialOf(*world.Resource<SceneLight>(), mesh));
            world.Insert(fixture.id, std::move(mesh));
            world.Insert(fixture.id, ShownFixture{fixture});
            continue;
        }
        // A gate's count as the picture has it: none while the Match does not send it (no prompt then, as a door's).
        world.GetMut<ShownFixture>(fixture.id)->fixture.deploy = fixture.deploy;
    }
    std::vector<K::EntityId> gone;
    for (const K::EntityId id : world.Keys<ShownFixture>()) {
        if (!pictured.contains(id)) gone.push_back(id);
    }
    for (const K::EntityId id : gone) world.Despawn(id);
}

void RegisterFixtureViewTypes(O::WorldSetup& setup) { setup.Registrar().Component<ShownFixture>({.name = "object_fps_pvp.ShownFixture"}); }

void BuildFixtureView(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&PromptDeploy>(FocusPrompt("object_fps_pvp.PromptDeploy"));
    r.AddSystem<&PromptMerchants>(FocusPrompt("object_fps_pvp.PromptMerchants"));
    r.AddSystem<&PromptStash>(FocusPrompt("object_fps_pvp.PromptStash"));
    r.AddSystem<&PromptExtract>(FocusPrompt("object_fps_pvp.PromptExtract"));
    r.AddSystem<&PromptChests>(FocusPrompt("object_fps_pvp.PromptChests"));
}

} // namespace object_fps_pvp::client
