# 事前宣告：把 master 的 tools 移植到 gyo2（`v8-arch-gyo2-tools-port`）

任務卡（工具移植）2026-12-04。作者 Opus 5.5／high。只寫宣告；**動工前核准**由使用者在主會話說，核准前不實作。

**使用者原話**（2026-12-04，主會話）：「開一個任務卡，做工具移植，現在需要用工具，把任務分擔出去了。」——目標是**工具能用**（使用者自己或別人用工具做地圖、音效、UI、檢視模型），不是逐行搬。

**依據**：HANDOFF `v8-arch-gyo2-k-cancelled-port-master-tools`（K 取消、改移植 master 的 tools）、`v8-arch-gyo2-top-dirs-games-assets-tools`、`v8-arch-gyo2-big-map-source`、`v8-arch-gyo2-decisions-2026-11-26-night` (3)；SDL 宣告（`sdl-declaration.zh-Hant.md`）Q3＝(b)、P14、P22、P23、第 3.1 節「檔案對話框」列、第 6.2 節「ImGui 的全域 context」列、第 9.1 節 `imgui`／`world_imgui`／`imgui_render` 三列；`target/runtime-composition.zh-Hant.md` §3b；批次表（`rebuild-batch-plan.zh-Hant.md`）第 188、236、264、269 行。基底 gyo2 `91ecf06ed`。

**用詞**：「**卡片判**」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可推翻。〔知〕＝一般知識、這次沒用本機原始碼查證。master 的路徑寫 `M:`（`git show origin/master:<path>`）。

---

## 現況

（本節是這條線的持續記錄；每批開始、里程碑、停下時更新。）

| 批 | 狀態 | 備註 |
|---|---|---|
| 宣告 | 寫完，交主會話給使用者核准 | Q1～Q4 全定＝A（12-04，HANDOFF `v8-arch-gyo2-tools-port-q1-audio-first`、`-q2-native-dialog`、`-q3-release-all`、`-q4-insert-line`）；是否先做敵對式檢查待定；等動工前核准 |
| T0～T5 | 未開始（等動工前核准） | — |

---

## 1. 工具的例子

美術小林拿到一包槍聲 `.wav`（44.1 kHz、24 位元）。他開 **audio_editor**，拖進檔案，看波形、把頭尾的空白剪掉、音量調小一點，按空白鍵試聽，按「匯出」：工具寫出 48 kHz PCM16 的 `gun_shoot_ak.wav`，並在 `assets/object_fps_pvp/asset_catalog.json` 加一行 `{"id": "...", "type": "sound", "path": "..."}`。他把這兩個檔交 PR，遊戲讀得到，不必找工程師。

關卡設計小王開 **voxel_map_editor**，像 Goxel 一樣用滑鼠中鍵轉視角、`B` 筆刷、`T`／`R`／`G` 加／減／塗，畫一段街道，`Ctrl+S` 存檔：工具寫出 `gyo.voxel_grid`（原始格子）並烘成 `gyo.voxel_map`＋`gyo.voxel_region`（遊戲讀的格式，已在 gyo2）。

動畫師開 **model_viewer**，選武器的模型、播 `Reload`，在 1.887 s 加一個 `magazine_in` 事件、指一個聲音；工具寫出遊戲讀的 `gyo.anim_events`／`gyo.event_sounds`。UI 設計師開 **ui_editor**，拖拉 HUD 的元素、調錨點，存成 `gyo.ui` 文件。

這四個工具都是 gyo2 的 **Product**（和遊戲同形：文件 World＋渲染 World，Extract 單向；runtime-composition §3b），用的是 Engine 的 `input`／`window`／`render`，ImGui 是接在上面的第三方 Plugin。

---

