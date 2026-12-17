# 事前宣告：把 master 的 tools 移植到 gyo2（`v8-arch-gyo2-tools-port`）

任務卡（工具移植）2026-12-04。作者 Opus 5.5／high。只寫宣告；**動工前核准**由使用者在主會話說，核准前不實作。

**使用者原話**（2026-12-04，主會話）：「開一個任務卡，做工具移植，現在需要用工具，把任務分擔出去了。」——目標是**工具能用**（使用者自己或別人用工具做地圖、音效、UI、檢視模型），不是逐行搬。

**依據**：HANDOFF `v8-arch-gyo2-k-cancelled-port-master-tools`（K 取消、改移植 master 的 tools）、`v8-arch-gyo2-top-dirs-games-assets-tools`、`v8-arch-gyo2-big-map-source`、`v8-arch-gyo2-decisions-2026-11-26-night` (3)；SDL 宣告（`sdl-declaration.zh-Hant.md`）Q3＝(b)、P14、P22、P23、第 3.1 節「檔案對話框」列、第 6.2 節「ImGui 的全域 context」列、第 9.1 節 `imgui`／`world_imgui`／`imgui_render` 三列；`target/runtime-composition.zh-Hant.md` §3b；批次表（`rebuild-batch-plan.zh-Hant.md`）的四列：「K 已取消、改移植 master 的 tools」（`ImDrawIdx` 怎麼接）、「catalog 工具（audio_editor 寫…）搬回時照新的契約」、「移植 master 的 tools」、「待使用者定：`voxel_map_editor`…」（行號會隨批次表變動，所以寫列的開頭）。基底 gyo2 `91ecf06ed`；修訂 1 時跟上 `dffe17130`。

**修訂 1**（12-04）：敵對式檢查（Opus／high，受檢 head `7a121821d`，只給宣告、開卡原話與程式碼；全文在主 checkout 的 `build/evidence/gyo2-tools-port/adversarial-1204.zh-Hant.md`，不進 repo）結果是 blocker 1、should 12、nit 10，主會話把 S1 升為 blocker。逐條處理見第 13 節；本文直接改成處理後的樣子。

**用詞**：「**卡片判**」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可推翻。〔知〕＝一般知識、這次沒用本機原始碼查證。master 的路徑寫 `M:`（`git show origin/master:<path>`）。

---

## 現況

（本節是這條線的持續記錄；每批開始、里程碑、停下時更新。）

| 批 | 狀態 | 備註 |
|---|---|---|
| 宣告 | 修訂 1，12-04 核准 | Q1～Q4 全定＝A（12-04，HANDOFF `v8-arch-gyo2-tools-port-q1-audio-first`、`-q2-native-dialog`、`-q3-release-all`、`-q4-insert-line`）；敵對式檢查已做（使用者選「先檢查再核准」），處理見第 13 節；沒有新增要問使用者的題；交回主會話的五件已處理（第 13.3 節；第 2 點使用者選 A，HANDOFF `v8-arch-gyo2-tools-real-machine-rule-a`，已寫進第 6.1 節）；12-04 動工前核准（HANDOFF `v8-arch-gyo2-1204-approve-428-416`） |
| T0 | 已合併（PR #434，2026-12-08，`1c9a7bba2`） | 12-04 動工前核准（使用者原話「#428 核准，#416 核准」，HANDOFF `v8-arch-gyo2-1204-approve-428-416`）。三列、相機綁定、預覽、檔案對話框、嵌入字型寫完；設計審查（Opus／high：blocker 0、should 5、nit 9）與純粹 Code Review（Fable／high）的發現已修（第 4.4 節第 12～17 點，第 2 點改正）。第 7.1 節 T0-a～e、g～l 的測試本機（Intel macOS）全過（全部 282 個）；突變 36/36 killed（`tools-imgui-*` 32、`tools-dialog-*` 4）。實作時的偏離見第 4.4 節。**沒做**：清 `GyoComponents`（第 8 節第 1 個停止條件，第 4.4 節第 7 點）。**實機**：12-08 使用者在 Mac 上用日文輸入法測過 `examples/imgui_text_input`，沒有問題（原話「可以沒有問題。」「我測了」；要確認的缺陷是 Mac 日文輸入法，「和windows系統無關」，dev_log 12-08 節）；Windows 那次 12-08 使用者選 C：不當合併條件、合併後補驗，留在 Windows 檢查單（第 6.1 節 T0 列） |
| T1a | 已合併（PR #477，2026-12-10，`84d6d2667`） | 12-09 使用者在本卡說「開始 T1」。`info`、`convert` 寫完（`tools/audio_editor`，`config/tools.csv` 登記 `release=false`）；設計審查（blocker 0、should 4、nit 7）與純粹 Code Review（Opus，照 12-09 的試行，12 點）做完，處理見第 7.3 節的表；修正後測試 29 案＋CLI 本機（Intel macOS）全過，突變 25/25 killed（`tests/audio_editor/mutations.json`）。L1 三平台綠（run 48322829065，`046657210`；前一輪 linux 的 GCC 警告已修，見 dev_log） |
| T1b | PR #487、L1 三平台過、toolchain 列三平台過；已合併（#487、`6b677411f`，2026-12-11） | 12-10 主會話轉來開工。<br>寫完：視窗、`gui` 預設變體、`release=true`、`checks.json`。<br>**授權告示**：使用者 12-11 選 A（第 7.5 節）；修訂 3 改成「檔不在只警告」（`v8-arch-gyo2-1211-license-missing-warns`）。<br>審查：設計審查（blocker 0、should 2、nit 7）與純粹 Code Review（Opus，15 點）都做完，處理見第 7.4 節的表。<br>本機（Intel macOS）：ctest 317 全過（doctest 43 案、GUI 3 案），合併 gyo2 後 318；突變 21/21 killed。<br>CI：L1 run 48599353463 三平台過，和 T1a 的時間差在 ±4 分鐘內（dev_log）；package-trial run 48599345603（手動，repo 沒有 `package` label）toolchain 列三平台過。<br>分類與偏離見第 7.4 節 |
| T2 | 已合併（#490、`4ca33b1f6`，2026-12-12） | 12-11 主會話轉來「開始 T2」。<br>寫完：編輯核心（`51bb54f49`）、`plugins/imgui_tool_window`（原名 `tool_shell`；audio_editor 改用）、`gui` 預設變體、`release=true`、`checks.json`、README（鍵表）。<br>審查：設計審查（blocker 0、should 3、nit 8）；純粹 Code Review 的共用 plugin 用 Fable、voxel＋audio 用 Opus，都沒有 blocker；處理見第 7.6 節的表。工具控制器記成 T5 的第一步。<br>本機（Intel macOS）：ctest 326 全過；突變：共用 plugin 8/8、voxel 60/60、audio 40/40 killed。<br>共用 plugin 先以 `plugins/tool_shell` 提交；使用者 12-11 定名 `imgui_tool_window`（HANDOFF `v8-arch-gyo2-1211-imgui-tool-window`），同一 PR 改名搬到 `plugins/imgui_tool_window/`，突變 ID 改成 `tools-window-*`，用詞表 4.1 的 Plugin 列補通用規則。<br>CI：L1 run 48647801680 三平台全綠（linux-x64、macos-arm64、windows-x64）；改名後 run 48743975953 三平台全綠 |
| T3 | 已合併（#501、`4de50fd4b`，2026-12-14） | 12-12 主會話轉來「開始 T3」（HANDOFF `v8-arch-gyo2-1212-tools-t3-start`）；修訂 1～7 見第 7.7 節；合併記錄在 HANDOFF `-1214-merge-501-488-516`；留下的 T3-2（orbit 共用）在〈後續小事〉 |
| T4 | 2026-12-17 已合併（#526 `b903ad2cf`，`-1217-merge-526`；含字型的統一方案，第 7.8.12 節） | 12-16 主會話轉來「開始 T4」（使用者 12-16「開計劃中的卡」）。基底 `origin/gyo2` `01d5cc51d`。**12-16 動工前核准**（使用者「照建議，都核准」，HANDOFF `v8-arch-gyo2-1216-approve-wave1`）：第 7.8.10 節六項照宣告，**但 Q-T4-2＝A**（不是卡片推薦的 B），估時 32～42 h。**實作中的兩次修訂**：放入值的身分改成呼叫端給 key（12-16 使用者定案 B，HANDOFF `v8-arch-gyo2-1216-approve-512-526-500`）；重建放入值這一部分（12-17 使用者定案 A，HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`）。Engine 那一段純粹 Code Review 四輪（Fable／high），第四輪無 bug。**12-17 字型的統一方案**（使用者，HANDOFF `v8-arch-gyo2-1217-unified-font`）：宣告修訂見第 7.8.12 節，12-17 核准（HANDOFF `v8-arch-gyo2-1217-526-font-as-recommended`）；缺字 fallback 的機制已做（`fe6137fa0`）。經過見 [dev_log](../../../dev_logs/2026_12_16_gyo2_tools_ui_editor.zh-Hant.md) |
| T5 | 未開始（排在 T4 合併之後，主會話 12-16） | — |

---

## 1. 工具的例子

美術小林拿到一包槍聲 `.wav`（44.1 kHz、24 位元）。他開 **audio_editor**，按「開啟」在系統的對話框選檔，看波形、把頭尾的空白剪掉、音量調小一點，按空白鍵試聽，按「匯出」：工具寫出 48 kHz PCM16 的 `gun_shoot_ak.wav`，並在 `assets/object_fps_pvp/asset_catalog.json` 加一行 `{"id": "...", "type": "sound", "path": "..."}`。他把這兩個檔交 PR，遊戲讀得到，不必找工程師。

關卡設計小王開 **voxel_map_editor**，像 Goxel 一樣用滑鼠中鍵轉視角、`B` 筆刷、`T`／`R`／`G` 加／減／塗，畫一段街道，`Ctrl+S` 存檔：工具寫出 `gyo.voxel_grid`（原始格子）並烘成 `gyo.voxel_map`＋`gyo.voxel_region`（遊戲讀的格式，已在 gyo2）。

動畫師開 **model_viewer**，選武器的模型、播 `Reload`，在 1.887 s 加一個 `magazine_in` 事件、指一個聲音；工具寫出自己的中間文件 `gyo.model_events`，由 AssetBuilder 轉成遊戲讀的 `gyo.anim_events`／`gyo.event_sounds`（12-12 Q-T3′，第 7.7 節修訂 2；原本寫「工具寫出遊戲讀的」）。UI 設計師開 **ui_editor**，拖拉 HUD 的元素、調錨點，存成 `gyo.ui` 文件。

這四個工具都是 gyo2 的 **Product**（和遊戲同形：文件 World＋渲染 World，Extract 單向；runtime-composition §3b），用的是 Engine 的 `input`／`window`／`render`，ImGui 是接在上面的第三方 Plugin。

---

