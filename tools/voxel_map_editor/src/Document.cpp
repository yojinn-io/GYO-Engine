#include "voxel_map_editor/Document.hpp"

#include "engine/base/Error.hpp"

#include <utility>

namespace voxel_map_editor {
namespace {

namespace Base = GYO::Engine::Base;

Error NotOpen() { return Error::Make(ErrorCode::NotOpen, "no grid is open"); }

} // namespace

Result<void> VoxelDocument::Open(const std::string& gridPath, const std::string& mapDirectory, const bool fresh) {
    auto opened = OpenEditor(gridPath, mapDirectory);
    if (!opened) return Base::Err(std::move(opened).error());
    if (fresh) opened->document = NewGrid();
    auto preview = MapPreview::Create(opened->document);
    if (!preview) return Base::Err(std::move(preview).error());
    files_ = std::move(opened->files);
    session_.emplace(std::move(opened->document));
    preview_ = std::move(preview).value();
    previewStale_ = false;
    ++generation_;
    return {};
}

Result<bool> VoxelDocument::SyncPreview() {
    if (!session_) return false;
    if (previewStale_) {
        if (auto rebuilt = preview_->Apply(session_->Document(), {{}, true}); !rebuilt) {
            return Base::Err(std::move(rebuilt).error());
        }
        previewStale_ = false;
    }
    const auto changes = session_->TakeChanges();
    if (changes.cells.empty() && !changes.whole) return false;
    ++generation_;
    if (auto applied = preview_->Apply(session_->Document(), changes); !applied) {
        previewStale_ = true;
        return Base::Err(std::move(applied).error());
    }
    return true;
}

Result<void> VoxelDocument::Save(const SaveMode mode) {
    if (!session_) return Base::Err(NotOpen());
    if (auto synced = SyncPreview(); !synced) return Base::Err(std::move(synced).error());
    if (auto saved = SaveEditor(files_, session_->Document(), *preview_, mode); !saved) return saved;
    session_->MarkSaved();
    return {};
}

Result<std::size_t> VoxelDocument::ImportGoxFile(const std::string& path, const GoxImportOptions& options) {
    if (!session_) return Base::Err(NotOpen());
    auto bytes = ReadFile(path, kMaxFileBytes);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto imported = ImportGox(*bytes, options);
    if (!imported) return Base::Err(std::move(imported).error());
    if (auto replaced = session_->Replace(std::move(imported->grid)); !replaced) {
        return Base::Err(std::move(replaced).error());
    }
    return imported->cells;
}

} // namespace voxel_map_editor
