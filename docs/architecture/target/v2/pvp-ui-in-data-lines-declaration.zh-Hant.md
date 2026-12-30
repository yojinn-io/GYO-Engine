<!-- batch: v8-product-pvp-ui-in-data -->
# 宣告：第 1 批，句子搬進 `lines.json`（`v8-product-pvp-ui-in-data-lines`）

2026-12-30，任務卡，作者 Opus 5.6／high。上層：主會話（架構師）。這是[總宣告](pvp-ui-in-data-declaration.zh-Hant.md)第 1 批的細部；總宣告已核准（使用者 2026-12-26「照建議」），方向與分界線不變。**狀態：使用者 2026-12-30 核准動工**，原話「文字搬家和 Boss 第二部分都動工」（主會話轉達），依據 `92698eecd`。 基準是 master `0b2da4fcd`。只讀程式、用腳本數字串，沒有建置、沒有執行。

核心（使用者 2026-12-26 原話）：「主要是我不想讓UI這些東西硬編碼到C++中」。種類：**功能**。段位：**上段**（使用者點名要做）。

## 1. 做完之後有什麼不同

以斷線為例：

```
現在（C++）                                        做完
return "Match に断られました" + "（" + 理由 + "）";    C++：說 end.refused.why，detail = 理由
                                                  lines.json：
                                                  { "line": "end.refused.why", "text": "Match に断られました（{detail}）" }
```

- 改一句話的寫法、語序、括號：只改 `lines.json`，不重新編譯。
- **玩家看到的字一個都不變。**

## 2. 在現在的 master 重數（總宣告停止條件 (f)）

〔算〕玩家與開發者看得到的字串 **228 個**，當時是 230 個，差 0.9 %，沒到 15 %。

| 類別 | 當時 | 現在 | 為什麼變 |
|---|---|---|---|
| 戰鬥 HUD | 8 | 0 | 新 HUD 已合併（`yojinn-io/GYO-Engine#711`、`#713`） |
| 句子（**這一批**） | 174 | 180 | 存檔、撤離、等待隊友多了幾句；設定頁少一列 |
| 頁面文字（第 2 批） | 34 | 33 | `残り` 現在只有暫停頁用，歸到第 2 批 |
| 開發者用（不搬） | 14 | 15 | |

- 腳本另外掃到 172 個，在 `src/sim/`、`src/world/`。那是給編輯器看的欄位與種類名稱（日文、英文並列），玩家看不到，**不在這張卡**。
- 第 8 節第 1 批要等的卡都已合併。

## 3. 範圍

**做**

- 180 個字串變成 **144 句**，逐句在第 7 節。句子比字串少，是因為拼接的片段合成一句，而且同一句出現在好幾處的只寫一次。
- 句子裡不含日文、玩家看得到的組字一起搬：`Player N`、`4x`、`Q / E`、背包的 `N / M`、沒有名字的地圖的 `N / M`、商人的 `→` 與 `, `、沒有值時的橫線、大廳的 `Gateway: `。
- 所有畫面都拿得到句子表。
- 混進 log 的日文改成英文（第 4.6 節）。

**不做**

- 只有一頁用的固定字（33 個）→ 第 2 批。
- 頁面自己的組字 → 第 2 批：大廳的人數與頁碼、商人的頁碼（`ClientWorld.cpp:2137`，清單漏列）、結算頁的 `× N` 與頁碼、載入進度的 `%`。
- 值本身的寫法留在 C++：解析度 `1920 × 1080`、設定的 `%` 與小數。
- 控制台、編輯器的名稱、`engine/`。
- 已經在 `lines.json` 的 61 種句子，字與缺句時的行為都不改。

## 4. 設計

### 4.1 說一句話

- 加一個函式 `present::Tell(lines, line, values)`：回傳那一句；檔案沒寫時回傳**代號**（例 `end.timeout`）。這批的 144 句都用它。這是總宣告第 5.1 節定的行為：錯誤與狀態寧可顯示代號，也不要空白。
- 既有的 `Say` 不動：操作提示缺句時照舊不顯示。
- 出貨的檔不缺句已經有測試守著（`[pvp-ui-lines-shipped]`），新的句子自動包含在內。
- 缺句時 log 的警告現在寫 `(what it says does not show)`，對顯示代號的句子不正確。改成中性的 `is not written`，`FocusCardTests.cpp:71` 的英文期望值跟著改一處。

