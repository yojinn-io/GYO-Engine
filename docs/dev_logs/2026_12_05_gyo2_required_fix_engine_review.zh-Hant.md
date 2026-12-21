<!-- batch: 2026_12_05_gyo2_required_fix_engine_review -->
# 2026-12-05 B3、B5、B4 純粹 Code Review 的回應（PR B #436）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-fix-engine`（PR B #436）。作者 Opus 5.5／high。本體見 [B3](2026_12_05_gyo2_ui_optional_entries.zh-Hant.md)、[B5](2026_12_05_gyo2_ui_reader_defaults.zh-Hant.md)、[B4](2026_12_05_gyo2_boot_logo_unreadable.zh-Hant.md)。

## 審查

- 審查者：`pure-code-reviewer`，Fable 5.2／high（作者是 Opus，模型分開）。
- 範圍：`git diff e3c933e00..fca4a0d1d -- engine tests`。prompt 只給範圍。
- 審查者自己說明：沒有建置、沒有執行，全部是讀程式碼推出來的。
- 共 14 項加「寫死的地方」。下表每項寫「改／不改」與理由。

## 逐項

| # | 審查的指出 | 判斷 | 理由與做法 |
|---|---|---|---|
| 1 | image 沒寫 `tint` 就整張不畫：tint 是乘數，不寫的自然值是白；同一批文字顏色不寫是白，方向相反 | **改**（B5 自己的缺陷） | 讀碼與測試確認屬實（B5 的案例把「沒有 image」鎖住了）。image 的 tint 不寫＝白；panel 的 `color` 不寫照舊不畫。對照 Bevy `ImageNode` 預設 tint 白（`bevy_ui/src/widget/image.rs:47-59`，註解寫明「tint 乘上去，所以是白」）。`[ui-fill-unwritten-not-drawn]` 不再包含 image，新增 `[ui-image-tint-default-white]` |
| 2 | `focus_order` 可以不列全後，焦點在沒列的元素上時，下一個從 index 0 加一、跳過第一個 | **改**（B3 讓它變得到得了） | 這是改動前就有的算法（B2 回應的第 7 項記過），B3 之前所有可互動元素都在 order 裡，所以到不了。改成：找不到目前焦點時，下一個＝第一個、上一個＝最後一個（Bevy `tab_navigation` 從沒有焦點起也是取第一個）。新增執行期案例 `[ui-focus-from-unlisted]`。審查另指出「沒列的只能用滑鼠按」不準確（滑鼠讓它取得焦點後，Enter 也能觸發）：文件改寫成「鍵盤導覽跳過它，滑鼠照常能讓它取得焦點、按它」 |
| 3 | 背景的繼承（reader 補 `focused`、`pressed`）和「空＝不畫」互相打架：程式組出的 `{normal:"a", focused:""}` 畫出來是焦點時不畫，寫出去再讀回來變成三個都是 `"a"` | **改** | B5 的 dev_log 把它記成 writer 的限制；審查的意見是對的，這是兩條規則對同一個空字串的解釋不同。做法：`StateColor` 在執行期照 reader 同一條規則取（`pressed` 空 → `focused`，`focused` 空 → `normal`），空字串在記憶體與檔案裡都是「沿用前一個狀態」。reader 照舊補值，所以 writer 的輸出與三個 golden 不變（golden_v1 有省略 `focused` 的按鈕，canonical 檔寫滿三個，改成「reader 不補」會改 writer 的輸出，違反 M4 的 B）。新增 `[ui-state-color-falls-back]`：程式組出的文件、寫出去再讀回來，畫出來一樣 |
| 4 | 「沒寫」有兩種表示（`optional` 與空字串），檔案裡寫 `"track_color": ""` 會被當成沒寫而接受、寫回時消失 | **改**（只改 reader） | reader 新增 `ColorName`：用名字指的顏色寫了空字串就拒絕，碼與訊息和 B5 之前驗證給的相同（`MissingReference`「unknown color ''」，`UiValidation.cpp` 的 `ValidateNamedColor`，`6a385f514` 時），指標指向那個欄位。所以這是收回 B5 不小心放寬的部分。型別不改成 `std::optional<std::string>`：會改公開型別的七個欄位，而且空字串在記憶體裡已經只代表「沒寫」，讀進來的路徑擋住之後兩種表示不會再混。新增 `[ui-color-name-empty-refused]`（背景、slider、placeholder 各一） |
| 5 | 預設值散在三層；白色沒有名字，靠 `UiColor{}` 的成員預設；`resolveColor` 用輸出參數的初值決定預設 | **部分改** | (a) **改**：`kUnwrittenColor`（白）具名，文字顏色與 image tint 都用它；測試改成比對明寫的白，不再用 `UiColor{}`。(b) **改**：`resolveColor` 回傳 `UiResult<std::optional<UiColor>>`，呼叫端用 `value_or` 給預設。(c) **不改**：rect 的預設寫在型別的成員初始值。B5 的取捨是「預設值只有一處」，程式組出的 `UiElement{}` 也填滿父元素，和 Godot 新建 `Control` 用 Full Rect 是同一個方向，不覺得是缺點 |
| 6 | `BootLogoPicture` 要主動去拿；Engine 自己的圖解不開也被當成「作者的圖沒畫」 | **部分改** | 第二點**改**：Engine 內嵌的圖解不開是程式錯，改成 `EngineLogo()` 內 `GYO_ASSERT`，不再走 `PictureFailure`。第一點**不改**：主動去拿是宣告第 4.3 節 M5 定的形（照 `AudioOutput::Failure()`，已核准）；統一的「非致命通知」通道是另一個設計問題，記在這裡 |
| 7 | `BootLogoState` 用 `bool`＋可空指標表示三種狀態；`LogoPass` 的貼圖用佔位值，靠「沒有圖時 rect 一定是 nullopt」維持一致 | **部分改** | `LogoPass` **改**成收 `std::optional<PicturePlace{texture, rect}>`，佔位值拿掉，貼圖與位置一起有或一起沒有。`BootLogoState` **不改**：`on_` 是「Logo 要不要顯示」，`picture_` 是「有沒有圖」，兩件事各自獨立；`Done` 時放掉圖由 phase 管，不會和「沒有圖」混 |
| 8 | `focus_order` 這個鍵仍必填，和放寬的方向不一致 | **不改** | 宣告第 4.3 節 M2 明定「這個鍵本身仍必填（可以是空陣列）；改鍵是格式問題，歸 M4」，M4 選了 B（只放寬呈現欄位） |
| 9 | `focusOrder` 的兩個迴圈可以合成一個；`#include <optional>` 順序亂 | **改** | 合成一個迴圈；include 排好。`interactive` 的線性搜尋不改（每個 canvas 只有幾個元素） |
| 10 | 欄位名的清單在 reader、writer、validation 重複 | **不改** | 改動前就有的結構；改成靜態表會動整個 codec，不在本卡 |
| 11 | `WriteActionAndBackground` 寫完 action 後中途 `return` | **改** | 拆出 `WriteBackgroundIfWritten` |
| 12 | 沒有 preview 的 binding 在預覽時以 `MissingBinding` 回報，editor 分不出「沒給樣本」和「真的缺」 | **不改** | preview 要不要留在 Engine 已轉給工具移植卡（`local_b805c545`，宣告第 10 節）；要不要多一個碼，跟著那張卡的決定 |
| 13 | `BootLogoPicture` 不持有圖、名字會誤導；`Failure()` null 同時代表「畫了」與「關掉」；`BadPath` 合併兩種原因 | **不改** | 名字是宣告的暫名，dev_log B4 記了理由；null 的兩個意思寫在註解，兩者對作者都是「沒有要處理的事」；BL-E1 的兩種原因是 boot-logo 宣告原本就定的碼，message 會說是哪一種 |
| 14 | 測試：contract 的案例名稱與內容不符；`RuntimeTests` 一個大案例；boot_logo 的時間序列重複 | **部分改** | 名稱**改**成「unknown properties are rejected; a focus order need not list every element」。另兩點**不改**：大案例是同一份文件的「讀、畫、寫、再讀」一條線，拆開要重複同一份文件；時間序列兩案驗的是不同的前提（有圖／沒有圖），共用步驟會把「沒有圖時時間照常」藏進輔助函式 |

