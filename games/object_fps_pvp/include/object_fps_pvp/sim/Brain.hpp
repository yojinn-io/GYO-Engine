#pragma once

// How a monster decides (monster-brain declaration 4.1): its brain is data, a tree of states, and Decide is the one
// place that reads it. Nothing here knows the World: the caller says what is so (BrainFacts) and does what is decided.
//
//   brains/<id>.json   version 5:
//   { "version": 5, "id": "stalker", "think_seconds": 0.1, "hearing": 1, "hearing_behaviour": "investigate",
//     "behaviours": { "patrol": true, "investigate": true }, "wander": { "radius_metres": 5, "least_metres": 2, "way_metres": 10 },
//     "places": [ { "name": "nearby", "about": "last_known", "from_metres": 0, "to_metres": 6, "least_metres": 2, "way_metres": 12 } ],
//     "sight": { "zones": [ { "degrees": 120, "from_metres": 0, "to_metres": 8, "near_seconds": 0.4, "far_seconds": 2 } ],
//                "crouch_scale": 3, "wary_at": 0.4, "forget_seconds": 5, "lose_seconds": 1, "turned_away_seconds": 2 },
//     "states": [ { "name": "calm", "mood": "calm", "do": { "action": "go", "to": "home" },
//                   "to": [ { "state": "hunt", "when": [ { "is": "sees_target" } ] } ] }, ... ] }
//
// A state does one of three things: do, one action; steps, the states inside it one after another (it is entered at the
// first, and only their to changes them); choices, the options inside it, picked again every time it thinks (those whose
// when holds, the highest score, the first written of equals). The first state is where it begins. mood (optional, of any
// state and option): what whoever is near is told of it, by a name of its character's moods (sim/Moods.hpp); one that says
// none has that of the state it is in.
//
// behaviours: those of sim/Behaviours.hpp that a point may have off, which are the ones it asks for (the condition has, and
// hearing_behaviour, without which it hears nothing). What it does without one is the next to that holds: nothing is cut
// out of the tree. wander: how it picks its next post where its point gives it no route.
//
// places: those it picks for itself about another, each time anew. A go may name one as its to, and a rest as its next: it
// picks the next while it looks about.

#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/sim/Behaviours.hpp"
#include "object_fps_pvp/sim/Noticing.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace object_fps_pvp::sim {

// How deep the states of a brain may be, one inside another, and how many it may have.
inline constexpr std::size_t kMaxBrainLevels = 4;
inline constexpr std::size_t kMaxBrainStates = 64;

// How near a place, over the ground, is there.
inline constexpr float kArriveMetres = 0.25F;

enum class BrainPlace : std::uint8_t {
    // Where it last knew somebody to be: seen, heard or shot from.
    LastKnown,
    // Where it was brought out, turned as it was.
    Home,
    // Where its patrol takes it next (world/MonsterPatrol.hpp).
    Post,
    // One of the brain's own places (RingPlace): the go says which.
    Picked,
};

struct Stand final {
    friend bool operator==(const Stand&, const Stand&) = default;
};
struct GoTo final {
    BrainPlace place = BrainPlace::LastKnown;
    // How fast, of what its character walks.
    float speedScale = 1.0F;
    // Picked's: which of the brain's places.
    std::uint32_t picked = 0;
    friend bool operator==(const GoTo&, const GoTo&) = default;
};
struct FaceTarget final {
    friend bool operator==(const FaceTarget&, const FaceTarget&) = default;
};
// It turns to one after another of these, from how it stood as it began (positive: as YawTo's), and holds each a while.
struct Glance final {
    std::vector<float> degrees;
    double holdSeconds = 0.0;
    friend bool operator==(const Glance&, const Glance&) = default;
};
// It looks about, over and over, for from seconds to toSeconds (0: always seconds), another time each time it begins. As it
// begins the post is the next one, or is looked for. With next (which of the brain's places) it is no rest of its patrol's:
// one of that place is picked instead, and it looks about from the way to what the place is about.
struct Rest final {
    Glance looks;
    double seconds = 0.0;
    double toSeconds = 0.0;
    std::optional<std::uint32_t> next{};
    friend bool operator==(const Rest&, const Rest&) = default;
};
// It stands and deals one of its kind's attacks, by its name (sim::MeleeAttack), once that may begin again.
struct Attack final {
    std::string name;
    friend bool operator==(const Attack&, const Attack&) = default;
};
using BrainAction = std::variant<Stand, GoTo, FaceTarget, Glance, Attack, Rest>;

