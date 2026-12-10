#include "voxel_map_editor/Editing.hpp"

#include "CellWalk.hpp"

#include "engine/base/Error.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <utility>

namespace voxel_map_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace VM = GYO::Engine::VoxelMap;

Base::Err<Error> Refuse(const ErrorCode code, std::string message) {
    return Base::Err(Error::Make(code, std::move(message)));
}

std::string CellText(const Vec3i& cell) {
    return "(" + std::to_string(cell[0]) + ", " + std::to_string(cell[1]) + ", " + std::to_string(cell[2]) + ")";
}

bool AnyCellUses(const GridDocument& document, const std::uint16_t block) {
    for (const auto& [at, chunk] : document.chunks)
        for (const auto& cell : chunk)
            if (cell.block == block) return true;
    return false;
}

// The grid format decides what a document may hold (one validator): an edited palette or shape library is kept only
// when its text reads back.
Result<void> CheckReadsBack(const GridDocument& document) {
    auto parsed = ParseGrid(WriteGrid(document));
    if (!parsed) return Base::Err(std::move(parsed).error());
    return {};
}

// floor(value) as a cell coordinate; nullopt when it is not finite or not an int32.
std::optional<std::int32_t> FloorCell(const double value) {
    const double floored = std::floor(value);
    if (!std::isfinite(floored) || floored < -2147483648.0 || floored > 2147483647.0) return std::nullopt;
    return static_cast<std::int32_t>(floored);
}

// The cell of the edit plane a ray (in relative cell coordinates) crosses, and where along it. The ray meets the
// layer's far side when coming from above it and its near side when coming from below.
struct PlaneCrossing final {
    Vec3i cell{};
    double t{};
};

std::optional<PlaneCrossing> CrossPlane(const GridDocument& document, const CellWalk& walk, const EditPlane& plane,
                                        const std::int32_t maxCells) {
    if (plane.axis < 0 || plane.axis > 2) return std::nullopt;
    const auto a = static_cast<std::size_t>(plane.axis);
    const auto& origin = walk.Origin();
    const auto& direction = walk.Direction();
    if (direction[a] == 0.0) return std::nullopt;
    const double face = direction[a] < 0.0 ? plane.at + 1.0 : static_cast<double>(plane.at);
    const double t = (face - origin[a]) / direction[a];
    // Not behind the ray, and not beyond maxCells along it (a ray near the plane meets it far away).
    if (!(t >= 0.0) || t > static_cast<double>(maxCells)) return std::nullopt;
    PlaneCrossing crossing{{}, t};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        if (axis == a) {
            crossing.cell[axis] = plane.at;
            continue;
        }
        const auto at = FloorCell(origin[axis] + t * direction[axis]);
        if (!at) return std::nullopt;
        crossing.cell[axis] = *at;
    }
    if (!CellInRange(document, crossing.cell)) return std::nullopt;
    return crossing;
}

constexpr std::size_t kMaxRead = 64U * 1024U * 1024U;

std::vector<std::byte> BytesOf(const std::string_view text) {
    const auto bytes = AsBytes(text);
    return {bytes.begin(), bytes.end()};
}

} // namespace

GridDocument NewGrid() {
    GridDocument document;
    document.shapes = DefaultShapes();
    document.blocks = {{"block", 0, {160, 160, 160, 255}}};
    return document;
}

bool CellInRange(const GridDocument& document, const Vec3i& cell) noexcept {
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const std::int64_t at = std::int64_t{cell[axis]} + document.origin[axis];
        if (at < -kCellLimit || at > kCellLimit - 1) return false;
    }
    return true;
}

bool CellValueFits(const GridDocument& document, const Cell value) noexcept {
    return value.block <= document.blocks.size() && value.orientation < kOrientationCount &&
           !(value.block == 0 && value.orientation != 0);
}

// ---- EditSession

EditSession::EditSession(GridDocument document) : document_(std::move(document)) {}

