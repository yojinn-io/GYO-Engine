<!-- batch: old-architecture-target-v2 -->
# 事前宣告：World 世代的閘門，與換掉 `legsPlayed`（`v8-arch-gyo2-world-generation-gate`）

2026-12-16 新建（修訂 1：敵對式檢查的意見）。**2026-12-18 修訂 2（World 轉換協議）在 [`world-generation-gate-declaration-r2.zh-Hant.md`](world-generation-gate-declaration-r2.zh-Hant.md)，取代本文的 5.3～5.6 的一部分、第 6 節、第 9 節的第二批與第 10 節（細目見修訂 2 開頭）。**Owner：net Module（GYO2 主會話開出的「任務卡」World 世代閘門）。**狀態：動工前已核准（2026-12-16，見下）；先不動工，等 #499、#510、net 通道卡都合併進 `gyo2`、主會話通知後，fetch＋merge 動工（第 7 節）。** 作者 Opus 5.5／high。上段：net 的公開介面、Client 接收端與伺服器送方的行為、協議版本（第一批）；遊戲的網路訊息與 `MatchInfo` codec（第二批）。

- 開卡：HANDOFF `v8-arch-gyo2-1210-469-world-generation-a2`（#469 Q1＝A2；使用者 2026-12-10 原話「這個照建議就好。」）；使用者 2026-12-16「開計劃中的卡」（`-1216-planned-cards-in-scope`）。
- **動工前核准**（HANDOFF `v8-arch-gyo2-1216-approve-wave1`；使用者 2026-12-16 原話「照建議，都核准」）：Q1＝B′（兩端、不加 `Kind`）；Q2＝B（就地跟隨不做，完整版列待開卡）；Q3＝A（Match 在舊 World 先宣告）。先後由主會話照第 7.2 節的提案定：net 通道卡先、本卡後。動工時的模型／檔位：實作、設計審查 Opus／high；純淨 Code Review Fable／high（協議級，Engine 機制）。
- 〈後續小事〉「換掉 `legsPlayed`」那一列由本卡接走，做成第二批，不另開卡（主會話 brief）。
- 讀的程式：`gyo2` `01d5cc51d`。沒特別寫的行號都是它的。#499 讀的是它的延續分支 `claude/gyo2-sync-diff-eb`（`ebe528ce2`，已含 #510；PR #499 的 head 仍是 `claude/gyo2-sync-diff-51bbdc` `fd4d2518c`）；net 通道卡讀 `claude/gyo2-net-channels-b64fac` `b771d49f5`；#517 讀 `claude/mystifying-elbakyan-b19e45`。
- **不參考 master**（`gyo2-no-master-algorithms-data`）：沒有引用 master 的網路算法、常數、數據。
- 本機很忙：宣告階段只讀碼與寫文件，沒有建置、沒有跑測試。

**修訂紀錄**
- 初版（`b6772b898`）。
- 修訂 1（同日，送出前）：敵對式檢查（Opus／high 子代理，只給本宣告與使用者原話；可讀源碼與參考實作）。blocker 3、should 5、nit 6；我抽查了其中的程式事實（`Replication.cpp:1047-1056` 未確認的值每 tick 重送、`PvpWorld.cpp:2470-2474` Client World 帶回滾策略、`-eb` 分支含 #510 且 `Current()` 形狀相同、突變 id、`[pvp-leg-rejected]` 的行號），都屬實。**全部採納**：
  - B1：「綁定來自連線」會讓比伺服器先換的 Client World 綁在舊世代、永遠收不到（R2 a 前半）→ 綁定改成「第一則帶本 World epoch 的訊息」；未綁定時上行用連線知道的最新世代；未綁定的 World 在連線知道更新的世代時重送 `Resync`（5.1、5.3）。
  - B2：第二批的 Client 依賴「`LegMovesOn` 先於通知」，丟包與拆通道時不成立 → 兩者都到才換、順序不拘；Match 對換段前一刻才連上的 Peer 補送，全部交出後才換（第 6 節）。
  - B3：Q1＝A 的頻寬代價寫錯（不是一次整份，而是舊 World 載入下一段的整段期間每 tick 重送未確認的值）；漏了不加 `Kind` 的兩端做法 → 加 B′（伺服器暫停到該接收者以新世代 `Resync`，通知從封包標頭），改推薦 B′（第 4、5 節）。
  - S1：就地跟隨對唯一的產品沒有用（Client World 是回滾 World），且 `Placed` 的還原有洞 → Q2 改推薦不做，完整版列待開卡。S2：G3 後半依賴通道卡 C10 → 改寫。S3：8.3 補 S1 案的 tick 0 性質、6 個受影響的既有突變。S4：停止條件和自己的設計衝突 → 改。S5：讀 `-eb`；更正通道卡的相依寫法。
  - nit：`[pvp-leg-rejected]` 的四處行號、差分狀態清除的出處、通知只記比已通知的更新的世代、「通知不看 epoch」寫進不變式、Q3 加過渡 World 選項、S0 估時算通道卡的衝突。
  - 估時 37 h → 44 h。

---

## 0. 用遊戲講（只是例子，不是理由）

安全屋遠征有兩段。兩個玩家在安全屋的門前按 E，Match 在兩幀之間把「安全屋」這個 World 換成「訓練場」這個 World（世代 1 → 2）。

