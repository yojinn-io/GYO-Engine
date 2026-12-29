// The core PvP script: a fixed sequence of inputs played by the game's three ends, printing the authority digest of
// every World at every frame (and, with --report, what the two ends compare in the handshake: the net registrations
// and the decision dataset). Two builds of the game print the same lines when they play the core PvP the same way:
// the A/B of the mode configuration (mode-config declaration, section 5) compares the output of the build before a
// change with the one after it, on one machine (the digest holds floats: it is not compared across machines).
//
//   gyo_object_fps_pvp_core_script [--report] [--check] [--carry-ak] [--team-rules <id>] [--arena <id>]
//
// Each frame also prints, per World, a "rest" line (the authority digest without PlayerInput's and CharacterKindId's
// terms, nor MonsterSlot's and Corpse's) and an "input" line per player (PlayerInput's fields): the A/B of a change of PlayerInput's form compares those instead of the
// digest (interact-door declaration 9.3).
//
// And "res" lines per player, by user id: its body, its life, the magazine and timing of the weapon it holds, its shot
// and hit records with players named by user id, and the rounds loaded into its magazines so far (every reload that
// ends adds the capacity less the rounds it began with). The A/B of a change of where these are kept compares those
// (inventory-i1 declaration 6). A Client prints the held weapon of its own player only. Every player enters with a
// Nailer in its primary slot (12 rounds) and four stacks of 60 nails in its pockets (Carried); a "reserve" line says
// the rounds it carries (each stack's count, then the sum), which the A/B checks against the rounds loaded.
//
// --team-rules: the Match and the Client play that installed team rule (default: the first, survival); the Local World plays
// the single player's (the solo team rule: it is not chosen).
//
// --arena: every World plays that installed arena (default: the first). The A/B of map-is-map compares an arena
// without a scene, and the training arena under the rules that placed its scene before (map-is-map declaration 6.2).
//
// --carry-ak: every player also carries the AK in its secondary slot and never changes to it (weapon-switch declaration
// section 6: the results are the same as without it).
//
// A shot's input holds Fire as well as pressing it, as the Client sends it (weapon-switch declaration 4.2); the Nailer
// reads only the press.
//
// --check: exits 1 unless the script went through every path it is there for (a head, a body and a leg hit, a kill,
// a respawn, a reload, a fall below the kill height, a landing that hurts, the Clients' walk and hit).
//
// Three parts, each a fresh Product on the shipped content:
//   lone   a Match without connections, its players put in and steered directly (walk, jump, crouch, the three parts,
//          a kill and the respawn, an empty magazine and the reload);
//   fall   the same on open ground without a floor plane: a fall below the kill height, a landing from ten metres;
//   net    a Match and two Clients over memory links: ready, walk, jump, crouch, the shots of one at the other until it
//          dies, its respawn;
//   local  a Local World: its player walks, jumps, fires and reloads.

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/NetChannels.hpp"
#include "object_fps_pvp/world/Player.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/authority/Consistency.hpp"
#include "engine/authority/Registrations.hpp"
#include "engine/net/Link.hpp"
#include "engine/net/MemoryLink.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_time/Sampling.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

// --team-rules: the installed team rule the Match and the Client play (an index into the shipped content's teamRules; 0: the
// first).
std::size_t& ScriptTeamRules() {
    static std::size_t teamRules = 0;
    return teamRules;
}

// --arena: the installed arena every World plays (an index into the shipped content's arenas; 0: the first).
std::size_t& ScriptArena() {
    static std::size_t arena = 0;
    return arena;
}

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace N = GYO::Engine::Net;
namespace A = GYO::Engine::Authority;
namespace P = GYO::Engine::Physics3d;
namespace WT = GYO::Engine::WorldTime;
namespace Math = GYO::Engine::Math;
namespace PW = object_fps_pvp::world;
namespace sim = object_fps_pvp::sim;

constexpr std::int64_t kStep = 15'625'000;
constexpr float kPi = std::numbers::pi_v<float>;

[[noreturn]] void Fail(const std::string& why) {
    std::cerr << "core script: " << why << "\n";
    std::exit(2);
}

void Must(const bool ok, const std::string& why) {
    if (!ok) Fail(why);
}

// The asset store's jobs at once, on the submitting thread: a World generates in the same frames every run.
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

InlineJobs& Jobs() {
    static InlineJobs jobs;
    return jobs;
}

void ReadShippedMaps(O::ProductDescription& description) {
    GYO::Engine::WorldAsset::AssetOptions assets;
    assets.contentRoot = PVP_CONTENT_ROOT;
    assets.executor = &Jobs();
    description.options.Set(assets);
    description.configure = [](O::ProductSetup& setup) { PW::ConfigureGame(setup); };
}

