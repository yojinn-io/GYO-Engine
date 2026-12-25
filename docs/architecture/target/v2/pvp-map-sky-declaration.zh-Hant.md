<!-- batch: v8-product-pvp-map-sky -->
# 宣告：正式地圖的天空與天空的環境光（`v8-product-pvp-map-sky`）

2026-12-26，任務卡，作者 Opus 5.6／high。上層：主會話（架構師）。基底 master `913374e14`，行號都以它為準。

**狀態：第 1 個 PR（`-sky`）已核准動工，範圍照宣告 `59eed13c1`。** 使用者 2026-12-26 在主會話回答，原話「照建議，天空先做、光之後再做，怪物走門延後」，即 Q1＝A（決定代號 `v8-product-pvp-map-sky-q1-a`）。第 2 個 PR（`-light`）等第 1 個合併、使用者看過天空後，補細節再請核准。**天空資料**：使用者 2026-12-26 決定先把 `kloofendal` 的 2k 放進這個 PR，原話「照建議，天空圖先放進專案」（`v8-product-pvp-map-sky-asset-2k`）；要不要換另一張或改 4k，等使用者在遊戲裡看過再問（Q2）。設計與第 9 節的自判項，主會話 2026-12-26 審過、同意。

路徑省略 `games/object_fps_pvp/`；資料在 `assets/object_fps_pvp/`；`render/`＝`engine/modules/render/include/engine/render/`。

- **核心**（開卡 brief）：「把天空和天空的環境光接進 `object_fps_pvp`。」使用者 2026-12-26 問為什麼遊戲裡看不到天空，原話「照建議，現在開天空的任務卡」。
- **種類**：功能（遊戲層）。不改 `engine/**`、`plugins/**`。
- **上段**：地圖資料加欄位、使用者指定的畫面。
- **已定、不重問的**：`v8-arch-gyo2-1210-sky-hdr-into-assets-at-ev1`、`v8-research-art-gap-q5-a`：以 `kloofendal_28d_misty_puresky` 為準；使用者在遊戲裡比過兩張後，只有選定的一張進 repo。

---

## 0. 先講結論

```text
小林進霧生的撤離圖
├─ 現在      屋頂上方是一片固定的灰藍（120, 150, 180）；整個畫面沒有任何光
├─ 第 1 個 PR  抬頭看到起霧的天空，太陽在一個固定的方向；地圖、武器、人物的顏色和現在一樣
└─ 第 2 個 PR  牆朝太陽的一面亮、背面暗，槍的金屬反射天空（要不要現在做：Q1）
```

讀現況時發現兩件事，開卡 brief 沒有寫到，會改變做法：

1. **遊戲裡沒有光，所有東西都用不受光的材質。** 掛上 `EnvironmentMapLight`，畫面不會有任何變化；要先把材質換成 `StandardMaterial`，那會改變整個遊戲的顏色與明暗（第 1.2 節）。所以拆成兩個 PR，由 Q1 決定。
2. **訓練場、轉角圖與安全屋沒有畫地板。** 現在腳下的顏色就是清除色。掛上天空，腳下會變成天空的下半部（第 1.3 節）。所以這三張不掛天空。這是從地圖資料加總推論的，還沒在畫面上確認。

---

## 1. 現況（程式與資料，不是文件）

### 1.1 引擎已經有的

