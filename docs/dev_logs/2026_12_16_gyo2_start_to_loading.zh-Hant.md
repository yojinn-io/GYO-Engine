<!-- batch: 2026_12_16_gyo2_start_to_loading -->
# 2026-12-16 房主按「開始」的那一刻全員進 loading（`v8-arch-gyo2-start-to-loading`）

Owner：「任務卡」開始即 loading（GYO2 重建主會話開出，回報主會話）。分支 `claude/gyo2-start-to-loading-6c887e`，PR #520（開向 `gyo2`）。宣告：[start-to-loading-declaration.zh-Hant.md](../architecture/target/v2/start-to-loading-declaration.zh-Hant.md)（2026-12-16 使用者核准：「核准，開始實作」）。實作者 Opus 5.5／high（本卡）。

## 前提

1. 來源：12-14 LAN 實機場次（主 checkout `build/evidence/gyo2-lan-session-20261214/`）。Windows 建 Match 程序約 10 秒；房主的 `start` 請求把整段抱著，Client 5 秒逾時先放棄，其他成員畫面上什麼都沒有。
2. 使用者的決定（HANDOFF `v8-arch-gyo2-1216-start-to-loading-card`）：不做預熱，完善自己的流程——按下就全員進 loading（選項 C）。補充：進房失敗時每台 Client 都要有提示（宣告 3.5）。
3. 別家：lightyear lobby（狀態先換、連線後到）、Unity Lobby＋Relay（連線資訊放在房間，全員輪詢）、Bevy `loading_screen.rs`（按下先進 loading 狀態、loading 中不收第二次按鍵）。行號在宣告第 2 節。

## 做了什麼

- rooms（`services/rooms/rooms.go`）：`start` 檢查完就設 `starting`、回應；向 matches 要 Match 在 goroutine 裡做（`allocateFor`）。拿到 → `started`；拿不到 → 回 `open`，`start_error` 放錯誤碼（`no_match_available`／`allocation_failed`），下一次 `start` 清掉。`starting`／`started` 的 `start` 回房間現況。開始的成敗與毫秒數寫 log。
- Client（`RoomScreen.cpp`）：房間頁與開房 loading 頁（`pvp_game.json` 新 canvas `starting`，沒有「中止」）兩頁輪替，換根照 `ResumeScreen` 的先例。房主在全員準備時按下（不等回應）或讀到 `starting` → loading 頁；`start` 被拒、讀到 `open`、`connect` 讀不了、連續 30 秒（`kReadsGiveUp`）讀不到 → 回房間頁說原因。房間帶 `start_error` 時每個成員的狀態列都說（G1）；loading 頁讀失敗顯示原因＋「再試行しています」（G2）；從房間進的遊戲握手逾時說「対戦サーバーから応答がありません」（G3，`ClientWorld.cpp` `LeaveOnEnd`）。
- 文件：Gateway 宣告 D3／D4、交接說明、遊戲流程宣告 3.4。

## 驗證

- Go：`go test ./...`（services）全過；舊 `rooms.go` 下改了判定的 6 個測試按預期失敗。
- Client：`gyo_object_fps_pvp_client_tests` 221/221（`build/evidence/v8-arch-gyo2-start-to-loading/client-tests-all.txt`）。
- 突變（範圍 A，本機）：Go 5/5 killed（`mutations-go.txt`；`pvp-stl-starting-start-refused` 第一次是 wrong_failure——錯誤訊息出自 helper，expect 改成測試名後 killed）。C++ 12 條中 11 條 killed（`mutations-client.txt`）。
- 存活的 `pvp-stl-presses-ask-again`：`RoomActions` 裡「loading 中略過按鍵」的分支從 UI 到不了——loading 頁只有 `pvp.progress`，房間頁在換頁時已經拿掉，按不到「開始」。這個分支不該存在，拿掉；「只問一次」靠的是換頁本身，突變改成「換頁時不拿掉房間頁」（`TakeRoot(roots, kScreenRoot)`，改名 `pvp-stl-room-page-stays`）。房間頁留著時先失敗的是 `[pvp-room-start-loading-now]`（畫面仍是 room，後面的 REQUIRE 讓 start-once 不會跑到），expect 改成它，測試判定不動。改完 Client 全測 221/221，這條突變 killed（`mutations-client-rerun.txt`）。C++ 合計 12/12。

## 審查

