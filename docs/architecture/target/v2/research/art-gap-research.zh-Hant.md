<!-- batch: old-architecture-target-v2-research -->
# 地圖與場景的美術、CG、模型缺口：研究（`v8-research-art-gap`）

2026-12-09。研究卡（GYO2 重建主會話開，HANDOFF `v8-arch-gyo2-art-gap-research-card`；使用者原話「開一張研究卡，看一下更具我們現有的方案，我們還缺什麼地圖和場景的美術、CG、模型資源？」）。模型／檔位 Opus 5.5／high。**只做研究**：不改程式、不改素材檔、不下載。

查的版本：`gyo2` `2aff9b3d6`。開著的 PR 讀各自分支的 head（2026-12-09 fetch）：#463 安全屋第二期 `claude/gyo2-safehouse-phase2-86c01b` `84778a3c2`、#462 動畫 Profile `claude/gyo2-animation-profile-51a111` `69ad18fa5`、#429 傳送門研究 `claude/gyo2-portal-research-545d97` `2a47e6d40`。本機的地圖原始檔：主 checkout 的 `build/art-source/`、`~/Code/GitHome/Map/`（只讀）。

逐項清單：[`art-gap-checklist.zh-Hant.csv`](art-gap-checklist.zh-Hant.csv)（UTF-8 帶 BOM；欄位和 #424 的清單相同：確認、對象、片段、現況、類型、優先）。**不改 #424 的兩個 CSV**：#424 寫明使用者 12-04 起在 repo 外管理那份清單，repo 裡的是當天快照（`asset-inventory-research.zh-Hant.md` 開頭）。本份的 CSV 只列新的列與現況有變的列，讓使用者併進外部的那一份。

以 #424（`asset-inventory-research.zh-Hant.md`，以下簡稱 #424）為底；動畫照 #423（`anim-inventory-research.zh-Hant.md`）的列號引用，本份只補和地圖、場景有關的。聲音不在本卡範圍，只在第 2 節順帶記 #424 之後的變化。

---

## 0. 結論先講

### 0.1 用遊戲的例子

小林和小王在大廳選「セーフハウス」。安全屋是一間灰藍色的方盒房子（1 m 格、只有一種顏色 `wall`，`import-boxes` 做的初稿）；商人、倉庫箱、出發門都是色塊盒子。兩人按 E，過場的鏡頭推過去，綠色的門板往旁邊滑開（相機與門的軌是手寫在 `timelines/safehouse_team_deploy.json` 的關鍵影格）。E2 做完之後，接著是 loading 頁（文字＋進度條），然後出現在 250 m 的撤離圖：大正風的溫泉町、杉樹、旅館，全部是使用者在 Goxel 畫的、每面一種顏色的方塊；天空是固定的底色，沒有太陽、沒有影子。

使用者的 Goxel 原始檔裡，這張圖其實已經標好了：P1～P4 的出生點、X1～X3 的撤離點（薄荷色），還有五種怪物（「Hooded spirits」「Longarms」「Maw packs」「Summons」、旅館裡的 Boss）各自的位置與大小。但這些標記圖層在烘焙時被排除了，遊戲裡看不到。

### 0.2 結論

- **最近的批次一個都不擋**：S0 → E2（#463）、渲染 C4 → C3 → C2、F2、E3、動畫 Profile M1～M5 都用現有素材或測試自造的資料就能完成（第 5 節）。
- **地圖本體缺一張**：安全屋的 Goxel 圖（D10「我會給你一張goxel的圖」）還沒交，repo 用的是 `import-boxes` 初稿。換圖時，scene 的座標與出發過場的相機關鍵影格要跟著重做（MP1）。
- **撤離圖的「玩法標記」已經在 Goxel 裡**：撤離點 X1～X3、出生點、五種怪物＋Boss 的位置都畫好了，缺的是**把標記轉成 scene 資料**（S2 的 `extracts`、怪物出生）——這是資料工作，不是素材（MP2、MP3）。X 是撤離點是本卡從圖層名推的，未確認。
- **場景裡所有會動、能互動的東西都是盒子**：出發門、倉庫箱、商人、門、靶子、地上的槍彈與背包。商人照使用者決定維持盒子；其他沒有任何宣告要換（SC1～SC11）。任務白板、撤離點的外觀、寶箱還沒有任何形狀（沒有批）。
- **環境（天空、光、霧）在產品裡是零**：Engine 的機制（C1 陰影、D1 霧與 bloom、E1～E2 效果）陸續合併，但產品沒有接任何光，天空是清除色（`ClientWorld.cpp:200`）；C3 明寫「不做 PvP 開天空」。所以 `sky.hdr` 目前沒有批要，正式地圖那一期才會要（EV1）。
- **「CG」在專案文件裡只出現一次，指電腦圖學（渲染）這個領域**，不是一類素材（第 1 節）。照使用者這次的問法，本卡列出三種可能的解讀，交使用者定（Q1）。
- **模型的「製作路線」是現在最值得先定的事**：地圖是 Goxel 的方塊、每面一色；角色與武器是 Blender 的低多邊形＋貼圖。場景物件走哪條路，決定之後每一件的做法與風格（Q3）。

### 0.3 缺口總覽

檔位欄是「擋不擋」：擋＝那一批沒有它做不完；佔位＝可以先用盒子、合成的或現有的頂著；不擋＝那一批不需要；—＝沒有任何批要它。

