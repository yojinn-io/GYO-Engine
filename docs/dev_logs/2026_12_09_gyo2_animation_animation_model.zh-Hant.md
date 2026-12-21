<!-- batch: 2026_12_09_gyo2_animation_animation_model -->
# 2026-12-09 動畫 Profile 線 M2b：骨骼端 Module `animation_model`（`v8-arch-gyo2-animation-profile` M2b `animation-model`）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1：第 2.5 節（`animation_model` 的公開介面）、第 2.6 節（照 Bevy 逐骨頭、逐屬性累加；四種 W）、第 3.3 節（`gyo.bone_masks`）、第 5 節（骨架檢查）、第 6.1 節 M2b 列、第 9 節場景 1～5、7 的姿勢端。
2. M2a `69ad18fa5`（選擇端 `animation`）之後接著做。M1 的 `Model::BuildMask`、逐節點的 `ApplyAdditive` 是這批的地基。

## 做了什麼

1. `config/modules.csv` 登記 `animation_model`（`library_only`、`default=no`，依賴 `animation`、`model`、`asset`，私有 `json`）。
2. `engine/modules/animation_model`：
   - `BoneMasks.hpp`、`BoneMasksCodec.cpp`：`ParseBoneMasks`（`gyo.bone_masks` v1），錯誤 `BoneMasksFileCode{BadJson, BadVersion, BadField}`，detail 帶 JSON pointer。
   - `BoneMasksLoader.hpp`、`BoneMasksLoader.cpp`：asset 型別 `bone_masks` 的 loader。
   - `Binding.hpp`、`Binding.cpp`：`MaskWeights`、`BuildMasks`、`SkeletalBinding`（片段序號、每節點的屬性位元、逐節點的遮罩權重）、`Bind`、`CheckCoverage`；錯誤 `BindCode` 5 個。
   - `Evaluate.hpp`、`Evaluate.cpp`：`EvaluateScratch`、`MakeScratch`、`Evaluate`。
3. 文件 `animation.zh-Hant.md`：第 1 節（依賴圖）、第 3、4 節（遮罩檔與兩組錯誤碼）、第 5 節（三條偏離）、新的第 6 節（遮罩檔）、第 7 節（`Bind`、`CheckCoverage`、`Evaluate`）、AN-6～AN-9，AN-5 加姿勢端的守衛。
4. 測試 `tests/common/animation_model`：`gyo_animation_model_tests`（Evaluate 17 案＋量測 1 案〔skip〕、Bind 等 4 案、配置計數 1 案）、`gyo_animation_model_contract_tests`（3 案）；連結由 `gyo_expect_links` 查。自造 8 節點骨架（root、pelvis、leg_l、leg_r、spine、head、hand_l、hand_r）與自造片段。
5. 突變 `tests/common/animation_model/mutations.json`：新的 26 條（id `am-`），見下面「突變」。

## 和宣告不同的地方

照 `animation.zh-Hant.md` 第 5 節，卡片自判、可推翻：

1. `Bind` 收 `MaskWeights`（逐節點權重），`BuildMasks(BoneMasks, skeleton)` 另外做：作者可以不經遮罩檔給權重（M1 設計審查 S3）。
2. 錯誤碼：`BadMask` 一個碼包住 `Model::MaskCode`（`UnknownNode`、`AmbiguousNode`、`BadWeight`），不另設 `UnknownMaskNode`、`BadMaskWeight`（M1 設計審查 S2）；另加 `DuplicateMask`。
3. `MakeScratch(binding)`：宣告沒寫 scratch 怎麼造；照 `MakeFades`／`MakePlan` 的做法。

4. 每次 `Evaluate` 從靜止姿勢開始（宣告沒寫；Bevy 每幀不重設）：姿勢只由 Plan 決定，Match 判命中時從同一個 Plan 重算（設計審查 S1 指出、文件第 5 節補列）。

實作細節（寫在文件第 7.3 節）：疊到堆疊的係數是 1 時直接取累加值（同一個旋轉），單層全權重的姿勢才會逐位元等於取樣（場景 1）。1D 混合照 Bevy 的 Blend 節點：某個屬性只有一支片段有關鍵影格時，Override 取那一支的值、Additive 把另一支當成不動（設計審查 M1、S1 後改；第一版用靜止值參與混合）。**M3 的風險**：現行 `ComposeBody` 用 `Blend(walk, jog)`，若兩支片段有某個屬性只有一邊有關鍵影格，新舊結果會不同；M3 的 Q5 基準比較會量出來，屆時再判。