bool EditSession::Modified() const noexcept {
    return !savedPosition_ || *savedPosition_ != position_ || (stroke_ && !stroke_->changes.empty());
}

void EditSession::MarkSaved() {
    EndStroke();
    savedPosition_ = position_;
}

void EditSession::BeginStroke() {
    if (!stroke_) stroke_.emplace();
}

void EditSession::EndStroke() {
    if (!stroke_) return;
    CellStep step = std::move(*stroke_);
    stroke_.reset();
    // A cell set and set back in one drag is no change.
    std::erase_if(step.changes, [](const CellChange& change) { return change.before == change.after; });
    step.index.clear();
    if (!step.changes.empty()) Push(std::move(step));
}

void EditSession::CancelStroke() {
    if (!stroke_) return;
    for (auto change = stroke_->changes.rbegin(); change != stroke_->changes.rend(); ++change) {
        document_.Set(change->cell, change->before);
        changes_.cells.push_back(change->cell);
    }
    stroke_.reset();
}

void EditSession::Push(Step step) {
    steps_.resize(position_);
    if (savedPosition_ && *savedPosition_ > position_) savedPosition_.reset();
    steps_.push_back(std::move(step));
    position_ = steps_.size();
}

Result<void> EditSession::ApplyCell(const Vec3i& cell, const Cell value) {
    if (!CellInRange(document_, cell)) return Refuse(ErrorCode::InvalidGrid, "cell " + CellText(cell) + " lies beyond +-2^16 cells");
    if (!CellValueFits(document_, value)) return Refuse(ErrorCode::InvalidGrid, "the cell value is not one the grid can hold");
    const Cell before = document_.At(cell);
    if (before == value) return {};
    const bool ownStroke = !stroke_;
    if (ownStroke) BeginStroke();
    auto& changes = stroke_->changes;
    if (const auto earlier = stroke_->index.find(cell); earlier != stroke_->index.end()) {
        changes[earlier->second].after = value;
    } else {
        stroke_->index.emplace(cell, changes.size());
        changes.push_back({cell, before, value});
    }
    document_.Set(cell, value);
    changes_.cells.push_back(cell);
    if (ownStroke) EndStroke();
    return {};
}

Result<void> EditSession::SetCell(const Vec3i& cell, const Cell value) { return ApplyCell(cell, value); }

Result<void> EditSession::PaintCell(const Vec3i& cell, const std::uint16_t block) {
    if (block == 0) return Refuse(ErrorCode::InvalidGrid, "paint takes a block, not empty");
    if (!CellInRange(document_, cell)) return Refuse(ErrorCode::InvalidGrid, "cell " + CellText(cell) + " lies beyond +-2^16 cells");
    const Cell current = document_.At(cell);
    if (current.block == 0) return {};
    return ApplyCell(cell, {block, current.orientation});
}

Result<void> EditSession::FillBox(const Vec3i& corner, const Vec3i& other, const Cell value) {
    Vec3i low{};
    Vec3i high{};
    std::int64_t cells = 1;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        low[axis] = std::min(corner[axis], other[axis]);
        high[axis] = std::max(corner[axis], other[axis]);
        cells *= std::int64_t{high[axis]} - low[axis] + 1;
    }
    if (!CellInRange(document_, low) || !CellInRange(document_, high))
        return Refuse(ErrorCode::InvalidGrid, "the box lies beyond +-2^16 cells");
    if (cells > kMaxBoxCells) return Refuse(ErrorCode::InvalidGrid, "a box changes at most 2^20 cells");
    // Checked once, so a refused value changes no cell.
    if (!CellValueFits(document_, value)) return Refuse(ErrorCode::InvalidGrid, "the cell value is not one the grid can hold");
    const bool ownStroke = !stroke_;
    if (ownStroke) BeginStroke();
    for (std::int32_t y = low[1]; y <= high[1]; ++y)
        for (std::int32_t z = low[2]; z <= high[2]; ++z)
            for (std::int32_t x = low[0]; x <= high[0]; ++x) (void)ApplyCell({x, y, z}, value);
    if (ownStroke) EndStroke();
    return {};
}

