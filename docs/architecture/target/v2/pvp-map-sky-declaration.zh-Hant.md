<!-- batch: v8-product-pvp-map-sky -->
# 宣告：正式地圖的天空與天空的環境光（`v8-product-pvp-map-sky`）

2026-12-26，任務卡，作者 Opus 5.6／high。上層：主會話（架構師）。基底 master `913374e14`，行號都以它為準。

**狀態**

- **第 1 個 PR（`-sky`）已合併**（#644，`003ac0c0a`）。使用者 2026-12-26 選 Q1＝A，原話「照建議，天空先做、光之後再做，怪物走門延後」（`v8-product-pvp-map-sky-q1-a`）；同日決定先放 `kloofendal` 的 2k，原話「照建議，天空圖先放進專案」（`v8-product-pvp-map-sky-asset-2k`）。
- **使用者在遊戲裡看過，通過**（測試卡「天空-1」，2026-12-27，原話「沒問題，時間那個東西，需要重新設計HUD的，不用管。」）。維持 2k 這一張，Q2 結案；「残り」在亮處的可讀性歸到之後的 HUD 重新設計。
- **第 2 個 PR（`-light`）已核准動工**：使用者 2026-12-27 21:41 在主會話回答，原話「都照建議」，即動工核准與 Q3＝A（釘槍先不等 ORM 圖，AK 有金屬感）。對象是宣告 `1c97c519d`：第 4 節，和第 5～9 節標「第 2 個 PR」的部分，含第 7 節的 HDR 與編輯器畫面兩項。第 6.2 節的離屏圖先做、先給主會話看；正式實作在 #653 合併之後，先併當下的 master。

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
└─ 第 2 個 PR  牆朝太陽的一面亮、背面暗，AK 的金屬反射天空（第 4 節）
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

## 4. 第 2 個 PR：天空的環境光（`-light`，已核准）

2026-12-27 補細節。基底 master `d2868a1c3`，這一節的行號以它為準。第 1.2 節寫的「六處」照當下的程式重數，是八種東西（第 4.4 節）。

### 4.0 做完時，玩家看到什麼

```text
撤離圖的同一條街
├─ 現在    每面牆是固定的顏色；太陽在天上，牆不理它
└─ 做完    朝太陽（+X）的牆明顯變亮，背面（−X）最暗，地面比現在亮一點
           AK 的鐵管、鐵板映出天空，轉身時亮的地方會跟著移動
           釘槍有一點光澤，但黃色塑膠和黑色金屬還分不開（Q3）
```

安全屋、訓練場、轉角圖、`biome_trial` 沒有天空，畫面和現在一樣。同一把槍在安全屋和撤離圖看起來會不同。

### 4.1 補細節時發現的四件事

第 1 個 PR 的宣告沒有寫到，每一件都改變做法：

1. **地圖的顏色已經畫了明暗。** 七張地圖的調色盤，每種顏色的六個面都是同一組比例：上 1.0、±X 0.8、±Z 0.65、下 0.5（逐項算過；`biome` 一種、`kiriyu_town_graybox` 兩種差 0.01，是取整）。直接打光，明暗會算兩次。→ 有光時六個面都用「上」那一面的顏色（第 4.4 節）。
2. **槍的模型沒有金屬的資料。** `Model::Material` 只有底色與底色圖（`engine/modules/model/include/engine/model/ModelData.hpp:66-80`），repo 與 `build/art-source/` 都沒有 ORM 圖。只換材質，槍不會有金屬感。→ 用一份資料寫哪些材質是金屬（第 4.3 節）；釘槍整把只有一張圖、一個材質，分不開（Q3）。
3. **設定頁的亮度和光會衝突。** 亮度不是 100% 時，相機改用 `Hdr` 加沒有曲線的 `Linear`（`src/client/SettingsInForce.cpp:36-66`）。不受光的顏色不會超過 1，所以以前沒有問題；打光後朝太陽的面是 2.6，會直接變成純白。→ 有光的相機改用另一種做法（第 4.5 節）。**天空現在已經有這個問題**：第 1 個 PR 的離屏圖，同一個點在 100% 是 (182, 186, 198)，150% 是 (255, 255, 255)；照 50% 的 (157, 160, 171) 反推，調到 95% 反而會比 100% 亮，約 (209, 213, 228)（推算，沒有畫過）。
4. **環境圖讀不到時，世界會全黑。** 天空讀不到只是露出清除色；光讀不到，受光的材質就沒有光。→ 要有退路（第 4.4 節第 4 點）。

