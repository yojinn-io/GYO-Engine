#pragma once

// Products of the game for its World tests: a lone Match (its players put in and steered by the test, one fixed
// step a frame) and a Match with Clients over memory links (the net Module's MemoryLink; the server's end of several
// links is HubLink, as the net Module's scenario test).

#include <cmath>
#include <doctest/doctest.h>

#include "CharacterFileSupport.hpp"
#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/NetChannels.hpp"
#include "object_fps_pvp/world/OnOff.hpp"
#include "object_fps_pvp/world/Player.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/net/Link.hpp"
#include "engine/net/MemoryLink.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/world_time/Sampling.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <chrono>
#include <deque>
#include <filesystem>
#include <functional>
#include <fstream>
#include <random>
#include <mutex>
#include <memory>
#include <optional>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::test {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace N = GYO::Engine::Net;
namespace WT = GYO::Engine::WorldTime;
namespace Math = GYO::Engine::Math;
namespace PW = object_fps_pvp::world;

// One fixed step of 1/64 s a frame, whatever the clock.
inline constexpr std::int64_t kStep = 15'625'000;

// The input that looks from an eye at a point (present, nothing pressed).
inline PW::PlayerInput LookFrom(const GYO::Engine::Math::Vec3 eye, const GYO::Engine::Math::Vec3 point) {
    const GYO::Engine::Math::Vec3 d = point - eye;
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = std::atan2(d.x, d.z);
    look.pitch = std::atan2(-d.y, std::sqrt(d.x * d.x + d.z * d.z));
    return look;
}

// The asset store's jobs run at once, on the thread that submits them: a World generates in the same number of frames
// every run (the store's results still reach a World at its apply point). A Submit made from inside a job is queued and
// run after it, never recursively (AssetExecutor's contract).
class InlineJobs final : public GYO::Engine::Asset::AssetExecutor {
public:
    void Submit(Job job) override {
        queued_.push_back(std::move(job));
        if (running_) return;
        running_ = true;
        while (!queued_.empty()) {
            Job next = std::move(queued_.front());
            queued_.pop_front();
            next();
        }
        running_ = false;
    }

private:
    std::deque<Job> queued_;
    bool running_ = false;
};

// Jobs that wait until the test runs them: the oldest (RunOne) or a chosen one (RunAt, by submission order among the
// waiting).
class HeldJobs final : public GYO::Engine::Asset::AssetExecutor {
public:
    void Submit(Job job) override {
        const std::lock_guard lock(mutex_);
        jobs_.push_back(std::move(job));
    }
    bool RunOne() { return RunAt(0); }
    bool RunAt(const std::size_t index) {
        Job job;
        {
            const std::lock_guard lock(mutex_);
            if (index >= jobs_.size()) return false;
            job = std::move(jobs_[index]);
            jobs_.erase(jobs_.begin() + static_cast<std::ptrdiff_t>(index));
        }
        job();
        return true;
    }
    std::size_t Waiting() {
        const std::lock_guard lock(mutex_);
        return jobs_.size();
    }

private:
    std::mutex mutex_;
    std::deque<Job> jobs_;
};

inline GYO::Engine::Asset::AssetExecutor& TestJobs() {
    static InlineJobs jobs;
    return jobs;
}