「寫死的地方」：slider 幾何的字面量是改動前就有的（UI-RC4 記著）；測試裡的 `0.6F`、3、2 照舊，它們就是要鎖住的值。

## 改判定（宣告第 6 節）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `[ui-fill-unwritten-not-drawn]`（B5：image 也不畫） | 缺的只影響畫面；預設值合理 | 拿掉「沒有 image」 | 新增：image 畫出來、tint 是白 | 改後的案例；`ui-image-tint-default-black` |
| `[ui-text-color-default-white]` 的比對（`UiColor{}`） | 不寫是白 | — | 改成比對明寫的白（改 `UiColor` 的預設不會再讓它悄悄通過） | 改後的案例；`ui-text-color-default-black`（`find` 照新程式碼改寫） |
| 新增：寫了空的顏色名 | 寫了的要寫對 | — | 拒絕（B5 之前驗證就拒絕；B5 不小心放寬） | 新案例；`ui-color-name-empty-accepted` |
| 新增：焦點在沒列的元素上 | 焦點只在可互動元素之間移動、不跳過 | — | 下一個＝第一個、上一個＝最後一個 | 新案例；`ui-focus-from-unlisted-skips-first` |
| 新增：背景狀態留空 | 畫出來和寫出去再讀回來一樣 | — | 留空＝前一個狀態 | 新案例；`ui-state-color-no-fallback` |