std::shared_ptr<const PW::GameContent> Shipped() {
    static const std::shared_ptr<const PW::GameContent> content = [] {
        std::string error;
        auto loaded = PW::LoadGameContent(PVP_CONTENT_ROOT, error);
        Must(loaded.has_value(), "the shipped content: " + error);
        return std::make_shared<const PW::GameContent>(std::move(*loaded));
    }();
    return content;
}

O::WorldDescription Stepped(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(WT::TimeSampling{kStep, WT::SamplingMode::ManualDelta});
            return {};
        });
    };
    return world;
}

std::unique_ptr<O::Product> Build(O::ProductDescription description) {
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    if (!built) {
        std::string why = built.error().message + " " + built.error().detail;
        for (const O::UnitReportedError& error : built.error().unitErrors) why += "; " + error.code + " " + error.message;
        Fail("a Product does not build: " + why);
    }
    auto product = std::move(built).value();
    for (int frame = 0; frame < 64 && product->Generating("Game"); ++frame) Must(static_cast<bool>(product->RunFrame()), "a frame failed");
    Must(!product->Generating("Game"), "a World did not generate");
    return product;
}

K::World& GameWorld(O::Product& product) { return product.World("Game").GetWorld(); }
std::uint64_t TickOf(K::World& world) { return world.Resource<WT::Tick>()->value; }

std::string Hex(const std::uint64_t value) {
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(value));
    return text;
}

std::string DigestOf(K::World& world) {
    const auto digest = A::Digest(world);
    if (!digest) return "error:" + digest.error().message;
    return Hex(*digest);
}

// The authority digest without the terms of PlayerInput, CharacterKindId, MonsterSlot and Corpse: the digest is a sum of one term per decision
// type (mod 2^64), so a term is taken out by the type's registration (interact-door declaration 9.3 (i); the kind of a
// character is a type the older side of the A/B does not have: pvp-monster-body declaration 10.1 K1; the slot of a monster point and a corpse
// have a field more than there: pvp-monster-loot declaration L1).
std::string RestOf(K::World& world) {
    const auto digest = A::Digest(world);
    if (!digest) return "error:" + digest.error().message;
    const A::AuthorityRegistry* registry = world.Resource<A::AuthorityRegistry>();
    std::uint64_t left = 0;
    for (const A::DataRecord& record : registry->data) {
        const bool leftOut = record.key == K::KeyOf<PW::PlayerInput>() || record.key == K::KeyOf<PW::CharacterKindId>() ||
                              record.key == K::KeyOf<PW::MonsterSlot>() || record.key == K::KeyOf<PW::Corpse>();
        if (!leftOut) continue;
        if (record.options.digestExclude || record.ops->digest == nullptr) continue;
        left += record.ops->digest(world, record.seq);
    }
    return Hex(*digest - left);
}

std::string Bits(const float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    char text[9];
    std::snprintf(text, sizeof text, "%08x", bits);
    return text;
}

// PlayerInput's fields, written so that the A/B maps an older form onto a newer one (interact-door declaration 9.3 (ii)).
std::string InputText(const PW::PlayerInput& v) {
    std::ostringstream out;
    out << "axes=" << Bits(v.forward) << Bits(v.right) << Bits(v.yaw) << Bits(v.pitch) << " present=" << int{v.present}
        << " presses=" << int{v.presses} << " holds=" << int{v.holds} << " select=" << int{v.select};
    return out.str();
}

// The "rest" line and the "input" lines of one World at this frame, by entity id.
void PrintInputs(const std::string& label, K::World& world) {
    std::cout << "rest " << label << " t=" << TickOf(world) << " x=" << RestOf(world) << "\n";
    std::vector<K::EntityId> players = world.Keys<PW::PlayerInput>();
    std::sort(players.begin(), players.end());
    for (const K::EntityId id : players) {
        std::cout << "input " << label << " t=" << TickOf(world) << " e=" << id << " " << InputText(*world.Get<PW::PlayerInput>(id)) << "\n";
    }
}

// ---- res: the results by user id

std::string Float(const float value) {
    char text[32];
    std::snprintf(text, sizeof text, "%a", static_cast<double>(value));
    return text;
}

// A player named by its user id; another entity (a Shootable, the floor's 0, a player gone) by its id.
std::string Named(K::World& world, const K::EntityId id) {
    if (const PW::Owner* owner = world.Get<PW::Owner>(id)) return "u" + std::to_string(owner->userId);
    return "e" + std::to_string(id);
}

