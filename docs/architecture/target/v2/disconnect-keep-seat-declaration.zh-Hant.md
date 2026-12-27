# 事前宣告：斷線保留座位——短線重連接回原本的角色、逾時才算中途退出（`v8-arch-gyo2-disconnect-keep-seat`）

上段（網路與權威、玩家資料）。**本卡只寫宣告；使用者動工前核准之前不動工。**

修訂 9（2026-12-26，`v8-product-pvp-reconnect-leave`）：補第 4.11 節沒寫到的三種時機——重連還沒接上就離開、確認框開著時這局的連線結束、已確認離開後連線結束或才接上。規則不變（主動離開＝清 `entry`、算一次死亡），只補程式漏掉的情形；寫在第 4.11 節〈重連途中的離開〉。

修訂 8（2026-12-04）：**推翻使用者核准過的第 9.4 節：取消 K5，`hold_seconds` 的出貨值改成「保留到這一局結束」**（HANDOFF `v8-arch-gyo2-seat-hold-until-round-end`，使用者在 side chat 定、主會話轉告）。原話（依序）：「這個例子就是單純的遊戲設計的問題，就目前來說，就根本無法重現，簡單來說就是我開始遊戲後，房間入口就被關閉了。我有沒有座位，新玩家都無法入場。」「你覺得離場和被打死有什麼區別？」「對於玩家來說。」「對，保留到一局結束，下一個」。
- **前提不成立**：第 9.4 節（與 P12 的「實測重開所需時間＋餘裕」）背後的前提是「保留太長，斷線的人會一直佔位」。開打後房間入口就關了（P5：新玩家不能中途加入），有沒有空座位，新玩家都進不來，所以佔位擋不到任何人。寫第 9.4 節時沒有對照 P5。
- **為什麼可以不設上限**：照 P1、P7，逾時離場＝死亡＝全丟；對斷線的玩家，「回來時已被打死」和「逾時離場」結果一樣。保留長，玩家不多損失；保留短，只讓能回來的人回不來。量出來的只是技術下限，不必量。
- **改了什麼**：第 4.3 節的 `seat` 表 `hold_seconds` 變成**可省略，省略＝保留到這一局結束**（表示方式與理由在第 4.3 節）；出貨的多人端 `rules/seat_rules.json` 是 `{ "version": 1 }`。到結算時還沒回來照 P5 離場（死亡），這條原本就有。作者仍可寫固定秒數（「給作者設定、進 `rulesDigest`」不變）。存檔 `entry.hold_seconds` 跟著可省略（第 4.10 節），`ResumeMatch` 沒有秒數時不按時間放棄（第 4.7 節）。K5 與第 9.4 節取消，原 Q1～Q3（區網 port、量幾次、Client Package）不再問。
- **之後再定、這次不動**：離場時物品刪除（現行 Q4）還是留成屍體（P11），記成 I4 的事。

修訂 7（2026-12-04）：**`seat` 的位置照 #422 改**（`v8-arch-gyo2-map-is-map`；[map-is-map 宣告](map-is-map-declaration.zh-Hant.md)第 7 節 #404 列；細節記在[存檔批宣告](save-loadout-declaration.zh-Hant.md)修訂 11）。模式規則表拿掉，`seat` 改放多人端 `plays/multi.json`、只有多人端必填（種類表 `world/Rules.cpp` 的 `kMultiEnd`）；值、必填、進 `rulesDigest`、程式無預設都不變。本文的「模式規則表」「`core_pvp.json`、`sandbox.json`」照當時寫法保留，現在讀作「多人端 `plays/multi.json`」。

修訂 6（2026-12-01）：主會話轉來 `-keep-seat-net-settings-and-tradeoff`（修訂 5 已先照 HANDOFF 寫入），補上「兩端哪些值要一致」的源碼判斷：握手不比這四個值，沒有必須相等的，只有大小關係（第 4.12 節的表）。

修訂 5（2026-12-01）：net 的連線設定也放設定檔，「躲危險」記成已知取捨（HANDOFF `v8-arch-gyo2-keep-seat-net-settings-and-tradeoff`）。原話：「1）照建議。2）可以記下來，不過目前風險還沒有那麼誇張，這個是玩法設定的問題，只有在上線之後經歷真實玩家對戰才好處理，想是想不出來的。（強行設定反而還會影響正常玩法）」→ (1) Client 的 `client.json` 與新的 Match 設定檔 `match.json` 各加 `net` 區塊，遊戲讀出來放進 `NetProductOptions::session` 傳給 net，Engine 不改（第 4.12 節）；(2) 第 12 節記已知取捨，不加對策。

修訂 4（2026-12-01）：秒數改放設定檔（HANDOFF `v8-arch-gyo2-keep-seat-seconds-in-config`）。原話：「#406 秒數應該是給作者設定的，並且不要寫在代碼裡。放在配置中。」列出另外三個寫在程式碼裡的秒數後：「照建議。」→ `hold_seconds` 照舊在模式規則表；Client 的三個運作參數搬到新的出貨設定檔 `client.json`（第 4.12 節）。敵對式檢查（Opus／high，脈絡分離）blocker 2、should 7、nit 6 的處理在第 14 節；為了 blocker 改了第 4.5、4.7、4.8、4.10、4.11 節（接手要用上繳的 `request` 確認、`entry` 記 userId 等）。

修訂 3（2026-12-01）：**決策點全部定完**。(1) 使用者更正主動退出（HANDOFF `v8-arch-gyo2-keep-seat-voluntary-leave-fix`），原話：「Alt+F4、按右上角 ×，這些都是無法控制的。全部考慮多了就多到爆了，kill 命令呢？ window 任務管理器呢？所以不考慮，我們只考慮自己的路徑。」→ 拿掉修訂 2 的「關視窗算主動、跳確認框」；只處理遊戲自己的選單離開，其他一切結束方式不判別、不攔截，`entry` 還在＝意外。(2) Q2、Q4、Q5、Q7 都選 A（HANDOFF `v8-arch-gyo2-keep-seat-q2-q4-q5-q7`），原話：「照建議」。(3) 照 I1 現況對齊：I1 照現狀合併、缺口 (1) 留給本題，缺口 (2)「清單用一次」I1 已做（`-i1-gap1-deferred`；I1 head `fe1b543a` 的 `TakeCarried`，`PvpWorld.cpp:846`）。(4) 新增第 6.1 節「併進 #404 的範圍」（對齊 #404 第 6.11 節）。(5) 收尾一致性檢查、敵對式檢查（第 14 節）。

修訂 2（2026-12-01）：加「玩家主動退出」這條路（HANDOFF `v8-arch-gyo2-keep-seat-voluntary-leave`）。原話：「有一個路徑，如果玩家主動退出呢？」side chat 列出 A／B／C 後：「OK，照建議。主動和意外就只要抓標誌位就可以了，清掉的是主動，登錄看還有 的那就是意外。」決定：選單「離開這一局」與直接關視窗（Alt+F4、×）都算主動，確認後用遊戲自己的訊息（#404 A1 的通道）告訴 Match、Match 立刻讓他離場；存檔的 `entry` 是唯一的標誌位（主動退出時清掉；啟動時還在＝意外）。新增第 4.11 節；改第 0、2、5、6、8、9、10 節；第 9.1 節照記憶 `tests-protect-mechanism-by-layer` 重分類。修訂 1、0 的缺陷：只分 `Timeout`／`ClosedByRemote`／`Refused`，沒列「玩家意圖」，主動退出的人會被留在原地挨打到逾時、下次啟動還被自動送回去。

修訂 1（2026-12-01）：使用者推翻 Q1、Q3、Q6 的推薦，Q3、Q6 合成一件（HANDOFF `v8-arch-gyo2-keep-seat-q1-q3-q6`）。原話：「Q1，這個180是假的，這個完全沒有重連的效果，例如遊戲異常，直接退出，但是遊戲重新啟動時，如何重連？（應該是要自動偵測，應為房間已經關閉了）。」「另外這個東西和Engine無關，應該是在遊戲層做的，因為斷線重連是遊戲邏輯，Engine機制其實已經有了。」side chat 確認「同意 A＋約束：全部在遊戲層、不碰 Engine」後：「對」。改了第 0、2、4.3、4.7、4.8、5、6、7、8、9、10、12 節；新增第 4.10 節（Match 識別碼）、第 9.4 節（量重開所需時間）。修訂 0 的缺陷：有 Gateway 時當掉重開要玩家自己按「対戦に戻る」；直連（`--connect`）時當掉重開回不去；180 秒沒量過。

修訂 0（2026-12-01）。依據：gyo2 `01028fcf`；I1 #390 head `b1c9d8a7`（未合併）；存檔批 #404 head `c40ffb7e`（未合併，宣告修訂 7）；I2 #401 head `b72a1b9d`（未合併）。以下 I1 的行號都是 `b1c9d8a7` 的 `games/object_fps_pvp/src/world/PvpWorld.cpp`（修訂 3 時 I1 head 是 `fe1b543a`，行號有位移：`SeatPlayers` `:788`、刪角色 `:856`、`Release` `:807`、`TakeCarried` `:846`、`ControlOwnPlayer` `:973`、`Seats::Take` `:1356`；`MatchInfo` 的 `HashValue` `:122` 與 codec `:282` 不變）。

**狀態**：方向與 Q1～Q7、主動退出都已定（第 7 節）。Q7 定為併進存檔批 #404：本宣告是 #404 第 6.11 節「待 #406 定案後對齊的條目」的依據，併入的部分照 #404 第 6.11 節另交使用者核准（第 6.1 節）。

使用者已核准的方向（HANDOFF `v8-arch-gyo2-disconnect-keep-seat`，原話「其實關鍵是短線重連，如果直接刪掉了，玩家重連之後會如何，應為，玩家當時身上已經沒有存檔了。存檔在match」），本宣告**不重列成選項**：

1. 斷線不刪玩家，保留座位；同一個 userId 重連時接回原本的實體；逾時沒回來才算「中途退出＝死亡」。
2. 保留多久、可不可以重連是模式規則，放在模式規則表（和存檔批 C1 的 `result` 同一處）。
3. `ItemIn` 維持 `Detach`（統合 S4 不改）；逾時死亡後物品刪除、掉地上或轉到屍體上，由遊戲決定（`system-contract-page.zh-Hant.md:693`「掉到地上還是刪掉，遊戲在那裡決定」）。
4. 守恆測試：持有者被刪之後，World 裡不留下「既沒有 `ItemIn`、也沒有 `OnGround`」的物品。

---

## 0. 先用遊戲講

小明帶著射釘槍和 120 發進了核心 PvP 的一局。進場時 Client 已經把存檔的「身上」交給 Match、清空了磁碟上的那一份（存檔批 #404）；從這一刻起，射釘槍只在 Match 的 World 裡。

**現在（I1 `b1c9d8a7`）**：小明的路由器重開。前 1 秒照常；1～10 秒 net 算「中斷」，連線還在，Match 沿用他最後一格輸入（`Replication.hpp:636-667`）；第 10 秒連線結束，`SeatPlayers` 刪掉他的角色（`:895`），射釘槍因為 `ItemIn` 是 `Detach` 變成孤兒、留在 Match 裡沒人看得到也撿不到。小明的 Client 回大廳（`ClientWorld.cpp` 的 `LeaveOnEnd`），大廳只列開著的房間，他回不去。就算回得去，存檔的「身上」已經空了，Match 也已經刪了角色——**東西永久消失**。

**這份宣告之後**：第 10 秒連線結束，Match **不刪角色**，只把他的座位標成「空著」：角色站在原地、不再動（輸入歸零），照常會被打；座位不讓給別人（11-25 已定）。小明的 Client 看到逾時，自己重連（Q3）：照存檔裡記的「這一局在哪」（有 Gateway：房間；直連：Match 的位址），重新拿票、建一個新的 Client World、握手；Match 認出同一個 userId，把新連線接到原本那個角色上，整份 World 重送給他（net D-8 本來就這樣）。他回來時角色在原地、射釘槍還在手上。如果他在保留時間（模式規則表，Q1）內一直沒回來，Match 才把他當成中途退出：角色刪掉、身上的物品照遊戲選的處理（Q4）、之後再連進來會被拒（Q2）。

**當掉也一樣**：小明的遊戲閃退。他重新開遊戲，Client 一啟動就看到存檔裡有一筆沒結束的進場紀錄（`entry`），不必他去找按鈕，畫面直接顯示「再接続中…」並連回那一局（可以取消）；有沒有 Gateway 都一樣。對方說這局已經結束（Gateway 回 410、Match 拒絕、或連到的是同一個位址上重開的另一局）時，Client 清掉這筆紀錄，照中途退出結算。

**自己離開不一樣**：小明打不贏，按選單的「この対戦を離れる」，遊戲再問一次「持ち物は全部失います」。他確認後，Client 先把存檔的進場紀錄清掉、寫進磁碟，再告訴 Match「我走了」；Match 當場讓他離場（算死亡、物品照 Q4、之後再連照 Q2 拒絕），不會讓角色站在原地挨打到保留時間結束。下次開遊戲，存檔裡沒有進場紀錄，就不會被送回這一局。**紀錄被清掉的是主動、啟動時還在的是意外**，Client 不另外判斷：直接按 ×、Alt+F4、kill、工作管理員、當機、斷網，都沒走遊戲自己的「離開」，紀錄還在，一律當意外、自動重連。

---

## 1. 現況（讀程式與 git）

### 1.1 net：斷線、中斷與重連（Engine，已有）

| 事實 | 位置 |
|---|---|
| Client 端狀態：連線、**中斷**（`interruptAfter` 1 秒，連線保留）、斷線（`timeoutAfter` 10 秒，理由 `Timeout`） | `engine/modules/net/include/engine/net/Handshake.hpp:124-129`、`ClientSession.hpp:18-25` |
| 斷線偵測只在 UDP 上：任何合法 datagram 都刷新存活，沒資料時才送 keepalive（記憶 `udp-only-liveness` 的原則） | `net-module-declaration.zh-Hant.md` D-8、`Handshake.hpp:119-122` |
| 重連一律是新的連線：產品換新的 Client World（`ReplaceWorld`），用同一個 userId 握手；新 World 沒有舊的複製實體、Match 重送整份、重新對時 | `net-module-declaration.zh-Hant.md` D-8（`:337-356`）、`net.zh-Hant.md` 第 9 節 |
| **Player 怎麼接回來，由產品依使用者 id 決定**（P15：Engine 不為「斷線重入用同一個編號」加機制） | `net-module-declaration.zh-Hant.md:74`、`:350`；HANDOFF `-nested-same-id-respawn-not-engine` |
| `Peer{connectionId, userId}`、`PeerConnected`／`PeerDisconnected{peer, userId, reason}`；Peer 不是 Player（P12） | `NetModule.hpp:36-71` |
| `PeerControls{entity}` 由產品寫；`ApplyInput` 把那個 Peer 的輸入寫進它控制的實體；**缺格時沿用上一格**（`held` 清掉單次觸發） | `Replication.hpp:588-591`、`:636-667` |
| 同一個 endpoint 更大的 salt＝重連，驗過才結束舊連線（`ClosedByRemote`） | `net.zh-Hant.md:313` |