```
地圖與場景素材的缺口
├─ A 地圖本體（Goxel）
│  ├─ MP1 安全屋的 Goxel 圖 ················· 佔位（初稿頂著）｜使用者已答應給
│  ├─ MP2 撤離點的位置 ······················ 素材已有（Goxel X1–X3）｜缺轉成 scene 資料（S2）
│  ├─ MP3 怪物出生標記 ······················ 素材已有（Goxel M1–M6）｜缺轉成資料（正式地圖期）
│  ├─ MP4 劇情／解謎的場景標記 ·············· 只在 Incident 圖有（Story 01–06）｜解謎沒宣告
│  └─ MP5 地圖材質貼圖 ······················ —｜#424 Q4 C：等地圖 mesh 轉化
├─ B 場景物件模型（現在全是盒子）
│  ├─ SC1 出發門　SC3 倉庫箱　SC6 門　SC7 靶子　SC8 地上的槍彈 ··· 佔位｜沒有宣告要換
│  ├─ SC2 商人 ····························· 不要（#423 Q4 B 維持盒子）
│  ├─ SC4 任務白板 ························· —｜任務系統未開卡
│  ├─ SC5 撤離點的外觀 ····················· 佔位｜S2 要，沒有宣告寫長相
│  ├─ SC9 背包（地上、穿在身上） ············· 佔位／不畫｜I4 不管
│  ├─ SC10 寶箱、可搜的容器 ················· —｜未開卡
│  └─ SC11 怪物掉落的素材物品 ··············· 佔位（盒子）｜掉落那一批
├─ C 環境
│  ├─ EV1 天空 sky.hdr ····················· —｜正式地圖期；C3 不做 PvP 的天空
│  ├─ EV2 C3 測試用的天空 ··················· 不擋｜卡片程序合成
│  └─ EV3 產品的打光與天空的設定 ············· —（資料，不是素材）｜正式地圖期
├─ D 效果貼圖（#424 X15–X19，現況不變） ······ —｜沒有產品批
├─ E 角色、怪物、武器
│  ├─ CH1 第一隻怪物 ························ 不要（現在方塊）｜使用者之後給
│  ├─ CH2 怪物種類（Goxel 標的五種＋Boss） ···· —｜正式地圖期
│  ├─ CH3 掠奪者 ··························· —｜未定
│  ├─ CH4 第三人稱槍的 grip_l／muzzle ········ 仍缺｜G3 等移動動畫包
│  └─ CH5 步槍的第三人稱片段、移動動畫包 ······ 不擋 M1–M5｜使用者會給
├─ F CG／2D 畫面（解讀待定，Q1）
│  ├─ CG1 loading 頁的畫面 ·················· —｜現在文字＋進度條
│  ├─ CG2 主選單背景、遊戲 logo ·············· —
│  ├─ CG3 出發過場 ·························· 已有（#443）｜換安全屋圖時要重 key
│  ├─ CG4 撤離過場 ·························· —｜可不放（原則 4）
│  └─ CG5 預錄影片 ·························· —｜Engine 沒有影片播放
└─ G 研究中（#429 傳送門，使用者擱著）
   ├─ PT1 外殼模型＋門錨點 ··················· —｜外觀要原創
   └─ PT2 室內地圖片段、控制台 ················ —
```

---

## 1. 「CG」在專案裡指什麼

- 全 repo 的文件與程式，`CG` 這個詞只在一處：使用者 2026-11-28 對渲染 A4 的回覆「照建議，CG方向我是新人，需要你來輔助判斷。」（`render-pipeline-declaration.zh-Hant.md:869`、HANDOFF `v8-arch-gyo2-render-a4-u1-u2`）。那裡的 CG 是**電腦圖學（渲染技術）這個領域**，不是一類素材檔。
- 「插圖」「立繪」「key art」「ロード画面」等詞在 `docs/architecture/target/v2/` 與 `games/object_fps_pvp/docs/` 都找不到；只有 #424 的 X21「主選單背景、遊戲 logo」與 Engine 的開機 logo。
- 所以這次「美術、CG、模型」裡的 CG，本卡看不出是哪一種。可能的三種解讀（Q1）：
  1. **2D 的一枚圖**：loading 頁的背景、主選單的背景與 logo、結算彈框的插圖、地圖選擇的縮圖。
  2. **即時的過場內容**：用 timeline 在遊戲裡播的鏡頭（現在的出發過場就是這種），需要的是場景、模型、相機與聲音的資料。
  3. **預錄的影片**：先在 Blender 等工具算好的影片檔、遊戲裡播放。Engine 沒有影片播放（本卡用關鍵字 `video|movie|mpeg|theora|av1` 掃 `engine/`、`plugins/`：命中的只有 SDL 的 video 子系統，也就是視窗，沒有影片解碼），要新的 Engine 機制。

---

## 2. #424 之後補了什麼

只看 repo（`assets/object_fps_pvp/`，218 個檔）與 HANDOFF，不看文件的宣稱。

| #424 列 | 素材 | 12-03 的現況 | 現在 | 證據 |
|---|---|---|---|---|
| #423 F12～F14 | 拳頭第一人稱三段 | 缺 | **已有**：`Punch_{Idle,Attack_Left,Attack_Right}.fbx`＋`Punch_Arms_FPS.fbx` | `weapons/fists/viewmodel/animations/`；HANDOFF `v8-arch-gyo2-fists-fp-clips-delivered-seconds` |
| #423 T（拳擊架式） | 第三人稱拳擊姿勢 | — | **已有**：`characters/player/animations/boxing_guard.fbx`（UAL1 衍生） | SOURCES 的 `boxing_guard.fbx` 列 |
| S5、S6、S15、S19 | 拔收槍、空扣、玩家死亡、撿起 | 缺 | **佔位已有**：`weapon_draw.wav`、`weapon_holster.wav`、`dry_fire.wav`、`player_death.wav`、`item_pickup.wav`（`placeholder_sounds.py` 合成） | `audio/sfx.json` v7 的 cue；SOURCES |
| S2、S4 | AK 的開槍、換彈 | 佔位 | **仍是佔位**：AK 的 `event_sounds.json` 的 `shoot` 指 `gun_shoot`、`magazine_in` 指 `gun_reload`（和 Nailer 同檔） | `weapons/patchwood_ak/viewmodel/viewmodel.event_sounds.json` |
| O7 | 第三人稱槍的 `grip_l`、`muzzle` | 缺 | **仍缺**：兩個 TPS 檔用 `strings` 掃，命中 0（同 #424 的方法，沒有逐節點確認） | `weapons/*/world/models/*_TPS.fbx` |
| #423 C1 | 出發過場的相機動畫 FBX | 缺（Blender 做） | **不再需要**：出發過場的相機改成 timeline 裡手寫的關鍵影格（位置、旋轉、黑邊比例），門的滑開也是 timeline 的軌 | `timelines/safehouse_team_deploy.json`；#443 已合併 |
| O13 | 倉庫箱 | 佔位（推論） | **佔位（確認）**：scene `stash` 組畫成盒子 | `scenes/safehouse_team.json`（`"set": "stash"`）；`client/FixtureView.cpp` |
| X9、X13、X14、X15～X20 | 地圖材質、圖示、效果、天空 | 缺（沒有宣告要） | **不變**：repo 裡沒有新的貼圖檔；產品不用粒子、decal、天空、光（第 4.3、4.4 節） | `git grep` 產品程式，第 4.3 節 |

