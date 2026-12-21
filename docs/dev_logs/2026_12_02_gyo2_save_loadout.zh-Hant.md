<!-- batch: 2026_12_02_gyo2_save_loadout -->
# 2026-12-02 存檔批——Client 存檔、聯機上繳與結算回傳、斷線保留座位、撤掉 Gateway D7（`v8-arch-gyo2-save-loadout`）

Owner：存檔批任務卡（GYO2 主會話開）。分支 `claude/gyo2-save-loadout`（開向 `gyo2`，draft PR #404）。#406（`v8-arch-gyo2-disconnect-keep-seat`，斷線保留座位、自動重連、主動離開）照 Q7 A 併進本批，當成第 3 步的 K1～K5。模型／檔位：宣告 Opus／high；實作第 1 步、第 2 步、第 3 步 3a～3c Opus／high（general-purpose），第 4 步 Opus／medium；局部純粹 Code Review Fable／high（`pure-code-reviewer`）；宣告的敵對式檢查 Opus／high（脈絡分離）；K4（文件、突變維護、本紀錄）Opus／medium。

**狀態**：K1～K4 做完。~~K5（實測重開時間、定 `hold_seconds` 的出貨值）等 Linux 主機可用後再做~~——**2026-12-04 使用者取消 K5**，出貨值改成「保留到這一局結束」（`v8-arch-gyo2-seat-hold-until-round-end`，推翻 #406 第 9.4 節）。PR 等合併前核准。

## 為什麼

物品統合（`inventory-integration-declaration.zh-Hant.md`）把「身上」定成 S7 的一份清單，I1 只做了 Match 端的入口（照清單生成物品），沒有人填它。使用者定：存檔放 Client，單機與聯機共用；分「身上」與「倉庫」；聯機進場把「身上」交給 Match、等 Match 回覆收到才從存檔刪；結算時 Match 傳回、Client 寫；中途退出＝死亡＝全丟；拿掉 Gateway D7 的存檔服務（HANDOFF `v8-arch-gyo2-save-loadout-rules`）。Client → Match 的可靠訊息 net 沒有，所以第 1 步先補 net 的機制（決策點 A1）。之後使用者推翻「斷線就刪玩家、物品一起刪」，改成斷線保留座位（`-disconnect-keep-seat`），由 #406 寫宣告、併進本批。

## 經過

宣告：[save-loadout-declaration.zh-Hant.md](../architecture/target/v2/save-loadout-declaration.zh-Hant.md)（修訂 1～10 的經過在宣告開頭；實作紀錄在第 16、18 節，#406 併入的設計在第 17 節）。#406 的宣告在 `claude/gyo2-disconnect-keep-seat`（head `6eef0154`，修訂 6）。