// The game's own content as it ships, for what is checked of its data: every weapon, item and loot table reads and names
// what is there.
inline std::shared_ptr<const PW::GameContent> ContentAsShipped() {
    static const std::shared_ptr<const PW::GameContent> content = [] {
        std::string error;
        auto loaded = PW::LoadGameContent(PVP_SHIPPED_ROOT, error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        return std::make_shared<const PW::GameContent>(std::move(*loaded));
    }();
    return content;
}

// A Product that reads the shipped content's maps (the asset store on the content root, the game's loaders).
inline void ReadShippedMaps(O::ProductDescription& description) {
    GYO::Engine::WorldAsset::AssetOptions assets;
    assets.contentRoot = PVP_CONTENT_ROOT;
    assets.executor = &TestJobs();
    description.options.Set(assets);
    description.configure = [](O::ProductSetup& setup) { PW::ConfigureGame(setup); };
}

// Runs the Product's frames until its World has generated (the map read, the walls built): a few frames.
inline void Generate(O::Product& product, const std::string_view world = "Game") {
    for (int frame = 0; frame < 64 && product.Generating(world); ++frame) REQUIRE(static_cast<bool>(product.RunFrame()));
    const PW::MapLoad* load = product.World(world).GetWorld().Resource<PW::MapLoad>();
    REQUIRE_MESSAGE(!product.Generating(world), (load != nullptr ? load->failure : std::string("no MapLoad")));
}

// The content the tests play: the shipped one, with the tests' own characters, weapons, items, loot tables and expeditions
// (data/content) in place of the shipped ones of the same names. A test may count on their values.
inline std::shared_ptr<const PW::GameContent> ShippedContent() {
    static const std::shared_ptr<const PW::GameContent> content = [] {
        std::string error;
        auto loaded = PW::LoadGameContent(PVP_CONTENT_ROOT, error);
        if (!loaded) {
            // The shipped data alone reads: it is not wrong, the tests' own has fallen behind it.
            std::string shippedError;
            const bool behind = PW::LoadGameContent(PVP_SHIPPED_ROOT, shippedError).has_value();
            REQUIRE_MESSAGE(false, error << (behind ? std::string("\n  The shipped content reads; with the tests' own characters, weapons, items, loot tables and expeditions it does not: they have fallen "
                                                                 "behind. Change them in tests/object_fps_pvp/data/content (its README.md). It may be a member the readers now "
                                                                 "want, a shipped scene that gives more than their magazine or stack holds, or a map or a stage an expedition names that is gone.")
                                                   : std::string()));
        }
        return std::make_shared<const PW::GameContent>(std::move(*loaded));
    }();
    return content;
}

// The same, its hooded spirit with the brain the shipped one has: the tests' own has none (data/content/README.md).
inline std::shared_ptr<const PW::GameContent> ContentWithBrain() {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    const auto spirit = [](auto& spawns) {
        const auto found = std::find_if(spawns.begin(), spawns.end(), [](const PW::MonsterSpawn& one) { return one.id == "hooded_spirit"; });
        REQUIRE(found != spawns.end());
        return found;
    };
    spirit(content->monsterSpawns)->brain = spirit(ContentAsShipped()->monsterSpawns)->brain;
    return content;
}

// The shipped arena whose scene places nothing (pvp_corners_v1), by index.
inline std::size_t BareArena() {
    const auto arena = ShippedContent()->FindArena("pvp_corners_v1");
    REQUIRE(arena.has_value());
    return *arena;
}

// The server's end of several memory links: client i is reached at Endpoint{100 + i}.
class HubLink final : public N::Link {
public:
    explicit HubLink(std::vector<N::MemoryLink> ends) : ends_(std::move(ends)) {}
    N::NetResult<void> Send(const N::Endpoint to, const std::span<const std::byte> datagram) override {
        const std::size_t index = static_cast<std::size_t>(to.value - 100);
        if (to.value < 100 || index >= ends_.size()) {
            return GYO::Engine::Base::Err(N::NetFailure::Make(N::NetFailureCode::LinkFailed, "no such client"));
        }
        return ends_[index].Send(ends_[index].Remote(), datagram);
    }
    N::NetResult<std::optional<N::ReceivedDatagram>> Receive(const std::span<std::byte> buffer) override {
        for (std::size_t i = 0; i < ends_.size(); ++i) {
            auto received = ends_[i].Receive(buffer);
            if (!received) return received;
            if (received->has_value()) {
                return std::optional<N::ReceivedDatagram>{N::ReceivedDatagram{(*received)->size, N::Endpoint{100 + i}}};
            }
        }
        return std::optional<N::ReceivedDatagram>{};
    }

private:
    std::vector<N::MemoryLink> ends_;
};

// The World description with a frame of `frame` nanoseconds whatever the clock (by default one fixed step).
inline O::WorldDescription Stepped(O::WorldDescription world, const std::int64_t frame = kStep) {
    world.build = [inner = std::move(world.build), frame](O::WorldSetup& setup) {
        inner(setup);
        setup.Prepare([frame](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(WT::TimeSampling{frame, WT::SamplingMode::ManualDelta});
            return {};
        });
    };
    return world;
}

template <class Built>
std::string Reported(const Built& built) {
    if (built) return "built";
    std::string out = built.error().message + " " + built.error().detail + "\n";
    for (const O::UnitReportedError& error : built.error().unitErrors) out += error.code + " " + error.message + "\n";
    return out;
}

// What a test's player carries (the core PvP script's): a Nailer with a full magazine in its primary slot and four
// stacks of 60 nails in its pockets.
inline std::vector<PW::CarriedItem> PlayerLoadout() {
    return {{"nailer_v2", "primary", 12, 0},
            {"nail_ammo", "pocket_1", 0, 60},
            {"nail_ammo", "pocket_2", 0, 60},
            {"nail_ammo", "pocket_3", 0, 60},
            {"nail_ammo", "pocket_4", 0, 60}};
}

// The users 1 to 8 enter a test's Match with PlayerLoadout (the entry's lists: world/Carried.hpp).
inline std::map<std::uint64_t, std::vector<PW::CarriedItem>> LoadoutForUsers() {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried;
    for (std::uint64_t user = 1; user <= 8; ++user) carried[user] = PlayerLoadout();
    return carried;
}

// Gives a player the test put in what the entry gives a seated player: the list's items, at ids from nextItem on.
inline void Equip(K::World& world, const K::EntityId player, K::EntityId& nextItem,
                  const std::vector<PW::CarriedItem>& list = PlayerLoadout()) {
    const PW::CarriedPlan plan = PW::PlanCarried(*world.Resource<PW::GameRules>(), world.Get<PW::Owner>(player)->userId, list);
    REQUIRE(plan.refused.empty());
    PW::PutCarried(world, player, plan, nextItem);
}

// The magazine and the timing of the weapon a player holds (its default weapon's timing is on the player).
inline const PW::Magazine& HeldMagazine(K::World& world, const K::EntityId player) {
    const std::optional<PW::Wielded> wielded = PW::WieldedOf(world, player);
    REQUIRE(wielded.has_value());
    REQUIRE(world.Get<PW::Magazine>(wielded->state) != nullptr);
    return *world.Get<PW::Magazine>(wielded->state);
}
inline const PW::WeaponTiming& HeldTiming(K::World& world, const K::EntityId player) {
    const std::optional<PW::Wielded> wielded = PW::WieldedOf(world, player);
    REQUIRE(wielded.has_value());
    REQUIRE(world.Get<PW::WeaponTiming>(wielded->state) != nullptr);
    return *world.Get<PW::WeaponTiming>(wielded->state);
}

// The final rules of the weapon in a player's hand (its default weapon when ActiveItem is 0; none: it holds none), as
// both ends make them.
inline std::optional<object_fps_pvp::sim::WeaponRules> InHand(K::World& world, const K::EntityId player) {
    const std::optional<PW::Wielded> wielded = PW::WieldedOf(world, player);
    if (!wielded) return std::nullopt;
    return wielded->rules;
}

// What the body's pose reads of the weapon in a player's hand, from what world has of it: its clip set (HoldingOf) and
// its change of weapons or its use of an item (HeldChangeOf).
struct HeldPose final {
    std::uint32_t holding = 0;
    PW::HeldChange change;
};
inline HeldPose HeldPoseOf(K::World& world, const K::EntityId player) {
    HeldPose held;
    if (const std::optional<PW::Wielded> wielded = PW::WieldedOf(world, player)) held.holding = PW::HoldingOf(wielded->weapon);
    const PW::ItemUse* use = world.Get<PW::ItemUse>(player);
    if (const PW::ActiveItem* active = world.Get<PW::ActiveItem>(player)) held.change = PW::HeldChangeOf(*active, use != nullptr ? *use : PW::ItemUse{}, InHand(world, player));
    return held;
}

// The hit shapes of a body posed as both ends pose it (character::ResolveBody, PoseBody) for a locomotion and an input,
// from the fades given (a copy: they stay as they were; none: a body's first pose).
inline std::vector<object_fps_pvp::character::HitShape> PosedShapes(const object_fps_pvp::sim::Locomotion& locomotion,
                                                                   const object_fps_pvp::sim::AnimationInput& input,
                                                                   GYO::Engine::Animation::LayerFades fades = {},
                                                                   const Math::Vec3& feet = {}, const float yaw = 0.0F) {
    namespace C = object_fps_pvp::character;
    const C::CharacterDefinition& kind = ShippedContent()->characters.Player();
    const C::CharacterRig& rig = *kind.rig;
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    C::ResolveBody(rig, locomotion, input, fades, poser);
    std::vector<Math::Matrix4> modelSpace;
    C::PoseBody(rig, poser, modelSpace);
    return C::PlaceHitShapes(kind, modelSpace, feet, yaw);
}
// The shipped character's hit shapes on a pose of its skeleton, standing at the origin.
inline std::vector<object_fps_pvp::character::HitShape> ShapesOn(const std::vector<Math::Matrix4>& modelSpace) {
    return object_fps_pvp::character::PlaceHitShapes(ShippedContent()->characters.Player().hitShapes, &modelSpace, {}, 0.0F);
}

// The hit shapes on a player at a tick, posed as both ends pose it (PosedShapes) on its state in world, with a clip
// set and a change of weapons.
inline std::vector<object_fps_pvp::character::HitShape> ShapesOf(K::World& world, const K::EntityId id, const std::uint64_t tick,
                                                                const std::uint32_t holding, const PW::HeldChange& change = {}) {
    const PW::PlayerBody& body = *world.Get<PW::PlayerBody>(id);
    const PW::PlayerMotion* motion = world.Get<PW::PlayerMotion>(id);
    REQUIRE_MESSAGE(motion != nullptr, "the World animates the player");
    const object_fps_pvp::sim::AnimationInput input =
        PW::AnimationInputOf(*world.Get<PW::Owner>(id), body, *world.Get<PW::PlayerCombat>(id), *world.Get<PW::HitLog>(id), {}, tick,
                             static_cast<std::uint64_t>(kStep), change, holding);
    return PosedShapes(motion->locomotion, input, motion->fades, body.feet, body.yaw);
}

// The hit shapes on a player at a tick as if it had held what it holds all along: its state in world, but none of the
// fades the World keeps (a pose of another holding to compare with; from the World's fades it would only begin to fade
// in).
inline std::vector<object_fps_pvp::character::HitShape> ShapesHeldAlong(K::World& world, const K::EntityId id, const std::uint64_t tick,
                                                                       const std::uint32_t holding) {
    const PW::PlayerBody& body = *world.Get<PW::PlayerBody>(id);
    const PW::PlayerMotion* motion = world.Get<PW::PlayerMotion>(id);
    REQUIRE_MESSAGE(motion != nullptr, "the World animates the player");
    const object_fps_pvp::sim::AnimationInput input =
        PW::AnimationInputOf(*world.Get<PW::Owner>(id), body, *world.Get<PW::PlayerCombat>(id), *world.Get<PW::HitLog>(id), {}, tick,
                             static_cast<std::uint64_t>(kStep), {}, holding);
    return PosedShapes(motion->locomotion, input, {}, body.feet, body.yaw);
}

// The number of a part of the shipped character, by its name.
inline object_fps_pvp::sim::HitPart PartNamed(const std::string_view name) {
    const object_fps_pvp::sim::HitPart part = ShippedContent()->characters.Player().parts.Named(name);
    REQUIRE_MESSAGE(part != object_fps_pvp::sim::HitPart::None, "the character has a part " << name);
    return part;
}
// A part of a kind of character, to change in a copy of it.
inline object_fps_pvp::sim::BodyPart& PartOf(object_fps_pvp::character::CharacterDefinition& kind, const std::string_view name) {
    return kind.parts.list.at(object_fps_pvp::sim::IndexOf(kind.parts.Named(name)));
}
// The players' kind of character of a test's own content, to change before a World is built of it; and its model, a copy
// of its own put in its place.
inline object_fps_pvp::character::CharacterDefinition& PlayerKindOf(PW::GameContent& content) {
    return content.characters.kinds.at(content.characters.player);
}
inline object_fps_pvp::character::CharacterRig& OwnRigOf(PW::GameContent& content) {
    auto own = std::make_shared<object_fps_pvp::character::CharacterRig>(*PlayerKindOf(content).rig);
    PlayerKindOf(content).rig = own;
    return *own;
}

// The middle of the head among a pose's hit shapes.
inline Math::Vec3 HeadOf(const std::vector<object_fps_pvp::character::HitShape>& shapes) {
    for (const auto& shape : shapes) {
        if (shape.part == PartNamed("head")) return (shape.a + shape.b) * 0.5F;
    }
    FAIL("the pose has no head");
    return {};
}

// The users whose game a test ends (a Resource of a test's Match): EndRounds writes an EndRound for each, once; failed:
// those whose round failed.
struct EndRounds final {
    static constexpr bool kInSummary = false;
    std::vector<std::uint64_t> users;
    std::vector<std::uint64_t> failed;
};

inline K::SystemResult WriteEndRounds(K::ResMut<EndRounds> ends, K::MessageWriter<PW::EndRound> writer) {
    if (ends.Read().users.empty() && ends.Read().failed.empty()) return {};
    for (const std::uint64_t user : ends.Read().users) writer.Send(PW::EndRound{user});
    for (const std::uint64_t user : ends.Read().failed) writer.Send(PW::EndRound{user, PW::RoundResult::Failed});
    ends->users.clear();
    ends->failed.clear();
    return {};
}

// The LeaveMatch messages a test writes at a Match as if its connections sent them (a Resource of a test's Match):
// WriteLeaves writes each once, as net's FromPeer (the Peer and its user), without the network.
struct Leaves final {
    static constexpr bool kInSummary = false;
    std::vector<N::FromPeer<PW::LeaveMatch>> sent;
    std::size_t heard = 0;  // the LeaveMatch messages that reached the Match (CountLeaves), however many it answered
};

inline K::SystemResult CountLeaves(K::MessageReader<N::FromPeer<PW::LeaveMatch>> reader, K::ResMut<Leaves> leaves) {
    for ([[maybe_unused]] const N::FromPeer<PW::LeaveMatch>* leave : reader.Read()) ++leaves->heard;
    return {};
}

inline K::SystemResult WriteLeaves(K::ResMut<Leaves> leaves, K::MessageWriter<N::FromPeer<PW::LeaveMatch>> writer) {
    if (leaves.Read().sent.empty()) return {};
    for (const N::FromPeer<PW::LeaveMatch>& leave : leaves.Read().sent) writer.Send(leave);
    leaves->sent.clear();
    return {};
}

// A Match description with the test's EndRounds and Leaves (in Main/PreUpdate: SettleRounds and LeaveOnRequest read
// them in the same frame).
inline O::WorldDescription WithEndRounds(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<EndRounds>({.name = "test.EndRounds"});
        setup.Registrar().Resource<Leaves>({.name = "test.Leaves"});
        const auto mount = [] {
            K::Mount pre;
            pre.schedule = std::string(O::DefaultSchedules::frame);
            pre.stage = std::string(O::DefaultSchedules::preUpdate);
            return pre;
        };
        K::SystemOptions write;
        write.name = "test.WriteEndRounds";
        write.mounts.push_back(mount());
        setup.Registrar().AddSystem<&WriteEndRounds>(std::move(write));
        K::SystemOptions leave;
        leave.name = "test.WriteLeaves";
        leave.mounts.push_back(mount());
        setup.Registrar().AddSystem<&WriteLeaves>(std::move(leave));
        K::SystemOptions count;
        count.name = "test.CountLeaves";
        K::Mount last;
        last.schedule = std::string(O::DefaultSchedules::frame);
        last.stage = std::string(O::DefaultSchedules::last);
        count.mounts.push_back(std::move(last));
        setup.Registrar().AddSystem<&CountLeaves>(std::move(count));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(EndRounds{});
            w.SetResource(Leaves{});
            return {};
        });
    };
    return world;
}

