# 事前宣告：World 世代的接收端閘門，與換掉 `legsPlayed`（`v8-arch-gyo2-world-generation-gate`）

2026-12-16 新建。Owner：net Module（GYO2 主會話開出的「任務卡」World 世代閘門）。**狀態：待動工前核准；核准後先不動工，等 #499、#510 合併進 `gyo2`（主會話通知）再 fetch＋merge 動工（第 7 節）。** 作者 Opus 5.5／high。上段：net 的公開介面與 Client 接收端的行為（第一批）、遊戲的網路訊息與 `MatchInfo` codec（第二批）。

- 開卡：HANDOFF `v8-arch-gyo2-1210-469-world-generation-a2`（#469 Q1＝A2；使用者 2026-12-10 原話「這個照建議就好。」）；使用者 2026-12-16「開計劃中的卡」（`-1216-planned-cards-in-scope`）。
- 〈後續小事〉「換掉 `legsPlayed`」那一列由本卡接走，做成第二批，不另開卡（主會話 brief）。
- 讀的程式：`gyo2` `01d5cc51d`。沒特別寫的行號都是它的。#499（`claude/gyo2-sync-diff-51bbdc`）、#510（`claude/gyo2-diff-write-detection-3755f6`）、net 通道卡（`claude/gyo2-net-channels-b64fac` `b771d49f5`）、#517（`claude/mystifying-elbakyan-b19e45`）讀了 net 的差異。
- **不參考 master**（`gyo2-no-master-algorithms-data`）：沒有引用 master 的網路算法、常數、數據。
- 本機很忙：宣告階段只讀碼與寫文件，沒有建置、沒有跑測試。

**修訂紀錄**
- 初版。

---

## 0. 用遊戲講（只是例子，不是理由）

安全屋遠征有兩段。兩個玩家在安全屋的門前按 E，Match 在兩幀之間把「安全屋」這個 World 換成「訓練場」這個 World（世代 1 → 2）。

- **現在**：Client 還在安全屋的 World 裡播過場。訓練場的結構更新（整份生成）一到，Client 就把它寫進安全屋的 World：同號的實體被 `SpawnWithId` 拒絕，不同號的混進來；訓練場的 `MatchInfo` 也寫進來。遊戲為了分辨「這個 `MatchInfo` 是新 World 說的」，自己加了 `legsPlayed` 計數。
- **本卡做完**：安全屋的 Client World 只認世代 1。世代 2 的東西不寫進它，只告訴遊戲「伺服器換了 World」（`ServerWorldReplaced{2}`）。遊戲在這之前已經從安全屋的 Match 聽到「下一段是訓練場」（Q3＝A 時），於是在同一條連線上換成訓練場的 Client World；新 World 向伺服器要整份。`legsPlayed` 拿掉。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 缺口在 Engine，不是遊戲專屬；Engine 補接收端的閘門或過濾，補完後換掉 `legsPlayed` | 使用者 2026-12-10（`-1210-469-world-generation-a2`） | 本卡的範圍；第二批 |
| Engine 只提供機制，規則由作者選；既定值便利、不束縛作者 | AGENTS §1-1、§1-10 | 換不換 World、要不要就地跟隨由產品選（Q2） |
| 機制就是壓力；建機制這一輪不選保守的 | 使用者 2026-12-01、2026-11-15 | Q1 不推薦「選用閘門、預設照舊」；Q2 推薦做就地跟隨 |
| ECS 相關機制以 Bevy（含 replicon、lightyear）為主參考 | 使用者 2026-11-23 | 第 3 節的主參考是 lightyear 與 replicon；Unity 當對照 |
| 連線屬於 Product，換 World 時連線可以留著；epoch＝第幾個 Client World 減一，Client 永不從訊息拿 | net 宣告 D-3、D-5、D-8；審查 B1、窄複查 R2 | 第 5.4 節（就地跟隨要換 epoch） |
| 世代是伺服器的 World 編號，寫在每則複製訊息裡 | net 宣告 D-5（`net.zh-Hant.md:260-265`） | 閘門判的是訊息裡的世代，不是封包標頭的（第 2 節 F7） |
| 不參考 master 的網路算法、常數、數據 | 使用者 2026-11-20 | 全篇 |

---

## 2. 現況（`01d5cc51d`）