| 東西 | 位置 | 這張卡怎麼用 |
|---|---|---|
| `Skybox{image, brightness, rotation}`，只是畫，不打光 | `render/Drawables.hpp:297-309` | 第 1 個 PR |
| `EnvironmentMapLight{diffuseMap, specularMap, intensity, rotation}`，**只有受光的材質會讀**，加在環境光上，不取代 | `render/Drawables.hpp:311-323` | 第 2 個 PR |
| 圖還沒載入、或不是 cube：這一幀沒有天空 | `render/Environment.hpp:7-8` | 載入失敗時看到的是清除色 |
| 抽取時每台 3D 相機各自看自己的元件 | `engine/modules/mesh_render/src/MeshRenderModule.cpp:92-98` | 相機各掛各的 |
| 天空不看相機的 `RenderLayers` | `engine/modules/render/src/Pipeline3d.cpp:270-277` | 開始畫之前不能先給圖（第 3.3 節） |
| 處理器 `render.ibl`，配方 `{"source", "map", "size"}` | `engine/modules/render/tools/ibl/IblBake.hpp:8-23`；登記在 `engine/modules/mesh_render/CMakeLists.txt` | 遊戲的主程式帶 `mesh_render`（`CMakeLists.txt:176`），直接能用，CMake 不改 |
| 配方是 catalog 的 `type` `image`、`format` `ibl`；`.hdr` 是配方的依賴，改了會重烘 | `build/cmake/GyoContent.cmake` 的 `gyo_register_content_processor`；C 段宣告第 4.7 節第 2 點 | `.hdr` 本身不登記 |
| 讀烘好的檔要 `Ktx2Loader`，上限 256 MiB | `engine/modules/image/include/engine/image/Ktx2Loader.hpp:101` | **遊戲現在只登記了 png**（`ConfigureClient`，`src/client/ClientWorld.cpp:3734` 起），要加一行 |

C 段宣告第 4 節已實作，並寫明「不做：PvP 開天空」（`render-c-shadow-environment-declaration.zh-Hant.md` 第 4.6 節），就是這張卡的範圍。

### 1.2 遊戲的光與材質

- `git grep` 遊戲的程式：`DirectionalLight`、`AmbientLight`、`PointLight`、`StandardMaterial`、`MeshMaterial3d`、`DistanceFog` 都是 0 處。**brief 說的「原有的太陽光、環境光」不存在**，沒有東西要調低。
- 沒有 `MeshMaterial3d` 的 `Mesh3d` 用內建的不受光材質（`render/Drawables.hpp:509-512`），shader 是「貼圖 × 顏色」（`engine/modules/render/shaders/mesh3d.frag.hlsl`），不讀光、曝光、環境圖，也不讀霧。
- 遊戲生成 `Mesh3d` 的地方有六處：地圖（`src/client/ClientWorld.cpp:921`）、人物與武器的 `MeshOf`（同檔 `:1002`）、地上的物品（`GroundView.cpp:101`）、標靶（`TargetView.cpp:62`）、商人與寶箱等（`FixtureView.cpp:131`）、門（`InteractionView.cpp:71`）。
- 引擎的預設環境光 80 cd/m² 在預設曝光（ev100 9.7，倍率約 0.001）下只有約 0.08。只換材質、不給環境圖，畫面會幾乎全黑。

### 1.3 相機與地圖

| 相機 | 位置 | 清除 |
|---|---|---|
| 世界 `kCamera` | `ClientWorld.cpp:3150-3160` | 先黑色；載入畫面蓋住後由 `RevealUnderCover`（`:2128-2138`）改成 `kSky`（`:182`） |
| 第一人稱武器 `kViewCamera` | `:3161-3176`，`order` 1 | 不清顏色，疊在世界上 |
| 過場 `kCutsceneCamera` | `src/client/DepartureView.cpp:111-126` | 建立時就拿到 `kSky`（`ClientWorld.cpp:3186`），平常關著 |
| HUD `kHudCamera` | `:3194-3204`，2D，`order` 2 | 不清顏色 |

每換一段地圖（安全屋 → 撤離圖），整個 Frame World 重建，`BuildGame` 用 `arenas[played]` 重新準備（`:3118`）。

各圖向上的面的面積（從 `maps/*/regions/*.json` 加總）。**「沒有畫地板」是推論，還沒在畫面上確認**：測試卡第一次為這張卡開視窗時，順便在訓練場與安全屋低頭看一眼。不成立的話，回來改第 3.1 節的理由，並重新判斷這幾張要不要天空：

