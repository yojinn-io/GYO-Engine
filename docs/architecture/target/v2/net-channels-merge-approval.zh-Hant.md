<!-- batch: old-architecture-target-v2 -->
# 合併前核准：net 的通道登記機制（`v8-arch-gyo2-net-channels`）

更新：2026-12-17。**狀態：已合併（PR #530，merge `e9f223ef1`，使用者「照建議核准」，`-1217-merge-530`）。**

宣告：[net-channels-declaration.zh-Hant.md](net-channels-declaration.zh-Hant.md)（修訂 2；使用者 2026-12-13「照建議核准。」：Q1＝C、Q2＝A、Q3＝B）。dev_log：[2026_12_17_gyo2_net_channels.zh-Hant.md](../../../dev_logs/2026_12_17_gyo2_net_channels.zh-Hant.md)。證據：`build/evidence/v8-arch-gyo2-net-channels/`（主 checkout，git 不追蹤）。

要你定的三件：

1. **第 1 節**：條文的最終文字（宣告 4.9、4.11 的草稿，已寫進 net 頁）。
2. **第 2 節**：和宣告的偏差（宣告第 13 節 X-1～X-12）。
3. **第 3 節**：判定的變更（`[nc-dropped]` 一處，已經過改判定的檢證）。

---

## 1. 條文的最終文字

- `docs/architecture/target/v2/net.zh-Hant.md`：
  - 第 2、3、4、5、7、8 節改寫：五種可靠性與每條通道的重送設定、協議版本 7、`Superseded`、同步的四條通道與產品通道表、訊息選通道、要的結構（`structureOwed`）、`Independent`、epoch 保留。
  - NT-1、NT-3、NT-8 補句；**NT-12（通道的分工）**新增，七條。
  - **RC-NT22～26** 新增（宣告寫的 RC-NT20～24 和 #499 E-b 撞號，改號）。
- 宣告第 7 節末句（合併前完整重跑）改成 2026-12-17 的突變原則。

---

## 2. 和宣告的偏差

全文在宣告第 13 節。摘要：

| # | 一句話 |
|---|---|
| X-1 | S1 先做，S0 的失敗測試之後在舊路由上確認失敗 |
| X-2 | 結構被拒時多一個 `structureOwed`，下一 tick 一定送結構更新（C9b） |
| X-3 | C3：NT-E8 不連帶 NT-E1（宣告的前提錯了） |
| X-4、X-5 | C6 跑五種；多 C9b、C2b |
| X-6 | RC-NT20～24 改號成 22～26 |
| X-7 | **C8 移到差分修正卡**：在 gyo2 `964d02740`（本卡之前）上本來就會失敗，是 #499 差分機制的既有缺陷（證據 `c8-*`；測試 `c8-test.patch`、突變 `c8-mutants.json`）。主會話 2026-12-17 選 B |
| X-8～X-10 | Peer 離開計 `earlyDroppedWithPeer`；`resendFactor` 用 double；C1 重送改確定性測試 |
| X-11 | 突變目錄的增減 |
| X-12 | 審查後加的行為：`early` 有上限、resync 被拒送時重送、對方送錯方向照樣讀出計數、序列不可靠滿時讓出最舊的 |

---

## 3. 判定的變更

`tests/common/net/ClientMessageTests.cpp` 的 `[nc-dropped]`「別的 client epoch」：
- 原判定：`epoch + 4` 的訊息 StaleEpoch == 1。
- 新判定：StaleEpoch == 0、World 收不到、`NetInbox::early` 有 1 件。
- 改判定的檢證者（Opus／high）：新判定可採用；申請書第 1、2、4 項照意見改（`build/evidence/v8-arch-gyo2-net-channels/nc-dropped-judgment-change.md`）。檢證者的突變中 M9（順序）存活 → 加 C10b 與 `nch-early-after-new`；M7（保留中被帳本追過時不計數）存活，維持「未驗證」（理由在申請書第 4 項）。

其他既有測試只改登記的寫法與通道常數，判定不變。