- **F1 世代的判定只有一個地方**：`Current()`（`engine/modules/net/src/Replication.cpp:1829-1861`）。比 `state.generation` 舊 → `StaleGeneration` 丟（`:1838-1841`）；比它新 → `replacedGenerations` 記一筆、**把同一個 Client World 的接收進度全部清掉，繼續套用**（`:1842-1856`）；之後才判 epoch（`:1857-1860`）。
- **F2 套用到舊 World**：結構、值、伺服器訊息、Resource 都照新世代寫進同一個 World（`ApplyReplication` `:1866-2069` 在 `Current()` 之後不分世代）。`net.zh-Hant.md:274` 把它寫成限界：「換 World 之間 Client 仍套用新世代的訊息到舊 World；產品沒換 World 時，同號的實體會被 `SpawnWithId` 拒絕（計數）」。
- **F3 通知**：`NotifyReplica`（`:2071-2076`，`PreUpdate`）把 `replacedGenerations` 發成 `ServerWorldReplaced{generation}`（`Replication.hpp:471-476`）。第一個世代不通知。
- **F4 新 Client World**：`NetModule.cpp:323-344` 給每個 Client World 一個新 epoch（`BeginClientWorld() - 1`）；第一幀 `ReceiveNet` 判「連線是為更早的 World 開的」就 `resyncPending`（`NetModule.cpp:63-70`），`ApplyReplication` 送 `Resync`（`Replication.cpp:1901-1909`）。伺服器收到就清帳本、記下 epoch、整份重送（`:235-250`，`Resync` 不看世代）。
- **F5 新 Client World 的世代從訊息來**：`NetReplicaState::generation` 一開始是空的（`Replication.hpp:370`），第一則訊息決定它（`Current()` `:1842-1845`）——**而且在判 epoch 之前**。新 World 先收到上一個 World 留在佇列裡、epoch 已過時的訊息時，世代照樣從它來。
- **F6 上行的世代**：輸入、Client 訊息、確認、resync 帶 `UplinkOf` 的世代＝「看過的最新世代，沒有就用接受時的」（`:2206-2217`）。所以舊 Client World 一看到新世代，它的輸入就帶新世代送出，伺服器的新 World 照收（`ReceiveInputs` `:2114`、`ReceiveClientMessages` `:2176` 只比「是不是現在的世代」）。新 Client World 在收到第一則訊息之前用「接受時的世代」，連線是舊世代時接受的，就帶舊世代 → 被伺服器丟（`StaleGeneration`）。
- **F7 封包標頭的世代不用來判**：`PacketHeader::worldGeneration`（`PacketHeader.hpp:49-50`）是送出那一刻 `NetService` 的世代（`NetService.cpp:140`），重送的舊可靠訊息也蓋上新的戳，只存成 `remoteStamp_`（`Connection.cpp:318`）。HANDOFF 說的「封包已帶世代」指的是這個；能拿來判的是每則訊息信封裡的世代（`Head` `:85-89`）。
- **F8 遊戲怎麼用**：`object_fps_pvp` 不讀 `ServerWorldReplaced`。Sim World 的 `NoteLegMove`（`games/object_fps_pvp/src/client/ClientWorld.cpp:1913-1921`）讀**漏進舊 World 的新 `MatchInfo`**，`legsPlayed` 和第一次看到的不同就記下 `movedTo`（arena、team rules、stage 都取自新 `MatchInfo`）；Frame World 的 `LeaveOnEnd`（`:2985-2998`）照它換畫面。`legsPlayed`：`Components.hpp:408`，codec `PvpWorld.cpp:343/349`，`:2425/2455/2498`，`PvpWorld.hpp:320/367`。
- **F9 依賴漏進來的測試**：Engine：`ReplicationTests.cpp:592`（S1：伺服器換 World、Client 留著 World，斷言 `positions.count(60'001)`）、`:702`（R2 a 的後半：伺服器再換一次、Client 不換，確認照樣算）。遊戲：`LegSwitchTests.cpp:240-247` 的 `ToldLeg`、`ClientTests.cpp:8526-8533` 的 `afterOtherFrame`（都讀舊 World 裡的新 `MatchInfo` 決定換到哪）；`LegSwitchTests.cpp:396` 的 `[pvp-leg-rejected]` 印的就是 F2 的拒絕數。

---

## 3. 別家怎麼隔開新舊世界（本機源碼；Unreal、Source 只有文件）

