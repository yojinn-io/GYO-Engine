// The character's animation profile as the game plays it (characters/player/animation_profile.json with each weapon's
// third-person table as rules of its own, character/CharacterRig.hpp): which rule each layer picks for what a player
// does (death over everything, a hit over a reload over a shot, the crouch and the jumps over the weapon's idle, the
// weapon's clips over the character's), what the death and the jumps take away, the shot clip a variant picks, and
// that the fades a body keeps move only for its own Resolve.
#include <doctest/doctest.h>

#include "PoseCases.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include "engine/model/Animation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace C = object_fps_pvp::character;
namespace Anim = GYO::Engine::Animation;
namespace Model = GYO::Engine::Model;

namespace {

// The weapon table's order (weapons/weapons.json): the sets by sim::AnimationInput::holding.
constexpr std::uint32_t kCharacter = 0, kNailer = 1, kAk = 2, kFists = 3;

// A player standing still at 10 s of a life that began at 2 s, holding the given set.
struct Moment {
    sim::Locomotion locomotion;
    sim::AnimationInput input;
};
Moment At(const std::uint32_t holding) {
    Moment m;
    m.locomotion.started = true;
    m.locomotion.seconds = 10.0;
    m.input.seconds = 10.0;
    m.input.lifeSeconds = 2.0;
    m.input.holding = holding;
    return m;
}

// Each layer's choice for a moment, by layer name: the rule's id (empty: none), and whether it was taken away.
struct Choice {
    const C::CharacterRig& rig;
    Anim::PlaybackPlan plan;

    const Anim::PlanLayer& Layer(const std::string_view name) const {
        for (std::size_t i = 0; i < rig.profile.layers.size(); ++i) {
            if (rig.profile.layers[i].name == name) return plan.layers[i];
        }
        FAIL("no layer " << name);
        return plan.layers.front();
    }
    std::string Rule(const std::string_view layer) const {
        const Anim::PlanLayer& chosen = Layer(layer);
        return chosen.rule == Anim::kNone ? std::string{} : rig.profile.rules[chosen.rule].id;
    }
    bool Suppressed(const std::string_view layer) const { return Layer(layer).suppressed; }
};
Choice Choose(const C::CharacterRig& rig, const Moment& m) {
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    Anim::LayerFades fades;
    C::ResolveBody(rig, m.locomotion, m.input, fades, poser);
    return Choice{rig, poser.plan};
}

} // namespace

