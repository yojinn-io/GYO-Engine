#pragma once

// The game's data in a World: the player's components (decision data under the server authority, replicated from
// the Match), the input component, and the shared rules. Every rule that changes these runs in the fixed step
// (world/PvpWorld.hpp); the Client predicts the movement and the weapon of its own player and takes the rest from
// the Match.

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/character/PrivateAssets.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/DamageRules.hpp"
#include "object_fps_pvp/sim/DeathRules.hpp"
#include "object_fps_pvp/sim/EffectDefinition.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/LifeState.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"
#include "object_fps_pvp/sim/SeatRules.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/LootTables.hpp"
#include "object_fps_pvp/world/MonsterSpawns.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/PortalRooms.hpp"
#include "object_fps_pvp/world/PropGroup.hpp"
#include "object_fps_pvp/world/Rules.hpp"

#include "engine/animation/Resolve.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;

// Where a player stands and looks. feet is the bottom of its upright capsule; the yaw turns +Z toward +X and a
// positive pitch looks down.
struct PlayerBody final {
    Math::Vec3 feet{};
    float verticalVelocity = 0.0F;
    float yaw = 0.0F;
    float pitch = 0.0F;
    std::uint8_t grounded = 1;
    std::uint8_t crouched = 0;
    // The way it faces is its input's yaw turned by this: what the portals it went through have turned it by in this life. The
    // input is the mouse's own direction, which nothing but the mouse changes, so a step simulated again finds the same
    // input and turns it again.
    float viewBasis = 0.0F;
    // The portals it went through in this life. A picture between two states of other counts is of one of them, never of a
    // place between the two.
    std::uint32_t crossings = 0;
    // From 0, standing, to 1, walking, by the way it really went, over the time its pose takes for it (StepBody): a crouched
    // eye goes up and down with the pose (sim::EyeHeight). 0 for a kind without a model: it has no pose.
    float walking = 0.0F;
    // Bit by bit (each float compares its bits), the same equality HashValue hashes: a rollback compares with it.
    friend bool operator==(const PlayerBody& a, const PlayerBody& b) noexcept;
};

inline bool operator==(const PlayerBody& a, const PlayerBody& b) noexcept {
    const auto same = [](const float x, const float y) { return std::bit_cast<std::uint32_t>(x) == std::bit_cast<std::uint32_t>(y); };
    return same(a.feet.x, b.feet.x) && same(a.feet.y, b.feet.y) && same(a.feet.z, b.feet.z) &&
           same(a.verticalVelocity, b.verticalVelocity) && same(a.yaw, b.yaw) && same(a.pitch, b.pitch) &&
           a.grounded == b.grounded && a.crouched == b.crouched && same(a.viewBasis, b.viewBasis) && a.crossings == b.crossings &&
           same(a.walking, b.walking);
}

// A player's life and its shots. Ticks are the World's fixed steps. The weapon's magazine and timing are on the weapon
// it holds (Magazine, WeaponTiming: ActiveItem).
struct PlayerCombat final {
    std::uint32_t hp = 0;
    sim::LifeState life = sim::LifeState::Alive;
    // Lives begun so far (1 for the first): a respawn adds one.
    std::uint32_t lives = 1;
    // The tick this life (or this death) began.
    std::uint64_t lifeTick = 0;
    // The tick the death rules' wait after this death is over (after_death): the player respawns, or its round ends
    // (world/RoundEnd.hpp).
    std::uint64_t respawnTick = 0;
    // The tick of the last shot this player fired (0: none yet) and the shots fired in all.
    std::uint64_t lastShotTick = 0;
    std::uint32_t shots = 0;
    // The tick this player last pulled the trigger on an empty magazine (0: never; UseWeapons). The empty click's sound
    // reads it, as the shot's reads lastShotTick.
    std::uint64_t lastDryTick = 0;
    // The tick this player was last struck and lost HP by it (0: never; StruckTo). Bleeding strikes nobody: what being hurt
    // puts an end to (client/OwnHurt.hpp) goes by this and not by the HP.
    std::uint64_t hurtTick = 0;
    friend bool operator==(const PlayerCombat&, const PlayerCombat&) = default;
};

// What strikes a player (a shot, a landing, the map's outside, a monster's blow) leaves its HP at this: the one way it
// is written.
inline void StruckTo(PlayerCombat& combat, const std::uint32_t hp, const std::uint64_t now) {
    if (hp < combat.hp) combat.hurtTick = now;
    combat.hp = hp;
}

