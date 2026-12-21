<!-- batch: 2026_12_09_gyo2_animation_pvp_profile -->
# 2026-12-09 動畫 Profile 線 M3：遊戲換到 Profile（`v8-arch-gyo2-animation-profile` M3 `pvp-profile`）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1 第 6.1 節 M3、第 7 節（五層的內容）、第 8 節（改判定）。
2. P1 選 A（使用者 2026-12-08）：M3 出貨的 Profile 淡入全為 0，證明遷移不改行為；淡入在 M5 用獨立的 commit 開。
3. 開工前 merge `origin/gyo2`（`83a538f1e`）；`AnimationInputOf`、`PlayerMotion`、判命中的呼叫點意思沒有變。

## 做了什麼

1. 資料：`characters/player/animation_profile.json`（`gyo.animation_profile` v1）與 `bone_masks.json`（`gyo.bone_masks` v1，只有 `UpperBody`＝`spine_01` 子樹）；`character.json` v6 把 `animation_set_asset_id` 換成 `animation_profile_asset_id`、`bone_masks_asset_id`，`animation_binding` 加 `unanimated_nodes`；`asset_catalog.json` 加兩筆。
   - 五層：`base`（必有）、`gait`（權重＝參數 `move`）、`aim`（`UpperBody`，必有）、`lowered`（`UpperBody`，權重＝參數 `lowered`）、`action`（`UpperBody`，additive，必有）。全身的層不寫遮罩（契約：省略＝全身）。
   - 維度 7（`life`、`jump`、`stance`、`hit`、`reloading`、`firing`、開放的 `weapon`）、參數 4、時鐘 7、variant 1（`shot`）。
   - 優先：`base.crouch` 1（勝過武器的 idle）、跳 10（壓 `gait`）、死亡 100（壓 `"*"`，時鐘 `death` clamp）；動作：開槍 10＜換彈 20＜受擊 30。
2. 判斷的規則留在 sim：`ProfileValuesOf(locomotion, input, rules)`（純函式，只依賴 Math）交出每個動作各自的值；哪一個顯示由 Profile 的 priority 決定。`lowered`、`aim`、跳的時間、進度的算法抽成共用的 helper，`ResolveActions` 也改用它們，行為不變（`ComposeBody` 留到 M5，給基準的新舊比較）。
3. character 層：`ProfileSlots`（載入時找一次維度、值、參數、時鐘、variant 的序號；數量要恰好是 7／4／7／1，Profile 多了遊戲不給的項目就拒收）；`BodyPoser`（每次 Resolve＋Evaluate 用的 buffer）；`ResolveBody`（填值後 `Resolve`，淡出狀態是空的時候先 `MakeFades`）；`PoseBody(rig, poser, modelSpace)`（`Evaluate`＋`ModelSpace`）。`kFadesPerLayer = 2`。
4. 武器的 `third_person` 表在載入時轉成 Profile 的片段（`TableRules`，M4 刪）：idle → `base.idle`＋`action.idle`；aim → 一條 1D 混合，表沒給的點用角色的片段（照 `RoleClip` 逐角色退回）；lowered、shoot（variants `shot`）、reload、hit、hit_head。片段的 scope 是 `{weapon: 武器路徑}`、id 前綴 `路徑/`；沒有規則的武器在 `weapon` 維度對到 `none`。
5. `ClipPool::LibraryOf` 呼叫 `CheckCoverage`；`unanimated_nodes` 是 10 個：`Player_LowPoly` 與 9 個臉部節點（`boxing_guard`、`UAL1` 兩個片段庫的未綁節點相同；和命中形狀、遮罩根、掛點的節點沒有交集）。清單由「清空清單載入，看錯誤列出的節點」取得，取得後還原。
6. 淡出狀態：Match 存在 `PlayerMotion.fades`，`AnimatePlayers` 在 `Advance` 之後 `ResolveBody`；`JudgeShots` 用 fades 的**複本** Resolve（判命中不改狀態）；Client 存在 `ClientCharacters.fades`（以玩家為鍵，玩家消失就清掉），`BodyPoser` 共用一個。
7. digest `gyo.object_fps_pvp.character/7`：收 `CanonicalBytes(profile)`、`binding.clips`、`binding.masks`、`slots.weapon.values`；拿掉 `sets` 與 `upperMask`（M5 刪的資料，已不影響姿勢）。
8. 時鐘在動作或相位結束後**不歸 0**（設計審查 must-1，照 Bevy：淡出中的片段保留自己的時間，`bevy_animation/src/lib.rs:576-600`）：開槍、受擊、換彈的進度在同一條命內夾在 1；換彈結束時 `reloadEndTick` 歸 0，所以 `Locomotion` 記住最後一次的換彈起訖；跳拆成 `jump_start`、`jump_air`、`jump_land` 三個時鐘（`Locomotion` 記離地、落地的時刻；正在的相位照舊由 `jumpSince` 算，所以規則選中時的值和舊路徑逐位元相同）；死亡的時鐘從最後一次死亡起算（`Locomotion` 記死亡的時刻，重生後死亡片段停在結尾）。M3 淡入是 0，被選中的規則的值不變（基準比較照過）；M5 開淡入時，淡出中的規則不會跳回第 0 幀。
9. 基準比較：Plan 端的生產端 `PlanSamples`（「上半身遮罩以外」與「上半身」兩區各算有效權重），和檔案的樣本排序後比；`ComposeBody` 端照舊。記憶體裡新舊直接比（縮放沒有存進檔案）。

