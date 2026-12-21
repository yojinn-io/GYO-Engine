<!-- batch: 2026_12_17_gyo2_net_channels -->
# 2026-12-17 net 的通道登記機制（`v8-arch-gyo2-net-channels`）

Owner：任務卡「net 通道登記機制」（GYO2 主會話開）。分支 `claude/gyo2-net-channels-b64fac`（開向 `gyo2`）。作者 Opus 5.5／high。宣告：[net-channels-declaration.zh-Hant.md](../architecture/target/v2/net-channels-declaration.zh-Hant.md)（修訂 2），實作後的偏離在宣告第 13 節。

## 前提

1. 動工前核准：使用者 2026-12-13「照建議核准。」（Q1＝C 五種可靠性、Q2＝A 本卡做 independent、Q3＝B 遊戲兩條通道）。動工等 #510（含 #499 E-b）合進 gyo2；主會話 2026-12-17 通知可以動工。
2. 基礎：merge `origin/gyo2`（`964d02740`，含 #510 的 `8862974ee`）＝`5c049cc5c`，不 rebase。
3. 估時 50 h，停止門檻 75 h；單一問題超過 2 h 就停下回報。
4. 算力：Mac（Intel，`test` preset，`build/target/_build/test`）；L1 三平台由 CI 跑。沒有用 Linux 主機。
5. 突變照主會話 2026-12-17 的原則：只跑改動行上的、本批新加或改過的、殺它的測試本批被改過的；只跑 net 這一層；交突變佇列卡，合併不等結果。宣告第 7 節末句（合併前完整重跑）已刪、改寫成這條。

## S1 傳輸層：五種可靠性與每條通道的重送設定（`ce8defc1d`）

- `ChannelKind` 加 `UnorderedReliable`、`SequencedUnreliable`、`SequencedReliable`（照 lightyear `ChannelMode`）；`IsReliable`、`IsSequenced`。新的丟棄理由 `Superseded`。
- 重送設定從 `ConnectionSettings::resendMinDelay` 移到每條通道（`ChannelSettings::resendFactor`、`resendMinDelay`，照 lightyear `ReliableSettings`）。重送延遲在 double 裡算，各平台相同。
- 新檔 `ChannelKindTests.cpp`（C1，ctest `net.channelkind`）：三種新可靠性各一案、有序可靠照舊一案，加上逐條通道的重送時間。重送那案改寫成手遞 datagram 的決定性測試：RTT 100 ms；1 號（floor 100）在 150 ms、2 號（factor 3）在 300 ms、0 號（floor 400）在 400 ms 重送。
- 和宣告的順序不同：S1 先做（S0 的測試要 S1 的型別才編得過），S0 的失敗測試之後在舊的路由上跑過、確認失敗（偏離 X-1）。

## S0 失敗的測試

C2（伺服器訊息的片丟了擋住結構）、C9（結構被拒時訊息帶舊的結構 tick）、C10（新 Client World 第一幀的訊息被 resync 擋成 StaleEpoch）在舊的路由上都失敗。證據 `build/evidence/v8-arch-gyo2-net-channels/s0-*`。

## S2 net：同步的四條通道、產品通道表、訊息選通道

- 通道：0 `kStructureChannel`（S→C 有序可靠，優先度 1）、1 `kValuesChannel`（S→C 不可靠）、2 `kConfirmChannel`（C→S 有序可靠，優先度 1：Confirm、Resync、DiffReset）、3 `kInputsChannel`（C→S 不可靠），4 起產品通道。舊的 `kReliableChannel`、`kClientMessageChannel` 拿掉。
- `NetProductOptions::channels`（`NetChannel{name, kind, direction, priority, resendFactor, resendMinDelay}`）；`NetService::ChannelIndex`、`TransportHash`。
- `Configure`：NT-E8（名字空、重名、超過 255 條）；傳輸的通道＝四條同步的＋產品的。`Check`：NT-E7（訊息的通道不存在或方向不對）。協議雜湊＝登記雜湊（訊息帶 `:ch=`、`:independent`）＋傳輸雜湊；協議版本 6→7。
- `ServerMessage<M>(name, channel, codec, recipient)`、`ClientMessage<M>(name, channel, codec)`；`NetEntry::Independent<M>()`。
- 結構被拒時訊息要本 tick 的結構，帳本記 `structureOwed`，下一 tick 照樣送一則（空的也送）。宣告只寫「本 tick」；改變互相抵消時就不會再有那個 tick 的結構更新，訊息會永遠等著，所以加 `structureOwed`（偏離 X-2、C9b）。
- Client：先讀結構通道，再讀每條 S→C 產品通道，訊息放進 `heldMessages` 等結構；wire id 登記的通道不是它到的那條 → Malformed。換世代時清掉的 `heldMessages` 計 StaleGeneration。
- 伺服器：比帳本新的 epoch 的 Client 訊息放 `NetInbox::early`，帳本跟上後先交出；Peer 先斷了計 `earlyDroppedWithPeer`。
- `ChallengeOf` 改讀 `Sha256Digest` 的前 8 bytes（big-endian）。
- 既有測試的遷移只改登記的寫法與通道常數，判定不變；唯一改判定的是 `[nc-dropped]`（下一節）。