## 場景 4 的掃描：第一版的上限太鬆

第一版的上限是「1.5 × 片段速度 ＋ 4 × 步長／淡入時間 × 所有姿勢之間的最大距離」，兩種遮罩的最大比值完全相同（淡入 0.584、瞬間 3.63）。逐個切換點檢查後發現，淡入時間 0 時 action 層的切換（出現、換遮罩、消失）都**沒有**超過上限，也就是說這個測試分不出 action 層有沒有淡入。原因有兩個：

1. 自造的 Walk 片段不是循環的（−30°→30° 後直接回到 −30°），循環接縫本身就跳，把「片段速度」撐到每步 1.16 rad。改成來回擺動、頭尾相同的循環片段。
2. 淡入那一項用全部姿勢之間的最大距離。改成每一步只看前 0.2 秒（最長的淡入時間）內出現過的輸入組合，取它們各自單獨播放時、在同一時刻的姿勢距離與速度。

改完後：淡入的掃描最大比值 0.663（就是片段本身的速度，1/1.5）；淡入時間 0 時，**每個**切換點都超過上限，最小 3.12 倍（測試逐個切換點斷言，兩種遮罩各一次）。

## 研究 R3：每個姿勢的取樣數與時間

量測案「measure: samples per pose and the time of one Evaluate」（`--no-skip` 單獨跑）。5 層（base 靜止、gait 1D 混合、aim、淡出中的 action、additive 加參考）：**每個姿勢 7 次取樣**，8 節點時 **約 3.0 µs／次**（3.07、3.01、3.08；RelWithDebInfo，Intel Core i9-9980HK）。宣告第 11 節「未確認」估現行一次約 12 次取樣（研究 R3 引用盤點的 0.44 ms）、新的五層約 9～11 次再加 additive 的參考。這裡的 Profile 是自造的，層的內容和遊戲的五層不同，7 次不能直接和那個估計比；遊戲骨架的節點數不同，M3 在實際骨架上量並和現行比（宣告第 6.1 節 M3 列：≤ 現行的 2 倍）。

## 突變

31 條，31/31 killed（`build/evidence/v8-arch-gyo2-animation-profile/M2b/mutations.log`，主 checkout）。先用探測腳本逐條套用、建置、跑 `cases`，從實際的失敗輸出取 expect，再用 `run_mutations.py` 正式跑。第一輪（26 條）時 `am-masks-version` 的 expect 把 `logged:` 寫在斷言之前（doctest 印在之後），判成 `wrong_failure`，改順序後 killed。

