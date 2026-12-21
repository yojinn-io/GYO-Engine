<!-- batch: 2026_12_11_gyo2_tools_voxel_map -->
# 2026-12-11 工具移植 T2：voxel_map_editor 最小可用版與共用 plugin `imgui_tool_window`（原名 `tool_shell`；`v8-arch-gyo2-tools-map`）

Owner：「任務卡」工具移植（主會話 2026-12-04 開）。分支 `claude/gyo2-tools-voxel-map`（開向 `gyo2`）。作者 Opus 5.5／high。宣告：[tools-port-declaration.zh-Hant.md](../architecture/target/v2/tools-port-declaration.zh-Hant.md) 第 5.2 節、第 6.1 節 T2 列、第 7.2 節、第 7.6 節。

## 前提

1. 動工：主會話 12-11 轉來「開始 T2」（12-04 的動工前核准 `v8-arch-gyo2-1204-approve-428-416` 之內）。`package` label 當時仍待使用者定，T2 不依賴它（12-11 使用者選 B、主會話已建；#490 不貼）。
2. 基底：`origin/gyo2` `969ec95b8`（T1b #487 已合併）。
3. 共用 plugin 的名字：主會話判 A `tool_shell`。位置照已核准的 `plugins/`（plugin 不是 Engine；宣告第 4.2 節第 8 點排除了 `tools/tool_common/` 的形）；只有改放 `tools/` 側才要使用者定。
4. 預覽重建的對照：主會話轉來大地圖的研究（survey 第 2.4、2.9 節，大地圖宣告第 48 行），對照寫在宣告第 7.6 節第 7 點。

## 做了什麼

- 編輯的核心（`51bb54f49`）：`EditSession`（一次拖曳一步的 undo、整份取代）、`Pick`、筆刷與形狀、`MapPreview::TakeChanges`（只重烘碰到的 chunk 與鄰接 chunk）、可視範圍（`Visibility.hpp`）。
- `plugins/tool_shell`（從 audio_editor 抽出）：
  - 工具視窗的 Product（`ToolProduct.hpp`）與它的單元清單（`ToolProductUnits.cmake`）。
  - UI 相機、對話框的 tag 與記帳、等待中的小介面、關窗前的提示。
  - 測試在 `plugins/tool_shell/tests/`。
- `tools/voxel_map_editor` 的 `gui` 變體（預設）：
  - 視窗 `src/gui/EditorWindow.cpp`：照 Goxel 的鍵與工具（筆刷、形狀、雷射、吸取、平面），開新檔、開舊檔、匯入 `.gox`、存檔（格子與地圖一起寫）。
  - 預覽：一個 3D 相機把 chunk 的 `Mesh3d`（`ExpandVoxelChunk` 展開）畫進 render target，面板貼那張圖；拾取用 camera Module 的 `ViewportToWorld`。
  - CLI 多一個 `edit <grid> <map-dir>`。
  - `config/tools.csv` 改 `release=true`；`build/acceptance/voxel_map_editor/checks.json`；README（鍵表）。
- audio_editor 改用 tool_shell，刪掉自己的那份。

## 審查

- 設計審查（Opus／high，general-purpose，只讀）：blocker 0、should 3、nit 8。
- 純粹 Code Review：tool_shell 用 Fable／high（機制），voxel_map_editor 與 audio_editor 的 GUI 用 Opus／high（記憶 12-09 的試行）。tool_shell 13 點、voxel＋audio 12 點，都沒有 blocker。
- 抓到的實際錯誤：
  - Shape 開「stay on the start's plane」時，外框和寫進去的格子不同。
  - `DialogBook` 在 `Failed` 後一直等；SDL 只有 Windows 的退回路徑會再回答（`plugins/sdl_window/src/adapters/sdl/FileDialogs.cpp:38-40`）。
  - 預覽用 `RenderLayers=0` 藏 chunk，多一個相機就會被連帶藏掉。
- 處理見宣告第 7.6 節「審查的處理」的表。
  - 修了：上面三個錯誤、`CloseGuard` 的狀態、`closeWhenRequested`、`ImguiCamera`、`ToolProduct.hpp` 與單元清單、`unique_ptr`、雷射不吸方塊、Ctrl／Cmd、等待的小介面、tool_shell 的測試。
  - 記成 T5 的第一步：工具控制器（設計 S1）。主會話或使用者可推翻。
  - 登記後續：重烘的兩個判定者、`MapPreview` 的名字、整份複製、存檔的一致性、沒用到的 API。
  - 不改，附理由：其餘。
