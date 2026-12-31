#pragma once

// What the Sim World (or the Solo World) and the Frame World hand each other: one object of the Product
// (ConfigureClient makes it), shared by every screen.

#include "client/StashRequests.hpp"
#include "object_fps_pvp/client/ActionFace.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/present/Controls.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/FixtureShape.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/OnOff.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Targets.hpp"
#include "object_fps_pvp/world/UseItems.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/physics_3d/Shapes.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace PW = object_fps_pvp::world;

// What the Sim World and the Frame World hand each other (live-frame-sim-thread declaration 4.3, O-13 (3)): one object
// of the Product, each side behind its own lock, neither side waiting for the other. The Sim World's "out" puts the
// newest picture of the game (only the newest is kept: a frame wants the latest); the Frame World's "out" adds the
// controls (the held keys and the view are the newest; the presses add up, so none is lost however the two clocks
// run), and the Sim World's "in" takes them.
// The weapon a player holds, as the picture needs it (the Frame World has no items and reads no rules: the Sim World
// sums them up per player, with the weapon's final values): which weapon (an index into GameRules::weapons: its
// pictures), its magazine (none: a weapon without one), the magazine's rounds and the rounds the player carries of its
// caliber (none: unknown here -- another player's are private -- or no magazine), and when its reload ends (0: none;
// everyone's is seen).
struct HeldView final {
    // Not in the World summary: the Frame World's copy of the picture, not simulation state.
    static constexpr bool kInSummary = false;

    struct MagazineView final {
        std::uint32_t capacity = 0;
        double reloadSeconds = 0.0;
        friend bool operator==(const MagazineView&, const MagazineView&) = default;
    };
    std::uint32_t weapon = 0;
    std::uint32_t slot = 0;  // the holder's slot it is in (0: no item)
    std::optional<MagazineView> magazine;
    std::optional<std::uint32_t> rounds;
    std::optional<std::uint32_t> carried;
    std::uint64_t reloadEndTick = 0;
    // The change of weapons under way (everyone's is seen: ActiveItem is public).
    PW::HeldChange change;
    // What the stage lets its player do with it now (world::JudgeAction); set only where rounds is known.
    bool mayFire = false;
    bool mayReload = false;
    friend bool operator==(const HeldView&, const HeldView&) = default;
};

// What is in the own player's quick slot, as the picture needs it (as HeldView: the Sim World asks the rules): the item, how
// many are left (0: used up, and not taken away yet), whether its player may use it now (world::JudgeAction) and what it
// would do.
struct QuickView final {
    static constexpr bool kInSummary = false;
    std::uint32_t definition = 0;
    std::uint32_t count = 0;
    bool may = false;
    PW::TakeDoes does;
    friend bool operator==(const QuickView&, const QuickView&) = default;
};