### 1.2 Match：座位與入座（遊戲，I1）

| 事實 | 位置 |
|---|---|
| `Seats`：admission 時每個使用者佔一個座位，**按連線計數**；連線結束 `Release` | `PvpWorld.hpp:132-153`、`PvpWorld.cpp:848`、`:1393-1414` |
| `SeatPlayers` 已有兩條「新連線接手舊角色」的路（使用者 11-25 `-direct-connect-and-kick-old`「同一個userId可以頂掉」，#340）：(a) 舊連線還開著 → 關掉舊的、接手；(b) 同一幀舊的結束、新的進來 → 接手 | `PvpWorld.cpp:821-892`；`tests/object_fps_pvp/world/ReplaceTests.cpp` |
| 連線結束、同一幀沒人接手 → **刪掉角色**；`ItemIn` 是 `Detach` → 物品變孤兒 | `PvpWorld.cpp:894-895` |
| 進場清單 `CarriedAtEntry::byUser` 用完**不拿掉**；新入座時生成（I1 head `fe1b543a` 已改成 `TakeCarried` 用完拿掉，`:846`、`Carried.cpp:89-96`） | `PvpWorld.cpp:796-813`、`Carried.hpp:40-43` |
| Client 認自己的角色靠 `Owner.userId == LocalUser`，不靠實體編號 | `PvpWorld.cpp:1010-1021`（`ControlOwnPlayer`） |
| `match_main` 的 `--idle-seconds`：`Seats::Taken()` 為 0 持續 N 秒就結束這一局（Gateway 給 60） | `games/object_fps_pvp/src/match_main.cpp:414-430` |

### 1.3 Client 與 Gateway（遊戲）

| 事實 | 位置 |
|---|---|
| 斷線（Refused、逾時、`ClosedByRemote`）→ 回大廳並顯示理由，**不自動重連** | `game-flow-declaration.zh-Hant.md:114`；`LeaveOnEnd`（I1 `ClientWorld.cpp:1795-1830`） |
| `LeaveOnEnd` 的註解已寫「房間不離開，玩家仍是成員，Match 還在時房間會給新的 connect」，但回大廳時沒帶 room id | I1 `ClientWorld.cpp:1826-1829` |
| 大廳只列開著的房間；沒有「回到對戰」的入口 | `src/client/LobbyScreen.cpp`；`services/rooms/rooms.go` 的 `list`（只列 `Open`） |
| 已開始的房間的成員 `GET /v1/rooms/{id}` → Gateway 向 Match 服務要**新的票**；Match 已結束 → 410 `match_ended` | `services/rooms/rooms.go:189-233` |
| 被頂掉的 Client 收到 `ClosedByRemote`，**不要自動重連**（否則同一使用者兩個 Client 互頂） | `docs/gateway-client-handoff.zh-Hant.md` 第 4 節 |

### 1.4 存檔批 #404 依賴的語意（宣告修訂 7）

- 第 6.3 節：Client 的 `EntryCarried{request, items, receipt}` 只在記憶體；每條連線都重送 `HandInCarried{request}` 直到拿到這條連線的收據；Match 的 `TakeHandIns` 表（`R 用過 → P 控制 entryPlayer 就回原收據 intact=true；P 沒玩家、U 也沒活著的玩家 → 空手入座`；`U 有玩家、R 不同 → 整份拒絕`）；「離場刪物品、不掉地上」。
- 第 6.4 節「斷線、當機的語意」：收據之後任何離開都是 Match 刪玩家與物品。
- 第 12.1 節：「同一場用過的 `request` 再來：空手入座、回同一份拒絕」「離場刪物品」。

---

## 2. 前提表

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 斷線保留座位、同 userId 接回原實體、逾時才算中途退出＝死亡 | 使用者 12-01 `-disconnect-keep-seat` (1) | 第 4.2、4.5 節 |
| P2 | 保留多久、可不可以重連＝模式規則，放模式規則表 | 同上 (2) | 第 4.3 節、Q1 |
| P3 | `ItemIn` 維持 `Detach`；逾時後物品由遊戲決定 | 同上 (3) | 第 4.4 節、Q4 |
| P4 | 守恆：持有者被刪後不留「無 `ItemIn` 也無 `OnGround`」的物品 | 同上 (4) | 第 4.9 節 |
| P5 | 結算時還掉線的玩家算死亡；掉線玩家的位子不讓出、新玩家不能中途加入 | 使用者 11-25 `-disconnect-rules` | 第 4.2、4.4 節 |
| P6 | 同一 userId 帶有效 token 再連 → 頂掉舊連線（已實作） | 使用者 11-25 `-direct-connect-and-kick-old`、#340 | 第 4.5 節（第 7 節第 5 點） |
| P7 | 聯機：進場時「身上」移出存檔交給 Match；中途退出＝死亡＝全丟；Match 不留玩家資料 | 使用者 11-29 `-save-loadout-rules` | 第 4.4、4.8 節 |
| P8 | net：重連＝新 Client World＋同 userId 握手＋整份重送；Player 怎麼接回由產品定（P15） | 使用者 11-15、11-25；net D-8 | 第 4.1、4.6 節 |
| P9 | 斷線偵測與短線重連只在 UDP；資料流當心跳；不加 TCP 心跳 | 使用者（記憶 `udp-only-liveness`） | 第 4.1 節 |
| P10 | 死亡掉落、撤離時的物品處理排在「背包／容器／搜屍（I4 起）」 | 使用者 12-01 `-inventory-i2-q4` | Q4 |
| P11 | 最終產品＝有怪物的撤離射擊；很可能做「屍體可搜」 | 使用者 11-27、12-01 | Q4 |
| P12 | 存檔的 `entry` 記 `request`、這一局在哪（room id 或 Match 位址）與 Match 識別碼；Client 啟動時有未結束的 `entry` 就自動重連（可取消），有無 Gateway 一樣；這局已結束（410、被拒、識別碼不符）→ 清掉、照中途退出結算；`hold_seconds` 的值＝實測重開所需時間＋餘裕（**修訂 8 推翻：出貨值＝保留到這一局結束，K5 取消**） | 使用者 12-01 `-keep-seat-q1-q3-q6`；12-04 `-seat-hold-until-round-end` | 第 4.3、4.7、4.8、4.10、9.4 節 |
| P14 | 主動退出只處理遊戲自己的路徑：選單「離開這一局」→ 確認一次 → 清 `entry` → 遊戲訊息（#404 A1 通道）告訴 Match → Match 立刻離場（算死亡、物品照 Q4、再連照 Q2）；其他結束方式（Alt+F4、×、kill、工作管理員、當機、斷網）不判別、不攔截；`entry` 是唯一的標誌位：主動時清掉，啟動時還在＝意外 | 使用者 12-01 `-keep-seat-voluntary-leave`、更正 `-voluntary-leave-fix` | 第 4.11 節 |
| P15 | Q2 拒絕、Q4 刪除（只在保留逾時或主動離開時刪；斷線本身不刪）、Q5 留在原地照常被打、Q7 併進 #404。「結算時還掉線」也是離場，出自 P5（11-25），不是這一列 | 使用者 12-01 `-keep-seat-q2-q4-q5-q7` | 第 4.4、4.5、6.1 節 |
| P13 | 全部在遊戲層（Client 存檔與流程、Gateway 服務、模式規則表）；不改 `engine/**`；Match 識別碼放在遊戲自己的訊息裡，不為它改 net 握手 | 同上（約束） | 第 4.1、4.10 節 |

---

## 3. 參考實作

### 3.1 遊戲（上網查證；查證由子 agent Opus／high 做，出處照它的報告）

| 遊戲 | 斷線後角色 | 保留多久 | 回同一局 | 回來的位置 | 逾時／被殺 | 出處 |
|---|---|---|---|---|---|---|
| Escape from Tarkov | 留在 raid 裡（間接官方證據：0.14.0.0 修「坐在 BTR 上斷線的玩家模型行為不正確」；1.3.5.0 重連「不必重新載入 world state」）。能不能被打死：**官方未寫，未查證** | **官方未寫**；社群說 3～6 分鐘，互相矛盾 | **可以**（官方）。1.3.5.0「Raid reconnect rework」：網路斷線時直接提示回 raid；Client 當掉（crash、重開機）也能重連，只是比較慢 | 官方只說「回到 raid」；**未查證** | raid 結束沒撤離＝MIA，保險不送回、沒有 FIR；斷線情境是否同一條：**未查證** | Steam 開發日誌 2026-11-18（`store.steampowered.com/news/app/3932890/view/719048067771269206`）；Patch 1.3.5.0；Fandom wiki 的 Changelog、Insurance（社群維護） |
| DayZ | 留在世界上（活著的角色進 logout 清單、做 exit emote）；昏迷或被綁 → server 殺掉 | `TimeLogout` 預設 15 秒（server 可改）；當掉時是否同值：**未查證** | **不能接回**舊身體：script 裡 `AddToReconnectCache` 被註解掉、註解寫「disable reconnecting to old char」（推論）；倒數結束後重新登入、從資料庫取回角色 | 同 server：原位（推論＋BI 員工確認不 relocation）；換 server：可能被移動＋`TimeHopping` 60 秒懲罰（2019） | 倒數中被殺：屍體留著（預設 3600 秒清除），下次是新角色（推論） | Bohemia 官方 `DayZ-Script-Diff` @`dd9aaf4`：`scripts/5_mission/mission/missionserver.c` L316、L421、L433-451、L661-717、L753-790；`globals.xml`；BI wiki（archive）；BI tracker T147035 |
| Hunt: Showdown（順帶） | 原地蹲下 | **每次斷線 10 分鐘**，局的時間不停 | 可以 | 原文未寫 | 逾時或拒絕重連 → Hunter 死亡 | `huntshowdown.com/news/introducing-the-long-awaited-reconnect-support-feature`（2021-11-15） |

讀到的共同點：三家的角色都**留在世界上**；兩家（Tarkov、Hunt）可以接回同一個角色，DayZ 的倒數是「讓你不能靠登出逃走」、不是為了重連。**side chat 記憶的「塔科夫局內可以重連」成立（官方）；「DayZ 角色留在世界上」成立，但它不讓接回舊身體。** 保留時間只有 Hunt 有官方數字（10 分鐘）。

### 3.2 網路程式庫（`~/Code/GitHome`，源碼；偵察由子 agent Opus／high 做）

版本：lightyear `736e1695`（`~/Code/GitHome/lightyear`）、bevy_replicon `d80c849`、Unity Netcode for Entities 7.2.0（`com.unity.netcode`）。`bevy_replicon_renet` 與 `com.unity.transport` 本機沒有，它們的 timeout 數值**未查證**。本卡抽查了五處行號（lightyear `control.rs:54-60`、`:77-82`、netcode `server.rs:727-733`；replicon `connected_client.rs:53-60`；Unity `NetworkStreamReceiveSystem.cs:1071-1081`、`NetworkId.cs:16-22`），都和報告相符。

| 程式庫 | 斷線時伺服器端的角色 | 穩定身分 | 接回舊角色 | Client 端 | 自動重連 | 同一 id 的第二條連線 |
|---|---|---|---|---|---|---|
| lightyear | 由 `ControlledBy{owner, lifetime}` 決定：`Lifetime::SessionBased`（預設）在 `On<Add<Disconnected>>` 時刪掉；`Persistent` 留下（`crates/replication/replication/src/control.rs:54-60`、`:77-100`、`:147-154`）；遊戲可以掛自己的 observer（`examples/deterministic_replication/src/server.rs:160-172`） | `PeerId::Netcode(client_id)`，後端寫進 connect token（`crates/connection/netcode/src/auth.rs:22-38`） | **沒有**機制；要遊戲用 id 找回舊實體、重設 `ControlledBy`。官方範例反而是重連時刪舊生新（`examples/deterministic_replication/src/server.rs:111-126`） | 斷線時刪掉所有非 `Persistent` 的複製實體、清 map，重連重收整份（`replication/src/client.rs:188-225`） | **沒有**；要自己 `trigger(Connect)`，範例是一個按鈕（`examples/common/src/client_renderer.rs:104-116`） | **拒絕新的**（`ClientIdInUse`，`netcode/src/server.rs:727-733`），等舊的逾時 |
| bevy_replicon | 沒有 owner 概念，角色**預設留著**；client 的連線實體被刪，hook 是 `On<Remove<ConnectedClient>>`（`src/lib.rs:41-50`） | 選配的 `NetworkId(u64)`，由 backend 給，「跨重連辨識同一個 client」（`src/shared/backend/connected_client.rs:53-83`），`NetworkIdMap` 自動維護 | **沒有**；使用者查 `NetworkIdMap` 自己接 | 離開 `Connected` 時清 `ServerEntityMap`，**不刪**已複製的實體（`src/client.rs:220-243`）；重連重收整份 | **沒有**（backend／使用者） | 不拒絕也不踢；log 後 map 被覆蓋（`connected_client.rs:97-103`） |
| Unity Netcode | 連線實體被刪；ghost **預設留著**，除非放進連線的 `LinkedEntityGroup`（`Runtime/Connection/NetworkStreamReceiveSystem.cs:1071-1075`；`Documentation~/networked-cube.md:101`）；`NetworkId` 歸還、會被重用（`:1081`；`NetworkId.cs:16-22` 明說不能拿來辨識玩家） | internal 的 `ConnectionUniqueId`＋`NetworkStreamIsReconnected` 標記（`NetworkProtocolVersion.cs:243-254`），使用者讀不到 | 一般重連**沒有**；只有 host migration 會還原（`HostMigration/HostMigrationSystem.cs:441-454`）；要遊戲用自己的身分找回 ghost、改 `GhostOwner` | World 保留，runtime ghost 全刪，重收 snapshot（`Snapshot/GhostReceiveSystem.cs:1474-1508`） | netcode 層**沒有**，要再呼叫 `Connect`（`NetworkStreamDriver.cs:259`） | 不拒絕也不踢，兩條並存（`NetworkStreamReceiveSystem.cs:1217-1224`） |