| 步 | commit | 內容 |
|---|---|---|
| 宣告 | 8953091b → 3fb1ef6e | 事前宣告、決策點 A1、B2、C1、D2、E1、G1，敵對式檢查（blocker 5 全修），修訂 8（B1 解除、商人另開一批、斷線保留座位的方向） |
| 動工前核准 | af53a569 | `-save-loadout-approved`（修訂 8，六個決策點） |
| 第 1 步 net | 0a8822ca → 05eb11b2 | `ClientMessage`／`FromPeer`、協議版本 6；局部純粹 Code Review 的修正（專用通道、First 段的收件） |
| #406 併入 | 791d639f、0bd7582e、da926264、7f8b9ef5 | 秒數放設定檔（`-keep-seat-seconds-in-config`）、修訂 10、併入部分的核准（`-save-loadout-keep-seat-approved`） |
| 跟上 gyo2 | 904e6552 | merge `origin/gyo2`（I2 #401、B2 #394、#402） |
| 第 2 步 | fe0012c0 | `save.json`（身上、倉庫、戰績、`entry`）、單機讀寫、`CarriedRefusal::index`、`CarriedOf`、模式規則表 `result` |
| 第 4 步 | 0895d79a | 撤掉 D7（C++、Go、測試、突變），大廳戰績改讀本機存檔 |
| 出貨值 | c5b50c6f | `hold_seconds` 的出貨值在 K5 前是 0（`-save-loadout-hold-seconds-placeholder`） |
| 第 3 步 3a | 36d0afe2 | 上繳協議（`TakeHandIns`、`SeatHandedIn`、`SettleRounds`、`EndRound`）、Client 的上繳與寫檔、聯機戰績、`client.json`／`match.json`、`MatchInfo.matchId` |
| 第 3 步 3b（K1） | 9216aff8 | `seat` 表、空座位與保留、`ExpireVacantSeats`、`Depart`、接手等上繳確認、`LeaveMatch`／`LeftMatch` |
| 第 3 步 3c（K2、K3） | 8f447ab9 | `ResumeMatch`、`entry` 帶過重連與死亡數、主動離開「この対戦を離れる」、`AbandonEntry`、座位的兩行 log |
| K4 | 本變更（未提交） | 文件同步、四件（實際六件）突變的 find、本紀錄 |
| 跟上 gyo2（二） | 52bbb907 | merge `origin/gyo2` `49de83e5`（#421 安全屋第一期 E1 遠征、#384 換武器） |
| 跟上 gyo2（三） | 87644fae | merge `origin/gyo2` `6f95a527`（#422 地圖就是地圖：模式拆成共通規則／兩端／隊伍規則），`result`、`seat` 搬進新的規則分層 |
| 保留到一局結束 | 559d63b8 | 取消 K5；`seat` 的 `hold_seconds` 可省略＝保留到這一局結束（出貨省略），存檔 `entry` 與 `ResumeMatch` 跟著（存檔批宣告修訂 12、第 18.3 節；#406 修訂 8） |
| 跟上 gyo2（四） | f1f2a791 | merge `origin/gyo2` `f53d4ba1`（#410 第三人稱持握等） |
| 跟上 gyo2（五） | b6730d28 | merge `origin/gyo2` `fe9299fc`（#425 移動屬性分兩邊、#430、#417），`rulesDigest` tag 升 `rules/8` |

## 做了什麼

- **net**（第 1 步，Engine）：遊戲登記的 Client 訊息 `NetEntry::ClientMessage<M>`，伺服器收到 `FromPeer<M>{peer, userId, message}`；走自己的 Ordered Reliable 通道 `kClientMessageChannel = 2`；伺服器在 `Main`／`First` 的 `ReceiveClientMessages` 讀、同一幀的 `PreUpdate` 交給 World；不重送（送不出去只計數，要送到由產品重送）；舊世代、舊 epoch、讀不了的丟掉並計在 Peer。協議雜湊以 `cm:` 收 Client 訊息；`kNetProtocolVersion` 5 → 6。net 頁第 8 節「Client 訊息」。
- **Client 存檔**（第 2 步）：`<資料目錄>/save.json`，version 1：`carried`（身上，每件＝S7 的一件）、`stash`（倉庫，沒有格）、`record{games, deaths}`、聯機的 `entry`。讀不了不讓進場、不覆蓋那個檔。舊的 `solo-save.json` 不讀不搬。單機：進場讀、被拒的件移倉庫、撤退時照模式的 `result.write_back` 寫回（`sandbox` 不寫回＝這局不改存檔）。
- **聯機**（第 3 步）：內容比對通過 → 先寫 `entry` → 上繳 `HandInCarried`（照 `client.json` 的 `hand_in` 重送）→ 收據 `CarriedReceived` 時清空「身上」、局數 +1；Match 等清單才入座（逾時照 `match.json`）、清單用一次；結束時 `SettleRounds` 回傳 `CarriedOut`，已結算的 `request` 再上繳時重送原結果。
- **斷線保留座位**（K1～K3）：斷線的角色留在空座位（輸入歸零）、保留 `seat.hold_seconds`；同一個 `request` 上繳＝接手原角色；保留逾時、主動離開、新的 `request`、結算時還掉線＝`Depart`（先刪物品再刪角色），離開後 admission 拒絕「left the match」。Client 的 `ResumeMatch` 只在 `Timeout`（或上繳放棄）與啟動時有 `entry` 兩個入口；`ClosedByRemote` 仍不重連。主動離開：選單「この対戦を離れる」→ 先寫檔（清 `entry`）→ `LeaveMatch` → `LeftMatch` 或上限。
- **撤 D7**（第 4 步）：Go 的 `services/saves/`、gateway 的 `GET /v1/saves/me`、`--saves`；Match 的 `PlayerSave`、`SaveSync`、`MatchSaves`。`--saves` 現在是未知參數（ctest `object_fps_pvp.match_saves_unknown`）。
- **K4 的文件**：net 頁（第 8 節「Client 訊息」、第 7 節的通道與登記、第 3 節協議版本 6 與沿革 5、6、NT-1／3／6、RC-NT14）；gateway 宣告（D7 撤回、saves 相關各行標註）；game-flow 宣告（P7、3.3、3.4、第 8 節 RC-SAVE1～3、修訂 10）；Gateway 交接說明第 4 節（自動重連的條件、座位保留、存檔）；模式配置宣告（`result`、`seat`）；統合宣告 S7 的定義者欄（修訂 13）；v2 README 的 dev_log 清單。

