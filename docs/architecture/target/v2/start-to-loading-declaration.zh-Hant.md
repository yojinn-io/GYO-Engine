<!-- batch: old-architecture-target-v2 -->
# 事前宣告：房主按「開始」的那一刻全員進 loading（任務卡，2026-12-16）

批次代號：`v8-arch-gyo2-start-to-loading`。
**上段**：改 Client ↔ Gateway 的外部協議（Gateway 宣告 D3：`start` 的回應語意、房間多一個欄位）＋缺陷修正。
主會話：`local_cb825af5`（[GYO2][不良少年]新架構重構）。狀態：**動工前核准（2026-12-16，使用者：「核准，開始實作」，第 10 節四項全數）**；**已合併**（#520，2026-12-17，`cb3916224`，HANDOFF `v8-arch-gyo2-1217-merge-520`）。

## 0. 起因與使用者的決定

- 使用者原話（HANDOFF `v8-arch-gyo2-1216-start-to-loading-card`）：「開一張卡處理這個問題，但是過程不是說給系統做預熱，而是需要完善我們自己的流程。就合遊戲loading頁面為了擋住資源加載一樣。再按下按鈕的時候，所有玩家都進入loading頁面，其實就不會有太奇怪的問題，反而是按了，沒有任何反應。這才是本次問題的重點。」
- 同一列比過的選項：A＝預熱／Defender 排除（不採用）；B＝房間畫面顯示「開房中」（不採用：仍停在房間）；**C＝按下就全員進 loading（採用）**。本宣告是 C 的做法，第 3.3 節寫明和 B 的差別。
- 本週方針：不開新功能，只收缺陷。本卡是缺陷修正，不加功能。
- 使用者 2026-12-16 看過宣告後補充（本卡會話）：「如果進入房間失敗，各個客戶端需要有提示信息。否則都會讓玩家不知所措。」本宣告的理解：從房主按下開始到進入對戰之間，任何一步失敗，**每一台** Client（房主與其他成員）都要看到發生了什麼、接下來怎麼辦。逐條見第 3.5 節。（大廳裡「加入房間」被拒已經顯示理由：`LobbyScreen.cpp:141` 的 `GatewayErrorText`，不在本卡改。）

## 1. 現況（照源碼與 12-14 的 log 核對）

### 1.1 時間線（`build/evidence/gyo2-lan-session-20261214/received/`）

| 時刻 | 誰 | 發生什麼 | 出處 |
|---|---|---|---|
| 10:43:43.4 | win1（房主） | 按「開始」，`ui: pvp.start`；接著又按一次（第二次排在第一個呼叫後面） | `gyo2-lan-win1-default-…/client-stderr.txt:164-169` |
| 10:43:47 | services | gateway 轉送 `start` 失敗 `context canceled`（Client 斷了，rooms 因 `WithoutCancel` 繼續） | `gyo2-lan-win1-server-…-104031/services-stderr.txt:2` |
| 10:43:48 前後 | win1 | `POST …/start -> timeout in 5000.2 ms`；排隊的第二次 `-> 409 room_starting`（`waited 326.1 ms`） | `client-stderr.txt:170-171` |
| 10:43:53 | services | `match started … pid=25388`（`command.Start()` 回來後才印） | `services-stderr.txt:3` |
| 10:43:54～56 | 三台 | 才切到 multiplayer game、進 loading、隨即 connected（地圖 53 ms） | `client-stderr.txt:181-188`、`client-log-clock.csv:128-131` |

約 10 秒花在 Windows 建立 Match 程序。這 10 秒裡房間是 `starting`，三台的畫面都停在房間：房主只有狀態列一行「開始しています…」，其他人什麼都沒有。

### 1.2 流程（gyo2 `f3043006a`）

