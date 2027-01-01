#pragma once

// A blow a character deals with its own body (its character.json's attacks; monster-brain declaration 4.2, 5.5): told by
// its windup, it strikes once, everybody it reaches at that moment, and is followed by its recovery. When it is dealt is
// not said here (a monster's brain does).
//
// Where it goes is its shape's (pvp-boss declaration 4.1). An arc goes out from the body as it is turned. A circle and a
// box go to landings, places chosen as it begins and never moved after: whoever leaves them in the windup is not struck.
// A bolt is thrown (pvp-monster-bolt declaration 4.1): what strikes is what flies, on its way.

#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/Flight.hpp"
#include "object_fps_pvp/sim/GivenEffect.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

enum class AttackShape : std::uint8_t {
    // To its front, so far and so wide.
    Arc,
    // Round each landing, on the ground under whom it is aimed at.
    Circle,
    // From its feet toward whom it is aimed at, as far as it reaches: a landing is the far end.
    Box,
    // Thrown at whom it is after, and on its way by itself from the strike on.
    Bolt,
};
enum class AttackAim : std::uint8_t {
    // At whom it is after.
    Target,
    // At those it sees, one after another.
    Turns,
};

// The most landings an attack may have: what the wire has room for (world::MonsterAct), one for each player of a match.
inline constexpr std::size_t kMaxLandings = 4;

// A part of the body that goes to a landing: over it in the windup, down on it as the attack strikes, and back.
struct PartMove final {
    HitPart part = HitPart::None;
    // Which landing, from 0. One the attack has not this time (fewer to aim at) leaves the part where it is.
    std::uint8_t landing = 0;
    // From the landing to the part's middle as it strikes, turned with the way from the striker to the landing.
    GYO::Engine::Math::Vec3 offset{};
    // How far over that it waits.
    float aboveMetres = 0.0F;
    // How long before the strike it comes down, and before the end it goes back.
    double dropSeconds = 0.0;
    double returnSeconds = 0.0;
    friend bool operator==(const PartMove& a, const PartMove& b) noexcept {
        return a.part == b.part && a.landing == b.landing && a.offset.x == b.offset.x && a.offset.y == b.offset.y && a.offset.z == b.offset.z &&
               a.aboveMetres == b.aboveMetres && a.dropSeconds == b.dropSeconds && a.returnSeconds == b.returnSeconds;
    }
};
// A part that can be struck only from the strike on, for so long. One that any attack of a kind exposes is covered at
// every other time.
struct Exposure final {
    HitPart part = HitPart::None;
    double seconds = 0.0;
    friend bool operator==(const Exposure&, const Exposure&) = default;
};

// How a bolt is thrown. Its way is chosen so long before the strike, and no more changed: to where whom it is aimed at will be
// as it gets there if he goes on as he does then.
struct BoltThrow final {
    double lockSeconds = 0.0;
    // How much of his going on counts: 0, none (to where he is), to 1.
    float lead = 0.0F;
    Flies flies{};
    friend bool operator==(const BoltThrow&, const BoltThrow&) = default;
};

struct MeleeAttack final {
    // What a brain names it by.
    std::string name;
    // In milli-points, on a part that takes all of it.
    std::uint32_t damage = 0;
    // Over the ground, from the surface of its body: an arc's and a bolt's to the surface of another's, the others' to its
    // middle. (Of a bolt: to throw it. How far it flies is its own.)
    float reachMetres = 0.0F;
    // An arc's (else 0): the whole angle it reaches to its front, over the ground.
    float arcDegrees = 0.0F;
    // From its begin to its strike, from there to its end, and from its begin to when it may begin again.
    double windupSeconds = 0.0;
    double recoverySeconds = 0.0;
    double cooldownSeconds = 0.0;
    AttackShape shape = AttackShape::Arc;
    // A circle's; a box's; and how high either is, from the landing or from the striker's feet (else 0).
    float radiusMetres = 0.0F;
    float widthMetres = 0.0F;
    float heightMetres = 0.0F;
    // A circle's or a box's: the whole angle to its front whom it may be aimed at must be in, over the ground, so that one
    // slow to turn has to turn to them first (none: they may be at any side, however it stands). Where it lands and whom it
    // strikes there do not go by it.
    std::optional<float> facingDegrees{};
    // Whom its landings go to, and how many it has at most (an arc and a bolt have none).
    AttackAim aim = AttackAim::Target;
    std::uint8_t landings = 0;
    std::vector<PartMove> moves{};
    std::optional<Exposure> exposes{};
    // A bolt's.
    std::optional<BoltThrow> bolt{};
    // The effects those it strikes get, if they live (pvp-effects-monster declaration 4).
    std::vector<GivenEffect> gives{};
    friend bool operator==(const MeleeAttack&, const MeleeAttack&) = default;
};

// An attack goes by its place in its kind's list, a byte on the wire.
inline constexpr std::size_t kMaxAttacks = std::numeric_limits<std::uint8_t>::max();