三家的共同點：(1) **斷線時角色留不留、接不接回，都交給遊戲**——lightyear 給一個 `Lifetime` 開關，replicon、Unity 預設留著；沒有一家幫遊戲把舊角色接到新連線上。(2) 穩定身分由後端給（token 裡的 id），不是連線層配發的編號。(3) Client 端重連＝重收整份。(4) **都沒有自動重連**。(5) 都沒有「中斷但未斷線」的中間狀態（GYO 的 net 有，D-8）。

### 3.3 GYO 取哪些、偏離哪些

- **取**：角色留在世界上（三家遊戲）、接回由遊戲用穩定身分做（三家程式庫；GYO 的 userId 由 Gateway 的 token 給，等同 lightyear 的 `client_id`、replicon 的 `NetworkId`）、Client 重連＝新 World 重收整份（三家；net D-8 已是）。保留時間放資料（DayZ 的 `TimeLogout`、Hunt 的 10 分鐘都是可調的值）。
- **Engine 不加**：三家程式庫都沒有「把舊角色接到新連線」的內建機制，lightyear 的 `Lifetime` 是唯一的開關，而 GYO 的 `PeerControls` 本來就由產品寫、沒有「連線結束就刪」的預設，等同 replicon、Unity 的「預設留著」。所以不在 net 加 `Lifetime`（加了只是把 `SeatPlayers` 現在的一行搬進 Engine）。
- **偏離 1（同一 id 的第二條連線）**：lightyear 拒絕新的、replicon 與 Unity 並存；GYO 頂掉舊的（使用者 11-25 已定，`net.zh-Hant.md:313` 已寫偏離理由）。本題不動。
- **偏離 2（自動重連）**：三家程式庫都沒有，但它們是程式庫，自動重連是遊戲的流程（Tarkov 1.3.5.0、Hunt 都在遊戲層做）。Q3 是 Object_PvP 的 Client 流程，不放進 net。
- **不取 DayZ 的「不讓接回舊身體」**：使用者的方向就是接回（P1）；DayZ 的倒數是防「登出逃命」，這一點 Q5 A（角色留著照常會被打）已經涵蓋。

---

## 4. 設計

### 4.1 Engine 提供什麼：不加新機制

這一題全部落在遊戲（Object_PvP 的 Match、Client、Gateway 服務）。Engine 已經有的機制夠用，**本批不改 `engine/**`**：

- **net**：斷線偵測（UDP、中斷／斷線兩個門檻）、`PeerConnected`／`PeerDisconnected` 帶 `userId`、`PeerControls` 由產品寫、重連＝新 World＋整份重送＋重新對時（D-8）。P15 已定 Player 怎麼接回由產品決定。
- **Kernel**：關係的 `Detach`（預設）／`Despawn` 在登記時選；`Detach` 時每件物品的 OnRemove 與 `Remove<ItemIn>` observer 照跑、讀得到自己的值（`system-contract-page.zh-Hant.md:693`）。遊戲要在刪持有者**之前**讀 `HeldItems` 自己處理，或在 observer 裡處理，都是現有的寫法。
- 這符合「Engine 只提供機制」：保留多久、接不接回、物品去哪都是遊戲的規則。

（判斷前提：Engine 要解決的是「只有 Engine 做得到」的事。這一題的每一步，作者用現有的 net 與 Kernel 都做得到，不必繞過機制。）

### 4.2 Match：空著的座位（`SeatPlayers` 改法）

- **`SeatedPlayers` 加 `vacant`**：`userId → {player, sinceTick}`。`HashValue` 照舊是空的（網路與座位的狀態，不是判定資料）。
- **連線結束、同一幀沒人接手**（`:894-895` 原本刪角色的地方）：**不刪**。角色移進 `vacant`；同一個 System 把角色的 `PlayerInput` 寫成 `PlayerInput{}`（站著不動、不開槍、`ready` 清掉）。理由：`ApplyInput` 只寫有 `PeerControls` 指著的實體，沒人控制時角色的輸入會停在最後一格（例：一直往前跑、一直按著開火），這是 net 的機制、不歸 net 管，由遊戲在「沒人控制」時歸零。
- **座位不讓出**（P5）：`Seats` 現在按「每個使用者的連線數」計（`Take` +1、連線結束 `Release` −1，數到 0 才拿掉這個使用者；`Taken()` 回使用者數，`PvpWorld.cpp:1356-1377`）。加一種計數「保留」，**每個使用者最多 1**，和連線數加在一起決定這個使用者還佔不佔座位。各條路怎麼動（只有這幾處動，其他不動）：
  - 角色進 `vacant`：保留 +1（同一個 System；連線自己的 −1 照舊在 `PeerDisconnected` 時做，`:807`）。
  - 從 `vacant` 接手：新連線的 admission 已經 +1；接手時保留 −1。
  - `Depart` 從 `vacant` 出來的（逾時、結算時還掉線）：保留 −1。`Depart` 時連線還開著的（`LeaveOnRequest`）：**不動計數**，連線結束時照舊 −1。
  - 所以保留期間 `Seats::Taken()` 不變，`--idle-seconds` 的「沒人」要等保留結束才開始算（全員都斷線時，這一局不會在保留期間被結束）；每條路走完，這個使用者的計數都回到 0。
- **空著的角色**照常是 World 裡的玩家：會被打、會死、會照死亡規則重生（I1 的重生不刪實體）。開打前（`Waiting`）它的 `ready` 是 0，`StartMatch` 照現有的截止時間處理，不另設規則。Q5 已定 A（照常會被打）。
- **新 System `ExpireVacantSeats`**（`Main`／`Update`，在 `SeatPlayers` 之後；只在 Match）：`vacant` 裡 `now - sinceTick ≥ TicksFor(hold_seconds)` 的 → **離場**（第 4.4 節），放掉保留的座位，把 userId 記進 `Seats` 的「已離開這一局」（Q2）。
- tick 計時用 World 的 tick 與 `sim::TicksFor`（和死亡規則的重生秒數同一個換算），不讀牆上時間。

### 4.3 模式規則表：新種類 `seat`

修訂 7：現在是多人端 `plays/multi.json` 的種類（只有多人端必填），見本文開頭的修訂 7。

**修訂 8（現況）**：`hold_seconds` 可省略，**省略＝保留到這一局結束**（不按時間讓出；結算時還沒回來照 P5 離場）。出貨的 `rules/seat_rules.json` 是 `{ "version": 1 }`。寫了就照舊是 ≥ 0 的有限數，0＝不保留。`seat` 表本身照舊只有多人端必填（`kMultiEnd`），讓多人端一定看得到這張表、知道座位怎麼留。程式是 `sim::SeatRules{std::optional<double> holdSeconds}`，`nullopt`＝到一局結束；`rulesDigest` 收「有沒有寫」與值。表示方式的理由（自判，照源碼與別家）：
- 遊戲資料讀取已有「欄位省略＝預設」的寫法（`data::HasMember`、`data::PositiveOr`），不用新的 JSON 寫法。
- 不用特別的數字：0 已經是「不保留」，負數現在是讀取錯誤；拿 −1 當「無限」是 magic number，混在秒數欄裡容易讀錯。JSON 沒有無限大，出貨的資料也沒有用 `null` 的先例。
- 別家（第 3.1 節的對照表）：保留時間只有 Hunt 有官方數字（每次斷線 10 分鐘，可調的值）；Tarkov 官方可以回 raid，但保留多久官方未寫。沒有一家把「到一局結束」寫成特別的數字。本批的取法：秒數欄照舊表示「作者要的上限」，沒寫就沒有上限（一局結束時照 P5 結算）。
- 不把整張 `seat` 表改成可省略：那樣「沒有 `seat` 表」和「`{ "version": 1 }`」同義，多人端的資料就看不出座位規則在哪裡。

照存檔批 C1 的 `result`、I1 的 `death` 的寫法（`Modes.cpp` 的種類清單、必填、未知鍵讀取失敗）：

```json
{ "version": 1, "hold_seconds": <第 9.4 節量出的值> }
```

- **值**：照 P12，用第 9.4 節的實測值＋餘裕，在合併前那一步寫進檔；實作與測試期間的測試用自己的值（測試的輸入資料，不是出貨的值）。
- `rules/seat_*.json`；`core_pvp.json`、`sandbox.json` 的 `rules` 加 `"seat": "rules/…"`；**必填**，缺了讀取失敗（「rules names no seat rules」）；`hold_seconds` 是 ≥ 0 的有限數，0＝不保留（連線一結束就離場、之後再連照 Q2）。兩個模式值相同就共用一個檔。
- 讀進 `ModeContent`（`sim::SeatRules{double holdSeconds}`），進 `rulesDigest`：Client 讀自己那份（第 4.7 節重連的放棄時間要用），和 Match 的由 digest 保證相同。
- **「可不可以重連」不另開欄位**：`hold_seconds = 0` 就是不能重連。另開布林會出現「可以重連、保留 0 秒」這種沒有意義的組合（自判，第 8 節）。
- 種類名 `seat`：這張表管的是座位（保留多久），和 `death`（死後怎樣）、`result`（結果寫不寫回）並列（自判，照同組的單字名詞）。

### 4.4 逾時＝離場：物品與結算

- **離場**（`ExpireVacantSeats`）的順序：同一個 System 裡，先處理角色身上的物品（Q4 選的做法），再刪角色。
  - 現在只有一種做法要做（Q4 已定 A：刪除）：走角色的 `HeldItems`，每件 `despawn`，再 `despawn` 角色。
  - 不改 `ItemIn` 的 `Detach`（P3）：之後要「掉地上」或「屍體」時，只換這一段（插 `OnGround`，或把 `ItemIn` 再插到屍體實體上），Kernel 與關係的登記不動。
- **結算時還掉線**（P5）：存檔批的 `SettleRounds` 碰到 `vacant` 裡的玩家 → 當成離場（`CarriedOut` 送不到任何 Peer，照「算死亡」），走同一段。這一條寫進存檔批的牽動（第 6 節）。`sandbox`（`write_back` 假，#404 D2）也一樣：結算時還掉線的人全丟（D2 只在收到 `CarriedOut` 時還原，#404 第 6.5 節「中途離開不是這局結束」）——是 P5 與 D2 一起的結果，核准時一併確認。
- 斷線（10 秒）本身**不是**離場：物品不動、角色不刪。

### 4.5 Match：接回（接手要用上繳的 `request` 確認）

`SeatPlayers` 讀 `PeerConnected` 時，同一個 userId 已經有角色 P 的來源有三條（前兩條已有）：

1. 同一幀結束的連線放出來的（`released`，`:861-863`）；
2. 還開著的舊連線（`:865-873`，頂掉舊連線，P6）——舊連線照現在**立刻關掉**；
3. **新增：`vacant` 裡的**。

**修訂 4（敵對式檢查 blocker 2）**：三條都**先不把控制交給新連線**，P 放進（或留在）`vacant`、輸入歸零，新連線照 #404 的「等上繳」等它的 `HandInCarried{R}`，由 `TakeHandIns` 判：

| 新連線上繳的 R | 做什麼 |
|---|---|
| R 是 P 的進場 `request`（P 是這個 R 的 `entryPlayer`） | **接手**：`PeerControls` 指向 P、離開 `vacant`、保留 −1；回原收據 `intact = true` |
| R 是 U 已結算的 `request` | 重送原本的 `CarriedOut`（#404 記下的結算內容），然後關這條連線（第 4.8 節） |
| 其他（新的 R′） | U **已放棄 P**（取消重連、清了 `entry` 再進來；同一帳號另一台機器）：`Depart(P)`（物品照 Q4）、記「已離開」、回拒絕「left the match」並關這條連線 |
| 等上繳逾時（#404 的 Match 等待逾時） | 關這條連線；P 留在 `vacant`，保留照算 |

**I4-death 宣告修訂 6（2026-12-10，含更正 1）改了上表「其他（新的 R′）」一列**：使用者決定「拒絕重連等同死亡，和手動退出一個邏輯」——舊行為 `Depart(P)`（刪人物與物品）改成 P **等同死亡**（照 `death` 規則的 `items.on_death`：`corpse` 在腳下留屍體，`keep` 跟人物一起刪；Main 的 `LeaveAsDead`），記「已離開」、拒絕並關連線不變。詳見 [inventory-i4-death-declaration.zh-Hant.md](inventory-i4-death-declaration.zh-Hant.md) 第 4.8 節；手動退出（`LeaveMatch`）同樣改成等同死亡。

- 理由：修訂 3 的「接手不看清單」讓「取消重連（已清 `entry`、『身上』還在）→ 再連同一局」的連線接走原角色，再用新的 R′ 上繳被整份拒絕、移進倉庫 → 角色身上一份、倉庫一份（#404 第 6.3 節「U 有玩家、R 不同 → 整份拒絕」那一列）。改成用 R 確認之後，這條路走到第 3 列：原角色離場、物品刪掉，倉庫不多出東西；`received` 為真時也不會「放棄了卻照樣接回」（Q2）。#404 那一列（整份拒絕 → 進倉庫）因此拿掉。
- P6「頂掉舊連線」不變：舊連線照樣立刻被關；變的只是控制權在新連線證明自己之後才交出（中間最多一次上繳的來回，P 站著不動）。
- `waitForHandIn = false`（#404 的預設，給既有測試與 A/B）：沒有上繳，照現在立刻接手。出貨的 Match 是 `true`。
- 角色在它現在的位置（斷線期間被打死重生過，就在重生點）——**這就是 P15「回來時角色在原地」的答案**，不另做「傳回原位」。

Q2 的「已離開這一局」在 admission（`Seats::Take`）就拒絕：理由「left the match」，Client 回大廳顯示。已結算的使用者**不**在 admission 擋（要讓他拿回 `CarriedOut`），在 `TakeHandIns` 判（上表第 2、3 列）。

### 4.6 Client：重建 World 狀態

照 net D-8，不另做：

