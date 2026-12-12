# 2026-12-12 工具移植 T3：model_viewer 與中間文件 `gyo.model_events`（`v8-arch-gyo2-tools-model`）

Owner：「任務卡」工具移植（主會話 2026-12-04 開）。分支 `claude/gyo2-tools-model-viewer`（開向 `gyo2`，draft PR #501）。作者 Opus 5.5／high。宣告：[tools-port-declaration.zh-Hant.md](../architecture/target/v2/tools-port-declaration.zh-Hant.md) 第 7.7 節（子批宣告修訂 2，加上修訂 3）。

## 前提

1. 動工：主會話轉來使用者的「核准 T3 動工」（HANDOFF `v8-arch-gyo2-1212-approve-t3-start`，gyo2 `f76de99c0`）。核准範圍是子批宣告修訂 2（`adc1a046a`）與第 7.7.3 節「放在哪裡」（`23b6c23c3`）；估時 18～25 h，停止線 37.5 h。
2. 基底：merge `origin/gyo2`（含 #496、#497）進來之後動工（`25b9fa606`）。
3. 中間文件：使用者定 Q-T3′（`v8-arch-gyo2-1212-t3-model-viewer-intermediate-doc`）。model_viewer 不讀也不寫 catalog，輸出自己的 `gyo.model_events`，用路徑引用檔案；轉成遊戲的 v2 是 AssetBuilder 的事。
4. shell：實作途中使用者定「T3 選 A，直接接 shell」（`v8-arch-gyo2-1212-t3-shell-a`），宣告修訂 3 改寫 M-7。

## 做了什麼

- 核心（`tools/model_viewer/`，`gyo_model_viewer_core`）：
  - `ModelEvents`：中間文件的型別、讀寫與單獨文件的檢查。錯誤的 detail 是位置，例如 `clips[0].events[1].seconds`。
  - `References`：存檔時把路徑轉成相對於文件的寫法，開檔時解析回來。用 OS 層的 `MakeAbsolute`、`SamePathComponent`。
  - `Files`：用 model Module 的 FBX loader 讀模型，用 audio Module 的 WAV loader 讀聲音。
  - `EventHistory`：undo／redo 存整份狀態；記住存檔時的狀態，判斷有沒有沒存的改動。
  - `Playback`：時鐘、`CrossedEvents`、`PreviewPose`；`MoveClip` 用 `BindByName`＋`Retarget`（M-5）。
  - `Sounds`：照遊戲的公式排試聽（M-9）；`SoundPlayback` 一輪只送一次；`PreviewSounds` 經 Product 的 mixer 播放。
  - `Viewer`：開檔與存檔、檢查對得上模型（`CheckAgainstModels`）、「找不到」的標示、檔案在別處被改過就不覆蓋存檔。
- shell 操作表（修訂 3，`Operations.hpp`）：16 個 `model.*` 操作。CLI 的 `info`／`roundtrip`、GUI 的選單、按鈕、對話框的回答都經表呼叫。播放不是操作。
- GUI（`gui` 變體，預設）：
  - 用 `imgui_tool_window` 的 Product。
  - 預覽：一台相機把每個 mesh 的 `Mesh3d` 畫進 render target，姿勢用 `SkinPose`；骨架疊在圖上，可以開關。
  - 時間軸：拖曳的標記只畫在滑鼠處，放開時呼叫一次 `model.move_event`，一次拖曳只有一步 undo。
  - 事件與聲音的面板；group 可以從同一份文件已經用過的裡面選（M-3）。
- 另外：`config/tools.csv` 加一列、`project.json`、`build/acceptance/model_viewer/checks.json`、README。
- 測試（`tests/model_viewer/`）：文件格式、路徑、編輯與存檔、播放、試聽排程、操作表、CLI（`CliTests.cmake`）、GUI smoke（不開視窗跑幾輪，預覽的 `Pass3D` 有 draw，ImGui 有 `Pass2D`）。
- fixture：
  - `animated_triangle.fbx`：從 master 複製（`81290f06c`）。
  - `nailer_v2.model_events.json`：把 nailer_v2 的出貨資料改寫成中間文件，給 AssetBuilder 當對照例。
- 宣告：
  - 第 7.7.3、7.7.4 節和實作對齊：檔裡空的 `events` 拒絕；排版是縮排 2；路徑在開檔時也查。
  - 修訂 3：M-7、估時、第 7.7.9 節。

## 和宣告不同的地方

- 排版：存檔用 `Json::Writer` 縮排 2、每個物件都展開；宣告的例子把事件壓成一行。讀的一方不依賴排版（第 7.7.3 節已補）。
- 骨架：M-5 寫「畫細方塊」；實作畫節點的點和接到父節點的線，疊在預覽圖上（ImGui 的 draw list，不另加 `Mesh3d`）。
- 預覽相機的 orbit 從 voxel_map_editor 的 `OrbitView` 複製一份精簡版（只有轉與縮放）。工具之間不互相依賴；要不要放進 `imgui_tool_window` 是第三個使用者出現時再判的事，見〈後續〉。