## 決定（HANDOFF 代號）

- 方向：`-save-loadout-rules`、`-inventory-settlement`；斷線保留座位 `-disconnect-keep-seat`。
- 決策點：A1 net 補 Client 訊息（`-save-loadout-a`）；B2 先做 net、第 2 步起等 I2（`-save-loadout-b`）；C1 寫不寫回放模式規則表 `result`（`-save-loadout-c`）；D2 訓練圖不寫回＝這局不改存檔（`-save-loadout-d`）；E1 戰績放 Client 存檔（`-save-loadout-e`）；G1 本批只做 Match 端入口 `SettleRounds`、由測試驅動（`-save-loadout-g`）。
- 核准：`-save-loadout-approved`（動工前）、`-save-loadout-keep-seat-approved`（#406 併入部分；Linux 的工作延後）、`-save-loadout-hold-seconds-placeholder`（出貨值 0 到 K5）。
- #406 的：`-keep-seat-q1-q3-q6`、`-keep-seat-q2-q4-q5-q7`、`-keep-seat-voluntary-leave`、`-voluntary-leave-fix`、`-keep-seat-seconds-in-config`、`-keep-seat-net-settings-and-tradeoff`。
- 相關：`v8-arch-gyo2-i1-b-lifted`（B1 解除）、`-merchant-placement`（商人另開一批）、`-i1-gap1-deferred`（I1 不修孤兒物品、保留清單用一次）。

## 驗證（照宣告第 16、18 節的紀錄；K4 自己跑的另寫）

- **第 1 步**：本機（Intel Mac，`test` preset）`gyo_net_tests` 155／155、警告 0；突變 `nc-` 16／16（`05eb11b2`；`0a8822ca` 上 14／14），證據 `build/evidence/gyo2-save-loadout/step1-mutations-nc*.log`；L1 run `46567871261`（head `7f8b9ef5`）第 2 次三平台 success（第 1 次 windows-x64 下載 `libunibreak` HTTP 618）。
- **第 2 步**：Mac 新測試 13 件全過；Linux 主機 `ci-linux` 277／277、警告 0；突變 `sv-` 24／24。
- **第 4 步**：Mac logic 81／81、world 129／129、client 89（network 2 件 skipped）、`go test ./...` 全過、`match_saves_unknown` 過；Linux（`c446740c`）`ci-linux` 278／278、警告 0；突變 `sv-lobby-*` 5／5。Go 測試只在 Mac（Linux 主機沒有 go）。
- **3a**：Mac logic 83／83、world 140／140、client 102；本機 network 的 `object_fps_pvp.gateway_client` 過；A/B 權威 digest 相同，`report` 只有 J-3 列的行變。
- **3b**：Mac logic 83／83、world 162／162、client 105／105、`ctest -R object_fps_pvp` 19／19（含 network）、警告 0；A/B 權威 digest 相同，`report` 只多協議雜湊、`m LeftMatch`、三行 `one-end-only`；突變 `ks-` 17 件（3a 在 Linux 存活的 3 件補測試後被殺）。
- **3c**：Mac logic 83／83、world 162／162、client 117、`ctest -R object_fps_pvp` 19／19、警告 0；A/B `report` 23326 行全部相同；3b 在 Linux 存活的 2 件補測試後被殺。`ks-` 在 3b 是 17 件、3c 後是 35 件（`mutations.json` 的 git 歷史）；3c 加的 18 件與全部 `ks-` 的最終殺死數，第 18 節沒有記，本紀錄不補數字（未確認）。
- **K4（本變更）**：只改文件與 `mutations.json`，沒有改程式。目錄 575 條逐條檢查 find 在它的檔裡剛好出現一次：修之前 6 條不是（見下），修之後 0 條。修過的 6 條在本機（Intel Mac）跑 `run_mutations.py --only …`：6／6 killed（主 checkout `build/evidence/gyo2-save-loadout/k4-mutations-stale-find.log`）。L1 沒跑（K4 不提交）。

