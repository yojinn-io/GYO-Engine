# 事前宣告：存檔批——Client 存檔的「身上」與「倉庫」、聯機上繳與結算回傳、撤掉 Gateway D7（`v8-arch-gyo2-save-loadout`）

任務卡（存檔批）2026-12-01。這一階段只寫事前宣告，交使用者核准；核准前不寫實作程式（第 1 步也一樣）。實作順序（決策點 B 已定 B2）：宣告核准後先做第 1 步 net；第 2 步起等 I1（#390）、I2 合併後才做；仍是同一批、同一個 PR。B1「三批接著合、中間不插別批」已解除（`v8-arch-gyo2-i1-b-lifted`）：第 2 步仍等 I2 合併，但三批之間可以插別批。作者 Opus 5.5／high。

依據：gyo2 `82b0f9f2`（宣告的分支點）；I1 #390 head `dcf9d274`（`claude/infallible-mayer-554ad2`，實作中，未合併）；修訂 1 起另讀 I2 #401 head `b72a1b9d`（`claude/gyo2-inventory-i2`，宣告）。

修訂 1（2026-12-01）：**決策點 A 已定為 A1**（HANDOFF `v8-arch-gyo2-save-loadout-a`；使用者在 side chat 的原話「照建議」，主會話轉告）：net 補遊戲登記的 Client → Match 可靠訊息，回傳用現有的 `ServerMessage`，協議版本 5 → 6；使用者知情核准的是這個方向，宣告本身仍待動工前核准。第 3.3、5、8.4、9、10、11、12 節跟著改；新增第 5.4 節（協議版本 6 的牽動）。同時照 I2 #401 第 4.8 節（它也查到離場的孤兒物品、建議 I1 處理）改第 6.3、6.4、6.10、10、11、13 節。B～G 仍待使用者決定。

修訂 2（2026-12-01）：**決策點 B 已定為 B2**（HANDOFF `v8-arch-gyo2-save-loadout-b`；使用者在 side chat 的原話「照建議」，主會話轉告）：宣告核准後先做第 1 步 net，第 2 步起等 I2 合併；同一批、同一個 PR，合併時機不變（I1 → I2 → 存檔批接著合）。改了先前「實作等 I1、I2 合併後才開始」的交代，使用者知道並同意。不是動工核准：宣告核准前第 1 步也不動。開頭、第 10、11、12 節跟著改；第 1 步碰的檔寫明在第 10 節。C～G 仍待使用者決定。

修訂 3（2026-12-01）：**決策點 C 已定為 C1**（HANDOFF `v8-arch-gyo2-save-loadout-c`；使用者在 side chat 的原話「照建議」，主會話轉告）：「寫不寫回」放在模式的規則表，新種類 `result`（`{"write_back": true}`），每個模式必填；理由照 11-28 的「遊戲規則不綁定地圖，地圖適應規則」（`-mode-config-u3`、#379）。使用者**知情接受**兩個取捨：(1) 和 `-inventory-settlement` 原話「存檔要不要放在地圖裡」的字面不同；(2) `core_pvp` 的 `arenas` 是空＝全部地圖、包含訓練圖，要排除訓練圖得另改清單，不在本批。第 2、6.5、6.10、7、8.1、8.2、8.3、10、12 節跟著改。D～G 仍待使用者決定。

修訂 4（2026-12-01）：**決策點 D 已定為 D2**（HANDOFF `v8-arch-gyo2-save-loadout-d`；使用者在 side chat 的原話「照建議」，主會話轉告）：訓練圖（sandbox）不寫回＝這局不改存檔——結束時「身上」回到進場那份；聯機由 Client 記著進場時送出的清單；中途離開仍是死亡＝全丟。使用者**知情接受**兩個取捨：(1) D2 下空窗期要等商人批才結束；(2) 就算選 D1，G1 下本批也帶不出去，B1 當時的假設不成立（第 13 節第 3 點）。第 4、6.2、6.3、6.5、8.1、8.2、12、13 節跟著改。E～G 仍待使用者決定。

修訂 5（2026-12-01）：**決策點 E 已定為 E1**（HANDOFF `v8-arch-gyo2-save-loadout-e`；使用者在 side chat 的原話「照建議」，主會話轉告）：局數與死亡數保留，放 Client 存檔的 `record`，大廳與單人房照舊顯示。使用者**知情接受**兩個取捨：(1) 聯機的死亡數改由 Client 數，當機那一局漏記，從「Match 權威」變成「盡量記」；(2) 舊的 `solo-save.json` 不搬，戰績從 0 開始。第 4、6.1、6.2、6.3、6.7、8.1、8.2、12、12.1 節跟著改。只剩 G 待使用者決定（本宣告的決策點沒有 F）。

修訂 6（2026-12-01）：**決策點 G 已定為 G1**（HANDOFF `v8-arch-gyo2-save-loadout-g`；使用者在 side chat 的原話「照建議」，主會話轉告）：本批只做 Match 端入口 `SettleRounds` 與 `CarriedOut`，由測試驅動；真正發出「這局結束」的是帶來它的那一批（例：撤離點）；使用者知道在那之前聯機不寫回、撤離照舊算死亡。**決策點全部定完：A1、B2、C1、D2、E1、G1**；宣告仍待動工前核准。全文收尾檢查六點的寫法；敵對式檢查見第 14 節。

修訂 7（2026-12-01）：敵對式檢查（Opus／high，脈絡分離）blocker 5、should 9、nit 2；blocker 全部修進宣告，should 採用 8 條、1 條交使用者確認，nit 全修。主要改了第 6.3 節（比對通過才上繳、每次建 `MultiGame` 都有進場清單、重送與放棄、Match 等待逾時、接手不等、待用清單以 Peer 為鍵、收據帶 `intact`、回覆帶 `peer`）、第 6.4 節（入座到寫檔的窗口）、第 6.5 節（`EndRound`、收據沒到時的結算、`fromHandIn`）、第 8.3、8.4 節（I1 測試、J-3 的預期變化）。處理表見第 15 節。

修訂 8（2026-12-01）：照主會話轉來的三件決定改：(1) **B1 解除**（`v8-arch-gyo2-i1-b-lifted`，使用者原話「照建議」）：三批之間可插別批，存檔批第 2 步仍等 I2 合併——開頭、第 2、10、12 節改；(2) **商人另開一批、排在存檔批之後**（`v8-arch-gyo2-merchant-placement`，主會話判）——第 6.9、13 節改；(3) **斷線保留座位**（`v8-arch-gyo2-disconnect-keep-seat`，使用者推翻「斷線刪玩家、物品一起刪」的方向，由 #406 先寫宣告）：本宣告裡依賴「斷線＝刪玩家」的條目標「待 #406 定案後對齊」，列在新的第 6.11 節，**不在本宣告先定新規則**。另：I1 不修孤兒物品、但保留「清單用一次」（`v8-arch-gyo2-i1-gap1-deferred`）——第 6.3、6.10、13 節照改。

**動工前核准**（2026-12-01，HANDOFF `v8-arch-gyo2-save-loadout-approved`；使用者在 side chat 的原話「照建議」，side chat 呈 A 核准／B 等 #406 一起核准、推薦 A，主會話轉告）：核准修訂 8（head `3fb1ef6e`），六個決策點 A1、B2、C1、D2、E1、G1。(a) 第 1 步 net 的範圍包含 `engine/modules/net/**`、`tests/common/net/**`、`net_mutations.json`（net Module 測自己的機制，同一層；第 10 節 S8 的確認）。(b) 第 6.11 節依賴「斷線＝刪玩家」的條目**不在這次核准內**，#406 定案、本宣告對齊後再交核准。使用者知情：「入座後收據還沒寫進磁碟時 Client 當掉 → 身上一份、倉庫一份」的複製路在本設計就存在，要等 #406 Q6 才堵上。照 B2：先做第 1 步 net，第 2 步起等 I2 合併。

修訂 9（2026-12-01）：照使用者原則 `v8-arch-gyo2-keep-seat-seconds-in-config`（「秒數應該是給作者設定的，並且不要寫在代碼裡。放在配置中。」，主會話轉告）在第 6.11 節加「秒數與次數放設定檔」：列出本宣告寫在程式的三個秒數並歸類（Client 運作參數兩個、Match 運作參數一個），等 #406 併入時和第 6.11 節其他項一起對齊、交核准；第 1 步 net 不受影響。

修訂 10（2026-12-01）：**#406 併入對齊**（#406 head `6eef0154` 修訂 6；Q7 A，主會話轉告）。第 6.11 節的條目與秒數項都寫進正文：第 4 節的斷線列、第 6.3 節（`entry` 在上繳前寫、放棄重送進 `ResumeMatch`、接手等 R 確認、已放棄 → `Depart`、已結算 → 重送 `CarriedOut`、斷線不刪）、第 6.4 節重寫、第 6.5 節（拿掉 `fromHandIn`）、第 8.1、8.2、12.1 節。新增第 17 節（併入的設計、設定檔、推翻的自判、要另交核准的範圍與估時）。第 1 步 net 的實作與審查紀錄在第 16 節。

修訂 12（2026-12-04）：**取消 K5，`seat` 的出貨值改成「保留到這一局結束」——推翻使用者核准過的 #406 第 9.4 節**（HANDOFF `v8-arch-gyo2-seat-hold-until-round-end`，使用者在 side chat 定、主會話轉告；#406 宣告修訂 8）。原話（依序）：「這個例子就是單純的遊戲設計的問題，就目前來說，就根本無法重現，簡單來說就是我開始遊戲後，房間入口就被關閉了。我有沒有座位，新玩家都無法入場。」「你覺得離場和被打死有什麼區別？」「對於玩家來說。」「對，保留到一局結束，下一個」。第 9.4 節的前提「保留太長會佔位」不成立：開打後房間入口就關了（P5），佔位擋不到新玩家。改的地方：`seat` 表的 `hold_seconds` 可省略，**省略＝保留到這一局結束**（`sim::SeatRules::holdSeconds` 是 `std::optional<double>`，進 `rulesDigest` 時收「有沒有寫」與值）；出貨的 `rules/seat_rules.json` 是 `{ "version": 1 }`；`seat` 表照舊只有多人端必填（表示方式的理由在 #406 第 4.3 節修訂 8）。結算時還沒回來照 P5 離場（死亡），原本就有。存檔 `entry.hold_seconds` 跟著可省略；`ResumeMatch` 沒有秒數時不按時間放棄（Gateway 說已結束、Match 拒絕、識別碼不符、玩家取消才結束）。作者仍可寫固定秒數。`-save-loadout-hold-seconds-placeholder`（出貨 0 到 K5）跟著失效。之後再定、這次不動：離場時物品刪除（Q4）還是留屍體（P11），記成 I4 的事。第 11、17.2、17.3、17.4、17.10 節照改（改前的文字刪線或加註保留）；判定的改動與檢證在第 18.3 節。

修訂 11（2026-12-04）：**照 #422 地圖與模式分開改放的位置**（`v8-arch-gyo2-map-is-map`，gyo2 `9b3b5927`；[map-is-map 宣告](map-is-map-declaration.zh-Hant.md)第 7 節 #404 列、[合併前核准頁](map-is-map-merge-approval.zh-Hant.md)第 4 節；主會話 2026-12-04 轉告）。模式檔拿掉，規則分三層（共通 `rules/rules.json`、端 `plays/solo.json`／`plays/multi.json`、隊伍規則 `team_rules/`），一個種類只在一層：`result` 放**共通規則**（兩端必填；Q2 B 的場地規則由 #421 T 建立後移過去），`seat` 放**多人端** `plays/multi.json`（只有多人端必填）。值、必填、進 `rulesDigest`、程式無預設都不變（C1 的理由「不綁地圖」不變）。`sandbox` 隨 #422 Q3 A 拿掉，D2「sandbox 不寫回」沒有對象，由 T 的「訓練不讀不寫」承接；`rules/result_no_write_back.json` 沒有人用，刪掉。讀法改成 `world/Rules.cpp` 種類表的兩列（`RuleTables::result`、`RuleTables::seat`），`rulesDigest` 的 tag 升 `rules/7`；`MatchInfo` 同時帶 #422 的 `teamRulesId` 與本批的 `matchId`，codec 升 v8。第 6.5、17.2 節照改（改前的文字刪線保留）。

**#406 併入部分的核准**（2026-12-01，HANDOFF `v8-arch-gyo2-save-loadout-keep-seat-approved`；使用者原話「核准，但是Linux的任務推後。」，主會話轉告）：核准修訂 10（head `da926264`）的第 6.11 節全部條目、第 17 節、第 17.9 節推翻的 9 處；一併確認 sandbox 結算時還斷線＝全丟、秒數的出貨值照第 17.8 節。**Linux 主機的工作延後**：K5（實測重開時間、定 `hold_seconds`）與其他要用 Linux 主機的步驟，等使用者回來、主機可用後再做；在那之前建置、測試、突變在 Mac 上跑。

出處：HANDOFF `v8-arch-gyo2-save-loadout-rules`、`-inventory-settlement`、`-inventory-i1-b`、`-inventory-i1-approved`（G1、H1）、`-inventory-i1-d`、`-weapon-switch-review-7`、`-unarmed-punch-a4-holster`、`-mode-config-u3`、`-authority-hash-not-fixed-needs`；統合宣告 `inventory-integration-declaration.zh-Hant.md`（#390 分支）S2、S3、S4、S5、S7、第 2.2 節；I1 宣告 `inventory-i1-declaration.zh-Hant.md` 第 3.4 節。

---

## 0. 先用遊戲講

小林第一次開遊戲，存檔是空的：身上沒有東西，倉庫也沒有。

**單機**：他進核心 PvP 的單人房，按開始。Client 讀存檔的「身上」（空），交給單人 World，生成玩家；玩家空手。他按 Esc 撤離＝這一局結束（單人的撤離本來就是結算，`game-flow-declaration.zh-Hant.md:104`）。這張圖的模式說「寫回」，Client 把玩家現在身上的東西寫回存檔的「身上」，局數 +1。中途關遊戲、死掉再重生，都不寫；存檔裡的「身上」還是開局那份。

**聯機**：之後商人（商人批）給了他一把射釘槍和 120 發，這局結束時寫進「身上」。他進聯機的房間，連上 Match。Client 把「身上」整份送給 Match（帶一個這次進場的編號）。Match 收到，照清單生成物品、讓他入座，回一句「收到了」。Client 收到這句，**才**把存檔的「身上」清空、寫進磁碟。從這一刻起，射釘槍只在 Match 裡：他斷線、當機、Esc 離開，都等於死亡，東西沒了；存檔裡沒有可以復原的副本。如果 Match 回那句之前就連不上（被拒、逾時），存檔原封不動。

**結算回傳**：等之後有「這局結束」的規則（例：走到撤離點），Match 在那一刻把他身上的東西整理成同一種清單，傳回 Client，同時把他和物品從 World 拿掉；Client 照模式的設定寫進存檔的「身上」，然後離開。

**倉庫**：留在外面、不帶進場的東西。這一批只定它在存檔裡的形狀與讀寫；在「身上」和「倉庫」之間搬東西的畫面不在這一批（第 6.9 節）。進場時 Match 拒絕的那幾件（例：存檔裡有一件這個版本不認得的物品）不會消失，存檔把它們移到倉庫。

---

## 1. 現況（讀程式與 git，gyo2 `82b0f9f2`；I1 的行號是 #390 head `dcf9d274`）

### 1.1 Gateway D7 的存檔服務（要撤掉的）

| 東西 | 在哪裡 | 做什麼 |
|---|---|---|
| 存檔格式 v1 | `games/object_fps_pvp/include/object_fps_pvp/match/PlayerSave.hpp:3-14`、`:25-40`；`src/match/PlayerSave.cpp` | `{"saveVersion":1,"matches","deaths","lastMatch","lastWrite"}`；只有戰績，沒有物品 |
| Match 的存檔狀態機 | `include/.../match/SaveSync.hpp:3-21`、`:54-113`；`src/match/SaveSync.cpp` | 連上讀、離開寫回（冪等鍵、409 重讀、5xx 重試、逾時） |
| World 裡的驅動 | `include/.../world/MatchSaves.hpp:3-12`、`:27-46`；`src/world/MatchSaves.cpp` | `SyncSaves` 用 `GYO::Http` 對存檔服務發 HTTP |
| Match 的參數 | `src/match_main.cpp:20-21`（`--saves`）、`:193-196`、`:227`、`:250`、`:340`（`WithMatchSaves`）、`:406-410`（失敗記錄） | 有 `--saves` 才接存檔服務 |
| 存檔服務（Go） | `services/saves/saves.go:1-4`、`:64-69`；`saves_test.go` | `GET`／`PUT /internal/v1/saves/{user}`，樂觀鎖＋冪等鍵 |
| Gateway 的轉發 | `services/gateway/gateway.go:27`（`Saves` 設定）、`:73-75`（`GET /v1/saves/me`）；`gateway_test.go:45` | 玩家讀自己的存檔 |
| 分配 Match 時帶 `--saves` | `services/matches/matches.go:30-32`、`:61-62`、`:150`；`local.go:22`、`:71-72` | |
| 一個程序起全部服務 | `services/stack/stack.go:19`、`:36`、`:72-75`、`:90`；`stack_test.go:343-348` | |
| 命令列 | `services/cmd/services/main.go:4`、`:8`、`:119-125`、`:159-179` | `services saves`、`--saves` |
| Client 讀戰績 | `include/.../client/Gateway.hpp:69-73`（`SaveAnswer`）、`:101`；`src/client/Gateway.cpp:115`、`:150-154`；`src/client/LobbyScreen.cpp:3-4`、`:82-88` | 大廳每 5 秒 `GET /v1/saves/me`、顯示「出撃 n 回・死亡 n 回」 |
| 建置 | `games/object_fps_pvp/CMakeLists.txt:16-17`（註解）、`:40-41`、`:76` | |
| 測試 | `tests/object_fps_pvp/PlayerSaveTests.cpp`、`SaveSyncTests.cpp`、`world/SavesTests.cpp`；`client/ClientTests.cpp:2248`、`:2774` | |
| 突變 | `games/object_fps_pvp/docs/mutations.json` 中 `PlayerSave.cpp`、`SaveSync.cpp`、`MatchSaves.cpp` 的條目（`:1007`～`:1228` 一帶）與 `LobbyScreen.cpp` 讀戰績的條目 | |

### 1.2 單機的存檔（要換格式的）

- `include/.../client/SoloSave.hpp:3-31`：單機存檔＝`PlayerSave` 同一個格式，放在 `<資料目錄>/solo-save.json`（`src/client/Screens.cpp:269-271`）。
- `src/client/SoloScreen.cpp:69-91`：`ReadSoloSave`、`SettleSolo`（局數 +1、死亡數加上去）；`:105-109`、`:132` 單人房顯示紀錄。
- `src/client/ClientWorld.cpp:1688-1715`：`Evacuate`——單機撤離時 `SettleSolo`；聯機撤離只離開房間（「Match 看到玩家離開就寫存檔」，`:1686-1690` 的註解）。
- 寫檔用 `WriteLocalText`（`src/client/LocalFiles.cpp:28-36`），已經是先寫暫存檔再改名（`WriteFileAtomically`）。
- 死亡數只有單人 World 數（`ClientView::deaths`，`include/.../client/ClientWorld.hpp:234`「a Local World's」）；聯機的 Client 不數。

### 1.3 net 能給遊戲的訊息

- **Match → Client 有**：`NetEntry::ServerMessage<M>`（`engine/modules/net/include/engine/net/Replication.hpp:971-995`）。在同一條 Ordered Reliable 上、跟在它那個 tick 的結構更新後面送；可以只送給一個 Peer（`recipient`，`src/Replication.cpp:828`）；Client 在那個結構套用之後才寫進 `Message<M>`（`net.zh-Hant.md:243`、`:254`）。產品還沒有人用（只有測試的 `DoorOpened`，`tests/common/net/ReplicationTests.cpp:581`）。
- **Client → Match 沒有**：遊戲只有每 tick 的輸入（`NetEntry::Input<T>`，`Replication.hpp:1003`，Unreliable＋重複）。傳輸通道只開兩條（一條 Ordered Reliable、一條 Unreliable），都是 net 自用（`src/NetModule.cpp:171`）；net 的訊息種類固定（`src/Replication.cpp:69`：`Structure`、`Confirm`、`ServerMessage`、`Resync` 走可靠通道，`Values`、`Inputs` 走 Unreliable，`:66-68`）。背包研究已經記下這個缺口（`inventory-equipment-research.zh-Hant.md:322`「Engine 要解決：遊戲不能自己開通道」，原排在 I3）。
- **握手**：`ConnectRequest`（`include/engine/net/Handshake.hpp:84-99`）帶 `userId` 與不透明的 `token`（Gateway 簽的進場憑證，D5）；握手封包是單一 datagram，請求補到最少 `kMinRequestDatagram`（`:147-150`）。

### 1.4 I1 留給存檔批的入口（#390 head `dcf9d274`；2026-12-01 的 head `b1c9d8a7` 另有 `tests/object_fps_pvp/world/InventoryTests.cpp`，第 8.3 節）

