// The third person's poses as they are before the animation profile line (animation-profile declaration, batch M0
// anim-baseline): a matrix of situations x clip sets x moments against the recorded file data/animation_baseline.json.
// Each case keeps the clips it samples (part, clip, time, wrap, weight, added or mixed), every node's model-space
// position and rotation, and the seven hit shapes in the world. Two producers are held to it (declaration section 8):
// ComposeBody's (TodaySamples, the pose ComposeBody makes), whose samples must match one for one and whose poses within
// kPositionTolerance and kAngleTolerance (the float differences between platforms); and the animation profile's
// (PlanSamples from the playback plan, the pose ResolveBody and PoseBody make), whose samples must be the same ones and
// whose poses within the same tolerances (Q5, declaration section 8: the profile's poses differ from ComposeBody's by
// less than the file's rounding, so the platforms' tolerances hold them too).
//
// The file is written by the skipped case "world: write the third person's pose baseline", run on its own with
// -tc="world: write the third person's pose baseline" --no-skip: a deliberate change of the poses rewrites it, under
// the declaration's checks of a changed judgement.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include "engine/animation/Resolve.hpp"
#include "engine/json/Document.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace C = object_fps_pvp::character;
namespace J = GYO::Engine::Json;
namespace Model = GYO::Engine::Model;
namespace Anim = GYO::Engine::Animation;

