# GYO Voxel Map Editor

Edits a voxel map the way Goxel does and bakes it into the chunked map the
voxel_map Module loads (`gyo.voxel_map` and its `gyo.voxel_region` files). The
tool keeps its own source format, `gyo.voxel_grid`; each save writes the grid
and the map together. One executable has the window and the command line.

## Build

```sh
cmake --preset dev -B build/target/_build/map -DGYO_GAMES= -DGYO_TOOLS=voxel_map_editor -DBUILD_TESTING=ON
cmake --build build/target/_build/map --target gyo_voxel_map_editor
```

The default variant is `gui` (window and command line), the tool released in the
toolchain package (`release=true` in `config/tools.csv`); the executable is
`build/target/toolchain/bin/gyo_voxel_map_editor`.
`-DGYO_TOOLS=voxel_map_editor:cli` builds the command line alone, without a
window, SDL or Dear ImGui.

## Window

```sh
gyo_voxel_map_editor                                  # nothing open: File > Open grid or New grid
gyo_voxel_map_editor edit world.voxel_grid.json maps/world   # a grid and its map folder
```

A grid that does not exist is a new one. File > Open grid and New grid ask for
the grid, then for the map folder (each save writes both). File > Import .gox
replaces the map with a Goxel file's visible layers (`import-gox`'s defaults),
as one step that Ctrl+Z takes back. Opening another grid is refused while there
are unsaved edits: save or undo them first. Closing with unsaved edits asks
first.

A save is checked: if the grid or `map.json` changed on disk since it was opened
or last saved, nothing is written and the window offers to reload from disk or
to overwrite. A grid with no filled cell is not saved (a map needs one). The
grid is written first, then the map; each file is replaced
whole (written beside it, then renamed), so a file is never half written.

### Keys (Goxel's)

| Key | Does |
| --- | --- |
| B | Brush: drag to draw; the shape (cube, sphere, cylinder) in the panel |
| Shift+click (brush) | A line from the last point of the previous stroke |
| `[` `]` | Brush size down, up (held: repeats) |
| S | Shape: drag from corner to corner |
| L | Laser: drag to cut along the view (always takes away) |
| P | Plane: click a face to put the edit plane on it |
| C, or Ctrl+click in any tool but the laser | Picker: take the block and orientation of a cell |
| T / R / G | Mode: add, sub, paint |
| PgUp / PgDn | The edit plane one cell along its axis |
| Q / E | The block's orientation: a quarter turn about its up axis |
| Shift+Q / Shift+E | The block's up axis: previous, next |
| Ctrl+Z | Undo (during a drag: the drag is put back) |
| Ctrl+Shift+Z, Ctrl+Y | Redo |
| Ctrl+S | Save |
| Esc | Put the drag back |
| 1 / 3 / 7 (or the keypad's) | View from the front, the right, the top |
| 0 (or the keypad's) | Frame the whole map |
| Middle drag | Rotate the camera |
| Right drag, Shift+middle drag | Pan |
| Wheel | Zoom (between two cells and the whole map; "lock zoom" turns it off) |
| Arrow keys | Rotate the camera (held) |

On macOS Cmd works where Ctrl is written.

- **Snap**: "volume" puts the pointer on the cells' faces, "plane" on the edit
  plane (axis and layer in the panel). With both on, whichever the pointer's ray
  meets first.
- **Blocks**: select a block to draw with; Add block, Remove block (refused
  while a cell uses it); name, colour and shape, applied with "Apply block". Each
  is one undo step.
- **Draw distance**: chunks farther than it from the camera's target (zoomed
  out, 1.5 times the camera's distance), outside the view, or past the 2000
  nearest the target are not drawn. An edit rebakes only the
  chunks it touched.

Not in this version: Goxel's line tool, extrude, selection, move, symmetry and
the free camera.

### First open (unsigned builds)

The toolchain package is not signed.

- **macOS**: the first time, Control-click (or right-click) the executable in
  Finder and choose Open, then Open again. On recent macOS, if no Open button is
  shown, open System Settings > Privacy & Security and choose "Open Anyway"
  under the message about `gyo_voxel_map_editor`. From Terminal,
  `xattr -d com.apple.quarantine gyo_voxel_map_editor` does the same for one
  file.
- **Windows**: SmartScreen may say "Windows protected your PC": choose "More
  info", then "Run anyway". The executable is a console program: started from
  Explorer it opens a console window next to the editor, where its messages go.
- **Linux**: `chmod +x gyo_voxel_map_editor` if the archive lost the executable
  bit. The window needs a display (X11 or Wayland); the commands do not.

## Command line

`gyo_voxel_map_editor --help` lists the commands: `build-map`, `verify-map`,
`inspect`, `inspect-map`, `catalog`, `import-boxes`, `import-gox` and
`synthesize`. They run without a display in either variant.

Exit status: 0 done, 1 an input the formats refuse, 2 usage, 3 a file could not
be read or written, 4 `verify-map` found a different map.
