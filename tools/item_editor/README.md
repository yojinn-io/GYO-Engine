# GYO Item Editor

Edits an item database: for each item its text (name, description), its look
(ground size, color, weapon file) and its numbers (stack, caliber, the slots it
fits, what it holds). It saves them in its own document (`gyo.item_db`), one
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
gyo_item_editor                                    # no content root yet
gyo_item_editor --content assets/object_fps_pvp     # an empty database under it
gyo_item_editor assets/object_fps_pvp/items/items.item_db.json --content assets/object_fps_pvp
```

The window's words are read as a command's (the document by position,
`--content` anywhere); a first word that is no command and has no `--content`
is refused as an unknown command. The examples name a document
(`items/items.item_db.json`) that is there once one is saved.

- **File**: Content root, New database, Open, Save, Save as, Quit. Files are
  chosen in the system's dialog; "Stop waiting" lets a dialog that never
  answers go. Every file is under the content root (the folder AssetBuilder's
  `--content` names): one outside it is refused when it is opened, chosen or
  saved to. Choosing a content root starts a new database there, the same
  root or another, as New database does: changes not saved are let go
  without asking (closing asks).
- **Records** (left): each record's id and name; a record whose weapon file is
  not there is marked. Add a record (a plain one, or a copy of the one
  selected), move it up or down, or remove it. Removing asks first: what else
  names its id is not changed, and making the game's data without it is where
  that shows.
- **Record** (right): name and description; ground size, color and the weapon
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
- `weapon` is a reference from the document to a file under the content root,
  read and written by the Engine's content paths
  (`engine/modules/asset/include/engine/asset/ContentPath.hpp`), as AssetBuilder
  and the game read them: relative to the document's folder, with `/`; `.` and
  `..` are taken out; absolute paths, `\`, `:`, control characters, empty
  names, `..` above the content root and a reference to the content root
  itself are refused. The editor writes the shortest form (`..` first,
  then names), so a content root moved with its files still opens. A weapon
  file that is not there is told, not refused.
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
gyo_item_editor info items/items.item_db.json --content .
gyo_item_editor roundtrip items/items.item_db.json --content .
gyo_item_editor set items/items.item_db.json nail_ammo stack 90 --content .
gyo_item_editor set items/items.item_db.json nail_ammo name '"Nails"' --content .
gyo_item_editor set items/items.item_db.json nailer_v2 weapon '"weapons/nailer_v2/weapon.json"' --content .
gyo_item_editor add items/items.item_db.json bolt_ammo --from nail_ammo --content .
gyo_item_editor remove items/items.item_db.json rifle_ammo --content .
```

- Every command is given the content root (`--content`); the document is under it.
- `info` lists the records and the files the document names that are not
  there; `roundtrip` reads the document and writes it again in memory: done
  when the text comes back byte for byte, exit status 4 when it does not.
  Both only read.
- `set`, `add` and `remove` open the document, make the one change and save
  it. A value is JSON: `90`, `'"Nails"'` (a string in quotes),
  `'[0.2, 0.1, 0.1]'`, `null` to remove a field that is not required. A
  weapon is a file of this machine under the content root (absolute, or
  relative to the working folder); the document writes it as a reference from
  itself.

Exit status: 0 done, 2 usage, 3 a file could not be read or written, 4 an
invalid document, value or path, a document `roundtrip` does not write back
byte for byte, or the file changed on disk.