## 和宣告不同的地方

1. **Q5 沒有放寬**：宣告預定放寬到「實測最大差 ×2」（上限 0.5 mm／0.1°）。實測差在 M0 的平台容許誤差（0.05 mm／0.01°）內，比較照用 M0 的值，判定比預定的緊（宣告第 8 節補一列）。
2. **時鐘 9 個**：宣告第 7 節的 `jump` 一個時鐘拆成三個（上一條第 8 點）。`FindSlots` 對多出遊戲不給的維度、參數、時鐘、variant 拒收，錯誤訊息指出哪一類、幾個（設計審查 should-3，`[pvp-profile-slots]`）。
3. **場景 4 的上限量在 local 姿勢**（宣告第 8、9 節補）：第一版照 model space、用全身最大值，stance 超 4%、weapon 超 21%；改成 M2b 的逐節點經驗式（1.5 倍片段速度＋1.6 倍弧線餘量）後，stance 的比值到 3.7。原因：兩側在 model space 的距離不是節點路徑的上限。蹲下時腳兩端都在地上，中途因為鏈上的 slerp 離地（節點 58：兩側距離 0.065 m，每步卻移 0.011 m）。淡入混合的是 local 的通道（位移 lerp、旋轉 slerp），上限可以直接推：「片段本身的速度＋每步移走的權重×兩側的距離」。角度用 double 的相對四元數與 `atan2` 量：float 的 `acos(dot)` 在 0 附近量化到約 1e-3 rad，第一次量時就是這個雜訊讓比值超過 1。審查後的版本（設計審查 must-2、should-2，檢證者第 2 項）：
   - 第一版的「shot」掃描是同義反覆：單獨跑的 after 側自己也在 10.0 切換，開槍又在窗內結束，`step ≤ own` 恆成立。改成每個實體各自推進 `Locomotion`、兩側在整個窗內都不自己切換（每步斷言選中的規則不變），動作改用跨過整個窗的換彈，「出現」和「消失」分開掃。「消失」這一掃抓得到 must-1：突變 `pvp-profile-reload-not-kept`（不記換彈，淡出的換彈片段跳回第 0 幀）由它殺。
   - 加縮放的通道；上限乘 (1 + 1e-4) 再加 1e-6：一側靜止時步長正好等於上限（單一 lerp／slerp 是等式），留給各平台 float 混合的捨入（float 的相對誤差約 6e-8）。
   - 四種切換的比值：stance 0.999、出現 0.840、消失 0.907、weapon 0.9999；負控制 30.8～36.0。
4. M2b 的 Engine 場景 4（`tests/common/animation_model/EvaluateTests.cpp`）仍是 model space＋經驗餘量，自造的骨架剛好在餘量內。是否也改到 local 列為本卡的後續（見最後一節）。

## 改判定（宣告第 8 節）