- `world/Carried.hpp:20-43`：`CarriedItem{item, slot, rounds, count}`（S7 的一件）、`CarriedRefusal{userId, item, slot, reason}`、Resource `CarriedAtEntry{byUser, refused}`；`HashValue` 是空的（`src/world/Carried.cpp:9`）＝不是判定資料。
- `src/world/PvpWorld.cpp:796-813` `SpawnCarried`：生成玩家的同一個 System 裡照清單生成物品；**用完不拿掉** `byUser` 的那一份。
- `:829-896` `SeatPlayers`：`PeerConnected` 就入座（地圖生成好之後）；同一使用者的新連線接手舊的玩家；**`:895` 連線結束、沒人接手時 `despawn.Entity(player)`，物品不動**——`ItemIn` 是 `OnTargetDespawn::Detach`（統合 S4），玩家被刪後物品留在 World 裡，沒有 `ItemIn` 也沒有 `OnGround`。
- `:981-993` `SpawnLocalPlayer`：單人 World 同一條入口。
- `PvpWorld.hpp:223-225`：`MatchWorld` 的選項 `carried`（測試與 A/B 直接給清單）。
- I1 宣告第 3.4 節：「存檔批由 wire（聯機）或磁碟（單機）填它；I1 裡沒有人填」「存檔批要不要回報給 Client，由它定」。

### 1.5 模式、地圖與單人

- 模式的規則表種類由遊戲程式認得（`src/world/Modes.cpp:143-144`：現在只認 `movement`、`damage`；I1 加 `death`）。
- `core_pvp.json` 的 `arenas` 是空陣列＝全部地圖都能玩（`Modes.cpp:90`），包含訓練圖 `pvp_training_v1`（`maps/pvp_arena.json` 的 `id`）；`sandbox.json` 只有訓練圖，開 `interaction`、`doors`、`targets`（`:8-13`），I2 的 `pickups` 也只在 sandbox 開（統合第 2.2 節）。
- 單人房的模式固定是模式清單的第一個（`SoloScreen.cpp:117` `modes.front()`＝`core_pvp`）。

---

## 2. 前提表

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 存檔放 Client，單機聯機共用一份；分「身上」「倉庫」；進場與結算只動「身上」 | 使用者 `-save-loadout-rules` | 第 6.1 節 |
| P2 | 單機：進場讀「身上」、結算寫回；中途退出、死亡都不丟 | 同上 (3)(4) | 第 6.2 節 |
| P3 | 聯機：進場送「身上」給 Match，Match 回覆收到後才刪；之前失敗則原封不動；結算時 Match 傳回、Client 寫；中途退出＝死亡＝全丟（斷線、當機同） | 同上 (3)、比過的「進場失敗」 | 第 6.3、6.4、6.5 節 |
| P4 | 結算那一刻斷線就沒了（不讓 Match 暫存） | 同上，結算時斷線選 A | 第 6.5 節 |
| P5 | Match 不留玩家資料，但有資料結構與 codec | 同上 (5) | 第 6.3、6.6 節 |
| P6 | 撤掉 D7 的存檔服務與 Match 讀寫存檔；局數、死亡數若還要，放 Client 存檔 | 同上，存檔服務選 A；E 已定 E1（`-save-loadout-e`） | 第 6.7 節 |
| P7 | 結算內容由遊戲定義；這局怎樣算結束是遊戲或地圖的規則；寫不寫回由地圖或模式決定；存檔批只負責「收到結果、說要寫回就寫回」 | 使用者 `-inventory-settlement` | 第 6.5 節；決策點 C（C1）、D（D2）、G（G1） |
| P8 | 遊戲規則不綁定地圖；地圖適應規則，不由地圖決定規則 | 使用者 `-mode-config-u3` | 決策點 C（已定 C1，`-save-loadout-c`；和 P7 的「由地圖」有張力） |
| P9 | 「進結算」由帶來這局結束的那一批加；I1 只做重生 | 使用者 `-inventory-i1-approved`（I1 的 G1） | 決策點 G（已定 G1，`-save-loadout-g`） |
| P10 | S7 的一件＝物品 `id`、格名、實例狀態；存檔、wire、結果三個用處同一份資料；存檔用穩定的 `id` | 統合 S7、第 5 節（已核准） | 第 6.1、6.3 節 |
| P11 | 拳頭是預設武器、不是物品，不進 S2、S7 | 使用者 `-unarmed-punch-a4-holster` | 第 6.5 節（`CarriedOf` 只走物品實體，拳頭自然不在） |
| P12 | 存檔不在每幀狀態裡，回滾與權威 digest 不受影響 | `-save-loadout-rules` 的理由 | 第 6.8 節 |
| P13 | 權威 hash 不依賴固定的玩法需求 | 使用者 `-authority-hash-not-fixed-needs` | 第 6.8 節 |
| P14 | 防作弊在原型階段不考慮 | 使用者（本卡 brief） | 第 6.4 節的已知縫 |
| P15 | Engine 只提供機制 | AGENTS §1.1 | 第 5 節（net 只給「遊戲登記的 Client 訊息」，不認得存檔） |
| P16 | ~~I1、I2、存檔批三批接著合，中間不插別批~~（已解除：三批的相依照舊、中間可插別批） | 使用者 `-inventory-i1-b`；解除 `-i1-b-lifted` | 決策點 B（第 2 步仍等 I2） |
| P18 | 斷線保留座位、同一個 `userId` 重連接回原本的實體；推翻「斷線刪玩家、物品一起刪」 | 使用者 `-disconnect-keep-seat`（#406 寫宣告） | 第 6.11 節、第 17 節（修訂 10 已對齊） |
| P17 | 新玩家沒有預設裝備；模式設定不放起始裝備、不限制能帶什麼 | 使用者 `-save-loadout-rules` | 第 6.1 節（新存檔＝空） |

---

## 3. 參考實作

### 3.1 存檔放哪裡、進場怎麼帶（憑記憶，本機沒有這些遊戲的源碼）

| 遊戲 | 角色／物品存在哪 | 進場 | 和本批的關係 |
|---|---|---|---|
| Terraria（憑記憶） | 角色檔在玩家電腦，帶著同一個角色進任何伺服器；伺服器端角色（SSC）是伺服器外掛另開的選項，為了防作弊 | Client 連上後把角色資料送給伺服器 | **最接近使用者的模型**：Client 端存檔＋聯機上繳，作弊風險接受 |
| Valheim（憑記憶） | 角色在本機、世界在伺服器 | 角色帶進任何伺服器；當機或斷線時的複製問題是已知的 | 同上；它沒有「進場就移出存檔」，所以會有複製——使用者選的「收到才刪」正是補這一點 |
| Diablo II（憑記憶） | Open Battle.net：角色在本機；Realm：角色在伺服器 | | 兩種模型並存的例子；Realm 為了防作弊 |
| Escape from Tarkov（憑記憶；wiki 讀不到，背包研究已記） | 存檔在伺服器 | 進場＝裝備「進 raid」；斷線沒回來＝MIA，裝備沒了 | 「進場即移出、離開＝死亡」的語意相同；存放位置不同（伺服器） |
| Minecraft（憑記憶） | 伺服器存每個玩家的 `playerdata` | | 反例：伺服器端存檔 |

共同點：把「身上」交給伺服器時，有沒有「交出去就從本機移掉」決定了有沒有複製。Client 端存檔的遊戲（Terraria、Valheim）大多不移，所以有複製；使用者選的做法是移，而且等伺服器確認才移，所以連線失敗不會丟。

### 3.2 遊戲自己登記的 Client → Server 可靠訊息（源碼）

| 實作 | 怎麼登記 | 伺服器收到的形狀 | 出處 |
|---|---|---|---|
| bevy_replicon | `app.add_client_message::<M>(Channel::Ordered)` | `FromClient<M>{client_id, message}` | `~/Code/GitHome/bevy_replicon/src/shared/message/client_message.rs:36`、`:461`；伺服器方向 `server_message.rs:44`；通道種類 `src/shared/backend/channels.rs:187-193` |
| lightyear | `app.register_message::<M>().add_direction(NetworkDirection::ClientToServer)` | 照方向收 | `~/Code/GitHome/lightyear/crates/transport/messages/src/registry.rs:211-213`、`:424` |
| Unity Netcode | `IRpcCommand`（可靠、照送出順序收，和 snapshot 之間不保證順序）；**`IApprovalRpcCommand`**：連線核准階段才能送的 RPC，遊戲驗過之後在連線實體加 `ConnectionApproved` 才進入遊戲 | RPC 實體＋`ReceiveRpcCommandRequest{SourceConnection}` | `~/Code/GitHome/com.unity.netcode/Runtime/Rpc/IRpcCommand.cs:75-81`、`:84-94`；`Runtime/Connection/NetworkStreamConnectionComponent.cs:124`；`Runtime/Connection/NetworkStreamDriver.cs:78`（`RequireConnectionApproval`） |

三家都由遊戲登記訊息型別、選可靠有序的通道，網路層不知道內容；伺服器收到的訊息帶「誰送的」。Unity 的核准 RPC 和本批的「上繳＋確認」最像：連線建立後、進入遊戲前，遊戲收一份資料、驗過才放人。

### 3.3 GYO 取哪些、偏離哪些

- **取**：遊戲登記訊息型別與 codec、net 不認得內容（P15）；伺服器收到的訊息帶 Peer 與 `userId`（replicon `FromClient`）；可靠有序（三家都有）。
- **取 Unity 核准的語意，不取它的機制**：Unity 把「核准」做成連線狀態機的一段；GYO 的連線照舊建立，**入座**等「身上」到了才做（`SeatPlayers` 的條件），連線層不多一個狀態。理由：GYO 的握手是無狀態的 netcode 式（`Handshake.hpp:16-19`），在握手裡多一段要伺服器記狀態；入座本來就是遊戲的 System。
- **偏離**：不把「身上」塞進握手的 `token`（決策點 A 的 A2；A 已定 A1）——握手是單一 datagram，背包（I4）以後一份「身上」會有幾十件，放不下；而且回傳方向還是要另一條路。

---

## 4. 場景 × 設計的驗證

| 場景 | 結果 | 存檔 |
|---|---|---|
| 新玩家（沒有存檔檔案）開單人 | 空手進場 | 沒寫（撤離時才寫） |
| 單人撤離、模式說寫回 | 玩家現在身上的東西寫進「身上」 | 寫一次 |
| 單人撤離、模式說不寫回 | 不改「身上」 | 只改戰績（局數 +1、死亡數加上這局的） |
| 單人中途關遊戲、當機、死亡後重生再關 | — | 不寫；「身上」維持開局那份 |
| 聯機：握手被拒、逾時 | 沒入座 | 不寫 |
| 聯機：內容比對不合（模式、規則含 `result`、角色、地圖、scene、牆） | Client 不上繳（比對通過才送），照現在回去 | 不寫 |
| 聯機：`--connect` 直連、或同一個 Match 換模式地圖重建 | 前者讀檔、新編號；後者沿用同一份進場清單與編號 | 照一般流程 |
| 聯機：Match 收到、入座、回收據 | 照清單生成物品 | 「身上」清空、拒絕的移到倉庫、局數 +1，寫一次 |
| 聯機：收據被連線拒收（沒送到） | Client 重送同一個編號，Match 回原本的收據（`intact = true`） | 照上一列，只寫一次 |
| 聯機：重送到放棄時間還沒有收據 | Client 關連線、進「再接続中…」（`ResumeMatch`，`entry` 不清） | 不寫；之後照 `ResumeMatch`（第 17.4 節） |
| 聯機：Match 等清單逾時 | Match 關掉連線 | 不寫 |
| 聯機：Match 入座了、收據在路上時斷線 | Match：角色進空座位、保留 `hold_seconds`（第 17.2 節） | 不寫；Client 照 `ResumeMatch` 用 `entry.request` 重連，接回原角色、拿到原收據（`intact = true`）再寫一次 |
| 同上，保留逾時後才回來 | Match 已讓他離場（物品刪掉）；再連被拒「left the match」 | 清 `entry`；`received` 假時「身上」不動（保住，第 17.7 節的已知縫） |
| 聯機：收據之後斷線、當機 | Match：保留座位；保留內回來接回原角色，逾時才離場（物品照 Q4 刪掉） | 不再寫物品；選單「この対戦を離れる」才是主動離開（第 17.6 節） |
| 聯機：收到收據但寫檔失敗 | Client 不清 `entry`、只關連線（Match 照斷線保留） | 檔案還是舊的；下次啟動 `ResumeMatch` 接回、拿原收據再寫 |
| 聯機：同一使用者已在場上，又從別的 Client 上繳另一個編號 | 整份拒絕 | 那個 Client 把整份移到倉庫（不丟、不複製） |
| 這局結束（之後的規則）、模式說寫回 | Match 送 `CarriedOut`、同時拿掉玩家與物品 | 「身上」＝結果 |
| 這局結束、但收據一直沒到 | 同上 | 收據那一步與結果同一次寫；結果取代進場清單、不移到倉庫 |
| 這局結束、模式說不寫回（sandbox，D2） | 同上 | `fromHandIn` → 「身上」回到進場那份（扣掉被拒、已移到倉庫的件）；空手再入座的 → 「身上」空 |
| 這局結束那一刻斷線 | 結果沒到 | 不寫，東西沒了（P4） |
| 存檔讀不了（壞掉、比這版新） | 不讓進場（單機、聯機都一樣），房間顯示原因 | 不寫（不覆蓋讀不了的檔） |

---

## 5. 設計：net 的部分（決策點 A 已定 A1，`v8-arch-gyo2-save-loadout-a`）

### 5.1 這一題問的是什麼

「身上」要從 Client 到 Match、再從 Match 回 Client，兩個方向都要**可靠、有序、知道是誰的**。Match → Client 已經有 `ServerMessage<M>`（第 1.3 節）；Client → Match 沒有。這不是存檔專用的需求：背包整理、丟下、購買（I4、商人）都要它（背包研究第 322 行）。所以 net 補的是**機制**：遊戲登記一種 Client 訊息，net 照登記收送，不知道內容。

### 5.2 介面

```cpp
// engine/net/Replication.hpp (sketch; names follow ServerMessage)
template <class M>
struct FromPeer final {            // what the server's World receives
    Kernel::EntityId peer = 0;     // the connection's Peer entity
    std::uint64_t userId = 0;      // the Peer's userId (P12 of the net declaration: the product maps it)
    M message;
};

class NetEntry {
    // A World message M a client sends to the server. The client's product writes M into its Message<M>; the client
    // sends each one on the Ordered Reliable channel while it is connected; the server writes FromPeer<M> into its
    // Message<FromPeer<M>>.
    template <class M>
    void ClientMessage(std::string name, Codec<M> codec);
};
```

- **Client**：`CollectClientMessages:<名字>`（`Main`／`PostUpdate`，照 `CollectServerMessages` 的位置）用自己的游標讀 World 的 `Message<M>`，交給連線；`SendNet` 在**專用的可靠通道**（`kClientMessageChannel = 2`，第 16 節的實作偏離）上送，種類 `ClientMessage = 7`（`Replication.cpp:69` 加一個）。沒連上時寫的訊息丟掉並計數（新計數，名字實作時照 `NetReplicaState` 的計數取）。標 `authority.OneEndOnly`（讀遊戲的訊息、只在一端）。
- **Server**：`ReceiveClientMessages`（`Main`／`First`，在 `ReceiveNet` 之後，第 16 節）讀出放進 `NetInbox`，`DeliverClientMessages:<名字>`（`Main`／`PreUpdate`，同一幀）寫進 `Message<FromPeer<M>>`；讀不了的計 `PeerLedger` 的 `Malformed`（NT-8 現有的理由）。標 `authority.OneEndOnly`。
- **登記**：`M` 由作者在兩端登記成 Message（照 `ServerMessage`）；`FromPeer<M>` 由 `NetEntry` 在伺服器登記（作者不必知道這個型別怎麼登記）。
- **協議**：`kNetProtocolVersion` 5 → 6（可靠通道多一個種類，舊 Client 要被 `ProtocolMismatch` 擋下）；協議雜湊收 Client 訊息的名字、順序、codec 版本，和伺服器訊息分開算（方向不同，同名不會撞）。
- **大小**：一則訊息走可靠通道的分片（`Connection.hpp:21-25` 的 pieces），上限照現有的 `maxMessageBytes`；不另設。
- **送不出去與過期**：連線拒收（佇列滿、太大）時計數（新計數）、不重送——和 `ServerMessage` 的 `reliableRejected` 同一種語意；要送到由產品重送（第 6.3 節的上繳就是這樣）。每則帶 World 世代與 epoch，伺服器照 `Inputs` 的做法丟掉過期的（`Replication.cpp:1997-2003` 的退路、`:247-258` 對 `Confirm` 的檢查），計進現有的理由。伺服器換 World 時 Client 不會再收到 `PeerConnected`（`NetModule.cpp:78-89` 對 `:105-110`），所以產品不能只在連線建立時送一次。
- **順序**：同一條可靠通道上，Client 訊息照寫入順序到；和輸入（Unreliable）之間不保證先後（Unity `IRpcCommand.cs:75-79` 同樣聲明）。
- **不做**：請求編號與冪等是遊戲的（遊戲把編號放在 `M` 裡，第 6.3 節）；net 只保證傳輸層不重複（NT-3 現有）。不回滾、不進 digest：Client 訊息不是輸入，不綁 tick（要綁 tick、要預測的走輸入，背包研究第 39 行的分法）。

### 5.3 和現有條文

- NT-1 (3)「複製」→ 加「遊戲的訊息（兩個方向）」；NT-3 補「Client 訊息的傳輸鍵同可靠訊息；請求的冪等由產品放在訊息裡」；NT-6：沒有 `ClientMessage` 登記的 World 什麼都不多（守衛照 NT-6 現有的比法）。
- RC-NT14（新）：有點名的產品需要 Client 訊息和某個 tick 綁定、或要 Client 預測它的結果（那它應該是輸入，不是訊息）；或 Client 訊息和輸入的先後成了判定的前提。

### 5.4 協議版本 6 的牽動（修訂 1；查到 2026-12-01 的 origin）

- **程式**：常數只有一處，`engine/modules/net/include/engine/net/Handshake.hpp:33`（上面 `:24-32` 的版本沿革加一行「6：可靠通道多一種 Client 訊息」）。比對在 `CompareFacts`，照數字比，不改。測試只有 `tests/common/net/SessionTests.cpp:110` 用到，寫成 `kNetProtocolVersion + 1`，不改。#393 已合併的 net 程式除了這個常數，沒有讀版本號的地方。
- **協議雜湊**：產品的協議雜湊**不含** `kNetProtocolVersion`（`engine/modules/net/src/Replication.cpp:23-43` 的 `NetRegistry::Hash`；門宣告第 494 行的更正）。所以核心 PvP 的 `report` 行裡的協議雜湊變，是因為多了登記（遊戲的兩種 `ServerMessage` 以 `m:` 進雜湊，`ClientMessage` 用新的前綴、和 `m:` 分開，第 5.2 節），不是因為版本號（第 8.4 節 J-3、第 9 節照這個改）。
- **文件**：`net.zh-Hant.md:120` 的「網路協議版本」那一列還寫 4（#393 升到 5 時沒改到）；第 6 步一起改成 6，沿革補 5、6。
- **開著的 PR**（2026-12-01 的 head）：#384 `2132e237`、#390 `b1c9d8a7`、#394 `b8198dff`、#397 `8368330e`、#400 `02df5b01`、#401 `b72a1b9d`、#402 `bd527be3`、#403 `83100e85`——都**不碰** `engine/modules/net/**`、`tests/common/net/**`、`net.zh-Hant.md`、`Handshake.hpp`。I2（#401）的撿起走每 tick 的輸入，寫明「不碰 net」（它的第 103 行）；#402 寫明 net 的協議雜湊不受影響（它的第 279 行）。現在沒有別的卡也要升版本號；之後若有，兩邊都改 `Handshake.hpp:33`，後合的取較大的號、沿革各寫一行。
- **執行中的程式**：版本不同的 Client 與 Match 互相拒絕（`ProtocolMismatch`），這正是升版的目的；每次升版都一樣（#393 升到 5 時也是）。要注意的：
  - Linux 主機（192.168.3.20，`~/Workspace/` 下）、區網試玩包、場次腳本裡**存檔批合併前建的執行檔**，和合併後建的連不上；跨機器的試玩（例：Windows 的 Client 連 Linux 的 Match）兩端要用同一個 commit 重建。
  - `network` 標籤的測試（worker、`*_cross`）兩端從同一棵樹建，不受影響；只在本機跑的規則不變。
  - CI（L1）每次都從同一個 commit 建兩端，不受影響。
- **Go 服務**：不碰 net 協議（Gateway、房間、分配 Match 只講 HTTP 與 Match 的命令列），不受影響。

---

## 6. 設計：遊戲的部分

### 6.1 Client 存檔的檔案（格式與版本）

- **位置**：`<資料目錄>/save.json`（和現在的 `solo-save.json` 同一個資料夾，`Screens.cpp:269-271` 的 `dataDirectory`；函式改名 `SavePath`）。單機、聯機同一份（P1）。
- **格式**（JSON Module；version 1，新格式的第一版）：