Result<void> EditSession::ApplyDocument(GridDocument next) {
    if (auto checked = CheckReadsBack(next); !checked) return checked;
    EndStroke();
    DocumentStep step{document_, next};
    document_ = std::move(next);
    changes_.whole = true;
    Push(std::move(step));
    return {};
}

Result<void> EditSession::AddBlock(Block block) {
    if (document_.blocks.size() >= kMaxBlocks) return Refuse(ErrorCode::InvalidGrid, "blocks lists at most 256");
    GridDocument next = document_;
    next.blocks.push_back(std::move(block));
    return ApplyDocument(std::move(next));
}

Result<void> EditSession::UpdateBlock(const std::size_t index, Block block) {
    if (index >= document_.blocks.size()) return Refuse(ErrorCode::InvalidGrid, "no such block");
    GridDocument next = document_;
    next.blocks[index] = std::move(block);
    return ApplyDocument(std::move(next));
}

Result<void> EditSession::RemoveBlock(const std::size_t index) {
    if (index >= document_.blocks.size()) return Refuse(ErrorCode::InvalidGrid, "no such block");
    const auto removed = static_cast<std::uint16_t>(index + 1);
    if (AnyCellUses(document_, removed))
        return Refuse(ErrorCode::InvalidGrid, "block '" + document_.blocks[index].name + "' is in use");
    GridDocument next = document_;
    next.blocks.erase(next.blocks.begin() + static_cast<std::ptrdiff_t>(index));
    // Later blocks move down by one.
    for (auto& [at, chunk] : next.chunks)
        for (auto& cell : chunk)
            if (cell.block > removed) --cell.block;
    return ApplyDocument(std::move(next));
}

Result<void> EditSession::AddShape(Shape shape) {
    if (document_.shapes.size() >= kMaxShapes) return Refuse(ErrorCode::InvalidGrid, "shapes lists at most 256");
    GridDocument next = document_;
    next.shapes.push_back(std::move(shape));
    return ApplyDocument(std::move(next));
}

Result<void> EditSession::UpdateShape(const std::size_t index, Shape shape) {
    if (index >= document_.shapes.size()) return Refuse(ErrorCode::InvalidGrid, "no such shape");
    GridDocument next = document_;
    next.shapes[index] = std::move(shape);
    return ApplyDocument(std::move(next));
}

Result<void> EditSession::RemoveShape(const std::size_t index) {
    if (index >= document_.shapes.size()) return Refuse(ErrorCode::InvalidGrid, "no such shape");
    for (const auto& block : document_.blocks)
        if (block.shape == index) return Refuse(ErrorCode::InvalidGrid, "shape '" + document_.shapes[index].name + "' is in use");
    GridDocument next = document_;
    next.shapes.erase(next.shapes.begin() + static_cast<std::ptrdiff_t>(index));
    for (auto& block : next.blocks)
        if (block.shape > index) --block.shape;
    return ApplyDocument(std::move(next));
}

DocumentChanges EditSession::TakeChanges() { return std::exchange(changes_, {}); }

bool EditSession::CanUndo() const noexcept { return position_ > 0 || (stroke_ && !stroke_->changes.empty()); }
bool EditSession::CanRedo() const noexcept { return !stroke_ && position_ < steps_.size(); }

bool EditSession::Undo() {
    EndStroke();
    if (position_ == 0) return false;
    const Step& step = steps_[--position_];
    if (const auto* cells = std::get_if<CellStep>(&step)) {
        for (auto change = cells->changes.rbegin(); change != cells->changes.rend(); ++change) {
            document_.Set(change->cell, change->before);
            changes_.cells.push_back(change->cell);
        }
    } else {
        document_ = std::get<DocumentStep>(step).before;
        changes_.whole = true;
    }
    return true;
}