- **現在**：Client 還在安全屋的 World 裡播過場。訓練場的結構更新（整份生成）一到，Client 就把它寫進安全屋的 World：同號的實體被 `SpawnWithId` 拒絕，不同號的混進來；訓練場的 `MatchInfo` 也寫進來。遊戲為了分辨「這個 `MatchInfo` 是新 World 說的」，自己加了 `legsPlayed` 計數。
- **本卡做完**（Q1＝B′、Q3＝A）：Match 在安全屋的 World 裡先說「下一段是訓練場」，再換 World。換了之後，伺服器先不對任何 Client 送訓練場的東西；Client 從封包標頭知道「伺服器換了」（`ServerWorldReplaced{2}`），安全屋的 Client World 什麼都不收。遊戲兩件事都知道了，就在同一條連線上換成訓練場的 Client World；新 World 帶世代 2 的 `Resync`，伺服器才開始送整份。`legsPlayed` 拿掉。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 缺口在 Engine，不是遊戲專屬；Engine 補接收端的閘門或過濾，補完後換掉 `legsPlayed` | 使用者 2026-12-10（`-1210-469-world-generation-a2`） | 本卡的範圍；第二批 |
| Engine 只提供機制，規則由作者選；既定值便利、不束縛作者 | AGENTS §1-1、§1-10 | 換不換 World 由產品選；就地跟隨要不要做（Q2） |
| 機制就是壓力；建機制這一輪不選保守的；有缺口的機制不先進主線 | 使用者 2026-12-01、2026-11-15、2026-12-13 | Q1 不推薦「選用、預設照舊」；Q2 不推薦有洞的就地跟隨 |
| ECS 相關機制以 Bevy（含 replicon、lightyear）為主參考 | 使用者 2026-11-23 | 第 3 節；B′ 是 replicon `Disabled` 的形狀 |
| 連線屬於 Product，換 World 時連線可以留著；epoch＝第幾個 Client World 減一，Client 永不從訊息拿 | net 宣告 D-3、D-5、D-8；審查 B1、窄複查 R2 | 綁定與 `Resync` 的規則（5.1、5.3） |
| 世代是伺服器的 World 編號：每則複製訊息的信封帶它；封包標頭帶送出當下的世代 | net 宣告 D-5（`net.zh-Hant.md:260-265`）；`NetService.cpp:140` | 訊息照信封判（5.2）；「伺服器換了」照標頭知道（5.4） |
| 不參考 master 的網路算法、常數、數據 | 使用者 2026-11-20 | 全篇 |

---

## 2. 現況（`01d5cc51d`）

- **F1 世代的判定只有一個地方**：`Current()`（`engine/modules/net/src/Replication.cpp:1829-1861`）。比 `state.generation` 舊 → `StaleGeneration` 丟（`:1838-1841`）；比它新 → `replacedGenerations` 記一筆、**把同一個 Client World 的接收進度全部清掉，繼續套用**（`:1842-1856`）；之後才判 epoch（`:1857-1860`）。可靠通道（`:1914-1946`）與值通道（`:1948-1975`）都呼叫它。
- **F2 套用到舊 World**：結構、值、伺服器訊息、Resource 都照新世代寫進同一個 World。`net.zh-Hant.md:274` 把它寫成限界：「換 World 之間 Client 仍套用新世代的訊息到舊 World；產品沒換 World 時，同號的實體會被 `SpawnWithId` 拒絕（計數）」。
- **F3 通知**：`NotifyReplica`（`:2071-2076`，`PreUpdate`）把 `replacedGenerations` 發成 `ServerWorldReplaced{generation}`（`Replication.hpp:471-476`）。第一個世代不通知。
- **F4 新 Client World**：`NetModule.cpp:323-344` 給每個 Client World 一個新 epoch（`BeginClientWorld() - 1`）；第一幀 `ReceiveNet` 判「連線是為更早的 World 開的」就 `resyncPending`（`NetModule.cpp:63-70`），`ApplyReplication` 送 `Resync`（`Replication.cpp:1901-1909`，信封帶 `state.generation.value_or(0)`）。伺服器收到就清帳本、記下 epoch、整份重送（`:235-250`，`Resync` 不看世代）。
- **F5 新 Client World 的世代從訊息來，而且在判 epoch 之前**：`NetReplicaState::generation` 一開始是空的（`Replication.hpp:370`），第一則訊息決定它（`:1842-1845`）。上一個 World 留在佇列裡、epoch 已過時的訊息也會決定它。
- **F6 上行的世代**：輸入、Client 訊息、確認、`Resync` 帶 `UplinkOf` 的世代＝「看過的最新世代，沒有就用接受時的」（`:2206-2217`）。舊 Client World 一看到新世代，它的輸入就帶新世代送出，伺服器的新 World 照收（`ReceiveInputs` `:2114`、`ReceiveClientMessages` `:2176` 只比「是不是現在的世代」）。
- **F7 伺服器換 World 後的送法**：`ReceiveNet` 替已連上的連線重建 Peer、帳本從空開始、epoch 照連線的（`NetModule.cpp:89-99`），`ReplicateOut` 下一個 tick 起送整份。值只在 Client 確認後才前推（`Replication.cpp:1047-1056` 比 `confirmedStamp`），所以 Client 不確認時，每個 tick 都把全部的值再送一次。
- **F8 封包標頭的世代**：`PacketHeader::worldGeneration`（`PacketHeader.hpp:49-50`）是送出那一刻 `NetService` 的世代（`NetService.cpp:140`），重送的舊可靠訊息也蓋上新的戳；Client 存在 `Connection::RemoteStamp()`（`Connection.hpp:178`、`Connection.cpp:318`）。不能拿來判一則訊息屬於哪個世代；但它說的「伺服器現在是第幾代」是事實。HANDOFF 說的「封包已帶世代」指的是這個。
- **F9 遊戲怎麼用**：`object_fps_pvp` 不讀 `ServerWorldReplaced`。Sim World 的 `NoteLegMove`（`games/object_fps_pvp/src/client/ClientWorld.cpp:1913-1921`）讀**漏進舊 World 的新 `MatchInfo`**，`legsPlayed` 和第一次看到的不同就記下 `movedTo`（arena、team rules、stage 都取自新 `MatchInfo`）；Frame World 的 `LeaveOnEnd`（`:2985-2998`）照它換畫面。`legsPlayed`：`Components.hpp:408`，codec `PvpWorld.cpp:343/349`，`:2425/2455/2498`，`PvpWorld.hpp:320/367`。Client World 帶 `StateRollbackStrategy`（`PvpWorld.cpp:2470-2474`）。
- **F10 依賴 F2 的測試**：Engine：`ReplicationTests.cpp:592`（S1：伺服器換 World、Client 留著 World）、`:702`（R2 a：前半 Client 緊接伺服器換 World，後半伺服器再換、Client 不換）。遊戲：`LegSwitchTests.cpp:240-247` 的 `ToldLeg`、`ClientTests.cpp:8526-8533` 的 `afterOtherFrame`（都讀舊 World 裡的新 `MatchInfo` 決定換到哪）；`[pvp-leg-rejected]`（`LegSwitchTests.cpp:390`、`:409`、`:420`、`:443`）印的就是 F2 的拒絕數。

---

## 3. 別家怎麼隔開新舊世界（本機源碼；Unreal、Source 只有文件）