## 2. 前提

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 移植 master 的 tools，不做 K（KeepTool＋ImGui） | 使用者 11-25（`-k-cancelled-port-master-tools`） | 全部 |
| P2 | 目標是「工具能用、能分擔工作」，不是逐行搬 | 使用者 12-04（本卡原話） | 拆批順序（Q1）、打包（Q3） |
| P3 | ImGui 是 Plugin（第三方）；接在 Engine 的 `input`／`window`／`render`，不碰 SDL、不用 ImGui 官方的 SDL 後端 | 使用者 11-16（Module／Plugin 定義）、11-23（SDL 宣告 Q3＝(b)） | 第 4 節 |
| P4 | ImGui 拆兩半：widget 那半是文件 World 的 System，繪製那半是渲染 World 的 System，draw list 經 Extract 過去；沒有影像回到文件 World | 使用者 11-11（runtime-composition §3b；SDL 宣告 P23） | 第 4.2 節 |
| P4b | 預覽的合成：渲染 World **先畫場景到 render target，再畫 UI draw list；預覽視窗是 draw list 裡引用那個 render target 的貼圖 id**，由渲染 World 解析；不讀回 | 使用者 11-11（runtime-composition §3b，`runtime-composition.zh-Hant.md:41`） | 第 4.2 節第 7 點、T2、T3、T4 的預覽（修訂 1：撤回原 L-2「整窗」） |
| P5 | 不帶 master 的 `ToolFrameworkImGui`、`RenderBackendSDL`（SDL_Renderer）、`ToolFrameworkPreview` 的離屏＋讀回 | P4 的後果（SDL 宣告第 3.2 節 `RenderBackendSDL` 列） | 第 5 節每個工具的預覽 |
| P6 | Engine 不承擔工具職能；工具經資料契約交接，自己持有知識＋對齊測試，可隨時更換 | 使用者（AGENTS §1.7；記憶 `engine-not-tool-duties`） | 目錄歸屬、格式擁有者（第 5 節） |
| P7 | 頂層 `tools/<工具>/`；資產 `assets/<產品>/` | 使用者 11-23（`-top-dirs-games-assets-tools`） | 第 6 節 |
| P8 | `config/tools.csv`：登記了 release 工具時才要求每個平台都有；`voxel_map_editor` 已登記、進 CI | 使用者 11-26（`-decisions-2026-11-26-night` (3)，#354 已合併） | 批次表「待使用者定：`voxel_map_editor`…」那一題**已定**，不再問；Q3 |
| P9 | 地圖編輯器的操作與互動照 Goxel（GPL-3.0，只讀設計不抄碼） | 使用者（記憶 `goxel-reference`） | T2 |
| P10 | 檔案對話框是「Engine 的（平台差異）」、工具回來時在工具那一批加 | SDL 宣告第 3.1 節「檔案對話框」列（修訂後 N-4；卡片判、主會話收） | Q2 |
| P11 | catalog 的格式歸 asset（`GYO::Asset` 的 `Catalog.hpp`）；登記政策歸工具 | asset 宣告第 15 節第 5 項、第 5.3 節 | T1（Q4＝A）；T3 原本也列，12-12 D1 起工具不寫 catalog（`-1212-t3-tools-no-catalog-d1`），只剩 T1 的 audio_editor（留到 AssetBuilder 開卡時處理） |
| P12 | 大地圖線不等這條（地圖來源 (d1)＋(c)＋(d2) 已定；Goxel 畫、`import-gox` 進來已能用） | 使用者 11-25（`-big-map-source`） | Q1 的取捨 |
| P13 | 「兩個以上產品以同一方式組合者先成為共用 plugin」；架構師保留：**四個工具重複的選擇窗記帳與關窗提示必須真的進共用 plugin**，否則是 framework 的老問題換名 | 使用者 11-11＋架構師保留（runtime-composition §4，`runtime-composition.zh-Hant.md:61`） | 第 4.2 節第 8 點（原 L-3） |
| P14 | 組合格式（catalog plan、event sounds）是資料契約，owner 是提供該 plugin 的人 | 使用者 11-11（runtime-composition §4，`:62`） | T3 的中間文件 `gyo.model_events`（owner 是 model_viewer，讀者是 AssetBuilder；第 7.7.3 節） |
| P15 | 工具與 Engine 的交互模式 A：作者工具＝獨立 DCC，只讀寫自己的中間文件與輸出檔，不知道內容根、catalog、id；素材管理只在 AssetBuilder（第 5.0 節） | 使用者 12-13「工具交互模式選 A」（HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`，gyo2 `7ec182f42`；研究卡 #511 `tools-interaction-research.zh-Hant.md` 第 6～8 節） | 第 5.0 節；T3 修訂 6；T4 以後每個工具 |

---

## 3. 盤點：master 的四個工具與 gyo2 已有的

### 3.1 規模

| 工具 | master 行數 | GUI（ImGui）比例 | 無頭邏輯（可大半照搬） | master 的測試 |
|---|---|---|---|---|
| audio_editor | 約 2.0k | 約 33%（`M:src/AudioEditorWindow.cpp` 579） | 約 1.25k：`WavFile`、`Conversion`、`Edit`、`Waveform`、`ProjectFile`、`SoundExport`、`PreviewPlayer` | 19 個 doctest＋CLI 腳本＋依賴守衛（`M:tests/audio_editor`） |
| model_viewer | 約 3.4k | 約 37%（`ViewerWindow.cpp` 1024＋`PreviewMeasure`） | 約 1.7k：事件文件、歷史、事件檔、事件聲音、播放；預覽 370 行要重寫 | 33 個 doctest＋預覽 smoke＋CLI（`M:tests/model_viewer`） |
| ui_editor | 約 6.5k | 約 62%（`EditorApp*`、`PreviewAdapter` 715、`AssetPreviewContext` 374） | 約 2.4k：`CommandLine`、`DocumentSession`、`ElementSchema`、`GizmoMath`、`UndoStack`… | 測試函式、sRGB、CLI、Python 驗收（`M:tests/ui_editor`；數量依計法在 21～27 之間，T4 開工列清單時照實數） |
| voxel_map_editor | 約 6.4k | 約 25%（`window/EditorWindow.cpp` 1135、`PreviewScene`、`PreviewMeasure`） | gyo2 已搬：格子、烘焙、import、synthesize（#342）；**缺**：`Editing`、`Tools`、`FlyCamera`、`Visibility`、`RebakeChunks`／`ChunksTouchedBy` | gyo2 `tests/voxel_map_editor`（含 `mutations.json`） |

### 3.2 master 的工具層在 gyo2 全部沒有

- 沒有 `framework/`：`ToolFramework`、`ToolFrameworkImGui`（`ImGuiShell`、`HeadlessShell`）、`ToolFrameworkJson`（`CatalogText`）、`ToolFrameworkPreview`、`ReadOnlyAssetCatalog`、`EventSounds`、`UiTextInput` 都沒有。
- `third_party/` 沒有 ImGui、沒有 nlohmann。master 用 FetchContent 釘 ImGui `v1.92.5`（`M:third_party/imgui/CMakeLists.txt`）。
- 沒有檔案對話框（master 在 `M:engine/platform/sdl/SdlPlatform`，`ShowPathDialog`）。
- `build/cmake/GyoComponents.cmake:3` 仍列 `IMGUI`、`SDL_RENDERER` 等 master 的元件名（T0 一起清）。

### 3.3 gyo2 已經有、工具直接用的

| 需要 | gyo2 | 出處 |
|---|---|---|
| 鍵盤、滑鼠、滾輪、文字與組字 | `input` 的 `Message` 與狀態；`TextInputRequest`（註解已點名 ImGui 是寫的一方） | `engine/modules/input/include/engine/input/Input.hpp:85-160`、`:235` |
| 邏輯／像素大小、縮放、焦點、剪貼簿、游標形狀 | `window`：`WindowResized{physicalSize, scaleFactor}`、`WindowFocused`、`Clipboard`、`CopyToClipboard`（註解寫「ImGui's copy」）、`WindowRequest::cursorIcon`（12 種，和 `ImGuiMouseCursor_*` 幾乎一對一） | `engine/modules/window/include/engine/window/Window.hpp:65-78`、`:84`、`:92`、`:124`、`:152`、`:173`、`:185` |
| 2D 繪製命令 | `Vertex2D{pos, uv, rgba}` 20 bytes，和 `ImDrawVert` 同排列；`Draw2D{texture, blend, clip, indexOffset, indexCount, vertexOffset}` 對應 `ImDrawCmd`；`Pass2D::indices` 是 32 位元 | `engine/modules/render/include/engine/render/RenderCommands.hpp:61-67`、`:87-96`、`:108-128` |
| CPU 像素貼圖（字型圖集） | `RenderTextures::Create／Update／Release`（id 在渲染側配；標頭已寫「Dear ImGui's font atlas」是使用者） | `RenderTextures.hpp:8`、`:208-226` |
| render target（ImGui 視窗裡的預覽，P4b） | 來源 World 的 `RenderTargets::Create／Release` 發 `CameraTarget` id（沒有改大小，改大小＝Release＋Create）；`camera_render` 每幀在渲染 World 對應建貼圖，`TargetTextures::Find(source)` 拿到 `TextureId` | `engine/modules/render/include/engine/render/RenderTargets.hpp:35-60`、`:76-90`；`engine/modules/camera/include/engine/camera/Camera.hpp:53-63`；`engine/modules/camera_render/src/CameraRenderModule.cpp:34` |
| 相機與 phase | `CameraPhase::Overlay` 是**每個相機**的 phase（Bevy 的 ui_pass）；相機照 `order` 排（同 order 照實體），所以 order 小的預覽相機先畫進 render target、order 大的主視窗相機後畫 | `engine/modules/render/include/engine/render/Compose.hpp:35-46`；`CameraRenderModule.cpp:135-136` |
| Extract 的範本 | `ui_render`：`ExtractUi` 掛 Extract、`QueueUiPasses` 對每個相機只排綁在那個相機的 root（`root.camera != camera.entity` 就跳過） | `engine/modules/ui_render/src/UiRenderModule.cpp:81-84`、`:119-124`、`:213-224`、`:237-251` |
| 3D 預覽 | `mesh_render`、`camera_render`；體素地圖轉 mesh：`voxel_map` 的 `ExpandVoxelChunk`／`ExpandVoxelPalette`。遊戲的 `ClientWorld.cpp:717-769` 走的是遊戲自己的 `data::RegionPictureOf`（`games/object_fps_pvp/src/data/ArenaMap.cpp:87-106`），**工具不能呼叫遊戲的程式**，T2 自己寫一段約 20 行的「region → `Mesh3d`」；頻繁換 mesh 用現有機制（`engine/modules/render/include/engine/render/Drawables.hpp:204-210`） | `engine/modules/voxel_map` |
| 音效 | `audio`（`Clip`、`Mixer`、48 kHz）、`WavLoader`（type `"sound"`）；`plugins/sdl_audio` | `engine/modules/audio`、`plugins/sdl_audio` |
| 模型、動畫 | `model`（`ModelData`、`Animation`、`CrossedEvents`）、`FbxLoader`（ufbx） | `engine/modules/model` |
| UI 文件 | `ui`（`UiDocumentCodec::Parse／Serialize`、`gyo.ui` 讀 v1 起、寫 v6（第 7.8.1 節第 1 點；原寫 v1～2，12-16 照程式改）、loader `"ui"`）、`world_ui`、`ui_render` | `engine/modules/ui/include/engine/ui/UiDocumentCodec.hpp:23` |
| 字型 | **不用 `text`**：工具 UI 的字型嵌進 `imgui` 函式庫、用 ImGui 自帶的點陣化（L-4；SDL 宣告 Q6 的預設）。`text` 是遊戲 UI 的（FreeType＋HarfBuzz） | — |
| 使用者資料夾 | `core/os` 的 `UserDataDirectory`（`imgui.ini` 放這裡，第 4.2 節第 10 點） | `engine/core/os/include/engine/os/Files.hpp:192` |
| catalog | `asset`：`ParseCatalog`／`ValidateCatalog`／`WriteCatalog`／`ReadContent` | `engine/modules/asset/include/engine/asset/Catalog.hpp:111-112` |
| 工具登記 | `config/tools.csv`、`build/cmake/GyoTools.cmake`、`tools/<工具>/project.json`（v2，`requires_games`） | — |

---

## 4. ImGui 接法（T0）

### 4.1 成熟實作的對照

| 實作 | 做法 | 出處 | 取什麼 |
|---|---|---|---|
| Dear ImGui 官方後端契約（1.92.5） | 平台後端餵 IO、渲染後端畫 `ImDrawData`；1.92 起 `RendererHasTextures`：渲染後端照 `ImTextureData` 的狀態（WantCreate／WantUpdates／WantDestroy）建、更新、刪貼圖，**先 `SetTexID` 再 `SetStatus`**；`ImDrawIdx` 預設 16 位元，可在 imconfig 改 `unsigned int`；SDL3 平台後端的鍵：數字鍵盤照 scancode，字母、數字照**跟配置走的 keycode**，標點（OEM）照 scancode | master 建置目錄（`build/target/_build/test/_deps/imgui-src/`）的 `imgui.h:1721-1722`、`:3113-3117`、`:3441-3506`、`:3875-3877`；`imconfig.h:121`；`backends/imgui_impl_sdlgpu3.cpp:104`（從 `sizeof(ImDrawIdx)` 選索引寬）、`:318-406`（貼圖生命週期）、`:628-629`；`backends/imgui_impl_sdl3.cpp:33`、`:211-343`（鍵） | 渲染那半照這個契約寫，只是終點是 `RenderCommands` 不是 GPU；鍵照 SDL3 後端的分法 |
| Goxel（ImGui 1.91.4） | 自己的 `inputs_t` 餵 IO、自己的 GL 渲染器畫 draw list；字型圖集 `GetTexDataAsRGBA32` 上傳；16 位元索引；**字型（含 CJK 的 DroidSansFallbackFull）在建置時嵌進執行檔**（`tools/create_assets.py` → `src/assets/fonts.inl`，`assets_get("asset://data/fonts/…")`） | `~/Code/GitHome/goxel/src/gui.cpp:332-370`、`:385-414`、`:422-432`、`:659-694`；`src/inputs.h:62-69` | 「ImGui 接在自己的輸入與渲染上」是成熟做法；字型嵌進程式（L-4）。Goxel 沒做 IME（我們要做） |
| Bevy | 渲染側在 `ExtractSchedule` 唯讀拿來源 World 的資料，再在 `Render` 排 pass；UI 一路同形；UI 綁在相機上（`UiTargetCamera`，沒指定就用預設相機）〔知〕 | `~/Code/GitHome/bevy/crates/bevy_ui_render/src/lib.rs:245-298` | 兩半的切法；「一個 UI 綁一個相機、沒指定時有預設」（第 6 點）。本機沒有 bevy_egui 原始碼，它把 egui 的 context 掛在相機實體上〔知〕 |
| gyo2 `ui_render` | 每個相機的 Overlay 只排 `UiRoot.camera` 指到那個相機的 root | `engine/modules/ui_render/src/UiRenderModule.cpp:119-124`、`:213-224` | 同一個綁法（第 6 點） |
| Godot | 編輯器用自己的 Control GUI，不用 ImGui | `~/Code/GitHome/godot/editor/editor_node.h:125`、`:297` | 只當對照：不採用（會變成在 Engine 裡做工具 GUI，違反 P6） |
| master | `ImGuiShell`：ImGui 官方 SDL3 平台＋SDL_Renderer 後端，一個函式從 NewFrame 到 Present；自己畫輸入法的組字（ImGui 不畫）；系統字型合併日文。地圖編輯器是**左邊 380 px 面板＋"view" 子視窗用 `ImGui::Image` 顯示離屏畫面**，滑鼠分流靠 `IsItemHovered` | `M:framework/bindings/imgui/…/ImGuiShell.cpp:41-124`、`:140-240`、`:283-289`、`:405-437`；`M:tools/voxel_map_editor/src/window/EditorWindow.cpp:122`、`:134-136`、`:580-603` | **組字畫法**照搬；「一個函式從頭到尾」照 P4 拆掉；預覽的版面照 master（P4b 也是這個形），離屏讀回換成 render target |

### 4.2 形狀

三列，都放 `plugins/imgui/`（P3：ImGui 是 Plugin；`plugins/ink` 也是 FetchContent 的第三方，同形），登記在 `config/plugins.csv`。名字照 SDL 宣告第 9.1 節的三列；**依賴與分工和第 9.1 節不同**（第 9.1 節的 `imgui` 依賴 input、window、render 並含接法；這裡接法分到兩半，`imgui` 只剩本體與共用型別，`imgui_render` 多依賴 `camera_render`——B1 的後果），偏離理由就是這兩點。

| 列 | 種類 | 做什麼 | 依賴 |
|---|---|---|---|
| `imgui` | 函式庫（`library_only`） | ImGui 本體（FetchContent 釘 1.92.5，和 master 同版；imconfig 定 `ImDrawIdx`）＋嵌入的工具字型（L-4）＋共用的型別：抽出的 draw data、貼圖操作、`ImTextureID` 的編法（第 2、7 點） | — |
| `world_imgui` | 來源側（文件 World） | 擁有 ImGui 的 context；讀 `input`／`window` 的 `Message` 與狀態、`world_time` 的這一幀時間餵 ImGui IO；公開 set：`ImGuiBegin`（NewFrame）→ 工具的 widget System → `ImGuiEnd`（Render、把 draw data 與貼圖操作複製成一個 Resource）；寫 `TextInputRequest`、`WindowRequest::cursorIcon`、`CopyToClipboard`；畫組字；`ImGuiCamera` Resource（第 6 點） | imgui、input、window、world_time |
| `imgui_render` | 渲染側 | Extract：唯讀拿那個 Resource；照貼圖操作呼叫 `RenderTextures::Create／Update／Release`，把 ImGui 的貼圖 id 對到 `TextureId`、render target 的 id 經 `TargetTextures::Find` 對到 `TextureId`；Queue：**只對一個相機**（第 6 點）產一個 `Pass2D`（`view`＝那個相機 viewport 的邏輯大小，裁切由 `ClipToPixels` 換像素，不用 FramebufferScale）進它的 `CameraPhase::Overlay`，排在 `ComposeCameraPasses` 之前（同 `ui_render`） | imgui、render、render_world、camera_render |

要點：

1. **輸入**（S2）：鍵照 ImGui 官方 SDL3 後端的分法——**字母、數字照 `KeyboardInput::character`**（跟目前配置走；`Input.hpp:84-94` 寫明它是給「跟配置走的快捷鍵」的），數字鍵盤、標點、功能鍵、方向鍵等照 `KeyCode`（HID 鍵碼＝實體位置，`Input.hpp:30-33`）。這樣 AZERTY 上的 `Ctrl+Z`、Goxel 的 `T`／`R`／`G`／`B` 不會錯位。`KeyModifiers` 對到 `ImGuiMod_*`；`MouseWheel` 的符號和 ImGui 同向；`TextCommitted` → `AddInputCharactersUTF8`；`TextComposition` 存起來由 `world_imgui` 畫（同 master）；`KeyboardFocusLost`／`WindowFocused` → `AddFocusEvent`。`world_imgui` 的 System 排在 `input` 的公開 set（`InputSet`）之後（`InputModule.hpp:29-35`；`world_ui` 同樣做法，`WorldUiModule.cpp:419-424`）。`io.DeltaTime` 取 `world_time` 這一幀的時間。
2. **context 與貼圖**（S8；SDL 宣告第 6.2 節要求「全域 context 明列例外、查版本寫清範圍」，這裡就是那份範圍）：
   - **誰建、誰刪**：`world_imgui` 在 World 建立時 `CreateContext`，context 指標放在它自己的 Resource；Resource 隨 World 刪掉時 `DestroyContext`。`world_imgui` 的每個 System 進來先 `SetCurrentContext(自己的)`。同一行程有兩個 World（或測試裡先後建好幾個 Product）時各有各的 context，互不覆蓋；ImGui 的「全域」只剩「目前是哪個 context」這一個指標，而它只在 `world_imgui` 的 System 裡被設、被用。
   - **貼圖 id**：1.92 的 `ImTextureData` 要後端先 `SetTexID` 再 `SetStatus(OK)`，否則 `GetTexID()` 是 Invalid（`imgui.h:3477`、`:3504-3506`）。Extract 對來源 World 唯讀，所以 `world_imgui` 在 `ImGuiEnd` 把 WantCreate／WantUpdates／WantDestroy 連同像素複製進 Resource，**用自己配的鍵**（每個貼圖一個遞增的數，編進 `ImTextureID`，第 7 點）`SetTexID`、再設 OK；`imgui_render` 照抄的操作重放，自己維護「ImGui 的鍵 → `TextureId`」（`TextureId` 仍在渲染側配，同 `ui_render` 的 `UiAtlasTextures`）。
   - **draw cmd 的貼圖**：`ImDrawCmd` 的 `TexRef._TexData` 是指向 ImGui 內部的指標，**複製當下就用 `GetTexID()` 解成 id**（`imgui.h:3875-3877`），抽出的資料裡沒有指標，跨 World 不會懸空。
   - **只有 `world_imgui` 碰 ImGui 的 context；`imgui_render` 只讀抽出的資料、不呼叫 `ImGui::GetDrawData()`**。圖集格式用 RGBA32（`RenderTextures` 只收 RGBA8）。
3. **`ImDrawIdx`＝32 位元**（卡片判，第 10 節 L-1）：`Pass2D::indices` 是 `uint32_t`，`sdl_gpu` 只綁 32 位元索引（`plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:1347`）。32 位元時 `IdxBuffer`、`VtxBuffer` 都整段複製，`RenderCommands` 不必多一種索引格式（不動 RD-1 與後端）。代價：抽出的索引多一倍位元組（一般畫面幾萬個索引、< 1 MB，未量）。仍設 `RendererHasVtxOffset`（`Draw2D::vertexOffset` 已有）。若之後要接只吃 16 位元的 ImGui 擴充，再在 `imgui_render` 轉。
4. **字型**（L-4，修訂 1 改；**12-17 第 7.8.12 節取代**：字型改由 Engine Module `default_fonts` 嵌入，`WorldImguiOptions` 預設用它，`plugins/imgui/fonts/` 與 `ToolFontBytes()` 已拿掉，見 [default-fonts.zh-Hant.md](default-fonts.zh-Hant.md)。以下是原文）：一份 CJK 字型（`BIZUDPGothic-Regular.ttf`，OFL）放在 `plugins/imgui/fonts/`，**建置時嵌進 `imgui` 函式庫**（照 Goxel；ImGui 也附 `misc/fonts/binary_to_compressed_c.cpp` 這條路〔知〕），`AddFontFromMemoryTTF`、ImGui 自帶的點陣化（SDL 宣告 Q6 的預設；要 imgui_freetype 是 AGENTS §6 的例外，到時交使用者），日文字形範圍照 master 合併。不走資產：工具沒有自己的內容根也能顯示中日文，打包不用多帶檔（S6 第 1 點），不讀遊戲的 `assets/object_*`（AGENTS §1.8），也不找系統字型（Linux 不一定有）。執行檔大小多約 4.5 MB；要不要裁成子集在 T0 量了再定。
5. **工具怎麼組**（B1）：每個工具的 `main` 建自己的 `Product`：
   - 文件 World：`entity_ids`、`world_time`、`transform`、`camera`、`input`、`window`、`window_camera`、`world_render`、`sdl_window`、`world_imgui`、工具自己的 System；要讀資產（模型、聲音）的加 `world_asset`。工具在建立時**生一個畫主視窗的相機**（`Camera2d`、目標 `kMainTarget`、order 比預覽相機大），給 ImGui 用。
   - 渲染 World（`extractFrom` 文件 World）：`entity_ids`、`world_time`、`render_world`、`camera_render`、`imgui_render`、`sdl_gpu`；要 3D 預覽的再加 `mesh_render`。
   - 要聲音的加 `sdl_audio`。和遊戲的 Client 同形（`games/object_fps_pvp/src/client/ClientWorld.cpp:2957-2961`、`:3012-3020`）。
6. **ImGui 綁哪個相機**（B1；卡片判 L-8）：`world_imgui` 登記 `ImGuiCamera{std::optional<實體>}`。有指定就只畫在那個相機；**沒指定時用目標是主視窗（`kMainTarget`）、order 最大的那個相機**（同 order 取實體小的，和相機的排序同一規則，`CameraRenderModule.cpp:135-136`）。只有那一個相機的 Overlay 收到 ImGui 的 `Pass2D`——兩個相機時 ImGui 只畫一次。預設是方便用的，作者想放別的相機就指定（AGENTS §1.10）。沒有合格的相機時不畫、不算錯（告訴外面：draw data 照常產出，測試看得到）。
7. **預覽**（P4b；原 L-2 撤回）：照 runtime-composition §3b：
   - 工具在文件 World 用 `RenderTargets::Create` 開一個 render target（大小＝預覽子視窗的像素大小；子視窗大小變了就 Release＋Create，沒有改大小的 API），預覽相機的 `CameraTarget` 指它、order 比 ImGui 的相機小——所以渲染 World 先把場景畫進 render target，再在主視窗畫 ImGui。
   - 子視窗裡 `ImGui::Image(ImGuiTargetTexture(target), size)`：`imgui` 提供 `ImGuiTargetTexture(CameraTarget)`，把 render target 的 id 編進 `ImTextureID`（和第 2 點 ImGui 自己的貼圖用不同的標記位元，兩邊不會撞）；`imgui_render` 看到這種 id 就用 `TargetTextures::Find` 解成 `TextureId`，找不到（target 已放掉、還沒建好）就畫成空的那一格、不算錯。
   - 沒有讀回，影像不回文件 World（P5）；一幀的預覽只取決於那一幀 Extract 進來的資料（§3b「預覽的每一幀各自成立」）。
   - 滑鼠：照 master，`ImGui::Image` 之後 `IsItemHovered` 決定滑鼠歸預覽還是歸面板；歸預覽時把滑鼠位置減掉那一格的左上角，換成預覽相機 viewport 裡的座標，再用 CPU 射線打文件 World 的幾何（§3b「選取與編輯用 CPU 射線」）。
   - 這個形 T0 就做好（ImGui 那半只有 `ImGuiTargetTexture` 與解 id），T2、T3、T4 的預覽都走它。
8. **共用的工具程式**（P13；原 L-3 改）：T0 不建。四個工具重複的「選擇窗記帳」（開了哪個對話框、結果回來歸誰）與「關窗提示」（有沒存的變更時擋下 `WindowCloseRequested`，`closeWhenRequested` 關掉、自己問）照架構師保留**進共用 plugin**，不放 `tools/tool_common/`。T1 先在 audio_editor 裡寫；**T2（第二個工具）把它抽出來**——所以 T1 → T2 依序，不並行（第 6 節）。plugin 的名字與位置在 T2 的設計審查前交主會話（架構師保留的那條是主會話的）。**定了**（使用者 12-11，HANDOFF `v8-arch-gyo2-1211-imgui-tool-window`）：`imgui_tool_window`，放 `plugins/imgui_tool_window/`，和 `imgui`、`world_imgui`、`imgui_render` 並排的獨立 target `GYO::ImguiToolWindow`；T3 起的工具都用它。
9. **檔案對話框**（Q2＝A；S3 定形）：
   - **形**：一次性的動作，照 `CopyToClipboard` 用 `Message`，不用每幀讀的請求資料（`WindowRequest` 那種會每幀重開）。請求 `ShowFileDialog{tag, kind（OpenFile／SaveFile／OpenFolder）, filters（名稱＋副檔名，OpenFolder 不用）, defaultLocation（UTF-8，空＝讓 OS 決定）}`，結果 `FileDialogResult{tag, outcome（Chosen／Cancelled／Failed）, path（Chosen 才有）, error（Failed 才有，可空）}`。欄位照 master 的 `PathDialogRequest`／`PathDialogAnswer`（`M:engine/platform/sdl/include/engine/platform/sdl/SdlPlatform.hpp:158-189`），Godot 也有同樣的種類、篩選、預設位置（`~/Code/GitHome/godot/servers/display/display_server.h:513`）。`tag` 是呼叫者的、原樣交回；Engine 不看內容做決定。名字用 Engine 的詞（`Show…`／`…Result` 照 `window` 現有的 `WarpCursor`、`ClipboardChanged` 的命名風格，T0 設計審查再對一次）。不做多選（master 沒有、沒有點名的 Feature）。
   - **誰做什麼**：`window` 只登記這兩個 `Message` 的型別（WN-1 的職責擴大一項，`docs/architecture/target/v2/window.zh-Hant.md` 的 WN-1 與「請求」一節同一變更改）；`sdl_window` 在 `Last` 讀請求呼叫 SDL3 的對話框 API，SDL 的回呼可能在別的執行緒、可能回兩次，照 master 的登錄表收進佇列，下一輪寫成 `FileDialogResult`。**「取消還是選了」在 `sdl_window` 的 adapter 判**（SDL 回呼的 filelist 是 NULL＝失敗、空＝取消）。
   - Linux 要 xdg-desktop-portal 或 zenity 才有對話框〔知，未查 SDL 3.4.0 原始碼〕；沒有時就是 `Failed`，工具要把 `error` 顯示出來（N9）。
10. **`imgui.ini`**（N6）：`io.IniFilename` 預設寫目前目錄，打包後目前目錄可能唯讀（macOS 的 App Translocation〔知〕）。改成 `core/os` 的 `UserDataDirectory` 底下的每個工具一份；拿不到就設 `nullptr`（不存版面），不算錯。

### 4.3 和 Bevy 的接合點與膠水

- 偏離處：Bevy 生態的 egui 整合把 egui 的 context 放在 ECS 元件裡（每個視窗或相機一個）〔知〕；我們照 P3 用 ImGui 的全域 context（明列例外，範圍見第 4.2 節第 2 點）。膠水只在 `world_imgui` 一處（餵 IO、複製 draw data）。
- 一致處：兩半的切法、Extract 唯讀、渲染側配貼圖 id、UI 綁一個相機且有預設（`UiTargetCamera`〔知〕；gyo2 `ui_render` 同形）、Overlay 排在場景之後、預覽是 render target 被 UI 當貼圖引用。

### 4.4 T0 實作時的偏離（卡片判，可推翻）

寫程式時和第 4.2 節、第 7.1 節不同的地方。理由都附出處；沒有一項動到第 8 節的停止條件（第 7 點除外，它是照停止條件不做）。

1. **三列放三個頂層目錄**：`plugins/imgui`、`plugins/world_imgui`、`plugins/imgui_render`，不是都放 `plugins/imgui/`。`GyoBuild` 每一列 `add_subdirectory(plugins/<dir>)`，命名守衛把每個 `plugins/<dir>` 對到一個 `GYO::Plugins::<CamelCase>`；三列擠一個目錄會撞（`plugins/ink` 也是一列一個目錄）。
2. **名字拼成 `Imgui`**：命名空間 `GYO::Plugins::Imgui`／`WorldImgui`／`ImguiRender`，型別與常數 `ImguiCamera`、`ImguiTargetTexture`、`ImguiBeginSystem`／`ImguiEndSystem`（排序目標的型別標籤，gyo2 `9afd11663` 起；原為 `kImguiBegin`／`kImguiEnd`）（第 4.2 節寫 `ImGuiCamera`、`ImGuiTargetTexture`、`ImGuiBegin`）。拼法是守衛從目錄名推的；`GYO::Plugins::ImGui` 會在 `GYO::Plugins` 裡遮住 Dear ImGui 的 `::ImGui`。CMake 的 target 也照 N14 從目錄名推：`GYO::Imgui`、`GYO::WorldImgui`、`GYO::ImguiRender`（`rebuild-naming.zh-Hant.md` N14、N17）。第一版寫成 `GYO::ImGui` 等、理由寫「照登記檔」，但登記檔是同一批寫的，是循環論證（設計審查 S3），已改。
3. **依賴多兩條**：`imgui` 依賴 `render`、`camera`（交接的 `ImguiFrame` 用 `Render::Vertex2D`、`TextureRegion` 與 `Camera::CameraTarget`）；`world_imgui` 多 `camera`（預設相機要讀相機的元件）。
4. **同 order 取實體大的**（第 4.2 節第 6 點寫「小的」，讀錯了）：照 `world_ui` 的預設相機（`engine/modules/world_ui/src/WorldUiModule.cpp:204`）與 Bevy 的 `DefaultUiCamera`（`~/Code/GitHome/bevy/crates/bevy_ui/src/ui_node.rs:3487`，`max_by_key((order, entity))`）。`camera_render` 同 order 時照實體升冪排（`CameraRenderModule.cpp:135-136`），實體大的最後畫、在最上面——兩者是同一件事。
5. **測試放 `plugins/imgui_render/tests/`**（T0-j 寫 `plugins/imgui/tests/`）：`imgui` 這列最先加入，它的目錄裡還看不到 `GYO::WorldImGui`；兩半一起測，放在最後加入的那列，`world_imgui` 沒建時不加。
6. **`IM_ASSERT` 接 `GYO_ASSERT`**（新加；master 用預設的 `<cassert>`，發版建置不檢查）：Dear ImGui 的斷言是程式的誤用（`Begin` 沒配 `End`、幀的順序錯），照 AGENTS §1.9 歸斷言，每種建置都檢查，測試裝的處理器接得到。
7. **沒清 `GyoComponents`**（第 3.2 節「T0 一起清」）：拿掉 `IMGUI`、`SDL_RENDERER` 要改既有測試 `tests/common/cmake/ComponentTests.cmake:63-64`、`:78-79` 的判定（第 8 節第 1 個停止條件），而且 `GyoGameProject.cmake:130`、`GyoPackaging.cmake:91`、`GyoRuntimeDeployment.cmake:70` 也在用，不只第 3 行。交主會話另開。
8. **對話框：`Failed` 之後可以再來一次**（T0-g 寫「回兩次只認第一次」）：照 master 的登錄表——SDL 3.4 在 Windows 新式對話框開不起來時先回 `Failed`，再改用舊式、用玩家的選擇再回一次（`src/dialog/windows/SDL_windowsdialog.c`）。所以：第一個回答不是 `Failed` 就結束；是 `Failed` 就再收一次。`window.zh-Hant.md` 與 `Window.hpp` 寫明。
9. **`imgui.ini` 的位置由作者給**：`WorldImguiOptions::settingsDirectory`，沒給時 `UserDataDirectory(settingsOrganization, settingsApplication)`；`settingsApplication` 空就不存（每個工具給自己的名字）。`world_imgui` 的測試只測給的目錄與拿不到時；使用者資料夾那條路要改 `HOME`、要分平台（OS 邊界守衛 R2 不允許），`UserDataDirectory` 本身由 os 的測試負責（第一版的這段在 L1 被 OS 邊界守衛擋下）。
10. **macOS 的 Ctrl／Cmd 對調照 Dear ImGui 的預設**（`io.ConfigMacOSXBehaviors`，對調在 Dear ImGui 自己的 `AddKeyEvent`，`imgui.cpp:1754-1755`）：`world_imgui` 照實送 `Control`；作者不要就關掉。
11. **字型不裁子集**（第 4.2 節第 4 點「T0 量了再定」）：量到嵌入的腳本約 11 s、編譯約 7 s（一次性，Intel macOS），目的檔約 4.5 MB。裁子集要選字表、日後缺字，不划算。
12. **貼圖改成「現在的樣子＋revision」**（第 4.2 節第 2 點寫「照抄的操作重放」）：設計審查 S1 與純粹 Code Review 第 1 點都指出照抄重放不是冪等的。`ImguiEnd` 因為 `ImguiBegin` 的 stage 被跳過而早退時，上一幀的操作留在 Resource 裡，再抽一次就把同一個鍵建兩次（多出的貼圖不會放掉）；渲染 World 被 `ReplaceWorld` 換掉時，新的渲染 World 收不到圖集的 Create（Dear ImGui 已經當它 OK），UI 永遠不畫。改成 `world_imgui` 把每個貼圖現在的內容、revision 與最近 64 個改動的區域放在 `ImguiTextureSet`，`imgui_render` 記住自己拿到哪個 revision，抽出時補上差的區域（差太多就整張），沒看過的鍵就整張建、不見的鍵放掉。這是 `ui_render` 字形圖集的做法（`engine/modules/ui_render/src/UiRenderModule.cpp:55-80`，`ChangesSince(revision)`）。審查提到的 `Product::Lend` 不會發生：被出借的 World 不能是 Extract 的來源（`plugins/sdl_window/include/plugins/sdl_window/SDLWindowPlugin.hpp:91-93`）。`RenderTextures` 的形狀沒改。
13. **`ImguiBegin` 也排在 `WindowSet` 之後**（第 4.2 節第 1 點只寫 `InputSet`；gyo2 `9afd11663` 起兩者是型別標籤，原為 `kInputSet`／`kWindowSet`）：它也讀 `WindowFocused`、`Clipboard`、`WindowState`，不排就可能晚一幀（設計審查 S2）。
14. **對話框的篩選是副檔名的清單**（第 4.2 節第 9 點寫「名稱＋副檔名」，第一版做成 SDL 的 `"wav;ogg"` 字串）：`FileDialogFilter{name, extensions}`，空清單＝所有檔案；組成 SDL 的字串是 adapter 的事（AGENTS §1.4；純粹 Code Review 第 2 點 (b)）。`FileDialogs` 的 launcher 改成建構時給（預設 SDL 的），測試和正式都走 `Show`（第 7 點 (b)）。
15. **「目前是哪個 context」每個執行緒一份**：`ImguiConfig.hpp` 照 `imgui.cpp` 對 `GImGui` 的說明把它定成 `thread_local`。兩個帶 `world_imgui` 的 World 在兩個執行緒同時跑時不會互相蓋掉，標頭寫的「還給執行緒」才成立（設計審查 N3）。
16. **字型可換**：`WorldImguiOptions::font`（位元組，預設嵌入的 BIZ UDPGothic；空＝Dear ImGui 自己的字型）。原本一律加嵌入字型，作者只能改大小（純粹 Code Review 第 8 點；AGENTS §1.10）。不是字型的位元組停在 Dear ImGui 的斷言（程式的錯）。
17. **游標也「變了才寫」，`ImGuiMouseCursor_None` 藏起游標**：和 `TextInputRequest`（IN-4）同一個做法，不每幀蓋掉別的寫者；`None` 照官方 SDL3 後端藏起來（設計審查 N4）。`TextInputRequest` 改成和上次寫的請求比，第一幀不再多寫一次 `enabled=false`，viewport 移動時位置也會更新（設計審查 N6、純粹 Code Review 第 14 點）。

---

## 5. 每個工具：功能清單與搬法

搬法的三種：**照搬**（邏輯與測試幾乎不改）、**改寫**（因 gyo2 的 Module／資料契約要改）、**不帶**。

### 5.0 共同條款：工具與 Engine 的交互模式 A（P15；T4 以後每個工具照這節）

使用者 12-13 定（原話「工具交互模式選 A」；前提原話「獨立的工具沒有Engine asset 管理的能力」「專業的工具有素材管理的概念，但是我們還沒到那個程度」）。依據是研究卡 #511 的 `tools-interaction-research.zh-Hant.md` 第 6.1 節；別家：Blender＋Godot 的匯入器、Bevy 的外部工具（同文第 5.1、5.3 節）。

- **角色**：
  - **作者工具**（audio_editor、voxel_map_editor、model_viewer、物品編輯器、之後的 ui_editor）：讀任何位置的宿主檔；讀寫自己的中間文件、寫自己的輸出檔；預覽與檢查用 Engine 的 loader（沒有 `ContentPathIndex` 的 `LoadContext`，`engine/modules/asset/include/engine/asset/LoadContext.hpp:24-28` 為工具留的用法）。**不知道內容根、catalog、id**，不收 `--content`、不選內容根。
  - **AssetBuilder**：唯一的素材管理者。擁有內容根、`content.json`、catalog、id、建置清單、轉換器、`import`；用 Engine asset 的 `ReadContent`、`IsRelativeContentPath`、`IsValidAssetId`、`ResolveReferencePath`、`WriteCatalog`。
  - **遊戲**：執行期的素材管理（`AssetStore`、`world_asset`）。
- **資料流**：作者工具寫出中間文件或輸出檔 → AssetBuilder 的 `build`（中間文件）或 `import`（現成的檔）寫進內容根並登記 → 遊戲讀。
- **中間文件裡的引用**：寫成「相對於這份文件所在資料夾」的路徑，`/` 分隔。換算全用 Engine IO 層的函式（`engine/core/io/include/engine/io/fs/NativeFileSystem.hpp`；T3 修訂 6、修訂 7），工具不留自己的一份：
  - 進來的路徑（對話框、命令列）：`AbsoluteNativePath`。
  - 寫：`NativeReferenceTo(目標, 文件)`（內部是 `RelativeNativePath(目標, 文件的資料夾)`）。
  - 讀：`ResolveNativeReference(文件, 引用)`。
  - 「文件的資料夾」只在這組函式裡算（`<文件>/..`，文件在根時是根）。
  - 文件與目標都在內容根下時，這段文字和內容路徑的相對引用逐字相同；AssetBuilder 照舊用 `ResolveReferencePath` 解析，格式不變。
- **判斷的歸屬**：引用合不合法（`:`、`\`、控制字元）、有沒有走出內容根、檔在不在、大小寫在大小寫敏感的平台找不找得到：AssetBuilder 判（`build`、`check` 時）。工具只擋自己做不到的：寫出時算不出相對路徑（例：Windows 上不同磁碟）；讀時引用以 `/`、磁碟代號（`C:`）開頭，或任何位置有 `\`（**每個平台都一樣**，修訂 7 與其審查後的修正），或 `..` 走到檔案系統的根之上。
- **壞的引用不擋開檔**（修訂 7）：一份文件裡有引用讀不出來時，文件照樣打開；那一筆保留原文、標出來（和「找不到的檔」並列），作者在編輯器裡重選就修好；存檔時沒改的壞引用照原文寫回。
- **代價（接受）**：引用走出內容根之類的錯誤，到 AssetBuilder `build`／`check` 才發現（Blender、Godot 也是這樣；Godot 的 `localize_path` 對專案外的檔原樣回傳）。減輕：工具在欄位旁顯示會寫出的引用文字。
- **ui_editor（T4）**：照這節的答案是「不讀 catalog」，T4 開工前再確認（`-1212-t3-tools-no-catalog-d1` 沒涵蓋）。T4 子批宣告把它列為 Q-T4-1（第 7.8.2 節 (1)，推薦不讀、寫中間文件 `gyo.ui_source`）。

### 5.1 audio_editor（T1）

| 功能 | master 出處 | 搬法 |
|---|---|---|
| CLI `info <wav>` | `M:tools/audio_editor/src/Main.cpp:26-37` | 照搬 |
| CLI `convert <wav> --id --path`（轉 48 kHz PCM16、依 id 種子抖動、登記 `"sound"`） | `M:src/SoundExport.cpp`、`Conversion.cpp` | 轉換照搬；登記改寫成 `GYO::Asset` 的 catalog（Q4＝A），**語意照 master 的「新增或更新」**（`M:framework/bindings/json/include/gyo/framework/json/CatalogText.hpp:19-28`）：id 不在就在最後一條後面插一行（照它的縮排）；id 已在、type 相同就**原地只改 `path` 的值**，那一條的其他欄位（例 `"note"`）與其他位元組都不動；id 已在但 type 不同、或 path 已被別的 id 用 → 拒絕。**插進哪一份**（`content.json` 可列多份 catalog，N7）：id 已在的那一份；新的照 `--catalog <名>`（GUI 是下拉選單），沒給就用 `content.json` 列的第一份。寫回（原子替換）後用 `ReadContent` 重讀整個內容根，跨所有 catalog 的 id 唯一也一起查（`Catalog.hpp:104-108` 的 `ValidateContent`）。`--asset-catalog <file>` 改成 `--content <內容根>`；`--id` 要過新的字元集 `[a-z0-9._-]` |
| WAV 讀（PCM 8／16／24／32、float32、單／雙聲道、任意取樣率） | `M:src/WavFile.cpp` | 照搬（工具自己的讀法；輸出交 `audio` 的 `WavLoader` 讀回當對齊測試） |
| GUI：波形、左右鍵定頭尾、增益、空白鍵播放／停、預覽音量 | `M:src/AudioEditorWindow.cpp`、`Edit.cpp`、`Waveform.cpp` | 編輯邏輯照搬；視窗改寫到 `world_imgui` |
| 預覽播放 | `M:src/PreviewPlayer.cpp`（`ClipBank`＋`SdlAudioOutput`） | 改寫：`audio` 的 `Clip`／`PlayRequest`＋`sdl_audio` Plugin |
| 專案檔（工具自己的 JSON） | `M:src/ProjectFile.cpp`（nlohmann） | 改寫到 `json` Module（yyjson 讀＋`Writer`） |
| 開檔／存檔對話框 | `M:src/AudioEditorWindow.cpp:229-283` | 改寫到 `ShowFileDialog`／`FileDialogResult`（Q2＝A，第 4.2 節第 9 點）；選擇窗記帳與關窗提示先寫在這裡，T2 抽成共用 plugin（第 4.2 節第 8 點） |
| 拒絕把專案存進資產根 | README | 照搬 |

### 5.2 voxel_map_editor（T2 最小可用版；T5 之後的）

gyo2 已有的 CLI（`build-map`、`verify-map`、`inspect`、`inspect-map`、`catalog`、`import-boxes`、`import-gox`、`synthesize`）原樣保留；`project.json` 加 `gui` 變體（設為預設，**同一個執行檔也收這些子命令**，見 L-10），`cli` 變體保留給不要視窗的建置與測試。版面照 master：左邊面板＋預覽子視窗（P4b，第 4.2 節第 7 點）。格式不變：工具寫 `gyo.voxel_grid`（工具自己的）、烘成 `gyo.voxel_map`／`gyo.voxel_region`（Engine `voxel_map` Module 是唯一的讀者與驗證者，工具寫完用它讀回）。只編幾何（#422「地圖是毛坯房」；場景物件、出生點在遊戲的 arena／scene 檔，不在這個工具）。

| 功能（照 Goxel） | Goxel 出處 | master 出處 | T2 | 之後 |
|---|---|---|---|---|
| 筆刷 `B`（方／球／圓柱、大小 `[` `]`）、`Shift` 從上一點拉線 | `src/tools/brush.c:122`、`:186`、`:253` | `M:src/window/EditorWindow.cpp:47-52`、`:284-285`、`:768`；`Tools.cpp` | ✔ 照搬核心 | |
| 方塊 `S`、雷射 `L`、平面 `P`、吸色 `C`／`Ctrl`＋點（吸方塊與朝向） | `shape.c:137`、`laser.c:102`、`plane.c:117`、`color_picker.c:39`、`brush.c:225` | `:47-52`、`:725-730` | ✔ | |
| 加 `T`／減 `R`／塗 `G` | `src/goxel.c:1896-1920` | `:273-275` | ✔ | |
| 吸附：體積、平面（軸、高度 PgUp／PgDn） | `goxel.c:292-362` | `:286-287`、`:395-399` | ✔ | 選取吸附 |
| 方塊調色盤（方塊＝顏色＋形狀＋24 朝向，`Q`／`E`） | （Goxel 是顏色盤；master 刻意改成方塊盤） | `:279-282`、`:477-515` | ✔ 選、加、改色、朝向 | 形狀庫編輯（`:529-560`） |
| 相機：中鍵轉、右鍵／`Shift`＋中鍵平移、滾輪縮放、方向鍵轉、`1`／`3`／`7`／`0` 視角 | `goxel.c:474-505`、`:944-970`、`:1754-1792` | `:661-682`、`:296-305` | ✔（補 `Shift`＋中鍵） | 滾輪朝游標、`Ctrl+3`、`5` 正交、空白處左鍵轉 |
| 復原／重做 `Ctrl+Z`／`Ctrl+Y`、存 `Ctrl+S`（格子與地圖一起、原子寫） | `goxel.c:1856-1866` | `:256-265`、`:222-245`；`Editing.cpp:221-257` | ✔ 照搬 | |
| 開舊檔或新建；開 `.gox`（走現有的 `import-gox`） | — | — | ✔ | |
| 只重烘改到的 chunk、只重傳改到的 mesh；距離與視錐剔除 | — | `ChunkedMap.hpp:54`、`:59`；`PreviewScene.hpp`；`Visibility` | ✔ 照搬（預覽改走 `ExpandVoxelChunk`→`Mesh3d`，工具自己寫約 20 行的 region → mesh，不呼叫遊戲的 `data::RegionPictureOf`；N1） | |
| 線 `N`、擠出 `F` | `line.c:177`、`extrude.c:253` | `Tools.cpp` | | ✔ T5 |
| 選取（框、矩形、模糊）、移動 `M`、複製貼上 | `selection.c:255`、`rect_select.c:144`、`fuzzy_select.c:112`、`move.c:352`、`goxel.c:1711-1719` | 沒有 | | ✔ T5 |
| 對稱 | `src/gui/symmetry_panel.c:49-65` | 沒有 | | ✔ T5 |
| 圖層 | `src/image.c:790-1000` | 沒有 | | 要改 `gyo.voxel_grid` 格式，另交使用者 |
| 自由飛行相機 `Tab`（master 自己加的） | — | `:268`、`:637-660`；`FlyCamera` | | ✔ T5（大地圖要） |
| `measure-preview`、`measure-map` | — | `PreviewMeasure.cpp`、`MapMeasure` | | 大地圖 S5 要時再帶 |
| `markers`／`check-markers` | — | `MarkersFile` | **不帶**（`MapMarkers` 現在不取，`big-map-declaration.zh-Hant.md:32`） | |
| 舊的單檔 `build`／`verify`（`gyo.voxel_mesh`） | — | `Build.cpp` | **不帶**（格式已不存在） | |

### 5.3 model_viewer（T3）

| 功能 | master 出處 | 搬法 |
|---|---|---|
| CLI `models`、`info --model`、`roundtrip --events` | `M:tools/model_viewer/src/Main.cpp:27-42` | 改寫到 `model` 的 `ModelData`，收檔案路徑；`models` 不帶（不讀 catalog，第 7.7 節 M-8） |
| 開內容資料夾、模型清單、3D 預覽、對準模型 | `M:src/ViewerWindow.cpp:621-626`、`:700` | 改寫：預覽相機畫進 render target、ImGui 子視窗用 `ImGui::Image` 引用（P4b，第 4.2 節第 7 點）；場景走 `camera_render`＋`mesh_render`；不帶離屏讀回 |
| 片段播放、時間軸 | `:812`；`Playback.cpp` | 邏輯照搬；取樣用 `model` 的 `Animation` |
| 事件編輯（新增、在播放頭加、刪、復原、關閉） | `:723-900`；`EventDocument`、`EventHistory` | 照搬 |
| 事件聲音（新、存、另存、刪） | `:439-550`；`EventSoundFiles.cpp` | 照搬邏輯；試聽走 `sdl_audio` |
| `gyo.anim_events`、`gyo.event_sounds` 的讀寫 | master 在 Engine（`M:engine/model/…/AnimationEvents.hpp:18-41`）與 framework | **改成中間文件**（12-12 Q-T3′，第 7.7 節修訂 2）：model_viewer 讀寫自己的 `gyo.model_events`（第 7.7.3 節），路徑引用、不經 catalog；轉成遊戲的 v2 是 AssetBuilder 的事。原本這列寫「工具自己持有 v2 的寫法＋對齊測試、fixture 從遊戲複製、格式改版由改遊戲讀法的卡同步」，都不再適用 |
| 新事件檔、新事件聲音檔登記進 catalog（type `text`） | `M:src/EventFiles.cpp:83-126` | **不帶**（使用者 12-12 D1，HANDOFF `v8-arch-gyo2-1212-t3-tools-no-catalog-d1`）：工具不寫 catalog，只寫自己的檔；登記是 AssetBuilder（未開卡）的事，之前由作者手改 JSON。原本這列寫「改寫（Q4＝A）」 |
| `measure-preview` | `PreviewMeasure.cpp` | 不帶（量測工具，要時再帶） |

### 5.4 ui_editor（T4）

**12-16 起以第 7.8 節（T4 子批宣告）為準**。下表的「開資產資料夾」「預覽」「編輯模型」三列與表後「要判的事」，照第 7.8 節改（不讀 catalog、預覽走 world_ui＋ui_render、編輯 `UiDocument`；`ComposePreview`／`EvaluatePreviewLayout` 已在 B3 拿掉）；表留著當 master 的出處。

| 功能 | master 出處 | 搬法 |
|---|---|---|
| CLI `--validate`、`--open X --output Y` | `M:tools/ui_editor/src/CommandLine.cpp:11-13`、`:100-113` | 照搬（驗證改呼叫 `ui` 的 `UiDocumentCodec`） |
| 開資產資料夾（唯讀掛 `content.json`）、開／匯出（原子寫、拒絕寫進資產根） | README | 改寫到 `asset` 的 `ReadContent` |
| 階層、檢視器（設計尺寸與鎖）、畫布 | `EditorAppHierarchy.cpp`、`EditorAppInspector.cpp`、`EditorAppCanvas.cpp` | 視窗改寫到 `world_imgui` |
| Unity 式 gizmo（移動、縮放、錨點／軸心、吸附、`Alt`／`Shift`、方向鍵微調） | `GizmoMath.cpp` | 照搬 |
| 預覽（照遊戲的樣子畫出 UI） | `PreviewAdapter.cpp`、`AssetPreviewContext.cpp`（SDL_Renderer、SDL_image、SDL_ttf） | **改寫**：用 `world_ui`＋`ui_render` 畫到 render target，ImGui 畫布用 `ImGui::Image` 引用（§3b 的形）——比 master 用 ImGui draw list 模仿更接近遊戲實際畫面。細節在 T4 的子批宣告定 |
| 文字框編輯（文件升 v2）、預覽互動模式、複製貼上、復原 | README；`ElementClipboard`、`UndoStack` | 照搬邏輯 |
| 編輯模型（master 用 nlohmann 的可變 JSON 樹） | `DocumentSession.hpp:8`、`ElementSchema`、`UiDocumentBridge` | **改寫**：gyo2 沒有 nlohmann、`json` Module 沒有可變 DOM。做法在 T4 子批宣告定（選項：改成編輯 `UiDocument` 結構、`UiDocumentCodec` 存；或 `json` Module 加 yyjson 的可變文件；或只給工具帶 nlohmann）——這題現在不問，T4 開工前帶證據交 |
| 貼圖資產的 type | master 查 `"texture"`（`UiDocumentBridge.cpp:41-43`） | 改成 `"image"`（`ui.zh-Hant.md:104`） |

**T4 子批宣告時要判的事**（主會話 2026-12-04 轉交，HANDOFF `v8-arch-gyo2-required-fix-bl5-preview`）：Engine 的 `ui` 裡的 `preview`、`ComposePreview`、`EvaluatePreviewLayout` 是編輯器的功能，照「Engine 不承擔工具職能」要不要搬到 ui_editor。判斷的依據：T4 能不能自己從文件組出 binding 表，再用 `world_ui` 畫預覽。背景：寫死必填卡 #433 的 B3 會把 binding 的 `preview` 改成選用，沒有 `preview` 時 `ComposePreview` 靠 M1 的「只略過失敗的元素」處理。

#433 的通知（2026-12-05，PR #436 commit 6a385f514，當時未合併）：`UiBindingDeclaration::preview` 改成 `std::optional<UiBindingValue>`（codec 有才讀、writer 有才寫，有寫的照舊檢查型別、enum 值域、清單欄位）；`ComposePreview`／`EvaluatePreviewLayout` 把沒有 preview 的 binding 排除在表外，用到它的元素略過、列進 `skipped`；`EvaluateLayout`／`EvaluatePreviewLayout` 改回傳 `UiLayout{elements, skipped}`；`focus_order` 不必列出每個可互動元素（M2）；文件版本不升。T4 讀寫 preview 的地方照 optional 處理，搬不搬照上面的判斷依據，開工前以 gyo2 當時的程式為準。

---

## 6. 拆批與順序

```text
v8-arch-gyo2-tools-port
├─ T0  tools-imgui ｜ImGui 三列＋相機綁定＋預覽的 render target＋檔案對話框＋嵌入字型＋清 GyoComponents ··· Opus／high
├─ T1  tools-audio ｜audio_editor：T1a CLI（可在 T0 中先合併）、T1b GUI＋第一個 release 工具的打包 ········ Opus／high
├─ T2  tools-map   ｜voxel_map_editor 最小可用版（Goxel 操作）＋抽出共用 plugin（選擇窗記帳、關窗提示） ···· Opus／high
├─ T3  tools-model ｜model_viewer（預覽、播放、事件與事件聲音） ··········································· Opus／high
├─ T4  tools-ui    ｜ui_editor（先寫子批宣告：編輯模型、預覽畫到 render target） ···························· Opus／high
└─ T5  tools-map-2 ｜地圖編輯器之後的（線、擠出、選取、移動、對稱、自由相機） ································ Opus／high
```

| 批 | 代號 | 上段／下段 | 依賴 | 估時 | 純粹 Code Review |
|---|---|---|---|---|---|
| T0 | `v8-arch-gyo2-tools-imgui` | **上段**：新的 Plugin 列、`window` 的公開介面（Q2＝A） | — | 18～26 h（修訂 1：加相機綁定、預覽 id、對話框的 adapter 測試、context 的範圍） | Fable／high |
| T1 | `v8-arch-gyo2-tools-audio` | **上段**：寫 catalog（資料形式，Q4＝A）；第一個 release 工具（授權告示、驗收契約） | T1a 不依賴 T0；T1b 依賴 T0 | 14～20 h（修訂 1：加打包的部分，S6）；**19～27 h**（修訂 2，12-11：授權告示選 A，第 7.5 節第 8 點） | Opus／high（使用者 12-09 的試行：工具移植是普通功能；第 7.3 節） |
| T2 | `v8-arch-gyo2-tools-map` | **上段**（修訂 1）：新的共用 plugin（公開介面）；地圖格式不變 | T1 | 20～30 h | Fable／high |
| T3 | `v8-arch-gyo2-tools-model` | **上段**：新的資料格式（中間文件 `gyo.model_events`，第 7.7.3 節；不讀寫 catalog） | T2 | 14～20 h；**18～25 h**（子批宣告修訂 1、2，第 7.7.7 節） | Fable／high |
| T4 | `v8-arch-gyo2-tools-ui` | **上段**：編輯模型可能動 `json` Module；**12-16 子批宣告改**：新的中間格式 `gyo.ui_source`、`imgui_tool_window` 的公開介面、（Q-T4-2＝A）Engine `asset`、`world_asset` 的公開介面；不動 `json`（第 7.8 節） | T2；先寫子批宣告交使用者 | 22～30 h；**32～42 h**（12-16 核准，Q-T4-2＝A；第 7.8.9 節） | Fable／high；**12-16 改**：工具 Opus／high，Engine 那一段（`asset`、`world_asset`）Fable／high（主會話 12-16） |
| T5 | `v8-arch-gyo2-tools-map-2` | 下段 | T2 | 10～16 h | Fable／high |

- 每批：實作者、審查者（每批的設計審查）Opus／high；檢驗者跟實作者。純粹 Code Review 照 navigator 用 Fable／high。
- **順序**：T0 必須最先（其他都要 ImGui）。T0 之後照 Q1＝A：**T1 audio → T2 map → T3 model → T4 ui**（使用者 12-04 定）。修訂 1：T1 → T2 **依序**（T2 要把 T1 寫的選擇窗記帳與關窗提示抽成共用 plugin，P13；並行會變成兩張卡同時抽）；**T2 合併後 T3、T4、T5 可以並行開卡**（各卡一個 PR）；會碰同檔的只有 `config/tools.csv`（各加一行，merge 時解）。
- **PR**：使用者記憶「PR 以功能線為單位、盡量少開」與「要盡快能用」相衝。卡片判（L-6）：**每批一個 PR，T1 例外是兩個**（T1a CLI 在 T0 進行中先合併，T1b GUI）——T0 合併後第一個工具就能交出去用，不必等四個都好。
- T1a（`info`、`convert`）不需要視窗，**可在 T0 進行中先做、先合併**，讓轉音效登記 catalog 第一天就能用（Q1＝A）。T1a 合併時 `release=false`（預設變體 `cli` 不是 `packageable`，登記成 release 會讓 configure 失敗，`build/cmake/GyoToolRegistry.cmake:250-254`）；T1b 才把 `gui` 設成預設、`release=true`。

### 6.1 每批的完成條件（S11）

每批都有：L1 三平台綠；這批的突變照 D184 跑過、預期的都 killed；設計審查與純粹 Code Review 做完；**dev_log 與本文件「現況」、gyo2 HANDOFF 與這批同一變更更新**（記憶 `dev-log-per-batch`、`handoff-as-recorder`）。tools 線不要求實機證據；之後遇到 CI 真的看不到的項目，比照 T0 的輸入法，寫成**該批完成條件的例外**（HANDOFF `v8-arch-gyo2-tools-real-machine-rule-a`），不改規則。另外：

| 批 | CLI | GUI | release 登記與打包 | 使用者說明 |
|---|---|---|---|---|
| T0 | — | 三列能用：第 7.1 節 T0-a～l 全過；**例外：Windows 實機按一次輸入法**（L2；候選窗與組字位置 CI 看不到）。（2026-12-08 使用者選 C：改為合併後補驗，留在 Windows 檢查單；原話「C，合併 #434」，主會話轉達。同日使用者已在 Mac 上用日文輸入法測過，見第 0 節現況 T0 列）這是「tools 線不需要實機證據」規則的一次例外，規則本身不改（使用者 12-04 選 A，HANDOFF `v8-arch-gyo2-tools-real-machine-rule-a`，第 13.3 節第 2 點） | 不登記任何工具；`window.zh-Hant.md` 的 WN-1 與「請求」同步 | `plugins/imgui` 的 README：怎麼組一個工具的 `Product`、相機與預覽怎麼接 |
| T1a | `info`、`convert` 能用，測試過 | — | `release=false` | `tools/audio_editor/README` 的 CLI 一節 |
| T1b | 同一個執行檔收子命令（L-10） | 開、剪、增益、試聽、匯出、登記 | `gui` 預設、`packageable`、`release=true`；**授權告示產生**（第 4.2 節第 4 點的字型、ImGui、SDL，照實際連結的）；`build/acceptance/audio_editor/checks.json`（安裝後跑一個不開視窗的 CLI 檢查）；toolchain 列（`build-and-validate.yml`；PR 上以 `package` label 觸發，第 7.4 節第 7 點）組包、package checks、installed acceptance 三平台過；記下登記前後 L1 的時間差 | README：操作、各平台第一次開啟的步驟（未簽章，第 11 節 Q3 的代價）；**對外發第一版前每個平台在乾淨的機器實開一次**（L2） |
| T2 | 既有 CLI 不變 | 第 5.2 節 T2 欄全有 | 同 T1b 的形（`release=true`、`checks.json`） | README：Goxel 式的鍵位表 |
| T3 | `models`、`info`、`roundtrip` | 第 5.3 節全有 | 同上 | README |
| T4 | `--validate`、`--open/--output` | 子批宣告定 | 同上 | README |
| T5 | — | 第 5.2 節「之後」欄（不含圖層） | 已登記 | README 補鍵位 |

---

## 7. 判定、測試、突變

測試在 `tests/<工具>/`（同 gyo2 的 `tests/voxel_map_editor`）、`plugins/imgui/tests/`、`plugins/sdl_window/tests/adapters/sdl/`（對話框的 adapter）；突變照 D184（新的＋find 在改動範圍的），登記在各自的 `mutations.json`（例 `tests/voxel_map_editor/mutations.json`）。L1 只跑 `cpu|shader` 標籤，所以判定都寫成不開視窗、不要 GPU 的測試。

### 7.1 T0

| 判定 | 測試（外部可觀察） | 突變 |
|---|---|---|
| T0-a 輸入：每種 `input` 的 `Message` 進到 ImGui IO（鍵、修飾鍵、滑鼠、滾輪方向、提交的文字、失焦、這一幀的時間）；字母照 `character`、其他照 `KeyCode` | 文件 World 不帶 `sdl_window`，測試直接寫 `Message`，跑一輪，看 ImGui IO 與一個測試 widget 的結果（按鈕被按、文字框收到「日本語」）；`KeyCode::Q`＋`character='a'`（AZERTY 的 A 鍵）要變成 `ImGuiKey_A` | `tools-imgui-wheel-sign`、`tools-imgui-mod-dropped`、`tools-imgui-text-ignored`、`tools-imgui-focus-ignored`、`tools-imgui-key-by-position` |
| T0-b 請求：文字框聚焦時寫 `TextInputRequest{enabled, 位置}`、移開時關；游標形狀與複製寫成 `window` 的請求 | 同上，讀 `TextInputRequest`、`WindowRequest::cursorIcon`、`CopyToClipboard` | `tools-imgui-ime-never-off`、`tools-imgui-cursor-fixed`、`tools-imgui-copy-dropped` |
| T0-c 組字：組字中的字串畫在游標處 | 寫 `TextComposition`，看 draw data 多了那段字的頂點 | `tools-imgui-preedit-hidden` |
| T0-d 繪製：一個畫面變成一個 `Pass2D`；頂點、32 位元索引、每個命令的 `Draw2D`（裁切框、`indexOffset`、`vertexOffset`、貼圖）和 ImGui 的 draw data 一一對應；`view`＝綁定相機 viewport 的邏輯大小 | 文件 World 有一個主視窗相機，渲染 World `extractFrom` 文件 World，跑一輪，比那個相機 Overlay 的 `RenderCommands` 與 draw data | `tools-imgui-clip-dropped`、`tools-imgui-vtx-offset-zero`、`tools-imgui-view-physical` |
| T0-e 貼圖：圖集第一次建、局部更新、刪掉都變成 `RenderTextures` 的操作；`world_imgui` 先 `SetTexID` 再設 OK，draw cmd 的貼圖解成同一個 id、對到 `TextureId` | 同上，看 `RenderTextures::Pending()` 與 `Draw2D::texture`；換字型大小後看到更新 | `tools-imgui-update-as-create`、`tools-imgui-destroy-kept`、`tools-imgui-texid-unset` |
| T0-f 繪製那半不碰 ImGui 的 context | 設計審查（不加守衛，記憶 `no-guards-against-misuse`） | — |
| T0-g 檔案對話框（Q2＝A）：`window` 登記 `ShowFileDialog`／`FileDialogResult`；`sdl_window` 讀請求、把 SDL 的回答轉成結果——選了、取消（空清單）、失敗（NULL）、回兩次只認第一次、別的執行緒回的照 `tag` 在下一輪寫出 | `window`：只測資料（型別登記、`Message` 一輪後清掉）。`sdl_window`：`plugins/sdl_window/tests/adapters/sdl/` 用替身的 SDL 對話框函式（照 master 可替換的 launcher，`M:engine/platform/sdl/native/include/engine/platform/sdl/SdlPlatformNative.hpp:57-82`）測上面五種。真的對話框出不出得來只在實機看（L2） | `tools-dialog-cancel-as-pick`、`tools-dialog-failed-as-cancel`、`tools-dialog-second-answer-kept`（都放 `sdl_window` 的 adapter 測試那邊，`window` 的資料測試殺不死它們） |
| T0-h 相機（B1）：主視窗有兩個相機時 ImGui 的 `Pass2D` 只進 order 大的那個；`ImGuiCamera` 指定了就只進指定的；沒有合格相機時不排、不回錯 | 渲染 World 跑一輪，數每個相機 Overlay 的 ImGui pass | `tools-imgui-every-camera`、`tools-imgui-camera-ignored` |
| T0-i 預覽（P4b）：`ImGui::Image(ImGuiTargetTexture(t))` 的 `Draw2D::texture`＝`TargetTextures::Find(t)`；t 放掉之後那格是空的、不回錯；預覽相機（畫進 t）的 pass 排在 ImGui 那個相機的 pass 之前 | 文件 World 開一個 render target 與一個預覽相機，跑一輪，看 `Draw2D::texture` 與合成後 pass 的先後 | `tools-imgui-target-unresolved`、`tools-imgui-target-as-imgui-tex` |
| T0-j context 的範圍（S8）：兩個 Product 先後建、交錯跑、先後刪，各用各的 context；都刪掉後 `ImGui::GetCurrentContext()` 是 null | `plugins/imgui/tests/` 建兩個 Product 跑 | `tools-imgui-context-leaked`、`tools-imgui-context-not-set` |
| T0-k 字型：不讀任何資產就畫得出「日本語」的字形 | draw data 裡那三個字有字形（非 fallback 的 `?`） | `tools-imgui-font-missing` |
| T0-l `imgui.ini`：寫在 `UserDataDirectory` 底下；拿不到時是 `nullptr`、不回錯 | 替身的使用者資料夾 | — |

### 7.2 T1～T5

- **master 的測試**（S9）：每批開工前列一張表，master 的每個測試逐條分成：
  - **照搬**：判定不改，只改呼叫的 API 名。這是「行為不變」的證據。
  - **改判定**：附理由。例：CLI 測試的 `--asset-catalog`（`M:tests/audio_editor/AudioEditorCliTests.cmake:21-35`）改成 `--content`；ui_editor 的 `"texture"` 改成 `"image"`（`M:tools/ui_editor/src/UiDocumentBridge.cpp:40-43`）。
  - **不帶**：附理由。例：`M:tests/audio_editor/audio_editor_dependency_guard.py`——gyo2 的依賴由 `project.json` 的選擇決定、連結集由建置的登記產生，這個守衛守的東西已經不靠手寫；AGENTS §3 也不加防誤用的守衛。最後帶不帶照這張表在設計審查定。
  - 這張表是那批設計審查的輸入。**master 的測試不算第 8 節說的「既有測試」**（那是 gyo2 現有的）。
- **改寫的部分**各一組判定：
  - T1：
    - 輸出的 `.wav` 由 `audio` 的 `WavLoader` 讀得回（48 kHz、PCM16、聲道數）。
    - catalog（S4）：新 id 插一行；同 id 同 type 只改 `path` 的值，**那一條的其他欄位與整份其他位元組不變**；同 id 不同 type、同 path 不同 id 拒絕；新 id 進 `--catalog` 指定的那份、沒給就第一份；寫回後 `ReadContent` 讀得回、跨 catalog 的 id 唯一。
    - 突變：`tools-audio-rate-kept`、`tools-audio-catalog-reformat`、`tools-audio-dup-id-accepted`、`tools-audio-update-drops-fields`、`tools-audio-new-in-wrong-catalog`。
    - T1b 的打包：安裝後的包裡有授權告示；`checks.json` 的 CLI 檢查在 installed acceptance 跑得過。
  - T2：
    - 一次筆刷只重烘碰到的 chunk；存檔後 `voxel_map` Module 驗證通過、`verify-map` 通過。
    - 鍵（S12）：**測試把 Goxel 的鍵寫死**（`T`／`R`／`G` 照 `~/Code/GitHome/goxel/src/goxel.c:1896-1920`，筆刷等照第 5.2 節的出處），不讀工具自己的表，這樣表裡換一個鍵測試就會紅。
    - 共用 plugin 的測試放 plugin 自己的 `tests/`：有沒存的變更時 `WindowCloseRequested` 不關窗、問完照答案關；對話框結果照 `tag` 回到發出的那一方。
    - 突變：`tools-map-rebake-all`、`tools-map-undo-stroke-split`、`tools-map-save-grid-only`、`tools-map-key-swapped`、`tools-window-close-unsaved`、`tools-window-dialog-misrouted`。
  - T3：中間文件 `gyo.model_events` 讀→寫→讀一致、手寫的檔逐位元組寫回（12-12 修訂 2 起；原本是 v2 對遊戲出貨檔的對齊測試）。突變：`tools-model-doc-version`、`tools-model-time-rounded`。
  - T4：子批宣告時列。
- **GUI 的 smoke**：每個工具一個「不開視窗跑 N 輪」的測試（文件 World＋渲染 World，不帶 `sdl_*`），確認組得起來、ImGui 的相機收到 `Pass2D`。

### 7.3 T1a：master 測試的分類與實作時的偏離（卡片判，可推翻）

> **後註（2026-12-12，AssetBuilder AB-core，`v8-arch-gyo2-asset-builder`）**：本節記的是 T1a 當時的行為。之後 audio_editor 不再寫內容根與 catalog（使用者 12-12 D1「工具只管自己的輸入輸出」；`asset-builder-declaration.zh-Hant.md` 第 4.10 節）：`convert <src> --output <檔>` 只寫剪好的 WAV；不是 `.wav` 的輸出與覆寫來源仍拒絕（`InvalidOutput`）；dither 的種子改用輸出的檔名。登記（`Registration.cpp`、`RegistrationTests.cpp`，C2～C7、E1～E4 與 content 層級的案例）與「不覆寫 `content.json`、catalog、別的資產的檔」搬到 AssetBuilder 的 `import`，突變改名 `tools-ab-…` 移到 `tests/asset_builder/mutations.json`。下表與偏離第 3～8、11～15 點描述的登記行為，現在是 AssetBuilder 的。

第 7.2 節的表，T1a 份（設計審查的輸入）。master 出處：`M:tests/audio_editor/`、`M:tests/framework/CatalogStructureTests.cpp`。gyo2 的測試在 `tests/audio_editor/`（`ConversionTests.cpp`、`EditTests.cpp`、`RegistrationTests.cpp`、`ExportTests.cpp`、`CliTests.cmake`）。

| master 的測試 | 分類 | 理由／gyo2 的做法 |
|---|---|---|
| Resampling matches convert_wav.py | 照搬 | 參考資料 `fixtures/reference/` 原樣複製（`make_reference.py` 也帶，gyo2 有 `convert_wav.py`）；JSON 改用 `json` Module 讀 |
| Quantizing is reproducible…／counts and clamps | 照搬 | — |
| A converted clip loads through SoundLoader and ClipBank | 改判定 | gyo2 的對應是 `audio` 的 `WavLoader`；它只收 48 kHz、PCM16、1 或 2 聲道（`Clip::Make`），讀得回就是格式與取樣率的判定，另比聲道、幀數、樣本。`ConvertToClip` 拿掉（偏離第 7 點），改用 `RenderClip` 的預設設定 |
| DecodeWav rejects what it cannot convert | 照搬 | — |
| ExportSound writes the clip and its entry… | 改判定 | `--content` 內容根取代 asset root＋catalog 檔；加：`WavLoader` 讀回寫出的檔、`ReadContent` 讀回 |
| ExportSound keeps an existing entry's other fields… | 改判定 | 只換成內容根；整份位元組的判定不變 |
| ExportSound refuses a catalog whose existing entry has no content path | 改判定 | 拒絕改由 asset 的 `ReadContent` 判（`InvalidCatalog`）；加：兩份 catalog 有同一個 id、內容根不存在（`ReadFailed`） |
| ExportSound refuses to overwrite its source or the catalog… | 改判定 | 加：`content.json`、另一份 catalog、不是 `.wav` 的路徑（偏離第 5、8 點） |
| Default settings render what ConvertToClip converts | 改判定 | `ConvertToClip` 拿掉；改比 `Resample`＋`Quantize` 的結果（預設設定不動樣本） |
| Trimming…／Settings … are refused／Gain scales… | 照搬 | 只改一行註解（master 寫「window」） |
| preview ×3、waveform ×2、project ×1 | T1b | 視窗那批 |
| `AudioEditorCliTests.cmake` | 改判定 | `--asset-root`／`--asset-catalog` 改 `--content`；加：`--catalog`、已登記的 id 指到別份、沒列的 catalog、錯的 id、不是 `.wav`、內容根不存在、舊選項給了是用法錯 |
| C1（cases.json 的 catalog 層級案例） | 不帶 | catalog 的規則是 asset 的（`ParseCatalog`／`ReadContent`），工具不再有自己的 `ReadCatalog`；每層只測自己的 |
| C2、C4 | 改判定 | 新的一條寫成 gyo2 catalog 的形 `{"id": …}`（偏離第 1 點） |
| E1、E4 | 照搬 | 只換 `path` 的值 |
| C3 | 改判定（加強） | 加「同一個 path 時整份文字不變」 |
| C5 | 改判定 | 只留「預設拒絕」那半；`RegistrationPolicy`（允許改 type、共用 path）不帶（偏離第 2 點） |
| C6 | 照搬＋加 | 加 id 的字元集（asset 規則 (A) 4） |
| C7 | 改判定 | `PlanRegistration` 的輸入是整個內容根 |
| E2 | 不帶 | 同 C5：沒有允許改 type 的 policy |
| E3 | 改判定（加強） | master 讀 Python 那份 `cases.json`、只看 `author`；改讀 asset 的 C++ 契約案例 `tests/common/asset/contract/valid/unknown-members-kept/asset_catalog.json`，判定整份文字只有 `path` 的值變 |
| `audio_editor_dependency_guard.py`＋自測 | 不帶 | 第 7.2 節的例子：依賴由 `project.json` 與登記決定；AGENTS §3 不加防誤用的守衛 |
| `h7_scan` | 不帶 | master 的 Kernel 遷移報告；gyo2 沒有 h7 scanner |
| （新）content 層級三條 | 新 | 新 id 照 `--catalog`／第一份；已登記的 id 留在原份、指到別份拒絕；跨 catalog 的 type 與 path 衝突拒絕 |
| （新）文字的形兩條、匯出一條 | 新 | 新的一行照原檔的換行（CRLF）與縮排（tab）；同一個 path 時文字不動（含跳脫寫法）；只改頂層的 `assets`（字串值與巢狀物件裡的 `"assets"` 不算）；別的已登記 asset 的檔，大小寫不同也不覆蓋 |

突變（`tests/audio_editor/mutations.json`，25 個）：第 7.2 節的五個，加 `type-change-accepted`、`shared-path-accepted`、`other-catalog-accepted`、`id-form`、`not-wav-accepted`、`overwrite-catalog`、`overwrite-source`、`overwrite-other-asset`（只在檔名不分大小寫的 macOS、Windows）、`crlf-ignored`、`cli-read-failed`；master 的 `ae-*`（`M:docs/tools/plans/v8/scripts/audio_editor_mutations.json`）照搬 10 個，改名 `tools-audio-*`。不帶的兩個：`ae-clip-not-resampled`（`ConvertToClip` 沒了，同一個決定是 `tools-audio-rate-kept`）、`ae-guard-game-target`（守衛不帶）。

實作時的偏離：

1. **新的一條的形**：`{"id": "…", "type": "sound", "path": "…"}`，照 gyo2 的 `assets/*/asset_catalog.json` 與第 1 節的例子；master 是 `{ "id": … }`。縮排照前一條（master 的做法不變）。
2. **更新只換 `path`**：type 不同一律拒絕，所以不寫 type；不帶 master 的 `RegistrationPolicy`（CLI 從來沒開，GUI 也不需要）。
3. **已登記的 id 給了別的 `--catalog` → 拒絕**（第 5.1 節只寫「id 已在的那一份」）：使用者明說要放 B、id 卻在 A，默默寫進 A 會出人意料。
4. **path 被別的 id 佔用：查整個內容根**（master 只查一份 catalog）：內容根現在讀得到全部，查一份會漏。
5. **`--path` 要是 `.wav`**：沒有 `format` 的條目，格式是副檔名（`Catalog.hpp` 的 `EffectiveFormat`），`WavLoader` 只收 `wav`；寫成別的副檔名，遊戲載入時會拒絕。
6. **寫之前比對兩次讀到的 catalog**（第 5.1 節寫「寫回後用 `ReadContent` 重讀」）：計畫用 `ReadContent` 的結果做，改的是另外讀的文字；兩者不同（中間被改過）就什麼都不寫。寫後 `ReadContent` 讀回，要等於計畫的內容，不等時回 `WriteFailed`、細節列出已寫的檔。第一版另做了寫前的 `ValidateContent`，`PlanRegistration` 已擋下所有衝突、走不到，拿掉（設計審查 N11）。
7. **拿掉 `ConvertToClip`**：master 只有測試在用（產品路徑只走 `RenderClip`）；AGENTS §2.2。
8. **clip 也不可覆蓋 `content.json` 與任何一份 catalog**（master：source 與那一份 catalog）。
9. **結束碼照 master**（0、2、3、4）：`voxel_map_editor` 用 1 表示格式錯；兩個工具不同，照各自 master 的 CLI 測試。
10. **命名空間 `audio_editor`、標頭 `audio_editor/*.hpp`**：照 gyo2 的 `voxel_map_editor`（master 是 `Gyo::Tools::AudioEditor`、`gyo/audio_editor/`）。
11. **clip 也不可覆蓋別的已登記 asset 的檔**，比的是 `OS::Files::ResolvedPath` 解析後的路徑（macOS 與 Windows 傳回磁碟上的大小寫）：catalog 的 path 逐位元組比，`S/A.wav` 和 `s/a.wav` 是兩條，卻是同一個檔（設計審查 S1 實跑重現；master 也有這個洞）。
12. **新的一行照原檔的換行與縮排**：CRLF 的檔用 CRLF，用 tab 縮排的檔加一個 tab（master 一律 LF、兩格）。Windows 的 Git 預設把工作樹轉成 CRLF。
13. **同一個 path 時文字不動**：path 寫成跳脫形（`"s\/a.wav"`）時，master 會改寫成 `"s/a.wav"`。
14. **型別名與格式取 `audio` 的 `WavLoader::kTypeName`、`kFormats`**，不寫字面值：音訊改名時工具跟著改，不會默默寫出遊戲讀不到的條目。
15. **計畫不帶條目的索引**：`EditCatalogText` 與 `PlannedCatalog` 照 id 自己找條目（第一版用索引連接兩次讀取，純粹 Code Review 第 1 點）。
16. **`SampleFormat` 列舉**取代 WAVE 的格式碼 `formatTag`（純粹 Code Review 第 6 點）。

審查（設計審查 Opus／high：blocker 0、should 4、nit 7；純粹 Code Review Opus／high，12 點）的處理。第 9 節的表給 T1 的純粹 Code Review 寫 Fable／high；使用者 12-09 的試行（純粹 Code Review 只在機制與複雜功能用 Fable，「工具移植」列為普通功能用 Opus）在本宣告之後，照它用 Opus。主會話判為要 Fable 時再審：

| 發現 | 處理 |
|---|---|
| 設計 S1、純粹 4：大小寫不同的 path 覆蓋別的 asset | 採納（偏離第 11 點）。純粹 4 建議的「檔案身分比對」要 `core/os` 的新機制（第 8 節第 5 個停止條件），不做；`ResolvedPath` 在 macOS、Windows 已給磁碟上的大小寫，夠用 |
| 設計 S2、純粹 3：型別名與格式寫死 | 採納（偏離第 14 點）；id 規則的訊息改用 `kMaxAssetIdLength`。help 文字的「48000 Hz」留著（給人讀的說明） |
| 設計 S3：突變的 expect 指到 `TEST CASE` | 採納：本批的突變都改指到守那個決定的斷言。`voxel_map_editor` 的同類寫法不在本批範圍 |
| 設計 S4：dev_log 未寫 | 採納（同一變更補上） |
| 設計 N5、N6：CRLF、tab | 採納（偏離第 12 點） |
| 設計 N7：跳脫寫法的 `"assets"` 鍵被拒 | 不改：安全的失敗（`InvalidCatalog`），master 相同 |
| 設計 N8：跳脫的 path 同值更新時位元組變 | 採納（偏離第 13 點） |
| 設計 N9、純粹 7：寫到一半的孤兒 clip、寫後不一致的錯誤碼 | 採納：catalog 寫失敗時細節寫明 clip 已寫；寫後不一致改 `WriteFailed`。先寫 clip 的順序不變（catalog 不會指到不存在的檔） |
| 設計 N10、純粹 1：計畫與文字是兩次讀取、只靠索引 | 採納（偏離第 6、15 點） |
| 設計 N11：寫前 `ValidateContent` 走不到 | 採納：拿掉 |
| 設計：C3、E3 標錯、E3 讀 Python 那份 fixture | 採納（上表） |
| 純粹 2：兩套手寫掃描器、縮排寫死 | 縮排採納（偏離第 12 點）；掃描器不合併：master 已驗證的移植，寫後以資料比對兜底，合併要重寫並重驗 |
| 純粹 5：`EditSettings` 只有測試在用、增益範圍在渲染函式裡 | 不改：T1b 的視窗是使用端（下一批）；增益範圍照 master |
| 純粹 8、9：重取樣的效能與係數命名、量化的比例與前提 | 不改：照 master，和 `convert_wav.py` 的參考值對到 1e-9；量化的 32767／32768 是腳本的規格 |
| 純粹 10：讀取上限一個常數 | 不改：兩種檔都在 64 MiB 內，分開沒有現在的使用者 |
| 純粹 11：`Convert` 收整個 argv、`--id --path` | 採納：只收子命令之後的參數；選項的值以 `--` 開頭時是用法錯。`CommandLineUtf8` 失敗回 2 照 `voxel_map_editor` |
| 純粹 12：`error.detail` 直接覆寫；兩個 RIFF 讀法寬嚴不同 | 不改：解碼錯誤沒有細節可包；工具收外部來源所以寬、`WavLoader` 收自己寫的所以嚴，是刻意的 |
| 純粹：測試缺口（來源位元組、`WriteText` 吞錯、`FindAssets` 的對抗案例） | 採納 |

### 7.4 T1b：master 測試的分類與實作時的偏離（卡片判，可推翻）

> **後註（2026-12-12，AssetBuilder AB-core，`v8-arch-gyo2-asset-builder`）**：專案檔升 v3（`source`、`output`、trim、gain）；讀到 v2 時 `output`＝`content` 接 `path`，丟掉 `catalog`、`id`，開檔時說一次、標為未存，存時寫 v3。視窗的「Export and register」與內容根、catalog、id、路徑的欄位拿掉，改成「Export...」以檔案對話框選輸出檔。〈後續小事〉185 列 (3)(4)：`Editor` 的失敗只經 `Result` 回，`Status()` 由呼叫端（視窗）寫；`SetTrim`、`SetGain` 超界拒收（滑桿自己夾）。v2 的「專案檔不可存進內容根」（`tools-audio-project-in-content`）隨內容根拿掉而撤。

第 7.2 節的表，T1b 份。master 出處：`M:tests/audio_editor/AudioEditorEditTests.cpp:223-420`、`M:tools/audio_editor/src/AudioEditorWindow.cpp`。gyo2 的測試在 `tests/audio_editor/`（`PreviewTests.cpp`、`ProjectTests.cpp`、`EditorTests.cpp`、`GuiTests.cpp`）。

| master 的測試 | 分類 | 理由／gyo2 的做法 |
|---|---|---|
| The preview plays the bytes export writes | 改判定 | 匯出改成寫進內容根（`--content`，T1a）；判定「試聽的樣本＝匯出寫的位元組」不變。混音器換成 gyo2 的 `Mixer`（`Render` 以錨點時間取樣） |
| The preview volume changes what is heard, not the clip | 照搬 | 音量改用混音器的 master gain（gyo2 沒有每個 submitter 的音量） |
| The preview player plays and stops sounds and swaps clips on two slots | 改判定 | gyo2 的 `Clip` 是共用的、沒有槽位：master「兩個槽位輪流換」的判定沒有對象。改判「同一幀播十次只聽到最後一次、前面的都是 NotPlaying、沒有因為聲部不夠被丟掉」 |
| Each waveform column has the extremes…／A waveform wider than its samples… | 照搬 | — |
| A project reads back as saved, and is refused inside the asset root or with another version | 改判定 | 格式版本 2（內容根與 catalog 取代 asset root 與 catalog 檔）；拒絕的是「存在內容根裡」與版本 1、3；加：日文檔名、catalog 為 null、浮點來回、壞掉的文字（缺欄位、型別錯） |
| （新）Without a mixer the preview says so | 新 | gyo2 沒有聲音裝置時 Product 照跑（sdl_audio 的 `AudioOutput`）；沒有混音器時試聽說明「沒有聲音」 |
| （新）對話框只認最新一次的回答 | 新 | window 的 `ShowFileDialog`／`FileDialogResult`：舊 `tag` 的回答丟掉，`Failed` 繼續等，「不等了」之後到的也丟掉（第 7.2 節 T2 的共用 plugin 判定的前身） |
| （新）有沒存的變更時關窗先問 | 新 | `WindowCloseRequested`＋`WindowSettings::closeWhenRequested=false`；剛開或剛存的直接關 |
| （新）專案依副檔名開、設定保留、匯出到指定的 catalog | 新 | — |
| （新）GUI 冒煙 | 新 | 第 7.2 節：文件 World＋渲染 World、不帶 `sdl_*`，跑 N 幀，ImGui 的相機收到一個 `Pass2D`；關窗請求照有沒有沒存的變更 |

實作時的偏離：

1. **專案檔格式版本 2**：`content`（內容根）與 `catalog`（`content.json` 列的名字，可為 null）取代 master 版本 1 的 `asset_root`／`asset_catalog`；版本 1 不讀（gyo2 沒有 asset root）。
2. **catalog 從下拉選單選**（`content.json` 列的那幾份），不開檔案對話框：catalog 一定是內容根列出的那幾份之一，選單就不會選到不算數的檔。
3. **試聽音量＝混音器的 master gain**：試聽的混音器只給編輯器用（`PreviewMixerConfig`：2 個聲部、1 個 submitter、佇列 64）。
4. **關窗提示**：比的是「最後一次存檔或開啟時的專案」；只開了一個 WAV、還沒存成專案也算有沒存的變更。
5. **單一參數開視窗只認 `.wav`／`.wave`／`.json`**：其他字當命令，未知的報用法錯（不會把打錯的命令當檔案開視窗）。沒有參數時 `gui` 開視窗、`cli` 報用法錯；CLI 測試的「沒有命令」只在 `cli` 變體跑。
6. **Windows 維持主控台子系統**（L-10 的結論；主會話 12-11 同意）：gyo2 所有執行檔都是主控台子系統，子命令的輸出照常看得到；雙擊時多開一個主控台視窗，記為已知事項（README）。不需要 `core/os` 的新機制。
7. **打包驗收不在 L1**：第 6.1 節 T1b 列寫的「L1 toolchain 列」不存在。L1（`cross-platform.yml` 的 `l1` job）只建置與測試；組包、包的檢查與安裝後驗收在 `build-and-validate.yml` 的 toolchain 列，gyo2 的 PR 不會自動跑（`ci_scope.py` 的 `run_quick`）。改給 PR 加 `package` label 觸發 package-trial（主會話 12-11 同意）。

**審查的處理（12-11）**：設計審查（Opus／high，general-purpose，只讀）blocker 0、should 2、nit 7；純粹 Code Review（Opus／high，照 12-09 的試行）15 點。

| 發現 | 處理 |
|---|---|
| 設計 S1：專案檔的 `trim_end` 是 0（或大於滑桿上限）時，`end - 1` 下溢，Dear ImGui 的 `IM_ASSERT`（＝`GYO_ASSERT`）讓編輯器 abort（審查者實際重現 exit 134） | 修：`Editor::TrimStart`／`TrimEnd` 回傳夾進 source 的值（end 在 [1, frames]、start < end），滑桿與波形都用它；專案檔照原樣保留。測試：EditorTests 三種不合的 trim、GuiTests 開這種專案跑三幀不得有 Programmer Error。突變 `tools-audio-trim-unfit-drawn` |
| 設計 S2＝純粹 1：`OpenProject` 的內容根訊息被 `OpenSource` 蓋掉；catalog 不在列表時在 `Saved()` 之後被清掉，剛開的專案就算沒存 | 修（審查者的方案 A＋B）：開專案不改專案（先 `Saved()`，只讀 catalog 列表），內容根讀不了或 catalog 不在列表的訊息接在狀態列；重新選內容根才是編輯（清掉不在列表的 catalog）。測試＋突變 `tools-audio-open-project-untold`、`-open-project-rewrites` |
| 設計 N1＝純粹 6：相機用寫死的實體 1；`EditorWindow` 混著 Product 與畫面、`bool windowed` | 不改，交 T2：文件 World 沒有任何 Spawn，現在不衝突；同樣的寫法在 `examples/imgui_text_input`。T2 把視窗骨架抽成共用 plugin（第 4.2 節第 8 點），那時一起定相機的 id 與 Product 的組法 |
| 設計 N2＋純粹 7：單一參數的判斷沒有反例；副檔名規則重複兩份（`Editor` 的 `.json`、`Main` 的 `.wav/.wave/.json`），peak 也算兩份 | 修：`ClassifyPath`（`PathKind`）一份，`Editor::Open` 與 `Main` 共用，`Editor::Open` 對不認得的路徑報錯；`Peak` 一份。測試：`ClassifyPath` 的正反例、CLI `check(2 unknown_file notes.txt)`。突變 `tools-audio-path-unknown-as-source` |
| 設計 N3：「Discard and close」按鈕的接線沒有測試 | 不加：無頭測試要點 modal 裡的按鈕得模擬滑鼠輸入；`AnswerClose` 在 Editor 層有測，按鈕只把它的回傳值交給 `request.close` |
| 設計 N4：「Failed 繼續等」沒有突變 | 加 `tools-audio-dialog-failed-ends` |
| 設計 N5：`cli` 變體沒有 CI 列 | 本機另建 `cli` 變體跑測試（dev_log）；CI 不加列（`cli` 不是預設、不打包） |
| 設計 N6：modal 開著時 Space 仍會播放；換 source 後仍顯示上一個的 clamp 數 | 修：有 popup 開著時 Space 不播；`OpenSource` 清掉上次播放的資訊（`LastSaturated`、`PlayedFrames`）。後者有測試，前者沒有（同 N3） |
| 設計 N7＝純粹 9：World 重建後試聽無聲（submitter 只交一次） | 不改：這個 Product 不換 World |
| 純粹 3：`Project()` 回傳可改的參考 | 修：只留 const 版，加 `SetCatalog`／`SetId`／`SetPath` |
| 純粹 4：關窗狀態兩份（視窗的 `askClose`、`Editor::closePending_`）；`AnswerClose` 不看有沒有在問 | 修：刪 `askClose`，popup 看 `ClosePending()` 開；沒在問時 `AnswerClose` 不關。突變 `tools-audio-close-unasked-answer` |
| 純粹 8：`Play` 時停止前一個聲音被塞滿的佇列擋下，沒有記下要重送 | 修：記 `stopPending_`，`Update` 重送。測試：佇列容量 3 時第三次播放被擋，佇列排空後前一個聲音停止。突變 `tools-audio-preview-refused-keeps-playing` |
| 純粹 2、5、10～14：操作回傳 `void`＋狀態字串、手寫 `operator==`、直接 `Time::Now()`、`Audio::kSampleRate`、版面數字、命名、測試的全域變數與門檻 | 不改：狀態字串是 master 的介面（操作者看狀態列）；`operator==` 在 T1a 的 `SoundExport`；`kSampleRate` 是混音器的固定取樣率；其他是視窗層的寫法，T2 抽共用 plugin 時再看 |
| 純粹 15：啟動報告的格式化重複（Engine 側） | 不在本卡範圍（Engine），回報主會話 |

### 7.5 T1b：授權告示的機制（使用者 12-11 選 A；主會話 12-11 看過設計）

使用者原話「授權告示選 A」（HANDOFF `v8-arch-gyo2-1211-tools-t1b-license-notice-a`）：build 層加機制，各第三方的 CMake target 記下自己的授權檔，打包時沿執行檔的連結關係收集，產生一份告示裝進包裡；遊戲也用同一條。它改 `build/cmake` 與 `plugins`／`third_party` 的 CMake（共用機制），所以先寫設計。

**現況（程式與 git，`origin/gyo2` `d79a0dea0`）**：沒有任何地方把授權檔裝進包（`build/cmake`、`build/ci`、`plugins`、`third_party`、`.github` 的 CMake 與 Python 都沒有授權檔的 `install`）；`assets/<遊戲>/LICENSES/` 只在 repo，不進包（`build/assemble_runtime.py:86-111` 只部署 catalog 列的檔）；包裡沒登記的檔會被擋（`build/acceptance/common/package_contract.py:43-44`）；能登記額外檔案的入口只有 manifest 的 `required_files`（`build/cmake/GyoPackaging.cmake:98-99`，`package_contract.py:227-239`）。

**成熟做法的對照**：

| 做法 | 誰記授權 | 怎麼決定收哪些 | 出處 |
|---|---|---|---|
| Godot | 一份中央手寫的 `COPYRIGHT.txt` | 手寫清單，建置時轉成 `license.gen.h` | `~/Code/GitHome/godot/core/SCsub:271`、`COPYRIGHT.txt` |
| Android（Soong） | 每個模組宣告自己的 license／`NOTICE` | 依「裝進映像的模組」收集成一份 NOTICE | 〔知〕，本機沒有原始碼 |
| Chromium | 每個 `third_party/*` 目錄的 `README.chromium` 指授權檔 | `tools/licenses/licenses.py` 沿 GN 的依賴圖收集成 about:credits | 〔知〕，本機沒有原始碼 |
| cargo-about（Rust） | crate 的 metadata | 沿依賴圖 | 〔知〕 |

A 取 Android／Chromium 的形：**授權跟著擁有第三方程式碼的 target 走，收集沿依賴圖**。不取 Godot 的中央清單：它要人記得同步，正是 B 被否決的理由。

1. **記（每個第三方 target）**：新檔 `build/cmake/GyoLicenses.cmake` 提供
   `gyo_third_party_license(<target> NAME <顯示名> FILES <授權檔…>)`。
   - 只做記錄：在 target 上 APPEND 屬性 `GYO_LICENSES`（一個 target 可記多筆，例：`imgui` 記 Dear ImGui 與嵌入的 BIZ UDPGothic 字型），每筆的顯示名與檔案（絕對路徑）存成全域屬性。檔案在 configure 時讀（FetchContent 已下載）。**不在時只報警告**（`message(WARNING …)`，寫 target 與路徑），照常 configure 與打包，告示裡缺那一筆（修訂 3：使用者 12-11 原話「授權檔不存在不直接失敗，報警告就好。我這個不是商業專案。」，HANDOFF `v8-arch-gyo2-1211-license-missing-warns`；原本是 `FATAL_ERROR`）。
   - 呼叫的地方是擁有那段第三方程式碼的 `CMakeLists.txt`，記在編進那段程式碼的 target：多半是我們包它的 target（`gyo_imgui`、`gyo_yyjson`、`gyo_fast_float`、`gyo_stb_image`、`gyo_mikktspace`、`gyo_ufbx`、`gyo_freetype`、`gyo_harfbuzz`、`gyo_libunibreak`）；SDL 記在上游的 `SDL3::SDL3-static`（sdl* Plugin 直接連它，`GYO::SDL` 不含 SDL 的程式碼；實作時查到，12-11）。`doctest` 不記：只有測試連結它，`third_party/doctest` 也沒有我們包的 target（用的是上游的 `doctest` target）。
   - 授權原文的來源：抓下來的原始碼有授權檔就用它（`imgui-src/LICENSE.txt`、`sdl3-src/LICENSE.txt`、`yyjson-src/LICENSE`、`fast_float-src/LICENSE-MIT`、`freetype-src/LICENSE.TXT`＋`docs/FTL.TXT`、`harfbuzz-src/COPYING`、`libunibreak-src/LICENCE`、`plugins/imgui/fonts/BIZUDPGothic-OFL.txt`）。只抓單一檔的三個（`stb_image`、`mikktspace`、`ufbx`）沒有獨立的授權檔：在 `third_party/<名>/LICENSE.txt` 放一份逐字的授權原文（第一行寫來源的 URL 與 commit）。stb 與 mikktspace 從抓下來的檔頭／檔尾的授權段逐字複製；**ufbx** 抓下來的 `.h`／`.c` 沒有授權文字，從上游同一 commit 的 `LICENSE` 取得（已取得；修訂 3 起，取不到的授權原文記警告並登記〈後續小事〉，不停）。
   - **SDL 內附的第三方**：SDL3 的原始碼另含 `src/hidapi/LICENSE*.txt`（三擇一：BSD、GPL3、原始）與 `src/video/yuv2rgb/LICENSE`。SDL 一筆記 `LICENSE.txt`，另記 hidapi（選 BSD）與 yuv2rgb 兩筆；不逐平台判斷有沒有編進去（多列無害，少列違反授權）。
2. **收（打包時）**：`gyo_finalize_product_packages`（`GyoPackaging.cmake:49`；這時所有 Plugin 都已 configure，`GyoBuild.cmake:125-131`）對每個產品的每個執行檔 target 走連結閉包：
   - 從執行檔出發，逐一讀 `LINK_LIBRARIES` 與 `INTERFACE_LINK_LIBRARIES`；ALIAS 換成 `ALIASED_TARGET`；不是 target 的項（`-framework AppKit`、路徑、旗標）略過；generator expression 取出其中的 target 名（`$<LINK_ONLY:x>`、`$<BUILD_INTERFACE:x>`、條件式的 `$<$<…>:x>` 一律當作會連結，寧多勿少）。取捨：告示多收一筆無害，少收一筆就違反那份授權；所以判不準的一律算進去，不去求值條件。
   - 靜態庫的私有依賴會進最終執行檔，所以每個走到的 target 都讀 `LINK_LIBRARIES`（不只 interface）。
   - 建置期的主機工具（shader 編譯器 `dxc` 等）不在執行檔的連結裡，自然不收：告示只列「包裡的程式碼含有的」。
   - 收集在 configure 時做（讀屬性、讀授權檔、寫檔都在 configure；授權檔都是 FetchContent 已下載或 repo 裡的檔）。
3. **告示格式**：每個產品一份 UTF-8 純文字 `share/gyo/products/<產品>/THIRD_PARTY_NOTICES.txt`：
   - 開頭：產品名、一句說明（「本包的執行檔含有下列第三方程式碼與字型」）。
   - 每筆依顯示名排序：`== <顯示名> ==`、`Used by: <owner>.<role>, …`（toolchain 包裡有多個工具時看得出誰用的），然後逐字貼上那筆的每個授權檔，筆與筆之間空一行。
   - 一個產品的執行檔沒有連到任何記了授權的 target 時不產生、不登記（例：只用 Engine 自己程式碼的產品）。
   - 用 `file(CONFIGURE …)` 寫（內容不變就不重寫，不觸發重建）。
4. **包的登記**：`install(FILES … DESTINATION share/gyo/products/<產品> COMPONENT <產品>)`，路徑併進該產品 manifest 的 `required_files`（`GyoPackaging.cmake:98-101` 已有的那條路）。`package_contract.py` 本來就放行 `share/gyo/products/<自己的產品>/` 下登記過的檔（`package_contract.py:37-44`），`run_package_checks.py` 的 `package_files` 檢查會要求它存在且非空。**Python 端不改。**
5. **遊戲**：同一條路自動生效，遊戲包（`object_connect` 等）會多一份告示（它們連 SDL、yyjson、stb_image 等）。`assets/<遊戲>/LICENSES/`（美術素材的授權）不在這個機制內：那是內容的授權，跟程式碼的連結無關，維持現狀；登記在批次表〈後續小事〉「素材授權不進包」那一列（gyo2 `478d4f91b`）。
6. **測試**（`tests/common/cmake/`，照 `ProductPackagingTests.cmake` 的合成 fixture 的做法，cpu 標籤）：
   - 合成三個靜態庫 A→B（私有）→C、一個 INTERFACE 庫、一個 ALIAS、一個沒記授權的庫，B 與 C 與 INTERFACE 各記一筆：產品的告示含 B、C、INTERFACE 三筆、不含沒連到的 D；`required_files` 有告示的路徑；排序與 `Used by` 正確。
   - 兩個執行檔共用一筆時只出現一次、`Used by` 列兩個。
   - 授權檔不存在 → configure 照常成功，警告含 target 與路徑，告示照常產生、缺那一筆（修訂 3）。
   - 沒有任何授權的產品：不產生、`required_files` 不變（既有 `ProductPackagingTests.cmake` 的 fixture 正是這種，判定不改）。
   - 真實的連結：`audio_editor` 的 gui 變體 configure 後，告示含 Dear ImGui、BIZ UDPGothic、SDL（含 hidapi、yuv2rgb）、yyjson、fast_float（實際閉包在實作時用 configure 的結果確認，寫進 dev_log）。
   - 突變：`tools-license-private-dep-skipped`（只走 interface，不讀 `LINK_LIBRARIES`）、`tools-license-alias-unresolved`（不換 ALIAS）、`tools-license-not-registered`（告示裝了但沒進 `required_files`）。
7. **停止條件（加在第 8 節）**：要改 `package_contract.py`／`validate_package.py` 的登記規則才放得進包 → 停；既有的打包測試（`cmake.ProductPackaging` 等）判定要改 → 停（第 8 節第 1 條）；遊戲包因告示而在 toolchain 以外的列失敗、且不是告示本身的錯 → 停、回報。
8. **估時**：機制＋三個單檔的授權原文＋測試＋突變約 5～7 h。T1 從 14～20 h 改為 **19～27 h**（修訂 2）。

9. **實作時的偏離（12-11，卡片判，可推翻）**：
   1. SDL 記在上游的 `SDL3::SDL3-static`，不是 `gyo_sdl`（第 1 點已改）。
   2. **Dear ImGui 內附的第三方**另記兩筆：`imstb_rectpack.h`／`imstb_textedit.h`／`imstb_truetype.h` 檔尾的 stb 授權（三份逐字相同），以及預設字型 ProggyClean。上游只把它們放在原始碼裡，逐字抄到 `plugins/imgui/licenses/`（第一行寫來源的 URL 與 commit）。ProggyClean 在上游樹裡只有三行（著作權人、「MIT license」與一個網址），沒有授權全文；照修訂 3 收這三行，全文登記〈後續小事〉（交主會話）。
   3. 告示用「內容不同才 `file(WRITE)`」，不用 `file(CONFIGURE)`：效果相同（內容不變就不重寫），不必寫模板。
   4. generator expression 的 target 名：先保護 `::`，再用 `:` 切。實作時合成 fixture 抓到 `Fixture::C` 被切成 `Fixture`、`C` 而漏掉。排序的分隔字元改用 ASCII 1，讓「SDL」排在「SDL: hidapi」前面。
   5. 突變改名與替換：`tools-license-private-links-skipped`（原 `-private-dep-skipped`）、`tools-license-notice-unregistered`（原 `-not-registered`）。`-alias-unresolved` 不立：`get_property` 對 ALIAS 讀的是本體的屬性，不換 ALIAS 也收得到，改不出錯。改成立 `tools-license-scoped-name-split`（上面第 4 點真的發生過的錯）。另加 `tools-license-missing-stops`（修訂 3）與 `tools-license-sorted-by-separator`。
   6. 實際的連結閉包（`audio_editor` 的 gui 變體，macOS，`ninja -t commands` 的連結行）：`libSDL3.a`、`libgyo_imgui.a`、`libgyo_yyjson.a`、`libgyo_stb_image.a`、`libgyo_ufbx.a`、`libgyo_mikktspace.a`，fast_float 是 header-only。告示的 12 筆和它一一對得上。freetype、harfbuzz、libunibreak 沒有連結，也不在告示裡。

---

### 7.6 T2：master 測試的分類與實作時的偏離（卡片判，可推翻）

第 7.2 節的表，T2 份（設計審查的輸入）。master 出處：`M:tests/voxel_map_editor/`（`VoxelMapEditingTests.cpp`、`VoxelMapToolsTests.cpp`、`VoxelMapChunkedTests.cpp`、`VoxelMapVisibilityTests.cpp`、`VoxelMapPickSmoke.cpp`、`CMakeLists.txt`）。gyo2 的測試在 `tests/voxel_map_editor/`（`EditingTests.cpp`、`ToolsTests.cpp`、`MapTests.cpp`、`VisibilityTests.cpp`、`GuiTests.cpp`、`CliTests.cmake`）與 `plugins/tool_shell/tests/`。

| master 的測試 | 分類 | 理由／gyo2 的做法 |
|---|---|---|
| W1 edits（place／erase／paint、refused、box、2^20） | 照搬 | — |
| W2 undo（一次拖曳一步、新編輯清 redo、設回原值不留步、拖曳中存檔） | 照搬 | 「存檔時有沒有寫地圖」不再從 `SaveResult.mapWritten` 看（gyo2 的 `SaveEditor` 回 `Result<void>`），改看寫出的檔 |
| W3 pick（沿軸、斜線、負座標與偏移、從格內、平面、maxCells、壞射線） | 照搬 | — |
| W3 pick: a cell projected to a pixel is picked back through that pixel | 改判定 | master 的 `PixelRay` 是工具自己的；gyo2 用 camera Module 的 `WorldToViewport`／`ViewportToWorld`，判定「投影到的點拾取回同一格」不變 |
| W5 save（先格子後地圖、FileChanged／覆寫、格子寫不了地圖也不寫、地圖沒寫時下次存不誤判、空格子不存、舊 region 刪不掉時 map.json 的已知位元組跟上）、W5 open | 照搬 | — |
| W6 preview（畫的是存檔文字經 Module 展開的結果） | 照搬 | 改用 `MapPreview::TakeChanges` 取每個 chunk 的幾何（master 用 `Revision` 比對） |
| W7 preview（200 序列＝整份重烘、chunk 邊上的格子重畫對面的 chunk） | 照搬 | 同上 |
| W7 palette／shapes | 照搬 | — |
| （新）W2 一整份文件（匯入 `.gox`）是一步、讀不回的拒絕 | 新 | `EditSession::Replace`（原本內部的 `ApplyDocument` 公開） |
| （新）W7 一次格子編輯只重畫碰到的 chunk、不重送調色盤 | 新 | 第 7.2 節 T2 的判定；突變 `tools-map-rebake-all` |
| Tools：brush、line and stroke、shape、modes、laser、plane、pick 吸附、cancel、平面先到、ve-pick-tie、limits（扣掉擠出） | 照搬 | 線工具 `N` 是 T5，但 `LineCells`／`StrokeCells` 是筆刷 `Shift` 拉線與拖曳不留縫用的，照搬 |
| Tools：W1 extrude、ve-feel-1 E3（線的拖曳） | 不帶（T5） | 擠出 `F` 與線工具 `N` 在 T5（第 5.2 節） |
| map:（golden、200 序列重烘、調色盤／形狀重烘、碰到的 chunk、greedy、cullface、空地圖、Module 拒絕、region 名、存到一半、同樣兩次） | 照搬 | 已在 gyo2 的 `MapTests.cpp`（大地圖線帶過來的），重烘部分 51bb54f49 補上 |
| markers:（三個） | 不帶 | 第 5.2 節：`markers` 不帶 |
| Visibility（九個） | 照搬 | — |
| `VoxelMapPickSmoke.cpp`（GPU 讀回 id 的拾取冒煙） | 改判定 | gyo2 的拾取是 CPU 射線（camera Module＋`Pick`），沒有 GPU 讀回：由 W3 的像素來回與 GUI 冒煙（預覽相機把 chunk 畫進 render target）承擔 |
| `dependency_guard`、`dependency_guard_selftest`、`h7_scan` | 不帶 | 同 T1a：依賴由 `project.json` 與建置的登記決定，AGENTS §3 不加防誤用的守衛 |
| core（`gyo_voxel_map_editor.core`） | 照搬 | 已在 gyo2 的 `GridTests.cpp`／`GoxImportTests.cpp` |
| audio_editor 的對話框與關窗測試（T1b） | 搬到 imgui_tool_window | 機制抽到共用 plugin，測試跟著搬到 `plugins/imgui_tool_window/tests/`；audio 只留「每個對話框照目的開、選到的路徑做該做的事」與「`Unsaved` 跟著專案」 |
| （新）Goxel 的鍵 | 新 | 第 7.2 節 S12：測試寫死 Goxel 的鍵與修飾鍵，另查同一鍵＋修飾鍵不指兩件事；突變 `tools-map-key-swapped` |
| （新）GUI 冒煙 | 新 | 沒開檔：只畫起始畫面、沒有 3D pass；開 sample：一個進 render target 的 `Pass3D`、兩個 chunk 的 draw，在新 chunk 設一格下一幀多一個 draw、undo 後回去；關窗：沒開、沒改直接關，有沒存的改動時不關 |

實作時的偏離：

1. **共用 plugin `imgui_tool_window`**（`plugins/imgui_tool_window`，第 4.2 節第 8 點；名字與位置：使用者 12-11，HANDOFF `v8-arch-gyo2-1211-imgui-tool-window`；T2 先以 `tool_shell` 提交，同一 PR 改名）：`ToolProduct.hpp` 的 `DescribeToolProduct`（文件 World＋渲染 World 的組法，後端單元由呼叫端傳入）與 `ToolProductUnits.cmake` 的 `gyo_tool_product_units`（同一份單元清單給每個工具的建置）；UI 相機（第一幀從 allotter 生，寫進 world_imgui 的 `ImguiCamera`，N1）；`DialogTags`（整個 World 共用的 tag 計數，兩個發送者不會撞號）；`DialogBook<Purpose>`（只認最新一次；`Failed` 後不再算等待，但同一 tag 再回來的那一次照收）與 `DrawDialogWaiting`；`CloseGuard`＋`ClosePrompt`（有沒存的改動時問；工具自己的 Quit 送 `WindowCloseRequested`；window Module 自己的關窗由 plugin 關掉）。audio_editor 改用它，刪掉自己的那份。
2. **預覽的 chunk 是實體**：每個烘好的 chunk 留著 model（`shared_ptr<const ModelData>`，不用 `HandedModel`：被剔除後要能再畫）；被選中要畫的才是實體（`Mesh3d`＋`Aabb`），沒選中的沒有實體；只有編輯碰到的 chunk 換 model。剔除留在工具（`Visibility.hpp`，照 master）、不交給 Engine 的 `visibility` Module：工具的選法是「離軌道中心的繪製距離內、在視錐內，取最近的 `kMaxDrawnChunks` 個」，上限要在視錐之後、照離軌道中心的距離排；`CheckVisibility` 只對每個相機剔除，距離從相機量，表達不了這個上限。
3. **預覽相機與 render target**：相機在第一個有畫面的幀用 `K::Spawn` 生；面板大小變了就重做 render target（`RenderTargets` 沒有 resize）。
4. **開新的格子要兩步**：先選格子檔、再選地圖資料夾（每次存檔兩個一起寫）；有沒存的改動時「開啟」「新建」不能按（關窗提示只管視窗）。
5. **`.gox` 匯入**走 `import-gox` 的預設選項，整份取代成一步（`Replace`），可 `Ctrl+Z`。
6. **CLI 多一個 `edit <grid> <map-dir>`**：`gui` 變體開視窗，`cli` 變體報「沒有視窗」（exit 2）；沒有參數時 `gui` 開空的視窗、`cli` 報用法錯。其他子命令不變。
7. **預覽重建對照大地圖的研究**（主會話 12-11 轉來）：`docs/architecture/plans/big-map/survey.zh-Hant.md` 第 2.4 節（Godot GridMap 只重建髒的 octant，`grid_map.cpp:512-600, 773-1007`）。GYO 的單位是 chunk（16³），重建的是「髒 chunk＋受影響的鄰接 chunk」：剔面要看隔壁的格子，Godot 的 octant 之間不剔面，所以 GYO 多這一步。`ChunksTouchedBy` 取格子所在的 chunk，再加上它貼著的那幾面的鄰接 chunk；判定是 `MapTests` 的「碰到的 chunk」和「重烘＝整份烘（200＋100 序列，逐位元組）」，加上 W7「chunk 邊上的格子會重畫對面的 chunk」。第 2.9 節的 greedy 用固定的掃描順序（`v8-arch-big-map-greedy`）：重烘和整份烘走同一個 `BakeChunk`，所以同一份格子烘出同樣的位元組。渲染和 Godot 不同：Godot 每種 item 一個 MultiMesh，GYO 烘成面，每個 chunk 一個 `Mesh3d`。分工照大地圖宣告第 48 行：烘焙、greedy、編輯留在工具，`voxel_map` Module 只讀（`ExpandVoxelChunk` 展開成頂點）。

審查的處理（設計審查 Opus／high；純粹 Code Review：tool_shell 用 Fable／high（機制，記憶 12-09 的試行），voxel_map_editor 與 audio_editor 的 GUI 用 Opus／high）。三份都沒有 blocker。表裡的名字是審查時的（`tool_shell`、`ToolShellPlugin.hpp`、`GYO::Plugins::ToolShell`）；12-11 改名為 `imgui_tool_window`（`ImguiToolWindowPlugin.hpp`、`GYO::Plugins::ImguiToolWindow`），見上面第 1 點。

| 發現 | 處理 |
|---|---|
| 純粹（voxel）：Shape 開「stay on the start's plane」時，外框用游標的格子，寫進去的用起點平面上的格子 | 修：外框改畫最後一次寫進去的角（`drag.shown`），兩者同一個來源 |
| 純粹（tool_shell）：`DialogBook` 在 `Failed` 後一直等（SDL 只有 Windows 的退回路徑會再回答，`plugins/sdl_window/src/adapters/sdl/FileDialogs.cpp:38-40`） | 修：`Failed` 後 `Waiting()` 為假，同一 tag 的下一個答案照收一次；新測試「After a failed dialog…」，突變 `tools-window-dialog-failed-waits`，`-failed-ends` 改成守「退回的答案照收」 |
| 純粹（tool_shell）：`CloseGuard` 是四個 bool 的隱含狀態機，`Request` 和 `WindowCloseRequested` 重複；`Answer(bool)`；popup 的 id 等於標題 | 修：一個 `State`（Idle／Asking／Closing）；拿掉 `Request`，工具的 Quit 送 `WindowCloseRequested`；`CloseAnswer` 列舉；popup id 加上 `##tool_shell.ClosePrompt`；提示文字由 `ToolShellOptions::closeMessage` 給（不在工具的 Prepare 裡改 Resource） |
| 純粹（tool_shell）：`closeWhenRequested=false` 只有 `DescribeToolProduct` 設 | 修：plugin 的 Prepare 設 `WindowRequest::closeWhenRequested`；突變 `tools-window-closes-itself` |
| 純粹（tool_shell）：UI 相機靠 order 1000 被選中，沒寫 `ImguiCamera`；`UiCamera` 與 `UiCameraOrder` 可合併 | 修：生出來就寫 `ImguiCamera::camera`；兩個 Resource 合成一個、移出公開標頭 |
| 純粹（tool_shell）、設計 S3：`DescribeToolProduct` 靠 `worlds[0]/[1]` 的位置、`windowed` 寫死 SDL、單元清單在 C++ 與每個工具的 CMake 各一份 | 修：`ToolProduct.hpp`（`kDocumentWorld`／`kRenderWorld`、`documentBuild`／`renderBuild`、`documentBackend`／`renderBackend`）；`gyo_tool_product_units`；tool_shell 自己的測試也用它，清單一錯先在 tool_shell 失敗 |
| 設計 S2：視錐剔除和 `visibility` Module 重複；用 `RenderLayers=0` 當隱藏 | 部分修：不畫的 chunk 不再是實體（`RenderLayers` 是「哪個相機畫」，第二個相機會被連帶藏掉）；剔除留在工具，理由見上面第 2 點 |
| 設計 S1、純粹（voxel）第 1、6、12 點：工具的拖曳語意散在 `EditorWindow` 的幾個 switch、只有 GUI 冒煙碰得到；跨 System 的旗標（`TakeReplaced`）與 `frame_` | 不在 T2 做，記成 T5 的第一步：抽出與 ImGui 無關的工具控制器（照 Goxel 每個工具一個 `tool_t`，`goxel/src/tools/brush.c:253-259`），拖曳語意在 CPU 上測。T2 的完成條件不需要它；T5 要加六種工具，在那之前抽最划算。主會話或使用者可推翻、改成 T2 收 |
| 設計 N3：`EditorState` 用 `shared_ptr` | 修：`unique_ptr`（和 audio_editor 一樣） |
| 設計 N4、純粹（voxel）第 11 點：雷射也能 Ctrl＋點吸方塊；Ctrl＋點只看 `KeyCtrl` | 修：照 Goxel（`laser.c:106` 沒有 `TOOL_ALLOW_PICK_COLOR`）雷射不吸；修飾鍵和快捷鍵同一個 `Command(io)`（Ctrl 或 Cmd） |
| 設計 N5、純粹（voxel）第 9 點：兩個工具各寫一份「等待系統對話框／Stop waiting」 | 修：tool_shell 的 `DrawDialogWaiting` |
| 設計 N6、純粹（tool_shell）第 5 點：`ClosePrompt` 寫死在 update，工具要排在它前面 | 寫明在 `ToolShellPlugin.hpp` 與 `ClosePromptSystem` 的說明；不改成相對 world_imgui 的 stage（工具都用預設 stage） |
| 純粹（tool_shell）第 7 點：`DialogTags` 應屬 window Module | 不做：會加 window 的公開介面，超出第 4.2 節第 9 點（第 8 節的停止條件）；tag 只在同一個 World 的發送者之間要不撞號，放在 tool_shell 夠用 |
| 純粹（tool_shell）第 12 點：測試的全域變數、subcase 名字、`Find(1)` | 修：收成一個 `Observed`；subcase 改名；`kAtlasTexture`。測試包進 `GYO::Plugins::ToolShell`（naming 守衛 N1） |
| 純粹（tool_shell）第 10、11、13 點（只跑一次的 System 改用掛載條件、`SystemOptions` 的小函式重複五次、`Open`／`Pending` 的名字） | 名字改成 `Pending`；其他兩點不做（各一處早退與五行的小函式，抽出來不比現在清楚） |
| 設計 N1、純粹（voxel）第 4 點：「要不要整份重烘」有兩處判（`DocumentChanges.whole` 與 `RebakeChunks` 比調色盤／形狀／原點），`BakedMap` 因此多帶欄位 | 不在 T2 做，登記後續：要先確認 `RebakeChunks` 的比對是不是有 `whole` 沒涵蓋的情況（開另一張圖），確認前不刪 |
| 設計 N2：`MapPreview` 也是存檔的來源，名字只說了一半 | 不改名，登記後續（和上一列一起看；改名要動核心與測試） |
| 純粹（voxel）第 2、5、8 點：調色盤／形狀的編輯複製整份文件、`SaveEditor` 不檢查文件與預覽一致、沒用到的 API（`FillBox`、形狀編輯）與兩種越界政策 | 不在 T2 做，登記後續：調色盤與形狀的編輯少且小；一致性與 API 的整理和 T5 的工具控制器一起做 |
| 純粹（voxel）第 3 點：`Pick` 的平手特例 | 不改：照 master 的 ve-pick-tie（Tools 的照搬列），改成整數的穿面判定要另外驗證 |
| 純粹（voxel）第 7、10、11 點、設計 N7：方向編碼、常數（64 MiB、相機預設）、`error_` 當成功、平行的名字陣列、鍵位寫在程式碼 | 不在 T2 做：工具內的寫法，不影響行為；鍵位搬到資料檔時第 7.2 節 S12 的測試改比預設檔（T5 以後） |
| 純粹（voxel）第 12 點：測試名帶 W1～W7 | 不改：master 的名字（照搬列），對照 master 用 |
| 設計 N8：tool_shell 的位置 | 使用者 12-11 定：改名 `imgui_tool_window`、放 `plugins/imgui_tool_window/`（獨立 target；HANDOFF `v8-arch-gyo2-1211-imgui-tool-window`） |

### 7.7 T3：子批宣告（model_viewer；卡片判，可推翻）

2026-12-12 主會話轉來「開始 T3」（HANDOFF `v8-arch-gyo2-1212-tools-t3-start`）。基底 `origin/gyo2` `8dee674cb`（含 #490、#473）。這一節是動工前的子批宣告：主會話轉來核准才實作。**上段**：定一個新的資料格式（中間文件，第 7.7.3 節）。實作者、審查者 Opus／high；純粹 Code Review 照第 6 節的表用 Fable／high。

- **修訂 1（12-12，D1）**：使用者定 Q-T3＝D1（HANDOFF `v8-arch-gyo2-1212-t3-tools-no-catalog-d1`，gyo2 `49e8de8dc`）：工具不寫 catalog，只有 AssetBuilder（未開卡）碰 catalog；model_viewer 不做共用的登記程式；audio_editor 現有的寫 catalog 這次不動。原本的 Q-T3（A 工具側共用庫／B 放進 `asset`／C 複製）、共用登記的搬移、登記的判定與突變都拿掉。
- **修訂 2（12-12，中間文件）**：使用者定 Q-T3′（HANDOFF `v8-arch-gyo2-1212-t3-model-viewer-intermediate-doc`，gyo2 `e3cdc5c32`；原話「不讀，讓model_viewer，自己生成一個中間文檔。給AssetsBuilder自己解析成遊戲用的資料」）：model_viewer **不讀也不寫 catalog**，輸出自己的中間文件；模型、聲音由作者選檔、寫成路徑。中間文件轉成遊戲的 `gyo.anim_events`／`gyo.event_sounds` v2（id 化等）是 AssetBuilder 的事。修訂 1 的 Q-T3′（R1 只讀／R2 不讀）、M-1「寫 v2、fixture 從出貨檔複製」、M-2「檢查照遊戲的讀法」都由本修訂取代。ui_editor 走不走中間文件，T4 開工前另問。
- **修訂 3（12-12，接 shell）**：使用者定「T3 選 A，直接接 shell」（HANDOFF `v8-arch-gyo2-1212-t3-shell-a`）。#497 已合併，M-7 的前提（`shell` 還沒合併）不再成立：T3 直接接 shell 的操作表，CLI、GUI 的選單與按鈕、對話框的回答都經操作表呼叫（照 audio_editor 的 `Operations.hpp`）。M-7 改寫；第 7.7.9 節的「接 shell 操作表」那一列拿掉。估時約 +2 h，仍在 18～25 h 內，停止線 37.5 h 不變。〈後續小事〉#497 那一列的 (1) `CallCommandLine` 不受影響，觸發照舊是「#497 與 #501 都合併後」。
- **修訂 4（12-12，審查後；已核准，HANDOFF `v8-arch-gyo2-1212-t3-rev4-approved`，(a)(b)(c) 全部）**：設計審查（Opus／high）與純粹 Code Review（Fable／high）指出中間文件的規則寫得不夠細，而且有兩條是實作時改的、沒標修訂。上段的格式變更，交主會話核准後才實作 (c)。之後改到中間格式時，一律先停下、交核准，再寫程式。
  - (a) **追認**實作 commit `bdd9e824e` 改的兩條（當時應標修訂、沒標）：檔裡 `events` 是空的 clip 拒絕（原寫「整條拿掉」）；路徑規則在開檔時也查（原寫「存檔時」）。
  - (b) **開檔時和模型對不上只標出**：格式與路徑的規則，開檔時拒絕；clip 不在那個模型、事件超過 clip 長度，開檔時只標出、不拒絕（模型可能在文件之外被改短，作者要開得了才能修）；存檔時照舊拒絕。第 7.7.4 節第 4 列照改。
  - (c) **規則寫細**（第 7.7.3 節的表），讓 AssetBuilder 照表就做得出同樣的判斷：
    - `clips`、`sounds` 必填，可以是空的。
    - 路徑的每一段不可空、不可是 `.`；`..` 只能連續放在開頭；以 `/` 開頭、或第二個字元是 `:` 的算絕對路徑，拒絕。這樣一個檔只有一種寫法（工具寫出的就是這種）。解析：從文件所在的資料夾起，每個 `..` 往上一層，超過根就拒絕（原本默默忽略）。
    - `(model, clip)` 不重複：照寫出的字串比，大小寫不同算不同。
    - `seconds`、`sync_seconds` 寫 `-0` 視為 0，通過「≥ 0」，原樣寫回。
  - 不改格式、卡片自己判的修正（`OpenModel` 不選 clip、路徑統一成絕對、試聽的提前聲音、`roundtrip` 不一致時回 4 等）記在 dev_log。估時：審查後的修正約 4～5 h，算在第 5 步；牆鐘時間從核准（18:43）起算，離停止線 37.5 h 還很遠。
- ~~**路徑部分暫停，等研究卡（HANDOFF `v8-arch-gyo2-1213-tools-interaction-research`）。**~~ **已解除**（12-13，使用者選 A，下面修訂 6）。原文：（12-13，使用者定，主會話轉達）範圍：下面修訂 5 的 (E1) `ReferencePathTo`、(E2) `NativePathWithin`、E2 待定的 A／B 與 `CaseMismatch`、內容根。A／B 與 `CaseMismatch` 不再等著定，併進研究卡「工具與 Engine 的交互模式」（每個工具讀寫哪些中間文件、和 asset Module 的關係）。使用者的前提，原話：「獨立的工具沒有Engine asset 管理的能力」「專業的工具有素材管理的概念，但是我們還沒到那個程度」。已推送的 `5a431c907`（E1、E2 的第一版）、`497fc559a`（E2）、`5173ced2b`（工具改寫）、`905d10665`、`789edd6a5` 先留著、不 revert，去留等研究卡的結論；路徑相關的程式在那之前不動。
- **修訂 7（12-13，兩個工具共用的路徑換算收進 Engine IO；待主會話核對）**：使用者核准 A（原話「照建議」，HANDOFF `v8-arch-gyo2-1213-tools-path-helpers-engine-io`）。起因：修訂 6 的純淨審查第 1、2 點與 #502 的審查都指出 model_viewer 與物品編輯器的 `AbsolutePath`、`FolderOf`、讀寫引用的換算逐字重複，而且讀寫兩邊各用一套規則（文件在根時不一致，修訂 6 已用 `<文件>/..` 補過一次）。主會話的放行條件：只做「這組換算」；超出就停。
  - **Engine：IO 層新增三個公開函式**（`NativeFileSystem.hpp`，`RelativeNativePath` 旁；`RelativeNativePath` 留著，`NativeReferenceTo` 用它）：
    ```cpp
    /// The native path made absolute (OS::Files::MakeAbsolute) with its '.' and '..' removed as written
    /// (Path::RemoveDotSegments; '..' at a root stays there), '/' separated. Links are not resolved and it need
    /// not exist. InvalidPath for an empty path, a Win32 namespace prefix ("//?/", "//./"), or one the OS cannot
    /// make absolute.
    IOResult<std::string> AbsoluteNativePath(std::string_view utf8Path);

    /// The reference a document at utf8Document writes for the file at utf8Target: the path from the document's
    /// folder (RelativeNativePath), so that ResolveNativeReference(utf8Document, result) names
    /// AbsoluteNativePath(utf8Target) again. InvalidPath as RelativeNativePath (different drives or shares), and
    /// when the result would not read back as a reference (it starts with a drive: a folder named "C:" on POSIX).
    IOResult<std::string> NativeReferenceTo(std::string_view utf8Target, std::string_view utf8Document);

    /// The native path a reference in the document at utf8Document names: the document's folder joined with
    /// reference, '.' and '..' removed as written (as AbsoluteNativePath). A reference is relative on every
    /// platform: empty, or starting with '/', '\' or a drive ("C:", "c:x"), is InvalidPath; PathEscapesRoot when
    /// its '..' go above the file system's root. Whether it names a file, or content, is not judged.
    IOResult<std::string> ResolveNativeReference(std::string_view utf8Document, std::string_view reference);
    ```
    - **`Lexical` 不直接公開**：它回的是 `std::filesystem::path` 的根與名字（`RelativeNativePath` 的內部形態），IO 的公開介面一律是 UTF-8 字串；它的字串形式就是 `AbsoluteNativePath`。`Lexical` 改成在 `AbsoluteNativePath` 上切根與名字，兩者同一套規則（修訂 6 純淨審查第 2 點：工具收 `//?/`、Engine 拒，這裡一起變成拒）。
    - **文件的資料夾不另外公開**：兩個工具要資料夾，都只為了接著讀寫引用；三個函式都收文件路徑，資料夾在裡面算（`<文件>/..`），讀寫兩邊同一處。
    - **引用的「絕對」改成和平台無關**：不再用 `OS::Files::IsAbsolutePath`（`C:/x` 在 POSIX 上不算絕對、會被接到資料夾後面）。開頭是 `/`、`\`、ASCII 字母加 `:` 的，在所有平台都拒。只看開頭；中間的 `\`、`:` 照第 5.0 節由 AssetBuilder 判。
    - 錯誤碼用既有的 `InvalidPath`、`PathEscapesRoot`（走出根），不加新的。
    - 不做 `HostPath` 值型別、不補副檔名檢查（主會話：AGENTS §3）。
    - 測試（`tests/common/core/io/UserFilesTests.cpp`）：`AbsoluteNativePath`：相對輸入、`.`／`..`、根上的 `..`、空字串與命名空間前綴；`ResolveNativeReference`：下層、同層、上層，文件在根，`/x`、`\x`、`C:/x`、`c:x` 在每個平台都 `InvalidPath`，走出根 `PathEscapesRoot`，空字串；`NativeReferenceTo`：多組輸入「寫出再讀回是同一個」的性質、文件在根、Windows 不同磁碟（執行時判斷，不用 `#ifdef`）。突變加進 `io_user_files_mutations.json`（不拒磁碟代號、不拒 `\` 開頭、走出根不報、資料夾少算一層）。
  - **兩個工具：改用這組函式**。model_viewer（本卡）與物品編輯器（#502）的 `FolderOf`、讀寫引用裡的路徑運算拿掉；`AbsolutePath` 只剩把 `IOError` 換成工具自己的 `InvalidReference`（錯誤型別的邊界，不是路徑規則）。
  - **壞的引用不擋開檔**（model_viewer；物品編輯器由 #502 照同樣的做法）：
    - `ResolveReferences` 不再在第一筆壞引用就讓整份文件失敗：讀得出的欄位成為宿主路徑；讀不出的（`ResolveNativeReference` 回錯）**保留原文**，連同位置與原因交給 `Viewer`。
    - `Viewer` 把它們列在「壞的引用」（和 `MissingFiles` 並列；壞引用的模型不載入、聲音不試聽）；視窗、`info` 標出來。作者重選那一欄後，它成為宿主路徑、照常換算。
    - 存檔：沒改的壞引用照原文寫回，`roundtrip` 照樣逐字相同；`CheckModelEvents` 照舊（不查路徑寫法）。
    - 格式錯誤（JSON、欄位、`(model, clip)` 重複等）照舊讓開檔失敗：只有「引用讀不出來」放寬。
  - **測試與突變（工具）**：`ReferenceTests` 改用新函式後的行為（絕對引用的三種開頭在每個平台都算壞）；新增「有一筆壞引用的文件打得開、標出那一筆、存回去原文不變」；`DocumentTests` 不變；突變加「壞引用讓整份文件失敗」「壞引用存檔時被換算」。
  - **#502**：Engine 函式的 commit 先推、通知主會話，#502 merge 後跟著改。
  - **審查後的修正**（12-13，純淨審查與主會話從 #502 讀程式發現；範圍仍是這三個函式、簽名與錯誤碼不變；細節在 dev_log〈修訂 7 的純淨審查〉）：
    - **`\` 在任何位置都拒，每個平台都一樣**（主會話裁定 C）：上面「只看開頭；中間的 `\` 由 AssetBuilder 判」改掉。中間的 `\` 在 Windows 是分隔、在其他平台是名字的一部分，同一份文件會在兩個平台指向不同的檔，`..\..` 也會繞過走出根的判斷。`NativeReferenceTo` 不寫出含 `\` 的引用（POSIX 上名字含 `\` 的檔 → `InvalidPath`）。中間的 `:` 照舊由 AssetBuilder 判。
    - **壞引用按欄位記，不按文字**：原文和某個宿主路徑字串相同時，按文字認會誤判（作者重選同一個檔修不好；另一欄解析後同字串的好引用被當成壞的）。標記放進 `EventHistory` 的每個狀態、跟著 undo 走；作者設定過那一欄（聲音、preview mesh；模型是 `OpenModel` 選了同一個檔）就清掉，新值和原文一樣也清。
    - **壞引用另存到別處**：照原文寫之前，先從新文件讀一次；讀得出來（例：走出根的 `../..` 在更深的資料夾變成一個檔）就拒絕存檔（`InvalidReference`、不寫），讀不出來照原文寫（#502 同一條規則）。
  - **順序**：(1) Engine 三個函式＋測試＋突變，先過；(2) model_viewer 改用、壞引用不擋開檔；(3) 本機 ctest、相關突變（D184）、L1；(4) Linux 完整重跑（開跑前找主會話）；(5) 核准頁。停止條件：這三個以外要加 Engine 公開介面、或要動 `engine/core/os/Files.hpp` → 停、回報。估時 +2.5～4 h（Engine 約 1～1.5 h，工具約 1.5～2.5 h，壞引用是大頭）。
- **修訂 6（12-13，交互模式 A；取代修訂 5 的路徑部分；待主會話核對）**：使用者定「工具交互模式選 A」（HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`，gyo2 `7ec182f42`；研究卡 #511 第 7 節影響表的 #501 列、第 8 節）。共同條款寫在第 5.0 節（P15）。修訂 5 的 E1、E2、內容根、E2 的 A／B、`CaseMismatch` 全部不要；修訂 4 (a)(b) 與 (c) 的非路徑項、修訂 5 之後和路徑無關的修正（下面「留下的」）不變。主會話的放行條件：Engine 公開介面只多 `RelativeNativePath` 一個；多了就停。
  - **Engine：撤掉 E1、E2**。
    - E1 `ReferencePathTo`（`5a431c907`）：`ContentPath.hpp`／`.cpp`、`tests/common/asset/ContentPathTests.cpp` 的三個測試、`tests/common/asset/mutations.json` 的 `ar-refto-*` 三個，回到 `5a431c907^`。
    - E2 `NativePathWithin`（`497fc559a`，加 `905d10665` 那一行錯誤路徑）：`NativeFileSystem.hpp`／`.cpp`、`tests/common/core/io/UserFilesTests.cpp` 的 `NativePathWithin` 測試、`docs/architecture/plans/framework-rework/scripts/io_user_files_mutations.json`，回到 `5a431c907^`。`IsNativePathWithin` 的實作與契約照原樣。
    - 做法：從 `5a431c907^` 取回這些檔的內容，一個 commit（不 rebase、不改歷史）。取回前先確認分支上沒有別的 commit 改過它們。
  - **Engine：新增 IO 層的 `RelativeNativePath`**（公開介面新增，使用者已核准；`engine/core/io/include/engine/io/fs/NativeFileSystem.hpp`，`IsNativePathWithin` 旁）：
    ```cpp
    /// The path from baseDirectory to target, '/' separated: "../" for each name of baseDirectory that target
    /// does not share, then target's other names as written ("." when target is baseDirectory). Both are made
    /// absolute (OS::Files::MakeAbsolute) and their '.' and '..' removed as written (Path::RemoveDotSegments);
    /// links are not resolved, so that Path::RemoveDotSegments(baseDirectory + "/" + result) names target again.
    /// Names are compared with OS::Files::SamePathComponent. Neither needs to exist. InvalidPath when there is no
    /// such path (different drives or shares on Windows), for an empty path, a Win32 namespace prefix, or a path
    /// with no UTF-8 form.
    IOResult<std::string> RelativeNativePath(std::string_view utf8Target, std::string_view utf8BaseDirectory);
    ```
    - **字面、不解析連結**（卡片判）：讀回是字面（`Parent`＋`RemoveDotSegments`），AssetBuilder 的 `ResolveReferencePath` 也是字面；兩邊都字面，「寫出再讀回是同一個檔」對任何輸入都成立。`std::filesystem::relative` 先 `weakly_canonical`（解析連結）再 `lexically_relative`〔知〕：資料夾經過連結時，`/link/..` 字面讀回和 OS 解析的結果不同，來回不一致。Godot `path_to`（`core/string/ustring.cpp:4866`）、Python `os.path.relpath`、Blender `BLI_path_rel`〔知〕都是字面。
    - **名字比較用 `SamePathComponent`**：Windows 上 `C:/Assets` 和 `c:/assets/x.wav` 共用資料夾（NTFS 不分大小寫）；其他平台逐位元組。結果裡的名字照 target 寫的。
    - **算不出時回錯誤**（AGENTS §1-9）：Godot 對不同磁碟原樣回傳目標（`ustring.cpp:4891-4892`「impossible to do this」）；我們回 `InvalidPath`，寫不寫絕對路徑由呼叫的一方定。不加新的錯誤碼。
    - 不查檔在不在、不查名字是不是內容路徑（第 5.0 節：AssetBuilder 判）。
    - 測試（`tests/common/core/io/UserFilesTests.cpp`，`IsNativePathWithin` 的測試旁）：同資料夾、子資料夾、往上幾層、target 就是 base、相對路徑的輸入（以目前目錄為準）、輸入含 `.`／`..`、多個輸入的「接回去是同一個」性質；Windows：只差大小寫的資料夾算共用、不同磁碟 → `InvalidPath`；空字串、命名空間前綴 → `InvalidPath`。突變加進 `io_user_files_mutations.json`（少一層 `../`、不比到最後一段、比較改成逐位元組在 Windows 被殺、不同根沒回錯誤）。
  - **工具：拿掉內容根**：`--content`、`model.set_content_root`、`key::kContent`、`DialogPurpose::ContentRoot`、視窗的「Content root」選單與面板那一行、`Viewer::SetContentRoot`／`ContentRoot`／`File`／`ContentPath`、`ContentPathOf`、`FileOf`、`FileExists`、`ModelCache` 的根、`info`／`roundtrip` 的 `content`、`inspect` 的 `content_root`；測試的 `Content` 與「fixture 複製到內容根下三層」。
  - **工具：宿主路徑**。路徑一進來（對話框、命令列）就成為絕對、去掉 `.`／`..` 的宿主路徑（`OS::Files::MakeAbsolute`＋`IO::Path::RemoveDotSegments`），之後目前目錄變了也不影響；模型快取的鍵、`(model, clip)` 不重複的比對、「是不是同一個檔」都比這個字串（大小寫只差的在 Windows 上算兩個，和 AssetBuilder 一致）。
    - `ResolveReferences(events, documentFile)`：每個路徑欄位 `RemoveDotSegments(Parent(documentFile) + "/" + reference)`。引用是絕對路徑（`OS::Files::IsAbsolutePath`）或走到檔案系統的根之上 → `InvalidReference`（`gyo.model_events` 的引用是相對於文件的，P14 的 owner 是 model_viewer）。之後照舊在解析後的形態上 `CheckModelEvents`。
    - `ReferencesTo(events, documentFile)`：每個路徑欄位 `RelativeNativePath(field, Parent(documentFile))`；`InvalidPath` → `InvalidReference`（另存時擋下，例：不同磁碟）。
  - **留下的**（修訂 5 之後和路徑無關，或改成宿主路徑也照用）：`roundtrip` 比存檔真正寫出的文字（`ReferencesTo`）；視窗的字交給 `Shell::ArgumentsFromCommandLine`（只剩可省略的 `file`）；`WriteDocument`（存回原本的檔不重新換算）；`ResetDocument`；聲音草稿存宿主檔；`imgui_stdlib`；`CheckModelEvents` 不查路徑寫法。
  - **測試與突變**：`ReferenceTests` 改成宿主路徑（文件在任何位置；同資料夾、子資料夾、往上的引用；絕對引用、走出檔案系統根被拒；Windows 不同磁碟另存被拒）；`EditingTests` 拿掉內容根的兩個測試；`OperationsTests`、`GuiTests`、`DocumentTests`、`CliTests.cmake` 拿掉 `--content` 與內容根。`tests/model_viewer/mutations.json` 拿掉 `tools-model-root-*` 等五個內容根的突變，加「解析不接文件的資料夾」「寫出絕對路徑而不是相對」「`(model, clip)` 比原文而不是解析後」。
  - **不變**：中間文件格式 `gyo.model_events` v1、引用的文字（都在內容根下時和修訂 5 寫出的逐字相同）、FBX／WAV 的讀法、shell 操作表（少 `model.set_content_root`）、AssetBuilder 的解析。
  - **#502**：物品編輯器的分支 merge 了 `497fc559a`；修訂 6 的實作 commit 推上去後通知主會話，#502 再 merge 本分支。
  - **順序**：(1) Engine 撤 E1、E2＋加 `RelativeNativePath` 與測試、突變，先過；(2) 工具改寫；(3) 本機 ctest、相關突變（D184）、L1；(4) Linux 完整重跑（開跑前找主會話排主機）；(5) 核准頁照修訂 6 重寫。停止條件照第 8 節：`RelativeNativePath` 以外要改 Engine 公開介面 → 停、回報。估時約 +4～6 h（Engine 約 1.5～2 h，工具約 2.5～4 h）；用時動工前補進核准頁第 6 節，對照停止線 37.5 h。
- **修訂 5（12-13，路徑部分由修訂 6 取代；路徑全交 Engine；第二版，已核准，HANDOFF `v8-arch-gyo2-1213-t3-rev5-e1-e2`；使用者在 side chat 判「這裡不用所有都參考，看看那一個做法適合我們」後回「可以。」；E2 照使用者的判定改成下面的形狀）**：使用者推翻修訂 4 (c) 的**路徑部分**（HANDOFF `v8-arch-gyo2-1213-tools-use-content-path`；原話「可以就照這樣做。」）。第一版只把「寫法合不合法」交給 Engine，宿主路徑的演算法仍留在工具，被退回（使用者原話「路徑問題Engine都能處理的，tool也是用的Engine的文件載入過程為何會不一致？tool雖然是獨立的，但是基礎功能也是Engine提供的。Engine有就用呀。」）。第二版：**工具不留自己的路徑演算法**；Engine 缺的兩個函式補進 Engine（下面 (E1)(E2)，公開介面的新增，交使用者一起核准）。修訂 4 的 (a)(b) 與 (c) 的其他三項（`clips`／`sounds` 必填可空、`-0`）不變。
  - **工具只在內容路徑裡運作**：文件與它引用的檔，在工具裡都是「內容根＋內容路徑」（`engine/modules/asset/include/engine/asset/ContentPath.hpp` 的內容路徑：相對、`/` 分隔、逐位元組比）。宿主路徑只在一處進來：作者在對話框或命令列給的檔，由 (E2) 換成內容根下的內容路徑，再由 `IsRelativeContentPath` 確認。之後解析引用用 `ResolveReferencePath`、寫出引用用 (E1)、讀寫檔用 `JoinContentRoot`，比對兩個檔是不是同一個就是比內容路徑。
  - **內容根怎麼來**：照 Engine 與現有的產品——內容根**由外面明確給**，Engine 不找。遊戲以 `--content` 或執行檔的資料夾加 `GYO_GAME_ASSETS` 給（`games/object_fps_pvp/src/client_main.cpp:403-410`、`:692`、`:718`），Engine 收進 `AssetStoreOptions::contentRoot`、建 store 時轉成絕對路徑（`engine/modules/asset/include/engine/asset/AssetStore.hpp:51-53`、`src/AssetStore.cpp:288-296`）；audio_editor 命令列 `--content`、視窗用資料夾對話框選（`tools/audio_editor/src/Operations.cpp:127`、`src/Editor.cpp:130`、`:190-191`）；AssetBuilder 命令列 `--content`。model_viewer 照 audio_editor：命令列 `--content <內容根>`（`info`、`roundtrip` 開中間文件時必填；`info <模型>` 只讀一個檔、沒有引用，不需要），視窗有「選內容根」（資料夾對話框，啟動時也收 `--content`）。上一版的「往上找 `content.json`」拿掉：那是 Engine 沒有的新規則，而內容根本來就是給的。
    - 沒有內容根、或檔不在內容根下：開文件、選模型或聲音、存檔都拒絕並說明（`InvalidReference`）。只看模型預覽也要在內容根下（預覽的模型就是之後要引用的檔）。
  - **(E1) 補進 `ContentPath`：`ResolveReferencePath` 的反向**（Engine 公開介面，新增）：
    ```cpp
    // The reference a file at parentPath writes to name targetPath, both relative
    // content paths: one ".." for each folder of parentPath's that targetPath does
    // not start with (folders compared byte for byte), then the rest of
    // targetPath. It is the shortest such text, and
    // ResolveReferencePath(parentPath, result) == targetPath. Empty when either
    // path is not a relative content path.
    [[nodiscard]] std::optional<std::string> ReferencePathTo(std::string_view parentPath,
                                                             std::string_view targetPath);
    ```
    - 契約：輸入兩個內容路徑（`IsRelativeContentPath`），輸出不含 `.`、只在開頭有 `..`；往返成立：`ResolveReferencePath(p, *ReferencePathTo(p, t)) == t`；對任何 `ResolveReferencePath(p, r)` 有值的 `r`，`ReferencePathTo(p, *ResolveReferencePath(p, r))` 是同一個檔的最短寫法。純文字運算，不碰檔案系統（和 `ResolveReferencePath` 一樣）。
    - 測試（Engine 層，`tests/common/asset/ContentPathTests.cpp`）：逐列的例子（同資料夾、子資料夾、往上、根下的檔、目標是 parent 的上層資料夾名）、不是內容路徑時為空、往返性質對一組路徑全部成立。
    - 別家：Godot 把它放在核心的 `String`：`path_to`、`path_to_file`（`~/Code/GitHome/godot` `94fc09c`，`core/string/ustring.cpp:4854`、`:4866`），存檔帶 `FLAG_RELATIVE_PATHS` 時用它寫相對引用（`scene/resources/resource_format_text.cpp:1614`、`:1963`；`core/io/resource_format_binary.cpp:2248`），讀時接回（text `:1073`、binary `:1384`）。Godot 另有 `ResourceUID`：`ext_resource` 同時寫 uid 與路徑，讀時 uid 認得就用 uid 的路徑（text `:1053-1058`）；GYO 的中間文件照使用者的 Q-T3′ 只寫路徑，id 是 AssetBuilder 的事，不採用。Bevy 的 `AssetPath` 只有 `resolve`／`resolve_embed`，沒有相對化（`~/Code/GitHome/bevy` `6a911653f`，`crates/bevy_asset/src/path.rs:360-460`）。照 Godot，放在 Engine 的路徑函式旁邊，和解析成對。
  - **(E2) IO 層：`IsNativePathWithin` 的解析抽成一個函式，回傳根下的名字**（Engine 公開介面，新增；`engine/core/io/include/engine/io/fs/NativeFileSystem.hpp`）。不另開一條平行的解析：`IsNativePathWithin` 改成呼叫它、看成不成功，對外行為與既有測試、突變照舊。
    ```cpp
    /// The names of a native path within root, joined with '/' (empty for root itself): what IsNativePathWithin
    /// decides, resolved and compared the same way (the candidate's parent and the root by the OS, links before '..';
    /// the names with OS::Files::SamePathComponent; as written where the OS cannot resolve them), the names as the
    /// candidate resolves to (a host's names, not checked as anything else). PathEscapesRoot when the candidate is not
    /// within root; InvalidPath for an empty path, a namespace prefix, or a path or name with no UTF-8 form.
    IOResult<std::string> NativePathWithin(std::string_view utf8Candidate, std::string_view utf8Root);
    ```
    - 為什麼要它：`IsNativePathWithin` 只答「在不在」，工具要的是「在根下叫什麼」；自己算就又是一套宿主路徑的規則（連結、`..`、Windows 的大小寫）。同一個函式答兩件事，兩者永遠一致：`IsNativePathWithin(c, r)` ⇔ `NativePathWithin(c, r)` 成功（兩邊都不空時；空字串 `IsNativePathWithin` 照舊答 false）。不在根下用 `IOErrorCode::PathEscapesRoot`（既有的碼）回報，其他錯誤照 `IsNativePathWithin` 原本的 `InvalidPath`。結果是宿主的名字，不一定是內容路徑（可能含 `:` 等），由呼叫的一方再過 `IsRelativeContentPath`；根本身是空字串，也過不了。
    - 測試（Engine 層，`tests/common/core/io/UserFilesTests.cpp`，`IsNativePathWithin` 的測試旁）：根下的檔、根本身、根外、`..` 走出根、大小寫不同的根、和 `IsNativePathWithin` 一致、不是路徑的輸入。`IsNativePathWithin` 原有的測試不改。
    - **待使用者定 A／B 後一併實作**（12-13，主會話轉來；現在不動程式）：
      - **A／B 本身**：修訂 5 的純淨審查（第 2 點）指出，判定與存取對同一個內容根的解讀不同：判定由 OS 解析父目錄（跟隨連結），存取是 `JoinContentRoot` 照字面接。A＝內容路徑的換算改成字面（根與候選只轉絕對、字面去掉 `.`／`..`，再用 `SamePathComponent` 逐段比），另開一個函式，`IsNativePathWithin` 回到原本的實作與契約；B＝維持現在的形狀。使用者未定。A 的疑點：macOS 的對話框（SDL 取 NSOpenPanel 的 `path`，`src/dialog/cocoa/SDL_cocoadialog.m:185-193`、`:207-215`，SDL 不解析）會不會把 `/tmp`、`/var` 回成 `/private/...`，AppKit 那一層**未確認**。審查第 6 點（根下的名字沒有 UTF-8 形式時 `IsNativePathWithin` 變成 `InvalidPath`）看 A／B 怎麼定。
      - **大小寫與磁碟不同時回報錯誤**（A、B 都要做；物品編輯器的設計審查轉來）：換算出的內容路徑如果有一段名字和磁碟上實際的名字只差大小寫（大小寫不敏感的檔案系統：Windows、macOS 預設），回一個錯誤，說明「大小寫和磁碟不同，在大小寫敏感的平台會找不到」，不自動改正、不決定怎麼處理（交呼叫的一方）。例：命令列給 `Weapon.JSON`，磁碟上是 `weapon.json`，換算出來的內容路徑到 Linux 的 AssetBuilder 會找不到；對話框選的是實際檔名，不受影響。別家：Godot 開檔時比對磁碟上的實際名字，不同就警告（`drivers/windows/file_access_windows.cpp:192`、`drivers/unix/file_access_unix.cpp:112`，「will not open when exported to other case-sensitive platforms」）。
        - 錯誤碼：`IOErrorCode` 現有的碼都不是這個意思（`InvalidPath` 是寫法不對、`PathEscapesRoot` 是不在根下），暫定在「path / resolve」組新增 `CaseMismatch`。這是 Engine 公開介面的新增，和 A／B 一起交使用者核准。
        - 範圍：只比磁碟上已經有的段；最後一段還不存在（另存新檔）時不比。大小寫敏感的檔案系統上，只差大小寫的就是不同的檔，不會出現這個錯誤。
        - 測試（Engine 層，同一個檔）：大小寫不敏感的檔案系統上，最後一段、中間的資料夾各只差大小寫 → `CaseMismatch`；大小寫相同 → 成功；最後一段不存在 → 成功。大小寫敏感與否由測試當場判斷（建一個檔、用另一種大小寫查），不寫死平台。工具端：`ContentPathOf` 把它對應到 `InvalidReference`，訊息帶上原因。
  - **別家**（`a/../b` 收還是拒，第一版查的，結論不變）：Bevy 的 `AssetPath::resolve` 正規化 `.`、`..`（`crates/bevy_asset/src/path.rs:366`、`:381`、`normalize_path` `:699`；測試 `test_resolve_canonicalize` `:967`），超過根判 unapproved（`is_unapproved` `:577-592`）。Godot 引用以所在資料夾 `path_join` 後 `simplify_path()`（`scene/resources/resource_format_text.cpp:1063`、`core/io/resource_format_binary.cpp:1371`；`core/string/ustring.cpp:4164`、`:4220-4236`；測試 `tests/core/string/test_string.cpp:1879`），超過 `res://` 保留但標 FIXME（`:4218`）。**Engine 現在的 `ResolveReferencePath`（收、正規化、超過根拒）不改。**
  - **`References` 刪掉什麼、留下什麼**：刪 `CheckReference`、`NormalPath`、`ReferenceTo`、`ResolveReference`，以及 `Split`、`Append`、`Join`、`SameName`、`MadeAbsolute`——全部由 `ResolveReferencePath`、(E1)、(E2)、`JoinContentRoot`、`IsRelativeContentPath` 取代。留下的兩個，都不是路徑演算法：
    - `ResolveReferences(events, documentPath)`、`ReferencesTo(events, documentPath)`：把文件裡**每個路徑欄位**（`ForEachPath`：`preview_mesh`、`clips[].model`、`sounds.*.sound`）各交給 `ResolveReferencePath`／(E1)，錯誤加上欄位位置。哪些欄位是路徑是中間文件格式的知識，格式的 owner 是 model_viewer（P6），不能放 Engine。
    - 內容根的取得（命令列參數、資料夾對話框）：產品與工具的設定，Engine 本來就只收給定的根（`AssetStoreOptions`）。
  - **對同一個字串，判斷改變的寫法**（左：修訂 4 (c)；右：修訂 5）：
    - 拒絕 → 收：`./a.fbx`、`animations/./a.fbx`（`.` 去掉）；`animations/../a.fbx`、`../x/../a.fbx`（`..` 退一段）。
    - 收 → 拒絕：含 `:` 的（修訂 4 只把第二個字元是 `:` 的當磁碟代號，例 `sfx/a:b.wav`、`models/C:/a.fbx` 原本收）；含控制字元（0x00–0x1F）的；`..` 超過**內容根**的（修訂 4 只查到磁碟的根；例：內容根 `assets/object_fps_pvp`、文件 `weapons/x.model_events.json`，`../../outside.wav` 修訂 4 收、修訂 5 拒，和 AssetBuilder 相同）。
    - 結果是資料夾或內容根本身的（`a.fbx/..` 在內容根下第一層的文件裡解析成空）：`ResolveReferencePath` 拒絕；解析成某個資料夾的，之後當讀不了的模型標出。
    - 不變（兩邊都拒）：空字串、以 `/` 開頭、含 `\`、有空段（`a//b`、結尾 `/`）、`C:/…`。
    - 工具寫出的形式不變（開頭的 `..` 加名字，現在由 (E1) 算）。存檔拒絕的：內容根外的檔（修訂 4 時照寫）；名字含 `:`、`\`、控制字元的檔（不是內容路徑；macOS、Linux 上存在得了）。
  - **`(model, clip)` 不重複改成比解析後的內容路徑**：同一個檔現在可以有幾種寫法，比寫出的字串會漏（`a.fbx` 與 `./a.fbx`）。工具開檔解析後比內容路徑；AssetBuilder 要改成比 `ResolveReferencePath` 的結果（現在是比寫出的字串，`tools/asset_builder/src/converters/ModelEvents.cpp:232`；主會話已轉 AssetBuilder 卡）。比法照 Engine：逐位元組、大小寫不同算不同（Windows 上大小寫不同的寫法仍算兩個；〈後續〉T3-1 改成「內容路徑的大小寫」由 Engine 定，不在工具）。
  - **名字的限制只在內容根以內**：文件本身或它到內容根之間的資料夾，名字不是內容路徑（含 `:`、`\`、控制字元）時，(E2) 的結果過不了 `IsRelativeContentPath`，開檔拒絕。這種文件本來就當不了 AssetBuilder 的 `source`（`tools/asset_builder/src/Manifest.cpp` 的 `PathAt` 要求 `IsRelativeContentPath`）。內容根以上叫什麼都不影響。
  - **物品編輯器**：用同一組 Engine 函式（內容根由外面給；(E2) `NativePathWithin`＋`IsRelativeContentPath` 進來；`ResolveReferencePath` 讀；(E1) 寫；`JoinContentRoot` 開檔）。#502 合併前核准頁的 F-10（工具共用的路徑函式庫）不再需要。
  - **順序與範圍**：(E1)(E2) 和工具的改寫在同一個 PR（#501），Engine 的兩個函式與它們的測試先寫、先過。停止條件照第 8 節：(E1)(E2) 以外要改 Engine 的公開介面 → 停、回報。估時約 +5～7 h（Engine 兩個函式與測試約 2 h；工具改成內容路徑、視窗的內容根、測試與 fixture 改放在內容根下約 3～5 h），仍在停止線 37.5 h 內。
  - 測試與 fixture：開檔、存檔的測試在工作資料夾放一個內容根；`nailer_v2.model_events.json`（引用 `../../../audio/…`）放在內容根下三層再開；CLI 測試加 `--content`。只解析文字的測試不受影響。
  - 第 7.7.3 節的表與「路徑的寫法」、第 7.7.4 節的兩列照改。中間文件的 `version` 不升：修訂 4 (c) 的路徑規則還沒有出貨的文件（#501、AssetBuilder 都未合併）。

#### 7.7.1 前提事實（照 `origin/gyo2` 與 `origin/master` 的原始碼查過）

1. **遊戲讀的兩個格式（AssetBuilder 的輸出，不是 model_viewer 的）**：`gyo.anim_events` v2 由 `games/object_fps_pvp/src/client/ClientWorld.cpp:3924-3925`、`:4026-4054` 讀，`gyo.event_sounds` v2 由 `:4055-4079` 與 `games/object_fps_pvp/src/present/SoundCues.cpp:130-151`（`ParseEventSound`）讀。逐欄：
   - `gyo.anim_events` v2：`clips` 是陣列，每條 `{model_asset_id, clip, events:[{seconds, event}]}`；遊戲把 `seconds` 讀成 float（`:4051`），只認 `magazine_in`（`:4050`）。
   - `gyo.event_sounds` v2：`events` 是物件，每個事件 `{sound_asset_id, sync_seconds（可省略、≥ 0）, gain（[0, 4]）, group（必填、非空）}`（`SoundCues.cpp:141-145`）；最上層的 `animation_events_asset_id` 遊戲不讀。事件名不必是動畫事件（出貨的檔有 `shoot`，`ClientWorld.cpp:4078`）。
   - 出貨的例子：`assets/object_fps_pvp/weapons/{nailer_v2,patchwood_ak}/viewmodel/viewmodel.{anim_events,event_sounds}.json`；一個武器一組，`anim_events` 的 clip 指只有骨架的動畫模型（catalog 條目帶 `settings: {"meshes": false, "textures": false}`，`asset_catalog.json:160-164`）。
   - master 寫的是 v1（`M:engine/model/include/engine/model/AnimationEvents.hpp:19`），也和遊戲不符。
2. **遊戲把動畫與網格分成兩個模型**（上一點的例子）：master 的 viewer 只播模型自己的 clip，用 gyo2 的資料只會看到骨架。Engine 已有 `Model::BindByName`＋`Retarget`（`engine/modules/model/include/engine/model/Retarget.hpp:65`、`:96`），不必改 Engine 就能把 clip 套到網格模型上。
3. **模型照路徑讀**：`FbxLoader::Load` 收檔案的位元組與 `settings`（`FbxLoader.hpp:86-91`）；不經 catalog 時用預設的 `settings`（整份讀），只看 clip 與骨架也夠。
4. **預覽**：`Mesh3d.model` 帶自己持有的 `ModelData`、實體掛 `SkinPose`（`engine/modules/render/include/engine/render/Drawables.hpp:456-480`、`:607-610`），mesh_render 在 CPU 蒙皮（`engine/modules/mesh_render/src/MeshRenderModule.cpp:151-158`）。預覽照 T2：相機畫進 render target、`ImGui::Image`。Engine 沒有線段圖元，骨架用工具自己建的細方塊網格畫。
5. **時間**：Model API 是 float 秒（`Animation.hpp:44`、`:92`）；`Model::CrossedEvents` 的區間是 `[from, to)`，master 是 `(previous, current]`（`M:engine/model/include/engine/model/Animation.hpp:67-69`）。用 Engine 的，偏離寫進測試的理由。
6. **試聽**：audio_editor 的 `PreviewPlayer` 一次只放一個聲音（`tools/audio_editor/src/PreviewPlayer.cpp:14-21`），model_viewer 要照時間排多個；照它的做法用 `Submitter::Play`／`Stop`（`engine/modules/audio/include/engine/audio/Mixer.hpp:159-171`），聲音用 `WavLoader`（48 kHz PCM16）。Engine 的增益上限是 `kMaxGain`＝8（`engine/modules/audio/include/engine/audio/AudioFormat.hpp:14`），超出是程式的誤用（`Mixer.hpp:156`）。
7. **T3 不碰 audio_editor**：D1 之後沒有共用登記；登記程式（`tools/audio_editor/include/audio_editor/Registration.hpp:36-49`）留在原處。
8. **shell 卡 #497**：`engine/modules/shell` 還在 draft PR，第 5、6 步改 `tools/audio_editor`（`Editor`、`Main.cpp`、`Operations`、CMake）、`tools/voxel_map_editor`、`tests/common`。

#### 7.7.2 卡片判（可推翻）

| # | 判了什麼 | 根據 |
|---|---|---|
| M-1 | **寫中間文件 `gyo.model_events`**（第 7.7.3 節），一份文件放一組動畫事件與事件聲音；不寫 v2、不寫 master 的 v1。fixture 是工具自己的中間文件（手寫，含把 nailer_v2 出貨資料改寫成中間文件的一份，給 AssetBuilder 當對照例） | 使用者 12-12 Q-T3′；前提 1 |
| M-2 | **檢查分兩邊**（第 7.7.4 節的表）：中間文件只查「文件本身有意義、工具用得了」的；遊戲的值域與規則、路徑換 id 留給 AssetBuilder | 使用者 12-12 Q-T3′；記憶 engine-not-tool-duties |
| M-3 | `group` 不驗證是不是遊戲 `audio/sfx.json` 裡的 group（遊戲的設定，AGENTS §1.7）。介面上給同一份文件裡已用過的 group 當候選，可自由輸入 | 前提 1 |
| M-4 | **不讀也不寫 catalog、`content.json`**：模型、聲音、網格模型都用檔案對話框選檔（T0-g）；CLI 收檔案路徑 | 使用者 12-12 D1、Q-T3′ |
| M-5 | 預覽：開一個模型看它的 clip（同 master）；**另外可選一個「顯示用的網格模型」**（照路徑開），用 `BindByName`＋`Retarget` 把選中的 clip 套上去。骨架開關畫細方塊 | 前提 2、4；主會話 12-12「M-5 不變，只是改成照路徑開檔」 |
| M-6 | 時間用 Engine 的 float 與 `Model::CrossedEvents`；事件的秒數在文件裡照編輯的 double 寫（最短表示），不捨入到幀 | 前提 5；突變 `tools-model-time-rounded` |
| M-7 | **T3 直接接 shell 的操作表**（修訂 3）：`model.*` 操作（`model.info`、`model.roundtrip` 給 CLI；開檔、存檔、選 clip、事件與聲音的編輯、undo／redo、`model.inspect` 給 GUI 與測試），GUI 與 CLI 都經表呼叫 `Viewer`。播放（播放、暫停、跳轉、速度、循環）不是操作：它的結果是看到聽到的，不是文件（同 audio_editor 的試聽）。拖曳中的標記只畫在滑鼠處，放開時呼叫一次 `model.move_event`（一次拖曳一步 undo）。原判「不接、列待開卡」由修訂 3 取代 | 使用者 12-12「T3 選 A，直接接 shell」（`v8-arch-gyo2-1212-t3-shell-a`）；#497 已合併 |
| M-8 | `cli` 變體的 `window` 照 T2 回 2（master 是 3）；`measure-preview` 不帶；CLI `models` 不帶（要掃內容根） | 第 7.6 節第 6 點；第 5.3 節；M-4 |
| M-9 | **試聽的時間照遊戲現在的公式**（`ClientWorld.cpp:1217` 的 `eventAt`＋`SoundCues.cpp:160-166` 的 `StartOf`），`sync_seconds` 的意思和 v2 相同，這樣預覽聽到的就是進遊戲後的樣子。公式由工具持有；遊戲改公式時預覽會不同，但不影響資料（對應表把欄位原樣交給 AssetBuilder） | 前提 1、6 |

#### 7.7.3 中間文件 `gyo.model_events`（提案；新格式，上段）

**一份文件＝一組動畫事件＋它們的聲音**（例：一把武器的 viewmodel）。遊戲拆成兩份（`anim_events`、`event_sounds`），中間文件合成一份：作者在同一個畫面編事件與聲音，一次存；拆成兩份是 AssetBuilder 照對應表做。副檔名 `.model_events.json`，UTF-8，存檔照 T1／T2 的原子替換。下例是 nailer_v2 出貨資料改寫成中間文件、放在 `weapons/nailer_v2/viewmodel/` 時的樣子（路徑照 `asset_catalog.json:98`、`:100`、`:159`、`:162`）。

```json
{
  "schema": "gyo.model_events",
  "version": 1,
  "preview_mesh": "models/Nailer_FPS.fbx",
  "clips": [
    {
      "model": "animations/Nailer_FPS_Reload.fbx",
      "clip": "Armature|Reload",
      "events": [
        { "seconds": 1.8870078722635908, "event": "magazine_in" }
      ]
    }
  ],
  "sounds": {
    "magazine_in": { "sound": "../../../audio/gun_reload.wav", "sync_seconds": 0.33, "gain": 0.8, "group": "effects" },
    "shoot": { "sound": "../../../audio/gun_shoot.wav", "gain": 1.0, "group": "effects" }
  }
}
```

| 欄位 | 型別與規則（中間文件自己的） | 對應遊戲 v2（AssetBuilder 做） |
|---|---|---|
| `schema`、`version` | `"gyo.model_events"`、整數 1；別的拒絕 | 輸出 `gyo.anim_events` v2 與 `gyo.event_sounds` v2 各一份 |
| `preview_mesh` | 可省略；路徑（規則同下）。只給預覽用（M-5） | **不對應**，AssetBuilder 忽略 |
| `clips[]` | 陣列，必填，可空；同一組 `(model, clip)` 只出現一次：`model` 比解析後的內容路徑（`ResolveReferencePath` 的結果，逐位元組，大小寫不同算不同；修訂 5），`clip` 比字串 | `anim_events.clips[]`，順序照原樣 |
| `clips[].model` | 路徑，必填 | 路徑 → catalog 的模型 id（`model_asset_id`）；登記或查既有條目、`settings`（只有骨架的動畫模型要 `meshes: false`）由 AssetBuilder 決定 |
| `clips[].clip` | 字串，非空 | `clip` 原樣 |
| `clips[].events[]` | 陣列，不可空；`seconds` 有限、≥ 0（`-0` 視為 0、原樣寫回；修訂 4）；`event` 非空字串；照 `seconds` 排（同秒保持編輯的順序）。編輯時 clip 的最後一個事件刪掉，整條 clip 就拿掉，所以檔裡 `events` 是空的 clip 拒絕 | `events[]` 原樣；`seconds` 照 double 寫（遊戲讀成 float） |
| `sounds` | 物件，必填，可空；鍵是事件名（非空）；不要求鍵在 `clips` 的事件裡（遊戲也不要求，前提 1 的 `shoot`） | `event_sounds.events`，鍵原樣 |
| `sounds.*.sound` | 路徑，必填 | 路徑 → catalog 的聲音 id（`sound_asset_id`）；檔要是遊戲的聲音格式由 AssetBuilder 查 |
| `sounds.*.sync_seconds` | 可省略；有限、≥ 0（`-0` 同 `seconds`） | 原樣；省略就省略 |
| `sounds.*.gain` | 必填；有限、在 [0, 8]（Engine 的 `kMaxGain`，試聽要用，前提 6） | 原樣；遊戲的 [0, 4] 由 AssetBuilder 查 |
| `sounds.*.group` | 可省略；有寫就是非空字串 | 原樣；遊戲要求必填，省略時由 AssetBuilder 拒絕或補（AssetBuilder 的決定） |
| （無） | — | `event_sounds.animation_events_asset_id`、兩份輸出的 id 與路徑：AssetBuilder 產生 |

- **路徑的寫法**（修訂 5）：引用是相對於這份文件的內容路徑，由 Engine 的 `GYO::Engine::Asset::ResolveReferencePath`（`engine/modules/asset/include/engine/asset/ContentPath.hpp`）解析與判斷，`parentPath` 是文件在內容根下的內容路徑（內容根由命令列 `--content` 或視窗給，和 AssetBuilder 的 `--content` 是同一個資料夾）：分隔符 `/`；不可空、不可以 `/` 開頭、不可有空段；不可含 `\`、`:`、控制字元；`.` 去掉、`..` 退一段，超過內容根拒絕。寫出時用 Engine 的 `ReferencePathTo`（修訂 5 新增，`ResolveReferencePath` 的反向），得到最短的寫法（開頭的 `..` 加名字）；讀的時候其他寫法也收。工具與 AssetBuilder 都呼叫這兩個函式，不各寫一份。作者選的檔不在內容根下、或名字不是內容路徑時寫不成引用 → 拒絕並說明。這樣整個內容根搬家或換電腦都還能開。
- **引用的檔不在**：照樣開文件，在介面標出哪幾個找不到（模型、聲音、網格模型），可以重選；存檔不因此拒絕（檔可能還沒放好）。找不到是 AssetBuilder 拒絕的理由。
- **不認得的欄位**：拒絕（版本 1 只有上表的欄位；要加欄位就升版本）。
- **排版**（12-12 實作）：存檔用 `Json::Writer` 縮排 2、每個物件與陣列都展開（`tests/model_viewer/fixtures/nailer_v2.model_events.json` 是同一份資料的實際排版）；上例為了短，把事件與聲音壓成一行。讀的一方不依賴排版；「逐位元組寫回」只對照這個工具寫出的排版。
- **放在哪裡**（回應物品編輯器 #502 的 F-9，12-12）：**model_viewer 不定位置**——文件存在作者在對話框選的地方，路徑都相對於文件，放哪都開得了；工具不掃資料夾、不認得 `assets/`。repo 裡的慣例位置是 AssetBuilder 的輸入規則（它要從哪裡找中間文件），**由 AssetBuilder 開卡時在它的宣告裡定、交使用者核准**（和 #502 的 `.item_db.json` 一起定）。T3 本身不需要這個決定：T3 不在 `assets/` 寫任何檔，nailer_v2 的改寫例只放在 `tests/model_viewer/fixtures/`。卡片的建議（給 AssetBuilder 開卡時參考）：放在它要產生的遊戲資料旁邊（例 `assets/object_fps_pvp/weapons/nailer_v2/viewmodel/viewmodel.model_events.json`），引用的 FBX 與 wav 本來就在那附近、相對路徑短；打包只部署 catalog 列出的檔（`build/assemble_runtime.py:86-111`），沒登記的中間文件不會進包。另一個做法是另開一棵來源樹（例 `assets-src/<遊戲>/`），來源與產物分開，代價是引用要跨樹（`../../..`）。
  - **已定（12-12）**：AssetBuilder 的 Q-AB-2 使用者選 A（HANDOFF `v8-arch-gyo2-1212-approve-508-ab-core-start`）：中間文件放在它產生的遊戲資料旁，即 `assets/<遊戲>/` 之下；部署時由組裝排除。這是 AssetBuilder 的輸入規則；model_viewer 本身仍不限定存放位置（存在作者選的地方，路徑相對於文件）。
- **格式的 owner 是 model_viewer**（P6）：AssetBuilder 是讀者。版本與對應表以本節為準；AssetBuilder 開卡時從這裡抄去它的宣告，之後改中間格式的卡同一變更更新對應表。

#### 7.7.4 檢查的分工（M-2）

| 檢查 | 中間文件（model_viewer，開檔與存檔時） | AssetBuilder |
|---|---|---|
| `schema`、`version`、型別、不認得的欄位 | ✔ | 讀中間文件時同樣查 |
| 秒數、`sync_seconds` 有限且 ≥ 0；`gain` 有限且在 [0, 8] | ✔（試聽與時間軸要用） | — |
| 事件名、clip 名非空；同 clip 內照秒數排；`(model, clip)` 不重複（`model` 比解析後的路徑，修訂 5） | ✔ | `(model, clip)` 不重複：比 `ResolveReferencePath` 的結果（修訂 5） |
| 事件在 clip 長度內、clip 存在於那個模型 | 開檔時只標出；存檔時拒絕（模型開得了時；開不了就標出、不拒絕；修訂 4 (b)） | ✔（建置時模型一定要開得了） |
| 路徑的寫法與解析（`ResolveReferencePath`、`ReferencePathTo`，`parentPath`＝文件在內容根下的內容路徑） | ✔（開檔時解析、存檔時寫出；內容根由 `--content` 或視窗給；修訂 5） | ✔（同一個函式、同一個 `parentPath`；內容根＝`--content`） |
| 引用的檔存在 | 只標出，不拒絕 | ✔ 拒絕 |
| `gain` 在 [0, 4]、`group` 必填 | — | ✔（遊戲的規則） |
| `group` 是不是遊戲 `sfx.json` 的 group | — | 由 AssetBuilder 的宣告決定（M-3） |
| 路徑換成 catalog id、模型的 `settings`、聲音檔的格式 | — | ✔ |
| 事件名長度與字元集（master 有、遊戲不查） | — | 由 AssetBuilder 的宣告決定 |

#### 7.7.5 master 測試的分類（第 7.2 節的表，T3 份；設計審查的輸入）

master 出處：`M:tests/model_viewer/`。doctest 33 個（Core 14、EventEditing 6、Playback 5、EventSounds 8），CLI 1 個 ctest（16 次 `check()`＋2 個檔案判定），GPU smoke 1、依賴守衛 1、守衛的 selftest 1、h7_scan 1。

| master 的測試 | 分類 | 理由／gyo2 的做法 |
|---|---|---|
| Core：寫出的事件讀回相同、逐欄相等、手寫檔逐位元組寫回、-0.0 保留／非有限值拒絕 | 改判定 | 格式改成中間文件（M-1）；拒絕照第 7.7.4 節的左欄 |
| Core：Engine 決定拒絕什麼、路徑指到出錯的值 | 改判定 | 規則由工具判；錯誤的位置寫成 `clips[0].events[0].seconds` |
| Core：編輯保持順序、clip 失去最後一個事件就刪掉；只寫開著的檔、檔被別人改過拒絕；只改那一個事件 | 照搬 | `FileStamp`／`ProbeFileStamp`（`engine/core/io/include/engine/io/helpers/UserFiles.hpp:11-25`） |
| Core：catalog 寫不了時新檔留著不登記；新事件檔登記成 text | 不帶 | M-4（D1） |
| Core：新事件檔寫出、拒絕的不寫 | 改判定 | 中間文件；加「存檔只寫這一個檔」 |
| Core：拒絕別的模型的事件、綁不上的事件 | 改判定 | 每條 clip 各指一個模型路徑；「綁得上」用 `ModelData::FindClip` 與 `duration` 判；模型開不了時標出、不拒絕（第 7.7.3 節） |
| Core：`DescribeModel`；ufbx 讀 fixture | 照搬 | 資料改讀 `ModelData`；「1 tracks」在 gyo2 的 bake 下的數目實作時確認，不同就照實改判定並寫理由 |
| Core：掛載的內容列出模型與指名它的事件檔 | 不帶 | 不掃內容根（M-4、M-8） |
| EventEditing E1～E4（移動重排、undo／redo、同一時間不算一步、復原名字、拖曳夾在兩端、越過時亮一次） | 照搬 | E1、E3 的「Engine 接受／拒絕」改成工具的檢查；E4 改呼叫 `Model::CrossedEvents`（前提 5；這個測試的端點沒有落在事件上，判定值不變） |
| Playback V1、V3（取樣、速度、loop／clamp／pause、沒有 clip 時是靜止姿勢、開檔失敗不留舊模型） | 照搬 | `SampleClip`＋`ComputeModelSpace`、`RestPose`；測試直接給模型檔 |
| EventSounds S1：開了不改就存逐位元組相同；拒絕的規則；檔被改過 | 改判定 | 聲音併進同一份文件；規則照第 7.7.4 節；`ChangedOnDisk` 照搬 |
| EventSounds S2：聲音開始時間逐位元等於公式 | 改判定 | 照遊戲的公式（M-9），測試把遊戲的公式寫成期望值 |
| EventSounds S3、S2 的 loop／停止與重送／提前與延遲 | 照搬 | 純邏輯 |
| EventSounds：新事件聲音檔只在通過檢查時寫出並登記 | 改判定 | 併進同一份文件；只在通過檢查時寫出，不登記 |
| PreviewSmoke（離屏畫出、讀回、換尺寸） | 不帶 | 離屏讀回不帶（P5，第 12 節）；「沒有模型時只有背景」「只有骨架時畫骨頭」改寫進新的 GUI smoke（render target、`Mesh3d` 的數目、`SkinPose`） |
| CLI：`help`、用法錯（沒有命令、未知命令、缺必填、重複選項、多餘參數）、`info`、`roundtrip`、輸入沒被寫 | 照搬 | `info --model <檔>`、`roundtrip --events <檔>` 收路徑；結束碼同 master 與 audio_editor（0／2／3／4） |
| CLI：`models` | 不帶 | M-8 |
| CLI：`info` 的事件數、拒絕理由；`roundtrip` 逐位元組；`roundtrip_late` 回 4 且檔不變 | 改判定 | 中間文件；拒絕理由由工具給 |
| 依賴守衛、它的 selftest、`h7-hosts.json`／h7_scan | 不帶 | 同第 7.3、7.6 節：依賴由 `project.json` 與建置的登記決定；AGENTS §3 不加防誤用的守衛 |
| `fixtures/animated_triangle.fbx` | 照搬 | 另加手寫的中間文件 fixture（M-1） |

#### 7.7.6 判定與突變

- 第 7.2 節 T3 的判定改成：中間文件讀→寫→讀一致、手寫的檔逐位元組寫回。
- 新增的判定：路徑寫成相對、用 `/`，搬整個資料夾後照樣開；引用的檔不在時照樣開並標出；網格模型套 clip（M-5：綁定的節點取樣後等於來源 clip 在同名節點的姿勢）；存檔只寫那一個檔（catalog、`content.json` 與別的檔位元組不變）；試聽的排程等於遊戲的公式（M-9）；GUI smoke（不開視窗跑 N 輪，預覽相機的 pass 有 `Mesh3d`、ImGui 相機收到 `Pass2D`）。
- 突變（D184）：`tools-model-doc-version`（原 `tools-model-events-version`，改成中間文件的版本）、`tools-model-time-rounded`（第 7.2 節）；另加 `tools-model-events-unsorted-kept`、`tools-model-gain-range`（[0, 8]）、`tools-model-unknown-field-kept`、`tools-model-path-absolute`、`tools-model-path-backslash`、`tools-model-missing-file-refused`、`tools-model-sound-start`、`tools-model-crossed-edge`、`tools-model-retarget-unbound`、`tools-model-save-stale-accepted`。修訂 1 拿掉 `tools-model-registration-refuses-update`；修訂 2 拿掉 `tools-model-group-optional`（`group` 在中間文件可省略）。audio_editor 的檔不動，它的突變不重跑。

#### 7.7.7 估時、步驟、停止條件

```text
T3 model_viewer
├─ 第 1 步  high｜核心：中間文件（讀寫、檢查、路徑）、模型照路徑開、EventDocument／History、Playback、FileAccess   6.5 h
├─ 第 2 步  high｜事件聲音：併進同一份文件、排程公式、SoundPlayback、試聽                                      3 h
├─ 第 3 步  high｜shell 操作表（修訂 3）、CLI（info／roundtrip）與 CliTests、project.json、tools.csv、checks.json、README   4.5 h
├─ 第 4 步  high｜GUI：imgui_tool_window、選檔與「找不到」的標示、預覽（render target、Mesh3d＋SkinPose、骨架、網格模型）、時間軸、事件、聲音面板  7.5 h
└─ 第 5 步  high｜突變、設計審查、純粹 Code Review（Fable）、修正、L1 三平台、dev_log                         4 h
```

- **估時 18～25 h**（原 14～20 h；子批宣告第一版 20～28 h；修訂 1 改 18～25 h）。修訂 2 重算：少了 v2 的對齊與內容根、`models`（約 −2 h），多了中間格式的設計與路徑規則、每個引用的選檔與「找不到」的標示（約 +2 h），合計不變。這是修訂，隨子批宣告一起核准。修訂 3：第 3 步多接 shell 操作表約 +2 h，仍在 18～25 h 內（主會話轉來的核准）。
- **停止條件**（第 8 節之外）：超過 37.5 h（25 h 的 1.5 倍）；要改 Engine 的公開介面（`model`、`asset`、`render`、`audio`）才做得到 M-5 或試聽；中間文件的欄位不夠表達出貨的資料（nailer_v2、patchwood_ak 改寫成中間文件時缺東西）→ 停、回報；要動 `plugins/imgui_tool_window` 的公開介面（先回報主會話）。

#### 7.7.8 〈後續小事〉catalog 工具那一列

這次不做（D1）：主會話已改寫那一列（gyo2 `49e8de8dc`）。T3 不讀也不寫 catalog、不做共用登記、不動 audio_editor 的登記；那些排在 AssetBuilder 開卡時。

**和 #497、#502 的重疊（`gh pr view` 的檔案清單，12-12）**：T3 不改 `tools/audio_editor`、`tools/voxel_map_editor`、`tests/common`、`engine/modules/shell`；`plugins/imgui_tool_window` 只連、不改——**和 #497 沒有同一個檔**，不需要排先後。T3 會改的共用檔只有 `config/tools.csv`（加 model_viewer 一列）：#502 也加一列，後合併的那邊 merge `gyo2` 時解一行衝突。#502 也改本檔第 3 節的 P6 列，T3 不改那一列。

#### 7.7.9 待開卡清單

照批次表〈後續的觸發與開卡〉第 1 項（2026-12-12 起）：T3 留給另一張卡的項目列在這裡，核准時由主會話寫進 `feature-lines.zh-Hant.md` 的「待開卡」。

目前沒有項目。原本的「model_viewer 接 shell 的操作表」由修訂 3 在 T3 裡做掉，拿掉（`v8-arch-gyo2-1212-t3-shell-a`）。

其他留到後面的事不另開卡：AssetBuilder 已在 feature-lines 第 7 節「待開卡」（不重列）；它開卡時要帶第 7.7.3 節的對應表與第 7.7.4 節的右欄——這件請主會話在那一行補上「brief 帶 #501 第 7.7.3、7.7.4 節」。ui_editor 是 T4（第 5.4 節，已排）。

### 7.8 T4：子批宣告（ui_editor；卡片判，可推翻）

2026-12-16 主會話轉來「開始 T4」（使用者 12-16「開計劃中的卡」；T4 是 `feature-lines.zh-Hant.md` 工具線「排隊（已核准，依序）」第一項）。基底 `origin/gyo2` `01d5cc51d`（含 T3 #501、物品編輯器 #502、AssetBuilder AB-bake #515）。這一節是動工前的子批宣告：**主會話轉來核准才實作**；宣告階段只讀碼、寫文件（主會話 12-16：本機很忙）。

**上段**（當這一批的上段條件，第 7.8.10 節列出要核准的項目）：新的資料格式（中間文件 `gyo.ui_source`，第 7.8.3 節）；`plugins/imgui_tool_window` 的公開介面（未存提問，第 7.8.6 節）；Engine 的 `asset`、`world_asset` 的公開介面（Q-T4-2＝A，12-16 核准）。實作者、審查者 Opus／high；純粹 Code Review：工具部分 Opus／high（主會話 12-16：工具用 Opus，Fable 只給機制級）；Engine 那一段（`asset`、`world_asset`）算機制級，Fable／high（主會話 12-16）。

**依據**：本文件第 5.0 節（交互模式 A）、第 5.4 節（功能表）；HANDOFF `v8-arch-gyo2-1212-t3-tools-no-catalog-d1`（「未涵蓋：ui_editor『讀 catalog』算不算碰（T4 開工前問）」）、`-1212-t3-model-viewer-intermediate-doc`、`-1212-502-item-editor-intermediate-doc`、`-required-fix-bl5-preview`（preview 要不要搬出 Engine）；批次表〈後續小事〉（第 7.8.8 節逐列判）。master 的盤點用 `origin/master` `3b411e218`；gyo2 的出處照 `01d5cc51d`。

#### 7.8.1 前提事實（照原始碼查過）

1. **gyo2 的 UI 文件**：`gyo.ui`，寫出 v6、讀 v1 起（`engine/modules/ui/include/engine/ui/UiDocument.hpp:21`、`:26-27`；第 3.3 節那一列寫的「v1～2」已過時，這次改）。`UiDocumentCodec` 有 `Parse`、`Validate`、`Serialize`（`UiDocumentCodec.hpp:17-23`）；`Serialize` 先驗再用 `Json::Writer` 寫（`src/UiSerialization.cpp:546-562`），讀→寫是不動點（`tests/common/ui/UiContractTests.cpp:48-63`）。頂層欄位只有 9 個、不認得的拒絕（`UiDocumentCodec.cpp:828-831`）。
2. **UI 文件引用別的素材只有兩處，都是字串**：`fonts` 的值（別名→字型）與 `image` 元素的 `texture_asset`（`UiDocument.hpp:207`、`:260`）。codec 把它們當普通字串讀（`UiDocumentCodec.cpp:593`、`:858-863`），不查是不是 asset id；轉成 id 的是 loader（`src/UiDocumentLoader.cpp:15-25`、`:48-54`）。沒有引用別的 UI 文件的欄位。
3. **`ComposePreview`、`EvaluatePreviewLayout`（第 5.4 節「要判的事」的對象）已不存在**：ui-node-entities B3（`59ba293e1`「UiRuntime を退場させる」）拿掉了；版面改在 World 裡、對元素 entity 做（`LayoutUiNodes`，`UiNode.hpp:89-106`）。只剩兩處過時的註解（`UiDocument.hpp:71`、`tests/common/ui/UiLayoutGolden.hpp:12`）。留下的是格式欄位 `UiBindingDeclaration::preview`（`std::optional`，`UiDocument.hpp:67-74`；出貨的 5 份 UI 共 35 處）與 `PreviewBindings(document)`（`UiLayout.hpp:56`、`src/UiLayout.cpp:741-747`，7 行，只有測試在用）。
4. **作者持有的文件可以直接畫**：`UiRoot::document` 可以是作者持有的 `shared_ptr<const UiDocument>`，註解寫明給「a tool's, a test's」（`UiRoot.hpp:33-35`）；binding 值由作者放進 `UiBindings`（`UiRoot.hpp:56-79`）。字型：作者自己呼叫 `UiText::AddFont`（`WorldUiModule.cpp:486-488`；先例 `world_performance_overlay/src/WorldPerformanceOverlayModule.cpp:176-187`）。
5. **圖片沒有作者的路**：world_ui 不分文件來源，一律用 `AssetRequests::Load<ImageData>(AssetId(texture_asset))` 向 AssetStore 要圖（`WorldUiModule.cpp:504-511`），`UiRootState::textures` 只收 `Handle`（`UiRoot.hpp:100`）；`AssetStore` 沒有放入記憶體裡的值的 API；`world_asset` 只收 `contentRoot`（空＝每個請求都是 UnknownId，`WorldAssetModule.hpp:45-48`）。render 自己的 `ImageRef` 有 `shared_ptr<const ImageData>` 這一支（`render/Drawables.hpp:47`），ui_render 沒走。**出貨的遊戲 UI 沒有用到圖片**（`assets/object_fps_pvp/ui/pvp_*.json` 沒有 `texture_asset`）；契約測試有（`tests/common/ui/contract/golden_v1.json:66`）。
6. **畫到 render target**：相機的 `CameraTarget` 非 0 時就是 `RenderTargets` 的 target（`camera/Camera.hpp:53-64`、`render/RenderTargets.hpp:43-66`）；ui_render 畫到相機的 Overlay phase 的 target（`ui_render/src/UiRenderModule.cpp:213-216`）；world_ui 預設只挑 target 0 的相機（`WorldUiModule.cpp:243-246`），所以要明設 `UiRoot::camera`。`Camera2d` 畫到 render target、ImGui 取樣它，有測試（`plugins/imgui_render/tests/ImguiTests.cpp:290-302`、`:866-895`）。**「world_ui＋ui_render 畫到 render target 再 `ImGui::Image`」沒有現成的例子，未確認能直接跑通**（第 7.8.9 節第 1 步先驗）。工具 Product 的預設 unit 不含 world_ui、ui_render、world_picking（`plugins/imgui_tool_window/ToolProductUnits.cmake:6-14`）。
7. **預覽的指標**：picking 有 Bevy 的 `PointerInput`，可用 `PointerId::Kind::Custom` 在指定的 target 上送位置（`engine/modules/picking/include/engine/picking/Pointer.hpp:18-21`、`:31-34`、`:50-59`）。Bevy 的 `examples/ui/render_ui_to_texture.rs:20`、`:142`、`:193-222` 就是這樣讓畫進貼圖的 UI 收指標。鍵盤與輸入法（文字框）在 render target 上的位置怎麼換算，**未確認**。
8. **json Module 沒有可變 DOM**（`engine/modules/json/include/engine/json/Document.hpp` 只有唯讀 view）；有 `WriteValue(Writer&, Value)`：把讀進來的值照文件順序寫出、數字照原文（`Writer.hpp:144-146`）。三個已移植的工具（audio_editor、model_viewer、item_editor）都是「結構＋`Writer`」（`tools/model_viewer/src/ModelEvents.cpp:120-140`、`tools/item_editor/src/ItemDocument.cpp:76`、`tools/audio_editor/src/ProjectFile.cpp:52`）。
9. **master 的 ui_editor**（`M:tools/ui_editor`，原始碼約 6260 行、測試約 1700 行）：
   - 編輯模型是一棵可變的 nlohmann JSON（`M:tools/ui_editor/include/gyo/ui_editor/DocumentSession.hpp:68`），面板直接改，復原存整份文件的字串快照、上限 256（`M:src/UndoStack.cpp:9-10`、`:108-130`）。
   - **唯讀讀 catalog**（`M:framework/include/gyo/framework/ReadOnlyAssetCatalog.hpp:23-51`），用在三處：驗證 `fonts`／`texture_asset` 的 id 存在且型別對（`M:src/UiDocumentBridge.cpp:29-61`、`:137-177`）、asset id 選擇器（`M:src/EditorAppDialogs.cpp:252-294`）、預覽載入圖與字型（`M:src/AssetPreviewContext.cpp:177-243`）。不寫 catalog；拒絕存進資產根（`M:src/DocumentSession.cpp:103-117`）。
   - 預覽用 Engine 當時的 `UiRuntime`（`EvaluateLayout`、`Compose`），畫在 ImGui draw list 上（`M:src/PreviewAdapter.cpp:246-442`）。
   - 關窗時問未存，**New／Open 不問**（`M:src/EditorApp.cpp:276-280`、`:485-513`）。
10. **先例的中間文件不收遊戲格式**：model_viewer、item_editor 都只開自己的中間文件，出貨資料手寫成 fixture（`tests/item_editor/fixtures/shipped/items/items.item_db.json`）。AssetBuilder 目前只有 `gyo.model_events` 的轉換器（`tools/asset_builder/src/Converter.cpp:59-62`），沒有 UI 的。
11. **未存的改動**：model_viewer、item_editor、audio_editor 的 Open／New 直接換掉（`tools/model_viewer/src/gui/ViewerWindow.cpp:315-319`、`tools/item_editor/src/Operations.cpp:261-273`、`tools/audio_editor/src/gui/EditorWindow.cpp:144-145`）；voxel_map_editor 在有未存變更時把 Open／New 停用，提示先存或復原（`tools/voxel_map_editor/src/gui/EditorWindow.cpp:499-509`）；四個都只在關窗時問（`plugins/imgui_tool_window/include/plugins/imgui_tool_window/CloseGuard.hpp`，兩個答案：Discard／KeepEditing）。Godot 編輯器換場景、關閉前問「Save & Close／Don't Save／Cancel」（`~/Code/GitHome/godot/editor/editor_node.cpp:7015`、`:9494`）。

#### 7.8.2 三個要判的事

**(1) ui_editor「讀 catalog」算不算碰 catalog（Q-T4-1，交使用者）**

卡片的提案：**算，T4 不讀**。照 D1 的方向（工具只管自己的輸入輸出、知道 catalog 的只有 AssetBuilder），寫中間文件 `gyo.ui_source`，引用寫成相對於文件的路徑；轉成 `gyo.ui`（路徑換 id、登記）是 AssetBuilder 的事。T3、#502 的先例相同。

| | A：不讀，寫中間文件（推薦） | B：唯讀 catalog，直接編 `gyo.ui`（master 的做法） |
|---|---|---|
| 工具要知道的 | 檔案路徑 | 內容根、`content.json`、所有 catalog、id 與型別 |
| 字型、圖片怎麼選 | 檔案對話框選檔（T0-g），寫相對路徑 | 從 catalog 的 id 清單選（要先有人登記） |
| 預覽載入 | 照路徑讀，`FontLoader`／`PngLoader` 直接呼叫（T3 的 `Files.cpp:35-39` 同形） | 經 AssetStore 照 id 讀 |
| id 不存在、型別不對 | AssetBuilder `build`／`check` 時判（第 5.0 節「判斷的歸屬」） | 工具判（master 的驗證） |
| 和已定方向的關係 | 照 D1、Q-T3′、#502 修訂 2、第 5.0 節 | 工具又得知道內容根，第 5.0 節的「不知道內容根、catalog、id」要為 ui_editor 開例外 |
| 代價 | 要一個新的中間格式與 AssetBuilder 的轉換器（已在 AssetBuilder 線的工作內）；遊戲現有的 5 份 UI 要轉一次（第 7.8.3 節第 6 點） | 沒有新格式；但新字型、新圖得先登記才能在編輯器裡用 |

別家：Godot 的場景檔用路徑引用資源（`ext_resource path=`），相對路徑從場景檔的資料夾解析（`~/Code/GitHome/godot/scene/resources/resource_format_text.cpp:496-498`）；編輯器和專案資料庫是同一個程式，所以它不需要另一個轉換者。gyo2 把「素材管理」放在 AssetBuilder（第 5.0 節），作者工具這邊就停在路徑。

**(2) 編輯模型（第 5.4 節「這題 T4 開工前帶證據交」）**

卡片判：**編輯 Engine 的 `UiDocument` 結構，讀寫用 Engine 的 `UiDocumentCodec`**。不加 json 的可變 DOM，也不給工具帶 nlohmann。

- 證據：codec 有 `Serialize`，讀→寫是不動點（前提 1）；頂層不收不認得的欄位，所以結構不會掉資料；三個已移植的工具都是「結構＋`Writer`」（前提 8）；Engine 的 `UiDocument` 本來就是這個格式的唯一型別，工具再持有一份 JSON 樹等於第二份格式知識（記憶 `engine-not-tool-duties`）。
- 比過的：json Module 加 yyjson 的可變文件（要改 Engine 公開介面，只為一個工具）；工具帶 nlohmann（第三方函式庫只給一個工具，且格式知識又多一份）。兩者都沒有必要。
- 這樣 T4 **不動 `json` Module**，第 6 節 T4 列「編輯模型可能動 json Module」那個上段理由不成立；上段改成第 7.8 節開頭列的。
- 復原照 master：整份快照（復原存 `UiDocument` 的複本，不存字串），一次拖曳合成一步（master `M:src/UndoStack.cpp:73-82` 的交易），上限沿用 256。

**(3) preview 要不要搬出 Engine（`-required-fix-bl5-preview`）**

卡片判：**沒有要搬的東西，`preview` 欄與 `PreviewBindings` 留在 Engine**。

- 原題的對象 `ComposePreview`、`EvaluatePreviewLayout` 已在 B3 拿掉（前提 3），Engine 現在沒有「預覽專用的版面路徑」。原題的判斷依據是「T4 能不能自己從文件組出 binding 表，再用 `world_ui` 畫預覽」——**能**：作者持有文件＋`UiBindings`（前提 4）。
- `preview` 是 `gyo.ui` 格式的一欄，格式的 owner 是 Engine 的 `ui`（codec 讀、驗、寫）。拿掉它＝改格式、升版本，出貨的 5 份 UI 有 35 處要改，換來的只是格式少一個欄位；不值得。
- `PreviewBindings` 是「讀這一欄」的 7 行函式，和格式放在一起是對的；ui_editor 是它第一個非測試的使用者。
- 順手改兩處過時的註解（前提 3）。

#### 7.8.3 中間文件 `gyo.ui_source`（提案；新格式，上段）

**一份文件＝一份 `gyo.ui` 文件＋它引用的檔的路徑**。副檔名 `.ui_source.json`，UTF-8，存檔照 T1／T2 的原子替換。

```json
{
  "schema": "gyo.ui_source",
  "version": 1,
  "document": {
    "schema": "gyo.ui",
    "version": 6,
    "design_canvas": { "...": "照 gyo.ui" },
    "fonts": { "ui": "../fonts/NotoSansJP-Regular.ttf" },
    "default_font": "ui",
    "...": "其餘照 gyo.ui；image 元素的 texture_asset 也寫成路徑，例 \"../images/frame.png\""
  }
}
```

1. **`document` 就是一份 `gyo.ui`**，用 Engine 的 codec 讀、驗、寫；唯一不同：`fonts` 的值與 `texture_asset` 是相對於這份中間文件的路徑，不是 asset id。codec 本來就把這兩處當字串（前提 2），所以不用改 Engine。
2. **外層**只有 `schema`、`version`、`document` 三個欄位，其他的拒絕（同 T3 的 `tools-model-unknown-field-kept` 那條規則）。寫出：外層用 `Json::Writer`，`document` 用 codec 的 `Serialize` 結果經 `Json::Parse`＋`WriteValue` 嵌入（數字照原文，前提 8）。
3. **路徑的規則全照第 5.0 節**（修訂 7 起）：寫用 `NativeReferenceTo`、讀用 `ResolveNativeReference`；壞的引用不擋開檔，保留原文、標出；檔不在只標出；存到別處時壞的引用若會解析到檔就拒絕（T3 修訂 7 審查後的規則）。壞引用的記法照 T3 的 `PathField`／`BrokenFields`：以「欄位的位置」記（字型別名、元素 id），跟著復原走。
4. **為什麼不像 Godot 那樣另放一張檔案表**（`ext_resource` 加本地 id）：那樣 `document` 裡寫的是本地 id，codec 一樣讀得了，同一個檔被多處用時只寫一次路徑。但 T3、#502 都把路徑直接寫在欄位裡，AssetBuilder 的讀法也是這樣；UI 文件裡引用的處數少（出貨的 5 份各只有一個字型）。卡片判照先例、直接寫在欄位，可推翻。
5. **`document` 的版本**是 Engine 寫出的版本（現在 6）。之後 Engine 升 `gyo.ui` 的版本時，中間文件的 `version` 不必跟著升（外層的形沒變），讀舊的 `document` 照 Engine 的讀法。
6. **開 `gyo.ui`＝匯入**（卡片判）：ui_editor 也開遊戲的 `gyo.ui`，讀成一份還沒存的中間文件。原本的 id 字串原樣留在欄位裡，會被當成「找不到的檔」標出，作者逐一選檔換掉；存檔一律存成 `gyo.ui_source`（工具不寫遊戲的格式）。這樣遊戲現有的 5 份 UI 不必手改就能進編輯器；不另寫轉換程式。比過：只開中間文件（同 T3、#502），出貨的 UI 由作者手改成中間文件——UI 文件比 T3、#502 的資料大得多，手改容易錯。
7. **出貨資料的對照例**：把 `assets/object_fps_pvp/ui/pvp_menu.json` 匯入、選回字型檔後存成中間文件，當 fixture，也給 AssetBuilder 的轉換器當對照。

**到 `gyo.ui` 的對應（給 AssetBuilder；這張卡持有這張表）**

| 中間文件 | `gyo.ui` |
|---|---|
| `document` 整份 | 原樣，只換下面兩處 |
| `document.fonts.<別名>`（路徑） | 同一欄，換成那個字型檔在 catalog 的 id（type `font`） |
| 每個 `image` 元素的 `texture_asset`（路徑） | 同一欄，換成圖檔的 id（type `image`；第 5.4 節表的最後一列） |
| `document.bindings[].preview` | 原樣（遊戲不讀，第 7.8.2 節 (3)） |

#### 7.8.4 檢查的分工（照 T3 第 7.7.4 節的分法）

| 檢查 | 中間文件（ui_editor，開檔與存檔時） | AssetBuilder |
|---|---|---|
| 外層的 `schema`、`version`、欄位 | ✔ | 讀中間文件時同樣查 |
| `document` 合不合 `gyo.ui`（型別、元素、binding、focus 等，codec 的全部規則） | ✔（Engine codec） | ✔（同一個 codec） |
| 路徑的寫法與解析（第 5.0 節） | ✔（開檔時只標出壞的，存檔時照 T3 修訂 7） | ✔ |
| 引用的檔存在 | 只標出，不拒絕 | ✔ 拒絕 |
| 字型檔讀得成字型、圖檔讀得成圖 | 預覽時讀；讀不成就標出、預覽用替代（不擋存檔） | ✔ 拒絕 |
| 路徑換成 catalog id、檔的型別、登記 | — | ✔ |

#### 7.8.5 預覽

- **畫法**：ui_editor 的 World 帶 world_ui、ui_render（與它們要的 unit，前提 6）；文件是作者持有的 `UiDocument`，binding 用 `PreviewBindings` 的結果放進 `UiBindings`（互動時照 master 改寫回去，`M:src/PreviewAdapter.cpp:358-383`）；一台 `Camera2d` 畫進 `RenderTargets` 的 target，`UiRoot::camera` 指它，ImGui 畫布用 `ImGui::Image`（`ImguiTargetTexture`，T3 `ViewerWindow.cpp:445` 同形）。這就是第 5.4 節寫的「比 master 用 ImGui draw list 模仿更接近遊戲」。Godot 編輯器也是用引擎本身把被編輯的場景畫進一個 SubViewport（`~/Code/GitHome/godot/editor/editor_node.cpp:9137`）。
- **字型**：照路徑讀檔、`FontLoader` 直接呼叫，`UiText::AddFont(路徑字串, 字型)`（前提 4；`document.fonts` 的值就是那個字串）。
- **圖片**：照 Q-T4-2＝A：工具照路徑讀圖、解成 `ImageData`，放進 AssetStore 拿到 Handle；預覽用的那份 `UiDocument`（不是要存的那份）把 `texture_asset` 換成那個 Handle 的 id，world_ui 照舊按 id 要。
- **Gizmo**：`GizmoMath` 照搬（純數學）；畫在 ImGui 這一層，疊在預覽圖上。master 的「gizmo 和 UI 版面算出的像素一致」測試（`M:tests/ui_editor/EditorCoreTests.cpp:611`）改成和 world_ui 排出的版面（`UiRootState` 的 laid 結果）比。
- **互動模式**：照 Bevy `render_ui_to_texture.rs`：滑鼠在畫布裡時，工具把位置換成 target 的邏輯像素，送 `PointerInput`（`Custom` 指標、`location.target`＝預覽的 target）；不在互動模式時 `UiRoot::acceptsInput = false`。鍵盤與文字框的輸入法怎麼接，第 7.8.9 節第 5 步先驗，接不上就停（停止條件）。

**Q-T4-2：作者持有的 UI 文件沒有圖片的路（Engine 機制的缺口；12-16 核准 A）**

前提 5：字型有作者的路（`UiText::AddFont`），圖片沒有，world_ui 一律向 AssetStore 照 id 要。這不只是工具的事：任何作者持有的 UI 文件（例 performance overlay 那種嵌入的）都用不了圖片。

| | 做法 | 動到的公開介面 | 估時 |
|---|---|---|---|
| **A（12-16 核准）** | Bevy 式：AssetStore 能放入記憶體裡的值、拿到 Handle（Bevy `Assets::add`，`~/Code/GitHome/bevy/crates/bevy_asset/src/assets.rs:401`；UI 圖片是 `Handle<Image>`，`crates/bevy_ui/src/widget/image.rs:27`） | `asset`、`world_asset` | 6～8 h |
| B（卡片原推薦） | 照字型的路：作者持有的文件，圖片由作者給（`UiText::AddFont` 旁邊的同形 API，收 `shared_ptr<const ImageData>`） | `ui`、`world_ui`、`ui_render` | 3 h |
| C | T4 不預覽圖片：`image` 元素畫成佔位框加檔名；缺口另開卡 | 無 | 0.5 h |

**核准與理由**（主會話轉來，使用者 12-16「照建議，都核准」，主會話寫明這題照 A）：B 把「Handle 或作者持有的值」兩條路擴到第三處、偏離 Bevy；A 是通用機制，程式產生的貼圖、render target 之後都能走。卡片原本推薦 B 的理由（範圍只在 UI、照 gyo2 已有的兩支）不採。

**A 的做法**（卡片判、可推翻；照 Bevy，Bevy 的 `AssetId` 是只在行程內的識別，`crates/bevy_asset/src/id.rs:15`；`add` 配 `Index`、最後一個強 Handle 放掉時由 `track_assets` 移除不是 asset server 管的那些，`assets.rs:570-577`）：

1. **`AssetStore::Add<T>(T value) -> Handle<T>`**：值直接是 Loaded（不排工作、不讀檔），版本照常加一。**id 由 store 配**，用 catalog 不收的字元開頭（`IsValidAssetId` 只收 `[a-z0-9._-]`），所以永遠不和 catalog 的 id 撞，`Request` 在拿鎖之前就分得出是哪一邊。
2. **壽命**：照 Bevy，最後一個強 Handle 放掉後，維護（`Pump`）把它移除，之後這個 id 不再認得（`Request` 回 `UnknownId`）；沒有「復活」，因為沒有檔可以重讀。
3. **`Request(那個 id)`**：還活著就共用同一個核心（命中），world_ui 照舊按 id 要就拿得到；`TypeMismatch` 照常。
4. **不碰檔的那些**：`Reload`、`ChangedSinceRead`、內容監看都跳過放入的值；`Snapshot`／`AssetView` 照常看得到（Loaded、revision）。
5. **`world_asset`**：`AssetRequests::Add<T>(T)`（Bevy 在 System 裡用 `ResMut<Assets<T>>::add`）。不建 World 的工具直接用 `AssetStore::Add`。
6. **AS-6 的寫法**：`AssetId` 的「持久鍵」說的是 catalog 的 id；store 配的 id 只在行程內（同 Bevy `Index`），不進存檔與權威資料。Handle 的雜湊仍只用 id 字串（AS-6 的守衛不變）。asset 宣告與 `asset.zh-Hant.md` 的 Design Invariants 在同一變更裡補這一句。AS-12（catalog 是 Data Contract）不動：放入的值不進 catalog。
7. **計數**：`AssetStoreCounts` 加放入與放入值的移除兩欄，5.8 的對帳式照加（放入不算 request）。

**不做**：照 id 放入（Bevy `insert`／`Uuid`）、改已放入的值（Bevy `get_mut`）。T4 換圖時放入新的、換預覽文件裡的 id；有需要的作者再提。

**12-16 修訂：放入值的身分改成呼叫端給 key（使用者定案 B；原話「照建議，都核准」，HANDOFF `v8-arch-gyo2-1216-approve-512-526-500`）**。改的是上面第 1 點的「id 由 store 配」與「不做」裡的「照 id 放入」。

- **起因**：Engine 那一段的純粹 Code Review（Fable／high）做了兩輪。第一輪（`ec5b502d2`）指出放入值用 index 的最高位元與 id 字首塞進 catalog 的結構，`720b10a08` 改成以型別區分兩張表、id＝`+槽位.生命序號`。第二輪指出：這個 id 是 store 內部的配置狀態，同樣的放入順序會因維護（`Pump`）的時機、或共用同一個 store 的別的 World 的放入次序得到不同的 id；Handle 的 `==`、雜湊、`HashValue` 只看 id，會進 World 的 Summary（`tests/common/world_asset/SummaryTests.cpp` 要求 Summary 不受 entry 的位置影響、新遊戲與讀檔相同）；兩個 store 也會發出同樣的 id。同一個元件修兩輪仍有洞，卡片停下交使用者。
- **比過的**：A 保留 store 配的 id（同 Bevy `Index`），明訂放入值不參與決定性、拿掉「用 id 再 `Request`」，約 3～4 h；**B 呼叫端給 key**（同 Bevy `Assets::insert`，`assets.rs:325-333`；`AssetId::Uuid`，`id.rs:40`），約 5～7 h；C `AssetId` 改成 variant，動到所有用 `AssetId` 的地方，超出 T4。
- **定案 B 的做法**：`AssetStore::Add<T>(key, value)`、`AssetRequests::Add<T>(key, value)`。key 由呼叫端給，放在保留給放入值的命名空間（形式由 Engine 在 `AssetId` 旁一處定義，catalog 的 id 不可能落在裡面）；store 只保證唯一，**同一個 key 再放＝取代**（照 Bevy `insert`：活著的那筆換成新值、revision 加一，既有的 Handle 讀到新值）。id 只由呼叫端的 key 決定，和配置順序無關，可以進 Summary。ui_editor 用圖檔的絕對路徑當 key。槽位＋生命序號編進 id 的那套拿掉。
- **和 Bevy 的偏離**：Bevy 用 `insert` 放的 `Uuid` 資產不被 Handle 計數、要明確 `remove`；這裡維持 store 既有的壽命（最後一個 Handle 放掉、維護時移除，之後同一個 key 再放是新的一筆），不另加 `Remove`。理由：store 裡所有值的壽命都由 Handle 決定，不多一條路。
- 上面第 3 點（活著時同一個 id 的 `Request` 命中）、第 4、5 點照舊；第 6 點的「store 配的 id 只在行程內」改成「放入值的 key 由作者給，不進 catalog、不進權威資料」；第 7 點的計數照實作（`asset.zh-Hant.md`）。實作後 Engine 那一段再做一次純粹 Code Review（Fable／high）。估時：在停止點 63 h 內照做，超過就停下回報（主會話 12-16）。

**12-17 修訂：重建放入值這一部分（使用者定案 A；原話「照建議，都核准」，HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`）**。

- **起因**：對 `bfea9b3b6` 的第三輪純粹 Code Review（Fable／high）。放入值的生命序號記在表內的位置上，這個位置會給別的 key 重用：放入 a、移除、放入 b 拿走那個位置、再放入 a，新的 a 的 `(id, life, revision)` 和第一次完全相同。render 的貼圖快取（`engine/modules/render/src/Pipeline2d.cpp`、`Pipeline3d.cpp`）以這三個值為 key，會畫出舊的貼圖。根因是放入值沿用 catalog 那一套 Entry、位置、世代（第一輪改成「兩張表、同一型別」時留下的）；同一份報告裡 Entry 的欄位對放入值多半沒有意義、id 的解析有兩套平行的標記、`Handle.hpp` 露出 store 的表格佈局，都出自同一個根。同一個元件第三輪，卡片停下，交使用者決定修還是重建。
- **比過的**：**A 重建放入值這一部分**，約 4～6 h；B 只修生命序號，其餘列後續，約 1～2 h。
- **定案 A 的做法**：放入值成為 store 內自己的小類別，有自己的 entry 型別，key→值用 map（照 Bevy 把 `Uuid` 的值放在獨立的 `hash_map`，`~/Code/GitHome/bevy/crates/bevy_asset/src/assets.rs:289-290`）。生命序號由 store 層級的單調計數器發，不再依位置。`Add` 是同步操作，回 `Result<Handle<T>, AssetAddFailure>`（AGENTS §1.9），不再借載入失敗的通道。依賴邊指到放入值時，用專用的 code。B 的語意不變：呼叫端給 key、同一個 key 再放＝取代、壽命由 Handle 決定。
- **列後續、不在這批做**：store 關閉後 `Request` 的回應不一致（catalog 那條是這批之前就有的行為）；`Add` 實際上是「有就取代」，名字照使用者 B 的定案不改。實作後做第四輪純粹 Code Review（Fable／high）。估時：累計在停止點 63 h 內照做，超過就停下回報。

#### 7.8.6 未存的改動：換檔前先問（〈後續小事〉「工具換檔、換內容根時不先問未存的改動」；這次做）

- **放在 `imgui_tool_window`**（公開介面，上段）：`CloseGuard` 旁加一個「換掉之前」的提問。工具在 Open／New 之前問它；沒有未存的改動就直接做，有的話跳出 modal，答案照 Godot 三個：**Save**（存、成功才接著換；文件還沒有路徑時先開存檔對話框，存好後換）、**Don't Save**（丟掉、換）、**Cancel**（不換）。關窗的提問（`CloseGuard`）同時補 Save，兩個提問共用同一個 modal。
- **接到四個工具**：model_viewer、item_editor（〈後續小事〉那一列要求的兩個）、audio_editor（同樣會丟掉改動，前提 11）、ui_editor（新的，從一開始就用）。
- **voxel_map_editor 不改**：它在有未存變更時停用 Open／New（前提 11），不會丟資料；改成提問會動 `tools/voxel_map_editor/src/gui/`，連帶觸發〈後續小事〉裡等那個目錄的列（第 7.8.8 節），這次不擴。行為和另外四個不同，記在待開卡（第 7.8.11 節）。
- 「換內容根」：交互模式 A 之後沒有工具選內容根（第 5.0 節），這一部分已不存在。

#### 7.8.7 master 測試的分類（第 7.2 節的表，T4 份；設計審查的輸入）

| master 測試（`M:tests/ui_editor/`） | 處理 | 理由 |
|---|---|---|
| `TestGizmoHit`、`AnchorDrag`、`MoveAndResize`、`SnapAndPivot`、`ResizeModifiers`（`EditorCoreTests.cpp:427-527`） | 照搬 | 純數學 |
| `TestGizmoAgreesWithUiEvaluator`（`:611`） | 改寫 | 對照的版面改成 world_ui 排出的（第 7.8.5 節） |
| `TestElementKindsMatchUi`、`ElementFieldsAtTheirBounds`、`DefaultsDeclareTheirColors`（`:701-743`） | 改寫 | 對象從 JSON 樹改成 `UiDocument` 結構 |
| `TestElementClipboard`（`:813`） | 照搬邏輯 | |
| `TestDefaultAndUndo`、`TransactionCoalescingAndSavePoint`（`:141-163`） | 照搬邏輯 | 快照改存結構 |
| `TestExportAndExternalModification`（`:199`） | 改寫 | 中間文件的固定形；外部改過照 T3 的 `ChangedOnDisk` |
| `TestCommandLine`（`:75`） | 改寫 | CLI 走 shell 操作表（第 7.8.9 節） |
| `TestRootOutsideAnsiCodePage`（`:327`） | 改寫成「非 ASCII 路徑開、存」 | 沒有內容根了 |
| `TestReadOnlyCatalogAndExportGuard`、`ContentManifestMount`、`ContentHashIsFnv1a`；`PreviewAssetTests.cpp` 的掛載類 4 個（`:143-282`） | 不帶 | 不讀 catalog、沒有內容根（Q-T4-1＝A）；檔案戳記是 Engine IO 的 |
| `TestPathDialogRequests`、`PathDialogAdapter`（`:867`；`PreviewAssetTests.cpp:337`） | 不帶 | 對話框是 T0 的 `ShowFileDialog`，T0 已測 |
| `TestPreviewTextFieldTyping`、`…ThroughFramework`、`EditorKeysWaitWhilePreviewTextIsEdited`（`PreviewAssetTests.cpp:371-527`） | 改寫 | 互動模式改走 world_ui（第 7.8.5 節） |
| `PreviewSrgbCharacterizationTests.cpp` | 不帶 | 預覽用 Engine 的畫法，工具不再自己轉色 |
| `ui_editor_dependency_guard.py` 與其自測 | 不帶 | 層界由既有的原始碼掃描管；不加防誤用的守衛（AGENTS §3） |
| `EditorCliTests.cmake` 的結束碼 10 組 | 改寫 | 結束碼照 T2／T3 的 CLI |

#### 7.8.8 〈後續小事〉逐列判（`rebuild-batch-plan.zh-Hant.md`，照 `01d5cc51d`）

| 列（開頭） | 觸發條件 | 判 | 理由 |
|---|---|---|---|
| 工具換檔、換內容根時不先問未存的改動 | 下一次改任一工具的檔案操作 UI | **這次做** | 第 7.8.6 節 |
| T3 #501 留下的 orbit 共用（T3-2） | ui_editor（T4）也要 orbit 時 | 不做 | ui_editor 是 2D 畫布，不用 orbit；條件不成立 |
| shell #497 待開卡 (1) `CallCommandLine`、`Command()` 合一 | #497 與 #501 都合併後，或下一次動 `tools/*/src/Main.cpp` | **不做；請主會話開卡** | 條件 (a) 已經成立（兩者都已合併）。合一要改 `engine/modules/shell` 與每個工具的 `Main.cpp`，AssetBuilder 卡（#522 AB-items）正在改 `tools/asset_builder`，放進 T4 會碰別卡的檔。ui_editor 的 `Main.cpp` 照現在的形寫，合一時一起算（第 7.8.11 節第 1 項） |
| shell #497 待開卡 (2)～(5) | 動 voxel gui／shell／要新 CLI 文法／MCP | 不做 | T4 不動這些 |
| shell #497 審查 6 件 (1)(2)(6) | 下一次動 `tools/voxel_map_editor/src/` | 不做 | T4 不動 voxel_map_editor（第 7.8.6 節） |
| shell #497 審查 6 件 (3)(4) | 下一次動 `tools/audio_editor/src/` | **條件成立，不做** | T4 只改 audio_editor 的 `src/gui/EditorWindow.cpp`（接提問）；(3)(4) 是 audio 操作的錯誤與值域規則，和檔案操作 UI 無關，放進來會變成改 audio 的操作契約。留在原列 |
| audio_editor `EditorWindow.cpp:78` 的註解過時 | #501 合併後，下一次動 audio_editor | **這次做** | 同一個檔，刪掉那句註解 |
| #508 P8（CLI 骨架、檔案存取共用）；研究卡 #511 (3)（每個工具各包一份 `FileAccess`） | 照新模式改工具的那一批 | **不做；併進第 1 項待開卡** | 和 #497 (1) 是同一件「工具共用骨架」，一起做。ui_editor 這次會是第 6 份 `FileAccess`（約 60 行的薄包裝），合一時一起收 |
| #508 P9 `Json::Writer` 照原文寫數字 | 有工具需要時 | 不做 | T4 用已公開的 `WriteValue`（前提 8），不需要新的 |
| 工具 T1b (1) ProggyClean 的 MIT 全文 | 下次動授權告示 | 不做 | T4 只用既有的告示機制，不改它 |
| 「同一個檔案」的判定要檔案身分比對 | 別的 Module 也要判同一檔時 | 不做 | 沒有內容根，不需要判「寫進資產根」 |
| 工具 T2 審查 5 件 | 動 voxel 重新烘焙／T5 | 不做 | 條件不成立 |

#### 7.8.9 判定、突變、步驟、估時、停止條件

**判定**：

- 第 7.2 節 T4 列改成：中間文件讀→寫→讀一致；寫出的固定形是不動點（`document` 經 codec 再嵌入）；`pvp_menu.json` 匯入→選檔→存，再開，`document` 除了字型那一欄和原檔的 codec 結果相同。
- 路徑：寫成相對、用 `/`，整個資料夾搬走照樣開；檔不在照樣開並標出；壞引用照 T3 修訂 7 的三條。
- 存檔只寫那一個檔（別的檔位元組不變）；不讀 catalog、`content.json`（測試用一個有 `content.json` 的資料夾，確認工具不碰它）。
- 預覽：不開視窗跑 N 輪，預覽相機的 target 上有 ui_render 的 `Pass2D`、ImGui 相機取樣那個 target（T3 的 GUI smoke 同形）。
- 未存提問：Open／New 在有改動時不換，三個答案各自的結果；沒有改動時直接換（四個工具各一案，提問本身的狀態機在 `imgui_tool_window` 測）。
- Gizmo 與版面一致（第 7.8.7 節）。
- Q-T4-2＝A（asset、world_asset 的行為測試）：`Add` 給的 Handle 立刻讀得到值、不排工作不讀檔；同一個 id 的 `Request` 命中同一個核心；最後一個 Handle 放掉、`Pump` 之後移除，再 `Request` 是 `UnknownId`；配的 id 不和任何 catalog id 相同；`Reload`、`ChangedSinceRead` 不碰它；計數對得上；經 world_asset 放入的值出現在 `AssetView`。工具這邊：預覽文件裡的圖片出現在 ui_render 的 pass 裡。12-16 修訂（呼叫端給 key）後加：同一個 key 再放＝取代（值、revision、既有的 Handle 讀到新值）；同一個 key 換型別被拒（`TypeMismatch`）；type name 被別的 C++ 型別佔用被拒（新的 `TypeNameTaken`）；移除後同一個 key 是新的一筆；兩個 store 同一個 key 各自獨立；兩個 World 的放入先後與維護時機不同，Summary 相同。

**突變**（D184）：`tools-ui-source-version`、`tools-ui-source-unknown-field-kept`、`tools-ui-path-absolute`、`tools-ui-path-backslash`、`tools-ui-broken-rewritten`、`tools-ui-missing-file-refused`、`tools-ui-import-writes-gyo-ui`（存成遊戲格式）、`tools-ui-undo-not-coalesced`、`tools-ui-gizmo-*`（照搬 master 的 gizmo 突變對象）、`tools-window-replace-skips-prompt`、`tools-window-save-answer-ignores-failure`、`tools-window-save-not-offered`（實作時加：不提供 Save 的工具收到 Save 也當成答案，提問會一直等一個不會來的存檔；`plugins/imgui_tool_window/tests/mutations.json`）；Q-T4-2＝A 加（`tests/common/asset/mutations.json`，實作時的名字）`as-store-add-not-loaded`（放入的值不是當場 `Loaded`）、`as-store-add-id-catalog-form`（給的 id 落在 catalog 的寫法內）、`as-store-add-id-kept`（移除後 id 仍認得、請求開出永遠載不了的新生命）、`as-store-add-shutdown-kept`（關閉後 id 仍認得）；同日依純粹 Code Review 改寫（槽位＋生命序號導出 id、兩張表以型別區分、`StoreClosed`）時 `as-store-add-id-kept` 改成「請求放入值的 id 不比生命序號，槽位再給後舊 id 指到新值」，另加 `as-store-add-id-life`（id 不含生命序號，槽位再給時給出相同的 id）、`as-store-add-closed-accepted`（關閉後的 `Add` 被收下）、`as-store-add-removal-table`（維護把移除項目的表讀反，放入值的槽位不再給、移除不算）、`as-store-catalog-added-form`（catalog 的 id 是放入值的形式也收下）。宣告時列的「`Reload`／`ChangedSinceRead` 碰到放入的值」不立突變：程式裡沒有跳過它的那一行（它們只查 catalog），沒有可改的地方；由行為測試守。12-16 修訂（呼叫端給 key）後：`as-store-add-id-kept`、`as-store-add-id-life` 移除（要突變的 id 編碼程式已刪；「map 不刪」的變體會空指標崩潰，不是乾淨的測試失敗）；新加 `as-store-add-replace-new`（同一個 key 再放開成新的一筆、不取代）、`as-store-add-key-type-unchecked`（同一個 key 換成別的型別也收下）、`as-store-add-type-name-unchecked`／`as-store-add-type-name-undeclared`（放入不檢查、不登記 type name 的所有權）、`as-store-edge-added-id`（依賴邊指到放入值的 id）、`aw-summary-added-order`（`tests/common/world_asset/mutations.json`：id 帶上放入的先後，Summary 隨之改變）。12-17 重建（定案 A）後加：`as-store-add-life-reused`（生命序號不由 store 的計數器發）、`as-store-add-refusal-swallowed`（被拒時回成功的 Handle）；`as-store-edge-added-id` 改成「專用的 `ReferenceToAddedValue` 被換回 `UnknownId`」；`as-store-add-removal-table` 改名 `as-store-add-removal-uncounted`。第四輪審查後加：`as-store-add-empty-key-late`（空 key 的 assert 在 store 變動之後才觸發）、`as-store-add-snapshot-order`（放入值在 snapshot 裡不依 id 排列）。

**步驟與估時**：

```text
T4 ui_editor
├─ 第 1 步  high｜驗路：world_ui＋ui_render 畫進 render target、ImGui::Image 顯示（不寫工具，先跑通最小的 World）    1.5 h
├─ 第 2 步  high｜核心：gyo.ui_source（讀寫、外層、路徑、壞引用、匯入 gyo.ui）、編輯（元素種類表、結構操作、剪貼簿）、
│               History、FileAccess                                                                    7 h
├─ 第 3 步  high｜shell 操作表（結構操作各一個；屬性編輯用一個 ui.set_element，收那個元素的 gyo.ui 物件、由 codec 驗）、
│               CLI（validate、roundtrip）、project.json、tools.csv、checks.json、README                    3.5 h
├─ 第 4 步  high｜Q-T4-2＝A：AssetStore::Add、world_asset 的 AssetRequests::Add、計數、asset 宣告的 AS-6 補句    6～8 h
├─ 第 5 步  high｜GUI：imgui_tool_window、階層、檢視器、畫布（預覽、gizmo、吸附、方向鍵微調）、選檔與「找不到」的標示、
│               互動模式（自訂指標、鍵盤、文字框）                                                         10 h
├─ 第 6 步  high｜未存提問：imgui_tool_window 的提問＋接 model_viewer、item_editor、audio_editor、ui_editor          3 h
└─ 第 7 步  high｜突變、設計審查、純粹 Code Review、修正、L1 三平台、dev_log                                 5 h
```

- **估時 32～42 h**（12-16 核准，Q-T4-2＝A；第 6 節 T4 列原 22～30 h）。多的：未存提問（〈後續小事〉那一列，約 +3 h）、Q-T4-2 的 Engine 補口（A 約 +6～8 h）、匯入 `gyo.ui`（約 +1 h）；少的：不做 catalog 掛載與 asset id 選擇器、不做自己的預覽畫法（約 −3 h）。宣告時另列的 B 29～37 h、C 26～34 h 不採。
- **停止條件**（第 8 節之外）：超過上限的 1.5 倍（42 h → 63 h）；第 1 步跑不通（world_ui 要改公開介面才畫得進 render target）→ 停、回報；互動模式的鍵盤或輸入法要改 Engine 的 input／picking／world_ui 公開介面才接得上 → 停、回報（互動模式可以先拆出去）；`gyo.ui` 的 codec 要改才裝得下路徑 → 停；`imgui_tool_window` 的公開介面要改到第 7.8.6 節以外 → 停、回報主會話；Q-T4-2 實作時要動的公開介面超過 `asset`、`world_asset`（例：要改 `Handle` 的形、world_ui 要改才吃得到放入的值）→ 停、回報。

#### 7.8.10 要核准的事（上段）

1. **Q-T4-1**：ui_editor 不讀 catalog、寫中間文件（推薦 A）。
2. **中間文件 `gyo.ui_source` v1**（第 7.8.3 節）：形、對應表、檢查的分工（第 7.8.4 節）；開 `gyo.ui`＝匯入（第 7.8.3 節第 6 點）。
3. **編輯模型**：`UiDocument`＋Engine codec，不動 json Module（第 7.8.2 節 (2)）。
4. **Q-T4-2**：作者持有文件的圖片（卡片推薦 B；**12-16 核准 A**）。
5. **`imgui_tool_window` 的「換掉之前」提問與關窗提問的 Save**（第 7.8.6 節）。
6. 估時與停止條件（第 7.8.9 節；宣告時 B 29～37 h，**12-16 核准 A：32～42 h**）。

卡片判、不必核准、可推翻的：preview 留在 Engine（第 7.8.2 節 (3)）；中間文件不另放檔案表（第 7.8.3 節第 4 點）；voxel_map_editor 不改（第 7.8.6 節）；〈後續小事〉的逐列判（第 7.8.8 節）；測試的分類（第 7.8.7 節）。

#### 7.8.11 待開卡清單

照批次表〈後續的觸發與開卡〉第 1 項：

1. **工具共用骨架**：#497 待開卡 (1)（`CallCommandLine`、`Command()` 合一）＋#508 P8＋研究卡 #511 (3)（`FileAccess` 共用）。觸發：**已成立**（#497、#501 都已合併）；建議在 T4 合併後開，ui_editor 一起收。和 AssetBuilder 卡（`tools/asset_builder`）的先後由主會話排。
2. **AssetBuilder 的 `gyo.ui_source` 轉換器**：照第 7.8.3 節的對應表與第 7.8.4 節的右欄。觸發：T4 合併後；併進 AssetBuilder 線（AB-adopt 或之後的子宣告），brief 帶第 7.8.3、7.8.4 節。
3. **voxel_map_editor 的換檔提問統一**（改成和另外四個一樣的提問，第 7.8.6 節）。觸發：下一次動 `tools/voxel_map_editor/src/gui/` 的批（和 #497 待開卡 (2) 同批）。
4. ~~Q-T4-2 選 C 時的作者持有文件圖片~~：Q-T4-2＝A，T4 內做，不開卡。

#### 7.8.12 修訂：字型的統一方案（12-17，**已核准**）

**核准**：使用者 12-17，原話「字型照建議」（HANDOFF `v8-arch-gyo2-1217-526-font-as-recommended`）。四項都照推薦：統一方案（新 Module `default_fonts`，推翻「Engine 不帶字型」）；Q-F1＝A，同意下載 Noto Sans CJK TC Regular OTF 與授權檔並提交進 git；Q-F2＝A，遊戲改用 Engine 預設另開卡；估時加 9～11.5 h，停止線 63 h 不變。下載後核對：字型 5,683,368 bytes（SHA-256 `5bab0cb3c1cf89dde07c4a95a4054b195afbcfe784d69d75c340780712237537`，開頭 `OTTO`）、授權檔 4,301 bytes（SHA-256 `6a73f9541c2de74158c0e7cf6b0a58ef774f5a780bf191f2d7ec9cc53efe2bf2`），和本節寫的大小一致。Big5 常用字 5,401 個實測（讀 cmap）：BIZ UDPGothic 缺 396，Noto Sans TC 缺 0，合併後缺 0。

**起因**：使用者回報 ui_editor 的按鈕打漢字或日文時出現亂碼。原本的做法是：把缺字用的字型放進 `plugins/imgui/fonts/`，再在 imgui 與 UiText 各接一次（HANDOFF `v8-arch-gyo2-1217-526-add-font`）。使用者 12-17 改定方向（HANDOFF `v8-arch-gyo2-1217-unified-font`），原話：「字體得做一個統一方案，tools也是直接調用engine的能力」。這一節取代原本的做法，也取代第 10 節 L-4（「工具的字型放 `plugins/imgui/fonts/`、嵌進 `imgui`」）。

**現況**（照 gyo2 `46168d84b`＋本分支 `fe6137fa0` 查）：

| 誰 | 字型從哪來 | 缺字時 |
|---|---|---|
| ImGui（四個工具） | `plugins/imgui/fonts/BIZUDPGothic-Regular.ttf`，建置時嵌進 `gyo_imgui`（`plugins/imgui/CMakeLists.txt:20-28`、`EmbedFont.cmake`），`WorldImguiOptions::font` 的預設值是 `Imgui::ToolFontBytes()` | 方框（ImGui 的 fallback 字元） |
| world_ui（遊戲的 gyo.ui、ui_editor 預覽、performance_overlay） | 文件的 `fonts` 表指 asset id（`UiDocumentLoader.cpp:48-51`，loader 的依賴邊）；預覽則以路徑加進 UiText（`tools/ui_editor/src/gui/Preview.cpp:119-136`） | `.notdef` |
| 遊戲自己的 HUD | 直接開 `TextContext`（`games/object_fps_pvp/src/client/ClientWorld.cpp:1295-1300`、`games/object_connect/src/runtime/RuntimeWorld.cpp:157`），字型是 catalog 的 `object_*.font.ui` | `.notdef` |
| 檔案 | 同一份 `BIZUDPGothic-Regular.ttf`（4,515,260 bytes）在 repo 有三份：`plugins/imgui/fonts/`、`assets/object_fps_pvp/fonts/`、`assets/object_connect/fonts/` | — |

主會話用 Big5 常用字 5,401 個比對：BIZ UDPGothic 缺 396 個（例：說、啟、內、戶、她）。遊戲自己的文字缺字 0 個，但玩家名稱接受任意 Unicode。

`fe6137fa0` 已經加好兩樣機制，都還沒有預設的字型：`UiText::AddFallbackFont`（全文共用一份有序的 fallback 清單），以及 `Imgui::MergeFontFromBytes`＋`WorldImguiOptions::fallbackFonts`（ImGui 的 MergeMode）。

**別家怎麼做**（本機原始碼 `~/Code/GitHome`）：

- **Godot（遊戲執行時）**：
  - Engine 帶一個預設字型，建置時嵌進 library：`scene/theme/SCsub:13-15` 的 `OpenSans_SemiBold.woff2`。
  - 選它的地方是 `scene/theme/default_theme.cpp:1416-1433`。註解說刻意選小檔，因為它同時嵌在編輯器與匯出的遊戲裡。
  - 作者在 Project Settings 的 `gui/theme/custom_font` 換掉它（`scene/theme/theme_db.cpp:58`、`:79-84`）。
  - 它是 ThemeDB 的 `fallback_font`（`default_theme.cpp:1458`、`theme_db.h:85`）。
- **Godot（編輯器）**：
  - 編輯器的 UI 用 Engine 自己的 Control 與 Font 畫，所以「工具用 Engine 的字型能力」是自然成立的。
  - 嵌進的字型都來自 `thirdparty/fonts/`（`editor/themes/SCsub:9-17`）。主字型 Inter（`editor/themes/editor_fonts.cpp:158`）。
  - 依序串成 fallbacks（`:199-218`），最後 `default_font->set_fallbacks(fallbacks)`（`:224`）。清單裡有各文字系統的 Noto、作業系統的 Noto Sans CJK（有才加）、`DroidSansFallback`（中文與韓文），以及 `DroidSansJapanese`（日文）。
  - 作者在 `interface/editor/fonts/main_font` 換主字型（`:271`）。
  - **這些 CJK fallback 只在編輯器**，不進匯出的遊戲。
- **Bevy**：
  - `bevy_text` 在 feature `default_font`（預設開，`Cargo.toml:644`）時，把 `FiraMono-subset.ttf` 編進 crate（`crates/bevy_text/src/lib.rs:85-86`）。
  - 用 `assets.insert(AssetId::default(), …)` 放進 asset 表（`lib.rs:146-152`）。字型 handle 用預設值的文字就用它；作者在同一個預設 handle 放自己的字型就換掉（`text.rs:284-292`）。
  - 缺字的 fallback：`FontSource::List` 的有序清單（`text.rs:300`），或 parley/fontique 依作業系統字型自動挑（`text.rs:274-286`、`parley_context.rs:67-90`）。
  - 關掉 feature 就不帶字型。

**取法**：

- Engine 帶字型，做成可以不連結的 Module，等於 Bevy 的 feature 與 Godot 的嵌入。
- 主字型＋有序的 fallback 清單，照 Godot 編輯器。
- 作者可以換主字型與清單，照兩家的設定。
- 不挑作業系統字型（Bevy、Godot 編輯器都會挑）：結果依機器而變，不合 TX-8（相同輸入、相同結果），也等於 Engine 替作者選字型。
- 主字型不換成 Godot 那樣只有拉丁字母的小字型：GYO 的工具與遊戲都要日文，BIZ UDPGothic 本來就在三處用。

**統一方案（提案）**：

1. **位置**：新 Engine Module `engine/modules/default_fonts`（`GYO::DefaultFonts`，登記在 `config/modules.csv`）。
   - 不放 `text`：`text` 只提供機制、不帶資料，第三方的界線是 TX-1。
   - 不放 `plugins/imgui`：照使用者原話，工具用 Engine 的能力。
   - 照 `boot_logo` 的先例（Engine Module 在建置時嵌入自己的檔：`engine/modules/boot_logo/CMakeLists.txt:1-10`）。`plugins/imgui/EmbedFont.cmake` 搬過去。
   - 字型檔與 OFL 全文放 `engine/modules/default_fonts/fonts/`，授權用 `gyo_third_party_license` 登記在這個 target（第 7.5 節的機制）。
2. **內容與順序**：[0] BIZ UDPGothic Regular（拉丁、假名、JIS 漢字，現有那一份），[1] 補缺字的字型（Q-F1）。
3. **介面**（名字可在實作時照同組 API 調）：
   - 位元組的部分只依賴 Base：`std::span<const EmbeddedFont> Fonts() noexcept`，其中 `EmbeddedFont{std::string_view name; std::span<const std::byte> bytes;}`。
   - World 的部分：建 World 時，把選項裡的清單依序經 `UiText::AddFallbackFont` 加進 world_ui 的 UiText。選項 `DefaultFontsOptions::fallbacks` 的預設是 `Fonts()`。
   - 兩部分要分成兩個 target 還是一個，實作第 1 步照 `config/modules.csv` 的規則判。目的是讓 imgui plugin 只連位元組那一份，不連到 world_ui。
4. **誰用**：
   - **ImGui**：`WorldImguiOptions::font` 的預設改成 `DefaultFonts::Fonts()[0]`，`fallbackFonts` 的預設改成其餘的。拿掉 `Imgui::ToolFontBytes()`、`plugins/imgui/fonts/`，以及 `gyo_imgui` 的字型授權登記。
   - **world_ui**（遊戲的 gyo.ui、performance_overlay、ui_editor 預覽）：Module 在就自動有 fallback。文件指的字型仍是主字型，缺字才退到 Engine 的清單。gyo.ui 的資料契約不改。
   - **遊戲直接開 `TextContext` 的 HUD**：自己要的話用 `Fonts()` 的位元組加 fallback。這一批不改遊戲的程式（Q-F2）。
5. **作者怎麼換**（AGENTS §1.10）：
   - 不要 Engine 的字型：組合裡不放這個 Module，執行檔就不帶這些位元組（照 Bevy 關 feature）。
   - 換清單：設 `DefaultFontsOptions::fallbacks`。
   - 加自己的：`UiText::AddFallbackFont`。
   - 換 ImGui 的主字型：設 `WorldImguiOptions::font`。
   - 文件的主字型照舊由作者在 gyo.ui 指定。
6. **大小**：執行檔多出 BIZ 4.5 MB 加上 Q-F1 的字型。
   - 遊戲 client 現在本來就在內容裡帶一份 4.5 MB 的 BIZ；Q-F2＝A 時，這份仍在內容裡，執行檔又多出嵌入的一份。
   - 不畫 UI 的 Product（例：Match 伺服器）不放這個 Module，就不受影響。
7. **既有決定的變動**：
   - `performance-overlay-declaration.zh-Hant.md` 第 139 行「GYO 的 Engine 不帶字型（授權與大小）」由使用者的統一方案推翻。
   - overlay「沒給字型就是啟動錯誤」這一批不改（改成用 Engine 預設要改 overlay 的公開選項），列〈後續小事〉。

**實作後的形**（12-17，卡片判；經過見 dev_log）：
- World 的部分另立 Module `world_default_fonts`，照 `ui`／`world_ui` 的分法。這樣 imgui 只連字型的位元組那一份。
- `WorldImguiOptions` 的 `font`＋`fallbackFonts` 經純粹審查（D1）改成單一有序清單 `fonts`：第一個是主字型，其餘以 MergeMode 合併；清單空就用 Dear ImGui 自己的字型。上面第 4 點的兩個欄位以這個為準。
- Engine 的字型在 UiText 的 id 改成放入值的形式（`+default_fonts.<PostScript 名>`），不會和文件字型的 asset id 撞名（審查 B2）。
- 列了 Module 名單的 World（ui_editor 的文件 World、Object_PvP 的 client）要自己列 `world_default_fonts`，和 boot_logo 的規則一樣。上面第 4 點「Module 在就自動有」只對沒列名單的 World 成立。

**`fe6137fa0` 怎麼接**：

- `UiText::AddFallbackFont` 保留，是 world_ui 這一側的機制（Godot 的 `Font::set_fallbacks`）。
- `Imgui::MergeFontFromBytes`、`WorldImguiOptions::fallbackFonts` 保留，只改預設值（第 4 點）。
- 位置都不搬。

**Q-F1 補缺字的字型**（**下載要使用者明確同意**）：

| | 字型 | 取得 | 大小 | 取捨 |
|---|---|---|---|---|
| **A（推薦）** | Noto Sans CJK TC Regular（region subset，`NotoSansTC-Regular.otf`，CFF 輪廓），SIL OFL 1.1 | 下載兩個檔：`https://raw.githubusercontent.com/notofonts/noto-cjk/165c01b46ea533872e002e0785ff17e44f6d97d8/Sans/SubsetOTF/TC/NotoSansTC-Regular.otf`（該檔最後一次變更的 commit，2021-04-30）與 `https://raw.githubusercontent.com/notofonts/noto-cjk/a99a4354c68964f6bfac488d01010b1fb6d9178a/Sans/LICENSE`（4,301 bytes）。下載後記 SHA-256 | 5,683,368 bytes（約 5.4 MiB），進 git | 官方原檔、不經轉換。字形照台灣標準，涵蓋 Big5（未實測，下載後用主會話那 5,401 字驗）。`text` 的資料契約收 `OTTO`；ImGui 1.92 的 stb_truetype 讀 CFF（未實測，第 2 步測） |
| B | 同 A，用 fontTools 裁成 Big5＋常用符號的子集 | 除了 A 的兩個檔，還要在 Docker 裡裝 fontTools（照 12-12 Mac Docker 輕量工作的許可，不裝進本機 Python） | 未量（估 2 MB 左右） | 小，但不是上游原檔：裁的步驟要寫腳本、留在 repo，換版時重跑；裁掉的字一樣是缺字 |
| C | Godot 用的 `DroidSansFallback`（Apache 2.0，本機 `~/Code/GitHome/godot/thirdparty/fonts/DroidSansFallback.woff2`，1,192,544 bytes） | 不用下載字型，但 `text` 的契約不收 WOFF2（「font」契約第 1 條），ImGui 也讀不了，所以要轉檔：一樣得在 Docker 裡裝 fontTools＋brotli | 轉成 TTF 後未量 | 2010 年的字型，字形不分地區（「中日共用」字形） |

