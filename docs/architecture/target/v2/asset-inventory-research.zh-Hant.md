<!-- batch: v2-asset-inventory-research -->
# 素材總盤點：研究（`v8-research-asset-inventory`）

2026-12-03。研究卡（GYO2 重建主會話開；使用者原話「開一張卡盤點聲音和貼圖、模型、動畫」）。模型／檔位 Opus／high。**只做研究**：不改程式、不下載素材、不改任何宣告。

查的版本：`gyo2` db68bb5c（#384 換槍已合併）。開著的 PR 讀的是各自分支的最新 head（2026-12-03 fetch）：#397 `claude/gyo2-unarmed-punch`、#404 `claude/gyo2-save-loadout`、#410 `claude/gyo2-tp-holding-22749a`、#411 `claude/gyo2-merchant`（修訂 2）、#412 `claude/gyo2-monster-ai-research-010289`（修訂 4）、#414 `claude/gyo2-safehouse-research-3e0811`、#416 `claude/gyo2-cutscene-ca25f2`、#417～#420（渲染 C～F）、#421 `claude/gyo2-safehouse-phase1-e785a1`、#422 `claude/gyo2-map-is-map`、#423 `claude/gyo2-anim-inventory`。已合併的研究 #380（`weapon-model-research.zh-Hant.md`）、#409（`tp-holding-research`，經 #423 引用）。

逐項確認用的清單：[`asset-inventory-checklist.zh-Hant.csv`](asset-inventory-checklist.zh-Hant.csv)（UTF-8 帶 BOM；欄位：確認、對象、片段、現況、類型、優先；一列一個素材，動畫照 #423 的列展開；使用者 2026-12-03 要的格式）。日文版：[`asset-inventory-checklist.ja.csv`](asset-inventory-checklist.ja.csv)（同列序、同格式；使用者 2026-12-04 要的）。**之後以外部的版本為準**：使用者 2026-12-04 起在 repo 外管理這份清單，repo 裡的兩個 CSV 是當天的快照、不再更新。

動畫這一類**不重做**：直接引用 #423（`anim-inventory-research.zh-Hant.md`）第 2 節的列號（F／T／W／N／M／C），本份只補 #423 沒涵蓋的兩列（第 2.4 節）。

---

## 0. 結論先講

### 0.1 用遊戲的例子

小林進訓練圖。撿起射釘槍開一槍：聽到的是使用者混的 `gun_shoot.wav`。按 `2` 換 AK、壓住左鍵：**聽到的還是射釘槍的聲音**，換彈也是射釘槍的換彈聲——兩把槍共用同一個開槍 cue（`SoundCues.hpp:18`）與同一個換彈檔（兩把的 `viewmodel.event_sounds.json` 都指 `object_fps_pvp.audio.gun_reload`）。收起槍、空手揮拳：第一人稱還沒有拳頭的片段（使用者在 Blender 做），揮空沒有聲音；打中別人時播的是 `hit_flesh`（和槍打中同一個 cue）。他走到靶子前：靶子、門、地上的槍和彈藥都是色塊盒子。天空是一個固定的底色（`ClientWorld.cpp:203`）。

到了安全屋：商人是盒子（使用者定的），按 E 開交流頁、再開交易頁——頁面是文字列表，沒有物品圖示，也沒有任何 UI 音效。全員開門後播出發的過場：鏡頭是 Blender 做的相機動畫（還沒有），門打開可以借現有的 `door_open.wav`。

正式地圖的怪物先是方塊：移動、攻擊、受擊、死亡、掉落都照做，但沒有任何一種怪物聲音被任何宣告要求。

### 0.2 結論

- **訓練圖（P1）真正缺的素材只有六樣**：拳頭的第一人稱三段（#423 F12～F14）、拳頭揮空聲（S7）、AK 自己的開槍聲與換彈聲（S2、S4，現在借射釘槍的）、AK 第三人稱的靜止持槍姿勢（#423 T27，現在借手槍片段）。P1 後段再加第三人稱槍上的 `grip_l`／`muzzle` 節點（O7，左手 IK G3 要；兩個 TPS 檔都沒有）。這些都由使用者準備（第 3 節）。
- **貼圖在 P1、P2 都不缺**：角色與武器的貼圖都在；準星、命中標記、受擊方向是程式畫的；HUD 是文字。缺的十項全部沒有宣告要（特效、天空、圖示、地圖材質）。
- **模型在 P1、P2 只有盒子佔位**：靶子、門、地上物品、彈藥、倉庫箱都是 `BoxModel`；商人與第一隻怪物照使用者的決定維持盒子／方塊（#423 Q4、Q5）。沒有宣告要把這些盒子換成正式模型。
- **聲音是四類裡最缺的一類**：39 列裡已有 7、佔位 5、缺 26。缺的大多是「一般 FPS 都有、但 GYO 沒有任何宣告要」的：拔收槍、空扣、撿起、UI、玩家死亡、彈著、環境音、背景音樂、怪物的叫聲。要不要排，是第 7 節的 Q1。
- **要 Engine 機制才做得到的**：P1 一個都沒有。已排的有聲音的起始偏移（#416 `audio-offset`）、貼圖壓縮 KTX2（#419 F1）、天空盒與 IBL（#417 C3）、粒子／拖尾／貼花（#418 E1～E3）、過場相機動畫（#416 `model-node-track`）。**沒排的**：背景音樂與長環境音的串流／壓縮格式（audio Replacement Criteria 1）、混音分組與 ducking（同 RC 2）、voice 的搶占（RC 9）、voxel 地圖的材質貼圖（`VoxelPaletteEntry` 只有六面顏色）。第 5 節。

### 0.3 數量摘要

| 類別 | 列出 | 已有 | 佔位 | 缺 | 不要 | P1 缺（含佔位要換） | 出處 |
|---|---|---|---|---|---|---|---|
| 聲音 | 39 | 7 | 5 | 26 | 1 | 4（S2、S4、S7、S8） | 第 2.1 節 |
| 貼圖 | 24 | 11 | 0 | 10 | 3 | 0 | 第 2.2 節 |
| 模型 | 18 | 6 | 5 | 3 | 4 | 1（O7，P1 後段） | 第 2.3 節 |
| 動畫 | #423 的 73 列＋本份 2 列 | #423：35（含素材有、沒接 8） | #423：6 | #423：23＋本份 2＝25 | #423：9 | 4（F12～F14、T27 換佔位） | #423 第 0.3 節；本份第 2.4 節 |

數法：「已有」＝在 `gyo2` 上、有地方載入或播放；「佔位」＝能用、但是借別的檔或盒子；「缺」＝沒有檔或沒有接上；「不要」＝使用者決定不做或明寫不做。「缺」裡優先是「—」的，是**沒有任何宣告或決定要它**、列出來讓使用者看見的（同 #423 的數法）。#423 的「素材有、沒接」（8 列）在上表的「已有」裡；#423 自己的數：已有 27＋素材有沒接 8＋佔位 6＋缺 23＋不要 9＝73。

---

## 1. 現況

`assets/object_fps_pvp/` 共 170 個檔（50 PNG、19 FBX、6 WAV、1 TTF、91 JSON 等）。授權來源的總表在 `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md`（以下簡稱 SOURCES）。

### 1.1 聲音