| 家 | 做法 | 出處 | 和本卡的關係 |
|---|---|---|---|
| **bevy_replicon**（主參考） | 伺服器端暫停：在伺服器的 `ConnectedClient` 實體上插 `Disabled`，複製暫停；拿掉後下一個複製 tick 補上新實體、元件與最新值，despawn 與移除延到恢復時送；訊息不替暫停的 Client 排隊（作者用來等 Client 讀圖） | `src/lib.rs:566-578`；`src/server.rs:1280`（延後的 despawn）。Client 收到的實體帶 `Remote`（`src/client.rs:1216`、`:570`），斷線時 `reset` 清掉接收狀態（`:220-240`） | B′ 的伺服器那一半照它。偏離：暫停由「換 World」自動開始、由 Client 的新世代 `Resync` 結束，不是作者手動插拔 |
| **lightyear**（主參考） | 接收端的開關：連線實體上的 `ReplicationReceiver`。拿掉它＝「結束這個接收者現在的複製 epoch」，並把收到的實體 despawn，標了 `Persistent` 的留著；沒有它就不從 transport 讀複製通道 | `crates/replication/replication/src/receive.rs:26-29`、`:31-43`；`client.rs:151-164`、`:184-221` | 接收端那一半（5.2）；就地跟隨（Q2）的完整版照它 |
| **Unity Netcode for Entities**（對照） | 兩端閘門：連線上的 `NetworkStreamInGame`。伺服器只對有它的連線送快照（`GhostSendSystem.cs:479`、`:653-655`）；Client 沒有它就不處理快照（`GhostReceiveSystem.cs:1510-1514`），連線查詢含它（`:219-220`），拿掉時清 ghost，但排除 prespawn（`:223-225`、`:1474-1508`）。預設連上就加，可關掉改由遊戲以 RPC 協調後手動加（`NetcodeConfig.cs:166-173`、`NetworkStreamConnectionComponent.cs:82-91`）。RPC 不受它影響 | 本機 `com.unity.netcode` | B′ 的整體形狀；「換關資訊走 RPC、不走快照」對應 Q3＝A |
| **Unreal Seamless Travel**（文件，未讀源碼） | 伺服器先叫 Client 旅行（URL 帶地圖），經過渡地圖，舊世界的 actor 不帶進新世界 | 官方文件（HANDOFF 的 side chat 查過） | Q3＝A；過渡地圖對應 Q3＝D |
| **Source（文件，未讀源碼）** | `changelevel`：伺服器先告訴 Client 換關與地圖名，Client 的 signon 狀態退回 `SIGNONSTATE_CHANGELEVEL`，重新走 signon | Valve 文件（HANDOFF 的 side chat 查過）；本機 `source-sdk-2013-files` 只有 6 個與本題無關的檔 | Q3＝A；重新 signon 對應新世代的 `Resync` |
| 小型實作 | 遞增 epoch，舊 epoch 的訊息丟掉 | HANDOFF 記的，未指名、未讀源碼 | GYO 的 epoch 已經是這個 |

**共同點**：沒有一家把新世界的複製套到舊世界；伺服器端停（replicon、Unity）、接收端停（lightyear、Unity Client 端、Source），去哪由舊世界或遊戲自己的訊息說（Unity RPC、Unreal ClientTravel、Source changelevel）。沒有一家讓遊戲在複製資料裡自加計數。

**和主參考的偏離與膠水**：

| 偏離 | 為什麼 | 膠水 |
|---|---|---|
| 暫停自動開始（伺服器換 World 時）、由 Client 的新世代 `Resync` 結束；replicon 由作者插拔 `Disabled` | GYO 有世代與 `Resync`（replicon 沒有）：換 World 這件事本身就是「這個 Client 還沒準備好收新世界」；讓作者手動插拔會讓每個產品都寫同一段 | `PeerLedger` 一個暫停旗標；`ReadClient` 的 `Resync` 分支多一個判斷 |
| 暫停期間伺服器訊息丟掉並計數（同 replicon「不排隊」） | 暫停的 Peer 還沒有新世代的結構，等結構的訊息交不出去；排隊要定上限 | 一個計數 |
| 不加 `Remote` 標記元件 | 本卡不做就地跟隨（Q2＝B），不需要知道哪些是收到的；加元件會讓 Client 與伺服器的元件集合不同（測試以 `StateOf` 比兩端） | 無 |

---

## 4. 選項比較

### Q1 閘門放哪一端

| | A 只在接收端 | B′ 兩端，不加 `Kind`（推薦） | C 選用（預設照舊套用） |
|---|---|---|---|
| 做法 | Client World 綁一個世代；較新世代的訊息不寫進它，計數並通知 | A 的接收端＋伺服器換 World 後，對既有連線的新帳本先暫停（不送複製、伺服器訊息丟並計數），收到帶**現在世代**的 `Resync` 才開始送。Client 從封包標頭的世代知道「伺服器換了」 | 加 `NetWorldOptions` 的開關，預設照現在套用 |
| wire | 格式不動；協議版本不動 | 格式不動（`Resync` 的信封本來就帶世代，F4）；語意變了（Client 不 resync 就收不到），協議版本＋1 | 不動 |
| 代價 | 舊 Client World 載入下一段的整段期間，伺服器每 tick 對它重送全部的值（F7，舊 World 不確認）；換段時間可由 `measure: legs: the replacement time by arena`（`LegSwitchTests.cpp:610`）量 | 伺服器多一個帳本狀態；換 World 後第一則新世代的複製晚一個來回（等 `Resync`）；和通道卡的協議版本要排先後（第 7 節） | 預設仍是錯的（F2）；作者不知道要開 |
| 別家 | lightyear 接收端 | replicon `Disabled`、Unity `NetworkStreamInGame` | 無 |

初版的 B（加新 `Kind` 送「換了」）被 B′ 取代：通知用封包標頭就夠，不必加訊息種類。

推薦 B′：A 的每 tick 重送是閘門自己帶來的成本（F2 的時候舊 World 會確認），B′ 讓它不發生，形狀是主參考 replicon 的；接收端仍保留 A 的判定，當「新世代不寫進舊 World」這條不變式的唯一執行點（伺服器端是省頻寬，不是正確性）。C 讓錯的行為當預設（「機制不保守」）。

### Q2 要不要做「就地跟隨」（不換 Client World，跟著伺服器到新世代）

