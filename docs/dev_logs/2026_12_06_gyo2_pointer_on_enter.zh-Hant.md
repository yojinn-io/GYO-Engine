<!-- batch: 2026_12_06_gyo2_pointer_on_enter -->
# 2026-12-06 進場時遊戲自動拿指標（`v8-product-pointer-on-enter`）

Owner：「任務卡」Client 指標（GYO2 主會話 2026-12-06 開）。分支 `claude/gyo2-pointer-on-enter-fd0e16`（從 gyo2 `b5241c5a0` 開，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. 使用者試玩：「開場進去，鼠標竟然是釋放的。需要點擊畫面才能恢復」，HUD 顯示「クリックで操作開始（Tab／Esc で解除）」。決定（HANDOFF `v8-arch-gyo2-pointer-on-enter`）：(1) loading 的框消失的那一幀自動拿指標，走「続ける」的同一條路，改掉遊戲流程宣告 3.3／3.7 的「第一下點擊拿指標」；(2) 拿掉那段 status 提示；(3) 不動 Tab（留給 I4-ui）；(4) 框消失，指標就回到遊戲（開場、続ける、背包一致）；(5) 不放進演示包。
2. 小宣告（範圍、Test、停止條件、兩個 Client 時沒焦點的視窗採 A）2026-12-06 使用者核准（主會話轉述「核准」）。宣告原文在 side-session 共享筆記 `gyo2-pointer-on-enter-declaration.zh-Hant.md`。
3. 原因（讀程式）：拿指標的只有點擊、Tab、`take`（「続ける」與商人／倉庫回遊戲設的 `ClientControls::resume`）；loading → Playing（`ShowLoading`）不設它。

## 再現

先寫 Test、不改程式跑（證據：主 checkout `build/evidence/pointer-on-enter/before-client.txt`，git 不追蹤）：

- `client: the game takes the pointer as the loading screen goes, without a click: no shot, no pause`：`[pvp-enter-takes]` 失敗（框消失後不是 captured）。
- `client: a window without the focus when the loading screen goes takes the pointer when it gets the focus; no shot, no pause`：`[pvp-enter-no-hint]`（等焦點時 HUD 有提示）與 `[pvp-enter-focus-takes]` 失敗。

原型（只改程式、測試不動，已還原；`prototype-client.txt`）：`client:*` 183 個裡 5 個失敗，全部是「拿指標的那一下點擊」變成第一發，或 status 提示消失。

## 做了什麼

- **進 `Playing` 就是遊戲要拿指標**：`GamePage` 的 Enter(Playing) 加 `EnterPlaying`，呼叫 `present::Controls::RequestPointer()`。開場、「続ける」、商人與倉庫回遊戲都經它；`BackToGame` 拿掉，各處只請求 `Playing`（`TalkActions`、`ShopActions`、`StashActions` 因此只讀 `ClientControls`）。
- **要求放在 `Controls`**（審查後的第 2 個 commit）：`RequestPointer`／`CancelPointerRequest`；`Apply` 在第一個有焦點、沒有框的幀拿（那一幀的點擊不是射擊，按著的扳機也不算），焦點與框的條件只由 `Apply` 既有的第一個分支決定。Esc 取消要求；指標一拿到要求就消滅。`ControlsFrame::take` 與 `ClientControls::resume` 拿掉。
- **暫停取消還沒拿的要求**：`PauseOnRelease` 要求暫停時呼叫 `CancelPointerRequest`。沒有這一步時，進場那一幀按 Esc（或失去焦點），下一幀暫停的框還沒出來就被拿走指標，`PlayOnCapture` 與 `PauseOnRelease` 讓 Paused 與 Playing 每兩幀互換（兩個審查獨立指出，`pvp-enter-pause-keeps-request` 突變重現）。
- **HUD**：拿掉「クリックで操作開始（Tab／Esc で解除）」與只有它讀的 `ClientControls::uiHasPointer`。`ClientStatus` 加 `hudStatus`（HUD 的 status 行），測試直接判它是空的。
- **沒有焦點的視窗（採 A）**：要求一直等到有焦點的那一幀。讓視窗到前面的那一下點擊，SDL 預設不交給程式：Windows 是 `WIN_UpdateFocus` 記 `focus_click_pending`、`WIN_CheckWParamMouseButton` 丟掉那一下（`_deps/sdl3-src/src/video/windows/SDL_windowsevents.c:236-257、324-355`，`SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH` 預設 false，本 repo 不設）；macOS 是 Cocoa 的 `acceptsFirstMouse` 回 NO（dev_log `2026_11_26_gyo2_pvp_room_ready_lag` 第 5 點，讀源碼的推論、未實機確認）。所以只要讓視窗到前面就拿到，不必點第二下，也不會變成射擊。
- 文件：遊戲流程宣告修訂 6 的「第一下點擊拿指標」劃線，加修訂 17。