---

## 3. 使用者的 Goxel 地圖現況

### 3.1 流程與位置

- 流程：`gyo_voxel_map_editor import-gox <檔.gox> <grid> --exclude-layer …` → `build-map <grid> assets/object_fps_pvp/maps/<名>`（`docs/dev_logs/2026_11_26_gyo2_big_map_extraction.zh-Hant.md:17`）。`.gox` 與中間的 grid 都不進 repo，只放烘好的輸出（`big-map-declaration.zh-Hant.md:152`）。
- 原始檔**不在** `build/art-source/`：那裡的 `object_fps_pvp/maps/` 只有 `pvp_arena`、`pvp_corners`、`safehouse_team` 三張 `import-boxes` 做的 grid（同資料夾 `README.md`）。三張 250 m／100 m 的 `.gox` 在 `~/Code/GitHome/Map/`（另有一份 Incident 在 `~/Documents/3DModel/Map/`，雜湊相同）。
- 安全屋 S1 用的**不是** `import-gox`：`safehouse_team` 是 2026-12-05 照 S1-J8 用 `import-boxes` 做的初稿，「until the user's Goxel map replaces it」（`build/art-source/object_fps_pvp/maps/README.md`）。

### 3.2 每張圖

| arena（repo） | 原始檔 | 格 | 調色盤 | 圖層（本卡讀 `.gox` 的 `LAYR` 區塊名） | 烘焙時排除的 |
|---|---|---|---|---|---|
| `pvp_training_v1`（`pvp_arena`） | v1 arena 的盒子（`tests/object_fps_pvp/fixtures/arena_v1/`） | 1 m | 1（`wall`） | — | — |
| `pvp_corners_v1` | 同上 | 1 m | 1 | — | — |
| `safehouse_team` | `safehouse_team.boxes.json`（初稿） | 1 m | 1 | — | — |
| `biome_trial` | （本卡沒有找到原始檔） | 0.5 m | 21 | — | — |
| `kiriyu_extraction_250m` | `~/Code/GitHome/Map/Kiriyu_Extraction_250m.gox`（2026-11-25） | 0.5 m | 24 | 地形與建築 14 層（U1～U4 地下、S1～S6 地面、`Inn`、`T` 樓梯、`D` 地熱與礦坑）；**標記 7 層**：`M1 \| P1-P4 blue and X1-X3 mint`、`REF \| Player 2x2x4`、`M1 \| Hooded spirits 2x2x3`、`M2 \| Longarms 2x2x7`、`M3 \| Maw packs 2x2x5`、`M4 \| Summons 1x1x2 - dormant`、`M5 \| Boss inside inn 6x6x12`、`M6 \| Boss hands only - exclude from count` | `Spawns*`、`M? \| *`、`REF \| *`、`Story *` |
| `kiriyu_incident_250m` | `~/Code/GitHome/Map/Kiriyu_Incident.gox` | 0.5 m | 24 | 同上，另加 **`Story 01`～`Story 06`**（末班電車的行李與票、祭典燈籠街與幻影的隊伍、礦車撞停與向外的爪痕、白色隔離病房與破裂的收容、C 研究管線通到地熱格柵、從標本連到旅館人偶的線） | 同上 |
| `kiriyu_town_graybox` | `~/Code/GitHome/Map/Kiriyu_Town_Graybox.gox`（也是 CI fixture） | 0.5 m | 80 | 11 層（地形、河、路橋、舊礦坑、舊車站、溫泉商店街、地熱工廠、`Oyukan` 庭院與屋頂、樹、`Spawns and exits`） | 同上 |
| （不在 repo） | `~/Downloads/Kiriyu_Town_1000_Door_H{4,5}_W3.gox`（2026-11-12） | — | — | 12 層（同 Town＋`Player reference`），盒數約 Town 的 10 倍 | — |

讀法：圖層名裡的 `2x2x3` 是格數；照 0.5 m 格（`maps/kiriyu_extraction_250m/map.json` 的 `cell_size`）換算，`REF | Player 2x2x4`＝1×1×2 m，和玩家一致。所以怪物的佔位大小可以直接從標記讀（CH2）。圖層名的意思是本卡照英文字面讀的；`X1-X3 mint` 是撤離點、`M4 … dormant` 是「沉睡中的召喚物」，都是推論、**未確認**。

`.gox` 的讀法：本卡寫了一支只讀的 Python（scratchpad，不進 repo），照 Goxel 檔的區塊格式取每個 `LAYR` 的 `name`；沒有改任何檔。

---

## 4. 缺口逐項

欄位：**用在哪（出處）**＝哪一批、哪個功能，附檔名與行號；**擋不擋**＝擋／佔位／不擋／—（定義見第 0.3 節）；**建議來源**＝使用者自己做／卡片程序合成／可下載的免費素材（第 6 節），只有使用者說過的才寫「使用者」，其他標「（建議）」。

### 4.1 地圖本體