TEST_CASE("world: the character's profile picks each layer's rule as the game's actions rank them (pvp-profile)") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    // Standing with no weapon in hand: the character's defaults.
    Choice own = Choose(rig, At(kCharacter));
    CHECK(own.Rule("base") == "base.idle");
    CHECK(own.Rule("gait") == "gait.stand");
    CHECK(own.Rule("aim") == "aim.default");
    CHECK(own.Rule("lowered") == "lowered.default");
    CHECK(own.Rule("action") == "action.idle");

    // A weapon's hold (the Nailer's: pistol): its idle under the legs and as the action's motion, its aim; what the
    // hold has no rule for (the lowered pose) the character's.
    Choice held = Choose(rig, At(kNailer));
    CHECK_MESSAGE(held.Rule("base") == "base.pistol_idle", "[pvp-profile-weapon-idle] the hold's idle is the legs' too");
    CHECK(held.Rule("action") == "action.pistol_idle");
    CHECK(held.Rule("aim") == "aim.pistol");
    CHECK(held.Rule("lowered") == "lowered.default");
    // The AK's hold (rifle) and the fists' (unarmed): the rifle's rules, and the character's own for the bare hands.
    Choice rifle = Choose(rig, At(kAk));
    CHECK_MESSAGE(rifle.Rule("base") == "base.rifle_idle", "[pvp-equipment-rifle]");
    CHECK(rifle.Rule("aim") == "aim.rifle");
    Choice fists = Choose(rig, At(kFists));
    CHECK_MESSAGE(fists.Rule("base") == "base.idle", "[pvp-equipment-unarmed] the guard is the character's");
    CHECK(fists.Rule("aim") == "aim.default");

    // Crouched: the crouch over the weapon's idle; a jump over the crouch, taking the gait away.
    Moment crouched = At(kNailer);
    crouched.input.crouched = true;
    Choice crouch = Choose(rig, crouched);
    CHECK_MESSAGE(crouch.Rule("base") == "base.crouch", "[pvp-profile-crouch] the crouch is the character's");
    CHECK(crouch.Rule("gait") == "gait.crouch");
    crouched.locomotion.jump = sim::JumpPhase::Airborne;
    crouched.locomotion.leftGround = 9.4;
    Choice airborne = Choose(rig, crouched);
    CHECK_MESSAGE(airborne.Rule("base") == "base.jump_airborne", "[pvp-profile-jump] the jump over the crouch");
    CHECK_MESSAGE(airborne.Suppressed("gait"), "[pvp-profile-jump] the jump takes the gait away");
    CHECK_FALSE(airborne.Suppressed("aim"));
    for (const auto& [phase, rule] : {std::pair{sim::JumpPhase::Start, "base.jump_start"}, std::pair{sim::JumpPhase::Land, "base.jump_land"}}) {
        Moment jumping = At(kCharacter);
        jumping.locomotion.jump = phase;
        jumping.locomotion.leftGround = 9.95;
        jumping.locomotion.landed = 9.95;
        CHECK(Choose(rig, jumping).Rule("base") == rule);
    }

    // The actions: a shot, a reload over it, a hit over both; the weapon's clips where it has them.
    Moment acting = At(kNailer);
    acting.input.shotSeconds = 9.95;
    CHECK_MESSAGE(Choose(rig, acting).Rule("action") == "action.pistol_shoot", "[pvp-profile-actions] a shot");
    acting.input.reloadStart = 9.5;
    acting.input.reloadEnd = 11.0;
    CHECK_MESSAGE(Choose(rig, acting).Rule("action") == "action.pistol_reload", "[pvp-profile-actions] a reload over a shot");
    acting.input.hitSeconds = 9.9;
    acting.input.hitPart = PartNamed("head");
    CHECK_MESSAGE(Choose(rig, acting).Rule("action") == "action.hit_head", "[pvp-profile-actions] a hit over a reload (the character's)");
    acting.input.hitPart = PartNamed("body");
    CHECK(Choose(rig, acting).Rule("action") == "action.hit_body");
    acting.input.hitPart = PartNamed("leg");
    CHECK_MESSAGE(Choose(rig, acting).Rule("action") == "action.hit_body", "[lt-hit-any] a part the profile has no value for");
    acting.input.hitPart = static_cast<sim::HitPart>(200);
    CHECK_MESSAGE(Choose(rig, acting).Rule("action") == "action.hit_body", "[lt-hit-any] a part the character does not have");
    // No weapon in hand (equipment none) has no shot: its idle's motion, as before the profile.
    Moment bare = At(kCharacter);
    bare.input.shotSeconds = 9.95;
    CHECK_MESSAGE(Choose(rig, bare).Rule("action") == "action.idle", "[pvp-profile-no-shot] no shot clip: the idle's motion");

    // Dead: the death, every other layer taken away.
    Moment dead = acting;
    dead.input.dead = true;
    dead.input.lifeSeconds = 9.0;
    dead.input.hideStart = 9.8;
    dead.input.hideEnd = 10.2;
    Choice death = Choose(rig, dead);
    CHECK_MESSAGE(death.Rule("base") == "base.death", "[pvp-profile-death]");
    for (const char* layer : {"gait", "aim", "lowered", "action"}) {
        CAPTURE(layer);
        CHECK_MESSAGE(death.Suppressed(layer), "[pvp-profile-death] the death owns the body");
    }
}

