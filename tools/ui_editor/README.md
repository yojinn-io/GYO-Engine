# GYO UI Editor

Edits a game's screens: canvases and their elements (panels, images, text,
buttons, sliders, lists, text fields). It saves them in its own document
(`gyo.ui_source`): a `gyo.ui` document, read, checked and written by the ui
Module's codec, whose font and image files are named by paths relative to the
document's folder. Like a DCC tool, it knows no content root, catalog or id:
it reads and writes its own document, and AssetBuilder turns the document into
the game's `gyo.ui`. It also opens a game's `gyo.ui`, as an import.

One executable has the window and the command line (`info`, `validate`,
`roundtrip`).

## Build

```sh
cmake --preset dev -B build/target/_build/ui -DGYO_GAMES= -DGYO_TOOLS=ui_editor -DBUILD_TESTING=ON
cmake --build build/target/_build/ui --target gyo_ui_editor
```

The default variant is `gui` (window and command line), released in the
toolchain package (`release=true` in `config/tools.csv`).
`-DGYO_TOOLS=ui_editor:cli` builds the command line alone, without a window,
SDL or Dear ImGui.

## Window

```sh
gyo_ui_editor                         # a new document
gyo_ui_editor menu.ui_source.json     # a document
gyo_ui_editor pvp_menu.json           # a game's gyo.ui, imported
```

- **File**: New, Open, Save, Save as, Quit. Files are chosen in the system's
  dialog. New and Open with unsaved changes ask first: Save (through Save as
  when the document has no file; the replacement waits until it is saved),
  Don't Save, Cancel. Closing the window asks the same.
- **Hierarchy** (left): the canvases (add, remove) and the shown canvas's
  elements. Add an element of a kind (into the selected one), remove,
  duplicate, copy, paste, move up and down, drag onto another element or the
  canvas to move it in. Below: broken references, files not found, and files
  the preview could not read.
- **Canvas** (centre): the preview, the document as the game's UI draws it
  (world_ui and ui_render, into a render target the panel shows), with the
  fonts and images read from their files; a file that cannot be read, is not
  there or is not chosen yet is listed, an image of it drawn as a magenta and
  black checker and a text in its font not drawn. Click an element to select
  it; drag the gizmo's handles (anchors, pivot, body, edges, corners; Alt from
  the centre, Shift keeps the aspect); Snap rounds to the grid; the arrow keys
  move the selected element (Shift: ten pixels; one step while held). An
  element whose position or anchors are read from a binding or a list item, that
  is sized by its content, or whose size is held within limits has no gizmo (the
  panel says why): its rect is edited in the inspector. **Interactive**: the preview takes the
  mouse and the keys as the game would (buttons, sliders, lists, text fields);
  a slider's or a text field's value is kept in its binding until the
  document changes, and the last action is shown in the status line.
- **Inspector** (right): the element's rect (a drag is one step), an image's
  file (Choose...), and the element's, the canvas's and the declarations'
  `gyo.ui` text, applied through the operations below; the fonts' files.
- Edit: Undo, Redo (Ctrl+Z, Ctrl+Shift+Z), Copy, Paste, Duplicate, Remove
  (Ctrl+C, Ctrl+V, Ctrl+D, Delete); Ctrl+S saves, Ctrl+O opens. The keys wait
  while a text field is typed into.

## The document

```json
{
  "schema": "gyo.ui_source",
  "version": 1,
  "document": {
    "schema": "gyo.ui",
    "version": 7,
    "design_canvas": { "size": [1280.0, 720.0], "scale_mode": "fit" },
    "fonts": { "ui": "../fonts/NotoSansJP-Regular.ttf" },
    "default_font": "ui",
    "...": "the rest as gyo.ui; an image's texture_asset is a path too"
  }
}
```