struct PlayerSnapshot final {
    K::EntityId id = 0;
    PW::Owner owner;
    std::optional<PW::CharacterKindId> kind;
    // None: it holds no weapon, or (heldComing) one that is not all here yet: the hand stays as it was shown.
    std::optional<HeldView> held;
    bool heldComing = false;
    std::optional<PW::PlayerBody> body;
    std::optional<PW::PlayerCombat> combat;
    std::optional<PW::HitLog> hits;
    std::optional<PW::ShotRecord> shot;
    std::optional<PW::PickupRecord> pickup;
    std::optional<PW::ItemUse> use;
    // The own player's alone.
    std::optional<PW::BodyEffects> effects;
    std::optional<QuickView> quick;
    std::optional<PW::PlayerName> name;
};
// A door of the scene as the Sim World has it (interact-door declaration section 8: one vector per scene kind of the
// scene's objects, each element the id and what the kind replicates, by ascending id).
struct DoorSnapshot final {
    K::EntityId id = 0;
    PW::DoorShape shape;
    std::optional<PW::OnOffState> state;  // none: the Sim World has none now (taken off while the Match hides it)
};
// A target of the scene as the Sim World has it (overhead-ui declaration 3.5, as the doors): its shape, and its state
// while the Match sends it (none: the Sim World has none, or the Match is not sending it now).
struct TargetSnapshot final {
    K::EntityId id = 0;
    PW::TargetShape shape;
    std::optional<PW::TargetState> state;
};
// An item on the ground as the Sim World has it (inventory-i2 declaration 4.10): where it lies, its box and its item's id
// (the Frame World draws it in that item's look).
struct GroundItemSnapshot final {
    K::EntityId id = 0;
    PW::OnGround lying;
    GYO::Engine::Math::Vec3 size{};
    std::string item;
};
// A fixture of the scene as the Sim World has it (safehouse-phase1 declaration S1-J4): its box, whatever it is.
struct FixtureSnapshot final {
    K::EntityId id = 0;
    PW::FixtureShape shape;
};
// A corpse as the Sim World has it (inventory-i4-death declaration 4.7): the Frame World draws the character lying there.
struct CorpseSnapshot final {
    K::EntityId id = 0;
    PW::Corpse corpse;
};
// A thing the interaction key can use, as the Sim World's view meets it (world::FindInteraction): its collider and where
// it stands. Only for the developer console's outlines.
struct InteractableSnapshot final {
    K::EntityId id = 0;
    GYO::Engine::Physics3d::Shape shape;
    GYO::Engine::Physics3d::Pose pose;
};
// A monster as the Sim World has it (monster-body declaration 4.6): what it is, where it stands, what
// it has left, the last attack it began and its mood.
struct MonsterSnapshot final {
    K::EntityId id = 0;
    PW::CharacterKindId kind;
    PW::MonsterBody body;
    PW::MonsterHealth health;
    PW::MonsterAct act;
    PW::MonsterMood mood;
    // Whether the own player is in the area it is of (world::Area; false: of none, or there is no own player).
    bool here = false;
};
struct WorldSnapshot final {
    std::uint64_t version = 0;
    std::vector<PlayerSnapshot> players;  // every entity with an Owner
    std::vector<DoorSnapshot> doors;      // every entity with a DoorShape
    std::vector<TargetSnapshot> targets;  // every entity with a TargetShape, by ascending id
    std::vector<GroundItemSnapshot> ground;  // every item with OnGround, by ascending id
    std::vector<FixtureSnapshot> fixtures;   // every entity with a FixtureShape, by ascending id
    std::vector<CorpseSnapshot> corpses;     // every entity with a Corpse, by ascending id
    std::vector<MonsterSnapshot> monsters;   // every monster, by ascending id
    InventorySnapshot inventory;             // the own player's (InventoryOf)
    std::optional<K::EntityId> focus;     // what the own player's view would use (InteractionFocus)
    std::optional<ActionFace> face;       // what the interaction key does at it (FaceOf; none: no focus, or nothing there)
    // Every Interactable with a collider, while the console shows them (none: not gathered).
    std::optional<std::vector<InteractableSnapshot>> interactables;
    std::string arenaId;                  // the arena the Sim World plays (GameRules)
    std::uint64_t wallsDigest = 0;
    // Those walls once built (a BoxSet's body is shared and immutable: a copy is a reference), for what the Frame
    // World's sounds and labels ask stands between (client::Occluders).
    std::optional<GYO::Engine::Physics3d::BoxSet> walls;
    ClientView view;
};
class ClientExchange final {
public:
    // (Made outside the lock; the lock only swaps the pointer.)
    void PutSnapshot(WorldSnapshot snapshot) {
        auto shared = std::make_shared<WorldSnapshot>(std::move(snapshot));
        const std::lock_guard<std::mutex> lock(snapshotLock_);
        shared->version = ++version_;
        snapshot_ = std::move(shared);
    }
    // The newest picture when it is newer than seen (nullptr otherwise).
    std::shared_ptr<const WorldSnapshot> TakeSnapshot(std::uint64_t& seen) {
        const std::lock_guard<std::mutex> lock(snapshotLock_);
        if (!snapshot_ || snapshot_->version == seen) return nullptr;
        seen = snapshot_->version;
        return snapshot_;
    }
    // viewTick: the Match tick the player saw the others at as it gave them (none: not timed yet); the newest is kept.
    void AddControls(const present::StepInput& step, const std::optional<double> viewTick) {
        const std::lock_guard<std::mutex> lock(controlsLock_);
        Merge(controls_, step);
        viewTick_ = viewTick;
        haveControls_ = true;
    }
    struct Sent final {
        present::StepInput step;
        std::optional<double> viewTick;
    };
    // The controls since the last take (nullopt: none came).
    std::optional<Sent> TakeControls() {
        const std::lock_guard<std::mutex> lock(controlsLock_);
        if (!haveControls_) return std::nullopt;
        Sent taken{controls_, viewTick_};
        controls_.ClearPresses();
        haveControls_ = false;
        return taken;
    }
    // The newest held keys and view; the presses of either add up.
    static void Merge(present::StepInput& into, const present::StepInput& newer) {
        present::StepInput merged = newer;
        merged.ClearPresses();
        merged.AddPresses(into);
        merged.AddPresses(newer);
        into = merged;
    }

    // The hand-in the Frame World asks the Sim World to send (save-loadout declaration 6.3: the save is the Frame
    // World's, the messages the Sim World's): the message and how many sends were asked so far (the Frame World's out
    // sets them; the Sim World's in takes them when the count is newer than taken, and sends once for it).
    void AskHandIn(world::HandInCarried message, const std::uint64_t sends) {
        const std::lock_guard<std::mutex> lock(handInLock_);
        if (sends == handInSends_) return;
        handIn_ = std::move(message);
        handInSends_ = sends;
    }
    [[nodiscard]] std::optional<std::pair<world::HandInCarried, std::uint64_t>> TakeHandIn(const std::uint64_t taken) {
        const std::lock_guard<std::mutex> lock(handInLock_);
        if (handInSends_ == taken) return std::nullopt;
        return std::pair{handIn_, handInSends_};
    }