| 家 | 做法 | 出處 | 和本卡的關係 |
|---|---|---|---|
| **lightyear**（主參考） | 接收端的開關：連線實體上的 `ReplicationReceiver`。拿掉它＝「結束這個接收者現在的複製 epoch」，並把收到的實體（`Replicated`＝replicon 的 `Remote`）despawn，標了 `Persistent` 的留著；沒有它就不從 transport 讀複製通道 | `crates/replication/replication/src/receive.rs:26-29`（說明）、`:31-43`（`Persistent`）；`client.rs:151-164`（只讀有 receiver 的）、`:184-221`（拿掉時清 checkpoint、despawn 收到的實體） | 第 5 節的「就地跟隨」照它：清掉收到的實體、開新的 epoch。偏離：GYO 的閘門自動關（看到新世代就關），不是遊戲手動拿掉 |
| **bevy_replicon**（主參考） | 伺服器端暫停：在伺服器的 `ConnectedClient` 實體上插 `Disabled`，複製暫停；拿掉後下一個複製 tick 補上新實體、元件與最新值，despawn 與移除延到恢復時送；訊息不替暫停的 Client 排隊 | `src/lib.rs:566-578`；`src/server.rs:1280`（延後的 despawn）。Client 收到的實體帶 `Remote`（`src/client.rs:1216`、`:570`），斷線時 `reset` 清掉接收狀態（`:220-240`） | Q1＝B 的形狀（伺服器那一端停）。replicon 沒有「World 世代」，換關由遊戲自己的事件協調 |
| **Unity Netcode for Entities**（對照） | 兩端閘門：連線上的 `NetworkStreamInGame`。伺服器只對有它的連線送快照（`GhostSendSystem.cs:479`、`:653-655`）；Client 沒有它就不處理快照（`GhostReceiveSystem.cs:1510-1514`），連線查詢含它（`:219-220`），所以拿掉時走「沒有連線」的清除分支、清掉 ghost（`:1474-1508`）。預設連上就加，可關掉改由遊戲以 RPC 協調後手動加（`NetcodeConfig.cs:166-173`、`NetworkStreamConnectionComponent.cs:82-91`）。RPC 不受它影響 | 本機 `com.unity.netcode` | Q1＝B 的形狀；「換關資訊走 RPC、不走快照」對應 Q3＝A |
| **Unreal Seamless Travel**（文件，未讀源碼） | 伺服器先叫 Client 旅行（URL 帶地圖），經過渡地圖，舊世界的 actor 不帶進新世界（只帶指定的） | 官方文件（HANDOFF 的 side chat 查過） | 「舊世界先說去哪」對應 Q3＝A |
| **Source（文件，未讀源碼）** | `changelevel`：伺服器先告訴 Client 換關與地圖名，Client 的 signon 狀態退回 `SIGNONSTATE_CHANGELEVEL`，舊的實體快照不再套用，重新走 signon | Valve 文件（HANDOFF 的 side chat 查過）；本機 `source-sdk-2013-files` 只有 6 個與本題無關的檔，`SIGNONSTATE_` 查不到 | 同上 |
| 小型實作 | 遞增 epoch，舊 epoch 的訊息丟掉 | HANDOFF 記的，未指名、未讀源碼 | GYO 的 epoch 已經是這個 |

**共同點**：沒有一家把新世界的複製套到舊世界；隔開的方式是「接收端停」（lightyear、Unity Client 端、Source）或「送端停」（replicon、Unity 伺服器端），去哪由舊世界或遊戲自己的訊息說（Unity RPC、Unreal ClientTravel、Source changelevel）。沒有一家讓遊戲在複製資料裡自加計數。

**和主參考的偏離與膠水**：

| 偏離 | 為什麼 | 膠水 |
|---|---|---|
| 閘門自動關，不是作者手動拿掉 receiver | GYO 有世代（lightyear 沒有）：Client 看得出「伺服器換了」，不必等遊戲先知道；看到新世代還繼續寫是錯的，不能等作者 | 無：判定在 `Current()` 一處 |
| 收到的實體不加 `Remote` 標記元件，記在 `NetReplicaState` | 加元件會讓 Client 實體的元件集合和伺服器不同（測試以 `StateOf` 比兩端相等；一致性指紋與 Summary 也看元件）；就地跟隨只要知道「哪些是收到的」，不必給遊戲查 | 一個集合，生成時加、刪除時減 |
| 不做 `Persistent` | 現在沒有「跨世代保留某個收到的實體」的語意：新世代的伺服器 World 不認得舊實體，保留下來的會和新世代的同號實體撞號。作者要保留，自己在跟隨前複製成本地實體 | 無 |

---

## 4. 選項比較

### Q1 閘門放哪一端

| | A 接收端（推薦） | B 兩端（Unity 型） | C 選用（預設照舊套用） |
|---|---|---|---|
| 做法 | Client World 綁一個世代；較新世代的訊息不寫進它，計數並通知；產品換 World 或就地跟隨（Q2） | 伺服器換 World 後，對既有連線先只送一則「換了」（新的 `Kind`），等 Client 帶世代的 resync 才開始送 | 加 `NetWorldOptions` 的開關，預設照現在套用 |
| wire | 不動 | 新 `Kind`、`Resync` 要帶「我要的世代」、伺服器帳本多一個「暫停」狀態；協議版本＋1 | 不動 |
| 代價 | 換世代時，伺服器對舊 Client World 多送一次整份（被丟，計數）；點名規模約幾十 KB，一次換段一次 | 省掉那一次整份；和 net 通道卡的協議 6→7 撞版本、改同一段送方；估時＋約 12 h | 預設仍是錯的（F2）；作者不知道要開 |
| 別家 | lightyear 接收端；Source signon | Unity 兩端；replicon 送端 | 無 |

推薦 A：缺口是「寫錯地方」，接收端一處就能關；B 省的是一次整份的頻寬，不是正確性，代價是動 wire 和撞通道卡。C 讓錯的行為當預設（「機制不保守」）。

### Q2 要不要做「就地跟隨」（不換 Client World，跟著伺服器到新世代）

