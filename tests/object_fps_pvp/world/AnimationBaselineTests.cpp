// The third person's poses as they are before the animation profile line (animation-profile declaration, batch M0
// anim-baseline): a matrix of situations x holdings x moments against the recorded file data/animation_baseline.json.
// Each case keeps the clips it samples (part, clip, time, wrap, weight, added or mixed), every node's model-space
// position and rotation, and the hit shapes in the world. ComposeBody recorded it; the animation profile is held
// to it (declaration section 8: PlanSamples from the playback plan, the pose ResolveBody and PoseBody make): the same
// samples, and the poses within kPositionTolerance and kAngleTolerance (the float differences between platforms; Q5:
// the profile's poses differ from ComposeBody's by less than the file's rounding, so they hold them too).
//
// The file is written by the skipped case "world: write the third person's pose baseline", run on its own with
// -tc="world: write the third person's pose baseline" --no-skip: a deliberate change of the poses rewrites it, under
// the declaration's checks of a changed judgement.
#include <doctest/doctest.h>

#include "JsonTestSupport.hpp"
#include "PoseCases.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include "engine/animation/Resolve.hpp"
#include "engine/json/Document.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"

#include <algorithm>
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
// A local scale (no unit): its float noise. The file keeps no scale; the shipped clips do not scale, so every node keeps
// its rest's but for noise. Times a bone of up to half a metre: under kPositionTolerance.
constexpr double kScaleTolerance = 1e-5;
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

// The samples the profile's playback plan mixes for a case, in the shape ComposeBody's were recorded in: the selection
// half of the baseline (declaration section 8). Each sample's weight is what it contributes to the region it poses -- the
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

// A case's samples and pose as the profile makes them (ResolveBody, PoseBody).
Record Pose(const C::CharacterRig& rig, const PoseCase& c) {
    Record record;
    std::vector<Math::Matrix4> modelSpace;
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    Anim::LayerFades fades;
    record.samples = PlanSamples(rig, C::ResolveBody(rig, c.locomotion, c.input, fades, poser));
    C::PoseBody(rig, poser, modelSpace);
    for (const Math::Matrix4& m : modelSpace) {
        record.positions.insert(record.positions.end(), {m.values[12], m.values[13], m.values[14]});
        const Math::Quaternion q = RotationOf(m);
        record.rotations.insert(record.rotations.end(), {q.x, q.y, q.z, q.w});
    }
    for (const C::HitShape& shape : ShapesOn(rig, modelSpace)) {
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

std::string Write(const C::CharacterRig& rig, const std::vector<PoseCase>& cases) {
    std::ostringstream out;
    out << "{\n  \"version\": " << kBaselineVersion << ",\n  \"nodes\": " << rig.body->nodes.size() << ",\n  \"cases\": [\n";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        const Record r = Pose(rig, cases[i]);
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
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    REQUIRE(rig.slots.equipment.values.size() == std::size(kSetNames));
    std::ofstream(kBaselinePath, std::ios::binary) << Write(rig, Cases());
    MESSAGE("wrote " << std::string(kBaselinePath));
}

namespace {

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

// The profile held to the baseline: its samples as the same set (the plan's order of a blend's two clips is not
// ComposeBody's), its poses within the tolerances.
void CheckAgainstBaseline(const C::CharacterRig& rig) {
    const std::vector<PoseCase> cases = Cases();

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
        const PoseCase& c = cases[index++];
        const auto object = entry.AsObject();
        REQUIRE(object.has_value());
        INFO(c.name);
        REQUIRE(AsText(Field(*object, "name")) == c.name);
        const Record now = Pose(rig, c);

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
        const std::vector<Sample> made = Sorted(now.samples);
        file = Sorted(std::move(file));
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
            CHECK_MESSAGE(distance <= kPositionTolerance, "node " << rig.body->nodes[n].name << " moved " << distance);
            const double angle = Angle(&rotations[n * 4], &now.rotations[n * 4]);
            worstAngle = std::max(worstAngle, angle);
            CHECK_MESSAGE(angle <= kAngleTolerance, "node " << rig.body->nodes[n].name << " turned " << angle);
        }
        for (std::size_t s = 0; s < shapes.size() / 3; ++s) {
            const double dx = shapes[s * 3] - now.shapes[s * 3], dy = shapes[s * 3 + 1] - now.shapes[s * 3 + 1], dz = shapes[s * 3 + 2] - now.shapes[s * 3 + 2];
            const double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            worstShape = std::max(worstShape, distance);
            CHECK_MESSAGE(distance <= kPositionTolerance, "hit shape point " << s << " moved " << distance);
        }
    }
    MESSAGE("worst: node " << worstPosition << " m, " << worstAngle << " rad; hit shape " << worstShape << " m");
}

} // namespace

TEST_CASE("world: the animation profile plays the baseline's clips at its times, its poses within the platforms' tolerances (pvp-profile)") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    // The baseline's sets come first; a weapon added after them has none in it.
    REQUIRE(rig.slots.equipment.values.size() >= std::size(kSetNames));
    CheckAgainstBaseline(rig);
}

TEST_CASE("world: the animation profile keeps every node's local scale at its rest's (pvp-profile)") {
    // What the file does not keep (declaration section 8): the scale, which an additive layer moves by its motion's.
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    double worst = 0;
    std::string worstAt;
    for (const PoseCase& c : Cases()) {
        C::BodyPoser poser = C::MakeBodyPoser(rig);
        Anim::LayerFades fades;
        C::ResolveBody(rig, c.locomotion, c.input, fades, poser);
        std::vector<Math::Matrix4> unused;
        C::PoseBody(rig, poser, unused);
        for (std::size_t n = 0; n < poser.local.size(); ++n) {
            const double moved = Math::Length(poser.local[n].scale - rig.body->nodes[n].rest.scale);
            if (moved > worst) {
                worst = moved;
                worstAt = c.name + " " + rig.body->nodes[n].name;
            }
        }
    }
    MESSAGE("local scale worst: " << worst << " at " << worstAt);
    CHECK_MESSAGE(worst <= kScaleTolerance, "[pvp-profile-scale] " << worst << " at " << worstAt);
}

TEST_CASE("world: the baseline's matrix holds every pick it means to (anim-baseline)") {
    // The situations reach every rule of the shipped profile, so the baseline covers each of its picks (the playback
    // plan's rule ids, declaration section 8), and the parameters' far ends.
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    std::vector<bool> picked(rig.profile.rules.size(), false);
    bool lowered = false, aimUp = false, aimDown = false, secondPunch = false;
    for (const PoseCase& c : Cases()) {
        C::BodyPoser poser = C::MakeBodyPoser(rig);
        Anim::LayerFades fades;
        C::ResolveBody(rig, c.locomotion, c.input, fades, poser);
        for (const auto& layer : poser.plan.layers) {
            if (layer.rule != Anim::kNone) picked[layer.rule] = true;
        }
        const sim::ProfileValues values = sim::ProfileValuesOf(c.locomotion, c.input, rig.rules);
        lowered = lowered || values.lowered > 0;
        aimUp = aimUp || values.aim < 0;
        aimDown = aimDown || values.aim > 0;
        for (const Sample& m : Pose(rig, c).samples) secondPunch = secondPunch || m.clip == "Armature|Punch_Cross";
    }
    for (std::size_t r = 0; r < picked.size(); ++r) CHECK_MESSAGE(picked[r], "[anim-baseline-picks] " << rig.profile.rules[r].id);
    CHECK(lowered);
    CHECK(aimUp);
    CHECK(aimDown);
    CHECK(secondPunch);
}