韓文、泰文、阿拉伯文等，A、B、C 都不涵蓋。玩家名稱裡出現時仍是 `.notdef`；要補就照 Godot 編輯器在清單後再加字型，另開卡。

**Q-F2 重複的字型檔怎麼收**：

| | 做法 | 碰到別卡的檔 |
|---|---|---|
| **A（推薦）** | 這一批只收工具那一份（拿掉 `plugins/imgui/fonts/`，Engine 那份成為唯一的嵌入來源）。遊戲兩份照舊，是作者選的內容字型；遊戲經 world_ui 自動得到 Engine 的 fallback。遊戲改用 Engine 的預設、刪掉兩份，另開卡 | 不碰。新增 `config/modules.csv` 一行，#525 也改這個檔，合併時解 |
| B | 這一批一併讓遊戲改用 Engine 預設、刪掉 `assets/object_*/fonts/` 與 `LICENSES/` 兩份。gyo.ui 文件要能指 Engine 的字型：依賴邊指到放入值，現在是 `ReferenceToAddedValue`（12-17 定案 A），所以要改 ui loader 的引用規則（上段，gyo.ui 的契約） | `assets/object_fps_pvp/asset_catalog.json`、`ui/pvp_game.json`（#474）、`ClientWorld.cpp`（#474、#499、#510、#523）；要等它們合併 |

