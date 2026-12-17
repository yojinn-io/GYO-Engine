# 合併前核准：World 世代的閘門（`v8-arch-gyo2-world-generation-gate`）

更新：2026-12-18。**狀態：第一批（Engine net）、第二批（object_fps_pvp）、S4【2】【3】實作完成；S6 審查完成，blocker B-1 已重現、修法待主會話／使用者決定（第 5.4 節）。PR #527。**

宣告：[world-generation-gate-declaration.zh-Hant.md](world-generation-gate-declaration.zh-Hant.md)（修訂 1；使用者 2026-12-16「照建議，都核准」：Q1＝B′、Q2＝B、Q3＝A）。dev_log：[2026_12_17_gyo2_world_generation_gate.zh-Hant.md](../../../dev_logs/2026_12_17_gyo2_world_generation_gate.zh-Hant.md)。證據：`build/evidence/v8-arch-gyo2-world-generation-gate/`（主 checkout，git 不追蹤）。

要你定的事（第二批與審查完成後補齊）：

1. **第 1 節**：條文的最終文字（net 頁的第 3、8 節、NT-8、NT-13、RC-NT28～RC-NT31）。
2. **第 2 節**：和宣告的偏差。
3. **第 3 節**：判定的變更（T10、C11，已經過改判定的檢證；S4【2】【3】帶來的 C7、Module timeout、`kSentBefore` 的輸入或釘住值）。
4. **第 2 節 X-13～X-15：改了已核准的文字**（S4【2】每個 Client World 都明確 `Resync`、新 Peer 也等被要求；S4【3】未綁定時不送 Client 訊息與輸入）。

---

## 1. 條文的最終文字

- `docs/architecture/target/v2/net.zh-Hant.md`：
  - 第 3 節：網路協議版本 8。
  - 第 8 節〈World 世代與 resync〉改寫：閘門（綁定、較新世代不寫並計數）、伺服器暫停、通知看封包標頭、上行的世代、未綁定時再送 resync；丟棄理由加「較新世代」；範圍的限界拿掉「舊 World 收到新世代」一條。
  - NT-8 補 `NewerGeneration`（九個理由）；**NT-13（World 世代的閘門）**新增。
  - **RC-NT28**（沒有就地跟隨）、**RC-NT29**（Client World 保留中的伺服器訊息不因伺服器換 World 清掉，Client World 換掉時一起消失、不計數）新增。
  - **RC-NT30**（要求／綁定前留著的訊息沒有上限；World 換掉時消失、不計數；Client 斷線時計 Unsent）、**RC-NT31**（綁定前不送輸入）新增（S4【2】【3】）。
- 宣告：第 9 節末句與 S7 的「Linux 完整突變重跑」照 2026-12-17 的突變原則改寫（HANDOFF `v8-arch-gyo2-1217-mutation-principle`）。

---

## 2. 和宣告的偏差