| 檔 | 規格（本卡用 Python `wave` 讀） | catalog id | 用在哪 | 程式位置 | 授權來源 |
|---|---|---|---|---|---|
| `audio/gun_shoot.wav` | 2 ch、48 kHz、16 bit、0.32 s | `object_fps_pvp.audio.gun_shoot` | cue `local_shot`（音量 0.8）、`remote_shot`（1.0、最遠 200 m）；**兩把槍共用** | `ClientWorld.cpp:1292`（自己）、`:1294`（別人，空間化） | 使用者自己的混音（SOURCES 第 1 列） |
| `audio/gun_reload.wav` | 2 ch、48 kHz、16 bit、0.958 s | `…audio.gun_reload` | 換彈的動畫事件 `magazine_in`（Nailer 1.887 s、AK 1.727 s，提前 `sync_seconds` 0.33 s 播）；**兩把槍共用** | `ClientWorld.cpp:1062-1071`；讀法 `:2704-2706` | 同上 |
| `audio/hit_flesh.wav` | 2 ch、48 kHz、16 bit、0.365 s | `…audio.hit_flesh` | cue `hit_taken`（自己被打，0.9）、`hit_confirmed`（打中別人，0.5、最遠 40 m） | `ClientWorld.cpp:1316`、`:1323` | 同上 |
| `audio/player_footstep.wav` | 2 ch、48 kHz、16 bit、0.179 s | `…audio.player_footstep` | cue `footstep`（1.2、30 m）、`landing`（1.8、40 m）：**落地借腳步聲** | `ClientWorld.cpp:1298-1306`；步距 `sfx.json` 的 `stride_distance` 1.5 m | 同上 |
| `audio/door_open.wav` | 2 ch、48 kHz、16 bit、0.55 s | `…audio.door_open` | cue `door_open`（0.9、25 m） | `InteractionView.cpp:175`、`ClientWorld.cpp:1277` | 程式合成（`games/object_fps_pvp/sounds-src/door_sounds.py`，固定 seed） |
| `audio/door_close.wav` | 2 ch、48 kHz、16 bit、0.3 s | `…audio.door_close` | cue `door_close`（1.0、25 m） | 同上 | 同上 |
| `audio/sfx.json`（version 5） | — | `…audio.settings` | 八個 cue 的檔與音量、空間化參數（`reference_distance` 3 m、`minimum_gain` 0.08、遮擋 `occluded_gain` 0.25）、步距 | `SoundCues.cpp:39-44`（`ParseSoundSettings`） | 產品的資料 |
| `weapons/*/viewmodel/viewmodel.event_sounds.json` | — | `…event_sounds.<weapon>.viewmodel` | 動畫事件 → 聲音（兩把都只有 `magazine_in` → `gun_reload`） | `ClientWorld.cpp:575-576`（載入） | 產品的資料 |

播放的路：遊戲把 cue 換成左右增益（`present::HeardGains`，`SoundCues.hpp:59-68`：距離衰減＋等功率平移＋遮擋只降增益），經 `AU::Submitter::Play` 交給 Engine 的混音器（`ClientWorld.cpp:2892-2896` 建提交口）。cue 的種類是固定的 enum 八個（`SoundCues.hpp:18`），**沒有「每把武器一個開槍聲」**——#397 第 4.8 節要把它改成由武器的定義帶。

### 1.2 貼圖

| 檔 | 尺寸 | 用在哪 | 程式位置 | 授權來源 |
|---|---|---|---|---|
| `characters/player/textures/V08_*.png`（15 張） | 4×4 單色 | 第三人稱玩家身體（`Player_V20.fbx` 的材質引用） | `ClientWorld.cpp:847-859`（`MeshOf`：材質有貼圖就載入，沒有就用 base color） | 使用者本人（SOURCES；2026-11-28 交付，顏色＝舊材質底色） |
| `characters/player/arms/textures/LowPoly_{Skin,Glove,Skin_Shadow}.png` | 4×4 單色 | 第一人稱手臂 | 同上 | 使用者本人 |
| `weapons/nailer_v2/viewmodel/textures/Nailer1_D.png` | 1024×1024 | 第一人稱 Nailer | 同上 | 使用者本人 |
| `weapons/nailer_v2/world/textures/Nailer2_D.png` | 1024×1024 | 第三人稱 Nailer | 同上 | 使用者本人 |
| `weapons/patchwood_ak/viewmodel/textures/*.png`（15 張） | 11 張 768×384、4 張 4×4 | 第一人稱 AK | 同上 | 使用者本人（`v8-arch-gyo2-weapon-switch`） |
| `weapons/patchwood_ak/world/textures/*.png`（15 張） | 同上；**和第一人稱那 15 張逐位元相同**（本卡 `cmp` 抽查 `Iron.png`） | 第三人稱 AK | 同上 | 使用者本人（SOURCES：「貼圖兩份照交付」） |
| `fonts/BIZUDPGothic-Regular.ttf` | — | 所有 UI 與 HUD 文字 | `ClientWorld.cpp:442-472`（`TextPicture`） | SIL OFL 1.1 |
| 地圖的顏色（不是檔） | 調色盤每項六面各一色 | voxel 地圖 | `ClientWorld.cpp:436-438`（`PaletteOf` → `ExpandVoxelPalette`）、`:771-773`（`Nearest` 取樣）；`VoxelMap.hpp:95-101` | 產品的資料（訓練圖 `pvp_arena` 只有一項 `wall`；`biome` 21 項、`kiriyu_extraction_250m` 24 項） |
| 準星、命中標記、受擊方向點、紅閃（不是檔） | — | HUD | `ClientWorld.cpp:485`（`Crosshair` 的 `Shape2d`）、`:495-552`；參數 `ui/hit_feedback.json` | 程式畫 |
| 天空（不是檔） | — | 清除色 `{120, 150, 180}` | `ClientWorld.cpp:203`、`:1724` | 程式 |
| Engine 的開機 logo | — | 開場 | `engine/modules/boot_logo/include/engine/boot_logo/BootLogoModule.hpp:16`（`assets/gyo_boot_logo.png`，在程式裡） | Engine |

所有角色與武器只用 base color（`_D`）；**沒有任何 `_N`（法線）或 `_ORM`**，雖然 `StandardMaterial` 已能讀（渲染總宣告第 7 節，`render-pipeline-declaration.zh-Hant.md:251-254`）。

### 1.3 模型

| 檔 | 用在哪 | 程式位置 | 授權來源 |
|---|---|---|---|
| `characters/player/models/Player_V20.fbx` | 第三人稱玩家身體、hitbox 的骨頭 | `ClientWorld.cpp:561`；`CharacterRig.hpp:57-82` | 使用者在 Blender 做的 |
| `characters/player/arms/models/Arms.fbx` | 第一人稱手臂（所有武器共用） | 各 `*_viewmodel.json` 的 `arms_model_asset_id` | 網格：使用者本人；骨架：衍生自 Quaternius CC0（**套件名未確認**，SOURCES） |
| `weapons/nailer_v2/viewmodel/models/Nailer_FPS.fbx` | 第一人稱 Nailer | `ClientWorld.cpp:574` | 使用者本人（骨架同 `Arms.fbx`） |
| `weapons/nailer_v2/world/models/Nailer_TPS.fbx` | 第三人稱 Nailer，掛 `hand_r` | `ClientWorld.cpp:563` | 使用者本人 |
| `weapons/patchwood_ak/viewmodel/models/Patchwood_AK_FPS.fbx` | 第一人稱 AK | `ClientWorld.cpp:574` | 使用者本人 |
| `weapons/patchwood_ak/world/models/Patchwood_AK_TPS.fbx` | 第三人稱 AK（`world/character.json` 的 `grip`） | `ClientWorld.cpp:563` | 使用者本人 |
| `animations/ual_mannequin/UAL{1,2}_Standard.fbx` | 動畫庫（UAL2 沒有人用，#423 第 1.1 節） | `CharacterRig.cpp:210-233` | Quaternius CC0 |
| 靶子、門扇、地上的物品與彈藥（不是檔） | `BoxModel`（色塊盒子）；地上物品的大小與顏色寫在 `items/*/item.json` 的 `ground` | `TargetView.cpp:63`、`InteractionView.cpp:75`、`GroundView.cpp:90`；`client/BoxModel.cpp:11-42` | 程式 |