- rooms 的 `start`（`games/object_fps_pvp/services/rooms/rooms.go:359-429`）：檢查後設 `Starting` → **同步**呼叫 `allocate`（`:405`）→ 成功設 `Started`（`:426`）、失敗回 `Open` 並把錯誤碼只回給這一個請求（`:409-417`）。所以開房失敗的原因只有房主拿得到。
- `allocate`（`:437-448`）：傳輸錯誤用同一把鍵最多送 3 次；`api.Client` 的 HTTP 逾時 10 秒（`internal/api/client.go:80`），所以 rooms 等 matches 最多約 30 秒。matches 端同鍵的請求等第一個做完（`internal/api/replays.go:62-69`），一次開始最多起一個 Match。12-14 的 9.6 秒已經貼近 10 秒的逾時。
- 請求鏈的逾時互相疊：Client 5 秒（`src/client/Gateway.cpp:246-248`）＜ gateway 15 秒（`services/gateway/gateway.go:45`）＜ rooms→matches 3×10 秒。開房時間一超過 5 秒，房主就拿到逾時；超過 15 秒，gateway 也逾時。
- matches 的 `allocate`（`services/matches/matches.go:127-168`）→ `Local.Start`（`local.go:51-111`）：`exec.Command.Start` 回來就答，不等 Match 生成地圖。本卡不動。
- Client 的房間（`src/client/RoomScreen.cpp`）：每 0.75 秒讀房間（`:34`、`:121-124`）；`GatewayClient` 一次只走一個呼叫，`start` 在路上時不讀房間（`:121` 的 `Busy()`）。只有 `state == "started"` 且有 `connect` 才換到 `MultiGame`（`:161-178`）；`starting` 沒有任何反應。「開始」按鈕一直在，可以再按（`:101-107`）。
- 進了 `MultiGame`，`GamePage` 的初始頁是 Loading（`src/client/Pages.hpp:52`），資產、預熱、連線、第一幀依序在 loading 底下做（`ClientWorld.cpp:1979-2090` 的 `TrackReadiness`，文字 `:2093-2106`）。
- Net 只在 World 的第一幀讀 `NetConnectTarget`（`engine/modules/net/src/NetModule.cpp:57-68`，`NetService.hpp:45-49` 的 D-8）。Sim World 在 `build` 時從畫面參數放入（`ClientWorld.cpp:4357-4362`）。

## 2. 別家怎麼做（「配對成功 → loading → 連線」與失敗回退）

| 參考 | 位置 | 做法 | 和本卡的關係 |
|---|---|---|---|
| lightyear lobby 範例（`~/Code/GitHome/lightyear` `736e1695`） | `examples/lobby/src/server.rs:227-313` | 伺服器收到 `StartGame` 就先把 lobby 標成 `in_game`（`:243-249`），再廣播 `StartGame` 給 lobby 的全部成員（`:302-310`）；重複的開始直接忽略（`:272-276`）。 | 開始的結果由**房間這一方**告訴全員，發起的人也一樣從廣播得知；重複開始不是錯誤。 |
| 同上 | `examples/lobby/src/client.rs:425-515` | 收到 `StartGame` 的那一幀就 `next_app_state.set(AppState::Game)`（`:442`），之後才改連線設定、`Connect`（`:509-512`）；畫面先換、連線後到。 | 狀態先換、等待在新狀態裡發生。範例沒有失敗回退。 |
| Unity Netcode 7.2.0（`~/Code/GitHome/com.unity.netcode` `c4cabf4`）＋ Lobby／Relay | `Documentation~/host-migration/lobby-relay-integration.md:51-64、92-103` | host 拿到 Relay 的 join code 後寫進 lobby 的 `Data`；成員從 lobby 讀它再連（`:94-100`）；換 host 時成員「等 `relayJoinCode` 變」（`:103`）。 | 連線資訊放在房間（lobby）裡，全員看房間的狀態；和 GYO 的 room view＋`connect` 同形（Gateway 宣告 D3 已寫「輪詢，Unity Lobby 也是」）。 |
| 同上 | `Documentation~/host-migration/host-migration-limitations.md:22-24` | 新 host 連不上 Relay 時，成員「一直等」join code，沒有期限。 | 反例：等待沒有終點。本卡每一段都要有終點（第 3.5 節）。 |
| Bevy（`~/Code/GitHome/bevy` `6a911653f`） | `examples/showcase/loading_screen.rs:98-127、197-222、265-272` | 按鍵觸發的卸載先把 `LoadingState` 設成 `LevelLoading`（`:126`），loading 畫面只看這個狀態顯示（`:269-271`），工作做完才設 `LevelReady`（`:221`）；`LevelLoading` 時不收第二次按鍵（`:104-105`）。 | 「按下 → 先進 loading 狀態 → 等工作」：畫面由狀態決定，不由請求完成決定；loading 中沒有再按的入口。 |
| GYO 自己的先例 | `src/client/ResumeScreen.cpp:96-118、150-165、195-214` | 「再接続中…」畫面每 `retry_seconds` 讀房間拿新的 `connect`，拿到就換 `MultiGame`；確認頁出現時把等待的根拿掉（`kCancelRoot`）。 | 「在房間畫面裡等 `connect`、拿到再進遊戲」已經有一份；本卡照它的根的換法。 |