// Reads the attacks of a character file (its "attacks" member: a list of one or more) of a character of these parts, in
// the file's order. nullopt with error: a member of one missing or unknown (each shape takes its own), an empty name or
// one twice, a damage that is not a whole number of milli-points, another number that is not finite and positive (a
// move's offset is any finite place, its above_metres may be 0), an arc or a facing_degrees above 360, not 1 to kMaxLandings landings, several
// at one target, a part the character has not or that moves twice, a landing the attack has not, a drop longer than the
// windup, a return or an exposure longer than the recovery, a lock_seconds not shorter than the windup, a lead above 1, a gives that is empty or has one effect twice, more than
// kMaxAttacks. That the effects it gives are there is said where the tables are read (world::LoadGameContent).
[[nodiscard]] std::optional<std::vector<MeleeAttack>> ParseAttacks(std::string_view characterText, const BodyParts& parts, std::string& error);

// The steps after its begin at which it strikes, is over, may begin again, covers again what it exposes as it strikes (as it
// strikes, if it exposes nothing), and has the way of its bolt chosen (as it strikes, if it throws none).
struct AttackSteps final {
    std::uint64_t strike = 0;
    std::uint64_t over = 0;
    std::uint64_t ready = 0;
    std::uint64_t covers = 0;
    std::uint64_t locks = 0;
};
[[nodiscard]] AttackSteps StepsOf(const MeleeAttack& attack, std::uint64_t stepNanoseconds) noexcept;

// A body as a blow meets it: upright, from its feet up.
struct UprightBody final {
    GYO::Engine::Math::Vec3 feet{};
    float height = 0.0F;
    float radius = 0.0F;
};

// How far over the ground the surfaces of two bodies are from one another (0: they touch or overlap).
[[nodiscard]] float GapBetween(const UprightBody& a, const UprightBody& b) noexcept;

// Whether an attack goes out from the striker's body, so that a wall between the two takes it. (A circle comes down on its
// landing. A bolt meets the walls on its way, and may be thrown at one of whom it sees no more than the head.)
[[nodiscard]] bool GoesOutFromBody(AttackShape shape) noexcept;

// Whether an attack of a striker facing yaw may be aimed at a body. An arc: it is within the arc and at a height the
// striker's own body is at too, however far. One with landings: its middle is where a landing may be (reachMetres), it is
// to the striker's front if the attack asks for that (facingDegrees), and, of a box, it is at a height the box is at. A bolt:
// it is near enough, at any side and height.
[[nodiscard]] bool Aimed(const MeleeAttack& attack, const UprightBody& striker, float yaw, const UprightBody& struck) noexcept;
// Whether an arc strikes a body: it is aimed at it, and near enough.
[[nodiscard]] bool Reaches(const MeleeAttack& attack, const UprightBody& striker, float yaw, const UprightBody& struck) noexcept;

// The attacks with landings (a circle, a box). A body is struck by where its feet are: the place it sees itself stand on.
//
// The landing of one aimed at a body whose ground is at a place: that place; a box's far end toward it (right over the
// striker: the way it is turned).
[[nodiscard]] GYO::Engine::Math::Vec3 LandingFor(const MeleeAttack& attack, const UprightBody& striker, float yaw, const GYO::Engine::Math::Vec3& ground) noexcept;
// The ground an attack covers from a landing: what is judged, and what a Client draws. A disc, or a rectangle that goes from
// the striker's feet to the landing.
struct CoveredGround final {
    // The disc's middle; the middle of the rectangle's side at the striker.
    GYO::Engine::Math::Vec3 from{};
    // The disc's (0: a rectangle).
    float radius = 0.0F;
    // The way the rectangle goes over the ground (a unit), how far, and its width.
    GYO::Engine::Math::Vec3 way{};
    float length = 0.0F;
    float width = 0.0F;
    // Whether a place is over or under it (its edge is in it).
    [[nodiscard]] bool Holds(const GYO::Engine::Math::Vec3& place) const noexcept;
};
// nullopt: none (an arc; a bolt; a box whose landing is right over the striker's feet).
[[nodiscard]] std::optional<CoveredGround> GroundCovered(const MeleeAttack& attack, const GYO::Engine::Math::Vec3& strikerFeet,
                                                         const GYO::Engine::Math::Vec3& landing) noexcept;
// Whether a body is in what the attack covers from a landing: its feet over the ground covered, at a height the attack is at.
[[nodiscard]] bool Covers(const MeleeAttack& attack, const UprightBody& striker, const GYO::Engine::Math::Vec3& landing, const UprightBody& struck) noexcept;

// The damage of an attack on a part: its damage x the part's permille / 1000. What the struck has left is Hurt's.
[[nodiscard]] std::uint32_t AttackDamage(const MeleeAttack& attack, const BodyPart& part) noexcept;

} // namespace object_fps_pvp::sim
