<!-- batch: 2026_12_09_gyo2_animation_pvp_fades -->
# 2026-12-09 動畫 Profile 線 M5（之二）：開淡入、重生重設淡出狀態（`v8-arch-gyo2-animation-profile` M5 `pvp-anim-fades`）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。實作 Opus 5.5／high。

宣告第 10 節 P1＝A：M3 出貨的淡入全部是 0，證明遷移不改行為；M5 用獨立的 commit 開淡入。這是那個 commit，是**有意的行為改變**。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1 第 8 節（開淡入不改基準、A/B 只看過渡的時間窗）、第 9 節場景 4、第 10 節 P1、第 11 節的 should-4（重生要不要重設淡出狀態，M5 開淡入時決定；Client 的淡出狀態接線測試在開淡入前補）。
2. 刪舊碼的 commit `71e7d2f06`（M5 之一，dev_log `2026_12_09_gyo2_animation_pvp_cleanup`）。

## 做了什麼

1. `characters/player/animation_profile.json` 的層加 `fade_seconds`：`base`、`gait`、`aim` 0.15 s，`action` 0.08 s（宣告 P1 的「動作層 0.08 s、蹲站 0.15 s 這一類值」）；`lowered` 不加（它的權重是連續的參數，不切換規則）。之後請使用者在場看畫面再調，只改資料。
2. 重生重設淡出狀態（should-4，下面「決定」）：`sim::Locomotion` 記下最後看到的生命（或死亡）的開始時刻 `life`（`AnimationInput::lifeSeconds`），活著而且開始時刻和上次不同時 `respawned` 為真；`character::ResolveBody` 在 `respawned` 時重做淡出狀態（`Animation::MakeFades`），和第一次一樣。Match 與 Client 都經 `ResolveBody`，兩端同一個規則。
3. 補測試（宣告第 11 節要求的 Client 接線測試＋A/B）：
   - `[pvp-client-fades-kept]`：Client 每幀帶著對手的淡出狀態，對手蹲下時頭在站與蹲之間的幀數 ≥ 3。量到：頭降 0.498 m，中間 9 幀。
   - Match 每步帶著淡出狀態，M3 已由 `world/InventoryTests.cpp` 的 `[pvp-profile-match-fades]`（突變 `pvp-profile-match-fades-reset`）守，不另加。
   - `[pvp-profile-fade-window]`／`[pvp-profile-respawn-afresh]`：出貨的 Profile 對「同一個切換、淡入 0」比命中形狀，只在切換後 0.15 s＋一步的窗內不同，窗外完全相同；重生在窗內也完全相同（下面 A/B）。

## 決定：重生重設淡出狀態（M3 審查 should-4）

宣告第 11 節原本的推測是「照 Bevy，重生的姿勢會從死亡姿勢淡入」。查過三家之後改成重設：

| 引擎 | 重生時動畫的淡出狀態 | 出處 |
|---|---|---|
| Bevy | 淡出狀態是實體上的元件 `AnimationTransitions`（`crates/bevy_animation/src/transition.rs:33`），只由 `play` 推入（`:78-101`）。實體生成時建新的（`examples/animation/animated_mesh_control.rs:149`）；重生通常是新實體，元件跟著新建，Engine 不替作者決定 | 本機原始碼 `~/Code/GitHome/bevy` |
| Unreal | 重生是新的 Pawn，新的 Mesh 元件建新的 AnimInstance，前一條命的混合狀態不帶過來 | 官方文件；本機沒有原始碼，未以源碼確認 |
| Unity | 重用同一個物件時，作者呼叫 `Animator.Rebind()`（或 `Play` 指定狀態並 `Update(0)`）讓 Animator 回到初始狀態 | 官方文件；本機沒有原始碼，未以源碼確認 |

三家都讓新的一條命從頭開始：狀態跟著實體走，新實體就是新狀態。GYO 的 Match 重生時沿用同一個實體（`PlayerMotion` 留著），所以要在遊戲端明說「新的生命＝新的淡出狀態」。不重設的後果：重生後約 0.15 s，命中形狀還留著一部分死亡姿勢（D6：Match 用淡入中的姿勢判命中），站在出生點的新角色，命中形狀有一部分還是倒下的姿勢。量到不重設時重生窗內的差 1.92 m（修正前的失敗輸出），重設後 0。

Engine 不動：淡出狀態本來就由作者持有（`LayerFades`），重設是作者呼叫 `MakeFades`，機制已有。「什麼算新的生命」是遊戲的規則，放在遊戲的 `sim::Advance`。

