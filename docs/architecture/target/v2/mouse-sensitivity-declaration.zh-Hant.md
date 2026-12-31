<!-- batch: old-architecture-target-v2 -->
# 事前宣告：滑鼠靈敏度（`v8-arch-gyo2-mouse-sensitivity`）

更新：2026-12-16。Owner：GYO2 主會話開的任務卡。**狀態：等動工前核准（上段，第 0 節；主會話 2026-12-16 同意上段判斷，交使用者核准）**。
來源：HANDOFF `v8-arch-gyo2-1216-settings-scope-b`、`-1216-500-validation-b`（使用者：「…之前也有測試反饋鼠標靈敏度需要調整，也需要增加。整個設定的頁面和層級、分類一起調整。」→「照建議，#500 選 B，範圍選 B」）。範圍 B：本卡只在現有設定頁加一項；設定頁的層級分類重整與開發者模式在 gyo2 搬 master 之後另開卡。

## 0. 分段、時間估計、模型

- 程式：`origin/gyo2` `d1f25accb`。
- **分段：上段。** 根據：Client 設定檔（`Settings.hpp` 開頭的 `{"version": 1, ...}`）是資料格式，本卡在它加一個欄位（navigator「データ形式に触れる」）；也是測試回報的缺陷修正。影響小（加一個可省略的欄位、不升版本，第 3 節），但照條文判上段，交使用者核准。
- 實作者：本卡 Opus／high。設計審查：Opus／high。純淨 Code Review：`pure-code-reviewer`，model 參數指定 Opus／high（遊戲層，不用 Fable；和實作同模型，報告寫明）。
- **時間估計：約 4.5 h**——設定檔與測試 0.75、`Controls` 接線與測試 0.75、設定頁（UI 文件＋`Screens.cpp`＋測試）1.25、dev_log／突變／文件 0.75、審查與 L1 1。超過 1.5 倍（6.75 h）或單一問題超過 2 h 就停下回報。

## 1. 先用例子講

玩家覺得準星轉太快：甩一下滑鼠，視角轉過頭。主菜單 →「設定」，多一列「マウス感度」的滑桿（顯示 `1.00`）。拖到 `0.50`、按「適用」：回到遊戲，同樣的手部動作視角只轉一半。設定存進 Client 設定檔，下次開遊戲照樣是 `0.50`。12-14 實機留下的舊設定檔沒有這一項：讀進來是 `1.00`（＝現在的手感），其他設定不受影響。

## 2. 現況（源碼）

- 常數：`present/HitFeedback.hpp:178` `MouseRadiansPerCount = 0.0025F`（每 count 0.0025 rad ≈ 0.143°）。
- **產品的使用處只有一個**：`src/present/Controls.cpp:97-98`（`Controls::Apply`，yaw／pitch）。`ClientWorld.cpp` 的 `ReadControls`（`:660` 起）把 `AccumulatedMouseMotion` 交給它；相機 `PlaceCamera`（`:883`）讀 `Controls` 的 yaw／pitch 再加晃動。
- `src/present/HitFeedback.cpp:226-227`（`present::ClientView::Turn`）：**產品沒有呼叫者**，只有 `tests/object_fps_pvp/HitFeedbackTests.cpp:160-206` 用它（`present::ClientView` 整個類別只在測試裡；`ClientExchange.hpp:133` 的 `ClientView` 是 `client::ClientView`，另一個型別）。見第 7 節。
- 測試：`ControlsTests.cpp:169-170`、`client/ClientTests.cpp:7050`（`TurnTo` 用常數換算滑鼠量）、`HitFeedbackTests.cpp:195-206`。工具（`tools/`）沒有用到。突變清單（`games/object_fps_pvp/docs/mutations.json`）沒有 `find` 落在上述各行。
- 設定檔：`Settings.cpp`（`EncodeSettings`／`DecodeSettings`，`kSettingsVersion = 1`）。先例：`performanceOverlay` 是後加的欄位，沒升版本，缺的時候用預設值（`Settings.cpp:70-75`，測試 `ClientTests.cpp:4675-4677` `[pvp-settings-overlay-old]`）。`DecodeSettings` 不看多出來的欄位，所以舊 Client 讀新檔也照常。
- 設定頁：`assets/object_fps_pvp/ui/pvp_menu.json` 的 `settings` canvas（四個按鈕列＋適用＋返回）；`Screens.cpp` 的 `SettingsEdit`（編輯中的值，按「適用」才生效並存檔）、`ShowSettings`、`SettingsActions`。
- Engine 的 UI 已有 `horizontal_slider`（`engine/ui/UiDocument.hpp:183, 214-228`：`binding`、`minimum`、`maximum`、`step`、`value_format`；`UiInteract.cpp:28-31` 量化與夾住、`:346-361` 指標拖曳、`:396-404` 鍵盤左右調整；動作的 payload 是數值）。**產品還沒用過**（只有 `tests/common/ui` 的契約與測試文件用）。