- 新的 Client World、同一個 userId 握手 → Match 給新 Peer、整份重送（新 World 的帳本是空的，所有可見的實體都當新的送）→ `ControlOwnPlayer` 用 `Owner.userId` 找到自己的角色（同一個實體編號，因為是 Match 的實體）→ 預測從收到的狀態開始（回滾沒有舊歷史，R-5）→ 對時重新開始。
- 進場清單：自動重連時，`ScreenChange` 帶上一個 `MultiGame` 的 `EntryCarried` 與**這一局到目前的死亡數**（存檔批第 6.3 節 Client 第 1 點原本只在「換模式或地圖重建」時帶，加上「重連」這條路），同一個 `request` 重送，Match 回原本的收據（`intact = true`）。存檔已有同一個 `request` 的 `entry` 時**不重寫**，`received` 保持（第 4.10 節）。
- 就緒的四項（`game-flow-declaration` 第 3.5 節）照舊：資產與地圖已載過，新 World 重讀；「自己的玩家到了」由整份重送滿足。

### 4.7 Client 的重連（Q3、Q6 已定，`-keep-seat-q1-q3-q6`）

一條流程 `ResumeMatch`（Frame World 的畫面「再接続中…」），兩個入口、有無 Gateway 都同一條：

- **入口 1：Client 還開著**：`MultiGame` 收到 `PeerDisconnected`、理由是 `Timeout` → 進 `ResumeMatch`；#404 的「放棄重送上繳」（拿不到收據）也進這裡（不清 `entry`，敵對式檢查 should 3：自動放棄是網路失敗，照標誌位原則算意外）。`ClosedByRemote`（被頂掉、Match 關閉）與 `Refused` 不進（Gateway 交接說明第 4 節的互頂），照現在回大廳；`entry` **不清**（不是遊戲自己的離開）：Match 已關閉 → 下次啟動 `ResumeMatch` 拿到 410／被拒就清；被同一個 profile 的另一個 Client 頂掉 → 兩個 Client 共用一份存檔，#404 已列為不支援（第 6.4 節「同一個資料目錄同時開兩個 Client」）。
- **入口 2：Client 啟動**：讀存檔（#404 的 `ReadSave`），有 `entry` → 主選單之前先進 `ResumeMatch`。命令列的 `--connect` 在這之後才看（取消重連後照常進它；再連回同一局時照第 4.5 節第 3 列離場，不會接走原角色）。
- **userId**（敵對式檢查 blocker 1）：直連的 userId 沒給 `--user` 時每次啟動是亂數（`client_main.cpp:660-663`），所以 `ResumeMatch` **一律用 `entry.user` 握手**（命令列的 `--user` 不同時以 `entry` 為準、寫 log）。有 Gateway 時 userId 來自登入（裝置 id，每個 profile 一份）；登入得到的 userId 和 `entry.user` 不同 → 這個 profile 接不回那一局，照「已結束」處理並顯示理由。

**`ResumeMatch` 的每一次嘗試**（第一次立刻，之後每 `client.json` 的 `reconnect.retry_seconds` 秒；第 4.12 節）：

| `entry.where` | 怎麼拿到連線目標 | 「這局已結束」的判法 |
|---|---|---|
| `room`（有 Gateway） | 照現有的登入（`POST /v1/session`，用 `entry.gateway` 的位址，不用命令列的 `--gateway`）→ `GET /v1/rooms/{room}`（`services/rooms/rooms.go:189-233`）：已開始的房間的成員拿到新票（`connect`） | **410 `match_ended`**（`rooms.go:222-226`，Gateway 向 `POST /internal/v1/matches/{id}/tickets` 要票時，matches 服務對不在跑的 Match 回 410，`services/matches/matches.go:181-196`）；404 `room_not_found`（房間被掃掉，`rooms.go:495-501`；Gateway 重開也是這個，見第 12 節）；200 但沒有自己的 `connect`（呼叫者不是成員，`rooms.go:202-205`、`:517-527`） |
| `address`（直連） | 直接用記的位址 | 下面三種 |

連上之後（兩種都一樣），每種結果歸成「已結束」或「再試」（敵對式檢查 should 7）：

| 結果 | 歸類 | 理由 |
|---|---|---|
| 握手被拒「left the match」（Q2 A）、「the match is full」 | 已結束 | 保留中的使用者 admission 一定過（第 4.2 節的計數），被這兩種拒絕就是不在這一局了 |
| 握手被拒：token 過期或不合（`token expired`、`token user`…） | 再試 | Gateway 連不到 matches 服務時會回舊票（`rooms.go:230-233`），舊票過期不代表這局結束；下一次嘗試重拿 |
| 握手被拒：`ProtocolMismatch`、`FingerprintMismatch`、`StepLengthMismatch`、`IdRangeOverlap`（`Handshake.hpp:36-56`；例：當掉後更新了遊戲） | 已結束 | 這個 Client 永遠連不上那一局 |
| `ChallengeFailed`、`HandshakeTimeout`（Match 不在了或網路還沒好） | 再試 | 分不出來，只能等到放棄時間 |
| 握手過了、`MatchInfo.matchId` 和 `entry.match` 不同 | 已結束 | 同一個位址上是另一局；主動關連線，一件都沒交出去 |
| 握手過了、#404 的內容比對不合（`FollowMatchContent`） | 已結束 | 同上 |
| 握手過了、識別碼與內容都相同 | 繼續 | 照存檔批第 6.3 節：用 `entry.request` 重送上繳 → 第 4.5 節的表第 1 列接手、拿原收據 `intact = true` |
| 被 Match 關掉、拒絕「left the match」（第 4.5 節表第 3 列） | 已結束 | — |

- **比對在上繳之前**：識別碼不同時一件都沒交出去；出貨的 Match 是 `waitForHandIn = true`（#404 第 6.3 節），沒上繳就不入座，所以連錯局不會在那一局多出一個角色。
- **放棄時間**（修訂 8：`entry` 沒有 `hold_seconds`＝保留到這一局結束時，**不按時間放棄**；只在 Gateway 回「這局已結束」、Match 拒絕或識別碼不符、玩家按キャンセル時結束。直連的 Match 不在了時分不出來，會一直再試到玩家取消）：從進 `ResumeMatch` 起算，超過 `entry.hold_seconds`（進場時從自己模式的 `seat` 表抄下，見第 4.10 節）→ 當作這局已結束。兩邊的計時起點不同（入口 2 在 10 秒內重開時，Client 比 Match 先開始算；入口 1 幾乎同時），所以 Client 放棄時 Match 不一定已經讓他離場；這沒有關係：`entry` 已清，之後 Match 逾時 `Depart` 一次，結果同樣是死亡、物品處理一次。萬一 Client 之後又連回同一局，照第 4.5 節第 3 列離場。
- **取消**：玩家按「キャンセル」＝放棄這一局（確認一次：「対戦を放棄します。持ち物は戻りません」），照「這局已結束」處理。不做「先不連、下次啟動再問」：每次啟動都被擋一次，而且 Match 那邊照樣會逾時。
- **這局已結束時**（清掉 `entry`、照中途退出結算）：`entry.received` 為真 → 「身上」本來就空了（收據時清的），死亡數 +1（#404 E1 的「離開時寫」；當機前那一局裡的死亡仍漏記，只補了「這一次離場」的 +1）；為假 → 收據沒寫過，「身上」還在、不動，不加死亡數（#404 第 6.4 節的已知縫，P14 接受）。寫完才離開「再接続中…」，回主選單（入口 2）或大廳（入口 1，有 Gateway）並顯示理由。
- **接上了**：`ScreenChange{MultiGame, connect, room, entry}`，之後和一般進場一樣（第 4.6 節）。

### 4.8 進場清單「用一次」與重連

- **用一次**：I1 已做（`TakeCarried`，I1 head `fe1b543a` `PvpWorld.cpp:846`、`Carried.cpp:89-96`；`-i1-gap1-deferred`）。#404 的待用清單照同一原則。
- 重連（保留期間）走「接手」，**從來不需要再用一次清單**：接回的角色身上就是那份物品。
- 存檔批第 6.3 節 `TakeHandIns` 的表要改的：
  - 「P 沒有玩家、U 也沒有活著的玩家 → 空手入座」：Q2 已定 A，離場的人 admission 就拒絕 → **刪掉**。
  - 「U 有玩家、R 不同 → 整份拒絕（移進倉庫）」：**換成第 4.5 節的表第 3 列**（已放棄 → `Depart`、拒絕、關連線）。
  - 「R 是 U 已結算的 `request` → 不理」：**換成「重送原本的 `CarriedOut`」**（敵對式檢查 should 8：`CarriedOut` 收到、寫檔前當掉 → 重開後拿不到結果、撤離帶出來的東西沒了、還被算一次死亡）。#404 已把結算記錄留到 Match 結束（第 6.3 節「記下的狀態」），只需連 `CarriedOut` 的內容一起留。
- **查到的複製路**（修訂 0 發現）：Client 在「Match 已入座、收據還沒寫進磁碟」時當掉 → 重開時磁碟上的「身上」還在 → 新的 `request` R′、帶整份清單 → 「U 有玩家、R 不同」→ 整份拒絕 → 移進倉庫 → 角色身上一份、倉庫一份。**補法**：(1) `entry.request` 在第一次送上繳之前寫進磁碟，重開沿用（P12）→ 走第 4.5 節表第 1 列；(2) 取消重連、清了 `entry` 再連回來 → 走第 4.5 節表第 3 列（原角色離場），不會進倉庫（修訂 4，敵對式檢查 blocker 2）。

### 4.9 守恆測試（P4）

測試輔助函式 `OrphanItems(world)`：所有有 `Item` 的實體裡，沒有 `ItemIn` 也沒有 `OnGround` 的清單。**每一條刪持有者的路**結束時判定它是空的：逾時離場、主動退出（`LeaveOnRequest`）、已放棄的接手（第 4.5 節表第 3 列）、結算時掉線、一般的結算（`SettleRounds`）、I2 的撿起（有 `OnGround` 之後）。`OnGround` 來自 I2；本題在 #404 裡實作，#404 照 B2 排在 I2 之後合併（`-save-loadout-b`），實作時 `OnGround` 可用。

### 4.10 Match 識別碼與存檔的 `entry`

**Match 識別碼**（`matchId`，uint64、非 0）：

- **放哪**：`MatchInfo`（遊戲自己複製的 Resource，`Components.hpp:271-283`、codec `PvpWorld.cpp:282-300`）加一欄 `matchId`，codec 多寫一個 `u64`、codec 版本 +1。`MatchInfo` 入座前就送給每個 Peer（存檔批第 6.3 節 Client 第 2 點引的 `Replication.cpp:599`、`:844`），所以 Client 在上繳前就能比。`HashValue(MatchInfo)` 本來就是空的（`PvpWorld.cpp:122`），不進權威 digest，A/B 不受影響。**不碰 net 握手**（P13）：握手只有 net 的事實（版本、協議雜湊、tick 長度、id 範圍、指紋），遊戲的識別碼放在遊戲的資料裡。
- **誰產生**：`match_main`。有 `--match-id`（Gateway 的 matches 服務配的，`match_main.cpp:180-186`）就用它；沒有（直連、手動起的 Match）就在啟動時用 `std::random_device` 產生一個非 0 的 64 位元值，寫進 log（「match id …」）。經 `MatchWorldOptions` 放進 `MatchInfo`。測試給固定值。
- **為什麼不用位址＋啟動時間**：同一台機器重開的 Match 位址相同；時間要兩端對鐘。亂數 64 位元撞到的機率可以不管。

**存檔的 `entry`**（#404 `save.json` version 1 加一個選填的鍵；#404 還沒實作，不升版）：

```json
"entry": {
  "request": "9f3c2a7b11d04e58",
  "match": "51aa07c3e2b94f10",
  "user": "00000000002a91c3",
  "where": { "room": 1234, "gateway": "192.168.3.20:7700" },
  "hold_seconds": 0,
  "received": false
}
```

- `request`、`match`、`user`：64 位元，十六進位字串（JSON 的數字放不下 64 位元整數）。`user` 是這次進場握手用的 userId（敵對式檢查 blocker 1）。
- `where`：`{ "room": <Gateway 的 room id>, "gateway": "A.B.C.D:P" }` 或 `{ "address": "A.B.C.D:P" }`，二選一（`gateway` 是這次用的 Gateway 位址，重開時不靠命令列的 `--gateway`，敵對式檢查 nit 11）。
- `hold_seconds`：進場時從自己模式的 `seat` 表抄下（重開時可能已換了 content，不重讀）。修訂 8：`seat` 表沒寫（保留到這一局結束）時這個鍵也不寫。
- `received`：這次進場的收據寫過沒有。
- **什麼時候寫**：`MatchInfo` 到了、內容比對通過、**第一次送 `HandInCarried` 之前**（#404 第 6.3 節 Client 第 2、3 點之間）寫一次；**已有同一個 `request` 的 `entry`（重連）就不重寫**，`received` 保持；寫失敗 → 不送、離開這一局（存檔沒動）。收據那一次寫檔時一起把 `received` 改成真（同一次寫，不多寫）。
- **什麼時候清**：收到 `CarriedOut` 並寫完結算（#404 第 6.5 節）、選單的「この対戦を離れる」（第 4.11 節）、`ResumeMatch` 判定這局已結束或玩家取消。都和那一次的存檔寫在同一次。**其他任何情形都不清**（`ClosedByRemote`、放棄重送、收據寫檔失敗、當機、關窗）。
- **讀**：`entry` 欄位缺、型別不對 → `BadSave`（照 #404 第 6.1 節的讀法）。單機不寫 `entry`（單機沒有 Match）。

### 4.11 玩家主動退出（`-keep-seat-voluntary-leave`）

**入口**（`MultiGame` 裡，`entry` 存在時）：

- **只有選單**：Esc 選單的「この対戦を離れる」。它取代現在聯機的「撤離」（`game-flow-declaration.zh-Hant.md` 第 3.4 節：撤離＝`NetService::Close`＋Flush → 回大廳；`client_main.cpp:571-572`）。在帶來「這局結束」的那一批（存檔批 G1）之前，聯機的撤離本來就是離開＝死亡，所以只是換成這條路、名字照實寫。確認框：「この対戦を離れます。持ち物は全部失います」。
- **其他結束方式一律不攔**（`-voluntary-leave-fix`）：×、Alt+F4、Cmd+Q、kill、工作管理員、當機、斷網都不跳確認框、不攔 SDL 的 quit 事件（window Module 的 `closeWhenRequested` 照預設開著，關窗就照現在關）。它們沒清 `entry`，所以下次啟動照意外自動重連，Match 照 `hold_seconds` 保留座位。使用者知情：「關掉重開躲危險」擋不完全（Q5，`-keep-seat-q2-q4-q5-q7`）。

