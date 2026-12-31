#pragma once

#include "editor/foundation/Background.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/level/TerrainImport.hpp"
#include "editor/level/gui/NewMapPanel.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>

// The button that makes a map's ground from a file of Goxel's: which file, and which of its layers.
namespace editor::level::gui {

class TerrainPanel final : public ChangePanel {
public:
    struct Wish final {
        bool isForFile = false; // the window that chooses one, whose answer is Give's
        std::optional<TerrainRequest> request{}; // once
    };
    // The file a map's ground was last made from on this computer; empty: none is known.
    using LastFile = std::function<std::string(const std::string& map)>;

    // open: the map that is shown; empty: none is. What is asked for is of the one that was when its button was pressed.
    [[nodiscard]] Wish Draw(const editor::gui::Speech& speech, const std::shared_ptr<const Project>& project, const std::string& open, const LastFile& lastFile, bool isAsking);
    void Give(std::string file);

private:
    void Read();
    void DrawFile(const editor::gui::Speech& speech, Wish& wish);
    void DrawLayers(const editor::gui::Speech& speech);

    // What the button says, looked up when the game or the map is another.
    std::shared_ptr<const Project> project_;
    std::string shown_;
    bool isOwn_ = false;
    bool isImported_ = false;

    std::string map_;
    std::string file_;
    std::optional<Background<TerrainLayers>> reading_;
    std::optional<Result<TerrainLayers>> layers_; // of the file
    bool wasAsking_ = false;
};

} // namespace editor::level::gui
