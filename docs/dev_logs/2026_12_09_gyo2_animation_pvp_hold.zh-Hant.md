<!-- batch: 2026_12_09_gyo2_animation_pvp_hold -->
# 2026-12-09 動畫 Profile 線 M4：具名持握（`v8-arch-gyo2-animation-profile` M4 `pvp-hold`）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1 第 3.4 節（weapon.json）、第 6.1 節 M4、第 7 節、第 8 節、第 9 節場景 8。
2. 持握類型批由 M4 吸收；具名持握＝`equipment` 維度的值（使用者 2026-12-08，Q4）。
3. M3（`f3aae5d0e`）的 L1（run 48160544252）：macos-arm64 success；linux-x64 的測試都過，只有「編譯器警告和基準比」失敗——`HoldingTests.cpp:86` 把 `ResolveBody` 回的參考綁成具名變數，引數裡有暫存的 `sim::Locomotion{}`，GCC 14 報 `-Wdangling-reference`（誤報：回的是 `poser.plan`；同類見 `2026_11_29_gyo2_ci_warnings`）。M4 改成先呼叫、再讀 `poser.plan`（和 `AnimationProfileTests` 的寫法相同）。windows-x64 success。run 的結論是 failure（CI gate 跟著 linux-x64）。

## 做了什麼

1. `weapon.json` 升 version 2：`third_person` 從 `{clips, shot_seconds}` 換成 `{hold, rules（可省）, shot_seconds（可省）}`。`hold` 是角色 Profile 的 `equipment` 值；`rules` 是這把自己的 `gyo.animation_rules` 文件的 catalog id。出貨資料：射釘槍 `pistol`、AK `rifle`、拳頭 `unarmed`；三把都沒有自己的 `rules`。`sim::ThirdPersonTable` 換成 `sim::ThirdPersonHold`。
2. 角色的 Profile 加維度 `equipment`（開放；`none`、`unarmed`、`pistol`、`rifle`），維度 8 個。持握的規則搬進 Profile：
   - `pistol`、`rifle`：`base.<hold>_idle`、`aim.<hold>`、`action.<hold>_idle`、`action.<hold>_shoot`（10，variant `shot`）、`action.<hold>_reload`（20）。`rifle` 暫指 `Pistol_*` 片段（宣告第 10 節第 7 條），步槍素材到了只改資料。
   - `unarmed`：只有 `action.unarmed_shoot`（10，`Punch_Jab`、`Punch_Cross`）；架式、瞄準是角色的預設（拳擊架式）。
   - 條件只寫 `equipment` 一個維度，和 M3 轉換出的 `weapon: <路徑>` 規則同具體度、同 priority，所以每層選中的結構和 M3 相同。
3. 手上沒有武器（`WeaponInSlot` 回 nullopt：選中的欄位是空的，或放的不是武器）是 `equipment: none`，不併進 `unarmed`。`unarmed` 是拿著拳頭這把武器（`weapons/fists`）。這樣宣告第 7 節提醒的 8 筆（角色組×開槍、換彈：手上沒有武器時開槍、換彈播的是 idle 的動作量）不變。
4. 武器自己的 `rules`：載入時從 catalog 讀、`ParseRules`，以 scope `{equipment: <hold>, weapon: <路徑>}`、id 前綴 `<路徑>/` 併進 Profile。scope 帶 `equipment` 讓片段的規則比持握的規則多一個維度（不平手、比較具體），也讓新的 `hold` 由片段加進開放的維度；帶 `weapon` 讓規則只屬於這把（同 `hold` 的另一把不受影響）。`weapon` 維度因此保留：沒有自己規則的武器對到 `none`。
5. 載入的檢查：`hold` 不是 Profile（含片段加的）`equipment` 的值 → 錯誤指出武器與 `hold`；`rules` 不在 catalog 或讀不起來 → 錯誤指出武器與 id；片段指向 catalog 沒有的片段庫、或片段庫沒有的片段 → 錯誤指出武器、id 與片段（片段在併進 Profile 前先放進池）。`weapon.json` 的 `hold`、`rules` 是空字串、`third_person` 有不認得的成員 → 拒收（設計審查 should：拼錯的 `rule` 不該被默默略過）。
6. 刪除：M3 的暫時轉換（`TableRules`、`WeaponSet`、`kWeaponRoles`）與舊路徑（`ClipSet`、`CharacterRig::sets`、`upperMask`、`RoleClip`、`ComposeBody`），以及基準測試裡的舊生產端 `TodaySamples`。`Clip`、`kClipNames`、`ParseAnimationSet`、`animations.animset.json`（步態的片段長度仍由它取）、`ResolveActions` 留給 M5。
7. digest `gyo.object_fps_pvp.character/8`：多收 `equipment` 維度依 holding 的值。
8. `docs/object_fps_pvp/assets.zh-Hant.md` 的 `weapon.json` 一行改成 version 2 的欄位（其餘動畫與資產說明照宣告在 M5 改）。程式註解裡的「clip set」「`CharacterRig::sets`」改成「拿著什麼（0 沒有武器，w + 1 第 w 把）」（`PlayerAnimation.hpp`、`PvpWorld.hpp/.cpp`、`ClientWorld.cpp`、測試）；`AnimationTests` 的測試名 `a shot plays for its set's span` 改成 `... the span of what it holds`，突變 `pvp-tp-set-shot-seconds-ignored` 的 `cases` 跟著改。