| 既有判定 | 改成 | 守的性質與誰接著守 |
|---|---|---|
| `AnimationTests.cpp` 的 `ResolveActions` 檢查（`LowerClip`／`UpperClip`） | 檢查 `ProfileValuesOf` 的值；「受擊＞換彈＞開槍」改由 Profile 的 priority 與 Plan 選中的規則 id 守（`AnimationProfileTests.cpp` `[pvp-profile-actions]`） | 跳的相位、死亡的時鐘、受擊的部位、進度、俯仰換算、`[pvp-lowered-*]` 的算法、`[pvp-set-shot-seconds]`：逐條照舊檢查值。新增 gait 的值（`move`、`run`、`gaitCycles`）的測試 |
| `[pvp-lowered-dead]`：死亡時 `lowered` 是 0 | 照算（0.25） | 「死了不垂手」由 `base.death` 壓制 `"*"` 守（`[pvp-profile-death]`、突變 `pvp-profile-death-not-total`） |
| `HoldingTests.cpp`、`WorldTests.cpp`、`ClientTests.cpp:4917` 用 `ComposeBody`、`RoleClip` | 走 `ResolveBody`＋`PoseBody`（`WorldTestSupport.hpp` 的 `PosedShapes`）；`ClientTests` 的 idle 長度從 Plan 的 `base` 層片段取 | 持握換組、形狀數、頭的高度、蹲下頭變低：判定不變。`HoldingTests` 的 fixture 給每把武器不同的 path（片段的 scope 用 path） |
| `ContentTests.cpp` 的 `[tp-digest-sets]` 等 | 改看 Profile 的規則、`binding.clips`、遮罩（`[tp-digest-masks]`）、`weapon` 維度的值、拳頭的規則片段；加「版本 5 被拒」 | 「內容變，digest 就變」仍守，範圍多了 Profile 與遮罩 |
| `InventoryTests.cpp` 的 `WithWeapon` | fixture 加武器後用新的武器表重新載入角色、重算 digest | 判定不變。M3 起 `AnimatePlayers` 每步 Resolve 每個玩家，持有的組要在角色裡（`SetShotSeconds` 的 assert）；正式內容由 `LoadGameContent` 一起載入，只有這個 fixture 會造出角色不認得的武器。第一次跑時 Riveter 的測試在這裡 abort |
| `AnimationProfileTests.cpp` 的 fists 測試 | CHECK 加訊息 `[pvp-profile-variant]` | 判定不變：`const char*` 的期望值被 doctest 印成 `1`，突變的 expect 對不上 |
| Q5、場景 4 | 見上一節 | — |

## 驗證（本機 Intel Mac x86_64）

