#include "object_fps_pvp/world/Brains.hpp"

#include "world/ContentText.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::world {

std::optional<std::vector<sim::Brain>> LoadBrains(const std::string& root, std::string& error) {
    std::vector<sim::Brain> brains;
    const auto take = [&](const std::string&, const std::string_view text, std::string& wrong) {
        auto brain = sim::ParseBrain(text, wrong);
        if (!brain) return false;
        if (std::any_of(brains.begin(), brains.end(), [&](const sim::Brain& before) { return before.id == brain->id; })) {
            wrong = "another brain has the id '" + brain->id + "'";
            return false;
        }
        brains.push_back(std::move(*brain));
        return true;
    };
    if (!ReadListed({root + "/brains/", "brains.json", "brains", "brain", "a brain file"}, take, error)) return std::nullopt;
    return brains;
}

} // namespace object_fps_pvp::world