| # | 素材 | 用在哪（出處） | 現況 | 擋不擋 | 建議來源 |
|---|---|---|---|---|---|
| MP1 | **安全屋的 Goxel 圖** | 安全屋的 arena（#414 D10「不做自己的灰盒圖：我會給你一張goxel的圖」，`research/safehouse-prep-phase-research.zh-Hant.md:701`；加工方式 `:292`） | **缺**：repo 是 `import-boxes` 初稿（18×14 m、6 m 外牆、4 m 平台，`safehouse-phase1-declaration.zh-Hant.md:235` S1-J8） | **佔位**：S0、E2 照初稿（#463 不改地圖）。換圖時連帶要改：scene 三組的座標（`scenes/safehouse_team.json`）、出發過場的相機與門的關鍵影格（`timelines/safehouse_team_deploy.json` 寫死 `[16.8, 0, 7]` 等座標）、出生點（`maps/safehouse_team.json`） | 使用者（已答應） |
| MP2 | **撤離點的位置** | S2 的 scene 新組 `extracts`（研究 `:301`；#463 第 5 節 `safehouse-phase2-declaration.zh-Hant.md:276`）；GameFlow 3.3、3.4 | **素材已有、資料缺**：Goxel 的 `M1 \| P1-P4 blue and X1-X3 mint` 層（14 個 Goxel 區塊）；烘焙時被 `M? \| *` 排除，`maps/kiriyu_extraction_250m.json` 沒有 `scene` 欄 | 擋 S2（資料，不是美術）。正式地圖那一期 | 使用者的標記已在；轉換由 S2 的卡做（建議：從 `.gox` 的標記層讀盒子中心，或使用者在 scene 檔填座標） |
| MP3 | **怪物出生標記** | #412 M1 出生；「門、撤離點、怪物出生區歸 scene」（研究 `:49` P11） | **素材已有、資料缺**：`M1`～`M6` 六層（Goxel 區塊數：Hooded spirits 8、Longarms 5、Maw packs 12、Summons 4、Boss 4、Boss 的手 4） | —（正式地圖期） | 同 MP2 |
| MP4 | **劇情、解謎的場景標記** | 解謎（批次表 `rebuild-batch-plan.zh-Hant.md:128`「新功能、未開卡：任務白板與任務系統、Boss、寶箱、解謎」） | **只有 Incident 圖有** `Story 01`～`06`（共 94 個 Goxel 區塊）；Extraction 沒有。解謎沒有任何設計或宣告 | — | 使用者（解謎設計先定，才知道要哪些素材） |
| MP5 | 地圖材質貼圖 | #424 X9；Q4 C（等「地圖 mesh 轉化」，`rebuild-batch-plan.zh-Hant.md:58`、`:76`，歸屬未判） | 缺（不變） | — | 不變（#424 Q4 C） |

正式地圖用哪一張：#463 寫「第二段的圖用研究第 0 節例子裡的撤離圖（S2 的撤離點會放在這張）」（`safehouse-phase2-declaration.zh-Hant.md:252`）。Incident 有劇情層、Extraction 沒有；兩張的地形與標記層相同。哪一張是正式地圖、Incident 的劇情層要不要搬進正式地圖，沒有決定——解謎開卡時一起定，本卡不列成題目。

### 4.2 場景物件模型

現在畫法：scene 的擺設（`deploy`、`merchants`、`stash`）由 `client/FixtureView.cpp` 畫成 `BoxModel`；門、靶子、地上物品分別在 `InteractionView.cpp`、`TargetView.cpp`、`GroundView.cpp`（#424 第 1.3 節）。大小與顏色寫在 scene 或 `item.json` 的 `ground`。

| # | 素材 | 用在哪（出處） | 現況 | 擋不擋 | 建議來源 |
|---|---|---|---|---|---|
| SC1 | 安全屋的**出發門** | scene `deploy`（0.2×2.2×1.4 m）；過場裡的 `gate` 軌把它滑開（`timelines/safehouse_team_deploy.json`）。動是 Transform，不要骨架 | 佔位（綠盒子） | 不擋（E2 用盒子） | 使用者（建議：和 MP1 一起，Q3） |
| SC2 | 商人 | scene `merchants`；「維持盒子，不做佔位模型、不做動畫」（`merchant-declaration.zh-Hant.md:157`） | 不要（現在） | — | — |
| SC3 | 倉庫箱 | scene `stash`（1.2×0.8×0.8 m） | 佔位 | 不擋 | 使用者（建議，Q3） |
| SC4 | **任務白板** | 安全屋 scene 的新組、按 E 開頁面（研究 `:263`、`:297`）；任務系統未開卡（批次表 `:128`） | 缺（沒有形狀、沒有批） | — | 使用者（建議） |
| SC5 | **撤離點的外觀** | S2；走到它＝結算（研究 `:301`、D11）。沒有任何文件寫撤離點長什麼樣（地面的框、信號、車輛、出口門……） | 缺 | **佔位**：S2 可先用盒子或地面色塊（照 SC1 的做法） | 使用者（建議；Q3） |
| SC6 | 門（訓練圖） | scene `doors`（#424 O12） | 佔位 | 不擋 | 不變 |
| SC7 | 靶子 | scene `targets`（#424 O11） | 佔位 | 不擋 | 不變 |
| SC8 | 地上的槍、彈藥 | scene `pickups`；`items/*/item.json` 的 `ground`（#424 O9、O10）。槍可沿用 TPS 模型（遊戲層的改法，沒有宣告） | 佔位 | 不擋 | 槍：現有 TPS 模型；彈藥盒：使用者或程序合成（建議） |
| SC9 | 背包 `pack_basic` | 地上：`item.json` 的 `ground` 盒子；穿在身上：「背包本身畫不畫（沒有模型）不在 I4」（`inventory-i4-integration-declaration.zh-Hant.md:200`） | 佔位（地上）／不畫（身上） | 不擋 | 使用者（建議；要掛點時另開） |
| SC10 | 寶箱、可搜的容器 | I4 的翻找（`inventory-i4-integration-declaration.zh-Hant.md:185`）；寶箱未開卡（批次表 `:128`）。屍體是角色或怪物本身，不是新模型 | 缺（沒有批） | — | 使用者（建議） |
| SC11 | 怪物掉落的素材物品（例「爪子素材」） | #412 的掉落（`research/monster-ai-research.zh-Hant.md:25`）；每件是 `items/<名>/item.json`，地上照 `ground` 畫盒子 | 缺（沒有 item） | 佔位（盒子） | 掉落那一批定 |

### 4.3 環境（天空、光、霧）

| # | 素材 | 用在哪（出處） | 現況 | 擋不擋 | 建議來源 |
|---|---|---|---|---|---|
| EV1 | **天空 `sky.hdr`**（等距長方投影一張） | C3 的例子：PvP 的室外地圖由一張 `sky.hdr` 烘出天空、diffuse、specular 三個 KTX2（`render-c-shadow-environment-declaration.zh-Hant.md:450`、`:460`）；但 C3 的「不做」寫了「PvP 開天空」（`:502`） | 缺；產品是清除色 `{120, 150, 180}`（`games/object_fps_pvp/src/client/ClientWorld.cpp:200`） | —（沒有產品批；正式地圖期） | CC0 HDRI `kloofendal_28d_misty_puresky`（Poly Haven；使用者 12-10 比過後選定，見 §11；4k 已下載到 build/） |
| EV2 | C3 自己測試用的天空 | C3 的停止條件「工具在 Linux 主機上烘一張 1024 的天空超過 10 分鐘」（`:500`） | 沒有檔 | **不擋**：卡片可程序合成（漸層＋太陽點，固定內容） | 卡片程序合成（建議） |
| EV3 | 產品的打光與天空的設定（太陽方向與強度、環境光、霧色、color grading、陰影開不開） | C1 陰影、D1 霧與 bloom、C3 天空與 IBL、C4 SSAO 都是作者在相機或光上加元件 | **產品一個都沒接**：`git grep` 產品程式找不到 `Light`、`Skybox`、`EnvironmentMapLight`、`Fog`、`Bloom` | —（資料與遊戲層的程式，不是素材檔；正式地圖期） | 卡片寫，使用者實機目視定值 |