| # | 一句話 |
|---|---|
| X-1 | 8.3 的 S1 tick 0 案改在**既有連線上的新 Client World** 做，不是宣告寫的「新連線」：新連線沒有 RTT 樣本，結構每幀重送、和值擠同一個資料包，值永遠不會先到（實測）。兩個 S1 案都用三步延遲的連結。主會話 2026-12-17 同意（`-1217-527-stop-four`） |
| X-2 | G3 後半：停寫後再比（最後一則 Ping 還在路上） |
| X-3 | 新增 G8 `[wg-g8]`（殺 `nt-resync-epoch-not-kept`；Gate 加伺服器端的丟包過濾 `dropToClient`） |
| X-4 | 新增 RC-NT29（C11 改寫後浮出的限界）。宣告寫的 RC-NT27 和 `v8-arch-gyo2-diff-reset-whole`（#531）的 RC-NT27 撞號，本卡的兩條改成 RC-NT28、RC-NT29 |
| X-5 | 突變目錄的增減（第 4 節） |
| X-6 | **綁定加下限**（S4 設計審查 B1＝純淨第 3 項）：宣告 5.1 寫「那則訊息的世代必定是伺服器那時的世代」，沒有考慮那個 World 已經換掉、而這個 World 已要了新的。未綁定的 Client World 收到比連線知道的最新世代舊的訊息，記 `StaleGeneration`、不綁定（G9、G9b；突變 `wg-bind-older-than-newest`）。NT-13 第 2 條照改。**這一項改了已核准的宣告文字**（5.1 加修訂註記）；主會話 2026-12-17 判為本卡缺陷、在核准範圍內修 |
| X-7 | 宣告 5.1 的「知道的最新世代＝max（接受、信封、標頭），放在 `ClientSession`」：實作只取接受與標頭、每幀算出不存（`NewestGeneration`）。等價：信封的世代不大於承載它的封包的戳，`RemoteStamp` 只隨最新的 packetId 更新（`Connection.cpp:443-448`） |
| X-8 | 宣告 8.1 的 G7 拆兩案：G7（只判通知 {2, 3}，Client 不換）、G7b（判綁到 3、狀態相等；`wg-resync-any-generation` 的殺手） |
| X-9 | 通知可能跳號：一幀內看到兩次換 World 只發最新的（net 頁第 8 節註明；第二批不能假設通知連號） |
| X-10 | 第二批：宣告第 6 節寫「`MoveOnToNextLeg` 只在『現在每個 Peer 都已交出』之後」。實作只看 `NetOutbox` 是否清空，不再逐一核對 `NextLeg::told`：Peer 在 `ReceiveNet`（`First`）建立，`AnnounceLeg` 每幀在 `EndLeg` 之後（`Update`）對還沒說過的 Peer 發 `LegMovesOn`，所以幀末在場的 Peer 必定都已說過；再核對一次是多餘的程式，它的突變也殺不掉。`told` 只用來「每個 Peer 只說一次」 |
| X-11 | 第二批：Match 被測試手動換 World 的 S0 案（`SwitchMatch`）沒有 `LegMovesOn`；測試照 Match 的程式該做的，替它把下一段告訴 Client（測試輔助，斷言不變；宣告 8.3 已列此輔助的改法） |
| X-12 | 第二批：「Client 跟隨時讀圖一次」以 Sim World 的 epoch 只加一判（`[pvp-legs-client-once]`：建一次 World＝讀一次圖） |
| X-13 | **S4【2】，改了已核准的文字**（宣告 5.3、5.5、5.6 第 4 條；net 頁第 8 節、NT-13 第 4 條）：每個 Client World，包括連線的第一個，都明確送一次 `Resync`；伺服器的新 Peer 也一律等被要求才送。拿掉 `resyncPending`、`ServerHost` 代表「還沒有」的 0（改成 `std::optional`）、`ReceiveNet` 的補寫。先失敗的測試 G10（第一則 `Accepted` 丟掉、伺服器換 World，修正前伺服器一直不送：`q2-g10-before-fix.txt`）。使用者選 A（HANDOFF `v8-arch-gyo2-1217-527-q2-explicit-resync`） |
| X-14 | **S4【3】，改了已核准的文字**（宣告 5.3、5.6 第 2 條；net 頁第 8 節「上行的世代」「Client 送」、NT-13 第 2 條）：未綁定的 Client World 除了 `Resync` 什麼都不送。Client 訊息留在 `NetReplicaState::waitingClientMessages`、綁定的那一幀照順序送；輸入不送（RC-NT31）。先失敗的測試 G11（Rc1：修正前 30 則只收到 25 則、5 則記 `StaleGeneration`：`q3-g11-before-fix.txt`）。「留著還是丟掉」由本卡定：留著（宣告 5.3 修訂註記寫理由）。使用者「照建議」選 B（HANDOFF `v8-arch-gyo2-1217-527-q3-no-send-unbound`） |
| X-15 | X-13 的連帶（本卡在設計審查定）：新 Peer 等被要求，原本會讓「連上到要求」之間寫的伺服器訊息被扣下丟掉，既有的 R1（`ScenarioTests.cpp`，沒有固定步的幀連上也收得到之後寫的每一則）失敗。改成還沒要過的 Peer 把訊息留在 `PeerLedger::heldUntilAsked`，要了現在的世代就在下一個 tick 送出；要了別的世代時計進 `serverMessagesWithheld`（G12）。R1 的判定不變。bevy_replicon 是丟掉並記 log、作者在 `Add<AuthorizedClient>` 時再送（`message_buffer.rs:74-107`、`tic_tac_toe.rs:360`）；GYO 的 `PeerConnected` 在要求之前就發，作者看不到「什麼時候要了」，所以留著。上限：RC-NT30。實作時 `ServerHost` 建 Peer 照位置傳 `0`，讓 optional 變成「已要求 0」，R1 因此仍失敗；改成 `std::nullopt`，突變 `wg-new-peer-asked` 守 |

