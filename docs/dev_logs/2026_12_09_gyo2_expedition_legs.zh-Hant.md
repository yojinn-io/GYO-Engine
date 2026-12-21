<!-- batch: 2026_12_09_gyo2_expedition_legs -->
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
- **Client 跟著換**：`MatchInfo` 加 `legsPlayed`。Sim World 的 `NoteLegMove` 看到和第一次不同的段 → Frame World 的 `LeaveOnEnd`（換段分支）照新的一段重建遊戲畫面，同一個 `connect`（net 對同目標保留連線）、帶 `entry` 與死亡數。
- **出貨**：`safehouse_team` 兩段（安全屋 → `kiriyu_extraction_250m`／`training`）、`after_last: first`。
- **測試**：`GateSupport.hpp`（門前的輸入與內容，從 `SafehouseTests.cpp` 搬出來給 `LegSwitchTests.cpp` 共用）；world 兩案（`each`／`together` 的換段條件；A → B → A、保留座位、重連）；client 兩案（兩個 Client 跟著換；換到收「身上」的段時上繳）；`ExpeditionTests` 的下一段；Go 的出貨兩段遠征起得來。S0-h 的現況斷言換成 E2-e。
- **文件**：遊戲流程宣告修訂 19；Gateway 交接說明第 4 節；宣告第 3.7 節。

## 實作時的判斷

- 第一版把 Client 的「出發之後」文字改成「ほかのプレイヤーを待っています…」，撞到既有的 `[pvp-depart-each-words]`；Client 不知道有沒有下一段（E2-J6），所以撤回，記成偏離。
- `match_main` 的第一段 log 字樣不改（Go 的 process test 與突變 `pvp-exp-match-arena-first` 讀它）。那個突變的 find 原本在 `match_main` 的一行（被拿掉），移到 `PlayedLeg` 的 arena 一行，改由 world 測試殺。
- 換段那一步放進 World 庫（`MoveOnToNextLeg`），因為真的 `match_main` 換段要有玩家在門前按 E，Go 測試做不到；測試呼叫同一個函式。

## 純淨 Code Review 之後

pure-code-reviewer（Fable 5.2／high），範圍 `0039a9f60..0a6b0d8cc` 的程式檔，9 項；處理表在宣告第 3.7 節。改了的：
- Client 的兩條跟隨路併成一條（`FollowNextLeg` 拿掉，進 `LeaveOnEnd`，共用 `GameAgainOn`）。
- 「新 World 說話了」不再推斷：`MatchInfo::legsPlayed`（推翻自判 E2-J6，理由是現在有讀者了）。
- 進度只在 Match 的描述讀（`OnProgressLeg`），`BuildWorld` 只看普通的值；`MoveOnToNextLeg` 失敗時把進度放回去。
- 改名，以及測試的重複與太弱的斷言。
不改的（等全員沒有期限、`match_main` 的主迴圈抽出來、既有慣例）列在處理表裡。

審查者為了讀範圍末端的檔，在工作樹執行過 `git checkout`（隨即還原，沒有改檔）。那時本機的完整建置正在跑，所以那一輪的建置與 CTest 結果不採用，修正後重跑。

## 驗證（Mac Intel，`test` preset）

- 新案例（最後一版）：world `world: legs:*` 5 案、`world: expeditions:*` 6 案、client `client: legs:*` 2 案全過。
- CTest `-R object_fps_pvp -LE network`：15/15 通過；`object_fps_pvp.match_process`（network，本機）通過，含新的 `TestTheRealMatchStartsTheSafehouseExpedition`。
- 建置：本專案的編譯警告 0。
- 突變（D184）：
  - 審查前（30 個＝新 13＋find 在改動範圍的既有 17）：第 1 輪 28/30。`pvp-legs-switch-before-ready` 與 `pvp-exp-match-arena-first` 是 wrong_failure（測試先在沒有標籤的 `REQUIRE` 失敗：換段後新 World 的 `LegEnd` 不是 ended；Client 跟著 Match 的 `MatchInfo` 走、對不上測試的進度）。改法：「沒換段」的檢查移到 `REQUIRE(Ended())` 之前；`Trip` 開始時直接檢查 Match 玩的是進度那一段（`[pvp-legs-match-leg]`）。重跑 8 個全殺。
  - 審查修正、合併 `gyo2` 後（44 個＝新 14＋以 `origin/gyo2` 為基準、find 在改動範圍的既有 30）：43/44，`pvp-legs-client-new-connect` 存活。原因是突變的 token `{std::byte{1}}` 和測試原本的 1 byte token 相同（印出換段前後：token 1 byte、connectionId 與 salt 都相同），是等價突變；改成在原 token 後加一個 byte 後被殺。client 測試的「同一條連線」也改成比 connectionId＋salt（和 S0 相同；connectionId 會重複使用）。改過 client 測試後重跑 client 端 5 個全殺。合計 44/44。
  - 既有突變 `pvp-arena-not-again`、`pvp-team-rules-not-followed`、`sv-rebuild-new-entry` 的 find 隨 `LeaveOnEnd` 的重構改指 `GameAgainOn` 的呼叫，判定不變，都被殺。