| | A 完整版 | A′ 部分版 | B 不做（推薦） |
|---|---|---|---|
| 做法 | 清掉從舊世代收到的實體、還原舊世代裡被 `Replace`／刪掉的 `Placed`、回滾 World 的歷史以新世代重設、新 epoch、`Resync` | 非回滾 World 才能用；清收到的實體、新 epoch、`Resync`；`Placed` 照現在換世代時的做法 | 綁定之後只能換 Client World；Engine 測試裡「Client 留著 World」的案例改成換 World |
| 有洞的地方 | 無（要動 rollback Module 與 `Placed` 的還原機制，Unity 的 prespawn 也另有一套） | 舊世代被 `Replace` 的 `Placed`（`:1513`、`:1607-1613`）跟隨後新世代 `Attach` 會 `MissingTarget`；伺服器刪掉的 `Placed`（`NetPlacedRecord::gone`）回不來；用 `OnTargetDespawn::Despawn` 指向收到的實體的本地實體被連帶刪掉 | 無洞；收走的是今天「留著 World、結果錯」的那條路 |
| 使用者 | 本卡沒有：唯一的產品 `object_fps_pvp` 的 Client World 是回滾 World（F9），且它換 World | 同左 | — |
| 估時 | ＋約 20 h，跨 rollback Module | ＋約 7 h | 0 |

推薦 B：A′ 是有洞的機制（照 2026-12-13 的教訓，有缺口的機制不先進主線）；A 是跨 rollback 與 `Placed` 的另一個機制，列待開卡（第 13 節），不在本卡做。lightyear、Unity 都允許留在同一個 World，所以完整版是該有的機制，只是不在這裡做半套。

### Q3 遊戲怎麼知道下一段（第二批）

閘門之後，舊 Client World 看不到新 World 的 `MatchInfo`（F9 的來源沒了）；「換了」由 `ServerWorldReplaced` 說，但「換到哪」要另外知道。

| | A Match 在舊 World 先說（推薦） | B 先照同一段重建，再走「內容不合」 | C Client 自己從遠征算 | D 過渡 World |
|---|---|---|---|---|
| 做法 | `due` 時舊 Match World 發伺服器訊息「下一段是 arena／team rules／stage」給每個 Peer；那時才連上的 Peer 補送；全部交給連線之後才 `ReplaceWorld`。Client 兩者（宣告與通知）都到才換，順序不拘 | 收到通知就照現在這一段重建；新 World 的 `MatchInfo` 一到，既有的「Match 玩另一張已安裝的圖」分支（`ClientWorld.cpp:2999-3009`）再重建一次 | Client 用房間的遠征與自己這一段，照 `LegAfter` 算；算錯由 B 的分支補 | 收到通知就換成不讀圖的過渡 World（同樣的登記），等新 `MatchInfo` 再建正式的 |
| 新的遊戲網路訊息 | 一則（`MatchInfo` 拿掉 `legsPlayed`，codec 10→11） | 無 | 無 | 無 |
| 代價 | 「全部交出才換」要 Match 記下送給了誰（伺服器訊息有 `recipient`，`Replication.hpp:151`） | 每次換段讀兩次圖、收兩次整份 | 位址直連的 Match（沒有房間）退回 B | 遊戲要多一種 World；收兩次整份（過渡與正式），不讀兩次圖 |
| 別家 | Unity RPC、Unreal ClientTravel、Source changelevel | 無 | 無 | Unreal 的過渡地圖 |

推薦 A：去哪由 Match 明說，不推斷；三家都這樣。

---

## 5. 第一批：Engine（net）的設計（Q1＝B′、Q2＝B 時）

### 5.1 綁定世代（接收端）

- 每個 Client World 綁一個伺服器世代（`NetReplicaState::generation` 改成這個意思）。**綁定取「第一則帶本 World epoch 的訊息」的世代**：伺服器只在處理過本 epoch 的 `Resync` 之後（或新連線的帳本從請求的 epoch 開始時）用這個 epoch 送，所以那則訊息的世代必定是伺服器那時的世代。帶其他 epoch 的訊息照現在丟（`StaleEpoch`），**不參與綁定**（修 F5）。
  - **〔實作時修訂，2026-12-17，S4 設計審查 B1〕**綁定的訊息還要**不舊於連線知道的最新世代**；未綁定時比它舊的記 `StaleGeneration`、不綁定。原文沒考慮「那個伺服器 World 已經換掉、而這個 World 已要了新的」：舊 World 已發的可靠訊息在換 World 後重送、封包標頭變成新世代時，會把它綁在已不存在的世代（G9、G9b）。主會話 2026-12-17 判為本卡缺陷、在核准範圍內修（HANDOFF `-1217-527-stop-four` 之後的 S4 回覆）。
- 連線記下「知道的最新世代」＝max(接受時的世代、收過的訊息信封的世代、封包標頭的世代)（放在 `ClientSession`，實作時照現有欄位定）。

### 5.2 已綁定的 World 怎麼判訊息

- 世代等於綁定的 → 照現在處理（含伺服器換了之後才到的同世代晚到訊息；拆通道後會發生，第 7 節）。
- 比它舊 → `StaleGeneration`（照現在）。
- **比它新 → 不寫進這個 World**，計新的 `ReplicaDrop::NewerGeneration`（名字照 `ReplicaDrop` 的寫法，實作時定）。接收進度不清：這個 World 仍是舊世代的鏡像。B′ 之下伺服器不對它送新世代，這條只在競態時觸發（例：舊 World 的 `Resync` 在伺服器換 World 之後才被處理）。
- 判的先後：先世代、再 epoch；兩者都只丟、不改這個 World 的狀態。

### 5.3 上行與 `Resync`

- 已綁定：輸入、Client 訊息、確認、`DiffReset`（#499 起）都帶**綁定的世代**（`UplinkOf` 改）。舊 Client World 在伺服器換 World 之後送的東西，伺服器照現在的判定丟（`StaleGeneration`，計在 Peer）；F6 的「舊 World 的輸入進了新世代」不再發生。
- 未綁定：帶連線知道的最新世代。
- `Resync`（換了 Client World 的第一幀，照 F4）帶連線知道的最新世代。**未綁定的 World 在連線知道的最新世代比它上次 `Resync` 帶的新時，再送一次**（同 epoch）。這處理兩種競態：Client 比伺服器先換（R2 a 前半：新 World 的第一個 `Resync` 帶舊世代，伺服器不解除暫停，Client 從標頭得知新世代後再送）；伺服器在處理 `Resync` 前又換了一次。
  - **〔實作時修訂，2026-12-17，S4【2】〕**`Resync` 不只換了 Client World 時送：**每個 Client World，包括連線的第一個，都送一次**（`resyncPending` 拿掉）。原文的「第一個 World 以接受時的世代當它要的」在第一則 `Accepted` 遺失、伺服器在那之前換了 World 時，讓伺服器一直不送（G10）。使用者 2026-12-17 選 A（HANDOFF `v8-arch-gyo2-1217-527-q2-explicit-resync`）。
  - **〔實作時修訂，2026-12-17，S4【3】〕**「未綁定：帶連線知道的最新世代」作廢：**未綁定的 World 除了 `Resync` 什麼都不送**。Client 訊息留在 `NetReplicaState::waitingClientMessages`，綁定的那一幀（`ApplyReplication` 的最後）照寫的順序用綁定的世代送；輸入不送（伺服器照 G-6 計那些 tick 沒有輸入，RC-NT31）。未綁定時帶的世代不一定是之後綁定的那個：伺服器在綁定前又換了 World 時，30 則只收到 25 則（G11，Rc1）。留著還是丟掉由本卡在設計審查定：選留著，理由是丟掉會讓作者在「連上到綁定」之間寫的訊息消失，作者看不到何時綁定（只有計數）；留著的在 World 換掉時連同它消失（RC-NT30）。使用者 2026-12-17「照建議」選 B（HANDOFF `v8-arch-gyo2-1217-527-q3-no-send-unbound`）。

