<!-- batch: v2-gw-mut-filewatch -->
# 事前宣告：gateway 三條突變的缺口與 `os.file_watch` 的偶發失敗（`v8-arch-gyo2-gw-mut-filewatch`）

更新：2026-12-09。Owner：架構（GYO2 主會話開的任務卡）。**狀態：實作完成，等合併前核准**（突變 5／5 killed、file_watch 重複執行穩定、L1 run 48285096753 三平台 success；結果見 `docs/dev_logs/2026_12_09_gyo2_gw_mut_filewatch.zh-Hant.md`。使用者 2026-12-09 在 side chat 選「A：兩件合成一張小卡現在開」，HANDOFF `v8-arch-gyo2-1209-gateway-mutations-file-watch-card`；卡片指示：只動測試與突變清單、範圍明確，寫完宣告直接動工）。
來源：`rebuild-batch-plan.zh-Hant.md`〈後續小事〉第 142、144 行（同節第 312 行是同兩條 gateway 突變的較早紀錄）。

## 0. 根據、分段、時間估計

- 程式：`origin/gyo2` `29ae9e4b8`。
- **分段：下段**。只動測試（`tests/`）與突變清單（`games/object_fps_pvp/docs/mutations.json`），不動產品程式、Design Invariants、協議、資料格式、公開介面。第 3 節改一個測試的判定寫法（AGENTS §2.5），守的性質不變，第 4 節寫改判定的檢證。
  實作者：本卡（Opus／high）。設計審查與純淨 Code Review：Opus／high（試行分工：測試修正用 Opus；`pure-code-reviewer` 以 model 參數指定 opus）。檢證者：本卡（照實作者）。
- **時間估計**：4 小時（突變 1；file_watch 的修正與 Linux 重複執行 1.5；文件與 dev_log 0.5；審查與 L1 1）。超過 1.5 倍（6 小時）或單一問題超過 2 小時就停下回報。
- **停下回報的條件**：要改產品程式的行為；要改測試判定守的性質；第 2 節的測試補上後突變仍 survived（表示原因不是「沒等過保留期」）。

## 1. 先用例子講

- **gateway 突變**：一個玩家的 Client 當掉後又從別台機器連進來。新連線接管原來的角色，舊連線被伺服器關掉。舊連線晚一點才送來「斷線」，這個斷線不應該動到角色。
  突變 `pvp-gw-kick-old-removes-player` 把「接管時把舊連線從座位表拿掉」刪掉：舊連線的斷線晚到時，角色被當成「沒人控制」放進空座。空座保留期一到，角色就被移走，新連線手上沒有角色。
  現在的測試用出貨的規則，出貨的座位規則是「保留到比賽結束」（沒有 `hold_seconds`），所以空座永遠不到期，測試看不到角色被移走。
- **file_watch**：測試「關掉 watch 會結束它的執行緒」在開 watch 前數一次整個程序的執行緒數。前一個測試案的 watch 執行緒已經 join，但 Linux 的 `/proc/self/task` 還會多列一下；那一下剛好被數進「開之前」，之後消失，「關掉之後」的數字就永遠比「開之前」少 1，等滿 5 秒失敗（CI log：`CHECK( 1 == 2 )`，這個測試跑了 5.13 秒）。

## 2. 件一：`games/object_fps_pvp/docs/mutations.json` 的三條

I4-move 卡（#450）在基點 `99ef8dca5` 的完整重跑裡報的三條。

| 突變 | 結果 | 原因 | 修法 |
|---|---|---|---|
| `pvp-lobby-ui-not-drawn` | stale | `ClientWorld.cpp` 的 `world.units` 在 `29b557b09`（性能 HUD）折行，find 對不上 | **已在 #459（`e9256b762`，mutation-crlf 卡）照現在的折行改好**，`99ef8dca5` 沒有這個提交；`origin/gyo2` 上 find 命中 1 處（`ClientWorld.cpp:4267-4268`）。本批只實跑確認 killed，不改清單 |
| `pvp-gw-kick-same-endpoint-respawns` | wrong_failure | 測試抓到了：被殺在 `ReplaceTests.cpp:112`（基點行號，本批後 `:116`）「the user has 2 players」（舊角色進空座、又生一個新的）。`:113` 的 `PlayerOf` 取第一個找到的角色（舊的），所以不失敗；清單的 `expect`（`gave the user a new player\|respawned`）沒有包含 `:112` 這一句 | `expect` 加上 `the user has 2 players`。守的性質（同一個 user 只有一個角色、是原來那個）不變，`guards` 不動 |
| `pvp-gw-kick-old-removes-player` | survived | 見第 1 節。程式位置：`PvpWorld.cpp:1213-1221`（接管）、`:1189-1194`（斷線時把座位表上的角色放進 `released`）、`:1248`（沒人接手就 `vacate`）、`:1256-1269` `ExpireVacantSeats`（`hold_seconds` 到期才移走；沒有 `hold_seconds` 就不移） | 補測試，不改 gateway 程式：「world: a user's newer connection takes their player over…」（`ReplaceTests.cpp:39`）的 Match 與兩個 Client 改用 `HoldContent(0.0)`（`WorldTestSupport.hpp:497`，三端同一份內容，rules digest 一致）：不保留空座，舊連線的結束若把角色放進空座，角色在那一幀就離開。現有的檢查（`Peers == 1`、`PlayersOf == 1`、`PlayerOf == player`、`Controlled == player`）原樣保留，幀數不變 |