### 4.2 天空的資料：`skies.json` 加選填的 `light`

```text
skies/skies.json
  { "id": "kiriyu_mist", "image": …, "brightness": 1000, "rotation_degrees": 0,
    "light": { "diffuse":  "object_fps_pvp.sky.kiriyu_mist.diffuse",
               "specular": "object_fps_pvp.sky.kiriyu_mist.specular",
               "intensity": 1000 } }

skies/kiriyu_mist_diffuse.ibl    {"source": "kiriyu_mist.hdr", "map": "diffuse",  "size": 512}
skies/kiriyu_mist_specular.ibl   {"source": "kiriyu_mist.hdr", "map": "specular", "size": 256}
```

- 有 `light` 就要有 `diffuse` 與 `specular`；`intensity` 可省略，省略時是引擎的預設（1000）。包成一個物件，就不會出現只寫一張的狀態。
- 沒有 `light` 的天空只畫、不打光，和第 1 個 PR 一樣。刪掉這幾行就能關掉光，不必改程式。
- 旋轉用同一個 `rotation_degrees`，天空與光不會各轉各的。
- 不進內容的 hash，Match 不讀，同第 3.2 節。

**檔案增加多少**：

| 項目 | 大小 |
|---|---|
| 進 git | 兩份配方，各約 60 B。原圖共用已經在的 `kiriyu_mist.hdr`，**不再加圖** |
| 安裝檔：diffuse（每面 32） | 0.05 MB |
| 安裝檔：specular（每面 256，9 層） | 4.19 MB |
| 合計 | **4.2 MB**；記憶體與顯示記憶體也各約多 4.2 MB |

specular 選 256 而不是 512（16.8 MB）：512 只有像鏡子一樣光滑的東西才看得出差別，這裡最光滑的材質 roughness 是 0.35。之後要鏡面時，改配方的 `size` 就好。

### 4.3 哪些東西是金屬：新檔 `surfaces/surfaces.json`

```text
{ "version": 1,
  "roughness": 0.9,                               ← 沒有列到的東西：不反光、不是金屬
  "models": [
    { "model": "object_fps_pvp.model.patchwood_ak",
      "materials": [ { "name": "Dull sheet steel", "roughness": 0.5, "metallic": 1.0 }, … ] },
    … ] }
```

- 用模型的 asset id 加材質的名字找。名字是模型檔裡就有的，不改模型檔。
- **AK**（第一人稱、第三人稱兩個模型，名字相同）：15 個材質裡 6 個是金屬——`Dark round scrap tubing`、`Blued steel • M10-pattern upper`、`Dark steel shadow`、`Bright chipped steel`、`Unfinished steel block`、`Dull sheet steel`。起始值 roughness 0.35～0.6、metallic 1，其餘是木頭與膠帶，用預設。
- **釘槍**：整把一個材質，貼圖同時有黃色塑膠與黑色金屬。只給一點光澤（roughness 0.45、metallic 0），不當成金屬，否則黃色塑膠會像金屬（Q3）。
- 人物、手臂、地圖、門、箱子不列，用預設。
- 檔案不在：全部用引擎的預設值，`leftOut` 說一次。格式錯、數字不在 0～1、同一個模型或名字寫兩次：讀取失敗並指出檔名。列了模型裡沒有的材質名字：由出貨內容的測試擋下（L9），執行時不另外警告。

