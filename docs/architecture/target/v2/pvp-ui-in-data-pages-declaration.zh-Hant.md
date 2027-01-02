<!-- batch: v8-product-pvp-ui-in-data -->
# 宣告：第 2 批，頁面標題與按鈕的字搬出 C++（`v8-product-pvp-ui-in-data-pages`）

2026-12-30，任務卡，作者 Opus 5.6／high。上層：主會話（架構師）。這是[總宣告](pvp-ui-in-data-declaration.zh-Hant.md)第 2 批的細部，接在[第 1 批](pvp-ui-in-data-lines-declaration.zh-Hant.md)（`yojinn-io/GYO-Engine#727`，已合併）之後。**狀態：使用者 2026-12-30 核准動工**，原話「可以，文字搬家第二批開始動工」（主會話轉達），依據 `0f29c3714`。 基準是 master `7e3d920d5`。只讀程式、用腳本數字串，沒有建置、沒有執行。標記：〔讀〕讀過程式；〔算〕腳本數的；〔推定〕還沒跑過。

核心（使用者 2026-12-26 原話）：「主要是我不想讓UI這些東西硬編碼到C++中」。種類：**功能**。段位：**上段**（使用者點名要做）。

## 1. 做完之後有什麼不同

以房間的準備按鈕為例：

```
現在                                        做完
C++：ready = "準備をやめる" 或 "準備する"       C++：ready = true 或 false
pvp_room.json：按鈕的字 = ready              pvp_room.json：按鈕的字依 ready 挑
                                             "true": "準備をやめる", "false": "準備する"
```

- `games/object_fps_pvp` 的 C++ 裡，玩家看得到的日文剩 0 個。留下的只有控制台（開發者用）和給編輯器看的欄位名稱，總宣告第 3 節已定不搬。
- **玩家看到的字與位置一個都不變。**

## 2. 不加新機制

〔讀〕要用的寫法現在的頁面都已經在用，所以不改 `engine/`、不升 `gyo.ui` 的版本、不加新的函式庫：

| 寫法 | 已經在用的例子 |
|---|---|
| `select`：依布林或 enum 挑一句固定字 | `pvp_result.json` 的 `round_cause`（四種結局） |
| `compose`：固定字加值 | `pvp_room.json` 的「準備完了 {ready} / {members}」 |
| `lines.json` 加 `Tell` | 第 1 批的 144 句 |

總宣告原本排的「讀畫出來的字的測試工具」也不用做：HUD 那批已經有 `HudWords`，只要把 HUD 的 root 換成參數，頁面和網路測試的 Client 都能用。

## 3. 每個字放哪裡

判斷只有一條，不讓兩個元素疊在同一個位置：

- **那一行永遠是固定字，或固定字加值** → 頁面檔。
- **那一行有時是固定字，有時是空的、是值、或是 `lines.json` 的句子；或兩頁以上共用** → `lines.json`。

33 個字串〔算，和第 1 批數的相同〕：12 個進頁面檔，21 個變成 15 句。

**頁面檔（12 個字串）**

| 頁面 | 字 | 寫法 | C++ 改給什麼 |
|---|---|---|---|
| 暫停 | 続ける | 固定字 | 不給了（拿掉 `resume_label`） |
| 暫停 | 一時停止／メニュー | `select` | 已經有的 `solo` |
| 暫停 | 撤離せずに戻る／ロビーに戻る／部屋に戻る／この対戦を離れる | `select` | `way_out`：`give_up`、`lobby`、`room`、`leave_match` |
| 暫停 | 残り {time} | `compose` | 只給 `15:00` |
| 房間 | 準備する／準備をやめる（按鈕） | `select` | `ready` 改成布林 |
| 房間 | 開始／準備する／準備をやめる（下方的按鍵說明） | `select` | `main`：`start`、`ready`、`unready` |
| 結算 | {count} 個 | `compose` | 只給數量 |

**`lines.json`（21 個字串，15 句）**

| 代號 | 句子 | 為什麼不放頁面 |
|---|---|---|
| `loading.map` | 地図を読み込んでいます…（{done}/{total}） | 載入的那一行，在同一個位置也會顯示「仲間を待っています」（`team.wait`） |
| `loading.map_building` | 地図を組み立てています… | 同上 |
| `loading.data` | データを読み込んでいます… | 同上，3 處 |
| `loading.drawing` | 描画の準備をしています… | 同上 |
| `loading.preparing` | 準備しています… | 同上，2 處 |
| `loading.reconnecting` | 再接続中… | 同上 |
| `loading.connecting` | 対戦に接続しています… | 同上 |
| `loading.first_picture` | 最初の画面を描いています… | 同上 |
| `loading.others` | ほかのプレイヤーを待っています… | 同上，2 處 |
| `loading.departing` | 出発しています… | 同上 |
| `pause.goes_on` | 対戦は続いています | 單人時這一行是地圖名 |
| `leave.items_lost` | 持ち物は全部失います。対戦は続きます。 | 等隊友時，這一行是 `team.leave` |
| `leave.goes_on` | 対戦は続きます。 | 同上 |
| `merchant.nothing` | 取引できるものはありません | 這一行也顯示交易結果 |
| `room.rules` | ルール: {rules} | 房間與單人房共用；房間還沒讀到時是空的 |

**不含日文的組字一起搬**（兩份宣告都列在這一批）：載入進度的 `%`、大廳的人數與頁碼、商人的頁碼、結算頁的 `× N` 與頁碼。都改成頁面的 `compose`，C++ 只給數字。背包的頁碼照舊在第 4 批。