- 全量 ctest 時 `naming.guard` 抓到 tool_shell 的測試在檔案範圍用 namespace 別名（N1），測試改包進 `GYO::Plugins::ToolShell`。

## 驗證

- 本機（Intel macOS），`-DGYO_TOOLS="voxel_map_editor;audio_editor" -DBUILD_TESTING=ON`，預設變體 `gui`，審查修正之後：
  - ctest 全部 326 個過。修正前那一輪只有 `naming.guard` 不過（上面「審查」的最後一點）。
  - doctest：
    - voxel_map_editor：97 案、681880 條；GUI 4 案、178 條。
    - tool_shell：5 案、93 條。
    - audio_editor：43 案、9521 條；GUI 3 案、51 條。
- 突變（D184，三份目錄全跑）：
  - tool_shell 8/8 killed，新增 `tools-shell-dialog-failed-waits`、`-window-closes-itself`。
  - voxel_map_editor 60/60 killed，含 `tools-map-rebake-all`、`-undo-stroke-split`、`-save-grid-only`、`-key-swapped`。
  - audio_editor 40/40 killed。
- 視窗：在 Mac 上開 `edit` 看過面板、`Mesh3d` 預覽、平面格線與座標軸（截圖只留在暫存區，沒有提交）。
- `cli` 變體：另建 `build/target/_build/map-cli`，voxel_map_editor 的 2 個測試過（含 `edit_without_window`）。
- CI：PR #490 的 L1（run 48647801680）linux-x64、macos-arm64、windows-x64 全綠。

## 改名（12-11）

- 起因：使用者 12-11 先讓 #490 不合併（HANDOFF `v8-arch-gyo2-1211-490-hold-tool-ops-research`），研究工具的操作層與 MCP 後定：`shell` 留給 Engine 的命令層 Module（另開卡，`v8-arch-gyo2-1211-tool-shell-command-layer`）；這個共用 plugin 改名 `imgui_tool_window`，放 `plugins/imgui_tool_window/`，和 `imgui`、`world_imgui`、`imgui_render` 並排，是獨立 target，不併進 `imgui` 或 `world_imgui`（`v8-arch-gyo2-1211-imgui-tool-window`）。
- 做了：
  - 目錄、target（`GYO::ImguiToolWindow`、`gyo_imgui_tool_window`）、namespace（`GYO::Plugins::ImguiToolWindow`）、類別（`ImguiToolWindowPlugin`、`ImguiToolWindowOptions`）、登記名與 Resource／System 的名字、`config/plugins.csv` 的列，都照新名字改。內容沒動。
  - 突變 ID 改成 `tools-window-*`（find 與 expect 沒變）。
  - 工具裡的別名 `TS` 改 `TW`、`ToolProductOptions shell` 改 `toolWindow`；audio_editor `EditorWindow.cpp` 開頭註解的「the shell」改掉。
  - 用詞表（`rebuild-vocabulary.zh-Hant.md`）4.1 的 Plugin 列補通用規則：建在某個 Plugin 上的共用件，和那個 Plugin 放在一起、用它的名字開頭。
- 驗證（本機 Intel macOS，合併 `origin/gyo2` 之後）：
  - ctest 全部 329 個過（含 `imgui_tool_window.product`、`naming.guard`）。
  - 突變（D184：搬了檔、改了 ID 的只有這份目錄；find 都沒變）：`plugins/imgui_tool_window/tests/mutations.json` 8/8 killed。voxel 與 audio 的目錄，find 與殺它的測試都沒變，不重跑。
  - `cli` 變體（`build/target/_build/map-cli`）重建，voxel_map_editor 的 2 個測試過。
  - CI：見宣告的現況 T2 列。

## 後續

- 共用 plugin 的名字與位置：已定（見〈改名〉）。
- 工具控制器：T5 的第一步（宣告第 7.6 節）。
- 重烘的兩個判定者、`MapPreview` 的名字等：宣告第 7.6 節「登記後續」的列，合併後請主會話搬進〈後續小事〉。