namespace {

constexpr const char* kBaselinePath = PVP_TEST_DATA_DIR "/animation_baseline.json";
constexpr int kBaselineVersion = 2;
// The samples' seconds and weights: written to 6 decimals, compared to within 1e-5 (a time near 16 s held in a float
// is off by up to 1e-6; the same clips at the same moments, not another moment).
constexpr double kSampleTolerance = 1e-5;
// In world units (metres) and radians.
constexpr double kPositionTolerance = 0.05e-3;
constexpr double kAngleTolerance = 0.01 * 3.14159265358979323846 / 180.0;
// A local scale (no unit): its float noise. ApplyAdditive moves the scale by the motion's, which ComposeBody kept from
// the aim; the shipped clips do not scale, so only noise is left. Times a bone of up to half a metre: under
// kPositionTolerance.
constexpr double kScaleTolerance = 1e-5;

// The sets by sim::ActionPose::holding: the character's own, then the weapon table's order (weapons/weapons.json).
constexpr const char* kSetNames[] = {"character", "nailer_v2", "patchwood_ak", "fists"};

struct Case {
    std::string name;
    std::uint32_t set = 0;
    sim::Locomotion locomotion;
    sim::AnimationInput input;
};

// One situation at a moment (variant 0 or 1 moves the clocks, the phase and the amounts).
Case Situation(const std::string& situation, const std::uint32_t set, const int variant) {
    Case c;
    c.name = situation + "/" + kSetNames[set] + "/" + std::to_string(variant);
    c.set = set;
    const double v = variant;
    const double now = 10.0 + 0.37 * v;
    sim::Locomotion& l = c.locomotion;
    l.started = true;
    l.seconds = now;
    l.cycles = 3.3 + 0.41 * v;
    l.grounded = true;
    sim::AnimationInput& in = c.input;
    in.seconds = now;
    in.lifeSeconds = 2.0;
    in.holding = set;

    if (situation == "idle") {
    } else if (situation == "walk") {
        l.moveWeight = 1.0;
    } else if (situation == "jog") {
        l.moveWeight = 1.0;
        l.jogWeight = 1.0;
    } else if (situation == "walk_jog") {
        l.moveWeight = 1.0;
        l.jogWeight = 0.35 + 0.3 * v;
    } else if (situation == "easing_in") {
        l.moveWeight = 0.4 + 0.2 * v;
        l.jogWeight = 0.2;
    } else if (situation == "crouch_idle") {
        in.crouched = true;
    } else if (situation == "crouch_move") {
        in.crouched = true;
        l.moveWeight = 0.7 + 0.3 * v;
    } else if (situation == "jump_start") {
        l.jump = sim::JumpPhase::Start;
        l.jumpSince = now - 0.04 - 0.03 * v;
        l.grounded = false;
        in.grounded = false;
    } else if (situation == "jump_airborne") {
        l.jump = sim::JumpPhase::Airborne;
        l.jumpSince = now - 0.5 - 0.2 * v;
        l.grounded = false;
        in.grounded = false;
    } else if (situation == "jump_land") {
        l.jump = sim::JumpPhase::Land;
        l.jumpSince = now - 0.06 + 0.03 * v;
    } else if (situation == "death") {
        in.dead = true;
        in.lifeSeconds = now - 0.6 - 0.5 * v;
    } else if (situation == "aim_up") {
        in.pitch = static_cast<float>(-1.0 - 0.6 * v);
    } else if (situation == "aim_down") {
        in.pitch = static_cast<float>(0.5 + 0.8 * v);
    } else if (situation == "hide") {
        in.hideStart = now - 0.1 - 0.15 * v;
        in.hideEnd = in.hideStart.value() + 0.4;
    } else if (situation == "draw") {
        in.drawStart = now - 0.45 + 0.2 * v;
        in.drawEnd = in.drawStart.value() + 0.6;
    } else if (situation == "shoot") {
        in.shotSeconds = now - 0.05 - 0.04 * v;
        in.shotClip = static_cast<std::uint32_t>(variant);
    } else if (situation == "reload") {
        in.reloadStart = now - 0.8 - 0.6 * v;
        in.reloadEnd = in.reloadStart.value() + 2.0;
    } else if (situation == "hit_body") {
        in.hitSeconds = now - 0.1 - 0.1 * v;
        in.hitPart = sim::HitPart::Body;
    } else if (situation == "hit_head") {
        in.hitSeconds = now - 0.1 - 0.1 * v;
        in.hitPart = sim::HitPart::Head;
    } else if (situation == "hit_over_reload") {
        in.hitSeconds = now - 0.05 - 0.1 * v;
        in.hitPart = sim::HitPart::Body;
        in.reloadStart = now - 0.5;
        in.reloadEnd = now + 1.5;
    } else if (situation == "reload_over_shot") {
        in.reloadStart = now - 0.5 - 0.3 * v;
        in.reloadEnd = now + 1.5;
        in.shotSeconds = now - 0.05;
    } else if (situation == "shoot_while_hide") {
        in.shotSeconds = now - 0.06;
        in.hideStart = now - 0.2 + 0.1 * v;
        in.hideEnd = in.hideStart.value() + 0.4;
    } else if (situation == "walk_shoot_aim") {
        l.moveWeight = 1.0;
        l.jogWeight = 0.5 * v;
        in.shotSeconds = now - 0.03 - 0.05 * v;
        in.pitch = static_cast<float>(-0.6 + 1.0 * v);
    } else if (situation == "airborne_reload") {
        l.jump = sim::JumpPhase::Airborne;
        l.jumpSince = now - 0.3;
        l.grounded = false;
        in.grounded = false;
        in.reloadStart = now - 0.4 - 0.5 * v;
        in.reloadEnd = in.reloadStart.value() + 2.0;
    } else {
        FAIL("no situation " << situation);
    }
    return c;
}

std::vector<Case> Cases() {
    const char* situations[] = {"idle",          "walk",          "jog",         "walk_jog",        "easing_in",       "crouch_idle",
                                "crouch_move",   "jump_start",    "jump_airborne", "jump_land",     "death",           "aim_up",
                                "aim_down",      "hide",          "draw",        "shoot",           "reload",          "hit_body",
                                "hit_head",      "hit_over_reload", "reload_over_shot", "shoot_while_hide", "walk_shoot_aim", "airborne_reload"};
    std::vector<Case> cases;
    for (const char* situation : situations) {
        for (std::uint32_t set = 0; set < std::size(kSetNames); ++set) {
            // Only what a match can reach: the fists have no magazine and never reload (PvpWorld.cpp UseWeapons: "a
            // weapon without a magazine fires on its cooldown alone and does not reload"), and a change of weapons
            // stops the reload of the one put away (Wielding.hpp BeginChange, StopReload), so no reload carries over.
            if (std::string_view(kSetNames[set]) == "fists" && std::string_view(situation).find("reload") != std::string_view::npos) continue;
            // A second moment where it moves more than the clocks (the file stays under 1 MB: declaration M0).
            const std::string_view name = situation;
            const bool clocksOnly = name == "crouch_idle" || name == "jump_land" || name == "death" || name == "hide" || name == "draw";
            for (int variant = 0; variant < (clocksOnly ? 1 : 2); ++variant) cases.push_back(Situation(situation, set, variant));
        }
    }
    return cases;
}

// One clip a case samples, in a shape a playback plan can be checked against (declaration section 6.1): which part of
// the body it poses, the clip, the time it is sampled at, how the time wraps, its weight in the mix (what it
// contributes, after the blends it is nested in), and whether it is added as motion (relative to the same clip at
// reference_seconds) instead of mixed. Only samples with a weight above 0 are kept: a sample of weight 0 does not move
// the pose.
struct Sample {
    std::string part;  // "body", "lower" or "upper"
    std::string clip;
    double seconds = 0;
    std::string wrap;  // "loop" or "clamp"
    double weight = 0;
    bool additive = false;
    double referenceSeconds = 0;
};
// What a case gives today: the samples, every node's model-space position and rotation, the hit shapes.
struct Record {
    std::vector<Sample> samples;
    std::vector<double> positions;  // x, y, z per node (model space)
    std::vector<double> rotations;  // x, y, z, w per node (model space, w >= 0)
    std::vector<double> shapes;     // a.xyz, b.xyz per shape (world, the body at the origin facing yaw 0)
};

// The rotation of a model-space matrix (its columns normalized first: the nodes may scale).
Math::Quaternion RotationOf(const Math::Matrix4& matrix) {
    const auto& m = matrix.values;
    double c[3][3];
    for (int col = 0; col < 3; ++col) {
        const double x = m[col * 4 + 0], y = m[col * 4 + 1], z = m[col * 4 + 2];
        const double length = std::sqrt(x * x + y * y + z * z);
        c[col][0] = x / length;
        c[col][1] = y / length;
        c[col][2] = z / length;
    }
    // r(row, col) = c[col][row]
    const auto r = [&c](const int row, const int col) { return c[col][row]; };
    const double trace = r(0, 0) + r(1, 1) + r(2, 2);
    double x, y, z, w;
    if (trace > 0) {
        const double s = std::sqrt(trace + 1.0) * 2;
        w = 0.25 * s;
        x = (r(2, 1) - r(1, 2)) / s;
        y = (r(0, 2) - r(2, 0)) / s;
        z = (r(1, 0) - r(0, 1)) / s;
    } else if (r(0, 0) > r(1, 1) && r(0, 0) > r(2, 2)) {
        const double s = std::sqrt(1.0 + r(0, 0) - r(1, 1) - r(2, 2)) * 2;
        w = (r(2, 1) - r(1, 2)) / s;
        x = 0.25 * s;
        y = (r(0, 1) + r(1, 0)) / s;
        z = (r(0, 2) + r(2, 0)) / s;
    } else if (r(1, 1) > r(2, 2)) {
        const double s = std::sqrt(1.0 + r(1, 1) - r(0, 0) - r(2, 2)) * 2;
        w = (r(0, 2) - r(2, 0)) / s;
        x = (r(0, 1) + r(1, 0)) / s;
        y = 0.25 * s;
        z = (r(1, 2) + r(2, 1)) / s;
    } else {
        const double s = std::sqrt(1.0 + r(2, 2) - r(0, 0) - r(1, 1)) * 2;
        w = (r(1, 0) - r(0, 1)) / s;
        x = (r(0, 2) + r(2, 0)) / s;
        y = (r(1, 2) + r(2, 1)) / s;
        z = 0.25 * s;
    }
    // One sign for the file: w >= 0.
    if (w < 0) {
        x = -x;
        y = -y;
        z = -z;
        w = -w;
    }
    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), static_cast<float>(w)};
}