兩個 TPS 檔都**沒有** `grip_l`、`muzzle` 節點：本卡用 `strings` 掃 FBX 的節點名，兩個都沒有命中（只是掃字串，沒有用 FBX loader 逐節點確認）。#380 第 1.2 節對 `Nailer2_TPS.fbx` 也記「沒有槍口、沒有握點」。

### 1.4 動畫

照 #423 第 1 節，不重抄。要點：第三人稱 16 個 role 都指 UAL1；第一人稱 Nailer 5 段、AK 6 段（`Charge` 不播）；拳頭的第一人稱 0 段。

### 1.5 素材的交付規格（現有的契約；使用者準備素材時照這個）

| 類別 | 規格 | 出處 |
|---|---|---|
| 聲音 | **WAV、整數 PCM 16 bit、48000 Hz、1 或 2 聲道**；其他取樣率是 `InvalidClip`（Engine 不重取樣） | `engine/modules/audio/include/engine/audio/WavLoader.hpp:14-18`；`AudioFormat.hpp:10-11`；`audio.zh-Hant.md` 第 6 節 |
| 貼圖 | PNG 交件；後綴 `_D`（顏色）、`_E`（自發光）、`_N`（法線，切線空間、OpenGL 慣例 Y+）、`_ORM`（R＝AO、G＝roughness、B＝metallic）；打包時轉 KTX2（#419 F1） | `render-pipeline-declaration.zh-Hant.md:251-254`；#419 `render-pipeline-f-declaration.zh-Hant.md` 第 11 行 |
| 模型 | FBX；公尺、+Y 上；根物件縮放 1（2026-11-29 起 `Armature` 縮放改 1 重新匯出的慣例） | `model.zh-Hant.md` 第 3 節（`:43`、`:91`）；SOURCES |
| 第一人稱片段 | 每段一個 FBX、只帶骨架與一個動作、骨架照 `Arms.fbx` 53 根不改；檔名 `<武器>_FPS_<動作>.fbx` | #397 第 4.7.1 節（`unarmed-punch-declaration.zh-Hant.md:311-320`） |
| 第三人稱武器 | `<Weapon>_TPS.fbx`：網格＋ Empty `muzzle`、`grip_l`；原點在右手握把 | #380 第 14 節（`weapon-model-research.zh-Hant.md:195`、`:243`） |

---

## 2. 需求總表

欄位：**類別｜對象｜素材｜用在哪個功能或批（出處）｜現況｜誰提供｜優先**。

- **現況**：已有／佔位／缺／不要（定義見第 0.3 節）。
- **誰提供**：使用者／卡片程序生成（照 `door_sounds.py`、#410 烘拳擊架式的先例）／付費素材／還沒定。只有使用者已經說過的才寫「使用者」；其他是本卡的建議，標「（建議）」。
- **優先**：P1 訓練圖、P2 安全屋、P3 正式地圖（HANDOFF `v8-arch-gyo2-core-first-training-safehouse`）；「—」＝沒有任何宣告或決定要它。

### 2.1 聲音

**武器**

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| S1 | Nailer | 開槍 | cue `local_shot`／`remote_shot`（`sfx.json`；`ClientWorld.cpp:1292-1294`） | 已有（`gun_shoot.wav`） | 使用者 | P1 |
| S2 | AK | 開槍 | 同上；#397 第 4.8 節把開槍聲改成「由武器的定義帶」，AK 就要自己的一個 | **佔位**：借 S1（兩把共用 cue，`SoundCues.hpp:18`）；AK 是全自動、冷卻 0.1 s（`weapons/patchwood_ak/weapon.json`），0.32 s 的聲音會疊 3～4 個 | 使用者（建議） | P1 |
| S3 | Nailer | 換彈 | 動畫事件 `magazine_in`（`viewmodel.event_sounds.json`；`ClientWorld.cpp:1062-1071`） | 已有（`gun_reload.wav`） | 使用者 | P1 |
| S4 | AK | 換彈 | 同上（AK 的 `event_sounds` 已是獨立一份） | **佔位**：指到 S3 的同一個檔；AK 的換彈 2.0 s，聲音 0.958 s | 使用者（建議） | P1 |
| S5 | 每把槍 | 拔槍、收槍 | 換槍（#384 已合併；`hide_seconds`／`draw_seconds`）。沒有宣告要聲音 | 缺 | 還沒定 | — |
| S6 | 每把槍 | 空扣扳機 | 沒有空扣的行為（彈匣空時不開槍）；沒有宣告 | 缺 | 還沒定 | — |

**拳頭**（#397）

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| S7 | 拳頭 | 揮空 | #397 第 4.8 節「拳頭沒有聲音素材＝不播」、第 7 節「揮拳、打中的音效素材（沒有素材；本批只讓拳頭不播槍聲）」——有素材時另加 | 缺 | 使用者（建議） | P1 |
| S8 | 拳頭 | 打中 | 同上 | **佔位（本卡推論，未實跑）**：揮拳也寫 `ShotRecord`（#397「揮拳就是一槍」，`unarmed-punch-declaration.zh-Hant.md:236`），所以 `hit_confirmed` 會照樣播 `hit_flesh`（`ClientWorld.cpp:1311-1318`） | 使用者（建議） | P1 |

**身體**

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| S9 | 玩家 | 腳步 | cue `footstep`（`FootstepTracker`，`SoundCues.hpp:82-95`） | 已有 | 使用者 | P1 |
| S10 | 玩家 | 落地 | cue `landing` | 佔位：同 S9 的檔、音量 1.8 | 還沒定 | — |
| S11 | 玩家 | 依地面種類的腳步（混凝土、金屬、木、草、水） | 沒有宣告。地圖的調色盤沒有表面種類（`VoxelPaletteEntry` 只有 `name` 與六面顏色，`VoxelMap.hpp:95-101`） | 缺 | 還沒定 | —（P3 時考慮） |
| S12 | 玩家 | 受擊（自己） | cue `hit_taken`（`HitTakenSounds`，`SoundCues.hpp:73-75`） | 已有（`hit_flesh.wav`） | 使用者 | P1 |
| S13 | 玩家 | 打中確認 | cue `hit_confirmed`；遠處聽不到是使用者 11-26 的決定（`ClientWorld.cpp:1311-1313` 的註解） | 已有（同 S12 的檔） | 使用者 | P1 |
| S14 | 玩家 | 爆頭的打中確認 | 命中標記已分頭部顏色（`hit_feedback.json` 的 `head_color`）；聲音沒有宣告 | 缺 | 還沒定 | — |
| S15 | 玩家 | 死亡 | 沒有 cue、沒有宣告 | 缺 | 還沒定 | — |
| S16 | 世界 | 彈著（子彈打到牆） | 渲染 E 的例子是火花＋曳光＋彈孔（#418 `render-effects-declaration.zh-Hant.md:71`），沒有產品批要它，也沒提聲音 | 缺 | 還沒定 | — |

**互動**

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| S17 | 門 | 開 | cue `door_open`（#375） | 已有 | 卡片程序生成（已做） | P1 |
| S18 | 門 | 關 | cue `door_close` | 已有 | 同上 | P1 |
| S19 | 地上物品 | 撿起 | I2 的撿起（`world/Pickups.hpp`）；沒有 cue、沒有宣告 | 缺 | 還沒定 | — |
| S20 | 地上物品 | 丟下 | 同上 | 缺 | 還沒定 | — |
| S21 | 商人 | 交流（按 E 開交流頁） | #411 修訂 2（`merchant-declaration.zh-Hant.md:149-152`）只有圖、提示、頁面，沒提聲音 | 缺 | 還沒定 | —（P2 時考慮） |
| S22 | 商人 | 交易成功 | #411 交易頁（`:174`：點一列＝拿、結果行）；沒提聲音 | 缺 | 還沒定 | — |
| S23 | 商人 | 交易失敗（買不起、背包滿） | 同上 | 缺 | 還沒定 | — |
| S24 | UI | 按鈕（點擊、滑過） | 主選單、大廳、房間、暫停、交流、交易、倉庫各頁；沒有宣告 | 缺 | 還沒定 | — |
| S25 | 倉庫 | 倉庫箱開關、放進取出 | #414 S4 倉庫頁（`safehouse-prep-phase-research.zh-Hant.md:247`）；沒提聲音 | 缺 | 還沒定 | — |