// The shipped field stage (an index into the shipped content's stages): the one that takes the carried items.
inline std::size_t Field() {
    const auto stage = ShippedContent()->FindStage("field");
    REQUIRE(stage.has_value());
    return *stage;
}

// The shipped content with its safehouse taking the save's items another way than the shipped one does (None: nothing of
// them), and nothing done there with what one has.
inline std::shared_ptr<PW::GameContent> SafehouseEntering(const object_fps_pvp::sim::CarriedEntry entry,
                                                          const std::shared_ptr<const PW::GameContent>& content = ShippedContent()) {
    auto other = std::make_shared<PW::GameContent>(*content);
    const auto stage = other->FindStage("safehouse");
    REQUIRE(stage.has_value());
    PW::RuleTables& tables = other->rules.stages[*stage].layer.tables;
    tables.entry.carried = entry;
    tables.playerActions = {.dropAndTakeItems = false, .fireGuns = false, .useItems = false};
    return other;
}

// The shipped content with other rules than the shipped (a second more to come back after a death, on every stage: the
// death rules are each stage's): a Client of it cannot play with a Match of the shipped.
inline std::shared_ptr<PW::GameContent> OtherRules() {
    auto other = std::make_shared<PW::GameContent>(*ShippedContent());
    for (PW::StageContent& stage : other->rules.stages) stage.layer.tables.death.afterSeconds += 1.0;
    return other;
}

// A Match that seats a connection once its hand-in came (as the Match program on the field stage), waiting seconds for
// it, with its id.
inline std::function<void(PW::WorldOptions&)> HandInMatch(const double seconds = 15.0, const std::uint64_t matchId = 0x51aa07c3e2b94f10ULL) {
    return [seconds, matchId](PW::WorldOptions& options) {
        options.stage = Field();
        options.handInTimeoutSeconds = seconds;
        options.matchId = matchId;
        options.carried.clear();
    };
}

// The item request results an authority sent, as a test reads them (WithItemDriver wraps the World with them); a test
// puts its requests in the World's ItemInbox itself, as the Match's AskItemRequests does.
struct ItemDriver final {
    static constexpr bool kInSummary = false;
    std::vector<PW::ItemRequestResult> results;
    std::vector<PW::WeaponTaken> taken;
};

inline K::SystemResult DriveItems(K::ResMut<ItemDriver> driver, K::MessageReader<PW::ItemRequestResult> results,
                                  K::MessageReader<PW::WeaponTaken> taken) {
    for (const PW::WeaponTaken* weapon : taken.Read()) driver->taken.push_back(*weapon);
    for (const PW::ItemRequestResult* result : results.Read()) driver->results.push_back(*result);
    return {};
}