// The samples ComposeBody (CharacterRig.cpp) mixes for a case today, in its order: the producer of the selection half
// of the baseline. It restates ComposeBody's choices (the pose half is observed, from PoseBody); a later producer from
// the playback plan is compared against the same file. The weights are those of ComposeBody's nested blends (floats,
// as it takes them): idle (1 - move), walk move (1 - jog), jog move jog; the aim's neutral (1 - |aim|) (1 - lowered),
// up or down |aim| (1 - lowered), lowered lowered.
std::vector<Sample> TodaySamples(const C::CharacterRig& rig, const Case& c) {
    const sim::ActionPose actions = sim::ResolveActions(c.locomotion, c.input, rig.rules);
    const double idleSeconds = c.input.seconds - c.input.lifeSeconds;
    const double phase = c.locomotion.cycles - std::floor(c.locomotion.cycles);
    const auto clip = [&](const C::Clip role, const std::uint32_t pick = 0) { return C::RoleClip(rig, actions.holding, role, pick); };
    const auto progress = [](const Model::AnimationClip& played, const double p) { return std::clamp(p, 0.0, 1.0) * played.duration; };
    std::vector<Sample> samples;
    const auto add = [&](const char* part, const Model::AnimationClip& played, const double seconds, const bool loop, const double weight) {
        if (weight > 0.0) samples.push_back({part, played.name, seconds, loop ? "loop" : "clamp", weight, false, 0.0});
    };
    if (actions.lower == sim::LowerClip::Death) {
        add("body", *clip(C::Clip::Death), actions.lowerSeconds, false, 1.0);
        return samples;
    }
    switch (actions.lower) {
    case sim::LowerClip::JumpStart: add("lower", *clip(C::Clip::JumpStart), progress(*clip(C::Clip::JumpStart), actions.lowerSeconds), false, 1.0); break;
    case sim::LowerClip::JumpLoop: add("lower", *clip(C::Clip::JumpLoop), actions.lowerSeconds, true, 1.0); break;
    case sim::LowerClip::JumpLand: add("lower", *clip(C::Clip::JumpLand), progress(*clip(C::Clip::JumpLand), actions.lowerSeconds), false, 1.0); break;
    default: {
        const double move = static_cast<float>(c.locomotion.moveWeight);
        const double jog = static_cast<float>(c.locomotion.jogWeight);
        if (c.input.crouched) {
            add("lower", *clip(C::Clip::CrouchIdle), idleSeconds, true, 1.0 - move);
            add("lower", *clip(C::Clip::CrouchMove), phase * clip(C::Clip::CrouchMove)->duration, true, move);
        } else {
            add("lower", *clip(C::Clip::Idle), idleSeconds, true, 1.0 - move);
            add("lower", *clip(C::Clip::Walk), phase * clip(C::Clip::Walk)->duration, true, move * (1.0 - jog));
            add("lower", *clip(C::Clip::Jog), phase * clip(C::Clip::Jog)->duration, true, move * jog);
        }
        break;
    }
    }
    const double aim = std::abs(static_cast<double>(actions.aim));
    const double lowered = actions.lowered;
    add("upper", *clip(C::Clip::AimNeutral), 0.0, false, (1.0 - aim) * (1.0 - lowered));
    if (actions.aim != 0.0F) add("upper", *clip(actions.aim < 0 ? C::Clip::AimUp : C::Clip::AimDown), 0.0, false, aim * (1.0 - lowered));
    add("upper", *clip(C::Clip::Lowered), 0.0, false, lowered);
    // The action's motion since its first frame (a shot or a reload the set has no clip for: the idle's).
    const Model::AnimationClip* motion = nullptr;
    switch (actions.upper) {
    case sim::UpperClip::Shoot: motion = clip(C::Clip::Shoot, actions.shotClip); break;
    case sim::UpperClip::Reload: motion = clip(C::Clip::Reload); break;
    case sim::UpperClip::Hit: motion = clip(C::Clip::Hit); break;
    case sim::UpperClip::HitHead: motion = clip(C::Clip::HitHead); break;
    case sim::UpperClip::Aim: break;
    }
    if (motion != nullptr) {
        samples.push_back({"upper", motion->name, progress(*motion, actions.upperProgress), "clamp", 1.0, true, 0.0});
    } else {
        samples.push_back({"upper", clip(C::Clip::Idle)->name, idleSeconds, "loop", 1.0, true, 0.0});
    }
    return samples;
}

