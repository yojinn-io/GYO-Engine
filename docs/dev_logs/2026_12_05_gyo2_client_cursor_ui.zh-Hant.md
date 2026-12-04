# 2026-12-05 Client 的游標與 UI：確認框鎖住游標、全螢幕被拒的視窗（`v8-arch-gyo2-ui-input-set`）

Owner：「任務卡」Client 游標與 UI（主會話 2026-12-05 開）。分支 `claude/gyo2-client-cursor-ui`（開向 `gyo2`，draft）。作者 Opus 5.5／high。

## 前提

1. 使用者 12-05 試玩回報兩個問題。原話：「1）我按esc鍵的時候，鼠標沒有被釋放。2）……我改變了窗口的size，然後鼠標就沒有辦法選中按鈕了。」
2. 缺陷 1 後來更正。原話：「不是ESC的彈出框，而是ESC選擇退出之後，彈出的第二個確認提示框，那個框鼠標沒有被釋放。」
3. 缺陷 2 的原因，使用者的說明：兩個 Client 都是全螢幕，macOS 只讓一個進全螢幕，另一個變成視窗。
4. 缺陷 1 的修法選 A（主會話判，HANDOFF `v8-arch-gyo2-ui-input-set`）：`world_ui` 加一個公開 set；`kUiSet` 不變。

## 缺陷 1：在 pause 用滑鼠點「この対戦を離れる」，確認框出來時游標被遊戲鎖住

- 原因：`ReadControls` 把這一下按下也當成遊戲的點擊（`frame.click`），`Controls` 拿回了游標。進入 Leaving 頁之後，點擊都算畫面的（`loading`），所以游標一直鎖著。log：`build/evidence/gyo2-pvp-game-flow/20261205-041412/client-a.log` 第 146-153、163-170 行。
- 重現：`client: resume: the pause's leave clicked with the mouse: ...`（`ClientTests.cpp`）。用滑鼠點 pause 的 evacuate 中心之後，修正前是 captured=true、grab=Locked，Test 失敗。
- 修正：同一幀 UI 送出了 `UiAction`（按鈕用掉了這一下按下），這一下就不算遊戲的點擊。`ReadControls` 要排在 UI 處理輸入之後才知道這件事。
  - 但 `kUiSet` 也含 `PostUpdate` 的 `ComposeUi`，`PreUpdate` 的 System 寫 `after kUiSet` 會被 kernel 拒絕（D-E5）。
  - 所以 `world_ui` 加了公開 set `kFocusSet`（`"UiFocus"`），只放 `MapUiInput` 和 `UpdateUi`。`ReadControls` 排在它之後。
- Bevy：
  - `UiSystems::Focus` 是 `PreUpdate` 裡獨立的 set（`bevy_ui/src/lib.rs:91-95`），版面類的 set 在 `PostUpdate`（`:96-117`）。名字照它取。
  - 點擊歸誰：`Pickable::should_block_lower`（`bevy_picking/src/lib.rs:205-220`）與 `build_hover_map`（`hover.rs:265-292`），上層 UI 擋住下層，這一下按下只給 UI。
  - GYO 沒有 picking 層，「UI 用掉了這一下」由 UI 送出的 `UiAction` 表示。
- 在 pause 的按鈕以外點畫面，照舊拿回游標並回到遊戲（`PlayOnCapture` 的說明）。按「続ける」改成下一幀由 `pvp.resume` 拿回游標（原本是按下的同一幀）。
- 排序的測試：`ui_world: a System of the input stage after kFocusSet reads the frame's actions in the frame they are sent`。
- 文件：`ui.zh-Hant.md` 第 4.6 節。`games/object_fps_pvp` 的 client 程式庫加 `GYO::WorldUi`（只用到 `kFocusSet` 這個名字）。

## 缺陷 2：兩個 Client 都以全螢幕啟動，被拒的那個視窗

