<!-- batch: 2026_12_09_gyo2_animation_pvp_cleanup -->
# 2026-12-09 動畫 Profile 線 M5（之一）：刪舊碼與文件（`v8-arch-gyo2-animation-profile` M5 `pvp-anim-cleanup`）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。實作 Opus 5.5／high。

M5 分兩個 commit：這一個只刪舊碼、改文件與測試，行為不變；開淡入是下一個 commit（宣告第 10 節 P1＝A）。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1 第 3.4 節（`presentation.json` v2、刪 `animations.animset.json`）、第 6.1 節 M5、第 8 節。
2. M4（`e8a688b0d`）的 L1（run 48173082653）：這個 commit 提交時還在跑，結果記在開淡入那一批的 dev_log。

## 做了什麼

1. 刪除：`Clip`、`kClipCount`、`kClipNames`、`RoleNamed`、`ClipPool::Indices`（遊戲的 `CharacterRig`）；`ParseAnimationSet`、`LowerClip`、`UpperClip`、`ActionPose`、`ResolveActions`（`sim/PlayerAnimation`）；`characters/player/animations.animset.json` 與它的 catalog 項目。`ComposeBody`、`RoleClip`、`ClipSet`、`upperMask`、`kWeaponRoles` 在 M4 已刪。
2. `presentation.json` 升 version 2：拿掉 `upper_body_root`（上半身由 `bone_masks.json` 的 `UpperBody` 表達）；`locomotion` 從 `walk_native_speed`／`jog_native_speed` 改成 `walk`／`jog` 各一個 `{ "clip": { "library", "clip" }, "native_speed" }`。舊版讀到時回 `unsupported version`。
3. 步態的週期距離（片段長度×原速）原本從動畫集合的 `walk`／`jog` 角色取片段長度，改成從 `presentation.json` 指名的片段取；片段照樣經片段池（同一支只 retarget 一次，Profile 的 `gait.stand` 也用它）。片段庫沒有那支片段時，錯誤指出 `presentation.json: locomotion.walk`。
4. `ReadRoleClips` 只剩第一人稱的事件表在用；註解改成這件事。原本由動畫集合的測試守的拒收（空陣列、不是片段、缺 `model_asset_id`／`clip`）搬到第一人稱事件表的測試（`[pvp-viewmodel-row-refused]`）。
5. 基準矩陣的涵蓋測試從 `ResolveActions` 的上下半身選擇改成 Plan 的規則 id：出貨 Profile 的每條規則都至少被一個情境選中（`[anim-baseline-picks]`）。量過：全部選中。
6. 文件：`docs/object_fps_pvp/assets.zh-Hant.md` 的角色資料夾一行（`character.json` v6、`presentation.json` v2、Profile 與遮罩檔）與新的 3.5 節（第三人稱的動畫）；`docs/architecture/target/v2/model.zh-Hant.md` 指到已刪的 `CharacterRig.cpp:310-314` 的兩處改成 Profile 與 `Evaluate`。
7. M2b 的 Engine 場景 4（`tests/common/animation_model/EvaluateTests.cpp`）改成和 M3 遊戲端同一種量法（M3 dev_log 的後續第 1 項）：每種切換各掃一次（1/240 s，0.9～1.4 s，切換在 1 s），量 local 姿勢的三個通道（位移、旋轉角、縮放），上限是「兩側各自的片段速度＋步長／淡入時間×兩側的距離」，乘 (1 + 1e-4) 再加 1e-6。切換：站→蹲、`equipment`、`action` 出現、換遮罩、消失；舊動作的遮罩 `RightSide`（和新的 `UpperBody` 部分重疊）與 `Legs`（不重疊）各一輪。量到：有淡入時最差比值 0.99873～0.99985；沒有淡入的負控制 7.17～35.99。

## 和宣告不同的地方

1. **步態片段由 `presentation.json` 指名**：宣告第 3.4 節只寫 `presentation.json` 拿掉 `upper_body_root`、動畫集合刪除，沒寫步態的週期距離從哪裡取片段長度（動畫集合是唯一的來源）。比過的做法：(a) `presentation.json` 指名兩支片段（採用）；(b) `presentation.json` 直接寫週期距離——片段換了數字不跟著變；(c) 從 Profile 的 `gait.stand` 規則的 1D 混合點取——遊戲程式要認得規則 id 與混合點的位置，Profile 的結構變成遊戲的契約。(a) 行為和今天逐位元相同，片段換了週期跟著變，代價是和 Profile 各寫一次片段名（`assets.zh-Hant.md` 3.5 節寫明要一致）。

## 改判定（宣告第 8 節）