## 3. 別家

| | 單位 | 預設 | 範圍 | X／Y 分開 | 反轉 Y | 存在哪 |
|---|---|---|---|---|---|---|
| Bevy（`6a911653f`） | 倍率 × 基準：`RADIANS_PER_DOT = 1/180`（`bevy_camera_controller/src/free_camera.rs:59`），`yaw -= delta.x * RADIANS_PER_DOT * sensitivity`（`:403-405`） | `sensitivity: 0.2`（`:141`）＝0.00111 rad／count | 無 | 否（一個值） | 無 | `FreeCamera` 元件（控制器自己的設定），無設定檔 |
| Godot（`94fc09c`，編輯器 3D freelook） | 每像素幾度：`degrees_per_pixel = freelook_sensitivity * …`（`scene/debugger/view_3d_controller.cpp:392-393`） | 0.25°＝0.00436 rad | `"0.01,2,0.001"`（`editor/settings/editor_settings.cpp:1019`，inspector 的範圍提示；同檔 `base_speed` 另寫 `or_greater` 才允許超出） | 否（`:399-408` 同一值） | 有，另一個布林（`:398-402`；`editor_settings.cpp:1023`） | 編輯器設定（鍵值；`_initial_set` 給沒寫的鍵預設值） |
| 本專案現在 | 每 count 弧度，寫死 | 0.0025 rad | — | 否 | 無 | — |

兩家都是**一個值同時管 X 與 Y**；Bevy 用「倍率 × 固定基準」，Godot 用絕對角度。Source 系（`sensitivity` × `m_yaw`）本機只有 AI 相關的 6 個檔、沒有輸入程式，未查證，不列入。

## 4. 做法

1. **單位：倍率，基準留在 `MouseRadiansPerCount`**（照 Bevy）。`1.0`＝現在的手感，所以不改設定的玩家什麼都沒變、既有測試的數值照舊。玩家看到的是無單位的「1.00」，不用懂弧度。**X／Y 一個值、不做反轉 Y**（兩家的最小共通；反轉 Y 只有 Godot 有，沒人點名，放重整卡，第 7 節）。
2. **設定檔**：`ClientSettings` 加 `double mouseSensitivity = 1.0`；檔案的鍵 `"mouseSensitivity"`（同 `windowMode`、`performanceOverlay` 的 camelCase）。`EncodeSettings` 一律寫出；`DecodeSettings`：沒有這個鍵 → `1.0`；有但不是有限的正數 → 整份照現有規則判壞（同 `performanceOverlay` 不是布林時，`LoadSettings` 退回預設並說明原因）。**不升版本**：只加可省略的欄位、新舊 Client 互讀都成立（第 2 節先例）。`Settings.hpp` 開頭的格式說明同步加這一項。
3. **範圍只放在 UI**：檔案只要求「有限的正數」，滑桿的範圍 `0.10～3.00`、步進 `0.05`、預設 `1.00` 只寫在 `pvp_menu.json`。理由：範圍是設定頁怎麼呈現的選擇（Godot 的範圍也只是 inspector 提示），不是資料的正確性；同一組數字不寫兩處；手改設定檔寫 `5.0` 的玩家照樣能用（AGENTS §1.10）。對照（800 DPI）：`1.00`≈8 cm／360°（現在）、`0.10`≈80 cm、`3.00`≈2.7 cm；Bevy 預設約等於本專案 `0.44`、Godot 約 `1.75`。
4. **接到視角：`ControlsFrame` 加 `float mouseSensitivity = 1.0F`**，`Controls::Apply` 用 `motion × MouseRadiansPerCount × mouseSensitivity`；`ReadControls` 從 `Res<ClientSettings>`（每個 Frame World 都有）填入。和 Bevy 一樣在轉視角的那一步讀設定；每幀帶入、不在 `Controls` 留一份要同步的狀態，所以「適用」後下一幀就生效。
5. **設定頁**：`settings` canvas 在「パフォーマンス表示」與「適用」之間加一列 `horizontal_slider`（id `mouse_sensitivity`、動作 `pvp.mouse_sensitivity`、綁定 `mouse_sensitivity`，數值兩位小數，`focus_order` 跟著加），下方各列與面板往下挪（版面數字實作時定）。`SettingsActions` 收到 `pvp.mouse_sensitivity` 就把 payload 寫進 `SettingsEdit::edited`、`ShowSettings` 寫回綁定；按「適用」生效並存檔——**和其他四項走同一條路**，不另開特例，之後重整頁面時搬的只是 UI 文件裡的一個元素。
6. **不做**：暫停頁的調整、X／Y 分開、反轉 Y、ADS 倍率、DPI 換算——都是重整卡的事（第 7 節）。不改 Engine 與 Module。