bool EditSession::Redo() {
    if (stroke_ || position_ >= steps_.size()) return false;
    const Step& step = steps_[position_++];
    if (const auto* cells = std::get_if<CellStep>(&step)) {
        for (const auto& change : cells->changes) {
            document_.Set(change.cell, change.after);
            changes_.cells.push_back(change.cell);
        }
    } else {
        document_ = std::get<DocumentStep>(step).after;
        changes_.whole = true;
    }
    return true;
}

// ---- picking

Math::Vec3 CellCorner(const GridDocument& document, const Vec3i& cell) noexcept {
    return {static_cast<float>(cell[0] + document.origin[0]) * document.cellSize,
            static_cast<float>(cell[1] + document.origin[1]) * document.cellSize,
            static_cast<float>(cell[2] + document.origin[2]) * document.cellSize};
}

std::optional<PickHit> Pick(const GridDocument& document, const Math::Ray& ray, const EditPlane& plane,
                            const PickOptions& options, const std::int32_t maxCells) noexcept {
    auto walk = CellWalk::Start(document, ray);
    if (!walk) return std::nullopt;
    // The plane first: the volume wins only where the ray enters a filled cell before it meets the plane.
    const std::optional<PlaneCrossing> crossing =
        options.plane ? CrossPlane(document, *walk, plane, maxCells) : std::nullopt;
    const double planeT = crossing ? crossing->t : std::numeric_limits<double>::infinity();
    for (std::int32_t walked = 0; walked <= maxCells; ++walked) {
        // Past the plane, the plane wins; but the cell where the ray meets the plane is the plane's own cell, whose
        // entry the walk's summed parameter can put a rounding past planeT: a filled one is the cell, not the plane.
        if (walk->Entered() > planeT && !(crossing && walk->Cell() == crossing->cell)) break;
        if (options.volume && CellInRange(document, walk->Cell()) && document.At(walk->Cell()).block != 0)
            return PickHit{walk->Cell(), walk->Normal(), false};
        if (!walk->Advance()) break;
    }
    if (!crossing) return std::nullopt;
    return PickHit{crossing->cell, {0, 0, 0}, true};
}

Vec3i PlacementCell(const PickHit& hit) noexcept {
    if (hit.onPlane) return hit.cell;
    return {hit.cell[0] + hit.normal[0], hit.cell[1] + hit.normal[1], hit.cell[2] + hit.normal[2]};
}

// ---- MapPreview

Result<MapPreview> MapPreview::Create(const GridDocument& document) {
    MapPreview preview;
    if (auto applied = preview.Apply(document, {{}, true}); !applied) return Base::Err(std::move(applied).error());
    return preview;
}

Result<void> MapPreview::Apply(const GridDocument& document, const DocumentChanges& changes) {
    const std::vector<VM::VoxelPaletteEntry> before = map_ ? map_->index.palette : std::vector<VM::VoxelPaletteEntry>{};
    std::set<Vec3i> touched;
    if (changes.whole || !map_) {
        // Everything: the chunks there were and the chunks there are.
        auto baked = BakeMap(document);
        if (!baked && baked.error().code != ErrorCode::EmptyMap) return Base::Err(std::move(baked).error());
        if (map_)
            for (const auto& [at, chunk] : map_->chunks) touched.insert(at);
        map_.reset();
        if (baked) {
            for (const auto& [at, chunk] : baked->chunks) touched.insert(at);
            map_ = std::move(baked).value();
        }
    } else {
        // Cell edits leave the palette, the shapes, the origin and the cell size as they were (those are
        // whole-document changes), so RebakeChunks rebakes only these chunks, in place, and leaves the map as it was on
        // an error.
        touched = ChunksTouchedBy(changes.cells);
        if (touched.empty()) return {};
        const std::vector<Vec3i> keys(touched.begin(), touched.end());
        if (auto rebaked = RebakeChunks(document, *map_, keys); !rebaked) {
            if (rebaked.error().code != ErrorCode::EmptyMap) return Base::Err(std::move(rebaked).error());
            for (const auto& [at, chunk] : map_->chunks) touched.insert(at);
            map_.reset();
        }
    }
    const std::vector<VM::VoxelPaletteEntry>& after = map_ ? map_->index.palette : std::vector<VM::VoxelPaletteEntry>{};
    if (before != after) paletteDirty_ = true;
    dirty_.insert(touched.begin(), touched.end());
    return {};
}