## 2. 前提

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 移植 master 的 tools，不做 K（KeepTool＋ImGui） | 使用者 11-25（`-k-cancelled-port-master-tools`） | 全部 |
| P2 | 目標是「工具能用、能分擔工作」，不是逐行搬 | 使用者 12-04（本卡原話） | 拆批順序（Q1）、打包（Q3） |
| P3 | ImGui 是 Plugin（第三方）；接在 Engine 的 `input`／`window`／`render`，不碰 SDL、不用 ImGui 官方的 SDL 後端 | 使用者 11-16（Module／Plugin 定義）、11-23（SDL 宣告 Q3＝(b)） | 第 4 節 |
| P4 | ImGui 拆兩半：widget 那半是文件 World 的 System，繪製那半是渲染 World 的 System，draw list 經 Extract 過去；沒有影像回到文件 World | 使用者 11-11（runtime-composition §3b；SDL 宣告 P23） | 第 4.2 節 |
| P5 | 不帶 master 的 `ToolFrameworkImGui`、`RenderBackendSDL`（SDL_Renderer）、`ToolFrameworkPreview` 的離屏＋讀回 | P4 的後果（SDL 宣告第 3.2 節 `RenderBackendSDL` 列） | 第 5 節每個工具的預覽 |
| P6 | Engine 不承擔工具職能；工具經資料契約交接，自己持有知識＋對齊測試，可隨時更換 | 使用者（AGENTS §1.7；記憶 `engine-not-tool-duties`） | 目錄歸屬、格式擁有者（第 5 節） |
| P7 | 頂層 `tools/<工具>/`；資產 `assets/<產品>/` | 使用者 11-23（`-top-dirs-games-assets-tools`） | 第 6 節 |
| P8 | `config/tools.csv`：登記了 release 工具時才要求每個平台都有；`voxel_map_editor` 已登記、進 CI | 使用者 11-26（`-decisions-2026-11-26-night` (3)，#354 已合併） | 批次表第 269 行那一題**已定**，不再問；Q3 |
| P9 | 地圖編輯器的操作與互動照 Goxel（GPL-3.0，只讀設計不抄碼） | 使用者（記憶 `goxel-reference`） | T2 |
| P10 | 檔案對話框是「Engine 的（平台差異）」、工具回來時在工具那一批加 | SDL 宣告第 3.1 節「檔案對話框」列（修訂後 N-4；卡片判、主會話收） | Q2 |
| P11 | catalog 的格式歸 asset（`GYO::Asset` 的 `Catalog.hpp`）；登記政策歸工具 | asset 宣告第 15 節第 5 項、第 5.3 節 | T1、T3（Q4＝A） |
| P12 | 大地圖線不等這條（地圖來源 (d1)＋(c)＋(d2) 已定；Goxel 畫、`import-gox` 進來已能用） | 使用者 11-25（`-big-map-source`） | Q1 的取捨 |

---

## 3. 盤點：master 的四個工具與 gyo2 已有的

### 3.1 規模

| 工具 | master 行數 | GUI（ImGui）比例 | 無頭邏輯（可大半照搬） | master 的測試 |
|---|---|---|---|---|
| audio_editor | 約 2.0k | 約 33%（`M:src/AudioEditorWindow.cpp` 579） | 約 1.25k：`WavFile`、`Conversion`、`Edit`、`Waveform`、`ProjectFile`、`SoundExport`、`PreviewPlayer` | 19 個 doctest＋CLI 腳本＋依賴守衛（`M:tests/audio_editor`） |
| model_viewer | 約 3.4k | 約 37%（`ViewerWindow.cpp` 1024＋`PreviewMeasure`） | 約 1.7k：事件文件、歷史、事件檔、事件聲音、播放；預覽 370 行要重寫 | 33 個 doctest＋預覽 smoke＋CLI（`M:tests/model_viewer`） |
| ui_editor | 約 6.5k | 約 62%（`EditorApp*`、`PreviewAdapter` 715、`AssetPreviewContext` 374） | 約 2.4k：`CommandLine`、`DocumentSession`、`ElementSchema`、`GizmoMath`、`UndoStack`… | 13＋8 個測試函式、sRGB、CLI、Python 驗收（`M:tests/ui_editor`） |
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
| render target（之後畫進 ImGui 視窗的預覽） | `RenderTextures::CreateTarget`、`CameraTarget` | `RenderTextures.hpp:226`、`engine/modules/camera/include/engine/camera/Camera.hpp:57` |
| Extract 的範本 | `ui_render`：`ExtractUi` 掛 Extract、`QueueUiPasses` 進 `CameraPhase::Overlay` | `engine/modules/ui_render/src/UiRenderModule.cpp:81-84`、`:119-124`、`:237-251` |
| 3D 預覽 | `mesh_render`、`camera_render`；體素地圖轉 mesh：`voxel_map` 的 `ExpandVoxelChunk`／`ExpandVoxelPalette`（遊戲已用，`games/object_fps_pvp/src/client/ClientWorld.cpp:717-769`） | `engine/modules/voxel_map` |
| 音效 | `audio`（`Clip`、`Mixer`、48 kHz）、`WavLoader`（type `"sound"`）；`plugins/sdl_audio` | `engine/modules/audio`、`plugins/sdl_audio` |
| 模型、動畫 | `model`（`ModelData`、`Animation`、`CrossedEvents`）、`FbxLoader`（ufbx） | `engine/modules/model` |
| UI 文件 | `ui`（`UiDocumentCodec::Parse／Serialize`、`gyo.ui` v1～2、loader `"ui"`）、`world_ui`、`ui_render` | `engine/modules/ui/include/engine/ui/UiDocumentCodec.hpp:23` |
| 字型 | `text`（FreeType＋HarfBuzz，`FontData::Bytes()` 可給 `AddFontFromMemoryTTF`） | `engine/modules/text/include/engine/text/FontData.hpp:31` |
| catalog | `asset`：`ParseCatalog`／`ValidateCatalog`／`WriteCatalog`／`ReadContent` | `engine/modules/asset/include/engine/asset/Catalog.hpp:111-112` |
| 工具登記 | `config/tools.csv`、`build/cmake/GyoTools.cmake`、`tools/<工具>/project.json`（v2，`requires_games`） | — |