- 為什麼改內容而不是加一個新案：這個案守的就是「舊連線結束不動到被接管的角色」，出貨規則讓這件事看不到，改成保留期 0 才看得到；其餘步驟不變。
- 為什麼是 0 而不是「有限的保留期再多跑幾幀」（卡片原本的寫法，宣告初版用 0.25）：設計審查指出，0.25 要靠「舊連線在前 90 幀內就結束」這個沒被判定守住的前提；握手變慢時測試照過、突變卻悄悄變回 survived。保留期 0 時，舊連線的 Peer 消失（`ReceiveNet`）與 `PeerDisconnected` 在同一次呼叫，同一幀的 `SeatPlayers` 讀到、`ExpireVacantSeats` 讓角色離開，所以結尾的 `Peers == 1` 本身就保證那一幀已經過了。`WorldTests.cpp:421` 已用 `HoldContent(0.0)` 守「離開的 Client 帶走角色」。
- `HoldContent` 只改 multiplayer 端座位規則的 `hold_seconds`，HandInTests、ClientTests 已用同一個輔助函式。

## 3. 件二：`os.file_watch`「closing a watch ends its thread」

- 位置：`tests/common/os/FileWatchTests.cpp:285-300`（`#if defined(__linux__)`）。
- 現象：gyo2 run 48144220737 第 1 次的 linux-x64（job 147754062788）失敗一次，`:298` `CHECK( ThreadCount() == before )` 為 `CHECK( 1 == 2 )`，重跑通過。
- 原因（從 log 推）：
  - `:298` 的等待迴圈跑滿 5 秒（測試 5.13 秒），表示 `before` 是 2、之後一直是 1：`before` 數進了一個之後消失的執行緒。`:293`（開著時 `== before + 1`）沒有失敗，所以那個執行緒在開 watch 時還在、之後才消失。
  - 這個測試執行檔裡只有 watch 會開執行緒。前一個案（`a root removed while watched…`，Linux 跑 Polling 與 Native）結束時 join 了最後一個 watch 的執行緒；`pthread_join` 在核心清掉 tid 時就回來，任務從 `/proc/self/task` 消失要再晚一點（測試 `:295` 的註解已經寫了這件事，所以結尾才有 5 秒的等待；開頭的 `before` 沒有同樣處理）。
  - log 的 `CAPTURE(OS::ToString(backend))` 印成 `1`，**看不出是哪個 backend**；〈後續小事〉寫的「Polling」未確認。上面的機制兩個 backend 都會碰到，修法不分 backend。
- **別的平台**：macOS、Windows 沒有這一案（整案在 `#if defined(__linux__)` 裡；`tests/common/os/file_watch_mutations.json` 的 description 也寫「watch 的執行緒沒停」不從外面驗）。所以沒有三平台寫法要對齊，修的只有 Linux 這一案；不在本批新增其他平台的案。
- **修法**：不數整個程序，改記下開 watch 前 `/proc/self/task` 的 tid 集合 `before`，之後只看「不在 `before` 裡的 tid」：
  1. 開著時：不在 `before` 裡的 tid 恰好 1 個（watch 自己的執行緒）。
  2. 關掉後：等到不在 `before` 裡的 tid 為 0 個（5 秒上限照舊）。
  `before` 裡的執行緒之後消失，不影響這兩個數（只會讓整體變少，不會多出新 tid）。
- 選這個而不是「記下 watch 的 tid 再看它消失」：backend 沒有對外給 tid 或 join 狀態（`FileWatch.hpp:84-109` 只有 `Open`／`Drain`／`Backend`），為了測試加介面不合「不為測試改產品」；集合差的寫法用不到 backend 的內部，而且第 2 點同時抓到「關掉時另外留下別的執行緒」，和原本的整體數一樣嚴。