// The samples the profile's playback plan mixes for a case, in TodaySamples' shape: the producer of the selection half
// from the plan (declaration section 8). Each sample's weight is what it contributes to the region it poses -- the
// body below the upper body's mask and the upper body --, after the layers above it: an override layer's entries mix
// toward their values by the layer's weight, so they take that share from what the layers below give there. A sample of
// a layer without a mask is the lower body's (it is the whole body's while no layer takes the upper body from it:
// "body"), a masked one the upper body's. An additive entry adds its motion over all the layers below.
std::vector<Sample> PlanSamples(const C::CharacterRig& rig, const Anim::PlaybackPlan& plan) {
    struct Weighted {
        Sample sample;
        bool whole = false;  // a layer without a mask
        double lower = 0, upper = 0;
    };
    std::vector<Weighted> stack;
    const auto secondsOf = [&rig](const Anim::PlanSample& at) {
        return at.mode == Anim::SampleTime::Normalized ? at.time * rig.clips[rig.binding.clips[at.clip]].duration : at.time;
    };
    const auto nameOf = [&rig](const Anim::PlanSample& at) { return rig.profile.clips[at.clip].clip; };
    const auto wrapOf = [](const Anim::PlanSample& at) { return at.wrap == Math::TimeWrap::Loop ? "loop" : "clamp"; };
    for (std::size_t l = 0; l < plan.layers.size(); ++l) {
        const Anim::PlanLayer& layer = plan.layers[l];
        const double weight = std::clamp(static_cast<double>(layer.weight), 0.0, 1.0);
        if (!(weight > 0.0)) continue;
        const bool masked = rig.profile.layers[l].mask != Anim::kNone;
        double total = 0;
        for (const Anim::PlanEntry& entry : layer.Entries()) {
            if (entry.blend == Anim::Blend::Override) total += entry.weight;
        }
        const double share = std::min(total, 1.0) * weight;
        if (share > 0.0) {
            for (Weighted& below : stack) {
                if (below.sample.additive) continue;
                below.upper *= 1.0 - share;
                if (!masked) below.lower *= 1.0 - share;
            }
        }
        for (const Anim::PlanEntry& entry : layer.Entries()) {
            const bool additive = entry.blend == Anim::Blend::Additive;
            const double entryShare = additive ? entry.weight * weight : (total > 0.0 ? entry.weight / total : 0.0) * share;
            for (std::uint32_t k = 0; k < entry.sampleCount; ++k) {
                const double part = entry.sampleCount == 2 ? (k == 0 ? 1.0 - entry.mix : static_cast<double>(entry.mix)) : 1.0;
                Weighted w;
                w.sample = {masked ? "upper" : "lower", nameOf(entry.samples[k]), secondsOf(entry.samples[k]), wrapOf(entry.samples[k]), 0.0,
                            additive, additive && k < entry.referenceCount ? secondsOf(entry.referenceSamples[k]) : 0.0};
                w.whole = !masked;
                w.lower = masked ? 0.0 : entryShare * part;
                w.upper = entryShare * part;
                stack.push_back(w);
            }
        }
    }
    std::vector<Sample> samples;
    for (Weighted& w : stack) {
        if (w.sample.additive) {
            w.sample.weight = w.upper;
            w.sample.part = "upper";
        } else if (!w.whole) {
            w.sample.weight = w.upper;
        } else if (w.upper > 0.0) {
            w.sample.part = "body";
            w.sample.weight = w.upper;
        } else {
            w.sample.weight = w.lower;
        }
        if (w.sample.weight > 0.0) samples.push_back(w.sample);
    }
    return samples;
}

