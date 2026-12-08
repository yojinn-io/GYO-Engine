// The third person's poses as they are before the animation profile line (animation-profile declaration, batch M0
// anim-baseline): a matrix of situations x clip sets x moments, each posed by PoseBody, against the recorded file
// data/animation_baseline.json. Each case keeps what was picked (the actions, the clips by role, their times), every
// node's model-space position and rotation, and the seven hit shapes in the world. The picks must match exactly; the
// poses within kPositionTolerance and kAngleTolerance (the float differences between platforms).
//
// The file is written, not compared, when GYO_WRITE_ANIMATION_BASELINE is set (to anything): a deliberate change of
// the poses rewrites it, under the declaration's checks of a changed judgement.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include "engine/json/Document.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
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

namespace {

constexpr const char* kBaselinePath = PVP_TEST_DATA_DIR "/animation_baseline.json";
constexpr int kBaselineVersion = 1;
// In world units (metres) and radians.
constexpr double kPositionTolerance = 0.05e-3;
constexpr double kAngleTolerance = 0.01 * 3.14159265358979323846 / 180.0;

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
            // A second moment where it moves more than the clocks (the file stays under 1 MB: declaration M0).
            const std::string_view name = situation;
            const bool clocksOnly = name == "crouch_idle" || name == "jump_land" || name == "death" || name == "hide" || name == "draw";
            for (int variant = 0; variant < (clocksOnly ? 1 : 2); ++variant) cases.push_back(Situation(situation, set, variant));
        }
    }
    return cases;
}

const char* LowerName(const sim::LowerClip clip) {
    switch (clip) {
    case sim::LowerClip::Locomotion: return "locomotion";
    case sim::LowerClip::JumpStart: return "jump_start";
    case sim::LowerClip::JumpLoop: return "jump_loop";
    case sim::LowerClip::JumpLand: return "jump_land";
    case sim::LowerClip::Death: return "death";
    }
    return "?";
}
const char* UpperName(const sim::UpperClip clip) {
    switch (clip) {
    case sim::UpperClip::Aim: return "aim";
    case sim::UpperClip::Shoot: return "shoot";
    case sim::UpperClip::Reload: return "reload";
    case sim::UpperClip::Hit: return "hit";
    case sim::UpperClip::HitHead: return "hit_head";
    }
    return "?";
}