### 4.2 句子表的對應不能錯位

`kKinds` 靠順序和 `enum` 對應。現在 61 列，做完 205 列，錯一列會編譯照過而說錯話。所以每列寫上自己的 `UiLine`，用 `static_assert` 查順序；結尾手寫的個數也拿掉，改成自己數。

```
{"end.refused.why", {"detail"}, 1}   →   {UiLine::EndRefusedWhy, "end.refused.why", {"detail"}}
```

### 4.3 整句，不拆

- 有沒有附說明是兩句（`end.refused`、`end.refused.why`），括號留在資料裡。多 5 句，換到的是語序與括號都改得動。
- 只有數量不定的並列用「前面＋這一個」的句子接：`gear.and`、`merchant.given.and`、`merchant.given.slot`。
- 兩句接成一行用 `status.note`（全形空白）。
- 「前の対戦の持ち物がまだ確定していません…」已經是 `refusal.stash.unsettled`，`SaveText` 直接用它，不寫第二份。

### 4.4 每個畫面都有句子表

- `InterfaceLines` 在每個畫面都登記了〔讀 `ClientWorld.cpp:3696`、`FocusCardView.cpp:77`〕，只有遊戲畫面放了值（`ClientWorld.cpp:2965`）。登記不動，放值移到各畫面共用的 `BuildScreenCommon`，刪掉遊戲畫面那一行。
- 啟動畫面例外：內容還沒載入（`presentation` 可能是空指標），放空的表。它唯一會組的字是 `--play` 的錯誤，只進 log。
- 組字的函式（`SaveText`、`GatewayErrorText`、`MismatchText`、`RecordText` 等）多一個句子表的參數。設定頁那張列表改存 `UiLine`，不存字。
- 單人房在登記時就組好戰績與裝備（`SoloScreen.cpp:110`、`:115`），那時還拿不到 World 裡的表。照選單現在的做法，把表當參數傳進 `BuildSoloRoom`。

### 4.5 斷線原因改在 Frame World 說

- Sim World 拿不到句子表。它現在組好整句（`ClientSessionEnd::reason`），經 `ClientView::endReason` 傳過去。
- 原因（`endCause`）與附說明（`endDetail`）本來就一起傳，所以刪掉整句，Frame World 自己說。
- **`Refused` 要先解碼。** `endDetail` 是線路上的原文，例 `[refusal 8] the match is full`。現在 `EndText` 會換成名字，玩家看到的是 `…（the match is full）`；這一步要跟著搬。解不出代號的照原文，其他原因一律照原文。
- `endDetail` 本身維持原文，判斷要不要接回的規則要讀裡面的代號。
- `ClientStatus::endReason` 只有一條測試的失敗訊息在讀，一起刪。`FrameNotes::endReason` 留著，改填第 4.6 節的英文。

### 4.6 log 用英文

- 存檔失敗用既有的 `Base::Describe(failure)`：錯誤代號、路徑、原因。`--play` 的三處也一樣（`PlayRequest.cpp:142`、`:168`、`client_main.cpp:766`），它們只進 log。
- 斷線原因記 net 的代號與解碼後的附說明，例 `Refused: the match is full`。

## 5. 怎麼證明字沒變

1. **逐句**：搬之前，先寫一支暫時的測試，把每種斷線原因、不合的種類、Gateway 代碼、存檔失敗、開始失敗、設定的每列每個值、地圖與戰績的每種情形說出來的字存成一份。搬完再跑，逐字比對，**差異 0**。測試與兩份輸出放 `build/evidence/`，不進 repo。
   - 搬前搬後給同樣的輸入、比輸出；函式換了位置沒關係。
   - `Refused` 的輸入用 `EncodeAdmissionRefusal` 產生：每一種都跑，再加沒有代號的原文與空字串。既有測試只找 `the match is full`，漏了解碼也會過，所以靠這一項抓。
   - 沒有寫在標頭檔的函式（`EndText`、`StartFailureText`、`StartingText`、`WaitingText`、`RoundStatus`、設定列的值）只在量測用的工作樹暫時開放，不進 PR。