- 實機驗證，使用者同意：「可以，讓它自己開兩個 Client」。用我的 profile（akprobe、akprobe2），開約 15 秒，不點任何東西。
  - log：主 checkout `build/evidence/gyo2-client-cursor-ui/two-clients-20261205-043020/`。
  - akprobe：拿到焦點後進入全螢幕（0x217）。
  - akprobe2：從頭到尾 SDL 的旗標都不是全螢幕，也沒有收到 ENTER／LEAVE_FULLSCREEN。adapter 的 `fullscreenPending` 一直是 1，`SetSize 960x540` 一直被暫存（`PROBE SetSize 960x540 pending 1 fullscreen 0`、`Flush held 1 pending 1`）。
- SDL 3.4 的 Cocoa 實作：
  - 進入全螢幕失敗時，`windowDidFailToEnterFullScreen` 只清待處理的操作，不送事件（`SDL_cocoawindow.m:1431-1434`）。
  - 如果 macOS 先呼叫 `windowDidExitFullScreen`，SDL 會送 LEAVE_FULLSCREEN（`:1503-1525`）。這次的 log 不是這種情況。
- 修正（adapter）：拿掉自己記的 `fullscreenPending`。是不是全螢幕只問 SDL 的旗標。
  - SDL 對全螢幕中的 `SDL_SetWindowSize` 不起作用（`SDL_video.h:1816-1819`），所以只在 SDL 說是全螢幕時才暫存大小。
  - 全螢幕還在進行中時，大小交給 SDL，由 SDL 自己記成 pending size，離開全螢幕時套用（`Cocoa_SetWindowSize` `:2644-2647`、`windowDidExitFullScreen` `:1570-1590`）。
  - 這和 Bevy 的方向一致：不留自己的待處理狀態，模式先比對 winit 的實際狀態，大小以 OS 的 Resized 為準（`bevy_winit/src/system.rs:362-365`、`:392-404`）。
- 重現：`sdl_window: a window made fullscreen that the OS kept Windowed, with no fullscreen event, takes a size at once`。dummy driver 會立刻進入全螢幕，所以測試在第一次 pump 之前讓 SDL 離開全螢幕，並丟掉 ENTER／LEAVE 事件。修正前 Test 失敗。
- **未解決**：修正後再開一次兩個 Client（`two-clients-fixed-20261205-043251/`），akprobe2 仍停在 3584×2240。
  - 推論（未確認）：SDL 的 `inFullscreenTransition` 在 `setFullscreenSpace`（`:939`）設成 YES 之後，沒有任何通知把它設回 NO。這樣 SDL 自己也把大小留成 pending，永遠不會套用。
  - 要在 SDL 之外處理（例如 macOS 不用 Spaces 的全螢幕），屬於行為的選擇，已轉主會話。
  - 這次跑的時候，akprobe 的視窗收到了不是我送的點擊（設定 → 返回 → 單人 → 開始），應該是使用者在操作。

## 突變

- 改：`sw-size-not-held`（find 跟著拿掉 `fullscreenPending`）。
- 新：`ui-focus-set-missing`（`ui_mutations.json`）、`pvp-ui-click-taken`（`games/object_fps_pvp/docs/mutations.json`）。
- 本機結果：4/4 killed（`sw-size-not-held`、`sw-held-size-dropped`、`ui-focus-set-missing`、`pvp-ui-click-taken`）。
- `ui-focus-set-missing` 一開始存活：kernel 對沒有排序約束、又互相衝突的兩個 System，照註冊順序決定先後（`Scheduler.cpp` 開頭說明的第 4、5 點）。world_ui 比測試的 System 先註冊，所以 `UpdateUi` 就算不在 set 裡，也照樣跑在前面。改成把讀的 System 放進一個在 world_ui 之前建置的測試用 Module（`test_focus_reader`），這樣只有 set 能把它排到 `UpdateUi` 之後。
- 測試：`gyo_ui_tests` 40/40、`gyo_sdl_window_tests` 37/37、`gyo_object_fps_pvp_client_tests` 140/140（本機 macOS）。