## L1

- run 48288831426（手動 dispatch，head `55a8e65f9`）：`L1 / macos-arm64`、`L1 / windows-x64` success；`L1 / linux-x64` 的測試全過，但「編譯警告對照基準」失敗：GCC 的 `-Wmissing-field-initializers`（`NextLeg{.exists = …}` 沒寫 `expect`，`PvpWorld.cpp:2269`）。Mac 的 Clang 不報這個。改成三個欄位都寫；同一次把 `ExpeditionProgress{…}`（四個欄位）的三處也寫齊。
- run 48299580911（手動 dispatch，head `107547253`）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 全部 success；CI gate success。

## 本機紀錄

主 checkout 的 `build/evidence/gyo2-expedition-legs/`。

## 合併前核准前的補充（2026-12-10）

- #469 Q1（`legsPlayed`）使用者定 A2：暫行，Engine 的 World 世代閘門補完後換掉（HANDOFF `v8-arch-gyo2-1210-469-world-generation-a2`），宣告第 3.7 節已註記。
- #469 Q2（S0-h 斷言改寫）使用者定 A：補進宣告第 3.6 節的改判定表（HANDOFF `v8-arch-gyo2-1210-469-s0h-assert-rewrite`）。補表時對照舊案的斷言，發現舊案的「沒有說明文字」（`!said`）沒有被 E2-e 接手，偏離表卻寫它繼續守；在 E2-e 的 client 案補上 `[pvp-legs-client-no-lobby] nothing is said once it follows`（只收緊）。`client: legs:*` 2 案 2945 個斷言全過（`build/evidence/gyo2-expedition-legs/client-legs-said.log`）。
- L1 run 48478455414（head `c3314bb0b`）：linux-x64、windows-x64 success；macos-arm64 的 `object_fps_pvp.client.4` 逾時（300 s）。這一段是開放範圍（`31:`），gyo2 本身的 L1 已經是 278–289 s（run 48234066524、48246150758、48277958686），E2 上一輪 292 s，這次越過上限，不是新斷言造成的。照 `tests/object_fps_pvp/CMakeLists.txt` 註解的規則（一段約是另一段兩倍就重切），用 `--duration=true` 量 207 案（Intel Mac：原本 21／22／24／139 s），改切成 `1:19`、`20:88`、`89:130`、`131:`（約 51／51／53／49 s）；四段 ctest 全過（`ctest-client-ranges.log`、`client-durations.log`）。只改範圍，不改判定。
- L1 run 48487260322（head `41c3701cd`）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 全部 success，CI gate success。macOS 的 client 四段：108／86／118／96 s。
- 合併前再 merge `gyo2`（`9d2b548e8`，90 個 commit；兩邊都改了 `PvpWorld.cpp`、`ClientWorld.cpp`、`ClientTests.cpp` 等 8 個檔案，沒有文字衝突；`MatchInfo` codec 仍是 10）。本機：CTest `-R object_fps_pvp -LE network` 15/15、`match_process` 通過；E2 的突變（`pvp-legs-*` 14＋改指的 4）find 都唯一、18/18 killed（`ctest-merge2.log`、`match-process-merge2.log`、`mut-merge2.log`）。
- L1 run 48504526946（head `af5139073`，含上面的 merge）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 全部 success，CI gate success。