inline O::WorldDescription WithItemDriver(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<ItemDriver>({.name = "test.ItemDriver"});
        K::SystemOptions drive;
        drive.name = "test.DriveItems";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::update);
        drive.mounts.push_back(std::move(mount));
        setup.Registrar().AddSystem<&DriveItems>(std::move(drive));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(ItemDriver{});
            return {};
        });
    };
    return world;
}

// The World make describes from base, with change applied to the options each time the World is built: a replacement
// builds it again from the same description (Product::ReplaceWorld), so a change that reads the test's own state
// (LegOf) builds what that state says then.
inline O::WorldDescription BuiltEachTime(O::WorldDescription (*make)(PW::WorldOptions), PW::WorldOptions base,
                                         std::function<void(PW::WorldOptions&)> change) {
    O::WorldDescription world = make(base);
    if (!change) return world;
    world.build = [make, base = std::move(base), change = std::move(change)](O::WorldSetup& setup) {
        PW::WorldOptions options = base;
        change(options);
        make(std::move(options)).build(setup);
    };
    return world;
}

// The arena and stage a World plays (indices into the content's), as a test switches them between two builds.
struct Leg final {
    std::size_t arena = 0;
    std::size_t stage = 0;
    friend bool operator==(const Leg&, const Leg&) = default;
};

// The change of a World's options to the leg a test holds now (BuiltEachTime).
inline std::function<void(PW::WorldOptions&)> LegOf(std::shared_ptr<const Leg> leg) {
    return [leg = std::move(leg)](PW::WorldOptions& options) {
        options.arena = leg->arena;
        options.stage = leg->stage;
    };
}

// What a Client World was told of the Match, kept by a test across the Client's Worlds: the generations of the Match's
// Worlds that replaced the one it mirrors (net's ServerWorldReplaced), in the order told, and the leg of each Match World
// its connection met (WorldLeg), by generation.
struct LegsTold final {
    std::vector<std::uint32_t> generations;
    std::map<std::uint32_t, PW::WorldLeg> legs;
};

struct LegsToldKept final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<LegsTold> told;
};

inline K::SystemResult KeepLegsTold(K::MessageReader<N::ServerWorldReplaced> replaced,
                                    K::MessageReader<N::FromServerWorld<PW::WorldLeg>> legs, K::Res<LegsToldKept> kept) {
    for (const N::ServerWorldReplaced* notice : replaced.Read()) kept->told->generations.push_back(notice->generation);
    for (const N::FromServerWorld<PW::WorldLeg>* leg : legs.Read()) kept->told->legs[leg->generation] = leg->message;
    return {};
}

// A Client World's description that keeps what it is told in told (BuildClient's adjust).
inline std::function<void(O::WorldDescription&)> NotingLegs(std::shared_ptr<LegsTold> told) {
    return [told = std::move(told)](O::WorldDescription& world) {
        world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
            inner(setup);
            setup.Registrar().Resource<LegsToldKept>({.name = "test.LegsToldKept"});
            K::SystemOptions keep;
            keep.name = "test.KeepLegsTold";
            K::Mount mount;
            mount.schedule = std::string(O::DefaultSchedules::frame);
            mount.stage = std::string(O::DefaultSchedules::update);
            keep.mounts.push_back(std::move(mount));
            setup.Registrar().AddSystem<&KeepLegsTold>(std::move(keep));
        };
        world.prepare.push_back([told](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(LegsToldKept{told});
            return {};
        });
    };
}

// The leg a WorldLeg names in content (none: an id content lacks).
inline std::optional<Leg> LegNamed(const PW::GameContent& content, const PW::WorldLeg& move) {
    const auto arena = content.FindArena(move.arenaId);
    const auto stage = content.FindStage(move.stageId);
    if (!arena || !stage) return std::nullopt;
    return Leg{*arena, *stage};
}

// A copy of content with an expedition of the test's own last, on legs, back to the first after the last and, unless told,
// after a failure; the copy and the expedition's index (for an ExpeditionProgress).
inline std::pair<std::shared_ptr<const PW::GameContent>, std::size_t> WithExpedition(const std::shared_ptr<const PW::GameContent>& content,
                                                                                    const std::vector<Leg>& legs,
                                                                                    const std::optional<std::size_t> afterFailure = 0) {
    auto copy = std::make_shared<PW::GameContent>(*content);
    PW::ExpeditionContent trip;
    trip.id = "test_trip";
    trip.name = "test_trip";
    for (const Leg& leg : legs) trip.legs.push_back({leg.arena, leg.stage});
    trip.afterLast = PW::AfterLast::First;
    trip.afterFailure = afterFailure;
    copy->expeditions.push_back(std::move(trip));
    const std::size_t index = copy->expeditions.size() - 1;
    return {std::move(copy), index};
}

// A Match Product on a link (an unused memory link end when alone). carried: what each user enters with. adjust: the
// test's change of the World's options (HandInMatch, LegOf), each time the World is built; wrap: the test's own World
// around the Match's. The Match carries EndRounds.
inline std::unique_ptr<O::Product> BuildMatch(std::shared_ptr<const PW::GameContent> content, std::shared_ptr<N::Link> link,
                                              std::shared_ptr<PW::Seats> seats, std::function<N::NetTime()> clock,
                                              const std::size_t arena = 0, std::vector<std::uint64_t> expectUsers = {},
                                              const std::uint32_t startDeadlineSeconds = 60, const std::size_t teamRules = 0,
                                              std::map<std::uint64_t, std::string> playerNames = {},
                                              std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried = LoadoutForUsers(),
                                              const std::function<void(PW::WorldOptions&)>& adjust = {},
                                              const std::function<O::WorldDescription(O::WorldDescription)>& wrap = {}) {
    O::ProductDescription description;
    description.name = "pvp-match";
    N::NetProductOptions net;
    object_fps_pvp::world::SetGameNet(net);
    net.role = N::NetRole::Server;
    net.link = std::move(link);
    net.clock = std::move(clock);
    net.seed = 7;
    net.admission = PW::SeatAdmission(seats);
    description.options.Set(net);
    ReadShippedMaps(description);
    PW::WorldOptions options{.content = std::move(content), .arena = arena, .teamRules = teamRules, .seats = seats,
                             .expectUsers = std::move(expectUsers), .startDeadlineSeconds = startDeadlineSeconds,
                             .playerNames = std::move(playerNames), .carried = std::move(carried)};
    O::WorldDescription world = BuiltEachTime(&PW::MatchWorld, std::move(options), adjust);
    if (wrap) world = wrap(std::move(world));
    description.worlds.push_back(WithEndRounds(Stepped(std::move(world))));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    return product;
}

// adjust: the test's own additions to the client World (its Systems around the game's); stage: the stage it plays (an
// index into the content's stages: the Match's); options: the test's change of the World's options (LegOf), each time the
// World is built.
inline std::unique_ptr<O::Product> BuildClient(std::shared_ptr<const PW::GameContent> content, std::shared_ptr<N::Link> link,
                                               const std::uint64_t userId, std::function<N::NetTime()> clock,
                                               const std::size_t arena = 0, const std::size_t teamRules = 0,
                                               const std::function<void(O::WorldDescription&)>& adjust = {}, const std::size_t stage = 0,
                                               const std::function<void(PW::WorldOptions&)>& options = {}) {
    O::ProductDescription description;
    description.name = "pvp-client";
    N::NetProductOptions net;
    object_fps_pvp::world::SetGameNet(net);
    net.role = N::NetRole::Client;
    net.link = std::move(link);
    net.clock = std::move(clock);
    description.options.Set(net);
    ReadShippedMaps(description);
    O::WorldDescription world = Stepped(BuiltEachTime(
        &PW::ClientWorld, {.content = std::move(content), .arena = arena, .teamRules = teamRules, .stage = stage, .localUser = userId}, options));
    // Whom it connects to (net-connect-target: a client World's NetConnectTarget, put by its prepare function).
    world.prepare.push_back([target = N::NetConnectTarget{N::MemoryLink::EndpointA(), userId, {}}](K::World& w) -> ::GYO::Engine::Base::Result<void, O::OrchestrationError> {
        w.SetResource(target);
        return {};
    });
    if (adjust) adjust(world);
    description.worlds.push_back(std::move(world));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    return product;
}

