<!-- batch: 2026_12_17_gyo2_world_generation_gate -->
# 2026-12-17 World 世代的閘門（`v8-arch-gyo2-world-generation-gate`）

Owner：任務卡「World 世代閘門」（GYO2 主會話開）。分支 `claude/gyo2-world-generation-gate-ce2799`（開向 `gyo2`，PR #527）。作者 Opus 5.5／high。宣告：[world-generation-gate-declaration.zh-Hant.md](../architecture/target/v2/world-generation-gate-declaration.zh-Hant.md)（修訂 1）。

## 前提

1. 動工前核准：使用者 2026-12-16「照建議，都核准」（HANDOFF `v8-arch-gyo2-1216-approve-wave1`；Q1＝B′ 兩端、不加 `Kind`；Q2＝B 不做就地跟隨；Q3＝A Match 在舊 World 先宣告）。先後：net 通道卡先、本卡後（主會話照宣告第 7.2 節的提案定）。
2. 基礎：#510（含 #499，`8862974ee`）、#530 net 通道（`e9f223ef1`）合進 gyo2 後，主會話 2026-12-17 通知動工。merge `origin/gyo2`（`8203c3c1d`）＝`53d1f3d2b`，不 rebase。
3. 估時 44 h，停止門檻 66 h；單一問題超過 2 h 就停下回報。
4. 算力：Mac（Intel，`core` preset，`build/target/_build/core`）；L1 三平台由 CI 跑。
5. 突變照主會話 2026-12-17 的原則（HANDOFF `v8-arch-gyo2-1217-mutation-principle`）：只跑改動行上的、本批新加或改過的、殺它的測試本批被改過的；只跑 net 這一層；交突變佇列卡。宣告第 9 節末句與 S7 的「Linux 完整突變重跑」照這條改寫。

## S0 先失敗的測試

- 新檔 `tests/common/net/WorldGenerationTests.cpp`（`replication: G1`～`G7`，標籤 `[wg-*]`）。
- 在合併後原本的程式（`53d1f3d2b`）上跑：用到閘門新介面（`NewerGeneration`、`paused`、`resyncsSent`、`askedGeneration`、`serverMessagesPaused`）的那幾行拿掉後編譯（`s0-WorldGenerationTests-without-gate-api.cpp`）。宣告點名的 G1、G1b、G2、G3 都失敗；G4、G5、G7 也失敗；G2b、G6、G7-resync 剩下的斷言通過（它們的判定在拿掉的那幾行）。證據 `build/evidence/v8-arch-gyo2-world-generation-gate/s0-gate-tests-on-old-engine.txt`。

## 主會話轉來的兩題（2026-12-17，使用者「可以轉過去」）

實作不停；在對應的設計審查回答，結論寫進核准頁。

1. （S4）`Resync` 重送規則的競態是否列全：同一幀、同一次讀取可能的到達順序逐一列出，每種寫成先失敗的測試或寫明不會發生。至少涵蓋：標頭的新世代和舊世代的訊息擠在同一次讀取；重送的舊可靠訊息帶新戳（F8）；`Resync` 送出後世代又換一次。背景：DiffReset 缺陷（`-1217-diff-reset-q1-a2`）同類，用會被後到訊息改寫的狀態表達意圖。
2. （S6）「全部交出才換」是否在補 Engine 的缺口：查換 World 時（`ReceiveNet` 重建 Peer、帳本從空開始）舊 World 已發、未交給連線的伺服器訊息會不會丟；會丟的話，評估由 Engine 保證「換 World 前發的伺服器訊息先交給連線」（Source 的 changelevel 先送再換）。結論交主會話，不自己改 Engine（動到已核准範圍，由使用者定）。

## S1～S3 實作與既有案例（進行中）

- Engine：`Current()` 綁定世代（第一則自己 epoch 的訊息）、較新世代不寫並計 `NewerGeneration`；連線知道的最新世代＝max（接受時、封包標頭）；已綁定的 World 收到較新世代時推一次 `ServerWorldReplaced`；上行用綁定的世代（未綁定用最新）；未綁定的 World 在最新世代超過上次 `Resync` 帶的世代時再送；伺服器：連線記世代（`GenerationOf`／`SetGeneration`），新帳本世代不符就暫停，`Resync` 的世代等於伺服器的才解除，暫停中的伺服器訊息計 `serverMessagesPaused`；`kNetProtocolVersion` 7→8。
- G3 後半原本在最後一幀比，最後一則 Ping 還在路上（29／30）；改成停寫後再跑 10 幀才比。
- S1（8.3）：改成兩案。（a）兩端都換 World，新伺服器 World 對新 Client World 的整份結構丟一次；（b）tick 0：兩端都換 World，新伺服器 World 不走步，tick 0 的整份結構丟一次後才開始走。兩案都用三步延遲的連結，前提斷言是「結構套用前已收到值」。
  - 偏離宣告：(b) 不是「新連線」，是既有連線上的新 Client World。新連線還沒有 RTT 樣本，重送延遲接近 0，每幀都重送結構，和值擠在同一個資料包，值永遠不會先到（實測 `pendingValues` 一直是 0）。零延遲的連結也一樣（重送約一幀就到），所以兩案都加延遲。
  - 前提先寫成「值等過」（`pendingValues` 非空），突變下值直接寫入、前提先失敗，殺不到 expect；改成「結構套用前已收到值」。