- AN-7／第 7.3 節（23）：`am-rest-not-start`、`am-normalized-not-scaled`、`am-layer-weight-unclamped`、`am-override-layer-weight-ignored`、`am-stack-unbounded`、`am-w-as-one`、`am-full-weight-interpolated`、`am-zero-layer-applied`、`am-accumulate-unnormalized`、`am-total-not-accumulated`、`am-first-total-one`、`am-mask-ignored-override`、`am-keyed-ignored-override`、`am-additive-takes-override`、`am-override-takes-additive`、`am-mask-ignored-additive`、`am-additive-layer-weight-ignored`、`am-keyed-ignored-additive`、`am-baked-not-identity`、`am-blend1d-keyed-first-only`、`am-blend1d-second-ignored`、`am-additive-blend-rest-motion`、`am-override-blend-mixes-rest`。
- 第 7.1 節（5）：`am-bind-nodecount-unchecked`（AN-9）、`am-bind-keyed-translation-dropped`、`am-bind-duplicate-unchecked`、`am-bind-weight-range-unchecked`、`am-bind-weight-count-unchecked`。
- AN-9／第 7.2 節（2）：`am-coverage-ignores-unanimated`、`am-coverage-ignores-bindings`。
- 版本常數（README 第 2 點，1）：`am-masks-version`。
- 為了讓突變有測試能殺，補了幾個測試：兩個遮罩在軟邊重疊（W < 1，分得出有沒有除以 W）、作者手填權重和超過 1 的 Plan 且層權重 0.4（分得出 `min(W, 1)`：係數 ≥ 1 時直接指定，層權重 1 時兩者相同）、additive 層權重 1.7 要夾到 1、`Normalized` 時刻乘片段長度（2 秒的片段 `still` 0.5）；審查後再補 Additive＋1D 混合、同一層 Override→Additive 的淡入、`clip_at` 參考、兩支片段都有關鍵影格的 1D 混合（1D 改成逐屬性取單邊之後，原本的 1D 測試每個屬性都只有一支有關鍵影格，`am-blend1d-second-ignored` 變成存活，靠這個測試殺）。
- **README 第 8 點的上限**：M2b 新增 4 條 DI（AN-6～AN-9）× 5＝20，31 條超過。多出來的是第 7.3 節點名的決定（宣告第 6.6 節列的「累加不除以 W」「疊到堆疊時不取 `min(W, 1)`」「Override 層權重 1 時不覆蓋」「忽略動到的屬性位元」「Additive 層用了 Override 的混合」…），每條抓一個別條抓不到的誤改。合併前核准時說明（和 M2a 的 33 條一起）。
- 不立的（`description` 寫了理由）：AN-6（連結集合由 configure 時的 `gyo_expect_links` 擋）、AN-8（scratch 一次配好、`Evaluate` 只寫它）、`W == 0` 的旋轉仍以係數 0 移動（試過：存活，`Slerp(q, r, 0)` 在這些姿勢上逐位元等於 q，這裡是等價突變；位移的 `Lerp(a, b, 0)` 必等於 a）、同一層 Override 與 Additive 的先後（兩段迴圈對調不是一個替換；由測試守）、`UnknownMask`／`UnknownClip`（拿掉檢查後是中止而不是錯答案；測試逐碼點名）、遮罩檔的 schema 與欄位檢查（合約測試逐個 JSON pointer 點名）。
- 審查 S5：原本的 `am-first-contribution-mixed`（第一個貢獻改成從舊的累加值混過去）語意上等價（係數 w / w＝1），只因捨入不同才被殺；換成 `am-first-total-one`（第一個貢獻的 W 記成 1）。

## 驗證（本機 Intel Mac x86_64）

- `gyo_animation_model_tests` 22 案通過、1 案 skip（量測）；`gyo_animation_model_contract_tests` 3 案通過。
- 完整建置後 `ctest -L 'cpu|shader'`：300/300 通過（審查處置後；log 在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M2b/ctest-cpu.log`）。
- M2a 的 L1（run 48107995692，跑在 `69ad18fa5`）：macos-arm64 success；**windows-x64 failure**（「Build the registered graph and its tests」）：`tests/common/animation/AnimationSupport.hpp:111` 的 `FAIL("no layer " << layer)` 把 `std::string_view` 串進 doctest 的 `std::ostream`，MSVC 在沒有 `<ostream>` 時是不完整型別（C2027，`CompileTests.cpp`、`ResolveAllocationTests.cpp` 編不過）；clang 沒有報。本批在 `AnimationSupport.hpp` 與新的 `AnimationModelSupport.hpp`（同樣的寫法）加 `#include <ostream>`。linux-x64 在記錄時還在跑。M2b 推送後 dispatch 的 L1 是這個修正的驗證，結果記在下一批的 dev_log。

## 後續（不在本批）

1. 讀 JSON 契約的輔助函式（`Object`、`Name`、`Array`…，回 `{message, pointer}`）在 `animation`、`timeline`、`animation_model` 各有一份（設計審查 S8）：共用到 `json` Module，要改 timeline 與 animation，轉主會話記成後續。

## 設計審查與處置

