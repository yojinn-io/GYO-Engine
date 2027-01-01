#include "data/AmbienceFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::data {

FieldTable<Ambience, NoTables> AmbienceTable() {
    return FieldTable<Ambience, NoTables>()
        .Reference("clip", &Ambience::clip, {"流す音", "Sound"}, {"ambience", {"環境音", "Ambience"}, CatalogAssets{"sound", {kAmbienceKind}}},
                   [](std::string id, const std::string& at, const NoTables&) {
                       if (id.empty()) throw std::runtime_error(at + " is empty");
                       return id;
                   })
        .Help({"「素材」の環境音から選びます。終わりと始まりがつながる音にしてください",
               "Picked from the ambience in Assets. Its end should run into its start"})
        .Number("volume", &Ambience::volume, {"音量", "Volume"},
                {.range = {.min = 0.0, .max = 4.0}, .initial = 1.0, .unit = "×", .refusal = "is not in [0, 4]",
                 .help = Words{"ここで流すときだけの大きさ。1＝元の音。大きすぎると、離れた足音が聞こえなくなります",
                               "Only when played here. 1 = as recorded. Too loud, and distant footsteps cannot be heard"}});
}

} // namespace object_fps_pvp::data