### 4.4 效果貼圖

#424 的 X15 槍口火光、X16 火花、X17 曳光、X18 彈孔 decal、X19 血：**現況不變（缺，沒有產品批）**。機制面：E1 粒子、E2 拖尾已合併（#418、#446），E3 decal 等 C4；decal 的貼圖與放法是作者的資料（`render-effects-declaration.zh-Hant.md:405`）。E 段的測試用自造的貼圖，不需要產品素材。建議來源同 #424（火光、火花、曳光：卡片程序合成；彈孔：使用者或 CC0）。

### 4.5 角色、怪物、武器

和地圖有關的優先；動畫的細目照 #423。

| # | 素材 | 用在哪（出處） | 現況 | 擋不擋 | 建議來源 |
|---|---|---|---|---|---|
| CH1 | 第一隻怪物 | #412 修訂 4：「先用方塊站位置。後續我會給你替換用的模型和動畫。」（`research/monster-ai-research.zh-Hant.md:11`） | 不要（現在方塊） | — | 使用者（之後） |
| CH2 | **怪物種類**（照 Goxel 標記：Hooded spirits 約 1×1×1.5 m、Longarms 約 1×1×3.5 m、Maw packs 約 1×1×2.5 m 成群、Summons 約 0.5×0.5×1 m 沉睡、旅館裡的 Boss 約 3×3×6 m＋另標的手） | 正式地圖期的怪物（P19）；每個種類自己的骨架、片段、部位（#412 第 2.2 節，`:87-110`）。#412 的說明例子是「爬行者」「掠奪者」，和 Goxel 的五種不同 | 缺 | —（正式地圖期） | 使用者；方塊期的大小照標記（本卡建議，Q4） |
| CH3 | 掠奪者（拿 AK 的人形敵人） | #412 `:28`；用不用玩家的身體未定（#424 O17） | 缺（未定） | — | 未定 |
| CH4 | 第三人稱槍的 `grip_l`、`muzzle` | G3 左手 IK、第三人稱槍口火光（#424 O7） | **仍缺** | 不擋：G3 排在移動動畫包到了之後（HANDOFF `v8-arch-gyo2-anim-wait-and-i4-move`） | 使用者（#380 第 14 節的匯出步驟） |
| CH5 | 步槍的第三人稱片段（`Rifle_Walk`、`Rifle_ADS_Walk`）、整套移動動畫 | 動畫 Profile：「機制在 M2a、M2b 就有，遊戲實景等素材，屆時只加資料」（#462 `animation-profile-declaration.zh-Hant.md:433`、`:569`）；AK 的 `rifle` 規則暫指 `Pistol_*`（`:587`）；移動動畫由使用者整套給（HANDOFF `v8-arch-gyo2-anim-locomotion-set-from-user`） | 缺 | 不擋 M1～M5 | 使用者（已答應） |

### 4.6 CG／2D 畫面

| # | 素材 | 用在哪（出處） | 現況 | 擋不擋 | 建議來源 |
|---|---|---|---|---|---|
| CG1 | loading 頁的畫面（背景圖、地圖名的圖） | 遊戲流程：跳過過場後「顯示預設的進度條」（`games/object_fps_pvp/docs/game-flow.zh-Hant.md:37`）；E2 換段時也是 loading 頁、`MatchInfo` 不加「第幾段」、用既有的字（`safehouse-phase2-declaration.zh-Hant.md:156`、`:165`） | 文字＋進度條（`LoadingText`、`ShowLoading`，`ClientWorld.cpp:1959`、`:2053`）；沒有宣告要圖 | — | 使用者（Q1） |
| CG2 | 主選單背景、遊戲 logo | #424 X21 | 缺（不變） | — | 使用者（Q1） |
| CG3 | 出發過場 | #443（已合併）；過場的素材不在 E2（`safehouse-phase2-declaration.zh-Hant.md:177`）；Q-E2-2 A 在舊 World 播、不要新素材（`:236`）。選 B 才要新的過場（`:237`，沒選） | **已有**（timeline JSON 手寫鍵＋`door_open.wav`） | 不擋。換安全屋 Goxel 圖（MP1）時要重 key | 卡片照新圖重 key |
| CG4 | 撤離過場 | 過場產品宣告 B1「撤離口的資料可指名過場（沒有也可以，原則 4）」（`cutscene-product-deploy-shot-declaration.zh-Hant.md:730`） | 缺 | —（S2 可以不放） | 使用者定要不要；要的話照 CG3 的做法 |
| CG5 | 預錄影片 | 沒有任何文件提 | 缺；Engine 沒有影片播放（第 1 節） | — | 只在 Q1 選 C 時才有意義 |
| CG6 | 結算彈框的插圖 | 結算是安全屋裡的 UI 彈框（研究 `:298`、P17） | 文字 UI（S2 做）；沒有宣告要圖 | — | Q1 |

物品、武器的圖示照 #424 Q2 A 維持文字，到正式地圖再看（不重列）。

### 4.7 研究中：傳送門（#429，使用者 12-04「單純研究卡，我還不確定如何用」）

| # | 素材 | 用在哪（出處） | 現況 | 擋不擋 | 建議來源 |
|---|---|---|---|---|---|
| PT1 | 外殼模型（外面看約 1.2×1.2×2.6 m、門能開）＋外殼的門錨點 | 研究第 0 節例子（`research/portals-research.zh-Hant.md:21-23`，該分支）；門錨點放在外殼的資料裡（第 7.1 節） | 缺 | —（研究中） | 使用者。**外觀要原創**：研究的例子是「藍色電話亭」（TARDIS），實際做成產品時不要照抄那個造型 |
| PT2 | 室內地圖片段（例：20×20 m、挑高 8 m 的控制室）＋控制台模型 | 研究第 0 節、第 7.1 節（室內做成獨立的地圖片段，放在保留座標） | 缺 | —（研究中） | 使用者（Goxel 畫室內；控制台是模型或 voxel） |

