# Object_FPS_PVP 資產的來源

依據：移植盤點（`games/object_fps_pvp/docs/porting-inventory.zh-Hant.md`）第 6 節；授權的決定見 HANDOFF `v8-arch-gyo2-pvp-assets-license`（使用者 2026-11-23「除了骨骼動畫，都是我自己做的。」）。2026-11-29 更正手臂骨架與第一人稱動畫的來源：HANDOFF `v8-arch-gyo2-asset-sources-arms-nailer`（使用者「Arms 的手我是用cc0 授權的 模型來改的，唯一留下的只有骨骼動畫。」「Nailer 是我做的。」）。

| 檔 | 來源 | 授權 |
|---|---|---|
| `audio/gun_shoot.wav`、`audio/gun_reload.wav`、`audio/hit_flesh.wav`、`audio/player_footstep.wav` | 使用者自己的混音（2026-10-30，master `assets/object_fps_pvp/audio/`） | 使用者本人製作 |
| `audio/door_open.wav`、`audio/door_close.wav` | 程式合成（`games/object_fps_pvp/sounds-src/door_sounds.py`，固定 seed，每次產出相同的位元組；2026-11-28 門線 `v8-arch-gyo2-interact-door`） | 產品自己製作 |
| `audio/weapon_holster.wav`、`audio/weapon_draw.wav`、`audio/dry_fire.wav`、`audio/player_death.wav`、`audio/item_pickup.wav` | 程式合成的佔位（`games/object_fps_pvp/sounds-src/placeholder_sounds.py`，固定 seed，每次產出相同的位元組；2026-12-04 音效補齊 `v8-arch-gyo2-sound-fill`）；使用者之後換正式檔 | 產品自己製作 |
| `fonts/BIZUDPGothic-Regular.ttf` | BIZ UDPGothic | SIL OFL 1.1（`BIZUDPGothic-OFL.txt`） |
| `maps/*.json`、`maps/*.voxel_mesh.json` | 產品自己的資料（voxel 地圖編輯器烘出，master `assets/object_fps_pvp/maps/`） | 產品的資料 |
| `animations/ual_mannequin/UAL1_Standard.fbx` | Quaternius 的 Universal Animation Library [Standard]（https://quaternius.com/）。和使用者的 `Universal Animation Library[Standard].zip` 裡的 `Unity/UAL1_Standard.fbx` 逐位元組相同（SHA-256 `21b32d91…`）；同包的 `License.txt` 寫 CC0 1.0、「Models by @Quaternius」（2026-11-29 對照）。master `docs/object_fps_pvp/assets.zh-Hant.md` 附錄 A.3 | CC0 |
| `animations/ual_mannequin/UAL2_Standard.fbx` | Universal Animation Library 2 Standard（Quaternius，原始包的 `Unity/UAL2_Standard.fbx`；2026-11-30 使用者交付，`v8-arch-gyo2-ual2-standard`）。只放沒有 root motion 的 Standard FBX；`_RM`、glb 與女性 mannequin 留在原始檔 | CC0（原始包 `License.txt`：CC0 1.0 Universal） |
| `characters/player/animations/boxing_guard.fbx` | 衍生自上一列的 `UAL1_Standard.fbx`：2026-12-03 在 Blender 4.5.8 LTS 烘出（持握批 `v8-arch-gyo2-tp-holding`），只有 Armature 與四段片段（`Boxing_Idle_Loop`、`Boxing_Aim_Neutral`、`Boxing_Aim_Up`、`Boxing_Aim_Down`）。架式取 `Punch_Jab` 第 0 幀，疊上 `Idle_Loop` 的呼吸與 `Pistol_Aim_*` 的軀幹俯仰。烘的腳本、`.blend` 與紀錄在主 checkout 的 `build/art-source/object_fps_pvp/characters/player/boxing_guard/version01/`（不進 repo，使用者 2026-12-02）。輸出 SHA-256 `a3b4d15f…` | CC0（衍生自 UAL1） |
| `characters/player/models/Player_V20.fbx` | 使用者在 Blender 做的（2026-10-29 交付；2026-11-28 重新匯出，材質改成引用 `../textures/`） | 使用者本人製作 |
| `characters/player/textures/V08_*.png`（15 張） | 使用者 2026-11-28 交付：4×4 單色色塊，顏色等於舊版材質的底色 | 使用者本人製作 |
| `characters/player/arms/models/Arms.fbx` | 使用者 2026-11-28 交付（從舊的一體檔 `Nailer1_FPS.fbx` 拆出；2026-11-29 把 `Armature` 縮放改成 1 重新匯出）。網格：使用者把一個 Quaternius 的 CC0 模型（https://quaternius.com/）的手改成自己的，原模型只留下骨架與骨骼動畫（根節點叫 `Mark23_Root`）。使用者 2026-11-29：「https://quaternius.com/ 我用的任務行動骨骼來自這個。」套件名未確認：使用者的素材包（`~/Documents/3DModel`）裡沒有含 `Mark23` 的檔（`v8-arch-gyo2-asset-sources-arms-nailer`） | 網格：使用者本人製作；骨架：衍生自 Quaternius（套件名未確認），CC0 |
| `characters/player/arms/textures/LowPoly_*.png` | 由舊 `Nailer1_FPS.fbx` 的單色材質轉成（2026-10-29），2026-11-28 搬到手臂資料夾 | 使用者本人製作 |
| `weapons/nailer_v2/viewmodel/models/Nailer_FPS.fbx` 與 `textures/Nailer1_D.png` | 使用者交付（2026-10-29；2026-11-28 拆成槍、手臂、片段三種檔；2026-11-29 `Armature` 縮放改成 1）；PNG 由交付的 JPG 轉成 | 槍的網格與貼圖：使用者本人製作；骨架：同 `Arms.fbx`，衍生自 Quaternius（套件名未確認），CC0 |
| `weapons/nailer_v2/viewmodel/animations/Nailer_FPS_{Idle,Shoot,Reload,Draw,Hide}.fbx` | 使用者 2026-11-28 交付（從舊 `Nailer1_FPS.fbx` 拆出；2026-11-29 `Armature` 縮放改成 1 重新匯出）。骨架與骨骼動畫衍生自 `Arms.fbx` 的同一個 Quaternius 模型（https://quaternius.com/，套件名未確認） | 衍生自 Quaternius（套件名未確認），CC0 |
| `characters/player/arms/models/Punch_Arms_FPS.fbx` | 使用者 2026-12-04 交付（拳擊第一人稱素材，`v8-arch-gyo2-fists-fp-clips-delivered-seconds`；原檔在主 checkout 的 `build/art-source/punch-20261204/`）。`Arms.fbx` 的原比例與 53 根骨頭，調過右食指開口的皮膚頂點與左食指、右拇指開口的蒙皮權重；貼圖引用同資料夾旁的 `../textures/`（和 `Arms.fbx` 的三張逐位元組相同） | 同 `Arms.fbx`：網格使用者本人製作；骨架衍生自 Quaternius（套件名未確認），CC0 |
| `weapons/fists/viewmodel/animations/Punch_{Idle,Attack_Left,Attack_Right}.fbx` | 使用者 2026-12-04 交付（同上）。骨架同 `Arms.fbx`；兩拳參考 UAL1 的 `Punch_Jab`、`Punch_Cross`（README：Quaternius，CC0 1.0）。README 提的 `authoring/`（Blender 主檔與腳本）不在交付的壓縮檔 | 使用者本人製作；骨架衍生自 Quaternius（套件名未確認）、動作參考 UAL1，CC0 |
| `weapons/nailer_v2/world/models/Nailer_TPS.fbx` 與 `textures/Nailer2_D.png` | 使用者在 Blender 做的（2026-10-31；2026-11-28 重新匯出，貼圖路徑改成 `../textures/Nailer2_D.png`；2026-11-29 改成單位公尺、根物件縮放 1）；PNG 由 FBX 內嵌的 JPG 轉成 | 使用者本人製作 |
| `weapons/patchwood_ak/viewmodel/{models,animations,textures}/`、`weapons/patchwood_ak/world/{models,textures}/` | 使用者交付（`build/art-source/object_fps_pvp/weapons/patchwood_ak/version03/export/`，照原樣放；貼圖兩份照交付）；2026-11-28 回答「全部自己做的」（`v8-arch-gyo2-weapon-switch`）。第一人稱的片段同時帶手臂的骨架（根節點 `Mark23_Root`，和 `Arms.fbx` 同一副） | 槍的網格、貼圖與片段：使用者本人製作；片段裡的手臂骨架：同 `Arms.fbx`，衍生自 Quaternius（套件名未確認），CC0 |
| `characters/player/*.json`、`weapons/**/*.json` | 產品自己的資料 | 產品的資料 |
| `rules/movement_rules.json`、`rules/damage_rules.json`、`rules/death_rules.json`、`rules/death_training.json`、`rules/death_raid.json`、`rules/time_limit_raid.json`、`weapons/weapons.json`、`weapons/*/weapon.json`、`items/**`、`modes/*.json`、`scenes/*.json`、`ui/hit_feedback.json`、`ui/doors.json`、`ui/block_bodies.json`、`ui/lines.json`、`ui/focus_card.json`、`audio/sfx.json` | 產品自己的資料 | 產品的資料 |

更正（2026-11-29）：舊的一體檔 `Nailer1_FPS.fbx`（2026-11-28 拆檔前，已不在 repo）在移植盤點第 6 節記成「使用者本人製作」。其中的手臂骨架與第一人稱動畫衍生自上面的 Quaternius CC0 模型，不是本人製作；槍與手臂的網格才是本人製作。2026-11-28 至 29 這份表把骨架記成「unrecorded」，也以這次的更正為準。