**遊戲的訊息**（`CarriedWire.hpp`，和 #404 的上繳同一處登記；codec 由遊戲寫）：

| 訊息 | 方向 | 內容 | 走 |
|---|---|---|---|
| `LeaveMatch` | Client → Match | 沒有欄位（是誰由 `FromPeer::userId` 給，不信 Client 自己報） | `NetEntry::ClientMessage`（#404 A1） |
| `LeftMatch` | Match → 那個 Client | `peer`（不上 wire，給 `recipient`） | `NetEntry::ServerMessage` |

**Client 的順序**（選單確認之後）：

1. **清 `entry` 並寫檔**（同一次寫：`received` 為真 → 死亡數 +1；為假 → 「身上」不動、不加死亡數，和 `ResumeMatch` 判已結束時同一個寫法，第 4.7 節）。寫失敗 → 顯示原因、留在這一局（不送訊息；玩家可以再試或照常玩）。
2. **送 `LeaveMatch`**，每 `reconnect.leave_resend_seconds` 秒重送（第 4.12 節），等 `LeftMatch`。
3. **收到 `LeftMatch`**，或從第一次送起超過 `reconnect.leave_wait_seconds` 秒（第 4.12 節）→ `NetService::Close`＋Flush → 回大廳（有 Gateway）或主選單（直連）。

**為什麼先寫檔、再送（照源碼判）**：

- `Close` 之後 net 只送 Disconnect 封包，還在佇列裡、或送出還沒被確認的可靠訊息都不再送（`engine/modules/net/src/Connection.cpp:440-450`：`closing_` 時 `Collect` 只回 Disconnect；`Connection.hpp:163`「After Close, the Disconnect packets once, then nothing」）。所以「送了就關」不保證 Match 收到——第 2、3 步要等 Match 的回覆或等到上限，不能在同一幀送完就關。
- 先寫檔、再送：兩步之間當掉 → `entry` 已清 → 下次啟動不重連；Match 那邊沒收到訊息 → 連線逾時（10 秒）→ 空座位 → `hold_seconds` 後離場。結果和主動退出相同（死亡），只是晚一點離場；物品照 Q4 處理一次，**沒有複製**。
- 反過來（先送、再寫檔）：Match 已讓他離場、Client 在寫檔前當掉 → 下次啟動 `entry` 還在 → 被自動送去重連 → Match 拒絕「left the match」（Q2 A）→ 才清掉。結果相同，但玩家多看一次沒用的「再接続中…」；若 Q2 是 B，還會被塞進一個空手的新角色。所以照 side chat 補充的順序（先寫檔）；這個判斷不靠 Q2 的結果（Q2 已定 A）。
- **訊息沒送到**（封包掉了、`leave_wait_seconds` 內沒回覆、Client 已關）：Match 只看到連線結束（Client 的 Disconnect 封包或逾時）→ 照一般斷線保留座位 → `hold_seconds` 後離場。`entry` 已清，Client 不會回來。結果同樣是死亡、物品處理一次。代價：角色在保留期間留在原地、可能被打（Q5 A）；死亡本來就定了，只是時間晚。

**重連途中的離開**（修訂 9）：

- **還沒接上就離開也要寫檔**：要不要寫看「`entry` 在不在存檔裡」，不看目前這個 World 的 stage。重連的每次嘗試在 Match 說出它玩哪一段之前，用的是第一個安裝的 stage（出貨是 `training`，不拿存檔的東西），照 stage 判斷就會漏寫，下次啟動又被送回去重連。
- **確認框開著時，連線結束不自己換頁**：連線結束、地圖載入失敗、內容不符、上繳逾時，都等玩家回答；按「離開」就離開，按返回再照原本的規則走（例：回 `ResumeMatch`）。`ResumeMatch` 自己的取消確認框已是這種做法。
- **確認框開著時照舊換頁的**：(a) Match 換到別段（含重連接上後才知道玩哪一段）——別的玩家在等這個人，不能停在確認框，要離開就再按一次（這台沒有那一段：重連途中算這局結束，一般遊戲回大廳；地圖已載入失敗時照載入失敗處理，不跟）；(b) 這局已有結果：結算到了、`entry.hold_seconds` 到了、是另一局、`entry` 已不在；(c) 存檔讀寫失敗。
- **已確認離開後連線結束**：沒有人會回 `LeftMatch` 了，不等到 `leave_wait_seconds`，直接離開；也不再進 `ResumeMatch`。等回覆時 `hold_seconds` 到了不再結算一次（死亡數已寫）。
- **已確認離開後才接上**：不換到 Match 的那一段。Client 的 World 還不是 Match 那一段時，`LeaveMatch` 送不出去，等滿 `leave_wait_seconds` 才離開；Match 只看到斷線，照「訊息沒送到」處理（角色留在空座位，照 `seat` 表）。存檔已寫好，不受影響。
- **已知限制（原本就有，未修）**：重連接上後、還沒上繳就離開，`LeaveMatch` 送得到、Match 也回 `LeftMatch`，但 `LeaveOnRequest` 的「還沒入座」分支不處理這個人在 `vacant` 裡的角色，所以角色與物品留在場上，照 `seat` 表（出貨：到這局結束）。和上表「收據之後 → `Depart`」不符，另外登記。

**Match**：

- 新 System `LeaveOnRequest`（`Main`／`Update`，**在 `TakeHandIns`、`SeatPlayers`、`SettleRounds` 之前**；只在 Match）讀 `Message<FromPeer<LeaveMatch>>`：照 `SeatedPlayers.byPeer[peer]` 找到玩家 → 拿掉 `byPeer` 那一筆與 Peer 的 `PeerControls` → **離場**（和 `ExpireVacantSeats` 同一個函式 `Depart`：物品照 Q4、刪角色、記成「已離開」；座位計數照第 4.2 節：連線還開著，不動）→ 回 `LeftMatch`。
- **還沒入座**（上繳了、Match 還在等或清單還沒用；敵對式檢查 should 5）：丟掉這個 Peer 的待用清單、取消等待、記「已離開」、回 `LeftMatch`。所以同一幀或之後到的上繳不會再讓他入座。Client 一確認離開就停止重送上繳。
- 排在 `SeatPlayers` 之前：同一幀裡離開訊息和連線結束一起到時，`SeatPlayers` 讀 `PeerDisconnected` 已經找不到這條連線的玩家，不會把他放進空座位。
- 這個使用者已離場（重送的第二則）→ 只回 `LeftMatch`（冪等）。這局已結算（`CarriedOut` 送過）→ 不理（照 #404 第 6.3 節「已結算的 `request`」那一列）。
- `LeaveMatch` 不是這局結束（#404 第 6.5 節「中途離開不是這局結束」），不送 `CarriedOut`。

**和收據、結算的關係**（#404）：

| 什麼時候離開 | Client 存檔 | Match |
|---|---|---|
| 上繳之前（loading 的「中止」等；`entry` 還沒寫） | 不動（#404 第 6.4 節「收據之前」）；不送 `LeaveMatch`，只關連線 | 沒上繳就不入座（`waitForHandIn`）；Match 那邊只是一條結束的連線 |
| 上繳了、還沒入座（`entry` 已寫、`received` 假） | 清 `entry`，「身上」不動、不加死亡數 | `LeaveOnRequest`：丟待用清單、記「已離開」 |
| 上繳之後、收據寫檔之前（`received` 假） | 清 `entry`，「身上」不動、不加死亡數 | `Depart`：物品照 Q4。#404 第 6.4 節的已知縫照舊（Q4 A 時不會複製） |
| 收據之後（`received` 真） | 清 `entry`、死亡數 +1（「身上」本來就空） | `Depart` |
| 和 `EndRound` 同一幀 | — | `LeaveOnRequest` 在 `SettleRounds` 之前跑，離開優先（玩家先表示要走）；之後 `SettleRounds` 找不到玩家，不送 `CarriedOut` |

### 4.12 秒數放哪裡（`-keep-seat-seconds-in-config`）

原則（AGENTS §1-10「既定值は便利にし、作者を縛らない」；使用者原話「秒數應該是給作者設定的，並且不要寫在代碼裡。放在配置中。」）：秒數與次數都放在作者改得到的資料裡，**程式碼不寫預設值**；兩端必須一致的（遊戲規則）放模式規則表、進 `rulesDigest`；只影響一端的（運作參數）放那一端的設定檔、不進 digest。

**Client 的出貨設定檔**（新檔 `assets/object_fps_pvp/client/client.json`，和其他 content 一樣從 `--content` 的根讀；Client 啟動時讀一次）：

```json
{
  "version": 1,
  "reconnect": {
    "retry_seconds": 2,
    "leave_resend_seconds": 1,
    "leave_wait_seconds": 3
  },
  "net": {
    "keepalive_seconds": 0.1,
    "interrupt_seconds": 1,
    "timeout_seconds": 10,
    "handshake_timeout_seconds": 15
  }
}
```

**Match 的出貨設定檔**（修訂 5，新檔 `assets/object_fps_pvp/match/match.json`，`match_main` 從 `--content` 的根讀；`--idle-seconds` 等命令列參數照舊由 Gateway 給，不搬）：

```json
{
  "version": 1,
  "net": {
    "keepalive_seconds": 0.1,
    "interrupt_seconds": 1,
    "timeout_seconds": 10,
    "handshake_timeout_seconds": 15
  }
}
```

- **`net` 區塊**（`-keep-seat-net-settings-and-tradeoff` (1)）：四個值對應 net 的 `SessionSettings`（`keepaliveInterval`、`interruptAfter`、`timeoutAfter`、`handshakeTimeout`，`engine/modules/net/include/engine/net/Handshake.hpp:119-134`）。遊戲讀出來放進 `NetProductOptions::session`（`NetService.hpp:27-35`；`client_main.cpp:441`、`match_main.cpp:332` 現在建 `NetProductOptions` 的地方）。出貨值＝net 現在的預設（genealogy 照 `Handshake.hpp` 的註解：lightyear netcode）。**Engine 不改**：`SessionSettings` 本來就是帶預設的設定（AGENTS §1-10）。`transport`（`ConnectionSettings`）不搬，本題沒有用到。
- 為什麼兩端各一份：每一端的值只管自己那一端怎麼判斷對方（Match 的 `timeout_seconds` 決定保留座位從何時開始算；Client 的決定何時進 `ResumeMatch`），不進 `rulesDigest`。
- **兩端要不要一致（照源碼判）**：握手比的事實只有協議版本、協議雜湊、tick 長度、id 範圍、指紋（`HandshakeFacts`，`Handshake.hpp:71-82`），這四個值**不比**，所以不一致不會被拒，只會改變行為。沒有哪一個必須「相等」；要守的是下面幾條**大小關係**，違反時的後果：

| 關係 | 用在哪（源碼） | 違反時 |
|---|---|---|
| 一端的 `keepalive_seconds` ＜ 另一端的 `timeout_seconds` | 沒東西送時才送 keepalive：Client `ClientSession.cpp:137`、Match `ServerHost.cpp:166`；收不到超過 `timeoutAfter` 就斷：Client `ClientSession.cpp:103`、Match `ServerHost.cpp:142` | 安靜的那一端（Match 沒有變化時不送空的 tick；Client 在 loading 時）會被對方判斷線：Match 誤把 Client 放進空座位、Client 誤進 `ResumeMatch`。資料流本身就是心跳，打得熱時看不出來，閒下來才出事 |
| Match 的 `keepalive_seconds` ＜ Client 的 `interrupt_seconds` | Client 的「中斷」只看多久沒收到（`ClientSession.cpp:105`；Match 沒有中斷狀態） | Match 閒著時 Client 一直在「中斷」與「連線」之間跳；只影響顯示，不斷線 |
| Client 的 `interrupt_seconds` ＜ Client 的 `timeout_seconds` | `ClientSession.cpp:103-105`（先判斷線） | 沒有「中斷」這一段，直接斷線（同一端的檔內關係） |
| Client 的 `handshake_timeout_seconds` ＞ Match 的 `timeout_seconds` | 同一個 endpoint 重開的 Client 可能抽到比上一個程序小的 salt，握手會被當舊的丟掉，**直到 Match 讓舊連線逾時**（`NetService.cpp:41-45` 的註解：10 秒 ＜ 15 秒） | 第一次重連的握手在 Match 放掉舊連線前就逾時；`ResumeMatch` 把 `HandshakeTimeout` 歸「再試」（第 4.7 節），所以只是多試幾次、晚一點接回，不會判成已結束 |
| `hold_seconds`（模式規則表）與兩端的 `timeout_seconds` | 保留從 Match 判斷線（`timeout_seconds`）之後才開始算 | 不是錯，是時間的組成：實際能回來的時間＝Match 的 `timeout_seconds`＋`hold_seconds`；第 9.4 節量的 `gap` 就是從 Match 判斷線算起 |

- **不在讀檔時檢查這些關係**（自判，照記憶 `no-guards-against-misuse`）：兩端的檔在不同機器、不同程序裡讀，Client 讀不到 Match 的值；同一個檔內的關係檢查也只是替作者擋誤用。出貨的兩個檔照上表取值（就是 net 現在的預設，`Handshake.hpp:119-134`），改值的作者照這張表。

- **必填**：檔案、`version`、`reconnect` 與三個欄都必填；`version` 不是 1、欄不是正的有限數、多出不認得的鍵 → Client 啟動失敗、原因寫明檔名與鍵（照 `rules/*.json` 的讀法：`Modes.cpp` 的必填與未知鍵）。程式碼沒有後備值。
- **兩個檔都必填、讀法相同**（下面三點）。
- **欄名用 snake_case**：照 `assets/object_fps_pvp` 裡作者資料的寫法（`hold_seconds`、`write_back`、`after_death`）。玩家自己的 `settings.json`（`src/client/Settings.cpp`，`windowMode` 等 camelCase）是玩家偏好、由 Client 寫，和作者的出貨設定是兩回事，不放進去。
- **不進 `rulesDigest`**：兩端不必一致（Match 不讀它）。
- **頂層留 `version`、以區塊分類**：之後 Client 的其他運作參數（例：Gateway 請求的逾時）可以放在別的區塊，本題不搬。

**本宣告裡所有秒數與次數的歸類**：

