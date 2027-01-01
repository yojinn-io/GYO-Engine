#include "object_fps_pvp/sim/MeleeAttack.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "sim/GivesField.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

AttackShape ReadShape(const Json::ObjectView& json) {
    if (!data::HasMember(json, "shape")) return AttackShape::Arc;
    const std::string shape = data::String(data::Member(json, "shape"), "shape");
    if (shape == "arc") return AttackShape::Arc;
    if (shape == "circle") return AttackShape::Circle;
    if (shape == "box") return AttackShape::Box;
    if (shape == "bolt") return AttackShape::Bolt;
    throw std::runtime_error("shape '" + shape + "' is not arc, circle or box, nor bolt");
}
AttackAim ReadAim(const Json::ObjectView& json) {
    if (!data::HasMember(json, "aim")) return AttackAim::Target;
    const std::string aim = data::String(data::Member(json, "aim"), "aim");
    if (aim == "target") return AttackAim::Target;
    if (aim == "turns") return AttackAim::Turns;
    throw std::runtime_error("aim '" + aim + "' is not target or turns");
}
HitPart ReadPart(const Json::ObjectView& json, const BodyParts& parts, const std::string_view member) {
    const std::string name = data::String(data::Member(json, "part"), "part");
    const HitPart part = parts.Named(name);
    if (part == HitPart::None) throw std::runtime_error(std::string(member) + ": the character has no part '" + name + "'");
    return part;
}
// A whole angle over the ground, half of it to either side.
float ReadAngle(const Json::ObjectView& json, const std::string_view member) {
    const float degrees = data::Positive(data::Member(json, member), member);
    if (degrees > 360.0F) throw std::runtime_error(std::string(member) + " is above 360");
    return degrees;
}
// A whole number from 1 to most.
std::uint8_t ReadCount(const Json::Value& value, const std::string_view what, const std::size_t most) {
    const std::int64_t count = data::Integer(value, what);
    if (count < 1 || count > static_cast<std::int64_t>(most)) throw std::runtime_error(std::string(what) + " is not 1 to " + std::to_string(most));
    return static_cast<std::uint8_t>(count);
}

PartMove ReadMove(const Json::Value& value, const MeleeAttack& attack, const BodyParts& parts) {
    const auto json = data::AsObject(value, "a move");
    data::OnlyMembers(json, {"part", "landing", "offset", "above_metres", "drop_seconds", "return_seconds"}, "a move");
    PartMove move;
    move.part = ReadPart(json, parts, "moves");
    move.landing = static_cast<std::uint8_t>(ReadCount(data::Member(json, "landing"), "landing", attack.landings) - 1);
    move.offset = data::Vector3(data::Member(json, "offset"), "offset");
    move.aboveMetres = data::NonNegative(data::Member(json, "above_metres"), "above_metres");
    move.dropSeconds = data::PositiveSeconds(data::Member(json, "drop_seconds"), "drop_seconds");
    move.returnSeconds = data::PositiveSeconds(data::Member(json, "return_seconds"), "return_seconds");
    if (move.dropSeconds > attack.windupSeconds) throw std::runtime_error("drop_seconds is longer than windup_seconds");
    if (move.returnSeconds > attack.recoverySeconds) throw std::runtime_error("return_seconds is longer than recovery_seconds");
    return move;
}

// What an attack with landings says besides what every one does.
void ReadLandings(const Json::ObjectView& json, const BodyParts& parts, MeleeAttack& attack) {
    attack.heightMetres = data::Positive(data::Member(json, "height_metres"), "height_metres");
    if (data::HasMember(json, "facing_degrees")) attack.facingDegrees = ReadAngle(json, "facing_degrees");
    attack.aim = ReadAim(json);
    attack.landings = data::HasMember(json, "landings") ? ReadCount(data::Member(json, "landings"), "landings", kMaxLandings) : std::uint8_t{1};
    if (attack.landings > 1 && attack.aim != AttackAim::Turns) throw std::runtime_error("several landings at one target (aim turns has one for each)");
    if (!data::HasMember(json, "moves")) return;
    const auto moves = data::Member(json, "moves").AsArray();
    if (!moves) throw std::runtime_error("moves is not an array");
    for (const auto item : moves.value()) {
        const PartMove move = ReadMove(item, attack, parts);
        if (std::any_of(attack.moves.begin(), attack.moves.end(), [&](const PartMove& before) { return before.part == move.part; })) {
            throw std::runtime_error("moves the part '" + parts.Find(move.part)->name + "' twice");
        }
        attack.moves.push_back(move);
    }
}