```json
{
  "version": 1,
  "carried": [
    { "item": "nailer_v2", "slot": "primary", "rounds": 12 },
    { "item": "nail_ammo", "slot": "pocket_1", "count": 120 }
  ],
  "stash": [
    { "item": "nail_ammo", "count": 30 }
  ],
  "record": { "games": 3, "deaths": 5 }
}
```

- `carried`（身上）：每件＝S7 的一件（`CarriedItem`）：`item`（S2 的 `id`）、`slot`（S5 的格名）、`rounds`（有彈匣的武器）、`count`（可堆疊的）；0 的欄不寫。順序沒有意思（格名決定位置）。
- `stash`（倉庫）：每件＝物品 `id`＋實例狀態，**沒有** `slot`（倉庫還沒有格子；格子是 I4／I5 的，到時倉庫的格式升版）。
- `record`（戰績，E1 已定，`-save-loadout-e`）：`games`（局數）、`deaths`（死亡數），都是非負整數；必填（新存檔寫成 `{"games": 0, "deaths": 0}`），缺了或型別不對是 `BadSave`。計數時機見第 6.7 節。
- **讀**：檔案不在＝新玩家＝空存檔（`carried`、`stash` 空，P17）。`version` 不是 1、JSON 壞了、欄位型別不對、`carried` 有沒有 `item` 或 `slot` 的件 → **讀取失敗**，原因寫在錯誤裡（`SaveFailureCode::BadSave`，沿用現在 `SoloSaveFailureCode` 的四種，型別改名）。存檔層**不檢查**物品 `id` 認不認得、格放不放得下：那是進場時 `PlanCarried` 的判斷（I1），存檔照原樣保存（之後版本可能認得）。
- **讀不了時**：不讓進場（單機、聯機都一樣），房間畫面顯示原因；**不覆蓋**讀不了的檔（之後寫會毀掉玩家的資料）。
- **寫**：一律整份寫、先寫暫存再改名（`WriteLocalText`，第 1.2 節）。
- **舊檔**：`solo-save.json` 不讀、不刪（卡片自判，第 12.1 節）。

**型別**（`games/object_fps_pvp/include/object_fps_pvp/client/Save.hpp`，取代 `SoloSave.hpp`）：

```cpp
struct StashedItem final { std::string item; std::uint32_t rounds = 0; std::uint32_t count = 0; };
struct PlayerRecord final { std::uint64_t games = 0; std::uint64_t deaths = 0; };
struct PlayerSave final {
    std::vector<world::CarriedItem> carried;  // S7
    std::vector<StashedItem> stash;
    PlayerRecord record;                       // E1 (v8-arch-gyo2-save-loadout-e)
};
Result<PlayerSave, SaveFailure> ReadSave(const std::string& path);     // missing file: the empty save
Result<void, SaveFailure> WriteSave(const std::string& path, const PlayerSave& save);
```

`PlayerSave` 這個名字從 `match::` 搬到 `client::`（舊的整個拿掉，第 6.7 節）。

### 6.2 單機的讀寫時機

1. **進場**（單人房按開始，換到 `SoloGame` 之前）：`ReadSave`。失敗 → 留在單人房、顯示原因。成功 → `carried` 經 `MatchWorld`／Local 的選項放進 `CarriedAtEntry.byUser[本機使用者]`（I1 的入口，`PvpWorld.hpp:223-225`）；Client 記住這份進場清單。
2. **進場時被拒的件**：`SpawnLocalPlayer` 用完清單後，`CarriedAtEntry.refused` 有東西 → Frame World 寫一次：把那幾件從 `carried` 移到 `stash`（`rounds`、`count` 照原樣）。沒有被拒的就不寫。找回是哪幾件用清單裡的位置：`CarriedRefusal` 加一個 `index`（在清單裡的第幾件，I1 的型別，加欄不改形，第 6.10 節）。
3. **這局結束**（現在＝單人撤離，`Evacuate`）：讀這一局模式的 `result.write_back`（第 6.5 節）。寫回 → `carried` ＝ `CarriedOf(玩家)`（第 6.5 節）；不寫回（D2：這局不改存檔）→ `carried` 不動，也就是進場那份（進場被拒的件已在第 2 點移到倉庫）。戰績照第 6.7 節（局數 +1、死亡數加上這局的；E1）。寫一次。
4. **中途退出、當機、死亡**：不寫。死亡後重生，物品留在身上（I1 的重生規則），撤離時照 3。

### 6.3 聯機上繳的協議

**遊戲的訊息**（`games/object_fps_pvp/include/object_fps_pvp/world/CarriedWire.hpp`，codec 由遊戲寫，兩端同一份）：

| 訊息 | 方向 | 內容 | 走 |
|---|---|---|---|
| `HandInCarried` | Client → Match | `request`（uint64，這次進場的編號，Client 取一次、同一局不換）、`items`（`CarriedItem` 的清單） | `NetEntry::ClientMessage`（第 5 節） |
| `CarriedReceived` | Match → 送出上繳的那個 Client | `peer`（**不上 wire**，只給 `recipient` 用）、`request`、`intact`（true＝這條連線控制的玩家身上就是照這份清單生成的那一份；false＝這次沒有生成，見下表）、`refused`（被拒的件：清單裡的位置＋原因文字） | `NetEntry::ServerMessage`，`recipient`＝`[](const CarriedReceived& m) { return m.peer; }` |
| `CarriedOut` | Match → 那個玩家的 Client | `peer`（不上 wire）、`request`、`refused`（同收據，收據沒到時 Client 從這裡補）、`items`（這局帶出來的身上）。修訂 10 拿掉 `fromHandIn`（第 17.5 節） | 同上 |

- **收件者**：`ServerMessage` 的 `recipient` 只看訊息內容（`Replication.hpp:975-976`、`:685`），所以兩種回覆都帶 `peer` 欄；codec 不寫它（Client 收到的 `peer` 是 0，Client 不讀它）。
- **wire 上用字串的 `id` 與格名**（不用表的索引）：被拒的一件可能是 Match 的表裡沒有的 `id`，索引表示不了；三個用處同一份資料（P10）。長度上限：`id` 64 bytes、格名 32 bytes（S2、S5 的上限），件數用 u16。這是 wire 的安全上限，不是玩法的數量（P13）。
- **`ServerMessage` 不保證送到**：被連線拒收時只計 `reliableRejected`、不重送（`Replication.cpp:836-840`；`net.zh-Hant.md:243`）。所以收據可能不到，Client 用「重送上繳＋Match 冪等地再回」補（下面 Client 第 3 點、Match 的表）。

**Client（`MultiGame`，net client 角色；讀檔、寫檔在 Frame World，收送訊息在 Sim World，中間照 `ClientView` 的交換，`ClientWorld.hpp:17` 一帶）**：
1. **進場清單**（Frame World 的 Resource `EntryCarried{request, items, receipt}`）。每次建 `MultiGame` 時：
   - `ScreenChange` 帶著上一個 `MultiGame` 的 `EntryCarried`（新欄 `entry`）→ 沿用，不重讀檔、不換 `request`。只有「同一個 Match 換模式或地圖重建」這條路會帶（`ClientWorld.cpp:1734-1741` 的 `LeaveOnEnd`，同一個 `connect`）。
   - 沒帶 → `ReadSave`、新的 `request`。包含三條路：房間按開始、`--connect` 在 splash 之後直接進（`client_main.cpp:757`）、離開後再進新的一局。讀不了 → 不進，回上一個畫面（房間、大廳；`--connect` 時回主選單）並顯示原因。
   - 這一局結束或離開時丟掉。只在記憶體：當機時沒了，這和「當機＝死亡＝全丟」一致，不另寫磁碟。
2. **什麼時候送**：**內容比對通過之後**才送——`MatchInfo` 已經到（`arenaId` 不是空的、`wallsDigest` 不是 0）、自己的地圖載完（`MapStage::Done`），而且 `FollowMatchContent`（`PvpWorld.cpp:828-857`）比完是 `None`。比對不合時一件都沒交出去，存檔原封不動（`LeaveOnEnd` 照現在回去）。`MatchInfo` 是複製的 Resource，入座前就送給每個 Peer（`Replication.cpp:599`、`:844`），所以「等比對」不會和「Match 等清單才入座」互相卡住。
3. **送與重送**：每條連線（重連也算）都要拿到一份這條連線的收據。比對通過後，**先寫存檔的 `entry`**（第 17.3 節；寫失敗就不送、離開這一局，存檔沒動），再送 `HandInCarried{request, items}`；每 `client.json` 的 `hand_in.resend_seconds` 秒沒拿到就再送一次，同一個 `request`、同一份清單。從第一次送算起 `hand_in.give_up_seconds` 秒都沒拿到 → 關連線、進 `ResumeMatch`（`entry` 不清：網路失敗算意外，第 17.4 節）。秒數放設定檔（第 17.8 節）。
4. **收據**：這一局**第一次**拿到的收據（`request` 相同）→ 寫一次檔：`carried` 清空、`refused` 那幾件移到 `stash`、局數 +1（第 6.7 節）、`entry.received` 改成真（同一次寫）。之後拿到的收據只停止重送，不寫檔。寫失敗 → 不清 `entry`、只關連線（Match 照斷線保留座位；下次啟動 `ResumeMatch` 接回、拿原收據再寫，第 17.4 節）。

**Match**：
- **選項**（`MatchWorldOptions`）：`waitForHandIn`（預設 `false`＝I1 現在的行為：連上就入座，沒有清單＝空手，測試與 A/B 經 `carried` 給清單）；`match_main.cpp` 設 `true`。等上繳的逾時：`match.json` 的 `hand_in.timeout_seconds`（`match_main` 讀出後經 `MatchWorldOptions` 傳進；程式碼不留預設，第 17.8 節）。
- **等待與收據的狀態**（`SeatedPlayers`，`HashValue` 空）：等著的連線（Peer → 從哪個 tick 開始等）；上繳到、還沒用的清單，**以送出的 Peer 為鍵**（不以 `userId`，同一使用者兩條連線先後上繳不會互相蓋掉）；每個使用者這一場用過的 `request`、它的拒絕、由它生成的玩家（`entryPlayer`）；已結算的 `request`。
- 新 System `TakeHandIns`（`Main`／`Update`，在 `SeatPlayers` 之前）讀 `Message<FromPeer<HandInCarried>>`，每則（送出的 Peer P、使用者 U、編號 R）照這個表：

| 情況 | 做什麼 |
|---|---|
| R 是 U 已結算的 `request` | **重送原本的 `CarriedOut`**，然後關這條連線（`CarriedOut` 收到、寫檔前當掉 → 重開拿得回結果；第 17.5 節） |
| R 是 U 的進場 `request`，U 的角色 P 是它的 `entryPlayer` | **接手**：`PeerControls` 指向 P、P 離開空座位、保留 −1；回原收據 `intact = true`（收據丟了、斷線重連、當機重開都走這一列；第 17.2 節） |
| U 有角色、R 不同（新的 R′） | U **已放棄 P**（取消重連後再進來、同一帳號另一台機器）：`Depart(P)`（物品照 Q4 刪）、記「已離開」、回拒絕「left the match」並關這條連線（第 17.2 節；不再整份移進倉庫） |
| U 已結算、用新的 R′ | 記「已離開」、拒絕（#406 第 4.5 節末段、第 8 節；3b 實作時對齊） |
| 其他（U 沒有角色、沒離開過） | 存成 P 的待用清單 |
| U 已離開這一局（保留逾時、主動離開） | 到不了這裡：admission 就拒絕「left the match」（Q2 A，第 17.2 節） |

**I4-death 宣告修訂 6（2026-12-10，含更正 1）改了上表「U 有角色、R 不同」一列**：使用者決定「拒絕重連等同死亡，和手動退出一個邏輯」——舊行為 `Depart(P)`（刪人物與物品）改成 P **等同死亡**（照 `death` 規則的 `items.on_death`：`corpse` 在腳下留屍體，`keep` 跟人物一起刪；Main 的 `LeaveAsDead`），記「已離開」、拒絕並關連線不變。詳見 [inventory-i4-death-declaration.zh-Hant.md](inventory-i4-death-declaration.zh-Hant.md) 第 4.8 節；手動退出（`LeaveMatch`）同樣改成等同死亡。

- `SeatPlayers` 改這幾處（第 17.2 節的座位規則一起看）：
  - **接手等上繳確認**（修訂 10 推翻本卡原本自判的「接手不等」，#406 第 4.5 節、敵對式檢查 blocker 2）：同一 userId 的新連線要接手既有角色 P 時（同一幀結束的、還開著的舊連線、空座位三條路），**先不交控制**：P 放進或留在空座位、輸入歸零，等新連線的 `HandInCarried{R}`，照上表判。舊連線照 11-25 的決定立刻被關（P6 不變）。`waitForHandIn = false` 時照現在立刻接手（`ReplaceTests.cpp:82` 照舊）。
  - **新入座**：`waitForHandIn = false` 照現在（`byUser` 的清單或空手）。`true` 時，P 有待用清單才入座、生成物品；沒有就記成等著，等清單到的那一幀入座。等超過 `match.json` 的 `hand_in.timeout_seconds` → Match 關掉這條連線（理由寫明；Client 回去，存檔沒動；接手中的角色留在空座位，保留照算）。偏離 Unity 的只有「連線照舊建立、等的是入座」，逾時照 Unity 的核准逾時（`NetworkStreamConnectionComponent.cs:121`）。
  - **清單用一次**：用完就拿掉（待用清單、`byUser` 的那一份都一樣；Match 不留玩家資料，P5；也修掉 I1 重連再生成的問題，第 1.4 節；I1 已決定自己做這一件，`-i1-gap1-deferred`，合併後已有就不重寫）。生成時才記成「用過」（記錄 R、拒絕、`entryPlayer`），同一 System 回收據給 P、`intact = true`。拒絕照 I1 記進 `refused`。
- **斷線不是離場**（修訂 10，`-disconnect-keep-seat`）：連線結束、同一幀沒人接手 → 角色**不刪**，進空座位（第 17.2 節）。**離場**（`Depart`：保留逾時、主動離開、已放棄的接手、結算時還掉線）才處理物品：Q4 A＝同一個 System 先刪角色 `HeldItems` 裡的每件、再刪角色（`ItemIn` 維持 `Detach`，I4 換成掉地上或屍體時只換這一段）。原本「`SeatPlayers` 刪玩家時物品一起刪」的修法已被推翻（`-i1-gap1-deferred`）。
- **記下的狀態留到 Match 結束**：它們是協議的收據，不是玩家的物品資料（P5 的「不留玩家資料」指的是存檔內容）。

**順序**：`CarriedReceived` 跟在入座那個 tick 的結構更新後面送（第 1.3 節），送到時玩家與物品已經在 Client 的 World 裡；送不到時照上面的重送補。

### 6.4 斷線、當機的語意（聯機）

修訂 10：照 #406（`v8-arch-gyo2-disconnect-keep-seat`）重寫。斷線保留座位、主動離開、自動重連的完整設計在第 17 節。

- **收據之前**（內容比對不合、握手被拒、逾時、Match 的等待逾時）：存檔沒動；`entry` 若已寫（上繳前寫），照第 17.4 節：網路失敗進 `ResumeMatch`，比對不合或被拒則清掉。Match 那邊若已入座，角色照斷線保留。
- **收據之後**：存檔的「身上」已空。**斷線、當機、關窗、kill**（遊戲自己的「離開」以外的一切）＝意外：`entry` 還在；Match 保留座位 `hold_seconds`（模式規則表 `seat`）；Client 還開著就自動重連，關了就在下次啟動時自動重連（`ResumeMatch`），接回原角色。保留逾時沒回來 → 離場（物品刪掉，Q4 A）、死亡數 +1（判已結束時補記）。
- **選單「この対戦を離れる」**＝主動離開：先清 `entry` 寫檔，再告訴 Match（`LeaveMatch`），Match 立刻讓他離場（第 17.6 節）。這取代原本聯機的「撤離」。
- **結算時還掉線**（P5，11-25）：當成離場；`CarriedOut` 送不到 → 全丟。`sandbox`（D2 不寫回）也一樣（D2 的還原只在收到 `CarriedOut` 時做）——P5 與 D2 一起的結果，交核准時一併確認（第 17.10 節）。
- **已知縫**（P14 原型接受，寫明）：
  - 收據沒寫進磁碟、Client 一直沒回來（超過保留）：Match 刪了物品、Client 的「身上」還在 → 玩家**保住**東西（不是複製）。#406 之後，保留內回來就拿到原收據，縫變窄。I4 段若把離場改成「掉在地上」，這條縫要一起處理（#406 第 4.8 節）。
  - **入座到 Client 寫檔成功之間的窗口**：Client 在這段時間當機，`entry.request` 讓重開接回原角色（不再整份進倉庫，第 17.2 節）。一旦有了把物品交出去的方法（I4 的丟下、交給別人），在這段窗口交出去再當機仍會複製；I4 段處理，本批不擋輸入。使用者知情（`-save-loadout-approved`：#406 Q6 補的是重開這一半）。
  - 「關掉重開躲危險」：關窗、kill 算意外、保留座位，擋不完全；使用者判斷上線後再看（`-keep-seat-net-settings-and-tradeoff`）。
  - 同一個資料目錄同時開兩個 Client：沒有檔案鎖，後寫的蓋掉先寫的（卡片自判）。
  - 同一帳號兩台機器：後來那台用自己的 R′ 上繳 → 前一台的角色離場、後來那台被拒（#406 第 12 節）。
  - 存檔在玩家電腦上，可以手改（使用者已接受）。

### 6.5 這局結束與結算回傳

- **Match 端入口**（決策點 G 已定 G1，`-save-loadout-g`）：World 訊息 `EndRound{userId}`（遊戲的 Message）由遊戲或地圖的規則寫（P7、P9）。本批不寫死誰寫；出貨的遊戲裡暫時沒有人寫，由測試驅動；第一個寫的是帶來「這局結束」的那一批（例：撤離點）。在那之前，聯機的撤離照舊＝離開＝死亡、不寫回。新 System `SettleRounds`（`Main`／`Update`，在 `SeatPlayers` 之後）對每個：
  1. `CarriedOf(world, 玩家)`：走玩家的 `HeldItems`，每件 → `CarriedItem{Item 的定義的 id, ItemIn.slot 的格名, Magazine.rounds, Stack.count}`，照 S5 的格序排（不照 `HeldItems` 的順序，統合 S4）。拳頭不是物品實體，不會出現（P11）。
  2. `CarriedOut{peer, request, refused, items}` 送給那個玩家的 Peer；同時把內容記在這個使用者的結算紀錄（已結算的 R 再上繳時重送，第 17.5 節）。這個玩家在空座位上（結算時還掉線）→ 當離場，不送（P5）。
  3. 同一個 System 刪掉玩家與他的物品（結果送出之後，World 裡不能再有會變的那份），拿掉 `SeatedPlayers.byPeer` 的那一筆與 Peer 的 `PeerControls`（之後連線結束時不會再刪一次），把 R 記成已結算（重送的上繳不再入座，第 6.3 節的表）。
- **Client**：收到 `CarriedOut`（`request` 相同）→ Frame World 寫一次檔，然後離開這一局（回大廳）：
  - **收據還沒處理過**（收據丟了）：先補收據那一步（`refused` → `stash`、局數 +1），而且這時存檔的 `carried` 就是進場清單，下面的結果**取代**它、不移到倉庫（移過去就變成兩份）。
  - **寫回**：`carried` ＝ `items`。
  - **不寫回**（D2，`v8-arch-gyo2-save-loadout-d`：這局不改存檔）：`carried` ＝ 進場清單扣掉 `refused` 那幾件（被拒的件已在倉庫，再放回就變成兩份）。`items` 不用。修訂 10：#406 Q2 A 之後沒有「空手再入座」，`CarriedOut` 的 `fromHandIn` 欄與「false → `carried` 空」的分支拿掉（第 17.5 節）。
  - 戰績照第 6.7 節（死亡數同一次寫；E1）。
  - 收據已處理過、`carried` 卻不是空的（只會在同一資料目錄開兩個 Client 時發生）→ 原本的移到 `stash`，不丟。