---

## 3. 判定的變更

主會話 2026-12-17 判定在已核准範圍內（Q2＝B「Client 留著 World 的 Engine 案例改成換 World」），照「改判定的檢證」走；申請書與檢證結果：`build/evidence/v8-arch-gyo2-world-generation-gate/t10-c11-judgment-change.md`。

- **T10**（`DiffReplicationTests.cpp`，`[sd-generation]`）：輸入改成伺服器換 World 後 Client 也換、連結兩方向三步延遲；判定不變，加前提「舊 World 在路上的值到了新 Client World 並被丟（`StaleEpoch > 0`）」。
  - 檢證者（Opus／high）：要修改——零延遲時舊值根本沒到，`[sd-generation]` 是空檢查（暫時突變 M3 抓不到）→ 改用延遲連結並加前提；改後 M1、M3 都抓得到。
- **C11**（`ChannelTests.cpp`）：輸入不變；判定從「清掉保留訊息並計 `StaleGeneration`」改成保留中照舊保留、新 World 的訊息沒到、伺服器 `serverMessagesWithheld > 0`（S4 前叫 `serverMessagesPaused`）、伺服器 `serverMessagesSent == 0`、Client 的 `NewerGeneration` 不增加、收到＝交出＋丟＋保留中。
  - 檢證者：可採用，第 4 點要修——原本的「沒送」看的是 Client 端，Client 的閘門先丟了，「伺服器照送」（M1）抓不到 → C11、G4 加伺服器端的 `serverMessagesSent == 0` 與 Client 的 `NewerGeneration`；M1 收進目錄為 `wg-paused-sends`，killed。
- 8.3 已列的：S1 改兩案；R2 a 後半 Client 也換；`ToldLeg` 等遊戲端輔助、`[pvp-leg-rejected]`（第二批）。
- **S4【2】【3】帶來的（加入多一個來回；判定都不變）**：
  - **C7**（`DiffReplicationTests.cpp`，`[nch-c7-one-channel]`）：「送出的 part＝收到＋遺失」原本在第 260 幀剛好沒有在途的 part 才成立（伺服器每 tick 都在送：Resource 每 tick 變）。加入晚一個來回後，那一幀有 1 個在途（實測 +0～+5 幀：在途 1、1、1、1、2、2…）。**輸入**加一步：伺服器停下後只跑 Client，直到 `InFlightToSelf() == 0`（`REQUIRE`），再比。**守的性質**：值與它的操作只走值通道。**緩的面**：無（等式不變，只把「沒有在途」寫成前提）。**緊的面**：前提明寫、不靠碰巧。證據 `q2-c7-timeout.txt`。
  - **Module timeout**（`ModuleTests.cpp`，「a client that stops answering ends with Timeout」）：Client 最後一幀的 ack 還在路上，伺服器下一幀收到、`lastReceived` 被刷新，3×4 秒只過了 8 秒。**輸入**：Client 停下後，伺服器先跑一幀（時鐘不動）收完在途的，再過 3×4 秒。判定不變。證據同上。
  - **`kSentBefore`**（`RelationshipReplicationTests.cpp`，`[nr-hide-none-same]`、`[ns-unlimited-same]`）：釘的是整場送出的 bytes 的 hash，加入時序變了就變。**重釘**：兩案的新值完全相同（way 0：17831575157461383946；way 1、2：14075857860618811142），即「沒有 Hide＝N1 前」「預算不夾＝沒有預算」在新時序下仍彼此一致；`370488c04`（【2】之前）兩案照舊值通過（`merge531-net-all.txt`），只加【2】的差分後一起變（`q2-net-all-r3.txt`）。**緩的面**：基準從「N1 前的程式」換成「【2】之後的程式」，N1 前的程式在新時序下的值無法重算——這一點靠兩案一致、與只有【2】的差分這兩項間接支持，未直接證明。**已放寬、沒有別的判定接手**：從此「沒有 Hide 時不多送任何 byte」沒有判定直接守，`kSentBefore` 只是現況的快照加上 way 1、2 彼此相等（S6 設計審查第 5 題）。要你接受這一點。
  - **G3**（`[wg-g3-new-world]`）、**C10**（`[nch-c10-arrives]`、`[nch-c10-not-stale]`）：判定與輸入都不變，仍通過；**通過的理由變了**：「新 Client World 第一幀寫的」現在由 Client 留到綁定後送，不再靠伺服器的 `NetInbox::early`。G3 的測試註解照改。`early` 只剩手寫的原始封包（C10 後半、C10b、C10c）走得到（第 5.4 節的待決）。
  - **R2 b**（`ReplicationTests.cpp`，重連後 `StaleEpoch == 0`）：計數與判定不變，通過。
  - G1～G9、R2 a、S1 兩案：不變，通過。新增 G10～G13。

