#pragma once

#include "editor/data/gui/DataWindow.hpp"
#include "editor/level/gui/MapFile.hpp"

#include <optional>
#include <string>

namespace editor::app {

// A map's file as the data's window has it. The data may be read again, or be none for a while, and the map stays open.
class DataMapFile final : public level::gui::MapFile {
public:
    DataMapFile(std::optional<data::gui::DataWindow>& data, std::string path) : data_(data), path_(std::move(path)) {}

    [[nodiscard]] std::optional<MapEntry> Read() const override;
    [[nodiscard]] Result<void> Change(std::span<const level::gui::StartEdit> edits) override;
    [[nodiscard]] level::gui::Steps StepsNow() const override;
    bool Undo() override { return data_ && data_->UndoIn(path_); }
    bool Redo() override { return data_ && data_->RedoIn(path_); }
    [[nodiscard]] bool IsEdited() const override { return data_ && data_->IsEditing(path_); }
    void EndEdit() override;

private:
    std::optional<data::gui::DataWindow>& data_;
    std::string path_; // a content path
};

} // namespace editor::app