## 和宣告不同的地方

1. **舊路徑在 M4 刪，不等 M5**：宣告把 `ComposeBody`、`RoleClip`、組、`upperMask`、`TodaySamples` 排在 M5。它們讀的是武器的 `third_person.clips`，M4 拿掉這份資料後無從讀起；要留到 M5 就得在測試裡另存一份舊表，只為了讓不再出貨的路徑繼續對基準。M3 已量完新舊的差（第 8 節），所以在 M4 刪。舊路徑的 8 條突變（M3 dev_log 列的）一起刪。
2. **`weapon.json` 升 version 2**：宣告第 3.4 節沒寫升版。照其他改格式的檔升版，舊格式讀到時回 `unsupported version`，而不是缺欄位（宣告第 11 節補一條）。
3. **`weapon` 維度保留**：宣告寫「改成 `equipment` 的規則＋可省的片段」，沒說 `weapon` 維度留不留。片段要「只屬於這把」就需要它（上一節第 4 點）。
4. 審查 nit 3（武器片段的 id `aim`／`lowered` 和 Profile 的 `aim.default`／`lowered.default` 不一致）：轉換消失，持握的規則 id 統一成 `<層>.<名字>`（`aim.pistol`、`action.pistol_shoot`）。nit 5（`PlanSamples` 用層的遮罩）：M4 仍沒有規則帶自己的遮罩，照 M3 的處置不改。

5. 宣告第 6.1 節 M5 列拿掉 M4 已刪的名字；第 8 節「M5 刪 `TodaySamples`」改成 M4；第 3.4 節 `weapon.json` 列補 version 1 → 2。

## 設計審查與檢證者（M4，Opus／high 各一）

報告在 `build/evidence/v8-arch-gyo2-animation-profile/M4/design-review.md`、`verifier.md`。處置：

- 改了：片段的片段錯誤指出武器（上面第 5 點）；`third_person` 不認得的成員拒收；過時的註解（上面第 8 點）；宣告三處；`[tp-pool-key]` 也檢查錯誤指出武器；digest 測試的 `weapon` 改成 `pop_back`（`ValueId{1}` 不是出貨 Profile 的值）；加 AK 的開槍跨度檢查。
- 加的測試：同 `hold` 但有自己規則的武器，自己的規則蓋過持握的、持握有而它沒寫的（換彈）照播持握的，另一把同 `hold` 不受影響（`[pvp-equipment-own-over-hold]`）；片段庫沒有的片段（`[pvp-equipment-clip-unnamed]`）；`third_person` 多一個 `rule`（拒絕表）；每個節點的局部縮放等於 rest（`[pvp-profile-scale]`，見改判定表最後一列）。
- 放鬆的一面，寫明：武器自己的規則能寫任何層（步態、死亡、受擊），只受 scope（拿著這把時）限制。M3 前的武器表只能給上半身的幾個 role。這是宣告第 3 節片段的用意（作者選要蓋什麼），不加限制；priority 照 Profile 的排法。
- `[tp-own-set]`（角色自己的組齊全）隨組消失；「角色的動畫集合每個 role 都有」照 `[tp-animset-missing]` 守，到 M5 刪動畫集合為止。`[tp-animset-own-shot]`（角色自己的開槍、換彈片段）：M4 起動畫集合的 `shoot`／`reload` 不再播（Profile 沒有指向它們的規則），讀檔仍收，M5 連檔一起刪。
- 已知、留給 M5 或之後：`presentation.json` 的 `upper_body_root` 仍讀（M5 拿掉）；動畫集合的片段仍放進池（M5 刪檔後消失）；開放維度收得下拼錯的 `hold`（Profile 有寫 `equipment` 值時由第 5 點的檢查擋；片段加的新值是有意的）；`third_person.rules` 和 `weapon.json` 頂層的 `rules`（武器規則）同名不同義，不改名（改名要再升一次版，M4 已升）。
- 不對 Engine 的排序做遊戲端突變：「自己的規則比持握的具體」靠的是 `Compile` 的排序（priority，再比寫的維度數），由 `animation` 的契約測試守；遊戲端的 `[pvp-equipment-own-over-hold]` 只確認接線（scope 帶兩個維度）。scope 少帶 `equipment` 或 `weapon` 的突變（`pvp-equipment-scope-no-*`）照舊。