// An effect on a body: which (an index into GameRules::effects), since when, and until when (0: until it is cured).
struct BodyEffect final {
    std::uint16_t effect = 0;
    std::uint64_t startTick = 0;
    std::uint64_t endTick = 0;
    // The tick it is there until: after every tick there is, for one to be cured.
    [[nodiscard]] std::uint64_t Until() const { return endTick != 0 ? endTick : std::numeric_limits<std::uint64_t>::max(); }
    friend bool operator==(const BodyEffect&, const BodyEffect&) = default;
};
// The effects a player has, in the order it got them (world/Effects.hpp), each once. Written when one comes or goes, not
// step by step. Every player starts with none, and has none from the step after its death: who acts on one looks whether
// the player lives. Only its own connection is sent them (ShowPlayers), so at a Client another player has no such component.
struct BodyEffects final {
    static constexpr std::size_t kMost = 8;
    std::vector<BodyEffect> list;
    friend bool operator==(const BodyEffects&, const BodyEffects&) = default;
};

// The item a player is using (world/UseItems.hpp): which, of what definition (every Client sees the use, not the
// item), since when and the tick it is over; all 0: none. Written when a use begins and when it ends, not step by
// step.
struct ItemUse final {
    K::EntityId item = 0;
    std::uint32_t definition = 0;
    std::uint64_t startTick = 0;
    std::uint64_t endTick = 0;
    [[nodiscard]] bool Using() const { return endTick != 0; }
    friend bool operator==(const ItemUse&, const ItemUse&) = default;
};

// A collider a shot answers for (a target; later a crate): when it is the first thing a shot meets,
// JudgeShots names it in the ShotRecord (kind World, target the entity) and the set it belongs to decides what the hit
// does. The core deals it no damage and knows no kind of it (overhead-ui declaration 3.5, O8 (a')). Not decision data,
// not replicated: put at both ends from the scene; the authority's set takes it away while its thing answers for no
// shot (a broken target) and puts it back after.
struct Shootable final {
    // In the World summary by being there: it has no field, so its hash writes nothing and the summary has which
    // entities hold it.
    friend void HashValue(K::Hasher&, const Shootable&) {}
};

// The Match's judgement of a player's last shot (written only at the Match): kind Body, target the character hit, a
// player or a monster (the core dealt the damage); part, the number of the struck part in the target's kind (KindOf: only its own list says what
// the number means); distance, how far the shot first met the target; kind World, target the Shootable met (0: the floor, or a collider that is not Shootable), no
// damage; kind Miss, target 0.
struct ShotRecord final {
    std::uint64_t tick = 0;
    sim::ShotHitKind kind = sim::ShotHitKind::Miss;
    K::EntityId target = 0;
    sim::HitPart part = sim::HitPart::None;
    std::uint32_t damage = 0;
    float distance = 0.0F;
    friend bool operator==(const ShotRecord&, const ShotRecord&) = default;
};

// One hit a player took: when, by whom, where (the number of the part in its own kind's list).
struct Hit final {
    std::uint64_t tick = 0;
    K::EntityId attacker = 0;
    sim::HitPart part = sim::HitPart::None;
    friend bool operator==(const Hit&, const Hit&) = default;
};

// The hits a player took in this life, in order (written only at the Match, through Net::ApplyDiff: a hit is added, a
// new life clears them; the net Module sends these changes, not the whole list). The hit feedback, the hit sounds, the
// kill mark and the animation read it.
struct HitLog final {
    // Of the wire's meaning (net's FieldCodec). 2: Hit::part is a number of the struck player's kind's parts, no fixed
    // head, body and leg (limb-damage-data declaration 7); the bytes are as in 1.
    static constexpr std::uint32_t kNetVersion = 2;
    std::vector<Hit> hits;
    struct Diff final {
        enum class Op : std::uint8_t { Add, Clear };
        Op op = Op::Add;
        Hit hit;
    };
    // Add appends diff.hit, Clear empties the list; both always apply.
    static bool ApplyDiff(HitLog& log, const Diff& diff);
    [[nodiscard]] std::uint32_t Count() const noexcept { return static_cast<std::uint32_t>(hits.size()); }
    // The newest hit (nullptr: none in this life).
    [[nodiscard]] const Hit* Last() const noexcept { return hits.empty() ? nullptr : &hits.back(); }
    friend bool operator==(const HitLog&, const HitLog&) = default;
};

