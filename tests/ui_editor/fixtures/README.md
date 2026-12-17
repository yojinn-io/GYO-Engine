# ui_editor test fixtures

- `pvp_menu.json`: a copy of the game's `assets/object_fps_pvp/ui/pvp_menu.json` (gyo2 `29b557b09`), a `gyo.ui`
  document. The import is tried on this copy: the tool and its tests do not read a game's files.
- `pvp_menu.ui_source.json`: `pvp_menu.json` imported, its font alias `ui` given the repository's test font
  (`tests/common/text/fonts/BIZUDPGothic-Subset.ttf`), and saved here by the editor: the example AssetBuilder can turn
  back into the game's document (font path to the font's id).