## 5. 驗證

- 新測試（先寫、先失敗）：
  - 設定檔：往返保留 `mouseSensitivity`；舊檔（12-14 的形，沒有這一鍵）讀成 `1.0`、其他欄位照讀；`0`、負數、非數值判壞。
  - `Controls`：同樣的滑鼠量，`mouseSensitivity = 2` 的 yaw／pitch 變化是 `1` 的兩倍；pitch 照樣夾在上下限。
  - 設定頁（`ClientTests`，照 `[pvp-settings-…]` 既有的頁面測試）：送 `pvp.mouse_sensitivity` 的值 → 綁定變了、設定在按「適用」前不變；「適用」後 `ClientSettings` 與存檔都有新值；之後的滑鼠移動照新倍率轉。
- **既有測試的判定不改**：`ControlsTests.cpp:169-170`、`ClientTests.cpp:7050`、`HitFeedbackTests.cpp:195-206` 都在預設 `1.0` 下跑，數值不變。所以不需要改判定的五點檢證；實作中若有任何既有判定要改，停下、寫五點再交。
- 突變（D184 範圍 A）：新加的（`DecodeSettings` 的缺省與判壞、`EncodeSettings` 寫出、`Controls::Apply` 乘倍率的 yaw／pitch 兩處、`ReadControls` 填入、`SettingsActions` 的新分支）＋`find` 落在改動範圍的既有突變（目前查無，實作後再對一次）＋殺它的測試被改的。合併前完整重跑在 Linux 主機（`docker --context gyo-linux`，開 seed 前確認 `--filter name=seed` 沒有別的 seed、主機 CPU 合計 ≤16；seed 4 CPU／8 GiB、最多 2 段各 2 CPU／4 GiB）。
- 畫面：產品第一次用滑桿，本機開一次 Client 截設定頁（輕量，不跑重 GPU 量測），證據放主 checkout `build/evidence/v8-arch-gyo2-mouse-sensitivity/`。
- L1 三平台；dev_log 與實作同一變更。

## 6. 停止條件

- 時間：第 0 節。
- 滑桿在產品裡要動 Engine 或 Module（`ui`、`world_ui` 的繪製或互動不夠用）才能用 → 停下回報，不在本卡改 Engine。
- 任何既有測試的判定要改 → 停下，寫五點檢證再交。

## 7. 待開卡清單

| 項目 | 觸發條件 | 歸屬 |
|---|---|---|
| 暫停頁也能調靈敏度、X／Y 分開、反轉 Y、ADS 倍率等輸入設定 | gyo2 搬到 master 之後，且 #500 已合併（設定頁重整＋開發者模式卡開卡時一起評估，`feature-lines.zh-Hant.md` 遊戲流程線的待開卡） | 設定頁重整卡：主會話 2026-12-16 判併進 `feature-lines.zh-Hant.md` 遊戲流程線的「設定頁重整＋開發者模式」待開卡 |
| `present::ClientView`（`Reset`／`Turn`／`Present`／`Camera`）產品沒有呼叫者，只被 `HitFeedbackTests` 測；「晃動只到相機、不進送出的輸入」這條性質測的是副本，不是產品的 `PlaceCamera`（`ClientWorld.cpp:883`）。要嘛拿掉並把那條性質改測產品路徑，要嘛接回產品 | 下一次動 `present/HitFeedback.cpp` 或 `PlaceCamera` 的批；或下次 object_fps_pvp 的純淨 Code Review。本卡不動它（它照舊用基準常數，不受本卡影響） | 主會話 2026-12-16 判進批次表〈後續小事〉（觸發：下一次動 `present/HitFeedback.cpp` 或 `PlaceCamera` 的批，或下次 object_fps_pvp 純淨 Code Review） |
