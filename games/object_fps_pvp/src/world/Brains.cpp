#include "data/ContentList.hpp"
#include "data/JsonFields.hpp"
#include "sim/Records.hpp"
#include "world/ContentReading.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace {

std::optional<std::vector<std::string>> ParseBrainList(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto files = data::ReadOrRefuse(refusal, [&] { return data::ParseFileList(text, "brains", "brain", "a brain file"); });
    error = std::move(refusal.detail);
    return files;
}

} // namespace

bool ReadBrains(ContentReading& reading, std::vector<sim::Brain>& brains) {
    const auto files = reading.List(sim::BrainFiles(), ParseBrainList);
    // (Not reading.Wrong(): a loot table or a merchant that is wrong before them does not keep the brains from being read.)
    if (!files || std::ranges::any_of(*files, [](const ContentReading::File& file) { return !file.text; })) return reading.Stop();
    const auto stop = [&](const ContentReading::File& file, data::Refusal refusal) {
        reading.Refuse(file.path, std::move(refusal));
        return reading.Stop();
    };
    for (const ContentReading::File& file : *files) {
        data::Refusal refusal;
        auto brain = sim::ParseBrain(*file.text, refusal);
        if (!brain) return stop(file, std::move(refusal));
        if (std::ranges::find(brains, brain->id, &sim::Brain::id) != brains.end()) {
            return stop(file, {.member = "id",
                               .message = data::Words{"同じIDの行動があります", "Another behaviour has this id"},
                               .detail = "another brain has the id '" + brain->id + "'"});
        }
        brains.push_back(std::move(*brain));
    }
    for (const ContentReading::File& file : *files) reading.Read(file.path);
    return true;
}

} // namespace object_fps_pvp::world