- **單機**同一個 `CarriedOf`、同一個「寫不寫回」的讀法（第 6.2 節第 3 點）。單機沒有中途的離場，所以單機的「不寫回」一律是「進場那份扣掉被拒的件」，和聯機 `fromHandIn` 為 true 時相同。
- **中途離開**（聯機：選單離開、保留逾時）不是這局結束：照 P3 是死亡、全丟，不論模式寫不寫回（D2 的「還原」只在收到 `CarriedOut` 時做）。斷線本身不是離開（第 6.4 節）。
- **修訂 11（#422 之後的現況）**：`result` 是規則種類表（`world/Rules.cpp` 的 `kRuleKinds`）的一列，`RuleTables::result`，兩端必填；出貨放在共通規則 `rules/rules.json`（`"result": "rules/result_write_back.json"`，`true`）。單人與聯機的 Client 都從 `GameContent::RulesOf(端, 隊伍規則)` 組好的 `tables.result` 讀（`ClientWorld.cpp` 的 `GameOrigin`）。Q2 B：場地規則（`stages/`）由 #421 T 建立後，`result` 移到場地規則（訓練不讀不寫，D13 B）。下面是改前（模式時代）的設計，刪線不改寫，留作紀錄。
- ~~**「寫不寫回」的設定**（決策點 C 已定 C1，`v8-arch-gyo2-save-loadout-c`）：模式規則表的新種類 `result`。~~
  - **檔**：`assets/object_fps_pvp/rules/` 下，`{ "version": 1, "write_back": true }`。兩個模式的值相同就共用一個檔（照 `movement_rules.json` 的共用法）；不同就各一個（`core_pvp` 填 `true`，PvP 的結果是要帶出去的；`sandbox` 填 `false`，D2 已定，`-save-loadout-d`）。值不同，所以兩個檔：`rules/result_write_back.json`（`core_pvp`）、`rules/result_no_write_back.json`（`sandbox`）。
  - **模式檔**：`core_pvp.json`、`sandbox.json` 的 `rules` 都加 `"result": "rules/…"`。
  - **讀法**（`src/world/Modes.cpp`）：認得的種類加 `result`（`:143-144` 的清單；I1 合併後是 `movement`、`damage`、`death`、`result`）。**必填**：模式的 `rules` 沒有 `result` → 讀取失敗「rules names no result rules」（照 `:161` 的 `movement` 必填的寫法；程式不留預設，`-weapon-data-a` 的精神）。`version` 不是 1、沒有 `write_back`、`write_back` 不是布林、多出不認得的鍵 → 讀取失敗，原因寫明是哪個檔、哪個鍵（照 `movement`、`damage` 表的讀法）。
  - **放哪**：讀進 `ModeContent`（新欄 `result`，型別 `sim::ResultRules{bool writeBack}`，和 `movement`、`damage` 並列），單人與聯機的 Client 都從自己載入的模式讀。
  - **雜湊**：進 `rulesDigest`（`Modes.cpp:186-203` 的 `RulesDigest` 多收這張表），兩端一致；Client 讀自己的那份（和 Match 的由 `rulesDigest` 保證相同），Match 不必在訊息裡帶。
  - **範圍**：只管「這局結果寫不寫回」。「這局怎樣算結束」不在這張表（G1：由帶來它的那一批定）。地圖檔（arena）不加任何欄位。
  - **已知的取捨（使用者知情接受）**：`core_pvp` 的 `arenas` 是空＝全部地圖、包含訓練圖；在 `core_pvp` 下玩訓練圖照 `core_pvp` 的 `write_back`。要排除得另改 `core_pvp` 的地圖清單，不在本批。
- **結算的內容**（帶出的戰利品、擊殺數…）是遊戲層的畫面，本批不做（P7）；`CarriedOut` 只帶存檔要的那一塊。帶來「這局結束」的那一批可以在旁邊加它自己的訊息。

### 6.6 Match 的資料結構與 codec（P5）

`CarriedItem`（I1）、`CarriedWire.hpp` 的三種訊息與 codec 在 `object_fps_pvp_world`（兩端共用的程式庫）；Match 只在記憶體裡經過（收到 → `CarriedAtEntry` → 生成 → 拿掉），不寫磁碟、不經任何服務。

### 6.7 撤掉 D7 存檔服務

**刪**：
- C++：`match/PlayerSave.hpp`／`.cpp`、`match/SaveSync.hpp`／`.cpp`、`world/MatchSaves.hpp`／`.cpp`；`match_main.cpp` 的 `--saves`、`WithMatchSaves`、失敗記錄（第 1.1 節的行）；`client/Gateway.hpp` 的 `SaveAnswer`、`ParseSave`，`Gateway.cpp` 的 `SaveRequest`、`ParseSave`；`LobbyScreen.cpp` 經 Gateway 讀戰績的那一路（每 5 秒的呼叫、`RecordText(SaveAnswer)`）；`CMakeLists.txt` 的三個來源檔與註解；Match 若不再用 `GYO::Http` 就拿掉連結（實作時看）。
- 測試：`PlayerSaveTests.cpp`、`SaveSyncTests.cpp`、`world/SavesTests.cpp`；`ClientTests.cpp` 裡大廳讀戰績的呼叫（`:2248`、`:2774`）改成讀本機存檔。
- Go：`services/saves/`（整個）；`gateway.go` 的 `Saves` 設定與 `GET /v1/saves/me`；`matches.go`、`local.go` 的 `Saves`／`--saves`；`stack.go` 起 saves 服務的那段；`cmd/services/main.go` 的 `saves` 子命令與 `--saves`；對應的 Go 測試行（`gateway_test.go:45`、`stack_test.go:343-348`）。
- 突變：`mutations.json` 裡 find 在被刪檔案的條目一併拿掉（第 8.3 節列為改判定）。

**戰績改放哪裡**（決策點 E 已定 E1，`v8-arch-gyo2-save-loadout-e`）：Client 存檔的 `record{games, deaths}`。

| | 局數 `games` | 死亡數 `deaths` |
|---|---|---|
| 單機 | 這局結束（撤離）時 +1，和「身上」同一次寫；不論寫不寫回 | 同一次寫，加上這局的（`ClientView::deaths`，現有） |
| 單機中途離開、當機 | 不加（現在的行為：只有撤離才記） | 不加 |
| 聯機 | 收到 `CarriedReceived` 時 +1，和清空「身上」同一次寫（進了場才算一局） | Client 數自己玩家的死亡（新的 Frame 計數，照 `CountLocalDeaths` 的判法、gyo2 `82b0f9f2` 的 `PvpWorld.cpp:124`（I1 `dcf9d274` 上是 `:135`）的 `CountDeath`，讀複製來的 `PlayerCombat`）；離開這一局時寫：收到 `CarriedOut` 時和「身上」同一次寫，正常離開（Esc、連線結束回大廳）時另寫一次、只動 `deaths` |
| 聯機當機 | 已在收據時加過 | 這一局的沒記到（使用者知情接受：從 Match 權威變成盡量記） |

- 每次寫都是「讀現在的檔 → 改 → 整份寫」，不蓋掉別的欄。
- 大廳與單人房讀本機存檔顯示，文字照現在（大廳「戦績：出撃 n 回・死亡 n 回」、「まだありません」；單人房「出撃 n 回・死亡 n 回」），只是來源從 Gateway／`solo-save.json` 換成 `save.json`；讀不了時顯示原因（照第 6.1 節）。大廳不再每 5 秒問 Gateway，在進大廳時讀一次。
- 舊的 `solo-save.json` 不搬：戰績從 0 開始（使用者知情接受，第 12.1 節）。

**文件**：`games/object_fps_pvp/docs/gateway-declaration.zh-Hant.md` D7 標「撤回（`v8-arch-gyo2-save-loadout-rules`）」並指向本宣告；第 37 行段 4、第 60 行 saves 服務、第 76 行 `GET /v1/saves/me`、第 123-125 行跟著改；`gateway-client-handoff.zh-Hant.md` 第 4 節；`game-flow-declaration.zh-Hant.md` P7、3.3、第 36-38 行。舊 dev_log 不改。

### 6.8 存檔不進每幀狀態，不影響回滾與權威 digest

- 存檔只在進場讀一次、在這局結束（或收據）寫一次；都在 Frame World，不在固定步裡。
- `CarriedAtEntry` 的 `HashValue` 是空的（I1，`Carried.cpp:9`），`SeatedPlayers` 新加的等待與收據也不進 hash；進 digest 的只有生成出來的物品實體（I1 已經算進）。
- 兩個訊息（`CarriedReceived`、`CarriedOut`）在 Client 上不回滾：`DeliverServerMessages` 標 `OneEndOnly`、在 `PreUpdate`，不在回滾重算的範圍；`HandInCarried` 不是輸入。
- `CarriedOf` 只讀。
- 權威 hash 不依賴數量（P13）：件數、格名、`id` 都來自資料；wire 的上限只是安全上限。
- 入座的時間點本來就看連線何時建立（`PeerConnected`），多等一則可靠訊息不改變「Match 決定、Client 照收」的分工。

### 6.9 範圍的限界（本批不做）

- 「身上」↔「倉庫」搬東西的畫面（整備畫面）：之後的批（商人批或整備批，開卡時定）。本批之後，倉庫只會因為「進場被拒」而有東西。
- 結算畫面、結算內容（P7）。
- 「這局結束」的規則本身（G1 已定，`-save-loadout-g`）：聯機撤離點等，由帶來它的那一批做。
- 商人：另開一批，排在存檔批之後（`v8-arch-gyo2-merchant-placement`）。
- 倉庫的格子（I4／I5）。

### 6.10 和 I1、I2 的介面依賴

| 用到的 | 在哪 | 本批怎麼改 |
|---|---|---|
| `CarriedItem`、`CarriedAtEntry`、`PlanCarried` | I1 `Carried.hpp` | 不改形；`CarriedRefusal` 加 `index`（加欄） |
| `SpawnCarried`、`SeatPlayers`、`SpawnLocalPlayer` | I1 `PvpWorld.cpp` | 入座等清單、清單用一次；離場刪物品（I1 或 I2 已做就不重寫，第 6.3 節） |
| `ItemIn`、`HeldItems`、`Item`、`Magazine`、`Stack`、S5 的格序 | I1 | 只讀（`CarriedOf`） |
| 模式規則表的種類 | `Modes.cpp`（I1 加 `death`） | 加 `result`（必填，第 6.5 節）；I1 合併後照 `death` 的加法 |
| 死亡掉落、撤離時的物品處理 | I2 #401 排到 I4 段（`-inventory-i2-q4`） | 本批不碰 |
| 斷線時的座位與物品 | #406（`-disconnect-keep-seat`） | 本批不定；依賴它的條目見第 6.11 節 |

I1 合併時介面和這張表不同 → 停（第 11 節）。

### 6.11 待 #406 定案後對齊的條目（`v8-arch-gyo2-disconnect-keep-seat`）

**修訂 10：已對齊**。#406 定案（head `6eef0154`，修訂 6；Q7 A 併進本批），下表每一列與「秒數放設定檔」都已改寫進正文（第 4、6.3、6.4、6.5、8、12.1 節）與第 17 節。**這些條目與第 17 節是這次要另交使用者核准的範圍**（第 17.10 節）。以下保留對齊前的清單當紀錄。

使用者推翻了「斷線（連線結束）就刪玩家、物品一起刪」的方向，改成**斷線保留座位、同一個 `userId` 重連接回原本的實體**，由 #406 先寫宣告。本宣告不先定新規則；下面這些條目是用舊前提（斷線＝離場＝刪玩家與物品）寫的，#406 定案後逐條對齊，再交使用者核准：

| 條目 | 在哪 | 用到的舊前提 |
|---|---|---|
| 收據在路上時斷線、沒重連；重連後同一個 `request`「空手入座」、`intact = false` | 第 4 節兩列；第 6.3 節 Match 的表「R 是 U 用過的 `request`」；第 12.1 節 | 斷線時玩家與物品已被刪，再入座只能空手 |
| 收據之後的斷線、當機、Esc＝Match 刪掉玩家與物品 | 第 4 節；第 6.4 節 | 同上 |
| Client 放棄重送、寫檔失敗時「主動離開，Match 會刪掉物品，所以不會兩邊都有」 | 第 4 節；第 6.3 節 Client 第 3、4 點；第 12.1 節 | 離開＝刪物品，靠它避免複製 |
| 離場時物品一起刪（孤兒物品的修法） | 第 6.3 節「離場」；第 12.1 節；第 13 節第 1 點 | 這個修法本身已被推翻（I1 照現狀合併，`-i1-gap1-deferred`） |
| `fromHandIn = false`（空手再入座）與 D2「不還原」 | 第 6.5 節；第 4 節 | 空手再入座只在斷線刪玩家時發生 |
| 已知縫：收據遺失時「沒有複製，因為物品刪掉」；入座到寫檔的窗口 | 第 6.4 節 | 同上 |
| 測試與突變：重連空手入座、離場刪物品、放棄與寫檔失敗後 Match 刪物品、`fromHandIn = false` 不還原、用過的 `request` 回 `intact` | 第 8.1、8.2 節 | 同上 |

**秒數與次數放設定檔**（使用者原則 `v8-arch-gyo2-keep-seat-seconds-in-config`，原話「秒數應該是給作者設定的，並且不要寫在代碼裡。放在配置中。」）：本宣告第 6.3 節把下面三個秒數寫成程式選項的預設值（`ClientOptions`、`MatchWorldOptions` 的預設），和這條原則不合。#406 會在 Client 設定檔加 `reconnect` 區塊，兩邊欄位的寫法要一致，所以等 #406 併入時一起對齊、一起交核准；本宣告先不定檔名與鍵名。

| 本宣告裡寫在程式的值 | 在哪 | 歸類 | 對齊後放哪 |
|---|---|---|---|
| 上繳的重送間隔 1 秒（`handInResendSeconds`） | 第 6.3 節 Client 第 3 點 | Client 運作參數（兩端不必一致；不進模式規則表、不進 `rulesDigest`） | Client 的設定檔，預設值寫在出貨的設定檔 |
| 上繳的放棄時間 10 秒（`handInGiveUpSeconds`） | 同上 | Client 運作參數 | 同上 |
| Match 等清單的逾時 15 秒，2026-12-30 起 25 秒（`handInTimeoutSeconds`；理由見 `pvp-black-hole-eyes-declaration.zh-Hant.md` 第 3 節） | 第 6.3 節 Match 的選項 | Match（伺服器）運作參數（各 Match 自己的；不進模式規則表、不進 `rulesDigest`） | Match 的設定（設定檔或啟動參數，照 #406 定的寫法），預設值寫在出貨的設定 |

不是秒數或次數、也不歸這條原則的（照舊）：
- wire 的安全上限（`id` 64 bytes、格名 32 bytes、件數 u16）：協議的資料格式（第 6.3 節），兩端必須一致，屬 codec，不是作者調的玩法或運作參數。
- `result.write_back`：已是模式規則表（遊戲規則，進 `rulesDigest`，第 6.5 節）。
- 戰績的計數（局數 +1、死亡數）：計數規則本身，不是可調的數值。
- net 第 1 步（Client 訊息）：沒有秒數或次數；佇列容量沿用 net 既有的 `ConnectionSettings::sendQueueCapacity`（作者已可設定）。
- 撤 D7 時拿掉的 `SaveSync` 常數（重試 5 次、16 tick 起的退避、320 tick 逾時，`SaveSync.hpp:56-59`）：隨 D7 一起刪除，不搬。

**不受影響的**（照舊）：存檔格式與單機的讀寫（第 6.1、6.2 節）；net 的 Client 訊息（第 5 節）；比對通過才上繳、重送、收據的冪等鍵、清單用一次（第 6.3 節的這幾點）；`result` 表、D2 的「不寫回＝這局不改存檔」本身（第 6.5 節）；戰績（第 6.7 節）；撤 D7（第 6.7 節）。

**對實作的影響**：第 1 步（net）不受影響（沒有秒數），核准後可照 B2 先做；第 3 步（聯機）裡受影響的部分，等 #406 定案、本宣告對齊並核准後才做（第 11 節）。

---

## 7. Design Invariants 與相關文件的改動（草稿；最終文字在合併前核准時定）

- **net 頁**（`net.zh-Hant.md`）：第 8 節「伺服器訊息」旁加「Client 訊息」一段（第 5.2 節的內容）；NT-1、NT-3、NT-6 補句、RC-NT14（第 5.3 節）；`kNetProtocolVersion` 6 的一行。
- **gateway 宣告**：D7 撤回（第 6.7 節）。
- **game-flow 宣告**：P7 改成「存檔在 Client，單機聯機共用（`-save-loadout-rules`）」；3.3 的撤離與存檔檔名。
- **模式配置宣告**（`mode-config-declaration.zh-Hant.md`）：規則表種類加 `result` 一行（必填，「這局結果寫不寫回存檔」，`-save-loadout-c`）。
- **統合宣告**：S7 的「定義者」欄補「存檔批：Client 端、wire（`HandInCarried`、`CarriedReceived`、`CarriedOut`）」；不改形狀。
- **RC（本批新增，記在本宣告與 game-flow 宣告）**：
  - RC-SAVE1：要跨裝置共用存檔、或要防作弊 → 存檔要回到伺服器端（推翻本批的「存檔放 Client」）。
  - RC-SAVE2：一份「身上」大到可靠通道的一則訊息放不下。
  - RC-SAVE3：要讓 Match 暫存結算、讓斷線的 Client 重連拿回（推翻 P4）。
- dev_log：實作那天的日期，和實作同一變更提交。
- v2 `README.md`：本宣告一行（本稿已加）。

---

## 8. 判定、測試與突變

### 8.1 案例（外部可驗；本機＋L1 三平台；network 標籤的只在本機）

**net**（`tests/common/net/`，`cpu` 標籤，`MemoryLink`；標記 `[nc-…]`）：
- 一則 Client 訊息到伺服器的 `Message<FromPeer<M>>`，`peer` 與 `userId` 對；三則照順序到；兩個 Client 各送，伺服器分得出誰送的。
- 大於一個 datagram 的訊息完整到（分片）。
- 沒連上時寫的訊息不送、計數 +1。
- 讀不了的 bytes → `PeerLedger` 的 `Malformed` +1，伺服器 World 不收到。
- 加一個 Client 訊息登記 → 協議雜湊變；兩端登記不同 → `ProtocolMismatch`；`kNetProtocolVersion` 6。
- 沒有 `ClientMessage` 登記 → World 的登記和現在逐項相同（NT-6）。

**存檔檔案**（`tests/object_fps_pvp/client/SaveTests.cpp`，`cpu`）：
- 寫了再讀，三塊相同；0 的欄不寫；倉庫的件沒有 `slot`。
- 沒有檔＝空存檔；`version` 2、壞 JSON、`carried` 缺 `slot` → `BadSave`，錯誤看得出原因。
- 不認得的物品 `id` 照原樣讀寫（存檔層不檢查）。

**模式的 `result` 表**（`tests/object_fps_pvp/RulesTests.cpp` 或模式讀取的既有測試檔，`cpu`）：
- 出貨的兩個模式都讀得到 `result`，值照資料（`core_pvp` 為 `true`、`sandbox` 為 `false`）。
- 模式的 `rules` 沒有 `result` → 讀取失敗，錯誤寫「no result rules」。
- `version` 2、沒有 `write_back`、`write_back` 是字串、多一個不認得的鍵 → 讀取失敗，錯誤看得出哪個檔、哪個鍵。
- 只改 `write_back` 的值 → `rulesDigest` 變；Client 與 Match 的 `write_back` 不同 → 內容比對不合（照現有的 `rulesDigest` 不合的路）。

**單機**（`tests/object_fps_pvp/world/LocalTests.cpp` 與 `client/ClientTests.cpp`，`cpu`）：
- 存檔的「身上」進場後成為玩家的物品（格、彈匣、疊數）。
- 一件被拒 → 那件移到倉庫、其他照放、寫一次。
- 撤離、寫回 → 「身上」＝玩家現在的；撤離、不寫回 → 「身上」不變；中途離開 → 檔案沒被寫（比對修改前後的 bytes）。
- 死亡重生後撤離 → 照撤離的規則（物品留在身上）。
- 存檔讀不了 → 不進場、顯示原因、檔案沒被改。
- 戰績：撤離（寫回、不寫回各一次）→ `games` +1、`deaths` 加上這局的死亡數；中途離開 → `record` 不變。