### 5.4 通知

- 已綁定的 World，連線知道的最新世代比綁定的新、也比這個 World 已通知過的新 → `replacedGenerations` 記一筆，`ServerWorldReplaced` 照舊在 `PreUpdate` 發。只記比已通知的更新的（值通道無序時不會記成 {3, 2}）。
- 通知不看 epoch（伺服器換了 World 是事實）。B′ 之下新世代的訊息不送來，通知主要靠封包標頭：伺服器換 World 後，給這個 Client 的 ack、keepalive、重送都蓋新世代的戳（F8）。
- 未綁定的 World 不通知（它會綁到伺服器現在的世代）。

### 5.5 伺服器（B′）

- 伺服器換 World 時（`ReceiveNet` 替已連上的連線重建 Peer，`NetModule.cpp:89-99`），新帳本標成暫停。暫停中：`ReplicateOut` 不送結構、值、Resource；送給這個 Peer 的伺服器訊息丟掉並計數（`PeerLedger` 新計數）。換 World 之後才連上的連線不暫停（它的 World 為現在的世代而開）。
- `ReadClient` 收到 `Resync`：照現在清帳本、記 epoch（`:235-250`）；**信封的世代等於現在的世代才解除暫停**。舊世代的 `Resync` 只清帳本、記 epoch，仍暫停。
- **〔實作時修訂，2026-12-17，S4【2】〕**「換 World 之後才連上的連線不暫停（它的 World 為現在的世代而開）」作廢：**新連線的 Peer 也等被要求了才送**。`ServerHost` 記的世代改成「最後一次 `Resync` 要的」（`std::optional`，沒有＝還沒要過），代表「還沒有」的 0 與 `ReceiveNet` 的補寫拿掉。還沒要過的 Peer：伺服器訊息留在 `PeerLedger::heldUntilAsked`，要了現在的世代就在要求被讀到之後的第一個新 tick 先送出，保住既有的 R1（`ScenarioTests.cpp`，「一個連線在沒有固定步的幀連上，收得到它連上以後寫的每一則」）；要的是別的世代時計進 `serverMessagesWithheld`（G12）。別家對照：bevy_replicon 對還沒授權的 Client 不送、丟掉並記 log（`src/shared/message/server_message/message_buffer.rs:74-107`），作者在 `Add<AuthorizedClient>` 時才送初始的（`example_backend/examples/tic_tac_toe.rs:360`）；本卡留著，是因為 GYO 的 `PeerConnected` 在要求之前就發，作者看不到「什麼時候要了」。使用者 2026-12-17 選 A（HANDOFF `v8-arch-gyo2-1217-527-q2-explicit-resync`）。
- 輸入與 Client 訊息照現在的判定（世代、epoch），不看暫停。
- `kNetProtocolVersion`＋1（`Handshake.hpp:34`；通道卡先合併時以它的版本為準再＋1）。

### 5.6 不變式（加進 `net.zh-Hant.md` 的 Design Invariants，草稿）

1. 一個 Client World 同一時間只鏡像一個伺服器世代；較新世代的任何訊息不寫進它。
2. Client World 的世代綁定只來自帶本 World epoch 的訊息；上行帶綁定的世代（未綁定時帶連線知道的最新世代）。〔2026-12-17 修訂：未綁定時除了 `Resync` 什麼都不送，S4【3】，net 頁 NT-13 第 2 條〕
3. 「伺服器換了 World」的通知只看世代，不看 epoch；同一個世代只通知一次。
4. 伺服器換 World 後，既有連線要以現在世代的 `Resync` 開始接收；之前不送複製。〔2026-12-17 修訂：每個 Peer（新連線的也一樣）都要以現在世代的 `Resync` 開始接收，S4【2】，net 頁 NT-13 第 4 條〕

### 5.7 文件要改的地方

- `net.zh-Hant.md` 第 8 節「World 世代與 resync」（`:260-265`）、「範圍的限界」（`:274` 那一條拿掉，改寫成閘門與暫停）、計數表；`Replication.hpp:469-476` 的 `ServerWorldReplaced` 註解（「換不換由產品決定」改成「留著舊 World 就收不到新世代」）。

---

## 6. 第二批：遊戲（`object_fps_pvp`）換掉 `legsPlayed`（Q3＝A 時）

- **Match**：`due` 時，舊 Match World 對每個 Peer 發伺服器訊息（暫名 `LegMovesOn{arenaId, teamRulesId, stageId}`；通道卡先合併時登記在「撤離與比賽流程」那條通道）。Match 記下送給了哪些 Peer；之後才連上的 Peer 用 `recipient` 補送（同一幀新連上的 Peer 不帶當幀的訊息，`net.zh-Hant.md:244`）。`MoveOnToNextLeg` 只在「現在每個 Peer 都已交出」之後才 `ReplaceWorld`。怎麼確認「交出」：先找 net 的公開計數（`NetOutbox::sentTick` 之類）；沒有就讓 `due` 只在跑了固定步的幀成立（`EndLeg` 現在在每幀的 `Update` 跑，`PvpWorld.cpp:2319`）。兩者都不行就停下回報。
- **規則（遊戲層）**：Match 每次換 World 之前都先宣告下一個是什麼。現在 Match 只因換段換 World；之後有別的原因時，照同一條規則宣告。
- **Client**：Sim World 記下 `LegMovesOn` 與 `ServerWorldReplaced`，**兩者都到了**才記 `movedTo`（順序不拘；同一幀到也一樣，因為兩者都留在 `SimLegs`，讀的 System 在 `Update`）。沒有宣告的通知不換（照上面的規則不會發生；斷線另有路）。`NoteLegMove` 改寫；`LeaveOnEnd` 的換段分支不變（`GameAgainOn`）。
- **拿掉 `legsPlayed`**：`MatchInfo`（`Components.hpp:408`）、codec 版本 10 → 11（`PvpWorld.cpp:343/349`）、`ExpeditionProgress::legsPlayed`、`WorldOptions::legsPlayed`（`PvpWorld.hpp:320/367`）、`:2425/2455/2498`。`git grep` 全 repo（`docs/` 以外）只在 `games/object_fps_pvp` 與 `tests/object_fps_pvp`；遊戲內的讀者逐處確認。
- **測試的換段輔助**（`LegSwitchTests.cpp:240-247` `ToldLeg`、`ClientTests.cpp:8526-8533`）改讀 `ServerWorldReplaced`＋`LegMovesOn`。
- **文件**：`game-flow-declaration.zh-Hant.md:119`、`:294`；`gateway-client-handoff.zh-Hant.md:67`；`safehouse-phase2-declaration.zh-Hant.md` 偏離表第 7 項與純淨 Code Review 第 2 項的「暫行」改成「已換掉（本卡）」。