TEST_CASE("world: the fists' shot plays the punch its variant picks (pvp-profile)") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    for (const auto& [pick, clip] : {std::pair{0U, "Armature|Punch_Jab"}, std::pair{1U, "Armature|Punch_Cross"}, std::pair{2U, "Armature|Punch_Jab"}}) {
        CAPTURE(pick);
        Moment punching = At(kFists);
        punching.input.shotSeconds = 9.9;
        punching.input.shotClip = pick;
        const Choice choice = Choose(rig, punching);
        const Anim::PlanLayer& action = choice.Layer("action");
        REQUIRE(action.Entries().size() == 1U);
        const Anim::PlanEntry& entry = action.Entries().front();
        CHECK(rig.profile.rules[entry.rule].id == "action.unarmed_shoot");
        CHECK_MESSAGE(rig.profile.clips[entry.samples[0].clip].clip == clip, "[pvp-profile-variant] the pick's punch, " << clip);
    }
}

TEST_CASE("world: a body's fades move with its own Resolve only; a copy resolved leaves them as they were (pvp-profile)") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    Anim::LayerFades fades;
    Moment m = At(kNailer);
    C::ResolveBody(rig, m.locomotion, m.input, fades, poser);
    REQUIRE_MESSAGE(fades.started, "the first Resolve starts the body's fades");
    REQUIRE(fades.layers.size() == rig.profile.layers.size());
    // The Match judges a shot on a copy (JudgeShots): the body's own fades stay at its last step's rules.
    const auto rulesOf = [](const Anim::LayerFades& f) {
        std::vector<std::uint32_t> rules;
        for (const Anim::LayerFade& layer : f.layers) rules.push_back(layer.current);
        return rules;
    };
    const std::vector<std::uint32_t> before = rulesOf(fades);
    Anim::LayerFades copy = fades;
    m.input.shotSeconds = 9.95;
    C::ResolveBody(rig, m.locomotion, m.input, copy, poser);
    CHECK(rulesOf(copy) != before);
    CHECK(rulesOf(fades) == before);
}

