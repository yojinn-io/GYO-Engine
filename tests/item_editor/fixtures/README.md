# Fixtures of the item editor's tests

`shipped/` is a folder as an author keeps an item database in a game's assets (`assets/<game>/`).

- `items/items.item_db.json` is the editor's document (gyo.item_db, version 1) with the five items of
  `assets/object_fps_pvp/items/` at commit 51860340f written as its records, in the order of their `items.json`, and the
  `counter` those files have had since version 6. It is
  in the layout the editor writes, so reading and writing it gives back the same bytes. AssetBuilder can take it as the
  example of the document against the game's files.
- `weapons/nailer_v2/weapon.json` stands in for the weapon file the first record names: the editor only looks whether
  it is there. The second weapon (`patchwood_ak`) is left out on purpose, to be a file the document names that is not
  there.

The tests copy `shipped/` into the build tree before they change anything.