---

## 7. 和其他 net 卡的相依與先後

### 7.1 各卡改的地方（`engine/modules/net/src/Replication.cpp`）

| 卡 | 改到的區段 | 和本卡重疊 |
|---|---|---|
| #499 同步差分（PR head `51bbdc`；延續 `-eb` `ebe528ce2`，含 #510） | `Current()` 的換世代分支加清差分狀態（#499 自己的 diff）；`ApplyReplication` 加「讀不完不確認」、`DiffReset` 送出；`ReadClient`；`ReplicateOut`；新 `Kind`（`DiffReset`） | **重疊**：本卡拿掉「換世代在同一個 World 裡清」（5.2：不清），差分狀態跟著不清；`DiffReset` 帶的世代改成綁定的（5.3）；`ReadClient` 的 `Resync` 分支加解除暫停（5.5），差分的游標照它清 |
| #510 寫入偵測（疊在 #499 上） | 同上＋Kernel | 同上 |
| net 通道登記（已核准、未動工，`local_f05e7d2e`） | `ApplyReplication` 拆成每條通道各自 Pop；`Current()` 換世代清 `heldMessages` 時計數（C11）；伺服器端「比帳本新的 epoch 先保留」（C10）；協議 6→7 | **重疊**：本卡的接收判定都在 `Current()`，每條 Pop 迴圈都呼叫它，閘門本身不受拆通道影響。C11 的「換世代清保留訊息」在本卡之後不再發生（已綁定的 World 不清；換 World 時整個 World 換掉）→ C11 要改寫或拿掉。拆通道後舊世代的伺服器訊息可能比新世代的封包晚到：本卡的綁定讓舊 World 照樣收它（第二批的 `LegMovesOn` 靠這一點）。協議版本兩張都升 |
| #517 離場過場（`local_3cde16a7`） | `SyncClock`（`:2287-2336`）、`Connection` | 不重疊 |

### 7.2 先後的提案（主會話判）

- **本卡在 #499（含 #510）之後**（brief 已定）。通道卡的實作基礎（#499 先或通道卡先）由主會話定（`-1213-approve-net-channels`、通道宣告 `:287`）；本卡不能和通道卡同時改（同一個函式、都升協議版本）。
- **提案：通道卡先、本卡後**。理由：(1) 通道卡的宣告已核准；C11 由本卡後到時改寫，不必回頭改已核准的宣告；(2) 第二批的 `LegMovesOn` 要登記在通道卡的產品通道上；(3) 通道卡的 C10（新 epoch 的 Client 訊息先保留）讓本卡的 G3 後半可以照原樣判。
- 代價：`legsPlayed` 換掉的時間往後推一張 50 h 的卡。若主會話以「本週收掉 `legsPlayed`」優先，反過來也可以：本卡先，通道卡動工時把 C11 改成「拿掉」（要在通道卡的核准頁註記），`LegMovesOn` 先放在現有的 0 號通道、通道卡再搬；G3 後半改判「`Resync` 處理之後的 Client 訊息」。
- **一個 PR、兩批**（`fewer-prs`）：第一批讓 F9 的來源消失，遊戲的換段在第一批的 commit 上會壞（8.3 列出），第二批補上；L1 只在最後的 head 跑、以最後的 head 合併。各批 dev_log 各自一份、和該批同一個 commit。

---

## 8. 測試與改判定的檢證

### 8.1 Engine（`tests/common/net/`，新檔 `WorldGenerationTests.cpp`；S0 先寫、在現在的程式上先失敗）

- **G1 舊 World 不收新世代**：伺服器換 World、Client 不換。判定：Client World 裡沒有新世代的實體與 Resource 值（`SpawnRejected` 不增加）；`ServerWorldReplaced{2}` 只發一次；伺服器對它的帳本暫停、值與結構的送出計數不增加（B′）。（現在：寫進來、每 tick 送 → 先失敗。）
- **G1b 接收端判定單獨成立**：用測試直接送一則較新世代、帶本 epoch 的結構（照 `ReplicationTests.cpp:671` 的手寫信封做法），判定不寫、計 `NewerGeneration`。（先失敗。）
- **G2 綁定不從舊 epoch 的訊息來**：Client 換 World 的那一幀，佇列裡留著舊 epoch 的訊息。判定：新 World 不從它綁定、不發多餘的通知。（F5 → 先失敗。）
- **G2b Client 比伺服器先換（R2 a 前半的情境，MemoryLink 延遲 3 步）**：判定：新 World 最後綁到新世代、和伺服器相等；`Resync` 送了兩次（第二次帶新世代）。
- **G3 上行帶綁定的世代**：伺服器換 World 後，舊 Client World 的輸入不進新世代的伺服器 World（Peer 的 `StaleGeneration` 增加、新 World 的輸入緩衝沒有它）；新 Client World 在 `Resync` 處理之後寫的 Client 訊息被收下。（通道卡先合併時改判「第一幀寫的」，靠 C10。）
- **G4 暫停期間的伺服器訊息**：伺服器新 World 在 Client `Resync` 之前發給它的訊息丟掉並計數；之後的照常到。
- **G5 換世代那一幀的先後**：伺服器第 n 幀後換 World；判定 Client 第一個新世代的值在它的新世代 `Resync` 被處理之後才到；同樣的輸入、同樣的 MemoryLink 設定跑兩次，計數與結果逐位相同。
- **G6 綁定世代的晚到訊息**：舊 World 得知新世代之後才到的綁定世代伺服器訊息照樣交給遊戲（MemoryLink 讓值與可靠訊息延遲不同）。
- **G7 連續換兩次**：伺服器在 Client 的 `Resync` 處理前又換一次。判定：Client 最後綁到最新的世代、和伺服器相等；通知 {2, 3} 各一次、順序遞增。