| 數 | 類 | 放哪 |
|---|---|---|
| `hold_seconds` | 遊戲規則（Match 用、Client 用來決定放棄時間；兩端一致） | 模式規則表 `seat`，必填、進 `rulesDigest`（第 4.3 節）；值照第 9.4 節實測（修訂 8：可省略＝到一局結束，出貨省略，不量） |
| 自動重連的嘗試間隔（2 秒） | Client 運作參數 | `client.json` `reconnect.retry_seconds` |
| `LeaveMatch` 的重送間隔（1 秒） | Client 運作參數 | `client.json` `reconnect.leave_resend_seconds` |
| 送出離開後等回覆的上限（3 秒） | Client 運作參數 | `client.json` `reconnect.leave_wait_seconds` |
| `entry.hold_seconds` | 不是新的數：進場時從 `seat` 表抄下 | 存檔（第 4.10 節） |
| net 的 `keepaliveInterval` 0.1 秒、`interruptAfter` 1 秒、`timeoutAfter` 10 秒、`handshakeTimeout` 15 秒 | 每一端的連線運作參數（修訂 5） | Client：`client.json` `net`；Match：`match.json` `net`；遊戲傳進 `NetProductOptions::session`，Engine 不改 |
| 死亡規則的重生秒數 | 遊戲規則（既有） | `rules/death_rules.json`（I1） |
| #404 的 `handInResendSeconds` 1、`handInGiveUpSeconds` 10（Client）、`handInTimeoutSeconds` 15（Match） | 運作參數（#404 的條目，目前寫成 `ClientOptions`／`MatchWorldOptions` 的程式預設） | **交 #404 照同一原則對齊**：Client 的兩個併進 `client.json`（例：`hand_in` 區塊），Match 的放 Match 的啟動參數或設定檔；本宣告不替 #404 定（第 6 節第 19 項） |
| `match_main` 的 `--idle-seconds`、`--start-deadline-seconds` | Match 運作參數（既有，Gateway 給值） | 照現狀；本題只引用 |
| 第 9.4 節的「10 次」「冷 2 次」「×1.5」「進位到 10 秒」「斷網 15 秒」 | 量測方法，不在程式碼 | 宣告第 9.4 節 |

---

## 5. 場景 × 設計

| 場景 | Match | Client | 存檔（#404） |
|---|---|---|---|
| 網路斷 0～1 秒 | 照常 | 照常 | — |
| 1～10 秒 | 連線還在，沿用最後一格輸入（net 的機制） | 「中斷」 | — |
| 超過 10 秒、`hold_seconds` 內回來 | 角色進 `vacant`、輸入歸零 → 新連線接手 | 自動重連、新 World、整份重送、重送同一個 `request` | 收據已寫過：不再寫；沒寫過：寫一次 |
| 超過 `hold_seconds` 沒回來 | 離場：物品照 Q4、刪角色、放掉座位、記成已離開 | 放棄、回大廳 | 「身上」已空（或收據沒到時還在：存檔批第 6.4 節的已知縫） |
| 逾時後才回來 | 已離場 | 被拒「left the match」→ 清 `entry`、回大廳 | `received` 真：死亡數 +1；假：「身上」不動 |
| 保留期間被打死 | 照死亡規則重生（核心 PvP 3 秒），物品照 I1 留在身上 | 回來時在重生點 | — |
| 「再接続中…」取消後，又用 `--connect` 連回同一局 | 新的 R′ → 原角色 `Depart`、拒絕、關連線（第 4.5 節表第 3 列） | 回主選單 | `received` 假：「身上」不動（原角色的物品已刪，不複製）；真：取消時已 +1 |
| `CarriedOut` 收到、寫檔前當掉 | 已結算的 R 再上繳 → 重送 `CarriedOut` | 重開後照 #404 第 6.5 節寫一次 | 結果寫回 |
| Client 當掉、`hold_seconds` 內重開 | 新連線用 `entry.request` 上繳 → 接手（第 4.5 節表第 1 列） | 啟動就進「再接続中…」（有無 Gateway 一樣；用 `entry.user`） | 沿用 `entry.request`，不會整份進倉庫 |
| Client 當掉、超過保留才重開 | 已離場 | Gateway 410／Match 拒絕「left the match」→ 清 `entry` | `received` 真：死亡數 +1；假：「身上」不動 |
| 直連的 Match 已結束、同一個位址又起了一局 | 新的一局 | `MatchInfo.matchId` 不同 → 關連線、清 `entry`，一件都沒交出去 | 同上 |
| 直連的 Match 不在了 | — | 握手一直沒回應 → 超過 `entry.hold_seconds` 放棄、清 `entry`（修訂 8：沒有 `hold_seconds` 時一直再試，直到玩家取消） | 同上 |
| 「再接続中…」時玩家取消 | 照保留逾時 | 確認後清 `entry` | 同上 |
| 選單「この対戦を離れる」、確認 | 收到 `LeaveMatch` → 立刻 `Depart` → 回 `LeftMatch` | 先清 `entry` 寫檔、再送、等回覆或 `leave_wait_seconds` → 關連線 | `received` 真：死亡數 +1；假：不動 |
| 按 ×／Alt+F4／Cmd+Q、kill、工作管理員 | 一般斷線（保留） | 不問、不攔；`entry` 還在 → 下次啟動算意外、自動重連 | 不動 |
| 選單離開、確認框按取消 | 照常 | 繼續玩 | — |
| 離開訊息沒到（掉包、已關） | 看到連線結束 → 空座位 → 逾時 `Depart` | `entry` 已清，不回來 | 同上 |
| Ctrl+C、SIGTERM、OS 關機、停電 | 一般斷線（保留） | 同上 | 不動 |
| 同一使用者另開一個 Client（舊的還連著） | 頂掉舊的（P6，已有） | 舊的收到 `ClosedByRemote`，不重連 | 同上 |
| 全員都斷線 | 每個都保留；`Taken()` 不為 0，`--idle-seconds` 等保留結束才算 | — | — |
| 這局結束時還在 `vacant` | 當離場（P5） | — | `CarriedOut` 送不到 |
| `hold_seconds = 0` 的模式 | 連線一結束就離場 | 不重連 | — |

---

## 6. 牽動與放在哪個 PR（Q7 已定 A：併進 #404）

| # | 項目 | 現在寫的 | 要改成 | 在哪個 PR |
|---|---|---|---|---|
| 1 | 存檔批 #404 第 6.4 節「斷線、當機的語意」 | 收據之後任何離開 → Match 刪玩家與物品 | 斷線＝保留座位；**逾時或結算時還掉線**才是離場；離場的物品照 Q4 | #404（宣告修訂＋實作） |
| 2 | #404 第 6.3 節 Match「離場」那一點 | `SeatPlayers` 刪玩家時同一個 System 刪物品 | 移到 `ExpireVacantSeats`／`SettleRounds` 的離場；斷線時不刪 | #404 |
| 3 | #404 第 6.3 節 `TakeHandIns` 表：「空手入座」「U 有玩家、R 不同 → 整份拒絕」「已結算 → 不理」三列與第 12.1 節的對應句、「接手不等」 | 見左 | 照第 4.5、4.8 節：刪「空手入座」；「R 不同」換成已放棄 → `Depart`；已結算 → 重送 `CarriedOut`；接手等上繳確認 | #404 |
| 4 | #404 第 6.3 節 Client 第 1 點「`ScreenChange` 帶 `EntryCarried` 只在換模式或地圖」 | 一條路 | 加「重連」這條路（第 4.7 節）；存檔加 `entry`（第 4.10 節）；`entry` 的寫入點在第 2、3 點之間 | #404 |
| 5 | #404 第 6.4 節已知縫「收據在路上、Client 再也不連回來」 | Match 刪了物品 | 保留期間連回來就拿得到收據（縫變窄）；逾時才照 Q4 | #404 |
| 6 | #404 第 8.1 節案例 `:466`、`:469`、`:467` | 斷線後重連空手入座；在場的另一個 `request` 整份進倉庫 | 改成第 9 節的案例；`:467`（在場的使用者另一個 `request` 整份進倉庫）只剩「同一帳號兩台機器」才會走到，保留；重開改走 `entry.request` | #404 |
| 7 | 統合宣告（#390）第 6 節「I1 沒有丟下，玩家也不被刪」 | 不對（斷線會刪） | `-i1-gap1-deferred`：改寫成現況並指向 #406 | **#390**（I1 卡；統合宣告修訂 11 起已提到斷線後物品，本卡未逐字核對） |
| 8 | I1 缺口 (1)（`-i1-gaps-from-i2-save`） | 「刪玩家時物品一起刪」（已推翻） | I1 照現狀合併、不修（`-i1-gap1-deferred`）；由本題的保留座位處理 | #404（實作） |
| 9 | I1 缺口 (2)「進場清單用完拿掉」 | 交 I1 修 | **I1 已做**（`TakeCarried`，I1 head `fe1b543a` `PvpWorld.cpp:846`、`:951`；`-i1-gap1-deferred`）。和本題無衝突：重連走接手、不再用清單。#404 第 6.3 節「清單用一次」那一點改成「I1 已有，只加上繳的待用清單」 | #390（已做）、#404（對齊文字） |
| 10 | I2 #401 第 4.8 節、`:291`、`:522` 的「離線孤兒物品，建議 I1 處理」 | 建議 I1 刪物品 | 改指向本題；I2 不做 | #401（I2 卡改文件） |
| 11 | HANDOFF `-disconnect-rules` 的「未定：同一 userId 帶有效 token 重連時要不要頂掉舊連線」 | 未定 | 已在同日 `-direct-connect-and-kick-old` 定案、#340 實作；本題只是加第 3 條接手路 | 主會話記錄（本卡不改 HANDOFF） |
| 12 | `game-flow-declaration.zh-Hant.md:114`「不自動重連」、`gateway-client-handoff.zh-Hant.md` 第 4 節 | 不自動重連 | 改成第 4.7 節（`Timeout` 與啟動時有 `entry` 才重連；`ClosedByRemote` 仍不重連） | #404（文件同步） |
| 13 | `mode-config-declaration.zh-Hant.md` 的規則表種類清單 | movement、damage、death（＋#404 的 result） | 加 `seat` | #404 |
| 14 | #404 第 6.1 節存檔格式、第 6.7 節戰績（「當機那局漏記」） | 沒有 `entry`；當機那局死亡數漏記 | 加 `entry`；`ResumeMatch` 判已結束時補記死亡數 | #404 |
| 15 | `MatchInfo`（`Components.hpp:271`）與它的 codec、`match_main` | 沒有識別碼 | 加 `matchId`（第 4.10 節） | #404 |
| 16 | #404 第 6.3 節的遊戲訊息表、A1 通道（第 5 節） | `HandInCarried`、`CarriedReceived`、`CarriedOut` | 加 `LeaveMatch`（Client→Match，`ClientMessage`）、`LeftMatch`（`ServerMessage`）；**net 不改**：A1 本來就是「遊戲登記、net 照收照送」 | #404 |
| 17 | 聯機的「撤離」（`game-flow-declaration.zh-Hant.md` 第 3.4 節：`Close`＋Flush → 回大廳）、#404 第 6.5 節「中途離開」 | 直接關連線 | 換成第 4.11 節的離開（先清 `entry`、再送 `LeaveMatch`、等回覆）；名字改「この対戦を離れる」 | #404（文件同步＋實作） |
| 18 | #404 第 6.7 節戰績 | 聯機死亡數在 `CarriedOut` 或正常離開時寫 | 「正常離開」＝第 4.11 節第 1 步的那一次寫 | #404 |
| 19 | #404 第 6.3 節 Client 第 3 點、Match 的選項（`handInResendSeconds`、`handInGiveUpSeconds`、`handInTimeoutSeconds`）、第 12.1 節「三個時間值是選項、有預設」 | 程式預設 | 照 `-keep-seat-seconds-in-config` 的原則：Client 的進 `client.json`、Match 的進 Match 的參數；程式不留預設（第 4.12 節） | #404 |
| 21 | 新檔 `assets/object_fps_pvp/match/match.json` 與 `match_main` 的讀取（`net` 區塊） | 沒有；`NetProductOptions::session` 用 net 的預設 | 第 4.12 節 | #404 |
| 20 | 新檔 `assets/object_fps_pvp/client/client.json` 與它的讀取 | 沒有 | 第 4.12 節；`asset_catalog.json` 加一列 `{"id": "object_fps_pvp.client_config", "type": "text", "path": "client/client.json"}`（照 `rules/*.json` 的登記，`asset_catalog.json:56-57`）；`seat` 表同樣加一列 | #404 |

### 6.1 併進 #404 的範圍（Q7 A；照 #404 第 6.11 節另交核准）

**對齊 #404 第 6.11 節的條目**（#404 head `0a8822ca` 第 6.11 節的表，逐列）：

| #404 第 6.11 節的列 | 對齊成 | 本宣告 |
|---|---|---|
| 收據在路上時斷線、沒重連；重連後同一個 `request`「空手入座」、`intact = false`（第 4 節兩列；第 6.3 節表「R 用過」；第 12.1 節） | 保留期間重連＝接手原角色、原收據 `intact = true`；逾時後再連＝admission 拒絕（Q2），「空手入座」那一列刪掉 | 第 4.5、4.8 節；第 6 節第 3 項 |
| 收據之後的斷線、當機、Esc＝Match 刪玩家與物品（第 4 節；第 6.4 節） | 斷線、當機＝保留座位；Esc（選單離開）＝主動退出、立刻離場；逾時或結算時還掉線才離場 | 第 4.2、4.4、4.11 節；第 6 節第 1、17 項 |
| Client 放棄重送、寫檔失敗時「主動離開，Match 會刪掉物品」（第 4 節；第 6.3 節 Client 第 3、4 點；第 12.1 節） | **放棄重送**（拿不到收據）→ 不清 `entry`、關連線、進 `ResumeMatch`（第 4.7 節入口 1；網路失敗＝意外，敵對式檢查 should 3）。**收據寫檔失敗** → 不清 `entry`（再寫也會失敗）、只關連線：Match 照斷線保留；`entry` 還在 → 下次啟動自動重連，保留內回來就拿到原收據再寫一次。兩者都不走第 4.11 節（那是選單的路） | 第 4.7 節 |
| 離場時物品一起刪（第 6.3 節「離場」；第 12.1 節；第 13 節第 1 點） | 移到 `Depart`（保留逾時、主動離開、結算時還掉線），斷線本身不刪；Q4 A | 第 4.4 節；第 6 節第 2 項 |
| `fromHandIn = false`（空手再入座）與 D2「不還原」（第 6.5 節；第 4 節） | Q2 A 之後沒有「空手再入座」，`fromHandIn` 永遠為真 → 這個欄位與 D2 的「false → `carried` 空」分支拿掉（#404 卡照源碼判是否留欄位） | 第 4.8 節 |
| 已知縫：收據遺失時「沒有複製，因為物品刪掉」；入座到寫檔的窗口（第 6.4 節） | 縫變窄：收據沒寫進磁碟時當掉 → `entry.request` 讓重開拿回原收據；只剩「一直沒回來」時 Match 刪物品（Q4 A）、Client 的「身上」還在（保住，不複製）。入座到寫檔的窗口（I4 的交出物品）照舊交 I4 | 第 4.8、4.10 節 |
| 測試與突變（第 8.1、8.2 節） | 換成本宣告第 9.1、9.2 節 | 第 9 節 |