| | A 做（推薦） | B 不做 |
|---|---|---|
| 做法 | 產品在收到 `ServerWorldReplaced` 後要求跟隨：net 在下一次 `ApplyReplication` 開頭清掉這個 World 從舊世代收到的實體（生成的；`Placed` 的照現在換世代時的做法重新接）、清接收進度、取新 epoch、送 `Resync`，之後綁新世代 | 綁定之後只能換 Client World；Engine 測試裡「Client 留著 World」的案例改成換 World |
| 別家 | lightyear 拿掉再加回 receiver；Unity 拿掉再加回 InGame；都允許留在同一個 World | 無 |
| 代價 | 第一批＋約 7 h；回滾策略的 World 不支援（回滾的歷史以舊世代的 tick 為準，要 rollback Module 的重設，列待開卡），在那種 World 要求跟隨回傳錯誤 | 現在「留著 World」這條路（雖然是錯的）被收走，作者只剩換 World |

推薦 A：今天產品可以留著 World（雖然結果錯），補機制時把正確的版本給出來，不收走一條路（AGENTS §1-10、`engine-not-rigid-for-authors`）。

### Q3 遊戲怎麼知道下一段（第二批）

閘門之後，舊 Client World 看不到新 World 的 `MatchInfo`（F8 的來源沒了）；「換了」由 `ServerWorldReplaced` 說，但「換到哪」要另外知道。

| | A Match 在舊 World 先說（推薦） | B 先照同一段重建，再走「內容不合」 | C Client 自己從遠征算 |
|---|---|---|---|
| 做法 | `due` 時，舊 Match World 發一則伺服器訊息「下一段是 arena／team rules／stage」；確認它交給連線之後才 `ReplaceWorld`。Client 記下它，收到 `ServerWorldReplaced` 時照它換 | 收到 `ServerWorldReplaced` 就照現在這一段重建；新 World 的 `MatchInfo` 一到，既有的「Match 玩另一張已安裝的圖」分支（`LeaveOnEnd` `ClientWorld.cpp:2999-3009`）再重建一次 | Client 用房間的遠征與自己這一段，照 `LegAfter` 算下一段；算錯由 B 的分支補 |
| 新的遊戲網路訊息 | 一則（`MatchInfo` 拿掉 `legsPlayed`，codec 10→11） | 無（codec 10→11） | 無（codec 10→11） |
| 代價 | 「訊息先交出、再換 World」的先後要守（`EndLeg` 在每幀的 `Update` 跑，`NetOutbox` 只在跑了固定步的那一幀取出，B2）；Q3＝A 的測試守這一點 | 每次換段讀兩次圖（先讀舊的、再讀新的），loading 變長 | 由位址直連的 Match（沒有房間）不知道遠征 → 退回 B |
| 別家 | Unity RPC、Unreal ClientTravel、Source changelevel 都是舊世界先說去哪 | 無 | 無 |

推薦 A：去哪由 Match 明說，不推斷；三家都這樣。

---

## 5. 第一批：Engine（net）的設計（Q1＝A、Q2＝A 時）

### 5.1 綁定世代

- 每個 Client World 綁一個伺服器世代（`NetReplicaState::generation` 改成這個意思）。**綁定來自連線，不來自訊息**：連線記下「接受時的世代」與「這條連線上看過的最新世代」（在 `ClientSession` 或 `NetService`，實作時照現有欄位定）；Client World 拿到連線的那一刻綁到其中較新的一個。這修掉 F5（舊 epoch 的訊息不再決定新 World 的世代）。
- 訊息的世代：
  - 等於綁定的 → 照現在處理（含換世代之後才到的、同世代的晚到訊息：跨通道時會發生，見第 7 節）。
  - 比它舊 → `StaleGeneration`（照現在）。
  - **比它新 → 不寫進這個 World**，計新的 `ReplicaDrop::NewerGeneration`（名字實作時照 `ReplicaDrop` 的寫法定），連線的「看過的最新世代」前推；這個 World 第一次看到這個世代時，`replacedGenerations` 記一筆（`ServerWorldReplaced` 照舊在同一幀的 `PreUpdate` 發）。接收進度**不清**：這個 World 仍是舊世代的鏡像。
- epoch 照現在判（`epoch < state.epoch` → `StaleEpoch`）；世代較新的通知不看 epoch（伺服器換了 World 是事實）。
- 先後：同一則訊息先判世代、再判 epoch；兩者都只丟、不改這個 World 的狀態（除了通知與計數）。

### 5.2 上行

- 輸入、Client 訊息、確認、`DiffReset`（#499 起）、`Resync` 都帶**綁定的世代**（`UplinkOf` 改）。舊 Client World 在伺服器換 World 之後送的東西，伺服器照現在的判定丟（`StaleGeneration`，計在 Peer）。F6 的「舊 World 的輸入進了新世代的伺服器 World」因此不再發生。
- 新 Client World 綁的是連線看過的最新世代，所以 F6 後半（新 World 第一則訊息之前的上行帶舊世代、被丟）也一起修掉。

### 5.3 換 Client World（照現在）