數值是起始值，在遊戲裡看過再調，不用重新建置程式。

### 4.4 程式

新檔 `present/Surfaces.{hpp,cpp}`（讀 `surfaces.json`）與 `src/client/SceneLight.{hpp,cpp}`（這一段有沒有光、材質、相機）。

1. **`SceneLight`（Frame World 的資源）**：這張圖的天空有 `light` 時，請求兩張圖並記下「有光」；否則是「沒有光」。兩張圖和天空一起算進載入進度（`TrackReadiness`）。
2. **材質**：一個函式，輸入 `Mesh3d` 與表面的數值，輸出 `MeshMaterial3d`。沒有光時輸出空的，引擎就照舊用不受光的材質畫（`render/Drawables.hpp:661-670`），所以沒有天空的圖畫面不變。八種東西都經過它：地圖、人物身體、手上的武器（第三人稱）、第一人稱武器與手臂、門、地上的物品、標靶、商人與寶箱等固定物。
   - 選單的人物（`ScreenFigures.cpp`）與戰鬥報告頁的人物（`RoundFigure.cpp`）**不打光**：它們不在這張地圖裡，相機也不掛光。
   - 兩面都畫（`cull` `None`），和現在相同，不會因為換材質而破洞。
   - **地圖的調色盤**：有光時，每種顏色的六個面都用「上」的顏色。這只適用於明暗由工具照固定比例畫進去的圖；出貨內容的測試檢查有光的地圖都符合那組比例（L8），以後有「上面是草、側面是土」的顏色時會失敗，提醒要改做法。
3. **相機**：世界、第一人稱武器、過場三台掛 `EnvironmentMapLight`，並把 `AmbientLight` 設成 0（天空的光已經包含各方向，再加引擎預設的 80 是重複）。`kCutsceneSurround`、戰鬥報告頁、選單的相機不掛。
   - 武器相機可以掛光，不能掛 `Skybox`（第 3.3 節）：光只影響材質，不會蓋住世界。
4. **讀不到時的退路**：兩張圖有任何一張失敗，三台相機拿掉 `EnvironmentMapLight`，`AmbientLight` 改成 `intensity` 的亮度，記一次警告。畫面變成均勻的亮，沒有方向，但看得見、能玩。
5. `ClientWorld.cpp` 只加接線。**不加平行光、不開陰影**（第 2 節：太陽已經在環境圖裡）。

### 4.5 設定頁的亮度

`FollowPicture`（`src/client/SettingsInForce.cpp:40`）看相機有沒有標記元件 `LitCamera`（第 4.4 節第 3 點掛光時一起放，走退路時留著）：

| 相機 | 亮度不是 100% 時 |
|---|---|
| 有光 | 只放 `ColorGrading` 的曝光，不放 `Hdr` 與 `Linear`。受光的材質與天空在自己的 shader 裡先乘亮度、再過曲線（`standard.frag.hlsl`、`skybox.frag.hlsl`），所以不會一調就變白 |
| 沒有光 | 和現在相同 |

- 天空在這三張圖上，亮度 150% 不會再是純白：第 4.1 節第 3 點的那個點，算出來是 (204, 208, 222)。同一套算式在 100% 算出 (182, 186, 198)，和離屏圖相同。主會話把「150% 變白」留給之後的「室內亮度與光」；這裡不改就會連牆一起變白，所以一併處理，那張卡要扣掉這一項。
- 三張圖的世界、武器、過場相機畫的東西，做完後全部是受光的材質或天空，沒有東西會漏掉亮度。以後加不受光的 3D 特效（槍口火光等），亮度不會作用在它上面；寫進 `LitCamera` 的註解。

### 4.6 和 #652（門相機）的關係

