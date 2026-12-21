<!-- batch: 2026_12_05_gyo2_ui_skip_element -->
# 2026-12-05 ui：只略過失敗的元素（`v8-arch-gyo2-ui-skip-element`，B2）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-fix-engine`（PR B，開向 `gyo2`）。作者 Opus 5.5／high。宣告：`docs/architecture/target/v2/required-assets-fix-declaration.zh-Hant.md`（在 PR A #433 的分支上；第 4.3 節 M1、第 6 節 B2 兩列）。

## 前提

1. 動工前核准：使用者在主會話說「#433 核准」（HANDOFF `v8-arch-gyo2-approve-433`）。B2 在核准範圍內。
2. 上段：`ui` 與 `world_ui` 的公開介面（`UiFrame`、`UiRootState` 多一個欄位），以及 ui 頁的條文。
3. 原則：錯誤只告訴外面發生了什麼。同一個 Module 裡缺字型、缺圖只略過那一個元素（`ui.zh-Hant.md` 4.4 節），缺 binding 卻讓整份不畫，標準不一致。

## 做了什麼

- `UiRuntime.cpp`：
  - 新增 `ReadsBindings(element, item, document, bindings)`：一個元素從 binding 與清單項目讀的東西（顏色、文字、值）逐一解析，第一個失敗的就是它被略過的原因。
  - `WalkElements`：每個元素先過 `ReadsBindings`，再 visit；任一個失敗，就略過那個元素、它的清單項目和子元素，寫進 `skipped`，兄弟元素照常繼續。函式從回傳 `UiResult<void>` 改成不回傳（走訪本身不再有失敗）。
  - 評估（`EvaluateInternal`）和組成（`ComposeInternal`）共用同一個走訪，所以「畫不畫」和「能不能點」由同一個判斷決定。
- `Compose`：`UiFrame::skipped`（元素 id、清單位置、`UiFailure`，照文件順序）。整份的失敗（視區不能用；背景色不在已由驗證擋掉）照舊回 `Err`。
- `Update`（簽名不變）：
  - 被略過的元素不在 layouts 裡，所以不會被點到；Tab 導覽跳過它們，全部被略過時焦點不動；焦點落在被略過的元素上時，不產生調整與確定的事件。
  - 正在編輯的欄位的 binding 不見（`FieldValue` 失敗），或欄位因為別的 binding（例：文字顏色的選擇）被略過時，結束編輯；同「binding 被改時丟棄編輯」（UI-4）。
- `world_ui`：`UiRootState::skipped` 每幀照 `Compose` 的結果寫；`failure` 只放整份的失敗。
- `UiRoot.hpp`、`UiRuntime.hpp` 的說明照新語意改寫。
- `ui.zh-Hant.md`：4.5 節的錯誤一行、4.6 節 System 第 4 點、第 9 節大廳第 8 點，照「整份／單一元素」分開寫（宣告點名的第 147、245 行，加上同語意的第 127 行）。

## 改判定（宣告第 6 節 B2）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| [ui-world-failure-not-drawn]（`WorldUiTests.cpp`「a failure stays in the root's state…」） | 失敗留在狀態、World 照跑 | 缺 binding 不再讓整份不畫 | 拆成兩案：（1）缺 binding：`failure` 沒有值、`skipped` 恰好一筆（field、`MissingBinding`）、按鈕照畫、field 不畫、Tab 跳過 field；（2）整份失敗（畫布不在）：`failure` 有值、`drawList` 空、只剩相機的 clear | 改後的兩案；突變 `ui-world-skipped-unwritten` |
| [ui-no-preview-fallback]（`RuntimeTests.cpp`） | 執行期不拿 preview 頂替 | `Compose` 不再回 `Err` | 改成：成功；`skipped` 非空且每筆都是 `MissingBinding`；繪製清單比有 binding 時少 | 改後的案例；突變 `ui-skip-untold` |

新增（`TextFieldTests.cpp`）：

- 「a field whose binding is gone is left out…」：binding 不見時編輯結束；`skipped` 一筆；field 沒有字形、按鈕有；點 field 不開始編輯（若沒有略過，`BeginEdit` 會失敗、`Update` 回 `Err`）；Tab 只在按鈕上，不會繞回 field；確定照樣按下按鈕（[ui-skipped-edit-ends]、[ui-skipped-no-hit]、[ui-skipped-no-focus]）。
- 「an edit ends when its field is left out for another binding」：文字顏色用 `select` 綁一個布林，拿掉它，編輯結束。

## 測試

- `gyo_ui_tests` 42／42、`gyo_ui_contract_tests` 27／27。
- 完整建置（`ninja -C build/target/_build/test`，全部目標）：沒有錯誤與警告。
- object_fps_pvp client（排除 `network*`）：130 案全過、2 skipped（產品的 UI 走 world_ui，行為沒有變）。

## 突變（`docs/architecture/target/v2/scripts/ui_mutations.json`）

- `find` 跟著新程式改寫：`ui-focus-no-wrap-forward`（焦點迴圈改寫）、`ui-binding-change-kept`（改成只拿掉「值變了」，保留「binding 不見」）。
- 新增：`ui-skip-ends-walk`、`ui-skip-untold`、`ui-skipped-still-focused`、`ui-skipped-edit-kept`、`ui-world-skipped-unwritten`。
- 結果：7／7 killed。
- 移除 `ui-failure-dropped`（拿掉 `ComposeUi` 把 `Compose` 的失敗寫進狀態）：重跑時存活，判定為等價突變。B2 之後 `Compose` 的整份失敗只剩視區不能用（背景色不在已由 `UiValidation.cpp:572` 擋掉），而同一幀的 `UpdateUi` 先檢查同一件事、已經寫好 `failure`，拿掉這一行，可觀察的行為不變。B2 之前它是靠「缺 binding 只在 `Compose` 失敗」殺的，那條路徑已經不存在。
- 實作途中拿掉一段程式：組成失敗時收回該元素已畫的部分。通過驗證的文件裡，組成不會畫到一半才失敗（負尺寸在畫任何東西之前就失敗，其他失敗只有引用不存在，而驗證已經擋掉），它沒有可以守的契約（AGENTS §3：不加防誤用的守衛）。

## 未跑／未確認

- 產品端（object_fps_pvp 的 `Screens.cpp` `WatchDocument`、`client_main` 的觀察）目前只讀 `failure` 寫 log，不讀 `skipped`。要不要記 log 由產品決定，不在本批（Engine）範圍；會轉告主會話。
- L1 三平台：推送後看。