- R2 a 後半（8.3）：伺服器第二次換之後 Client 也換。
- `nt-epoch-taken-from-message`（本卡改寫的）的殺手換成 B1 的「舊 epoch 的訊息丟並計數」與 G2（8.3 允許），expect 照改。

### 第一輪突變（本機，`s1-mutants.txt`、`s1-mutants-r2.txt`）

17 條（`wg-` 11、8.3 的 `nt-` 6）：15 killed。剩下兩條見下節。

### 8.3 以外（停下回報主會話）

- `DiffReplicationTests` T10（`[sd-generation]`）：伺服器換 World、Client 留著，閘門之後舊 World 收不到新世代，五個斷言失敗。突變 `sd-generation-keeps-base` 的 find 在拿掉的 `Current()` 重設區塊裡。
- `ChannelTests` C11（`[nch-c11-counted]`）：宣告 7.1 預見「改寫或拿掉」，但沒列進 8.3。突變 `nch-held-cleared-uncounted` 的 find 同樣已不存在。
- `nt-new-ledger-epoch-zero`：還是會被殺，但殺手從 R2 a 換成 R2 b（重連），expect 對不上。
- `nt-resync-epoch-not-kept`：存活。閘門之後，換 World 後每個新帳本都暫停到收到那個世代的 `Resync`，而 `Resync` 本身就寫 `ledger.epoch`；連線保存的 epoch 只剩一處看得到：未綁定的 Client World 在暫停期間送的 Client 訊息（保存時立刻收下；突變時進 C10 的 `early`，等第二次 `Resync`）。

### 主會話的裁定與處理（HANDOFF `-1217-527-stop-four`）

主會話判四項都在已核准範圍內（Q2＝B 已核准「Client 留著 World」的 Engine 案例改成換 World），判定的變更照樣寫進核准頁、合併前交使用者。

1. T10：A。伺服器換 World 後 Client 也換，判定不變；拿掉 `sd-generation-keeps-base`（舊 World 寫入新世代的值由 G1b、`wg-newer-applied` 守）。
2. C11：改寫、不拿掉。輸入不變，判定改成：保留中照舊保留（`[nch-c11-kept]`）、新 World 的訊息沒到（`[nch-c11-not-sent]`）、伺服器 `serverMessagesPaused > 0`（`[nch-c11-paused]`）、收到＝交出＋丟＋保留中（`[nch-c11-balance]`）。拿掉 `nch-held-cleared-uncounted`，C11 加進 `wg-paused-message-sent` 的 cases。Client World 保留中的伺服器訊息不再因伺服器換 World 清掉、Client World 換掉時一起消失不計數 → net 頁新增 RC-NT28（申請書原本誤引 RC-NT26，那是伺服器端 `early` 的）。
3. `nt-new-ledger-epoch-zero`：expect 改成 R2 b 的訊息，killed。
4. `nt-resync-epoch-not-kept`：A，加 G8 `[wg-g8]`。情境：新 Client World 的 resync（問世代 1）被第二個伺服器 World 讀到（暫停、epoch 存到連線），伺服器再換成第三個；Client 先聽到第三個，它的 Ping（世代 3、這個 epoch）和 resync 同一幀到，伺服器先讀 Ping。判 `NetInbox::early` 一直是空的。
   - 第一版只靠非對稱延遲（伺服器→Client 6 步、反向 0），Client 還是先聽到第二個（第三個 World 那一幀沒有要送的資料包），第二次 resync 直接寫了帳本的 epoch，突變存活。改成丟掉伺服器送出、標頭世代為 2 的資料包（Gate 加 `dropToClient`），突變 killed。
- `[wg-*`、S1、R2 a、C11、T10 等：net 全部 258/258、180013 個斷言通過（`s3-net-all.txt`）。
- 突變：本批選的 17 條全部 killed（`s1-mutants*.txt`、`s3-mutants*.txt`；另兩條因程式不存在拿掉）。
- 改判定的檢證：T10、C11 的申請書 `t10-c11-judgment-change.md`，交檢證者（Opus／high，實驗輸出 `verifier-*.txt`）。
  - T10 要修改：零延遲時舊 World 在路上的值根本沒到新 Client World，`[sd-generation]` 是空檢查（暫時突變 M3「拿掉 epoch 檢查」抓不到）→ 改用兩方向三步延遲的連結、加前提 `StaleEpoch > 0`。
  - C11 可採用、第 4 點要修：「沒送」只看 Client 收到的數，Client 的閘門先丟，伺服器照送（M1）抓不到 → C11、G4 加伺服器 `serverMessagesSent == 0` 與 Client `NewerGeneration` 不增；M1 收進目錄 `wg-paused-sends`，killed（`s3-mutants-r3.txt`）。
  - 修正後 net 全部 258/258、180018 個斷言（`s3-net-all.txt`）。
- 核准頁草稿：`world-generation-gate-merge-approval.zh-Hant.md`（第 3、4 節是這次的判定與突變）。

### 主會話第 2 題的初步讀碼（S6 正式回答前，待第二批以測試確認）