- The outer object has `schema`, `version` and `document`, and no other
  member. `document` is a `gyo.ui` document: everything in it is the ui
  Module's to check, with all of its rules, but for two kinds of member that
  name files here instead of asset ids: the values of `fonts`, and every
  image element's `texture_asset` (in a list's template too). A
  `texture_asset` read from a binding or a list item names no file: it reads
  the game's asset ids, and the preview draws a checker in its place.
- The editor writes the document as the codec writes it (two-space
  indentation, a trailing newline); read and written again, it comes back
  byte for byte.
- Paths are relative to the document's folder, with `/`. The editor writes
  them with engine/io's `NativeReferenceTo` and reads them with
  `ResolveNativeReference`. A folder moved with its files still opens. A file
  on another drive has no such path, and the document is not saved there.
- A path that starts with `/` or a drive (`C:`), or has a `\` anywhere, on
  any system, or whose `..` go above the file system's root, names no file:
  the document still opens, the path is shown as a broken reference, is not
  read, and is written back as it was until that font or image is chosen
  again. Undo brings the mark back. Saved in another folder from which it
  would name a file, the document is refused there.
- A file the document names that is not there is told, not refused.
- Whether a path is content the game can load, and whether a file reads as a
  font or an image, is AssetBuilder's to check when it builds.

## A game's gyo.ui

A file whose `schema` is `gyo.ui` opens as an import: a document not saved
anywhere. Its fonts and images are asset ids, not files: they are kept as
written and shown as broken references ("not a file: an asset id from the
game's gyo.ui") until the file each stands for is chosen. They do not keep it
from being saved: written as they are, they are files not found when the
document is opened again. The import is saved as a `gyo.ui_source` only (a
name ending in `.ui_source.json`); the game's file is never written.

## Editing

- Elements are added by kind, with defaults; removed with everything below
  them; moved into another element or the canvas; duplicated; copied and
  pasted (new ids, `<id>_copy_<n>`). A focusable element (button, slider,
  text field) joins the canvas's focus order.
- An element's own members, a canvas's own members and the declarations
  (design canvas, fonts, colours, actions, bindings) are set from their
  `gyo.ui` text and checked by the codec as they are set. A member that needs
  a later `gyo.ui` version (a text field: 2; `radius`, `border`, `slice` and
  `show_value`: 9; an anchor read from a binding or a list item: 10; a
  `texture_asset` read from one: 11) raises the document's version.
- Frames, round corners and nine-part images are written in that text too,
  and drawn in the preview as the game draws them:

  ```json
  "radius": 8,
  "border": { "width": 1, "color": { "color": "line" } }
  ```

  A click selects an element by its rect, its round corners included.
- The codec checks the whole document again when it is saved.
- Undo and redo: each change is one step, a drag is one step, the newest 256
  states are kept.
- A save is refused when the file was changed by someone else since it was
  opened or saved, and writes that one file only.
- A new document's font, and a new image, name no file until one is chosen;
  saved before that, they are written as they are and are files not found
  when the document is opened again.

## Command line

```sh
gyo_ui_editor info menu.ui_source.json
gyo_ui_editor validate pvp_menu.json
gyo_ui_editor roundtrip menu.ui_source.json
```

- `info` on a document or a game's `gyo.ui`: its fonts, canvases and their
  elements, its broken references and the files it names that are not there.
- `validate` checks it as the editor opens it: the outer object, the `gyo.ui`
  document by the codec, its paths.
- `roundtrip` reads a document, writes it again in memory as the editor saves
  it and says whether the text comes back byte for byte.
- Files are only read.

Exit status: 0 done, 2 usage, 3 a file could not be read, 4 an invalid
document or path.

## Operations

The editor's operations are in one table (`ui.*`, engine/modules/shell): the
command line, the window and tests call the editor through it. `ui.set_element`
takes an element's `gyo.ui` object as JSON text; `ui.set_rect` sets an
element's anchors, pivot, position and size_delta (the gizmo, the arrow keys
and the inspector's rect fields call it; a drag is one transaction).