// A case's samples and pose as ComposeBody makes them, or as the profile does (ResolveBody, PoseBody).
enum class Producer { Composed, Profile };

Record Pose(const C::CharacterRig& rig, const Case& c, const Producer producer) {
    Record record;
    std::vector<Math::Matrix4> modelSpace;
    if (producer == Producer::Composed) {
        record.samples = TodaySamples(rig, c);
        std::vector<Model::LocalTransform> local;
        C::ComposeBody(rig, c.locomotion, sim::ResolveActions(c.locomotion, c.input, rig.rules), c.input.crouched,
                       c.input.seconds - c.input.lifeSeconds, local);
        C::ModelSpace(rig, local, modelSpace);
    } else {
        C::BodyPoser poser = C::MakeBodyPoser(rig);
        Anim::LayerFades fades;
        record.samples = PlanSamples(rig, C::ResolveBody(rig, c.locomotion, c.input, fades, poser));
        C::PoseBody(rig, poser, modelSpace);
    }
    for (const Math::Matrix4& m : modelSpace) {
        record.positions.insert(record.positions.end(), {m.values[12], m.values[13], m.values[14]});
        const Math::Quaternion q = RotationOf(m);
        record.rotations.insert(record.rotations.end(), {q.x, q.y, q.z, q.w});
    }
    for (const C::HitShape& shape : C::PlaceHitShapes(rig, modelSpace, {0, 0, 0}, 0.0F)) {
        record.shapes.insert(record.shapes.end(), {shape.a.x, shape.a.y, shape.a.z, shape.b.x, shape.b.y, shape.b.z});
    }
    return record;
}

// --- The file -------------------------------------------------------------------------------------------------------

std::string Quoted(const std::string& text) { return "\"" + text + "\""; }
// Fixed decimals without the trailing zeros: every value to the same absolute precision, and a short file.
std::string Fixed(const double value, const int decimals) {
    char text[48];
    std::snprintf(text, sizeof text, "%.*f", decimals, value);
    std::string out = text;
    while (out.back() == '0') out.pop_back();
    if (out.back() == '.') out.pop_back();
    if (out == "-0") out = "0";
    return out;
}
std::string Numbers(const std::vector<double>& values, const int decimals) {
    std::string out = "[";
    for (std::size_t i = 0; i < values.size(); ++i) out += (i ? "," : "") + Fixed(values[i], decimals);
    return out + "]";
}

std::string Write(const C::CharacterRig& rig, const std::vector<Case>& cases) {
    std::ostringstream out;
    out << "{\n  \"version\": " << kBaselineVersion << ",\n  \"nodes\": " << rig.body->nodes.size() << ",\n  \"cases\": [\n";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        const Record r = Pose(rig, cases[i], Producer::Composed);
        out << "    {\"name\": " << Quoted(cases[i].name) << ",\n     \"samples\": [";
        for (std::size_t k = 0; k < r.samples.size(); ++k) {
            const Sample& m = r.samples[k];
            out << (k ? ",\n       " : "") << "{\"part\": " << Quoted(m.part) << ", \"clip\": " << Quoted(m.clip) << ", \"seconds\": " << Fixed(m.seconds, 6)
                << ", \"wrap\": " << Quoted(m.wrap) << ", \"weight\": " << Fixed(m.weight, 6);
            if (m.additive) out << ", \"reference_seconds\": " << Fixed(m.referenceSeconds, 6);
            out << "}";
        }
        out << "],\n     \"positions\": " << Numbers(r.positions, 6) << ",\n     \"rotations\": " << Numbers(r.rotations, 6)
            << ",\n     \"shapes\": " << Numbers(r.shapes, 7) << "}" << (i + 1 < cases.size() ? "," : "") << "\n";
    }
    out << "  ]\n}\n";
    return out.str();
}

