<!-- batch: 2026_12_05_gyo2_client_cursor_ui -->
# 2026-12-05 Client 的游標與 UI：框出現時放開游標（修確認框鎖住游標）；全螢幕被拒的視窗的點擊座標偏移（修）

Owner：「任務卡」Client 游標與 UI（主會話 2026-12-05 開）。分支 `claude/gyo2-client-cursor-ui`（開向 `gyo2`，draft）。作者 Opus 5.5／high。

## 前提

1. 使用者 12-05 試玩回報兩個問題。原話：「1）我按esc鍵的時候，鼠標沒有被釋放。2）……我改變了窗口的size，然後鼠標就沒有辦法選中按鈕了。」
2. 缺陷 1 後來更正。原話：「不是ESC的彈出框，而是ESC選擇退出之後，彈出的第二個確認提示框，那個框鼠標沒有被釋放。」
3. 缺陷 2 的原因，使用者的說明：兩個 Client 都是全螢幕，macOS 只讓一個進全螢幕，另一個變成視窗。
4. 缺陷 1 的修法先選 A（主會話判，HANDOFF `v8-arch-gyo2-ui-input-set`）：`world_ui` 加公開 set `kUiInputSet`，`ReadControls` 排在它之後，同一幀 UI 送出動作的那一下不算遊戲的點擊。實作後使用者改定機制（見缺陷 1），A 拿掉。
5. 使用者 12-05：「對話框出現時強制放開游標，補上這個機制」「注意，不要找那種違反設計的路」「你先看下bevy 是如何實作的」「其實判斷很簡單，只要有框出現，就釋放游標，不用管是哪一頁，背包也是如此，這樣建立的才是機制」。之後同意兩點：拿掉 A；按「続ける」後，框消失的那一幀游標就交回遊戲。

## 缺陷 1：在 pause 用滑鼠點「この対戦を離れる」，確認框出來時游標被遊戲鎖住

- 原因：`ReadControls` 把這一下按下也當成遊戲的點擊（`frame.click`），`Controls` 拿回了游標。進入 Leaving 頁之後，點擊都算畫面的，所以游標一直鎖著。log：`build/evidence/gyo2-pvp-game-flow/20261205-041412/client-a.log` 第 146-153、163-170 行。
- 重現：`client: resume: the pause's leave clicked with the mouse: ...`（`ClientTests.cpp`）。用滑鼠點 pause 的 evacuate 中心之後，修正前是 captured=true、grab=Locked，Test 失敗。
- 機制（取代 A）：遊戲畫面有框，游標就歸框。「框」是這個 World 裡接收輸入、而且已經顯示的 UI 根：loading、pause、離開確認；之後的背包也一樣。
  - `present::ControlsFrame` 加 `uiHasPointer`。`Controls::Apply` 把它和「視窗失去焦點」放在同一個分支：放開游標，這一幀的點擊、Tab、滑鼠移動都不給遊戲（視角不轉、不開槍）。
  - `ReadControls` 每幀從 UI 根算 `uiHasPointer`，不看頁面、不看框是怎麼出現的。原本「Loading／Leaving 頁不接受點擊和 Tab」的頁面判斷拿掉。
    - 根要宣告接收輸入：Engine 的 `UiRoot::acceptsInput`（`engine/modules/ui/include/engine/ui/UiRoot.hpp:46-47`；world_ui 也用它決定要不要把輸入給這個根，`WorldUiModule.cpp:284`）。只顯示的根（像 HUD）設 false，就不拿游標。這和 Bevy 由節點宣告擋不擋下層相同（`Pickable::should_block_lower`，`bevy_picking/src/lib.rs:205-220`）。
    - 根要已經顯示：`UiRootState` 有 `runtime`、沒有 `failure`。文件還在載入或載入失敗時，畫面上沒有框，點擊照舊是遊戲的。資產載入失敗時 world_ui 不寫 `failure`，只是一直沒有 `runtime`（`WorldUiModule.cpp:217-233`），所以要看 `runtime`。
  - pause 也是框：框在的時候點框外、按 Tab 都不回到遊戲（以前會）。回到遊戲靠「続ける」：`Resume`（InState Paused）要求 Playing，並記下 `ClientControls::resume`；框消失後的第一幀，`ReadControls` 用 `ControlsFrame::take` 把游標交回遊戲。`take` 不借用點擊：游標在視窗外也能交回，這一下也不算射擊。
  - `PlayOnCapture`（Paused 時遊戲拿到游標就回 Playing）保留。框有顯示時它不會觸發；pause 的文件沒顯示時（例如載入失敗），點一下就回到遊戲，不會卡在看不見的 pause 裡（設計審查 S1）。
  - HUD 的「クリックで操作開始」只在沒有框、遊戲又沒拿游標時顯示（純粹 Code Review 3）。
  - A 拿掉：點到框的按鈕時框一定在，新規則已經擋下。`world_ui` 的 `kUiInputSet`、它的排序測試與突變、`ui.zh-Hant.md` 第 4.6 節的段落、client 程式庫對 `GYO::WorldUi` 的連結都回到原樣，Engine 沒有變更。