// What a case gives today: the picks, every node's model-space position and rotation, the hit shapes.
struct Picked {
    std::string role;
    std::string clip;  // the clip's name, or "" when the set has none for the role (shoot or reload: the idle's motion)
};
struct Record {
    std::string lower;
    double lowerSeconds = 0;
    std::string upper;
    double upperProgress = 0;
    double aim = 0;
    double lowered = 0;
    std::uint32_t shotClip = 0;
    double idleSeconds = 0;
    double phase = 0;
    std::vector<Picked> clips;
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

std::string ClipName(const C::CharacterRig& rig, const std::uint32_t set, const C::Clip role, const std::uint32_t pick = 0) {
    const auto* clip = C::RoleClip(rig, set, role, pick);
    return clip != nullptr ? clip->name : std::string();
}

Record Pose(const C::CharacterRig& rig, const Case& c) {
    Record record;
    const sim::ActionPose actions = sim::ResolveActions(c.locomotion, c.input, rig.rules);
    record.lower = LowerName(actions.lower);
    record.lowerSeconds = actions.lowerSeconds;
    record.upper = UpperName(actions.upper);
    record.upperProgress = actions.upperProgress;
    record.aim = actions.aim;
    record.lowered = actions.lowered;
    record.shotClip = actions.shotClip;
    record.idleSeconds = c.input.seconds - c.input.lifeSeconds;
    record.phase = c.locomotion.cycles - std::floor(c.locomotion.cycles);
    // The clips by role that ComposeBody samples for these actions.
    const auto pick = [&](const char* role, const C::Clip clip, const std::uint32_t which = 0) {
        record.clips.push_back({role, ClipName(rig, c.set, clip, which)});
    };
    switch (actions.lower) {
    case sim::LowerClip::Death: pick("death", C::Clip::Death); break;
    case sim::LowerClip::JumpStart: pick("jump_start", C::Clip::JumpStart); break;
    case sim::LowerClip::JumpLoop: pick("jump_loop", C::Clip::JumpLoop); break;
    case sim::LowerClip::JumpLand: pick("jump_land", C::Clip::JumpLand); break;
    case sim::LowerClip::Locomotion:
        if (c.input.crouched) {
            pick("crouch_idle", C::Clip::CrouchIdle);
            pick("crouch_move", C::Clip::CrouchMove);
        } else {
            pick("idle", C::Clip::Idle);
            pick("walk", C::Clip::Walk);
            pick("jog", C::Clip::Jog);
        }
        break;
    }
    if (actions.lower != sim::LowerClip::Death) {
        pick("aim_neutral", C::Clip::AimNeutral);
        if (actions.aim != 0.0F) pick(actions.aim < 0 ? "aim_up" : "aim_down", actions.aim < 0 ? C::Clip::AimUp : C::Clip::AimDown);
        if (actions.lowered > 0.0F) pick("lowered", C::Clip::Lowered);
        switch (actions.upper) {
        case sim::UpperClip::Shoot: pick("shoot", C::Clip::Shoot, actions.shotClip); break;
        case sim::UpperClip::Reload: pick("reload", C::Clip::Reload); break;
        case sim::UpperClip::Hit: pick("hit", C::Clip::Hit); break;
        case sim::UpperClip::HitHead: pick("hit_head", C::Clip::HitHead); break;
        case sim::UpperClip::Aim: break;
        }
        pick("motion_idle", C::Clip::Idle);
    }

    std::vector<Math::Matrix4> modelSpace;
    C::PoseBody(rig, c.locomotion, c.input, modelSpace);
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

std::string Number(const double value, const int digits) {
    char text[40];
    std::snprintf(text, sizeof text, "%.*g", digits, value);
    return text;
}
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
        const Record r = Pose(rig, cases[i]);
        out << "    {\"name\": " << Quoted(cases[i].name) << ", \"lower\": " << Quoted(r.lower) << ", \"lower_seconds\": " << Number(r.lowerSeconds, 17)
            << ", \"upper\": " << Quoted(r.upper) << ", \"upper_progress\": " << Number(r.upperProgress, 17) << ", \"aim\": " << Number(r.aim, 9)
            << ", \"lowered\": " << Number(r.lowered, 9) << ", \"shot_clip\": " << r.shotClip << ", \"idle_seconds\": " << Number(r.idleSeconds, 17)
            << ", \"phase\": " << Number(r.phase, 17) << ",\n     \"clips\": [";
        for (std::size_t k = 0; k < r.clips.size(); ++k) out << (k ? ", " : "") << "[" << Quoted(r.clips[k].role) << ", " << Quoted(r.clips[k].clip) << "]";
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

TEST_CASE("world: the third person's poses match the baseline recorded before the animation profile line (anim-baseline)") {
    const C::CharacterRig& rig = *ShippedContent()->character;
    REQUIRE(rig.sets.size() == std::size(kSetNames));
    const std::vector<Case> cases = Cases();

    if (std::getenv("GYO_WRITE_ANIMATION_BASELINE") != nullptr) {
        std::ofstream(kBaselinePath, std::ios::binary) << Write(rig, cases);
        MESSAGE("wrote " << std::string(kBaselinePath));
    }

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
        const Record now = Pose(rig, c);

        // The picks: exact.
        CHECK(AsText(Field(*object, "lower")) == now.lower);
        CHECK(AsNumber(Field(*object, "lower_seconds")) == now.lowerSeconds);
        CHECK(AsText(Field(*object, "upper")) == now.upper);
        CHECK(AsNumber(Field(*object, "upper_progress")) == now.upperProgress);
        CHECK(AsNumber(Field(*object, "aim")) == doctest::Approx(now.aim).epsilon(1e-7));
        CHECK(AsNumber(Field(*object, "lowered")) == doctest::Approx(now.lowered).epsilon(1e-7));
        CHECK(AsNumber(Field(*object, "shot_clip")) == now.shotClip);
        CHECK(AsNumber(Field(*object, "idle_seconds")) == now.idleSeconds);
        CHECK(AsNumber(Field(*object, "phase")) == now.phase);
        const auto clips = Field(*object, "clips").AsArray();
        REQUIRE(clips.has_value());
        REQUIRE(clips->Size() == now.clips.size());
        std::size_t k = 0;
        for (const J::Value pair : *clips) {
            const auto both = pair.AsArray();
            REQUIRE(both.has_value());
            REQUIRE(both->Size() == 2);
            auto it = both->begin();
            const std::string role = AsText(*it);
            ++it;
            const std::string clip = AsText(*it);
            CHECK(role == now.clips[k].role);
            CHECK(clip == now.clips[k].clip);
            ++k;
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

TEST_CASE("world: the baseline's matrix holds every pick it means to (anim-baseline)") {
    // The situations reach the picks they are named for, so the baseline covers each of today's branches.
    const C::CharacterRig& rig = *ShippedContent()->character;
    std::vector<std::string> lowers, uppers;
    bool lowered = false, aimUp = false, aimDown = false, secondPunch = false;
    for (const Case& c : Cases()) {
        const Record r = Pose(rig, c);
        lowers.push_back(r.lower);
        uppers.push_back(r.upper);
        lowered = lowered || r.lowered > 0;
        aimUp = aimUp || r.aim < 0;
        aimDown = aimDown || r.aim > 0;
        for (const Picked& p : r.clips) secondPunch = secondPunch || p.clip == "Armature|Punch_Cross";
    }
    for (const char* lower : {"locomotion", "jump_start", "jump_loop", "jump_land", "death"}) {
        CHECK_MESSAGE(std::find(lowers.begin(), lowers.end(), lower) != lowers.end(), lower);
    }
    for (const char* upper : {"aim", "shoot", "reload", "hit", "hit_head"}) {
        CHECK_MESSAGE(std::find(uppers.begin(), uppers.end(), upper) != uppers.end(), upper);
    }
    CHECK(lowered);
    CHECK(aimUp);
    CHECK(aimDown);
    CHECK(secondPunch);
}