### 8.2 遊戲（第二批）

- 換段：`[pvp-legs-client-*]` 照舊過（同一條連線、`entry` 還在、沒有說明文字）。新增：「Client 跟隨時讀圖一次」；「`LegMovesOn` 在 `ReplaceWorld` 之前交出，含換段前一刻才連上的 Peer」；「通知先到、`LegMovesOn` 丟包重送後才到，Client 仍跟上」；「值先到」。
- `[pvp-leg-rejected]` 四處（`:390`、`:409`、`:420`、`:443`）`MESSAGE` → `CHECK == 0`（收緊）。

### 8.3 改判定的檢證（會改的既有斷言、輸入或突變）

| 改了什麼 | 為什麼 | 守的性質與誰繼續守 |
|---|---|---|
| `ReplicationTests.cpp:592`（S1）：伺服器換 World 後 Client 也換 World；丟包作用在新 World 的整份 | 閘門之後舊 World 不收新世代，原輸入下那則值根本不會到 | **守的性質**：值等它要的結構套用後才寫（S1）。**緩的面**：原案走到「tick 0 的結構」（wire 上的 +1 編碼）；改了之後整份的結構 tick 是 N≥1，tick 0 不再走到。**誰補**：加一案，新連線在伺服器 World 的第一幀連上（結構 tick 0），丟掉那則結構、值先到 |
| `ReplicationTests.cpp:702`（R2 a）前半：輸入不變，判定不變 | 前半由 5.3 的「未綁定時再送 `Resync`」接住（G2b 守同一情境） | 守的性質不變；預期要多一個來回，若 40 幀不夠 → 停下回報，不改幀數 |
| `ReplicationTests.cpp:702`（R2 a）後半：伺服器再換一次之後 Client 也換 World | 「Client 不換、確認照算」這個情境在閘門之後不存在 | **守的性質**：之後的伺服器 World 的帳本從連線的 epoch 開始（R2）。**緩的面**：伺服器處理 `Resync` 之前的確認不再測（那時舊 World 不收、不確認）。**誰補**：G5 |
| `LegSwitchTests.cpp:240-247` `ToldLeg`、`ClientTests.cpp:8526-8533`（測試輔助，不是斷言） | F9 的來源消失 | 斷言不變 |
| `[pvp-leg-rejected]` 四處：`MESSAGE` → `CHECK == 0` | 閘門之後不該再有拒絕 | 收緊 |
| 突變 `nt-generation-unchecked`、`nt-epoch-taken-from-message`、`nt-first-message-epoch-unchecked`（find 在 `Current()` 裡，會消失或改寫） | `Current()` 的換世代分支改寫 | 同樣的性質（舊世代丟、epoch 不從訊息拿、第一則訊息也判 epoch）由改寫後的 find 守；殺手照舊或換成 G1、G2 |
| 突變 `nt-structure-none-as-applied`、`nt-new-ledger-epoch-zero`、`nt-resync-epoch-not-kept`（殺手是 S1 或 R2 a 案） | 殺手的輸入改了 | 重跑；殺不掉 → 停下回報，不改突變 |
| 突變 `pvp-legs-client-ignores-leg`、`pvp-legs-leg-unsaid`（find 在 `legsPlayed` 上） | 被突變的程式拿掉了 | 由第 9 節的新突變守同樣的性質（Client 不跟、Match 不說） |

第一批的 commit 上預期會紅（第二批轉綠）：`LegSwitchTests` 的換段案、`ClientTests` 的 `client: legs:` 各案。實作時若有上表以外的既有判定要改 → 停（第 10 節）。

---

## 9. 突變（D184 範圍 A）

第一批（`docs/architecture/target/v2/scripts/net_mutations.json`，前綴 `wg-`）：

| id（暫） | 改壞什麼 | 誰殺 |
|---|---|---|
| `wg-newer-applied` | 較新世代照樣寫進 | G1b |
| `wg-newer-uncounted` | 不計 `NewerGeneration` | G1b |
| `wg-notice-missing` | 標頭的新世代不記通知 | G1 |
| `wg-notice-repeated` | 同一世代通知兩次（不比已通知的） | G7 |
| `wg-bind-any-epoch` | 綁定不看 epoch | G2 |
| `wg-resync-not-retried` | 未綁定時不重送 `Resync` | G2b |
| `wg-uplink-newest` | 已綁定的上行改回「看過的最新」 | G3 |
| `wg-pause-skipped` | 伺服器換 World 後不暫停 | G1 |
| `wg-resync-any-generation` | 舊世代的 `Resync` 也解除暫停 | G7 |
| `wg-paused-message-sent` | 暫停時伺服器訊息照送 | G4 |
| `wg-bound-late-dropped` | 得知較新世代後，綁定世代的訊息也丟 | G6 |

第二批（`games/object_fps_pvp/docs/mutations.json`）：`pvp-legs-client-ignores-replaced`（收到通知不換）、`pvp-legs-unannounced`（Match 不發 `LegMovesOn`）、`pvp-legs-replace-before-announce`（先換 World 再發）、`pvp-legs-late-peer-unannounced`（新連上的 Peer 不補送）、`pvp-legs-moves-on-notice-alone`（只看通知就換）。拿掉 `pvp-legs-client-ignores-leg`、`pvp-legs-leg-unsaid`。

每批跑相關突變（新的、find 在改動範圍的、殺手被改的，含 8.3 的六個 `nt-`），只跑 net 與遊戲各自那一層；交突變佇列卡，合併不等結果。（動工時照主會話 2026-12-17 的突變原則改寫：原文的「合併前在 Linux 主機完整重跑一次」拿掉，HANDOFF `v8-arch-gyo2-1217-mutation-principle`。）

---

## 10. 模型、檔位、估時、停止