namespace {

// The largest distance any node moves between two poses, in metres.
double LargestMove(const std::vector<Math::Matrix4>& a, const std::vector<Math::Matrix4>& b) {
    double largest = 0;
    for (std::size_t n = 0; n < a.size(); ++n) {
        const Math::Vec3 d{a[n].values[12] - b[n].values[12], a[n].values[13] - b[n].values[13], a[n].values[14] - b[n].values[14]};
        largest = std::max(largest, static_cast<double>(Math::Length(d)));
    }
    return largest;
}

// A node's local move, turn and change of scale between two local poses (the channels a fade blends: translations and
// scales linearly, rotations by slerp), in the model's units and radians.
constexpr std::size_t kChannels = 3;
std::array<double, kChannels> Change(const Model::LocalTransform& a, const Model::LocalTransform& b) {
    const auto distance = [](const Math::Vec3 p, const Math::Vec3 q) {
        const double dx = static_cast<double>(p.x) - q.x, dy = static_cast<double>(p.y) - q.y, dz = static_cast<double>(p.z) - q.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    };
    // The turn from a to b: the angle of conj(a) * b, in double and by atan2 (acos of a float dot is coarse near 0).
    const double ax = a.rotation.x, ay = a.rotation.y, az = a.rotation.z, aw = a.rotation.w;
    const double bx = b.rotation.x, by = b.rotation.y, bz = b.rotation.z, bw = b.rotation.w;
    const double w = aw * bw + ax * bx + ay * by + az * bz;
    const double x = aw * bx - ax * bw - ay * bz + az * by;
    const double y = aw * by + ax * bz - ay * bw - az * bx;
    const double z = aw * bz - ax * by + ay * bx - az * bw;
    return {distance(a.translation, b.translation), 2.0 * std::atan2(std::sqrt(x * x + y * y + z * z), std::abs(w)), distance(a.scale, b.scale)};
}

// Per node: each channel's measure.
using PerNode = std::vector<std::array<double, kChannels>>;

// A sweep at 240 steps a second across a switch at 10 s: before(t) before it, after(t) from it on, each body with its
// own locomotion and fades kept from step to step. Per node of the local pose it measures the largest change of a step
// across the sweep, the largest of a step each side plays on its own (the clips' own speed), and the largest distance
// between the two sides. Each side on its own keeps the rules it starts with: the switch is the sweep's only one.
struct Sweep {
    PerNode step, own, apart;
};
Sweep SweepAcross(const C::CharacterRig& rig, const std::function<sim::AnimationInput(double)>& before,
                  const std::function<sim::AnimationInput(double)>& after) {
    constexpr double kDt = 1.0 / 240.0;
    struct Body {
        sim::Locomotion locomotion;
        Anim::LayerFades fades;
        std::vector<std::uint32_t> rules;
    };
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    const auto pose = [&rig, &poser](const sim::AnimationInput& input, Body& body) {
        sim::Advance(body.locomotion, input, rig.rules);
        C::ResolveBody(rig, body.locomotion, input, body.fades, poser);
        std::vector<Math::Matrix4> modelSpace;
        C::PoseBody(rig, poser, modelSpace);
        std::vector<std::uint32_t> rules;
        for (const Anim::PlanLayer& layer : poser.plan.layers) rules.push_back(layer.rule);
        if (body.rules.empty()) body.rules = rules;
        return std::pair{poser.local, rules};
    };
    const auto widen = [](PerNode& into, const std::vector<Model::LocalTransform>& a, const std::vector<Model::LocalTransform>& b) {
        into.resize(a.size());
        for (std::size_t n = 0; n < a.size(); ++n) {
            const std::array<double, kChannels> change = Change(a[n], b[n]);
            for (std::size_t k = 0; k < kChannels; ++k) into[n][k] = std::max(into[n][k], change[k]);
        }
    };
    Body swept, alone, other;
    Sweep sweep;
    std::vector<Model::LocalTransform> last, lastAlone, lastOther;
    for (int i = 0; i <= 120; ++i) {
        const double t = 9.9 + i * kDt;
        std::vector<Model::LocalTransform> now = pose(t < 10.0 ? before(t) : after(t), swept).first;
        auto [a, aRules] = pose(before(t), alone);
        auto [b, bRules] = pose(after(t), other);
        REQUIRE_MESSAGE(aRules == alone.rules, "the side before the switch switches on its own at " << t);
        REQUIRE_MESSAGE(bRules == other.rules, "the side after the switch switches on its own at " << t);
        if (i > 0) {
            widen(sweep.step, now, last);
            widen(sweep.own, a, lastAlone);
            widen(sweep.own, b, lastOther);
        }
        widen(sweep.apart, a, b);
        last = std::move(now);
        lastAlone = std::move(a);
        lastOther = std::move(b);
    }
    return sweep;
}

// The largest step over its bound, across nodes and channels: at most 1 where the sweep keeps the bound. The bound, per
// node and channel: the clips' own speed plus the weight a step moves (step / fade, linearly) times the distance
// between the two sides (a lerp's step is its share of the distance, a slerp's its share of the angle). Where a side
// stands still the step meets the bound, so it carries a relative 1e-4 and an absolute 1e-6 for the rounding of the
// float blends (a float's relative error is about 6e-8) on any platform. It is taken on the local pose, the channels
// the fade blends: in model space the distance between the two sides bounds no node's path (the chain's slerps carry a
// node off the chord: a crouch's foot, on the floor at both ends, leaves it halfway), and the model space is
// ModelSpace's of the local pose, so a bounded local step is a bounded model-space one.
double WorstRatio(const Sweep& sweep, const Sweep& bounds, const double fade) {
    const double share = (1.0 / 240.0) / fade;
    double worst = 0;
    for (std::size_t n = 0; n < sweep.step.size(); ++n) {
        for (std::size_t k = 0; k < kChannels; ++k) {
            const double bound = (bounds.own[n][k] + share * bounds.apart[n][k]) * (1.0 + 1e-4) + 1e-6;
            worst = std::max(worst, sweep.step[n][k] / bound);
        }
    }
    return worst;
}

// The shipped character with every layer and rule fading in over seconds (a test's variant of the profile).
C::CharacterRig Fading(const float seconds) {
    C::CharacterRig rig = *ShippedContent()->characters.Player().rig;
    for (Anim::CompiledLayer& layer : rig.profile.layers) layer.fadeSeconds = seconds;
    for (Anim::CompiledRule& rule : rig.profile.rules) rule.fadeSeconds = seconds;
    return rig;
}

} // namespace