// When a player last picked something up: the tick something moved from the ground to it (0: never). Written only by
// the authority (MoveItems, which a Client does not run); the pickup sound reads it, everyone's (a Client is not sent
// the authority's Interacted).
struct PickupRecord final {
    std::uint64_t tick = 0;
    friend bool operator==(const PickupRecord&, const PickupRecord&) = default;
};

// That a player has set off from the leg, and the gate it set off from (a scene object's entity: the same id at every
// end; cutscene product-deploy-shot J18, revision 3 section 8.4). None: it has not. Written only by the authority's
// deploy gates (world/Fixtures.hpp), by the team rule's departure rule: each, when the player uses a gate; together,
// every player there in the step the leg ended (the gate used last). Decision data, never rolled back, replicated: a
// Client plays its own player's gate's cutscene. At the Match, EndLeg ends the game of a player that has it once its
// Client says it is ready to go (kHoldReadyToGo).
struct DepartureRecord final {
    K::EntityId gate = 0;
    friend bool operator==(const DepartureRecord&, const DepartureRecord&) = default;
};

// How a player's animation stands at the Match (its gait, its jump, the profile's fades): what the hit shapes on its
// bones are placed from (port inventory PV2). Not decision data and not replicated (port declaration PV6): only the
// Match keeps it, stepped by AnimatePlayers; a Client keeps its own for the picture.
struct PlayerMotion final {
    static constexpr bool kInSummary = false;
    sim::Locomotion locomotion;
    // Empty until the first step poses it (character::ResolveBody).
    GYO::Engine::Animation::LayerFades fades;
};

// Whose player this is: the user id the Client connected with.
struct Owner final {
    std::uint64_t userId = 0;
    friend bool operator==(const Owner&, const Owner&) = default;
};

// Which kind of character an entity is: its place in the table of kinds (GameRules::characters, KindOf). Every
// character has it from its spawn, and it never changes. Decision data the authority writes, replicated to everyone.
struct CharacterKindId final {
    std::uint8_t value = 0;
    friend bool operator==(const CharacterKindId&, const CharacterKindId&) = default;
};
void HashValue(K::Hasher& h, const CharacterKindId& v);

// The name a player signed in with (display-name declaration 5.1; empty: none, a display shows PlayerLabel's
// fallback). The Match gives it (NamePlayers) and every Client receives it; no rule reads it, so it is not decision
// data. At most kMaxBytes bytes: what the wire carries (NamePlayers cuts a longer one, its codec refuses one).
struct PlayerName final {
    static constexpr std::size_t kMaxBytes = 128;
    std::string text;
    friend bool operator==(const PlayerName&, const PlayerName&) = default;
};

// The keys of PlayerInput (interact-door declaration 2.4), each a bit of its kind's field. A press lasts one step: the
// net Module clears every press when it holds the last input, so a press added here is cleared without more code. A
// hold is kept while the key is down. The two kinds are two types, so a press is never asked of the holds.
enum class PressKey : std::uint8_t {
    Jump = 1U << 0U,
    Fire = 1U << 1U,
    Reload = 1U << 2U,
    // The interaction key (E): the Match casts the step's view to find what it is used on (JudgeInteractions).
    Interact = 1U << 3U,
    // E held to the Client's settings at a container lying on the ground: it is picked up, not searched (JudgeInteractions,
    // the same view). A press of its own: E alone says "search", so a tap repeated within the round trip picks nothing up.
    PickUp = 1U << 4U,
    // The Client shows its search no more (the page closed): one not done begins anew (StopSearches). The Match cannot see that.
    StopSearch = 1U << 5U,
    // Q: the item in the quick slot is used; pressed in the middle of a use, any, that use ends (UseItems).
    QuickUse = 1U << 6U,
};
enum class HoldKey : std::uint8_t {
    Crouch = 1U << 0U,
    // The Client has loaded the game and drawn it (every input after says so); the Match starts when every expected
    // player is ready (game-flow declaration 3.5).
    Ready = 1U << 1U,
    // The trigger held down: an automatic weapon keeps firing on its cooldown (weapon-switch declaration 3.3).
    Fire = 1U << 2U,
    // The Client of a player that has set off is ready to go on (cutscene product-deploy-shot revision 3, section 8.5):
    // what comes next has loaded and the gate's cutscene is over (played, skipped or none). The authority's sync point
    // waits for it (EndLeg); it never learns how long the cutscene is.
    ReadyToGo = 1U << 3U,
};
inline constexpr PressKey kPressJump = PressKey::Jump;
inline constexpr PressKey kPressFire = PressKey::Fire;
inline constexpr PressKey kPressReload = PressKey::Reload;
inline constexpr PressKey kPressInteract = PressKey::Interact;
inline constexpr PressKey kPressPickUp = PressKey::PickUp;
inline constexpr PressKey kPressStopSearch = PressKey::StopSearch;
inline constexpr PressKey kPressQuickUse = PressKey::QuickUse;
inline constexpr HoldKey kHoldCrouch = HoldKey::Crouch;
inline constexpr HoldKey kHoldReady = HoldKey::Ready;
inline constexpr HoldKey kHoldFire = HoldKey::Fire;
inline constexpr HoldKey kHoldReadyToGo = HoldKey::ReadyToGo;
// PlayerInput::select asking for the default weapon (no slot is numbered so).
inline constexpr std::uint8_t kSelectDefaultWeapon = 255;

