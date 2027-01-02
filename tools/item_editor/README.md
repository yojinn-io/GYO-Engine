# GYO Item Editor

Edits an item database: for each item its text (name, counter, description), its
look (ground size, color, weapon file) and its numbers (stack, caliber, the slots
it fits, what it holds). It saves them in its own document (`gyo.item_db`), one
file for the whole database. It reads no catalog and writes nothing a game
reads: AssetBuilder turns the document into the game's data. One executable has
the window and the command line (`info`, `roundtrip`, `set`, `add`, `remove`).

## Build

```sh
cmake --preset dev -B build/target/_build/item-editor -DGYO_GAMES= -DGYO_TOOLS=item_editor -DBUILD_TESTING=ON
cmake --build build/target/_build/item-editor --target gyo_item_editor
```

The default variant is `gui` (window and command line), released in the
toolchain package (`release=true` in `config/tools.csv`).
`-DGYO_TOOLS=item_editor:cli` builds the command line alone, without a window,
SDL or Dear ImGui.

## Window

```sh
gyo_item_editor                                              # an empty database
gyo_item_editor assets/object_fps_pvp/items/items.item_db.json
```

The window's words are read as a command's (the document by position); a
first word that is no command and does not end in `.json` is refused as an
unknown command, and so is anything more.

- **File**: New database, Open, Save, Save as, Quit. Files are chosen in the
  system's dialog; "Stop waiting" lets a dialog that never answers go. A file
  may be anywhere: the editor has no content root. Whether the document and
  the files it names are the game's content is AssetBuilder's to judge, when
  it builds or checks them.
- **Records** (left): each record's id and name; a record whose weapon file is
  not there, or whose weapon reference names no file, is marked. Add a record
  (a plain one, or a copy of the one selected), move it up or down, or remove
  it. Removing asks first: what else names its id is not changed, and making
  the game's data without it is where that shows.
- **Record** (right): name, counter (the word a number of it is said with; the
  document may leave it out, a game may ask for it) and description; ground size, color and the weapon
  file (chosen in a dialog, shown as the document writes it); stack and
  caliber; the slots it fits; whether it holds other items, and its container
  slots. A field is applied when it is let go: one edit, one undo step.
- **Edit**: Undo (Ctrl+Z), Redo (Ctrl+Shift+Z).
- **Closing** with changes not saved asks first. A save is refused when the
  file was changed by someone else since it was opened or saved.

## The document

```json
{
  "schema": "gyo.item_db",
  "version": 1,
  "items": [
    {
      "id": "nail_ammo",
      "name": "Nails",
      "counter": "pcs",
      "description": "A box of nails.",
      "slots": [
        "pocket",
        "pack"
      ],
      "weapon": "../weapons/nailer_v2/weapon.json",
      "stack": 60,
      "caliber": "nail",
      "container": [
        {
          "name": "pack_1",
          "kind": "pack"
        }
      ],
      "ground_size": [
        0.2,
        0.12,
        0.15
      ],
      "color": [
        0.75,
        0.6,
        0.2
      ]
    }
  ]
}
```

- `id`, `name`, `slots` and `ground_size` are required; the others are not.
  Ids are not empty and appear once.
- `weapon` is a path relative to the document's folder, with `/` (Blender's
  `//`, glTF's URIs): written with the Engine's `NativeReferenceTo` and read
  with `ResolveNativeReference`
  (`engine/core/io/include/engine/io/fs/NativeFileSystem.hpp`; `..` first,
  then names), so a folder moved with its files still opens.
- A reference that names no file (starting with `/` or a drive, a `\`
  anywhere, on any platform, or `..` above the file system's root) does not
  stop the document from opening: it is kept as written, told (the window
  marks it, `info` and `inspect` say why), and written back as it was, until
  the weapon is set anew. Saving it as another file is refused when, from
  there, it would name a file. A document that is not JSON, or a field of the
  wrong form (an empty weapon among them), is still refused.
- Saving is refused only for a weapon with no path from the document's
  folder (another drive or share; the window marks it). Whether a reference
  is a content path under the content root (no `\`, `:`, control
  characters, `..` above the root) is AssetBuilder's to check, as it reads
  the document (`Asset::ResolveReferencePath`). A weapon file that is not
  there is told, not refused.
- `color` is three numbers from 0 to 1; `ground_size` three finite numbers;
  `stack` a whole number not below 0. `container` may be empty (the item holds
  things, none fit yet).
- What the game further requires (lengths, limits, which slots and kinds it
  knows, how fields go together) is AssetBuilder's to check.
- A member the format does not have is refused. The editor writes every number
  so it reads back bit for bit, and writes with two spaces of indent.

## Command line

```sh
cd assets/object_fps_pvp
gyo_item_editor info items/items.item_db.json
gyo_item_editor roundtrip items/items.item_db.json
gyo_item_editor set items/items.item_db.json nail_ammo stack 90
gyo_item_editor set items/items.item_db.json nail_ammo name '"Nails"'
gyo_item_editor set items/items.item_db.json nailer_v2 weapon '"weapons/nailer_v2/weapon.json"'
gyo_item_editor add items/items.item_db.json bolt_ammo --from nail_ammo
gyo_item_editor remove items/items.item_db.json rifle_ammo
```

- `info` lists the records and the files the document names that are not
  there; `roundtrip` reads the document and writes it again in memory: done
  when the text comes back byte for byte, exit status 4 when it does not.
  Both only read.
- `set`, `add` and `remove` open the document, make the one change and save
  it. A value is JSON: `90`, `'"Nails"'` (a string in quotes),
  `'[0.2, 0.1, 0.1]'`, `null` to remove a field that is not required. A
  weapon is a file of this machine (absolute, or relative to the working
  folder); the document writes it relative to its own folder.

Exit status: 0 done, 2 usage, 3 a file could not be read or written, 4 an
invalid document, value or path, a document `roundtrip` does not write back
byte for byte, or the file changed on disk.