## 改判定（宣告第 8 節）

| 既有判定 | 改成 | 守的性質與誰接著守 |
|---|---|---|
| `InventoryRulesTests.cpp` 的 `third_person` 讀檔與拒絕（`[pvp-weapon-third-person-*]`、`[pvp-fists-third-person]`） | 讀 `hold`、`rules`、`shot_seconds`；拒絕缺 `hold`、型別錯、空字串、`shot_seconds` 非正；版本 1、3 拒收 | 「武器檔壞了讀不起來」照守。「拳頭有兩種拳」改由 Profile 的 `action.unarmed_shoot`（`[pvp-profile-variant]`）與基準守 |
| `world/AnimationBaselineTests.cpp` 的「舊路徑對基準」、記憶體新舊直接比、量時間 | 刪除；寫基準的測試案改用 Profile 的生產端 | 「現有動畫沒有非預期的回歸」由「新路徑對基準」照守（片段與時刻逐筆、姿勢在平台容許誤差內）。新舊直接比與時間是 M3 的量測，數值在 M3 dev_log 與宣告第 8 節 |
| `world/HoldingTests.cpp` 的組（`[tp-sets-count]`、`[tp-own-set]`、`[tp-weapon-set]`、`[tp-fists-set]`、`[tp-table-refused]`、`[tp-table-no-action-clip]`、`[tp-table-hands]`、`[tp-animset-own-shot]`、`[pvp-profile-aim-fallback]`） | 持握：`[pvp-equipment-shipped]`、`[pvp-equipment-unknown]`、`[pvp-equipment-none]`、`[pvp-equipment-pistol]`、`[pvp-equipment-unarmed]`、場景 8 的 `[pvp-equipment-own-rules]`、`[pvp-equipment-new-value]`、`[pvp-equipment-rules-refused]` | 每把怎麼拿、一個片段池（`[tp-pool-shared]`：池的每支片段都是 Profile 的）、開槍的跨度（`[tp-shot-seconds]`）、沒有開槍片段時播 idle 的動作量（`[pvp-equipment-none]`、`[tp-compose-no-shot]`）。「武器表不能給角色的 role」隨表消失：持握的規則都在角色的 Profile，武器自己的規則經 scope 只加在自己身上。片段池「以片段庫＋名字為鍵」改由片段的規則指向不存在的片段庫守（`[tp-pool-key]`） |
| `AnimationProfileTests.cpp`、`ContentTests.cpp` 的規則 id（`nailer_v2/weapon.json/...`、`fists/weapon.json/action.shoot`） | 持握的規則 id（`base.pistol_idle`、`action.unarmed_shoot` 等）；加 AK（`rifle`）與拳頭（`unarmed`）的選擇 | 判定不變。digest 的檢查加 `equipment` 的值；`weapon` 的值改成少一筆（出貨的武器都對到 `none`，換成 `none` 不會變） |
| `world/AnimationBaselineTests.cpp` 記憶體新舊直接比裡的縮放（`kScaleTolerance`，基準檔不存縮放） | 每個節點的局部縮放和 rest 的差 ≤ 1e-5（`[pvp-profile-scale]`），整個情境矩陣 | 「additive 不把縮放帶歪」照守：比的對象從舊路徑換成 rest（出貨的片段不縮放，舊路徑的縮放就是 rest 的）。M4 量到最差 1.46e-6（`jump_airborne/character/0` 的 `foot_l`） |

