# model_viewer test fixtures

- `animated_triangle.fbx`: a triangle skinned to one node with one clip, `Take` (2/30 s). Copied from master
  (`tests/model_viewer/fixtures/animated_triangle.fbx`, `81290f06c`).
- `nailer_v2.model_events.json`: the events and sounds of the game's nailer_v2 first-person weapon written as a
  `gyo.model_events` document, as if it sat beside them in `assets/object_fps_pvp/weapons/nailer_v2/viewmodel/`.
  Made by hand from `viewmodel.anim_events.json` and `viewmodel.event_sounds.json` there and the paths their ids have
  in `asset_catalog.json` (gyo2 `40acc24b0`): the example AssetBuilder can turn back into them. `preview_mesh` is the
  model the game draws the weapon with (`object_fps_pvp.model.nailer_v2`), which those two files do not name. The
  files it names are not here; the viewer's tests read only its text. patchwood_ak's two files have the same shape.