---

## 5. 會擋到最近批次的項目

| 批 | 會用到的素材 | 判斷 |
|---|---|---|
| 安全屋 S0（#463） | 現有的 `safehouse_team`、`pvp_corners_v1`、`kiriyu_extraction_250m` | 不擋（只寫測試） |
| 安全屋 E2（#463） | 初稿安全屋、撤離圖（當訓練場地）、現有的出發過場、文字的 loading 頁 | 不擋 |
| 渲染 C4 → C3 → C2 | C3 的工具要一張天空（EV2） | 不擋：卡片程序合成 |
| 渲染 F2（LOD 漸變）、E3（decal） | 測試自造的網格與貼圖 | 不擋 |
| 動畫 Profile M1～M5（#462） | UAL1、`boxing_guard`、現有第一人稱片段 | 不擋（步槍片段、移動動畫只影響「遊戲實景」，CH5） |
| **正式地圖那一期**（S5、S2、怪物 M1～、掉落、解謎） | MP2、MP3（資料）、SC5（撤離點外觀，可佔位）、EV1／EV3（天空與光，可不做）、CH1（方塊）、MP1（安全屋圖，可佔位） | 第一個真的會停下來的是 **MP2 的資料轉換**（S2 要撤離點的座標）；美術全部可以佔位 |

---

## 6. 來源與授權（只列，不下載）

下載要使用者明確同意。下面的授權是本卡**憑記憶**寫的，下載前要逐個到原站確認條款與每個檔的授權。

| 來源 | 適合 | 授權（憑記憶） | 注意 |
|---|---|---|---|
| Poly Haven | HDRI 天空（EV1）、PBR 貼圖、少量道具模型 | CC0 | HDRI 檔大（4K 的 `.hdr` 數十 MB），repo 是 public；C3 的處理器在建置時烘成 KTX2 |
| ambientCG | PBR 貼圖（MP5 若選加貼圖） | CC0 | 只有在 #424 Q4 改選 B 時才用得到 |
| Kenney | 道具、UI 元件 | CC0 | 低多邊形的通用風格，和大正溫泉町的題材可能不合 |
| Quaternius | 角色、道具、動畫 | CC0 | 使用者已在用（UAL、手臂的來源）；本機 `~/Documents/3DModel/` 已有 `Universal Base Characters[Standard].zip`（人形底模，可當掠奪者 CH3 的起點；本卡只讀了檔名清單） |
| Mixamo（Adobe） | 人形動畫 | Adobe 的使用條款：可用在遊戲裡，但原始動畫檔不能單獨再散布 | HANDOFF `v8-arch-gyo2-anim-locomotion-set-from-user` 已提醒：repo 是 public，含 Mixamo 動畫資料本身時要先確認能不能放進 repo |
| Sketchfab 等模型市集 | 個別模型 | 每個模型不同（CC-BY、CC-BY-NC、標準授權…） | CC-BY 要署名、NC 不能商用；逐件記進 `LICENSES/SOURCES.zh-Hant.md` |
| 使用者本機的素材包 | 武器、敵人 | 未確認 | `~/Documents/3DModel/` 有 `RetroWeaponPack_V1.zip`、`point_run/enemy/Doll1_UAL_NoAnimation.fbx` 等；來源與授權本卡沒查，要用時由使用者確認 |

程序合成（卡片）適合：天空的測試圖（EV2）、火光／火花／曳光的漸層（#424 X15～X17）、彈藥盒之類的簡單盒形物（SC8）。先例是 `door_sounds.py`、`placeholder_sounds.py`（固定 seed、每次產出相同的位元組）。

---

## 7. 本卡自判（不問，寫明理由，使用者可推翻）

1. **不更新 #424 的 CSV**：#424 寫明那兩份是 12-04 的快照、之後以 repo 外的版本為準。另出一份同欄位的 CSV（只列新的與有變的），讓使用者自己併。
2. **MP2、MP3 算「素材已有、資料缺」，不算美術缺口**：標記是使用者在 Goxel 畫好的，缺的是把它讀成 scene 資料，屬 S2 與怪物批的工作。
3. **正式地圖用哪張、Incident 的劇情層怎麼用，不列成題目**：#463 已寫 S2 的撤離點放在撤離圖；劇情層要等解謎設計，現在問使用者沒有可比的選項。
4. **CH2 的怪物清單照 Goxel 的標記列**：這是使用者自己畫在正式地圖上的，比 #412 的說明例子更接近使用者的意圖；但「第一隻做哪種」仍交使用者（Q4）。
5. **傳送門只列、標「研究中」**：使用者說還不確定怎麼用（`v8-arch-gyo2-portals-research-held`）。外觀要原創這一點是本卡加的提醒，不是使用者的決定。

---

## 8. 要使用者決定的題目

### Q1 「CG」指的是哪一種？

**例子**：小林從撤離圖撤離。(A) 畫面淡到一張手繪的「撤離成功」插圖，下面是進度條；(B) 鏡頭在遊戲裡拉遠，看著他跳上卡車；(C) 播一段先算好的影片。

| | 是什麼 | 要什麼 | 代價 |
|---|---|---|---|
| **A** | 2D 的一枚圖：loading 背景、主選單背景與 logo、結算插圖、地圖縮圖 | 使用者畫的 PNG；UI 已有 `image` 元素（#424 X13 的出處） | 只要素材＋放進 UI 頁的小改 |
| **B** | 即時的過場：遊戲裡用 timeline 播的鏡頭（現在的出發過場就是） | 場景、模型、相機與聲音的資料；機制已有（#416、#443） | 每段過場要配合地圖重 key；素材和場景模型共用 |
| **C** | 預錄影片 | 影片檔＋Engine 的影片播放（解碼、和聲音同步） | **Engine 沒有**：新的 Module 與第三方解碼器；檔案大 |

