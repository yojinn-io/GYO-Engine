<!-- batch: 2026_12_09_gyo2_animation_animation_resolver -->
# 2026-12-09 動畫 Profile 線 M2a：選擇端 Module `animation`（`v8-arch-gyo2-animation-profile` M2a `animation-resolver`）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1：第 2.1～2.3 節（Module 與公開介面）、第 2.6 節（規則的遮罩與混合模式、淡出清單）、第 3.1～3.2 節（兩份 Data Contract）、第 4.1、4.3 節（和順序無關、`CanonicalBytes`）、第 6.1 節 M2a 列、第 9 節場景 3、4、6、7、8 的選擇端。
2. M0 審查處置 `37a74a433` 之後接著做，`8987aac31` 已 merge `origin/gyo2`。

## 做了什麼

1. `config/modules.csv` 登記 `animation`（`library_only`、`default=no`，依賴 `asset`，私有 `json`）。
2. `engine/modules/animation`：
   - `ProfileDocument.hpp`、`ProfileCodec.cpp`：`ParseProfile`／`ParseRules`（`gyo.animation_profile`、`gyo.animation_rules` v1），錯誤 `ProfileFileCode{BadJson, BadVersion, BadField}`，detail 帶 JSON pointer。
   - `CompiledProfile.hpp`、`Compile.cpp`：`Compile`（名字→序號、每條規則的檢查、正規順序、平手、壓制的拓撲順序）、`Find*`、`CanonicalBytes`；錯誤 `ProfileCode` 18 個。
   - `Resolve.hpp`、`Resolve.cpp`：`ResolveInput`、`LayerFades`、`PlaybackPlan`、`MakeFades`、`MakePlan`、`Resolve`。
   - `ProfileLoader.hpp`、`ProfileLoader.cpp`：asset 型別 `animation_profile`、`animation_rules` 的 loader。
3. 新文件 `docs/architecture/target/v2/animation.zh-Hant.md`（兩個 Module 合一份；`animation_model` 在 M2b 補），Design Invariants AN-1～AN-5、Replacement Criteria 3 條；`README.md` 加索引。
4. 測試 `tests/common/animation`：`gyo_animation_tests`（Compile 11 案、Resolve 15 案、配置計數 2 案）、`gyo_animation_contract_tests`（5 案）；連結由 `gyo_expect_links` 查。
5. 突變 `tests/common/animation/mutations.json`：新的 33 條（id `an-`），見下面「突變」。
6. M0 的基準測試：寫檔改成標 `doctest::skip()` 的另一個測試案（「world: write the third person's pose baseline」，`-tc=… --no-skip` 單獨跑），拿掉 `getenv`。理由：M0 的 L1（run 48091018446，跑在 `7eb7896d7`）windows-x64 被 warning gate 擋下，MSVC 對 `getenv` 報 C4996（新增 1、基準 0）；同一個 job 的測試 307/307 通過，基準比較在 Windows 上成立。M0 dev_log 與宣告 M0 列補一句。

## 和宣告不同的地方

照 `animation.zh-Hant.md` 第 5 節（每條附理由），卡片自判、可推翻：

1. **淡出權重不用 Bevy 的貪婪分配**（宣告第 2.6 節第 1 點）。照 Bevy 的寫法實作時，1/240 s 掃描在一步內 0.458 → 1：Bevy 在 `play` 記下舊主動畫對整層的絕對權重（`transition.rs:84-91`），之後每幀卻把它當成剩下權重的比例（`:117-134`），淡入中再切換時較舊的條目被重新縮放。場景 4 不容許。改成「每次切換的新規則拿它的淡入乘剩下的權重」，切換那一刻不移動權重。
2. 序號 `uint32_t`、不設 65535 的上限（宣告第 3 節寫 `uint16_t`）。
3. `MakePlan(profile, capacity)` 多一個容量參數（條目上限＝淡出容量＋1，預先配好）。
4. 層的 `mask` 可省，省略＝全身（M1 設計審查 S4）。
5. 錯誤碼加 `BadName`、`UnusedReference`（程式組的文件也要擋空名字與 override 規則的 `reference`）。
6. scope 對規則自己寫的同一維度取交集，交集為空回 `UnknownValue`（宣告寫「加進 `when`」，同維度時意思不明）。寫文件時發現原本交集為空的規則會靜靜地永遠不成立，改成拒絕並補測試。
7. `LayerFades`／Plan 用每層固定格數＋使用數（設計審查 S1），讀用 `Fading()`／`Entries()`。
8. `CompiledProfile` 維持公開的 struct，不照 timeline 做成 class（設計審查 S6）。

