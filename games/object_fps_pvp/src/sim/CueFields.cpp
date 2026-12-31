#include "sim/CueFields.hpp"

namespace object_fps_pvp::sim {

const data::FieldTable<CueFields, data::NoTables>& CueTable() {
    static const auto table = data::FieldTable<CueFields, data::NoTables>()
                                  .Text("clip", &CueFields::clip, {"音のファイル", "Sound"}, {.notEmpty = true})
                                  .Number("volume", &CueFields::volume, {"音量", "Volume"},
                                          {.range = {.min = 0.0, .max = 4.0}, .initial = 1.0, .refusal = "is not from 0 to 4"})
                                  .Number("maximum_distance", &CueFields::maximumDistance, {"聞こえる距離", "Heard within"},
                                          {.range = {.min = 0.01, .max = 100'000.0}, .initial = 20.0, .unit = "m", .refusal = "is not from 0.01 to 100000"})
                                  .Text("group", &CueFields::group, {"音量の組", "Volume group"}, {.notEmpty = true, .initial = "effects"});
    return table;
}

} // namespace object_fps_pvp::sim