### 測試

- `ChannelTests.cpp`（ctest `net.channel`）：C2、C2b、C3、C4、C5、C6（五種通道都跑，偏離 X-4）、C9、C9b、C10、C10b、C11、C12。
- `DiffReplicationTests.cpp`：C7（值與差分只走值的通道）。
- 途中的修正：
  - C3：宣告寫 NT-E8 連帶 NT-E1，實際上 `Configure` 的 NT-E8 讓 Product 建不起來，走不到 NT-E1。拿掉那條檢查，NT-E1 的訊息維持原文（偏離 X-3）。
  - C11 第一版：Blob 和結構同一個 datagram 被一起丟掉。改成 150 個實體、丟包規則放過帶訊息通道的 datagram；新 World 的 tick 從頭開始讓 StaleGeneration 變 2，丟包規則改成一開始就鎖住。
  - C10 曾試過用 raw resync 讓帳本超過保留的訊息：Client 自己的訊息也跟著變 StaleEpoch，件數混在一起，撤回。

### `[nc-dropped]` 的改判定

- 原判定：`epoch + 4` 的 Client 訊息 5 幀後 StaleEpoch == 1。新行為（宣告 4.5 S4）保留它，判定失敗（`build/evidence/v8-arch-gyo2-net-channels/nc-dropped-before-change.txt`）。
- 照宣告第 8 節停下、寫五項，交改判定的檢證者（Opus／high，general-purpose）。新判定：StaleEpoch == 0、`Arrived().empty()`、`NetInbox::early` 有 1 件、StaleGeneration == 1。
- 檢證者：新判定可採用；五項的第 1、2、4 項要修（「都會計數」只在有計數的路徑成立；保留沒有上限；伺服器換 World 時保留的消失不計數）。突變 M1～M9 中 M7（追過時不計數）、M9（保留的排在新讀的後面）全 suite 存活。
- 處理：申請書照意見改（`nc-dropped-judgment-change.md`）；為 M9 加 C10b `[nch-c10b-order]` 與突變 `nch-early-after-new`；M7 維持「未驗證」；沒有上限、換 World 時消失寫進 RC-NT26。

### C8 移出（偏離 X-7）

- C8（C→S 亂序時要整份 Trail）在本卡的程式上失敗：帳本實體 1 askedWhole 2、cursors 0、confirmedStamp 1065，ClientAsked 0，Client 不收斂。
- 在 gyo2 `964d02740`（本卡之前）上跑同樣的情境，失敗的數值相同：#499 差分機制的既有缺陷，不是通道造成的。推測原因：DiffReset 之後，更早送出的 part 的確認把 confirmedStamp 推過 Trail 的改動，候選迴圈看到沒有改動，不送整份。
- 問主會話，選 B：本卡拿掉 C8 與 `nch-diffreset-own-channel`，另開差分修正卡。測試存成 `build/evidence/v8-arch-gyo2-net-channels/c8-test.patch`（本卡合併後 `git apply`），突變 `c8-mutants.json`。

## S3 遊戲遷移

- 新檔 `games/object_fps_pvp/include/object_fps_pvp/world/NetChannels.hpp`：兩條兩個方向的有序可靠通道。`object_fps_pvp.MatchFlow`（HandInCarried、CarriedReceived、CarriedOut、LeaveMatch、LeftMatch）、`object_fps_pvp.ItemRequests`（ItemRequest、ItemRequestResult）。
- 登記改在 `CarriedWire.cpp`、`ItemRequests.cpp`；建 `NetProductOptions` 的十處（`client_main.cpp`、`match_main.cpp` 與測試）加通道表。

## S4 文件

