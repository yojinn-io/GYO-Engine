#include "client/FixtureView.hpp"

#include "client/BoxModel.hpp"
#include "client/GroundView.hpp"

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

std::string DeployPrompt(const world::DeployState& state, const sim::DepartureRules& departure) {
    if (!departure.together) return "[E] 出発する";
    return "[E] 出発する（" + std::to_string(state.ready) + "/" + std::to_string(state.needed) + " 人）";
}

namespace {

R::Color8 FixtureColor(const PW::FixtureShape& shape) {
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    return R::Color8{byte(shape.color.x), byte(shape.color.y), byte(shape.color.z), 255};
}

// Frame World, Main/Update, before ShowHud: when the focus is a deploy gate the Match is sending, what E would do.
K::SystemResult PromptDeploy(K::Query<K::Read<ShownFixture>> shown, K::Res<PW::GameRules> rules, K::ResMut<InteractionPrompt> prompt) {
    if (!prompt.Read().target) return {};
    const ShownFixture* found = shown.Get<ShownFixture>(*prompt.Read().target);
    if (found == nullptr || found->fixture.kind != FixtureKind::Deploy) return {};
    const std::string text = found->fixture.deploy ? DeployPrompt(*found->fixture.deploy, rules->tables.departure) : std::string();
    if (prompt.Read().text != text) prompt->text = text;
    return {};
}

// When the focus is a fixture of the kind, the prompt says text (what E does there).
void PromptAt(K::Query<K::Read<ShownFixture>>& shown, K::ResMut<InteractionPrompt>& prompt, const FixtureKind kind, const std::string_view text) {
    if (!prompt.Read().target) return;
    const ShownFixture* found = shown.Get<ShownFixture>(*prompt.Read().target);
    if (found == nullptr || found->fixture.kind != kind) return;
    if (prompt.Read().text != text) prompt->text = std::string(text);
}

// Frame World, Main/Update, before ShowHud: when the focus is a merchant, what E does (opens its talk: OpenTalk).
K::SystemResult PromptMerchants(K::Query<K::Read<ShownFixture>> shown, K::ResMut<InteractionPrompt> prompt) {
    PromptAt(shown, prompt, FixtureKind::Merchant, kMerchantPrompt);
    return {};
}

// Frame World, Main/Update, before ShowHud: when the focus is a stash chest, what E does (opens the stash page:
// OpenStash).
K::SystemResult PromptStash(K::Query<K::Read<ShownFixture>> shown, K::ResMut<InteractionPrompt> prompt) {
    PromptAt(shown, prompt, FixtureKind::Stash, kStashPrompt);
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
    K::SystemOptions options;
    options.name = std::string(PromptDeploySystem::kName);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    // After the other kinds' prompts: the focus is one target, so at most one of them writes.
    mount.after = {PromptPickupsSystem{}};
    options.mounts.push_back(mount);
    setup.Registrar().AddSystem<&PromptDeploy>(std::move(options));
    K::SystemOptions merchants;
    merchants.name = std::string(PromptMerchantsSystem::kName);
    merchants.mounts.push_back(mount);
    setup.Registrar().AddSystem<&PromptMerchants>(std::move(merchants));
    K::SystemOptions stash;
    stash.name = std::string(PromptStashSystem::kName);
    stash.mounts.push_back(mount);
    setup.Registrar().AddSystem<&PromptStash>(std::move(stash));
}

} // namespace object_fps_pvp::client
