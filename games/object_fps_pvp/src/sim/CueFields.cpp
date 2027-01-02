#include "sim/CueFields.hpp"

#include "sim/Records.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

const data::FieldTable<CueFields, data::NoTables>& CueTable() {
    static const auto table = data::FieldTable<CueFields, data::NoTables>()
                                  .Reference("clip", &CueFields::clip, {"音のファイル", "Sound"}, SoundList(),
                                             [](std::string id, const std::string& at, const data::NoTables&) {
                                                 if (id.empty()) throw std::runtime_error(at + " is empty");
                                                 return id;
                                             })
                                  .Listen("volume", "group")
                                  .Help({"音の一覧から選びます。▶ で聞けます。距離と壁は入りません", "One of the sounds there are. ▶ plays it, without distance or walls"})
                                  .Number("volume", &CueFields::volume, {"音量", "Volume"},
                                          {.range = {.min = 0.0, .max = 4.0}, .initial = 1.0, .unit = "×", .refusal = "is not from 0 to 4"})
                                  .Help({"1 で元の大きさ", "1 is as loud as the file"})
                                  .Number("maximum_distance", &CueFields::maximumDistance, {"聞こえる距離", "Heard within"},
                                          {.range = {.min = 0.01, .max = 100'000.0}, .initial = 20.0, .unit = "m", .refusal = "is not from 0.01 to 100000"})
                                  .Help({"未入力なら、どこからでも聞こえます", "If empty, from anywhere"})
                                  .Choice("group", &CueFields::group, {"音量の組", "Volume group"}, {{"effects", "effects", {"効果音", "Effects"}}})
                                  .Help({"この組の音量（「効果音」のページ）も掛かります", "The volume of this group (on the Sound effects page) counts too"});
    return table;
}

} // namespace object_fps_pvp::sim