| 地圖 | 場地 | 向上的面 | 腳下 |
|---|---|---|---|
| `kiriyu_extraction_250m`、`kiriyu_incident_250m` | 62,500 m² | 約 81,000 m² | 有地形 |
| `kiriyu_town_graybox` | 10,000 m² | 約 10,900 m² | 有地形 |
| `biome_trial` | 3,969 m² | 約 3,000 m² | 有地形，周圍有空的地帶 |
| `pvp_training_v1`、`pvp_corners_v1` | 400 m² | 88 m²（只有牆頂） | **沒有畫地板**，也沒有天花板 |
| `safehouse_team` | 252 m² | 89 m²（只有牆頂等） | **沒有畫地板**，也沒有天花板 |

---

## 2. 兩張圖的數字

直接解主 checkout `build/art-source/object_fps_pvp/sky/` 的兩張 4k（線性的光）。「顯示的顏色」用引擎的預設曝光與曲線算（`engine/modules/render/shaders/Tonemapping.hlsli:50-62`），不是引擎畫出來的截圖。程式與原始輸出在主 checkout 的 `build/evidence/v8-product-pvp-map-sky/`。

| | `kloofendal_28d_misty_puresky` | `misty_pines` |
|---|---|---|
| 內容 | 只有起霧的天空；下半部是往下延伸的漸層 | 松林與草地，樹離鏡頭很近 |
| 太陽 | 有，仰角 28.5°，不旋轉時在世界的 +X 偏 +Z | 看不到明確的太陽（最亮處在頭頂附近） |
| 亮度 1000 時的地平線 | (209, 208, 209)，接近白 | (170, 170, 169) |
| 亮度 500 時的地平線 | (170, 169, 170) | (131, 132, 131) |
| 照到面上的光：朝太陽（+X）／背太陽（−X） | 2.61／0.41，差 6.4 倍 | 0.80／0.87，幾乎一樣 |
| 照到面上的光：朝上／朝下 | 1.34／0.56 | 2.56／0.09 |
| 4k 縮到 2k 失去的細節（平均） | **0.3%** | **21.8%**（樹枝） |

`kloofendal` 的太陽已經在環境圖裡，約佔朝太陽那面的兩成（0.55／2.61）。第 2 個 PR 如果再加一盞平行光，太陽會算兩次，所以**不加**。

### 2.1 檔案大小與解析度

| 項目 | 4k（4096×2048） | 2k（2048×1024） |
|---|---|---|
| 進 git 的 `.hdr`（永遠留在歷史） | 16.1 MB | 約 4.5 MB（實際縮過，4,549,007 B） |
| 安裝檔增加：天空（只有第 1 個 PR） | 50.3 MB（每面 1024） | 12.6 MB（每面 512） |
| 安裝檔再增加：diffuse＋specular（第 2 個 PR） | 0.05＋67.1 MB | 0.05＋16.8 MB；specular 用 `size` 256 時 4.2 MB |
| 1080p 畫面中央，天空一格佔幾個像素 | 約 1.5 | 約 3.1 |

- 對照：現在 `assets/object_fps_pvp` 是 91 MB。記憶體與顯示記憶體各約增加和安裝檔同樣的量。
- 引擎的 KTX2 不壓縮 half float 的 cube，所以安裝檔的大小就是上面的數字。
- **建置時間**：C3 在 Mac（16 執行緒）量過每面 1024：天空 0.5 秒、diffuse 0.4 秒、specular 1.5 秒（`build/evidence/v8-arch-gyo2-render-c3/ibl_bake_1024_mac.txt`）。2k 只會更少。內容沒變就用快取，不重烘。CI 的機器核心少，**那邊的秒數未量**，實作時從 L1 的紀錄補上。
- 2k 由這張卡從使用者已同意下載的 4k 平均縮小，**不必再下載**。4k 原檔與縮小的程式留在主 checkout 的 `build/art-source/`，`SOURCES` 寫明原檔的 SHA-256（先例：`boxing_guard.fbx` 那一列）。

→ 選定 `kloofendal` 時建議 2k；使用者改選 `misty_pines` 時建議維持 4k（Q2）。

---

## 3. 第 1 個 PR：天空（`-sky`）

### 3.1 哪張地圖有天空，由地圖資料決定

