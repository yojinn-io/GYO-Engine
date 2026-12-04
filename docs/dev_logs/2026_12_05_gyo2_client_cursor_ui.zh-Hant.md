# 2026-12-05 Client 的游標與 UI：確認框鎖住游標（`v8-arch-gyo2-ui-input-set`）；全螢幕被拒的視窗只調查

Owner：「任務卡」Client 游標與 UI（主會話 2026-12-05 開）。分支 `claude/gyo2-client-cursor-ui`（開向 `gyo2`，draft）。作者 Opus 5.5／high。

## 前提

1. 使用者 12-05 試玩回報兩個問題。原話：「1）我按esc鍵的時候，鼠標沒有被釋放。2）……我改變了窗口的size，然後鼠標就沒有辦法選中按鈕了。」
2. 缺陷 1 後來更正。原話：「不是ESC的彈出框，而是ESC選擇退出之後，彈出的第二個確認提示框，那個框鼠標沒有被釋放。」
3. 缺陷 2 的原因，使用者的說明：兩個 Client 都是全螢幕，macOS 只讓一個進全螢幕，另一個變成視窗。
4. 缺陷 1 的修法選 A（主會話判，HANDOFF `v8-arch-gyo2-ui-input-set`）：`world_ui` 加一個公開 set；`kUiSet` 不變。

## 缺陷 1：在 pause 用滑鼠點「この対戦を離れる」，確認框出來時游標被遊戲鎖住

- 原因：`ReadControls` 把這一下按下也當成遊戲的點擊（`frame.click`），`Controls` 拿回了游標。進入 Leaving 頁之後，點擊都算畫面的（`loading`），所以游標一直鎖著。log：`build/evidence/gyo2-pvp-game-flow/20261205-041412/client-a.log` 第 146-153、163-170 行。
- 重現：`client: resume: the pause's leave clicked with the mouse: ...`（`ClientTests.cpp`）。用滑鼠點 pause 的 evacuate 中心之後，修正前是 captured=true、grab=Locked，Test 失敗。
- 修正：遊戲沒拿著游標時，同一幀 UI 送出了 `UiAction`（按鈕用掉了這一下按下），這一下就不算遊戲的點擊。`ReadControls` 要排在 UI 處理輸入之後才知道這件事。
  - 但 `kUiSet` 也含 `PostUpdate` 的 `ComposeUi`，`PreUpdate` 的 System 寫 `after kUiSet` 會被 kernel 拒絕（D-E5）。
  - 所以 `world_ui` 加了公開 set `kUiInputSet`（`"UiInputSystems"`），只放 `MapUiInput` 和 `UpdateUi`。`ReadControls` 排在它之後。
  - 名字：Bevy 叫 `UiSystems::Focus`。GYO 的「焦點」已經指焦點元素（`focusedElement`）和視窗的焦點（`ReadControls` 的 `frame.focused`），所以不用這個名字（純粹 Code Review 指出）。
  - 判準的限度（兩份審查都指出）：GYO 沒有 picking，用「送出了動作」代替 Bevy 的命中判定。按在不送動作的元素上（文字框、slider 按在目前的值），那一下仍算遊戲的；同一幀鍵盤 Enter 送出的動作，也會吃掉一次滑鼠點擊。現在的 pause 只有兩個按鈕，不會發生。之後如果有文字框或 slider 疊在遊戲上，再讓 world_ui 公開「這一幀的指標按下被哪個元素接住」（等同 Bevy 的 `HoverMap`）。
- Bevy：
  - `UiSystems::Focus` 是 `PreUpdate` 裡獨立的 set（`bevy_ui/src/lib.rs:91-95`），版面類的 set 在 `PostUpdate`（`:96-117`）。名字照它取。
  - 點擊歸誰：`Pickable::should_block_lower`（`bevy_picking/src/lib.rs:205-220`）與 `build_hover_map`（`hover.rs:265-292`），上層 UI 擋住下層，這一下按下只給 UI。
  - GYO 沒有 picking 層，「UI 用掉了這一下」由 UI 送出的 `UiAction` 表示。
- 在 pause 的按鈕以外點畫面，照舊拿回游標並回到遊戲（`PlayOnCapture` 的說明）。
- `pvp.resume`（「続ける」）改由 `ReadControls` 在同一幀讀，拿回游標。原本的 `Resume` System 在 Update 讀同一個 message、寫旗標、下一幀才生效，同一件事有兩條路徑，所以拿掉了 `Resume` 和 `ClientControls::resume`（純粹 Code Review 指出）。
- 排序的測試：`ui_world: a System of the input stage after kFocusSet reads the frame's actions in the frame they are sent`。
- 文件：`ui.zh-Hant.md` 第 4.6 節。`games/object_fps_pvp` 的 client 程式庫加 `GYO::WorldUi`（只用到 `kUiInputSet` 這個名字）。
- master 的做法：relative mode 每幀由狀態推導（`InWorld && inputCaptured && windowFocused`，`apps/object_fps_pvp/src/Pvp/PvpApplication.cpp:1200`），UI 畫面上永遠不鎖。master 沒有遊戲中的對話框（Esc 直接離開），所以沒有這個缺陷。GYO2 是反過來：游標由 `Controls` 的點擊流程決定，頁面跟著它。

## 缺陷 2：兩個 Client 都以全螢幕啟動，被拒的那個視窗（只調查，不修）

