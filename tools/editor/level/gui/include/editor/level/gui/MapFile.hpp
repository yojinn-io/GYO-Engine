#pragma once

#include "editor/foundation/Project.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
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

class MapFile {
public:
    virtual ~MapFile() = default;
    // What it says now, saved or not; none while that is no map, or nobody has it open.
    [[nodiscard]] virtual std::optional<MapEntry> Read() const = 0;
    // One step, or an error and nothing is changed.
    [[nodiscard]] virtual Result<void> Change(std::span<const StartEdit> edits) = 0;
    [[nodiscard]] virtual Steps StepsNow() const = 0;
    // Whether there was one.
    virtual bool Undo() = 0;
    virtual bool Redo() = 0;
    // One of its values is being typed or dragged.
    [[nodiscard]] virtual bool IsEdited() const = 0;
    virtual void EndEdit() = 0;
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

    // To be called after each change: what is new in both is one step. What was taken back then is not brought again here;
    // brought again elsewhere, it is new. One without any step is another history than before, or has none yet.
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
    [[nodiscard]] std::uint64_t NewIn(std::uint64_t Pair::*of, std::uint64_t last) const;

    Pair seen_{}; // the last time
    std::vector<Pair> made_;
};

} // namespace editor::level::gui