inline K::World& GameWorld(O::Product& product) { return product.World("Game").GetWorld(); }

inline std::uint64_t TickOf(K::World& world) { return world.Resource<WT::Tick>()->value; }

// Every player of a World, by owner.
inline K::EntityId PlayerOf(K::World& world, const std::uint64_t userId) {
    for (const K::EntityId id : world.Entities()) {
        const PW::Owner* owner = world.Get<PW::Owner>(id);
        if (owner != nullptr && owner->userId == userId) return id;
    }
    return 0;
}

inline N::NetTime Ms(const std::int64_t ms) { return std::chrono::milliseconds(ms); }

// The shipped content with the multiplayer end's seat rules holding a seat for seconds (the tests' own value; nullopt:
// until the game ends, as shipped; both ends built from this content compose the same rules and digest).
inline std::shared_ptr<const PW::GameContent> HoldContent(const std::optional<double> seconds) {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->rules.ends[static_cast<std::size_t>(PW::PlayEnd::Multi)].tables.seat.holdSeconds = seconds;
    return content;
}

// A content whose multiplayer end judges a shot at most so many milliseconds back (nullopt: without the lag compensation
// rules).
inline std::shared_ptr<PW::GameContent> Rewinding(const std::optional<std::uint32_t> milliseconds,
                                                  const std::shared_ptr<const PW::GameContent>& content = ShippedContent()) {
    auto copy = std::make_shared<PW::GameContent>(*content);
    copy->rules.ends[static_cast<std::size_t>(PW::PlayEnd::Multi)].tables.lagCompensation.maxRewindMs = milliseconds;
    return copy;
}

// The items of a World that nobody holds and that do not lie on the ground (disconnect-keep-seat declaration 4.9): a
// path that removes a holder leaves none.
inline std::vector<K::EntityId> OrphanItems(K::World& world) {
    std::vector<K::EntityId> orphans;
    for (const K::EntityId id : world.Entities()) {
        if (world.Get<PW::Item>(id) != nullptr && world.Get<PW::ItemIn>(id) == nullptr && world.Get<PW::OnGround>(id) == nullptr) {
            orphans.push_back(id);
        }
    }
    return orphans;
}

// A Match and clientCount Clients over memory links (a fixed delay of two Advance calls each way), one frame each a
// step.
struct Session {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    std::shared_ptr<PW::Seats> seats = std::make_shared<PW::Seats>();
    std::unique_ptr<O::Product> match;
    std::vector<std::unique_ptr<O::Product>> clients;

    // expectUsers, startDeadlineSeconds: the Match's start (none: played from the first step). clientArena: the arena
    // the Clients play (none: the Match's). matchContent: the Match's (none: the shipped content). teamRules: the team rule
    // every end plays (an index into the content's teamRules). carried: what each user enters with. wrapMatch: the test's own
    // World around the Match's. adjust: the Match's WorldOptions changed (none: as BuildMatch makes them). link: what
    // each direction of a Client's link does to its datagrams.
    Session(const int clientCount, const std::uint32_t capacity, const std::size_t matchArena = 0,
            std::shared_ptr<const PW::GameContent> clientContent = ShippedContent(), std::vector<std::uint64_t> expectUsers = {},
            const std::uint32_t startDeadlineSeconds = 60, const std::optional<std::size_t> clientArena = std::nullopt,
            std::shared_ptr<const PW::GameContent> matchContent = nullptr, const std::size_t teamRules = 0,
            std::map<std::uint64_t, std::string> playerNames = {},
            std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried = LoadoutForUsers(),
            const std::function<O::WorldDescription(O::WorldDescription)>& wrapMatch = {},
            const std::function<void(PW::WorldOptions&)>& adjust = {}, const N::MemoryLinkImpairment& link = {.fixedDelaySteps = 2}) {
        seats = std::make_shared<PW::Seats>(capacity);
        std::vector<N::MemoryLink> serverEnds;
        for (int i = 0; i < clientCount; ++i) {
            N::MemoryLinkSettings settings;
            settings.seed = static_cast<std::uint64_t>(60 + i);
            settings.aToB = link;
            settings.bToA = link;
            links.push_back(N::MemoryLink::Pair(settings));
            serverEnds.push_back(links.back().first);
        }
        auto reader = [c = clock] { return *c; };
        match = BuildMatch(matchContent ? matchContent : ShippedContent(), std::make_shared<HubLink>(serverEnds), seats, reader, matchArena,
                           std::move(expectUsers), startDeadlineSeconds, teamRules, std::move(playerNames), std::move(carried), adjust, wrapMatch);
        // The Clients are built on the Match's stage (a Client World joins the Match World of its own leg).
        const std::optional<std::size_t> stage = clientContent->FindStage(GameWorld(*match).Resource<PW::ThisLeg>()->leg.stageId);
        REQUIRE(stage.has_value());
        for (int i = 0; i < clientCount; ++i) {
            clients.push_back(BuildClient(clientContent, std::make_shared<N::MemoryLink>(links[static_cast<std::size_t>(i)].second),
                                          static_cast<std::uint64_t>(i + 1), reader, clientArena.value_or(matchArena), teamRules, {}, *stage));
        }
    }
    K::World& Match() { return GameWorld(*match); }
    K::World& Client(const std::size_t i) { return GameWorld(*clients[i]); }
    // Client i closes (as a program whose window closes): the Match sees the connection end at once; its frames run
    // without it.
    void Close(const std::size_t i) {
        auto* service = clients[i]->Buffer().Find<N::NetService>();
        service->Close();
        service->Flush(service->Now(), N::Stamp{});
        clients[i].reset();
    }
    // One frame everywhere; inputs[i] (when given) is client i's input for its next step.
    void Frame(const std::vector<std::optional<PW::PlayerInput>>& inputs = {}) {
        for (std::size_t i = 0; i < clients.size(); ++i) {
            if (clients[i] && i < inputs.size() && inputs[i]) {
                if (auto* local = N::LocalInput<PW::PlayerInput>(Client(i))) {
                    const auto target = static_cast<std::uint32_t>(TickOf(Client(i)) + 1);
                    local->Set(target, *inputs[i], N::ViewTime{target, 0});
                }
            }
        }
        REQUIRE(static_cast<bool>(match->RunFrame()));
        for (auto& client : clients) {
            if (client) REQUIRE(static_cast<bool>(client->RunFrame()));
        }
        for (auto& link : links) link.first.Advance();
        *clock += Ms(16);
    }
    void Frames(const int n, const std::vector<std::optional<PW::PlayerInput>>& inputs = {}) {
        for (int i = 0; i < n; ++i) Frame(inputs);
    }
};

// A thing of the scene made on (1) or off (0) at its authority: how it is, and how it and all that have its state are to be,
// so that no step turns it back (world/OnOff.hpp).
inline void SetOnOff(K::World& world, const K::EntityId thing, const std::uint8_t on) {
    world.GetMut<PW::OnOffState>(thing)->on = on;
    const auto* follows = world.Get<PW::OnOffFollows>(thing);
    world.GetMut<PW::OnOffWanted>(follows != nullptr ? follows->thing : thing)->on = on != 0;
}