2. **流程裡的句子**（進出對戰、結算、接回）：同一支工具在完整的 Client 測試裡，記下每次換畫面帶的狀態行，和每個頁面收到的字。先用搬之前的程式跑兩次，排除每次都不同的欄位，再比對搬完的。測試走不到的句子列在核准頁。
3. **既有測試的日文期望值不改**。`ClientTests.cpp` 有 584 處日文字串〔算〕，是第二個證人。會改的只有呼叫的寫法（多一個參數）。
   - 例外一處，使用者 2026-12-30 同意：`[pvp-extract-survival-unwritten]` 找的是 log 的「記録を」，第 4.6 節把那行 log 改成英文。改成找失敗代號、存檔路徑與接著的原因。其他只進 log 的期望值都查過，沒有第二處。
4. **新的測試**：`Tell` 缺句時回代號、有值時填值；選單、大廳、房間、接回四種畫面各一條，用改過字的句子表，確認畫面說的是表裡的字。

## 6. 分批、行數、停止條件

- **一個 PR**，估 **1,650 行**（含本文約 330 行），上限 2,200（原為 2,000；主會話 2026-12-30 放寬：審查要的測試與檢證，加上跟進 #720，做法與範圍沒有變）。其中約 550 行是一句一列的表（`lines.json`、`enum`、`kKinds`）。不拆：拆成兩個，中間那一版會有一半的畫面拿不到句子。
- **模型／檔位**：實作 Opus／high；設計審查 Opus／high；純淨 Code Review Opus／high（遊戲層的 UI）。理由：上段；不碰 Engine 的機制。
- **突變**：照現行規則跑改動行（最多 70 條，切掉的列出）。手寫的暫時突變守五件事，不進清單：兩句對調、`Refused` 不解碼、缺句時回空字串、有附說明卻說沒有附說明的那句、某個畫面沒放句子表。
- 清單裡 `mc-shop-carried-stage-given` 的 `find` 寫著要搬走的日文，會對不上；照規則不改清單，留給發版前的退役。
- **平台**：Windows、Linux 的 CI。完整本機檢查一次。

**停止條件**

- (a) 第 5 節第 1、2 項的差異不是 0。
- (b) 有 1 處以上既有測試的日文期望值要改才會過（第 5 節第 3 項的那一處已同意，不算）。
- (c) 要改 `engine/` 底下任何檔。
- (d) 超過 2,200 行，或因為做法、範圍變了而超過原估。

**和進行中的卡**〔讀 git，2026-12-30〕

| 卡 | 重疊 | 處理 |
|---|---|---|
| `claude/pvp-use-item`、`claude/pvp-quick-item` | 兩者都加同樣的 2 句，也加 `kKinds` 的列 | 後合併的跟上；漏寫 `UiLine` 編譯不過，不會悄悄錯位 |
| `claude/pvp-monster-loot-client` | `lines.json` 加 1 句 | 各加各的 |
| `claude/pvp-black-hole-sky-timeout`、`claude/pvp-black-hole-eyes` | `GameEnd.cpp` 的 `LeaveOnEnd` 開頭幾行 | 不是同一行；它們先合併，這批跟上 |
| `claude/pvp-lag-compensation-c56c24` | `ClientWorld.cpp` 7 行 | 同上 |

動工期間，別張卡要加新的字，直接進 `lines.json`。

**之後的批次**：第 2 批等這一批。批次 E（Engine 清單的 `columns`）等的卡也都合併了，和這一批不碰同一個檔，可以同時做，但要另寫細部。第 4 批還在等小視窗的第 2 個 PR `v8-product-pvp-pack-window-stash`。

## 7. 144 句

`{…}` 是 C++ 給的值。每句的字從現在的程式抄出，用腳本核對過：這一批的 180 個字串都在下面或既有的句子裡，沒有兩句的字相同。腳本在 `build/evidence/v8-product-pvp-ui-in-data/lines_batch.py`。