上段：第一批碰 Design Invariants（5.6）、net 公開介面與協議版本；第二批碰遊戲的網路訊息與 codec。小模型不用在實作與審查上。

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high | 上段；網路時序（主會話 brief） |
| 設計審查 | Opus／high | 批次表〈每批的設計審查〉 |
| 純淨 Code Review | `pure-code-reviewer`，Fable／high | Engine 機制級（`pure-review-fable-only-for-mechanism`） |
| 敵對式檢查（宣告） | Opus／high，只給宣告與使用者原話 | 脈絡分離（navigator）；修訂 1 已做 |
| xhigh | 不用；若設計審查認為換世代那一幀的先後要 xhigh 的敵對檢查，先問主會話 | brief |

| 步 | 內容 | 估時 |
|---|---|---|
| S0 | fetch＋merge `gyo2`（含 #499、#510；主會話定通道卡先時也含它，`ApplyReplication` 已拆成每通道 Pop）；寫 G1、G1b、G2、G3 並在現在的程式上確認失敗（留輸出） | 5 h |
| S1 | 5.1～5.4：綁定、較新世代不寫、計數、通知（含標頭）、上行、`Resync` 重送 | 6 h |
| S2 | 5.5 伺服器暫停、`Resync` 解除、暫停中訊息計數、協議版本＋G2b、G4～G7 | 6 h |
| S3 | 改 8.3 的 Engine 案例（含 tick 0 的新案）；`net.zh-Hant.md`；第一批突變與 6 個 `nt-` 重跑；dev_log | 5 h |
| S4 | 第一批的設計審查與純淨 Code Review、處理 | 4 h |
| S5 | 第二批：`LegMovesOn`、補送與「全部交出才換」、Client 兩者都到才換、拿掉 `legsPlayed`、測試輔助、文件、突變、dev_log | 10 h |
| S6 | 第二批的設計審查與純淨 Code Review、處理 | 4 h |
| S7 | L1 三平台；本機跑 network 標籤的測試；核心 PvP `compare.py`；相關突變交佇列卡；合併前核准頁 | 4 h |
| | **合計** | **44 h** |

Q1＝A 減約 5 h（S2 只剩接收端的 G 案）；Q2＝A′ 加約 7 h、A 加約 20 h；Q3＝B 減約 4 h、C 減約 3 h、D 加約 4 h。

**停止門檻＝估時 × 1.5**（上表：66 h）；單一問題超過 2 h 停下回報。另外停下回報的情況：
- 主會話還沒通知 #499（含 #510）已合併，或還沒定和通道卡的先後。
- G1、G1b、G2、G3 在現在的程式上**沒有**失敗（前提錯了）。
- 第 8.3 節以外的既有判定要改；或 8.3 列的突變重跑後殺不掉。
- 第二批「全部交出才換」做不出來（第 6 節）。
- 核心 PvP 的 `compare.py`：**第一批的 head** 上 `net` 行與 digest 有任何一個位元組不同（核心 PvP 的腳本不換世代；協議版本若出現在 `--report` 裡，只准它變）。**第二批**預期只差 protocol hash 與含 `MatchInfo` 的行，遮掉後其餘逐位元組相同；別的不同就停。
- 本卡和前置卡（#499、#510，及主會話定先做時的通道卡）以外的卡也改了 `Current()`、`UplinkOf`、`ReadClient` 的 `Resync` 分支或升了 `kNetProtocolVersion`。

---

## 11. 要使用者決定的事

- **Q1 閘門放哪一端**：A 只在接收端／**B′ 兩端、不加 `Kind`〔推薦〕**／C 選用、預設照舊。理由與代價見第 4 節。
- **Q2 就地跟隨**：A 完整版（＋20 h，跨 rollback）／A′ 部分版（有洞）／**B 不做、完整版列待開卡〔推薦〕**。
- **Q3 遊戲怎麼知道下一段**：**A Match 在舊 World 先說〔推薦〕**／B 先照同一段重建再走內容不合／C Client 自己從遠征算／D 過渡 World。

其餘自己判了（綁定取帶本 epoch 的第一則訊息、未綁定時重送 `Resync`、通知看標頭且不看 epoch、暫停中伺服器訊息丟並計數、協議版本＋1、Client「兩者都到才換」、一個 PR 兩批）；要推翻請在核准時指出。和通道卡的先後由主會話判（第 7.2 節）。

---

## 12. 〈後續小事〉裡等這張卡的列

| 列 | 判 |
|---|---|
| **換掉 `legsPlayed`**（`rebuild-batch-plan.zh-Hant.md` 〈後續小事〉） | **本卡做**（第二批） |
| **net 結構更新帶全部複製元件**（「下次動 net 複製的卡先查是否有意」） | **本卡不做**：那一列是送方「結構更新帶哪些值」；本卡在送方只加「暫停」，不改內容。查了：`net.zh-Hant.md:243`「結構有變的實體，它的全部複製元件的值併進這一則」是寫明的設計，沒寫理由；留給下一張改送方內容的卡 |

---

## 13. 待開卡清單

| 項目 | 觸發條件 |
|---|---|
| 就地跟隨的完整版（清收到的實體、還原 `Placed`、回滾 World 的歷史以新世代重設；照 lightyear `ReplicationReceiver`、Unity prespawn 的另一套；Q2＝B 時） | `v8-arch-gyo2-world-generation-gate` 合併後，主會話判開不開；或下一次動 `engine/modules/rollback/` 的 Inbox 的卡 |
| 通道卡的 C11 改寫或拿掉（本卡先合併時） | 通道卡（`v8-arch-gyo2-net-channels`）動工時；本卡先合併的話，主會話在通知通道卡動工的訊息裡帶這一條 |

---

## 14. 未查、未確認

- Unreal、Source 的做法只有文件，沒有讀源碼（本機沒有 Unreal；`source-sdk-2013-files` 沒有相關檔）。
- 伺服器換 World 後，給 Client 的封包多快出現（ack、keepalive）：照 `Connection::Collect`（`Connection.cpp:441-513`）推的「Client 每 tick 送輸入、伺服器欠 ack 就回」，沒有量。
- 第二批「已交給連線」的確認方式：net 有沒有產品看得到的公開計數，實作時查。
- 伺服器新 World 在 Client `Resync` 之前要送給它的訊息（B′ 之下會被丟）：`object_fps_pvp` 換段後的新 World 有沒有這種訊息（例：上繳的收據）沒有逐一查；上繳由 Client 重送到收據為止，預期不受影響，第二批確認。
- `Placed` 在 Client 換 World 的路上照現在的做法；B′ 沒有改它，沒有跑過。
- 估時沒有把 #499、#510、通道卡合併後的衝突解決全部算進去（S0 的 5 h 含 merge、拆通道後的改寫評估與先失敗的測試）。