std::optional<std::string> ReadText(const char* path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

J::Value Field(const J::ObjectView& object, const std::string_view key) {
    const auto found = object.Find(key);
    REQUIRE_MESSAGE(found.has_value(), "the baseline has no " << key);
    return *found;
}
double AsNumber(const J::Value& value) {
    const auto number = value.AsDouble();
    REQUIRE(number.has_value());
    return *number;
}
std::string AsText(const J::Value& value) {
    const auto text = value.AsString();
    REQUIRE(text.has_value());
    return std::string(*text);
}
std::vector<double> AsNumbers(const J::Value& value) {
    const auto array = value.AsArray();
    REQUIRE(array.has_value());
    std::vector<double> out;
    for (const J::Value element : *array) out.push_back(AsNumber(element));
    return out;
}

// The angle between two rotations given by x, y, z, w, from the chord between the unit quaternions:
// |a - b| = 2 sin(angle / 4), precise near 0 where acos of the dot product is not.
double Angle(const double* a, const double* b) {
    const auto unit = [](const double* q, double* out) {
        for (int i = 0; i < 4; ++i) out[i] = q[i];
        const double length = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
        for (int i = 0; i < 4; ++i) out[i] /= length;
    };
    double p[4], q[4];
    unit(a, p);
    unit(b, q);
    double minus = 0, plus = 0;
    for (int i = 0; i < 4; ++i) {
        minus += (p[i] - q[i]) * (p[i] - q[i]);
        plus += (p[i] + q[i]) * (p[i] + q[i]);
    }
    const double chord = std::sqrt(std::min(minus, plus));
    return 4.0 * std::asin(std::min(1.0, chord / 2.0));
}

} // namespace

TEST_CASE("world: write the third person's pose baseline" * doctest::skip()) {
    const C::CharacterRig& rig = *ShippedContent()->character;
    REQUIRE(rig.sets.size() == std::size(kSetNames));
    std::ofstream(kBaselinePath, std::ios::binary) << Write(rig, Cases());
    MESSAGE("wrote " << std::string(kBaselinePath));
}

