#include "sim/AttackFields.hpp"

#include <utility>

namespace object_fps_pvp::sim {

namespace {

template <typename Fields>
using Table = data::FieldTable<Fields, data::NoTables>;

data::NumberSpec Seconds(const double initial) {
    return {.range = {.above = 0.0}, .initial = initial, .unit = "s", .refusal = "is not a finite positive number"};
}
data::NumberSpec Metres(const double initial) { return {.range = {.above = 0.0}, .initial = initial, .unit = "m"}; }
// A whole angle over the ground, half of it to either side.
data::NumberSpec Degrees(const double initial) {
    return {.range = {.max = 360.0, .above = 0.0}, .initial = initial, .unit = "°", .refusal = "is not above 0 and at most 360"};
}
// The name of one of the character's parts.
data::TextSpec APart() { return {.notEmpty = true, .maxBytes = kMaxPartNameBytes, .initial = "body"}; }

Table<LandingFields> LandingTable() {
    const auto move = Table<MoveFields>()
                          .Text("part", &MoveFields::part, {"部位", "Part"}, APart())
                          .Integer("landing", &MoveFields::landing, {"何回目の攻撃か", "Which landing"}, 1, {.min = 1.0, .max = static_cast<double>(kMaxLandings)})
                          .Position("offset", &MoveFields::offset, {"当たる場所からのずれ", "From where it lands"})
                          .Number("above_metres", &MoveFields::aboveMetres, {"待つ高さ", "Waits above"},
                                  {.range = {.min = 0.0}, .initial = 1.0, .unit = "m", .refusal = "is below 0"})
                          .Number("drop_seconds", &MoveFields::dropSeconds, {"降りる時間", "Comes down in"}, Seconds(0.2))
                          .Number("return_seconds", &MoveFields::returnSeconds, {"戻る時間", "Goes back in"}, Seconds(0.3));
    return Table<LandingFields>()
        .Number("height_metres", &LandingFields::heightMetres, {"高さ", "Height"}, Metres(2.0))
        .Number("facing_degrees", &LandingFields::facingDegrees, {"狙える角度（正面から）", "Aims only to its front, within"}, Degrees(60.0))
        .Choice("aim", &LandingFields::aim, {"狙い方", "Aim"},
                {{"target", AttackAim::Target, {"追っている相手", "Whom it is after"}}, {"turns", AttackAim::Turns, {"見える相手を順番に", "Those it sees, in turn"}}})
        .Integer("landings", &LandingFields::landings, {"当たる回数", "Landings"}, 1, {.min = 1.0, .max = static_cast<double>(kMaxLandings)})
        .List("moves", &LandingFields::moves, {"部位の動き", "Moves of parts"}, data::GroupElement({"動き", "Move"}, move), {.unique = "part"});
}
// The fields of a shape with landings, and what they must be together.
template <typename Fields>
Table<Fields> WithLandings(Table<Fields> table) {
    table.Part(&Fields::landing, LandingTable())
        .Rule("landings", {"何回も当てるときは、狙い方を「見える相手を順番に」にしてください", "Several landings go to those it sees, in turn"},
              [](const Fields& read, const data::NoTables&) {
                  return read.landing.landings.value_or(1) > 1 && read.landing.aim != AttackAim::Turns
                             ? std::optional<std::string>("several landings at one target (aim turns has one for each)")
                             : std::nullopt;
              })
        .Rule("moves", {"「何回目の攻撃か」が、当たる回数より多いです", "A move is of a landing it does not have"},
              [](const Fields& read, const data::NoTables&) -> std::optional<std::string> {
                  if (!read.landing.moves) return std::nullopt;
                  for (const MoveFields& move : *read.landing.moves) {
                      if (move.landing > read.landing.landings.value_or(1)) return "moves the part '" + move.part + "' for a landing it does not have";
                  }
                  return std::nullopt;
              });
    return table;
}

Table<BoltThrow> BoltTable() {
    const auto flies = Table<Flies>()
                           .Number("metres", &Flies::metres, {"飛ぶ距離", "Flies at most"}, Metres(12.0))
                           .Number("metres_per_second", &Flies::metresPerSecond, {"飛ぶ速さ", "Speed"}, {.range = {.above = 0.0}, .initial = 10.0, .unit = "m/s"})
                           .Number("radius_metres", &Flies::radiusMetres, {"球の半径", "Radius of the ball"}, Metres(0.2))
                           .Number("from_height_metres", &Flies::fromHeightMetres, {"出る高さ（足元から）", "Sets out above its feet"}, Metres(1.1));
    return Table<BoltThrow>()
        .Group("flies", &BoltThrow::flies, {"球の飛び方", "How the ball flies"}, flies)
        .Number("lock_seconds", &BoltThrow::lockSeconds, {"投げる何秒前に狙いを決めるか", "Its way is chosen before it throws"}, Seconds(0.3))
        .Number("lead", &BoltThrow::lead, {"相手の動きの先読み（0～1）", "Leads whom it aims at (0 to 1)"},
                {.range = {.min = 0.0, .max = 1.0}, .initial = 1.0, .refusal = "is not from 0 to 1"});
}

HitPart PartOf(const BodyParts& parts, const std::string& name, const std::string& at) {
    const HitPart part = parts.Named(name);
    if (part == HitPart::None) {
        throw data::FieldRefused(at, at + ": the character has no part '" + name + "'", data::Words{"この名前の部位はありません", "It has no part of this name"});
    }
    return part;
}

PartMove MoveOf(const MoveFields& read, const MeleeAttack& attack, const BodyParts& parts, const std::string& at) {
    // It would begin before the attack does, or be there after it.
    if (read.dropSeconds > attack.windupSeconds) {
        throw data::FieldRefused(at + ".drop_seconds", at + ".drop_seconds is longer than windup_seconds",
                                 data::Words{"予備動作より長くはできません", "It is longer than the wind-up"});
    }
    if (read.returnSeconds > attack.recoverySeconds) {
        throw data::FieldRefused(at + ".return_seconds", at + ".return_seconds is longer than recovery_seconds",
                                 data::Words{"攻撃後の硬直より長くはできません", "It is longer than the recovery"});
    }
    return {.part = PartOf(parts, read.part, at + ".part"),
            .landing = static_cast<std::uint8_t>(read.landing - 1),
            .offset = read.offset,
            .aboveMetres = read.aboveMetres,
            .dropSeconds = read.dropSeconds,
            .returnSeconds = read.returnSeconds};
}

void TakeShape(const ArcFields& read, const BodyParts&, const std::string&, MeleeAttack& attack) {
    attack.shape = AttackShape::Arc;
    attack.arcDegrees = read.degrees;
}
void TakeLandings(const LandingFields& read, const BodyParts& parts, const std::string& at, MeleeAttack& attack) {
    attack.heightMetres = read.heightMetres;
    attack.facingDegrees = read.facingDegrees;
    attack.aim = read.aim.value_or(AttackAim::Target);
    attack.landings = static_cast<std::uint8_t>(read.landings.value_or(1));
    if (!read.moves) return;
    for (std::size_t i = 0; i < read.moves->size(); ++i) {
        attack.moves.push_back(MoveOf((*read.moves)[i], attack, parts, at + ".moves[" + std::to_string(i) + "]"));
    }
}
void TakeShape(const CircleFields& read, const BodyParts& parts, const std::string& at, MeleeAttack& attack) {
    attack.shape = AttackShape::Circle;
    attack.radiusMetres = read.radiusMetres;
    TakeLandings(read.landing, parts, at, attack);
}
void TakeShape(const BoxFields& read, const BodyParts& parts, const std::string& at, MeleeAttack& attack) {
    attack.shape = AttackShape::Box;
    attack.widthMetres = read.widthMetres;
    TakeLandings(read.landing, parts, at, attack);
}
void TakeShape(const BoltThrow& read, const BodyParts&, const std::string& at, MeleeAttack& attack) {
    // Its way would be chosen before the attack begins.
    if (read.lockSeconds >= attack.windupSeconds) {
        throw data::FieldRefused(at + ".lock_seconds", at + ".lock_seconds is not shorter than windup_seconds",
                                 data::Words{"予備動作より短くしてください", "It is not shorter than the wind-up"});
    }
    attack.shape = AttackShape::Bolt;
    attack.bolt = read;
}

} // namespace

data::FieldTable<AttackFields, data::NoTables> AttackTable() {
    const auto exposes = Table<ExposureFields>()
                             .Text("part", &ExposureFields::part, {"部位", "Part"}, APart())
                             .Number("seconds", &ExposureFields::seconds, {"時間", "For"}, Seconds(0.5));
    auto table =
        Table<AttackFields>()
            .Text("name", &AttackFields::name, {"名前", "Name"}, {.notEmpty = true, .initial = "attack_1"})
            .Number("damage", &AttackFields::damage, {"ダメージ", "Damage"},
                    {.range = {.min = 0.0, .max = data::kMostUnsigned32 / 1000.0}, .initial = 10.0,
                     .refusal = "is not a whole number of milli-points from 0 to 2^32 - 1", .decimals = 3})
            .Number("reach_metres", &AttackFields::reachMetres, {"届く距離", "Reach"}, Metres(1.0))
            .Number("windup_seconds", &AttackFields::windupSeconds, {"予備動作", "Wind-up"}, Seconds(0.8))
            .Number("recovery_seconds", &AttackFields::recoverySeconds, {"攻撃後の硬直", "Recovery"}, Seconds(0.6))
            .Number("cooldown_seconds", &AttackFields::cooldownSeconds, {"次に使えるまで", "Until it may again"}, Seconds(2.0))
            .Group("exposes", &AttackFields::exposes, {"弱点を出す", "Exposes a part"}, exposes);
    AddGives(table, &AttackFields::gives);
    table.Group("begins", &AttackFields::begins, {"始まる音", "Sound as it begins"}, CueTable())
        .Group("strikes", &AttackFields::strikes, {"当たる音", "Sound as it strikes"}, CueTable())
        .Group("covers", &AttackFields::covers, {"弱点が閉じる音", "Sound as the part is covered again"}, CueTable())
        .Case("arc_degrees", &AttackFields::shape, {"扇形", "Arc"},
              Table<ArcFields>().Number("arc_degrees", &ArcFields::degrees, {"当たる角度", "Angle"}, Degrees(60.0)))
        .Case("radius_metres", &AttackFields::shape, {"円", "Circle"},
              WithLandings(Table<CircleFields>().Number("radius_metres", &CircleFields::radiusMetres, {"半径", "Radius"}, Metres(1.5))))
        .Case("width_metres", &AttackFields::shape, {"まっすぐ", "Straight"},
              WithLandings(Table<BoxFields>().Number("width_metres", &BoxFields::widthMetres, {"幅", "Width"}, Metres(1.5))))
        .Case("flies", &AttackFields::shape, {"球を投げる", "Bolt"}, BoltTable())
        .Rule("exposes", {"弱点を出す時間は、攻撃後の硬直より長くできません", "The part is out for longer than the recovery"},
              [](const AttackFields& read, const data::NoTables&) {
                  return read.exposes && read.exposes->seconds > read.recoverySeconds
                             ? std::optional<std::string>("exposes a part for longer than recovery_seconds")
                             : std::nullopt;
              })
        .Rule("covers", {"弱点を出さない攻撃では鳴りません", "It exposes no part, so it would never sound"},
              [](const AttackFields& read, const data::NoTables&) {
                  return read.covers && !read.exposes ? std::optional<std::string>("covers is of an attack that exposes nothing") : std::nullopt;
              });
    return table;
}

std::vector<MeleeAttack> MeleeAttacksOf(const std::vector<AttackFields>& read, const BodyParts& parts) {
    std::vector<MeleeAttack> attacks;
    for (const AttackFields& each : read) {
        const std::string at = "attacks[" + std::to_string(attacks.size()) + "]";
        MeleeAttack attack{.name = each.name,
                           .damage = each.damage,
                           .reachMetres = each.reachMetres,
                           .windupSeconds = each.windupSeconds,
                           .recoverySeconds = each.recoverySeconds,
                           .cooldownSeconds = each.cooldownSeconds};
        std::visit([&](const auto& shape) { TakeShape(shape, parts, at, attack); }, each.shape);
        // (No rule of the table's: those are of what every shape has, read before its own.)
        if (each.exposes && attack.bolt) {
            throw data::FieldRefused(at + ".exposes", at + ".exposes goes with arc_degrees, radius_metres and width_metres, not with flies",
                                     data::Words{"球を投げる攻撃では、弱点を出せません", "One that throws a ball exposes no part"});
        }
        if (each.exposes) attack.exposes = Exposure{PartOf(parts, each.exposes->part, at + ".exposes.part"), each.exposes->seconds};
        attack.gives = GivenOf(each.gives);
        attacks.push_back(std::move(attack));
    }
    return attacks;
}

} // namespace object_fps_pvp::sim
