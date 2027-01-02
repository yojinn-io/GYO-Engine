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
    return {.range = {.min = 0.001, .max = data::kMostUnsigned32 / 1000.0}, .initial = initial, .unit = "HP",
            .refusal = "is not a whole number of milli-points from 1 to 2^32 - 1", .decimals = 3};
}
data::FieldRange AnyCount() { return {.min = 0.0, .max = data::kMostUnsigned32}; }

Table<BodyFields> BodyTable() {
    return Table<BodyFields>()
        .Number("height", &BodyFields::height, {"身長", "Height"}, Above0(1.8, "m"))
        .Help({"当たり判定は、これだけでは変わりません", "Its hit shapes do not change with it"})
        .Number("radius", &BodyFields::radius, {"半径", "Radius"}, Above0(0.25, "m"))
        .Help({"壁や仲間にぶつかる太さです", "How near it comes to a wall or to another"})
        .Number("eye_height", &BodyFields::eyeHeight, {"目の高さ", "Eye height"}, Above0(1.6, "m"))
        .Help({"ここから相手を見ます", "It sees from here"})
        .Number("crouch_height", &BodyFields::crouchHeight, {"しゃがんだ高さ", "Height crouched"}, Above0(1.2, "m"))
        .Help({"しゃがむのは、いまはプレイヤーだけです。目の高さも書いてください", "Only the players' character crouches so far; with its eye height"})
        .Number("crouch_eye_height", &BodyFields::crouchEyeHeight, {"しゃがんだ目の高さ", "Eye height crouched"}, Above0(1.0, "m"))
        .Help({"しゃがむのは、いまはプレイヤーだけです", "Only the players' character crouches so far"})
        .Number("crouch_walk_eye_height", &BodyFields::crouchWalkEyeHeight, {"しゃがんで歩く目の高さ", "Eye height walking crouched"}, Above0(1.05, "m"))
        .Help({"しゃがむのは、いまはプレイヤーだけです。未入力なら、しゃがんで止まっているときと同じです", "Only the players' character crouches so far. If empty, as it is still"})
        // It would crouch with the eyes of one who stands, or the other way about.
        .Rule("crouch_eye_height", {"しゃがんだ高さを書くなら、目の高さも必要です", "With a height crouched it needs an eye height crouched"},
              [](const BodyFields& read, const data::NoTables&) {
                  return read.crouchHeight && !read.crouchEyeHeight ? std::optional<std::string>("missing member crouch_eye_height") : std::nullopt;
              })
        .Rule("crouch_height", {"しゃがんだ目の高さを書くなら、しゃがんだ高さも必要です", "With an eye height crouched it needs a height crouched"},
              [](const BodyFields& read, const data::NoTables&) {
                  return !read.crouchHeight && (read.crouchEyeHeight || read.crouchWalkEyeHeight) ? std::optional<std::string>("missing member crouch_height") : std::nullopt;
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
        // Not held to the crouched body's top: that one is what it collides with, and stays as low while it walks.
        .Rule("crouch_walk_eye_height", {"しゃがんだ目の高さから、立っているときの目の高さまでにしてください", "From the eye height crouched to the one standing"},
              [](const BodyFields& read, const data::NoTables&) {
                  return read.crouchWalkEyeHeight && (*read.crouchWalkEyeHeight < *read.crouchEyeHeight || *read.crouchWalkEyeHeight > read.eyeHeight)
                             ? std::optional<std::string>("the crouched walk's eye is not between the crouched one and the standing one")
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
        .Help({"いまは「歩く」だけです", "Only walking so far"})
        .Number("movement_speed", &MovementFields::movementSpeed, {"歩く速さ", "Walking speed"}, Above0(2.5, "m/s"))
        .Help({"行動が「倍」で速めたり遅くしたりします", "Its behaviour goes at so many times this"})
        .Number("crouch_speed_scale", &MovementFields::crouchSpeedScale, {"しゃがみの速さ", "Speed crouched"},
                {.range = {.max = 1.0, .above = 0.0}, .initial = 0.5, .unit = "×", .refusal = "is not above 0 and at most 1"})
        .Help({"歩く速さの何倍か。しゃがむのは、いまはプレイヤーだけです", "Times the walking speed. Only the players' character crouches so far"})
        .Number("jump_speed", &MovementFields::jumpSpeed, {"ジャンプの速さ", "Jump speed"}, Above0(4.6, "m/s"))
        .Help({"跳び上がるときの速さ。跳ぶのは、いまはプレイヤーだけです", "How fast it leaves the ground. Only the players' character jumps so far"})
        // Only shown: nothing would come of changing it.
        .Raw("sprint_speed_scale", &MovementFields::sprintSpeedScale, {"ダッシュの速さ", "Sprinting speed"},
             [](const Json::Value& value, const std::string& at, const data::NoTables&) {
                 return data::ReadFloatField({.max = 3.0, .above = 0.0}, "is not above 0 and at most 3", value, at);
             })
        .Help({"歩く速さの何倍か。まだどこにも使われていないので、変えられません", "Times the walking speed. Nothing uses it yet, so it is not changed here"})
        .Number("step_height", &MovementFields::stepHeight, {"上れる段差", "Climbs a step of"}, Above0(0.5, "m"))
        .Help({"未入力なら、段差を上れません。段より少し大きくします（0.25 m の階段なら 0.26）", "If empty, it climbs none. A little more than the step: 0.26 for stairs of 0.25 m"})
        .Number("turn_degrees_per_second", &MovementFields::turnDegreesPerSecond, {"向きを変える速さ", "Turning speed"}, Above0(240.0, "°/s"))
        .Help({"動くモンスターには必要です。プレイヤーには使えません", "A monster that moves needs it. Not for the players' character"});
}

Table<HealthFields> HealthTable() {
    const auto part = Table<PartFields>()
                          .Text("name", &PartFields::name, {"名前", "Name"}, {.notEmpty = true, .maxBytes = kMaxPartNameBytes, .initial = "body"})
                          .Help({"攻撃や「立ちふさがる部位」が、この名前で部位を指します", "Attacks and the part that stands in the way name it by this"})
                          .Integer("permille", &PartFields::permille, {"ダメージの倍率（千分率）", "Damage taken (thousandths)"}, 1000, AnyCount())
                          .Help({"1000 でそのまま、2000 で 2 倍", "1000 takes the damage as it is, 2000 twice"})
                          .Integer("rank", &PartFields::rank, {"優先順位", "Rank"}, 0, AnyCount())
                          .Help({"同じ距離で二つに当たったとき、大きい方に当たります。未入力なら 0", "Of two hit at one distance the higher counts. If empty, 0"})
                          .Boolean("blocks", &PartFields::blocks, {"弾を止める", "Stops a shot"}, true)
                          .Help({"いいえなら、弾は後ろの部位に先に当たります。未入力なら、はい", "If no, what is behind it is hit first. If empty, yes"})
                          .Boolean("critical", &PartFields::critical, {"急所", "Critical"}, true)
                          .Help({"撃った人に、急所に当たった印が出ます。未入力なら、いいえ", "Who shot it sees a critical hit. If empty, no"})
                          .Number("maximum_hp", &PartFields::maximumHp, {"部位の体力", "HP of its own"}, Hp(50.0))
                          .Help({"全体の体力とは別に減ります。未入力なら、部位の体力はありません", "Lost besides its whole HP. If empty, it has none of its own"})
                          .Boolean("lethal", &PartFields::lethal, {"なくなると倒れる", "Dies without it"}, true)
                          .Help({"部位の体力がなくなると、全体の体力が残っていても倒れます。未入力なら、いいえ", "With this part's HP gone it dies, whatever HP it has left. If empty, no"})
                          .Color("color", &PartFields::color, {"色", "Color"}, {0.5, 0.5, 0.5})
                          .Help({"モデルのないキャラクターだけ。箱をこの色で描きます", "For a character without a model: its boxes are drawn in it"})
                          .Rule("lethal", {"「部位の体力」が必要です", "It needs HP of its own"}, [](const PartFields& read, const data::NoTables&) {
                              return read.lethal.value_or(false) && !read.maximumHp ? std::optional<std::string>("lethal without a maximum_hp of its own")
                                                                                   : std::nullopt;
                          });
    return Table<HealthFields>()
        .Number("maximum_hp", &HealthFields::maximumHp, {"最大体力", "Most HP"}, Hp(100.0))
        .Help({"なくなると倒れます", "It dies without any"})
        .List("parts", &HealthFields::parts, {"部位", "Parts"}, data::GroupElement({"部位", "Part"}, part),
              {.min = 1, .max = kMaxBodyParts, .refusal = "does not have 1 to " + std::to_string(kMaxBodyParts) + " parts", .unique = "name"})
        .Help({"撃たれたときに分かれる場所です。追加・削除・名前の変更は、当たり判定も一緒に直す必要があります",
               "Where a shot may meet it. To add, remove or rename one, its hit shapes must change too"});
}

Table<MoodFields> MoodTable() {
    const auto enter = Table<EnterFields>()
                           .Part(&EnterFields::cue, CueTable())
                           .Number("quiet_seconds", &EnterFields::quietSeconds, {"もう一度鳴くまで", "Quiet for"}, Seconds(10.0))
                           .Help({"この時間のうちに入り直しても、鳴きません。未入力なら、毎回鳴きます", "Not heard again within this. If empty, each time"});
    const auto again = Table<AgainFields>()
                           .Part(&AgainFields::cue, CueTable())
                           .Number("seconds", &AgainFields::seconds, {"間隔（最短）", "Every, at least"}, Seconds(2.0))
                           .Help({"鳴いてから次に鳴くまで", "From one to the next"})
                           .Number("to_seconds", &AgainFields::toSeconds, {"間隔（最長）", "Every, at most"}, Seconds(3.0))
                           .Help({"最短との間で、毎回変わります。未入力なら、いつも同じ間隔です", "Another each time, between the least and this. If empty, always the same"})
                           .Rule("to_seconds", {"最長は、最短より短くできません", "The most is under the least"}, [](const AgainFields& read, const data::NoTables&) {
                               return read.toSeconds && *read.toSeconds < read.seconds ? std::optional<std::string>("to_seconds is under its seconds")
                                                                                       : std::nullopt;
                           });
    return Table<MoodFields>()
        .Text("name", &MoodFields::name, {"名前", "Name"}, {.notEmpty = true, .initial = "calm"})
        .Help({"行動が、この名前で気分を切り替えます", "Its behaviour goes to it by this name"})
        .Group("enter", &MoodFields::enter, {"入ったときの声", "As it comes to it"}, enter)
        .Help({"この気分になったときに一回鳴きます。未入力なら、鳴きません", "Heard once as it comes to it. If empty, nothing"})
        .Group("again", &MoodFields::again, {"くり返す声", "While it is in it"}, again)
        .Help({"この気分のあいだ、くり返し鳴きます。未入力なら、鳴きません", "Heard again and again while it is in it. If empty, nothing"});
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
                           .Number("stride_metres", &FootstepFields::strideMetres, {"一歩の長さ", "Stride"}, Above0(1.1, "m"))
                           .Help({"これだけ歩くたびに一回鳴ります", "Heard once for each of these it walks"}))
                .Help({"未入力なら、鳴りません", "If empty, none"})
                .Group("falls", &SoundFields::falls, {"倒れたときの声", "As it is dead"}, CueTable())
                .Help({"未入力なら、鳴りません", "If empty, none"});
        return Table<CharacterFile>()
            .Version(21)
            .Id("id", &CharacterFile::id, {"ID", "Id"}, kMaxItemIdBytes)
            .Help({"モンスターの設定が、これでキャラクターを指します", "Monsters name the character by it"})
            .Line("name", &CharacterFile::name, {"名前", "Name"}, line("character.{id}.name"))
            .Help({"体力を画面の上に出すキャラクターには必要です", "Needed when its health shows on the screen"})
            .Raw("hitbox", &CharacterFile::hitbox, {"当たり判定", "Hit shapes"}, path)
            .Help({"弾が当たる形のファイル。まだここでは変えられません", "The file of the shapes a shot meets. Not changed here yet"})
            .Raw("model_asset_id", &CharacterFile::model, {"モデル", "Model"}, rigs)
            .Help({"まだここでは変えられません", "Not changed here yet"})
            .Raw("animation_profile_asset_id", &CharacterFile::animationProfile, {"アニメーションの設定", "Animation profile"}, rigs)
            .Help({"まだここでは変えられません", "Not changed here yet"})
            .Raw("bone_masks_asset_id", &CharacterFile::boneMasks, {"ボーンの範囲", "Bone masks"}, rigs)
            .Help({"まだここでは変えられません", "Not changed here yet"})
            .Group("body", &CharacterFile::body, {"体の大きさ", "Body"}, BodyTable())
            .Help({"歩くときの大きさと、目の高さです", "How large it is where it walks, and where its eyes are"})
            .Group("movement", &CharacterFile::movement, {"移動", "Movement"}, MovementTable())
            .Help({"未入力なら、動きません", "If empty, it does not move"})
            .Group("health", &CharacterFile::health, {"体力", "Health"}, HealthTable())
            .Help({"体力と、撃たれる部位です", "Its HP, and the parts a shot meets"})
            .FileReference("default_weapon", &CharacterFile::defaultWeapon, {"素手の武器", "Weapon of an empty hand"}, WeaponFiles())
            .Help({"プレイヤーが手に何も持っていないときの武器。プレイヤーには必要です。モンスターは使いません", "What the players' character fights with when its hand is empty; it needs one. A monster does not use it"})
            .Raw("equipment_slots", &CharacterFile::equipmentSlots, {"身につける枠", "Equipment slots"}, slots)
            .Help({"まだここでは変えられません", "Not changed here yet"})
            .List("attacks", &CharacterFile::attacks, {"攻撃", "Attacks"}, data::GroupElement({"攻撃", "Attack"}, AttackTable()),
                  {.min = 1, .max = kMaxAttacks, .refusal = "does not have 1 to " + std::to_string(kMaxAttacks) + " attacks", .unique = "name"})
            .Help({"モンスターだけ。いつ使うかは、行動が決めます", "For a monster. Its behaviour says when it uses which"})
            .List("moods", &CharacterFile::moods, {"気分と声", "Moods and voices"}, data::GroupElement({"気分", "Mood"}, MoodTable()),
                  {.min = 1, .max = kMaxMoods, .refusal = "does not have 1 to " + std::to_string(kMaxMoods) + " names", .unique = "name"})
            .Help({"モンスターだけ。いつどれになるかは、行動が決めます", "For a monster. Its behaviour says when it is in which"})
            .Group("sounds", &CharacterFile::sounds, {"足音・倒れたとき", "Steps and falling"}, sounds)
            .Help({"モンスターだけ", "For a monster"})
            .Number("remains_seconds", &CharacterFile::remainsSeconds, {"倒れた体が残る時間", "The dead body stays"},
                    {.range = {.min = kLeastRemainsSeconds}, .initial = 3.0, .unit = "s", .refusal = "is under 0.5"})
            .Help({"モンスターには必要です。プレイヤーには使えません", "A monster needs it. Not for the players' character"})
            .Integer("corpse_slots", &CharacterFile::corpseSlots, {"死体の枠", "Slots of the corpse"}, 6,
                     {.min = 1.0, .max = static_cast<double>(kMaxNumberedSlots)}, "is not 1 to " + std::to_string(kMaxNumberedSlots))
            .Help({"落とす物を死体に入れるモンスターに。未入力なら、死体には何も入りません", "For a monster that leaves things in its corpse. If empty, nothing goes into it"})
            .Line("corpse_name", &CharacterFile::corpseName, {"死体の名前", "Name of the corpse"}, line("character.{id}.corpse_name"))
            .Help({"死体を調べられるキャラクターには必要です", "Needed when its corpse can be searched"})
            .Text("solid_part", &CharacterFile::solidPart, {"立ちふさがる部位", "Part that stands in the way"},
                  {.notEmpty = true, .maxBytes = kMaxPartNameBytes, .initial = "body"})
            .Help({"この部位が道をふさぎます。動かない、モデルのないキャラクターだけ", "This part stands in the way. For a character that does not move and has no model"})
            .Choice("health_bar", &CharacterFile::healthOnScreen, {"体力の表示", "Health shows"},
                    {{"overhead", false, {"頭の上", "Over its head"}}, {"screen", true, {"画面の上", "On the screen"}}})
            .Help({"モンスターだけ。未入力なら、頭の上", "For a monster. If empty, over its head"});
    }();
    return table;
}

} // namespace

data::ContentList CharacterFiles() { return {"characters", {"キャラクター", "Characters"}, data::ListedFiles{"characters/characters.json", "characters"}}; }

data::RecordNote CharacterRecord() {
    return {.files = CharacterFiles(),
            .added = data::RecordNote::New{.file = "characters/{id}/character.json", .type = "text", .id = "object_fps_pvp.{id}.character"},
            .id = "id",
            .title = "name",
            .fields = FileTable().Notes()};
}

CharacterFile ReadCharacterFile(const std::string_view text) {
    const auto document = data::ParseDocument(text);
    return FileTable().Read(data::AsObject(document.Root(), "the character"), {}, "the character");
}

BodySize BodyOf(const BodyFields& read) {
    // One that does not crouch is as tall crouched.
    const float crouchEyeHeight = read.crouchEyeHeight.value_or(read.eyeHeight);
    return {.height = read.height,
            .radius = read.radius,
            .eyeHeight = read.eyeHeight,
            .crouchHeight = read.crouchHeight.value_or(read.height),
            .crouchEyeHeight = crouchEyeHeight,
            .crouchWalkEyeHeight = read.crouchWalkEyeHeight.value_or(crouchEyeHeight)};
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