BoltThrow ReadBolt(const Json::ObjectView& json, const MeleeAttack& attack) {
    BoltThrow bolt;
    bolt.lockSeconds = data::PositiveSeconds(data::Member(json, "lock_seconds"), "lock_seconds");
    if (bolt.lockSeconds >= attack.windupSeconds) throw std::runtime_error("lock_seconds is not shorter than windup_seconds");
    bolt.lead = data::Share(data::Member(json, "lead"), "lead");
    const auto flies = data::AsObject(data::Member(json, "flies"), "flies");
    data::OnlyMembers(flies, {"metres", "metres_per_second", "radius_metres", "from_height_metres"}, "flies");
    const auto positive = [&](const std::string_view member) { return data::Positive(data::Member(flies, member), "flies' " + std::string(member)); };
    bolt.flies = {.metres = positive("metres"),
                  .metresPerSecond = positive("metres_per_second"),
                  .radiusMetres = positive("radius_metres"),
                  .fromHeightMetres = positive("from_height_metres")};
    return bolt;
}

Exposure ReadExposure(const Json::Value& value, const MeleeAttack& attack, const BodyParts& parts) {
    const auto json = data::AsObject(value, "exposes");
    data::OnlyMembers(json, {"part", "seconds"}, "exposes");
    const Exposure exposure{ReadPart(json, parts, "exposes"), data::PositiveSeconds(data::Member(json, "seconds"), "exposes' seconds")};
    if (exposure.seconds > attack.recoverySeconds) throw std::runtime_error("exposes a part for longer than recovery_seconds");
    return exposure;
}

// The effects it gives, read as an item's are; the members beside them are read here.
struct GivesFields final {
    GivesList gives;
};
std::vector<GivenEffect> ReadGives(const Json::ObjectView& attack) {
    static const auto fields = [] {
        data::FieldTable<GivesFields, data::NoTables> table;
        AddGives(table, &GivesFields::gives);
        table.Others(&data::AnyOther);
        return table;
    }();
    return GivenOf(fields.Read(attack, {}, "an attack").gives);
}

// The members each shape takes: every one's, and its own.
void OnlyMembersOf(const AttackShape shape, const Json::ObjectView& json) {
    std::vector<std::string_view> members{"name", "damage", "shape", "reach_metres", "windup_seconds", "recovery_seconds", "cooldown_seconds", "gives"};
    if (shape == AttackShape::Bolt) {
        for (const char* member : {"lock_seconds", "lead", "flies"}) members.push_back(member);
        data::OnlyMembers(json, members, "an attack");
        return;
    }
    members.push_back("exposes");
    if (shape == AttackShape::Arc) {
        members.push_back("arc_degrees");
    } else {
        members.push_back(shape == AttackShape::Circle ? "radius_metres" : "width_metres");
        for (const char* member : {"height_metres", "facing_degrees", "aim", "landings", "moves"}) members.push_back(member);
    }
    data::OnlyMembers(json, members, "an attack");
}