**聯機**（`tests/object_fps_pvp/world/` 的 Match＋Client 組合，`MemoryLink`，`cpu`；`UdpLink` 的一案標 network、只在本機）：
- 上繳 → Match 在清單到了的那一幀才入座（之前沒有玩家實體）→ `CarriedReceived` → Client 的存檔「身上」空、局數 +1。
- 握手被拒、逾時 → 存檔沒被改。
- `CarriedReceived` 之前斷線、保留內重連、同一個 `request` → 接手原角色、回原收據 `intact = true`、物品實體數守恆（沒有多出來）；保留逾時後再連 → 拒絕「left the match」（第 17.11 節）。
- 已在場上的使用者用另一個 `request` 上繳 → 整份拒絕 → 那個 Client 把整份移到倉庫。
- 斷線 → 角色還在、輸入歸零、座位不放；離場（逾時、主動離開、已放棄的接手、結算時還掉線）→ 角色與物品都沒了、`OrphanItems` 空（第 17.11 節）。
- 玩家被刪後重連 → 不再從舊清單生成（清單用一次）。
- `SettleRounds` → `CarriedOut` 內容＝離開前身上的（格序、彈匣、疊數）；Match 同一 tick 沒有那個玩家與物品；Client 照「寫回」寫 `items`；照「不寫回」（D2）寫進場清單扣掉被拒的件，`items` 不進存檔。
- D2 的邊角：進場時有一件被拒、這局結束且不寫回 → 那一件只在倉庫、不回「身上」（不變成兩份）；不寫回時中途離開 → 「身上」仍是空的（全丟）；不寫回時 Client 在結束前當機 → 「身上」空的（進場清單只在記憶體）。
- 戰績：收到 `CarriedReceived` → `games` +1；死亡兩次後正常離開 → `deaths` +2、其他欄不變；收到 `CarriedOut` → `deaths` 和「身上」同一次寫；Client 在離開前被關掉 → 這局的 `deaths` 沒加（寫明的取捨）。
- `waitForHandIn = true`：連上後、比對通過前 Match 沒有這個玩家；Client 比對通過才送 `HandInCarried`。
- 內容比對不合（例：只差 `result.write_back`、只差 `rulesDigest`）→ Client 沒送上繳、存檔沒被改（比對修改前後的 bytes）。
- `--connect` 直連（不經房間）→ 讀檔、上繳、入座；同一個 Match 換模式地圖重建 → 沿用同一個 `request`、同一份清單，Match 不再生成第二份。
- 收據被丟掉（測試讓那一則 `ServerMessage` 不到）→ Client 重送 → Match 回原本的收據、`intact = true` → 只寫一次檔、物品實體數守恆。
- 一直沒有收據 → `hand_in.give_up_seconds` 後 Client 關連線、進 `ResumeMatch`、`entry` 不清、存檔的「身上」沒被改。
- 等清單逾時 → Match 關掉連線、Client 回去、存檔沒被改。
- 同一使用者兩條連線先後上繳 → 各自的清單不互蓋，收據送回各自送出的連線。
- 接手：同一端點的新握手在同一幀接手玩家，不等清單（`ReplaceTests.cpp:82` 的情形）。
- 收據沒處理就收到 `CarriedOut` → 收據那一步與結果同一次寫、結果取代進場清單、倉庫只多被拒的件。
- （修訂 10 拿掉：沒有空手再入座，`fromHandIn` 已刪）新的 R′ 上繳時 → 原角色 `Depart`、`OrphanItems` 空、新連線被拒，倉庫不多東西。
- 結算後同一個 `request` 重送 → Match 不理、不再入座；`SeatedPlayers.byPeer` 沒有那一筆，之後連線結束不再刪一次。
- 收到 `CarriedReceived` 但寫檔失敗（測試給一個寫不了的路徑）→ Client 離開這一局，檔案是舊的。
- 拳頭（#397 合併後才有）不在 `CarriedOut` 裡：#397 若先合，本批補一案；若後合，交給 #397（第 10 節）。

**D7 撤掉**：
- Go：`/v1/saves/me` 回 404；`stack` 起來後沒有 saves 服務；`services saves` 不認得的子命令。
- `object_fps_pvp_match --saves …` → 不認得的參數、結束碼非 0。
- 大廳與單人房顯示本機存檔的戰績（E1）：`record` 是 0 時顯示「まだありません」；有值時顯示「出撃 n 回・死亡 n 回」；不再對 Gateway 發 `/v1/saves/me`。

### 8.2 突變（`games/object_fps_pvp/docs/mutations.json`、`docs/architecture/target/v2/scripts/net_mutations.json`；D184：只跑新的與相關的）

新增約 34 個（前綴 `sv-`、`nc-`）：
- net：Client 訊息被拒收時不計數；過期的世代或 epoch 照收；Client 訊息不交給連線；伺服器不寫 `FromPeer`；`peer` 或 `userId` 填錯；沒連上時不計數；協議雜湊不收 Client 訊息；`Malformed` 不計數。
- 存檔：讀時不檢查 `version`；0 的欄照寫；倉庫寫出 `slot`；讀不了時照樣進場；讀不了時覆蓋檔案。
- 上繳：入座不等清單；清單用完不拿掉；用過的 `request` 再生成一次；在場上的使用者另一個 `request` 照收；離場不刪物品；寫檔失敗不離開；被拒的件不移到倉庫。
- 上繳的時序與冪等（敵對式檢查後加；修訂 10 照 #406 改）：比對前就送；`entry` 在上繳之後才寫；不重送；沒有放棄時間；Match 不等逾時；待用清單以 `userId` 為鍵；收據送給被入座的而非送出的連線；接手不等 R 確認；R′ 時不 `Depart`；已結算的 R 不重送 `CarriedOut`；`CarriedOut` 前收據沒處理時把進場清單移到倉庫；結算後重送又入座。
- 結算：`CarriedOf` 照 `HeldItems` 的順序而非格序；結果送出後不刪玩家；Client 不看「寫不寫回」；不寫回時寫 `items` 而不是進場清單；不寫回時還原整份進場清單（含被拒的件）；不寫回時寫空清單（忘了進場清單）。
- 戰績：收據時不加局數；正常離開時不寫死亡數；不寫回時連戰績也不寫；寫戰績時蓋掉「身上」。
- 模式：`result` 不必填（沒有就當寫回）；`write_back` 不進 `rulesDigest`；不檢查 `write_back` 的型別。

拿掉的：find 在 `PlayerSave.cpp`、`SaveSync.cpp`、`MatchSaves.cpp` 的條目，與 `LobbyScreen.cpp`、`Gateway.cpp` 裡讀戰績的條目（第 8.3 節）。

### 8.3 判定的變更與改判定的檢證

| 改的判定 | 守過的性質 | 放鬆的面 | 收緊的面 | 放鬆的性質是否仍被別的判定守住 | 根據與證據 |
|---|---|---|---|---|---|
| 刪 `PlayerSaveTests`、`SaveSyncTests`、`world/SavesTests`、Go `saves_test.go` 與相關突變；實作第 4 步時一併刪的同類判定（測的是第 6.7 節要刪的程式，刪了就編不過或沒有對象）：`ClientTests.cpp` 直接測 `PC::ParseSave` 的 3 行、`stack_test.go` 的 `spec.Saves` 位址（`:161-162`）、同一測試裡 Match 寫存檔再讀回的部分（`:333-342`） | Match 讀寫存檔服務的格式、冪等、重試、離場寫回 | 這些行為整個不存在了（使用者撤掉 D7） | — | 不需要：性質所屬的功能被使用者拿掉；存檔的正確性改由第 8.1 節「存檔檔案」「單機」「聯機」守 | HANDOFF `-save-loadout-rules`（存檔服務選 A） |
| `gateway_test.go:45-53`（`/v1/saves/me` 的轉發）整案拿掉；`stack_test.go:343-348`：`GET /v1/saves/me` 從 200 改成 404 | `gateway_test.go`：轉給存檔服務的請求帶 session 的使用者、不帶名字（轉發標頭）；`stack_test.go`：GET 200、PUT 404 | 轉發標頭的判定隨路由一起沒了；讀的路沒了 | 「沒有這條路」（GET 也 404）變成判定 | 轉發標頭這個性質，在其他還留著的轉發路由（房間）的 Gateway 測試裡照舊被判，本批不動那些案例；PUT 404 照舊 | 決策紀錄 `-save-loadout-rules`（存檔服務選 A） |
| `ClientTests.cpp:2248`、`:2752-2778`（實作時已偏移到 `:2808` 的 `[pvp-gw-record]`、`:3125-3152` 的 `[pvp-gw-calls-waited]`）：大廳讀戰績從 Gateway 改成本機存檔 | 大廳顯示戰績；**GatewayClient 的呼叫會排隊**（record 那一呼叫是排在後面的第二個） | 不再驗戰績的 Gateway 呼叫 | 驗本機存檔的值顯示正確 | `[pvp-gw-calls-waited]` 換一個還留著、排在後面的 Gateway 呼叫（例：房間列表的第二次輪詢）當第二個呼叫，排隊的判定照舊 | 同上、決策點 E |
| 測試用的模式文字（`tests/object_fps_pvp/world/WorldTestSupport.hpp:330` 的 `kShippedRules` 與各測試自寫的模式 JSON）加 `"result"` 一項 | （不是判定，是測試的輸入資料）模式讀得起來 | — | — | 判定的期望值不改；`result` 變成必填後，沒加的輸入會讀取失敗，所以一起補 | 第 6.5 節 |
| `ClientTests.cpp:2109`：單機撤離讀 `solo-save.json` v1 → 讀 `save.json` v1（新格式） | 撤離時寫了存檔 | 舊格式的欄（`matches`、`lastWrite`） | 多驗「身上」的內容 | 戰績照驗（E1，`-save-loadout-e`） | 第 6.1、6.2 節 |
| I1 的 `SeatPlayers` 案例（含 `InventoryTests.cpp:448-472` 的 `[pvp-seat-empty-handed]`、gyo2 的 `ReplaceTests.cpp:82` 接手） | 連上就入座；沒有清單＝空手；同一使用者的新連線接手 | 不放鬆：等清單只在 `waitForHandIn = true` 時，預設 `false` 照 I1 | `waitForHandIn = true` 的新案例（第 8.1 節） | 預設照舊，既有案例不改期望；接手不看清單（第 6.3 節） | 第 6.3 節 |
| `InventoryTests.cpp:458-460`（`[pvp-seat-refused]`，I1 `b1c9d8a7`）：期望的 `CarriedRefusal` 多填 `index`（實作時更正：5、6——`PlayerLoadout()` 有 5 件，被拒的是第 6、7 件，0 起算；宣告原寫的 1、2 是我寫錯）；同一個改法也套用在 `InventoryTests.cpp:387`（`[pvp-entry-refused]`，`index` 1），實作第 2 步時發現、原表漏列 | 被拒的件與原因照實記 | — | 多驗被拒的是清單裡的第幾件 | 原本比的四個欄照比 | 第 6.2 節第 2 點（`index`） |
| `ClientTests.cpp:2125-2149`（`[pvp-screen-reconnects]`：`GameScreen()` 直接進第二局） | 離開後能再進一局 | — | — | 期望不改：第二局沒帶 `EntryCarried`，照第 6.3 節 Client 第 1 點重讀檔、新編號；測試的 Match 用預設 `waitForHandIn = false`，入座時點不變 | 第 6.3 節 |

- `ClientTests.cpp:3978` 的 `[pvp-gw-e2e-saved]`（network 標籤，只在本機跑）：一局後的戰績原本由 Match 經 D7 寫；撤掉 D7 後要等第 3 步的「收據時局數 +1」才恢復，**期望值不改**；第 4 步到第 3 步之間它是紅的，合併前必須轉綠。

**實作第 1 步**把實際改到的測試行列出、交合併前核准；任何既有判定要改值、上表沒列的 → 停（第 11 節）。

### 8.4 受け入れ判定

| # | 判定 | 怎麼看 |
|---|---|---|
| J-1 | 第 8.1 節全部通過，三平台 L1（gyo2 的 L1 有警告計數：不增加警告） | CI |
| J-2 | 第 8.2 節新突變全部被殺，相關的照舊被殺 | 本機 `run_mutations`（背景、加逾時） |
| J-3 | 核心 PvP A/B：**權威 digest 逐位元組相同**。`report` 行（`CorePvpScript.cpp:505-516`）預期會變的先列出、照列比：協議雜湊那一行；`m` 行多 `CarriedReceived`、`CarriedOut`（腳本若也印 Client 訊息，多 `HandInCarried`）；`dataset` 行裡 `SeatPlayers` 的存取、`TakeHandIns`、`SeatHandedIn`、`SettleRounds` 相關的行（含 `one-end-only` 行）；`r MatchInfo` 的 codec 版本（`matchId`，#406 第 4.10 節，3a 實作時補列）。這些以外的 `report` 行（`c`、`r`、`i`、其他 `dataset` 行）要相同 | `CorePvpScript`，gyo2 合併基準 vs 本分支；預期會變的清單在實作第 5 步先寫進證據；證據放主 checkout `build/evidence/gyo2-save-loadout/` |
| J-4 | Go 測試全過；`services` 起得來（沒有 saves） | `go test ./...`（本機與 L1） |

---

## 9. 權威 A/B

A/B 經 `MatchWorld` 的選項給清單（I1 第 6 節的做法）：清單在連線之前就在，入座時點不變、物品生成不變，權威 digest 應逐位元組相同。`report` 行預期會變的（協議雜湊、新的 `m` 行、新 System 帶來的 `dataset` 行；net 版本號不進協議雜湊，第 5.4 節）照第 8.4 節 J-3 先列出再比。A/B 的場次沒有中途離場；若腳本最後有斷線，斷線後的 digest 不在比對範圍（照 I1 的比法）。

---

## 10. 子批、模型與檔位；和其他卡的檔案

**上段**（協議、資料格式、Gateway、公開介面）：小模型不用。

```
v8-arch-gyo2-save-loadout
├─ 宣告（本稿）                                                        ｜Opus／high
├─ 第 1 步 net：ClientMessage、FromPeer、協議版本 6、雜湊、計數、[nc-…]  ｜Opus／high
├─ 第 1 步之後 局部的純粹 Code Review（第 1 步的程式範圍）                ｜Fable／high（pure-code-reviewer；本卡判斷：協議的收送，值得跑）
├─ 第 2 步 存檔檔案與型別（Save.hpp）、單機的讀寫、進場被拒移倉庫          ｜Opus／high
├─ 第 3 步 聯機：三種訊息與 codec、TakeHandIns、SeatPlayers 兩處、離場刪物品、SettleRounds、Client 的上繳與寫檔 ｜Opus／high
├─ 第 4 步 撤掉 D7（C++、Go、突變、測試）                                ｜Opus／medium
├─ 第 5 步 測試、突變、A/B                                               ｜Opus／high
├─ 第 6 步 文件（net 頁、gateway、game-flow、模式配置、統合 S7、dev_log）   ｜Opus／medium
├─ 第 7 步 設計審查（批次表〈每批的設計審查〉）                            ｜Opus／high
└─ 純粋な Code Review（整批）                                            ｜Fable／high（navigator 的規則）
```

- 驗證者：計畫沒另指派時照實作者（Opus）。
- 第 4 步用 medium：大多是刪檔與刪引用，後面有 Go 測試、C++ 建置與 L1 把關（ギアボックス原則 4）。
- **實作順序（決策點 B 已定 B2，`v8-arch-gyo2-save-loadout-b`）**：
  1. 宣告核准前：什麼都不動（第 1 步也不動）。
  2. 宣告核准後：先做第 1 步 net 與它之後的局部純粹 Code Review。這一步不依賴 I1、I2；做完先推到本 PR，PR 維持 draft。
  3. I1、I2 都合併後：fetch＋merge gyo2，再做第 2 步起。
  4. 合併：整批（同一個 PR）在 I2 之後合（第 2 步依賴 I2）；B1 已解除，三批之間可以插別批（`-i1-b-lifted`）。只有使用者本人在主會話說「合併」才合併。
  5. 第 3 步裡第 6.11 節列的部分：等 #406 定案、本宣告對齊並核准後才做。
- **第 1 步碰的檔**（B2 的「只碰 `engine/modules/net/**`」照下面讀）：
  - `engine/modules/net/**`：程式。
  - `tests/common/net/**`：net 自己的測試，第 8.1 節的 `[nc-…]`。
  - `docs/architecture/target/v2/scripts/net_mutations.json`：net 的突變清單，第 8.2 節的 `nc-`。
  
  後兩樣是 net 自己的判定，沒有它們，第 1 步就沒有外部可驗的測試（AGENTS §3）。**這比使用者 B2 的字面（「只碰 `engine/modules/net/**`」）寬，動工前核准時請使用者明確確認**（敵對式檢查 S8）。`net.zh-Hant.md` 與 dev_log 留到第 6 步。除了這三處，其他檔一律不碰（第 11 節）。
- 時間估計：第 1 步 1 天（已做）、第 2 步半天、第 3 步 2 天（敵對式檢查後加了重送、等待逾時、收據遺失的處理）、第 4 步半天、第 5 步 1.5 天、第 6～7 步半天，共約 6 天；**加上 #406 併入的淨增約 2.25～2.75 天（#406 第 6.1 節；K1～K5 排進第 3 步，第 17.10 節），合計約 8.25～8.75 天**。

**和其他卡碰不碰同一批檔**：

| 卡 | 它改的（查到的） | 本批改的 | 重疊與處理 |
|---|---|---|---|
| I1 #390（`claude/infallible-mayer-554ad2`，實作中） | `world/Carried.*`、`PvpWorld.cpp`／`.hpp`、`ClientWorld.cpp`／`.hpp`、`modes/*.json`、`rules/death_rules.json`、物品與武器資料 | `Carried.hpp`（加 `index`）、`PvpWorld.cpp`（`SeatPlayers`、`SpawnCarried`、`SpawnLocalPlayer`、新 System）、`ClientWorld.cpp`（撤離、交換）、`Modes.cpp`、`modes/*.json`、`rules/` 的 `result` 表 | **重疊**。本批在 I1 合併後才動這些檔（fetch＋merge gyo2，不 rebase） |
| I2 #401（`claude/gyo2-inventory-i2`，宣告，head `b72a1b9d`） | 撿起（`Interacted`、`OnGround`、擺放點）、scene、`sandbox.json` 的 `pickups`；可能做離場刪物品（它的第 4.8 節）；不碰 net、`PlayerInput`、`CarriedAtEntry` | `PvpWorld.cpp`（`SeatPlayers` 一帶） | **重疊**。I2 合併後才動；離場刪物品誰做照第 6.3 節第 4 點 |
| 換槍 #384（`claude/gyo2-weapon-switch`） | `games/object_fps_pvp/**`（`ActiveItem`、`select`、AK） | `PvpWorld.cpp` 不同的 System | 可能同檔不同段。先後未指定：後合的那一批 merge gyo2 後處理衝突 |
| 揮拳 #397 | `weapons/fists/`、`character.json`、`ActiveItem{0}` | 不碰 | 無；`CarriedOf` 不會帶拳頭（P11），#397 先合時本批補一案 |
| #400 頭上名字（宣告階段） | `ClientWorld.cpp`（頭上 UI） | `ClientWorld.cpp`（撤離、交換） | 同檔不同段；後合的 merge 處理 |
| net 方面 | 現在沒有開著的 PR 動 `engine/modules/net/**`（#393 已合併；2026-12-01 逐一查過，第 5.4 節） | `engine/modules/net/**`、`tests/common/net/**`、`net.zh-Hant.md` | 無；版本號的牽動見第 5.4 節 |

---

## 11. 停止條件

- I1 或 I2 合併時，第 6.10 節的介面不同 → 停，改宣告。
- 要改握手、連線狀態機或 Kernel 才做得到（第 5 節只加一個訊息種類）→ 停。
- I1 的 `SeatPlayers`、接手的既有案例要改期望值才過（第 8.3 節列的 `index` 之外）→ 停。
- 「比對通過才上繳」要改 `FollowMatchContent` 的比法或 `MatchInfo` 的複製才做得到 → 停。
- 核心 PvP 的權威 digest 變了，或 `report` 行在第 8.4 節 J-3 預先列出的以外還有變 → 停。
- 第 1 步要動到第 10 節列的三處以外的檔（例：`games/`、Kernel、權威、回滾、編排層、`config/`）才做得到 → 停，先回報（`v8-arch-gyo2-save-loadout-b`）。
- 第 2 步起要在 I1、I2 合併之前動工 → 不做（B2）。
- 第 6.11 節與第 17 節的條目在使用者核准對齊（第 17.10 節）之前就要實作 → 停。
- #406 的停止條件一併適用：要改 `engine/**` 才做得到（第 1 步 net 已完成，之後不再改）、接手路讓 A/B 的權威 digest 不同、~~`hold_seconds` 的實測最大值比想像大很多（例：冷啟動超過 2 分鐘）~~（修訂 12：K5 取消）→ 停、回報（#406 第 9.4、11 節）。
- 開工時有別的卡也升了 `kNetProtocolVersion`、或改了可靠通道的訊息種類（`Replication.cpp:69`）→ 停，對齊後再動（第 5.4 節）。
- 既有判定要改值、第 8.3 節沒列的 → 停。
- 時間：估計約 8.25～8.75 天（含 #406 併入）；超過 1.5 倍、或單一問題卡超過 2 小時 → 停下回報。

---

## 12. 要使用者定的（A/B/C 標）