// A single player's World (WorldEnd::Local) on the content's first arena.
inline std::unique_ptr<O::Product> BuildLocal(const std::size_t spawn, const std::uint64_t user = 9, std::vector<PW::CarriedItem> carried = {},
                                              std::shared_ptr<const PW::GameContent> content = ShippedContent(),
                                              std::optional<object_fps_pvp::sim::SpawnPoint> start = std::nullopt,
                                              const std::optional<double> timeLeft = std::nullopt) {
    O::ProductDescription description;
    description.name = "pvp-solo";
    ReadShippedMaps(description);
    description.worlds.push_back(
        Stepped(PW::LocalWorld({.content = std::move(content), .arena = 0, .localUser = user, .spawn = spawn, .start = start, .timeLeft = timeLeft, .carried = {{user, std::move(carried)}}})));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    return product;
}

// The rule tables a Match plays with a team rule of a content (GameContent::RulesOf at the multiplayer end).
inline PW::RuleTables MatchTables(const PW::GameContent& content, const std::size_t teamRules = 0, const std::size_t stage = 0) {
    return content.RulesOf(PW::WorldEnd::Match, teamRules, stage).tables;
}

// What a Match plays on an arena of a content with its first team rule.
inline PW::GameRules MatchRules(const PW::GameContent& content, const std::size_t arena = 0) {
    return PW::GameRulesOf(content, MatchTables(content), arena);
}

// The shipped safehouse arena (an index into the shipped content's arenas).
inline std::size_t SafehouseArena() {
    const auto arena = ShippedContent()->FindArena("safehouse_team");
    REQUIRE(arena.has_value());
    return *arena;
}

// The shipped survival team rule (an index into the shipped content's teamRules).
inline std::size_t Survival() {
    const auto teamRules = ShippedContent()->FindTeamRules("survival");
    REQUIRE(teamRules.has_value());
    return *teamRules;
}

// A content with the survival team rule's players setting off together (cutscene product-deploy-shot U6 A: the shipped
// survival sets each player off alone; the S1 cases of the gate were written for together).
inline std::shared_ptr<const PW::GameContent> Together(const std::shared_ptr<const PW::GameContent>& content) {
    auto copy = std::make_shared<PW::GameContent>(*content);
    copy->rules.teamRules[Survival()].layer.tables.departure.together = true;
    return copy;
}

// A content root of a test's own for the rule layers (world::LoadRules): the shipped rule tables and layers (rules/,
// plays/, team_rules/, stages/), each of which the test may write again.
struct RulesFolder {
    std::filesystem::path root;
    RulesFolder() {
        std::random_device random;
        root = std::filesystem::temp_directory_path() / ("gyo_pvp_rules_" + std::to_string(random()));
        std::filesystem::create_directories(root);
        for (const char* folder : {"rules", "plays", "team_rules", "stages"}) {
            std::filesystem::copy(std::filesystem::path(PVP_CONTENT_ROOT) / folder, root / folder, std::filesystem::copy_options::recursive);
        }
    }
    ~RulesFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    RulesFolder(const RulesFolder&) = delete;
    RulesFolder& operator=(const RulesFolder&) = delete;
    void Write(const std::string& path, const std::string& text) const {
        std::ofstream out(root / path, std::ios::binary);
        out << text;
    }
    // team_rules/team_rules.json listing the files, each a team rule written as given.
    void TeamRules(const std::vector<std::pair<std::string, std::string>>& files) const {
        std::string list = R"({"version": 1, "team_rules": [)";
        for (std::size_t i = 0; i < files.size(); ++i) {
            list += (i == 0 ? "\"" : ", \"") + files[i].first + "\"";
            Write("team_rules/" + files[i].first, files[i].second);
        }
        Write("team_rules/team_rules.json", list + "]}");
    }
    // stages/stages.json listing the files, each a stage written as given.
    void Stages(const std::vector<std::pair<std::string, std::string>>& files) const {
        std::string list = R"({"version": 1, "stages": [)";
        for (std::size_t i = 0; i < files.size(); ++i) {
            list += (i == 0 ? "\"" : ", \"") + files[i].first + "\"";
            Write("stages/" + files[i].first, files[i].second);
        }
        Write("stages/stages.json", list + "]}");
    }
};

// A layer's rule files (kind, file), in order.
using RuleFileList = std::vector<std::pair<std::string, std::string>>;

// The shipped common layer's rule files (rules/rules.json's rules).
inline const RuleFileList kShippedRuleFiles = {{"movement", "rules/movement_rules.json"},
                                               {"damage", "rules/damage_rules.json"},
                                               {"interaction", "rules/interaction_rules.json"},
                                               {"ground_items", "rules/ground_item_rules.json"},
                                               {"search", "rules/search_rules.json"}};

// The shipped field stage's rule files (stages/field.json's rules): the kinds a stage owns.
inline const RuleFileList kShippedStageFiles = {{"death", "rules/death_rules.json"}, {"entry", "rules/entry_carried.json"}};

// Rule files as a layer's "rules" object.
inline std::string RuleFilesJson(const RuleFileList& files) {
    std::string json = "{";
    for (std::size_t i = 0; i < files.size(); ++i) json += (i == 0 ? "\"" : ", \"") + files[i].first + "\": \"" + files[i].second + "\"";
    return json + "}";
}

// The shipped common layer's rules object without one kind.
inline std::string CommonWithout(const std::string& kind) {
    RuleFileList files;
    for (const auto& file : kShippedRuleFiles) {
        if (file.first != kind) files.push_back(file);
    }
    return RuleFilesJson(files);
}

// The shipped field stage's rules object without one kind.
inline std::string StageWithout(const std::string& kind) {
    RuleFileList files;
    for (const auto& file : kShippedStageFiles) {
        if (file.first != kind) files.push_back(file);
    }
    return RuleFilesJson(files);
}

// A stage file's text.
inline std::string StageText(const std::string& id, const std::string& rules) {
    return R"({"version": 1, "id": ")" + id + R"(", "rules": )" + rules + "}";
}

// A rule layer's text (rules/rules.json, plays/solo.json, plays/multi.json): its rule files.
inline std::string LayerText(const std::string& rules) { return R"({"version": 1, "rules": )" + rules + "}"; }

// A team rule file's text.
inline std::string TeamRulesFileText(const std::string& id, const std::string& rules = "{}", const bool solo = true) {
    return R"({"version": 1, "id": ")" + id + R"(", "name": "T", "solo": )" + (solo ? "true" : "false") + R"(, "rules": )" + rules + "}";
}

// The shipped content with its rules read again from a rules folder (world::LoadRules). nullptr with error: they do
// not load.
inline std::shared_ptr<PW::GameContent> TryWithTeamRules(const RulesFolder& folder, std::string& error) {
    auto rules = PW::LoadRules(folder.root.string(), error);
    if (!rules) return nullptr;
    auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
    copy->rules = std::move(*rules);
    return copy;
}

inline std::shared_ptr<PW::GameContent> WithTeamRules(const RulesFolder& folder) {
    std::string error;
    auto copy = TryWithTeamRules(folder, error);
    REQUIRE_MESSAGE(copy != nullptr, error);
    return copy;
}

// A copy of content with a stage's rules of a kind it does not name said (the shipped stage's file naming a table of the
// test's).
inline std::shared_ptr<PW::GameContent> WithStageRules(const std::shared_ptr<const PW::GameContent>& content, const std::string& stage,
                                                       const std::string& kind, const std::string& table) {
    RulesFolder folder;
    folder.Write("rules/said.json", table);
    std::ifstream in(folder.root / "stages" / (stage + ".json"), std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(in), {}};
    const std::string rules = "\"rules\": {";
    REQUIRE((text.find(rules) != std::string::npos && text.find("\"" + kind + "\"") == std::string::npos));
    text.insert(text.find(rules) + rules.size(), "\"" + kind + R"(": "rules/said.json",)");
    folder.Write("stages/" + stage + ".json", text);
    auto copy = std::make_shared<PW::GameContent>(*content);
    const std::size_t index = *copy->FindStage(stage);
    copy->rules.stages[index] = WithTeamRules(folder)->rules.stages[index];
    return copy;
}