---

## 4. ImGui 接法（T0）

### 4.1 成熟實作的對照

| 實作 | 做法 | 出處 | 取什麼 |
|---|---|---|---|
| Dear ImGui 官方後端契約（1.92.5） | 平台後端餵 IO、渲染後端畫 `ImDrawData`；1.92 起 `RendererHasTextures`：渲染後端照 `ImTextureData` 的狀態（WantCreate／WantUpdates／WantDestroy）建、更新、刪貼圖；`ImDrawIdx` 預設 16 位元，可在 imconfig 改 `unsigned int` | master 建置目錄的 `imgui.h:1721-1722`、`:3113-3117`、`:3441-3484`；`imconfig.h:121`；`backends/imgui_impl_sdlgpu3.cpp:104`（從 `sizeof(ImDrawIdx)` 選索引寬）、`:318-406`（貼圖生命週期）、`:628-629` | 渲染那半照這個契約寫，只是終點是 `RenderCommands` 不是 GPU |
| Goxel（ImGui 1.91.4） | 自己的 `inputs_t` 餵 IO、自己的 GL 渲染器畫 draw list；字型圖集 `GetTexDataAsRGBA32` 上傳；16 位元索引 | `~/Code/GitHome/goxel/src/gui.cpp:332-370`、`:422-432`、`:659-694`；`src/inputs.h:62-69` | 「ImGui 接在自己的輸入與渲染上」是成熟做法；Goxel 沒做 IME（我們要做） |
| Bevy | 渲染側在 `ExtractSchedule` 唯讀拿來源 World 的資料，再在 `Render` 排 pass；UI 一路同形 | `~/Code/GitHome/bevy/crates/bevy_ui_render/src/lib.rs:245-298` | 兩半的切法；本機沒有 bevy_egui 原始碼，它「在 Bevy 上接 egui」的分段〔知〕 |
| Godot | 編輯器用自己的 Control GUI，不用 ImGui | `~/Code/GitHome/godot/editor/editor_node.h:125`、`:297` | 只當對照：不採用（會變成在 Engine 裡做工具 GUI，違反 P6） |
| master | `ImGuiShell`：ImGui 官方 SDL3 平台＋SDL_Renderer 後端，一個函式從 NewFrame 到 Present；自己畫輸入法的組字（ImGui 不畫）；系統字型合併日文 | `M:framework/bindings/imgui/…/ImGuiShell.cpp:41-124`、`:140-240`、`:283-289`、`:405-437` | **組字畫法與字型合併**照搬；「一個函式從頭到尾」照 P4 拆掉 |

### 4.2 形狀

三列，都放 `plugins/imgui/`（P3：ImGui 是 Plugin；`plugins/ink` 也是 FetchContent 的第三方，同形），登記在 `config/plugins.csv`。名字照 SDL 宣告第 9.1 節已寫好的三列。

| 列 | 種類 | 做什麼 | 依賴 |
|---|---|---|---|
| `imgui` | 函式庫（`library_only`） | ImGui 本體（FetchContent 釘 1.92.5，和 master 同版；imconfig 定 `ImDrawIdx`）＋共用的型別：抽出的 draw data、貼圖操作 | — |
| `world_imgui` | 來源側（文件 World） | 讀 `input`／`window` 的 `Message` 與狀態餵 ImGui IO；公開 set：`ImGuiBegin`（NewFrame）→ 工具的 widget System → `ImGuiEnd`（Render、把 draw data 與貼圖操作複製成一個 Resource）；寫 `TextInputRequest`、`WindowRequest::cursorIcon`、`CopyToClipboard`；畫組字 | imgui、input、window |
| `imgui_render` | 渲染側 | Extract：唯讀拿那個 Resource；照貼圖操作呼叫 `RenderTextures::Create／Update／Release`，把 ImGui 的貼圖 id 對到 `TextureId`；Queue：產一個 `Pass2D`（`view`＝邏輯大小，裁切由 `ClipToPixels` 換像素，不用 FramebufferScale）進 `CameraPhase::Overlay`，排在場景之後 | imgui、render、render_world |

要點：

