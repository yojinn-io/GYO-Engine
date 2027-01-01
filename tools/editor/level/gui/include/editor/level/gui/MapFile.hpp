#pragma once

#include "editor/foundation/Project.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// The map's own file, with its size and where players start. It is one of the game's data, which another workspace has open
// with steps of its own: the editor's window gives the maps' a way to it.
namespace editor::level::gui {

// The steps of a history: 0 where there is none.
struct Steps final {
    std::uint64_t last = 0; // that can be taken back
    std::uint64_t next = 0; // that can be brought again
};

struct StartEdit final {
    enum class Does : std::uint8_t { Put = 1, Copy, Remove } does;
    std::size_t index = 0; // in the file's order, before all the edits it is given with; a copy comes after the last
    Placement place{};     // of one that is put, or of a copy
};

struct MapFile final {
    // What it says now, saved or not; none while that is no map.
    std::function<std::optional<MapEntry>()> read;
    // One step, or none. Why it could not be done; empty: it was.
    std::function<std::string(const std::vector<StartEdit>& edits)> change;
    std::function<Steps()> steps;
    std::function<bool()> undo;
    std::function<bool()> redo;
    // One of its values is being typed or dragged.
    std::function<bool()> isEdited;
    std::function<void()> endEdit;
};

// In which order the steps of two histories were made, the map's scene and its file, where each is taken back by itself
// elsewhere too: what is not as it was left is passed over.
class StepOrder final {
public:
    struct Which final {
        bool scene = false;
        bool file = false;
    };

    StepOrder() = default;
    // The steps there are already are not known here.
    StepOrder(const Steps& scene, const Steps& file) : seen_{scene.last, file.last} {}

    // To be called after each change: what is new in both is one step. What was taken back then is not brought again. One
    // without any step is another history than before, or has none yet.
    void See(const Steps& scene, const Steps& file);
    // The last that is done; a step of the scene that was not seen before the others.
    [[nodiscard]] Which ToUndo(const Steps& scene, const Steps& file) const;
    // The first that is taken back.
    [[nodiscard]] Which ToRedo(const Steps& scene, const Steps& file) const;

private:
    struct Pair final {
        std::uint64_t scene = 0; // 0: none
        std::uint64_t file = 0;
    };
    Pair seen_{}; // the largest: the numbers of a history only grow
    std::vector<Pair> made_;
};

} // namespace editor::level::gui