## 4. 改判定的檢證（AGENTS §2.5）

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| `FileWatchTests.cpp:293`（開著時） | 開一個 watch 恰好多一條執行緒 | 開 watch 期間，**開之前就在**的執行緒消失時，舊寫法會少算（假失敗），新寫法不受影響。嚴格說「`before` 裡的執行緒因 watch 而結束」現在看不到；但 `before` 只有主執行緒與已 join 的殘留，沒有可被藏住的對象 | 舊寫法下「watch 多開 2 條、同時另一條舊的消失」會被當成 +1 通過；新寫法數的是新 tid，會失敗 | 不需要（理由見放寬面） | Linux 容器重複執行（第 5 節） |
| `FileWatchTests.cpp:298`（關掉後） | 關掉 watch 會結束它的執行緒（不留下 watch 開的執行緒） | 同上：開之前就在的執行緒消失不再造成假失敗 | 舊寫法下「關掉時 watch 開了新的執行緒、同時一條舊的消失」會被當成相等通過，新寫法會失敗 | 不需要 | 同上 |
| `mutations.json` `pvp-gw-kick-same-endpoint-respawns` 的 `expect` | killed＝測試在預期的地方失敗 | 多認一句「the user has 2 players」（`ReplaceTests.cpp:112`）。它和原本的兩句守同一件事（同一個 user 不會因為新握手多出角色） | 無 | `:113`、`:116` 的原檢查不動 | 突變實跑 killed |
| `ReplaceTests.cpp:39` 這一案改用 `HoldContent(0.0)` | 新連線接管後，舊連線的結束不動到角色 | 無（原有檢查全保留） | 舊連線的結束若把角色放進空座，角色在那一幀離開，現在會失敗 | — | 突變 `pvp-gw-kick-old-removes-player` 由 survived 變 killed；原程式通過 |

殘留：新 tid 剛好重用 `before` 裡那條已消失執行緒的 tid 時，第 1 點會少算。Linux 的 pid 是循環配發，要繞過 `pid_max` 才會重用，不另外處理。

## 5. 驗證

- **先紅後綠**：
  - 件一：補測試前在 `origin/gyo2` 上跑 `pvp-gw-kick-old-removes-player`，確認 survived（重現）；補後確認 killed，原程式通過。
  - 件二：在 Linux 容器（docker context `gyo-linux`，不 bind mount）建 `gyo_os_file_watch_tests`，改前改後各把整個執行檔重複跑多次（整個檔，才會有前一案留下的執行緒；並行多份加負載），比較失敗數。改前自然發生的機率低、可能重現不出來，所以另做兩件：(i) 探針確認前提「`join` 回來後 tid 還列在 `/proc/self/task`」會發生；(ii) 故障注入：只在容器的副本裡，於 `before` 之前插一行 `std::thread([] {}).join();`，舊判定與新判定各建一份重複跑，比較失敗數（注入不進 repo）。
- **本機**：`ctest -L "cpu|shader"` 全過（macOS 上這一案編譯不到，Linux 的結果看容器與 L1）。
- **突變（D184）**：件一的 3 條必跑；改到的「a user's newer*」一案也是 `pvp-gw-kick-not-closed`、`pvp-gw-kick-no-handover` 的殺手（設計審查指出，全部突變清單比對只有這 3 條選到它），一起跑，共 5 條。件二改的這一案不是任何突變的殺手（`file_watch_mutations.json` 12 條的 `cases` 都沒有選到它），所以沒有相關突變要跑。
- **審查**：設計審查、純淨 Code Review（`pure-code-reviewer`，prompt 只給 git 範圍），都是 Opus／high。
- **L1**：draft 時手動 dispatch `cross-platform.yml`，三平台綠。
- 證據放主 checkout `build/evidence/v8-arch-gyo2-gw-mut-filewatch/`。

## 6. 不在本批

- 〈後續小事〉第 312 行的 `pvp-loading-ignores-waiting`（高負載的完整重跑沒被殺、單獨跑會被殺）：不在卡片範圍，留著。
- `CAPTURE(OS::ToString(...))` 在 doctest log 印成 `1`：file_watch 其他案與 `world_asset`／`image` 的測試也這樣寫，影響的是失敗時的診斷，不在本批；報告時列為後續。

## 7. 完成條件

宣告 → 件一、件二的先紅後綠 → 相關突變結果 → PR（base `gyo2`）L1 三平台綠 → 兩份審查處理完 → dev_log 與本批同一變更 → 合併前核准資料交主會話。
