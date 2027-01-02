// audio/sfx.json: its fields, as the game reads them and as the editor is told of them.
#include "object_fps_pvp/present/SoundCues.hpp"

#include "data/AmbienceFields.hpp"
#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "present/Records.hpp"
#include "sim/Records.hpp"

#include <array>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace object_fps_pvp::present {

namespace {

using data::NoTables;
using data::Words;

template <typename Fields>
using Table = data::FieldTable<Fields, NoTables>;

// The names of the groups are the program's: how loud each is, the author's.
enum class Group : std::uint8_t { Effects };
constexpr const char* kEffects = "effects";

struct ShotFields final {
    float volume = 0.0F;
    std::optional<float> maximumDistance{};
};
struct ClipFields final {
    std::string clip;
    float volume = 0.0F;
    std::optional<float> maximumDistance{};
    std::optional<double> delaySeconds{};
    Group group = Group::Effects;
};
struct CueFields final {
    std::optional<ShotFields> localShot, remoteShot;
    std::optional<ClipFields> hitTaken, hitConfirmed, footstep, landing, doorOpen, doorClose, weaponHolster, weaponDraw, dryFire, playerDeath, itemPickup,
        useBegin, useEnd, effectBad;
};
struct GroupFields final {
    float effects = 0.0F;
};
struct FileFields final {
    std::optional<CueFields> cues;
    std::optional<GroupFields> groups;
    std::optional<SoundSettings::Spatial> spatial;
    std::optional<SoundSettings::Footsteps> footsteps;
    std::optional<SoundSettings::Ambience> ambience;
};

data::NumberSpec Volume(const double initial) {
    return {.range = {.min = 0.0, .max = 4.0}, .initial = initial, .unit = "×", .refusal = "is not in [0, 4]",
            .help = Words{"1 で元の音のまま、2 で 2 倍。4 倍まで。0 なら聞こえません", "1: as it was recorded, 2: twice that, 4 at most. 0: not heard"}};
}
data::NumberSpec Share(const double initial, Words help) {
    return {.range = {.min = 0.0, .max = 1.0}, .initial = initial, .unit = "×", .refusal = "is not in [0, 1]", .help = std::move(help)};
}
data::NumberSpec Metres(const double most, const std::optional<double> initial, Words help) {
    return {.range = {.min = 0.01, .max = most}, .initial = initial, .unit = "m", .refusal = "is not from 0.01 to " + std::to_string(static_cast<int>(most)),
            .help = std::move(help)};
}
data::NumberSpec HeardFrom() {
    return Metres(100000.0, 30.0, {"これより遠い人には聞こえません。未入力なら、どれだけ遠くても聞こえます。自分の足音や武器の音は、距離に関係なく聞こえます",
                                  "Nobody farther away hears it. If empty, it is heard however far away. Your own steps and gun are heard whatever it says"});
}

constexpr const char* kVolume = "volume";
constexpr const char* kMaximumDistance = "maximum_distance";
constexpr const char* kGroup = "group";

template <typename Fields>
Table<Fields>& AddLoudness(Table<Fields>& table, const bool isFromAPlace) {
    table.Number(kVolume, &Fields::volume, {"音量", "Volume"}, Volume(1.0));
    if (isFromAPlace) table.Number(kMaximumDistance, &Fields::maximumDistance, {"聞こえる距離", "Heard from"}, HeardFrom());
    return table;
}

Table<ShotFields> ShotTable(const bool isFromAPlace) {
    Table<ShotFields> table;
    return AddLoudness(table, isFromAPlace);
}
Table<ClipFields> ClipTable(const bool isFromAPlace) {
    Table<ClipFields> table;
    table
        .Reference("clip", &ClipFields::clip, {"音のファイル", "Sound"}, sim::SoundList(),
                   [](std::string id, const std::string& at, const NoTables&) {
                       if (id.empty()) throw std::runtime_error(at + " is empty");
                       return id;
                   })
        .Listen(kVolume, kGroup)
        .Help({"▶ で聞けます。下の音量に、組の大きさを掛けた大きさです。距離と壁は入りません",
               "▶ plays it at the volume below times its group's, without distance or walls"});
    AddLoudness(table, isFromAPlace)
        // Longer after what it tells, a sound tells nothing.
        .Number("delay_seconds", &ClipFields::delaySeconds, {"遅らせる時間", "Starts after"},
                {.range = {.min = 0.0, .max = 10.0}, .initial = 0.3, .unit = "s", .refusal = "is not in [0, 10]",
                 .help = Words{"これだけ遅れて鳴り始めます。同時に鳴る別の音と重ねないために使います。未入力なら、すぐ鳴ります",
                               "It starts this long after, so as not to be on top of another sound of the same moment. If empty, it starts at once"}})
        .Choice(kGroup, &ClipFields::group, {"音量の組", "Volume group"}, {{kEffects, Group::Effects, {"効果音", "Effects"}}})
        .Help({"音量に、この組の大きさ（下の「音量の組」）を掛けて鳴らします", "The volume is multiplied by how loud this group is (under Volume groups, below)"});
    return table;
}

// Each cue: where its fields are, and what the author is told of it.
template <typename Fields>
struct CueNote final {
    SoundCue cue;
    std::optional<Fields> CueFields::*fields;
    Words label;
    Words when;
    bool isFromAPlace = true; // heard from where it happens, or at the listener's own ears: then it has no distance
};
constexpr std::size_t kShotCues = 2;
constexpr std::size_t kClipCues = 14;
static_assert(kShotCues + kClipCues == SoundCueCount, "every cue is in one of the two lists");

const std::array<CueNote<ClipFields>, kClipCues>& ClipCues() {
    static const std::array<CueNote<ClipFields>, kClipCues> cues{{
        {SoundCue::HitTaken, &CueFields::hitTaken, {"弾が当たった（自分）", "You are hit"}, {"自分が撃たれたとき、耳元で鳴ります", "At your ears, as you are shot"}, false},
        {SoundCue::HitConfirmed, &CueFields::hitConfirmed, {"弾が当たった（相手）", "Another is hit"},
         {"自分の撃った弾が、ほかの人やモンスターに当たった場所で鳴ります。聞こえるのは撃った本人だけです", "Where your shot hits another player or a monster. Only whoever fired hears it"}},
        {SoundCue::Footstep, &CueFields::footstep, {"足音", "Footstep"},
         {"歩いている人の足元で、「一歩の長さ」ごとに鳴ります。しゃがんで歩くと鳴りません", "At the feet of whoever walks, once each step (Footsteps, below). Not of whoever is crouched"}},
        {SoundCue::Landing, &CueFields::landing, {"着地", "Landing"}, {"ジャンプや落下のあと、地面に着いたとき鳴ります", "As someone comes down from a jump or a fall"}},
        {SoundCue::DoorOpen, &CueFields::doorOpen, {"扉が開く", "Door opens"}, {"扉が開くとき、扉の場所で鳴ります", "At a door, as it opens"}},
        {SoundCue::DoorClose, &CueFields::doorClose, {"扉が閉まる", "Door closes"}, {"扉が閉まるとき、扉の場所で鳴ります", "At a door, as it closes"}},
        {SoundCue::WeaponHolster, &CueFields::weaponHolster, {"銃をしまう", "Gun put away"}, {"銃をしまうとき鳴ります", "As a gun is put away"}},
        {SoundCue::WeaponDraw, &CueFields::weaponDraw, {"銃を構える", "Gun taken out"}, {"銃を取り出すとき鳴ります", "As a gun is taken out"}},
        {SoundCue::DryFire, &CueFields::dryFire, {"弾切れ", "Out of ammunition"}, {"弾のない銃を撃とうとしたとき鳴ります", "As an empty gun is fired"}},
        {SoundCue::PlayerDeath, &CueFields::playerDeath, {"倒れた", "Someone dies"}, {"人が倒れたとき、その場所で鳴ります", "Where a player dies"}},
        {SoundCue::ItemPickup, &CueFields::itemPickup, {"拾った", "Picked up"}, {"物を拾ったとき鳴ります", "As something is picked up"}},
        {SoundCue::UseBegin, &CueFields::useBegin, {"使い始め", "Use begins"}, {"包帯などを使い始めたとき鳴ります", "As someone begins to use a bandage or the like"}},
        {SoundCue::UseEnd, &CueFields::useEnd, {"使い終わり", "Use is over"},
         {"最後まで使い終わったとき鳴ります。途中でやめると鳴りません", "As it is used up. Not when it is given up before"}},
        {SoundCue::EffectBad, &CueFields::effectBad, {"悪い効果を受けた", "Bad effect"},
         {"自分が出血などの悪い効果を受けたとき、耳元で鳴ります", "At your ears, as you get a bad effect, such as bleeding"}, false},
    }};
    return cues;
}

// A shot sounds its weapon's shot sound: its cue is only how loud and how far.
const std::array<CueNote<ShotFields>, kShotCues>& ShotCues() {
    static const std::array<CueNote<ShotFields>, kShotCues> cues{{
        {SoundCue::LocalShot, &CueFields::localShot, {"自分の銃声", "Your own shot"}, {"自分が撃ったときの音の大きさです", "How loud it is as you fire"}, false},
        {SoundCue::RemoteShot, &CueFields::remoteShot, {"ほかの人の銃声", "Another's shot"}, {"ほかの人が撃ったときの音の大きさです", "How loud it is as another fires"}},
    }};
    return cues;
}

Table<CueFields> CueTable() {
    Table<CueFields> table;
    for (const auto& [cue, fields, label, when, isFromAPlace] : ClipCues()) {
        table.Group(SoundCueName(cue), fields, label, ClipTable(isFromAPlace))
            .Help({when.ja + "。クリアすると鳴らなくなります", when.en + ". Cleared, it is not played"});
    }
    for (const auto& [cue, fields, label, when, isFromAPlace] : ShotCues()) {
        table.Group(SoundCueName(cue), fields, label, ShotTable(isFromAPlace))
            .Help({when.ja + "。音のファイルは武器ごとに決まっています。クリアすると鳴らなくなります",
                   when.en + ". Which sound it is belongs to each weapon. Cleared, it is not played"});
    }
    return table;
}

const Table<FileFields>& FileTable() {
    static const Table<FileFields> table = [] {
        using Spatial = SoundSettings::Spatial;
        using Footsteps = SoundSettings::Footsteps;
        const auto groups = Table<GroupFields>().Number(kEffects, &GroupFields::effects, {"効果音", "Effects"},
                                                        Share(1.0, {"この組の音ぜんぶに掛ける大きさ。1 でそのまま、0.5 で半分、0 なら聞こえません",
                                                                    "All sounds of this group are multiplied by it. 1: as they are, 0.5: half, 0: not heard"}));
        const auto spatial =
            Table<Spatial>()
                .Number("reference_distance", &Spatial::referenceDistance, {"小さくならない距離", "Full volume within"},
                        Metres(1000.0, 3.0, {"ここまでは元の大きさで聞こえます。その先は、距離が 2 倍になるごとに半分になります",
                                             "As loud as it is up to here. Beyond, half as loud each time the distance doubles"}))
                .Number("minimum_gain", &Spatial::minimumGain, {"遠くでの最小", "Least, far away"},
                        Share(0.08, {"どれだけ遠くても、これより小さくはなりません（間に壁があれば、さらに「壁の向こう」を掛けます）。「聞こえる距離」を過ぎた音は鳴りません",
                                     "However far away, it is not quieter than this (with a wall between, times Behind a wall as well). Past where it is heard from, it is not played"}))
                .Number("occluded_gain", &Spatial::occludedGain, {"壁の向こう", "Behind a wall"},
                        Share(0.25, {"間に壁があるとき掛ける大きさ。1 で壁がないときと同じ、0 なら聞こえません",
                                     "It is multiplied by this with a wall between. 1: as without the wall, 0: not heard"}));
        const auto footsteps =
            Table<Footsteps>()
                .Number("stride_distance", &Footsteps::strideDistance, {"一歩の長さ", "Length of a step"},
                        Metres(100.0, 1.5, {"これだけ進むごとに足音が 1 回鳴ります。短いほど回数が増えます", "One footstep each time someone has gone this far: the shorter, the more often"}))
                .Number("teleport_distance", &Footsteps::teleportDistance, {"瞬間移動とみなす距離", "Counts as a teleport"},
                        Metres(1000.0, 2.0, {"一瞬でこれより遠くへ動いたとき（復活など）は、歩いたことにせず、足音を鳴らしません",
                                             "Whoever is farther away than this from one moment to the next (as they come back to life) has not walked there: no footstep"}));
        using Ambience = SoundSettings::Ambience;
        const auto ambience =
            Table<Ambience>()
                .Number("volume", &Ambience::volume, {"全体の音量", "Overall volume"},
                        Share(1.0, {"どの環境音にも掛かります。聞こえる大きさ＝流す所の音量×これ×プレイヤーの音量設定",
                                    "Applies to all ambience. Heard = the volume where it is played × this × the player's volume setting"}))
                .Number("fade_seconds", &Ambience::fadeSeconds, {"切り替えの秒数", "Fade time"},
                        {.range = {.min = 0.0, .max = 10.0}, .initial = 1.5, .unit = "s", .refusal = "is not in [0, 10]",
                         .help = Words{"前の環境音が消えるまでと、次の環境音が元の大きさになるまで、それぞれにかかる秒数",
                                       "Seconds for the old ambience to fade out, and for the new one to reach its volume"}})
                .Group("menu", &Ambience::menu, {"タイトル画面", "Title screen"}, data::AmbienceTable())
                .Help({"タイトルと、出発する前の画面で流れます。空なら環境音なし", "Plays on the title screen and until departure. Empty: no ambience"});
        return Table<FileFields>()
            .Version(8)
            .Group("cues", &FileFields::cues, {"いつ鳴る音", "When they are heard"}, CueTable())
            .Help({"クリアすると、ここの音はどれも鳴らなくなります", "Cleared, none of these is played"})
            .Group(kSoundGroupsField, &FileFields::groups, {"音量の組", "Volume groups"}, groups)
            .Help({"たくさんの音の大きさをまとめて変えます。クリアすると、ここの音も、銃声も、モンスターの音も鳴らなくなります",
                   "Changes how loud many sounds are at once. Cleared, none of the sounds here, no shot and no monster is heard"})
            .Group("spatial", &FileFields::spatial, {"距離と壁", "Distance and walls"}, spatial)
            .Help({"場所のある音が、離れるとどう小さくなるか。クリアすると、場所のある音は鳴らなくなります",
                   "How a sound that comes from a place gets quieter. Cleared, no such sound is played"})
            .Group("footsteps", &FileFields::footsteps, {"足音の間隔", "Footsteps"}, footsteps)
            .Help({"クリアすると、足音と着地の音は鳴らなくなります", "Cleared, no footstep and no landing is played"})
            .Group("ambience", &FileFields::ambience, {"環境音", "Ambience"}, ambience)
            .Help({"タイトル画面の環境音と、環境音全体の設定。マップの環境音は「マップの設定」で選びます", "The title screen's ambience, and settings for all ambience. Each map's is picked in Map settings"});
    }();
    return table;
}

SoundSettings SettingsOf(const FileFields& file) {
    SoundSettings settings{.cues = {}, .groups = {}, .spatial = file.spatial, .footsteps = file.footsteps, .ambience = file.ambience};
    if (file.groups) settings.groups = {{kEffects, file.groups->effects}};
    if (!file.cues) return settings;
    const auto put = [&](const auto& note) -> SoundSettings::Cue* {
        const auto& read = (*file.cues).*note.fields;
        if (!read) return nullptr;
        SoundSettings::Cue& cue = settings.cues[static_cast<std::size_t>(note.cue)].emplace();
        cue.volume = read->volume;
        if (read->maximumDistance) cue.maximumDistance = *read->maximumDistance;
        return &cue;
    };
    for (const auto& note : ShotCues()) put(note);
    if (!settings.groups) return settings; // without the groups no sound with one is played
    for (const auto& note : ClipCues()) {
        SoundSettings::Cue* const cue = put(note);
        if (cue == nullptr) continue;
        const ClipFields& read = *((*file.cues).*note.fields);
        cue->clip = read.clip;
        cue->delaySeconds = read.delaySeconds.value_or(0.0);
        cue->group = static_cast<std::size_t>(read.group);
    }
    return settings;
}

} // namespace

data::RecordNote SoundRecord() {
    return {.files = {"sound_settings", {"効果音と環境音", "Sound effects and ambience"}, data::OneFile{kSoundSettingsFile}}, .fields = FileTable().Notes()};
}

std::optional<SoundSettings> ParseSoundSettings(const std::string& text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        return SettingsOf(FileTable().Read(data::AsObject(document.Root(), "the settings"), {}, "the settings"));
    });
}

std::optional<SoundSettings> ParseSoundSettings(const std::string& text, std::string& error) {
    data::Refusal refusal;
    auto settings = ParseSoundSettings(text, refusal);
    error = settings ? std::string() : "sound settings: " + refusal.detail;
    return settings;
}

} // namespace object_fps_pvp::present