## 和 Bevy 的差異

- **焦點**：Bevy 的 free camera 只在 `cursor_grab_change` 那一幀處理 grab，沒有焦點的視窗直接跳過（`crates/bevy_camera_controller/src/free_camera.rs:381-387`），等於丟掉要求（宣告的 B）。這裡採 A（等焦點），理由是上面 SDL 吞掉換焦點的那一下點擊：B 要點兩下，而提示已拿掉。小宣告寫的「free camera 每幀依是否啟用給或收」不準確：每幀做的只有停用時放開（`:291-300`）。
- **進場自動拿指標**：Bevy 的 `examples/input/mouse_grab.rs` 與 free camera 都是點擊才拿，沒有進場自動拿的先例；依據是使用者的決定。
- **OnEnter**：Bevy 的 OnEnter 預設不跑同值轉換（`bevy_state/src/state/transitions.rs`）；本 repo 的 `StateMachineRequest::Request` 對目前的值也會跑 Exit／Enter（`StateMachine.hpp:93-94`）。現在沒有人在 `Playing` 裡再請求 `Playing`；之後若有，會再次要求指標（已拿到時要求立刻消滅，沒有作用）。

## 測試

本機（Intel Mac，`test` preset；證據 `build/evidence/pointer-on-enter/`）：

- `client:*` 186／186 通過（`after2-client.txt`），`gyo_object_fps_pvp_logic_tests` 全部通過（`after2-logic.txt`）。
- 新增 TEST_CASE：上面兩個，以及 `client: Esc or the focus lost in the frame the game is entered: the pause, and it stays; the pointer the player's`（`[pvp-enter-pause-stays]`）；單元層 `PvP controls: a request for the pointer is taken by the first frame with the focus and no dialog, …`（`[controls-take]`、`[controls-take-focus]`）與 `PvP controls: a request for the pointer ends with Escape, with its cancel, or once the pointer is taken`（`[controls-take-escape]`、`[controls-take-cancel]`、`[controls-take-spent]`）。
- `Setup::Shown()` 與 `PlaySolo()` 等到遊戲拿到指標（`REQUIRE`）；`Capture()` 與各處的 `REQUIRE(captured)` 拿掉。
- network 標籤（本機才跑）沒有跑：wire 與 Match 不變。
- 三平台 L1：見下面「L1」一節。

## 改判定的檢證