- `net.zh-Hant.md`：第 2、3、4、5、7、8 節改寫；NT-1、NT-3、NT-8 補；NT-12 新增；RC-NT22～26（宣告的 RC-NT20～24 和 E-b 撞號，改號，偏離 X-6）。
- 宣告：第 7 節末句改成新的突變原則；第 13 節記實作後的偏離。
- 突變（`net_mutations.json`）：find 對不上的 6 條照原意改寫、`expect` 不變（`nt-resend-no-rtt`、`nc-wrong-channel`、`nc-hash-without-client`、`nc-envelope-malformed-not-counted`、`nc-stale-generation-taken`、`nc-stale-epoch-taken`）；新增 `nch-*` 24 條：宣告第 7 節 24 條中的 19 條，加 `nch-sequenced-older-delivered`（併宣告的兩條 seq-keeps-old）、`nch-structure-not-owed`、`nch-early-peer-gone-uncounted`、`nch-wrong-channel-accepted-server`、`nch-early-after-new`。宣告的 `nch-unordered-no-dedup`、`nch-seq-reliable-not-resent` 這時漏做，設計審查指出後在 S5 補上；`nch-diffreset-own-channel` 隨 C8 移出。

## 驗證

- 本機（Mac Intel，`test` preset），證據在 `build/evidence/v8-arch-gyo2-net-channels/`：
  - `gyo_net_tests` 全部：240/240 案例、176914 個斷言通過（`net-all.txt`）。
  - 遊戲 ctest `object_fps_pvp`：cpu 的 17 個通過（`game-ctest.txt`）；gpu 的 `object_fps_pvp.main`、`main_connect` 在 Client 執行檔建好後另跑，2/2 通過（`game-main-gpu.txt`）。
  - C10b 的突變 `nch-early-after-new`：C10b 失敗，killed（`nch-early-after-new-killed.txt`）。
- 審查與 L1 見 S5。

## S5 審查與修正

- 設計審查（Opus／high）：blocker 0、should 6、nit 4。純淨 Code Review（Fable／high）：H1、M1～M6、L1～L10。處置全表在核准頁第 4 節。
- 程式的修正：
  - `NetInbox::early` 每個 Peer 最多 `inboxCapacity` 則，超過計 `StaleEpoch`（H1；C10c）。
  - Client 的 resync 被自己的連線拒送時保留 `resyncPending`，下一幀再送（H1）。
  - 對方送到自己只送不收的通道（net 的兩條、反方向的產品通道），照樣讀出並計 `Malformed`（L3；C5b）。
  - `SequencedUnreliable` 組裝位置滿時讓出最舊的那則（M2；C1 的 `[nch-c1-seq-newest-wins]`，修正前在 `REQUIRE` 失敗）。
  - net 自己四條通道的常數、優先度與 `SyncChannelSettings()` 搬到 `NetService.hpp`，`NetService.cpp` 不再引用 `NetModule.hpp`；`Check` 用登記時解析好的 `channelIndex`（M4、M6）。
  - `resendFactor` 不是有限非負數時 NT-E8；`Connection` 斷言之，延遲在 double 裡算並夾住（L2）。
  - resync 清掉 `structureOwed`（N4）；`Deliver` 的 switch 列出全部種類；`DeliverReliable`→`DeliverOrdered`、`DeliverSequenced`→`DeliverSequencedReliable`；`HasReceiveWindow`、`kMaxChannels`。
  - `Independent` 與 `ServerMessage` 的註解寫明同通道會越過（S6）；include 順序（N3）。
- 突變目錄：設計審查 S1～S4 的 expect／cases 修正；補宣告漏的 2 條與修正後的 4 條（`nch-seq-full-rejects-newest`、`nch-wrong-way-unread-server`、`nch-wrong-way-unread-client`、`nch-early-unbounded`）；find 對不上的 4 條照原意改寫。共 252 條，`nch-*` 30 條。
- 驗證：
  - `gyo_net_tests` 全部 243/243、177129 個斷言（`net-all-r1.txt`）。
  - 這輪新增、改過的 16 條突變 16/16 killed（`mutants-r1.txt`）。
  - 交突變佇列卡的 45 條（Linux）：killed 44、build_failed 1。`nch-unordered-waits` 的 replace 沒跟著改名（我只檢查了 find 唯一，沒檢查 replace 編得過），改正後本機 killed。
  - ctest（`cpu|shader`，名稱含 `object_fps_pvp` 或 `net`）37/37 通過（`game-ctest-r1.txt`）；gpu 的 `object_fps_pvp.main`、`main_connect` 2/2 通過（`game-main-gpu-r1.txt`）。
