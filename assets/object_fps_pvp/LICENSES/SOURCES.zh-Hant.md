# Object_FPS_PVP 資產的來源

依據：移植盤點（`games/object_fps_pvp/docs/porting-inventory.zh-Hant.md`）第 6 節；授權的決定見 HANDOFF `v8-arch-gyo2-pvp-assets-license`（使用者 2026-11-23「除了骨骼動畫，都是我自己做的。」）。

| 檔 | 來源 | 授權 |
|---|---|---|
| `audio/gun_shoot.wav`、`audio/gun_reload.wav`、`audio/hit_flesh.wav`、`audio/player_footstep.wav` | 使用者自己的混音（2026-10-30，master `assets/object_fps_pvp/audio/`） | 使用者本人製作 |
| `audio/door_open.wav`、`audio/door_close.wav` | 程式合成（`games/object_fps_pvp/sounds-src/door_sounds.py`，固定 seed，每次產出相同的位元組；2026-11-28 門線 `v8-arch-gyo2-interact-door`） | 產品自己製作 |
| `fonts/BIZUDPGothic-Regular.ttf` | BIZ UDPGothic | SIL OFL 1.1（`BIZUDPGothic-OFL.txt`） |
| `maps/*.json`、`maps/*.voxel_mesh.json` | 產品自己的資料（voxel 地圖編輯器烘出，master `assets/object_fps_pvp/maps/`） | 產品的資料 |
| `animations/ual_mannequin/UAL1_Standard.fbx` | Universal Animation Library（master `docs/object_fps_pvp/assets.zh-Hant.md` 附錄 A.3） | CC0 |
| `animations/ual_mannequin/UAL2_Standard.fbx` | Universal Animation Library 2 Standard（Quaternius，原始包的 `Unity/UAL2_Standard.fbx`；2026-11-30 使用者交付，`v8-arch-gyo2-ual2-standard`）。只放沒有 root motion 的 Standard FBX；`_RM`、glb 與女性 mannequin 留在原始檔 | CC0（原始包 `License.txt`：CC0 1.0 Universal） |
| `characters/player/models/Player_V20.fbx` | 使用者在 Blender 做的（2026-10-29 交付；2026-11-28 重新匯出，材質改成引用 `../textures/`） | 使用者本人製作 |
| `characters/player/textures/V08_*.png`（15 張） | 使用者 2026-11-28 交付：4×4 單色色塊，顏色等於舊版材質的底色 | 使用者本人製作 |
| `characters/player/arms/models/Arms.fbx` | 使用者 2026-11-28 交付（從舊的一體檔 `Nailer1_FPS.fbx` 拆出；2026-11-29 把 `Armature` 縮放改成 1 重新匯出）。手臂的網格與舊檔相同；**骨架的來源未確認**（根節點叫 `Mark23_Root`；使用者 2026-11-28 答「不確定」，`v8-arch-gyo2-weapon-model-apply`） | 網格：使用者本人製作；骨架：unrecorded |
| `characters/player/arms/textures/LowPoly_*.png` | 由舊 `Nailer1_FPS.fbx` 的單色材質轉成（2026-10-29），2026-11-28 搬到手臂資料夾 | 使用者本人製作 |
| `weapons/nailer_v2/viewmodel/models/Nailer_FPS.fbx` 與 `textures/Nailer1_D.png` | 使用者交付（2026-10-29；2026-11-28 拆成槍、手臂、片段三種檔；2026-11-29 `Armature` 縮放改成 1）；PNG 由交付的 JPG 轉成 | 槍的網格與貼圖：使用者本人製作；骨架：同 `Arms.fbx`，unrecorded |
| `weapons/nailer_v2/viewmodel/animations/Nailer_FPS_{Idle,Shoot,Reload,Draw,Hide}.fbx` | 使用者 2026-11-28 交付（從舊 `Nailer1_FPS.fbx` 拆出；2026-11-29 `Armature` 縮放改成 1 重新匯出）；**骨架與動畫的來源未確認**（同上，使用者答「不確定」） | unrecorded |
| `weapons/nailer_v2/world/models/Nailer_TPS.fbx` 與 `textures/Nailer2_D.png` | 使用者在 Blender 做的（2026-10-31；2026-11-28 重新匯出，貼圖路徑改成 `../textures/Nailer2_D.png`；2026-11-29 改成單位公尺、根物件縮放 1）；PNG 由 FBX 內嵌的 JPG 轉成 | 使用者本人製作 |
| `characters/player/*.json`、`weapons/**/*.json` | 產品自己的資料 | 產品的資料 |
| `rules/movement_rules.json`、`rules/damage_rules.json`、`rules/death_rules.json`、`weapons/weapons.json`、`weapons/*/weapon.json`、`items/**`、`modes/*.json`、`scenes/*.json`、`ui/hit_feedback.json`、`ui/doors.json`、`audio/sfx.json` | 產品自己的資料 | 產品的資料 |