// The magazine and timing of the weapon a player holds (none: it holds no weapon).
struct Held {
    std::uint32_t rounds = 0;
    std::uint32_t capacity = 0;
    std::uint64_t nextShotTick = 0;
    std::uint64_t reloadEndTick = 0;
};
std::optional<Held> HeldOf(K::World& world, const K::EntityId player) {
    const K::EntityId item = PW::HeldWeapon(world, player);
    if (item == 0) return std::nullopt;
    const PW::StatView view{*world.Resource<PW::GameRules>(), [&world](const K::EntityId id) { return world.Get<PW::Item>(id); }};
    const std::optional<sim::WeaponRules> weapon = PW::FinalWeaponRules(view, item, player);
    const PW::Magazine* magazine = world.Get<PW::Magazine>(item);
    const PW::WeaponTiming* timing = world.Get<PW::WeaponTiming>(item);
    if (!weapon || !weapon->magazine || magazine == nullptr || timing == nullptr) return std::nullopt;
    return Held{magazine->rounds, weapon->magazine->capacity, timing->nextShotTick, timing->reloadEndTick};
}

// --carry-ak.
bool& CarryAk() {
    static bool carry = false;
    return carry;
}

// What every player enters with: a Nailer with a full magazine and 240 nails in four stacks (and with --carry-ak the AK
// with a full magazine in its secondary slot).
std::vector<PW::CarriedItem> Loadout() {
    std::vector<PW::CarriedItem> list = {{"nailer_v2", "primary", 12, 0},
                                         {"nail_ammo", "pocket_1", 0, 60},
                                         {"nail_ammo", "pocket_2", 0, 60},
                                         {"nail_ammo", "pocket_3", 0, 60},
                                         {"nail_ammo", "pocket_4", 0, 60}};
    if (CarryAk()) list.push_back({"patchwood_ak", "secondary", 30, 0});
    return list;
}

// The users enter with the loadout (the entry's lists).
std::map<std::uint64_t, std::vector<PW::CarriedItem>> CarryLoadout(const std::vector<std::uint64_t>& users) {
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried;
    for (const std::uint64_t user : users) carried[user] = Loadout();
    return carried;
}

// The rounds a player carries: each stack it holds, by slot, and their sum.
std::string ReserveText(K::World& world, const K::EntityId player) {
    std::map<std::uint32_t, std::uint32_t> bySlot;
    if (const PW::HeldItems* items = world.Get<PW::HeldItems>(player)) {
        for (const K::EntityId id : *items) {
            const PW::Stack* stack = world.Get<PW::Stack>(id);
            if (stack != nullptr) bySlot[world.Get<PW::ItemIn>(id)->slot] = stack->count;
        }
    }
    std::uint64_t sum = 0;
    std::string text = "stacks=";
    for (const auto& [slot, count] : bySlot) {
        text += std::to_string(slot) + ":" + std::to_string(count) + ",";
        sum += count;
    }
    return text + " reserve=" + std::to_string(sum);
}

// The rounds loaded into a player's magazines so far, by World and user.
struct Loaded {
    std::optional<Held> last;
    std::uint32_t lives = 0;
    std::uint32_t shots = 0;
    std::uint64_t rounds = 0;
};
std::map<std::string, Loaded>& LoadedByPlayer() {
    static std::map<std::string, Loaded> loaded;
    return loaded;
}