**相似點**：三家都是「狀態先換、等待在新狀態的畫面裡發生」，結果（connect 或失敗）以房間的狀態為準，發起的人和其他人看同一份。
**GYO 要改裝的**：(1) 房主的 `start` 不再把開房的整段時間抱在一個請求上（現在是唯一不看房間狀態、而看請求結果的人）；(2) 失敗原因要放進房間，讓全員都讀得到；(3) Client 看到 `starting` 就換到 loading 頁。推送（lightyear 的廣播）不做：D3 已定輪詢，其他人最多晚 0.75 秒＋一次往返。

## 3. 設計

### 3.1 房間的狀態機（rooms，services）

```
            start（房主、全員準備）
  Open ──────────────────────────────▶ Starting ──（allocate 成功）──▶ Started
   ▲   start 回應＝房間（state starting），            │                    （connect 給每位成員）
   │   不等 allocate                                  │
   └──────────────（allocate 失敗：start_error＝錯誤碼）┘
```

- `start`：檢查照舊（房主、全員準備、可變更）；設 `Starting`、清掉上次的 `start_error`；**在背景（goroutine）呼叫 `allocate`**，請求立刻回房間（`state: "starting"`）。
- 背景的 `allocate` 結束：成功 → `Started`＋每位成員的票（同現在 `:419-427`）；失敗 → `Open`＋`start_error`＝錯誤碼（`no_match_available`、`allocation_failed`…，同現在 `:411-415` 算出的碼）。
- `Starting` 時再收到 `start`：回房間（200），不再回 409 `room_starting`。理由：和 `Started` 時一樣（`:372-377` 已經把「再按一次」當成同一個意圖），lightyear 也忽略重複的開始（`server.rs:272-276`）。`join`、`leave`、`ready` 在 `Starting` 照舊回 409 `room_starting`。
- `allocate` 本身、matches、Match 都不改。
- 日誌（下次 LAN 測試對時間線用）：rooms 記 `room start room=… allocated match=… in N ms` 或 `room start room=… failed code=… in N ms`。

### 3.2 Client 房間畫面的兩頁

```
  房間頁 ──（房主按開始且上次讀到全員準備：同一幀）──────────────┐
    │   ──（讀到 state == "starting"：任何成員）─────────────────┤
    │                                                           ▼
    │                                                     開房 loading 頁
    │                                                           │
    │◀──（start 被拒／讀到 open：顯示原因）─────────────────────┤
    │◀──（started 但 connect 讀不了：顯示原因）─────────────────┤
    │                                                           │ 讀到 started＋自己的 connect
    ▼                                                           ▼
  （大廳：404／410／not_member，照舊）                     MultiGame（它自己的 Loading 頁接手）
```

- **開房 loading 頁**：`pvp_game.json` 新增 canvas `starting`，版面和遊戲的 `loading` 相同（標題「読み込み中」、進度條、狀態一行），**沒有「中止」**（照 `departing` canvas 的先例：開房中 rooms 不收 `leave`，所以這頁沒有出口）。房間畫面建好時就先載入 `pvp_game.json`，換頁不用等載入。
- 換頁的做法照 `ResumeScreen` 的先例：放 loading 的根、拿掉房間的根（房間的按鈕、Enter 都不在了，所以不會第二次送 `start`）；回房間頁時反過來。
- 文字（說明在等什麼）：
  - 房主按下、`start` 還沒回：「開始しています…」
  - 房間是 `starting`：「対戦サーバーを起動しています…（N 秒）」，N 從這台進這頁起算，讓變慢時看得出還在動。
  - 進 `MultiGame` 之後是遊戲 loading 原本的文字（「データを読み込んでいます…」→「対戦に接続しています…」→…，`ClientWorld.cpp:2093-2106`），本卡不改。
  - 進度條在開房頁固定 0（遊戲的 loading 也從 0 開始，接得上）。