**環境、過場、音樂**

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| S26 | 安全屋 | 環境音（循環） | 混音器已能整段 loop（`Mixer.hpp:50-54`，`v8-arch-gyo2-sdl-a` G2）；沒有宣告 | 缺 | 還沒定 | —（P2 時考慮） |
| S27 | 正式地圖 | 環境音（風、遠處） | 沒有宣告 | 缺 | 還沒定 | —（P3 時考慮） |
| S28 | 過場 | 安全屋出發的過場的聲音 | #416 `product-deploy-shot`：「門打開的軌……音效的種類（Q8 A：用 `audio-offset` 的起始偏移續播）」（`cutscene-declaration.zh-Hant.md:353`） | 佔位：門的部分可借 S17；過場自己的聲（鏡頭拉遠時的風、腳步）缺 | 還沒定 | P2（等 S1） |
| S29 | 主選單 | 背景音樂 | 沒有宣告 | 缺 | 還沒定 | — |
| S30 | 安全屋 | 背景音樂 | 沒有宣告 | 缺 | 還沒定 | — |
| S31 | 正式地圖 | 背景音樂（戰鬥、撤離倒數） | 沒有宣告 | 缺 | 還沒定 | — |

**怪物（每個種類一份；#412）**

#412 的 M1～M5（`monster-ai-research.zh-Hant.md:573-603`）與方塊的功能表（第 2.2.8 節）**都沒有寫聲音**；方塊受擊時「只有命中標記與聲音」（`:223`），那個聲音是 S13。下面照 DOOM 3 與 Source 的最小集（第 4 節）列，讓使用者看見。聽覺（怪物聽到槍聲）是 Match 的 Message（`:381`），不是素材。

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| S32 | 怪物 | 待機／巡邏 | M1 生成、M2 巡邏（DOOM 3 `snd_ambient`、Source `IdleSound`） | 缺 | 還沒定 | —（P3） |
| S33 | 怪物 | 發現玩家（警覺） | M2 感知（Source `AlertSound`） | 缺 | 還沒定 | —（P3） |
| S34 | 怪物 | 移動（腳步、爬行） | M2 移動 | 缺 | 還沒定 | —（P3） |
| S35 | 怪物 | 攻擊（出招） | M2 近戰（Source `AttackSound`） | 缺 | 還沒定 | —（P3） |
| S36 | 怪物 | 攻擊打中、揮空 | M2 近戰（DOOM 3 `snd_hit`／`snd_miss`） | 缺 | 還沒定 | —（P3） |
| S37 | 怪物 | 受擊 | M1 被打（DOOM 3 `snd_pain_*`、Source `PainSound`）；現在播 S13 | 缺 | 還沒定 | —（P3） |
| S38 | 怪物 | 死亡 | M1 死亡（DOOM 3 `snd_death`、Source `DeathSound`） | 缺 | 還沒定 | —（P3） |

**不要**

| # | 對象 | 素材 | 理由 | 現況 |
|---|---|---|---|---|
| S39 | 商人 | 說話（語音） | #423 Q4 B：外觀維持盒子、身體不動；交流頁是文字（#411 第 4.4 節）。沒有宣告要語音 | 不要（現在） |

### 2.2 貼圖

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| X1 | 玩家身體 | `V08_*.png` 15 張 | 第三人稱（第 1.2 節） | 已有（4×4 單色，使用者的畫風） | 使用者 | P1 |
| X2 | 手臂 | `LowPoly_*.png` 3 張 | 第一人稱 | 已有 | 使用者 | P1 |
| X3 | Nailer 第一人稱 | `Nailer1_D.png` | 同上 | 已有 | 使用者 | P1 |
| X4 | Nailer 第三人稱 | `Nailer2_D.png` | 同上 | 已有 | 使用者 | P1 |
| X5 | AK 第一人稱 | 15 張 | 同上 | 已有 | 使用者 | P1 |
| X6 | AK 第三人稱 | 15 張（和 X5 逐位元相同） | 同上 | 已有 | 使用者 | P1 |
| X7 | 角色與武器 | `_N`、`_ORM` | Engine 已支援（B4）；沒有宣告要 | 不要（現在） | — | — |
| X8 | 地圖 | 調色盤的顏色 | voxel 地圖（第 1.2 節） | 已有（資料，不是檔） | 使用者（地圖編輯器） | P1 |
| X9 | 地圖 | 材質貼圖（磚、木紋、地面） | 沒有宣告；要 Engine 機制（第 5.3 節 E-T4） | 缺 | 還沒定 | —（P3 時考慮，Q4） |
| X10 | HUD | 準星 | 程式畫（`ClientWorld.cpp:485`） | 已有（不需要檔） | — | P1 |
| X11 | HUD | 命中標記、受擊方向、紅閃 | 程式畫（`hit_feedback.json`） | 已有（不需要檔） | — | P1 |
| X12 | HUD | 彈藥、血量、提示文字 | 字型（BIZ UDPGothic） | 已有 | — | P1 |
| X13 | UI | 物品圖示（商店頁、倉庫頁、背包格） | #411 的交易頁是文字列表（`fixed_step_list`，`merchant-declaration.zh-Hant.md:174`）；#397 第 4.8 節「不加圖示」；沒有宣告要圖示。UI 文件已有 `image` 元素（`UiDocument.hpp:141`）；列表的每一列能不能帶各自的圖，**未確認** | 缺 | 還沒定 | —（Q2） |
| X14 | UI | 武器圖示（HUD 武器欄、擊殺訊息） | 沒有宣告 | 缺 | 還沒定 | — |
| X15 | 特效 | 槍口火光 | 渲染 E1 粒子＋加色混合（#418）；第一人稱定義已有 `muzzle`（`patchwood_ak_viewmodel.json`）；沒有產品批要 | 缺 | 卡片程序生成（建議：簡單的放射漸層） | — |
| X16 | 特效 | 彈著火花（`spark_D`） | #418 E1 的例子（`render-effects-declaration.zh-Hant.md:71`） | 缺 | 卡片程序生成（建議） | — |
| X17 | 特效 | 曳光的漸層 | #418 E2 的例子 | 缺 | 卡片程序生成（建議） | — |
| X18 | 特效 | 彈孔貼花（`_D`，可加 `_N`） | #418 E3 的例子 | 缺 | 使用者或付費素材（還沒定） | — |
| X19 | 特效 | 血（粒子或貼花） | 沒有宣告 | 缺 | 還沒定 | — |
| X20 | 天空 | `sky.hdr`（等距柱狀 HDR，一張） | #417 C3：建置時由處理器烘成天空、diffuse、specular 三個 KTX2（`-render-c-q` Q-C3-1 A；`render-c-shadow-environment-declaration.zh-Hant.md:296`）；現在是清除色 | 缺 | 付費或免費素材（還沒定；CC0 的 HDR 天空很多，下載要使用者同意） | —（P3 室外地圖時考慮） |
| X21 | UI | 主選單背景、遊戲 logo | 沒有宣告 | 缺 | 還沒定 | — |
| X22 | 商人 | 外觀貼圖 | #423 Q4 B：維持盒子 | 不要 | — | — |
| X23 | 怪物 | 外觀貼圖 | #423 Q5：方塊，之後使用者給 | 不要（現在） | 使用者（之後） | — |
| X24 | 開場 | 開機 logo | Engine 內建（`BootLogoModule.hpp:16`；作者可換自己的） | 已有 | Engine | P1 |