換 World 時，舊 World 已發的伺服器訊息會不會丟：
- **已交給連線的不丟**：`ReplicateOut`（排在 `last`）把 `NetOutbox` 取出、`Connection::Send` 成功的訊息留在連線的佇列裡；連線屬於 `NetService`（Product 的 Buffer，不隨 World 換掉），之後照常送達；閘門讓仍綁定舊世代的 Client World 照樣收下（G6）。
- **還在 `NetOutbox` 的會丟**：`ReplicateOut` 只在新 tick 的幀取出訊息（`Replication.cpp` 的 `newTick = box.sentTick != tick`）；沒走固定步的幀寫的訊息留在 `NetOutbox::messages` 等下一個 tick。這時換 World，訊息跟舊 World 一起消失、不計數。
- **連線拒送的會丟**（和換 World 無關）：`Connection::Send` 失敗只計 `reliableRejected`，不重送。
- **同一幀才連上的 Peer**：該幀不帶訊息，要等下一個 tick（`net.zh-Hant.md` R1）；換 World 若在那之前，也拿不到。
- 所以「換 World 之前發的伺服器訊息先交給連線」Engine 現在不保證；宣告第 6 節「全部交出才換」在遊戲端補的就是第二點（`NetOutbox::messages` 空了才換）。Engine 版的做法（換 World 前把 outbox 送出，像 Source 的 changelevel 先送再換）要動 Orchestration 的換 World 流程與 net 的送出點，超出本卡核准範圍，結論交主會話。

## S4 第一批的審查（`53d1f3d2b..739d7311f`）

- 設計審查（Opus／high）：blocker 1、should 2、nit 4；主會話第 1 題的到達順序表 19 種。證據 `review-*.txt`（Rb1、Rb2、Rc1 的暫時測試與暫時修法）。
- 純淨 Code Review（Fable／high）：高 1、中高 1、中 4、低 3。
- 兩邊一致的洞：未綁定、已要了較新世代的 Client World，被較舊世代、同 epoch 的訊息綁住（設計審查 B1＝純淨第 3 項；重送的舊可靠訊息帶新戳時最常見）。設計審查以 Rb1、Rb2 在 HEAD 上重現失敗。
- 純淨第 1 項：第一則 `Accepted` 丟失、重送前伺服器換 World，重送的 `Accepted` 帶新世代 → Client 不再送 resync、伺服器一直暫停（兩端對「接受時隱含要的世代」定義不同）。
- 設計審查 S1：未綁定時上行用「連線知道的最新世代」是猜的；伺服器在路上再換時 Client 訊息被丟、Client 不知道（Rc1：30 則收到 25 則）。
- 純淨第 2 項：暫停中的 Peer 一樣發 `PeerConnected`，解除時沒有事件；作者「連上就送初始資訊」會靜默丟掉。
- 會改已核准的宣告文字或 Engine 對外語意的四項交主會話定；其餘（偏差補寫、命名、測試輔助、`paused` 改衍生值、通知可能跳號的註明）本卡自己處理。

### S4 修正（一）：綁定加下限（B1）

- 先失敗：G9（新連線、第一個伺服器 World 的資料包全丟，換 World 後舊結構以新戳重送）、G9b（新 Client World 的 resync 由第一個 World 回應，回應丟失、換 World 後以新戳重送）。HEAD 上兩案都綁在世代 1（`s4-g9-before-fix.txt`）。
- 修正：`Current()` 收 `newest`；未綁定時比 `newest` 舊的訊息記 `StaleGeneration`、不綁定（已綁定時照舊比綁定的世代）。用 `newest` 不用 `askedGeneration`：`Resync` 被拒送、`asked` 還沒更新的那一幀也蓋到。
- net 全部 260/260、180279 個斷言（`s4-net-all.txt`）。突變：新增 `wg-bind-older-than-newest`（G9 殺）；`wg-bound-late-dropped` 的 find 照原意改寫；`Current()` 附近 6 條全部 killed（`s4-mutants*.txt`）。
- 條文：net 頁第 8 節閘門、NT-13 第 2 條加「不舊於連線知道的最新世代」；通知註明可能跳號；核准頁第 2 節 X-6～X-9。
- 【2】～【4】（`Accepted` 隱含世代、未綁定時的上行、`PeerConnected` 的時點）等主會話回覆；命名與 `paused` 改衍生值、測試輔助整理會被【2】【4】的改法影響，回覆後一起做。

### S4 主會話回覆與修正（二）