| 判定（所在 TEST_CASE） | 守的性質 | 放寬的面 | 收緊的面 | 放寬的性質由哪個判定繼續守 | 證據 |
|---|---|---|---|---|---|
| `CHECK_FALSE(captured)` → `CHECK(captured)`（`the loading screen covers the game …`，結尾） | 進場不暫停 | 「進場不拿指標」不再成立（使用者要改掉的） | 進場拿到指標 | 「不暫停」：同一處 `[pvp-play-not-paused]`；新 TEST_CASE 的 `[pvp-enter-no-pause]` | `ClientTests.cpp` |
| `CHECK_FALSE(status.captured)` 拿掉（`it connects, …`，開頭，loading 結束後） | 同上 | 同上 | 同上 | 同上 | 同上 |
| `TextPictures >= 3` → `>= 2`（`it connects, …`） | HUD 畫出文字 | 第 3 個是被決定 2 拿掉的提示 | — | 提示不在：`[pvp-enter-no-hint]`（`hudStatus` 為空）；HP、彈藥仍 `>= 2` | 同上 |
| 拿掉「拿指標的那一下點擊」：`it connects`、`a click in a frame that runs no step`、`E reaches the Match`、J5、`with the Sim World lent`、`holding Space`、`a shot kicks`、門、地上物品、`no sound settings`、fists、單人、`resume: the pause's leave clicked`、`the key 2 changes`；`Capture()` 改成等待後拿掉 | 點擊拿指標不是射擊；之後的點擊是射擊 | 進場後已是遊戲的指標，那一下會是射擊（只因冷卻或沒有目標才沒影響判定，原型 5 個失敗） | 改由 `Shown()`／`PlaySolo()` 的 `REQUIRE(captured)` 先確定拿到 | 「拿指標不是射擊」：單元 `the click that takes the pointer is not a shot`、`the trigger held …`、新的 `[controls-take]`（`fire`、`fireHeld` 都是 false）；Client 層 `[pvp-enter-no-shot]`（按著左鍵進場）、`[pvp-enter-focus-takes]` | `ClientTests.cpp`、`ControlsTests.cpp` |
| `PvP controls: take gives the game the pointer …` → `a request for the pointer is taken …`（`ControlsFrame::take` 拿掉） | 要求在框下不拿；拿時游標在哪都可以、不是射擊 | 無（同樣的判定換成新的介面） | 加：沒焦點不拿、按著扳機不算 | — | `ControlsTests.cpp` |

射擊次數、移動、轉向等其他判定的期望值都沒改。

## 突變（D184）

本機（Intel Mac，`run_mutations.py --only`；證據 `build/evidence/pointer-on-enter/mutations.txt`、`mutations-rerun.txt`）。範圍：新的、find 在改動範圍的、殺它的 TEST_CASE 被改到的（含用 `Shown()`／`PlaySolo()` 的，因為這兩個 helper 改了），共 108 個。

- 第一次：104／108 killed。沒殺掉的 4 個：
  - `pvp-take-not-spent`：單元 Test 用 Esc 交還指標，而 Esc 本來就取消要求，分不出來 → 改用 Tab 交還（`[controls-take-spent]`）。
  - `pvp-cursor-not-locked`（wrong_failure）：expect 是改名前的 TEST_CASE 名稱「takes the pointer with a click」→ 改指向 `[pvp-enter-locks]`。
  - `pvp-pause-esc-ignored`、`pvp-pause-focus-ignored`：殺它們的 TEST_CASE 現在在 Esc／失焦前已拿到指標，只剩「指標被交還」那一項就夠（設計審查預測的）→ 改指向新的 `client: Esc or the focus lost in the frame the game is entered …`（`[pvp-enter-pause-stays]`），那一幀只有 Esc／失焦這兩項能要求暫停。
- 修正後重跑這 4 個與相關的 6 個：10／10 killed。
- 新增 8 個：`pvp-enter-take-dropped`、`pvp-enter-take-unfocused`、`pvp-enter-hint-shown`、`pvp-enter-pause-keeps-request`（進場那一幀的暫停不取消要求＝審查指出的來回切換）、`pvp-take-waits-unfocused-logic`、`pvp-take-escape-kept`、`pvp-take-cancel-ignored`、`pvp-take-not-spent`。
- 改 find／指向的 9 個：`pvp-resume-pointer-dropped`、`pvp-resume-under-box`（`!boxShown` 已不存在，改成單元層「框下不拿」）、`mc-shop-escape-kept`、`pvp-page-loading-stays`（find 變得不唯一）、`pvp-pause-not-shown`、`pvp-take-ignored`、`pvp-cursor-not-locked`、`pvp-pause-esc-ignored`、`pvp-pause-focus-ignored`。
- 改到的檔案（`ClientWorld.cpp`、`Controls.cpp`、`Controls.hpp`）的 find 都恰好命中一次；`pvp-lobby-ui-not-drawn` 例外（見後續）。