void PrintResults(const std::string& label, K::World& world) {
    std::map<std::uint64_t, K::EntityId> players;
    for (const K::EntityId id : world.Keys<PW::Owner>()) {
        if (world.Get<PW::PlayerBody>(id) != nullptr && world.Get<PW::PlayerCombat>(id) != nullptr) players[world.Get<PW::Owner>(id)->userId] = id;
    }
    const PW::LocalUser* local = world.Resource<PW::LocalUser>();
    const bool client = local != nullptr && local->userId != 0 && label.find(" c") != std::string::npos;
    const std::string at = "res " + label + " t=" + std::to_string(TickOf(world)) + " u=";
    for (const auto& [user, id] : players) {
        const PW::PlayerBody& b = *world.Get<PW::PlayerBody>(id);
        const PW::PlayerCombat& c = *world.Get<PW::PlayerCombat>(id);
        std::cout << at << user << " body=" << Float(b.feet.x) << "," << Float(b.feet.y) << "," << Float(b.feet.z) << ","
                  << Float(b.verticalVelocity) << "," << Float(b.yaw) << "," << Float(b.pitch) << "," << int{b.grounded} << ","
                  << int{b.crouched} << " life=" << c.hp << "," << int(c.life) << "," << c.lives << "," << c.lifeTick << ","
                  << c.respawnTick << "," << c.lastShotTick << "," << c.shots << "\n";
        if (const PW::ShotRecord* shot = world.Get<PW::ShotRecord>(id)) {
            std::cout << at << user << " shot=" << shot->tick << "," << int(shot->kind) << "," << Named(world, shot->target) << ","
                      << int(shot->part) << "," << shot->damage << "," << Float(shot->distance) << "\n";
        }
        if (const PW::HitLog* log = world.Get<PW::HitLog>(id)) {
            // The last hit (none: zeros) and the count, as the line has always read.
            const PW::Hit last = log->Last() != nullptr ? *log->Last() : PW::Hit{};
            std::cout << at << user << " hit=" << last.tick << "," << log->Count() << "," << Named(world, last.attacker) << "," << int(last.part)
                      << "\n";
        }
        // The default weapon's timing, on the player (unarmed-punch declaration 9.5: the core PvP never fires it).
        if (const PW::WeaponTiming* own = world.Get<PW::WeaponTiming>(id)) {
            std::cout << "own " << label << " t=" << TickOf(world) << " u=" << user << " timing=" << own->nextShotTick << ","
                      << own->reloadEndTick << "\n";
        }
        if (client && user != local->userId) continue;
        const std::optional<Held> held = HeldOf(world, id);
        Loaded& loaded = LoadedByPlayer()[label + "/" + std::to_string(user)];
        // A reload that ended in this life put in the capacity less the rounds it began with (last's: no shot while
        // reloading). Its end and a death both clear reloadEndTick: it ended when the player is alive after the step, or
        // when the step loaded rounds or fired (a shot needs the reload done) before a death later in the step.
        if (held && loaded.last && loaded.last->reloadEndTick != 0 && held->reloadEndTick == 0 && c.lives == loaded.lives &&
            (c.life == sim::LifeState::Alive || held->rounds > loaded.last->rounds || c.shots > loaded.shots)) {
            loaded.rounds += held->capacity - loaded.last->rounds;
        }
        loaded.last = held;
        loaded.lives = c.lives;
        loaded.shots = c.shots;
        if (held) {
            std::cout << at << user << " held=" << held->rounds << "," << held->nextShotTick << "," << held->reloadEndTick;
        } else {
            std::cout << at << user << " held=none";
        }
        std::cout << " loaded=" << loaded.rounds << "\n";
        std::cout << at << user << " " << ReserveText(world, id) << "\n";
    }
}

PW::PlayerInput Input(const float forward, const float right, const float yaw, const float pitch = 0.0F) {
    PW::PlayerInput input;
    input.present = 1;
    input.Hold(PW::kHoldReady, true);
    input.forward = forward;
    input.right = right;
    input.yaw = yaw;
    input.pitch = pitch;
    return input;
}

PW::PlayerInput Pressed(PW::PlayerInput input, const bool jump, const bool fire, const bool reload, const bool crouch = false) {
    input.Press(PW::kPressJump, jump);
    input.Press(PW::kPressFire, fire);
    input.Hold(PW::kHoldFire, fire);
    input.Press(PW::kPressReload, reload);
    input.Hold(PW::kHoldCrouch, crouch);
    return input;
}

// What the script went through (--check).
struct Coverage {
    std::map<std::string, int> seen;
    void Note(const std::string& what) { ++seen[what]; }
    void Shot(const PW::ShotRecord& shot) {
        if (shot.kind != sim::ShotHitKind::Body) {
            Note("miss");
            return;
        }
        const sim::BodyPart* part = Shipped()->characters.Player().parts.Find(shot.part);
        Note(part != nullptr ? part->name : "part?");
    }
};

// ---- lone: a Match the script steers directly

struct Lone {
    std::pair<N::MemoryLink, N::MemoryLink> links = N::MemoryLink::Pair({});
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::unique_ptr<O::Product> product;
    K::EntityId next = 5'000'001;
    // The players' items: ids of their own, so the players' ids stay what they were before players carried items.
    K::EntityId nextItem = 6'000'001;
    std::string label;