- 使用者 12-05：「同時開2個全屏，不一定要修好，你只需要確認，不是嚴重問題就可以了」「缺陷 2 是mac系統機制問題，不用去關。但是得注意的是鼠標點不到按鈕。我記得master裡面沒有這個情況」。
- 實機（使用者同意「可以，讓它自己開兩個 Client」；profile akprobe、akprobe2，約 15 秒；log 在主 checkout `build/evidence/gyo2-client-cursor-ui/two-clients-20261205-043020/`）：
  - akprobe 拿到焦點後進入全螢幕。
  - akprobe2 從頭到尾 SDL 的旗標都不是全螢幕，也沒收到 ENTER／LEAVE_FULLSCREEN。adapter 的 `fullscreenPending` 一直是 1，`ResizeWindow`（960×540）一直被暫存。
- 根本原因（讀 SDL 3.4 原始碼，設計審查補正）：
  - 旗標從來沒有變成全螢幕。`SDL_windowevents.c:211-214` 遇到 LEAVE 時，旗標不是全螢幕就不送事件，所以 adapter 在 LEAVE 時清掉 `fullscreenPending` 的那段，在任何順序下都不會觸發。
  - SDL 自己的 Cocoa 狀態也卡住：`inFullscreenTransition` 只在 `SDL_cocoawindow.m:1440`、`:1507` 設回 NO，`windowDidFailToEnterFullScreen`（`:1431-1434`）不重設它。卡住之後，`Cocoa_SetWindowSize` 永遠只記 pending（`:2643-2646`），`setFullscreenSpace:NO` 也只是排進待處理（`:929-937`）。
- 試過拿掉 `fullscreenPending`（只看 SDL 的旗標），實機上視窗仍然沒變小（`two-clients-fixed-20261205-043251/`）。設計審查也指出這會造成回歸：`windowDidEnterFullScreen` 把 `pending_size` 清掉（`:1458-1459`），正常進入全螢幕的過程中送出的大小會被丟掉（X11 `SDL_x11window.c:1290-1303`、Wayland `SDL_waylandwindow.c:2904-2923` 相同）。所以撤回，`WindowBackend.cpp` 不改。
- 嚴重度：只發生在同一台 Mac 同時開兩個以全螢幕啟動的 Client（開發測試的情況）。實際遊玩是一台機器一個 Client。被拒的視窗停在視窗模式、螢幕大小。
- 點不到按鈕：
  - 只出現在 03:24 那次的 b。b 按了三次「適用」，都沒有任何全螢幕／視窗的變化（卡住的狀態），之後在 x≈1390 一路往下點都沒點中（`build/evidence/gyo2-pvp-game-flow/20261205-032436/client-b.log`）。同一段時間也有點中的（1069,464 的 window_mode、1133,314 的 resolution）。
  - 單一 Client（040956、041412），以及兩個 Client 但沒卡住的那次（041228），命中都正確。
  - 使用者：「master確實沒有設定，但是master的畫面是可以隨意縮放的」。master 沒有全螢幕，SDL 不會卡在轉換中；每次縮放都有 RESIZED，命中和畫面都跟著它。
  - 推論（讀碼，實機未確認）：
    - macOS 開始進入全螢幕時，SDL 的 `windowWillEnterFullScreen` 把視窗樣式加上 `NSWindowStyleMaskResizable`（`SDL_cocoawindow.m:1408-1413`）。進入失敗、SDL 卡在轉換中，這個樣式也留著。所以 `resizable=false` 的 Client 這時也能被拖動改大小（使用者說「退出全屏後，就可以被拖動」）。
    - 卡在轉換中時，`windowDidResize` 直接 return（`:1228-1231`），不送 RESIZED。`WindowState` 和用它算的 UI 命中版面都停在舊的大小。
    - 但畫面（Metal 的 drawable）跟著實際的視窗大小變，所以畫出來的位置和命中用的版面對不上。
  - 對得上 03:24 的 b：三次「適用」都沒生效（卡住），之後在 x≈1390 一路點不中。
  - 要確認得再做一次有人操作的重現：兩個 Client，在卡住的那個拖動改大小後點按鈕，同時記錄 `WindowState` 的大小和 swapchain 的大小。
  - 這只發生在 SDL 卡住的狀態。不過底下有一個機制層的問題：畫面大小（swapchain）和 UI／相機的大小（`WindowState`）各自有來源，兩者不一致時沒有任何東西把它們對齊。
- 這次跑的時候，akprobe 的視窗收到了不是我送的點擊（設定 → 返回 → 單人 → 開始），應該是使用者在操作。

## 突變

- 新：`ui-focus-set-missing`（`ui_mutations.json`）、`pvp-ui-click-taken`（`games/object_fps_pvp/docs/mutations.json`）。
- `ui-focus-set-missing` 一開始存活：kernel 對沒有排序約束、又互相衝突的兩個 System，照註冊順序決定先後（`Scheduler.cpp` 開頭說明的第 4、5 點）。world_ui 比測試的 System 先註冊，所以 `UpdateUi` 就算不在 set 裡，也照樣跑在前面。改成把讀的 System 放進一個在 world_ui 之前建置的測試用 Module（`test_focus_reader`，只掛在這一個測試），這樣只有 set 能把它排到 `UpdateUi` 之後。