---

## 4. 突變

本批只跑這一層、只跑改動行上的／新加或改過的／殺手被改過的（12-17 原則）；本機結果，交突變佇列卡另跑。

- 新增 `wg-` 13 條（宣告第 9 節 11 條＋`wg-paused-sends`、`wg-bind-older-than-newest`）：全部 killed。`wg-bound-late-dropped` 的 find 隨 X-6 改寫，killed。
- 改寫 find（本批程式改了，意思不變）：`nt-generation-unchecked`、`nt-epoch-taken-from-message`、`nt-first-message-epoch-unchecked`：killed。`nt-epoch-taken-from-message` 的殺手換成 B1 的「舊 epoch 的訊息丟並計數」與 G2（8.3 允許）。
- 殺手被改的：`nt-structure-none-as-applied`（S1）killed。
- **`nt-new-ledger-epoch-zero`**：殺手從 R2 a 換成 R2 b（重連），expect 照改。主會話同意（`-1217-527-stop-four`）。
- **`nt-resync-epoch-not-kept`**：R2 a 改輸入後存活；加 G8 殺它，機制不動（主會話選 A，不拿掉 `SetEpoch`）。
- `wg-paused-message-sent`：cases 加 C11。
- 拿掉（被突變的程式已不存在）：`sd-generation-keeps-base`（性質由 G1b、`wg-newer-applied` 守）、`nch-held-cleared-uncounted`（C11 改寫）。
- S4 的命名與衍生值整理：`wg-pause-skipped`、`wg-resync-any-generation`、`wg-paused-message-sent` 的 find 照原意改寫到新的程式（意圖不變），第二個 G7 改名 G7b、`wg-resync-any-generation` 的 cases 跟著改；連同 `wg-paused-sends`、`nt-resync-epoch-not-kept` 重跑，全部 killed。
- 第二批（`games/object_fps_pvp/docs/mutations.json`）：拿掉 `pvp-legs-client-ignores-leg`、`pvp-legs-leg-unsaid`（`legsPlayed` 已不存在）；新增 `pvp-legs-client-ignores-replaced`、`pvp-legs-moves-on-notice-alone`、`pvp-legs-unannounced`、`pvp-legs-replace-before-announce`（拿掉 outbox 的檢查）、`pvp-legs-late-peer-unannounced`。5/5 killed（`s5-mutants.txt`、`s5-mutants-r2.txt`）：`pvp-legs-moves-on-notice-alone` 第一次是 wrong_failure——測試的前提（「收到通知時還沒跟」）被突變本身破壞；前提改由丟包的 Link 觀察（`LegMovesOn` 送到之前已經收過第 2 代的封包），與 `NoteLegMove` 無關，之後 killed。
- **S4【2】【3】**：改寫 find（程式改了）：`nc-wrong-channel`（送出移到 `SendUp`）、`wg-resync-not-retried`、`wg-paused-message-sent`（意思不變）；`wg-pause-skipped` 隨【2】改成「還沒要過的 Peer 也照送」，殺手換成 G12 `[wg-g12-not-sent]`；`wg-uplink-newest` 隨【3】改成「Client 訊息帶的不是綁定的世代」（未綁定時已不送），殺手換成 G11（G3 的前提在突變下先失敗，wrong_failure）。新增 8 條：`wg-first-world-silent`（G10）、`wg-new-peer-asked`、`wg-unasked-messages-dropped`、`wg-unasked-messages-kept`（R1）、`wg-unasked-other-uncounted`（G12）、`wg-unbound-sends-dropped`、`wg-unbound-waiting-kept`（G11）、`wg-unbound-inputs`（G13）。殺手被改的：`nch-values-split`（C7）。14/14 killed（`q23-mutants.txt`、`-r2`、`-r3`）：第一輪 11/14，`wg-pause-skipped` 存活（沒有案例直接看「還沒要過時伺服器什麼都沒送」→ G12 加 `[wg-g12-not-sent]`，放在前提之前）、`wg-unbound-inputs` 存活（G13 沒有寫本地輸入，`encodeRecent` 沒東西可送 → 每幀寫）、`wg-uplink-newest` wrong_failure（上述）。
- 證據：`s1-mutants.txt`、`s1-mutants-r2.txt`、`s3-mutants.txt`、`s3-mutants-r2.txt`、`s3-mutants-r3.txt`、`s4-mutants.txt`、`s4-mutants-r2.txt`、`s4-mutants-r3.txt`。