| 地圖 | 天空 | 理由 |
|---|---|---|
| 三張 `kiriyu_*` | 有，同一個天空 | 正式地圖與它的前身，室外、有地形 |
| 訓練場、轉角圖 | 沒有，維持清除色 | 沒有畫地板（推論，第 1.3 節），掛了腳下會是天空的下半部 |
| 安全屋 | 沒有 | 同上；而且它是室內，之後會換成 Goxel 圖 |
| `biome_trial` | 沒有 | 試做圖，周圍有空的地帶 |

之後安全屋換了有地板、有窗的圖，在它的 arena 檔加一行就有天空，不改程式。

**為什麼不由程式決定**：「哪張圖是室外」是地圖的事實；寫在程式裡，每加一張圖都要改程式（AGENTS §1 第 1 項）。

### 3.2 資料

```text
maps/kiriyu_extraction_250m.json   加選填欄位  "sky": "kiriyu_mist"
        │  用 id 指到
        ▼
skies/skies.json（新，只有 Client 讀）
  { "version": 1,
    "skies": [ { "id": "kiriyu_mist",
                 "image": "object_fps_pvp.sky.kiriyu_mist",
                 "brightness": 1000, "rotation_degrees": 0 } ] }
        │  asset id
        ▼
asset_catalog.json → skies/kiriyu_mist_sky.ibl → skies/kiriyu_mist.hdr
```

- **亮度與旋轉放在 `skies.json`**，三張圖共用一份。程式裡不寫這些數字。`brightness`、`rotation_degrees` 可省略，省略時用引擎的預設（1000、不旋轉）；`rotation_degrees` 繞世界的 Y 軸。
- arena 的 `sky` 只是一個 id。`sim::ParseArena`（`src/sim/Arena.cpp:36`）兩端都用，Match 讀得到這個字串但不查、不用。先例：scene 的 `merchant` 和 `cutscene`（`docs/scene-format.zh-Hant.md:80-81`）。
- `sky` **不進內容的 hash**（`src/world/ContentHash.cpp:44-51`），因為只是畫面；先例是 scene 的 `color`。所以換天空不會讓 Client 與 Match 對不上。
- arena 的 `version` 維持 5：欄位是選填的，舊檔的意思不變。
- `skies.json` 不在：所有圖沒有天空，由 `LoadPresentation` 的 `leftOut` 說一次（和其他畫面檔相同）。
- 格式錯（型別不對、id 重複、亮度不是有限的正數）：讀取失敗並指出檔名。
- arena 指到不存在的 id：`client_main.cpp` 開始時警告一次，那張圖用清除色。做法同它現在的 `SlotPlaceProblems`。

### 3.3 程式

新檔 `present/Skies.{hpp,cpp}` 放型別、讀取與查找，`src/client/SkyView.{hpp,cpp}` 放「arena → `Skybox`」。`ClientWorld.cpp` 只加接線，約 20 行。

1. `BuildGame` 的準備階段：arena 有天空就請求那張圖，存成資源 `ClientSky`。
2. `TrackReadiness`（`ClientWorld.cpp:2036`）把這個 handle 算進載入，進度條會等它。讀取失敗算完成、不擋遊戲（同檔現有的規則），畫面用清除色，並記一次警告（審查後加：否則畫面和「沒有天空的圖」一樣，看不出是資料、建置還是程式的問題；過場讀取失敗也是這樣記）。
3. 世界相機先掛一個**沒有圖**的 `Skybox`；`RevealUnderCover` 在現在換成 `kSky` 的同一個地方給圖。理由：天空不看 `RenderLayers`，太早給圖，載入畫面出來之前會先露出天空。
4. 過場相機經 `DepartureViewSetup` 拿到同一個 `Skybox`。它平常關著，不必等。現在有過場的只有安全屋，而安全屋沒有天空，所以**過場的畫面這次不變**；接上是為了以後正式地圖有過場時，天空不會突然變成清除色。
5. `ConfigureClient` 登記 `IM::Ktx2Loader`。
6. **切地圖不用寫切換的程式**：每一段都重建 World，新的一段照它自己的 arena 準備。