### K4：find 不再剛好一次的突變

| id | 原本的 find | 原因 | 新的 find（replace 同意思） |
|---|---|---|---|
| `pvp-solo-game-number-fixed` | `++save.record.games;`（`Save.cpp` 有 3 處） | 第 2 步把單機結算搬進 `Save.cpp`，3a 的聯機收據與結算也有 `++save.record.games` | `SettleSoloGame` 的 `++save.record.games;` 連同下一行 `save.record.deaths += deaths;` |
| `sv-solo-deaths-not-added` | `save.record.deaths += deaths;`（3 處） | 3a 的 `SettleMultiGame`、`AbandonEntry` 也加死亡數 | `SettleSoloGame` 的那一行連同下一行 `if (writeBack) save.carried.assign(now…)` |
| `pvp-seat-before-walls` | `if (generation->Generating()) return {};`（`PvpWorld.cpp` 3 處） | 3a 的 `TakeHandIns`、3b 的 `LeaveOnRequest` 也有同一行 | `SeatPlayers` 那一行連同上面的註解行（「first frame and hold the records …」） |
| `pvp-mode-not-followed` | `.mode = mismatch.matchMode};`（0 處） | 3a 起 `ScreenChange` 多帶 `.entry = *entry` | `.mode = mismatch.matchMode, .entry = *entry};` → `.mode = {}, .entry = *entry};` |
| `ks-leave-keeps-entry` | `save.entry.reset();\n    }\n    save.record.deaths += added;`（0 處） | 3c 主卡更正 `AbandonEntry`（收據沒到 → 戰績不動），程式改寫 | `if (save.entry->received) save.record.deaths += deaths + 1;\n    save.entry.reset();` 拿掉 `reset` |
| `ks-abandon-no-death` | `if (save.entry->received) ++added;`（0 處） | 同上 | `if (save.entry->received) save.record.deaths += deaths + 1;` 的條件換成 `false` |

前四條是主卡交代的；後兩條是全目錄檢查時另外找到的（3c 的同一個更正造成）。

### 整批完整重跑的兩件存活（2026-12-02）

- Linux 上 net 目錄跑完（`8dec477a`）170 件 168 被殺；game 目錄因非互動 SSH 找不到 `go` 一件沒跑，主機重開機前就已結束，不是重開機打斷的。
- `nt-input-generation-unchecked`（stale）：本批照抄了 input 的 generation 檢查，find 不再唯一；改 find 多帶上下文。
- `nr-k3-older-waiting-kept`（survived）：原本只有靠 seed 的 `[nr-conservation]` K3 模擬抓它。補確定性測試 `[nr-k3-older-waiting-dropped]`，目錄改指它；Mac 上套突變確認新測試會失敗（item 落在較舊的 holder）。
- 寫目錄時踩到：doctest 的 `-tc` 把逗號當分隔，`cases` 寫成含逗號的測試名稱時一件都不跑，突變變成 survived。
- 原本的 K3 模擬為什麼不再碰到情境：Linux 上用舊目錄的那一件對比，本分支 `caa0b827` 與換回 merge-base `6d6d5ce3` 的 net Module＋net 測試**都 survived**，所以不是本批造成的，「多一條通道」的假設不成立。只改回兩條通道的那組因 `ReceiveClientMessages` 讀第 3 條通道而 assert，做不成。gyo2 上從哪一個 commit 起抓不到，不追（主會話 2026-12-02 定）：源頭是那條測試靠 seed 去碰情境，確定性測試 `[nr-k3-older-waiting-dropped]` 已從源頭補上，查出是哪個 commit 不會改變做法。
- Linux `caa0b827`：建置警告 0、ctest 279／279，兩件 2／2 被殺。

### game 目錄的完整重跑（2026-12-02～03，Linux docker）