1. **輸入**：`KeyboardInput` 的 HID 鍵碼對到 `ImGuiKey`、`KeyModifiers` 對到 `ImGuiMod_*`；`MouseWheel` 的符號和 ImGui 同向；`TextCommitted` → `AddInputCharactersUTF8`；`TextComposition` 存起來由 `world_imgui` 畫（同 master）；`KeyboardFocusLost`／`WindowFocused` → `AddFocusEvent`。`world_imgui` 的 System 排在 `input` 的公開 set（`kInputSet`）之後（`InputModule.hpp:29-35`；`world_ui` 同樣做法，`WorldUiModule.cpp:419-424`）。
2. **貼圖（1.92 動態貼圖）**：ImGui 要後端寫回貼圖狀態，但 Extract 對來源 World 唯讀。做法：`world_imgui` 在 `ImGuiEnd` 把 WantCreate／WantUpdates／WantDestroy 連同像素複製進 Resource、**自己**把狀態設成 OK；`imgui_render` 照抄的操作重放。貼圖 id 在渲染側配（同 `ui_render` 的 `UiAtlasTextures`）。這是 SDL 宣告第 6.2 節「全域 context 明列例外」要查版本寫清的那一點：**只有 `world_imgui` 碰 ImGui 的 context；`imgui_render` 只讀抽出的資料、不呼叫 `ImGui::GetDrawData()`**。圖集格式用 RGBA32（`RenderTextures` 只收 RGBA8）。
3. **`ImDrawIdx`＝32 位元**（卡片判，第 10 節 L-1）：`Pass2D::indices` 是 `uint32_t`，`sdl_gpu` 只綁 32 位元索引（`plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:1347`）。32 位元時 `IdxBuffer`、`VtxBuffer` 都整段複製，`RenderCommands` 不必多一種索引格式（不動 RD-1 與後端）。代價：抽出的索引多一倍位元組（一般畫面幾萬個索引、< 1 MB，未量）。仍設 `RendererHasVtxOffset`（`Draw2D::vertexOffset` 已有）。若之後要接只吃 16 位元的 ImGui 擴充，再在 `imgui_render` 轉。
4. **字型**：用 `text` 的 `FontLoader` 讀一個 CJK 字型資產，`FontData::Bytes()` 給 `AddFontFromMemoryTTF`（日文字形範圍照 master 合併）。字型檔放哪：第 10 節 L-4。
5. **工具怎麼組**：每個工具的 `main` 建自己的 `Product`：文件 World（`input`、`window`、`sdl_window`、`world_imgui`、工具自己的 System），渲染 World（`extractFrom` 文件 World；`render_world`、`imgui_render`、`sdl_gpu`，要 3D 預覽的再加 `camera_render`、`mesh_render`），要聲音的加 `sdl_audio`。和遊戲的 Client 同形（`games/object_fps_pvp/src/client/ClientWorld.cpp:2957-3036`）。
6. **3D 預覽**（卡片判，L-2）：地圖、模型的預覽是**整個視窗畫場景、ImGui 面板疊在上面**（Goxel、Blender 的做法），場景走 `camera_render`＋`mesh_render`，ImGui 是 Overlay。不用 render target、不讀回。畫進某個 ImGui 子視窗的預覽（`ImGui::Image` 引用 render target 的 `TextureId`，§3b 的形）留給真的需要的工具（ui_editor 的畫布若要，在 T4 加）。
7. **共用的工具程式**（卡片判，L-3）：T0 不建 `tools/common`。四個工具各自組 `Product`（約一百行）；第二個工具開始若有實際重複（例：catalog 登記政策、最近開過的檔），在那一批抽成 `tools/tool_common/` 函式庫（刪掉一個工具不影響其他，AGENTS §1.8）。
8. **檔案對話框**：Q2＝A（使用者 12-04 定）——Engine 的 `window` 加請求資料＋結果 `Message`，`sdl_window` 用 SDL3 的對話框 API 實作（系統原生對話框）。

### 4.3 和 Bevy 的接合點與膠水

- 偏離處：Bevy 生態的 egui 整合把 egui 的 context 放在 ECS 元件裡（每個視窗一個）〔知〕；我們照 P3 用 ImGui 的全域 context（明列例外）。膠水只在 `world_imgui` 一處（餵 IO、複製 draw data）。
- 一致處：兩半的切法、Extract 唯讀、渲染側配貼圖 id、Overlay 排在場景之後。

---

## 5. 每個工具：功能清單與搬法

搬法的三種：**照搬**（邏輯與測試幾乎不改）、**改寫**（因 gyo2 的 Module／資料契約要改）、**不帶**。

### 5.1 audio_editor（T1）