inline std::shared_ptr<PW::GameContent> WithPlayerActions(const std::shared_ptr<const PW::GameContent>& content, const std::string& stage,
                                                          const object_fps_pvp::sim::PlayerActionRules& actions) {
    const auto flag = [](const bool value) { return value ? "true" : "false"; };
    return WithStageRules(content, stage, "player_actions", std::string(R"({"version": 2, "drop_and_take_items": )") + flag(actions.dropAndTakeItems) +
                                                                R"(, "fire_guns": )" + flag(actions.fireGuns) + R"(, "use_items": )" +
                                                                flag(actions.useItems) + "}");
}

// A copy of content whose games on a stage that takes the carried items are not in the record.
inline std::shared_ptr<PW::GameContent> Uncounted(const std::shared_ptr<const PW::GameContent>& content, const std::string& stage) {
    return WithStageRules(content, stage, "record", R"({"version": 1, "counted": false})");
}

// The shipped content with two team rules of its own, the interaction rules from each team rule (not the common
// rules): first (the single player's) with the shipped interaction rules, second (`other`) with a reach of 2 m.
inline std::shared_ptr<PW::GameContent> WithReachTeamRules(const std::string& first, const std::string& other) {
    RulesFolder folder;
    folder.Write("rules/reach_2.json", R"({"version": 1, "reach": 2.0})");
    folder.Write("rules/rules.json", LayerText(CommonWithout("interaction")));
    folder.TeamRules({{"first.json", TeamRulesFileText(first, R"({"interaction": "rules/interaction_rules.json"})")},
                  {"other.json", TeamRulesFileText(other, R"({"interaction": "rules/reach_2.json"})", false)}});
    return WithTeamRules(folder);
}

// A content root of a test's own: the shipped character (its files and models), the shipped rules and team rules, the
// arenas it writes (none of their maps: LoadGameContent does not read them) and an expedition of one leg for each on the
// training stage (each arena that reads, by its id).
struct ContentFolder {
    std::filesystem::path root;
    ContentFolder() {
        std::random_device random;
        root = std::filesystem::temp_directory_path() / ("gyo_pvp_content_" + std::to_string(random()));
        const std::filesystem::path shipped(PVP_CONTENT_ROOT);
        std::filesystem::create_directories(root / "maps");
        std::filesystem::create_directories(root / "expeditions");
        for (const char* folder : {"characters", "animations", "rules", "plays", "team_rules", "stages", "scenes", "weapons", "items", "effects", "loot", "merchants", "quests", "brains", "spawns"}) {
            std::filesystem::copy(shipped / folder, root / folder, std::filesystem::copy_options::recursive);
        }
        // The check of the content reads these two of what the Client plays.
        for (const char* file : {"audio/sfx.json", "controls/controls.json"}) {
            std::filesystem::create_directories((root / file).parent_path());
            std::filesystem::copy_file(shipped / file, root / file);
        }
        std::filesystem::copy_file(shipped / "asset_catalog.json", root / "asset_catalog.json");
        Arenas({{"pvp_arena.json", ReadText(shipped / "maps" / "pvp_arena.json")}});
    }
    ~ContentFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    ContentFolder(const ContentFolder&) = delete;
    ContentFolder& operator=(const ContentFolder&) = delete;
    static std::string ReadText(const std::filesystem::path& path) {
        std::ifstream in(path, std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    }
    void Write(const std::string& path, const std::string& text) const {
        std::ofstream out(root / path, std::ios::binary);
        out << text;
    }
    // maps/arenas.json listing the files, each written as given; expeditions/expeditions.json with one expedition of
    // one leg for each arena that reads (an arena that does not read stops LoadGameContent before the expeditions).
    void Arenas(const std::vector<std::pair<std::string, std::string>>& files) const {
        std::string list = R"({"version": 1, "arenas": [)";
        std::string expeditions = R"({"version": 1, "expeditions": [)";
        bool first = true;
        for (std::size_t i = 0; i < files.size(); ++i) {
            list += (i == 0 ? "\"" : ", \"") + files[i].first + "\"";
            Write("maps/" + files[i].first, files[i].second);
            std::string error;
            const auto arena = object_fps_pvp::sim::ParseArena(files[i].second, error);
            if (!arena) continue;
            expeditions += (first ? "\"" : ", \"") + arena->id + ".json\"";
            first = false;
            Write("expeditions/" + arena->id + ".json", R"({"version": 5, "id": ")" + arena->id + R"(", "name": ")" + arena->id +
                                                            R"(", "legs": [{"arena": ")" + arena->id + R"(", "stage": "training"}], "after_last": "leave", "after_failure": {"leave": true}})");
        }
        Write("maps/arenas.json", list + "]}");
        Write("expeditions/expeditions.json", expeditions + "]}");
    }
    // The arena without its things: for a test whose own spawns the shipped scene's monster is not among.
    void BareArena() const { Write("scenes/pvp_arena.json", R"({"version": 1, "id": "pvp_arena", "objects": []})"); }
    // The kinds of character there are, each with its files where Kind writes them; "player" is the players'.
    void Characters(const std::vector<std::string>& names) const {
        std::string list;
        for (const std::string& name : names) list += (list.empty() ? "\"" : ", \"") + name + "/character.json\"";
        Write("characters/characters.json", R"({"version": 2, "player": "player", "characters": [)" + list + "]}");
    }
    // A kind of character's two files, for Characters to list: the character as CharacterHead begins one, its id its name.
    void Kind(const std::string& name, const std::string& character, const std::string& hits) const {
        std::filesystem::create_directories(root / "characters" / name);
        Write("characters/" + name + "/character.json", "{" + CharacterNames(name) + character.substr(1));
        Write("characters/" + name + "/hitbox.json", hits);
    }
    // characters/player/character.json with its body (and version) replaced.
    void Character(const std::string& version, const std::string& body) const {
        std::string text = ReadText(root / "characters" / "player" / "character.json");
        const std::size_t key = text.find("\"version\": ");
        REQUIRE(key != std::string::npos);
        const std::size_t number = key + std::string("\"version\": ").size();
        text.replace(number, text.find(',', number) - number, version);
        const std::size_t at = text.find("\"body\":");
        text.replace(at, text.find('}', at) + 1 - at, "\"body\": " + body);
        Write("characters/player/character.json", text);
    }
    // characters/player/character.json with its movement replaced (the text of the member's value).
    void CharacterMovement(const std::string& movement) const {
        std::string text = ReadText(root / "characters" / "player" / "character.json");
        const std::size_t at = text.find("\"movement\":");
        REQUIRE(at != std::string::npos);
        text.replace(at, text.find('}', at) + 1 - at, "\"movement\": " + movement);
        Write("characters/player/character.json", text);
    }
};