---

## 4. 審查與驗證

### 4.1 設計審查（Opus／high）：blocker 0、should 6、nit 4

| # | 指出 | 處置 |
|---|---|---|
| S1 | `nch-wrong-channel-accepted` 與 `-server` 的 expect 對調了 | 換回 |
| S2 | `nc-stale-epoch-taken` 在新路由下會存活 | 改由 C10 守（`nch\-c10\-older`） |
| S3 | `nch-reliable-not-popped` 會死在沒有 tag 的 `REQUIRE(run.drained)` | 該 REQUIRE 加 tag `[nch-c1-drained]`，expect 收它 |
| S4 | 兩條突變死在 control 的 `REQUIRE` | control 加 tag `[nch-control]`，expect 收它 |
| S5 | 宣告的 `nch-unordered-no-dedup`、`nch-seq-reliable-not-resent` 沒做；dev_log 數錯 | 補上（C1 加 `DecodeFailed == 0`）；dev_log 改正；宣告 X-11 記併掉的兩條 |
| S6 | `ServerMessage` 的註解說同一通道保序，但 `Independent` 會越過 | 註解與 net 頁第 8 節寫明，建議需要順序的給自己一條通道 |
| N1 | net 頁「讀 2 號通道」過時；「三種共用 reliableWindow」不對 | 改正（`SequencedReliable` 收方沒有窗） |
| N2 | 三個小偏差沒記 | 宣告 X-8～X-10 |
| N3 | 四處 include 順序 | 改正 |
| N4 | resync 沒清 `structureOwed` | 清掉 |

### 4.2 純淨 Code Review（Fable／high）

| # | 指出 | 處置 |
|---|---|---|
| H1 | `NetInbox::early` 沒有上限；resync 被拒送就遺失 | 每 Peer 最多 `inboxCapacity`（C10c、`nch-early-unbounded`）；拒送時保留 pending 下一幀再送。**重送這條沒有測試**：要讓 Client 的 confirm 佇列剛好滿，無法穩定重現，記為未驗證 |
| M1 | 種類的分支散在 `Connection` 各處 | 部分：`Deliver` 的 switch 列全、`HasReceiveWindow` 取代 `window.empty()` 代理判斷。改成每種一個策略物件的重構列為後續 |
| M2 | `SequencedUnreliable` 較新的完整訊息被較舊的碎片擋住 | 修：滿時讓出最舊的（`[nch-c1-seq-newest-wins]`，修正前失敗；`nch-seq-full-rejects-newest`） |
| M3 | `SequencedReliable` 送方保留並重送舊訊息 | 不改：照 lightyear（`crates/transport/transport/src/channel/send.rs:128`，同一個 reliable sender）。net 頁第 4 節寫明 |
| M4 | 通道編號解析兩次；`NetService.cpp` 引用 `NetModule.hpp` | 修：`Check` 用登記時的 `channelIndex`；常數搬到 `NetService.hpp` |
| M5 | 登記 API（兩個相鄰字串、`Independent` 複製替換） | 後續：改成 options struct 會動到所有登記處，另做 |
| M6 | 自己的通道表靠位置 | 修：`SyncChannelSettings()` 以常數為索引、優先度具名、上限用 `kMaxChannels` |
| L1 | `NetChannel` 重複 `ChannelSettings` 的欄位 | 不改：`NetChannel` 是產品看到的介面（名字、方向），`ChannelSettings` 是傳輸層的；預設值改成取自 `ChannelSettings{}`，不再各寫一份 |
| L2 | `resendFactor` 沒驗證，轉 `NetTime` 可能未定義 | 修：NT-E8（產品通道）、`Connection` 斷言、double 內計算並夾住 |
| L3 | 反方向與沒人讀的半邊不讀、不計數 | 修：讀出並計 `Malformed`（C5b、`nch-wrong-way-unread-*`） |
| L4 | Client 的 `heldMessages` 沒有上限（結構那條停住時成長） | 後續：對端是受信任的伺服器，列為低 |
| L5 | 雜湊文字用分隔符串接，通道名含 `:`、`;` 時兩張表可能串出同一段文字 | 後續：改成長度前綴會動協議雜湊（要再升版本），另做 |
| L6 | `DeliverUnordered` 每次 `Pop` 掃整個 window | 後續（成本，實際影響低） |
| L7 | 交付函式的名字不在同一條軸上等命名 | 部分：改名 `DeliverOrdered`、`DeliverSequencedReliable`；`InMessage` 改 enum、`kDropReasonCount` 等留後續 |
| L8 | `ReceiveClientMessages` 過長 | 後續（拆成解析、分類、清掉離線 Peer 三個函式） |
| L9 | 測試：wire kind 用裸數字、`RawClientMessage` 兩份、ChannelKindTests 沒測 inbox 滿與 u16 回繞、遊戲端通道表重複九處 | 部分：補 `SequencedUnreliable` 滿時的測試（M2）；其餘後續 |
| L10 | `ChallengeOf` 的寫法 | 改成讀 `Sha256Digest` 前 8 位元組（big-endian），值不變；出處是研究頁的〈後續小事〉表 |