- 完整建置後 `ctest -L 'cpu|shader'`：審查處置前 300/300 通過；處置後的結果見本節最後。
- `gyo_object_fps_pvp_world_tests`：審查處置後 261 案通過（2 案 skip：寫基準、量時間）；`gyo_object_fps_pvp_logic_tests` 全過。
- 基準比較：片段與時刻 164 筆逐筆相同。姿勢的最大差：舊路徑對基準 2.68e-6 m、1.92e-6 rad；新路徑對基準 2.77e-6 m、2.32e-6 rad，命中形狀 2.25e-7 m；記憶體裡新舊直接比：位移 2.4e-8 m、旋轉 2.7e-7 rad、縮放 5.5e-7（在 `lowerarm_l`，idle／角色組）。
- 姿勢的時間（同一台機器，同一組情境，`--no-skip` 跑 3 次）：每個姿勢 `ComposeBody` 36.5～38.1 µs、Profile 34.4～35.2 µs，比值 0.92～0.97（判準 ≤ 2）。
- 突變（D184：新增 20 條 `pvp-profile-*`＋find 在改動範圍或殺它的測試被改的既有 33 條）：53/53 killed。第一次 43/53：
  - 8 條存活，都是舊路徑（`ComposeBody`、`RoleClip`）的突變（`pvp-upper-mask-ignored`、`pvp-upper-action-replaces-aim`、`pvp-tp-lowered-unweighted`、`pvp-tp-lowered-legs`、`pvp-tp-role-no-fallback`、`pvp-tp-shot-first-clip`、`pvp-tp-no-shot-clip-not-idle`、`pvp-tp-no-reload-clip-not-idle`）。原本殺它們的測試改走新路徑了；`ComposeBody` 在 M5 之前仍是基準新舊比較的舊生產端，所以 cases 改指向「舊路徑對基準」的測試（anim-baseline），重跑都 killed。M5 刪 `ComposeBody` 時一起刪。它們守的性質在新路徑由 `pvp-profile-*` 守（遮罩、additive、lowered 層、aim 退回、variant、沒有開槍片段時的 idle）。
  - 2 條 `wrong_failure`（`pvp-profile-fists-first-punch`、`pvp-profile-variant-unset`）：測試真的失敗，但 `const char*` 的期望值被 doctest 印成 `1`，expect 的片段名對不上。那條 CHECK 加訊息 `[pvp-profile-variant]`（判定不變），expect 改成標籤後重跑 killed。
  - 舊路徑突變守的性質，新路徑上原本只有測試、沒有突變證明（檢證者第 9 項指出）。補 2 條：`pvp-profile-aim-mask-dropped`（遮罩）、`pvp-profile-lowered-unweighted`（lowered 層的權重），由「新路徑對基準」的測試殺；additive 見下（資料寫不出）。aim 退回、variant 原本就有（`pvp-profile-aim-no-fallback`、`pvp-profile-fists-first-punch`、`pvp-profile-variant-unset`）。「沒有開槍片段時播 idle 的動作量」在新路徑只有測試（`[pvp-profile-no-shot]`），沒有對應的突變。
  - log 在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M3/mutations-1.log`、`mutations-2.log`。
- 審查處置後重跑（程式改了，前一次的 53 條全部重跑，加新增的 7 條）：59/59 killed（`mutations-3.log`、`mutations-4.log`）。第一次 57/60：
  - `pvp-profile-reload-not-kept` 是 `no_case`：cases 的樣式含逗號，被 doctest 的 `-tc` 當成分隔。改成 `world: with fades on*`。
  - `pvp-profile-aim-mask-dropped` 是 `wrong_failure`：測試失敗在樣本數的 REQUIRE，expect 加上它。
  - `pvp-profile-action-override`（action 層改 override）拿掉：Engine 的 `Compile` 拒收帶參考的 override 規則（`UnusedReference`），資料寫不出這個錯；「動作疊加在瞄準上」由 Engine 的契約與「新路徑對基準」的測試守。
- Match 的淡出狀態接線（設計審查 should-1）：`InventoryTests.cpp` 用每層、每條規則淡入 0.15 s 的角色跑 Match，蹲下的那一步 `PlayerMotion.fades` 的 base 層要有一條淡出中的站姿，下一步還在、`since` 不變（`[pvp-profile-match-fades]`，突變 `pvp-profile-match-fades-reset`）。
- 審查處置與突變重跑後，完整重建再跑 `ctest -L 'cpu|shader'`：300/300 通過（`ctest-cpu-2.log`；突變執行器留下的 binary 先重建）。
- L1：推送後由 PR 的 CI 跑，結果記在下一批的 dev_log。
- 量不到、沒有測的：
  - `JudgeShots` 用複本：在同一時刻再 Resolve 一次結果不變（切換記的是絕對時間），改成用原狀態是等價突變，不寫。
  - Client 的淡出狀態接線（`ClientCharacters.fades` 的推進與清理）：沒有測試。M5 開淡入前補。

## 設計審查與處置

審查者 Opus 5.5／high（唯讀，沒有建置），報告在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M3/design-review.md`。結論：must 3、should 5、nit 7。確認成立的部分：`ProfileValuesOf` 與 `ResolveActions` 對應一致；`ResolveBody` 靠名字查序號；`TableRules` 重現逐角色退回；priority 與壓制重現舊的動作優先；`JudgeShots` 的複本沒有副作用；digest `/7` 沒有漏收。

