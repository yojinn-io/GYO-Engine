# 合併前核准：World 世代的閘門（`v8-arch-gyo2-world-generation-gate`）

更新：2026-12-17。**狀態：第一批（Engine net）實作完成，審查前；第二批（object_fps_pvp）未動工。PR #527。**

宣告：[world-generation-gate-declaration.zh-Hant.md](world-generation-gate-declaration.zh-Hant.md)（修訂 1；使用者 2026-12-16「照建議，都核准」：Q1＝B′、Q2＝B、Q3＝A）。dev_log：[2026_12_17_gyo2_world_generation_gate.zh-Hant.md](../../../dev_logs/2026_12_17_gyo2_world_generation_gate.zh-Hant.md)。證據：`build/evidence/v8-arch-gyo2-world-generation-gate/`（主 checkout，git 不追蹤）。

要你定的事（第二批與審查完成後補齊）：

1. **第 1 節**：條文的最終文字（net 頁的第 3、8 節、NT-8、NT-13、RC-NT27、RC-NT28）。
2. **第 2 節**：和宣告的偏差。
3. **第 3 節**：判定的變更（T10、C11，已經過改判定的檢證）。

---

## 1. 條文的最終文字

- `docs/architecture/target/v2/net.zh-Hant.md`：
  - 第 3 節：網路協議版本 8。
  - 第 8 節〈World 世代與 resync〉改寫：閘門（綁定、較新世代不寫並計數）、伺服器暫停、通知看封包標頭、上行的世代、未綁定時再送 resync；丟棄理由加「較新世代」；範圍的限界拿掉「舊 World 收到新世代」一條。
  - NT-8 補 `NewerGeneration`（九個理由）；**NT-13（World 世代的閘門）**新增。
  - **RC-NT27**（沒有就地跟隨）、**RC-NT28**（Client World 保留中的伺服器訊息不因伺服器換 World 清掉，Client World 換掉時一起消失、不計數）新增。
- 宣告：第 9 節末句與 S7 的「Linux 完整突變重跑」照 2026-12-17 的突變原則改寫（HANDOFF `v8-arch-gyo2-1217-mutation-principle`）。

---

## 2. 和宣告的偏差

| # | 一句話 |
|---|---|
| X-1 | 8.3 的 S1 tick 0 案改在**既有連線上的新 Client World** 做，不是宣告寫的「新連線」：新連線沒有 RTT 樣本，結構每幀重送、和值擠同一個資料包，值永遠不會先到（實測）。兩個 S1 案都用三步延遲的連結。主會話 2026-12-17 同意（`-1217-527-stop-four`） |
| X-2 | G3 後半：停寫後再比（最後一則 Ping 還在路上） |
| X-3 | 新增 G8 `[wg-g8]`（殺 `nt-resync-epoch-not-kept`；Gate 加伺服器端的丟包過濾 `dropToClient`） |
| X-4 | 新增 RC-NT28（C11 改寫後浮出的限界） |
| X-5 | 突變目錄的增減（第 4 節） |
| X-6 | **綁定加下限**（S4 設計審查 B1＝純淨第 3 項）：宣告 5.1 寫「那則訊息的世代必定是伺服器那時的世代」，沒有考慮那個 World 已經換掉、而這個 World 已要了新的。未綁定的 Client World 收到比連線知道的最新世代舊的訊息，記 `StaleGeneration`、不綁定（G9、G9b；突變 `wg-bind-older-than-newest`）。NT-13 第 2 條照改 |
| X-7 | 宣告 5.1 的「知道的最新世代＝max（接受、信封、標頭），放在 `ClientSession`」：實作只取接受與標頭、每幀算出不存（`NewestGeneration`）。等價：信封的世代不大於承載它的封包的戳，`RemoteStamp` 只隨最新的 packetId 更新（`Connection.cpp:443-448`） |
| X-8 | 宣告 8.1 的 G7 拆兩案：G7（只判通知 {2, 3}，Client 不換）、G7-resync（判綁到 3、狀態相等；`wg-resync-any-generation` 的殺手） |
| X-9 | 通知可能跳號：一幀內看到兩次換 World 只發最新的（net 頁第 8 節註明；第二批不能假設通知連號） |

---

## 3. 判定的變更

主會話 2026-12-17 判定在已核准範圍內（Q2＝B「Client 留著 World 的 Engine 案例改成換 World」），照「改判定的檢證」走；申請書與檢證結果：`build/evidence/v8-arch-gyo2-world-generation-gate/t10-c11-judgment-change.md`。

- **T10**（`DiffReplicationTests.cpp`，`[sd-generation]`）：輸入改成伺服器換 World 後 Client 也換、連結兩方向三步延遲；判定不變，加前提「舊 World 在路上的值到了新 Client World 並被丟（`StaleEpoch > 0`）」。
  - 檢證者（Opus／high）：要修改——零延遲時舊值根本沒到，`[sd-generation]` 是空檢查（暫時突變 M3 抓不到）→ 改用延遲連結並加前提；改後 M1、M3 都抓得到。
- **C11**（`ChannelTests.cpp`）：輸入不變；判定從「清掉保留訊息並計 `StaleGeneration`」改成保留中照舊保留、新 World 的訊息沒到、伺服器 `serverMessagesPaused > 0`、伺服器 `serverMessagesSent == 0`、Client 的 `NewerGeneration` 不增加、收到＝交出＋丟＋保留中。
  - 檢證者：可採用，第 4 點要修——原本的「沒送」看的是 Client 端，Client 的閘門先丟了，「伺服器照送」（M1）抓不到 → C11、G4 加伺服器端的 `serverMessagesSent == 0` 與 Client 的 `NewerGeneration`；M1 收進目錄為 `wg-paused-sends`，killed。
- 8.3 已列的：S1 改兩案；R2 a 後半 Client 也換；`ToldLeg` 等遊戲端輔助、`[pvp-leg-rejected]`（第二批）。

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
- 證據：`s1-mutants.txt`、`s1-mutants-r2.txt`、`s3-mutants.txt`、`s3-mutants-r2.txt`、`s3-mutants-r3.txt`、`s4-mutants.txt`、`s4-mutants-r2.txt`。

---

## 5. 審查與驗證

（S4、S6 後補：設計審查、純淨 Code Review；主會話轉來的兩題——`Resync` 重送的競態是否列全（S4）、換 World 時 Engine 是否丟掉未交給連線的伺服器訊息（S6）。）

- 本機 net 全部 258/258、180018 個斷言（`s3-net-all.txt`）。