### 4.3 驗證（本機 Mac Intel，`test` preset；證據 `build/evidence/v8-arch-gyo2-net-channels/`）

- `gyo_net_tests` 全部：243/243 案例、177129 個斷言（`net-all-r1.txt`）。
- ctest（`cpu|shader` 標籤、名稱含 `object_fps_pvp` 或 `net`）：37/37 通過（`game-ctest-r1.txt`）；gpu 的 `object_fps_pvp.main`、`main_connect`：2/2 通過（`game-main-gpu-r1.txt`）。
- 突變（這輪新增、改過的 16 條）：16/16 killed（`mutants-r1.txt`）；C10b 的 `nch-early-after-new` killed（`nch-early-after-new-killed.txt`）。
- 已知限制：RC-NT22～26（net 頁）；M7（保留中被帳本追過時不計數）、resync 拒送重送未驗證。
- 突變佇列卡（Linux，`nch-530`，head `22464b4b9`）：12-17 原則選出的 45 條，killed 44、survived 0、build_failed 1（`nch-unordered-waits` 的 replace 還用舊名 `DeliverReliable`，改成 `DeliverOrdered` 後本機 killed：`nch-unordered-waits-r2.txt`；佇列卡重跑這一條）。結果在主 checkout 的 `build/evidence/nch-530/summary.txt`。

---

## 5. 合併條件

| 條件 | 狀態 |
|---|---|
| 核准頁無待決 | 第 1～3 節是要你知道的最終文字、偏差、判定變更；沒有待你選的事 |
| L1 綠 | run 50019743449（`22464b4b9`）：linux-x64、windows-x64、macos-arm64 全部成功，CI gate 成功。merge gyo2 後 run 50035244193（`12a09fc36`）三平台與 CI gate 也全部成功；之後只改本頁 |
| 突變已交佇列卡 | 45 條全部 killed：`22464b4b9` 上 44 條，build_failed 的 `nch-unordered-waits` 修正後在 `12a09fc36` 重跑 1/1（`build/evidence/nch-530/`、`nch-530-fix/`） |
| merge-tree 乾淨 | gyo2 合入 #517（clock sync 的 `RttSamples`）後，本分支 merge origin/gyo2（`fa0660896`，`Connection.cpp` include 一行衝突，兩邊都留）；merge 後 `gyo_net_tests` 246/246、ctest（`cpu\|shader`，`object_fps_pvp`、`net`、`world_time`）45/45、gpu main 2/2（`*-r2.txt`）。協議版本與 `Kind` 沒被別張卡動到 |

後續（不在本卡）：M1（`Connection` 種類策略化）、M5（登記 API 改 options struct）、L4、L5（雜湊改長度前綴，要升協議版本）、L6、L8、L9 其餘、M7 未驗證、resync 拒送重送未驗證；C8 在差分修正卡。