- 對照（看過才定）：
  - Bevy 引擎本身不自動放開游標，只照 `CursorOptions` 套用（`crates/bevy_winit/src/system.rs:590-619`）。free camera 每幀檢查，停用時，若自己的 grab 旗標還在就放開並清掉旗標（`crates/bevy_camera_controller/src/free_camera.rs:291-300`；鎖定只在視窗有焦點時，`:384-393`）；`examples/3d/light_probe_blending.rs:540-546` 切離 free camera 時放開；`examples/input/mouse_grab.rs` 點擊鎖、Esc 放開。
  - Godot：editor 的 3D viewport 不可見時停用 freelook（`editor/scene/3d/node_3d_editor_viewport.cpp:3280-3293`）；游標鎖住時點擊不做 picking（`scene/main/viewport.cpp:793`、`:3670`）。
  - master：relative mode 每幀由狀態推導（`InWorld && inputCaptured && windowFocused`，`apps/object_fps_pvp/src/Pvp/PvpApplication.cpp:1200`）。
  - 共同點：游標由「現在誰在用輸入」每幀推導，不靠事件。GYO 的「誰在用」是「有沒有框」。
- 現況：遊戲畫面只有 `kOverlay` 一個 UI 根（HUD、命中回饋、頭頂名字都不是 UI 根）。
- 待決定（設計審查 S3，交主會話／使用者）：框出現時游標放開，遊戲原本「想要游標」的狀態也一起清掉。框關掉後要拿回游標，得由那個框自己交還，現在只有 pause 的「続ける」會這樣做。背包關掉後要「自動交回」還是「再點一下」，在做背包那批之前決定。master 的做法是把「想要」和「實際」分開，每幀推導（`PvpApplication.cpp:1200`）；Bevy free camera 是放開後清掉旗標，和現在相同。
- 測試：
  - `PvP controls: a screen whose UI takes the input gives the pointer back, and its clicks and Tab do not take it`（`ControlsTests.cpp`）：修正前失敗（captured 仍是 true、視角轉了、開了一槍）。
  - `PvP controls: take gives the game the pointer wherever the cursor is, and is no shot; not under a dialog`。
  - `client: the pause comes when the window loses its focus, or Tab gives the pointer back; its box keeps the pointer until 続ける`（原名 `... or the pointer is given back with Tab`）：行為改了（點框外不再回到遊戲），改成點框外與 Tab 不拿游標、「続ける」拿回游標。
  - 缺陷 1 的重現測試照留，現在由框的規則守住；另外在離開確認框底下點一下框外，檢查游標沒被遊戲拿走（設計審查 N1）。
  - 沒有測試的：`acceptsInput` 為 false 的根（遊戲裡還沒有）、文件載入失敗的 pause（S1 的路徑）、HUD 提示。