- 主會話：【1】同意、在核准範圍內修，核准頁寫明改了已核准的文字；自己處理的部分照做；【2】～【4】轉使用者，回覆前不動；第二批不依賴【2】～【4】的部分可先做。
- 宣告 5.1 加修訂註記；核准頁 X-6 寫明「改了已核准的宣告文字」。
- `PeerLedger::paused` 拿掉，`ReplicateOut` 每幀比 `ServerHost::GenerationOf` 與現在世代；resync 一律記它要的世代（舊行為：只在要現在世代時更新——兩者對「暫停與否」等價）。`serverMessagesPaused` → `serverMessagesWithheld`；多餘的 `if (newTick)` 拿掉（`outgoing` 只在新 tick 有內容）；`kReplicaDropCount` 由最後一個列舉值推出。
- 測試：`DropOf`、`FilterLink` 移進 `NetTestSupport.hpp`（4 份副本拿掉、`DropLink` 併入）；第二個 G7 改名 G7b；測試用 `Gate::Withholds()` 看衍生值。各檔的 `Clock`、`Slow()` 是本批之前的重複，列後續。
- net 全部 260/260、180406 個斷言（`s4-net-all-r2.txt`）。暫停相關 4 條突變的 find 照原意改寫，連 `nt-resync-epoch-not-kept` 5/5 killed（`s4-mutants-r3.txt`）。
- 核准頁第 5 節：審查處理表、主會話第 1 題的結論（19 種到達順序，點名三種的結果；仍開著的是設計 S1，待使用者）。
- 純淨 5（Client 狀態散在 5 個欄位）、設計 N1／N2 會被【2】【3】的決定改變形狀，等回覆後一起整理。

## S5 第二批：遊戲換掉 `legsPlayed`

- Match：`LegMovesOn{peer, arenaId, teamRulesId, stageId}`（伺服器訊息，`kMatchFlowChannel`，`recipient`＝peer；codec 版本 1）。`NextLeg` 加 `to`（建 World 時從遠征的下一段算出，team rule 不變）與 `told`。`AnnounceLeg`（Match，Update，`EndLeg` 之後）在 `due` 起每幀對還沒說過的 Peer 發一次。`MoveOnToNextLeg` 在 `NetOutbox` 清空才換（偏差 X-10：不再逐一核對 `told`）。訊息登記放在所有登記之後，前面的 wire id 不動。
- Client：`SimLegs{announced, replaced, movedTo}`；`NoteLegMove` 讀 `LegMovesOn` 與 `ServerWorldReplaced`，兩者都到才記 `movedTo`（順序不拘）。
- 拿掉 `legsPlayed`：`MatchInfo`（codec 10 → 11）、`ExpeditionProgress`、`WorldOptions`、`OnProgressLeg`、`MoveOnToNextLeg`、`match_main.cpp`。
- 測試：
  - 共用輔助 `LegsTold`／`NotingLegs`／`LegNamed`（`WorldTestSupport.hpp`）；`LegSwitchTests` 與 `ClientTests` 的換段輔助改成「通知＋`LegMovesOn`」都到才跟（測試手動換 Match 時由測試告訴 Client，X-11）。
  - `[pvp-leg-rejected]` 四處 `MESSAGE` → `CHECK == 0`。
  - 新案：Match 換 World 前先說、期間才連上的 Peer 也說（`[pvp-legs-announced]`、`[pvp-legs-late-peer]`）；訊息還沒交給連線時不換（`[pvp-legs-handed-over]`）；通知先到、`LegMovesOn` 掉兩次後才到，Client 仍跟上（`[pvp-legs-client-late-announce]`；`ClientTests` 的 `Setup` 加 `LosingLink`）；Client 只重建一次（`[pvp-legs-client-once]`）。
- 結果（`test` 建置）：world 換段 7/7（`s5-world-legs.txt`）、world 全部 344/344＋1 skipped（`measure:` 案）；client 換段 3/3（`s5-client-legs.txt`）。
- 和【4】相關：仍在暫停中的 Peer（Client World 還為更早的世代）收到的 `LegMovesOn` 會被扣下不送；新連上的 Peer 不受影響。【4】的決定（`PeerConnected` 的時點）會影響這裡。
- 文件：game-flow-declaration（兩處）、gateway-client-handoff、safehouse-phase2-declaration 偏離表第 7 項與純淨 Code Review 第 2 項改成「已換掉」；NetChannels.hpp 的通道表加 `LegMovesOn`。
- client 全部 250/250（`s5-client-all.txt`）。新突變 5 條：4 條第一次就 killed；`pvp-legs-moves-on-notice-alone` 第一次 wrong_failure——前提「收到通知時 `movedTo` 還空」被突變本身破壞（突變一收到通知就設 `movedTo`，Sim World 也在同一幀重建、`noticedGeneration` 歸零）。前提改由 `LosingLink` 觀察：`LegMovesOn` 送到之前已經到過標頭為第 2 代的封包；原程式通過、突變以 `[pvp-legs-client-late-announce]` killed（`s5-mut-notice-alone-r3.txt`、`s5-mutants-r2.txt`）。

## 合併 origin/gyo2（#531 `v8-arch-gyo2-diff-reset-whole`）

- 主會話指示：第二批 commit 後、L1 前 fetch＋merge，net 全部重跑。
- 衝突兩處：net 頁（更新行、RC 區）、`net_mutations.json`（description、清單尾）。#531 新加 RC-NT27，和本卡的 RC-NT27、RC-NT28 撞號 → 本卡改成 RC-NT28（沒有就地跟隨）、RC-NT29（`heldMessages` 不因伺服器換 World 清掉）；核准頁照改。本 dev_log 前面的段落是當時紀錄，編號照舊不改。
- `Replication.cpp`、`DiffReplicationTests.cpp` 自動合併。突變 268 條的 find 都唯一。
- net 全部 262/262、180997 個斷言（`merge531-net-all.txt`）。