namespace {

// How a producer is held to the baseline: its samples one for one in their order, or as the same set (the plan's
// order of a blend's two clips is not ComposeBody's); its poses within the given tolerances.
struct Holding {
    bool sameOrder = true;
    double position = kPositionTolerance;
    double angle = kAngleTolerance;
};

// The same samples, in an order of their own (part, clip, added or mixed, time).
std::vector<Sample> Sorted(std::vector<Sample> samples) {
    std::sort(samples.begin(), samples.end(), [](const Sample& a, const Sample& b) {
        if (a.part != b.part) return a.part < b.part;
        if (a.clip != b.clip) return a.clip < b.clip;
        if (a.additive != b.additive) return a.additive < b.additive;
        return a.seconds < b.seconds;
    });
    return samples;
}

void CheckAgainstBaseline(const C::CharacterRig& rig, const Producer producer, const Holding& holding) {
    const std::vector<Case> cases = Cases();

    const auto text = ReadText(kBaselinePath);
    REQUIRE_MESSAGE(text.has_value(), "no baseline at " << kBaselinePath);
    const auto document = J::Parse(*text);
    REQUIRE(document.has_value());
    const auto root = document->Root().AsObject();
    REQUIRE(root.has_value());
    REQUIRE(AsNumber(Field(*root, "version")) == kBaselineVersion);
    REQUIRE(AsNumber(Field(*root, "nodes")) == static_cast<double>(rig.body->nodes.size()));
    const auto recorded = Field(*root, "cases").AsArray();
    REQUIRE(recorded.has_value());
    REQUIRE(recorded->Size() == cases.size());

    double worstPosition = 0, worstAngle = 0, worstShape = 0;
    std::size_t index = 0;
    for (const J::Value entry : *recorded) {
        const Case& c = cases[index++];
        const auto object = entry.AsObject();
        REQUIRE(object.has_value());
        INFO(c.name);
        REQUIRE(AsText(Field(*object, "name")) == c.name);
        const Record now = Pose(rig, c, producer);

        // The samples: one for one.
        const auto samples = Field(*object, "samples").AsArray();
        REQUIRE(samples.has_value());
        REQUIRE(samples->Size() == now.samples.size());
        std::vector<Sample> file;
        for (const J::Value value : *samples) {
            const auto sample = value.AsObject();
            REQUIRE(sample.has_value());
            const auto reference = sample->Find("reference_seconds");
            file.push_back({AsText(Field(*sample, "part")), AsText(Field(*sample, "clip")), AsNumber(Field(*sample, "seconds")),
                            AsText(Field(*sample, "wrap")), AsNumber(Field(*sample, "weight")), reference.has_value(),
                            reference ? AsNumber(*reference) : 0.0});
        }
        const std::vector<Sample> made = holding.sameOrder ? now.samples : Sorted(now.samples);
        if (!holding.sameOrder) file = Sorted(std::move(file));
        for (std::size_t k = 0; k < file.size(); ++k) {
            const Sample& m = made[k];
            const Sample& f = file[k];
            INFO("sample " << k << " " << m.clip);
            CHECK(f.part == m.part);
            CHECK(f.clip == m.clip);
            CHECK(std::abs(f.seconds - m.seconds) <= kSampleTolerance);
            CHECK(f.wrap == m.wrap);
            CHECK(std::abs(f.weight - m.weight) <= kSampleTolerance);
            CHECK(f.additive == m.additive);
            if (f.additive && m.additive) CHECK(std::abs(f.referenceSeconds - m.referenceSeconds) <= kSampleTolerance);
        }

        // The poses: within the tolerances, measured in the world (model space times the character's scale).
        const std::vector<double> positions = AsNumbers(Field(*object, "positions"));
        const std::vector<double> rotations = AsNumbers(Field(*object, "rotations"));
        const std::vector<double> shapes = AsNumbers(Field(*object, "shapes"));
        REQUIRE(positions.size() == now.positions.size());
        REQUIRE(rotations.size() == now.rotations.size());
        REQUIRE(shapes.size() == now.shapes.size());
        for (std::size_t n = 0; n < positions.size() / 3; ++n) {
            const double dx = positions[n * 3] - now.positions[n * 3], dy = positions[n * 3 + 1] - now.positions[n * 3 + 1],
                         dz = positions[n * 3 + 2] - now.positions[n * 3 + 2];
            const double distance = std::sqrt(dx * dx + dy * dy + dz * dz) * rig.scale;
            worstPosition = std::max(worstPosition, distance);
            CHECK_MESSAGE(distance <= holding.position, "node " << rig.body->nodes[n].name << " moved " << distance);
            const double angle = Angle(&rotations[n * 4], &now.rotations[n * 4]);
            worstAngle = std::max(worstAngle, angle);
            CHECK_MESSAGE(angle <= holding.angle, "node " << rig.body->nodes[n].name << " turned " << angle);
        }
        for (std::size_t s = 0; s < shapes.size() / 3; ++s) {
            const double dx = shapes[s * 3] - now.shapes[s * 3], dy = shapes[s * 3 + 1] - now.shapes[s * 3 + 1], dz = shapes[s * 3 + 2] - now.shapes[s * 3 + 2];
            const double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            worstShape = std::max(worstShape, distance);
            CHECK_MESSAGE(distance <= holding.position, "hit shape point " << s << " moved " << distance);
        }
    }
    MESSAGE("worst: node " << worstPosition << " m, " << worstAngle << " rad; hit shape " << worstShape << " m");
}

} // namespace

TEST_CASE("world: the third person's poses match the baseline recorded before the animation profile line (anim-baseline)") {
    const C::CharacterRig& rig = *ShippedContent()->character;
    REQUIRE(rig.sets.size() == std::size(kSetNames));
    CheckAgainstBaseline(rig, Producer::Composed, Holding{});
}

TEST_CASE("world: the animation profile plays the baseline's clips at its times, its poses within the platforms' tolerances (pvp-profile)") {
    const C::CharacterRig& rig = *ShippedContent()->character;
    REQUIRE(rig.slots.weapon.values.size() == std::size(kSetNames));
    CheckAgainstBaseline(rig, Producer::Profile, Holding{false, kPositionTolerance, kAngleTolerance});
}

TEST_CASE("world: the profile's local poses against ComposeBody's, scale included (pvp-profile, Q5's slack measured in memory)") {
    // What the file does not keep (declaration section 8): the scale, which ApplyAdditive moves by the motion's and
    // ComposeBody keeps from the aim. Measured in each node's own space.
    const C::CharacterRig& rig = *ShippedContent()->character;
    double worstTranslation = 0, worstAngle = 0, worstScale = 0;
    std::string worstScaleAt;
    for (const Case& c : Cases()) {
        std::vector<Model::LocalTransform> composed;
        C::ComposeBody(rig, c.locomotion, sim::ResolveActions(c.locomotion, c.input, rig.rules), c.input.crouched,
                       c.input.seconds - c.input.lifeSeconds, composed);
        C::BodyPoser poser = C::MakeBodyPoser(rig);
        Anim::LayerFades fades;
        C::ResolveBody(rig, c.locomotion, c.input, fades, poser);
        std::vector<Math::Matrix4> unused;
        C::PoseBody(rig, poser, unused);
        for (std::size_t n = 0; n < composed.size(); ++n) {
            const Model::LocalTransform& a = composed[n];
            const Model::LocalTransform& b = poser.local[n];
            worstTranslation = std::max(worstTranslation, static_cast<double>(Math::Length(a.translation - b.translation)) * rig.scale);
            const double qa[4] = {a.rotation.x, a.rotation.y, a.rotation.z, a.rotation.w};
            const double qb[4] = {b.rotation.x, b.rotation.y, b.rotation.z, b.rotation.w};
            worstAngle = std::max(worstAngle, Angle(qa, qb));
            const double scale = Math::Length(a.scale - b.scale);
            if (scale > worstScale) {
                worstScale = scale;
                worstScaleAt = c.name + " " + rig.body->nodes[n].name;
            }
        }
    }
    MESSAGE("local worst: translation " << worstTranslation << " m, rotation " << worstAngle << " rad, scale " << worstScale << " at "
                                        << worstScaleAt);
    CHECK(worstTranslation <= kPositionTolerance);
    CHECK(worstAngle <= kAngleTolerance);
    CHECK_MESSAGE(worstScale <= kScaleTolerance, "the additive blend moves the scale by the motion's: " << worstScale << " at " << worstScaleAt);
}