enum class BrainConditionKind : std::uint8_t {
    // It has it in view, and is certain of it (sim/Noticing.hpp).
    SeesTarget,
    // It has somebody in view it is not certain of, sure enough to look into them.
    Suspects,
    // It has a target and has not seen it for value seconds.
    TargetUnseen,
    // It has none, or the one it had died or left.
    NoTarget,
    // It sees it, and between the two bodies are at most value metres over the ground.
    TargetWithin,
    // It sees it, and between them are more than value metres.
    TargetBeyond,
    // attack may begin now: its cooldown is over, and there is somebody to aim it at (world::ReadyAttacks).
    AttackReady,
    // Since it last thought.
    Heard,
    Hurt,
    // The state's go is there.
    Arrived,
    // The state's go has not come forward for value seconds.
    Stuck,
    // The state the condition is written in was entered value seconds ago; with to_seconds, from value to that, another time
    // each time it is entered, so that a player cannot count it out.
    InState,
    // The state's rest is over, and where it goes next is known.
    Rested,
    // Its point has the behaviour on.
    Has,
};
struct BrainCondition final {
    BrainConditionKind is = BrainConditionKind::SeesTarget;
    double value = 0.0;
    // InState's to_seconds (0: always value).
    double upTo = 0.0;
    // AttackReady's: the attack's name.
    std::string attack{};
    // Has': a place in kBehaviours.
    std::size_t behaviour = 0;
    friend bool operator==(const BrainCondition&, const BrainCondition&) = default;
};

// To another state once every condition holds.
struct BrainTransition final {
    std::uint32_t state = 0;
    std::vector<BrainCondition> when;
    friend bool operator==(const BrainTransition&, const BrainTransition&) = default;
};

enum class BrainMeasure : std::uint8_t {
    // Between the two bodies over the ground, in metres, to where it last knew it (no target: as far as can be).
    TargetDistance,
    // What it has left of its HP, from 0 to 1.
    HealthShare,
};
// What a score gains with a measure: fromScore at from, toScore at to, straight between, the same beyond either.
struct BrainScoreLine final {
    BrainMeasure of = BrainMeasure::TargetDistance;
    float from = 0.0F;
    float fromScore = 0.0F;
    float to = 0.0F;
    float toScore = 0.0F;
    friend bool operator==(const BrainScoreLine&, const BrainScoreLine&) = default;
};
struct BrainScore final {
    float base = 0.0F;
    std::vector<BrainScoreLine> add;
    friend bool operator==(const BrainScore&, const BrainScore&) = default;
};

enum class BrainStateKind : std::uint8_t { Do, Steps, Choices };

struct BrainState final {
    std::string name;
    BrainStateKind kind = BrainStateKind::Do;
    // How deep it is (the outermost: 0), and the state it is in.
    std::uint32_t level = 0;
    std::optional<std::uint32_t> parent;
    // Its own, or that of the state it is in (empty: none).
    std::string mood;
    // Do: what it does. Steps, Choices: the states in it, in the file's order.
    BrainAction action;
    std::vector<std::uint32_t> inner;
    std::vector<BrainTransition> to;
    // An option's: when it may be picked (none: always), and how much it is worth.
    std::vector<BrainCondition> when;
    BrainScore score;
    friend bool operator==(const BrainState&, const BrainState&) = default;
};

// Where it picks a post of its own (world::PickPosts), in metres: at most radius from its home, at least least from where it
// stands, and no farther from home than way as it walks there, so not around into the next room.
struct Wander final {
    float radius = 0.0F;
    float least = 0.0F;
    float way = 0.0F;
    friend bool operator==(const Wander&, const Wander&) = default;
};

// What a place it picks may be about.
enum class RingCentre : std::uint8_t {
    // Where it last knew somebody to be, as it picks.
    LastKnown,
};
// Where it picks a place (world::PickPosts), in metres over the ground: from to to away from what it is about, and at least
// least from where it stands. The way there is no longer than way, with as much more as it stands outside the ring, and comes
// no nearer to what it is about than from, or than where it begins.
struct RingPlace final {
    std::string name;
    RingCentre about = RingCentre::LastKnown;
    float from = 0.0F;
    float to = 0.0F;
    float least = 0.0F;
    float way = 0.0F;
    friend bool operator==(const RingPlace&, const RingPlace&) = default;
};

struct Brain final {
    std::string id;
    double thinkSeconds = 0.0;
    Sight sight;
    // It hears a shot as far as the weapon's noise_metres times this (0: it hears nothing).
    float hearing = 0.0F;
    // The behaviour without which it hears nothing (none: it always hears).
    std::optional<std::size_t> hearingBehaviour{};
    // Those a point may have off.
    BehaviourSet behaviours{};
    // Of every one that goes to its post, or rests with no next.
    std::optional<Wander> wander{};
    // Those a go or a rest may name, no two of one name.
    std::vector<RingPlace> places{};
    // Every state, a state before those in it. The first is where it begins.
    std::vector<BrainState> states;
    friend bool operator==(const Brain&, const Brain&) = default;
};

// Whether some action of it takes legs (every one but stand and attack).
[[nodiscard]] bool Moves(const Brain& brain) noexcept;
// The attacks it names, in what it does and in what it asks.
[[nodiscard]] std::vector<std::string> AttacksOf(const Brain& brain);
// The moods it names.
[[nodiscard]] std::vector<std::string> MoodsOf(const Brain& brain);
// How well it hears with these behaviours on: hearing, or 0.
[[nodiscard]] float HearingOf(const Brain& brain, const BehaviourSet& on) noexcept;
// The mood it begins in, before its first thought (empty: none).
[[nodiscard]] std::string_view FirstMood(const Brain& brain) noexcept;