- 新 World 照 F4 取新 epoch、送 `Resync`；綁定照 5.1。舊 World 留在佇列裡的訊息：舊 epoch 的照現在丟。

### 5.4 就地跟隨（Q2＝A）

- 入口：產品對這個 Client World 要求跟隨到它看過的最新世代（入口的形狀——函式或訊息——實作時照 net 現有的產品入口定，例：`LocalInput<T>(world)`）。沒有較新的世代時不做事。
- 下一次 `ApplyReplication` 開頭、Pop 任何訊息之前：
  1. despawn 這個 World 從舊世代收到的實體（`SpawnWithId` 生成、還在的；不靠 id 範圍推斷）。`Placed` 的照現在換世代時的做法（`receiving`、`hiddenPlaced` 清掉，新世代重新接）。
  2. 清接收進度（現在 `Current()` `:1842-1856` 清的那些；#499／#510 加的差分狀態；net 通道卡 C11 的保留訊息計數照它的定義）。
  3. 取新 epoch（`NetService::BeginClientWorld()` 的計數；epoch 的意思從「第幾個 Client World」擴成「第幾次開始接收」，`net.zh-Hant.md` 的定義一起改），綁到連線看過的最新世代，送 `Resync`。
- 為什麼要新 epoch：伺服器處理 `Resync` 之前送出的新世代訊息帶舊 epoch，新 epoch 讓它們被丟（計數），不會在整份重送之前寫進來。
- 回滾策略的 World：要求跟隨回傳錯誤（`Result`；「回滾 World 的就地跟隨」列待開卡）。

### 5.5 不變式（加進 `net.zh-Hant.md` 的 Design Invariants，草稿）

1. 一個 Client World 同一時間只鏡像一個伺服器世代；較新世代的任何訊息不寫進它。
2. Client World 的世代綁定來自連線，不來自訊息；上行帶綁定的世代。
3. 換世代只有兩條路：換 Client World，或就地跟隨；兩條都以新 epoch 的 `Resync` 開始接收。

### 5.6 文件要改的地方

- `net.zh-Hant.md` 第 8 節「World 世代與 resync」（`:260-265`）與「範圍的限界」（`:274` 那一條拿掉，改寫成閘門）；`ServerWorldReplaced` 的說明（`Replication.hpp:469-476` 的註解）；`ReplicaDrop` 的計數表。

---

## 6. 第二批：遊戲（`object_fps_pvp`）換掉 `legsPlayed`（Q3＝A 時）

- Match：`due` 時發伺服器訊息（暫名 `LegMovesOn{arenaId, teamRulesId, stageId}`；net 通道卡先合併時登記在「撤離與比賽流程」那條通道）。`MoveOnToNextLeg` 只在它已交給連線之後才 `ReplaceWorld`（怎麼確認「已交出」實作時定：優先用 net 的公開計數；沒有就讓 `due` 只在跑了固定步的幀成立）。
- Client：Sim World 記下 `LegMovesOn`；收到 `ServerWorldReplaced` 時，`movedTo`＝記下的那一段。沒有記下（Match 因為別的原因換 World）→ 照現在這一段重建，交給既有的「內容不合」分支（Q3＝B 的路當後備）。`NoteLegMove` 拿掉或改寫；`LeaveOnEnd` 的換段分支不變（`GameAgainOn`）。
- 拿掉 `legsPlayed`：`MatchInfo`（`Components.hpp:408`）、codec 版本 10 → 11（`PvpWorld.cpp:343/349`）、`ExpeditionProgress::legsPlayed`、`WorldOptions::legsPlayed`（`PvpWorld.hpp:320/367`）、`:2425/2455/2498`。`ExpeditionProgress` 仍要知道第幾段的話照 `leg` 欄位（實作時確認 `legsPlayed` 有沒有別的讀者）。
- 測試的換段輔助（`LegSwitchTests.cpp:240-247` 的 `ToldLeg`、`ClientTests.cpp:8526-8533`）改讀 `ServerWorldReplaced`＋`LegMovesOn`（或測試自己知道的 Match 那一段）。
- 文件：`game-flow-declaration.zh-Hant.md:119`、`:294`；`gateway-client-handoff.zh-Hant.md:67`；`safehouse-phase2-declaration.zh-Hant.md` 偏離表第 7 項與純淨 Code Review 第 2 項的「暫行」註記改成「已換掉（本卡）」。
- 突變：`pvp-legs-client-ignores-leg`、`pvp-legs-leg-unsaid`（find 在 `legsPlayed` 上）改寫成新的讀法（見第 9 節）。

---

## 7. 和其他 net 卡的相依與先後

### 7.1 各卡改的地方（`engine/modules/net/src/Replication.cpp`）