## 審查

- 設計審查（Opus／high，一般審查者；給差分、HANDOFF 三列、小宣告）與純粹的 Code Review（Fable 5.2／high，`.claude/agents/pure-code-reviewer.md`，只給 git 範圍 `b5241c5a0..be53675f2`）。兩者都在突變測試不會改到的另一個 checkout（detached `be53675f2`）上讀。
- 處置：

| 指摘 | 處置 |
|---|---|
| 設計 blocker 1／純粹 S1：進場那一幀要暫停時 Paused 與 Playing 來回切換 | 修（`PauseOnRelease` 取消要求）＋ Test `[pvp-enter-pause-stays]`＋突變 `pvp-enter-pause-keeps-request` |
| 純粹 S2：等待拿指標的狀態放在 `Controls` 外面，`ReadControls` 複製 `Apply` 的前置條件 | 修（`RequestPointer`／`CancelPointerRequest`，單元 Test） |
| 純粹 S3：`resume` 名不符實、和 `GameOrigin::resume` 撞名 | 欄位拿掉（隨 S2） |
| 純粹 S4：暫停的框沒顯示（文件壞掉）時沒有提示 | 不改：提示拿掉是使用者的決定 2；那個狀態下點擊仍拿指標（`PlayOnCapture`）。轉主會話 |
| 純粹 S5：進場時沒焦點不暫停、進場後失焦才暫停 | 不改：A 是核准的宣告；等焦點期間單人的 Solo World 照跑（本次之前也一樣，沒指標也不暫停）。轉主會話 |
| 純粹 S6／設計 nit 4：測試前置條件兩套寫法 | 修（`Shown()`、`PlaySolo()` 等到拿到指標，`Capture()` 拿掉） |
| 純粹 N1：`pauseAsked` 的 Esc 與失焦兩項只剩過渡幀用 | 保留；新 Test 讓這兩項有判定守著（見突變） |
| 純粹 N2／設計 nit 3：`TextPictures == 2` 當代理 | 修（`ClientStatus::hudStatus`） |
| 純粹 N3：手寫等待迴圈 | 修（`FramesUntil`、`LoadingShown`） |
| 純粹 N4：backend 若晚一幀送出換焦點的點擊會變成射擊 | 宣告已列的風險（Linux 未確認），不改 |
| 設計 should 2：既有突變可能存活 | 重跑；`pvp-resume-under-box` 的條件（`!boxShown`）已不存在，改指向單元層「框下不拿」；結果見突變 |
| 設計 should 5：和 Bevy 的差異要寫明 | 寫在上面「和 Bevy 的差異」 |

## 後續（不在本卡）

- `mutations.json` 的 `pvp-lobby-ui-not-drawn` find 在 gyo2 上就對不上（批次表已記，#445 留下的），本卡沒動。

## L1

- b45b37446：run 47657983537，三平台 success。
- 8e8d93554：run 47667053670，三平台編譯失敗。CI 編的是 PR 和 gyo2 的合併結果；gyo2 合進來的 #451（靶的命中表示）新測試呼叫了本卡刪掉的 `Capture()`（`ClientTests.cpp`，MSVC C3861）。本機只編了自己的分支，所以沒看到。
- 處理：把 origin/gyo2 merge 進本分支（不 rebase），那個測試的 `Capture(setup);` 照其他測試一樣刪掉（`setup.Shown()` 已保證拿到指標）。本機 client 190／190、logic 118／118 通過；gyo2 帶進來的三個突變（`pvp-target-broken-stays-shootable`、`pvp-target-broken-marker-client`、`pvp-target-reset-not-shootable`）3／3 殺掉。
- 697bff409（合併 gyo2 後）：run 47673124076，三平台 success、CI gate success。