// What an author writes for a safehouse of their own, under a content root that has the shipped rules (pvp-stage-item-rules
// declaration 1.4): an arena, its scene, a stage and an expedition, all "hideout", each named by its list; the walls are
// the shipped safehouse's. What its players may do is the test's to say; after it comes the raid on an arena, and then the
// hideout again.
inline void AddHideout(const std::filesystem::path& root, const std::string& actions, const std::string& raidArena = "kiriyu_extraction_250m") {
    const std::filesystem::path shipped(PVP_CONTENT_ROOT);
    const auto write = [&](const std::string& path, const std::string& text) { std::ofstream(root / path, std::ios::binary) << text; };
    const auto replaced = [](std::string text, const std::string& from, const std::string& to) {
        REQUIRE_MESSAGE(text.find(from) != std::string::npos, from);
        return text.replace(text.find(from), from.size(), to);
    };
    for (const auto& [folder, list] : {std::pair{"maps", "arenas"}, {"stages", "stages"}, {"expeditions", "expeditions"}}) {
        // The files alone: a map's own folder is the asset server's to read.
        for (const auto& entry : std::filesystem::directory_iterator(shipped / folder)) {
            if (!entry.is_regular_file()) continue;
            std::filesystem::copy_file(entry.path(), root / folder / entry.path().filename(), std::filesystem::copy_options::overwrite_existing);
        }
        const std::string path = std::string(folder) + "/" + list + ".json";
        std::string files = ContentFolder::ReadText(root / path);
        write(path, files.insert(files.rfind(']'), ", \"hideout.json\""));
    }
    write("maps/hideout.json", replaced(replaced(ContentFolder::ReadText(shipped / "maps/safehouse_team.json"), "\"id\": \"safehouse_team\"", "\"id\": \"hideout\""),
                                        "scenes/safehouse_team.json", "scenes/hideout.json"));
    write("scenes/hideout.json", replaced(ContentFolder::ReadText(shipped / "scenes/safehouse_team.json"), "\"id\": \"safehouse_team\"", "\"id\": \"hideout\""));
    write("rules/hideout_actions.json", actions);
    write("stages/hideout.json", R"({"version": 1, "id": "hideout", "rules": {"death": "rules/death_safehouse.json", "record": "rules/record_none.json", "harm": "rules/harm_none.json",)"
                                 R"( "entry": "rules/entry_carried.json", "player_actions": "rules/hideout_actions.json"}})");
    write("expeditions/hideout.json", R"({"version": 5, "id": "hideout", "name": "隠れ家", "legs": [{"arena": "hideout", "stage": "hideout"}, {"arena": ")" +
                                          raidArena + R"(", "stage": "raid"}], "after_last": "first", "after_failure": {"leg": 1}})");
}
inline const std::string kHideoutActions = R"({"version": 2, "drop_and_take_items": false, "fire_guns": true, "use_items": true})";

// A lone Match playing a team rule of a content (an index into its teamRules): players are put in by the test outside every
// allotter range, their input written directly, one fixed step a frame.
struct PlayedMatch {
    std::pair<N::MemoryLink, N::MemoryLink> links = N::MemoryLink::Pair({});
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::unique_ptr<O::Product> product;
    K::EntityId next = 5'000'001;
    K::EntityId nextItem = 6'000'001;
    // The connections SteerSeeing made, by player.
    std::map<K::EntityId, K::EntityId> peers;

    // wrap: the test's own registrations around the Match's World; stage: the stage it plays (an index into the
    // content's stages).
    PlayedMatch(std::shared_ptr<const PW::GameContent> content, const std::size_t teamRules, const std::size_t arena = 0,
                const std::function<O::WorldDescription(O::WorldDescription)>& wrap = {}, const std::size_t stage = 0) {
        const auto onStage = [stage](PW::WorldOptions& options) { options.stage = stage; };
        product = BuildMatch(std::move(content), std::make_shared<N::MemoryLink>(links.first), std::make_shared<PW::Seats>(),
                             [c = clock] { return *c; }, arena, {}, 60, teamRules, {}, LoadoutForUsers(), onStage, wrap);
        Run(1);
    }
    K::World& World() { return GameWorld(*product); }
    K::EntityId AddPlayer(const Math::Vec3 feet, const float yaw = 0.0F) { return AddPlayer(feet, yaw, PlayerLoadout()); }
    // ... entering with the list given (the entry's list: world/Carried.hpp).
    K::EntityId AddPlayer(const Math::Vec3 feet, const float yaw, const std::vector<PW::CarriedItem>& list) {
        const K::EntityId id = next++;
        PW::PlayerBody body;
        body.feet = feet;
        body.yaw = yaw;
        PW::PlayerCombat combat;
        combat.hp = World().Resource<PW::GameRules>()->characters.Player().stats.maximumHp;
        PW::PutPlayer(World(), id, {.body = body, .combat = combat, .user = id, .active = {}});  // its hand: Equip
        Equip(World(), id, nextItem, list);
        return id;
    }
    void Steer(const K::EntityId id, const PW::PlayerInput& input) { *World().GetMut<PW::PlayerInput>(id) = input; }
    // The player's input of the next step as a connection's, with the time (a Match tick and its fraction) its player saw
    // as it gave it. From then on the player is the connection's: a step without an input of its own holds the last one
    // (its presses dropped), and Steer is written over.
    void SteerSeeing(const K::EntityId id, const PW::PlayerInput& input, const double seen) {
        if (!peers.contains(id)) {
            const K::EntityId peer = 7'000'001 + peers.size();
            World().Insert(peer, N::PeerControls{id});
            World().Insert(peer, N::PeerInput<PW::PlayerInput>{});
            peers[id] = peer;
        }
        const double whole = std::floor(seen);
        const N::ViewTime view{static_cast<std::uint32_t>(whole), static_cast<std::uint8_t>((seen - whole) * 256.0)};
        World().GetMut<N::PeerInput<PW::PlayerInput>>(peers.at(id))->Set(static_cast<std::uint32_t>(TickOf(World()) + 1), input, view);
    }
    // One shot in the next step at a point, by a player who saw that time; its weapon is ready for it.
    PW::ShotRecord FireSeeing(const K::EntityId id, const Math::Vec3& at, const double seen) {
        const Math::Vec3 eye = Body(id).feet + Math::Vec3{0.0F, World().Resource<PW::GameRules>()->characters.Player().bodySize.eyeHeight, 0.0F};
        PW::PlayerInput fire = LookFrom(eye, at);
        fire.Press(PW::kPressFire, true);
        SteerSeeing(id, fire, seen);
        Run(1);
        const PW::ShotRecord shot = *World().Get<PW::ShotRecord>(id);
        REQUIRE_MESSAGE(shot.tick == TickOf(World()), "the premise: it fired in that step");
        return shot;
    }
    void Press(const K::EntityId id, const PW::PressKey key, const float yaw = 0.0F) {
        PW::PlayerInput input;
        input.present = 1;
        input.yaw = yaw;
        input.Press(key, true);
        Steer(id, input);
    }
    void Release(const K::EntityId id, const float yaw = 0.0F) { Steer(id, PW::PlayerInput{.yaw = yaw, .present = 1}); }
    void Run(const int frames) {
        for (int i = 0; i < frames; ++i) {
            REQUIRE(static_cast<bool>(product->RunFrame()));
            *clock += Ms(16);
        }
    }
    // Presses key for one step's frames, then releases it and runs on a little.
    void Tap(const K::EntityId id, const PW::PressKey key = PW::kPressInteract, const float yaw = 0.0F) {
        Press(id, key, yaw);
        Run(4);
        Release(id, yaw);
        Run(8);
    }
    const PW::PlayerBody& Body(const K::EntityId id) { return *World().Get<PW::PlayerBody>(id); }
    const PW::PlayerCombat& Combat(const K::EntityId id) { return *World().Get<PW::PlayerCombat>(id); }
    // The rounds and the timing of the weapon a player holds.
    std::uint32_t Rounds(const K::EntityId id) { return HeldMagazine(World(), id).rounds; }
    const PW::WeaponTiming& Timing(const K::EntityId id) { return HeldTiming(World(), id); }
};

} // namespace object_fps_pvp::test