    Lone(std::string name, std::shared_ptr<const PW::GameContent> content) : label(std::move(name)) {
        O::ProductDescription description;
        description.name = "pvp-match";
        N::NetProductOptions net;
        object_fps_pvp::world::SetGameNet(net);
        net.role = N::NetRole::Server;
        net.link = std::make_shared<N::MemoryLink>(links.first);
        net.clock = [c = clock] { return *c; };
        net.seed = 7;
        auto seats = std::make_shared<PW::Seats>();
        net.admission = PW::SeatAdmission(seats);
        description.options.Set(net);
        ReadShippedMaps(description);
        description.worlds.push_back(Stepped(PW::MatchWorld({.content = std::move(content), .arena = ScriptArena(), .teamRules = ScriptTeamRules(), .seats = seats})));
        product = Build(std::move(description));
        Run(1);
    }
    K::World& World() { return GameWorld(*product); }
    K::EntityId Add(const Math::Vec3 feet, const float yaw) {
        const K::EntityId id = next++;
        PW::PlayerBody body;
        body.feet = feet;
        body.yaw = yaw;
        const PW::GameRules& rules = *World().Resource<PW::GameRules>();
        PW::PlayerCombat combat;
        combat.hp = rules.characters.Player().stats.maximumHp;
        PW::PutPlayer(World(), id, {.body = body, .combat = combat, .user = id, .active = {}});  // its hand: PutCarried
        const std::vector<PW::CarriedItem> loadout = Loadout();
        const PW::CarriedPlan plan = PW::PlanCarried(rules, id, loadout);
        Must(plan.refused.empty(), label + ": the loadout is refused");
        PW::PutCarried(World(), id, plan, nextItem);
        return id;
    }
    void Steer(const K::EntityId id, const PW::PlayerInput& input) { *World().GetMut<PW::PlayerInput>(id) = input; }
    void Run(const int frames) {
        for (int i = 0; i < frames; ++i) {
            Must(static_cast<bool>(product->RunFrame()), label + ": a frame failed");
            *clock += std::chrono::milliseconds(16);
            std::cout << label << " t=" << TickOf(World()) << " d=" << DigestOf(World()) << "\n";
            PrintInputs(label, World());
            PrintResults(label, World());
        }
    }
    const PW::PlayerCombat& Combat(const K::EntityId id) { return *World().Get<PW::PlayerCombat>(id); }
    Held Weapon(const K::EntityId id) {
        const std::optional<Held> held = HeldOf(World(), id);
        Must(held.has_value(), label + ": a player holds no weapon");
        return *held;
    }
    const PW::PlayerBody& Body(const K::EntityId id) { return *World().Get<PW::PlayerBody>(id); }
};

void PlayLone(Coverage& coverage) {
    Lone lone("lone", Shipped());
    // Walk to the +Z wall, a jump on the way, a crouched stretch.
    const K::EntityId walker = lone.Add({5, 0, 5}, 0.0F);
    lone.Steer(walker, Input(1, 0, 0));
    lone.Run(20);
    lone.Steer(walker, Pressed(Input(1, 0, 0), true, false, false));
    lone.Run(1);
    lone.Steer(walker, Input(1, 0, 0));
    lone.Run(40);
    lone.Steer(walker, Pressed(Input(1, 0.5F, 0.3F), false, false, false, true));
    lone.Run(30);
    lone.Steer(walker, Input(0, 0, 0.3F));
    lone.Run(10);
    lone.World().Despawn(walker);
    // B stands at (5, 0, 8) facing A at (5, 0, 3): a head, a body and a leg shot.
    const K::EntityId b = lone.Add({5, 0, 8}, kPi);
    lone.Run(4);
    const auto shootAt = [&](const float height, const float side) {
        const K::EntityId a = lone.Add({5, 0, 3}, 0.0F);
        const PW::PlayerInput aim = Input(0, 0, std::atan2(side, 5.0F), -std::atan2(height - 1.6F, 5.0F));
        lone.Steer(a, aim);
        lone.Run(2);
        lone.Steer(a, Pressed(aim, false, true, false));
        lone.Run(1);
        coverage.Shot(*lone.World().Get<PW::ShotRecord>(a));
        lone.World().Despawn(a);
    };
    shootAt(1.68F, 0.0F);
    shootAt(1.2F, 0.0F);
    shootAt(0.7F, 0.18F);
    // A keeps firing at B's chest: B dies, A empties the magazine and reloads, B respawns.
    const K::EntityId a = lone.Add({5, 0, 3}, 0.0F);
    const PW::PlayerInput chest = Input(0, 0, 0, -std::atan2(1.2F - 1.6F, 5.0F));
    bool died = false;
    std::uint32_t livesAtKill = 0;
    std::uint64_t respawn = 0;
    for (int round = 0; round < 40 && lone.Weapon(a).rounds > 0; ++round) {
        lone.Steer(a, Pressed(chest, false, true, false));
        lone.Run(1);
        coverage.Shot(*lone.World().Get<PW::ShotRecord>(a));
        if (!died && lone.Combat(b).life == sim::LifeState::Dead) {
            died = true;
            livesAtKill = lone.Combat(b).lives;
            respawn = lone.Combat(b).respawnTick;
            coverage.Note("kill");
        }
        lone.Steer(a, chest);
        lone.Run(11);
    }
    if (lone.Weapon(a).rounds == 0) coverage.Note("empty");
    lone.Steer(a, Pressed(chest, false, false, true));
    lone.Run(1);
    lone.Steer(a, chest);
    const std::uint64_t reloadEnd = lone.Weapon(a).reloadEndTick;
    while (reloadEnd != 0 && TickOf(lone.World()) < reloadEnd + 2) lone.Run(1);
    if (reloadEnd != 0 && lone.Weapon(a).rounds == lone.Weapon(a).capacity) coverage.Note("reload");
    lone.Steer(a, Input(0, 0, 1.0F));
    while (died && TickOf(lone.World()) < respawn + 4) lone.Run(1);
    lone.Run(4);
    if (died && lone.Combat(b).lives > livesAtKill && lone.Combat(b).life == sim::LifeState::Alive) coverage.Note("respawn");
}