- 只用 `docker --context gyo-linux`，不 SSH。映像用現有的 `gyo-linux-toolchain:l1-20261112`，原始碼用 bundle 送進 volume `gyo-404-work`，不掛主機路徑；log 用 `docker cp` 拿回主 checkout 的 `build/evidence/gyo-404-game-mutations-20261203/`。
- `5cf6a114`：編譯警告 0、ctest 279／279、585 件 582 被殺。帶 `go` 命令的 44 件全殺（映像是 go1.23.12，`go.mod` 寫 1.24，沒有擋住）。
- 沒殺掉的三件：
  - `pvp-gw-seat-newer-refused`（build_failed）：本批改了 `Seats::Take` 的回傳型別，replace 沒跟上。
  - `pvp-death-rules-optional`（wrong_failure）：本批加了 result／seat 必填檢查，測試輸入沒跟上。
  - `pvp-solo-moves-ignored`（build_failed）：gyo2 的 `0cd2b4387` 拿掉 `ready` 後就壞了。
  - 三件都在 `ed2c0512` 修。solo 那件第一次只帶 `present`，在 Mac 上 wrong_failure（停在 `[pvp-solo-started]`），因為 readiness 現在是 `HoldKey::Ready`；改成連 Ready 一起帶後被殺。Linux docker 上 `ed2c0512`：編譯警告 0、ctest 279／279、三件 3／3 被殺。
- 每批只跑相關突變（D184），所以前兩件要到完整重跑才露出來：改了程式的形狀或檢查，卻沒跑那些 find 不在改動範圍的突變。

### merge gyo2 `49de83e5` 之後（2026-12-03，Mac）

- 衝突 12 檔。存檔服務照本批撤掉（gyo2 的 `--saves`、`MatchSaves`、`SavesTests` 不帶回）；`ScreenChange` 同時有 gyo2 的 `arena`／`expedition` 與本批的 `carried`／`entry`／`deaths`／`resume`，單人房間是「讀檔 → 帶身上的物品進遠征的第一段」；game-flow 宣告的遠征是修訂 10，本批改號為修訂 11；突變的 find 跟著合起來的行改 5 件；`ClientTests` 兩處 `.map` 改 `.arena`。
- 建置警告 0、ctest（cpu|shader）287／287、`go test ./services/...` 全過。
- 相關突變 75 件（merge 時改了 find 的、gyo2 新加的、find 落在 gyo2 帶進來的改動裡的）75／75 被殺。log 在主 checkout 的 `build/evidence/gyo-404-merge-gyo2-49de83e5/`。
- K5 的牽動：Match 改用 `--expedition`（取代 `--arena`），實測的命令照新的寫。

### merge gyo2 `6f95a527`（#422）之後（2026-12-04，Mac）

- 照 map-is-map 宣告第 7 節 #404 那一列與合併前核准頁第 3、4 節：`result` 放共通規則 `rules/rules.json`（兩端必填）、`seat` 放 `plays/multi.json`（種類表標 `kMultiEnd`，只有多人端必填）；`modes/` 已刪，D2 的 `sandbox` 跟著消失，`rules/result_no_write_back.json` 沒有使用者，刪掉。寫不寫回之後由場地規則決定（#421 T 建立時搬）。
- 程式：`world/Rules.cpp` 的種類表加兩列、`RuleTables::result`／`seat`；Client 從組好的 `tables` 讀 `write_back` 與 `hold_seconds`，Match 讀 `GameRules::tables.seat`；`RulesDigest` 標記 `rules/7`。
- `MatchInfo`：#422 把 codec 6 → 7 加 `teamRulesId`，本批也 6 → 7 加 `matchId`；兩個欄位都要，所以合起來是 **v8**（主會話的交代寫 v7）。
- 測試：舊 `ModeTests` 裡 result／seat 的案例搬進 `RuleLayerTests`；靠 `sandbox` 的「不寫回」案例改成把共通規則的 `write_back` 改成假的內容；用模式重建的案例改用 `coop` 隊伍規則。`HandInTests` 的 `Items` 只數手上的物品（#422 起場景把地上的物品全放出來）。重連的案例兩端內容相同、建好後再把 Match 的 `hold_seconds` 改成 0.25（兩端的 `HoldContent` 不同會變成內容不符）。
- 突變：result／seat 的 4 件改指種類表，新加 3 件（`ks-seat-required-solo`、`ks-seat-rules-not-given`、`sv-result-rules-not-given`）。目錄 632 件，find 全部唯一。
- game-flow 宣告：#422 的地圖就是地圖是修訂 11，本批改號為修訂 12。存檔批宣告修訂 11、#406 宣告修訂 7。
- 建置警告 0、ctest（cpu|shader）287／287、`go test ./services/...` 全過。
- 相關突變（D184）162 件 159 被殺。存活的 3 件（`sv-solo-client-ignores-result`、`sv-solo-no-write-back-restores-entry`、`sv-outcome-ignores-result`）是 merge 時改了測試名稱、目錄的 `cases` 沒跟上，`-tc` 一個案例都沒跑。全目錄檢查 `cases` 對不到任何測試的共 6 件（另 3 件 `sv-result-*-unchecked`／`unknown-key` 不在這次選的範圍），改 `cases` 後 6／6 被殺。選法：目錄裡新加或改過的、find 落在兩邊都改過的檔裡 merge 改動的行、殺它的測試案例裡有 merge 時自己寫的行（兩個 parent 都沒有的行）。log 在主 checkout 的 `build/evidence/gyo-404-merge-gyo2-6f95a527/`。
- L1：run `47244364492`（head `87644fae`，workflow_dispatch）。