// One step of a player's input. present 0: no input this step (a player the Client does not control, or before
// the first input reached the Match): the player neither moves nor turns.
struct PlayerInput final {
    // The net input's name (NetEntry::Input<PlayerInput>): its entry System is ApplyInput:PlayerInput.
    static constexpr std::string_view kName = "PlayerInput";
    float forward = 0.0F;
    float right = 0.0F;
    float yaw = 0.0F;
    float pitch = 0.0F;
    std::uint8_t present = 0;
    std::uint8_t presses = 0;  // PressKey bits
    std::uint8_t holds = 0;    // HoldKey bits
    // The equipment slot (from 1, ActiveItem's numbering) the player asks to change to this step; 0: none;
    // kSelectDefaultWeapon: the default weapon (ActiveItem 0). Like a press it lasts one step (the held input clears it).
    std::uint8_t select = 0;
    [[nodiscard]] bool Pressed(const PressKey key) const { return (presses & static_cast<std::uint8_t>(key)) != 0; }
    [[nodiscard]] bool Held(const HoldKey key) const { return (holds & static_cast<std::uint8_t>(key)) != 0; }
    void Press(const PressKey key, const bool down) { presses = Set(presses, static_cast<std::uint8_t>(key), down); }
    void Hold(const HoldKey key, const bool down) { holds = Set(holds, static_cast<std::uint8_t>(key), down); }
    // What lasts one step (the presses and select) taken out: what a held input keeps.
    void ClearPresses() {
        presses = 0;
        select = 0;
    }
    friend bool operator==(const PlayerInput&, const PlayerInput&) = default;

private:
    static std::uint8_t Set(const std::uint8_t bits, const std::uint8_t key, const bool down) {
        return static_cast<std::uint8_t>(down ? bits | key : bits & ~key);
    }
};

void HashValue(K::Hasher& h, const PlayerBody& v);
void HashValue(K::Hasher& h, const PlayerCombat& v);
void HashValue(K::Hasher& h, const BodyEffects& v);
void HashValue(K::Hasher& h, const ItemUse& v);
void HashValue(K::Hasher& h, const ShotRecord& v);
void HashValue(K::Hasher& h, const HitLog& v);
void HashValue(K::Hasher& h, const PickupRecord& v);
void HashValue(K::Hasher& h, const DepartureRecord& v);
void HashValue(K::Hasher& h, const Owner& v);
void HashValue(K::Hasher& h, const PlayerName& v);
void HashValue(K::Hasher& h, const PlayerInput& v);

// ---- Items (inventory-i1 declaration 3.3; integration declaration S3, S4, S6)

// An item: its definition (an index into GameRules::items). Every item is an entity of its own.
struct Item final {
    std::uint32_t definition = 0;
    friend bool operator==(const Item&, const Item&) = default;
};

// The rounds in a weapon's magazine (only a weapon with a magazine has it).
struct Magazine final {
    std::uint32_t rounds = 0;
    friend bool operator==(const Magazine&, const Magazine&) = default;
};

// A weapon's timing: when it may fire again, and when the reload in progress ends (0: not reloading).
struct WeaponTiming final {
    std::uint64_t nextShotTick = 0;
    std::uint64_t reloadEndTick = 0;
    friend bool operator==(const WeaponTiming&, const WeaponTiming&) = default;
};