**新加的**（#404 第 6.11 節沒有的）：`vacant` 與輸入歸零、`Seats` 的保留與「已離開」、`ExpireVacantSeats`、模式規則表 `seat`（第 4.2、4.3 節）；`ResumeMatch` 兩個入口（第 4.7 節）；存檔 `entry`、`MatchInfo.matchId`、`match_main` 產生識別碼（第 4.10 節）；主動退出 `LeaveMatch`／`LeftMatch`、`LeaveOnRequest`（第 4.11 節）；守恆輔助 `OrphanItems`（第 4.9 節）；出貨設定檔 `client.json`（第 4.12 節）；接手的上繳確認與已結算重送 `CarriedOut`（第 4.5 節）；`entry.user`、`entry.where.gateway`（第 4.10 節）；座位的兩行 log 與第 9.4 節的實測（K5）。

**#404 不受影響的**：第 1 步 net（`ClientMessage`／`FromPeer`、協議版本 6，#404 head `0a8822ca` 已做）；#404 第 6.11 節「不受影響」那一段列的（存檔格式的既有三塊、單機讀寫、比對才上繳、重送、收據冪等、`result` 表、戰績、撤 D7）。

**#404 估時多多少**：本宣告 K1～K5 合計約 2.5～3 天（第 10 節）；扣掉 #404 原本要做、被取代的（離場刪物品、空手入座的分支與測試，約 0.25 天），**#404 淨增約 2.25～2.75 天**。

---

## 7. 決策點（全部已定）

| 點 | 問題 | 比過的選項 | 決定（原話、HANDOFF） |
|---|---|---|---|
| **Q1** | `hold_seconds` 的值 | 卡片原推薦：A 180 秒／B 60／C 600（撤回） | 仍放模式規則表；值＝第 9.4 節實測的重開所需時間＋餘裕，量完在合併前寫進檔。原話「Q1，這個180是假的，這個完全沒有重連的效果……」（`-keep-seat-q1-q3-q6`）。**修訂 8 推翻值的部分**：出貨＝保留到這一局結束，不量（`-seat-hold-until-round-end`） |
| **Q2** | 已離場（逾時、主動離開）之後同一使用者再連 | **A 拒絕**／B 空手入座 | **A**。原話「照建議」（`-keep-seat-q2-q4-q5-q7`）。逾時＝中途退出＝死亡，空手入座會讓退出不算退出；和 Tarkov 的 MIA 一致；直連時「被拒」是 Client 知道這局已結束的訊號（第 4.7 節）。機制：`Seats` 記「已離開」，admission 拒絕 |
| **Q3**（併 Q6） | Client 怎麼重連 | 卡片原推薦：大廳「対戦に戻る」＋Gateway `mine`（撤回） | 存檔 `entry` 記 `request`、這一局在哪、Match 識別碼；`Timeout` 與啟動時有 `entry` 就自動重連（可取消），有無 Gateway 一樣；410、被拒、識別碼不符 → 清掉、照中途退出結算（`-keep-seat-q1-q3-q6`，原話見修訂 1）。第 4.7、4.10 節 |
| **Q4** | 離場的物品 | **A 刪除**／B 掉地上／C 屍體 | **A**。原話「照建議」（`-keep-seat-q2-q4-q5-q7`）。遊戲層的選擇（`ItemIn` 仍是 `Detach`），等 I4 搜屍再換；只在離場（保留逾時、主動離開、結算時還掉線）時刪，斷線本身不刪。I4 換成 B／C 時要一起補「收據沒到、一直沒回來」的縫（第 4.8 節） |
| **Q5** | 保留期間的角色 | **A 留在原地、照常被打**／B 拿掉、無敵 | **A**。原話「照建議」（`-keep-seat-q2-q4-q5-q7`）。使用者知情：Alt+F4、kill 也算意外（`-voluntary-leave-fix`），「關掉重開躲危險」仍擋不完全 |
| **Q6** | 當掉重開時的 `request` | — | 併進 Q3：`entry.request`（`-keep-seat-q1-q3-q6`） |
| **Q7** | 放在哪個 PR | **A 併進 #404**／B 獨立一批／C 放 I1 | **A**。原話「照建議」（`-keep-seat-q2-q4-q5-q7`）。併入的部分（含啟動偵測、Match 識別碼、離開訊息）照 #404 第 6.11 節另交核准；#404 第 1 步 net 不受影響（第 6.1 節） |
| **主動退出** | 玩家自己離開這一局 | 關視窗：A 算主動、跳確認框（修訂 2，已撤回）／更正：只管自己的路徑 | 選單離開才是主動；其他結束方式不判別、不攔截，`entry` 是唯一的標誌位（`-keep-seat-voluntary-leave`、`-voluntary-leave-fix`）。第 4.11 節 |

### 更早就定過、不列成選項的

- 斷線保留座位、同 userId 接回、逾時才算中途退出；放模式規則表；`Detach` 不改；守恆測試（`-disconnect-keep-seat`）。
- **同一 userId 重連要不要頂掉舊連線**：11-25 已定「同一個userId可以頂掉」（`-direct-connect-and-kick-old`），#340 已實作（`PvpWorld.cpp:821-892`、`ReplaceTests.cpp`）。`-disconnect-rules` 同日寫的「未定」是在那之前的紀錄。本題只加第三條接手路（`vacant`）。
- **「回來時角色在原地」（P15）**：保留座位之後自然成立——角色沒被刪，回來就在它現在的位置（第 4.5 節）。Q5 定了這段時間照常會被打。

---

## 8. 本卡照原始碼、命名規範、職責清單自己判的（隨動工前核准一併核准）

- **Engine 不改**（第 4.1 節）：P15、NT-1「不認得 Player」；作者用現有機制做得到。
- **空座位的輸入歸零由遊戲做**：net 的 `ApplyInput` 只寫被控制的實體、缺格沿用上一格是給短暫丟包用的；「沒人控制了」是產品知道、net 不知道的事。
- **中斷期間（1～10 秒）沿用最後一格**：不改（net 的機制、和 lightyear 相同的行為；改它會讓一般丟包時角色抖動）。
- **「可不可以重連」不另開欄位**：`hold_seconds = 0` 就是。
- **種類名 `seat`、欄名 `hold_seconds`、System 名 `ExpireVacantSeats`、欄 `vacant`、流程名 `ResumeMatch`、`MatchInfo.matchId`、存檔鍵 `entry`（`request`／`match`／`where`／`hold_seconds`／`received`）**。
- **識別碼放 `MatchInfo`**（不放收據）：要在上繳之前比，收據是上繳之後才有。
- **取消＝放棄這一局**（確認一次）。
- **`entry.hold_seconds` 進場時抄下**：重開時 content 可能換了版本。
- **啟動時先 `ResumeMatch`、再看 `--connect`**。
- **接手等上繳的 R 確認**（修訂 4，第 4.5 節）：改 #404 第 12.1 節「接手不等」；`waitForHandIn = false` 時照舊。
- **已結算的使用者不在 admission 擋**：要讓他拿回 `CarriedOut`；新的 R′ 在 `TakeHandIns` 拒絕。
- **`entry` 記 `user` 與 `gateway`**；`ResumeMatch` 以 `entry` 為準，不看命令列的 `--user`、`--gateway`。
- **主動退出：先清 `entry` 寫檔、再送 `LeaveMatch`**（源碼依據在第 4.11 節）；**等 `LeftMatch` 或 `leave_wait_seconds` 才 `Close`**（`Close` 會丟掉沒送完的可靠訊息）。
- **`LeaveMatch` 不帶欄位**：是誰由 `FromPeer::userId` 決定。
- **`LeaveOnRequest` 在 `SeatPlayers` 之前、在 `SettleRounds` 之前**。
- **不攔任何外部結束方式**（`-voluntary-leave-fix`）：`closeWhenRequested` 維持預設，關窗照現在關。
- **聯機的「撤離」改名「この対戦を離れる」並走這條路**：在「這局結束」那一批之前，聯機撤離本來就是死亡。
- **保留的座位算在 `Taken()` 裡**：照 11-25「位子不讓出」；副作用是全員斷線時這一局等保留結束才因沒人而結束。
- **計時用 World 的 tick**：和死亡規則同一個換算，測試可控。
- **只有 `Timeout`（Client 還開著時）與啟動時有 `entry` 觸發重連**；放棄時間＝`entry.hold_seconds`（進場時的 `rulesDigest` 保證和 Match 相同）。
- **保留期間被打死照常重生**：不為空座位另設死亡規則。

---

## 9. 判定、測試與突變

### 9.1 案例（照記憶 `tests-protect-mechanism-by-layer` 分類；`world/` 與 `client/` 的 cpu 測試，L1 三平台；走真網路的只在本機）

本題的機制全部在**遊戲層**（P13）。下層的機制（net 的斷線偵測、重連、可靠訊息的送達與重送；Kernel 的關係 `Detach`；#404 A1 通道本身）由它們自己的測試保護，這裡**只確認接線**，不重測它們的行為。

**(a) 遊戲層的機制（測）**

- 座位：連線結束 → 角色還在、`PlayerInput` 是 `{}`、`Seats::Taken()` 不變；`hold_seconds` 內同 userId 再連 → 接回同一個實體、物品還在、位置不變。保留期間被打死 → 照死亡規則重生，接回後在重生點。
- 離場：超過 `hold_seconds` → 角色與物品照 Q4 處理、`Taken()` 減一、`OrphanItems` 空；逾時後再連 → 拒絕「left the match」（Q2 A）；結算時還在 `vacant` → 離場；全員斷線 → 保留期間 `Taken()` 不為 0；`hold_seconds = 0` → 連線一結束就離場。
- 接手的三條路：同一幀結束與重連、舊連線還開著、`vacant`；`waitForHandIn = true` 時三條都等上繳：同一個 R → 接手、原收據；新的 R′ → 原角色 `Depart`、`OrphanItems` 空、新連線被拒；已結算的 R → 重送 `CarriedOut`；等待逾時 → 新連線關掉、原角色留在 `vacant`。`waitForHandIn = false` 時照現在立刻接手（`ReplaceTests.cpp` 照舊通過）。
- 座位計數：接回 → 再斷 → 逾時 → `Taken() == 0`；主動退出 → 連線結束 → `Taken() == 0`；保留中的使用者 admission 過、「已離開」的被拒。
- 直連重開換了 userId（`--user` 不同或亂數）：`ResumeMatch` 用 `entry.user` → 接回原角色。
- 主動退出（Match）：收到 `LeaveMatch` → 同一幀 `Depart`（不經 `vacant`）、回 `LeftMatch`；上繳了還沒入座 → 待用清單丟掉、之後的上繳不入座；離開訊息與連線結束同一幀 → 不進 `vacant`；第二則 `LeaveMatch` → 只回覆；已結算 → 不理；和 `EndRound` 同一幀 → 離開優先、不送 `CarriedOut`。測試直接寫 `Message<FromPeer<LeaveMatch>>`（不經網路）。
- 主動退出（Client，只有選單）：確認後先寫檔（`entry` 清掉、`received` 真時死亡數 +1）才送；寫失敗 → 不送、留在這一局；收到 `LeftMatch` 或 `leave_wait_seconds` → `Close`；取消 → 什麼都不變。
- 標誌位：啟動時存檔有 `entry` → 先進 `ResumeMatch`；沒有 → 照常（主選單）。
- `ResumeMatch`：`Timeout`、放棄重送上繳 → 進（`entry` 不清）；結果分類照第 4.7 節的表（token 過期 → 再試；`ProtocolMismatch` 等 → 已結束）；`ClosedByRemote`、`Refused` → 不進、回大廳；Gateway 的假服務回 410／404／沒有 `connect` → 清 `entry`（`received` 真時死亡數 +1）；直連被拒「left the match」→ 清；`MatchInfo.matchId` 不同 → 一件都沒送就關連線、清；相同 → 用 `entry.request` 上繳、拿到原收據 `intact = true`、物品實體數不變；超過 `entry.hold_seconds` → 放棄、清；取消 → 清。
- 存檔的 `entry`：第一次上繳之前寫、寫失敗就不送；收據那一次把 `received` 改真；結算、主動退出時清；壞了 → `BadSave`。
- `client.json`、`match.json` 的 `net` 區塊確實傳進 `NetProductOptions::session`（只確認接線：讀出的值等於 net 收到的值；不測 net 的門檻行為）。
- `client.json`：缺檔、缺欄、`version` 不是 1、值不是正的有限數、多出鍵 → Client 啟動失敗、原因寫明；三個值確實被 `ResumeMatch` 與主動退出用到（測試給自己的 `client.json`，例：重送間隔 0.1 秒時第二則在 0.1 秒後送出）。
- 模式檔 `seat`：缺、`version` 不是 1、`hold_seconds` 負數／非數字／多出鍵 → 讀取失敗、原因寫明；進 `rulesDigest`。
- `match_main` 沒有 `--match-id` 時產生非 0 的識別碼。

**(b) 用到下層的地方（只確認接線）**

- #404 A1：`LeaveMatch` 登記成 Client 訊息、`LeftMatch` 登記成伺服器訊息，兩端的協議雜湊收到它們（照 #404 的登記測試寫法）；**不測**可靠送達、掉包重送（net 的）。
- `MatchInfo` 的 codec 帶 `matchId`、兩端一致（codec 往返一次）；權威 digest 不變（A/B，第 9.3 節）。
- window Module：**不用**（`-voluntary-leave-fix`：不攔關窗），沒有接線要確認。
- net 的重連：用現有的 `MemoryLink` 測試台斷開、接上，確認 `ResumeMatch` 收得到 `PeerDisconnected{Timeout}`、新 World 握手成功；**不測** net 的逾時門檻、整份重送。