**推薦 A＋B**：兩者都不用新機制，B 的素材就是場景模型（第 4.2 節）。C 要新的 Engine 機制、檔又大，GameFlow 原則 1「過場可插可拔」用 B 就做得到。

### Q2 安全屋的 Goxel 圖什麼時候給？

**例子**：E2 做完，小林從安全屋出發進撤離圖、再回來，安全屋還是灰藍色的方盒子。換成使用者的圖之後，商人、倉庫箱、出發門的位置與過場的鏡頭都要照新圖重放。

- **A**：正式地圖那一期之前給（S2 之前）。E2 照初稿做完；換圖時一次重放 scene、出生點與過場的鍵。**推薦**：E2 的判定不依賴屋子的形狀，換圖的工作量（三組座標、四個出生點、一段過場）不會因為晚換而變大。
- **B**：現在就給，E2 直接用新圖。E2 的卡要多做換圖（不在 #463 的核准範圍，要改宣告）。
- **C**：初稿留著當正式版。

### Q3 場景物件的模型走哪條製作路線？

**例子**：出發門、倉庫箱、任務白板、撤離點的標示要從盒子換成「看得出是什麼」的東西。地圖是 Goxel 的方塊、每面一種顏色；角色與武器是 Blender 的低多邊形＋貼圖。

| | 做法 | 好處 | 代價 |
|---|---|---|---|
| **A** | 先維持盒子，到正式地圖那一期再一起定 | 現在不花工 | 之後每一件都要重新討論風格 |
| **B** | **Goxel 做方塊模型 → Blender 轉 FBX** → 現有的 model loader（只收 FBX，`engine/modules/model/include/engine/model/FbxLoader.hpp:77`） | 和地圖同一種畫風、同一個工具；Engine 不改；會動的（門滑開）照現在用 Transform | 每件多一步 Blender 轉檔；Goxel 能匯出哪些格式本卡憑記憶（OBJ、glTF 等），**未確認** |
| **C** | Blender 做低多邊形＋貼圖（和武器同路線） | 細節多 | 和方塊地圖的畫風不一致；每件要 UV 與貼圖 |

**推薦 B（只限場景物件；角色、怪物照 C，因為要骨架）**：場景物件的畫風跟著地圖走，使用者已經用 Goxel 畫地圖、用 Blender 交模型，B 不加新工具、不改 Engine。哪一件先換，跟著用到它的批（例：撤離點外觀跟 S2）。

### Q4 第一隻怪物用 Goxel 標記裡的哪一種？方塊的大小照標記嗎？

**例子**：撤離圖的 Goxel 標了「Hooded spirits」（2×2×3 格＝約 1×1×1.5 m）、成群的「Maw packs」、高 3.5 m 的「Longarms」、沉睡的「Summons」、旅館裡 6 m 高的 Boss。#412 的說明例子是「爬行者」。

- **A**：第一隻是 **Hooded spirits**，方塊照 1×1×1.5 m。**推薦**：單隻、人形大小、數量中等，最接近 #412 M1 要驗的「巡邏、感知、近戰、受擊、死亡、掉落」；用標記的大小，換模型時 hitbox 的比例不會大變。
- **B**：第一隻用 Maw packs（成群），先驗多隻的成本（#412 M3 要量 10／50／200 隻）。
- **C**：照 #412 的例子做「爬行者」，Goxel 標記之後再對。

### Q5 正式地圖那一期，天空用什麼？

**例子**：撤離圖現在的天空是一片固定的灰藍；C3 做完後，相機能帶一張天空與照著它算的環境光（金屬會反射天空、陰面不會全黑）。

- **A**：下載一張 CC0 的 HDRI（Poly Haven），照 C3 的處理器烘。**推薦**：品質最好、授權最單純；大正溫泉町的題材可以挑陰天或黃昏。下載時再請使用者同意（附檔名、來源、大小）。
- **B**：卡片程序合成一張漸層天空。不用下載，但環境光只有顏色漸層。
- **C**：維持清除色，不接天空與 IBL。

---

## 9. 未確認

- `X1-X3 mint` 是撤離點、`M4 … dormant` 的意思：照圖層名推的。
- 圖層的盒數是 Goxel 的區塊數（16³ 的 block），不是 voxel 數或標記個數；`Hooded spirits` 有幾隻要看盒子的分布，本卡沒算。
- 兩個 TPS FBX 沒有 `grip_l`、`muzzle`：只用 `strings` 掃。
- Goxel 能匯出的格式（Q3 B）：憑記憶。
- 第 6 節的授權：憑記憶。
- `biome_trial` 的原始檔在哪：本卡沒找到。
- `~/Downloads` 的 `Kiriyu_Town_1000_*` 是不是要用的圖：本卡只讀了圖層名。

## 10. 出處

- 前一次盤點：`asset-inventory-research.zh-Hant.md`（#424）、`asset-inventory-checklist.zh-Hant.csv`；HANDOFF `v8-research-asset-inventory-q1-q5`。
- 方案：`safehouse-phase2-declaration.zh-Hant.md`（#463 分支）；`research/safehouse-prep-phase-research.zh-Hant.md`；`safehouse-phase1-declaration.zh-Hant.md`；`cutscene-product-deploy-shot-declaration.zh-Hant.md`；`games/object_fps_pvp/docs/game-flow.zh-Hant.md`；`merchant-declaration.zh-Hant.md`；`render-c-shadow-environment-declaration.zh-Hant.md`；`render-effects-declaration.zh-Hant.md`；`render-pipeline-f-declaration.zh-Hant.md`；`animation-profile-declaration.zh-Hant.md`（#462 分支）；`research/portals-research.zh-Hant.md`（#429 分支）；`research/monster-ai-research.zh-Hant.md`；`inventory-i4-integration-declaration.zh-Hant.md`；`rebuild-batch-plan.zh-Hant.md`；`big-map-declaration.zh-Hant.md`；`docs/dev_logs/2026_11_26_gyo2_big_map_extraction.zh-Hant.md`。
- HANDOFF：`v8-arch-gyo2-fists-fp-clips-delivered-seconds`、`-anim-locomotion-set-from-user`、`-anim-wait-and-i4-move`、`-safehouse-depart-to-lobby`、`-safehouse-phase2-render-c4-cards`、`-approve-463-safehouse-phase2`、`-portals-research-held`、`-portals-q1-q5`、`-render-a4-u1-u2`。
- 素材與程式：`assets/object_fps_pvp/`（`maps/`、`scenes/`、`timelines/`、`items/`、`audio/sfx.json`、`weapons/`、`LICENSES/SOURCES.zh-Hant.md`）；`games/object_fps_pvp/src/client/{ClientWorld.cpp,FixtureView.cpp,Pages.hpp}`；`engine/modules/model/include/engine/model/FbxLoader.hpp`。
- repo 外（只讀）：主 checkout `build/art-source/`（`README.md`、`object_fps_pvp/maps/README.md`）；`~/Code/GitHome/Map/*.gox`；`~/Documents/3DModel/`（只看檔名）。