### 保留到這一局結束（2026-12-04，Mac）

- 使用者在 side chat 取消 K5（主會話轉告；HANDOFF `v8-arch-gyo2-seat-hold-until-round-end`，gyo2 `9f3473db`）。原話依序：「這個例子就是單純的遊戲設計的問題，就目前來說，就根本無法重現，簡單來說就是我開始遊戲後，房間入口就被關閉了。我有沒有座位，新玩家都無法入場。」「你覺得離場和被打死有什麼區別？」「對於玩家來說。」「對，保留到一局結束，下一個」。
- 表示方式（自判，理由在 #406 宣告第 4.3 節修訂 8）：`hold_seconds` 可省略，省略＝保留到一局結束；`seat` 表照舊只有多人端必填。出貨 `rules/seat_rules.json` 是 `{ "version": 1 }`。
- 改判定 5 處（第 5 處只改輸入），檢證寫在存檔批宣告第 18.3 節。
- 建置警告 0、ctest（cpu|shader）287／287、`ctest -R object_fps_pvp`（含 network）19／19。
- 相關突變（D184）62 件：新加或改過的、find 在改動的行、殺它的測試有改動或用到 `HoldContent`／`HandInSession`。61 件被殺。`ks-until-end-expires` 是 wrong_failure：新測試等空座位的 `REQUIRE` 沒有標籤，突變讓座位當場讓出，測試停在那一行。補上標籤後 1／1 被殺。log 在主 checkout 的 `build/evidence/gyo-404-seat-hold-until-round-end/`。

### merge gyo2 `f53d4ba1`（#410）之後（2026-12-04，Mac）

- 衝突兩處，都是兩邊各加一段、留兩邊：`tests/object_fps_pvp/CMakeLists.txt` 的測試清單（本批的 `HandInTests.cpp`＋#410 的 `HoldingTests.cpp`）；`tests/object_fps_pvp/world/WorldTestSupport.hpp`（#410 的 `InHand`／`HeldPose`／`HeldPoseOf`／`ShapesOf`／`HeadOf` 在前，本批的 `EndRounds`／`Leaves`／`WithEndRounds`／`HandInMatch` 在後）。程式本體沒有衝突，規則摘要標記仍是 `rules/7`、`MatchInfo` 仍是 v8。
- 建置警告 0、ctest（cpu|shader）287／287、`ctest -R object_fps_pvp -L network` 4／4。
- 目錄 659 件：find 全部在檔案裡剛好一次、`cases` 全部對得到測試（上次 merge 漏掉的那類，這次 0 件）。
- 相關突變（D184）80 件全部被殺。選法同 #422 那次：目錄裡新加或改過的 21 件、find 落在兩邊都改過的檔裡 merge 改動的行 63 件（有重疊）；殺它的測試案例裡沒有 merge 時自己寫的行，這一類 0 件。log 與選法腳本在主 checkout 的 `build/evidence/gyo-404-merge-gyo2-f53d4ba1/`。
- L1：run `47274635792`（head `f1f2a791`，workflow_dispatch）三個平台都綠。

### merge gyo2 `fe9299fc`（#425）之後（2026-12-04，Mac）