| 功能 | master 出處 | 搬法 |
|---|---|---|
| CLI `info <wav>` | `M:tools/audio_editor/src/Main.cpp:26-37` | 照搬 |
| CLI `convert <wav> --id --path`（轉 48 kHz PCM16、依 id 種子抖動、登記 `"sound"`） | `M:src/SoundExport.cpp`、`Conversion.cpp` | 轉換照搬；登記改寫成 `GYO::Asset` 的 catalog（Q4＝A：只插入那一行）；`--asset-catalog <file>` 改成從內容根讀 `content.json`（`ReadContent`）；`--id` 要過新的字元集 `[a-z0-9._-]` |
| WAV 讀（PCM 8／16／24／32、float32、單／雙聲道、任意取樣率） | `M:src/WavFile.cpp` | 照搬（工具自己的讀法；輸出交 `audio` 的 `WavLoader` 讀回當對齊測試） |
| GUI：波形、左右鍵定頭尾、增益、空白鍵播放／停、預覽音量 | `M:src/AudioEditorWindow.cpp`、`Edit.cpp`、`Waveform.cpp` | 編輯邏輯照搬；視窗改寫到 `world_imgui` |
| 預覽播放 | `M:src/PreviewPlayer.cpp`（`ClipBank`＋`SdlAudioOutput`） | 改寫：`audio` 的 `Clip`／`PlayRequest`＋`sdl_audio` Plugin |
| 專案檔（工具自己的 JSON） | `M:src/ProjectFile.cpp`（nlohmann） | 改寫到 `json` Module（yyjson 讀＋`Writer`） |
| 開檔／存檔對話框 | `M:src/AudioEditorWindow.cpp:229-283` | Q2 |
| 拒絕把專案存進資產根 | README | 照搬 |

### 5.2 voxel_map_editor（T2 最小可用版；T5 之後的）

gyo2 已有的 CLI（`build-map`、`verify-map`、`inspect`、`inspect-map`、`catalog`、`import-boxes`、`import-gox`、`synthesize`）原樣保留；`project.json` 加 `gui` 變體（預設），`cli` 保留。格式不變：工具寫 `gyo.voxel_grid`（工具自己的）、烘成 `gyo.voxel_map`／`gyo.voxel_region`（Engine `voxel_map` Module 是唯一的讀者與驗證者，工具寫完用它讀回）。只編幾何（#422「地圖是毛坯房」；場景物件、出生點在遊戲的 arena／scene 檔，不在這個工具）。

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
| 只重烘改到的 chunk、只重傳改到的 mesh；距離與視錐剔除 | — | `ChunkedMap.hpp:54`、`:59`；`PreviewScene.hpp`；`Visibility` | ✔ 照搬（預覽改走 `ExpandVoxelChunk`→`Mesh3d`，同 `ClientWorld.cpp:717-769`） | |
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
| CLI `models`、`info --model`、`roundtrip --events` | `M:tools/model_viewer/src/Main.cpp:27-42` | 改寫到 `asset` catalog 與 `model` 的 `ModelData` |
| 開內容資料夾、模型清單、3D 預覽、對準模型 | `M:src/ViewerWindow.cpp:621-626`、`:700` | 改寫：預覽走 `camera_render`＋`mesh_render`（L-2，整窗場景＋ImGui 疊上）；不帶離屏讀回 |
| 片段播放、時間軸 | `:812`；`Playback.cpp` | 邏輯照搬；取樣用 `model` 的 `Animation` |
| 事件編輯（新增、在播放頭加、刪、復原、關閉） | `:723-900`；`EventDocument`、`EventHistory` | 照搬 |
| 事件聲音（新、存、另存、刪） | `:439-550`；`EventSoundFiles.cpp` | 照搬邏輯；試聽走 `sdl_audio` |
| `gyo.anim_events`（v2）、`gyo.event_sounds` 的讀寫 | master 在 Engine（`M:engine/model/…/AnimationEvents.hpp:18-41`）與 framework | **改寫**：gyo2 這兩個格式的讀者是遊戲（`games/object_fps_pvp/src/client/ClientWorld.cpp:2607`、`:2680`）。照 P6，**工具自己持有寫法＋對齊測試**（拿遊戲出貨的檔當 fixture，寫出再讀回要一致），不搬進 Engine（卡片判，L-5） |
| 新事件檔、新事件聲音檔登記進 catalog（type `text`） | `M:src/EventFiles.cpp:83-126` | 改寫（Q4＝A：只插入那一行）。批次表第 236 行寫「model_viewer 讀」不準：它也寫 catalog |
| `measure-preview` | `PreviewMeasure.cpp` | 不帶（量測工具，要時再帶） |

### 5.4 ui_editor（T4）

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

---

## 6. 拆批與順序

```text
v8-arch-gyo2-tools-port
├─ T0  tools-imgui ｜ImGui 三列＋檔案對話框（Q2）＋字型＋清 GyoComponents ············ Opus／high
├─ T1  tools-audio ｜audio_editor：CLI 先、GUI 後 ········································ Opus／high
├─ T2  tools-map   ｜voxel_map_editor 最小可用版（Goxel 操作，第 5.2 節 T2 欄） ········ Opus／high
├─ T3  tools-model ｜model_viewer（3D 預覽、播放、事件與事件聲音） ······················ Opus／high
├─ T4  tools-ui    ｜ui_editor（先寫子批宣告：編輯模型、預覽畫到 render target） ········ Opus／high
└─ T5  tools-map-2 ｜地圖編輯器之後的（線、擠出、選取、移動、對稱、自由相機） ············ Opus／high
```