MeleeAttack ReadAttack(const Json::Value& value, const BodyParts& parts) {
    const auto json = data::AsObject(value, "an attack");
    MeleeAttack attack;
    attack.name = data::String(data::Member(json, "name"), "name");
    if (attack.name.empty()) throw std::runtime_error("an attack's name is empty");
    try {
        attack.shape = ReadShape(json);
        OnlyMembersOf(attack.shape, json);
        attack.damage = data::MilliPoints(data::Member(json, "damage"), "damage");
        attack.reachMetres = data::Positive(data::Member(json, "reach_metres"), "reach_metres");
        switch (attack.shape) {
            case AttackShape::Arc: attack.arcDegrees = ReadAngle(json, "arc_degrees"); break;
            case AttackShape::Circle: attack.radiusMetres = data::Positive(data::Member(json, "radius_metres"), "radius_metres"); break;
            case AttackShape::Box: attack.widthMetres = data::Positive(data::Member(json, "width_metres"), "width_metres"); break;
            case AttackShape::Bolt: break;
        }
        attack.windupSeconds = data::PositiveSeconds(data::Member(json, "windup_seconds"), "windup_seconds");
        attack.recoverySeconds = data::PositiveSeconds(data::Member(json, "recovery_seconds"), "recovery_seconds");
        attack.cooldownSeconds = data::PositiveSeconds(data::Member(json, "cooldown_seconds"), "cooldown_seconds");
        if (attack.shape == AttackShape::Bolt) {
            attack.bolt = ReadBolt(json, attack);
        } else if (attack.shape != AttackShape::Arc) {
            ReadLandings(json, parts, attack);
        }
        if (data::HasMember(json, "exposes")) attack.exposes = ReadExposure(data::Member(json, "exposes"), attack, parts);
        attack.gives = ReadGives(json);
    } catch (const std::exception& exception) {
        throw std::runtime_error("attack '" + attack.name + "': " + exception.what());
    }
    return attack;
}

} // namespace