- 遊戲還沒有用 `portal_view`（遊戲的程式 0 處），所以這個 PR 沒有東西要改。
- 之後把門放進遊戲的卡，要在門相機（`PortalCamera`）上放同樣的光、`AmbientLight` 與天空，否則門裡面的世界會全黑。第 4.4 節第 3 點寫成一個可以對任何相機呼叫的函式，那張卡直接用。
- 門相機的圖是 8 位元，`Hdr` 的玩家相機會把亮度作用兩次（`portal-view.zh-Hant.md` 第 2 節）。第 4.5 節的做法不用 `Hdr`，有光的圖就沒有這個問題。

### 4.7 預估的顏色

用引擎的曝光與曲線算的，不是畫出來的圖；漫射加 4% 的反射，`intensity` 1000。數字是 `kiriyu_extraction_250m` 24 種顏色的平均灰階（0～255）：

| 面 | 現在 | 做完 | 如果不拿掉畫好的明暗 |
|---|---|---|---|
| 朝太陽 +X | 101 | 177 | 157 |
| 背太陽 −X | 101 | 86 | 72 |
| 上 | 127 | 141 | 141 |
| +Z | 82 | 128 | 96 |
| −Z | 82 | 106 | 78 |
| 下（天花板、屋簷底） | 64 | 99 | 62 |

- 只有背太陽的面比現在暗，而且只暗一點。第 1 個 PR 擔心的「站在暗面很難看見」，程度比原本想的小：光差 6.4 倍，經過曲線後畫面上是 177 對 86。仍要在畫面上判斷。
- 米白色的牆朝太陽的面是 (244, 225, 190)，接近白。覺得刺眼時降 `intensity`：700 時平均是 157，背面是 73。
- 程式：主 checkout `build/evidence/v8-product-pvp-map-sky/lit_colours.py`。

### 4.8 已知的限制

- **屋內、地下和屋外一樣亮**：環境圖不會被牆擋住，撤離圖的地下層也有朝太陽的亮面。現在是全部一樣亮，所以不比現在差。要屋內變暗，是「室內亮度與光」那張卡。
- 東西沒有影子，站在地上會有一點浮。
- 影子與暗角畫在貼圖上的部分（釘槍的貼圖、人物的陰影色）還在，會和光疊在一起。

---

## 5. 效能

- **預估**：第 1 個 PR 多一個全螢幕三角形、每個像素取樣一次 cube，只畫在沒有東西擋住的地方（C 段宣告第 4.3 節第 3 點）。預期影響小，**未量**。第 2 個 PR 讓每個像素都算光（多取樣兩次 cube、材質多三張圖），影響比較大，要量完才談合併。
- **第 2 個 PR 怎麼量**，分兩步，兩份內容只差 `skies.json` 的 `light` 那幾行，程式是同一個：
  1. **離屏**（不開視窗，不用等使用者）：沿用第 1 個 PR 的離屏圖程式，在撤離圖的同一個出生點畫 1920×1080，各 300 幀，記每幀從送出到 GPU 做完的時間的中位數與範圍。三個視角：平視街道、抬頭、貼著牆（整個畫面都是受光的面）；各量 MSAA 關與 4x。兩份交替跑三輪，避免溫度造成的差。Mac 的時段向主會話要。
  2. **遊戲裡**：使用者看畫面的那一次，由測試卡開效能 HUD，關 VSync，在同一個出生點讀 `Frame` 5 次，開關光各一次。`GPU done <=` 是上限，不是 GPU 的實際時間，所以主要比 `Frame`。
- **Windows** 是主要平台：等使用者下次在 Windows 測試時用同樣的步驟量，這次不擋合併。
- **全量重負載**（多人、怪物、長時間）：這張卡不做；要做會先問使用者。
- 停下回報的線：同一視角、同一個 MSAA 的中位數增加超過 1.0 ms（離屏與遊戲裡都算）。這是停下來給使用者決定，不是自動放棄。

---

## 6. 行數、模型、測試

| PR | 估計（新增＋刪除） | 停止線 |
|---|---|---|
| 1 `-sky` | 約 1,000：程式 260、測試 300、`mutations.json` 100、資料與文件 40、這份宣告約 300 | 1,500 |
| 2 `-light` | 約 1,500：程式 430、測試 480、`mutations.json` 250、資料與文件 60、這份宣告約 280 | 1,900 |