// How many a stackable item's stack holds (1 to its definition's stack; a reload takes rounds from it, and the Match
// removes a stack that reaches 0: a Client's prediction may hold 0 until then).
struct Stack final {
    std::uint32_t count = 0;
    friend bool operator==(const Stack&, const Stack&) = default;
};

// Where an item is: its holder and the holder's equipment slot (an index into the character's equipment slots, from 1).
// A relationship (the kernel keeps HeldItems on the holder): moving an item inserts a new ItemIn. An item without it is
// held by no one (on the ground, from the pickup batch on).
struct ItemIn final {
    K::EntityId holder = 0;
    std::uint32_t slot = 0;
    static constexpr K::RelationshipKind kRelationship{.source = "ItemIn", .target = "HeldItems"};
    static K::EntityId TargetOf(const ItemIn& v) noexcept { return v.holder; }
    friend bool operator==(const ItemIn&, const ItemIn&) = default;
};
// The items a holder holds, in no order the two ends share: which item is in which slot is ItemIn::slot's.
using HeldItems = K::RelationshipTarget<ItemIn>;

// The equipment slot whose item a player uses (0: no slot, the player's default weapon, GameRules::defaultWeapon;
// world/Wielding.hpp WieldedBy finds the weapon). Every player has it.
// target is the slot the player wants: equal to slot, no change is under way. A change of weapons (weapon-switch
// declaration 4.2) sets another target (0: the default weapon): from since, the weapon in slot is put away (its
// hideSeconds); then slot becomes target and the new weapon is taken out until readyTick. While target is not slot or
// the tick is before readyTick, the player neither fires nor reloads. Using an item (ItemUse) it keeps the weapon in slot
// put away, no change under way, and takes it out as the use ends.
struct ActiveItem final {
    std::uint32_t slot = 0;
    std::uint32_t target = 0;      // the slot wanted (slot: no change under way)
    std::uint64_t since = 0;       // the tick the change began
    std::uint64_t readyTick = 0;   // the first tick the weapon in slot may be used (0: at once)
    // Holding the weapon of slot, no change under way, usable at once.
    [[nodiscard]] static ActiveItem Holding(const std::uint32_t slot) { return ActiveItem{slot, slot, 0, 0}; }
    [[nodiscard]] bool Changing() const { return target != slot; }
    // Neither changing nor taking the weapon out at tick. Whether the hands are free is asked of the use too (HandsFree).
    [[nodiscard]] bool Ready(const std::uint64_t tick) const { return !Changing() && tick >= readyTick; }
    friend bool operator==(const ActiveItem&, const ActiveItem&) = default;
};

// A player took a weapon at this step: picked it up, or put it in one of its weapon slots by a request, from anywhere but
// another of them (a decision message: written by the authority's MoveItems, in ascending actor order, at most one a
// player and step). SwitchWeapons, the one writer of a change of weapons, reads it the next step: an empty-handed player whose own slot then holds that
// weapon begins to take it out, as of the step it was taken; another weapon in the slot in hand than before the step,
// wherever it came from, is taken out there.
struct WeaponTaken final {
    K::EntityId actor = 0;
    K::EntityId item = 0;
    std::uint64_t tick = 0;
};

// A held stack was used up at this step (a decision message: written by the authority's RemoveEmptyStacks as it removes
// the stack): where it was and what of. MoveItems reads it the same step and fills the quick slot again. A stack moved
// or dropped, or joined to another, is none of these.
struct StackUsedUp final {
    K::EntityId holder = 0;
    std::uint32_t slot = 0;
    std::uint32_t definition = 0;
};

// An item that lay on the ground when this step began was taken into a tree in it (a decision message: written by the
// authority's MoveItems with the step's changes, by ascending item). It may lie on the ground again when the step ends
// (dropped in the same step): where it lies then does not tell. SearchItems and KeepTaken read it the same step.
struct TakenOffGround final {
    K::EntityId item = 0;
};

void HashValue(K::Hasher& h, const Item& v);
void HashValue(K::Hasher& h, const Magazine& v);
void HashValue(K::Hasher& h, const WeaponTiming& v);
void HashValue(K::Hasher& h, const Stack& v);
void HashValue(K::Hasher& h, const ItemIn& v);
void HashValue(K::Hasher& h, const ActiveItem& v);