---

## 5. 審查與驗證

### 5.1 第一批的審查（S4，`53d1f3d2b..739d7311f`）

設計審查 Opus／high（blocker 1、should 2、nit 4）；純淨 Code Review Fable／high（高 1、中高 1、中 4、低 3）。證據 `review-*.txt`。

| 指摘 | 處理 |
|---|---|
| 設計 B1＝純淨 3：未綁定、已要了新世代的 World 被較舊世代綁住 | **修**（X-6，`43df5747a`）：G9、G9b 先失敗再修；改了已核准的宣告 5.1 文字 |
| 純淨 1（高）：第一則 `Accepted` 丟失、重送時帶新世代 → 連線永遠收不到 | **修**（S4【2】，使用者選 A；X-13，`e29a4a77b`） |
| 設計 S1：未綁定時上行帶猜的世代，伺服器在路上再換時被丟、Client 不知道 | **修**（S4【3】，使用者選 B；X-14，`e29a4a77b`） |
| 純淨 2（中高）：暫停中的 Peer 也發 `PeerConnected`，解除時沒有事件 | **待使用者決定**（S4【4】） |
| 設計 S2：核准頁漏兩項偏差 | **修**：X-7、X-8 |
| 純淨 4：`paused` 是衍生值卻另存一份；`ServerHost` 當別層的儲存 | **修**：拿掉 `PeerLedger::paused`，`ReplicateOut` 每幀比 `GenerationOf` 與現在世代；resync 一律記它要的世代。`ServerHost` 記連線層的世代保留（連線跨 World 保留，帳本不保留） |
| 純淨 8：命名、多餘的 `if (newTick)`、`kReplicaDropCount` 手寫 | **修**：`serverMessagesPaused` → `serverMessagesWithheld`；`outgoing` 只在新 tick 有內容，拿掉多餘判斷；`kReplicaDropCount` 由最後一個列舉值推出。`Kind::Resync` 名字照舊（已在 net 頁登記的協議用詞） |
| 純淨 9：測試輔助重複、兩個 G7 | **修**：`DropOf`、`FilterLink` 移進 `NetTestSupport.hpp`（4 個檔案的副本拿掉、`DropLink` 併入）；第二個 G7 改名 G7b。各檔的 `Clock`、`Slow()` 是本批之前就有的重複，不在本批範圍，列後續 |
| 設計 N3：通知可能跳號 | **修**：X-9（net 頁註明） |
| 純淨 5：Client 端狀態散在 5 個欄位、`Current()` 有副作用 | 【2】【3】之後 `askedGeneration` 仍在（重新要求要用它），隱含請求與 `resyncPending` 拿掉了。狀態機化列後續（S6 純淨第 2 項） |
| 純淨 6：留下的舊 Client World 照送上行 | 設計內：伺服器照世代記 `StaleGeneration`；作者留著舊 World 是自己的選擇（net 頁第 8 節「留著舊 World 就收不到新世代」） |
| 純淨 7：沒有原地跟上的路 | 設計內（Q2=B，RC-NT28） |
| 設計 N1、N2：`Accepted()` 防護不一致、確認類上行用 `value_or(0)` | **修**（S6）：隱含請求拿掉後 `Accepted()` 的讀取也沒了；確認與 `DiffReset` 只在處理過值之後送（必定已綁定），改成直接取綁定的世代 |
| 設計 N4：註解過長 | **修**（隨 `NetModule.cpp` 那段改寫） |