都低於 2,000 行。第 2 個比原本粗估的 800 多，差在金屬的資料檔、亮度設定、讀不到時的退路，和突變清單。拆成兩個不是因為行數：第 1 個不改變任何現有東西的顏色，可以先給使用者；第 2 個會改變整個畫面，要另外看。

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

### 6.2 判定（第 2 個 PR）

| 條款 | 內容 | 在哪裡驗 |
|---|---|---|
| L1 | `skies.json` 的 `light`：選填；少一張、空字串、不認得的欄位、`intensity` 不是有限的正數，都是錯誤；省略 `intensity` 用引擎的預設 | client 測試 |
| L2 | `surfaces.json`：每一條拒絕都有案例；沒有列到的用檔案的 `roughness`；檔不在時 `leftOut` 說一次 | client 測試 |
| L3 | 有光的圖：八種東西各至少一個，材質是受光的，底色與底色圖和不受光時相同，粗糙度與金屬照資料 | client 測試 |
| L4 | 沒有光的圖：八種東西都沒有材質、相機沒有光，和現在一樣 | client 測試 |
| L5 | 世界、武器、過場三台相機有光、`AmbientLight` 是 0，強度與旋轉照資料；過場外圍、戰鬥報告頁的相機沒有 | client 測試 |
| L6 | 任何一張圖讀不到：遊戲照樣開始，三台相機改成均勻的亮，警告剛好一次；兩張各一案 | client 測試 |
| L7 | 載入等兩張圖 | client 測試 |
| L8 | 有光時地圖六個面的顏色相同，等於「上」的顏色；沒有光時是原本的六個。出貨內容：有光的地圖，每種顏色都符合固定比例（容許取整的差） | client 測試 |
| L9 | 出貨內容：`light` 的兩個 id 在 catalog 裡是 `image`；`surfaces.json` 列的模型與材質名字都存在 | client 測試 |
| L10 | 亮度：有光的相機只有 `ColorGrading`，沒有 `Hdr` 與 `Tonemapping`；沒有光的相機照舊；改回 100% 都拿掉 | client 測試 |
| L11 | 從沒有光的一段走到有光的一段再回來，材質與相機跟著換 | client 測試 |

- 光算得對不對（方向、反射、曝光、曲線）由引擎的 `sdl_gpu.environment`、`sdl_gpu.lighting` 守，遊戲不重複。
- **動工後的第 1 步**：先畫離屏圖，看四件從程式看不準的事——每一種模型的法線有沒有反（兩面都畫時，正反面判錯會從另一邊受光）、AK 的金屬在 `kloofendal` 下像不像金屬、亮度 50%／150%、只拿掉環境圖時退路的樣子。法線有反而且只能改引擎時，是停止條件 1。
- 既有判定的改動：預期沒有。設定頁現有的亮度測試用的是沒有天空的圖。

**突變**（約 15 條）：八種東西少一種、沒有光也給材質、調色盤不換、金屬與粗糙度對調、名字對到別的模型、武器相機沒有光、過場外圍也有光、`AmbientLight` 沒有設 0、旋轉不套用、強度不套用、載入不等 specular、退路不做、警告每幀都說、有光的相機仍用 `Linear`、亮度回到 100% 不拿掉。改動行的自動突變照工具的上限。

---

## 7. 先後、碰到的檔、停止條件

- 合併排在撤離 #596 之後。動工前與最後一輪 L1 之前各跟上一次 master。
- 共同的檔：`ClientWorld.cpp`（#596 改 `BuildGame` 兩小段；#603、#622、#624、大廳）、`ClientWorld.hpp`（#596、#603）、`asset_catalog.json`（#603）。這張卡在 `ClientWorld.cpp` 只動 `BuildGame` 的準備、`TrackReadiness`、`RevealUnderCover`、`ConfigureClient`、`RegisterFrameTypes`（登記）、`LoadPresentation`（讀 `skies.json`）六處。