- 回房間頁時狀態列顯示原因（`said`，和現在動作被拒的字留著的規則相同，`RoomScreen.cpp:49-53`）：`start` 被拒是它的錯誤碼（現有的 `GatewayErrorText`）。
- 開房失敗（`start_error`）的字分房主與成員：房主「対戦を始められませんでした（理由）。もう一度開始してください」；成員「対戦を始められませんでした（理由）。部屋主がもう一度開始できます」。理由用 `GatewayErrorText` 對碼的說法（實作時的偏離：`GatewayErrorText` 對這兩個碼只有整句「対戦を始められませんでした。もう一度開始してください」，沒有單獨的理由，所以理由寫在 `RoomScreen.cpp` 的 `StartFailureText`：`no_match_available`「対戦サーバーを用意できません」、`allocation_failed`「対戦サーバーの準備に失敗しました」。`GatewayErrorText` 那一行在 `start` 的路徑上已經到不了，但改它會動既有判定（`ClientTests.cpp` 的 `text("no_match_available", 503)`），留給後續）。**只要讀到的房間帶著 `start_error` 就顯示**，不限從開房頁回來的人：失敗得比一次讀房間（0.75 秒）還快時，成員從沒看到 `starting`，也要知道剛才開始失敗了（缺口 G1）。下一次開始時 rooms 清掉它，字也跟著消失。
- 開房頁讀不到房間（Gateway 斷了、逾時）：頁上的文字換成讀不到的理由＋「再試行しています」，繼續每 0.75 秒讀；**連續 30 秒**讀不到 → 回房間頁並顯示理由（房間頁有「退出」，大廳也會說 Gateway 連不上）。30 秒算的是「連續讀失敗」，開房慢但讀得到時不會觸發，和 rooms 的上限無關（缺口 G2）。常數放在 `kPollEvery` 旁邊（遊戲層的時間常數照現有寫法）。
- 房主按下時，若上次讀到的房間不是全員準備，照現在送 `start`、留在房間頁等拒絕（不先閃一下 loading；既有測試 `[pvp-room-refusal-stays]` 不變）。這時 rooms 若照樣受理（上次讀到的已經過時），開房頁出現時清掉按下時的字（`said`「開始しています…」），回房間頁時說的才是開房的結果（設計審查 S1）。
- 日誌：`room: loading page up (pressed start | the room is starting)`、`room: started after N ms`、`room: the start failed after N ms: <code>`。

### 3.3 和不採用的 B（房間顯示「開房中」）的差別

B 是房間畫面還在、多一行字（12-14 其實已經有「開始しています…」這行，使用者仍覺得「按了沒反應」）。本設計是整個畫面換成**和遊戲 loading 同一份文件、同一個版面**的頁，房間的成員、按鈕都不在；拿到 connect 後換到 `MultiGame`，它的 Loading 頁接在同一個位置。玩家看到的是「按下 → loading → 遊戲」一條線。
誠實寫明：技術上前半段仍是房間畫面（Room 的 Frame World），換到 `MultiGame` 時 Frame World 會換一次，中間可能有和現在一樣的短暫黑幀（現在 Room → MultiGame 就有這次換），本卡不處理。

### 3.4 Brief 的四個問題