`kSky` 保留，值不變（它是沒有天空時的清除色，不是天空；註解寫清楚）：沒有天空的圖、圖還沒好、讀取失敗時都用它。有天空時它會被整個蓋掉，不必改值。

**HUD 與第一人稱武器**：不掛 `Skybox`，兩者的畫法不變。武器的相機**絕對不能掛**：它在世界之後畫、只清深度，掛了會用天空蓋掉整個世界（測試與突變守這一條）。要看的是可讀性：HUD 上方的時間與狀態文字會疊在接近白色的天空上（看畫面第 2 題）。

### 3.4 使用者怎麼在遊戲裡看天空

**改為併進整合版**（使用者 2026-12-26 要求只看一個整合版，不再一次測一兩個小功能；決定代號 `v8-product-pvp-one-integrated-look`）：天空不單獨開視窗，由大廳卡開的整合版一起看，預設是使用者先前看預覽選的 `kloofendal`（2k）。`misty_pines` 的那份照樣備著，使用者覺得 `kloofendal` 不好時才開，不主動要他比。下面的內容資料夾仍是帶進未進 git 原檔的方法。

用現有的 `--content DIR`（`src/client_main.cpp`），不寫切換鍵，產品裡不留只為這次比較的程式。

```text
build/evidence/v8-product-pvp-map-sky/（git 不追蹤）
├─ content-kloofendal/   整份內容，天空是 kloofendal（2k）
└─ content-pines/        整份內容，天空是 misty_pines（4k）
```

- `kloofendal` 用 2k，和建議的出貨狀態一致；使用者看到的就是之後放進 repo 的樣子。`misty_pines` 用 4k，因為縮小會糊掉樹枝。
- 兩份由同一個 commit 的內容，加上未進 git 的 `.hdr`，用 `build/assemble_runtime.py`（它已有 `--assets`、`--processors`、`--stage`）組出來。
- 要換成 `misty_pines` 時，關掉遊戲，用另一份內容再開。切換要重開遊戲，不是按一個鍵。
- 天空資料自成一個 commit：`.hdr`、`.ibl`、catalog、`skies.json`、三張 arena 的 `sky`、`SOURCES` 一列與 S10 的出貨內容檢查。原本等使用者在遊戲裡選定才放；使用者 2026-12-26 改為先放 `kloofendal` 2k（決定代號見開頭的狀態）。push 前用 `git log --stat` 確認歷史裡只有一張 `.hdr`。
- **換圖只改資料**：換掉 `skies/kiriyu_mist.hdr`，改 4k 時把 `kiriyu_mist_sky.ibl` 的 `size` 改成 1024，`SOURCES` 的那一列跟著改；亮度與方向在 `skies.json`。程式與測試不寫圖名、大小、亮度或方向。

**配方的數目**：決定寫的是三份 `ibl`。這個 PR 只放天空那一份；diffuse、specular 兩份跟著第 2 個 PR，否則會有 16.8 MB 沒有人用的檔進安裝檔。`.hdr` 只有一份，兩個 PR 共用。Q1 選 B 時三份一起放。

---

## 4. 第 2 個 PR：天空的環境光（`-light`，照 Q1）

這裡只定方向，細節在第 1 個 PR 合併後補進這一頁，再請核准。

- arena 有天空、而且那個天空寫了 `diffuse`、`specular`、`intensity`：第 1.2 節的六處改用 `StandardMaterial`；世界、過場、**武器**三台相機掛 `EnvironmentMapLight`（武器要受同樣的光，否則槍和世界的亮度對不上）。
- 旋轉用天空的 `rotation_degrees` 一個值，天空與光不會各轉各的。
- 這三台相機的 `AmbientLight` 設成 0：天空的光已包含各方向的光，再加引擎預設的 80 是重複。**不加平行光、不開陰影**（第 2 節）。
- 沒有天空的圖維持不受光的材質，和現在的畫面一樣。代價：同一把槍，在安全屋和在撤離圖看起來不同。
- 已知的限制：環境圖不會被牆擋住，所以**屋內和屋外一樣亮**。要屋內變暗，需要陰影、SSAO 或反射探針，是另外的批。
- 對玩法的影響：朝太陽和背太陽的面差約 6 倍，站在暗面的人會比現在難看見。使用者看畫面時要一起判斷。