| # | 問題 | 選項 | 推薦與理由 |
|---|---|---|---|
| **A**（**已定：A1**） | 上繳與回傳走哪條路 | **(A1)** net 補「遊戲登記的 Client → Match 可靠訊息」（第 5 節），回傳用現有的 `ServerMessage`<br>(A2) 把「身上」塞進握手的不透明欄（`token` 旁邊再加一個）；回傳仍要 A1 的後半<br>(A3) 經 Gateway：Client 進房時把「身上」交給房間服務，服務在開 Match 時轉給 Match；回傳也經 Gateway | **(A1)**。機制：遊戲不能自己開通道（`NetModule.cpp:171`），這一塊只有 Engine 補得了；三家參考都是「遊戲登記、net 照收送」（第 3.2 節）；背包整理、購買（I4、商人）本來就要它（原排 I3），這次提前。(A2) 握手是單一 datagram，I4 之後的「身上」放不下，而且回傳還是要 A1。(A3) 直接連 Match 位址（區網的試玩方式）時沒有 Gateway；也讓服務端重新經手玩家資料，和撤掉 D7 的方向相反。取捨：A1 改 net 協議（版本 6）、上段的 Engine 改動，要使用者核准。**決定**：使用者選 (A1)，原話「照建議」；net 補「遊戲登記的 Client → Match 可靠訊息」（`ClientMessage<M>`／`FromPeer<M>`），回傳用現有的 `ServerMessage`，協議版本 5 → 6；使用者知情核准這個方向，宣告本身仍待動工前核准（HANDOFF `v8-arch-gyo2-save-loadout-a`）。牽動見第 5.4 節 |
| **B**（**已定：B2**） | net 那一步什麼時候動工 | (B1) 照現在的順序：I1、I2 合併後整批才開始<br>**(B2)** 核准後第 1 步（net）就先做（它不依賴 I1、I2），第 2 步起等 I2 合併；仍是同一批、同一個 PR，合併時機不變（修訂 8：B1 已解除，`-i1-b-lifted`；三批之間可插別批，第 2 步仍等 I2） | **(B2)**。機制：第 1 步只碰 `engine/modules/net/**`，和 I1、I2 不同檔；先做完，I2 合併後只剩遊戲的部分，空窗期（`-inventory-i1-b`）縮短約 1 天。不改 B1：三批之間不插別的批，存檔批仍在 I2 之後合。取捨：主會話交代「實作等 I1、I2 合併後才開始」，B2 改這一點，所以交使用者。**決定**：使用者選 (B2)，原話「照建議」；宣告核准後先做第 1 步 net，第 2 步起等 I2 合併；同一批、同一個 PR，合併時機不變（I1 → I2 → 存檔批接著合）；使用者知道這改了先前的交代並同意（HANDOFF `v8-arch-gyo2-save-loadout-b`）。第 1 步碰的檔見第 10 節 |
| **C**（**已定：C1**） | 「這局結果寫不寫回」的設定放哪裡 | **(C1)** 模式的規則表，新種類 `result`（`{"write_back": true}`），每個模式必填<br>(C2) 地圖檔（arena）加 `write_back` | **(C1)**。機制：使用者 11-28 定過「遊戲規則不綁定地圖；地圖適應規則，不由地圖決定規則」（`-mode-config-u3`），arena 檔因此拆成只放地形（#379）；「寫不寫回」換一張地圖還是同一套規則，屬於模式。取捨：`-inventory-settlement` 的原話是「存檔要不要放在地圖裡」（解讀 1：由地圖決定），C1 和它的字面不同；C1 下「訓練圖」＝在 sandbox 模式下玩的訓練圖，**core_pvp 的 `arenas` 是空＝全部地圖，包含訓練圖**，在 core_pvp 下玩訓練圖照 core_pvp 的設定（要排除得另改 core_pvp 的地圖清單，不在本批）。C2 符合字面，但會讓地圖帶規則。**決定**：使用者選 (C1)，原話「照建議」；寫回設定放模式規則表的新種類 `result`（`{"write_back": true}`），每個模式必填；理由照 11-28 的「遊戲規則不綁定地圖，地圖適應規則」（`-mode-config-u3`、#379）。上面兩個取捨（和 `-inventory-settlement` 字面不同；`core_pvp` 包含訓練圖、排除要另改清單、不在本批）使用者知情接受（HANDOFF `v8-arch-gyo2-save-loadout-c`）。細節見第 6.5 節 |
| **D**（**已定：D2**） | 訓練圖（C 已定 C1：＝sandbox 模式下的訓練圖）這局結果寫不寫回；「不寫回」是什麼意思 | (D1) 寫回<br>**(D2)** 不寫回＝這局不改存檔：結束時「身上」回到進場那份（聯機由 Client 記著進場時送出的清單；中途離開仍是死亡＝全丟）<br>(D3) 不寫回＝結果丟掉：聯機進場時移出的「身上」不回來 | **(D2)**。機制：使用者定「由地圖或模式決定」時的理由是「訓練圖就只拿來練習、不會變成反覆撿槍帶去 PvP 的地方」——D1 正是那個情況；D2 的「不改存檔」和單機的「不寫回＝維持開局那份」同義，單機聯機一條規則。D3 讓聯機進訓練圖帶什麼丟什麼，和「只拿來練習」不合。取捨：**D2 下空窗期要等商人批才結束**（訓練圖撿的槍帶不出去；`core_pvp` 下的訓練圖沒有 `pickups`）；另外，就算選 D1，聯機的撤離在本批也不算「這局結束」（決策點 G 選 G1 時），而單人房固定 core_pvp 模式（`SoloScreen.cpp:117`），進不了 sandbox，所以 **G1 下 D1 也不會讓空窗期在本批結束**——這和 B1 當時「存檔批合併後在訓練圖撿的槍就帶得進核心 PvP」的假設不同，請一併看。**決定**：使用者選 (D2)，原話「照建議」；不寫回＝這局不改存檔：結束時「身上」回到進場那份，聯機由 Client 記著進場時送出的清單，中途離開仍是死亡＝全丟。兩個取捨使用者知情接受：(1) D2 下空窗期要等商人批才結束；(2) 就算選 D1，G1 下本批也帶不出去，B1 當時的假設不成立（第 13 節第 3 點）（HANDOFF `v8-arch-gyo2-save-loadout-d`）。細節見第 6.3、6.5 節 |
| **E**（**已定：E1**） | 局數、死亡數還要不要 | **(E1)** 要：放 Client 存檔的 `record`，大廳與單人房照現在顯示（聯機的死亡數由 Client 數、離開時寫；當機那局沒記到）<br>(E2) 不要：拿掉戰績的顯示，之後由結算畫面（遊戲層）決定要不要 | **(E1)**。機制：現在兩個畫面都在顯示，撤掉服務不必連功能一起拿掉；放 Client 一個欄，成本小。取捨：聯機死亡數只能「盡量記」（當機時漏），和以前 Match 權威寫的不一樣；使用者原話是「若還要」，所以交決定。**決定**：使用者選 (E1)，原話「照建議」；保留局數與死亡數，放 Client 存檔的 `record`，大廳和單人房照舊顯示。兩個取捨使用者知情接受：(1) 聯機的死亡數改由 Client 數，當機那一局漏記，從「Match 權威」變成「盡量記」；(2) 舊的 `solo-save.json` 不搬，戰績從 0 開始（HANDOFF `v8-arch-gyo2-save-loadout-e`）。計數時機見第 6.7 節 |
| **G**（**已定：G1**） | 聯機的「這局結束」誰產生 | **(G1)** 本批只提供 Match 端入口（`SettleRounds`）與 `CarriedOut`，由測試驅動；第一個真正產生它的是帶來「這局結束」的那一批（例：撤離點）。在那之前聯機沒有寫回，聯機的撤離照舊＝離開＝死亡<br>(G2) 本批把「撤離＝這局結束」做成模式規則（例 `result` 表加 `end_on_evacuate`），sandbox 開、core_pvp 不開；聯機撤離時 Client 用 Client 訊息告訴 Match，等 `CarriedOut` 才離開；單機撤離也改看這條規則 | **(G1)**。機制：使用者定「這局怎樣算結束是遊戲或地圖的規則，I1 與存檔批都不寫死」、「『進結算』由帶來這局結束的那一批加」（`-inventory-settlement`、G1）；單人撤離＝結算是 game-flow 3.3 已有的規則，本批照用、不另立。取捨：G1 下 `CarriedOut` 在出貨的遊戲裡暫時沒有人送（只有測試）；選 D1 又想讓空窗期在本批結束，就要 G2（多一種模式規則、一種 Client 訊息、撤離流程改成等回傳），約多 1 天，而且會改單人撤離現有的行為（core_pvp 不開時單人撤離不再寫回）。**決定**：使用者選 (G1)，原話「照建議」；本批只做 Match 端入口（`SettleRounds`）與 `CarriedOut`，由測試驅動；真正發出「這局結束」的是帶來它的那一批（例：撤離點）；使用者知道在那之前聯機不寫回、撤離照舊算死亡（HANDOFF `v8-arch-gyo2-save-loadout-g`） |

### 12.1 本卡照原始碼、命名規範、職責清單自己判的（隨動工前核准一併核准）

- **檔名與格式**：`save.json`、`version` 1、三塊 `carried`／`stash`／`record`、0 的欄不寫、倉庫沒有 `slot`（第 6.1 節）。
- **舊的 `solo-save.json` 不讀、不搬、不刪**：裡面只有局數與死亡數；搬的程式要一直留著，原型階段不值得。戰績從 0 開始——這一點使用者在 E 的決定時知情接受（`v8-arch-gyo2-save-loadout-e`）。
- **存檔層不檢查物品 `id`**：照原樣保存，進場時由 `PlanCarried` 判（之後的版本可能認得）。
- **讀不了的存檔擋下進場、不覆蓋**（第 6.1 節）。
- **wire 用字串的 `id` 與格名**，不用表的索引（第 6.3 節）。
- **進場被拒的件移到倉庫**（單機、聯機同一條）：不丟、不複製；`CarriedRefusal` 加 `index`。
- **清單用一次；`waitForHandIn` 預設 `false`、`match_main` 設 `true`**：預設照 I1，讓既有測試與 A/B 不變；出貨的 Match 才等上繳。（原本這一點還寫「接手不等」，修訂 10 被 #406 推翻，見第 6.3 節、第 17.9 節。）
- ~~**三個時間值是選項、有預設**~~（修訂 10，使用者原則 `-keep-seat-seconds-in-config`）：放設定檔、程式不留預設——`client.json` 的 `hand_in.resend_seconds`（出貨 1）、`hand_in.give_up_seconds`（出貨 10，照 net `timeoutAfter`）；`match.json` 的 `hand_in.timeout_seconds`（出貨 15，照 net `handshakeTimeout`；Unity 的核准也有逾時）（第 17.8 節）。
- **比對通過才上繳**：比對不合的局一件都不交出去。
- **兩種回覆帶不上 wire 的 `peer`**：`recipient` 只看訊息內容。
- ~~**同一場用過的 `request` 再來：空手入座、回同一份拒絕**~~（修訂 10 被 #406 推翻，第 17.9 節）：保留內同一個 R → 接手原角色；在場上的使用者另一個 R′ → 原角色離場、新連線被拒（不再整份移進倉庫）。
- **離場時物品刪掉、不掉在地上**：只在 `Depart`（保留逾時、主動離開、已放棄的接手、結算時還掉線）時；斷線本身不刪（#406 Q4 A，第 17.2 節）。
- ~~**寫檔失敗就離開這一局**~~（修訂 10 被 #406 推翻）：收據寫檔失敗 → 不清 `entry`、只關連線，下次啟動接回再寫；`entry` 寫失敗（上繳前）→ 不送、離開這一局，存檔沒動（第 17.3、17.4 節）。
- **結算回傳時 `carried` 不是空的，原本的移到倉庫**（第 6.5 節）。
- **沒有檔案鎖**：同一資料目錄同時開兩個 Client 不支援。
- **名字**：`ClientMessage`、`FromPeer` 照 `ServerMessage`、replicon `FromClient`；`HandInCarried`、`CarriedReceived`、`CarriedOut`、`TakeHandIns`、`SettleRounds`、`CarriedOf`、`SavePath`、`Save.hpp`、`CarriedWire.hpp`、規則種類 `result` 是本卡取的。

---

## 13. 給主會話的發現（不在本批修，請轉給負責的卡）

1. **（已轉）I1 的離場留下孤兒物品**：使用者已定 I1 照現狀合併、由 #406 處理（`v8-arch-gyo2-i1-gap1-deferred`、`-disconnect-keep-seat`）；本宣告原本的「離場刪物品」修法已被推翻，見第 6.11 節。原文：（#390 head `dcf9d274`，`PvpWorld.cpp:895`；I2 #401 第 4.8 節也獨立查到，建議 I1 處理）：連線結束、沒人接手時只刪玩家；`ItemIn` 是 `Detach`，物品留在 World 裡、沒有 `ItemIn` 也沒有 `OnGround`，照它自己的可見性送給大家。I1 的出貨遊戲沒有人填清單，所以現在只在測試與 A/B 出現；統合宣告第 6 節寫「I1 沒有丟下，玩家也不被刪（重生不刪實體），所以 I1 不受影響」，斷線時其實會刪。本批在第 6.3 節第 4 點寫了同一個做法；誰做（I1、I2、本批）交主會話與 I1 卡，本批開工時看合併後的程式，不重寫。
2. **（已轉）I1 的清單不會用完拿掉**：使用者已定由 I1 自己修（`v8-arch-gyo2-i1-gap1-deferred`），本批合併後已有就不重寫。原文：**I1 的清單不會用完拿掉**（`SpawnCarried`，`:796-813`）：玩家被刪後同一使用者重連，會再從同一份清單生成一次。本批第 6.3 節處理（清單用一次）。
3. **空窗期的結束條件和 B1 當時的假設不同**（決策點 D 的取捨）：單人房固定 core_pvp、`pickups` 只在 sandbox、聯機撤離不算這局結束——照現在的程式，存檔批合併後仍沒有路能把訓練圖撿的槍帶進存檔；要嘛 G2＋D1，要嘛等商人批。**已處理**：使用者選 D2（`v8-arch-gyo2-save-loadout-d`），知情接受「空窗期要等商人批才結束」與「就算 D1，G1 下本批也帶不出去」；所以核心 PvP 第一把槍的來源是商人批：商人另開一批、排在存檔批之後（`v8-arch-gyo2-merchant-placement`）。

---

## 14. 檢查與核准

- 敵對式檢查（Opus／high，脈絡分離：只給本稿與使用者的原始要求）：決策點全部定完後跑一次（修訂 6，主會話指示）；blocker 5 條全修、should 8 條採用、1 條交使用者（S8）、nit 全修。處理見第 15 節。
- 動工前核准：使用者本人在主會話。

---

## 15. 敵對式檢查的處理（修訂 7）

檢查者：general-purpose，Opus／high（主會話指示：不用 xhigh），唯讀；只給本宣告與使用者的原始要求（決定紀錄 `-save-loadout-rules`、`-inventory-settlement`、`-save-loadout-a`～`-g`），沒給推理與修訂討論；它自己核對程式碼。結果：blocker 5、should 9、nit 2。卡片逐條核對過 blocker 引用的程式（`client_main.cpp:757`、`ClientWorld.cpp:1734-1741`、`PvpWorld.cpp:828-857`、`Replication.cpp:836-840`、`Replication.hpp:685`、I1 `b1c9d8a7` 的 `InventoryTests.cpp:448-472`、`CorePvpScript.cpp:505-516`），都成立。

| # | 等級 | 指出的 | 處理 |
|---|---|---|---|
| B1 | blocker | `--connect` 直連與換模式重建不經房間，沒有進場清單，Match 又等清單 → 永遠入不了座 | **修**：每次建 `MultiGame` 都有 `EntryCarried`；重建沿用（`ScreenChange` 帶著）；`[pvp-screen-reconnects]` 列進第 8.3 節（第 6.3 節 Client 第 1 點） |
| B2 | blocker | 內容比對晚於上繳，比對不合時已交出的全丟 | **修**：比對通過才送（第 6.3 節 Client 第 2 點；第 4 節那一列照實改） |
| B3 | blocker | `ServerMessage` 被拒不重送；收據沒處理時結算會把進場清單移到倉庫＝複製 | **修**：重送到收據為止、放棄就離開；收據沒處理時結果取代進場清單；`CarriedOut` 帶 `request`、`refused` 補收據（第 6.3、6.5 節） |
| B4 | blocker | 等清單和 I1 的「沒清單＝空手」測試、已合併的接手規則矛盾；加 `index` 讓 I1 的整體比較失敗 | **修**：`waitForHandIn` 預設 `false`（照 I1），`match_main` 設 `true`；接手不等；`index` 的期望值變更列進第 8.3 節 |
| B5 | blocker | `report` 行一定多 `m` 行、`dataset` 行，「只有協議雜湊變」做不到 | **修**：J-3 只要求權威 digest 相同，`report` 預期會變的先列出；停止條件照改（第 8.4、9、11 節） |
| S1 | should | `recipient` 只看訊息內容，回覆沒帶 Peer | **採用**：兩種回覆帶不上 wire 的 `peer` |
| S2 | should | Client 訊息的拒收、世代與 epoch、伺服器換 World 沒定 | **採用**：拒收計數不重送、照 `Inputs` 丟過期的、產品重送（第 5.2 節） |
| S3 | should | 「用過」記錄得太早、清單以 `userId` 為鍵、收據送錯連線 | **採用**：生成時才記用過、待用清單以 Peer 為鍵、收據回送出的連線 |
| S4 | should | `SettleRounds` 的入口型別沒定、結算後入座紀錄沒清 | **採用**：入口＝World 訊息 `EndRound{userId}`；清 `byPeer`、`PeerControls`，記已結算 |
| S5 | should | 不寫回時會把中途離場已丟的物品還原 | **採用**：收據帶 `intact`、`CarriedOut` 帶 `fromHandIn`；false 時不還原 |
| S6 | should | 入座到寫檔成功之間的窗口 | **採用（列為已知縫）**：現在沒有交出物品的方法、不會複製；I4 段要處理（第 6.4 節）。本批不擋輸入 |
| S7 | should | 第 8.3 節寫錯了兩個測試守的性質 | **採用**：照實寫；`[pvp-gw-calls-waited]` 換一個排在後面的 Gateway 呼叫 |
| S8 | should | 第 1 步碰的檔比 B2 的字面寬 | **交使用者**：動工前核准時明確確認（第 10 節） |
| S9 | should | 取了 Unity 核准的語意卻沒有逾時 | **採用**：Match 等清單逾時 15 秒、Client 放棄 10 秒 |
| N1 | nit | 通道數與訊息種類的寫法 | **修**（第 1.3 節） |
| N2 | nit | `CountDeath` 行號沒標是哪個版本 | **修**（第 6.7 節） |

blocker 0 之後不再循環修訂（`declaration-detail-at-right-level`）；修後沒有再跑第二輪檢查。

---

## 16. 實作紀錄：第 1 步 net（核准後，B2）

- **commit**：`0a8822ca`（實作、`[nc-…]` 9 件、突變 `nc-` 14 件）→ `05eb11b2`（局部純粹 Code Review 的修正）。動到的檔只在核准的三處（`engine/modules/net/**`、`tests/common/net/**`、`net_mutations.json`），沒有碰到第 11 節的停止條件。
- **本機**（Intel Mac，`test` preset）：`gyo_net_tests` 155／155（新的 9 件＋既有 146 件）；建置沒有警告。
- **突變**：`nc-` 16／16 被殺（`05eb11b2` 上；`0a8822ca` 上 14／14）。證據：主 checkout `build/evidence/gyo2-save-loadout/step1-mutations-nc.log`、`step1-mutations-nc-r2.log`。**Linux 主機（192.168.3.20）的 SSH 拒絕連線（port 22 Connection refused）**，沒去動主機設定，突變改在本機跑。
- **L1**：手動 dispatch run `46567871261`（head `7f8b9ef5`）。第 1 次 windows-x64 在 configure 下載第三方 `libunibreak` 時 HTTP 618 失敗（下載問題，不是程式）；`gh run rerun --failed` 第 2 次：linux-x64、windows-x64、macos-arm64 三個 `L1 /` job 都 success，CI gate success。
- **和第 5.2 節字面的偏離**（都在 net 範圍內、都是審查後的修正）：
  1. Client 訊息走**自己的** Ordered Reliable 通道（`kClientMessageChannel = 2`；`NetModule.cpp` 的通道清單多一條，優先度低於複製的可靠通道），不和 `Confirm`、`Resync` 共用佇列。理由見下表 S1。
  2. 伺服器在 `Main`／`First`（`ReceiveNet` 之後）由 `ReceiveClientMessages` 讀，同一幀的 `PreUpdate` 交給 World（原本放在 `ReplicateOut`，要晚一幀）。
  3. 封包裡不帶長度欄（一則可靠訊息只裝一則 Client 訊息，長度由剩下的位元組決定）。
  4. `FromPeer<M>` 在兩端都登記（兩端的登記相同）；`M` 照舊由作者在兩端登記。
- **局部純粹 Code Review**（`pure-code-reviewer`，Fable／high，prompt 只給 `0a8822ca` 的程式範圍）：blocker 0、should 7、nit 6。