**步驟與估時**（Q-F1＝A、Q-F2＝A）：

```text
統一字型（T4 內）
├─ 第 1 步  high｜default_fonts Module：嵌入、Fonts()、World 的部分、modules.csv、授權登記、測試、突變        3～4 h
├─ 第 2 步  high｜imgui／world_imgui 改用 Engine：拿掉 ToolFontBytes 與 plugins/imgui/fonts、改預設值          1.5 h
├─ 第 3 步  high｜顯示測試：「確認ボタン」加繁體字（說、啟、內、戶、她），UiText 與 ImGui 兩邊都沒有缺字；
│              Big5 常用字 5,401 個的覆蓋實測；預覽實機看一次                                              1.5～2 h
├─ 第 4 步  medium｜文件：default_fonts 的頁、text／ui／world_imgui／本宣告 L-4 改寫、dev_log                  1 h
└─ 第 5 步  high｜純粹 Code Review（Engine 機制：Fable／high）、修正、L1 三平台（補 macOS 那次）             2～3 h
```

- **加 9～11.5 h**。T4 的停止線 63 h 不變。
- 進度用牆鐘算：核准（12-16 19:15）到這次修訂約 15 h，多個子代理並行，所以不是工時；dev_log 的子代理時間合計也在線內。
- 不含已做完的 `fe6137fa0`（機制與測試）。
- Q-F1＝B 時加約 1.5 h（裁字的腳本與 Docker）。Q-F2＝B 時加約 4～6 h（ui loader 的引用規則＋遊戲兩處），而且要等別的卡合併。

