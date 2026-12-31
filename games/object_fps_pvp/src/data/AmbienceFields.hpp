#pragma once

// A place's ambience, as the files that have one write it: a map's (maps/*.json), the title screen's (audio/sfx.json) and
// what stands somewhere in a map (scenes/*.json).

#include "data/ContentList.hpp"
#include "data/FieldTable.hpp"
#include "object_fps_pvp/data/Ambience.hpp"

#include <stdexcept>
#include <string>
#include <utility>

namespace object_fps_pvp::data {

// As kinds of the raw material are named (world/AssetKinds.cpp).
inline constexpr const char* kAmbienceKind = "ambience";

// The sound that is played, of any struct that has one as clip and volume.
template <typename Fields, typename Tables>
FieldTable<Fields, Tables>& AddAmbienceClip(FieldTable<Fields, Tables>& table, Words help) {
    return table
        .Reference("clip", &Fields::clip, {"流す音", "Sound"}, {"ambience", {"環境音", "Ambience"}, CatalogAssets{"sound", {kAmbienceKind}}},
                   [](std::string id, const std::string& at, const Tables&) {
                       if (id.empty()) throw std::runtime_error(at + " is empty");
                       return id;
                   })
        .Help(std::move(help));
}
template <typename Fields, typename Tables>
FieldTable<Fields, Tables>& AddAmbienceVolume(FieldTable<Fields, Tables>& table, Words help) {
    return table.Number("volume", &Fields::volume, {"音量", "Volume"},
                        {.range = {.min = 0.0, .max = 4.0}, .initial = 1.0, .unit = "×", .refusal = "is not in [0, 4]", .help = std::move(help)});
}

template <typename Tables>
[[nodiscard]] FieldTable<Ambience, Tables> AmbienceTable() {
    FieldTable<Ambience, Tables> table;
    AddAmbienceClip(table, {"「素材」の環境音から選びます。終わりと始まりがつながる音にしてください",
                            "Picked from the ambience in Assets. Its end should run into its start"});
    AddAmbienceVolume(table, {"ここで流すときだけの大きさ。1＝元の音。大きすぎると、離れた足音が聞こえなくなります",
                              "Only when played here. 1 = as recorded. Too loud, and distant footsteps cannot be heard"});
    return table;
}

} // namespace object_fps_pvp::data