**斷線與內容不合（`ClientWorld.cpp` 的 `EndText`、`GameEnd.cpp`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `end.refused` | Match に断られました | Refused，沒有附說明 |
| `end.refused.why` | Match に断られました（{detail}） | Refused |
| `end.no_answer` | Match から応答がありません。アドレスと Match の起動を確かめてください | HandshakeTimeout |
| `end.no_answer.room` | 対戦サーバーから応答がありません | HandshakeTimeout，從房間進去的 |
| `end.timeout` | Match との接続が切れました（応答がなくなりました） | Timeout |
| `end.closed_by_match` | Match が接続を閉じました | ClosedByRemote |
| `end.closed` | 接続を閉じました | Closed |
| `end.other` | Match と合いません: {reason} | 其餘的原因 |
| `end.other.why` | Match と合いません: {reason}（{detail}） | 同上，有附說明 |
| `end.content.rules` | ルール「{rules}」の規則が Match と違います | MismatchKind::Rules |
| `end.content.character` | キャラクター（骨格・アニメーション・当たり判定）が Match と違います | Character |
| `end.content.arena` | マップ「{arena}」のデータ（地図・範囲・床・落下死の高さ・出生点）が Match と違います | ArenaData |
| `end.content.scene` | マップ「{arena}」の配置物（ドアなど）が Match と違います | Scene |
| `end.content.walls` | マップ「{arena}」の壁が Match と違います | Walls |
| `end.map` | 地図を読み込めません: {why} | LeaveOnEnd |
| `end.next_map` | 次の地図がこの Client にありません: {arena}（{stage}） | LeaveOnEnd |

**進出對戰（`GameEnd.cpp`、`WaitingPage.cpp`、`ResumeScreen.cpp`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `match.not_entered` | 対戦に入れません: {why} | HandIn，2 處 |
| `match.another` | 別の対戦です（記録の対戦と違います） | HandIn |
| `match.another.over` | 別の対戦になっていました（記録の対戦は終わっています） | HandIn |
| `match.over` | 対戦は終わっています | 3 處 |
| `match.no_receipt` | Match から受け取りの返事がありません | HandIn |
| `match.receipt_not_written` | 記録を書けません: {why} | WriteReceipt |
| `match.not_left` | 離れられません: {why} | LeaveByMenu |
| `match.left` | この対戦を離れました | LeaveByMenu |
| `match.given_up` | 待ち時間を過ぎたため、対戦に戻れませんでした | 2 處 |
| `match.deaths_not_written` | 死亡数を記録できません: {why} | WriteDeathsOnLeave |
| `match.withdrawn` | 撤退しました | 2 處 |

**一局的結果（`GameEnd.cpp`、`RoundPage.cpp`、`WaitingPage.cpp`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `round.extracted` | 撤離しました | 2 處 |
| `round.failed` | 撤離できませんでした | 3 處 |
| `round.back` | 戻りました | Evacuate |
| `round.gave_up` | 撤離せずに戻りました | Evacuate |
| `round.departed` | 出発しました | EndSoloLeg |
| `round.aborted` | 中止しました | Evacuate |
| `round.recorded` | 記録しました | 2 處 |
| `round.not_recorded` | 記録しません | 2 處 |
| `round.record_failed` | 記録できません: {why} | EndSoloGame |
| `round.record_later` | 記録できません。対戦が残っていれば、ゲームの再起動で記録し直せます。新しく始めると失われます | WriteOutcome |
| `round.status` | {title}（死亡 {deaths} 回）。{record} | RoundStatus |
| `round.ended.recorded` | 対戦が終わりました。記録しました | WriteOutcome |
| `round.ended.not_recorded` | 対戦が終わりました。記録しません | WriteOutcome |
| `round.failed.recorded` | 撤離できませんでした。記録しました | 2 處 |
| `round.failed.not_recorded` | 撤離できませんでした。記録しません | WriteOutcome |
| `round.failed.record_failed` | 撤離できませんでした。記録できません: {why} | WriteOutcome |
| `round.refused_not_stashed` | 拒否された持ち物を倉庫に移せません: {why} | StashRefusedEntries |
| `round.items_lost` | 物資は持ち帰れませんでした | 結算頁 |
| `status.note` | {status}　{note} | 兩句接在一起（全形空白），2 處 |