**停止條件**（加在第 7.8.9 節之外）：

- `text` 的公開介面要改才放得進 Engine 的字型（例：`FontData` 要能不複製地包住嵌入的位元組）→ 停、回報。照現在的 `FromBytes(std::vector&&)` 會多複製一次，啟動時約 10 MB，先照做並記數字。
- ImGui 讀不了 Q-F1 的字型 → 停、帶版本與原始碼行號回報。
- 遊戲包因 `default_fonts` 的授權登記而失敗 → 停。

**要核准的**：

1. 統一方案的位置與形（第 1～7 點）。
2. Q-F1（推薦 A），以及同意下載 A 的兩個檔。
3. Q-F2（推薦 A）。
4. 估時加 9～11.5 h。

## 8. 停止條件

- 既有測試（gyo2 現有的；master 搬來的不算，第 7.2 節）的判定要改才過（不是輸入資料）→ 停、回報。
- 要改 `RenderCommands`、`RenderTextures`、`RenderTargets`、`TargetTextures` 的公開形狀才接得上 ImGui 或預覽 → 停（第 9 節：渲染 C1 正在改那一層）。
- ImGui 1.92 的貼圖契約做不到「繪製那半只讀抽出的資料」，或 context 的範圍做不到第 4.2 節第 2 點 → 停，帶版本與原始碼行號回報（SDL 宣告第 6.2 節的例外範圍要重寫）。
- `window`／`sdl_window` 要加的公開介面超出第 4.2 節第 9 點（兩個 `Message`）→ 停、回報。
- 移植中發現 gyo2 的 Module 缺一個工具非要不可的機制（例：`json` 沒有可變 DOM、Windows 的主控台要 `core/os` 新機制）→ 不自己補進 Engine，停、列選項交使用者。
- T1b 的授權告示（第 7.5 節第 7 點）：要改 `package_contract.py`／`validate_package.py` 的登記規則才放得進包 → 停；遊戲包因告示而失敗、且不是告示本身的錯 → 停、回報。取不到授權原文不停：記警告、登記〈後續小事〉（修訂 3，HANDOFF `v8-arch-gyo2-1211-license-missing-warns`；原本「ufbx 取不到就停」）。
- 任何一批超過估時上限 1.5 倍 → 停、回報（記憶 `time-box-and-decision-gate`）。