---

## 5. 效能

- **預估**：第 1 個 PR 多一個全螢幕三角形、每個像素取樣一次 cube，只畫在沒有東西擋住的地方（C 段宣告第 4.3 節第 3 點）。預期影響小，**未量**。第 2 個 PR 讓每個像素都算光，影響比較大，要量完才談合併。
- **怎麼量**（輕量，每個 PR 一次）：同一個 build、撤離圖、單人、同一個出生點、固定視窗大小、關 VSync。兩份內容只差 arena 的 `sky` 那一行。
  - 兩個視角：抬頭（畫面多半是天空）、平視街道。
  - 讀效能 HUD 的 `Frame`、`Max`、`GPU done <=`。HUD 是最近 120 幀的平均；每個視角讀 5 次，記中位數與範圍。
  - `GPU done <=` 是上限，不是 GPU 的實際時間（`client_main.cpp:461`），所以主要比 `Frame`。
  - 一次約 5 分鐘。Mac 的時段向主會話要。
- **Windows** 是主要平台：等使用者下次在 Windows 測試時用同樣的步驟量，這次不擋合併。
- **全量重負載**（多人、怪物、長時間）：這張卡不做；要做會先問使用者。
- 停下回報的線：同一視角的 `Frame` 中位數增加超過 1.0 ms。

---

## 6. 行數、模型、測試

| PR | 估計（新增＋刪除） | 停止線 |
|---|---|---|
| 1 `-sky` | 約 1,000：程式 260、測試 300、`mutations.json` 100、資料與文件 40、這份宣告約 300 | 1,500 |
| 2 `-light` | 約 800（粗估） | 補細節時定 |

都低於 2,000 行。拆成兩個不是因為行數：第 1 個不改變任何現有東西的顏色，可以先給使用者；第 2 個會改變整個畫面，要另外看。

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作 | Opus／high | 要理解載入、換 World、相機三處的現有設計 |
| 設計審查 | Opus／high | card-flow 第 3 節 |
| 純淨 Code Review | Opus／high | 遊戲層，不是機制 |

### 6.1 判定（第 1 個 PR）

| 條款 | 內容 | 在哪裡驗 |
|---|---|---|
| S1 | `sky` 是選填：沒寫就沒有；不是字串或空字串是錯誤 | `ArenaTests` |
| S2 | 只差 `sky` 的兩份 arena，內容的 hash 相同 | world 測試 |
| S3 | `skies.json`：每一條拒絕都有案例；省略的值是引擎的預設；檔不在時 `leftOut` 說一次 | client 測試 |
| S4 | 有天空的 arena：畫面被蓋住之前，世界相機的 `Skybox` 沒有圖；之後有圖，亮度與旋轉照資料 | client 測試 |
| S5 | 武器與 HUD 的相機永遠沒有 `Skybox` | client 測試 |
| S6 | 過場相機的 `Skybox` 和世界相機的一樣 | client 測試 |
| S7 | 沒有 `sky` 的 arena：沒有天空、清除色是 `kSky`（和現在一樣） | client 測試 |
| S8 | 圖讀取失敗：遊戲照樣開始，用清除色，警告剛好一次 | client 測試 |
| S9 | 從沒有天空的一段走到有天空的一段，天空跟著換；反過來也是 | client 測試 |
| S10 | 出貨內容：三張 `kiriyu_*` 都有 `sky` 且 id 存在，每個 `skies[].image` 在 catalog 裡是 `image`（這兩項和資料同一個 commit 加）；訓練場、轉角圖、安全屋沒有 `sky` | client 測試 |