    // The carried list of the save the Frame World asks the Sim (or Solo) World to say the player wears (WornSave), and
    // how many sends were asked so far, as the hand-in's.
    void AskWear(const std::vector<world::CarriedItem>& list, const std::uint64_t sends) {
        const std::lock_guard<std::mutex> lock(wearLock_);
        if (sends == wearSends_) return;
        wear_ = list;
        wearSends_ = sends;
    }
    [[nodiscard]] std::optional<std::pair<std::vector<world::CarriedItem>, std::uint64_t>> TakeWear(const std::uint64_t taken) {
        const std::lock_guard<std::mutex> lock(wearLock_);
        if (wearSends_ == taken) return std::nullopt;
        return std::pair{wear_, wearSends_};
    }

    // The leave the Frame World asks the Sim World to send (disconnect-keep-seat declaration 4.11: the save is written
    // first, the LeaveMatch the Sim World's): how many sends were asked so far, as the hand-in's.
    void AskLeave(const std::uint64_t sends) noexcept { leaveSends_.store(sends, std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t LeaveSends() const noexcept { return leaveSends_.load(std::memory_order_relaxed); }

    // The item requests a Sim World sent that had no result yet when it went, and the match they were sent to
    // (inventory-i4-move declaration 4.7): the next Sim World of that match sends them again, by their numbers (the
    // Match carries a number out once). A screen change keeps them (Reset does not clear them): only the next Sim
    // World's take does, whichever match it plays.
    struct ItemRequestsInFlight final {
        std::uint64_t match = 0;
        std::vector<world::ItemRequest> requests;
    };
    void PutItemRequests(ItemRequestsInFlight inFlight) {
        const std::lock_guard<std::mutex> lock(itemRequestsLock_);
        itemRequests_ = std::move(inFlight);
    }
    [[nodiscard]] ItemRequestsInFlight TakeItemRequests() {
        const std::lock_guard<std::mutex> lock(itemRequestsLock_);
        return std::exchange(itemRequests_, {});
    }

    // The item ops the inventory page asks (inventory-i4-ui declaration 4.3, 4.8): the Frame World's out adds them, the
    // Sim (or Solo) World's in takes them all, in the order asked, and sends each as a request.
    void AskItemOps(const std::vector<world::ItemOp>& ops) {
        if (ops.empty()) return;
        const std::lock_guard<std::mutex> lock(itemOpsLock_);
        itemOps_.insert(itemOps_.end(), ops.begin(), ops.end());
    }
    [[nodiscard]] std::vector<world::ItemOp> TakeItemOps() {
        const std::lock_guard<std::mutex> lock(itemOpsLock_);
        return std::exchange(itemOps_, {});
    }

    // What is asked between the World and the stash (its own lock). A screen change does not clear them here: SettleStash does
    // what is to be done with each.
    [[nodiscard]] StashRequests& Stash() noexcept { return stash_; }

    // Whether the game is paused (single player's pause: the Frame World's out sets it, the Solo World's in reads it).
    void SetPaused(const bool paused) noexcept { paused_.store(paused, std::memory_order_relaxed); }
    [[nodiscard]] bool Paused() const noexcept { return paused_.load(std::memory_order_relaxed); }

    // Whether the picture carries the things the interaction key can use (the Frame World's out sets it, as Paused).
    void SetShowsInteractables(const bool shows) noexcept { showsInteractables_.store(shows, std::memory_order_relaxed); }
    [[nodiscard]] bool ShowsInteractables() const noexcept { return showsInteractables_.load(std::memory_order_relaxed); }

    // A screen change (both Worlds are being replaced): neither the picture nor the controls of the World that goes
    // reach the next one, nor the item ops it asked.
    void Reset() {
        {
            const std::lock_guard<std::mutex> lock(snapshotLock_);
            snapshot_.reset();
        }
        {
            const std::lock_guard<std::mutex> lock(controlsLock_);
            controls_ = {};
            viewTick_.reset();
            haveControls_ = false;
            paused_.store(false, std::memory_order_relaxed);
        }
        leaveSends_.store(0, std::memory_order_relaxed);
        {
            const std::lock_guard<std::mutex> lock(itemOpsLock_);
            itemOps_.clear();
        }
        {
            const std::lock_guard<std::mutex> lock(wearLock_);
            wear_.clear();
            wearSends_ = 0;
        }
        const std::lock_guard<std::mutex> lock(handInLock_);
        handIn_ = {};
        handInSends_ = 0;
    }

private:
    std::mutex snapshotLock_;
    std::shared_ptr<const WorldSnapshot> snapshot_;
    std::uint64_t version_ = 0;
    std::mutex controlsLock_;
    present::StepInput controls_;
    std::optional<double> viewTick_;
    bool haveControls_ = false;
    std::atomic<bool> paused_{false};
    std::atomic<bool> showsInteractables_{false};
    std::mutex handInLock_;
    world::HandInCarried handIn_;
    std::uint64_t handInSends_ = 0;
    std::atomic<std::uint64_t> leaveSends_{0};
    std::mutex wearLock_;
    std::vector<world::CarriedItem> wear_;
    std::uint64_t wearSends_ = 0;
    std::mutex itemRequestsLock_;
    ItemRequestsInFlight itemRequests_;
    std::mutex itemOpsLock_;
    std::vector<world::ItemOp> itemOps_;
    StashRequests stash_;
};

} // namespace object_fps_pvp::client