// ---- fall: open ground, no floor plane

void PlayFall(Coverage& coverage) {
    auto content = std::make_shared<PW::GameContent>(*Shipped());
    content->arenas[ScriptArena()].floor = std::nullopt;
    {
        Lone lone("fall", content);
        auto built = P::BoxSet::Build(std::vector<Math::Aabb>{{{100.0F, 0.0F, 100.0F}, {101.0F, 1.0F, 101.0F}}});
        Must(static_cast<bool>(built), "the open walls");
        lone.World().Insert(PW::kArenaEntity, P::Collider{P::Shape{std::move(*built)}});
        const K::EntityId faller = lone.Add({5, 0, 5}, 0.0F);
        lone.Steer(faller, Input(0, 0, 0));
        for (int step = 0; step < 64 * 5 && lone.Combat(faller).life == sim::LifeState::Alive; ++step) lone.Run(1);
        if (lone.Combat(faller).life == sim::LifeState::Dead) coverage.Note("fell");
        lone.Run(8);
    }
    {
        Lone lone("land", content);
        auto built = P::BoxSet::Build(std::vector<Math::Aabb>{{{100.0F, 0.0F, 100.0F}, {101.0F, 1.0F, 101.0F}},
                                                              {{0.0F, -1.0F, 0.0F}, {20.0F, 0.0F, 20.0F}}});
        Must(static_cast<bool>(built), "the ground");
        lone.World().Insert(PW::kArenaEntity, P::Collider{P::Shape{std::move(*built)}});
        const K::EntityId id = lone.Add({5, 10, 5}, 0.0F);
        lone.World().GetMut<PW::PlayerBody>(id)->grounded = 0;
        lone.Steer(id, Input(0, 0, 0));
        lone.Run(64 * 3);
        const PW::PlayerCombat& combat = lone.Combat(id);
        if (combat.life == sim::LifeState::Alive && combat.hp < lone.World().Resource<PW::GameRules>()->characters.Player().stats.maximumHp) coverage.Note("landing");
    }
}

// ---- net: a Match and two Clients over memory links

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

struct Net {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    std::unique_ptr<O::Product> match;
    std::vector<std::unique_ptr<O::Product>> clients;

    Net() {
        auto seats = std::make_shared<PW::Seats>(4);
        std::vector<N::MemoryLink> serverEnds;
        for (int i = 0; i < 2; ++i) {
            N::MemoryLinkSettings settings;
            settings.seed = static_cast<std::uint64_t>(60 + i);
            settings.aToB.fixedDelaySteps = 2;
            settings.bToA.fixedDelaySteps = 2;
            links.push_back(N::MemoryLink::Pair(settings));
            serverEnds.push_back(links.back().first);
        }
        auto reader = [c = clock] { return *c; };
        {
            O::ProductDescription description;
            description.name = "pvp-match";
            N::NetProductOptions net;
            object_fps_pvp::world::SetGameNet(net);
            net.role = N::NetRole::Server;
            net.link = std::make_shared<HubLink>(serverEnds);
            net.clock = reader;
            net.seed = 7;
            net.admission = PW::SeatAdmission(seats);
            description.options.Set(net);
            ReadShippedMaps(description);
            description.worlds.push_back(Stepped(
                PW::MatchWorld({.content = Shipped(), .arena = ScriptArena(), .teamRules = ScriptTeamRules(), .seats = seats, .expectUsers = {1, 2}, .carried = CarryLoadout({1, 2})})));
            match = Build(std::move(description));
        }
        for (int i = 0; i < 2; ++i) {
            const auto user = static_cast<std::uint64_t>(i + 1);
            O::ProductDescription description;
            description.name = "pvp-client";
            N::NetProductOptions net;
            object_fps_pvp::world::SetGameNet(net);
            net.role = N::NetRole::Client;
            net.link = std::make_shared<N::MemoryLink>(links[static_cast<std::size_t>(i)].second);
            net.clock = reader;
            description.options.Set(net);
            ReadShippedMaps(description);
            O::WorldDescription world = Stepped(PW::ClientWorld({.content = Shipped(), .arena = ScriptArena(), .teamRules = ScriptTeamRules(), .localUser = user}));
            world.prepare.push_back([target = N::NetConnectTarget{N::MemoryLink::EndpointA(), user, {}}](K::World& w)
                                        -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                w.SetResource(target);
                return {};
            });
            description.worlds.push_back(std::move(world));
            clients.push_back(Build(std::move(description)));
        }
    }
    K::World& Match() { return GameWorld(*match); }
    K::World& Client(const std::size_t i) { return GameWorld(*clients[i]); }
    void Frame(const std::vector<std::optional<PW::PlayerInput>>& inputs) {
        for (std::size_t i = 0; i < clients.size(); ++i) {
            if (i < inputs.size() && inputs[i]) {
                if (auto* local = N::LocalInput<PW::PlayerInput>(Client(i))) {
                    const auto target = static_cast<std::uint32_t>(TickOf(Client(i)) + 1);
                    local->Set(target, *inputs[i], N::ViewTime{target, 0});
                }
            }
        }
        Must(static_cast<bool>(match->RunFrame()), "net: a Match frame failed");
        for (auto& client : clients) Must(static_cast<bool>(client->RunFrame()), "net: a Client frame failed");
        for (auto& link : links) link.first.Advance();
        *clock += std::chrono::milliseconds(16);
        std::cout << "net m t=" << TickOf(Match()) << " d=" << DigestOf(Match());
        for (std::size_t i = 0; i < clients.size(); ++i) std::cout << " c" << i + 1 << " t=" << TickOf(Client(i)) << " d=" << DigestOf(Client(i));
        std::cout << "\n";
        PrintInputs("net m", Match());
        for (std::size_t i = 0; i < clients.size(); ++i) PrintInputs("net c" + std::to_string(i + 1), Client(i));
        PrintResults("net m", Match());
        for (std::size_t i = 0; i < clients.size(); ++i) PrintResults("net c" + std::to_string(i + 1), Client(i));
    }
    void Frames(const int n, const std::vector<std::optional<PW::PlayerInput>>& inputs = {}) {
        for (int i = 0; i < n; ++i) Frame(inputs);
    }
};

