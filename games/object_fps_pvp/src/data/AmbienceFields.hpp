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

// The help is a whole place's, unless said otherwise.
template <typename Tables>
[[nodiscard]] FieldTable<Ambience, Tables> AmbienceTable(
    Words clipHelp = {"「素材」の環境音から選びます。終わりと始まりがつながる音にしてください", "Picked from the ambience in Assets. Its end should run into its start"},
    Words volumeHelp = {"ここで流すときだけの大きさ。1＝元の音。大きすぎると、離れた足音が聞こえなくなります",
                        "Only when played here. 1 = as recorded. Too loud, and distant footsteps cannot be heard"}) {
    return FieldTable<Ambience, Tables>()
        .Reference("clip", &Ambience::clip, {"流す音", "Sound"}, {"ambience", {"環境音", "Ambience"}, CatalogAssets{"sound", {kAmbienceKind}}},
                   [](std::string id, const std::string& at, const Tables&) {
                       if (id.empty()) throw std::runtime_error(at + " is empty");
                       return id;
                   })
        .Help(std::move(clipHelp))
        .Number("volume", &Ambience::volume, {"音量", "Volume"},
                {.range = {.min = 0.0, .max = 4.0}, .initial = 1.0, .unit = "×", .refusal = "is not in [0, 4]", .help = std::move(volumeHelp)});
}

} // namespace object_fps_pvp::data