- **第 2 個 PR**（以 master `d2868a1c3` 對過）會改的檔：
  - `ClientWorld.cpp`（`ShowArena`、`AddCharacters`、`AddViewmodel`、`PaletteOf`、`TrackReadiness`、`BuildGame` 的準備、`LoadPresentation`），預估 60 行；`ModelDraw.*`、`SkyView.*`、`Skies.*`、`DepartureView.*`、`SettingsInForce.cpp`、`GroundView.cpp`、`FixtureView.cpp`、`TargetView.cpp`、`InteractionView.cpp`、`CMakeLists.txt`、`asset_catalog.json`。
  - 開著的 PR 裡只有 #653（協力撤離）碰到同樣的檔：`ClientWorld.cpp` 28 行、`asset_catalog.json` 5 行、`ClientWorld.hpp` 12 行。#628、#630、#655 只有 `mutations.json` 相同。**#653 合併後才動工**（主會話 2026-12-27，遊戲層一次一個）。和怪物本體第 2、3 個 PR 誰先，由主會話看哪個先備好再定；第 6.2 節的離屏圖那一步，核准後可以先做，不佔合併順序。
  - 還沒開 PR 的怪物本體（畫面的那一個）會多一個生成 `Mesh3d` 的地方。誰後合併，誰讓怪物經過第 4.4 節的函式；漏掉時，怪物在撤離圖會是不受光的平面顏色。

**停下回報的條件**（第 2 個 PR 的行數改看 1,900，`ClientWorld.cpp` 改看 90 行；其餘共用）：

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
| 釘槍的 ORM 圖（分開金屬與塑膠） | 使用者做好那張圖（Q3＝A） |
| 法線圖 | 有任何一張 `_N` 圖交進來 |
| 選單與戰鬥報告頁的人物打光 | 使用者覺得和遊戲裡差太多 |
| **門的 HDR 圖**（相機畫的圖可以存大於 1 的光；`portal-declaration.zh-Hant.md` 第 3.3、12 節把它移到「燈光接門」，觸發寫「燈光那張卡合併後」）。**第 2 個 PR 不做，現在仍沒有人做**，歸到「室內亮度與光」那張卡。第 2 個 PR 之後也還用不到：玩家的相機不用 `Hdr`，門裡與門外都在 shader 裡過同一條曲線，8 位元的圖不會多壓平亮部 | 遊戲的相機開始用 `Hdr`（例如 bloom），而且門已經放進有光的圖 |
| **場景編輯器與地圖工具的畫面**：已知、這批不改工具。它們用不受光的顏色畫地圖，做完後同一張撤離圖，工具裡看到的是畫好明暗的顏色，遊戲裡是打光的顏色。改了地圖的顏色要進遊戲看 | 使用者在工具裡調顏色或擺東西時，覺得和遊戲差太多；登記為工具線的後續 |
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

### 8.1 第 2 個 PR

由測試卡開，單人、撤離圖，步驟在動工後寫。先給離屏圖，再開遊戲。

1. 繞著一棟房子走一圈：亮的那面和暗的那面，明暗差可以嗎？會不會太刺眼或太暗？
2. 拿 AK 慢慢轉一圈：金屬的部分像金屬嗎？釘槍呢？
3. 找一個站在暗面的人（或標靶），和站在亮面的比，看得清楚嗎？會不會不公平？
4. 走進屋內和地下：和現在一樣沒有變暗，暫時可以接受嗎？
5. 「設定」的「明るさ」調到 50% 和 150%，天空、牆、槍有沒有一起變、有沒有變成一片白？

亮度（`intensity`）、太陽的方向、每種材質的反光都在資料裡，看的時候可以改了重開。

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

### Q2 天空的原檔用多大的放進 repo？（2026-12-27 已定：A，維持 2k）

