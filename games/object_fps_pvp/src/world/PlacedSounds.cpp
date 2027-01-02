#include "object_fps_pvp/world/PlacedSounds.hpp"

#include "data/AmbienceFields.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "world/Placeables.hpp"
#include "world/SceneFields.hpp"

#include <array>
#include <optional>
#include <string>

namespace object_fps_pvp::world {

namespace {

struct SoundFields final {
    Math::Vec3 at{};
    float yaw = 0.0F; // every kind the editor places has one; a sound goes every way alike
    data::Ambience played;
    float fullWithin = 0.0F;
    float heardWithin = 0.0F;
};

const FieldTable<SoundFields>& SoundTable() {
    static const FieldTable<SoundFields> table =
        FieldTable<SoundFields>()
            .Position("at", &SoundFields::at, {"位置", "Position"})
            .Angle("yaw", &SoundFields::yaw, {"向き", "Direction"}, {.initial = 0.0, .step = kYawStep})
            .Help({"音には影響しません。どの向きにも同じように聞こえます", "Of no effect: it is heard alike all around"})
            .Part(&SoundFields::played,
                  data::AmbienceTable<SceneTables>(
                      {"「素材」の環境音から選びます。終わりと始まりがつながる、モノラルの音にしてください。ステレオだと、横に立ったとき片側の音が聞こえません",
                       "Picked from the ambience in Assets. Its end should run into its start. Use mono: beside a stereo one, one of its sides is not heard"},
                      {"ここで流すときだけの大きさ。1＝元の音。「効果音と環境音」の全体の音量も掛かります",
                       "Only when played here. 1 = as recorded. The overall volume of the ambience applies too"}))
            .Number("near", &SoundFields::fullWithin, {"元の大きさで聞こえる距離", "Full volume within"},
                    {.range = {.min = 0.0}, .initial = 2.0, .unit = "m", .refusal = "is negative",
                     .help = Words{"これより近づいても、もう大きくなりません", "Any nearer, it is no louder"}})
            .Number("far", &SoundFields::heardWithin, {"聞こえなくなる距離", "Not heard from"},
                    {.range = {.above = 0.0}, .initial = 15.0, .unit = "m",
                     .help = Words{"ここまで少しずつ小さくなり、ここから先は聞こえません", "It gets quieter up to here, and is not heard beyond"}})
            .Rule("far", {"「元の大きさで聞こえる距離」より大きくしてください", "Make it more than where it is at full volume"},
                  [](const SoundFields& read, const SceneTables&) -> std::optional<std::string> {
                      if (read.heardWithin > read.fullWithin) return std::nullopt;
                      return "far is not over near";
                  });
    return table;
}

std::optional<SceneData> ReadSound(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(SoundTable(), data, tables, "a sound", problem, [](const SoundFields& read) {
        K::Hasher h;
        HashValue(h, std::string("gyo.object_fps_pvp.sound/1"));
        return SceneData{.digest = Digest64(h),
                         .put = [](K::World&, K::EntityId) {},
                         .sound = data::PlacedSound{.at = read.at, .clip = read.played.clip, .volume = read.played.volume,
                                                    .fullWithin = read.fullWithin, .heardWithin = read.heardWithin}};
    });
}

} // namespace

Placeable PlaceableSound() {
    // Its box is only what the editor shows of it, and is taken hold of by: in the game there is nothing to see.
    return {.label = {"音", "Sound"},
            .icon = "sound",
            .firstId = 1201,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = std::array<double, 3>{0.4, 0.4, 0.4}, .pivot = {0.5, 0.5, 0.5}, .color = std::array<double, 3>{0.95, 0.65, 0.2}},
            .fields = SoundTable().Notes(),
            .rings = {"near", "far"}};
}

SceneKind SoundsKind() {
    SceneKind kind;
    kind.name = kSoundsKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadSound;
    return kind;
}

} // namespace object_fps_pvp::world