K::EntityId PlayerOf(K::World& world, const std::uint64_t user) {
    for (const K::EntityId id : world.Entities()) {
        const PW::Owner* owner = world.Get<PW::Owner>(id);
        if (owner != nullptr && owner->userId == user) return id;
    }
    return 0;
}

void PlayNet(Coverage& coverage, const bool report) {
    Net net;
    if (report) {
        const auto print = [](const char* end, K::World& world) {
            const N::NetWorldLink* link = world.Resource<N::NetWorldLink>();
            Must(link != nullptr && link->registry != nullptr, "no net registrations");
            std::cout << "report " << end << " protocol " << Hex(link->registry->Hash()) << "\n";
            for (const auto& e : link->registry->components) std::cout << "report " << end << " c " << e->name << " v" << e->version << "\n";
            for (const auto& e : link->registry->resources) std::cout << "report " << end << " r " << e->name << " v" << e->version << "\n";
            for (const auto& e : link->registry->messages) std::cout << "report " << end << " m " << e->name << " v" << e->version << "\n";
            for (const auto& e : link->registry->inputs) std::cout << "report " << end << " i " << e->name << " v" << e->version << "\n";
            const auto dataset = A::DatasetReport(world);
            std::istringstream lines(dataset ? *dataset : "error: " + dataset.error().message);
            for (std::string line; std::getline(lines, line);) std::cout << "report " << end << " dataset " << line << "\n";
        };
        print("match", net.Match());
        print("client", net.Client(0));
    }
    // Waiting, then both ready.
    net.Frames(60, {Input(0, 0, 0), Input(0, 0, 0)});
    const K::EntityId one = PlayerOf(net.Match(), 1);
    const K::EntityId two = PlayerOf(net.Match(), 2);
    Must(one != 0 && two != 0, "net: the players are not seated");
    net.Frames(20, {Input(0, 0, 0), Input(0, 0, 0)});
    // One walks and jumps; the other crouches.
    const float yaw = net.Match().Get<PW::PlayerBody>(one)->yaw;
    const Math::Vec3 start = net.Match().Get<PW::PlayerBody>(one)->feet;
    net.Frames(20, {Input(1, 0, yaw), Pressed(Input(0, 0, 0), false, false, false, true)});
    net.Frame({Pressed(Input(1, 0, yaw), true, false, false), Pressed(Input(0, 0, 0), false, false, false, true)});
    net.Frames(30, {Input(1, 0, yaw), Input(0, 0, 0)});
    net.Frames(40, {Input(0, 0, yaw), Input(0, 0, 0)});
    if (Math::Length(net.Client(1).Get<PW::PlayerBody>(one)->feet - start) > 0.5F) coverage.Note("net-walk");
    // One shoots two's chest every cooldown until two dies, then waits for the respawn.
    bool died = false;
    for (int round = 0; round < 30 && !died; ++round) {
        const Math::Vec3 from = net.Match().Get<PW::PlayerBody>(one)->feet;
        const Math::Vec3 to = net.Match().Get<PW::PlayerBody>(two)->feet;
        const Math::Vec3 aimAt = to + Math::Vec3{0, 1.2F, 0} - (from + Math::Vec3{0, 1.6F, 0});
        const float aimYaw = std::atan2(aimAt.x, aimAt.z);
        const float aimPitch = -std::atan2(aimAt.y, std::sqrt(aimAt.x * aimAt.x + aimAt.z * aimAt.z));
        net.Frames(4, {Input(0, 0, aimYaw, aimPitch), Input(0, 0, 0)});
        net.Frame({Pressed(Input(0, 0, aimYaw, aimPitch), false, true, false), Input(0, 0, 0)});
        net.Frames(10, {Input(0, 0, aimYaw, aimPitch), Input(0, 0, 0)});
        const PW::HitLog* seen = net.Client(1).Get<PW::HitLog>(two);
        if (seen != nullptr && seen->Count() > 0) coverage.Note("net-hit");
        died = net.Match().Get<PW::PlayerCombat>(two)->life == sim::LifeState::Dead;
    }
    if (died) coverage.Note("net-kill");
    net.Frames(64 * 3 + 40, {Input(0, 0, 0), Input(0, 0, 0)});
    if (died && net.Match().Get<PW::PlayerCombat>(two)->lives == 2) coverage.Note("net-respawn");
}