### 2.3 模型

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| O1 | 玩家 | `Player_V20.fbx` | 第三人稱身體、hitbox | 已有 | 使用者 | P1 |
| O2 | 手臂 | `Arms.fbx` | 第一人稱（所有武器共用） | 已有 | 使用者 | P1 |
| O3 | Nailer | `Nailer_FPS.fbx` | 第一人稱 | 已有 | 使用者 | P1 |
| O4 | Nailer | `Nailer_TPS.fbx` | 第三人稱 | 已有 | 使用者 | P1 |
| O5 | AK | `Patchwood_AK_FPS.fbx` | 第一人稱 | 已有 | 使用者 | P1 |
| O6 | AK | `Patchwood_AK_TPS.fbx` | 第三人稱 | 已有 | 使用者 | P1 |
| O7 | 第三人稱的每把槍 | Empty `grip_l`（左手握點）、`muzzle`（槍口） | G3 左手 IK（#423 T29、#380 第 14 節 `weapon-model-research.zh-Hant.md:157`）；第三人稱槍口火光也要 `muzzle` | **缺**：兩個 TPS 檔都沒有（第 1.3 節，`strings` 掃描） | 使用者（#380 第 14 節的匯出步驟） | P1 後段（G3） |
| O8 | 拳頭 | 模型 | 第一人稱只有手臂（#397 第 4.7 節 I1：`model_asset_id` 改選填） | 不要 | — | — |
| O9 | 地上的槍 | 模型 | I2 撿起；現在是 `item.json` 的 `ground` 色塊盒子（`GroundView.cpp:90`）。用現有的 TPS 模型代替盒子是遊戲層的改法，沒有宣告 | 佔位（盒子） | 還沒定（TPS 模型可沿用） | — |
| O10 | 彈藥（釘子、步槍彈） | 模型 | 同上 | 佔位（盒子） | 還沒定 | — |
| O11 | 靶子 | 模型 | 訓練圖的靶子（`TargetView.cpp:63`） | 佔位（盒子） | 還沒定 | — |
| O12 | 門 | 門扇模型 | 訓練圖、安全屋的門（`InteractionView.cpp:75`；轉動是 `Transform`，不用骨骼） | 佔位（盒子） | 還沒定 | — |
| O13 | 倉庫箱 | 模型 | #414 S1 scene 的 `stash` 組（「位置、外觀」，`safehouse-prep-phase-research.zh-Hant.md:295`）；照商人、靶子的畫法會是盒子 | 佔位（盒子，本卡推論） | 還沒定 | — |
| O14 | 任務白板 | 模型 | 任務系統未排（#414 第 12 節，`:734`） | 缺 | 還沒定 | — |
| O15 | 商人 | 模型＋骨架 | #423 Q4 B：維持盒子（#411 第 4.1 節 `ShowMerchants`） | 不要（盒子） | — | — |
| O16 | 第一隻怪物 | 模型＋骨架 | #423 Q5：方塊佔位，功能照做；之後使用者給模型與動畫（#412 第 2.2.7 節） | 不要（現在，方塊） | 使用者（之後） | P3 |
| O17 | 掠奪者、Boss | 模型 | #412 M5；「掠奪者用不用玩家的身體，等使用者給的素材」（#423 M8） | 缺（未定） | 還沒定 | —（P3 後段） |
| O18 | 安全屋道具（桌、櫃、燈） | 模型 | 沒有宣告；安全屋地圖照現在的做法是 voxel 地圖（本卡推論，#414 沒寫安全屋用什麼做） | 不要（現在） | — | — |

### 2.4 動畫（引用 #423，只補沒涵蓋的）

**引用**：#423 第 2 節的 73 列（F1～F19、T1～T37、W1～W3、N1～N3、M1～M8、C1～C3）照原樣，數量見 #423 第 0.3 節。和本份其他類別相關的對應：

| #423 列 | 和本份的關係 |
|---|---|
| F3、F8（換彈）的事件 `magazine_in` | 觸發 S3、S4 |
| F12～F14（拳頭的第一人稱） | 和 S7、S8 是同一批（#397 第 4 步）的素材 |
| T27（AK 靜止持槍姿勢） | 和 O7 是同一個 TPS 交件流程（Blender 匯出） |
| T29（左手握護木） | 要 O7 的 `grip_l` |
| N1～N3（商人） | 和 O15、S39 一起「不要」 |
| M1～M8（怪物） | 和 O16、S32～S38 一起，P3 |
| C1（出發過場的相機） | 和 S28 一起，P2 |

**本份補的**（#423 沒列）：

| # | 對象 | 素材 | 用在哪（出處） | 現況 | 誰提供 | 優先 |
|---|---|---|---|---|---|---|
| A1 | 第一人稱手臂 | 按 E（開門、和商人交流、開倉庫箱）、撿起的手臂動作 | #423 只列第三人稱的 T31、T32；第一人稱按 E 時手臂不動。沒有宣告 | 缺 | 還沒定 | — |
| A2 | 方塊怪物 | 受擊閃色（材質顏色的曲線，不是骨骼） | #412 第 2.2.7 節：方塊受擊「不播動作，只有命中標記與聲音（日後可加閃色）」（`monster-ai-research.zh-Hant.md:223`） | 缺 | 卡片程序生成（程式，不是素材檔） | —（P3） |

---

## 3. 使用者要準備的素材（照急迫程度）

只列使用者已經答應準備的，或沒有使用者就做不出來的。每一項附交件規格（第 1.5 節）。

| 順序 | 素材 | 對應列 | 為什麼急 | 交件規格 |
|---|---|---|---|---|
| 1 | 拳頭第一人稱三段：`Fists_FPS_Idle`、`Fists_FPS_Punch_L`、`Fists_FPS_Punch_R` | #423 F12～F14 | #397 第 4 步（第一人稱）在等素材；訓練圖空手時現在看不到拳頭 | #397 第 4.7.1 節（骨架照 `Arms.fbx` 53 根、只帶動作、30 fps） |
| 2 | AK 的開槍聲、換彈聲 | S2、S4 | 訓練圖拿 AK 時現在播射釘槍的聲音；#397 的「開槍聲由武器帶」落地後就有地方放 | WAV PCM16、48 kHz、1 或 2 聲道；開槍聲建議短於 0.1 s 的冷卻或接受疊音（全自動） |
| 3 | 拳頭的揮空聲、打中聲 | S7、S8 | 訓練圖空手揮拳現在沒有聲音（揮空）或播槍的打中聲（打中，本卡推論） | 同上 |
| 4 | AK 第三人稱的**靜止**持槍姿勢 FBX | #423 T27 | 訓練圖裡別人拿 AK 現在擺手槍的姿勢（#409 T2） | #410 第 3.1 節 AK 的表與 `:434`（使用者在 Blender 做，交來只改指向；UAL mannequin 骨架、取第 0 幀，`:108`） |
| 5 | 兩個 TPS 檔加 Empty `grip_l`、`muzzle` | O7 | G3 左手 IK（P1 後段）要握點；第三人稱的槍口火光要槍口 | #380 第 14 節的匯出步驟（`weapon-model-research.zh-Hant.md:243`） |
| 6 | 8 方向移動片段（走、跑各一組；蹲的看素材） | #423 T11、T12 | 使用者 #423 Q1「素材我來準備」；未排批，素材到了才開 | 同 UAL mannequin 骨架、無 root motion（同 UAL Standard） |
| 7 | 多段死亡片段 | #423 T16 | 使用者 #423 Q3「素材我來找」；未排批 | 同上 |
| 8 | 出發過場的相機動畫 FBX（＋過場要的聲音） | #423 C1、S28 | P2：#416 `product-deploy-shot` 等安全屋 S1 | #416 Q4 B（Blender 的相機節點動畫；fov 不從 FBX 讀） |
| 9 | 第一隻怪物的模型與片段（替換方塊） | O16、#423 M1～M7 | P3；使用者 #423 Q5「後續我會給你替換用的模型和動畫」 | 片段集跟種類走（#412 U1 A）；方塊期間的部位名照舊就不用改規則表（#412 `:243`） |