- 天空畫得對不對（方向、位置、透明物在前）由引擎的 `sdl_gpu.environment` 守，遊戲不重複。
- **動工後的第 1 步的結果**（2026-12-26，先讀程式，再由測試 S8 在 Mac 上實際跑過，一致）：沒有烘過的 `.ibl` 是**失敗**，不是一直等，所以不碰第 7 節停止條件 5。沒有 loader 的資產，只有它的（type, format）先用 `Preregister` 登記過才會等（`engine/modules/asset/src/AssetStore.cpp:700-713` 的 `Judge`），而遊戲、`world_asset` 與遊戲的測試都沒有人登記。失敗算載入完成（`engine/modules/world_asset/include/engine/world_asset/AssetView.hpp:68-79`）。S4 仍用測試自己做的小 cube（KTX2，一面 1 個 texel），S8 直接用沒有烘過的 `.ibl`。
- **分支上先放一份空的 `skies/skies.json`**（`"skies": []`）並登記 catalog：這個檔不在時會說一次 `leftOut`，而出貨內容不可以有 `leftOut`（既有測試 `[sound-abandoned-none]`）。放天空資料的那個 commit 才填進內容。
- **讀取放在 `present/Skies.{hpp,cpp}`**（第 3.3 節寫的是全放 `SkyView`）：同其他畫面設定檔（`DoorPicture` 等）的分法，讀取與查找不需要 render，`SkyView` 只剩請求圖與做出 `Skybox`。
- 新的 client 測試會讓 `client.6` 變長；分段由 #603 重切，跟上後再看要不要動。
- 既有判定的改動：預期沒有。

**突變**（下列 8 條，加上審查後的「讀取失敗每幀都警告」；另外幾條守 S1、S3 的拒絕、loader 的登記與給圖，都寫進 `docs/mutations.json`）：`sky` 進 hash；武器相機也掛天空；建立時就給圖；過場相機不給；沒有 `sky` 時拿清單第一個；旋轉不套用；亮度不套用；載入不等天空。改動行的自動突變照工具的上限。

---

## 7. 先後、碰到的檔、停止條件

- 合併排在撤離 #596 之後。動工前與最後一輪 L1 之前各跟上一次 master。
- 共同的檔：`ClientWorld.cpp`（#596 改 `BuildGame` 兩小段；#603、#622、#624、大廳）、`ClientWorld.hpp`（#596、#603）、`asset_catalog.json`（#603）。這張卡在 `ClientWorld.cpp` 只動 `BuildGame` 的準備、`TrackReadiness`、`RevealUnderCover`、`ConfigureClient`、`RegisterFrameTypes`（登記）、`LoadPresentation`（讀 `skies.json`）六處。

**停下回報的條件**：

1. 要改 `engine/**` 或 `plugins/**` 的任何公開介面。
2. 第 1 個 PR 超過 1,500 行。
3. `ClientWorld.cpp` 的改動超過 40 行。
4. 第 5 節的 1.0 ms。
5. `.ibl` 在 client 測試裡會讓載入一直等，而且只能改引擎才解得掉。
6. 需要下載任何東西。
7. 在畫面上看到 `kiriyu_*` 有沒畫地板的地方，天空從腳下露出來。

**不做**（各有觸發）：

| 項目 | 觸發 |
|---|---|
| 距離霧（遠景淡進天空的顏色；研究 EV3）。不受光的材質不讀霧，所以至少要第 2 個 PR 之後 | 第 2 個 PR 合併，且使用者覺得 150 m 外的地形消失得太突然（世界相機只畫到 150 m，`ClientWorld.cpp:148`） |
| 平行光與陰影、SSAO、Hdr 與 bloom | 使用者看過第 2 個 PR 後覺得要 |
| 訓練場與安全屋的地板 | 安全屋換 Goxel 圖時 |
| `kSky` 改名（例 `kNoSkyClear`）：它是清除色，會和真正的天空混淆（純淨審查） | 設定頁第 2 個 PR 合併後（它在同一處加一個用 `kSky` 的過場鏡頭，先改名會編譯失敗） |
| 日夜或天氣變化 | 引擎的 RC-C3-1 |