## 4. 和總宣告不同的地方

| 總宣告 | 這裡 | 理由 |
|---|---|---|
| 載入畫面用 `loading_step` 加 `select`，帶進度的句子另放一個元素 | 10 句進 `lines.json` | `select` 只能放固定字，照原案，兩個畫布都要疊三個元素，加三個布林。代價：在 UI 編輯器裡只看得到預覽的那一句 |
| 暫停頁的說明分成兩個元素 | 一句進 `lines.json` | 同樣不疊元素 |
| 先做讀字的測試工具 | 不做 | 已經有了（第 2 節） |
| 商人的 `▶` 記號 | 不做 | 〔讀〕C++ 裡已經沒有了，頁面改用 `picked` |
| 人物站位（3 個 C++ 檔、6 個位置）、結算頁的底色 | **不在這一批**，移到 `-figures`，排在這批之後 | 那是位置和顏色，不是字；而且要讓 C++ 讀頁面排好的位置，是新的做法。照樣要做，另寫細部 |

## 5. 第 1 批沒有測試走到的 11 句

只補一句：`resume.not_member`（房間還沒開始就接回；真的 Gateway 幾乎不會發生，使用者 2026-12-30 決定不改這句話）。在既有的接回測試加一個分支，讓假 Gateway 的房間保持「還沒開始」，約 10 行〔推定〕。

其餘 10 句不加測試，核准頁寫明「只用腳本對過原文」：

- **存檔或設定寫不進去、讀不到，或被別的程式改掉才會出現**：`resume.record_not_written`、`resume.not_joined`、`match.not_entered`、`match.another`、`round.failed.not_recorded`、`settings.applied.not_saved`。使用者 2026-12-29 已定不考慮存檔寫不進去的情況（`v8-product-pvp-save-write-assumed`）。
- **檔案或存檔的內容壞掉才會出現**：`end.map`、`end.next_map`、`resume.gateway_unreadable`、`resume.entry_unreadable`。現實很少碰到，說錯一句的影響也小。

## 6. 重複的句子

存檔寫不進去時，有五處會說兩次，例「記録を書けません: 記録を書けません（…）」：`match.receipt_not_written`、`resume.record_not_written`、`round.record_failed`、`round.failed.record_failed`、`match.deaths_not_written`。這一批不改；以後改 `lines.json` 時可以順便改（`round.record_failed`、`round.failed.record_failed` 有測試找現在的開頭）。

## 7. 怎麼證明畫面沒變

1. **畫出來的字**：第 1 批的量測工具（patch 在主 checkout 的 `build/evidence/v8-product-pvp-ui-in-data/measure-trees/`）改成記每個頁面元素**畫出來的字、矩形、字級、顏色**。元素的 id 都不變，可以逐個比。搬之前與之後各跑 3 次完整的 Client 測試，先排除同一版每次都不同的（載入進度、剩餘時間），再比，**差異 0**。
2. **既有測試的日文期望值不改，只改讀法**：從「C++ 給頁面的值」改成「畫出來的字」。44 處〔算〕：準備按鈕 19、離開按鈕 6、組字 14、其他 5。`loading`、`leave_words`、`team_rules` 給的仍是整句，測試不用動。
   - 例外：`RoundTextsTests.cpp` 有 6 處測 `TimeLeftText`（「残り 15:00」），函式會刪掉，改測 `ClockText`（`15:00`）；「残り」改由暫停頁的測試看。總宣告第 6 節第 3 項已核准這個檔。
3. **新的測試**：暫停頁的標題（單人、多人）與「対戦は続いています」，現在沒有測試看；加上第 5 節的一句。
4. **突變**：照現行規則跑改動行。手寫的暫時突變守四件事，不進清單：`ready` 相反、`way_out` 兩種對調、多人暫停時不說明、離開時兩句對調。長期清單的 145 條沒有一條指到要改的行〔算〕。

## 8. 分批、行數、停止條件

- **一個 PR**，估 **870 行**（含本文約 140 行），上限 1,300。程式約 250、頁面檔約 260（JSON 一個值一行）、測試約 220。
- **模型／檔位**：實作、設計審查、純淨 Code Review 都是 Opus／high（遊戲層的 UI，不碰 Engine 的機制）。
- **平台**：Windows、Linux 的 L1；完整本機檢查一次。

**停止條件**

- (a) 第 7 節第 1 項的差異不是 0。
- (b) 除了 `RoundTextsTests.cpp`，有 1 處以上既有測試的日文期望值要改才會過。
- (c) 要改 `engine/` 底下任何檔。
- (d) 超過 1,300 行。

**和進行中的卡**〔讀 git，2026-12-30〕：沒有一張改這 33 個字，後合併的跟上。

| 分支 | 重疊的檔 |
|---|---|
| `claude/pvp-boss-inn` | `lines.json`、`UiLines.cpp`、`ClientWorld.cpp` |
| `claude/pvp-monster-loot-client` | `lines.json` |
| `claude/pvp-quick-item`、`claude/pvp-black-hole-eyes`、`claude/pvp-lag-compensation-c56c24` | `ClientWorld.cpp` |

`ClientTests.cpp` 每張卡都改。`claude/pvp-boss-inn` 在 `UiLines.cpp` 加的是怪物的名字，不是句子的列，不會錯位。

## 9. 要核准的

動工前核准，內容是第 3 節的放法、第 4 節和總宣告不同的五處、第 8 節的範圍與模型。