---

## 4. 別家怎麼分（AGENTS §2.1）

問題：FPS 的「最小可玩」聲音與貼圖怎麼分組、由誰觸發。本機有的是 DOOM 3（11 個檔的節選）、Source SDK 2013（7 個檔的節選）、Bevy、Godot、Kira、miniaudio。**本機沒有**：Source 的武器聲表（`weapon_parse.h` 的 `WeaponSound_t`、`scripts/game_sounds_*.txt`）、DOOM 3 的 `.def` 與 `.sndshd`，所以「每把槍有哪幾種聲音」在兩家都**未確認**，下面只用讀得到的。

### 4.1 聲音

| 主題 | DOOM 3 | Source SDK 2013 | Bevy／Godot／Kira／miniaudio | GYO 現況 |
|---|---|---|---|---|
| 聲音的鍵 | 實體定義裡的 `snd_*` 鍵：`MatchPrefix("snd_")` 預載（`doom3-files/neo/game/Actor.cpp:685-688`） | 腳本音名 `NPC_HeadCrab.Pain` 等，`PrecacheScriptSound` 預載（`source-sdk-2013-files/src/game/server/hl2/npc_headcrab.cpp:2409-2417`） | Bevy：`AudioPlayer`＋`PlaybackSettings`（`bevy/crates/bevy_audio/src/audio.rs:35-60`） | `sfx.json` 的 cue 名＋每把武器的 `event_sounds.json`（第 1.1 節） |
| 腳步依地面 | `snd_footstep_<表面種類>`，沒有就退回 `snd_footstep`（`Actor.cpp:2406-2413`） | 未確認（本機沒有） | — | 一種腳步（S9）；調色盤沒有表面種類（S11） |
| 受擊 | 依剩餘血量分四級 `snd_pain_small`～`huge`（`Actor.cpp:2238-2245`） | `PainSound`（`npc_headcrab.cpp:2476-2484`） | — | 一種（S12） |
| 怪物每種的最小集 | `snd_ambient`（`ai/AI.cpp:911`）、`snd_death`（`:3375`）、近戰 `snd_hit`／`snd_miss`（`:4246-4254`、`:4346-4389`）、`snd_chatter`（`:4581-4585`） | 頭蟹：Idle、Alert、Pain、Die、Attack、Bite（`npc_headcrab.cpp:2409-2415`、`:2458-2521`） | — | 沒有（S32～S38） |
| 混音分組 | 聲道 `SND_CHANNEL_VOICE`、`_BODY`、`_AMBIENT`（`Actor.cpp:2238`、`:2415`；`AI.cpp:911`）：同一實體同一聲道的新聲音取代舊的 | `CHAN_WEAPON` 等聲道（`npc_headcrab.cpp:1509`） | Godot：bus 0 一定是 `Master`（`godot/servers/audio/audio_server.cpp:766-767`、`:1345`）；Kira：sub track 與 spatial sub track（`kira/crates/kira/src/manager.rs:117-131`）；miniaudio：`ma_sound_group_init`（`miniaudio/miniaudio.h:11490`）；Bevy：只有 `GlobalVolume`（`bevy_audio/src/volume.rs:10`），沒有 bus | 只有主增益（`Mixer.hpp:215`）＋每個 voice 的增益；不搶占（第 5.3 節） |
| 空間化 | （聲音系統在引擎，本機沒有那部分） | — | Bevy：`PlaybackSettings::spatial`＋`SpatialListener`（`audio.rs:57`、`:173`）；Godot：`AudioStreamPlayer3D` 的衰減模型、`area_mask`、Doppler（`godot/scene/3d/audio_stream_player_3d.h:52`、`:78`、`:104`、`:121`）；Kira：spatial track＋listener（`kira/crates/kira/src/track/sub/spatial_builder.rs:21`、`listener/handle.rs:12`）；miniaudio：`ma_sound_set_spatialization_enabled`（`miniaudio.h:1351`） | 遊戲算左右增益（`SoundCues.hpp:59-68`）；混音器的約定「方向與距離由使用者換成增益」（`Mixer.hpp:35-36`） |
| 檔案格式 | — | — | Bevy：wav、vorbis、flac、mp3 都是 feature（`bevy_audio/Cargo.toml:42-49`）；Kira：streaming sound（`kira/crates/kira/src/sound/streaming.rs`） | 只有 WAV PCM16 48 kHz、整個載入（第 1.5 節） |

**讀出來的分法**：

1. **聲音的鍵掛在「誰發出」上**（實體定義或武器定義），程式只約定名字、缺了退回通用的那一個（DOOM 3 的腳步、#423 Q2 已採的 `pain_<部位>` 也是同一招）。GYO 的 `event_sounds.json` 已是這個形；開槍聲還是全域 cue，#397 第 4.8 節要改成掛在武器上——方向一致。
2. **怪物的最小集**兩家一致：待機、警覺（或閒聊）、受擊、死亡、攻擊（含打中與揮空）。這就是 S32～S38。
3. **分組**：老引擎用「聲道」（同一實體同一聲道互相取代），中介軟體用 bus／track。GYO 兩者都沒有；作者能在遊戲層做「聲道取代」（記住 handle、`Stop` 舊的），bus 要 Engine（第 5.3 節）。
4. **最小可玩的範圍**：Bevy 的第一人稱範例（`bevy/examples/camera/first_person_view_model.rs`）**一個聲音或貼圖檔都不載入**，全部是程式產生的形狀——Engine 的範例不定「最小素材集」；最小集是遊戲定的，所以本份照 GYO 的宣告列，別家只當對照。

### 4.2 貼圖

| 主題 | Bevy | Godot | GYO |
|---|---|---|---|
| 交件與打包 | 離線壓縮是 asset processor 的 saver（#419 引 `bevy_image/src/compressed_image_saver/mod.rs:112`）；KTX2＋zstd | 匯入時轉 VRAM 壓縮、法線圖與 mip 是每張圖的匯入設定（#419 引 `editor/import/resource_importer_texture.cpp:125-145`） | 照 Godot 的「匯入時轉」＋Bevy 的 KTX2（#419 F1，`-render-f-q`）；PNG 交件 |
| 天空與 IBL | `Skybox`、`EnvironmentMapLight` 要 glTF-IBL-Sampler 產的 KTX2（#417 引 `bevy_light/src/probe.rs:242-271`） | — | 一張 `.hdr` → 建置時烘三個 KTX2（#417 C3） |
| 粒子、貼花 | hanabi（本機沒有）；`ForwardDecal`（#418 引 `bevy_pbr/src/decal/forward.rs:28-47`） | `CPUParticles3D`、`Decal`（#418 引 `scene/3d/cpu_particles_3d.h:40-160`、`scene/3d/decal.h:35-60`） | #418 E1～E3 |

貼圖這一類的機制都已有卡（渲染 C、E、F）；缺的只是素材本身，且都沒有產品批要。

---

## 5. 缺口分三種

### 5.1 只缺素材（路已經有）