---

## 9. 和其他卡的重疊

| 卡 | 可能碰的 | 處理 |
|---|---|---|
| 渲染 C（#417）C1 | `RenderTextures`、`RenderCommands` 的基盤（批次表〈機制層總覽〉：C1 先落） | T0 只**用**這兩個與 `RenderTargets`／`TargetTextures`、不改形狀（32 位元索引就是為了不改）。T0 開工前 fetch＋merge gyo2；C1 先合併就照它的形 |
| 渲染 E0、F1（#418、#419） | 材質 shader、`ImageData` 的格式 | T0 的圖集用 RGBA8 的 `RenderTextures::Create`，不經 `ImageData`；開工時再查 |
| 存檔 #404、I4 #413、音效 #427、移動屬性 #425、過場 #416、空手揮拳 #397 | 遊戲層 | 沒有同檔。T3 不讀遊戲的檔（12-12 修訂 2：中間文件）；遊戲改 `gyo.anim_events` 的讀法時同步的是 AssetBuilder，不是 model_viewer |
| `window`、`sdl_window`（Q2＝A，加檔案對話框） | `engine/modules/window`、`plugins/sdl_window`、`docs/architecture/target/v2/window.zh-Hant.md` | 開工時查有沒有別卡在改；有就先列出來 |
| 發版流程（`prepare-release.yml`、`build/cmake/GyoAcceptance.cmake`） | T1b 第一次登記 release 工具：toolchain 列（`build-and-validate.yml`，不在 L1）開始組包 | T1b 開工時查有沒有別卡在改發版或 CI；記下 L1 時間差交主會話 |