**什麼時候問**：使用者在遊戲裡看過天空之後（主會話 2026-12-26）。現在先放 A 的 2k（使用者同日決定，`v8-product-pvp-map-sky-asset-2k`），合併不等這題。

- **(a) 什麼事**：同一張卡，你在遊戲裡選定天空之後，把那一張放進 repo 的時候。
- **(b) 現在**：兩張 4k 原檔都在 repo 外面。
- **(c) 為什麼要決定**：放進 git 之後刪不掉，每個人下載 repo 都會帶著它。
- **(d) 選項**（數字是 `kloofendal`）：
  - **A 2k**：repo 多 4.5 MB，安裝檔多 12.6 MB。和 4k 平均差 0.3%，因為它本來就是一片柔和的霧；差異集中在太陽的邊緣。
  - **B 4k**：repo 多 16.1 MB，安裝檔多 50.3 MB（現在整份內容是 91 MB）。太陽的邊緣比較銳利。
- **(e) 建議 A**。例外：如果你最後選的是 `misty_pines`，建議 B，因為它縮小後樹枝會明顯變糊（差 21.8%）。
- **(f) 出處**：這份第 2.1 節。

### Q3 釘槍的金屬感，怎麼做？（第 2 個 PR；2026-12-27 已定：A）

- **(a) 什麼事**：第 2 個 PR 會讓金屬映出天空。AK 的每個零件是分開的材質，可以指定「這幾塊是鐵」。釘槍整把只有一張圖，程式分不出哪裡是黃色塑膠、哪裡是黑色金屬。
- **(b) 現在**：兩把槍都沒有反光。
- **(c) 為什麼要決定**：釘槍是一開始就拿到的槍，最常看到。要像金屬，需要多一張標明「哪裡是金屬、多光滑」的圖（ORM 圖），這張圖要在 Blender 做，模型和貼圖是你做的。
- **(d) 選項**：
  - **A 先不等圖**：AK 有金屬感；釘槍整把只有一點光澤。之後有圖再補，要加一點程式讀它。代價是兩把槍的質感暫時不一致。
  - **B 等圖做好再做第 2 個 PR**：一次到位。代價是整張地圖的光都要等這張圖。
  - **C 兩把都不做金屬**：質感一致、少約 250 行。代價是槍是霧面的，看不到天空的反射。
- **(e) 建議 A**：牆與地面的明暗不需要等一張槍的圖；而且先看過 AK，才知道金屬感值不值得替釘槍做圖。
- **(f) 出處**：第 4.1 節第 2 點、第 4.3 節。

### 我自己判的，第 2 個 PR（主會話 2026-12-27 審過，都同意）

- 有光時，地圖不用畫好的明暗，六個面同一個顏色（第 4.1 節第 1 點、第 4.4 節第 2 點）。
- 金屬與粗糙度寫在新的資料檔，不改模型檔、不改引擎（第 4.3 節）。
- 亮度設定在有光的相機改用另一種做法，順帶修掉天空變白（第 4.5 節）。
- 光讀不到時改成均勻的亮，不是全黑，也不是退回不受光的材質（第 4.4 節第 4 點）。
- `specular` 用 256，安裝檔多 4.2 MB（第 4.2 節）。
- `intensity` 起始 1000，和天空的亮度相同。
- 選單與戰鬥報告頁的人物不打光（第 4.4 節第 2 點）。

### 我自己判的，第 1 個 PR（主會話 2026-12-26 都同意；核准時請逐項列出）

- 只有三張 `kiriyu_*` 有天空；訓練場、轉角圖、安全屋、試做圖沒有（第 3.1 節）。
- 比兩張天空用重開遊戲的方式，不做切換鍵（第 3.4 節）。
- 起始值：亮度 1000、不旋轉（第 3.2 節）。
- 這次不加太陽光與陰影（第 2、4 節）。
- 第 1 個 PR 只放天空那一份 `ibl` 配方，另外兩份跟第 2 個 PR（第 3.4 節）。