## 驗證（本機 Intel Mac x86_64）

證據在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M4/`。

- 審查處置後：`gyo_object_fps_pvp_world_tests` 260 passed（1 skipped：寫基準的測試案）；`gyo_object_fps_pvp_logic_tests` 120 passed。
- `ctest -L 'cpu|shader'` 300/300 passed（`ctest-cpu-2.log`；審查前的一次在 `ctest-cpu.log`，同為 300/300）。
- 基準比較：Q5 的容許誤差沒有放寬；最差節點 2.77e-6 m／2.32e-6 rad，命中形狀 2.25e-7 m（`world-tests.log`）。局部縮放最差 1.46e-6。
- 設計審查（Opus／high）與檢證者（Opus／high）：`design-review.md`、`verifier.md`，處置見上一節。
- L1：推送後 dispatch，結果記在下一批的 dev_log。

## 突變（D184）

- 刪 10 條：舊路徑 8 條（`pvp-upper-mask-ignored`、`pvp-upper-action-replaces-aim`、`pvp-tp-lowered-unweighted`、`pvp-tp-lowered-legs`、`pvp-tp-role-no-fallback`、`pvp-tp-shot-first-clip`、`pvp-tp-no-shot-clip-not-idle`、`pvp-tp-no-reload-clip-not-idle`）、`pvp-tp-walk-allowed`、`pvp-profile-aim-no-fallback`。後者守的是「武器表只給一部分瞄準時其餘回到角色的」：武器表沒了，持握的瞄準是 Profile 裡完整的一條規則，這個退回不存在。
- 改到資料 3 條（id 不變，`find` 從 M3 的轉換程式改到 `animation_profile.json`，照 `pvp-profile-hit-under-reload` 的先例）：`pvp-profile-fists-first-punch`（拳只剩一種）、`pvp-profile-reload-under-shot`（手槍換彈 priority 20 → 5）、`pvp-profile-weapon-idle-dropped`（拿掉 `base.pistol_idle`）。
- 改 5 條：`pvp-tp-animset-role-optional`（find 跟著改）、`pvp-tp-pool-key-clip-only`（cases 改到場景 8，expect 改成 `tp-pool-key`）、`pvp-profile-weapon-value-none`（cases 改到場景 8）、`pvp-equipment-rules-error-unnamed`（find 加上一行：同一句 `throw` 在片段池的檢查也出現）、`pvp-tp-set-shot-seconds-ignored`（測試改名）。
- 新 12 條：`pvp-equipment-*` 10 條（含 `pvp-equipment-clip-unnamed`）、`pvp-weapon-version-old`、`pvp-weapon-third-person-member-unknown`（標籤與突變用 `pvp-equipment-`，因為 `pvp-hold-` 已是「按住按鍵」的標籤）。
- 第一輪（65 條）：64 killed、`pvp-equipment-rules-unread` 存活——它的 `cases` 指到「出貨的武器表」，弓的讀檔檢查在「沒有彈匣的武器」那個測試案。手動重現後改 `cases`，重跑 killed（`mutations-1.log`、`mutations-2.log`）。
- 審查處置後重跑相關的 71 條（第一輪的 65 條＋新的與改到資料的 5 條＋改名的 1 條）：70 killed、`pvp-profile-digest-no-weapon-values` 是 wrong_failure——digest 測試的訊息改成 `the weapon each holding means`，expect 還是舊字串。改 expect 後單獨重跑 killed（`mutations-3.log`，重跑的輸出在下面驗證段）。目錄共 970 條。

## 時間

估 7 小時（宣告第 6.3 節）。M4 的實作和 M3 的收尾重疊（M4 第一次 ctest 在 M3 commit 後 15 分鐘），開始時刻從紀錄分不開；M3 commit（06:02）到 M4 提交前（07:10）約 1.2 小時，M2b 的證據（02:19）到 M4 提交前約 4.8 小時含 M3。沒有超過估計的 1.5 倍。
