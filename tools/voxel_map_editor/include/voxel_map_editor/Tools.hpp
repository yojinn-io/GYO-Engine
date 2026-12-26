#pragma once

#include "voxel_map_editor/Editing.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// The editing tools of the window: Goxel's functions and interaction (modes, brush, shape, laser, plane), written for
// this editor's model of blocks, shapes and orientations. Only cell sets and their application; no ImGui, so every
// tool is tested on the CPU.
namespace voxel_map_editor {

// What an edit does to a cell (Goxel's modes): Add sets the cell to the chosen block and orientation, filled or not;
// Sub empties it; Paint gives a filled cell the chosen block and keeps its orientation, and leaves empty cells.
enum class EditMode : std::uint8_t { Add, Sub, Paint };

enum class BrushShape : std::uint8_t { Cube, Sphere, Cylinder };

inline constexpr int kMaxBrushSize = 16;

// The cells of one brush stamp of size 1 to kMaxBrushSize around centre. A cube is size^3 cells; a sphere and a
// (vertical) cylinder are the cells whose centres lie within the stamp's radius size / 2 of its centre (both inside
// that cube). An odd size is centred on the cell, an even size on its +X +Y +Z corner. Sorted, no repeats.
[[nodiscard]] std::vector<Vec3i> BrushCells(const Vec3i& centre, int size, BrushShape shape);

// A stroke from one stamp to the next: stamps along the straight line between the two centres (LineCells), so a fast
// drag, or Shift from the last stamp, leaves no gap. Sorted, no repeats.
[[nodiscard]] std::vector<Vec3i> StrokeCells(const Vec3i& from, const Vec3i& to, int size, BrushShape shape);

// The cells of a straight line from a to b, both included (3D Bresenham).
[[nodiscard]] std::vector<Vec3i> LineCells(const Vec3i& a, const Vec3i& b);

// The cells of a shape spanning the box from one corner cell to the other (both included): the box itself, or the
// sphere (ellipsoid) or vertical cylinder inscribed in it. Sorted, no repeats. Empty when the box has more than
// kMaxBoxCells cells.
[[nodiscard]] std::vector<Vec3i> ShapeCells(const Vec3i& corner, const Vec3i& other, BrushShape shape);

// The laser: the cells within the brush (cube of size) around each cell the ray walks through, up to maxCells along
// it, and stopping once it holds more than kMaxBoxCells cells. Sorted, no repeats.
[[nodiscard]] std::vector<Vec3i> LaserCells(const GridDocument& document, const GYO::Engine::Math::Ray& ray, int size,
                                            std::int32_t maxCells = kMaxPickCells);

// Applies a set of cells in a mode, as one stroke when none is open. Value is the chosen block and orientation (Add,
// and the block of Paint). Cells out of range are skipped. InvalidGrid for a value the grid cannot hold.
Result<void> ApplyCells(EditSession& session, std::span<const Vec3i> cells, EditMode mode, Cell value);

// The edit plane through a picked face: the layer of the cell beside the face (where a block placed on it would go),
// on the face's axis. nullopt for a hit on the plane itself or from inside a cell.
[[nodiscard]] std::optional<EditPlane> PlaneThrough(const PickHit& hit) noexcept;

} // namespace voxel_map_editor