**存檔（`Save.cpp` 的 `SaveText`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `save.no_directory` | 保存先がありません | NoDirectory |
| `save.unreadable` | 記録を読めません（{detail}） | ReadFailed |
| `save.bad` | 記録の形式が違います（{detail}） | BadSave |
| `save.unwritable` | 記録を書けません（{detail}） | WriteFailed |

**Gateway（`GatewayScreen.cpp` 的 `GatewayErrorText`，與大廳、房間、接回）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `gateway.no_device` | この端末の ID を用意できません | no_device，沒有附說明 |
| `gateway.no_device.why` | この端末の ID を用意できません（{detail}） | no_device |
| `gateway.unreachable` | Gateway（{gateway}）に接続できません | unreachable |
| `gateway.timeout` | Gateway（{gateway}）から応答がありません | timeout |
| `gateway.room_full` | 部屋が満員です | room_full |
| `gateway.room_started` | その部屋はもう始まっています | room_started、room_starting |
| `gateway.room_not_found` | 部屋がありません | room_not_found |
| `gateway.not_member` | この部屋のメンバーではありません | not_member |
| `gateway.match_ended` | 対戦は終わりました | match_ended |
| `gateway.not_owner` | 開始できるのは部屋主だけです | not_owner |
| `gateway.not_all_ready` | 全員の準備がまだです | not_all_ready |
| `gateway.no_match` | 対戦を始められませんでした。もう一度開始してください | no_match_available、allocation_failed |
| `gateway.unknown_choice` | Gateway がこのマップかルールを知りません | unknown_map、unknown_team_rules |
| `gateway.http` | Gateway が答えられませんでした（HTTP {status}） | 沒有錯誤代碼 |
| `gateway.http.why` | Gateway が答えられませんでした（HTTP {status}）: {detail} | 同上，有附說明 |
| `gateway.other` | Gateway: {code} | 其餘的代碼 |
| `gateway.other.why` | Gateway: {code}（{detail}） | 同上，有附說明 |
| `gateway.unreadable` | Gateway の答えを読めません: {why} | 4 處 |
| `gateway.connect_unreadable` | Gateway の接続先を読めません: {address} | 2 處 |

**大廳與選單（`LobbyScreen.cpp`、`Screens.cpp`、`SoloScreen.cpp`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `menu.pick` | モードを選んでください | 選單的狀態行 |
| `solo.pick` | マップを選んで「開始」を押してください | 單人房的狀態行 |
| `lobby.pick` | 部屋を選ぶか、作ってください | 大廳的狀態行 |
| `lobby.asking` | Gateway に問い合わせています… |  |
| `lobby.room_gone` | 選んでいた部屋はなくなりました |  |
| `lobby.gateway` | Gateway: {gateway} | 大廳的通知行 |

**接回對戰（`ResumeScreen.cpp`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `resume.attempts` | 対戦に戻ろうとしています（{attempts} 回目） |  |
| `resume.not_member` | この部屋の対戦に戻れません（メンバーではありません） |  |
| `resume.another_user` | このプロファイルでは対戦に戻れません（ユーザーが違います） |  |
| `resume.entry_unreadable` | 記録の接続先を読めません |  |
| `resume.gateway_unreadable` | 記録の Gateway を読めません: {gateway} |  |
| `resume.not_joined` | 対戦に戻れません: {why} |  |
| `resume.abandoned` | 対戦を放棄しました |  |
| `resume.record_not_written` | {status}（記録を書けません: {why}） |  |