// Reads a brain's file. nullopt with error, naming the state: not version 5; a member, a condition or an action it does
// not know; one missing; an id not of 1 to kMaxContentIdBytes bytes; a number that is not finite and positive (hearing
// may be 0, a score is any finite number); a sight without zones, a zone that ends where it begins or before, over 360 degrees or with one of
// its two times alone; crouch_scale (at least 1), wary_at (over 0, to 1), forget_seconds or lose_seconds missing where a zone
// takes time, or any of them or turned_away_seconds (which may be left out) written where none does; a glance of no angle or of one over half a turn; a to_seconds under its seconds; a line whose two ends measure the same; a state with none or several of do,
// steps and choices, or with an empty one, or with an empty mood; two states of one name; a to that names no state, or one that is neither
// beside it nor beside a state it is in; a state nothing leads to; a condition where it cannot be asked (heard, hurt,
// arrived, stuck, in_state and rested only in a to; arrived and stuck only of a state that goes, rested of one that rests); an option with a to or with
// states in it; choices each of which has a when (none might be left to pick); more than kMaxBrainLevels levels or
// kMaxBrainStates states; a behaviour that is none of kBehaviours', or behaviours other than those it asks for; a state
// something leads out of, but nothing with some of them off; a wander out of its ranges, or none where it goes to its post
// or rests with no next; a place whose to_metres is not over its from_metres, of another's name or of one every brain has (last_known, home,
// post); a go or a next that names none.
[[nodiscard]] std::optional<Brain> ParseBrain(std::string_view text, data::Refusal& refusal);
[[nodiscard]] std::optional<Brain> ParseBrain(std::string_view text, std::string& error);

// A time from least to most, for what a monster (self) does from tick on. Drawn from the two, not by a generator: nothing is
// to be kept, and the same Match draws the same.
[[nodiscard]] double DrawnSeconds(double least, double most, std::uint64_t self, std::uint64_t tick) noexcept;

// Where a mind is in its brain.
struct BrainStanding final {
    // The innermost state it is in (Do or Choices: its option is not a state it is in), and when it entered that and each
    // state around it, by level.
    std::uint32_t state = 0;
    std::array<std::uint64_t, kMaxBrainLevels> entered{};
    // The state or the option whose action it does (none: it has just come to state).
    std::optional<std::uint32_t> doing;
    friend bool operator==(const BrainStanding&, const BrainStanding&) = default;
};

// The state that keeps what it picks as it does what it does: the one around that, or itself where there is none. What was
// picked is forgotten as that state is left or entered again.
[[nodiscard]] std::uint32_t KeeperOf(const Brain& brain, const BrainStanding& standing);
// When it came to a state (nullopt: it is not in it).
[[nodiscard]] std::optional<std::uint64_t> CameTo(const Brain& brain, const BrainStanding& standing, std::uint32_t state);

// What is so when it thinks.
struct BrainFacts final {
    // Whose brain it is: what two monsters of one brain draw differs.
    std::uint64_t self = 0;
    std::uint64_t tick = 0;
    std::uint64_t stepNanos = 0;
    // Its target lives; it sees it now; when it last did.
    bool hasTarget = false;
    bool seesTarget = false;
    bool suspects = false;
    std::uint64_t seenTick = 0;
    float targetDistance = std::numeric_limits<float>::infinity();
    // The attacks AttackReady holds for.
    std::vector<std::string_view> readyAttacks{};
    float healthShare = 1.0F;
    bool heard = false;
    bool hurt = false;
    // It is where it last knew somebody to be (or knows of nobody); it is home; it is at its post;
    // it is at the place it picked (none yet: it is not).
    bool atLastKnown = false;
    bool atHome = false;
    bool atPost = false;
    bool atPicked = false;
    // Its rest is over, and its next post known; ... and the next place of a rest that picks one.
    bool rested = false;
    bool restedAndPicked = false;
    BehaviourSet behaviours{};
    // When its legs last came forward, or had nowhere to go.
    std::uint64_t progressTick = 0;
};

struct BrainDecision final {
    BrainStanding standing;
    BrainAction action;
    // Of what it does (empty: none). It lives in the brain.
    std::string_view mood;
    // Whether the action begins now: it did another before, or came to its state again.
    bool begins = false;
};

// Thinks once. From the outermost state it is in to the innermost, the first to all of whose conditions hold is taken, one
// at most (an outer state's comes first: what is said of it goes for everything in it). At choices the option is picked
// anew. standing: what the last decision left (none: it has not thought yet, and begins).
[[nodiscard]] BrainDecision Decide(const Brain& brain, const std::optional<BrainStanding>& standing, const BrainFacts& facts);

} // namespace object_fps_pvp::sim