TEST_CASE("world: with fades on, a switch moves no node of the local pose more in a step than its clips and the fade allow; without, it jumps (scene 4, pvp-profile)") {
    constexpr float kFade = 0.15F;
    const C::CharacterRig fading = Fading(kFade);
    const C::CharacterRig instant = Fading(0.0F);
    using Input = std::function<sim::AnimationInput(double)>;
    const auto at = [](const std::uint32_t holding) -> Input {
        return [holding](const double t) {
            sim::AnimationInput input;
            input.seconds = t;
            input.lifeSeconds = 2.0;
            input.holding = holding;
            return input;
        };
    };
    const Input crouched = [&](const double t) {
        sim::AnimationInput input = at(kNailer)(t);
        input.crouched = true;
        return input;
    };
    // A reload over the whole sweep: from before it to after it.
    const Input reloading = [&](const double t) {
        sim::AnimationInput input = at(kNailer)(t);
        input.reloadStart = 9.5;
        input.reloadEnd = 11.5;
        return input;
    };
    struct Switch {
        std::string name;
        Input before, after;
    };
    // The whole body's base (the stance); the upper body's added action appearing and leaving (a leaving reload's clip
    // keeps its time: Locomotion keeps the reload once the input no longer gives it); the set in hand (every layer of
    // the hands at once).
    for (const Switch& change : {Switch{"stance", at(kNailer), crouched}, Switch{"action appears", at(kNailer), reloading},
                                 Switch{"action leaves", reloading, at(kNailer)}, Switch{"weapon", at(kCharacter), at(kNailer)}}) {
        CAPTURE(change.name);
        const Sweep faded = SweepAcross(fading, change.before, change.after);
        const double ratio = WorstRatio(faded, faded, kFade);
        // The negative control: the same switch at once, against the same bound.
        const double jump = WorstRatio(SweepAcross(instant, change.before, change.after), faded, kFade);
        MESSAGE(change.name << ": worst step over bound, faded " << ratio << ", at once " << jump);
        CHECK_MESSAGE(ratio <= 1.0, "[pvp-profile-fade] a step within the clips' speed and the fade's");
        CHECK_MESSAGE(jump > 1.0, "[pvp-profile-fade] without a fade the switch jumps past the bound");
    }
}

namespace {

// The hit shapes of one body at each step of a sweep at 240 steps a second from 9.9 s to 10.4 s, before(t) before the
// switch at 10 s and after(t) from it on, moved from step to step as the Match moves it (AnimateBody).
std::vector<std::vector<C::HitShape>> ShapesAcross(const C::CharacterRig& rig, const std::function<sim::AnimationInput(double)>& before,
                                                   const std::function<sim::AnimationInput(double)>& after) {
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    sim::Locomotion locomotion;
    Anim::LayerFades fades;
    std::vector<std::vector<C::HitShape>> shapes;
    for (int i = 0; i <= 120; ++i) {
        const double t = 9.9 + i / 240.0;
        const sim::AnimationInput input = t < 10.0 ? before(t) : after(t);
        C::AnimateBody(rig, locomotion, fades, input, poser);
        std::vector<Math::Matrix4> modelSpace;
        C::PoseBody(rig, poser, modelSpace);
        shapes.push_back(ShapesOn(modelSpace));
    }
    return shapes;
}

// The farthest any end of a hit shape lies from the other's.
double Apart(const std::vector<C::HitShape>& a, const std::vector<C::HitShape>& b) {
    REQUIRE(a.size() == b.size());
    double farthest = 0;
    for (std::size_t s = 0; s < a.size(); ++s) {
        farthest = std::max({farthest, static_cast<double>(Math::Length(a[s].a - b[s].a)), static_cast<double>(Math::Length(a[s].b - b[s].b))});
    }
    return farthest;
}

} // namespace

