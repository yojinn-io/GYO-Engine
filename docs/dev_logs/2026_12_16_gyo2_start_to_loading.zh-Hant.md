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