## 11. 使用者的決定（2026-12-09）

**原話**：「Q5: 把地址給我，我自己去看。其他照建議」，之後「Q5 選 A」，再補「但是需要找那種霧濛濛的，比較和主題相關。」（本卡會話，使用者本人）。

| 題 | 定下的 | 比過、沒選的 | 牽動 |
|---|---|---|---|
| Q1 | **A＋B**：CG＝2D 的一枚圖（loading 背景、主選單、結算插圖）＋遊戲裡即時播的過場 | C 預錄影片（Engine 沒有影片播放，要新的 Module） | CG1、CG2、CG6 是使用者畫的 PNG；過場照 #443 的 timeline 做法；CG5 不做 |
| Q2 | **A**：安全屋的 Goxel 圖在 S2 之前給；E2 照初稿做完 | B 現在給（要改 #463）；C 初稿當正式版 | 換圖時一次重放 scene 三組、出生點、出發過場的相機鍵（MP1、CG3） |
| Q3 | **B**：場景物件用 Goxel 做方塊模型 → Blender 轉 FBX；角色、怪物照 Blender 低多邊形（要骨架） | A 先維持盒子；C 場景物件也走 Blender 低多邊形 | SC1、SC3～SC5、SC8～SC11 換模型時走這條；哪一件先換跟著用到它的批 |
| Q4 | **A**：第一隻怪物是 Hooded spirits，方塊約 1×1×1.5 m（照 Goxel 標記） | B Maw packs（成群）；C #412 例子的爬行者 | #412 M1 的方塊大小 |
| Q5 | **A**（使用者看過網站後定，原話「Q5 選 A」）：正式地圖那一期下載一張 CC0 的 HDRI（Poly Haven），照 C3 的處理器烘成天空、diffuse、specular | B 卡片程序合成漸層天空；C 維持清除色 | EV1。哪一張、什麼解析度在正式地圖那一期挑；下載前仍要使用者同意（附檔名、來源、大小），授權記進 `LICENSES/SOURCES.zh-Hant.md`。來源：https://polyhaven.com/hdris 、授權頁 https://polyhaven.com/license |

**Q5 的補充條件（使用者 2026-12-09）**：天空要「霧濛濛的，比較和主題相關」。本卡在 Poly Haven 用 Weather 篩選 `Fog`（https://polyhaven.com/hdris?weather=fog ，2026-12-09 看到 11 張；只看列表，沒下載）：

| 候選（網址 `https://polyhaven.com/a/<id>`） | 說明 | 本卡看法 |
|---|---|---|
| `misty_pines` | 霧中的松林 | 最接近杉林、山間溫泉町的題材 |
| `kloofendal_misty_morning_puresky` | 霧晨，Pure Sky（去掉地面，只有天空） | 地平線以下沒有別處的地景，適合蓋在 voxel 地圖外面 |
| `kloofendal_28d_misty_puresky` | 起霧，Pure Sky | 同上 |
| `misty_dawn`、`misty_farm_road`、`kloofendal_misty_morning`、`kloofendal_28d_misty`、`spruit_dawn`、`golf_course_sunrise`、`kloppenheim_04`、`beach_parking` | 其他標了 Fog 的 | 帶地面（農地、海邊、停車場等），地平線以下會露出和地圖不搭的景 |

- 建議（本卡）：在 Pure Sky 版和 `misty_pines` 之間挑。帶地面的版本，地圖邊緣往外看會看到 HDRI 裡的別處地景。
- 霧的感覺不只靠天空：D1 的距離霧（已合併）照 EV3 在產品接上，霧色取天空地平線附近的顏色，遠景才會一起淡進霧裡。
- 下載前仍要使用者同意，並附上檔名、解析度、大小；授權到 https://polyhaven.com/license 確認。

**比過再定（使用者 2026-12-10）**：先選了 `misty_pines`（原話「選 misty_pines」），同日改為和 `kloofendal_28d_misty_puresky` 並排比較後再定（原話「kloofendal_28d_misty_puresky 這個也下下來吧，後續我看看2邊的效果。」）；兩張 4k 已下載到主 checkout 的 `build/art-source/object_fps_pvp/sky/`（git 不追蹤，README 有來源、作者、CC0、大小、SHA-256）。**比過後選定（使用者 2026-12-10）**：原話「選 kloofendal_28d_misty_puresky」。正式地圖的天空用 `kloofendal_28d_misty_puresky`（https://polyhaven.com/a/kloofendal_28d_misty_puresky ，4k，4096×2048）。比較用的展開圖（純 Python 解 RGBE、Reinhard 色調映射、1024×512；不是引擎實際渲染）在主 checkout `build/evidence/sky-hdri-preview/`。比較時給使用者看的理由（使用者沒有另外說明）：`misty_pines` 的樹固定在很近的距離，和地圖自己的地形、邊緣的樹接不上，容易穿幫；Pure Sky 的地平線交給地圖自己填，而且有明確的太陽方向，可以和場景的平行光對齊。

- 比過、沒選的：`misty_pines`（帶松林與地面；並排比較後沒選）、`kloofendal_misty_morning_puresky`（Pure Sky，地平線以下沒有地景）。
- 牽動：Pure Sky 的下半部是天空延伸下來的漸層，地平線以下要由地圖自己填（地形、遠景或霧）；場景的平行光方向對齊 HDRI 裡的太陽。地圖邊緣的處理在正式地圖那一期定。
- 解析度：已下載的是 4k；進 repo（`assets/object_fps_pvp/`，照 C3 #468 的 `ibl` recipe）時再定要不要縮，授權記進 `LICENSES/SOURCES.zh-Hant.md`。