| 素材 | 接法 | 列 |
|---|---|---|
| AK 開槍、換彈聲 | 換彈：改 AK 的 `event_sounds.json` 指新檔（只改資料）；開槍：#397 第 4.8 節落地後只改資料 | S2、S4 |
| 拳頭揮空、打中聲 | #397 第 4.8 節：「揮拳、打中的音效有素材時另加」 | S7、S8 |
| 安全屋環境音 | 混音器整段 loop（`Mixer.hpp:50-54`） | S26 |
| UI、撿起、交易、倉庫的音效 | 遊戲在對應的 System 呼叫 `Submitter::Play`（同門的 cue） | S19～S25 |
| 拳頭第一人稱片段、AK 持槍姿勢、8 方向、多段死亡 | #423 第 4.1 節 | F12～F14、T27、T11、T16 |
| TPS 槍的 `grip_l`、`muzzle` | Blender 加 Empty、重新匯出 | O7 |
| 天空 `.hdr` | #417 C3 的處理器（實作後） | X20 |
| 火光、火花、曳光、彈孔的貼圖 | #418 E1～E3（實作後） | X15～X18 |

### 5.2 要遊戲層的程式（作者能處理，Engine 不改）

| 缺口 | 做法 | 列 |
|---|---|---|
| 開槍聲掛在武器上 | #397 第 4.8 節已排 | S2、S7 |
| 拔收槍、空扣、玩家死亡、爆頭確認的 cue | `SoundCue` 加值、`sfx.json` 加列；空扣要先有「彈匣空時扣扳機」的行為 | S5、S6、S14、S15 |
| 依地面種類的腳步與彈著聲 | 調色盤的 `name` 是「工具的意思」（`VoxelMap.hpp:96`），遊戲可以約定它帶表面標籤，照 DOOM 3 的「有就用、沒有退回」 | S11、S16 |
| 同一實體的聲音互相取代（聲道） | 記住 `SoundHandle`、`Stop` 舊的再 `Play`（`Mixer.hpp:160`） | S2（全自動疊音） |
| 音量分組（主音量、音效、音樂） | 每個 cue 帶群組名，`Play` 前乘群組的係數；只做得到「送出時的音量」，已在播的聲音要改就 `SetGain` | Q3 |
| 怪物的聲音 | 種類資料帶 `snd_*` 對照（照 DOOM 3），Client 照同步的動作狀態播 | S32～S38 |
| 方塊受擊閃色 | Client 改材質顏色 | A2 |

### 5.3 要 Engine 機制

| 代號 | 缺口 | 現況 | 已排／未排 | 出處 |
|---|---|---|---|---|
| E-A1 | 聲音從中段播（起始偏移） | `PlayRequest{clip, at, gain, loop}` 沒有偏移 | **已排**：#416 `audio-offset`（Q8 A） | `cutscene-declaration.zh-Hant.md:40`、`:96` |
| E-A2 | 串流、壓縮格式（背景音樂、長環境音） | 只有整個載入的 PCM16。一首 2 分鐘的立體聲 48 kHz 約 23 MB 記憶體（2×2 bytes×48000×120），WAV 檔同大 | **未排**；碰到就是 audio Replacement Criteria 1（交使用者決定修還是重建） | `audio.zh-Hant.md:184` |
| E-A3 | 混音分組（bus）、ducking、濾波（遮擋現在只降增益） | 只有主增益與每個 voice 的增益 | **未排**；Replacement Criteria 2 | `audio.zh-Hant.md:185`；`SoundCues.hpp:38-40` |
| E-A4 | voice 搶占、虛擬 voice | `maxVoices` 預設 32、滿了丟掉並記數（不搶占） | **未排**；Replacement Criteria 9。正式地圖 #412 M3 要量 10／50／200 隻怪物——怪物的腳步與叫聲加上全自動的槍，32 個夠不夠**沒量** | `Mixer.hpp:22`；`audio.zh-Hant.md:192` |
| E-A5 | 聲音跟著遊戲暫停或時間倍率 | 混音器不認得遊戲時間（DI 3） | **未排**；Replacement Criteria 2 的補充。單人暫停頁已有（`GamePage::Paused`），暫停時正在播的聲音照播 | `audio.zh-Hant.md:185` |
| E-A6 | World 端的 audio Module | 遊戲自己把 `Submitter` 包成 Resource | 未排；#416 判「音效的種類放遊戲」，現在不需要 | `cutscene-declaration.zh-Hant.md:41`、`:201` |
| E-T1 | 貼圖壓縮 KTX2（BC7、BC5）＋mip | 只有 RGBA8、1 層 | **已排**：#419 F1（第 1 波） | `-render-f-q`、`-render-c1-copy-f1-cvtt` |
| E-T2 | 天空盒、IBL（cube、浮點貼圖、建置時烘焙） | 清除色 | **已排**：#417 C3 | `-render-c-q` |
| E-T3 | 粒子、拖尾、貼花 | 沒有 | **已排**：#418 E0～E3 | `-render-e-q` |
| E-T4 | voxel 地圖的材質貼圖 | `VoxelPaletteEntry` 只有六面顏色（`VoxelMap.hpp:95-101`），展開成調色盤圖、每面取一個 texel（`:223`、`:241-247`） | **未排**；和〈機制層總覽〉的「地圖 mesh 轉化」（歸屬未判）有交集 | `rebuild-batch-plan.zh-Hant.md` 機制層總覽 |
| E-M1 | 過場的相機（節點）動畫軌 | — | **已排**：#416 `model-node-track` | #423 第 4.3 節 |
| E-M2 | 沒有骨架的種類的 hitbox | 玩家的形狀都掛骨頭 | 遊戲層（`CharacterRig.cpp`），#412 M1 處理；不是 Engine | #412 第 2.2.7 節 `:247-250` |

---

## 6. 本卡自判（不問，寫明理由，使用者可推翻）

1. **聲音的「優先」照宣告，不照「一般 FPS 都有」**：沒有宣告要的一律「—」（同 #423 的數法）。理由：使用者 12-02 定了先後，排進哪一期是使用者的事；要不要補是 Q1。
2. **盒子佔位的優先也是「—」**：靶子、門、地上物品、倉庫箱沒有宣告要換。理由同上；商人與怪物是使用者明定的「維持」，記成「不要」。
3. **AK 的第三人稱貼圖兩份逐位元相同，不提去重**：SOURCES 明寫「貼圖兩份照交付」，是使用者的交件方式；去重是資產管理的事，不是素材缺口。
4. **誰提供只寫使用者說過的**：其他寫「還沒定」或「（建議）」。「卡片程序生成」只建議給沒有美術風格要求的東西（漸層、短 UI 音），先例是 `door_sounds.py`。

---

## 7. 要使用者決定的問題（**五題都已定**，見第 10 節；以下保留原本的選項當紀錄）

### Q1 沒有宣告、但一般 FPS 都有的聲音，要不要排？

**例子**：小林在訓練圖換槍沒有聲音；子彈打空了按左鍵什麼都沒發生；撿起地上的彈藥沒有聲音；在商店頁點「取引する」沒有聲音；被打死也沒有聲音。玩起來「啞」，也比較難測（例：換槍有沒有成功，只能看畫面）。

涉及：S5 拔收槍、S6 空扣、S15 死亡、S19 撿起、S21～S25 商人、UI、倉庫。

- **A**：排一批「音效補齊」，P1 的（S5、S6、S15、S19）先由卡片程序合成佔位（照 `door_sounds.py`，固定 seed），使用者之後換；P2 的（S21～S25）跟安全屋那一期。**本卡推薦**：佔位不擋功能，測試時聽得到事件；換檔只改資料。
- **B**：只排使用者交素材的，沒有素材就不播。
- **C**：先不排，等正式地圖那一期一起看。

### Q2 物品、武器要不要圖示？

**例子**：安全屋的商店頁現在是一列一列的文字（「ネイラー」「釘 ×120」）；倉庫頁「從倉庫拖到口袋」（#414 的例子）也是文字。塔科夫式的背包是格子＋圖。

- **A**：維持文字，到正式地圖（背包格子變重要時）再看。**本卡推薦**：#411、#414 都是文字列表，沒有宣告要圖；UI 列表能不能每列帶圖還沒確認。
- **B**：P2 安全屋就加圖示，使用者畫。
- **C**：做一個工具從模型離線渲染圖示（要工具，等 master 的 tools 搬回）。