// ---- local: a Local World

void PlayLocal(Coverage& coverage, const bool report) {
    O::ProductDescription description;
    description.name = "pvp-solo";
    ReadShippedMaps(description);
    description.worlds.push_back(Stepped(PW::LocalWorld({.content = Shipped(), .arena = ScriptArena(), .localUser = 9, .spawn = 1, .carried = CarryLoadout({9})})));
    auto product = Build(std::move(description));
    K::World& world = GameWorld(*product);
    if (report) {
        const auto dataset = A::DatasetReport(world);
        std::istringstream lines(dataset ? *dataset : "error: " + dataset.error().message);
        for (std::string line; std::getline(lines, line);) std::cout << "report local dataset " << line << "\n";
    }
    const auto frame = [&] {
        Must(static_cast<bool>(product->RunFrame()), "local: a frame failed");
        std::cout << "local t=" << TickOf(world) << " d=" << DigestOf(world) << "\n";
        PrintInputs("local", world);
        PrintResults("local", world);
    };
    frame();
    const K::EntityId player = PlayerOf(world, 9);
    Must(player != 0, "local: no player");
    const float yaw = world.Get<PW::PlayerBody>(player)->yaw;
    for (int i = 0; i < 160; ++i) {
        PW::PlayerInput input = Input(i < 80 ? 1.0F : 0.0F, i % 40 < 20 ? 0.0F : 0.5F, yaw + 0.01F * static_cast<float>(i));
        input = Pressed(input, i == 30, i % 12 == 0 && i < 120, i == 130, i >= 100 && i < 110);
        world.Insert(player, input);
        frame();
    }
    if (world.Get<PW::PlayerCombat>(player)->shots > 0) coverage.Note("local-shots");
}

} // namespace

int main(const int argc, char** argv) {
    bool report = false;
    bool check = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--report") {
            report = true;
        } else if (arg == "--check") {
            check = true;
        } else if (arg == "--team-rules" && i + 1 < argc) {
            const auto found = Shipped()->FindTeamRules(argv[++i]);
            if (!found) {
                std::cerr << "no installed team rule " << argv[i] << "\n";
                return 2;
            }
            ScriptTeamRules() = *found;
        } else if (arg == "--arena" && i + 1 < argc) {
            const auto found = Shipped()->FindArena(argv[++i]);
            if (!found) {
                std::cerr << "no installed arena " << argv[i] << "\n";
                return 2;
            }
            ScriptArena() = *found;
        } else if (arg == "--carry-ak") {
            CarryAk() = true;
        } else {
            std::cerr << "usage: gyo_object_fps_pvp_core_script [--report] [--check] [--carry-ak] [--team-rules <id>] [--arena <id>]\n";
            return 2;
        }
    }
    Coverage coverage;
    PlayLone(coverage);
    PlayFall(coverage);
    PlayNet(coverage, report);
    PlayLocal(coverage, report);
    std::cout << "coverage";
    for (const auto& [what, count] : coverage.seen) std::cout << " " << what << "=" << count;
    std::cout << "\n";
    if (!check) return 0;
    int missing = 0;
    for (const char* what : {"head", "body", "leg", "kill", "empty", "reload", "respawn", "fell", "landing", "net-walk", "net-hit", "net-kill",
                             "net-respawn", "local-shots"}) {
        if (!coverage.seen.contains(what)) {
            std::cerr << "core script: did not go through " << what << "\n";
            ++missing;
        }
    }
    return missing == 0 ? 0 : 1;
}