| 卡 | 改到的區段 | 和本卡重疊 |
|---|---|---|
| #499 同步差分（draft，`local_2a57d7a5`） | `Current()` 的換世代分支加清差分狀態（#510 diff `@@ -1853`）；`ApplyReplication` 加「讀不完不確認」、`DiffReset` 送出；`ReadClient`；`ReplicateOut` | **直接重疊**：本卡把換世代分支搬到就地跟隨（5.4 第 2 步），差分狀態要一起清。`DiffReset` 帶的世代改成綁定的（5.2） |
| #510 寫入偵測（疊在 #499 上，`local_39bc50d4`） | 同上（含 #499 全部）＋Kernel | 同上 |
| net 通道登記（已核准、未動工，`local_f05e7d2e`） | `ApplyReplication` 拆成每條通道各自 Pop；`Current()` 換世代清 `heldMessages` 時計數（C11）；伺服器端「比帳本新的 epoch 先保留」（C10）；協議 6→7 | **重疊**：本卡的判定都在 `Current()`，通道卡多出的每條 Pop 迴圈都呼叫它，所以閘門本身不受拆通道影響。C11 的「換世代清保留訊息」在本卡之後變成「就地跟隨時清」（5.4 第 2 步）。**拆通道後，舊世代的伺服器訊息可能比新世代的結構晚到**：現在的 `Current()` 會把它當舊世代丟掉；本卡的綁定世代讓舊 World 照樣收它（第二批 Q3＝A 的 `LegMovesOn` 就靠這一點） |
| #517 離場過場（`local_3cde16a7`） | `SyncClock`（`:2287-2336`）、`Connection` | 不重疊 |

### 7.2 先後的提案（主會話判）

- **本卡在 #499、#510 之後**（brief 已定）。
- **和 net 通道卡**：兩張都等 #499、#510，不能同時改（同一個函式）。
  - **提案：通道卡先、本卡後**。理由：(1) 通道卡的宣告已核准，C11 是照「換世代在同一個 World 裡清」寫的，本卡後到時把它搬進就地跟隨，不必回頭改已核准的宣告；(2) 通道卡動 wire 與協議版本，本卡不動，後到的一方改起來較少；(3) 第二批的 `LegMovesOn` 要登記在通道卡的產品通道上。
  - 代價：`legsPlayed` 換掉的時間往後推一張 50 h 的卡。若主會話以「本週收掉 `legsPlayed`」優先，反過來也可以：本卡先，通道卡動工時把 C11 改成「就地跟隨時計數」（一行的定義變更，要在通道卡的核准頁註記），第二批的 `LegMovesOn` 先放在現有的 0 號通道、通道卡再搬。
- **一個 PR、兩批**（`fewer-prs`）：第一批讓 F8 的來源消失，遊戲的換段在第一批的 commit 上會壞（第 8 節列出會紅的案例），第二批補上；PR 只在最後的 head 跑 L1、只以最後的 head 合併。各批 dev_log 各自一份、和該批同一個 commit。

---

## 8. 測試與改判定的檢證

### 8.1 Engine（`tests/common/net/`，新檔 `WorldGenerationTests.cpp`；S0 先寫、在現在的程式上先失敗）

- **G1 舊 World 不收新世代**：伺服器換 World、Client 不換。判定：Client World 裡沒有新世代的實體與 Resource 值（`SpawnRejected` 不增加）；`NewerGeneration` 有計數；`ServerWorldReplaced{2}` 只發一次。（現在的程式：新世代寫進來 → 先失敗。）
- **G2 新 World 的綁定不從舊 epoch 的訊息來**：Client 換 World 的那一幀，佇列裡留著舊 epoch 的訊息。判定：新 World 綁的是連線看過的最新世代，不發多餘的 `ServerWorldReplaced`。（F5 → 先失敗。）
- **G3 上行帶綁定的世代**：伺服器換 World 後，舊 Client World 的輸入不進新世代的伺服器 World（Peer 的 `StaleGeneration` 增加、新 World 的輸入緩衝沒有它）；新 Client World 第一幀寫的 Client 訊息被伺服器收下。（F6 → 先失敗。）
- **G4 就地跟隨**：判定：跟隨後 Client 和伺服器的新世代相等（`StateOf`）；舊世代收到的實體都不在；`Placed` 照新世代接；`SpawnRejected` 不增加。
- **G5 跟隨那一幀的先後**：產品在第 k 幀要求，第 k+1 幀 `ApplyReplication` 開頭生效；第 k+1 幀之後才到的舊 epoch 新世代訊息計 `StaleEpoch`、不寫。確定性：同樣的輸入、同樣的 MemoryLink 設定跑兩次，計數與結果逐位相同。
- **G6 綁定世代的晚到訊息**：舊 World 看到新世代之後，才到的綁定世代的伺服器訊息照樣交給遊戲（用 MemoryLink 讓值與可靠訊息延遲不同做出來）。
- **G7 回滾 World 要求跟隨**：回傳錯誤，World 不變。

### 8.2 遊戲（第二批）

- 換段：`[pvp-legs-client-*]` 照舊過（同一條連線、`entry` 還在、沒有說明文字）；新增「Client 跟隨時讀圖一次」（不先讀舊的）、「`LegMovesOn` 在 `ReplaceWorld` 之前交出」。
- `[pvp-leg-rejected]`（印的）在閘門之後應是 0：改成 `CHECK`（收緊）。