| # | 指出的 | 處理 |
|---|---|---|
| S1 | 產品訊息和 net 的 `Confirm`、`Resync` 共用一條可靠通道與佇列：產品一次塞滿時 `Resync` 會無聲遺失；大訊息擋住後面的確認 | **採用**：專用通道 `kClientMessageChannel` |
| S2 | 同一個 `M` 同時登記成伺服器與 Client 訊息時，Client 會把伺服器送來的再送回去 | **不採用**：replicon 的形狀相同（Client 寫 `M`、伺服器收 `FromClient<M>`）；同一型別雙向不是支援的組態，照 AGENTS §3 不加防誤用的守衛 |
| S3 | 讀 Client 訊息放在 `ReplicateOut`（Last），晚一幀、職責混在一起，Peer 可能在空窗裡消失 | **採用**：`ReceiveClientMessages`（First） |
| S4 | 送不出去時產品只看得到總數 | **不採用**：送不出去的語意照宣告第 5.2 節（計數、產品自己重送）；存檔批的上繳本來就重送到收據為止（第 6.3 節） |
| S5 | `ReadClient` 參數膨脹、三種訊息種類用旗標交織 | **採用**：`ReadClient` 還原，Client 訊息另寫一個讀取函式 |
| S6 | 每種型別各掃一次共用的 vector、中間 erase；寫全部 `PeerLedger` 的權限只為一個計數 | **採用**：`NetInbox` 按 wire 分桶、整桶取出；解不開的本文記在 inbox，下一次接收時併進帳本 |
| S7 | 測試沒有第二種訊息型別 | **採用**：`[nc-two-types]`、突變 `nc-types-mixed` |
| N1 | 長度欄多餘 | **採用**：拿掉 |
| N2 | 取連線與世代的寫法和 `SendInputs` 重複 | **採用**：`UplinkOf` 共用 |
| N3 | `FromPeer<M>` 在 Client 也登記、`MarkOneEnd` 兩端都標和 `ServerMessage` 不一致 | **不改**：兩端登記相同是刻意的（登記不分角色）；`MarkOneEnd` 在沒有權威策略時什麼都不做，有策略時兩個 System 都只在一端跑，標記是對的 |
| N4 | 計數散在三處、名稱有歧義 | **部分採用**：參數與流程隨 S3／S6 重寫後不再有那個 vector 參數；計數維持在帳本（收到、丟掉）與 inbox（交出），和 `ServerMessage` 的分法相同 |
| N5 | 測試的重複與固定的等待幀數 | **部分採用**：改成「跑到連上為止（有上限）」；`HubLink`、`DropOf` 的共用化牽動其他五個既有測試檔，不在本批 |
| N6 | `[nc-version]` 只是在比常數 | **採用**：拿掉測試與它的突變；版本不同由 `SessionTests.cpp:110` 判 |
| 產品取捨 | Client 訊息綁定伺服器 World 的世代，World 換掉時會被丟 | **不改**：照第 5.2 節（舊世代的丟掉、產品重送） |

---

## 17. 併入 #406：斷線保留座位、自動重連、主動離開（修訂 10）

依據：#406 宣告 `disconnect-keep-seat-declaration.zh-Hant.md`（`claude/gyo2-disconnect-keep-seat`，head `6eef0154`，修訂 6）。使用者的決定都在那份：方向 `-disconnect-keep-seat`；Q1、Q3、Q6 `-keep-seat-q1-q3-q6`；Q2、Q4、Q5、Q7 `-keep-seat-q2-q4-q5-q7`（Q2 拒絕、Q4 刪除、Q5 留在原地照常被打、Q7 併進本批）；主動退出 `-keep-seat-voluntary-leave`、`-voluntary-leave-fix`；秒數 `-keep-seat-seconds-in-config`；net 設定與已知取捨 `-keep-seat-net-settings-and-tradeoff`。本節寫「本批怎麼做」，每點的理由、源碼與場景在 #406 的對應節，不重抄。

### 17.1 Engine

不改 `engine/**`（#406 第 4.1 節）。第 1 步做好的 Client 訊息（`ClientMessage`／`FromPeer`）就是 `LeaveMatch` 用的通道；net 的斷線偵測、重連＝新 World＋整份重送都是現有的。

### 17.2 Match：空座位、接手、離場（#406 第 4.2、4.4、4.5、4.8 節）

- **空座位**：`SeatedPlayers.vacant`（`userId → {player, sinceTick}`，`HashValue` 空）。連線結束、同一幀沒人接手 → 角色**不刪**，進 `vacant`，同一個 System 把 `PlayerInput` 寫成 `{}`。`Seats` 加「保留」計數（每人最多 1），`Taken()` 在保留期間不變（P5：位子不讓出；`--idle-seconds` 等保留結束才算）。各條路的計數照 #406 第 4.2 節。
- **`ExpireVacantSeats`**（`Main`／`Update`，`SeatPlayers` 之後）：`now - sinceTick ≥ TicksFor(hold_seconds)` → `Depart`、放掉保留、記「已離開」。修訂 12：`hold_seconds` 沒寫（保留到這一局結束）時不讓出，空座位留到結算（`SettleRounds` 照 P5 讓還掉線的離場）。
- **`Depart`**（一個函式，四條路共用：保留逾時、主動離開、已放棄的接手、結算時還掉線）：先刪 `HeldItems` 每件、再刪角色（Q4 A）；`ItemIn` 維持 `Detach`。
- **「已離開」**：`Seats` 記 userId；admission（`Seats::Take`）拒絕「left the match」（Q2 A）。已結算的使用者不在 admission 擋（要讓他拿回 `CarriedOut`）。
- **接手**：三條路（同一幀結束、舊連線還開著、`vacant`）都等新連線的上繳 R 確認，照第 6.3 節的表。`waitForHandIn = false` 時照現在立刻接手。
- **`LeaveOnRequest`**（`Main`／`Update`，在 `TakeHandIns`、`SeatPlayers`、`SettleRounds` 之前）：第 17.6 節。
- **修訂 11（#422 之後的現況）**：`seat` 是規則種類表的一列，`RuleTables::seat`，**只有多人端必填**（`kMultiEnd`）；出貨放在多人端 `plays/multi.json`（`"seat": "rules/seat_rules.json"`）。單人沒有座位可留，`plays/solo.json` 不列。Match 從 `GameRules::tables.seat` 讀（`ExpireVacantSeats`），Client 從組好的 `tables.seat` 抄進 `entry.hold_seconds`。值仍照 #406 第 9.4 節的實測（K5）在合併前寫進 `rules/seat_rules.json`。
- **修訂 12（現況）**：`hold_seconds` 可省略，省略＝保留到這一局結束；出貨的 `rules/seat_rules.json` 是 `{ "version": 1 }`，K5 取消。上一行「值仍照 #406 第 9.4 節的實測（K5）」不再適用。
- ~~**模式規則表 `seat`**：`{ "version": 1, "hold_seconds": <實測值> }`，必填、進 `rulesDigest`；`hold_seconds = 0`＝不保留；`core_pvp.json`、`sandbox.json` 都列；值照 #406 第 9.4 節的實測（K5）在合併前寫進檔。~~

### 17.3 存檔的 `entry` 與 `MatchInfo.matchId`（#406 第 4.10 節）

- `save.json` version 1 加選填的 `entry`：`request`、`match`、`user`（十六進位字串）、`where`（`{room, gateway}` 或 `{address}`）、`hold_seconds`（進場時從自己模式的 `seat` 表抄下；修訂 12：表沒寫時不寫，讀到沒有＝保留到這一局結束）、`received`。缺欄（修訂 12 起 `hold_seconds` 除外）、型別不對 → `BadSave`。單機不寫。
- **寫**：`MatchInfo` 到了、內容比對通過、第一次送 `HandInCarried` 之前（第 6.3 節 Client 第 3 點）；同一個 `request` 已有 `entry`（重連）就不重寫。收據那一次寫檔同時把 `received` 改真。**清**：收到 `CarriedOut` 並寫完、選單離開、`ResumeMatch` 判已結束或玩家取消；其他情形都不清。
- **`MatchInfo.matchId`**（u64、非 0）：codec 多一欄、codec 版本 +1；`HashValue(MatchInfo)` 本來就是空的，權威 digest 不變。`match_main` 有 `--match-id` 就用，沒有就啟動時亂數產生並寫 log。Client 在上繳前比對它和 `entry.match`。

### 17.4 Client：`ResumeMatch`（#406 第 4.6、4.7 節）

- 一條流程（Frame World 畫面「再接続中…」）兩個入口：**Client 還開著**時收到 `PeerDisconnected{Timeout}`、或上繳的放棄時間到；**啟動**時存檔有 `entry`（主選單、`--connect` 之前）。`ClosedByRemote`、`Refused` 不進（不清 `entry`）。
- 一律用 `entry.user` 握手；有 Gateway 時用 `entry.where.gateway` 登入、`GET /v1/rooms/{room}` 拿新票；直連用記的位址。每 `client.json` 的 `reconnect.retry_seconds` 秒試一次。結果分「已結束／再試／繼續」照 #406 第 4.7 節的表（410、404、left the match、`ProtocolMismatch` 類、`matchId` 不同、內容比對不合 → 已結束；token 過期、`ChallengeFailed`、`HandshakeTimeout` → 再試；相同 → 用 `entry.request` 上繳、接手、原收據）。
- 放棄時間＝`entry.hold_seconds`；玩家可取消（確認一次＝放棄這一局）。修訂 12：`entry` 沒有 `hold_seconds` 時不按時間放棄；直連的 Match 不在了和網路還沒好分不出來，會一直再試到玩家取消。
- **判已結束**：清 `entry`；`received` 真 → 死亡數 +1（「身上」本來就空）；假 → 「身上」不動、不加死亡數（第 6.4 節的已知縫）。寫完才離開畫面。
- 接上了：`ScreenChange{MultiGame, connect, room, entry}`，帶上一個 `MultiGame` 的 `EntryCarried` 與這一局到目前的死亡數（第 6.3 節 Client 第 1 點多一條「重連」的路）。

### 17.5 結算回傳的改動（#406 第 4.4、4.8 節）

- 已結算的 R 再上繳 → Match 重送記下的 `CarriedOut`（Match 把結算內容留到 Match 結束）。
- `CarriedOut` 拿掉 `fromHandIn`：Q2 A 之後沒有「空手再入座」，D2 的「不寫回」一律＝進場清單扣掉被拒的件（第 6.5 節）。
- 結算時還在 `vacant` → 當離場，不送 `CarriedOut`（P5）。

### 17.6 主動離開（#406 第 4.11 節）

- 入口只有選單「この対戦を離れる」（取代聯機的「撤離」，確認框「この対戦を離れます。持ち物は全部失います」）。×、Alt+F4、kill 等一律不攔（`closeWhenRequested` 照預設）。
- Client：先清 `entry` 寫檔（`received` 真 → 死亡數 +1；寫失敗 → 不送、留在這一局）→ 送 `LeaveMatch`（每 `reconnect.leave_resend_seconds` 秒重送）→ 收到 `LeftMatch` 或超過 `reconnect.leave_wait_seconds` → `Close`＋Flush → 回大廳或主選單。
- 遊戲訊息（`CarriedWire.hpp`，和上繳同一處登記）：`LeaveMatch`（Client → Match，`ClientMessage`，沒有欄位）、`LeftMatch`（Match → 那個 Client，`ServerMessage`，帶不上 wire 的 `peer`）。
- Match `LeaveOnRequest`：找到玩家 → 拿掉 `byPeer` 與 `PeerControls` → `Depart` → 回 `LeftMatch`；還沒入座 → 丟待用清單、取消等待、記「已離開」、回 `LeftMatch`；已離開 → 只回覆；已結算 → 不理。和 `EndRound` 同一幀 → 離開優先。
- 第 6.7 節戰績的「正常離開時另寫一次 `deaths`」＝這裡第一步的那一次寫。

### 17.7 已知縫（更新後）

見第 6.4 節。主要的變化：收據遺失、當機重開、取消後連回，都不會再「身上一份、倉庫一份」（`entry.request`＋接手要 R 確認）；剩下「入座到收據寫進磁碟之間交出物品再當機」（要等 I4 有交出物品的方法才可能，交 I4）與「一直沒回來時 Client 保住」。

### 17.8 設定檔（#406 第 4.12 節；`-keep-seat-seconds-in-config`）

新出貨檔，snake_case、頂層 `version`、以區塊分類、全部必填、程式不留預設、不進 `rulesDigest`；`asset_catalog.json` 加登記：

| 檔 | 區塊與鍵（出貨值） |
|---|---|
| `assets/object_fps_pvp/client/client.json` | `reconnect.retry_seconds`（2）、`reconnect.leave_resend_seconds`（1）、`reconnect.leave_wait_seconds`（3）；**`hand_in.resend_seconds`（1）、`hand_in.give_up_seconds`（10）**；`net.keepalive_seconds`（0.1）、`net.interrupt_seconds`（1）、`net.timeout_seconds`（10）、`net.handshake_timeout_seconds`（15） |
| `assets/object_fps_pvp/match/match.json` | **`hand_in.timeout_seconds`（15；2026-12-30 起 25，見 `pvp-black-hole-eyes-declaration.zh-Hant.md` 第 3 節）**；`net` 同上四個 |

- 粗體是本批原本寫成程式預設的三個秒數（第 6.11 節「秒數與次數放設定檔」），照 #406 的寫法放進 `hand_in` 區塊（卡片自判鍵名，照同組 `reconnect` 的寫法）。
- `net` 區塊讀出後放進 `NetProductOptions::session`；Engine 不改。兩端的大小關係照 #406 第 4.12 節的表；不在讀檔時檢查（`no-guards-against-misuse`）。
- `hold_seconds` 是遊戲規則，放模式規則表 `seat`（第 17.2 節），不在這裡。

### 17.9 推翻本卡先前自己判的地方（不是使用者的決定）

| 原本（自判） | 在哪 | 改成 | 依據 |
|---|---|---|---|
| 接手不等清單 | 第 6.3 節、第 12.1 節 | 接手要用上繳的 R 確認（`waitForHandIn = true` 時） | #406 第 4.5 節、敵對式檢查 blocker 2：取消重連後連回會「身上一份、倉庫一份」 |
| 同一場用過的 `request` 再來：空手入座 | 第 6.3 節的表、第 12.1 節 | 保留內＝接手原角色；離場後 admission 拒絕 | 使用者 Q2 A（`-keep-seat-q2-q4-q5-q7`）＋保留座位 |
| 在場上的使用者另一個 `request`：整份拒絕、移進倉庫 | 第 6.3 節的表 | 原角色 `Depart`、新連線被拒 | #406 第 4.5 節表第 3 列 |
| 已結算的 `request` 再來：不理 | 第 6.3 節的表 | 重送原本的 `CarriedOut` | #406 敵對式檢查 should 8 |
| 斷線時刪玩家、物品一起刪 | 第 6.3 節「離場」、第 12.1 節 | 斷線保留；只在 `Depart` 刪 | 使用者 `-disconnect-keep-seat`、`-i1-gap1-deferred`（這一條原本出自主會話判的 `-i1-gaps-from-i2-save`，本卡沿用） |
| 放棄重送、寫檔失敗 → 主動離開這一局 | 第 6.3 節 Client 第 3、4 點、第 12.1 節 | 不清 `entry`、關連線、`ResumeMatch` | #406 第 4.7 節、敵對式檢查 should 3 |
| `fromHandIn` 與 D2 的「false → 空」分支 | 第 6.5 節 | 拿掉 | Q2 A 之後不會發生 |
| 三個秒數是程式選項、有預設 | 第 6.3 節、第 12.1 節 | 放 `client.json`／`match.json` 的 `hand_in` | 使用者原則 `-keep-seat-seconds-in-config` |
| 聯機撤離＝直接離開 | 第 6.4 節、game-flow 3.4 | 選單「この対戦を離れる」走主動離開 | 使用者 `-keep-seat-voluntary-leave`、`-fix` |

### 17.10 這次要交使用者另外核准的範圍、估時

- **範圍**：第 6.11 節的全部條目（對齊後的寫法在第 4、6.3、6.4、6.5、8.1、8.2、12.1 節）、第 17 節（#406 併入的部分：空座位與保留、`ExpireVacantSeats`、`Depart`、模式規則表 `seat`、`ResumeMatch`、存檔 `entry`、`MatchInfo.matchId`、主動離開 `LeaveMatch`／`LeftMatch`、`client.json`／`match.json` 與 `hand_in`、`reconnect`、`net` 區塊、守恆輔助 `OrphanItems`、座位的兩行 log 與 `hold_seconds` 的實測）、第 17.9 節推翻的自判。
- **要一併確認的**（#406 第 4.4 節）：`sandbox`（D2 不寫回）結算時還掉線＝全丟（P5 與 D2 一起的結果）。
- **不在這次核准的**：第 1 步 net（已核准、已做，第 16 節）；第 2 步起的其餘內容（已核准）。
- **實作順序**：#406 的 K1～K5 排進第 3 步（聯機）：K1 Match（空座位、`Depart`、`seat` 表）→ K2 Client（`ResumeMatch`、`entry`、主動離開、`client.json`）→ K3 `matchId`、座位 log → K4 文件與突變 → ~~K5 實測 `hold_seconds`~~（修訂 12 取消）（**Linux 主機可用後**，`-save-loadout-keep-seat-approved`；實機：Client 在 Windows 與 macOS arm64、Match 在 Linux 主機；跑之前照 `warn-before-heavy-local-runs` 先說影響）。模型／檔位：K1～K3 Opus／high、K4～K5 Opus／medium；收尾的純粹 Code Review Fable／high。
- **估時**：#406 估 K1～K5 約 2.5～3 天，扣掉本批原本要做、被取代的（離場刪物品、空手入座的分支與測試，約 0.25 天）→ **淨增約 2.25～2.75 天**；本批合計約 8.25～8.75 天（第 10 節）。
- **修訂 12：K5 取消**，以下三項（K5 的前提、能不能做、實測前怎麼填）與「已定」的出貨 0 只當紀錄。
- **K5 的前提**：Linux 主機可用後（使用者 2026-12-01「Linux的任務推後」）；現在 SSH 拒絕連線（第 16 節）。
- **K5 現在能不能做（2026-12-01，主機已開機後的判斷）：不能，照原排程放在第 3 步、K1～K3 之後。** 依據（gyo2 `origin/gyo2` 的程式）：
  1. #406 第 9.4 節量的是 Match 端「`PeerDisconnected` → 同一 userId 的新連線接手空座位」的間隔 `gap`，讀的是 `SeatPlayers` 在「座位空出」與「接手空座位」寫的兩行 log——那兩行是 K3 加的，現在沒有。
  2. 現在的 Match 在連線結束時刪掉角色（`PvpWorld.cpp:856` 的 `despawn.Entity(player)`），沒有空座位可接手；兩種情境（當掉重開、斷網 15 秒）要的自動重連 `ResumeMatch` 是 K2，現在也沒有（`grep` `vacant`／`ResumeMatch` 在 `games/object_fps_pvp/src` 零命中）。
  3. 量測的 Client 機器是 Windows 與 macOS arm64（#406 第 9.4 節）；本卡在 Intel Mac 上，那兩台由使用者操作或另排。
  用現在的程式量「Client 啟動 → `--connect` 握手完成」只能當當掉重開那條路其中一段的參考，不是第 9.4 節的 `gap`（不含空座位接手、不含 `ResumeMatch`、沒有兩行 log 的時間點），不能拿來定 `hold_seconds`，所以沒有量。
- **`hold_seconds` 在實測前怎麼填**：#406 第 4.3 節寫「實作與測試期間的測試用自己的值（測試的輸入資料），出貨的值在合併前那一步照第 9.4 節的實測寫進檔」。測試照這條給自己的值；**出貨的 `rules/seat_*.json` 在 K5 之前要放什麼值，宣告沒寫**——做到要建這個檔的那一步（K1）時停下來問，不自己編數字。
- **已定（2026-12-01，HANDOFF `v8-arch-gyo2-save-loadout-hold-seconds-placeholder`；使用者原話「同意」，同意的是 A，主會話轉告）**：K1 建出貨的 `rules/seat_*.json` 時 `hold_seconds` 先填 **0**（宣告已定義的「不保留」），K5 實測完換成實測值；PR 等 K5 做完才合併，所以 0 不會進 gyo2；K5 量測時在本機另放一份保留時間夠長的模式檔。

### 17.11 測試與突變

照 #406 第 9.1、9.2 節（`world/` 與 `client/` 的 cpu 測試，L1 三平台；走真網路的只在本機），前綴 `ks-`。第 8.1、8.2 節裡被推翻的案例與突變照第 17.9 節換掉；守恆輔助 `OrphanItems` 在每一條刪持有者的路結束時判定為空。

---

## 18. 實作紀錄：第 2 步、第 4 步（I2 合併後）

- **跟上 gyo2**：merge `origin/gyo2`（I2 #401、B2 #394、#402）→ `904e6552`。Linux 主機（`~/Workspace/save-loadout`，git checkout）的 `ci-linux` `cpu|shader`：277／277。
- **第 2 步** `fe0012c0`（實作者：general-purpose、Opus／high）：`save.json`（`Save.hpp`／`Save.cpp`，含 `entry` 的格式）、單機讀寫、`CarriedRefusal::index`、`CarriedOf`、模式規則表 `result`。Mac：新測試 13 件全過。Linux：`ci-linux` 277／277、建置警告 0；突變 `sv-` 24／24 被殺。偏離與補充：
  - `[pvp-seat-refused]` 的 `index` 實際是 5、6（宣告原寫 1、2，第 8.3 節已更正）；`[pvp-entry-refused]` 同一改法，第 8.3 節補列。
  - `save.json` 不認得的鍵不擋（宣告沒寫；`result` 表照宣告嚴格讀）。
  - `RulesDigest` 的標記從 `rules/4` 升為 `rules/5`（多收 `result` 表）。
  - 沒有測試蓋到「被拒件那次寫檔失敗、由撤離補寫」的分支（要讓第一次寫失敗得改目錄權限，Windows 上做不到）。