---

## 10. 卡片判（可推翻）

| # | 判了什麼 | 根據 |
|---|---|---|
| L-1 | `ImDrawIdx`＝32 位元（imconfig） | `RenderCommands.hpp:126`、`GPUDevice.cpp:1347`、`imconfig.h:121`、`imgui_impl_sdlgpu3.cpp:104`；不改 `RenderCommands`（第 4.2 節第 3 點） |
| L-2 | **撤回**（修訂 1）。原判「3D 預覽＝整窗場景＋ImGui 疊上」的根據「master 的地圖編輯器本來就是整窗」不屬實（master 是左面板＋子視窗 `ImGui::Image`），而且和使用者 11-11 的 runtime-composition §3b 不同。改照 §3b（P4b，第 4.2 節第 7 點）；不另立題問使用者——§3b 已是使用者的決定，照它做也和 master 的版面一致，卡片沒有「整窗更好」的證據 | `M:tools/voxel_map_editor/src/window/EditorWindow.cpp:122`、`:134-136`、`:580-603`；`runtime-composition.zh-Hant.md:41` |
| L-3 | **改**（修訂 1）：T0 不建共用程式；選擇窗記帳與關窗提示 T1 先寫、**T2 抽成共用 plugin**（不是 `tools/tool_common/`）；名字與位置交主會話 | P13（架構師保留，`runtime-composition.zh-Hant.md:61`）；記憶 `no-shit-mountain` |
| L-4 | **12-17 第 7.8.12 節取代**（字型改由 Engine Module `default_fonts` 嵌入，工具經 `WorldImguiOptions` 的預設值用它）。原文：**改**（修訂 1）：工具的 CJK 字型（`BIZUDPGothic-Regular.ttf`，OFL，OFL 全文一起放，同 `assets/object_connect/LICENSES/` 的做法）放 `plugins/imgui/fonts/`、**建置時嵌進 `imgui` 函式庫**；不走資產（原判的 `assets/tools/` 不合 P7 的 `assets/<產品>/`，而且工具沒有掛內容的路，S6）；不讀遊戲的資產、不找系統字型 | Goxel `src/gui.cpp:385-414`＋`tools/create_assets.py`；`build/cmake/GyoContent.cmake:52-79`、`GyoGameProject.cmake:176`（只有遊戲掛內容） |
| L-5 | **改**（12-12，第 7.7 節修訂 2）：model_viewer 寫自己的中間文件 `gyo.model_events`；遊戲的 v2 由 AssetBuilder 產生。原判「v2 的寫法放 model_viewer、fixture 從遊戲複製、格式改版由改遊戲讀法的卡同步」不再適用；不搬進 Engine 不變 | 使用者 12-12 Q-T3′；P6 |
| L-6 | 每批一個 PR，T1 兩個（T1a、T1b） | P2「要盡快能用」優先於「少開 PR」；T0 之後每批都獨立可用 |
| L-7 | 批次表「待使用者定：`voxel_map_editor`…」那列已由 `-decisions-2026-11-26-night` (3) 定了（#354 合併），不再問；批次表那列由主會話改 | gyo2 HANDOFF `v8-arch-gyo2-decisions-2026-11-26-night` |
| L-8 | ImGui 只畫在一個相機：`ImGuiCamera` 指定的，沒指定就主視窗上 order 最大的 | 第 4.2 節第 6 點；`ui_render` 的 `UiRoot.camera`（`UiRenderModule.cpp:213-224`）；Bevy `UiTargetCamera`〔知〕 |
| L-9 | 檔案對話框的形：兩個 `Message`、欄位照 master、取消／失敗在 adapter 判、不做多選 | 第 4.2 節第 9 點；`Window.hpp` 的 `CopyToClipboard`；master `SdlPlatform.hpp:158-189` |
| L-10 | 每個工具一個執行檔：`gui` 是預設變體，同一個執行檔也收 CLI 子命令；`cli` 變體留給不要視窗的建置與測試。Windows 上 GUI 程式的主控台怎麼處理（只有 GUI 子系統時跑子命令看不到輸出；只有主控台子系統時雙擊會多開一個主控台視窗）在 T1b 定，要 `core/os` 新機制就照第 8 節停下 | 只有預設變體進包（`GyoToolRegistry.cmake:250-254`）；Windows 的影響未確認，T1b 在實機看 |