- 審查（第二輪的改動之前）：設計審查 Opus／high，純粹 Code Review Fable／high。
  - 採用：上面的 `acceptsInput` 與「已顯示」（純粹 1、設計 S1）、`PlayOnCapture` 保留（S1）、`take`（純粹 2、設計 N2）、HUD 提示（純粹 3）、`ControlsTests` 每個動作各檢查一次（純粹 7a）、測試輔助移進匿名 namespace（純粹 7b）、測試改名（純粹 7d）、離開確認框下的點擊（設計 N1）、Bevy 的描述（設計 N4）。
  - 不採用：
    - `pauseAsked` 分開「玩家放手」與「被框收走」（純粹 4）：`PauseOnRelease` 只在 Playing 跑，結果正確。
    - 合併 `Apply` 的放開分支、欄位改中性名（純粹 5）：只是整理，會連帶改寫多條突變的 find。
    - box／overlay／dialog 的用詞統一（純粹 6）：「框」是使用者的詞；Engine 的詞是 UI 根。
    - 測試座標與幀數上限的硬編碼（純粹 7c）：測試的視窗固定是 1280×720。
    - 同一幀既有 `pvp.resume` 又有 `pvp.evacuate` 時，`resume` 會留下（設計 N3）：一幀兩個動作是否會發生未確認，後果是之後回到遊戲時自動拿游標。
    - 只用鍵盤時出 pause 只剩「続ける」（設計 N5）：照規則，屬 UX 取捨。
  - HANDOFF 的 `v8-arch-gyo2-ui-input-set` 還寫「判 A」（設計 S2）：HANDOFF 由主會話記，轉給主會話。
- `ui.zh-Hant.md` 第 4.6 節不改（A 拿掉後沒有 Engine 的變更）。

## 缺陷 2：兩個 Client 都以全螢幕啟動，被拒的那個視窗（全螢幕不修；點擊座標偏移修，`v8-arch-gyo2-sdl-fullscreen-fail`）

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
  - 推論（讀碼，當時實機未確認；後來的重現見下面「座標偏移」，第 3 點是錯的）：
    - macOS 開始進入全螢幕時，SDL 的 `windowWillEnterFullScreen` 把視窗樣式加上 `NSWindowStyleMaskResizable`（`SDL_cocoawindow.m:1408-1413`）。進入失敗、SDL 卡在轉換中，這個樣式也留著。所以 `resizable=false` 的 Client 這時也能被拖動改大小（使用者說「退出全屏後，就可以被拖動」）。
    - 卡在轉換中時，`windowDidResize` 直接 return（`:1228-1231`），不送 RESIZED。`WindowState` 和用它算的 UI 命中版面都停在舊的大小。
    - 但畫面（Metal 的 drawable）跟著實際的視窗大小變，所以畫出來的位置和命中用的版面對不上。
  - 對得上 03:24 的 b：三次「適用」都沒生效（卡住），之後在 x≈1390 一路點不中。
  - 要確認得再做一次有人操作的重現：兩個 Client，在卡住的那個拖動改大小後點按鈕，同時記錄 `WindowState` 的大小和 swapchain 的大小。
  - ~~這只發生在 SDL 卡住的狀態。不過底下有一個機制層的問題：畫面大小（swapchain）和 UI／相機的大小（`WindowState`）各自有來源，兩者不一致時沒有任何東西把它們對齊。~~（更正：兩者來自同一個事件，見下面「座標偏移」。）