- **第 4 步** `0895d79a`（實作者：general-purpose、Opus／medium）：撤掉 D7（C++、Go、測試、突變 15 條刪、`sv-` 5 條加），大廳戰績改讀本機存檔。Mac：logic 81／81、world 129／129、client 89（2 件 network skipped）、`go test ./...` 全過、新增 ctest `match_saves_unknown` 過。第 8.3 節補列三處隨功能刪掉的判定；`[pvp-gw-e2e-saved]`（network）到第 3 步之前是紅的。 Linux（`c446740c`）：`ci-linux` 278／278（多了 `match_saves_unknown`）、建置警告 0；突變 `sv-lobby-*` 5／5 被殺。Go 測試只在 Mac 跑（Linux 主機沒有 go 工具鏈）。
- **第 3 步**：K1 要建出貨的 `rules/seat_*.json`，`hold_seconds` 的出貨值要先問使用者（第 17.10 節），問到之前不動 K1。
- **第 3 步 3a**（實作者：general-purpose、Opus／high）：上繳協議（`CarriedWire`、`TakeHandIns`、`SeatHandedIn`、`SettleRounds`、`EndRound`）、Client 的上繳與寫檔、聯機戰績、`client.json`／`match.json`、`MatchInfo.matchId`。Mac：logic 83／83、world 140／140、client 102（2 件 network skipped）；本機 network 的 `object_fps_pvp.gateway_client` 過（`[pvp-gw-e2e-saved]` 轉綠）。A/B：權威 digest 相同，`report` 只有 J-3 列的行變。期望值沒改。卡片自判（和宣告字面的差異）：
  1. 已結算的 R 重送 `CarriedOut` 後**不在同一幀關連線**：`Close` 之後只送 Disconnect、同一幀排的訊息會被丟（`Connection.cpp:445-450`）；那條連線不會入座，由 Match 的等待逾時關，Client 收到 `CarriedOut` 後自己離開。
  2. Kernel 的 System 參數上限 16，`SeatPlayers` 已滿：「清單到才入座＋等待逾時＋收據」拆成 `SeatHandedIn`（`SeatPlayers` 之後）。
  3. `waitForHandIn = false`（測試與 A/B）時 Client 仍會上繳：這個使用者第一次上繳的 R 記成他現有角色的進場 request、回 `intact = false`、清單不用。
  4. `entry.hold_seconds` 在 3a 寫 0（`seat` 表是 3b）；3b 改成從表抄。
  5. 3a 沒有空座位，兩處暫代、3b 換掉：R 已用但角色已被刪 → 關連線（代替 admission 拒絕「left the match」）；同一使用者兩條連線同一幀都上繳 → 後者關連線。
- **第 3 步 3b（K1）**（實作者：general-purpose、Opus／high）：`seat` 表（`rules/seat_rules.json`，`hold_seconds` 0，兩個模式共用）、空座位與保留計數、`ExpireVacantSeats`、`Depart`、接手等上繳確認、`LeaveMatch`／`LeftMatch` 與 `LeaveOnRequest`、Client 從 `seat` 表抄 `entry.hold_seconds`；3a 的兩處暫代換成正式規則；3a 在 Linux 存活的 3 件突變補強測試後被殺。Mac：logic 83／83、world 162／162、client 105／105、`ctest -R object_fps_pvp` 19／19（含 network）、警告 0。A/B：權威 digest 相同，`report` 只多了協議雜湊、`m LeftMatch`、三行 `one-end-only`。卡片自判：
  - A：「已離開」只在 `waitForHandIn = true` 時記（`false` 是 I1 的行為，給既有測試與 A/B；`[pvp-screen-reconnects]` 期望不改）。
  - B：`hold_seconds = 0` 時連線結束的那一幀就離場（`TicksFor(0)` 至少 1，照字面會保留 1 tick）。
  - C：已結算的使用者用新的 R′ → 記「已離開」、拒絕（照 #406；第 6.3 節的表已補）。
  - 已離開的使用者還開著的連線再上繳 → 直接關；還在等接手的連線送 `LeaveMatch` → 取消等待、記「已離開」，`vacant` 的角色到保留逾時才離場；「回拒絕 left the match」＝關連線、log 寫理由（net 的 `Close` 帶不了理由，admission 的拒絕帶得到）。
  - 3a 的暫代案例 `a player gone with its connection is not made again from its list` 改寫成「保留 0.25 秒逾時後再連 → admission 拒絕」（3a 自己加的案例，不是 gyo2 既有判定）；`[sv-list-used-once]` 的性質照判。
  - 突變：`ks-` 17 件；8 件因程式移動跟上 find（性質不變）。另有 4 件的 find 不再剛好命中一次（`pvp-solo-game-number-fixed`、`pvp-seat-before-walls`、`pvp-mode-not-followed`、`sv-solo-deaths-not-added`），其中至少兩件是本批第 2 步造成，K4 修。
- **第 3 步 3c（K2、K3）**（實作者：general-purpose、Opus／high）：`ResumeMatch`（畫面 `pvp_resume.json`，兩個入口、Gateway／直連、結果分類、放棄、取消）、`entry` 帶過重連與死亡數、主動離開（選單「この対戦を離れる」、先寫檔再送 `LeaveMatch`、等 `LeftMatch` 或上限）、`AbandonEntry`、座位的兩行 log；3b 在 Linux 存活的 2 件突變補強測試後被殺（Mac 上也存活，不是平台差異）。Mac：logic 83／83、world 162／162、client 117（2 件 network 在 ctest 跑）、`ctest -R object_fps_pvp` 19／19、警告 0。A/B：`report` 全部 23326 行相同。卡片自判（主卡審過）：
  - 判已結束或主動離開時：`received` 真 → 這局已數的死亡數＋1；**假 → 戰績不動**（實作者原本照樣加這局已數的死亡數，主卡照 #406「假→不加死亡數」更正，`Save.cpp` 的 `AbandonEntry`）。
  - 判已結束但寫檔失敗 → 照樣離開畫面、原因附在下一個畫面，`entry` 留著、下次啟動再接（「寫完才離開」讀成順序，不無限重試）。
  - 入口 1 的直連嘗試用遊戲原本的 `NetConnectTarget`（就是記下的位址；`MemoryLink` 測試台認不得位址），入口 2 讀 `entry` 的位址。
  - `Refused` 除了 token 開頭一律算已結束；嘗試時地圖載入失敗算再試；載入畫面的「中止」在 `entry` 已寫之後也走主動離開。
  - 「taken over」的 log 寫兩處（出貨的 `waitForHandIn = true` 時接手發生在 `TakeHandIns` 的 `HandInDesk::Answer`）。
  - 確認框的預設焦點：主動離開在「離れる」、取消重連在「待つ」。
  - `ks-entry-after-hand-in` 沒加（要讓寫 `entry` 單獨失敗得改目錄權限，Windows 做不到；`sv-entry-not-written` 守著）。
  - 測試步驟的改動：3a 自加的 `[sv-give-up]` 放棄後改成進 `ResumeMatch`；network 的 `[pvp-gw-e2e-*]` 撤離後多按一次確認框；期望值沒改。
- **K4**（實作者：general-purpose、Opus／medium）：net 頁（Client 訊息一節、協議版本 6、NT-1／3／6、RC-NT14）、gateway 宣告（D7 撤回）、game-flow（P7、3.3、3.4、RC-SAVE1～3）、交接說明第 4 節、模式配置（`result`、`seat`）、統合宣告 S7、dev_log `2026_12_02_gyo2_save_loadout.zh-Hant.md`；突變的 find 不再剛好命中一次的 6 件修好（本機 6／6 被殺，全目錄 575 件逐件剛好一次）。**K4 查到**：`[nc-…]` 的 9 件沒有任何 ctest 在跑（`tests/common/net/CMakeLists.txt` 的組清單沒有 `client message`），L1 從沒跑過它們；主卡補了 ctest `net.client-message`（第 1 步範圍內的 `tests/common/net/**`）。NT-6 照實作寫：伺服器角色的 World 一定登記 `NetInbox` 與 `ReceiveClientMessages`（隨角色），沒有 Client 訊息時不多的只有 `FromPeer`、Collect／Deliver 與協議雜湊——和第 5.3 節的字面不同。

### 18.1 整批的純粹 Code Review（`pure-code-reviewer`，Fable／high；prompt 只給 `a4409d32..558305d6` 的程式範圍）

blocker 1、should 15、nit 8。處理（修正的實作者：general-purpose、Opus／high；Mac：logic 85／85、world 162／162、client 119／119、5 個 ctest 過；突變新增或改 find 的 21 件本機 21／21 被殺；全目錄 585 件 find 都剛好一次）：

| # | 指出的 | 處理 |
|---|---|---|
| B1 | Client 用拒絕訊息英文文字的前綴（`token`）決定「再試」或「判已結束」，後者清 `entry`、加一次死亡，不可逆；改措辭就悄悄變成永久丟失 | **修**：`match::AdmissionRefusal` 擴充成 Match admission 會回的所有拒絕（token 六種、`LeftMatch`、`MatchFull`），兩端共用的 `EncodeAdmissionRefusal`／`DecodeAdmissionRefusal`（`"[refusal N] <name>"`，只讀 code）；`JudgeAttemptEnd` 照 enum 判（token → 再試；離開、滿 → 已結束；解不出 → 已結束，照 #406 的表與原本的行為）；玩家看的文字由 Client 從 enum 取。既有測試改成比 enum、輸入改成編碼過的 detail，判定不變 |
| S6 | 同一概念兩個型別、兩個 stash 函式，單機那個不檢查範圍（`CarriedAtEntry::refused` 收所有使用者的拒絕，可能寫出界） | **修**：一條有範圍檢查的路（`RefusedOf` 模板），單機只收本機使用者的拒絕；兩個型別保留（一個是 World 的紀錄、一個是 wire 的子集），wire 格式不變 |
| S8 | 兩處寫檔失敗被吞掉 | **修**：寫 log（Warning）並附在下一個畫面的狀態列；單機被拒件那次失敗照舊由撤離補寫 |
| N4 | `ItemStates::Get<T>` 對非 `Magazine` 一律回 `stacks` | **修**：`static_assert` 只准 `Magazine`、`Stack` |
| S3 | `EndRound` 在出貨程式沒有寫入者 | **不改**：這就是決策點 G1（`-save-loadout-g`）：本批只做入口與回傳，由帶來「這局結束」的那一批產生 |
| S7 | 離開的代價寫在程式裡 | **不改**：照 #406 第 4.7、4.11 節（使用者的決定）；`AbandonEntry` 的三個分支照 #406 的語意 |
| S14 | `ClientMessage` 沒有大小、數量的作者設定；`ReadItems` 項數沒上限 | **不改**：宣告第 6.3 節定的是 wire 的安全上限（u16 件數、字串長度），連線層有 `maxMessageBytes`；要作者設定的上限等有點名的需要 |
| S1、S2、S4、S5、S9～S13、S15，N1～N3、N5～N8 | Match 與 Client 兩端「上繳、保留、重連、離開」是散在多個 map 與旗標上的隱性狀態機；重送寫了四份；`ScreenChange`／`GameOrigin` 是參數袋；`EnterGame` 一個函式做兩件事；`ResumeFlow` 的旗標；`world/Config` 的分層與錯誤慣例；`LoadModes` 的字串鏈；檔案過大；命名與重複的小工具等 | **不在本批改**：多數是多天的結構重構（S1、S2 最大），交主會話與使用者決定要不要另開一批（記在給主會話的報告）；本批的正確性由 `HandInTests`、`client: resume` 等案例與突變守著 |

沒有測試的：S6 的使用者過濾（單機 World 只有一個使用者，造不出別人的拒絕）；S8 單機「中止或 `LeaveOnEnd` 時附上 problem」那段。

### 18.2 驗證彙整（K4 與審查修正之後）

- Linux（`~/Workspace/save-loadout`，`ci-linux`，`cpu|shader`）：`558305d6` 279／279、`20317d7a` 279／279，建置警告 0（3c 曾出 4 個 GCC `-Wmissing-field-initializers`，`558305d6` 修掉）。
- 突變（每段只跑新的與改了 find 的，D184）：`sv-` 第 2 步 24／24、第 4 步 5／5、3a 27／30→補強後 3 件被殺、3b 26／28→補強後 2 件被殺、3c 18／18、K4 修 find 的 6 件 6／6（Mac）、審查修正 18／18（Linux）。`nc-` 16／16。整批合併前的完整重跑照 D184 在背景另跑。
- network 標籤的 `object_fps_pvp.match_process`、`gateway_client` 在 Mac 過；Linux 主機沒有 go，跑不了這兩個。
- L1：`558305d6` run `46694372327` 三平台 success；`8dec477a`（含審查修正）run `46706128414` 三平台 success、CI gate success。 跟上 gyo2（merge `4424f725`，只帶進文件；`README.md` 索引兩行衝突、兩行都留）後 run `46717577155` 三平台 success，PR 是 MERGEABLE／CLEAN。
- A/B：各段的權威 digest 都逐位元組相同；`report` 行的變化只有第 8.4 節 J-3 列的種類。
- 整批完整重跑（Linux，`8dec477a`）：
  - net 目錄 170 件跑完：168 被殺，另外兩件，兩件都由主會話定在本批修（2026-12-02）。
    - `nt-input-generation-unchecked` stale：本批的 `ReceiveClientMessages` 照抄了 input 那段的 generation 檢查，find 對到兩處。改 find 多帶上一段的上下文，只對到 input 那一處（本批新加的那處由 `nc-stale-generation-taken` 守著）。
    - `nr-k3-older-waiting-kept` survived：本批沒改那段程式，也沒改原本抓它的 `[nr-conservation]` K3 測試（靠 seed 11、23、47 的網路模擬碰到情境）。補確定性測試 `[nr-k3-older-waiting-dropped]`：holder 在第 30 tick 生成、item 同 tick 放進去（holder 的生成還沒決定，等待），第 31 tick item 改放進已在的 A（直接寫入）；套上突變時 item 最後落在 holder，不是伺服器的 A。目錄的 `cases`／`expect` 改指這個測試（`cases` 不能含逗號，doctest 的 `-tc` 把逗號當分隔）。Mac：`gyo_net_tests` 156／156，兩件 2／2 被殺。
    - 原本的 K3 測試為什麼不再碰到情境：Linux 對比（2026-12-02，用舊目錄的那一件）——本分支 `caa0b827` survived；net Module 與 net 測試換回 merge-base `6d6d5ce3`（gyo2）的版本也 survived。**不是本批造成的**，「多一條通道」的假設不成立；在 gyo2 上就已經抓不到。只把通道改回兩條的那組做不成（`ReceiveClientMessages` 讀第 3 條通道，`GYO_ASSERT channelIndex < channels_.size()`）。確定性測試照主會話的決定補上。
  - game 目錄 585 件一件沒跑：基準命令要 `go`，非互動 SSH 沒帶 `~/.bashrc` 的 Go 環境（`~/Workspace/Runtime/go`）。改在 Linux 主機的 docker 重跑（下一項）。
- game 目錄完整重跑（Linux docker，`5cf6a114`，2026-12-02 10:10–15:17 UTC）：映像 `gyo-linux-toolchain:l1-20261112`（go1.23.12），原始碼用 bundle 送進 named volume，不掛主機路徑。建置的編譯器警告 0（另有 4 行是 SDL 產生 wayland 協議時 wayland-scanner 印的 XML DTD 警告，不是編譯警告）、ctest 279／279。585 件 582 被殺（帶 `go` 命令的 44 件全殺），另外三件在本批修：
  - `pvp-gw-seat-newer-refused` build_failed：本批把 `Seats::Take` 改成回 `AdmissionRefusal`，replace 還是回字串。改成回 `MatchFull`。
  - `pvp-death-rules-optional` wrong_failure：本批加了 result／seat 的必填檢查，「沒有 death」那筆輸入拿掉 death 檢查後停在「no result rules」。輸入補上 result 與 seat，讓它走到 death 檢查。
  - `pvp-solo-moves-ignored` build_failed：不是本批造成的，gyo2 的 `0cd2b4387`（interact-door）拿掉 `PlayerInput::ready` 後就編不過。readiness 現在是 `HoldKey::Ready`，replace 改成只帶 `present` 與 Ready 這個 hold、不帶移動；只帶 `present` 時遊戲不會開始，停在 `[pvp-solo-started]`，所以也要帶 Ready。
  - `ed2c0512`：Mac 三件 3／3 被殺；Linux docker 編譯警告 0、ctest 279／279、三件 3／3 被殺。
- Linux `caa0b827`：建置警告 0、ctest 279／279；上面兩件 2／2 被殺。
- 還沒做：~~K5（實測 `hold_seconds`）~~（修訂 12 取消）、合併前核准。


### 18.3 修訂 12：保留到這一局結束（2026-12-04，`v8-arch-gyo2-seat-hold-until-round-end`）

**程式**：
- `sim::SeatRules::holdSeconds` 改成 `std::optional<double>`。`ParseSeatRules` 在 `hold_seconds` 存在時照舊檢查（≥ 0 的有限數），沒有就是 `nullopt`。
- `HashValue(SeatRules)` 先收一個「有沒有寫」的位元組，再收值（照 `WeaponRules::magazine`、`ItemDefinition` 的 optional 寫法）。
- `ExpireVacantSeats` 在沒有秒數時不讓出任何座位；結算時還掉線的照舊由 `SettleRounds` 的 `DepartVacant` 離場（P5）。
- 存檔 `SaveEntry::holdSeconds` 改成 optional：沒有就不寫，讀到沒有＝`nullopt`。
- `GameOrigin::holdSeconds` 從組好的 `tables.seat` 抄。
- `ResumeAttempts` 和 `GiveUpAttempt` 在沒有秒數時不按時間放棄。
- 出貨的 `rules/seat_rules.json` 改成 `{ "version": 1 }`。

**改判定的檢證**（測試的判定改了五處；第 5 點只改輸入）：

| # | 判定 | 守的性質 | 放鬆的面 | 收緊的面 | 放鬆的性質由誰繼續守 |
|---|---|---|---|---|---|
| 1 | `RuleLayerTests` seat 表的 `refused` 拿掉 `{"version": 1}`（原本要求寫 `hold_seconds`） | seat 表的讀取是嚴格的 | 「沒寫 `hold_seconds`」不再是讀取錯誤（它現在有意義：到一局結束） | 新案例 `[ks-seat-until-end]`：沒寫＝`nullopt`，寫 0＝0，兩者不同 | 版本、負數、字串、多出的鍵照舊拒絕（同一個案例的其他四筆）；多人端沒有 seat 表照舊拒絕（`[ks-seat-rules-optional]`，突變 `ks-seat-rules-optional`） |
| 2 | `[ks-seat-shipped]`：出貨的多人端 `holdSeconds == 0` → `!has_value()` | 出貨的值是決定過的值 | 無：換成使用者 12-04 定的值 | — | — |
| 3 | `[ks-seat-multi-only]`：單人端 `holdSeconds == 0.0` → `!has_value()` | 單人端不組 `plays/multi.json` | 無：預設值的型別改了（`nullopt`），多人端寫 12.5，單人端不是 12.5 的判法不變 | — | 突變 `ks-seat-rules-not-given` |
| 4 | `[ks-seat-digest]` 的案例：出貨的 digest 從等於「寫 0」改成等於「沒寫」 | `hold_seconds` 進 digest | 無 | 新判定 `[ks-seat-digest-until-end]`：沒寫和寫 0 的 digest 不同 | 突變 `ks-seat-digest`（種類表不收 seat）、`ks-seat-digest-no-presence`（不收「有沒有寫」） |
| 5 | 四個測試的**輸入**改成 `HoldContent(0.0)`：`world: a Client that leaves takes its player with it…`、`client: the other player's stand-in goes when it leaves…`、`client: leaving the game closes the connection…`、`client: overhead: … the other player gone, its label goes` | 判定不變（連線結束後 Match 拿掉角色、Client 的鏡像跟著走） | 無：它們原本靠出貨值 0；出貨值改了，用測試自己的 0 讓情境不變 | — | 判定與 `expect` 沒改 |

另外，存檔 `entry` 缺 `hold_seconds` 原本會讀成 `BadSave`，現在讀成 `nullopt`。原本沒有測試判這一點，不算改判定。新判定 `[ks-entry-until-end]` 檢查兩件：寫的時候沒有這個鍵、讀回來相等。

**新判定**：
- `[ks-hold-until-end]`：Match 空座位 10 秒不讓出，`EndRound` 時離場。
- `[ks-resume-until-end]`：Client 沒有秒數的 `entry` 對沒人回應的位址，3 秒後還在等握手，`entry` 留著。
- `[ks-entry-until-end]`：出貨的內容進場時，`entry` 沒有 `hold_seconds`。

**突變**：
- 新加 8 件：`ks-until-end-expires`、`ks-seat-absent-is-zero`、`ks-seat-digest-no-presence`、`ks-entry-absent-is-zero`、`ks-entry-written-zero`、`ks-entry-copies-zero`、`ks-resume-until-end-gives-up`、`ks-attempt-until-end-gives-up`。
- find 跟著改：`ks-hold-ignored`、`ks-attempt-hold-ignored`、`ks-resume-hold-ignored`。
- 目錄 640 件，find 全部唯一。

**驗證（Mac）**：建置警告 0、ctest（cpu|shader）287／287、`ctest -R object_fps_pvp`（含 network）19／19。相關突變的數字見 dev_log。