| # | 指摘 | 處置 |
|---|---|---|
| must-1 | 動作結束後時鐘歸 0、`jump` 一個時鐘在不同相位意思不同：開淡入後淡出中的規則取錯幀，P1「M5 只改資料」的前提不成立 | **改**（「做了什麼」第 8 點）。突變 `pvp-profile-clock-not-held`、`pvp-profile-reload-not-kept` |
| must-2 | 場景 4 的 shot 掃描是同義反覆，「action 消失」沒有判定 | **改**（「和宣告不同的地方」第 3 點） |
| must-3 | 「姿勢的時間 ≤ 2 倍」沒有證據 | 審查讀到的是補數字之前的 dev_log；已量（「驗證」），宣告第 11 節補上 |
| should-1 | Match、Client 淡出狀態的接線沒有測試 | **Match 補**測試與突變；Client 留到 M5 開淡入前；`JudgeShots` 的複本是等價突變（「驗證」） |
| should-2 | 場景 4 的比值貼近 1，跨平台可能翻過 | **改**：相對 1e-4＋絕對 1e-6，理由寫在測試 |
| should-3 | `FindSlots` 寫死 7／4／7／1、訊息不指名、沒有測試 | **改**：逐類比對、訊息指名，加測試與突變（數量本身是遊戲給的值的數目，照留） |
| should-4 | 重生不重設淡出狀態：M5 開淡入後重生會從死亡姿勢淡入 | **留給 M5**：要不要在重生時重設，是開淡入時的行為決定，寫進宣告第 11 節 |
| should-5 | `TableRules` 重抄 Profile 的 priority 與時鐘，aim 的退回讀 animset | 不改：`TableRules` 是 M4 刪的過渡（宣告第 6.1 節） |
| nit 1 | `PoseBody` 隱含用上一次 `ResolveBody` 的 Plan | 不改：`BodyPoser` 就是這兩步之間的狀態，分兩步是為了讓判命中與畫面在 Resolve 與 Evaluate 之間能分開跑 |
| nit 2 | 列舉值和序號的對應只靠註解 | 不改：序號由 `FindSlots` 依名字查，列舉值只決定查表的位置，`put` 的 assert 守範圍 |
| nit 3 | 武器片段的規則 id `aim`／`lowered` 和 Profile 的 `aim.default`／`lowered.default` 不一致 | 留給 M4：規則改寫進武器檔時統一 |
| nit 4 | `AnimatePlayers` 每步重建 `BodyPoser`，`JudgeShots` 每個目標複製 fades | 不改：時間已量（比現行快）；重用要把 buffer 放進 Resource，M5 量到需要時再做 |
| nit 5 | `PlanSamples` 用層的遮罩，沒用條目的遮罩 | 不改：M3 的規則都沒有自己的遮罩；M4 有規則帶遮罩時一起改 |
| nit 6 | `HoldingTests.cpp:292` 假設 action 是最後一層 | 不改：五層的順序是 Profile 的內容，改順序時那個測試該失敗 |
| nit 7 | `Fading()` 直接改編譯後的 Profile，繞過 `Compile` | 不改：測試用的變體只改淡入時間，`Compile` 對淡入時間只檢查有限、非負 |

## 檢證者

檢證者 Opus 5.5／high（唯讀，執行已建好的測試 binary，沒有建置），報告在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M3/verifier.md`。9 項中 7 項成立、1 項部分成立、1 項不成立；重跑的數字與本 dev_log、宣告第 8 節逐一相同。

| 項目 | 結論 | 處置 |
|---|---|---|
| Q5 沒有放寬 | 成立（另指出：樣本改成排序後逐筆比，實質沒有放鬆） | — |
| 場景 4 量在 local | 部分成立：推導正確、local 有界推得出 model space 有界；缺縮放、比值貼近 1、切換名稱印成 `1` | 加縮放的通道、相對容許、名稱用 `std::string` |
| `WithWeapon` | 成立：正式路徑只有 `LoadGameContent`，沒有掩蓋問題 | — |
| `[pvp-lowered-dead]` | 成立 | — |
| `ResolveActions` → `ProfileValuesOf` | 成立 | — |
| Holding／World／Client 改走新路徑 | 成立；宣告那一列的 `WorldTests.cpp:568`「16 個片段」在 HEAD 不存在 | 宣告那一列加註 |
| ContentTests 的 digest | 成立 | — |
| 命中形狀、判命中測試不改判定 | 成立 | — |
| 「舊路徑突變守的性質由 `pvp-profile-*` 守」 | 不成立：遮罩、additive、lowered 層、沒有開槍片段時的 idle 在新路徑只有測試 | 補 2 條突變；additive 由 Engine 拒收、idle 只有測試，寫明（「驗證」） |

## 後續（本卡）

1. M2b 的 Engine 場景 4 仍是 model space＋經驗餘量；改到 local 姿勢的推導（同本批），M5 前處理。
2. M5 開淡入前：Client 的淡出狀態接線測試；重生時是否重設淡出狀態（should-4）。

## 時間

估 15 小時（宣告第 6.3 節），實際約 4 小時（含設計審查、檢證者與其處置）。