`life` 不論生死都記：第一版只在活著時記，測試從死亡開始掃時第一次活過來 `life` 是空的，沒有重設（`[pvp-profile-respawn-afresh]` 抓到，1.92 m）。改成生死都記後，「死亡→活著」與「漏看了死亡、直接換了一條命」（Client 跳過快照時）都算重生。

## A/B（宣告第 8 節：只看過渡的時間窗）

出貨的 Profile 和同一份 Profile 淡入全 0，同一串輸入每 1/240 s 擺一次姿勢（9.9～10.4 s，切換在 10 s，淡出狀態逐步帶著），比命中形狀端點的最大距離。窗＝切換後 0.15 s＋一步。

| 切換 | 窗內最大差 | 窗外最大差 |
|---|---|---|
| 站→蹲 | 0.517 m | 0 |
| 換彈出現 | 0.0096 m | 0 |
| 拳頭→釘槍 | 0.167 m | 0 |
| 死亡 | 0.080 m | 0 |
| 重生 | 0 | 0 |

窗外逐位元相同：淡入只改過渡期間，不改任何穩定的姿勢。基準（每筆單一時刻、從新的淡出狀態開始）照過，沒有重產（宣告第 8 節）。

## 改判定（宣告第 8 節）

| 既有判定 | 改成 | 守的性質與誰接著守 |
|---|---|---|
| `client/ClientTests.cpp` 的 `[tp-client-set]`「不是自己的組」：反事實「對手如果沒拿武器」的頭，用 `ShapesOf`（複製 Match 的淡出狀態，把持有換成 0） | 用新的 `ShapesHeldAlong`（`world/WorldTestSupport.hpp`）：從新的淡出狀態擺「一直都沒拿武器」的姿勢 | 守的：Client 用對手的組擺姿勢，不是自己的。原因：開淡入後，複製 Match 的淡出狀態再換持有，等於在同一刻開始一個淡入，新規則的權重是 0，結果和實際的姿勢相同（量到 1.19e-7 m，判定要 > 0.005 m），反事實失去意義。「一直拿著另一種東西」本來就該從新的狀態開始；淡入 0 時兩種寫法逐位元相同，所以這不是放寬。修正後照過 |

## 驗證（本機 Intel Mac x86_64）

證據在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M5/`。

- `gyo_object_fps_pvp_world_tests` 262 passed（1 skipped：寫基準的測試案）；`gyo_object_fps_pvp_logic_tests` 119 passed；`gyo_object_fps_pvp_client_tests` 204 passed；`gyo_animation_model_tests` 23 passed。
- M3 的遊戲端場景 4（測試用的 Profile 變體）照過：有淡入時最差比值 0.84～0.99987，負控制 30.8～36.0。
- `ctest -L 'cpu|shader'`：300/300 passed（`ctest-cpu-fades.log`）。
- M4 的 L1（run 48173082653）：被新的 push 取代、取消（linux-x64 取消前已 success，M3 的 `-Wdangling-reference` 修好了）；這個 commit 的 L1（run 48180811658）也被 review-2 的 push 取代、取消，M4、M5 由 review-2 commit 的 L1 一起確認。

## 突變（D184）

- 新 5 條：`pvp-profile-respawn-kept-fades`（`ResolveBody` 不看 `respawned`）、`pvp-anim-respawn-never`（`respawned` 恆為假）、`pvp-anim-respawn-life-alive-only`（上面第一版的錯）、`pvp-client-fades-dropped`（Client 每幀從新的狀態）、`pvp-profile-base-no-fade`（資料：base 不淡入）。目錄共 978 條。
- 修改 1 條的 find：`pvp-profile-aim-mask-dropped`（`aim` 層那一行加了 `fade_seconds`，find 對不上）。
- 新的 5 條：5 killed（`mutations-fades.log`；那一輪還有第 6 條 `pvp-match-fades-dropped`，也 killed，之後發現和 M3 的 `pvp-profile-match-fades-reset` 重複，連同 `WorldTests` 的重複測試一起拿掉）。
- 相關的既有 6 條（find 在改動範圍：`aim`、`lowered` 層，`Advance` 記住輸入的那一段；殺它的測試改過：`[tp-client-set]` 的兩條、Match 淡出狀態的那條）：6 killed（`mutations-fades-related.log`）。

## 時間

宣告第 6.3 節 M5 估 4 小時（含開淡入）。M5 從 M4 提交（07:10）開始；這一個 commit 提交前 07:51（`date`），在估時內。