## 停止條件

- 出貨資料：nailer_v2 與 patchwood_ak 的 `anim_events`／`event_sounds` 都放得進中間文件（兩把的形狀相同；fixture 只放 nailer_v2）。沒停。
- 沒改 Engine 的公開介面，也沒改 `imgui_tool_window`。
- 時間：本會話的牆鐘時間從核准（18:43）起算。

## 驗證

（審查與 L1 之後補）

## 改判定的檢證：兩條突變的 `expect`

第一輪突變（`build/target/_build/model-cli`）裡，`tools-model-events-unsorted-kept` 與 `tools-model-gain-range` 判成 `wrong_failure`：測試失敗了，但失敗的訊息不是 `expect` 寫的那一句。這兩條 `expect` 是本批寫的，在第一輪之前沒有跑過。看了輸出之後改寫（commit `b80d6bdff` 裡是改後的版本）。

改前與改後：

| 突變 | 改前的 `expect` | 改後的 `expect` |
|---|---|---|
| unsorted-kept | `CHECK( refused(events) == "clips[0].events[1].seconds" ) is NOT correct` | 同一句 `CHECK(...)` 的 `THREW` |
| gain-range | `CHECK( refused(events) == "sounds.magazine_in.gain" ) is NOT correct` | 同一句 `CHECK(...)` 的 `THREW` |

突變下實際的輸出（重現檔見第 5 點）：

- 突變讓文件不被拒絕，所以 `tests/model_viewer/DocumentTests.cpp:106` 那個 lambda 裡的 `REQUIRE_FALSE(checked)` 失敗並拋出。
- 外面那一句 `CHECK(refused(events) == …)`（unsorted 在 `:113`，gain 在 `:135`）因此回報 `THREW`，不是 `is NOT correct`。

五點：

1. **原本守的性質**：
   - unsorted：順序錯的事件要被拒絕，而且錯誤指到 `clips[0].events[1].seconds`。
   - gain：增益超過 `kMaxGain` 要被拒絕，而且錯誤指到 `sounds.magazine_in.gain`。
   - 不過改前那一句只有在「拒絕了，但位置寫錯」時才會出現。這兩個突變都是讓檢查不拒絕，所以改前的 `expect` 本來就對不上這兩個突變。這是寫的時候的錯，不是行為變了。
2. **放寬的**：
   - 改後只認「這一句因為裡面拋出而失敗」，不再要求是位置比對不符。
   - gain 有兩句文字相同的 `CHECK`（`:135` 上限、`:137` 下限）。正規式分不出是哪一句。實際上 `:106` 的 `REQUIRE_FALSE` 是 fatal，在 `:135` 就結束這個測試案例，`:137` 不會跑到，所以只可能對到 `:135`。
3. **收緊的**：
   - 改後的 `expect` 只對到 `THREW`。`refused` 這個 lambda 只有一個地方會拋出：`REQUIRE_FALSE(checked)`，也就是文件沒被拒絕的時候。
   - 「不拒絕」這件事指到了確切的那一句，比對 `:106` 的 `REQUIRE_FALSE` 更具體：`:106` 是同一個測試案例裡所有 `refused(...)` 共用的。
4. **原本那條斷言是否仍有別的判定守住**：
   - 「錯誤的位置」這一半，由同一句 `CHECK` 在正常（沒有突變）的執行裡守住：正常執行時它比對 detail 字串。
   - 但沒有任何突變會讓檢查「拒絕了卻指錯位置」，所以位置字串的正確性沒有突變在檢驗。
   - 這是突變覆蓋的缺口，不是測試的缺口：測試有斷言，只是沒有突變去證明它抓得到。第 7.7.6 節沒有把「錯誤位置」列成獨立的決定，所以本批不加突變。如果要補，例如把 `At(eventAt, "seconds")` 改成指上一個事件的突變，交主會話判。
5. **根據與證據**：
   - 主 checkout（不進 git）的 `build/evidence/v8-arch-gyo2-tools-model/`：
     - `mutations-first-run.log`：第一輪 10/12 的輸出。
     - `wrong-failure-reproduction.log`：兩個突變各自套上後，只跑 `*rules of a document on its own*` 的輸出，有 `:106` 的 FATAL 與 `:113`／`:135` 的 `THREW`。
   - 改後兩條只重跑這兩個突變（`--only`）：2/2 killed。
   - 程式碼與突變清單是 `b80d6bdff` 的 `tests/model_viewer/DocumentTests.cpp:104-137` 與 `tests/model_viewer/mutations.json`。

## 後續

- 預覽的 orbit 相機：voxel_map_editor 與 model_viewer 各有一份；ui_editor（T4）也要時，再判要不要放進 `imgui_tool_window`。
