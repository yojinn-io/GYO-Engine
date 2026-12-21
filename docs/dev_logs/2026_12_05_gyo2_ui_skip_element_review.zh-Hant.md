<!-- batch: 2026_12_05_gyo2_ui_skip_element_review -->
# 2026-12-05 B2 純粹 Code Review 的回應（`v8-arch-gyo2-ui-skip-element`）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-fix-engine`（PR B #436）。作者 Opus 5.5／high。B2 本體見 [2026_12_05_gyo2_ui_skip_element.zh-Hant.md](2026_12_05_gyo2_ui_skip_element.zh-Hant.md)。

## 審查

- 審查者：`pure-code-reviewer`，Fable 5.2／high（作者是 Opus，模型分開）。
- 範圍：`git diff fdf230910..259595a36 -- engine tests`。prompt 只給範圍。
- 審查者自己說明：沒有建置、沒有執行，全部是讀程式碼推出來的。
- 共 7 項，加一項「沒有寫死」。下表每項寫「改／不改」與理由。

## 逐項

| # | 審查的指出 | 判斷 | 理由與做法 |
|---|---|---|---|
| 1 | 「被略過」有三種定義：hit 看 layouts（含子孫），focus／activate／edit 看 `skipped` 的 id（不含子孫），`Compose` 另有負尺寸一類而 `Update` 沒有。被略過的元素底下的按鈕仍可 Tab 到、Enter 觸發、欄位可編輯 | **改**（B2 自己造成的缺陷） | 讀碼確認屬實：`ui-no-preview-fallback` 以外沒有子孫的案例，所以沒抓到。做法照審查：`Update` 只問一件事「這個 id 在不在這一幀的 layout 裡」（`present`），hit、focus、activate、edit 全用它，`std::set` 的 skipped 集合拿掉。負尺寸的判斷從 `ComposeElement` 移到兩個走訪共用的 `ElementWalk`，評估與組成略過同一批 |
| 2 | `ReadsBindings` 是 `ComposeElement` 的影子：每種元素讀什麼寫兩處，結果算完丟掉、組成時再算一次；489 行靠前一步先跑過才敢 `.value()`；`visit` 失敗時已 push 的 quad 留著 | **改** | 照審查的 parse, don't validate：`ResolveElementReads` 回傳 `ElementReads`（顏色、文字、文字色、值），由走訪交給 `visit`；`ComposeElement` 只用它，不再對 binding 失敗，回傳改成 `void`；清單直接用 `reads.value`。`NamedColor`、`FontAssetOf` 的失敗由文件驗證保證不會發生（`UiValidation.cpp` 的 `ValidateNamedColor`、字型別名檢查；文件在 `Initialize` 驗過、之後不變），改成 `GYO_ASSERT`，和同檔 `EvaluateText` 的 placeholder 一樣。於是 `visit` 不會失敗，半畫的問題不存在，不需要截回 |
| 3 | `Update` 的編輯處理在略過判斷之前：被略過的欄位同一幀仍會收字、Enter 會送出 submit；`FieldValue` 失敗結束編輯是 skipped 的特例 | **改** | `Update` 一開始先求 layout，編輯的第一步就問 `present`：不在＝結束編輯（含 binding 不見、被別的 binding 略過、負尺寸）。原本 `FieldValue` 失敗那條特例刪掉，只留「值變了」的比較。新增同一幀「打字＋Enter」的案例 |
| 4 | `EvaluateLayout` 把 skipped 丟掉；`Update` 的 skipped 不對外；遊戲端 `Screens.cpp` 只看 `failure`；每幀狀態的重設分散三處 | **部分改** | (a) **改**：公開型別 `UiLayout{elements, skipped}`，`EvaluateLayout`／`EvaluatePreviewLayout` 回它（呼叫端 `client_main.cpp` 的 `HitAt` 與測試跟著改）。(b) **改**：`world_ui` 的 `ClearFrame` 一處清 `drawList`、`editArea`、`skipped`，`Prepare` 與 `ComposeUi` 都用它。(c) **不改**：`Update` 不另外輸出 skipped。兩個 System 用各自這一幀的 bindings，`Compose` 的那份才是畫出來的，`UiRootState::skipped` 存它就是「這一幀略過了什麼」；兩份走同一個走訪、規則相同，只有 bindings 在兩個 System 之間被改時才不同，那時以畫出來的為準是對的。(d) **轉主會話**：產品（`Screens.cpp`、`client_main`）沒有讀 `UiRootState::skipped`，以前缺 binding 會經 `failure` 記下，現在靜默。這是 object_fps_pvp 的事，不在 Engine 的 PR 裡改 |
| 5 | 略過持續時，每幀在 `Update` 與 `Compose` 各建一份帶字串的 `UiFailure`；template 元素逐 item 重複 | **不改** | `Update` 那份現在只用到 layout，但 skipped 由同一個走訪產生，為了省這份而給 `Update` 另一個走訪模式，等於把第 2 項剛合併的東西再分開。逐 item 一筆是有資訊的（`listItemIndex` 指出哪幾項），第 6 項的新案例正是鎖住它。成本是「binding 持續缺」的狀態下才有，屬於錯誤路徑 |
| 6 | 測試缺口：`listItemIndex` 沒斷言；沒有子孫的案例；沒有負尺寸、`EvaluateLayout` 遇到略過；`<`、`>=` 沒指明少了哪個；fixture 用字串取代 | **改**（最後一點不改） | 新增「an element left out takes its children with it」（負尺寸的父容器帶走子按鈕：layout、frame、update 三處一致；Enter 不觸發、Tab 繞過）與「an element of a list's template left out is told with its item」（`room_row` 0、1 兩筆、`outcome` 無項目）。`[ui-no-preview-fallback]` 改成比對略過的 id 清單、少的繪製數＝slider 的 4 個 quad；world_ui 的兩處改成 `== whole - 1`（空欄位只有背景）與換回同樣的值後 `== whole`。字串取代不改：`Replace` 找不到就 `REQUIRE` 失敗並印出要找的字串，脆但會明講；為此另寫 fixture 是重複整份文件。`Replace` 從 TextFieldTests 移到 `UiTestSupport.hpp` 共用 |
| 7 | 整潔：`ReadsBindings` 名字像述詞；`WalkElements` 8 個參數；`skipped.count` 四次；方向與模運算擠一行；preview bindings 三份 | **改** | 改名 `ResolveElementReads`；走訪改成 `ElementWalk`（不變的 document、bindings、visit、skipped 收成成員），外面用 `WalkCanvas`；集合已隨第 1 項消失；先算 `stride` 再 `(index + stride) % size`；`PreviewBindings(document)` 一處。審查順帶記的「焦點不在 order 裡時 Tab 從 0 起算、跳過第一個」是改動前就有的行為，不在本批，記在這裡 |
| 8 | 沒有新增寫死 | — | — |

