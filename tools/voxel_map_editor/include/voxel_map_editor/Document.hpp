#pragma once

#include "voxel_map_editor/Editing.hpp"
#include "voxel_map_editor/GoxImport.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace voxel_map_editor {

// The most bytes the editor reads of one file: larger than the formats allow, so their parsers are the ones that
// refuse a too-large file.
inline constexpr std::size_t kMaxFileBytes = std::size_t{64} * 1024U * 1024U;

// The document the window shows and the operations work on: the files, their edits with undo, and the preview of the
// map that saving writes. Nothing is open until Open succeeds. No ImGui and no World.
class VoxelDocument final {
public:
    // OpenEditor and the preview of what it read; fresh: an empty grid (NewGrid) whatever the file holds. On an error
    // the document is as it was.
    Result<void> Open(const std::string& gridPath, const std::string& mapDirectory, bool fresh = false);

    [[nodiscard]] bool IsOpen() const noexcept { return session_.has_value(); }
    // nullptr while nothing is open.
    [[nodiscard]] EditSession* Session() noexcept { return session_ ? &*session_ : nullptr; }
    [[nodiscard]] const EditSession* Session() const noexcept { return session_ ? &*session_ : nullptr; }
    [[nodiscard]] MapPreview* Preview() noexcept { return preview_ ? &*preview_ : nullptr; }
    [[nodiscard]] const EditorFiles& Files() const noexcept { return files_; }
    [[nodiscard]] bool Modified() const noexcept { return session_ && session_->Modified(); }
    // Counts each Open and each set of the session's changes the preview took: what a window derives from the
    // document is kept until it moves.
    [[nodiscard]] std::uint64_t Generation() const noexcept { return generation_; }

    // Brings the preview up to the session (saving writes its chunks); true when it took changes. When baking fails
    // the changes are used up and the whole map is baked again next time. Nothing open: false.
    Result<bool> SyncPreview();
    // SyncPreview, then SaveEditor in the mode; the session is then saved. NotOpen while nothing is open.
    Result<void> Save(SaveMode mode = SaveMode::Checked);
    // A Goxel file's layers as the whole document, one undo step; the filled cells of the grid. NotOpen while nothing
    // is open.
    Result<std::size_t> ImportGoxFile(const std::string& path, const GoxImportOptions& options);

private:
    EditorFiles files_;
    std::optional<EditSession> session_;
    std::optional<MapPreview> preview_;
    bool previewStale_ = false;
    std::uint64_t generation_ = 0;
};

} // namespace voxel_map_editor