// An item lying on the ground (inventory-i2 declaration 4.3; integration declaration S8): where (the centre of its box's
// bottom) and which way it faces (as PlayerBody's yaw). An item is held (ItemIn) or on the ground, never both: picking
// it up takes this off and inserts its ItemIn in one batch of commands. Only the authority changes it; its box, pose
// and Interactable follow from it at both ends (PoseGroundItems), and it is in no Walls (it stops neither a body nor a
// shot).
struct OnGround final {
    Math::Vec3 position{};
    float yaw = 0.0F;
    friend bool operator==(const OnGround& a, const OnGround& b) noexcept {
        return a.position.x == b.position.x && a.position.y == b.position.y && a.position.z == b.position.z && a.yaw == b.yaw;
    }
};
void HashValue(K::Hasher& h, const OnGround& v);

// A dead character's items, left where it fell (inventory-i4-integration S13; inventory-i4-death declaration 4.2): a new
// entity the authority spawns when a death or a departure leaves the items (the death rules' items), holding what the
// dead held itself -- each such item's ItemIn names the corpse with the slot it had, and what is inside a container
// stays in it. character: the dead's kind (CharacterKindId), whose equipment slots are the corpse's; user: the dead
// player's user (0: not a player), so a Client draws no corpse while that player still lies dead; at: on the floor
// under the dead body; yaw: which way it lay; tick: the step it was left, where its death clip starts; of: the entity that
// died (a Client draws a monster's body or its corpse, never both; two dead of one step are told apart by nothing else). Decision data,
// written once, never rolled back, replicated to everyone (what is on it is hidden: ShowPlayers).
struct Corpse final {
    std::uint32_t character = 0;
    std::uint64_t user = 0;
    Math::Vec3 at{};
    float yaw = 0.0F;
    std::uint64_t tick = 0;
    K::EntityId of = 0;
    friend bool operator==(const Corpse& a, const Corpse& b) noexcept {
        return a.character == b.character && a.user == b.user && a.at.x == b.at.x && a.at.y == b.at.y && a.at.z == b.at.z &&
               a.yaw == b.yaw && a.tick == b.tick && a.of == b.of;
    }
};
void HashValue(K::Hasher& h, const Corpse& v);

// What each part of a character has left of its own HP, in milli-points, by the part's number less one (0 too for a part
// that has none of its own). Only a character of a kind with such a part has it, from its spawn; whole again at a
// player's respawn (WholePartHealth). Written only at the authority (JudgeShots, StrikePlayers, RespawnPlayers), never rolled back.
struct PartHealth final {
    std::vector<std::uint32_t> hp;
    friend bool operator==(const PartHealth&, const PartHealth&) = default;
};
void HashValue(K::Hasher& h, const PartHealth& v);

// A kind of thing that flies (world/Flights.hpp): a bolt, an attack of a kind of character.
struct FlightKind final {
    std::uint8_t character = 0;
    std::uint8_t attack = 0;
};

// The match's arena, the rule tables it plays with (world/Rules.hpp: the common rules, the end's and the team rule's) and
// the kinds of character, the same at the Match and every Client (a Client World plays only the Match World of its own
// leg: WorldLeg).
struct GameRules final {
    static constexpr bool kInSummary = false;
    sim::ArenaContent arena;
    // The composed rule tables (GameContent::RulesOf): a new rule kind is RuleTables', not a member here.
    RuleTables tables;
    // What the stage lets a player do (JudgeAction): the program's rows, the same at every end, which read the tables.
    std::vector<ActionRule> actionRules = StageActionRules();
    // The game's weapons and items (GameContent's: the same for every team rule). An Item names an index into items.
    std::vector<sim::WeaponDefinition> weapons;
    std::vector<sim::ItemDefinition> items;
    // The game's loot tables (world/Loot.hpp), the same everywhere too: a Client has the chances, never what was rolled.
    std::vector<LootTable> loot;
    // The effects a body can have (effects/effects.json, in its order). A BodyEffect names an index into it.
    std::vector<sim::EffectDefinition> effects;
    // The kinds of character. What is asked of an entity is asked of its own kind (KindOf); what is asked before there
    // is one, or only of a player, of the players' (characters.Player()).
    character::CharacterTable characters;
    // The private animations this end carries, to say so when its characters are not the other's (FollowMatchContent).
    std::optional<character::PrivateAssets> privateAssets;
    // What the monster points bring out (spawns/spawns.json, in its order). A MonsterPoint names an index into it.
    std::vector<MonsterSpawn> monsterSpawns;
    // What they think with (brains/brains.json, in its order). A MonsterSpawn names an index into it. The authority's alone
    // uses it: a Client of other brains plays all the same, so they are in no digest.
    std::vector<sim::Brain> brains;
    // What flies (world::FlightKindsOf: told by the characters, so in no digest). A Flight names an index into it.
    std::vector<FlightKind> flights;
    // The players' default weapon (GameContent::defaultWeapon, an index into weapons: what ActiveItem 0 holds,
    // FinalWeaponRules).
    std::uint32_t defaultWeapon = 0;
    // The arena's walls (BoxSet::Digest): a Client compares it with the Match's (MatchInfo).
    std::uint64_t wallsDigest = 0;
    // The characters' (world::CharacterDigest) and the arena's own values (GameContent::ArenaDigest): a Client compares
    // them with the Match's (MatchInfo).
    std::uint64_t characterDigest = 0;
    std::uint64_t arenaDigest = 0;
    // The arena's scene (world::SceneDigest: every object it places): a Client compares it with the Match's.
    std::uint64_t sceneDigest = 0;
    // The rooms its scene's portals lead into (SceneContent::portalRooms).
    PortalRooms portalRooms;
    // Its props as the colliders they are (SceneContent::propGroups).
    std::vector<PropGroup> propGroups;
};