## 突變

33 條，33/33 killed（`build/evidence/v8-arch-gyo2-animation-profile/M2a/mutations.log`，主 checkout）。先用自己的探測腳本逐條套用、建置、跑 `cases`，從實際的失敗輸出取 expect，再用 `run_mutations.py` 正式跑。

- AN-2（9）：`an-tie-unchecked`、`an-tie-any-shared-dimension`、`an-priority-reversed`、`an-specificity-ignored`、`an-specificity-reversed`、`an-order-by-document`、`an-cycle-unchecked`；第 2.3 節的壓制 `an-suppressed-still-suppresses`、`an-suppress-in-layer-order`（層宣告成 c、b、a，和拓撲順序不同，才分得出來，設計審查 S4）。
- 第 2.1 節（3）：`an-scope-widens`、`an-scope-empty-taken`、`an-closed-dimension-open`。
- 第 2.3 節（9）：`an-rule-blend-ignored`、`an-rule-mask-ignored`、`an-phase-no-fraction`、`an-progress-unclamped`、`an-still-as-seconds`、`an-variants-held`、`an-blend-first-pair`、`an-reference-one-sample`、`an-layer-weight-param-ignored`。
- AN-5／第 2.4 節（8）：`an-rule-fade-ignored`、`an-fade-time-of-replaced`、`an-fade-reversed`、`an-fade-not-times-remaining`、`an-fade-entries-newest-first`、`an-capacity-drops-newest`、`an-first-resolve-fades`、`an-faded-kept`。
- 第 4 節的錯誤種類（4）：`an-missing-default-taken`、`an-duplicate-id-taken`、`an-additive-reference-unchecked`、`an-unused-reference-taken`。
- **超過 README 第 8 點的 25 條（5 條 DI × 5）**：33 條。多出來的是第 2.1～2.4 節的機制（scope、時間模式、參考、淡入時間的選擇）與錯誤種類：它們不是 DI 的條文，卻是宣告第 6.6 節點名的決定（「規則的遮罩被層的取代」「規則的混合模式被層的取代」「`phase` 不取小數」…），每條各自抓一個別條抓不到的誤改（`what` 欄）。合併前核准時說明。
- 不立的（`description` 寫了理由）：AN-1（只能審查）、AN-3（沒有一個替換能讓同一個 build 對同一輸入給兩個 Plan）、AN-4（格子一次配好、`Resolve` 只寫格子，沒有一個「改一個決定」的替換會多出配置）、淡入夾到 1（淡入到 1 的切換在算權重之前已移除，等價突變）與夾到 0（呼叫端的時鐘不會早於切換時刻）、10 個查找或範圍檢查的錯誤碼（測試逐碼點名，各立一條只是重複）。

## 驗證（本機 Intel Mac x86_64）

- `gyo_animation_tests` 28 案、`gyo_animation_contract_tests` 5 案全過。
- 完整建置後 `ctest -L 'cpu|shader'`：298/298 通過（審查處置後；log 在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M2a/ctest-cpu.log`）。
- M0 的基準比較在本機通過（`gyo_object_fps_pvp_world_tests`，1 案通過、寫檔的案被跳過，基準檔沒有變）。
- L1：推送後在最新 commit 上 dispatch，結果記在下一批的 dev_log。

## 設計審查與處置

審查者 Opus 5.5／high（唯讀，沒有建置），報告在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M2a/design-review.md`。結論：沒有 must；第 5 節 6 處偏離的理由都成立（淡出公式讀 Bevy 原始碼並手推確認）。