std::optional<std::vector<MeleeAttack>> ParseAttacks(const std::string_view characterText, const BodyParts& parts, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        const auto list = data::Member(character, "attacks").AsArray();
        if (!list) throw std::runtime_error("attacks is not an array");
        if (list.value().Size() < 1 || list.value().Size() > kMaxAttacks) {
            throw std::runtime_error("attacks does not have 1 to " + std::to_string(kMaxAttacks) + " attacks");
        }
        std::vector<MeleeAttack> attacks;
        for (const auto item : list.value()) {
            MeleeAttack attack = ReadAttack(item, parts);
            if (std::any_of(attacks.begin(), attacks.end(), [&](const MeleeAttack& before) { return before.name == attack.name; })) {
                throw std::runtime_error("another attack has the name '" + attack.name + "'");
            }
            attacks.push_back(std::move(attack));
        }
        return attacks;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

namespace {
// The step a bolt's way is chosen in. At the earliest the one after it begins, if it does not strike in that: in the first
// nobody has moved yet, so nobody would be led. (Two times not a step apart may be the same number of steps, and how long a
// step is no file knows: so here, not as it is read.)
std::uint64_t LockOf(const BoltThrow& bolt, const std::uint64_t strike, const std::uint64_t stepNanoseconds) noexcept {
    return std::max(strike - TicksFor(bolt.lockSeconds, stepNanoseconds), std::min<std::uint64_t>(strike - 1, 1));
}
} // namespace

AttackSteps StepsOf(const MeleeAttack& attack, const std::uint64_t stepNanoseconds) noexcept {
    const std::uint64_t strike = TicksFor(attack.windupSeconds, stepNanoseconds);
    return {.strike = strike,
            .over = strike + TicksFor(attack.recoverySeconds, stepNanoseconds),
            .ready = TicksFor(attack.cooldownSeconds, stepNanoseconds),
            .covers = strike + (attack.exposes ? TicksFor(attack.exposes->seconds, stepNanoseconds) : 0),
            .locks = attack.bolt ? LockOf(*attack.bolt, strike, stepNanoseconds) : strike};
}

float GapBetween(const UprightBody& a, const UprightBody& b) noexcept {
    return std::max(OverGround(a.feet, b.feet) - a.radius - b.radius, 0.0F);
}

namespace {
// Whether a body is anywhere between a height and so far above it.
bool HeightsMeet(const float bottom, const float height, const UprightBody& body) noexcept {
    return bottom < body.feet.y + body.height && body.feet.y < bottom + height;
}

// Whether a body is within a whole angle to the striker's front, over the ground. One standing right under or over it is at
// any side.
bool ToItsFront(const float degrees, const UprightBody& striker, const float yaw, const UprightBody& struck) noexcept {
    const std::optional<float> to = YawTo(striker.feet, struck.feet);
    return !to || std::abs(Math::WrapRadians(*to - yaw)) <= Math::DegreesToRadians(0.5F * degrees);
}
} // namespace

bool GoesOutFromBody(const AttackShape shape) noexcept {
    switch (shape) {
        case AttackShape::Arc:
        case AttackShape::Box: return true;
        case AttackShape::Circle:
        case AttackShape::Bolt: return false;
    }
    GYO_ASSERT(false && "every shape is above");
    return false;
}

bool Aimed(const MeleeAttack& attack, const UprightBody& striker, const float yaw, const UprightBody& struck) noexcept {
    if (attack.shape == AttackShape::Arc) return ToItsFront(attack.arcDegrees, striker, yaw, struck) && HeightsMeet(striker.feet.y, striker.height, struck);
    if (attack.shape == AttackShape::Bolt) return GapBetween(striker, struck) <= attack.reachMetres;
    const bool landingReaches = OverGround(striker.feet, struck.feet) <= striker.radius + attack.reachMetres;
    const bool faced = !attack.facingDegrees || ToItsFront(*attack.facingDegrees, striker, yaw, struck);
    // A circle's landing is on the ground he stands on, whatever its height.
    return landingReaches && faced && (attack.shape == AttackShape::Circle || HeightsMeet(striker.feet.y, attack.heightMetres, struck));
}

bool Reaches(const MeleeAttack& attack, const UprightBody& striker, const float yaw, const UprightBody& struck) noexcept {
    return GapBetween(striker, struck) <= attack.reachMetres && Aimed(attack, striker, yaw, struck);
}

Math::Vec3 LandingFor(const MeleeAttack& attack, const UprightBody& striker, const float yaw, const Math::Vec3& ground) noexcept {
    if (attack.shape != AttackShape::Box) return ground;
    const float way = YawTo(striker.feet, ground).value_or(yaw);
    return striker.feet + Math::Vec3{std::sin(way), 0.0F, std::cos(way)} * (striker.radius + attack.reachMetres);
}

bool CoveredGround::Holds(const Math::Vec3& place) const noexcept {
    if (radius > 0.0F) return OverGround(from, place) <= radius;
    const float x = place.x - from.x, z = place.z - from.z;
    const float along = x * way.x + z * way.z, across = x * way.z - z * way.x;
    return along >= 0.0F && along <= length && std::abs(across) <= 0.5F * width;
}

std::optional<CoveredGround> GroundCovered(const MeleeAttack& attack, const Math::Vec3& strikerFeet, const Math::Vec3& landing) noexcept {
    switch (attack.shape) {
        case AttackShape::Arc:
        case AttackShape::Bolt: return std::nullopt;
        case AttackShape::Circle: return CoveredGround{.from = landing, .radius = attack.radiusMetres};
        case AttackShape::Box: {
            const float length = OverGround(strikerFeet, landing);
            if (!(length > 0.0F)) return std::nullopt;
            const Math::Vec3 way{(landing.x - strikerFeet.x) / length, 0.0F, (landing.z - strikerFeet.z) / length};
            return CoveredGround{.from = strikerFeet, .way = way, .length = length, .width = attack.widthMetres};
        }
    }
    GYO_ASSERT(false && "every shape is above");
    return std::nullopt;
}

bool Covers(const MeleeAttack& attack, const UprightBody& striker, const Math::Vec3& landing, const UprightBody& struck) noexcept {
    const std::optional<CoveredGround> ground = GroundCovered(attack, striker.feet, landing);
    return ground && ground->Holds(struck.feet) && HeightsMeet(ground->from.y, attack.heightMetres, struck);
}

std::uint32_t AttackDamage(const MeleeAttack& attack, const BodyPart& part) noexcept {
    return ScaledDamage(attack.damage, part, std::numeric_limits<std::uint32_t>::max());
}

} // namespace object_fps_pvp::sim