## S4【2】【3】：每個 Client World 都明確 Resync、未綁定時不送

- 主會話轉達使用者：【2】選 A（`v8-arch-gyo2-1217-527-q2-explicit-resync`）、【3】「照建議」選 B（`v8-arch-gyo2-1217-527-q3-no-send-unbound`）。
- 先失敗的測試：
  - G10（第一則 `Accepted` 丟掉、伺服器換 World）：一開始前提失敗——`Connection::Inspect` 對握手封包回錯誤（內容不是 entry），沒認出 `Accepted`；改用 `DecodePacketHeader`。之後在修正前失敗：伺服器一直扣著、Client 不綁定（`q2-g10-before-fix.txt`）。
  - G11（Rc1）：修正前 30 則只收到 25 則、5 則記 `StaleGeneration`（`q3-g11-before-fix.txt`）。
- 【2】：拿掉 `resyncPending`、`ReceiveNet` 的補寫；`ServerHost::GenerationOf` 改 `std::optional`。net 全部 6 案失敗（`q2-net-all.txt`）：
  - R1（`ScenarioTests.cpp`）：新 Peer 在要求前寫給它的訊息被扣下丟掉——真的回歸。改成還沒要過的 Peer 留在 `PeerLedger::heldUntilAsked`、要了就送（replicon 是丟掉並記 log、作者在 `Add<AuthorizedClient>` 時再送；GYO 的 `PeerConnected` 在要求前就發，作者看不到何時要了，所以留著）。改了仍失敗：`ServerHost` 建 Peer 照位置傳 `0`，optional 變成「已要求 0」（除錯輸出看到 `asked 0`）；改 `std::nullopt` 後通過。
  - C7：「送出＝收到＋遺失」原本碰巧在最後一幀沒有在途；加入晚一個來回後有 1 個在途（實測）。加「伺服器停下後只跑 Client 直到沒有在途」的前提。
  - Module timeout：Client 最後的 ack 在路上，刷新了 `lastReceived`；伺服器先收一幀再過 3×4 秒。
  - `[nr-hide-none-same]`、`[ns-unlimited-same]`：釘住的 hash 隨加入時序變；兩案的新值相同，重釘。
  - G11：【3】。
  - 以上的改判定的檢證寫在核准頁第 3 節。
- 【3】：未綁定時 Client 訊息留在 `NetReplicaState::waitingClientMessages`，綁定的那一幀照順序送；輸入不送。net 264/264。G3、C10 照過，但理由變了（靠 Client 留著，不靠 `NetInbox::early`）；`early` 只剩手寫封包走得到 → 要不要拿掉交主會話（會推翻 #530 的 NT-12 第 7 條，排在使用者【4】之後），先不動。
- 新增 G12（還沒要過的 Peer 之後要了舊世代：保留的計數；之前什麼都沒送）、G13（`InputTests.cpp`，未綁定時不送輸入）。
- 突變 14 條（改寫 5、新增 8、殺手被改 1）：第一輪 11/14，補 G12 的判定、G13 的本地輸入、`wg-uplink-newest` 的殺手後 14/14 killed（`q23-mutants*.txt`）。
- 文件：宣告 5.3、5.5、5.6 加修訂註記；net 頁第 8 節、NT-13 第 2、4 條、RC-NT30、RC-NT31；核准頁 X-13～X-15、第 3、4 節。
- 遊戲端（加入時序改了）：world 344/344（1 skipped）、client 250/250（`q23-world-all.txt`、`q23-client-all.txt`）；net 266/266（`q23-net-all-r2.txt`）。

## S6：第二批與【2】【3】的審查（2026-12-18）

- 設計審查 Opus／high、純淨 Code Review Fable／high（機制級：net 的閘門），平行。摘要 `review-s6-design.md`、`review-s6-pure.md`。
- 主會話問【4】的前提（三種情況）：讀程式回答——新連線的 Peer 留著後送達；換 World 後重建的 Peer 丟並計數（`ServerHost` 跨 World 記著舊世代）；暫停中的 Peer 的 `LegMovesOn` 仍會被扣下（`told` 記了就不再送）。
- **B-1（blocker）重現**：換段前約一個 RTT 內連上的 Client 收不到 `LegMovesOn`、跟不上（`[pvp-legs-just-connected]`，`b1-before-fix.txt`）。X-15 的保留讓 outbox 提早清空，`MoveOnToNextLeg` 的「outbox 空＝已交出」不再成立。修法交主會話（建議：Client World 綁定後照 `MatchInfo` 的段跟過去），未修；主會話排在使用者的【4】之後。先失敗的測試不提交（會讓 L1 紅），差分存 `b1-failing-test.diff`。
- 自己處理：G14（留著的排在前面、照順序）、G15（斷線時留著的 Client 訊息計 Unsent，Engine 補上）、G13 加強；`Uplink` 收成 `UplinkOf`、確認與 `DiffReset` 直接取綁定的世代、`sendMessage` 拆迴圈、`AskedGenerationOf`／`SetAskedGeneration`、`SendMirroredClientMessage`、測試的 `paused` 用詞、連續空行；net 頁 NT-13 第 4 條、行號、「第一個新 tick」、RC-NT30 補斷線與獨立訊息；核准頁 5.1 表、5.4 處置表、`kSentBefore` 明寫「已放寬、無人接手」。
- 突變：新增 `wg-held-after-outgoing`、`wg-unbound-inputs-newest`、`wg-waiting-unsent-uncounted`；find 隨整理改寫 `sd-reset-before-confirm`、`wg-unasked-messages-kept`、`wg-unbound-inputs`。
- net 全部 268/268、182357 個斷言（`s6-net-all.txt`）；突變 8/8 killed（`s6-mutants.txt`）。
- L1（手動，run 50089131624）：linux、macos 綠；windows 的測試全部通過，但編譯警告閘門因兩個新的 C4456（`asked`、`waiting` 遮蔽外層同名）失敗。外層改名 `askedGeneration`、flush 迴圈改 `message`；find 跟著改的突變 2 條和同幾行的 3 條重跑（`s6-mutants-r2.txt`）。
  - 5/5 killed。

