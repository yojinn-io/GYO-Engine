#include "sim/CharacterFile.hpp"

#include "object_fps_pvp/sim/Moods.hpp"

#include "data/JsonFields.hpp"
#include "sim/EquipmentSlotsJson.hpp"
#include "sim/Records.hpp"

namespace object_fps_pvp::sim {

namespace {

namespace Json = GYO::Engine::Json;

template <typename Fields>
using Table = data::FieldTable<Fields, data::NoTables>;

// How soon a dead body may be gone: a Client marks a kill by the dead one's state, which it must have seen
// (monster-body declaration 4.4).
constexpr double kLeastRemainsSeconds = 0.5;

data::NumberSpec Seconds(const double initial) {
    return {.range = {.above = 0.0}, .initial = initial, .unit = "s", .refusal = "is not a finite positive number"};
}
data::NumberSpec Above0(const std::optional<double> initial, std::string unit) {
    return {.range = {.above = 0.0}, .initial = initial, .unit = std::move(unit)};
}
// HP, in points: at most three decimals, so whole milli-points.
data::NumberSpec Hp(const double initial) {
    return {.range = {.min = 0.001, .max = data::kMostUnsigned32 / 1000.0}, .initial = initial,
            .refusal = "is not a whole number of milli-points from 1 to 2^32 - 1", .decimals = 3};
}
data::FieldRange AnyCount() { return {.min = 0.0, .max = data::kMostUnsigned32}; }

Table<BodyFields> BodyTable() {
    return Table<BodyFields>()
        .Number("height", &BodyFields::height, {"身長", "Height"}, Above0(1.8, "m"))
        .Number("radius", &BodyFields::radius, {"半径", "Radius"}, Above0(0.25, "m"))
        .Number("eye_height", &BodyFields::eyeHeight, {"目の高さ", "Eye height"}, Above0(1.6, "m"))
        .Number("crouch_height", &BodyFields::crouchHeight, {"しゃがんだ高さ", "Height crouched"}, Above0(1.2, "m"))
        .Number("crouch_eye_height", &BodyFields::crouchEyeHeight, {"しゃがんだ目の高さ", "Eye height crouched"}, Above0(1.0, "m"))
        // It would crouch with the eyes of one who stands, or the other way about.
        .Rule("crouch_eye_height", {"しゃがんだ高さを書くなら、目の高さも必要です", "With a height crouched it needs an eye height crouched"},
              [](const BodyFields& read, const data::NoTables&) {
                  return read.crouchHeight && !read.crouchEyeHeight ? std::optional<std::string>("missing member crouch_eye_height") : std::nullopt;
              })
        .Rule("crouch_height", {"しゃがんだ目の高さを書くなら、しゃがんだ高さも必要です", "With an eye height crouched it needs a height crouched"},
              [](const BodyFields& read, const data::NoTables&) {
                  return !read.crouchHeight && read.crouchEyeHeight ? std::optional<std::string>("missing member crouch_height") : std::nullopt;
              })
        .Rule("eye_height", {"目が体より上にあります", "The eye is above the top of the body"},
              [](const BodyFields& read, const data::NoTables&) {
                  return read.eyeHeight > read.height ? std::optional<std::string>("an eye is above the top of its body") : std::nullopt;
              })
        .Rule("crouch_eye_height", {"しゃがんだ目が、しゃがんだ体より上にあります", "Crouched, the eye is above the top of the body"},
              [](const BodyFields& read, const data::NoTables&) {
                  return read.crouchHeight && *read.crouchEyeHeight > *read.crouchHeight ? std::optional<std::string>("an eye is above the top of its body")
                                                                                         : std::nullopt;
              })
        .Rule("crouch_height", {"しゃがんだ高さは、身長より低くしてください", "Crouched, it is not shorter"},
              [](const BodyFields& read, const data::NoTables&) {
                  return read.crouchHeight && !(*read.crouchHeight < read.height)
                             ? std::optional<std::string>("the crouched body is not shorter than the standing one")
                             : std::nullopt;
              })
        // Its shape is a capsule.
        .Rule("radius", {"体の高さが、半径の 2 倍より低いです", "The body is shorter than twice its radius"},
              [](const BodyFields& read, const data::NoTables&) {
                  return read.crouchHeight.value_or(read.height) < 2 * read.radius ? std::optional<std::string>("a body is shorter than its two caps") : std::nullopt;
              });
}

Table<MovementFields> MovementTable() {
    return Table<MovementFields>()
        .Choice("mode", &MovementFields::mode, {"動き方", "Moves by"}, {{"walk", MovementMode::Walk, {"歩く", "Walking"}}})
        .Number("movement_speed", &MovementFields::movementSpeed, {"歩く速さ", "Walking speed"}, Above0(2.5, "m/s"))
        .Number("crouch_speed_scale", &MovementFields::crouchSpeedScale, {"しゃがみの速さ（倍）", "Speed crouched (times)"},
                {.range = {.max = 1.0, .above = 0.0}, .initial = 0.5, .refusal = "is not above 0 and at most 1"})
        .Number("jump_speed", &MovementFields::jumpSpeed, {"ジャンプの速さ", "Jump speed"}, Above0(4.6, "m/s"))
        .Number("sprint_speed_scale", &MovementFields::sprintSpeedScale, {"ダッシュの速さ（倍）", "Sprinting speed (times)"},
                {.range = {.max = 3.0, .above = 0.0}, .initial = 1.0, .refusal = "is not above 0 and at most 3"})
        .Number("step_height", &MovementFields::stepHeight, {"上れる段差", "Climbs a step of"}, Above0(0.5, "m"))
        .Number("turn_degrees_per_second", &MovementFields::turnDegreesPerSecond, {"向きを変える速さ", "Turning speed"}, Above0(240.0, "°/s"));
}

Table<HealthFields> HealthTable() {
    const auto part = Table<PartFields>()
                          .Text("name", &PartFields::name, {"名前", "Name"}, {.notEmpty = true, .maxBytes = kMaxPartNameBytes, .initial = "body"})
                          .Integer("permille", &PartFields::permille, {"ダメージの倍率（千分率）", "Damage taken (thousandths)"}, 1000, AnyCount())
                          .Integer("rank", &PartFields::rank, {"優先順位", "Rank"}, 0, AnyCount())
                          .Boolean("blocks", &PartFields::blocks, {"弾を止める", "Stops a shot"}, true)
                          .Boolean("critical", &PartFields::critical, {"急所", "Critical"}, true)
                          .Number("maximum_hp", &PartFields::maximumHp, {"部位の体力", "HP of its own"}, Hp(50.0))
                          .Boolean("lethal", &PartFields::lethal, {"なくなると倒れる", "Dies without it"}, true)
                          .Color("color", &PartFields::color, {"色", "Color"}, {0.5, 0.5, 0.5})
                          .Rule("lethal", {"「部位の体力」が必要です", "It needs HP of its own"}, [](const PartFields& read, const data::NoTables&) {
                              return read.lethal.value_or(false) && !read.maximumHp ? std::optional<std::string>("lethal without a maximum_hp of its own")
                                                                                   : std::nullopt;
                          });
    return Table<HealthFields>()
        .Number("maximum_hp", &HealthFields::maximumHp, {"最大体力", "Most HP"}, Hp(100.0))
        .List("parts", &HealthFields::parts, {"部位", "Parts"}, data::GroupElement({"部位", "Part"}, part),
              {.min = 1, .max = kMaxBodyParts, .refusal = "does not have 1 to " + std::to_string(kMaxBodyParts) + " parts", .unique = "name"});
}

Table<MoodFields> MoodTable() {
    const auto enter = Table<EnterFields>()
                           .Part(&EnterFields::cue, CueTable())
                           .Number("quiet_seconds", &EnterFields::quietSeconds, {"もう一度鳴くまで", "Quiet for"}, Seconds(10.0));
    const auto again = Table<AgainFields>()
                           .Part(&AgainFields::cue, CueTable())
                           .Number("seconds", &AgainFields::seconds, {"間隔（最短）", "Every, at least"}, Seconds(2.0))
                           .Number("to_seconds", &AgainFields::toSeconds, {"間隔（最長）", "Every, at most"}, Seconds(3.0))
                           .Rule("to_seconds", {"最長は、最短より短くできません", "The most is under the least"}, [](const AgainFields& read, const data::NoTables&) {
                               return read.toSeconds && *read.toSeconds < read.seconds ? std::optional<std::string>("to_seconds is under its seconds")
                                                                                       : std::nullopt;
                           });
    return Table<MoodFields>()
        .Text("name", &MoodFields::name, {"名前", "Name"}, {.notEmpty = true, .initial = "calm"})
        .Group("enter", &MoodFields::enter, {"入ったときの声", "As it comes to it"}, enter)
        .Group("again", &MoodFields::again, {"くり返す声", "While it is in it"}, again);
}

const Table<CharacterFile>& FileTable() {
    static const Table<CharacterFile> table = [] {
        const auto rigs = [](const Json::Value&, const std::string&, const data::NoTables&) { return OfTheRig{}; };
        const auto path = [](const Json::Value& value, const std::string& at, const data::NoTables&) { return data::ContentPath(value, at); };
        const auto slots = [](const Json::Value& value, const std::string& at, const data::NoTables&) { return ReadEquipmentSlots(value, at); };
        const auto line = [](std::string id) { return data::LineSpec{.line = std::move(id), .maxBytes = kMaxItemNameBytes, .lineMaxBytes = kMaxLineBytes}; };
        const auto sounds =
            Table<SoundFields>()
                .Group("footsteps", &SoundFields::footsteps, {"足音", "Footsteps"},
                       Table<FootstepFields>()
                           .Part(&FootstepFields::cue, CueTable())
                           .Number("stride_metres", &FootstepFields::strideMetres, {"一歩の長さ", "Stride"}, Above0(1.1, "m")))
                .Group("falls", &SoundFields::falls, {"倒れたときの声", "As it is dead"}, CueTable());
        return Table<CharacterFile>()
            .Version(18)
            .Id("id", &CharacterFile::id, {"ID", "Id"}, kMaxItemIdBytes)
            .Line("name", &CharacterFile::name, {"名前", "Name"}, line("character.{id}.name"))
            .Raw("hitbox", &CharacterFile::hitbox, {"当たり判定", "Hit shapes"}, path)
            .Raw("model_asset_id", &CharacterFile::model, {"モデル", "Model"}, rigs)
            .Raw("animation_profile_asset_id", &CharacterFile::animationProfile, {"アニメーションの設定", "Animation profile"}, rigs)
            .Raw("bone_masks_asset_id", &CharacterFile::boneMasks, {"ボーンの範囲", "Bone masks"}, rigs)
            .Raw("animation_binding", &CharacterFile::animationBinding, {"アニメーションの合わせ方", "Animation binding"}, rigs)
            .Group("body", &CharacterFile::body, {"体の大きさ", "Body"}, BodyTable())
            .Group("movement", &CharacterFile::movement, {"移動", "Movement"}, MovementTable())
            .Group("health", &CharacterFile::health, {"体力", "Health"}, HealthTable())
            .FileReference("default_weapon", &CharacterFile::defaultWeapon, {"素手の武器", "Weapon of an empty hand"}, WeaponFiles())
            .Raw("equipment_slots", &CharacterFile::equipmentSlots, {"身につける枠", "Equipment slots"}, slots)
            .List("attacks", &CharacterFile::attacks, {"攻撃", "Attacks"}, data::GroupElement({"攻撃", "Attack"}, AttackTable()),
                  {.min = 1, .max = kMaxAttacks, .refusal = "does not have 1 to " + std::to_string(kMaxAttacks) + " attacks", .unique = "name"})
            .List("moods", &CharacterFile::moods, {"気分と声", "Moods and voices"}, data::GroupElement({"気分", "Mood"}, MoodTable()),
                  {.min = 1, .max = kMaxMoods, .refusal = "does not have 1 to " + std::to_string(kMaxMoods) + " names", .unique = "name"})
            .Group("sounds", &CharacterFile::sounds, {"足音・倒れたとき", "Steps and falling"}, sounds)
            .Number("remains_seconds", &CharacterFile::remainsSeconds, {"倒れた体が残る時間", "The dead body stays"},
                    {.range = {.min = kLeastRemainsSeconds}, .initial = 3.0, .unit = "s", .refusal = "is under 0.5"})
            .Integer("corpse_slots", &CharacterFile::corpseSlots, {"死体の枠", "Slots of the corpse"}, 6,
                     {.min = 1.0, .max = static_cast<double>(kMaxNumberedSlots)}, "is not 1 to " + std::to_string(kMaxNumberedSlots))
            .Line("corpse_name", &CharacterFile::corpseName, {"死体の名前", "Name of the corpse"}, line("character.{id}.corpse_name"))
            .Text("solid_part", &CharacterFile::solidPart, {"立ちふさがる部位", "Part that stands in the way"},
                  {.notEmpty = true, .maxBytes = kMaxPartNameBytes, .initial = "body"})
            .Choice("health_bar", &CharacterFile::healthOnScreen, {"体力の表示", "Health shows"},
                    {{"overhead", false, {"頭の上", "Over its head"}}, {"screen", true, {"画面の上", "On the screen"}}});
    }();
    return table;
}

} // namespace

CharacterFile ReadCharacterFile(const std::string_view text) {
    const auto document = data::ParseDocument(text);
    return FileTable().Read(data::AsObject(document.Root(), "the character"), {}, "the character");
}

BodySize BodyOf(const BodyFields& read) {
    // One that does not crouch is as tall crouched.
    return {.height = read.height,
            .radius = read.radius,
            .eyeHeight = read.eyeHeight,
            .crouchHeight = read.crouchHeight.value_or(read.height),
            .crouchEyeHeight = read.crouchEyeHeight.value_or(read.eyeHeight)};
}

MovementAbility AbilityOf(const MovementFields& read) {
    const MovementAbility none;
    return {.movementSpeed = read.movementSpeed,
            .crouchSpeedScale = read.crouchSpeedScale.value_or(none.crouchSpeedScale),
            .jumpSpeed = read.jumpSpeed.value_or(none.jumpSpeed),
            .sprintSpeedScale = read.sprintSpeedScale.value_or(none.sprintSpeedScale),
            .stepHeight = read.stepHeight.value_or(none.stepHeight),
            .turnDegreesPerSecond = read.turnDegreesPerSecond.value_or(none.turnDegreesPerSecond)};
}

BodyParts PartsOf(const std::vector<PartFields>& read) {
    BodyParts parts;
    for (const PartFields& each : read) {
        const BodyPart plain;
        parts.list.push_back({.name = each.name,
                              .permille = each.permille,
                              .rank = each.rank.value_or(plain.rank),
                              .blocks = each.blocks.value_or(plain.blocks),
                              .critical = each.critical.value_or(plain.critical),
                              .maximumHp = each.maximumHp,
                              .lethal = each.lethal.value_or(plain.lethal)});
    }
    return parts;
}

} // namespace object_fps_pvp::sim