**房間（`RoomScreen.cpp`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `room.no_server` | 対戦サーバーを用意できません | 開始失敗的原因 |
| `room.server_failed` | 対戦サーバーの準備に失敗しました | 同上 |
| `room.start_failed.owner` | 対戦を始められませんでした（{why}）。もう一度開始してください | 房主看到的 |
| `room.start_failed.member` | 対戦を始められませんでした（{why}）。部屋主がもう一度開始できます | 其他人看到的 |
| `room.retrying` | {problem}（再試行しています） |  |
| `room.starting` | 開始しています… | 2 處 |
| `room.server_starting` | 対戦サーバーを起動しています…（{seconds} 秒） |  |
| `room.tag.owner` | 部屋主 | 名牌的標籤 |
| `room.tag.own` | 自分 | 同上 |
| `room.tag.both` | 部屋主・自分 | 同上 |
| `room.reading` | 部屋を読み込んでいます… |  |
| `room.press_ready` | 「準備する」を押してください |  |
| `room.wait_owner` | 部屋主が開始するのを待っています |  |
| `room.all_ready` | 全員の準備ができました |  |
| `room.wait_others` | ほかの人の準備を待っています |  |
| `room.number_copied` | 部屋番号をコピーしました |  |

**地圖、裝備、戰績（`RoomWords.cpp`，大廳、房間、載入頁共用）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `map.aim.extract` | 物資を集めて撤離する |  |
| `map.aim.extract_in` | 物資を集めて、{minutes} 分以内に撤離する |  |
| `map.aim.untimed` | 制限時間なし |  |
| `map.aim.timed` | 制限時間 {minutes} 分 |  |
| `map.unnamed` | {at} / {count} | 沒有名字的地圖，大廳與單人房 |
| `map.mode.solo` | シングルプレイ |  |
| `map.mode.multi` | マルチプレイ |  |
| `map.mode.timed` | {mode}・制限時間 {minutes} 分 |  |
| `gear.none` | なし | 武器、背包，2 處 |
| `gear.and` | {before}・{item} | 兩把武器並列 |
| `gear.pack` | {held} / {room} | 背包裝了幾格 |
| `gear.not_taken` | 持ち込めません |  |
| `record.none` | 戦績：まだありません |  |
| `record.games` | 戦績：出撃 {games} 回・死亡 {deaths} 回 |  |
| `value.unknown` | — | 沒有值時的橫線，5 處 |
| `player.unnamed` | Player {id} | 沒有名字的玩家 |

**商人（`ClientWorld.cpp`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `merchant.unknown` | 商人「{merchant}」の資料がありません |  |
| `merchant.not_here` | ここでは受け取れません |  |
| `merchant.given` | {item} → {slots} |  |
| `merchant.given.and` | {before}、{given} | 兩件以上 |
| `merchant.given.slot` | {before}, {slot} | 放進兩格以上 |

**設定（`SettingsPage.cpp`）**

| 代號 | 句子 | 用在哪裡 |
|---|---|---|
| `settings.pick` | 変更したら「適用」を押してください |  |
| `settings.on` | オン |  |
| `settings.off` | オフ | 2 處 |
| `settings.display_mode` | 表示モード | 列名 |
| `settings.display_mode.borderless` | 全画面（枠なし） |  |
| `settings.display_mode.windowed` | ウィンドウ |  |
| `settings.resolution` | 解像度 | 列名 |
| `settings.resolution.windowed` | {resolution}（ウィンドウ時） |  |
| `settings.anti_aliasing` | アンチエイリアス | 列名 |
| `settings.anti_aliasing.samples` | {samples}x |  |
| `settings.vsync` | 垂直同期（VSync） | 列名 |
| `settings.brightness` | 明るさ | 列名 |
| `settings.volume` | 全体の音量 | 列名 |
| `settings.mouse` | マウス感度 | 列名 |
| `settings.mouse_vertical` | 上下の感度の倍率 | 列名 |
| `settings.mouse_invert` | 上下反転 | 列名 |
| `settings.developer` | 開発者モード | 列名 |
| `settings.developer.is_on` | オン（押すとオフ） |  |
| `settings.developer.is_off` | オフ（押すとオン） |  |
| `settings.tab_keys` | {previous} / {next} | 換分頁的鍵 |
| `settings.not_shown` | 設定画面を表示できません |  |
| `settings.applied.saved` | 適用しました。保存しました |  |
| `settings.applied.not_saved` | 適用しました。保存できません: {why} |  |
| `settings.applied.nowhere` | 適用しました（保存先がないため、保存していません） |  |