## 修訂 2：S10 先失敗的測試（`e04c572d8`，2026-12-18）

- 宣告修訂 2（`world-generation-gate-declaration-r2.zh-Hant.md`）核准、Q8／Q9 定案後動工（主會話：「改完就從 S10 開始動工，不再做第二輪敵對檢查」）。
- 寫第 4 節的 T1～T12、BS、F1～F5、C1、I1、L1、R1-K3 與 Orchestration 的 `o-worldswap-*`，加只宣告的 API。修正前：net 295 案 26 案失敗、orchestration 148 案 3 案失敗，全部是新測試（`s10-*.txt`）。
- T7 重現（舊 World 的標頭變 2、Client 被通知、新 Client World 綁到 2）→ 2.1b 在 S11 做。
- 漏記：S10 的 commit 沒有附 dev_log，本段在 S11～S13 的 commit 一起補上。

## 修訂 2：S11～S13 實作（2026-12-18）

- Engine（S11、S12）：
  - Orchestration 寫 `WorldSwap`（建 World 時 `false`、啟動與替換第 6 步 `true`）；net 的每個 System 在沒換上時不碰連線層（2.1a）。
  - 每個伺服器 World 在 prepare 拿到自己的世代（`BeginServerWorld`），換上後第一幀公告（`AnnounceServerWorld`）；讀世代的每一處改讀 `NetWorldLink::generation`（2.1b）。
  - W1（`Kind::ServerWorld`）、`ResyncRefused`、連線範圍訊息（`ConnectionScoped` 取代 `Independent`）；facts 分成握手的 `HandshakeFacts` 與 `Resync` 帶的 `WorldFacts`；不一致回 `ResyncRefused`、連線保留（Q9）。
  - 加入閘（`NetJoin::Automatic`／`Manual`）、綁定＝最後一次 `Resync` 要的世代、ready 以（World × epoch）為鍵、session 紀錄的遺失計數、`SyncClock` 只用綁定世代的戳、`ReceiveInputs` 比 epoch。
- 除錯中查到並修的實作缺陷：
  - 未綁定的 Client World 也收到 `ServerWorldReplaced`（G2）：只對已綁定、且新世代較大的發。
  - 手動加入時綁定較舊的世代而公告已較新：綁定那一幀補發通知；同一幀 W1 已發過就不重發（G9b 出現 {2, 2}）。
  - 別的世代的 `Resync` 記成 `StaleGeneration`（G11）：那是連線最新的要求、不是丟棄，不計。
  - 遊戲：`KnownLegs` 被 Prepare 覆蓋（CarryOver 在所有 prepare 之前放入），換段後新 Client World 不知道任何段、永遠不加入（LegSwitch 6 案）。改成沒有才放空的。
  - 遊戲：Sim World 回大廳時新 World 沒登記 `KnownLegs`，CarryOver 失敗（client 30 案）。不玩遊戲的 Sim World 只登記、不再帶出：下一場（另一條連線）從零開始。
- 測試輸入的修正（判定不變，改判定的檢證寫在核准頁）：
  - T9、T12：W1 與連線範圍訊息同一幀送出就在同一個 datagram，丟包分不開；測試的 `Where` 改晚 3 幀送，T9、T12-W5-first 加 4 步延遲（零延遲時 W1 每幀重送、仍同包）。T9 另把值通道一起扣住（只扣結構時值先綁定）。
  - S1 兩案：丟的第一個結構封包變成 W1；改成 Client World 送出 `Resync` 之後才開始丟。
  - G8：「連線保留 epoch」的前提改看連線層（`ServerHost::EpochOf`），不看第二個 World 的帳本。
  - HandIn、Session 的 Client 照 Match 的 stage 建（測試的 Client 原本在 training、Match 在 field；加入閘只加入同一段）。