### 5.2 主會話第 1 題：`Resync` 重送的競態是否列全

設計審查以「每幀的處理順序」把同一幀／同一次讀取的到達順序列成 19 種（全文 `review-*.txt` 與 dev_log〈S4〉）。結論：

- 主會話點名的三種：
  - (a) 標頭新世代＋舊世代訊息同一次讀取：已綁定時照常套用、幀末通知一次（G1、G6）；未綁定時舊 epoch 的記 `StaleEpoch`（G2）。
  - (b) 舊 World 已發的可靠訊息以新戳重送：舊 epoch 的記 `StaleEpoch`（G2、T10）；**本 epoch 的會把未綁定的 World 綁在舊世代——這是 B1，已修（G9、G9b）**。
  - (c) `Resync` 送出後世代又變：讀到它的 World 已換 → 清帳本、記 epoch、仍暫停，Client 看到新戳再送（G7b）；已回應、回應晚於新戳到 → 同 B1（G9b）；回應早於新戳到 → 合法綁在舊世代、之後通知，產品再換（設計內）。
- 其他：`Resync` 被拒送（下一幀再送；B1 的下限用 `newest` 也蓋住這一幀）、一幀內兩次換 World（只通知最新，X-9）、伺服器同一次讀到新舊兩則 `Resync`（OrderedReliable，不會反序）、新 Peer 與 `Resync(現在)` 同幀（不會發生：Client 只能從這個世代的戳得知它）、C10 `early` 與 `Resync` 同幀（G8）、`early` 未放出時換 World（RC-NT26）、暫停中寫的伺服器訊息（G4、C11）。
- 仍開著的一種：未綁定時寫的上行，伺服器在路上再換（設計 S1，Rc1：30 則收到 25 則）——已由 S4【3】關閉（G11）。

### 5.3 驗證

- S6 之後：見第 5.4 節末。
- 本機 net 全部 260/260、180406 個斷言（`s4-net-all-r2.txt`，S4 修正後）。
- S3 時：258/258、180018 個斷言（`s3-net-all.txt`）。

### 5.4 第二批與 S4【2】【3】的審查（S6，`43df5747a`、`b5cdc06be`、`d5feebe9b`、`e29a4a77b`）

設計審查 Opus／high（blocker 1、should 4、nit 6）；純淨 Code Review Fable／high（高 3、中 3、中低 2、低 4）。摘要：`review-s6-design.md`、`review-s6-pure.md`（證據資料夾）。