MapPreview::Changes MapPreview::TakeChanges() {
    Changes out;
    for (const auto& at : dirty_) {
        std::optional<VM::VoxelGeometry> geometry;
        if (map_)
            if (const auto chunk = map_->chunks.find(at); chunk != map_->chunks.end())
                geometry = VM::ExpandVoxelChunk(chunk->second, map_->index);
        out.chunks.emplace(at, std::move(geometry));
    }
    dirty_.clear();
    if (paletteDirty_ && map_) out.palette = VM::ExpandVoxelPalette(map_->index);
    paletteDirty_ = false;
    return out;
}

// ---- files

Result<OpenedEditor> OpenEditor(const std::string& gridPath, const std::string& mapDirectory) {
    OpenedEditor opened;
    opened.files.grid.path = gridPath;
    opened.files.mapDirectory = mapDirectory;
    opened.files.mapIndex.path = mapDirectory + "/" + std::string(kMapIndexFile);
    auto grid = ReadFileIfPresent(gridPath, kMaxRead);
    if (!grid) return Base::Err(std::move(grid).error());
    auto index = ReadFileIfPresent(opened.files.mapIndex.path, kMaxRead);
    if (!index) return Base::Err(std::move(index).error());
    if (*grid) {
        auto parsed = ParseGrid(AsText(**grid));
        if (!parsed) return Base::Err(std::move(parsed).error());
        opened.document = std::move(parsed).value();
    } else {
        opened.document = NewGrid();
    }
    opened.files.grid.known = std::move(grid).value();
    opened.files.mapIndex.known = std::move(index).value();
    return opened;
}

Result<void> SaveEditor(EditorFiles& files, const GridDocument& document, const MapPreview& preview, const SaveMode mode) {
    // A map needs one filled cell (the voxel_map Module's rule): saving a grid without one is refused, so the grid on
    // disk never goes out of step with its map.
    if (!preview.Map()) return Refuse(ErrorCode::EmptyMap, "the map has no filled cell, so it cannot be saved; nothing was written");
    const std::string gridText = WriteGrid(document);
    // The map's texts first, so a map the Module refuses writes nothing.
    auto mapText = WriteMap(*preview.Map(), AsBytes(gridText));
    if (!mapText) return Base::Err(std::move(mapText).error());
    if (mode == SaveMode::Checked) {
        for (const EditorFile* file : {&files.grid, &files.mapIndex}) {
            auto now = ReadFileIfPresent(file->path, kMaxRead);
            if (!now) return Base::Err(std::move(now).error());
            if (*now != file->known) return Refuse(ErrorCode::FileChanged, file->path + " changed since it was opened or saved");
        }
    }
    if (auto written = WriteFileReplacing(files.grid.path, gridText); !written) return written;
    files.grid.known = BytesOf(gridText);
    const auto mapFailed = [](const std::string& what, const Error& cause) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, what + ": " + Base::Describe(cause)));
    };
    // SaveMap's steps, so map.json's known bytes follow as soon as it is replaced.
    const auto previous = ListedRegionFiles(files.mapDirectory);
    if (auto written = WriteRegionFiles(files.mapDirectory, *mapText); !written)
        return mapFailed("the grid was saved but its map was not", written.error());
    if (auto replaced = ReplaceMapIndex(files.mapDirectory, *mapText); !replaced)
        return mapFailed("the grid was saved but its map was not", replaced.error());
    files.mapIndex.known = BytesOf(mapText->index);
    if (auto removed = RemoveStaleRegionFiles(files.mapDirectory, *mapText, previous); !removed)
        return mapFailed("the map was saved but an old region file could not be removed", removed.error());
    return {};
}

} // namespace voxel_map_editor