### 8.3 改判定的檢證（會改的既有斷言或其輸入）

| 改了什麼 | 為什麼 | 守的性質與誰繼續守 |
|---|---|---|
| `ReplicationTests.cpp:592`（S1）：伺服器換 World 後 Client 改成就地跟隨（Q2＝B：換 World），丟包改成作用在跟隨後的整份重送 | 閘門之後舊 World 不收新世代，原輸入下那則值根本不會到 | **守的性質**：值等它要的結構套用後才寫（S1）。**緩的面**：無（判定不變，只換輸入）。**緊的面**：無。接手：本案自己 |
| `ReplicationTests.cpp:702`（R2 a 後半）：伺服器再換一次之後 Client 跟隨 | 同上；「Client 不換、確認照算」這個情境在閘門之後不存在 | **守的性質**：之後的伺服器 World 的帳本從連線的 epoch 開始（R2）。跟隨會送新 epoch 的 `Resync`，帳本照它前進；「伺服器處理 resync 之前的確認」由 G5 守 |
| `LegSwitchTests.cpp:240-247` `ToldLeg`、`ClientTests.cpp:8526-8533`（測試輔助，不是斷言）：改讀 `ServerWorldReplaced`＋`LegMovesOn` | F8 的來源消失 | 斷言不變 |
| `LegSwitchTests.cpp:396` `[pvp-leg-rejected]`：`MESSAGE` → `CHECK == 0` | 閘門之後不該再有拒絕 | 收緊 |
| `pvp-legs-client-ignores-leg`、`pvp-legs-leg-unsaid` 兩個突變的 find 改寫（`legsPlayed` 拿掉） | 被突變的程式拿掉了 | 同樣的性質（Client 不跟、Match 不說）由新的 find 守，見第 9 節 |

第一批的 commit 上預期會紅（第二批轉綠）：`LegSwitchTests` 的四個換段案、`ClientTests` 的 `client: legs:` 各案（讀不到新 `MatchInfo`）。實作時若有上表以外的既有判定要改 → 停（第 10 節）。

---

## 9. 突變（D184 範圍 A）

第一批（`docs/architecture/target/v2/scripts/net_mutations.json`，前綴 `wg-`，約 8 件）：

| id（暫） | 改壞什麼 | 誰殺 |
|---|---|---|
| `wg-newer-applied` | 較新世代照樣寫進 | G1 |
| `wg-newer-unnoticed` | 較新世代不記 `replacedGenerations` | G1 |
| `wg-newer-uncounted` | 不計 `NewerGeneration` | G1 |
| `wg-bind-from-message` | 綁定改回從第一則訊息來 | G2 |
| `wg-uplink-newest` | 上行改回「看過的最新」 | G3 |
| `wg-follow-keeps-received` | 跟隨時不 despawn 收到的實體 | G4 |
| `wg-follow-same-epoch` | 跟隨時不換 epoch | G5 |
| `wg-bound-late-dropped` | 看過較新世代後，綁定世代的訊息也丟 | G6 |

第二批（`games/object_fps_pvp/docs/mutations.json`）：`pvp-legs-client-ignores-replaced`（收到通知不換；恢復這個舊名字的意思）、`pvp-legs-unannounced`（Match 不發 `LegMovesOn`）、`pvp-legs-replace-before-announce`（先換 World 再發）。拿掉 `pvp-legs-client-ignores-leg`、`pvp-legs-leg-unsaid`（find 消失）。

每批跑相關突變；合併前在 Linux 主機背景完整重跑一次（`docker --context gyo-linux`，seed 4 CPU／8 GiB，開前確認 `--filter name=seed` 沒有別的 seed、主機 CPU 合計 ≤16）。

---

## 10. 模型、檔位、估時、停止

上段：第一批碰 Design Invariants（5.5）、net 公開介面（綁定與跟隨的入口、`ReplicaDrop`）；第二批碰遊戲的網路訊息與 codec。小模型不用在實作與審查上。

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high | 上段；網路時序（主會話 brief） |
| 設計審查 | Opus／high | 批次表〈每批的設計審查〉 |
| 純淨 Code Review | `pure-code-reviewer`，Fable／high | Engine 機制級（`pure-review-fable-only-for-mechanism`） |
| 敵對式檢查（宣告） | Opus／high，只給宣告與使用者原話 | 脈絡分離（navigator） |
| xhigh | 不用；若設計審查認為換世代那一幀的先後要 xhigh 的敵對檢查，先問主會話 | brief |

