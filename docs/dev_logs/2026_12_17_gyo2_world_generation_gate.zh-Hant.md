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