〈後續小事〉：`rebuild-batch-plan.zh-Hant.md` 搜 `天空`、`kSky`、`清除色`、`ibl`，和這張卡有關的只有 `:176`（引擎處理器的整理），不做：要改引擎。`feature-lines.zh-Hant.md:393` 的天空一列，在第 1 個 PR 裡更新狀態（和天空的資料同一個 commit）。

---

## 8. 看畫面的題目（第 1 個 PR，併進整合版看）

1. 走到街上抬頭看一圈，這個天空可以嗎？（覺得不好才開 `misty_pines` 那份。）
2. 天空會不會太亮，讓畫面上方的時間和狀態文字看不清楚？
3. 走到地圖邊緣往外看，地形和天空相接的地方奇怪嗎？

亮度與太陽的方向都在 `skies.json`，看的時候可以改了重開。

---

## 9. 要使用者決定的

### Q1 天空的「光」，現在做到哪裡？（2026-12-26 已定：A，`v8-product-pvp-map-sky-q1-a`）

- **(a) 什麼事**：天空的任務卡（`v8-product-pvp-map-sky`），動工前。天空可以只是「看得到的背景」，也可以同時「照亮地圖」。
- **(b) 現在**：遊戲裡沒有任何光。每一面牆不論朝哪邊，都是地圖檔裡的原色。
- **(c) 為什麼要決定**：之前選的方案包含「照著天空算的光」。讀程式後發現，要讓它生效，得把地圖、武器、人物、門、物品的材質全部換掉，整個遊戲的顏色與明暗都會變，工作量約是只接天空的兩倍。
- **(d) 選項**：
  - **A 分兩次**：先合併天空，你看過後，接著做光，再看一次。代價是看兩次畫面；第一次的地圖還是平的。
  - **B 一次做完**：只看一次。代價是天空要晚一些才看得到；顏色有問題時，分不出是天空還是光造成的。
  - **C 只做天空**：最省，現有的顏色都不變。代價是地圖一直是平的，槍也沒有金屬的反光。
- **(e) 建議 A**：天空可以先給你看，不影響任何現有的畫面。光會影響玩法（站在暗面的人比較難看見），值得單獨看一次再決定留不留。
- **(f) 出處**：這份第 1.2、4 節；原本的選擇在 `research/art-gap-research.zh-Hant.md` 第 11 節 Q5。

### Q2 天空的原檔用多大的放進 repo？

**什麼時候問**：使用者在遊戲裡看過天空之後（主會話 2026-12-26）。現在先放 A 的 2k（使用者同日決定，`v8-product-pvp-map-sky-asset-2k`），合併不等這題。

- **(a) 什麼事**：同一張卡，你在遊戲裡選定天空之後，把那一張放進 repo 的時候。
- **(b) 現在**：兩張 4k 原檔都在 repo 外面。
- **(c) 為什麼要決定**：放進 git 之後刪不掉，每個人下載 repo 都會帶著它。
- **(d) 選項**（數字是 `kloofendal`）：
  - **A 2k**：repo 多 4.5 MB，安裝檔多 12.6 MB。和 4k 平均差 0.3%，因為它本來就是一片柔和的霧；差異集中在太陽的邊緣。
  - **B 4k**：repo 多 16.1 MB，安裝檔多 50.3 MB（現在整份內容是 91 MB）。太陽的邊緣比較銳利。
- **(e) 建議 A**。例外：如果你最後選的是 `misty_pines`，建議 B，因為它縮小後樹枝會明顯變糊（差 21.8%）。
- **(f) 出處**：這份第 2.1 節。

### 我自己判的（主會話 2026-12-26 都同意；核准時請逐項列出）

- 只有三張 `kiriyu_*` 有天空；訓練場、轉角圖、安全屋、試做圖沒有（第 3.1 節）。
- 比兩張天空用重開遊戲的方式，不做切換鍵（第 3.4 節）。
- 起始值：亮度 1000、不旋轉（第 3.2 節）。
- 這次不加太陽光與陰影（第 2、4 節）。
- 第 1 個 PR 只放天空那一份 `ibl` 配方，另外兩份跟第 2 個 PR（第 3.4 節）。