| 步 | 內容 | 估時 |
|---|---|---|
| S0 | fetch＋merge `gyo2`（含 #499、#510，若主會話定通道卡先則含它）；寫 G1、G2、G3 並在現在的程式上確認失敗（留輸出） | 3 h |
| S1 | 5.1～5.3：綁定、較新世代不寫、計數、通知、上行 | 4 h |
| S2 | 5.4 就地跟隨（收到的實體集合、清進度、新 epoch、Resync、回滾 World 的錯誤）＋G4～G7 | 7 h |
| S3 | 改 8.3 的 Engine 案例；`net.zh-Hant.md`；第一批突變；dev_log | 4 h |
| S4 | 第一批的設計審查與純淨 Code Review、處理 | 4 h |
| S5 | 第二批：`LegMovesOn`、交出後才換、Client 改讀、拿掉 `legsPlayed`、測試輔助、文件、突變、dev_log | 8 h |
| S6 | 第二批的設計審查與純淨 Code Review、處理 | 3 h |
| S7 | L1 三平台；本機跑 network 標籤的測試；核心 PvP `compare.py` 逐位元組；Linux 完整突變重跑；合併前核准頁 | 4 h |
| | **合計** | **37 h** |

Q1＝B 加約 12 h；Q2＝B 減約 6 h（G4、G5、G7 與跟隨拿掉，S1 不變）；Q3＝B 減約 3 h、Q3＝C 減約 2 h。

**停止門檻＝估時 × 1.5**（上表：56 h）；單一問題超過 2 h 停下回報。另外停下回報的情況：
- 主會話還沒通知 #499、#510 已合併；或主會話還沒定和通道卡的先後。
- G1、G2、G3 在現在的程式上**沒有**失敗（前提錯了）。
- 就地跟隨要改 rollback Module 或 Kernel 才做得出來。
- 第 8.3 節以外的既有判定要改。
- 核心 PvP 的 `compare.py` 有任何一個位元組不同（閘門只在換世代時起作用，核心 PvP 的腳本不換世代，預期逐位元組相同）。
- 別的卡也升了 `kNetProtocolVersion`、改了 `Replication.cpp` 的 `Current()`、`UplinkOf` 或 `Kind`（本卡不升協議版本；若通道卡先合併，以它的版本為準）。

---

## 11. 要使用者決定的事

- **Q1 閘門放哪一端**：A 接收端〔推薦〕／B 兩端（Unity 型，動 wire）／C 選用、預設照舊。理由與代價見第 4 節。
- **Q2 就地跟隨**：A 做（回滾 World 回傳錯誤、列待開卡）〔推薦〕／B 不做（只能換 Client World）。
- **Q3 遊戲怎麼知道下一段**：A Match 在舊 World 先說〔推薦〕／B 先照同一段重建再走內容不合／C Client 自己從遠征算。

其餘自己判了（綁定來自連線、上行帶綁定的世代、世代判在 epoch 之前、收到的實體不加標記元件、不做 `Persistent`、跟隨取新 epoch、一個 PR 兩批）；要推翻請在核准時指出。和通道卡的先後由主會話判（第 7.2 節）。

---

## 12. 〈後續小事〉裡等這張卡的列

| 列 | 判 |
|---|---|
| **換掉 `legsPlayed`**（`rebuild-batch-plan.zh-Hant.md` 〈後續小事〉） | **本卡做**（第二批） |
| **net 結構更新帶全部複製元件**（「下次動 net 複製的卡先查是否有意」） | **本卡不做**：本卡只改接收端，那一列是送方的內容。查了：`net.zh-Hant.md:243`「結構有變的實體，它的全部複製元件的值併進這一則」是寫明的設計，沒寫理由；要不要改留給下一張動送方的卡（通道卡改送方的路，不改內容） |

---

## 13. 待開卡清單

| 項目 | 觸發條件 |
|---|---|
| 回滾策略的 World 就地跟隨（rollback 的歷史要以新世代重設；Q2＝A 時） | `v8-arch-gyo2-world-generation-gate` 合併後，主會話判開不開；或下一次動 `engine/modules/rollback/` 的 Inbox 的卡 |
| 兩端閘門（伺服器換 World 後先不送，等 Client resync；省一次整份；Q1＝A 時） | 下一次動 `engine/modules/net/src/Replication.cpp` 的 `ReplicateOut` 帳本狀態、或升 `kNetProtocolVersion` 的卡，開卡時判要不要併入 |

---

## 14. 未查、未確認

- Unreal、Source 的做法只有文件，沒有讀源碼（本機沒有 Unreal；`source-sdk-2013-files` 沒有相關檔）。
- 第二批「訊息已交給連線」的確認方式：net 現在有沒有產品看得到的公開計數，實作時查；沒有時改讓 `due` 只在跑了固定步的幀成立，兩者都不行就停下回報。
- `legsPlayed` 在遊戲裡有沒有換段以外的讀者（例：log、結算）：`git grep` 全 repo（`docs/` 以外）只在 `games/object_fps_pvp` 與 `tests/object_fps_pvp`；遊戲內的讀者逐處確認留到第二批。
- 就地跟隨時 `Placed` 實體的「重新接」：照現在 `Current()` 清 `receiving`、`hiddenPlaced` 的做法推的，沒有跑過。
- 估時沒有把 #499、#510、通道卡合併後的衝突解決算進去（S0 的 3 h 只含 merge 與先失敗的測試）。