1. **全員如何立刻進 loading**：「loading 頁本身先出來、拿到 connect 再連」（3.2）。不採用「進 MultiGame 但還沒有 connect」，理由：
   - Net 只在 World 第一幀讀連線目標（`NetModule.cpp:57-68`），後補 connect 要換 Sim World（地圖再建一次）或改 Engine；本卡不動 Engine。
   - 遊戲畫面裡用到 `origin.connect` 的地方（`ClientWorld.cpp:1938、2832、2951、2985、3004`：重連、上繳、換段、結束判定）都假設有 connect，要加「還沒有」的分支，等於改遊戲畫面的流程。
   - 已核准的 game-flow 宣告 G4／P6（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:29`、`gateway-declaration.zh-Hant.md:15`）：多人的遊戲 World 在開始拿到 connect 時才帶、第一幀就連；本設計不動它。
   - 它唯一的好處是開房與資源載入並行（12-14 的機器上遊戲 loading 約 1～2 秒），不是這次的問題（使用者：重點是「按了沒反應」）。
   房主在按下的那一幀換頁；其他成員在下一次讀到 `starting` 時換頁（最多 0.75 秒＋一次往返）。
2. **開房失敗**：rooms 回 `Open` 並把錯誤碼放進 `start_error`；在開房頁的成員讀到 `open` 就回房間頁；房間頁只要房間帶著 `start_error` 就顯示原因，所以沒進過開房頁的成員也看得到（3.2、3.5）。準備狀態不清，房主可以直接再按。
3. **房主的 start 請求**：不再抱著開房的整段時間（3.1），回應是一般的往返，5 秒逾時只在 Gateway 真的連不上時出現；開房頁沒有按鈕，不會重複送；就算重送（同鍵重試或別的鍵），`Starting` 時回房間而不是 409。
4. **任何一段變慢都成立**：每一段都由頁上的文字說明、且有終點：

| 段 | 誰擋 | 終點 |
|---|---|---|
| `start` 請求 | 開房頁「開始しています…」 | 一次往返；Gateway 連不上 5 秒逾時 → 回房間頁並顯示（之後的讀房間決定：若其實已在 `starting` 就再進開房頁） |
| 開房（Match 程序建立） | 開房頁「対戦サーバーを起動しています…（N 秒）」 | rooms 的 `allocate` 最多 3×10 秒 → `Open`＋`start_error=allocation_failed` → 全員回房間頁 |
| 連線、資產、預熱、第一幀 | 遊戲的 Loading 頁（現有） | 現有：握手逾時等照 `JudgeAttemptEnd`／`LeaveOnEnd`；資產失敗不擋（game-flow 3.5） |
| 等其他玩家 | 遊戲的 Loading「ほかのプレイヤーを待っています…」（現有） | Match 的 `--start-deadline-seconds`（預設 60，game-flow 3.5） |

殘留（記下、不在本卡處理）：rooms 放棄（>30 秒）之後 matches 才把 Match 起好時，那個 Match 沒人連、空跑到 `IdleSeconds`（60 秒）自己結束，期間佔一個埠。見第 9 節的〈後續小事〉候補。

### 3.5 每一種失敗，每台 Client 看到什麼（使用者 2026-12-16 補充）

| # | 失敗 | 在哪一段 | 房主看到 | 其他成員看到 | 現有／本卡 |
|---|---|---|---|---|---|
| 1 | `start` 被拒（`not_all_ready`、`not_owner`、`room_started`…） | 按下 | 房間頁狀態列：拒絕的理由 | 房間沒有變，沒有事發生，不顯示 | 現有（`RoomScreen.cpp:144-151`） |
| 2 | `start` 送不到（Gateway 連不上，5 秒逾時） | 按下 | 開房頁 → 房間頁：「Gateway（…）に接続できません」 | 房間沒有變；他們自己的讀房間也失敗時，房間頁狀態列顯示（現有） | 本卡 |
| 3 | 開房失敗（`no_match_available`、`allocation_failed`、超過約 30 秒） | 開房中 | 開房頁 → 房間頁：「対戦を始められませんでした（理由）。もう一度開始してください」 | 開房頁 → 房間頁：「対戦を始められませんでした（理由）。部屋主がもう一度開始できます」；沒看到 `starting` 的成員也顯示 | 本卡（G1） |
| 4 | 開房中讀不到房間（Gateway 斷了） | 開房中 | 開房頁的文字：讀不到的理由＋「再試行しています」；連續 30 秒 → 房間頁並顯示理由 | 同左 | 本卡（G2） |
| 5 | `started` 但自己的 connect 讀不了 | 拿到 connect | 房間頁：「Gateway の接続先を読めません: …」 | 同左（每台各自判斷） | 現有（`RoomScreen.cpp:179-180`） |
| 6 | 房間不在了（404、410、`not_member`） | 任何時候 | 回大廳並顯示理由 | 同左 | 現有（`RoomScreen.cpp:144-149`） |
| 7 | 連 Match 失敗（握手逾時、被拒、Match 關閉、地圖讀不了） | 遊戲的 Loading | 回大廳並顯示理由（`EndText`） | 同左 | 現有（`ClientWorld.cpp:1852-1866、2970-3041`）；字見 G3 |
| 8 | 有人一直載不完 | 遊戲的 Loading | 「ほかのプレイヤーを待っています…」，最多 60 秒後照常開始 | 同左 | 現有（game-flow 3.5） |

- 1 的成員不顯示：房主的請求被拒時房間沒有任何改變，成員那邊沒有事件，顯示反而讓人以為出事了。
- **G3（字）**：7 的握手逾時現在說「Match から応答がありません。アドレスと Match の起動を確かめてください」（`ClientWorld.cpp:1861`），是給 `--connect` 手動輸入位址的人看的；從房間進來的玩家不知道「アドレス」是什麼。從 Gateway 的房間進來（`GameOrigin::room != 0`）時改說「対戦サーバーから応答がありません」，`--connect` 照舊。只改字，不改流程。

## 4. 協議與資料格式的變更（上段，要核准）

Gateway 宣告 D3（`games/object_fps_pvp/docs/gateway-declaration.zh-Hant.md:68-90`）：

| 項目 | 現在 | 改成 |
|---|---|---|
| `POST /v1/rooms/{id}/start` 的成功回應 | 開房做完的房間（`started`＋自己的 `connect`） | 開始受理的房間（`starting`）；結果之後由 `GET /v1/rooms/{id}` 讀 |
| 開房失敗 | 只有 `start` 的回應：503＋錯誤碼 | `start` 的回應已是 200；房間回 `open` 並多 `"start_error":"<code>"`（上一次開始失敗的碼；下次開始時清掉；沒有失敗時不出現） |
| `starting` 時的 `start` | 409 `room_starting` | 200＋房間 |
| 其他（`join`／`leave`／`ready` 在 `starting`） | 409 `room_starting` | 不變 |

- 內部協議 D4（rooms ↔ matches）、token、Match 的參數都不變。
- `start_error` 的名字照房間摘要已有的 `team_rules`（同一層的欄位用 snake_case）。碼照 D3「錯誤碼只說發生了什麼」（AGENTS §1-9），怎麼顯示由 Client 決定。
- Client 與 services 同一個包發佈（LAN 包），沒有舊 Client 對新 services 的組合要相容；`/v1` 不升版。
- 文件同一個 PR 更新：Gateway 宣告 D3／D4 的對應句、game-flow 宣告 3.4（房間一節）加修訂、`gateway-client-handoff.zh-Hant.md` 的 `start` 說明。

## 5. 測試（先寫、先看它失敗）

### 5.1 services（`go test`）

- rooms：allocator 被擋住時，`start` 立刻回 `starting`，`GET` 也是 `starting`；放開後 `GET` 是 `started`＋`connect`。（修之前失敗：`start` 會卡到 allocator 回來）
- rooms：allocator 拒絕 → `GET` 是 `open`＋`start_error=no_match_available`；再一次 `start` 清掉 `start_error`。
- rooms：`starting` 時的 `start` 回 200＋`starting`（修之前 409）。
- stack：兩個使用者經 Gateway，房主 `start` 之後**另一位成員**讀到 `starting`，之後讀到自己的 `connect`。

### 5.2 Client（`ClientTests.cpp`，假 Gateway）

`FakeGateway` 加：`start` 回 `starting`、讀房間回 `starting` 直到 `StartRoom()`；`FailStart(code)`（讀房間回 `open`＋`start_error`）；房間由別人當房主（看別人按開始）。

| 標籤 | 判定 |
|---|---|
| `[pvp-room-start-loading-now]` | 房主按開始、`start` 被 `Hold` 住：下一幀房間的根已拿掉、開房頁（canvas `starting`）在，文字「開始しています…」 |
| `[pvp-room-start-member-loading]` | 非房主：讀到 `starting` 後進開房頁，文字含「対戦サーバーを起動しています」 |
| `[pvp-room-start-once]` | 開房頁時再按 Enter／點擊，`POST …/start` 只有一次 |
| `[pvp-room-start-failed-back]` | `starting` → `open`＋`start_error`：回房間頁，房主與成員各是 3.5 第 3 列的字 |
| `[pvp-room-start-failed-unseen]` | 成員從沒讀到 `starting`，第一次讀到就是 `open`＋`start_error`：房間頁狀態列仍顯示失敗（G1） |
| `[pvp-room-starting-read-problem]` | 開房頁時讀房間失敗（`FailRoomReads`）：頁上文字是理由＋「再試行しています」；連續 30 秒（Client 的時間）→ 房間頁並顯示理由（G2） |
| `[pvp-game-handshake-from-room]` | 從房間進來的遊戲握手逾時：回大廳的字是「対戦サーバーから応答がありません」；`--connect` 的照舊（G3） |
| `[pvp-room-start-to-game]` | `starting` → `started`＋connect：換 `MultiGame` |
| `[pvp-room-start-refused-back]` | 開房頁上 `start` 被拒（讀房間同時失敗，只有 `start` 自己的回應能帶回）：回房間頁，狀態列是拒絕的理由（3.5 第 2 列；實作時由設計審查 S2 補上） |
| `[pvp-room-start-stale-word]` | 房主按下時上次讀到的還不是全員準備、rooms 照樣受理：開房頁出現；開房失敗回房間頁時狀態列是開房失敗的字，不是「開始しています…」（實作時由設計審查 S1 補上） |
| `[pvp-room-starting-unreadable]` | 開房頁時讀到的房間讀不懂：頁上文字是理由＋「再試行しています」，和讀失敗一樣算進連續 30 秒（實作時由純淨 Code Review 補上） |

既有的 `[pvp-room-refusal-stays]`、`[pvp-room-connect-unreadable]`、`[pvp-room-start-refused]` 判定不變（前者不進開房頁；後者從開房頁回房間頁，判定讀的是畫面與狀態列）。
network（本機、`-L network`）：`network: through the Gateway …`（`ClientTests.cpp:5500`）經真的 services 走非同步開始，判定不變。

### 5.3 改判定的檢證（既有 Go 測試）

要改的判定：`stack_test.go:146-150`（`start` 的回應是 `started`）、`:255`（`start` 回 503 `no_match_available`）、`:214`、`:230`、`:348`（`start` 後立刻當作已開始）、`rooms_test.go:50-53`（`start` 的回應是 `Started`）。

1. **守的性質**：一次開始，房間的每位成員各拿到一張能進同一個 Match 的票；被拒的開房讓房間回到可再開始，並說出原因；同鍵最多起一個 Match。
2. **放寬的面**：`start` 的回應不再帶結果（`connect` 或錯誤碼）。
3. **收緊的面**：`start` 必須在開房結束前就回（新測試用擋住的 allocator 證明）；失敗原因必須讓**每位成員**從房間讀到（原本只有房主的回應有）。
4. **放寬的性質是否仍被守**：「每位成員的票能被 Match 接受」由 `stack_test.go:159-173` 對每位成員 `GET` 後驗 token 的判定繼續守（改成先等到 `started`）；「被拒回 open」由 `:256-258` 的 `GET` 判定繼續守，並加 `start_error` 的判定；同鍵一次由 `rooms_test.go:54-56` 的鍵判定繼續守。
5. **根據與證據位置**：本宣告第 4 節；測試輸出放主 checkout `build/evidence/v8-arch-gyo2-start-to-loading/`。

## 6. 突變（D184 範圍 A）

登記在 `games/object_fps_pvp/docs/mutations.json`，只跑本批相關的（新的、find 落在 `rooms.go` 的 `start`／背景 `allocate` 結束處理、`RoomScreen.cpp` 的換頁）：

- rooms：失敗時不回 `Open`（房間卡在 `starting`）；不寫 `start_error`；開始時不清 `start_error`；`start` 改回同步等 `allocate`；`Starting` 的 `start` 回 409。
- Client：按下不換頁；讀到 `starting` 不換頁；讀到 `open` 不回房間頁；開房頁時不拿掉房間的根（會第二次送 `start`）；只在開房頁回來時才顯示 `start_error`（G1）；讀失敗不累計時間（G2）；握手逾時的字不分來源（G3）。
- 既有 `pvp-gw-` 中 find 落在 `rooms.go` `start` 的突變重跑（判定改了的那幾個測試會殺它們）。
- 合併前完整重跑在 Linux 主機（`docker --context gyo-linux`；開 seed 前查 `--filter name=seed`、主機 CPU 合計 ≤16；seed 4 CPU／8 GiB、最多 2 段各 2 CPU／4 GiB）。

## 7. 模型、檔位、審查

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high | 上段（協議）；照 brief |
| 設計審查（〈每批的設計審查〉） | Opus／high | 批次表規定；看第 5 項別家對照 |
| 純淨 Code Review | `pure-code-reviewer`，model 參數覆寫 Opus／high | 遊戲層、非機制級（`pure-review-fable-only-for-mechanism` 的判準）；報告寫明和實作同模型 |
| 改判定的檢證者 | Opus／high | 上段不用小模型（navigator） |

不動 Engine。若發現要 Engine 的機制（例如 UI 根不能在同一畫面換文件），停下回報。

## 8. 步驟與估時

| 步 | 內容 | 估時 |
|---|---|---|
| 1 | services：非同步開始、`start_error`、`Starting` 的 `start` 回 200、日誌；Go 測試（新＋改判定） | 2.5 h |
| 2 | Client：`starting` canvas、房間畫面兩頁與換根、文字與秒數、失敗提示（3.5 的 G1～G3）、日誌；`FakeGateway` 與 8 個新判定 | 5 h |
| 3 | 文件（D3／D4、game-flow 3.4 修訂、交接說明）、dev_log | 1 h |
| 4 | 本機 ctest（含 network）、範圍 A 突變、設計審查、純淨 Code Review 與處置 | 2.5 h |
| 5 | PR、L1 三平台、Linux 主機完整突變（背景） | 1 h |
| | **合計** | **12 h** |

### 停止條件

1. 要改 Engine（UI、net、orchestration 任一處）才做得到 → 停下回報。
2. 要改判定的既有測試超出第 5.3 節列的 6 處（含任何 C++ 測試的判定）→ 停下回報。
3. network 的實機線（`network: through the Gateway`、`network-room:`）因非同步開始而失敗、且原因不在第 3 節設計內 → 停下回報。
4. 超過估時 1.5 倍（18 h），或單一問題超過 2 h → 停下回報。

### 驗收

- 自動：上面的 Go 與 Client 測試、network 線、L1 三平台綠。
- 實機（交使用者，不在本卡跑）：下次 LAN 測試時，房主按下的那一刻自己進開房頁、其他人 1 秒內進；log 的 `room: …` 三行與 rooms 的 `room start …` 對得出每一段花多久。

## 9. 待開卡清單與〈後續小事〉

- **待開卡清單**：無。本卡要的都在範圍內；第 3.4 節 1 的「開房與資源載入並行」不開卡（不是這次的問題；要做時要改 G4／P6 與 Net 的第一幀規則，屬新功能，本週不開）。
- 〈後續小事〉候補（合併時由主會話判要不要登記）：rooms 放棄（>30 秒）之後 matches 才起好的 Match 空跑到 `IdleSeconds` 才結束；觸發條件：下一次動 `games/object_fps_pvp/services/matches/` 的批。
- 開卡 brief 已查過〈後續小事〉沒有指向本卡的列；本宣告另搜 `RoomScreen`、`rooms.go`、`room_starting`，也沒有。

## 10. 要核准的事

1. 第 4 節的外部協議變更（`start` 立刻回 `starting`、`start_error`、`starting` 時的 `start` 回 200）。
2. 第 3.4 節 1 的選擇：開房 loading 頁在房間畫面裡、拿到 connect 才進 `MultiGame`（不採用「先進 MultiGame 再補 connect」）。
3. 第 5.3 節的 6 處改判定。
4. 第 3.5 節的失敗提示（G1 成員也看得到開房失敗、G2 開房中連續 30 秒讀不到就回房間頁、G3 從房間進來的握手逾時改字）。
