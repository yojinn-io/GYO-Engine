# Fixtures of the item editor's tests

`content/` is a content root as the item editor reads one.

- `items/` and `weapons/weapons.json` are copied unchanged from `assets/object_fps_pvp/` at commit 4f2596fcd.
- `characters/player/character.json` keeps only `equipment_slots` of `assets/object_fps_pvp/characters/player/character.json`
  at that commit: the editor reads nothing else of it.

The tests copy `content/` into the build tree before they change anything.