- 使用者在主會話說「合併#430、#417、#425、#404」，#425 合併後 #404 變成 CONFLICTING（主會話轉告）。
- 衝突一處：`world/Rules.hpp` 開頭種類說明的同一句。兩邊的內容都留：#425 的「movement 只剩世界的 `gravity`、`hold_jump`，速度與跳躍是角色 `character.json` 的 `movement`」，本批的 `result`（兩端）與 `seat`（多人端）。兩邊沒有對同一個欄位做不同的決定。
- 沒有被 git 標成衝突、但語意相撞的一處：兩邊都把 `rulesDigest` 的 tag 從 `rules/6` 升成 `rules/7`，收的值不同（#425 少了 `movement` 的四個值，本批多了 `result`、`seat`）。照 #425 dev_log「#404 小衝突」那一段的約定（後合併的再升一），升成 `rules/8`。沒有測試釘 tag 的字串。`MatchInfo` 的 codec 仍是 v8（#425 不動 codec）。
- 建置警告 0、ctest（cpu|shader）287／287、`ctest -R object_fps_pvp -L network` 4／4。目錄 676 件：find 全部剛好一次、`cases` 全部對得到測試。
- 相關突變（D184）60 件：目錄新加或改過的 27 件、find 落在兩邊都改過的檔裡 merge 改動的行 42 件（有重疊）；殺它的測試裡有 merge 時自己寫的行，0 件。60 件全部被殺。log 與選法腳本在主 checkout 的 `build/evidence/gyo-404-merge-gyo2-fe9299fc/`。
- L1：run `47318417227`（head `b6730d28`，workflow_dispatch）三個平台都綠。

## 和宣告的偏離

- 第 1 步 net：專用通道、First 段收件、沒有長度欄、`FromPeer<M>` 兩端登記（宣告第 16 節）。
- 第 2 步：`[pvp-seat-refused]` 的 `index` 是 5、6；`save.json` 不認得的鍵不擋；`RulesDigest` 標記 `rules/4` → `rules/5`（3b 加 `seat` 再到 `rules/6`）（第 18 節）。
- 3a：已結算重送 `CarriedOut` 後不在同一幀關連線；`SeatPlayers` 參數已滿，拆出 `SeatHandedIn`；`waitForHandIn = false` 時 Client 仍上繳、回 `intact = false`（第 18 節）。
- 3b：「已離開」只在 `waitForHandIn = true` 時記；`hold_seconds = 0` 時連線結束那一幀就離場；「回拒絕 left the match」＝關連線、log 寫理由（第 18 節）。
- 3c：`AbandonEntry` 收據沒到 → 戰績不動（主卡照 #406 更正）；判已結束但寫檔失敗 → 照樣離開、`entry` 留著（第 18 節）。
- **K4 查到、文件照實作寫的**：
  - net 頁 NT-6：宣告第 5.3 節寫「沒有 `ClientMessage` 登記的 World 什麼都不多」；實作是伺服器角色一律登記 `NetInbox` 與 `ReceiveClientMessages`（隨角色，`NetModule.cpp:220-235`），沒有 Client 訊息時不多的是 `FromPeer`、`Collect`／`Deliver` 與協議雜湊。
  - `ClientMessageTests.cpp` 的 9 件 `[nc-…]` 案例名字是 `client message: …`，`tests/common/net/CMakeLists.txt:19-20` 的 ctest group 清單沒有這一組，所以 ctest（含 L1）不跑它們；第 1 步的 155／155 是直接跑 `gyo_net_tests`。K4 的範圍不能改 `tests/`，交主會話。

## 後續

- ~~K5：Linux 主機可用後，照 #406 第 9.4 節實測重開時間，把 `rules/seat_rules.json` 的 `hold_seconds` 換成實測值；之後才合併。~~ 2026-12-04 取消（出貨值＝保留到一局結束）。
- 離場時物品刪除（Q4）還是留成屍體（P11）：I4 的事（2026-12-04 主會話轉告，這次不動）。
- 補 `net.client_message`（或同名）ctest，讓 L1 跑 `[nc-…]`。
- 沒有測試蓋到「被拒件那次寫檔失敗、由撤離補寫」與「寫 `entry` 單獨失敗」（要改目錄權限，Windows 做不到；`sv-entry-not-written` 守著後者）。
- 已知縫照宣告第 6.4 節（入座到收據寫進磁碟之間交出物品再當機要等 I4；同一資料目錄開兩個 Client 沒有檔案鎖；存檔可以手改）。
- 「這局結束」的規則（撤離點等）由帶來它的那一批寫 `EndRound`；在那之前聯機的撤離是主動離開＝全丟。