TEST_CASE("world: measure a pose's time, ComposeBody's against the profile's (pvp-profile)" * doctest::skip()) {
    // Run on its own with --no-skip (declaration 6.1 M3: the profile's pose at most twice ComposeBody's, on one machine).
    // Each producer poses every case of the matrix, rounds times over; the profile's with one poser for all, as a
    // Client keeps one.
    const C::CharacterRig& rig = *ShippedContent()->character;
    const std::vector<Case> cases = Cases();
    constexpr int kRounds = 20;
    std::vector<Math::Matrix4> modelSpace;
    using Clock = std::chrono::steady_clock;
    const auto composed = [&] {
        for (const Case& c : cases) {
            std::vector<Model::LocalTransform> local;
            C::ComposeBody(rig, c.locomotion, sim::ResolveActions(c.locomotion, c.input, rig.rules), c.input.crouched,
                           c.input.seconds - c.input.lifeSeconds, local);
            C::ModelSpace(rig, local, modelSpace);
        }
    };
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    std::vector<Anim::LayerFades> fades(cases.size());
    const auto profiled = [&] {
        for (std::size_t i = 0; i < cases.size(); ++i) {
            C::ResolveBody(rig, cases[i].locomotion, cases[i].input, fades[i], poser);
            C::PoseBody(rig, poser, modelSpace);
        }
    };
    const auto timed = [&](const auto& run) {
        run();  // warm
        const Clock::time_point start = Clock::now();
        for (int r = 0; r < kRounds; ++r) run();
        return std::chrono::duration<double, std::micro>(Clock::now() - start).count() / (kRounds * static_cast<double>(cases.size()));
    };
    const double before = timed(composed);
    const double after = timed(profiled);
    MESSAGE("per pose: ComposeBody " << before << " us, profile " << after << " us, ratio " << after / before);
    CHECK(after <= 2.0 * before);
}

TEST_CASE("world: the baseline's matrix holds every pick it means to (anim-baseline)") {
    // The situations reach the picks they are named for, so the baseline covers each of today's branches (asked of
    // ResolveActions, today's chooser: the playback plan's rule ids take this over when it goes, declaration section 8).
    const C::CharacterRig& rig = *ShippedContent()->character;
    std::vector<sim::LowerClip> lowers;
    std::vector<sim::UpperClip> uppers;
    bool lowered = false, aimUp = false, aimDown = false, secondPunch = false;
    for (const Case& c : Cases()) {
        const sim::ActionPose actions = sim::ResolveActions(c.locomotion, c.input, rig.rules);
        lowers.push_back(actions.lower);
        uppers.push_back(actions.upper);
        lowered = lowered || actions.lowered > 0;
        aimUp = aimUp || actions.aim < 0;
        aimDown = aimDown || actions.aim > 0;
        for (const Sample& m : TodaySamples(rig, c)) secondPunch = secondPunch || m.clip == "Armature|Punch_Cross";
    }
    for (const sim::LowerClip lower : {sim::LowerClip::Locomotion, sim::LowerClip::JumpStart, sim::LowerClip::JumpLoop,
                                       sim::LowerClip::JumpLand, sim::LowerClip::Death}) {
        CHECK_MESSAGE(std::find(lowers.begin(), lowers.end(), lower) != lowers.end(), static_cast<int>(lower));
    }
    for (const sim::UpperClip upper : {sim::UpperClip::Aim, sim::UpperClip::Shoot, sim::UpperClip::Reload, sim::UpperClip::Hit,
                                       sim::UpperClip::HitHead}) {
        CHECK_MESSAGE(std::find(uppers.begin(), uppers.end(), upper) != uppers.end(), static_cast<int>(upper));
    }
    CHECK(lowered);
    CHECK(aimUp);
    CHECK(aimDown);
    CHECK(secondPunch);
}