| 批 | 代號 | 上段／下段 | 依賴 | 估時 | 純粹 Code Review |
|---|---|---|---|---|---|
| T0 | `v8-arch-gyo2-tools-imgui` | **上段**：新的 Plugin 列、`window` 的公開介面（Q2＝A） | — | 14～20 h | Fable／high |
| T1 | `v8-arch-gyo2-tools-audio` | **上段**：寫 catalog（資料形式，Q4＝A） | T0（CLI 部分不依賴 T0，可先做） | 8～12 h | Fable／high |
| T2 | `v8-arch-gyo2-tools-map` | 下段（格式不變；只搬編輯核心與 GUI） | T0 | 18～26 h | Fable／high |
| T3 | `v8-arch-gyo2-tools-model` | **上段**：寫 `gyo.anim_events`／`gyo.event_sounds`、catalog | T0 | 14～20 h | Fable／high |
| T4 | `v8-arch-gyo2-tools-ui` | **上段**：編輯模型可能動 `json` Module | T0；先寫子批宣告交使用者 | 22～30 h | Fable／high |
| T5 | `v8-arch-gyo2-tools-map-2` | 下段 | T2 | 10～16 h | Fable／high |

- 每批：實作者、審查者（每批的設計審查）Opus／high；檢驗者跟實作者。純粹 Code Review 照 navigator 用 Fable／high。
- **順序**：T0 必須最先（其他都要 ImGui）。T0 之後照 Q1＝A：**T1 audio → T2 map → T3 model → T4 ui**（使用者 12-04 定）。T1～T4 各自只動自己的 `tools/<工具>/`、`tests/<工具>/`，**T0 合併後可以並行開卡**（各卡一個 PR）；會碰同檔的只有 `config/tools.csv`（各加一行，merge 時解）。
- **PR**：使用者記憶「PR 以功能線為單位、盡量少開」與「要盡快能用」相衝。卡片判（L-6）：**每批一個 PR**——T0 合併後第一個工具就能交出去用，不必等四個都好。
- T1 的 CLI（`info`、`convert`）不需要視窗，**可在 T0 進行中先做、先合併**，讓轉音效登記 catalog 第一天就能用（Q1＝A）。

---

## 7. 判定、測試、突變

測試在 `tests/<工具>/`（同 gyo2 的 `tests/voxel_map_editor`）與 `plugins/imgui/tests/`；突變照 D184（新的＋find 在改動範圍的），登記在各自的 `mutations.json`（例 `tests/voxel_map_editor/mutations.json`）。L1 只跑 `cpu|shader` 標籤，所以判定都寫成不開視窗、不要 GPU 的測試。

### 7.1 T0

| 判定 | 測試（外部可觀察） | 突變 |
|---|---|---|
| T0-a 輸入：每種 `input` 的 `Message` 進到 ImGui IO（鍵、修飾鍵、滑鼠、滾輪方向、提交的文字、失焦） | 文件 World 不帶 `sdl_window`，測試直接寫 `Message`，跑一輪，看 ImGui IO 與一個測試 widget 的結果（按鈕被按、文字框收到「日本語」） | `tools-imgui-wheel-sign`、`tools-imgui-mod-dropped`、`tools-imgui-text-ignored`、`tools-imgui-focus-ignored` |
| T0-b 請求：文字框聚焦時寫 `TextInputRequest{enabled, 位置}`、移開時關；游標形狀與複製寫成 `window` 的請求 | 同上，讀 `TextInputRequest`、`WindowRequest::cursorIcon`、`CopyToClipboard` | `tools-imgui-ime-never-off`、`tools-imgui-cursor-fixed`、`tools-imgui-copy-dropped` |
| T0-c 組字：組字中的字串畫在游標處 | 寫 `TextComposition`，看 draw data 多了那段字的頂點 | `tools-imgui-preedit-hidden` |
| T0-d 繪製：一個畫面變成一個 `Pass2D`；頂點、32 位元索引、每個命令的 `Draw2D`（裁切框、`indexOffset`、`vertexOffset`、貼圖）和 ImGui 的 draw data 一一對應；`view`＝邏輯大小 | 渲染 World `extractFrom` 文件 World，跑一輪，比 `RenderCommands` 與 draw data | `tools-imgui-clip-dropped`、`tools-imgui-vtx-offset-zero`、`tools-imgui-view-physical` |
| T0-e 貼圖：圖集第一次建、局部更新、刪掉都變成 `RenderTextures` 的操作；ImGui 的貼圖 id 對到 `TextureId` | 同上，看 `RenderTextures::Pending()`；換字型大小後看到更新 | `tools-imgui-update-as-create`、`tools-imgui-destroy-kept` |
| T0-f 繪製那半不碰 ImGui 的 context | 設計審查（不加守衛，記憶 `no-guards-against-misuse`） | — |
| T0-g 檔案對話框（Q2＝A）：請求→結果的 `Message`；取消、多選、篩選 | `window` 的資料測試；SDL 那段只在實機看（L2） | `tools-dialog-cancel-as-pick` |