- 改了判定（Q9、W1 只由 W1 推進、加入閘的後果；逐條寫進核准頁）：
  - facts 不一致的端到端 6 案（Replication、Resource、ClientMessage、Diff T13、Link G-7、Module）：斷線 → World 被拒、連線保留。
  - G9：第一個 World 的資料全丟時 Client 從沒要過它、它什麼都沒送；「舊的被丟並計數」改成「沒有舊的到達」（舊回應的情形由 T9 守）。
  - G9b：舊 World 的回應在結構通道上排在新 World 的 W1 之前（同一通道、照順序）→ 綁定舊的、再被通知；作者換 Client World 後綁到新的。
  - `[nr-hide-none-same]`、`[ns-unlimited-same]`：wire 變了，hash 重釘；兩案的新值相同。
  - 遊戲：Client 建在別的 arena／team rule 時不加入、`LegFollow::moveTo` 指向 Match 的段（原本是 `ContentMismatch`）；`[pvp-leg-generation]` 在新 World 跑過一幀後才檢查。
  - client「遺失兩次」那案：W1 與 `WorldLeg` 同一包，「先通知後段」在這個遊戲不會發生；改成「兩者一起丟兩次，送到後跟上」（兩種順序由 net T12 守）。
- 逐則查換段時留在舊 World 的伺服器訊息（宣告第 3 節）：
  - `CarriedReceived`／`CarriedOut`：Client 每 `hand_in.resend_seconds` 重送 hand-in，下一個 World 照紀錄再回。
  - `LeftMatch`：Client 照 `leaveResend` 重送 `LeaveMatch`，下一個 World 回 `LeftMatch`（已離開者只回這則）。
  - `ItemRequestResult`：只用於顯示最後的結果；搬移的結果在複製的狀態裡。
  - 以上都不需要改成連線範圍。

## 修訂 2：S14 改判定的檢證、S15 文件與突變（2026-12-18）

- S14：檢證者（Opus／high）逐條確認核准頁第 3 節 15 條（守／緩／緊／接手），用暫時突變 M1～M7 驗證。12 條可採用；3 條照改：3.1-1「Client World 沒有綁定」只有兩案斷言；3.1-8 漏列 T11（預期 1→2，S10 算錯）與 `ModuleTests` 的 salt 案；3.2-6「`FollowWorldLeg` 不分順序」沒有遊戲層測試（M7 存活）。
  - 3.2-6 的處理：這個遊戲的 W1 與 `WorldLeg` 同一幀寫、同一個 datagram 送、同時機重送，「通知先到、段晚幾幀到」在現在的接線走不到；要測得改 mtu 硬拆或公開 `FollowWorldLeg`，都是為測試改產品，不做，記成缺口與後續。
- S15 文件：net 頁第 1、2、3、6、7、8 節、NT-1／10／12／13、RC-NT26／30／32～34；orchestration O-4、O-8；safehouse-phase2 §1.4；遊戲文件三處；核准頁第 1、3、4 節。
- S15 突變（本機，12-17 原則）：net 55 條 53 killed、2 存活（`nt-request-epoch-missing`：修訂 2 後請求的 epoch 沒有讀者；`nt-clock-no-handshake`：綁定時已有 RTT 樣本）——交主會話決定；orchestration 5/5。
  - 第一輪 45/57：5 條 `no_case`（SessionTests 的案名改了）、1 條 wrong_failure（測試訊息改成 registration hash）、`nt-resync-epoch-not-kept` 存活（G8 走別的世代的分支，同世代的 epoch 由 T4 守 → cases 加 T4）、`wt-t7-generation-at-prepare` 存活（T7 沒看連線層的世代 → 加 `[wt-t7-generation]`）、我新加的 `wt-t3-repeat-announces`、`wt-bs-client-aside` 協議下走不到 → 拿掉。第二輪 8/8。
  - 遊戲層的目錄改動交突變佇列卡。

## 修訂 2：S16 審查與修正、W5 的 wire 身分 A′（2026-12-18）

- S16 審查：設計審查（Opus／high）、純淨 Code Review（Fable／high，`pure-code-reviewer`）。
- 修正（先寫失敗的測試；T13、F7 是先修後補測試，補完後暫時拿掉修正確認兩案失敗、再放回）：
  - blocker：遊戲沒有處理 `ServerWorldRefused`，Client 停在 loading。Client 改成把它當連線結束回大廳（「Match と合いません」），Match 放掉座位（`[pvp-refused-*]`）。
  - F6：Client 要「還沒換上的」世代時，伺服器把它記成有效要求，那個世代換上時不比 facts 就 ready。改成丟掉、計 `StaleGeneration`、記成沒有要任何 World。
  - T13：W1 連線沒收下（佇列滿）時沒有重送 → `NetWorldLink::untold` 每幀重送。
  - F7：`ResyncRefused` 連線沒收下時沒有重送 → `PeerLedger::refusalUnsent` 下次讀之前重送。
  - 連線範圍訊息被連線拒收時沒有計數 → `NetSessionRecord::connectionMessagesRejected`。
  - 文件不一致（X-R2-7～10）。