TEST_CASE("world: with the shipped fades the hit shapes differ from a switch at once only within the fade; a respawn starts afresh (pvp-profile)") {
    const C::CharacterRig& shipped = *ShippedContent()->characters.Player().rig;
    const C::CharacterRig instant = Fading(0.0F);
    using Input = std::function<sim::AnimationInput(double)>;
    const auto alive = [](const std::uint32_t holding, const double lifeStart) -> Input {
        return [holding, lifeStart](const double t) {
            sim::AnimationInput input;
            input.seconds = t;
            input.lifeSeconds = lifeStart;
            input.holding = holding;
            return input;
        };
    };
    const Input standing = alive(kNailer, 2.0);
    const Input crouched = [&](const double t) {
        sim::AnimationInput input = standing(t);
        input.crouched = true;
        return input;
    };
    const Input reloading = [&](const double t) {
        sim::AnimationInput input = standing(t);
        input.reloadStart = 10.0;
        input.reloadEnd = 12.0;
        return input;
    };
    const auto dead = [&](const double since) -> Input {
        return [&standing, since](const double t) {
            sim::AnimationInput input = standing(t);
            input.dead = true;
            input.lifeSeconds = since;
            return input;
        };
    };
    // The longest fade of the shipped profile's layers and rules, and a step to spare.
    double longest = 0;
    for (const Anim::CompiledLayer& layer : shipped.profile.layers) longest = std::max(longest, static_cast<double>(layer.fadeSeconds));
    for (const Anim::CompiledRule& rule : shipped.profile.rules) longest = std::max(longest, static_cast<double>(rule.fadeSeconds));
    REQUIRE(longest > 0);
    const double kWindow = longest + 1.0 / 240.0;
    struct Switch {
        std::string name;
        Input before, after;
        bool fades;
    };
    for (const Switch& change : {Switch{"stance", standing, crouched, true}, Switch{"action", standing, reloading, true},
                                 Switch{"weapon", alive(kCharacter, 2.0), standing, true}, Switch{"death", standing, dead(10.0), true},
                                 Switch{"respawn", dead(5.0), alive(kNailer, 10.0), false}}) {
        CAPTURE(change.name);
        const auto faded = ShapesAcross(shipped, change.before, change.after);
        const auto atOnce = ShapesAcross(instant, change.before, change.after);
        double inside = 0, outside = 0;
        for (std::size_t i = 0; i < faded.size(); ++i) {
            const double t = 9.9 + static_cast<double>(i) / 240.0;
            const double apart = Apart(faded[i], atOnce[i]);
            if (t >= 10.0 && t < 10.0 + kWindow) {
                inside = std::max(inside, apart);
            } else {
                outside = std::max(outside, apart);
            }
        }
        MESSAGE(change.name << ": hit shapes apart from the switch at once, within the fade " << inside << " m, outside " << outside << " m");
        CHECK_MESSAGE(outside == 0.0, "[pvp-profile-fade-window] the fade changes nothing outside its window");
        if (change.fades) {
            CHECK_MESSAGE(inside > 0.0, "[pvp-profile-fade-window] the shipped profile fades this switch");
        } else {
            CHECK_MESSAGE(inside == 0.0, "[pvp-profile-respawn-afresh] nothing of the death fades into the new life");
        }
    }
}