另外刪掉 `ComposeContext::bindings`（組成不再自己讀 binding）、`Update` 開頭重複的視區檢查（`EvaluateInternal` 已做，同一個錯誤），按鈕／slider／欄位三處相同的狀態色選擇收成 `StateColor`。

## 負尺寸為什麼仍算略過

審查第 1 項只要求兩邊一致，沒有問負尺寸該不該是失敗。對照：Unity 的 `RectTransform` 允許負的 `sizeDelta`，畫不出來但不報錯；Godot 的 `Control` 尺寸會被夾到最小尺寸（不為負）。本批維持 B2 之前 `Compose` 的語意（負尺寸是失敗、告知），只是讓 `Update` 也照它。要不要改成「不是錯誤、只是畫不出來」，是另一個問題，不在這張卡的範圍。

## 改判定（宣告第 6 節）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `[ui-no-preview-fallback]` | 不從 preview 補值；缺的要告知 | — | 從「至少一筆、每筆 MissingBinding、繪製較少」改成「恰好 slider、list、outcome 三筆、都沒有項目編號、繪製恰好少 4」 | 改後的案例；`ui-skip-untold` |
| world_ui「element whose binding is missing」 | 只略過那個元素 | — | `<` → `+ 1 ==`；`>=` → `==`（換回原值） | 改後的案例 |
| `EvaluateLayout`／`EvaluatePreviewLayout` 的呼叫（golden、list items） | 版面與 master 逐位元相同 | — | golden 另外檢查 `skipped` 為空 | 改後的案例 |
| 新增：子孫、負尺寸、list 項目、同一幀打字＋Enter | 畫的＝能互動的；告知帶項目 | — | 四個新的判定 | 新案例＋突變 |

## 測試

- ui 44／44（新增 2 案）、contract 27／27。
- 全量建置：沒有 error、沒有 warning。
- object_fps_pvp client（排除 `network*`）：130 案全過，2 skipped（`HitAt` 的呼叫跟著 `UiLayout` 改）。

## 突變

- `find` 對不上新程式碼的 8 個，照新程式碼改寫，語意不變：`ui-text-not-scaled`、`ui-press-caret-end`、`ui-focus-no-wrap-forward`、`ui-binding-change-kept`、`ui-skip-ends-walk`、`ui-skip-untold`、`ui-skipped-still-focused`、`ui-skipped-edit-kept`（後者改成「編輯從文件找欄位、不看 layout」，`cases` 收窄到那一個案例）。
- 新增 3 個：`ui-skip-negative-size-drawn`、`ui-skip-list-item-untold`、`ui-update-ignores-layout`。
- `UiRuntime.cpp` 大幅改寫，所以整份 ui 清單重跑：43／43 killed。

## 未跑／未確認

- L1 三平台：推送後看。