### 7.2 T1～T5

- **照搬的部分**：master 的測試一起搬（audio 19、model 33、ui 約 21、map 的 `Editing`／`Tools` 測試），**判定不改**；只改呼叫的 API 名。這是「行為不變」的證據。
- **改寫的部分**各一組判定：
  - T1：輸出的 `.wav` 由 `audio` 的 `WavLoader` 讀得回（48 kHz、PCM16、聲道數）；catalog 登記後由 `ParseCatalog`／`ValidateCatalog` 讀得回、其他行的位元組不變（Q4＝A）；同 id 不同 type、同 path 不同 id 拒絕（登記政策歸工具）。突變：`tools-audio-rate-kept`、`tools-audio-catalog-reformat`、`tools-audio-dup-id-accepted`。
  - T2：一次筆刷只重烘碰到的 chunk；存檔後 `voxel_map` Module 驗證通過、`verify-map` 通過；Goxel 鍵位表（`T`／`R`／`G`／`B`…）由一張表決定、測試讀表。突變：`tools-map-rebake-all`、`tools-map-undo-stroke-split`、`tools-map-save-grid-only`。
  - T3：寫出的 `gyo.anim_events`／`gyo.event_sounds` 用遊戲出貨的檔當 fixture，讀→寫→讀一致（對齊測試）。突變：`tools-model-events-version`、`tools-model-time-rounded`。
  - T4：子批宣告時列。
- **GUI 的 smoke**：每個工具一個「不開視窗跑 N 輪」的測試（文件 World＋渲染 World，不帶 `sdl_*`），確認組得起來、產出 `Pass2D`。

---

## 8. 停止條件

- 既有測試的判定要改才過（不是輸入資料）→ 停、回報。
- 要改 `RenderCommands`、`RenderTextures` 的公開形狀才接得上 ImGui → 停（第 9 節：渲染 C1 正在改那一層）。
- ImGui 1.92 的貼圖契約做不到「繪製那半只讀抽出的資料」→ 停，帶版本與原始碼行號回報（SDL 宣告第 6.2 節的例外範圍要重寫）。
- 移植中發現 gyo2 的 Module 缺一個工具非要不可的機制（例：`json` 沒有可變 DOM）→ 不自己補進 Engine，停、列選項交使用者。
- 任何一批超過估時上限 1.5 倍 → 停、回報（記憶 `time-box-and-decision-gate`）。

---

## 9. 和其他卡的重疊

| 卡 | 可能碰的 | 處理 |
|---|---|---|
| 渲染 C（#417）C1 | `RenderTextures`、`RenderCommands` 的基盤（批次表〈機制層總覽〉：C1 先落） | T0 只**用**這兩個、不改形狀（32 位元索引就是為了不改）。T0 開工前 fetch＋merge gyo2；C1 先合併就照它的形 |
| 渲染 E0、F1（#418、#419） | 材質 shader、`ImageData` 的格式 | T0 的圖集用 RGBA8 的 `RenderTextures::Create`，不經 `ImageData`；開工時再查 |
| 存檔 #404、I4 #413、音效 #427、移動屬性 #425、過場 #416、空手揮拳 #397 | 遊戲層 | 沒有同檔。T3 讀遊戲的 `ClientWorld.cpp` 只為了寫對齊測試的 fixture，不改它 |
| `sdl_window`（Q2＝A，要加檔案對話框） | `plugins/sdl_window` | 開工時查有沒有別卡在改；有就先列出來 |

---

## 10. 卡片判（可推翻）