namespace {

std::size_t LayerNamed(const C::CharacterRig& rig, const std::string_view name) {
    for (std::size_t l = 0; l < rig.profile.layers.size(); ++l) {
        if (rig.profile.layers[l].name == name) return l;
    }
    FAIL("no layer " << name);
    return 0;
}
const std::vector<float>& MaskNamed(const C::CharacterRig& rig, const std::string_view name) {
    const auto mask = std::find(rig.profile.masks.begin(), rig.profile.masks.end(), name);
    REQUIRE(mask != rig.profile.masks.end());
    return rig.binding.masks[static_cast<std::size_t>(mask - rig.profile.masks.begin())];
}
double Degrees(const Math::Quaternion a, const Math::Quaternion b) {
    const Math::Quaternion turn = Math::Multiply(Math::Conjugate(a), b);
    return 2.0 * std::atan2(static_cast<double>(Math::Length(Math::Vec3{turn.x, turn.y, turn.z})), std::abs(static_cast<double>(turn.w))) * 180.0 /
           3.14159265358979323846;
}
// A case's poser with its plan chosen, and its plan without the action layer's motion (the breath, a shot, a hit).
struct Chosen {
    C::BodyPoser poser;
    C::BodyPoser still;
};
Chosen ChooseCase(const C::CharacterRig& rig, const PoseCase& c) {
    Chosen chosen{C::MakeBodyPoser(rig), {}};
    Anim::LayerFades fades;
    C::ResolveBody(rig, c.locomotion, c.input, fades, chosen.poser);
    chosen.still = chosen.poser;
    chosen.still.plan.layers[LayerNamed(rig, "action")].weight = 0.0F;
    std::vector<Math::Matrix4> unused;
    C::PoseBody(rig, chosen.poser, unused);
    C::PoseBody(rig, chosen.still, unused);
    return chosen;
}

} // namespace

TEST_CASE("world: a gun points where its aim's clip points it, whatever the legs do (pvp-aim-facing)") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    RequireSets();
    const auto& nodes = rig.body->nodes;
    const auto hand = static_cast<std::size_t>(std::find_if(nodes.begin(), nodes.end(), [](const auto& node) { return node.name == "hand_r"; }) - nodes.begin());
    REQUIRE(hand < nodes.size());
    for (const std::uint32_t gun : {kNailer, kAk}) {
        for (const char* legs : {"idle", "walk", "jog", "crouch_idle", "crouch_move"}) {
            for (const int variant : {0, 1}) {
                const PoseCase c = Situation(legs, gun, variant);
                CAPTURE(c.name);
                const Chosen chosen = ChooseCase(rig, c);
                // The aim's clip on its own, its hips and legs with it. Looking level it is one clip, or a blend all at one end.
                const auto entries = chosen.still.plan.layers[LayerNamed(rig, "aim")].Entries();
                REQUIRE(entries.size() == 1);
                const Anim::PlanEntry& aim = entries.front();
                REQUIRE((aim.sampleCount == 1 || aim.mix == 0.0F || aim.mix == 1.0F));
                const Anim::PlanSample& at = aim.samples[aim.sampleCount == 2 && aim.mix == 1.0F ? 1 : 0];
                const Model::AnimationClip& clip = rig.clips[rig.binding.clips[at.clip]];
                const double seconds = at.mode == Anim::SampleTime::Normalized ? at.time * clip.duration : at.time;
                std::vector<Model::LocalTransform> own(nodes.size());
                Model::SampleClip(nodes, clip, static_cast<float>(seconds), at.wrap, own);
                const double off = Degrees(TurnsInBody(nodes, chosen.still.local)[hand], TurnsInBody(nodes, own)[hand]);
                CHECK_MESSAGE(off <= 0.1, "[pvp-aim-facing] the right hand is " << off << " degrees off its clip's");
            }
        }
    }
}

