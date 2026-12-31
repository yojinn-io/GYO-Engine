#include "editor/level/gui/TerrainPanel.hpp"

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <utility>

namespace editor::level::gui {
namespace {

namespace Base = GYO::Engine::Base;
namespace Gui = editor::gui;
namespace color = editor::gui::color;

constexpr std::chrono::minutes kReadLimit{1};
constexpr std::size_t kLayersShown = 12; // the others are scrolled to

} // namespace

void TerrainPanel::Give(std::string file) {
    if (map_.empty()) return; // the game is another by now
    file_ = std::move(file);
    layers_.reset();
    Read();
    Reopen();
}

void TerrainPanel::Read() {
    reading_.reset();
    if (file_.empty()) return;
    reading_.emplace([project = project_, map = map_, file = file_] { return ReadLayers(*project, map, file); }, kReadLimit, Background<TerrainLayers>::Clock::now());
}

TerrainPanel::Wish TerrainPanel::Draw(const Gui::Speech& speech, const std::shared_ptr<const Project>& project, const std::string& open, const LastFile& lastFile, const bool isAsking) {
    if (project != project_ || open != shown_) {
        project_ = project;
        shown_ = open;
        isOwn_ = HasOwnTerrain(*project, open);
        isImported_ = isOwn_ && IsImported(*project, open);
    }
    if (auto read = reading_ ? reading_->Poll(Background<TerrainLayers>::Clock::now()) : std::nullopt) {
        // What was chosen stays while the file does.
        const bool isSame = layers_ && *layers_ && *read && (*layers_)->version == (*read)->version;
        if (!isSame) layers_ = std::move(read);
        reading_.reset();
    }
    // It may have been drawn on since it was read, and be refused for that.
    if (std::exchange(wasAsking_, isAsking) && !isAsking) Read();

    Wish wish;
    ImGui::BeginDisabled(!isOwn_ && !ImGui::IsPopupOpen("terrain")); // whichever map is shown by now
    const bool isShown = Begin(speech, isImported_ ? "terrain.update" : "terrain.import", "terrain", isAsking);
    if (IsAfresh()) {
        map_ = open;
        file_ = lastFile(open);
        layers_.reset();
        Read();
    }
    if (isShown) {
        ImGui::TextUnformatted(speech("terrain.of", {{"map", map_}}).c_str());
        DrawFile(speech, wish);
        DrawLayers(speech);
        Gui::ColoredWrapped(color::kWarning, speech("terrain.no_steps"));
        if (End(speech, "terrain.now", isAsking)) {
            if (layers_ && *layers_) {
                wish.request = TerrainRequest{map_, file_, (*layers_)->Used(), (*layers_)->version};
                wasAsking_ = true; // it may be refused before the next frame
            } else {
                    Refused({{.message = Phrase{file_.empty() ? "terrain.no_file" : reading_ ? "terrain.reading" : "terrain.not_read", {}}}});
            }
        }
    }
    ImGui::EndDisabled();
    if (!isOwn_ && !open.empty()) Gui::ColoredWrapped(color::kMuted, speech("terrain.not_from_here", {{"map", open}}));
    DrawDone(speech);
    return wish;
}

void TerrainPanel::DrawFile(const Gui::Speech& speech, Wish& wish) {
    if (!file_.empty()) Gui::ColoredWrapped(color::kMuted, file_);
    wish.isForFile = ImGui::Button((speech("terrain.choose") + "###file").c_str());
    if (reading_) Gui::Colored(color::kMuted, speech("terrain.reading"));
    if (layers_ && !*layers_) {
        Gui::ColoredWrapped(color::kError, speech("terrain.not_read"));
        Gui::ColoredWrapped(color::kMuted, Base::Describe(layers_->error()));
    }
}

void TerrainPanel::DrawLayers(const Gui::Speech& speech) {
    if (!layers_ || !*layers_) return;
    TerrainLayers& layers = **layers_;
    if (layers.isOther) Gui::ColoredWrapped(color::kWarning, speech("terrain.other_layers"));
    Gui::ColoredWrapped(color::kMuted, speech("terrain.layers"));
    const float line = ImGui::GetFrameHeightWithSpacing();
    ImGui::BeginChild("layers", {0, line * static_cast<float>(std::clamp<std::size_t>(layers.all.size(), 1, kLayersShown))});
    for (std::size_t at = 0; at < layers.all.size(); ++at) {
        TerrainLayer& layer = layers.all[at];
        ImGui::BeginDisabled(!layer.hasBlocks);
        ImGui::Checkbox(("###layer" + std::to_string(at)).c_str(), &layer.isUsed);
        ImGui::SameLine();
        ImGui::TextUnformatted(layer.name.c_str());
        ImGui::EndDisabled();
        ImGui::SameLine();
        std::string more = layer.hasBlocks ? speech("terrain.blocks", {{"count", std::to_string(layer.blocks)}}) : speech("terrain.no_blocks");
        if (layer.hasBlocks && !layer.isShown) more += "  " + speech("terrain.hidden");
        Gui::Colored(color::kMuted, more);
        ImGui::SetItemTooltip("%s", more.c_str()); // there may be no room for it
    }
    ImGui::EndChild();
}

} // namespace editor::level::gui