- 座標偏移（修，12-05 下午，分支 `claude/gyo2-sdl-fullscreen-fail`）：
  - 使用者：「缺陷 2 不用管全屏，但是，點不到按鈕，這個得處理吧。」實機重現時更正：「不是點不中按鈕，而是出現座標偏移，我現在點的是一個虛空的按鈕」。
  - 原因（讀 SDL 3.4.0 原始碼，實機的 log 對得上）：
    - Metal 畫面的 `drawableSize`（`SDL_cocoametalview.m:34-50`）和我們的 `WindowState`（`WindowBackend.cpp` 的 `SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED`）都只在 `PIXEL_SIZE_CHANGED` 時更新，兩者一致。
    - Metal view 跟著視窗自動縮放（`autoresizingMask`，`:89`），畫面被拉伸或縮小到視窗實際的大小；游標座標也是實際視窗的。
    - SDL 卡在全螢幕轉換中時，`windowDidResize` 直接 return（`SDL_cocoawindow.m:1227-1230`），不送事件。命中用的版面停在舊的大小，看到的按鈕和命中的位置對不上。
    - 卡住的起點：全螢幕被拒時，3.4.0 的 `windowDidFailToEnterFullScreen` 只清待處理的操作，不清 `inFullscreenTransition`。上游 `1a9801a16`「cocoa: Clear state on failure to enter fullscreen」（2026-07-15，release-3.4.14 起有；用 gh 讀各版原始碼確認，3.4.12 沒有）修了這個，commit 說明：進入失敗時不一定會有離開的事件。
  - 修正：移植上游 `1a9801a16`，成為 GYO 的 SDL 補丁 `plugins/sdl/patches/gyo-cocoa-fullscreen-fail-state.patch`（使用者選「移植成 patch」，不升版到 3.4.22）。configure 的補丁標記檢查加上它（`plugins/sdl/CMakeLists.txt`）。`sdl.zh-Hant.md` 的補丁表加一列。
  - 實機重現（使用者同意「可以，我來拖」；臨時偵測 log 記 `WindowResized`、swapchain 大小、按下時的 `WindowState` 與游標座標，不 commit；log 在主 checkout `build/evidence/gyo2-client-cursor-ui/`）：
    - 修正前（`click-miss-before-20261205-132541/`）：akprobe 進全螢幕，akprobe2 被拒、從頭到尾沒有 fullscreen。使用者拖動 akprobe2，57 次 `WindowResized` 全是 5120×2880（螢幕大小），swapchain 也一直是 5120×2880。在畫面上什麼都沒有的地方（1406,746）按下，命中的是舊版面上的「settings」。
    - 修正後（`click-miss-after-20261205-133059/`）：akprobe2 被拒後立刻收到 5120×2756（扣掉標題列），拖動時大小跟著變（3666×2320、4286×2134 等），swapchain 也跟著變。使用者：「好了，座標對上了」（目測；這次的 log 沒有記到按下）。
    - 修正前的第 1 次（`click-miss-before-20261205-132333/`）兩個都進了全螢幕，沒重現。重現時 `settings.json` 暫時改成 `borderless`（兩個都以全螢幕啟動才會被拒），結束後改回 `windowed`。
  - 沒有自動測試：SDL 的 macOS 全螢幕轉換在 CI 上做不到。補丁有沒有上，由 configure 的標記檢查守（同既有的 IME 補丁）。
  - 沒處理的：被拒的視窗裡，adapter 的 `fullscreenPending` 仍停在 1（SDL 的旗標從來不是全螢幕，不送 LEAVE），之後的「適用」改大小仍被暫存。這和座標無關；要處理得另外決定（上午試過拿掉 `fullscreenPending`，設計審查指出會造成回歸，已撤回）。
- 這次跑的時候，akprobe 的視窗收到了不是我送的點擊（設定 → 返回 → 單人 → 開始），應該是使用者在操作。

## 突變

- 新：
  - `pvp-ui-pointer-kept`：`Controls::Apply` 不看 `uiHasPointer`。
  - `pvp-box-pointer-unset`：`ReadControls` 不設 `uiHasPointer`。
  - `pvp-resume-pointer-dropped`：「続ける」不交回游標。
  - `pvp-resume-under-box`：「続ける」在框還在時就用掉。
  - `pvp-take-ignored`：`take` 不給遊戲游標。
  - 都在 `games/object_fps_pvp/docs/mutations.json`。
- find 改寫：`pvp-focus-loss-kept`、`pvp-holster-uncaptured`（`Apply` 的放開分支多了 `uiHasPointer`）。
- 拿掉：`pvp-ui-click-taken`（A 的判斷已不存在）。A 的 `ui-focus-set-missing` 隨 `ui_mutations.json` 回到原樣。
- 結果：7/7 killed（上面 5 條新的加 2 條改寫的；第二輪改動之後重跑）。
  - `pvp-box-pointer-unset` 在第一輪存活過：測試是點框外、按 Tab 之後才一起檢查。突變下，點擊拿到游標、Tab 又放開，兩下互相抵消。改成每一下之後各檢查一次，就殺死了。