**(c) 不測（功能）**

- 確認框、「再接続中…」的文字與版面；HUD。

### 9.2 突變（D184：只跑新的與相關的）

`ks-hold-ignored`（連線結束照舊刪角色）、`ks-never-expires`、`ks-expire-at-threshold`（`≥` 改 `>`）、`ks-items-orphaned`（離場只刪角色）、`ks-input-kept`（不歸零）、`ks-seat-released-on-disconnect`、`ks-left-admitted`、`ks-vacant-not-taken-over`（接回時生成新角色）、`ks-settle-skips-vacant`、`ks-reconnect-on-closed-by-remote`、`ks-seat-rules-optional`、`ks-entry-after-hand-in`（`entry` 在上繳之後才寫）、`ks-match-id-unchecked`、`ks-entry-kept-on-410`、`ks-new-request-on-resume`（重開不沿用 `request`）、`ks-received-not-set`、`ks-leave-sends-before-write`（主動退出先送、後寫）、`ks-leave-keeps-entry`（不清 `entry`）、`ks-leave-not-immediate`（`LeaveOnRequest` 只放進 `vacant`）、`ks-leave-after-seat`（`LeaveOnRequest` 排到 `SeatPlayers` 之後）、`ks-takeover-unconfirmed`（不看 R 就接手）、`ks-abandoned-kept`（R′ 時不 `Depart`）、`ks-hold-not-released-on-takeover`（接回不放保留）、`ks-settled-ignored`（已結算不重送 `CarriedOut`）、`ks-resume-random-user`（不用 `entry.user`）、`ks-expired-token-ends`（token 過期判已結束）。

### 9.3 權威 A/B

A/B 的場次沒有中途斷線：入座、生成不變，權威 digest 應逐位元組相同；`report` 行的 `rulesDigest` 會因 `seat` 表變（先列出再比，照存檔批第 8.4 節 J-3 的做法）。

### 9.4 量重開所需時間（定 `hold_seconds` 的值；P12。這次不量，只寫方法）

**修訂 8：取消。** 出貨值改成保留到這一局結束（本文開頭修訂 8）；以下照當時寫法保留，不再執行。

- **量什麼**：Match 端「舊連線結束（`PeerDisconnected`）→ 同一 userId 的新連線被接手」的間隔 `gap`。這正是保留要撐住的長度（Client 端的時間不必對鐘）。實作時 `SeatPlayers` 在「座位空出」與「接手空座位」各寫一行 log（userId、tick、單調時鐘的秒數），量測讀這兩行。
- **兩種情境**，各量 10 次：
  1. **當掉重開**：腳本 `kill -9`（Windows 用 `taskkill /F`）Client 程序，立刻重新啟動 Client（同一個 profile），`ResumeMatch` 自動連回。`gap`＝重開＋啟動＋（有 Gateway 時）登入與拿票＋建 World＋載入＋握手，減掉和 net 10 秒逾時重疊的部分。
  2. **網路中斷**：Client 機器斷網 15 秒再接回（Client 不重開）。`gap`＝`ResumeMatch` 第一次成功的時間。
  每種情境再分**暖**（剛玩過，檔案在 OS 快取裡）與**冷**（重開機後第一次，各 2 次）。
- **在哪台機器**：Client 在 **Windows**（主戰場）與 **macOS arm64**；Match 在 **Linux 主機**（`192.168.3.20`）；有 Gateway 與直連（`--connect`）各一輪。照記憶 `offline-session-scripts`：每台一支腳本（啟動、量測、收 log），交出前每條命令實際跑過、加逾時；照 `warn-before-heavy-local-runs`，跑之前先說影響。
- **怎麼取餘裕**：取所有機器、所有情境裡 `gap` 的**最大值**，乘 **1.5**，再無條件進位到 10 秒的倍數。`core_pvp` 與 `sandbox` 用同一個值（重開所需時間和模式無關）。量出的原始數據、最大值和算式寫進宣告的實作紀錄，證據放主 checkout 的 `build/evidence/gyo2-disconnect-keep-seat/`。
- **什麼時候**：K1～K3 做完、合併前核准之前（第 10 節 K5）。最大值比原本的想像大很多（例：冷啟動超過 2 分鐘）時停下回報，不直接寫進檔。

---

## 10. 子批、模型與檔位（Q7 已定 A：由 #404 卡照這裡排進它的第 3 步）

上段（網路與權威、玩家資料：碰權威的入座與刪除、存檔格式、Client↔Match 的協議用法）。

| 步 | 內容 | 實作者 模型／檔位 | 審查 |
|---|---|---|---|
| K1 | Match：`vacant`、輸入歸零、`Seats` 保留與「已離開」、`ExpireVacantSeats`、離場（Q4）、守恆輔助、`seat` 表 | Opus／high | 設計審查 Opus／high |
| K2 | Client：`ResumeMatch`（兩個入口、Gateway／直連的判法、放棄與取消）、`EntryCarried` 帶過重連；存檔 `entry` 的讀寫；主動退出（選單的確認框、先寫檔再送、等回覆）；`client.json` 的讀取；Match 的 `LeaveOnRequest` | Opus／high | 同上 |
| K3 | `MatchInfo.matchId` 與 codec、`match_main` 產生識別碼；座位的兩行 log | Opus／high | 同上 |
| K4 | 文件同步（第 6 節）、突變、dev_log | Opus／medium | — |
| ~~K5~~ | ~~第 9.4 節量測、算出 `hold_seconds`、寫進 `rules/seat_*.json`~~（修訂 8 取消；出貨值＝保留到一局結束，由 #404 卡改） | ~~Opus／medium~~ | — |
| 收尾 | 純粹 Code Review | Fable／high（`pure-code-reviewer`，只給程式範圍） | — |

估時：K1 0.75～1 天（修訂 4 加了接手確認、已結算重送）、K2 1 天（修訂 5 加兩個設定檔的 `net` 區塊）、K3 0.25 天、K4 0.25 天、K5 0.5 天（含實機），合計約 2.5～3 天（修訂 3 拿掉關窗攔截；修訂 4 的敵對式檢查修正加約 0.25 天）。

## 11. 停止條件

- 需要改 `engine/**` 才做得到（違反第 4.1 節的判斷）→ 停、回報。
- 接手路在回滾或權威 digest 上出現差異（A/B 不相同）→ 停。
- 某個案例要改既有測試的判定才能過 → 停，照「改判定的檢證」寫明。
- 任一步超過估時 1.5 倍 → 停、回報。

## 12. 沒查到、未確認的

- Tarkov：斷線期間角色會不會被打死、保留時間、回來的位置、同帳號從別處登入會不會頂掉——官方都沒寫（第 3.1 節）；社群說法只列為參考、沒有當依據。
- DayZ：當掉、Alt+F4 時是否也用 `TimeLogout`（engine 端看不到）；「不讓接回舊身體」是從被註解掉的 script 推的。
- Gateway（`rooms`、`matches`）把房間放在記憶體裡：Gateway 重開後 `GET /v1/rooms/{room}` 回 404，Client 判成這局已結束，即使 Match 還在跑（`rooms.go:4` 註解「a restart loses them; a started Match goes on」）。原型接受；部署時若要撐過 Gateway 重開，房間要存起來，不在本題。
- 直連時「Match 不在」和「網路還沒好」分不出來，只能等到 `entry.hold_seconds`（修訂 8：保留到一局結束時沒有秒數，等到玩家取消）。
- **已知取捨：「關掉重開躲危險」**（`-keep-seat-net-settings-and-tradeoff` (2)）：Alt+F4、kill 落在「意外」、保留座位（`-voluntary-leave-fix`），玩家可能在打不贏時強制關掉、重開再回來。Q5「照常會被打」只減輕。使用者判斷目前風險不大：「這個是玩法設定的問題，只有在上線之後經歷真實玩家對戰才好處理，想是想不出來的。（強行設定反而還會影響正常玩法）」→ 不加對策，上線後依真實對戰再看。
- **直連沒有「新玩家不能中途加入」的擋法**（敵對式檢查 nit 15）：P5 在 Gateway 的路上靠「只有房間成員拿得到票」成立；直連的 `Seats::Take` 只看容量（`PvpWorld.cpp:1356-1365`），陌生的 userId 可以中途加入。直連是使用者的離線測試環境，本題不改；要擋時另開題（例：`--expect-users` 之外的人在開打後拒絕）。
- **同一帳號兩台機器**：B 機用自己的 R′ 連進來 → A 機的角色照第 4.5 節表第 3 列離場（物品刪掉）、B 被拒。原型不支援同一帳號同時兩台，結果是「後來的那台讓前一台的這一局結束」，記下、不另處理。
- Gateway 的 Match 服務對「已離場的使用者」還會不會發票：`rooms.go` 只看成員資格；Match 端會拒，所以 Client 會看到「left the match」而不是 410。要不要讓 Gateway 也知道，等實作時看（不影響本題的判定）。
- `client.json` 的三個預設值（2、1、3 秒）沒有別家的數字可對照（三家程式庫都沒有自動重連，第 3.2 節）；是本卡定的出貨值，在設定檔裡改（第 4.12 節）。
- renet、Unity Transport 的斷線 timeout 預設值（源碼不在本機）。GYO 的 10 秒照 lightyear netcode 的 `CLIENT_TIMEOUT_SECS`（`Handshake.hpp:126-127`），本題不改。

## 13. 檢查與核准

- 決策點全部定完（第 7 節）。本宣告不另開 PR 實作：照 Q7，由 #404 卡把第 6.1 節的範圍對齊進 #404 宣告、照 #404 第 6.11 節另交使用者核准，之後在 #404 的第 3 步實作。本 PR（#406）只放宣告。
- 敵對式檢查：第 14 節。
- 合併只在使用者說「合併」時。

## 14. 敵對式檢查（修訂 3 → 修訂 4）

Opus／high，脈絡分離：只給修訂 3 的宣告（`581067bc`）與 HANDOFF 五列（`-disconnect-keep-seat`、`-keep-seat-q1-q3-q6`、`-keep-seat-voluntary-leave`、`-keep-seat-voluntary-leave-fix`、`-keep-seat-q2-q4-q5-q7`），可讀被引用的原始碼。沒改檔、沒跑測試。結果 blocker 2、should 7、nit 6；抽查的行號都相符，三條約束（不改 `engine/**`、不改握手、不攔關窗）都有遵守。

| # | 級 | 指出的 | 處理 |
|---|---|---|---|
| 1 | blocker | 直連的 userId 每次啟動是亂數（`client_main.cpp:660-663`），`entry` 沒記 userId，當掉重開接不回原角色，`received` 假時 Match 裡兩份物品 | **採用**：`entry.user`，`ResumeMatch` 一律用它握手；Gateway 時登入的 userId 不同就判已結束（第 4.7、4.10 節）；加案例與突變 `ks-resume-random-user` |
| 2 | blocker | 取消重連後用 `--connect` 連回同一局，接手不看清單 → 新的 R′ 整份拒絕、移進倉庫 → 永久複製；`received` 真時「放棄了卻照樣接回」 | **採用，修在源頭**：接手要用上繳的 R 確認（第 4.5 節的表）；R′ → 原角色 `Depart`、拒絕；#404「R 不同 → 整份進倉庫」那一列拿掉；加案例與突變 `ks-takeover-unconfirmed`、`ks-abandoned-kept`。這改了 #404 第 12.1 節的自判「接手不等」（不是使用者的決定），隨 #404 的對齊另交核准 |
| 3 | should | 「放棄重送」被寫成走選單離開，和「只有選單會清 `entry`」矛盾 | **採用**：放棄重送不清 `entry`、進 `ResumeMatch`（第 4.7 節、第 6.1 節） |
| 4 | should | `Seats` 計數各條路沒寫清楚，漏放或重放時 `Taken()` 卡住、`--idle-seconds` 結束不了 | **採用**：第 4.2 節逐條寫明（保留每人最多 1；`LeaveOnRequest` 不動計數）；加案例與突變 `ks-hold-not-released-on-takeover` |
| 5 | should | 上繳後、入座前按離開：`LeaveOnRequest` 找不到玩家、待用清單還在，之後照樣入座 | **採用**：`LeaveOnRequest` 排在 `TakeHandIns` 之前；沒入座時丟清單、取消等待、記「已離開」；Client 停止重送上繳（第 4.11 節） |
| 6 | should | `ClosedByRemote` 之後 `entry` 怎麼處理沒寫 | **採用**：不清（不是遊戲自己的離開）；Match 已關 → 下次啟動判已結束；同 profile 兩個 Client 是 #404 已列的不支援（第 4.7 節） |
| 7 | should | 握手結果的分類漏了；token 過期被誤判成這局結束 | **採用**：第 4.7 節的表逐種歸「已結束／再試」；token 過期＝再試 |
| 8 | should | `CarriedOut` 收到、寫檔前當掉 → 撤離帶出的東西沒了、還加一次死亡；已結算的人可以用新 request 中途加入 | **採用**：已結算的 R 再上繳 → 重送 `CarriedOut`；新的 R′ → 照第 4.5 節表第 3 列拒絕（第 4.5、4.8 節） |
| 9 | should | 重連後 `entry` 會不會被重寫、`received` 被蓋掉；入口 1 換 World 丟了死亡數；「當機那局不再漏記」講過頭 | **採用**：同一個 `request` 不重寫；`ScreenChange` 帶死亡數；改寫說法（第 4.6、4.7、4.10 節） |
| 10 | nit | 「Client 放棄時 Match 已算他離場」不成立 | **採用**：改寫理由，並說明不會出事（第 4.7 節） |
| 11 | nit | `where.room` 沒記 Gateway 位址、沒寫登入 | **採用**：`where.gateway`；流程寫明先登入（第 4.7、4.10 節） |
| 12 | nit | 正文殘留舊說法（`byUser` 不拿掉、假設語氣、第 5 節「不變」、第 4.9 節的順序、第 6 節編號） | **採用**：逐處改 |
| 13 | nit | P15 把「結算時還掉線」算進 `-q2-q4-q5-q7`；`sandbox` 結算時掉線全丟沒寫 | **採用**：P15 改出處（P5）；第 4.4 節寫明 `sandbox` 的結果，核准時一併確認 |
| 14 | nit | 守恆案例漏了 `LeaveOnRequest` 與一般結算 | **採用**：第 4.9 節列出每一條刪持有者的路 |
| 15 | nit | 直連沒有擋中途加入 | **記下、不改**：直連是測試環境；第 12 節 |