---

## 11. 待使用者定

### Q1　T0 之後先做哪個工具？——**已定：A**

**決定**（2026-12-04）：使用者選 A（音訊工具先）。原話「照建議」（回答 side chat 問的 Q1 A／B）。理由（side chat 轉述）：音訊工具範圍小，先把共用底座（ImGui、檔案對話框、寫 catalog）走一遍並驗證；#425 的移動聲音和素材清單缺的音效馬上要用它補。記錄在 gyo2 HANDOFF `v8-arch-gyo2-tools-port-q1-audio-first`（`a4f4ebfd4`）。這不是整份宣告的動工前核准。

以下是當時交使用者的選項，原樣保留。

使用者要「盡快能分擔」，但哪個工具最常被用是使用者才知道的事。

| 選項 | 先能用的 | 取捨 |
|---|---|---|
| **A（推薦）** audio → map → model → ui | 第一天：轉音效＋登記（CLI，T0 進行中就能先合併）；T0 後一兩天：音效 GUI | 最小（約 1.25k 行無頭邏輯照搬）、gyo2 的 `audio`／`WavLoader`／`sdl_audio` 已對齊（48 kHz PCM16）。素材盤點（`asset-inventory-research.zh-Hant.md`）有多個佔位聲音（例 S4 AK 換彈）等人做。地圖現在已能在 Goxel 畫、`import-gox` 進來（P12），編輯器晚一點不擋人 |
| B map → audio → model → ui（主會話原提案） | T0 後先有地圖編輯器 | 地圖編輯器最大（18～26 h）；但 Goxel＋`import-gox` 已能出圖，先做它的邊際收益較小，除非要在 gyo2 的方塊盤（形狀、朝向）上直接畫 |
| C T0 後 T1～T4 同時開四張卡 | 一週內四個都有 | 最快，但同時要使用者核准四個合併、審四份；T4 還要先寫子批宣告 |

### Q2　檔案對話框怎麼做？——**已定：A**

**決定**（2026-12-04）：使用者選 A（作業系統原生對話框）。原話「照建議」（回答 side chat 問的 Q2）。比過的：B 工具自己用 ImGui 畫檔案瀏覽器；C 不做對話框，路徑從命令列、文字框或拖放進來。理由（side chat 轉述）：三平台都是系統原生對話框，遊戲之後也能用；和剪貼簿、輸入法同一種做法；SDL 宣告 P10 已定「工具那批加」；Godot 也放平台層。記錄在 gyo2 HANDOFF `v8-arch-gyo2-tools-port-q2-native-dialog`（`8425eb23a`）。這不是整份宣告的動工前核准。

**修訂 1 的補充**：敵對式檢查（S3）指出一次性的動作該用 `Message`、不用每幀讀的請求資料，所以第 4.2 節第 9 點把「請求」也定成 `Message`（照 `CopyToClipboard`）。仍是 A 的做法（Engine 的 `window`＋`sdl_window` 用系統原生對話框），只是請求的形狀更細，不推翻使用者的選擇。

以下是當時交使用者的選項，原樣保留。

| 選項 | 做法 | 取捨 |
|---|---|---|
| **A（推薦）** Engine 的 `window` 加請求資料＋結果 `Message`，`sdl_window` 用 SDL3 的對話框 API 實作 | 和剪貼簿、輸入法同形（請求資料，Plugin 在 `Last` 讀）；SDL 的回呼可能在別的執行緒、可能回兩次，照 master 的登錄表收進佇列（SDL 宣告第 3.1 節） | 系統原生對話框，三平台一致；SDL 宣告已把它定為「Engine 的（平台差異）、工具那批加」（P10）。遊戲之後也能用。Godot 同樣放在平台層（`servers/display/display_server.h:513` `file_dialog_show`）；Bevy 本體沒有、生態用 rfd〔知〕 |
| B 工具自己用 ImGui 畫檔案瀏覽器（列目錄用 `core/io`） | 不動 Engine | 不是系統對話框（沒有最近位置、雲端資料夾）；四個工具共用一份 |
| C 不做對話框：路徑從命令列、文字框、拖放進來 | 最少 | 拖放還是要 `window` 加事件；給非工程師用不方便，和 P2 衝突 |

### Q3　工具要不要打包給沒有開發環境的人？——**已定：A**

**決定**（2026-12-04）：使用者選 A（四個工具的 `gui` 變體都 `packageable`、`release=true`）。原話「照建議」（回答 side chat 問的 Q3）。做法：走 `prepare-release.yml` 發版列車，授權告示照 SDL 宣告第 9.1 節。比過的：B 只有 ui_editor 打包（和 master 相同）；C 都不打包。理由（side chat 轉述）：要把任務分給沒有建置環境的人；P8 要求 release 工具三平台都有，四個工具都滿足。記錄在 gyo2 HANDOFF `v8-arch-gyo2-tools-port-q3-release-all`（`e04fc947c`）。這不是整份宣告的動工前核准。

**代價：發版不簽章**。主會話查過 gyo2 的 `.github/`、CMake、腳本，沒有 `codesign`／`notarytool`／`signtool`；本卡在 `e04fc947c` 上以 `git grep -i -E "codesign|notarytool|signtool" -- . ':!docs'` 複查，零命中。所以發出去的 app 未簽章，拿到的人要手動允許開啟。各平台（都是〔知〕，沒有實機查證）：Windows 的 SmartScreen 會警告、要按「仍要執行」；**Windows 11 的 Smart App Control 開著時直接擋、沒有繞過的按鈕**；macOS 15 拿掉了 Control＋點兩下開啟，要到「系統設定 → 隱私權與安全性」按「仍要開啟」或清掉 quarantine 屬性；Linux 要自己加執行權限。另外兩個分支都沒有 `.app` 包、Windows 的執行檔沒有 `WIN32_EXECUTABLE`，雙擊時可能多開一個主控台視窗（影響未確認，L-10）。**這張卡不加簽章**；要簽章另立任務。這張卡做的是：T1b 起每個工具的 README 寫各平台第一次開啟的步驟；**對外發第一版前，每個平台在乾淨的機器實開一次**（L2，第 6.1 節）。

以下是當時交使用者的選項，原樣保留。

使用者要「把任務分擔出去」；拿到工具的人可能沒有建置環境。master 只有 ui_editor 是 release 工具（`M:engine/config/tools.csv`）。

| 選項 | 做法 | 取捨 |
|---|---|---|
| **A（推薦）** 四個工具的 `gui` 變體都 `packageable`、`release=true`，走現有的 tools 發版列車（`prepare-release.yml`，`vYYYY.M.N`） | 每批把自己的工具登記成 release；授權告示（ImGui MIT、SDL zlib、FreeType、HarfBuzz、字型 OFL）照 SDL 宣告第 9.1 節末（授權告示）產生 | 別人下載就能用；P8 的規則要求三平台都有 release 工具——四個工具都三平台，滿足。代價：發版流程目前不簽章（見上方決定），未簽章的 app 要使用者手動允許開啟 |
| B 只 ui_editor 照 master 設 release，其他給會建置的人用 | 同 master | 分擔的對象若不會建置，音效、地圖工具交不出去 |
| C 都不打包，先只給會建置的人 | 最少 | 和 P2 衝突，除非分擔的人都在開發環境 |

### Q4　會寫 catalog 的工具（audio_editor、model_viewer）怎麼寫？——**已定：A**（12-12 D1 起 model_viewer 不寫 catalog，見第 7.7 節修訂 1）

> **2026-12-13 已被推翻**：使用者改選 B 的方向——Engine 的 `WriteCatalog` 加排版選項、工具整份寫回、刪掉工具手寫的 JSON 掃描（gyo2 HANDOFF `v8-arch-gyo2-1213-508-catalog-write-a`，#508 實作）。哪些工具該寫 catalog 另見 `v8-arch-gyo2-1213-tools-interaction-research` 與研究文件 `tools-interaction-research.zh-Hant.md`（#511）。下面是當時的紀錄，不改。

**決定**（2026-12-04）：使用者選 A（工具只插入那一行，照 master；寫完用 `ParseCatalog`／`ValidateCatalog` 讀回當對齊）。原話「照建議」（回答 side chat 問的 Q4）。比過的：B 改 asset 的 `WriteCatalog`，固定一行一個條目；C 工具不寫入，只印出條目讓人自己貼。理由（side chat 轉述）：不動 Engine、diff 只有一行；排版是工具的知識（P6），格式對錯由 asset 判；格式改了對齊測試會先紅。記錄在 gyo2 HANDOFF `v8-arch-gyo2-tools-port-q4-insert-line`（`dffe17130`）。這不是整份宣告的動工前核准。

以下是當時交使用者的選項，原樣保留。

gyo2 的 `WriteCatalog` 把整份重排成緊湊 JSON（`Catalog.cpp:385`）；repo 的 catalog 是一行一個條目（例 `assets/object_fps_pvp/asset_catalog.json`）。工具若直接用它寫，每次登記都會讓整份 catalog 的 diff 變成全改。master 是只插入那一條、其他位元組不動（`M:framework/bindings/json/…/CatalogText.hpp`）。

| 選項 | 做法 | 取捨 |
|---|---|---|
| **A（推薦）** 工具只插入那一條（照 master），寫完用 `ParseCatalog`／`ValidateCatalog` 讀回當對齊 | 插入的文字形式是工具的知識（P6）；格式的對錯由 asset 判 | 不動 Engine；diff 只有一行。`asset` 的格式若改，對齊測試會先紅 |
| B 改 `asset` 的 `WriteCatalog`：輸出固定成一行一個條目 | 動 Engine Module 的輸出（公開行為） | 所有寫 catalog 的人一致；但「排版」是工具的需求，放進 Engine 違反 P6 的精神 |
| C 工具不寫 catalog，只印出要加的條目（同 gyo2 `voxel_map_editor catalog`） | 人自己貼 | 最簡單、和現有地圖工具一致；但給非工程師用要多一步，和 P2 衝突 |

---

## 12. 不做

- 不建 master 的 `framework/` 層；不帶 `RenderBackendSDL`、`ToolFrameworkPreview` 的離屏讀回（P5）。
- 不改 `RenderCommands`、`RenderTextures` 的形狀（第 8 節停止條件）。
- 不做場景／出生點編輯器（#422：場景是遊戲的格式，另一條線）。
- 不改 `gyo.voxel_grid`、`gyo.voxel_map` 的格式（地圖圖層要改格式，另交使用者）。
- 不做 Goxel 的材質、光照、算圖、匯出面板（`src/gui/app.c:85-90` 的 Material／Light／Render／Export）：地圖的外觀在遊戲裡定。
- 不帶量測命令（`measure-preview`、`measure-map`），大地圖 S5 要時再帶。
- 不加簽章與公證（第 11 節 Q3 的代價；另立任務）。
- 不做拖放開檔（`input`／`window` 沒有 drop 事件，master 的 audio_editor 也只有對話框；N3）。
- 不做檔案對話框的多選（第 4.2 節第 9 點）。
- 不接 SDL 宣告留給 K 的三個原始碼掃描（第 13.3 節：交回主會話）。

---

## 13. 敵對式檢查的處理（修訂 1）

檢查者 Opus／high，受檢 head `7a121821d`，只給宣告、開卡原話與程式碼；全文在主 checkout 的 `build/evidence/gyo2-tools-port/adversarial-1204.zh-Hant.md`（不進 repo）。卡片逐條對過原始碼：B1、S1～S12 的證據都屬實（S3 引的 master `SdlPlatformNative.hpp` 實際路徑是 `engine/platform/sdl/native/include/…`，已更正）；nit 照列。

### 13.1 blocker 與 should

| # | 指出的事 | 處理 | 理由 | 改在哪 |
|---|---|---|---|---|
| B1 | `CameraPhase::Overlay` 是每個相機的 phase，`imgui_render` 沒依賴 `camera_render`、文件 World 沒相機；ImGui 綁哪個相機沒定 | **採納** | `Compose.hpp:35-46`、`UiRenderModule.cpp:119-124` 屬實；沒有相機就一個 pass 都產不出 | 第 4.2 節表、第 5、6 點；T0-d、T0-h；L-8 |
| S1（主會話升 blocker） | L-2 根據不屬實、和 §3b 不同 | **採納：照 §3b，不立 Q5** | master 確實是面板＋子視窗；§3b 是使用者的決定，現有機制（`RenderTargets`→`TargetTextures::Find`、相機 order）就做得到，不必改 `RenderCommands`；卡片沒有「整窗更好」的證據，所以不交題 | P4b；第 4.1 節 master 列；第 4.2 節第 7 點；第 5.2、5.3 節；T0-i；L-2 撤回 |
| S2 | HID 鍵碼照實體位置，和官方後端（字母照 keycode）不同 | **採納** | `imgui_impl_sdl3.cpp:211-343`、`Input.hpp:84-94` 屬實 | 第 4.2 節第 1 點；T0-a；`tools-imgui-key-by-position` |
| S3 | 對話框介面沒定形、突變放錯層 | **採納（五點全收）**；另外不做多選 | 一次性動作照 `CopyToClipboard` 用 `Message`；欄位照 master；取消／失敗在 adapter 判；`window` 的文件同步。多選 master 沒有、沒有點名的 Feature | 第 4.2 節第 9 點；T0-g；第 9 節；L-9 |
| S4 | Q4＝A 落實不完整：master 是新增或更新、要保留其他欄位；跨 catalog 唯一要 `ReadContent` | **採納** | `CatalogText.hpp:19-28`、master 測試 `:220-234` 屬實 | 第 5.1 節；第 7.2 節 T1 |
| S5 | L-4 和 T3 的 fixture 自相矛盾；格式 owner 沒對照 §4 | **採納** | 遊戲的讀法寫在 `ClientWorld.cpp` 裡，對齊只抓得到 fixture | 第 5.3 節；L-5；P14；第 13.3 節 |
| S6 | Q3＝A 的落實與代價不夠 | **採納，第 3 點部分採納** | 1：字型改成嵌入（L-4），工具不需要自己的內容根，就不用開 `gyo_attach_content` 給工具；2、4、5：放進 T1b 與 L-10、Q3 的代價；3：CI 的時間成本現在沒有數據，不先估，T1b 登記前後量了交主會話；每個工具的驗收契約（`checks.json`）放進各批完成條件 | 第 4.2 節第 4 點；第 6 節、第 6.1 節；第 11 節 Q3；L-4、L-10 |
| S7 | K 留下的三個原始碼掃描與「tools 線要不要實機證據」沒接也沒交回 | **第 1 點交回主會話；第 2 點這張卡接一部分** | 見第 13.3 節 | 第 13.3 節；第 6.1 節 T0；第 12 節 |
| S8 | 全域 context 的例外範圍沒寫清（誰建刪、`SetTexID`、`TexRef` 的指標） | **採納** | `imgui.h:3477`、`:3504-3506`、`:3875-3877` 屬實 | 第 4.2 節第 2 點；T0-e、T0-j |
| S9 | 「master 測試一起搬、判定不改」和要改寫的部分相衝 | **採納** | CLI 參數、`"texture"`→`"image"` 確實會改判定 | 第 7.2 節；第 8 節第一條 |
| S10 | L-3 和並行開卡、架構師保留相衝 | **採納** | §4 的保留要求進共用 plugin | 第 4.2 節第 8 點；第 6 節的順序；L-3；P13 |
| S11 | 沒有每批完成條件、沒提 dev_log | **採納** | — | 第 6.1 節 |
| S12 | T2「測試讀表」殺不死錯的鍵 | **採納** | — | 第 7.2 節 T2；`tools-map-key-swapped` |

### 13.2 nit

| # | 處理 | 改在哪 |
|---|---|---|
| N1 遊戲的 `RegionPictureOf` 工具不能呼叫 | 採納：T2 自己寫約 20 行 | 第 3.3 節；第 5.2 節 |
| N2 批次表行號會漂 | 採納：改寫列的開頭或 HANDOFF id | 檔頭依據；P8；第 5.3 節；L-7 |
| N3 沒有 drop 事件 | 採納：第 1 節改成對話框；拖放列入不做 | 第 1 節；第 12 節 |
| N4 三列的依賴和 SDL 宣告第 9.1 節不同 | 採納：註明偏離與理由 | 第 4.2 節開頭 |
| N5 `world_imgui` 少 `world_time`；字型要 `world_asset` | 部分採納：加 `world_time`；字型改嵌入後不需要 `world_asset`（要讀模型、聲音的工具才加） | 第 4.2 節表、第 5 點 |
| N6 `imgui.ini` 寫目前目錄 | 採納：`UserDataDirectory` | 第 4.2 節第 10 點；T0-l |
| N7 `content.json` 可列多份 catalog | 採納：已在的那份、`--catalog`、預設第一份 | 第 5.1 節 |
| N8 T1 實為兩個 PR | 採納 | 第 6 節；L-6 |
| N9 Linux 對話框要 portal 或 zenity | 採納（〔知〕）：`Failed` 要顯示 | 第 4.2 節第 9 點 |
| N10 ui_editor 測試數 | 採納：T4 列清單時照實數 | 第 3.1 節 |

### 13.3 交回主會話的事

1. **S7 第 1 點：SDL 宣告排在「子批 K 的 scenario 通過後」立的三個原始碼掃描**（`engine/` 不 include `plugins/`、不含 SDL 標頭；SDL 只被 `plugins/sdl*` PRIVATE 連結；SDL-1 的 adapter include 界線；`sdl-declaration.zh-Hant.md` 第 9.1 節「AGENTS §3 的守衛時期」那一點）。**卡片建議：交回主會話，不在這張卡接。** 理由：
   - 這三條守的是 SDL-1 與層的界線這些寫明的契約（不屬於「防誤用的守衛」，該立），但不是工具的契約。
   - K 取消後，原本的觸發點「K 的 scenario 通過」最接近的是「T0 合併」（第一個 ImGui 跑在 SDL 上的產品）。建議主會話把觸發點改成 T0 合併後，另開一張小卡或交 SDL 那條線。
   - T0 已是上段的大批（18～26 h）；再加三個掃描、它們的正例與突變，第一個工具會晚交。而且這些掃描改的是 `tests/common` 的守衛，和其他卡撞的機會比工具目錄大。
   - 這張卡做的：T0 合併時在 PR 與 HANDOFF 寫「觸發點到了」。
   - **主會話的處理**（12-04）：照建議，T0 合併後另開小卡。
2. **S7 第 2 點：「tools 線不需要實機證據」的現行規則要不要改**（原本交給 K 的宣告）。**卡片建議：這張卡只接一部分，規則本身交回主會話。** T0 的完成條件加「Windows 實機按一次 IME」（L2）——候選窗和組字的位置是 CI 看不到的（記憶 `ci-is-primary-standard`：實機只做 CI 做不到的）。規則本身要不要改是規則的事，這張卡不改。
   - **決定**（2026-12-04）：使用者選 A。原話「A，轉給主會話」。**規則本身不改**；只在 T0 完成條件寫一次例外「Windows 實機按一次輸入法」（第 6.1 節 T0 列）；之後遇到 CI 真的看不到的同類項目，比照寫成該批完成條件的例外（第 6.1 節開頭）。比過的：B tools 線凡碰到 OS 原生 UI 都要實機證據。記錄在 gyo2 HANDOFF `v8-arch-gyo2-tools-real-machine-rule-a`。這不是整份宣告的動工前核准。
3. **共用 plugin 的名字與位置**（P13、L-3）：架構師保留的那條是主會話的；T2 的設計審查前帶候選交主會話。
   - **主會話的處理**（12-04）：照這樣，T2 設計審查前帶候選，主會話交架構判斷。
   - **定了**（使用者 12-11，HANDOFF `v8-arch-gyo2-1211-imgui-tool-window`）：`imgui_tool_window`（T2 先以 `tool_shell` 提交，同一 PR 改名搬位置）。
4. **`gyo.anim_events`／`gyo.event_sounds` 的同步分工**（第 5.3 節、L-5）要不要登記到 `docs/cross-component-rules.md`：交主會話（由圖書管理員維護）。12-12 修訂 2 起同步的一方改成 AssetBuilder（中間文件 → v2），model_viewer 不再跟遊戲的讀法。
   - **主會話的處理**（12-04）：留到 T3 落地時交圖書管理員。
5. **批次表三列要更新**：「待使用者定：`voxel_map_editor`…」已定（L-7）；「catalog 工具（audio_editor 寫，ui_editor、model_viewer 讀）…」不準（model_viewer 也寫；12-12 D1 起 model_viewer 不寫，見第 7.7 節修訂 1）；「K 已取消…ImGui 預設 16 位元索引…K 要定 `ImDrawIdx` 怎麼接」由 L-1 處理。
   - **主會話的處理**（12-04）：已改（`294218491`）。

### 13.4 有沒有新增要問使用者的題

**沒有。** S1 照使用者 11-11 的 §3b 做（不需要再問）；其他都是照原始碼、已定的原則與架構師保留修正。交回主會話的事列在第 13.3 節。