| 指摘 | 處理 |
|---|---|
| **設計 B-1（blocker）**：換段前約一個 RTT 內連上的 Client，`LegMovesOn` 進了 `heldUntilAsked`、outbox 清空，`MoveOnToNextLeg` 換 World，訊息隨舊 World 消失；它從沒綁定、收不到通知，跟不上下一段。X-10 的論證被 X-15 推翻 | **已重現**（`LegSwitchTests.cpp`「a Peer that connects right before the Match moves on」，`[pvp-legs-just-connected]`：`told->legs == 0`、900 幀後仍在另一段；`b1-before-fix.txt`；測試本身先不提交，差分在 `b1-failing-test.diff`，修法定了之後和修正一起提交）。**修法待決**：A（建議）Client World 綁定後 `MatchInfo` 的段和建 World 用的段不同就跟過去（遊戲層，不依賴【4】）；B Match 等所有 Peer 的 `heldUntilAsked` 清空；C Engine 對未綁定 World 綁到更新世代也通知（改 NT-13 第 3 條）。已轉主會話 |
| 設計 S-1＝純淨 3：新連線與換 World 後重建的 Peer 對 `PeerConnected` 時寫的訊息處理不一致；作者看不到 Peer 的狀態 | **待使用者決定**（S4【4】，`PeerConnected` 的時點）。已向主會話說明三種情況（第 1 種留、第 2、3 種丟並計數） |
| 純淨 1＝設計 N-5：`NetInbox::early` 只剩手寫封包走得到 | **待使用者決定**（推翻 #530 NT-12 第 7 條，排在【4】之後） |
| 設計 S-2：留著的訊息「排在前面、同通道照順序」沒有測試守 | **修**：G14 `[wg-g14-order]`（每幀一則編號訊息，要求前留著的與之後的都照寫的順序到）；突變 `wg-held-after-outgoing` |
| 設計 S-3：G13 只守「送世代 0」，沒守「根本不送」 | **修**：G13 加「未綁定時沒有一幀送過輸入」；突變 `wg-unbound-inputs-newest`（帶最新世代送，伺服器照收也抓得到） |
| 設計 S-4：核准頁多處過時 | **修**：狀態行、第 1 節 RC、5.1 表（純淨 1、設計 S1、純淨 5、設計 N1／N2）、5.2 末條、5.3 |
| 設計 N-1：NT-13 第 4 條「留到那時」寫得太寬 | **修**：只有沒要過的 Peer 留，要過別的世代的計數不送 |
| 設計 N-2：net 頁行號過時 | **修** |
| 設計 N-3：「下一個 tick」不精確 | **修**：改成「要求被讀到之後的第一個新 tick」 |
| 設計 N-4＝純淨 4 第 3 點：斷線時留著的 Client 訊息不計數 | **修**：沒有連線時計入 `clientMessagesUnsent` 並清空；G15 `[wg-g15-unsent]`；突變 `wg-waiting-unsent-uncounted` |
| 設計 N-6：獨立的伺服器訊息也扣到要求之後（replicon 的獨立訊息、Unity 的 RPC 不等） | **記限界**：RC-NT30 補一句，刻意（Peer 要求前不知道它鏡像哪個世代） |
| 純淨 4：兩條留存佇列沒有上限；flush 被拒就丟 | 上限：RC-NT30（同 RC-NT26 的處理，有點名情境再加）。flush 被拒：和一般送出一致（`clientMessagesRejected`／`reliableRejected` 計數、不重送，net 頁第 8 節「不重送」），不另做 |
| 純淨 5：遊戲用 `NetOutbox` 空當「已告知」的替身 | 和 B-1 同源，隨 B-1 的修法處理 |
| 純淨 7：上行的閘門散在三處、`Uplink` 退化 | **修**：`Uplink` 收成 `UplinkOf` 回傳連線；確認、`DiffReset` 不再 `value_or(0)` |
| 純淨 8：命名 | **修**：`ServerHost::GenerationOf`／`SetGeneration` → `AskedGenerationOf`／`SetAskedGeneration`；`SendUp` → `SendMirroredClientMessage`；測試的 `paused` 變數與訊息改 withheld（`[wg-g1-paused]` 等標籤是突變與文件的識別碼，照舊）。`Current`、`LosingLink` 照舊（本批前就有／測試內） |
| 純淨 11：測試結構 | **修**：連續空行。`LosingLink` 與 `FilterLink` 合一、「兩件事都到才跟」的測試副本、`epoch` 當替身：列後續（遊戲測試的整理） |
| 純淨 12：`kReplicaDropCount`、同一行兩個 `for`、`NewerGeneration` 只剩防禦 | 兩個 `for` **修**（拆成 `sendMessage` 與兩個迴圈）；`Count` 列舉值與 `NewerGeneration` 的角色：本批前的形狀，列後續 |
| 純淨 2：閘門是隱性狀態機 | **列後續**（顯式狀態；牽涉 `Current()` 三處呼叫，不在本卡） |
| 純淨 6、9、10：下一段算三次、`ServerHost` 存 replication 狀態、三元組三種形狀 | **列後續**（B-1 的修法可能改到第 6 項，屆時一起看） |