| # | 判了什麼 | 根據 |
|---|---|---|
| L-1 | `ImDrawIdx`＝32 位元（imconfig） | `RenderCommands.hpp:126`、`GPUDevice.cpp:1347`、`imconfig.h:121`、`imgui_impl_sdlgpu3.cpp:104`；不改 `RenderCommands`（第 4.2 節第 3 點） |
| L-2 | 3D 預覽＝整窗場景＋ImGui 疊上；畫進 ImGui 子視窗的 render target 預覽只在 T4 需要時加 | Goxel（`src/gui.cpp`）、master 的地圖編輯器本來就是整窗；省掉離屏與讀回（P5） |
| L-3 | T0 不建共用工具函式庫；第二個工具出現實際重複時抽 `tools/tool_common/` | 記憶 `no-shit-mountain`、AGENTS §1.8 |
| L-4 | 工具用的 CJK 字型：放一份 `BIZUDPGothic-Regular.ttf`（4.5 MB，OFL）在 `assets/tools/fonts/`，四個工具共用、打包時帶；不讀遊戲的 `assets/object_*`（刪遊戲不能弄壞工具，AGENTS §1.8），不找系統字型（Linux 不一定有、要碰 OS 層） | master 找系統字型（`ImGuiShell.cpp:41-124`）；SDL 宣告第 9.1 節末的授權告示一起做 |
| L-5 | `gyo.anim_events`／`gyo.event_sounds` 的寫法放 model_viewer，對齊測試用遊戲的檔；不搬進 Engine | P6；gyo2 讀者是遊戲（`ClientWorld.cpp:2607`） |
| L-6 | 每批一個 PR | P2「要盡快能用」優先於「少開 PR」；T0 之後每批都獨立可用 |
| L-7 | 批次表第 269 行「tools.csv 待使用者定」已由 `-decisions-2026-11-26-night` (3) 定了（#354 合併），不再問；批次表那行由主會話改 | HANDOFF 第 389、395 行 |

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

以下是當時交使用者的選項，原樣保留。

| 選項 | 做法 | 取捨 |
|---|---|---|
| **A（推薦）** Engine 的 `window` 加請求資料＋結果 `Message`，`sdl_window` 用 SDL3 的對話框 API 實作 | 和剪貼簿、輸入法同形（請求資料，Plugin 在 `Last` 讀）；SDL 的回呼可能在別的執行緒、可能回兩次，照 master 的登錄表收進佇列（SDL 宣告第 3.1 節） | 系統原生對話框，三平台一致；SDL 宣告已把它定為「Engine 的（平台差異）、工具那批加」（P10）。遊戲之後也能用。Godot 同樣放在平台層（`servers/display/display_server.h:513` `file_dialog_show`）；Bevy 本體沒有、生態用 rfd〔知〕 |
| B 工具自己用 ImGui 畫檔案瀏覽器（列目錄用 `core/io`） | 不動 Engine | 不是系統對話框（沒有最近位置、雲端資料夾）；四個工具共用一份 |
| C 不做對話框：路徑從命令列、文字框、拖放進來 | 最少 | 拖放還是要 `window` 加事件；給非工程師用不方便，和 P2 衝突 |

### Q3　工具要不要打包給沒有開發環境的人？——**已定：A**

**決定**（2026-12-04）：使用者選 A（四個工具的 `gui` 變體都 `packageable`、`release=true`）。原話「照建議」（回答 side chat 問的 Q3）。做法：走 `prepare-release.yml` 發版列車，授權告示照 SDL 宣告第 9.1 節。比過的：B 只有 ui_editor 打包（和 master 相同）；C 都不打包。理由（side chat 轉述）：要把任務分給沒有建置環境的人；P8 要求 release 工具三平台都有，四個工具都滿足。記錄在 gyo2 HANDOFF `v8-arch-gyo2-tools-port-q3-release-all`（`e04fc947c`）。這不是整份宣告的動工前核准。

**代價：發版不簽章**。主會話查過 gyo2 的 `.github/`、CMake、腳本，沒有 `codesign`／`notarytool`／`signtool`；本卡在 `e04fc947c` 上以 `git grep -i -E "codesign|notarytool|signtool" -- . ':!docs'` 複查，零命中。所以發出去的 app 未簽章，拿到的人要手動允許開啟（macOS 的 Gatekeeper、Windows 的 SmartScreen 會擋或警告〔知〕）。**這張卡不加簽章**；要簽章另立任務。

以下是當時交使用者的選項，原樣保留。

使用者要「把任務分擔出去」；拿到工具的人可能沒有建置環境。master 只有 ui_editor 是 release 工具（`M:engine/config/tools.csv`）。

| 選項 | 做法 | 取捨 |
|---|---|---|
| **A（推薦）** 四個工具的 `gui` 變體都 `packageable`、`release=true`，走現有的 tools 發版列車（`prepare-release.yml`，`vYYYY.M.N`） | 每批把自己的工具登記成 release；授權告示（ImGui MIT、SDL zlib、FreeType、HarfBuzz、字型 OFL）照 SDL 宣告第 9.1 節末（授權告示）產生 | 別人下載就能用；P8 的規則要求三平台都有 release 工具——四個工具都三平台，滿足。代價：發版流程目前不簽章（見上方決定），未簽章的 app 要使用者手動允許開啟 |
| B 只 ui_editor 照 master 設 release，其他給會建置的人用 | 同 master | 分擔的對象若不會建置，音效、地圖工具交不出去 |
| C 都不打包，先只給會建置的人 | 最少 | 和 P2 衝突，除非分擔的人都在開發環境 |

### Q4　會寫 catalog 的工具（audio_editor、model_viewer）怎麼寫？——**已定：A**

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