| 既有判定 | 改成 | 守的性質與誰接著守 |
|---|---|---|
| `AnimationTests.cpp` 的動畫集合讀檔（`[pvp-animset-read]`、`[pvp-animset-array]`、`[pvp-animset-refused]`） | 刪除；拒收的列搬到第一人稱事件表的測試（`[pvp-viewmodel-row-refused]`） | 檔案格式不存在了。`ReadRoleClips` 的讀（單一片段、陣列）原本就由 `[pvp-viewmodel-row-array]` 等守，拒收改由新的列守 |
| `HoldingTests.cpp` 的動畫集合（`[tp-animset-own]`、`[tp-animset-missing]`、`[tp-animset-unknown]`、`[tp-animset-version]`） | 刪除；加 `presentation.json` 的步態片段（`[pvp-presentation-gait-clip]`、`[pvp-presentation-gait-missing]`、`[pvp-presentation-version]`） | 「角色缺了某個動作的片段就讀不起來」由 Profile 守：`required` 的層要有 `when: {}` 的規則（`Compile` 的 `MissingDefault`），規則指向的片段要在片段庫裡（`[tp-pool-key]`、場景 7）。步態片段改由新判定守 |
| `AnimationBaselineTests.cpp` 的基準矩陣涵蓋（`ResolveActions` 的五個下半身、五個上半身選擇） | Plan 的規則 id：出貨 Profile 的每條規則都被選中 | 「基準涵蓋今天的每個分支」照守，而且更緊：五＋五個選擇變成 Profile 的全部規則（含持握、步槍、拳） |
| Engine 場景 4（`EvaluateTests.cpp`）：一次掃過 12 個切換（含淡入中再切換），model space，上限「1.5×片段速度＋4×步長／最短淡入×兩側距離」（經驗餘量） | 每種切換各掃一次，local 姿勢的三個通道，上限照推導（同 M3 遊戲端，第 8 節） | 守的：切換不跳、遮罩部分重疊與不重疊兩種（使用者 2026-12-08 的要求）。緊的面：上限是推得出來的式子，沒有 1.5 倍與 1.6 倍餘量；縮放也量。緩的面：「淡入中再切換」不在姿勢掃描裡；權重端由 `ResolveTests` 的「切換掃描不讓權重移得比淡入快」（場景 4，`animation`）與連續切換、容量的測試守，`Evaluate` 對權重是逐條目線性的（M2b 的四種 W 測試）。model space 由 local 推得（同 M3） |

## 驗證（本機 Intel Mac x86_64）

證據在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M5/`。

- `gyo_object_fps_pvp_world_tests` 260 passed（1 skipped：寫基準的測試案）；`gyo_object_fps_pvp_logic_tests` 119 passed（刪了動畫集合的一個測試案）；第一人稱事件表的測試案 passed。基準比較照過（結構與數值不變：刪的都是不再出貨的路徑）。
- `gyo_animation_model_tests` 全部 passed（場景 4 的數值在上面第 7 點）。
- `ctest -L 'cpu|shader'` 299/300（`ctest-cpu.log`）：失敗的是 `os.file_watch` 的「搬出根目錄的資料夾」（`FileWatchTests.cpp:237`），本線沒有碰 OS 層；單獨重跑三次都通過，是 `-j4` 負載下的時序，記錄、不追。

## 突變（D184）

- 刪 1 條：`pvp-tp-animset-role-optional`（守的程式刪了）。
- 新 4 條：`pvp-presentation-walk-clip-ignored`、`pvp-presentation-gait-error-unnamed`、`pvp-presentation-version-old`、`pvp-viewmodel-row-empty-accepted`。目錄共 973 條。
- 相關 19 條（新的 4 條＋find 在改動範圍內＋殺它的測試改過）：18 killed，`pvp-tp-pool-key-clip-only` 存活。它的測試要「另一個片段庫的同名片段已在池裡」：以前動畫集合先把 `Idle_Loop` 放進池，動畫集合刪了以後沒有人先放，測試不再造出這個情形。改成用 `presentation.json` 先放進池的 `Walk_Loop`，重跑 killed（`build/evidence/v8-arch-gyo2-animation-profile/M5/mutations-1.log`、`mutations-2.log`）。
- Engine 場景 4 沒有對應的突變（`tests/common/animation_model/mutations.json` 沒有指向它的）；`Evaluate` 的權重由既有的突變守。

## 時間

宣告第 6.3 節 M5 估 4 小時（含開淡入）。這一個 commit 從 M4 提交（07:10）到提交前（07:25，`date`）；和 M4 的 L1 等待重疊。