## 測試

- ui 47／47（新增 2 案、改 1 案）、contract 28／28（三個 golden 照過：reader 照舊補背景狀態，writer 輸出不變）、boot_logo 14／14。
- 全量建置：沒有 error、沒有 warning。object_fps_pvp client 130（排除 `network*`，2 skipped）、object_connect runtime 23 全過。

## 突變

- 新增 4 個：`ui-image-tint-default-black`、`ui-color-name-empty-accepted`、`ui-state-color-no-fallback`、`ui-focus-from-unlisted-skips-first`。
- `find` 照新程式碼改寫、語意不變：`ui-text-color-default-black`（改到 `value_or` 那一行）、`bl-author-picture-ignored`、`bl-unreadable-engine-picture`（Engine 的圖改由 `EngineLogo()` 取）。
- 整份重跑：ui 57／57、boot_logo 29／29 killed。ui 這一輪跑的途中改過 codec（空字串的碼改成 `MissingReference`），所以重新建置後再跑碰 codec 的與新增的 6 個：6／6 killed。

## 未跑／未確認

- L1 三平台：推送後看。
- `ui.zh-Hant.md` 的預設值表（多了 image tint、背景狀態兩列）與 BL-5 的最終文字，合併前給使用者看。

## 合併 gyo2（`5c79da6cc`）

主會話轉來使用者的話「叫各卡 merge gyo2 解衝突」。merge（不 rebase），只解機械性衝突。

| 檔案 | 衝突 | 解法 |
|---|---|---|
| `ui_mutations.json` | 兩邊都在尾端加突變（本線 B2〜B5、gyo2 的 `ui-text-in-summary`） | 兩邊都留，id 無重複 |
| `ClientTests.cpp`（編譯錯誤） | gyo2 新加的 `ElementCentre` 把 `EvaluateLayout` 的結果當元素清單走；本線 B2 把 `UiLayout` 改成 `{elements, skipped}` | 改走 `layout->elements`，判定不變 |

兩邊都改過、自動合併的 `BootLogoModule.cpp`、`UiRoot.hpp`、`WorldUiModule.cpp`、`client_main.cpp`：本線是圖片讀不到與略過元素，gyo2 是順序標籤與摘要宣告，互不重疊；`UiRootState` 新加的 `skipped` 落在 gyo2 已宣告不入摘要的型別上。

### 結果

- 本機 macOS x86_64：全量建置（警告只有既有的 ld 重複程式庫）；`ctest -L 'cpu|shader' -LE network` 293/293。
- 所有突變目錄的 `find` 都對得上。相關突變 21/21 killed：`find` 在兩邊都改過的檔案裡的 ui 9 個、boot_logo 11 個，加 gyo2 的 `ui-text-in-summary`。
- L1（`18cef0b14`，run 47509303338，手動 dispatch）：linux-x64、windows-x64、macos-arm64 全部 success。
