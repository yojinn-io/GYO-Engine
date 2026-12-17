# GYO AssetBuilder

Brings authors' files into a game's content and builds game data from authors'
documents. It reads and writes only files
(`docs/architecture/target/v2/asset-builder.zh-Hant.md`): it reads
`content.json`, its catalogs, the files they list, `asset_build.json`, the
documents it lists, the files a converter's parameters name, and the file
`import` is given (which may be outside the content root); it writes the
imported files, the outputs, the catalogs and the output record
`asset_build.outputs.json`, and removes the outputs a build no longer makes. No game is linked; a game reads
what it writes as it reads any content.

## Build

```sh
cmake --preset dev -B build/target/_build/ab -DGYO_GAMES= -DGYO_TOOLS=asset_builder -DBUILD_TESTING=ON
cmake --build build/target/_build/ab --target gyo_asset_builder
```

The executable is `build/target/toolchain/bin/gyo_asset_builder` (command line
only).

## import

```sh
gyo_asset_builder import --content assets/<product> --file reload.wav \
    --path audio/reload.wav --id <product>.audio.reload --type sound
```

- Copies the file to `--path` under the content root (nothing is copied when it
  already is that file) and adds or updates its entry in a catalog.
- A `sound` must be 48000 Hz PCM16 and a `model` must load under its
  `--settings` (a JSON object), as the game reads them. Other types are only
  registered.
- A new id goes to `--catalog` (a catalog `content.json` lists) or to the first
  one listed; an id already registered keeps its catalog, and only its `path`
  and `settings` change. Every other byte of the catalog stays.
- Refused, writing nothing: an id outside `a-z`, `0-9`, `.`, `_`, `-`, an id
  registered with another type, a path registered under another id, anything
  the catalog's rules refuse, and a path that is `content.json`,
  `asset_build.json`, a catalog or another asset's file (as the file system
  resolves it: `ReplacesKeptFile`).

## build and check

```sh
gyo_asset_builder build --content assets/<product> [--source <content path>]
gyo_asset_builder check --content assets/<product> [--source <content path>]
```

`asset_build.json` beside `content.json` lists what to build:

```json
{
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": "weapons/nailer/nailer.model_events.json",
      "outputs": {
        "anim_events": { "id": "<product>.anim_events.nailer", "path": "weapons/nailer/nailer.anim_events.json", "format": "gyo.anim_events", "version": 2 },
        "event_sounds": { "id": "<product>.event_sounds.nailer", "path": "weapons/nailer/nailer.event_sounds.json", "format": "gyo.event_sounds", "version": 2 }
      },
      "params": { "sound_settings": "audio/sfx.json" }
    }
  ]
}
```

- The converter is chosen by the source's `schema` and `version` and by every
  output's role, format and version. Its parameters are all required; others
  are refused.
- `build` makes every build first and writes only when all pass. An output with
  the same bytes is not written again. An output no catalog lists is
  registered as `text` in the first catalog; one listed elsewhere, or as
  another type, is refused. An output may not replace `content.json`,
  `asset_build.json`, a catalog, a build's source or another asset's file.
- An output a converter makes once per record (an item file per item) has
  `{id}` in its id and path, as `"object_fps_pvp.item.{id}"` at
  `"items/{id}/item.json"`; each record's id is put in its place, and the result
  is held to the same rules.
- `build` writes `asset_build.outputs.json` beside the manifest: what each
  source last made. What a source made and no longer makes (an item taken out
  of the database, or every output of a source the manifest no longer has, when
  every build is made) is taken out of its catalog and its file removed, so a
  changed id or path template moves the entries and the files. Only what the
  record names is removed; a catalog entry an author changed is refused, not
  changed. Do not edit the record by hand.
- A file a converter reads (a parameter's, an item's weapon) may not be one a
  build makes or takes out: it would be read as the last run left it.
- `check` says what `build` would change and writes nothing. Its reply's data
  is `{"up_to_date", "missing", "different", "unregistered", "stale",
  "record_outdated"}`; a catalog entry pointing elsewhere is refused as `build`
  refuses it.

Converters:

| source | outputs | params |
|---|---|---|
| `gyo.model_events` v1 | `anim_events` (`gyo.anim_events` v2), `event_sounds` (`gyo.event_sounds` v2) | `sound_settings`: the text file (a content path) whose `groups` the sound groups must be in; with no `groups` any group passes, as the game then skips the event sounds |
| `gyo.item_db` v1 | `list` (`object_fps_pvp.items` v1, the item table), `item` (`object_fps_pvp.item` v4, per record: its id and path have `{id}`) | `weapons`: the weapon table (a content path) an item's weapon must be listed in, relative to its folder; `character`: the character file whose `equipment_slots` kinds, with the items' container kinds, are the slot kinds an item may name |

Exit status: 0 done (check: up to date), 2 usage, 3 a file could not be read or
written, 4 refused (check: a build would change something).