- 設計審查（Opus 5.5／high，`build/evidence/v8-arch-gyo2-start-to-loading/design-review.md`）與純淨 Code Review（`pure-code-reviewer`，Opus 5.5／high：和實作者同一個模型）。
- 採用並修正：
  - B1：宣告 3.2 的三行日誌沒做 → `RoomScreen.cpp` 補上 `room: loading page up (…)`、`room: started after N ms`、`room: the start failed after N ms: <code>`。
  - S1（＝純淨 #1 的 bug）：上次讀到的還不是全員準備、rooms 卻受理時，按下時的「開始しています…」一直留著，蓋掉 `start_error`（本批引入的退化）。先寫 `[pvp-room-start-stale-word]` 重現（失敗：狀態列是「開始しています…」），修法是開房頁出現時清掉 `said`。純淨 #1 建議的「一律先進 loading」不採用：宣告 3.2 已定「沒全員準備時不先閃 loading」。
  - S2：3.5 第 2 列（開房頁上 `start` 被拒）沒有判定 → `[pvp-room-start-refused-back]`（讀房間同時失敗，只有 `start` 自己的回應能帶回房間頁）。
  - S3／純淨 #6：`allocation_failed` 也包含「票數和成員數不符」，「応答がありません」不準 → 改成「対戦サーバーの準備に失敗しました」（也不再和 G3 的字重複）。`GatewayErrorText` 對這兩碼的那行已到不了，但改它會動既有判定，留給後續；宣告 3.2 記下偏離。
  - 純淨 #4／設計 N3：換根的工具第三份 → `ScreenBuilds.hpp` 的 `PageRoots`／`PutPageRoot`／`TakePageRoot`，`Screens.cpp`、`ResumeScreen.cpp`、`RoomScreen.cpp` 共用；固定 id（032～034）集中到同一處；`PlaceScreenDocument` 回傳它要的 document，不再從 entity 撈回。
  - 純淨 #7：讀到讀不懂的房間在開房頁不顯示、也不算進 30 秒 → 和讀失敗走同一段（`ReadWentWrong`），加 `[pvp-room-starting-unreadable]`。
  - 設計 N2：不認得的 action（開房頁進度條的 `pvp.progress`）不再把房間的字寫進開房頁。
  - 設計 N4：`stack_test.go` 中途失敗時放掉擋住的 allocator（`t.Cleanup`）。
  - 設計 N5：`pvp-stl-failure-only-after-page` 名不副實 → 改為 `pvp-stl-start-error-not-told`（拿掉 `start_error` 的顯示）；新增 `pvp-stl-start-error-code-lost`（matches 的拒絕碼被蓋成 `allocation_failed`）、`pvp-stl-refused-stays-loading`、`pvp-stl-word-kept-on-loading`、`pvp-stl-unreadable-not-counted`。
- 查證後不成立：純淨 #3「`Starting` 沒有上限」——matches 的 client 有 10 秒逾時（`internal/api/client.go:80`），3 次後一定回 `open`＋`allocation_failed`。
- 不在本批處理（記為後續）：頁面狀態改成 sum type（純淨 #2）；rooms 沒有關閉時等待背景 goroutine 的機制（純淨 #3 的另一半，rooms 本來就沒有 shutdown）；`GatewayErrorText` 的死分支（純淨 #6，動既有判定）；`started` 但沒有自己的 `connect` 時開房頁沒有出口（設計 N1，正常流程不會發生）；房間狀態改 enum、`Judge` 的回傳值、手寫 dirty check、`RunUntil` 與 `FramesUntil` 合併、`FakeGateway` 預設仍是舊的「start 直接 started」、`kReadsGiveUp` 不能注入（純淨 #8、#9）；非房主對 `starting` 的房間 `start` 拿到 200（純淨 #8，只是讀到現況，無害）。
- 修正後的驗證（本機，ninja／ctest／突變執行器各 4 並行、一次一條突變）：Go `go test -count=1 -p 2 ./...`（services）全部 ok；Client 224/224（`client-tests-all.txt`）；相關突變 16 條（本批 11 條＋受影響的既有 5 條）全部 killed（`mutations-review-fixes.txt`、`mutations-go-code-lost-rerun.txt`）。`pvp-stl-start-error-code-lost` 第一次是 wrong_failure：整段 `if` 拿掉後 `refused` 變成未使用，Go 編譯失敗；改成只拿掉 `found.startError = refused.Code` 一行後 killed，測試判定不動。

## Linux 完整重跑（`stl-full`）

- plan：`container_run.py plan --head 8a8fb20c9 --base-ref origin/gyo2 --scope changed-files`，base `8158d14d5`；281 條（object_fps_pvp 279、performance_overlay 2）。
- 開跑前：L1 run 49800232808（`8a8fb20c9`）三平台 success；主機排序由主會話統一（#505 之後），等到沒有別的 seed、合計 12＋4 ≤16 才開。`start --seed-jobs 4 --seed-cpus 4 --seed-memory 8 --segments 2 --segment-cpus 2 --segment-memory 4`：seed 14:39Z～15:24Z，兩段接著跑。
- `collect`：**VALID；281 條，killed 280、survived 1、wrong_failure 0、stale 0**。
- 存活 `pvp-room-connect-problem-hidden`（started 但接續先讀不懂時，不清掉玩家自己的字）：本批造成的覆蓋缺口。殺它的測試〈a started room whose connect cannot be read…〉是房主在全員準備後按開始；本批之後這一按先進 loading 頁、在那裡已清掉 `said`，所以被突變的那行在這條測試裡變成等價。那行本身仍到得了：非房主按了開始（「開始できるのは部屋主だけです」），而房主的開始剛好夾在兩次讀之間，下一次讀直接是 started、接續先又讀不懂。既有測試不動，新增〈a member who pressed start, then read the room started with a connect it cannot read…〉（`[pvp-room-member-connect-unreadable]`），突變的 cases／expect 指過去；本機 1/1 killed（`mutations-connect-problem-rerun.txt`）；Client 225/225（`client-tests-all-2.txt`）。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-start-to-loading/linux-rerun/stl-full/`（`summary.txt`、各段 `out/`）。容器與 volume 已 `clean`。