| # | 指摘 | 處置 |
|---|---|---|
| S1 should | 複製 `std::vector` 只留 size，`auto copy = fades;` 後 `Resolve` 會在 assert 中止；宣告第 4.2 節判命中正是用複本 | **改**：每層固定格數＋使用數（`slots`、`count`，讀用 `Fading()`／`Entries()`）；加測試「copies of the fades and of the plan run on as the originals do」，配置計數測試也在複本上跑 |
| S2 should | 規則自己的 `fade_seconds`、用新規則的淡入時間沒有測試 | **改**：加測試「a switch fades in over the incoming rule's own fade time…」與突變 `an-rule-fade-ignored`、`an-fade-time-of-replaced` |
| S3 should | `an-specificity-ignored` 會存活 | **改**：排序測試加一條 id 排在後面、但較具體的規則（`base.z_crouch_air`） |
| S4 should | `an-suppress-in-layer-order` 是等價突變 | **改**：壓制測試的層改宣告成 c、b、a |
| S5 should | 缺的突變與 1D 混合＋`same_clip_at` 的測試 | **改**：加 9 條突變與 `action.lean` 的測試；AN-4、AN-3 等不立的理由寫進 `description`；33 條超過 25 條，合併前核准說明 |
| S6 should | `CompiledProfile` 是可寫的公開 struct，偏離宣告與先例 | **不改，列進文件第 5 節**：和 Plan 一樣是純資料、`Resolve` 每步直接讀；存取函式只是把欄位換個名字；作者改它自己負責（不替誤用加守衛）。卡片自判，可推翻 |
| S7 should | 掃描沒掃層被壓掉再回來與換裝 | **改**：掃描加 2.0～2.05 s 死亡、2.4～2.45 s 拿手槍（測試用 Profile 多一條 `equipment: pistol` 的規則） |
| S8 should | 只和 Bevy 比；沒寫行為後果；AN-5 的上限 | **改**：第 5 節補 Godot 的對照與 Bevy `retain` 的跳變；第 2.4 節補巢狀插值的等價寫法、「被打斷的淡入不凍結」；AN-5 改成 Σ step / fadeSeconds_j |
| N1 | 有環時回報的層可能不在環上 | **改**：detail 列出排序到不了的全部層（環上的與它之後的），測試驗 detail |
| N2 | 一個碼涵蓋多種情形沒有註解 | **改**：enum 註解 |
| N3 | 平手的 detail 沒有重疊的條件 | **改**：detail 帶兩條都寫的維度，測試驗 detail |
| N4 | 註解的節號 | **改** |
| N5 | `ParseProfile` 的宣告與實作檔名不對應 | **不改**：`ProfileDocument.hpp` 放文件與讀它的函式，`ProfileCodec.cpp` 是實作；多一個只有兩個宣告的標頭沒有好處 |
| N6 | `MakePlan` 的容量重複 | **不改，列進第 5 節**：一份 Plan 可以給多個實體輪流用 |
| N7 | `PlanLayer::suppressed`、`FindRule` | **不改，寫進文件**：給作者自己的套用端與除錯看 |
| N8 | 配置測試沒驗填滿 | **改**：記錄使用數的最大值，斷言到達容量 |
| N9 | 沒驗證的欄位進 `CanonicalBytes` | **改**：編譯時寫固定值（參數權重時 `weight` 1、非 `still` 的 `at` 0） |
| N10、N11、N14、N16、N17 | 文件的寫法 | **改** |
| N12 | 參數權重沒夾 | **寫明**：照原樣交出，夾到 0～1 是套用端的事，M2b 的 `Evaluate` 定 |
| N13 | 場景 6 只比部分欄位 | **改**：`SamePlan` 搬到 `AnimationSupport.hpp`，場景 6 用它逐欄逐位元比 |
| N15 | 缺 include | **改**：`<type_traits>`、`<variant>` |

## 時間

估 14 小時（宣告第 6.3 節）。實際時間沒有逐段記錄（未確認），沒有感覺到超過 1.5 倍的跡象。