- W5 的 wire 身分（兩份審查都抓到）：原本 wire 用寫它的 World 的登記索引、收方用自己 Client World 的登記解讀，伺服器換到登記不同的 World、或 Client World 被拒時會讀錯。交主會話，使用者定 A′（HANDOFF `-1218-527-w5-identity-product`）：
  - 連線範圍的訊息只在 Product 的連線層登記一次（`AddConnectionMessage<M>(NetProductOptions&, …)`），World 不登記；`NetModule::Build` 在每個有網路角色的 World 裝上訊息與送／交出的 System。
  - wire id＝它在 Product 的表裡的序號，收方用連線層的表解讀；名字、版本、通道進傳輸雜湊（`conn:`），握手時比；通道由 `Configure` 檢查（NT-E7）。
  - 先失敗的兩案 `[wt-w5-identity-server]`、`[wt-w5-identity-refused]`：A′ 前 304 案 2 失敗，A′ 後 net 全過。
  - 遊戲：`SetGameNet` 填通道與 `WorldLeg`，10 處換掉。
  - 主會話補：wire 序號照名字排序、不照登記的先後，傳輸雜湊照同一順序（之後換成「名字 → 短 id」的對照表時不必推翻）。先失敗的 `[wt-w5-identity-order]`（兩端登記先後不同）：排序前 `wheres 0`，排序後通過；同名登記兩次報 NT-E8。
  - 工時重估 3～4 h（原估 A 4～6 h）。
  - 本機突變（A′ 改到的 10 條：新增 6、改寫 find 4）：10/10 killed（`s16-net-mutants-a2.txt`）；`nch-independent-waits` 拿掉（被突變的分支已不存在）。
- 主會話對佇列卡回報的補充：TeamRules、Stage、Arena 三個 mismatch 分支在修訂 2 後走不到（Client World 一律手動加入、只加入同一段），照「該不該存在」拿掉，不留作防禦；「同一段、規則不同 → 回大廳」由既有的 `[pvp-team-rules-left]` 守。
- 佇列卡的 5 條：stage 那條退役；守舊重建分支的 4 條改寫到 `movedTo`；`pvp-legs-moves-without-leg` 加了「只重建一次」的斷言仍存活（本機實跑），原因是 W1 與 `WorldLeg` 一起到，和核准頁 3.2-6 同一種走不到，退役；wrong_failure 3 條加標籤。
- 本機：net 306、orchestration 148、world 344、client 251 全過。
- 核心 PvP 的 `compare.py`：遮罩後不同，觸發宣告第 9 節的停止條件。兩個 Client 晚一個 tick 加入，Match 與結果相同（核准頁第 5 節）。停下交主會話。
- 核心 PvP 晚一個 tick：使用者定 B′（限時確認原因）。在加入路徑每一步記幀（暫時程式，跑完還原）：base 在 t=8 送 `Resync`；head 在 t=8 收到 W1 與 `WorldLeg`、寫 `JoinServerWorld`，t=9 才送 `Resync`（`TakeJoin` 在 `Last` 記下，下一幀 `First` 送）；之後每步晚一幀。確認是手動加入閘多一步。但轉交的新判準「Match 逐位元相同」不成立：Match 在 t=24 有 4 行不同（Client 的第一筆輸入晚一幀到）。宣告第 9 節沒改，停下交主會話。
- 使用者定 B′′：在 #527 裡消除那一幀。先失敗的 T5b `[wt-t5-same-frame]`（寫下 `JoinServerWorld` 的那一幀 `resyncsSent` 為 0）；加 `SendJoin`（`Last`，`TakeJoin` 之後、`SendNet` 之前），把送 resync 的程式抽成 `AskForServerWorld`。核心 PvP 逐位元相同（遮罩前也相同），t=24 的 Match 也回到相同。突變 2/2 killed。全量：net 307、orchestration 148、world 344、client 251。
- L1（`b18fcb5de`）：Windows 失敗在 C4458（`LegSwitchTests.cpp` 的區域變數 `follow` 遮蔽成員，`b69057fc5` 引入），改名 `legFollow`。
- L1（`d5ed845ae`，run 50287712518）三平台綠。
- 核准頁的三件，使用者 2026-12-18 定：
  - `nt-request-epoch-missing` A：拿掉 `ConnectRequest::epoch`，併進協議版本 8（推翻窄複查 R2 的「請求帶 epoch」）。伺服器的連線在第一次 resync 前記 0，`SetTarget` 不再收 epoch。突變隨欄位廢止，不加測試（side chat 查證初始 0 有三道閘門擋）。
  - `nt-clock-no-handshake` B：`ClockTests` 加一案，把 `handshakeSamples` 設成 8，斷言綁定後樣本不夠時不估（`[nt-clock-handshake-samples]`）。突變本機 killed。
  - 3.2-6 B：`LegSwitchTests` 加一案，不連 Match，測試的 System 先寫 `ServerWorldReplaced`、六幀後才寫 `FromServerWorld<WorldLeg>`，斷言跟到對的段（`[pvp-legs-notice-first]`）。先照源碼確認測試能用 `MessageWriter` 寫 Engine 發的訊息（`WriteLeaves` 已有同形），不必改產品。測試先告知自己那一段，所以也抓得到「先移到已知最新的段」：M7（`pvp-legs-notice-forgotten`）與恢復的 `pvp-legs-moves-without-leg` 本機 2/2 killed，交佇列卡。全量：net 308、orchestration 148、world 345（1 skipped）、client 251；核心 PvP 逐位元相同。
- 核准頁第 5 節「附錄 A 的待決」：S4【4】（`PeerReady`）與 `early`（拿掉）早已照使用者的決定做完，改寫成已解決。