審查者 Opus 5.5／high（唯讀，沒有建置），報告在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M2b/design-review.md`。結論：must 1、should 9、nit 12。

| # | 指摘 | 處置 |
|---|---|---|
| M1 must | baked 參考的 Additive 1D 混合：只有一支片段有關鍵影格的屬性，另一支的靜止值被當成差值疊上去；測試骨架的靜止旋轉全是單位，沒抓到 | **改**：`EntryPose` 在混兩個取樣之前，把 Additive 條目各自沒有關鍵影格的屬性換成參考值（`ReferencePose` 先算）；測試骨架的 spine、head 給非單位的靜止旋轉；加測試「an additive 1D blend…」（baked 與 `same_clip_at` 兩種）與突變 `am-additive-blend-rest-motion` |
| S1 | Override 的 1D 混合用靜止值參與，Bevy 取單邊；每次從靜止姿勢開始也是偏離，都沒寫 | **改**：1D 混合照 Bevy（只有一支有關鍵影格時取那一支的值），突變 `am-override-blend-mixes-rest`；「從靜止姿勢開始」列進文件第 5 節，附理由與代價。審查者認為用靜止值重現 `ComposeBody` 也成立；選 Bevy 的理由是和屬性位元的規則一致（沒有關鍵影格的屬性不是貢獻者），M3 的風險寫在上面 |
| S2 | 不配置的測試沒有正對照 | **改**：同一個測試裡 `MakeScratch` 要被計到 |
| S3 | 同一層 Override 與 Additive 的先後沒有測試 | **改**：加測試「one layer fading from an override rule to an additive one…」；兩段迴圈對調不是一個替換，不立突變（寫進 `description`） |
| S4 | 兩個參考取樣與 `clip_at` 參考沒有測試 | **改**：Additive＋1D 混合的 `same_clip_at` 子案（`referenceCount == 2`）、Additive 測試的 `clip_at` 子案 |
| S5 | `am-first-contribution-mixed` 是等價突變 | **改**：換成 `am-first-total-one` |
| S6 | 缺「W 被當成 1」「層權重 1 時不覆蓋」；「W == 0 仍寫」不立的理由對旋轉不成立 | **改**：加 `am-w-as-one`、`am-full-weight-interpolated`；試立「W == 0 的旋轉仍移動」（存活，等價）與「權重 0 的層不跳過」（被殺，立為 `am-zero-layer-applied`），理由照實寫 |
| S7 | `BoundOf` 的註解把同一次切換算兩份，常數 4 的餘裕沒寫；只是經驗上限 | **改**：註解改成這個排程的 Σ＝2.5 × step / 0.1，4 約留 1.6 倍給沿鏈的 slerp 比弦長多走的部分，寫明是經驗上限、不是證明 |
| S8 | `BoneMasksCodec` 的讀檔輔助函式是第三份複製（animation、timeline），應共用到 `json` Module | **不在本批做，轉主會話記後續**：要改 timeline 與 animation，不是 M2b 的範圍；放 `json` Module 符合依賴方向（`animation` 不能被 timeline 依賴） |
| S9 | 文件第 7.3 節第 5 點、AN-7 沒分 Override／Additive | **改**：隨 M1 一起改 |
| N1 | 「係數 1 時直接取」的符號；NaN 的層權重 | **改**：註解與文件補一句 |
| N2、N3 | 第 7.1 節的檢查順序寫法；誰查遮罩重名 | **改** |
| N4 | `Bind` 的前提 | **改**：註解與文件寫明池裡的片段都通過 `Model::Validate` |
| N5 | `KeyedOf` 用 `=` | **改**：`|=` |
| N6 | AN-7「不改」對 Additive 只是語意上 | **改**：AN-7 分開寫 |
| N7 | Additive 與 1D 的期望值重複了實作的公式 | **部分改**：新的 Additive＋1D 測試加封閉形式的檢查（spine 移動 rise 的一半）；其餘保留（逐節點比 `ApplyAdditive` 的結果，`ApplyAdditive` 本身由 M1 的測試守） |
| N8 | 場景 5 沒比 scale | **改** |
| N9 | `kSwitches` 和 `ScheduleAt` 重複 | **改**：切換點從排程逐步推出，並斷言 12 個 |
| N10 | `Seconds` 的時刻在 `float` 上取模 | **寫明**：文件第 7.3 節列為已知限制（M0 基準要逐位元重現） |
| N11 | clean code：`Mix` 和 model 的函式同名不同義、`EntryPose` 多餘的參數、找遮罩不 `break`、三個屬性各寫一次 | **改**前三項（`MoveToward`、參數拿掉、`break`）；三個屬性各寫一次保留（`LocalTransform` 的三個欄位型別不同，抽象只會多一層） |
| N12 | `CheckCoverage` 的 detail 用空白分隔；`description` 的計數；名字查找綁錯遮罩的突變 | **不改**：節點名來自 FBX，空白分隔只用來給人讀；計數已改寫；綁錯遮罩由 Bind 測試的 `binding.masks[0] == Masks().masks[0].weights` 守，不另立 |

## 時間

估 12 小時（宣告第 6.3 節）。實際時間沒有逐段記錄（未確認）；場景 4 的上限重做是額外的部分，沒有感覺到超過 1.5 倍的跡象。
