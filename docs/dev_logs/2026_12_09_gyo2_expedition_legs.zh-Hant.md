# 2026-12-09 安全屋第二期 E2：遠征的換段（`v8-product-expedition-legs`）

Owner：任務卡「安全屋第二期」（主會話開）。分支 `claude/gyo2-expedition-legs`（開向 `gyo2`）。作者 Opus 5.5／high。宣告：[safehouse-phase2-declaration.zh-Hant.md](../architecture/target/v2/safehouse-phase2-declaration.zh-Hant.md) 第 3 節；結果與偏離在第 3.7 節。

## 前提

1. 動工前核准：使用者本人在本卡說「照建議，核准」（Q-E2-1 A、Q-E2-2 A、Q-E2-3 B、D20 A）。主會話在 #463（S0）合併後交代開新 PR 做 E2。
2. 開工時 `gyo2` 是 `0039a9f60`（含 #463、#465）。
3. 算力：Mac（Intel，`test` preset）；L1 三平台由 CI 跑。

## 做了什麼

- **遠征的下一段**：`LegAfter`（`first` 的最後一段之後回 0，`leave` 的之後沒有）。
- **進度在 Product 一層**：`ExpeditionProgress`（`match_main` 建一份 `shared_ptr`），`MatchWorld` 的描述每次建 World 時照它定 arena、場地、等誰（`PlayedLeg`）。
- **「可以換了」**：Match 的 World 有 `NextLeg{exists, due, expect}`。`EndLeg` 在有下一段時不送 `EndRound`；這一段結束、出發的人都好了才 `due`，同時對保留座位送 `EndRound`（放掉座位），`expect` 記連著的人。`MoveOnToNextLeg`（World 庫）在兩幀之間移進度、`ReplaceWorld`；`match_main` 每幀之後呼叫它，讀圖 log 每段一次、`--ticks` 加總。
- **Client 跟著換**：Sim World 的 `NoteNextLeg`（`ServerWorldReplaced` 之後、`MatchInfo` 帶 arena 到了）→ Frame World 的 `FollowNextLeg` 照新的一段重建遊戲畫面，同一個 `connect`（net 對同目標保留連線）、帶 `entry` 與死亡數。
- **出貨**：`safehouse_team` 兩段（安全屋 → `kiriyu_extraction_250m`／`training`）、`after_last: first`。
- **測試**：`GateSupport.hpp`（門前的輸入與內容，從 `SafehouseTests.cpp` 搬出來給 `LegSwitchTests.cpp` 共用）；world 兩案（`each`／`together` 的換段條件；A → B → A、保留座位、重連）；client 兩案（兩個 Client 跟著換；換到收「身上」的段時上繳）；`ExpeditionTests` 的下一段；Go 的出貨兩段遠征起得來。S0-h 的現況斷言換成 E2-e。
- **文件**：遊戲流程宣告修訂 19；Gateway 交接說明第 4 節；宣告第 3.7 節。

## 實作時的判斷

- 第一版把 Client 的「出發之後」文字改成「ほかのプレイヤーを待っています…」，撞到既有的 `[pvp-depart-each-words]`；Client 不知道有沒有下一段（E2-J6），所以撤回，記成偏離。
- `match_main` 的第一段 log 字樣不改（Go 的 process test 與突變 `pvp-exp-match-arena-first` 讀它）。那個突變的 find 原本在 `match_main` 的一行（被拿掉），移到 `PlayedLeg` 的 arena 一行，改由 world 測試殺。
- 換段那一步放進 World 庫（`MoveOnToNextLeg`），因為真的 `match_main` 換段要有玩家在門前按 E，Go 測試做不到；測試呼叫同一個函式。

## 驗證（Mac Intel，`test` preset）

- 新案例：world `world: legs:*` 5 案（3561 個斷言）、`world: expeditions:*` 6 案、client `client: legs:*` 2 案全過。
- CTest `-R object_fps_pvp -LE network`：15/15 通過；`object_fps_pvp.match_process`（network，本機）通過，含新的 `TestTheRealMatchStartsTheSafehouseExpedition`。
- 建置：本專案的編譯警告 0。
- 突變（D184）：新的 13 個＋find 落在改動範圍的既有 17 個，共 30 個。第 1 輪 28/30 killed；`pvp-legs-switch-before-ready` 與 `pvp-exp-match-arena-first` 是 wrong_failure（測試先在沒有標籤的 `REQUIRE` 失敗：換段後新 World 的 `LegEnd` 不是 ended；Client 跟著 Match 的 `MatchInfo` 走、對不上測試的進度）。改法：「沒換段」的檢查移到 `REQUIRE(Ended())` 之前；`Trip` 開始時直接檢查 Match 玩的是進度那一段（`[pvp-legs-match-leg]`），`pvp-exp-match-arena-first` 的 expect 指到它。第 2 輪重跑殺它們的測試走到的 8 個：8/8 killed。合計 30/30。

## 本機紀錄

主 checkout 的 `build/evidence/gyo2-expedition-legs/`。