TEST_CASE("world: a hit turns the hands and leaves the fingers closed on what they hold (pvp-hit-fingers)") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    RequireSets();
    const std::vector<float>& upper = MaskNamed(rig, "UpperBody");
    const std::vector<float>& struck = MaskNamed(rig, "UpperBodyNoFingers");
    for (const std::uint32_t held : {kNailer, kAk, kFists}) {
        for (const char* hit : {"hit_body", "hit_head"}) {
            for (const int variant : {0, 1}) {
                const PoseCase c = Situation(hit, held, variant);
                CAPTURE(c.name);
                const Chosen chosen = ChooseCase(rig, c);
                std::size_t fingers = 0;
                double moved = 0.0;
                for (std::size_t i = 0; i < upper.size(); ++i) {
                    const double turned = Degrees(chosen.still.local[i].rotation, chosen.poser.local[i].rotation);
                    if (upper[i] > 0.0F && struck[i] == 0.0F) {
                        ++fingers;
                        CHECK_MESSAGE(turned <= 0.01, "[pvp-hit-fingers] " << rig.body->nodes[i].name << " bends " << turned << " degrees");
                    } else {
                        moved = std::max(moved, turned);
                    }
                }
                CHECK_MESSAGE(fingers >= 30U, "[pvp-hit-fingers] three joints of ten fingers, found " << fingers);
                CHECK_MESSAGE(moved > 1.0, "[pvp-hit-fingers] the hit still plays");
            }
        }
    }
}

TEST_CASE("world: a clip two rules name is retargeted once; two bodies play it each on its own; posing leaves the clips as they were (scene 5, pvp-profile)") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    // The pistol's and the rifle's rules name the same pistol clips: one entry of the profile's clips, one of the pool.
    const auto nailerIdle = Anim::FindRule(rig.profile, "base.pistol_idle");
    const auto akIdle = Anim::FindRule(rig.profile, "base.rifle_idle");
    REQUIRE(nailerIdle.has_value());
    REQUIRE(akIdle.has_value());
    CHECK(rig.profile.rules[*nailerIdle].source.clips == rig.profile.rules[*akIdle].source.clips);
    CHECK_MESSAGE(rig.clips.size() == 23U, "the profile's clips and the character's set's, each retargeted once");
    const std::uint64_t digest = PW::CharacterDigest(ShippedContent()->characters);
    // Two bodies, each with its own fades and moment: posed in turn, each as it is posed alone.
    const auto posed = [&rig](const sim::AnimationInput& input, Anim::LayerFades& fades, C::BodyPoser& poser) {
        std::vector<Math::Matrix4> modelSpace;
        C::ResolveBody(rig, sim::Locomotion{}, input, fades, poser);
        C::PoseBody(rig, poser, modelSpace);
        return modelSpace;
    };
    sim::AnimationInput a = At(kNailer).input;
    sim::AnimationInput b = At(kNailer).input;
    b.seconds = 11.3;
    b.shotSeconds = 11.25;
    C::BodyPoser shared = C::MakeBodyPoser(rig);
    Anim::LayerFades fadesA, fadesB, aloneA, aloneB;
    const std::vector<Math::Matrix4> turnA = posed(a, fadesA, shared);
    const std::vector<Math::Matrix4> turnB = posed(b, fadesB, shared);
    C::BodyPoser own = C::MakeBodyPoser(rig);
    CHECK(LargestMove(turnA, posed(a, aloneA, own)) == 0.0);
    CHECK(LargestMove(turnB, posed(b, aloneB, own)) == 0.0);
    CHECK(LargestMove(turnA, turnB) > 1e-3);
    CHECK_MESSAGE(PW::CharacterDigest(ShippedContent()->characters) == digest, "posing leaves the clips, the profile and the masks as they were");
}

TEST_CASE("world: a kept poser serves its character from pose to pose and is made anew for another (pvp-profile)") {
    const auto first = std::make_shared<const C::CharacterRig>(*ShippedContent()->characters.Player().rig);
    const auto second = std::make_shared<const C::CharacterRig>(*ShippedContent()->characters.Player().rig);
    C::KeptPoser kept;
    const std::vector<double>* clocks = &C::PoserFor(kept, first).clocks;
    const double* buffer = clocks->data();
    CHECK(kept.rig == first);
    CHECK_MESSAGE(C::PoserFor(kept, first).clocks.data() == buffer, "[pvp-poser-kept] the same character: the same buffers");
    CHECK(C::PoserFor(kept, second).clocks.size() == second->profile.clocks.size());
    CHECK_MESSAGE(kept.rig == second, "[pvp-poser-kept] another character: made anew for it");
}
