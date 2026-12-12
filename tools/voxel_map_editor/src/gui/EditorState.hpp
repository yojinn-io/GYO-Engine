#pragma once

// The document World's Resource behind the window (src/gui/EditorWindow.cpp): the document the operations work on,
// the window, and what the preview has put in the World. Internal: the GUI test reaches the session through it.

#include "voxel_map_editor/Document.hpp"
#include "voxel_map_editor/Editing.hpp"
#include "voxel_map_editor/Gui.hpp"

#include <memory>

namespace voxel_map_editor::gui {

class EditorWindow;
struct PreviewEntities;

struct EditorState final {
    static constexpr bool kInSummary = false;
    EditorState();
    EditorState(EditorState&&) noexcept;
    EditorState& operator=(EditorState&&) noexcept;
    ~EditorState();

    // Held apart so the window's reference to it outlives the Resource's moves.
    std::unique_ptr<VoxelDocument> document;
    std::unique_ptr<EditorWindow> window;
    std::unique_ptr<PreviewEntities> entities;
};

// The open document's session, or nullptr (nothing open).
[[nodiscard]] EditSession* SessionOf(EditorState& state) noexcept;

} // namespace voxel_map_editor::gui