### Q3 音量分組放哪？

**例子**：設定頁想要「主音量／音效／音樂」三條滑桿；或撤離倒數時把音樂壓低、讓槍聲清楚（ducking）。現在混音器只有一個主音量。

- **A**：遊戲層：每個 cue 帶群組名，送出時乘係數（只影響之後送出的聲音；正在播的用 `SetGain` 改）。不改 Engine。**本卡推薦**：三條滑桿用 A 就夠；Godot、Kira、miniaudio 都把 bus 放在引擎，但 Bevy 也沒有 bus（只有 `GlobalVolume`）。
- **B**：Engine 的混音器加 bus（觸發 audio Replacement Criteria 2，交使用者決定修還是重建）。要 ducking、濾波時才需要。
- **C**：先不做音量設定。

### Q4 正式地圖要不要材質貼圖？

**例子**：訓練圖的牆是一個灰藍色（`pvp_arena` 的調色盤只有一項 `wall`）。正式地圖若要「磚牆、木地板、生鏽的鐵門」，現在只能用顏色區分。

- **A**：維持每面一色（Goxel 的畫風；地圖編輯器照 Goxel）。
- **B**：調色盤每項加材質貼圖 → voxel mesher 要出 UV、渲染要貼圖集（Engine 機制，E-T4），使用者畫貼圖。
- **C**：等「地圖 mesh 轉化」（機制層總覽，歸屬未判）定了一起決定。**本卡推薦**：C；正式地圖排在 P3，地圖做法還沒定，現在選 B 可能白做。

### Q5 背景音樂要不要、用什麼格式？

**例子**：主選單、安全屋放一首循環的音樂。用 WAV：一首 2 分鐘約 23 MB（repo 與記憶體各一份）。

- **A**：先用 WAV＋整段 loop（不改 Engine），音樂短、或接受檔大。**本卡推薦**：先 A，等真的有音樂再看檔案大小。
- **B**：開 audio 機制卡做串流與壓縮格式（觸發 Replacement Criteria 1，交使用者決定修還是重建）。
- **C**：不做背景音樂。

---

## 8. 未確認清單

- 揮拳打中時是否真的播 `hit_flesh`（S8）：照程式讀的推論，未實跑。
- 兩個 TPS FBX 沒有 `grip_l`、`muzzle`：只用 `strings` 掃節點名，沒有用 FBX loader 逐節點確認。
- UI 的 `fixed_step_list` 每一列能不能帶自己的圖（Q2）。
- `Arms.fbx` 骨架的 Quaternius 套件名（SOURCES 已記未確認）。
- Source 的武器聲表、DOOM 3 的 `.def`／`.sndshd`：本機沒有，第 4 節不用它們。
- 32 個 voice 在正式地圖夠不夠（E-A4）：沒量。
- 安全屋地圖用 voxel 做、道具不用模型（O18）：本卡推論，#414 沒寫。

## 9. 出處

- 程式：`games/object_fps_pvp/include/object_fps_pvp/present/SoundCues.hpp`、`src/present/SoundCues.cpp`、`src/client/ClientWorld.cpp`、`src/client/{BoxModel,GroundView,InteractionView,TargetView}.cpp`、`sounds-src/door_sounds.py`；`engine/modules/audio/include/engine/audio/{Mixer,AudioFormat,WavLoader}.hpp`；`engine/modules/voxel_map/include/engine/voxel_map/VoxelMap.hpp`；`engine/modules/ui/include/engine/ui/UiDocument.hpp`；`engine/modules/boot_logo/include/engine/boot_logo/BootLogoModule.hpp`。
- 素材：`assets/object_fps_pvp/`（`asset_catalog.json`、`audio/sfx.json`、`weapons/*/viewmodel/viewmodel.{event_sounds,anim_events}.json`、`items/*/item.json`、`ui/hit_feedback.json`、`maps/*/map.json`、`LICENSES/SOURCES.zh-Hant.md`）。
- 文件：HANDOFF `v8-arch-gyo2-core-first-training-safehouse`、`v8-research-anim-inventory-q1-q5`、`-render-c-q`、`-render-e-q`、`-render-f-q`、`-render-c1-copy-f1-cvtt`、`-cutscene-q1-q6-q7`、`-map-is-map-q1-q6`、`-list-tail-1203`；`rebuild-batch-plan.zh-Hant.md`〈機制層總覽〉；`audio.zh-Hant.md`；`render-pipeline-declaration.zh-Hant.md`；`model.zh-Hant.md`；`weapon-model-research.zh-Hant.md`（#380）。
- 開著的 PR（分支上的檔）：#397 `unarmed-punch-declaration.zh-Hant.md`；#410 `tp-holding-declaration.zh-Hant.md`；#411 `merchant-declaration.zh-Hant.md`；#412 `research/monster-ai-research.zh-Hant.md`；#414 `safehouse-prep-phase-research.zh-Hant.md`；#416 `cutscene-declaration.zh-Hant.md`；#417 `render-c-shadow-environment-declaration.zh-Hant.md`；#418 `render-effects-declaration.zh-Hant.md`；#419 `render-pipeline-f-declaration.zh-Hant.md`；#421 `safehouse-phase1-declaration.zh-Hant.md`；#422 `map-is-map-declaration.zh-Hant.md`；#423 `anim-inventory-research.zh-Hant.md`。#404 存檔批與 #420 渲染 D 讀過，沒有素材需求。
- 參考源碼（`~/Code/GitHome`）：`doom3-files/neo/game/{Actor.cpp,ai/AI.cpp}`；`source-sdk-2013-files/src/game/server/hl2/npc_headcrab.cpp`；`bevy/crates/bevy_audio/`、`bevy/examples/camera/first_person_view_model.rs`；`godot/servers/audio/audio_server.cpp`、`godot/scene/3d/audio_stream_player_3d.h`；`kira/crates/kira/src/`；`miniaudio/miniaudio.h`。

## 10. 使用者的決定（2026-12-03）

**原話**：「Q1 選 A，其他照建議」（本卡會話，使用者本人）。

| 題 | 定下的 | 比過、沒選的 | 牽動 |
|---|---|---|---|
| Q1 | **A**：排一批「音效補齊」。P1 的拔收槍（S5）、空扣（S6）、玩家死亡（S15）、撿起（S19）先由卡片程序合成佔位（照 `door_sounds.py`，固定 seed），使用者之後換檔；P2 的商人、交易、UI、倉庫（S21～S25）跟安全屋那一期 | B 只排使用者交素材的；C 先不排 | 新的一批（代號開卡時定）；S6 空扣要先有「彈匣空時扣扳機」的行為（第 5.2 節，遊戲層）；開槍聲掛在武器上仍由 #397 第 4.8 節做 |
| Q2 | **A**：物品、武器維持文字，到正式地圖再看圖示 | B P2 加圖示、使用者畫；C 工具離線渲染 | X13、X14 維持「—」 |
| Q3 | **A**：音量分組放遊戲層（每個 cue 帶群組名、送出前乘係數；正在播的用 `SetGain`），不改 Engine | B 混音器加 bus（audio RC 2）；C 先不做 | 要 ducking、濾波時再回到 B |
| Q4 | **C**：地圖材質貼圖等「地圖 mesh 轉化」（機制層總覽，歸屬未判）定了一起決定 | A 維持每面一色；B 調色盤加貼圖（E-T4） | X9、E-T4 維持未排 |
| Q5 | **A**：背景音樂先用 WAV＋整段 loop，不改 Engine；真的有音樂時再看檔案大小 | B 串流與壓縮格式（audio RC 1）；C 不做 | S29～S31 仍「—」（沒有宣告要音樂） |