// The kind of character of a number: an entity's kind is looked up through KindOf alone (CharacterTable::Of).
[[nodiscard]] inline const character::CharacterDefinition& KindOf(const GameRules& rules, const CharacterKindId kind) {
    return rules.characters.Of(kind.value);
}
// A corpse's: the kind of the one that died.
[[nodiscard]] inline const character::CharacterDefinition& KindOf(const GameRules& rules, const Corpse& corpse) {
    return rules.characters.Of(corpse.character);
}
[[nodiscard]] inline CharacterKindId PlayerKind(const GameRules& rules) { return CharacterKindId{rules.characters.player}; }

// The weapon and item tables of the rules (ItemTables.hpp).
[[nodiscard]] inline ItemTables TablesOf(const GameRules& rules) { return ItemTables{rules.weapons, rules.items}; }

// Before the start the players wait where they stand and see only themselves; then the match is played (game-flow
// declaration 3.5).
enum class MatchPhase : std::uint8_t { Waiting = 0, Playing = 1 };

// The Match tells every Client the digest of its arena's walls once they are built (replicated; port declaration PV14;
// 0: not said yet), the digest of the rules it plays with (map-is-map declaration 2.3), the digest of its character
// (11.7), its arena's own values and its scene (interact-door declaration 5.4), whether the match has started, and which
// match this is (a Client compares it with the save's entry before it hands its items in: save-loadout declaration 17.3).
// Which leg it plays (arena, team rule, stage) is its WorldLeg's (world/PvpWorld.hpp), not here.
struct MatchInfo final {
    static constexpr bool kInSummary = false;
    std::uint64_t wallsDigest = 0;
    std::uint64_t rulesDigest = 0;
    std::uint64_t characterDigest = 0;
    std::uint64_t arenaDigest = 0;
    std::uint64_t sceneDigest = 0;
    MatchPhase phase = MatchPhase::Waiting;
    // Playing: the first step of the match (the steps before it wait, also when a Client simulates them again); before the
    // World's own first where it was asked to start late (WorldOptions::timeLeft).
    std::uint64_t startTick = 0;
    // The match's id (not 0 at a Match: --match-id, or one drawn at random when it starts).
    std::uint64_t matchId = 0;
    // Where the players wait for each other after their rounds (sim::AfterExtract::Wait): the users connected, and of them
    // those whose round is settled (both 0 elsewhere).
    std::uint32_t connected = 0;
    std::uint32_t settled = 0;
    friend bool operator==(const MatchInfo&, const MatchInfo&) = default;
};

// A Client's own user id (the one it connected with): the player whose Owner has it is the one it controls.
struct LocalUser final {
    static constexpr bool kInSummary = false;
    std::uint64_t userId = 0;
};

// The entity of the arena's walls (Collider + Transform), put at both ends with this id, outside every allotter
// range (WorldOptions::serverIds and clientIds), before the first step.
inline constexpr K::EntityId kArenaEntity = 3'000'001;

} // namespace object_fps_pvp::world
