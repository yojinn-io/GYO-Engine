<!-- batch: 2026_12_05_gyo2_overhead_label_review -->
# 2026-12-05 PR A 增量（`head_clearance_metres` 必填）純粹 Code Review 的回應

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-assets-fix`（PR A #433）。作者 Opus 5.5／high。增量本體見 [審查回應](2026_12_05_gyo2_required_assets_fix_review.zh-Hant.md) 的追記（`c7ff7d204`）。

## 審查

- 審查者：`pure-code-reviewer`，Fable 5.2／high（作者是 Opus，模型分開）。
- 範圍：`git diff c7ff7d204^..c7ff7d204 -- games tests`。prompt 只給範圍。
- 審查者自己說明：沒有建置、沒有執行，全部是讀程式碼推出來的。
- 共 7 項，加 3 個範圍旁的觀察。沒有 blocker。

## 逐項

| # | 審查的指出 | 判斷 | 理由與做法 |
|---|---|---|---|
| 1 | 不變式（有 name 或 bar 就要有高度）只寫在 parser，型別仍是三個獨立的 optional；兩個 Tag System 用「有沒有高度」代表「有沒有標籤」。反過來只寫高度時，parser 接受，每個 player 和 target 都被掛上 `Overhead`、做出永遠不顯示的 piece | **改** | 讀碼確認屬實。這是 `c7ff7d204` 的規則和舊的開關之間的落差：以前高度是開關，現在名字和血條才是。做法照審查的 make illegal states unrepresentable：`OverheadSettings` 改成 `std::optional<Label> label`＋`engaged`，`Label{float headClearanceMetres; optional<Name> name; optional<Bar> bar}`，parser 只在有 name 或 bar 時建它。兩個 Tag System 與 `ShowOverheads` 都只看 `label`；高度不再是 optional，沒有「解開一個應該在的 optional」。JSON 的形狀不變（`overhead.json` 照讀，不升版）。只寫高度＝沒有標籤，名字與血條照舊各告知一行 |
| 2 | 跨欄位檢查在頂層 `OnlyMembers` 之前：鍵拼錯（`head_clearance_meters`）又寫了 name 時，錯誤說「需要 head_clearance_metres」，不說哪個鍵寫錯 | **改** | 頂層的 `OnlyMembers` 移到最前面（讀版本之後、讀各段之前）。新增 `[pvp-overhead-unknown-before-needed]` |
| 3 | 測試沒有覆蓋「只有 name」；沒有「高度＋一段」讀得進的正例；「只有高度」接不接受沒有固定 | **改** | 新的 TEST_CASE「the head clearance places a name or a bar; without either there is no label」用 inline 的設定：name、bar 各自沒有高度都拒絕；高度＋name、高度＋bar 都讀得進、另一段告知；只有高度＝沒有標籤（`[pvp-overhead-clearance-alone-no-label]`） |
| 4 | 跨段依賴有三種處理（name／bar 缺高度＝錯；高度沒有 name／bar＝靜默；engaged 沒有 bar＝靜默），看不出統一規則 | **部分改** | 第 1 項做完後，高度的那條在型別裡消失（只寫高度＝沒有標籤，而 name 與 bar 照舊各告知一行，作者看得到沒有標籤）。規則成為「寫了要用的東西沒寫齊是錯，多寫的無害」。`engaged` 沒有 `bar`：不改。沒有 bar 時 `engaged` 確實沒有作用，但這是 `overhead.json` 段落之間的關係（`engaged` 放在 bar 之外），前一輪審查的第 6 項已把它列為後續觀察，不在這次改 |
| 5 | 測試用寫死的筆數：`OverheadTests` 的 3、`ClientTests` 的 3 與 5 | **部分改** | `OverheadTests` 改成逐一確認 name、bar、engaged 各被點名一次（`Naming`）。`ClientTests` 的兩個數**不改**：那個案例守的是「每個檔案每個沒寫的段各告知一行、不多不少」，數量就是要鎖的性質；改成內容比對要把 `overhead.json` 的段名寫進 ClientTests，耦合不會比較少 |
| 6 | 同一個 TEST_CASE 混用改產品檔字串與 inline JSON，標題不再描述內容 | **改** | 「需要高度」移到第 3 項的新 TEST_CASE，全用 inline；原案例回到標題說的「段落不寫會告知、寫了就要寫完整」 |
| 7 | 鍵名在 parser、`OnlyMembers`、訊息之間重複 | **不改** | 改動前就有的結構（`present/*` 都這樣寫），本卡不改 |
| 旁 1 | `gap_pixels is negative` 的訊息與條件相反 | **不改，列後續** | 不在本次範圍，訊息錯是既有的；列給遊戲線 |
| 旁 2 | label 關掉時 player 會移除既有的 `Overhead`，target 不會 | **不改，列後續** | 設定只在啟動時讀一次，執行中不會從有標籤變成沒有，所以沒有可觀察的差別；列給遊戲線 |
| 旁 3 | `ParseOverheadSettings` 用 `optional`＋`error` 輸出參數，不是 `Result` | **不改** | `present/*` 的既有慣例 |

## 改判定（宣告第 6 節）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `OverheadTests`「part left out」裡的 `[pvp-overhead-clearance-needed]` 兩列（改產品檔、只寫 bar） | 寫了的要寫對 | — | 移到新的 TEST_CASE，改用 inline，多了「只有 name」 | 新案例；`pvp-overhead-clearance-optional`（`find` 照新程式碼改寫） |
| 「none of the parts」的 `LeftOut(...).size() == 3` | 每個沒寫的段各告知一次 | — | 改成 name、bar、engaged 各被點名一次（數量對但段錯也抓得到） | 改後的案例；`pvp-overhead-part-untold` |
| 「none of the parts」的 `headClearanceMetres` 沒有值 | 沒有段就沒有標籤 | — | 改成 `label` 沒有值 | 改後的案例 |
| 新增：只寫高度 | 沒有東西可擺就沒有標籤 | — | 沒有標籤；name 與 bar 照舊告知 | 新案例；`pvp-overhead-clearance-alone-labels` |
| 新增：鍵拼錯又寫了 name | 錯誤說發生了什麼 | — | 錯誤點名拼錯的鍵 | 新案例；`pvp-overhead-needed-before-unknown` |

## 測試

- 全量建置：沒有 error、沒有 warning。
- object_fps_pvp（排除 `network*`）：logic 105（新增 1 案）、client 132（2 skipped）、world 192 全過。`ClientTests` 跟著型別改了 6 處取值（`overhead.label->…`），判定不變。

## 突變

- 新增 2 個：`pvp-overhead-clearance-alone-labels`（只寫高度也建標籤）、`pvp-overhead-needed-before-unknown`（`OnlyMembers` 移回跨欄位檢查之後）。
- `pvp-overhead-clearance-optional` 的 `find` 照新程式碼改寫（缺高度時給 0，不報錯），`cases` 指向新的 TEST_CASE。
- `pvp-overhead-*` 全部 41 個重跑：41／41 killed。

## 未跑／未確認

- L1 三平台：推送後看。
