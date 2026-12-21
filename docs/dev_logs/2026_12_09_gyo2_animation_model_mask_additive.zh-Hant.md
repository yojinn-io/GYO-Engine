<!-- batch: 2026_12_09_gyo2_animation_model_mask_additive -->
# 2026-12-09 動畫 Profile 線 M1：逐節點的 additive 與遮罩（`v8-arch-gyo2-animation-profile` M1 `model-mask-additive`）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1 第 2.4 節（`model` 補兩個函式）與第 2.6 節（Additive 條目帶遮罩時用逐節點的權重）。
2. M0 `7eb7896d7` 之後接著做；沒有再 merge `origin/gyo2`（M0 開工時已 merge `0cb66fa35`）。

## 做了什麼

1. `ApplyAdditive(base, motion, reference, weights, out)`：每節點用自己的權重。原本單一權重版的逐節點式子抽成匿名 namespace 的 `Add`，兩個版本共用，所以同一個權重時逐位元相同（測試確認）。
2. `Mask.hpp`／`Mask.cpp`：`MaskSpec{include, exclude, weights}`、`BuildMask(nodes, spec)`、`MaskCode{UnknownNode, AmbiguousNode, BadWeight}`。規則：從 0 開始 → include 子樹設 1 → exclude 子樹設 0 → weights 單點設值（後蓋前）。子樹一趟走完（父在子之前）。
3. `model.zh-Hant.md`：第 4.2 節加逐節點的 `ApplyAdditive`、新增第 4.8 節（遮罩）、第 6 節加 M-18、MD-3 的函式表與守衛。
4. 測試 `tests/common/model/AnimationTests.cpp` 加 13 案（逐節點 additive 4 案、BuildMask 9 案）。
5. 突變 `tests/common/model/mutations.json`：抽出 `Add` 後，`ma-additive-parent-frame`、`ma-additive-reference-ignored` 的 find 換成新的縮排；新增 9 條（`ma-additive-nodes-first-weight`、`ma-additive-nodes-size-unchecked`、`mm-subtree-root-only`、`mm-exclude-ignored`、`mm-ambiguous-first`、`mm-weight-negative`、`mm-weight-above-one`、`mm-weight-nan`、`mm-weight-keeps-larger`），id 前綴 `mm-` 加進 description。

## 和宣告不同的地方

- `MaskCode::AmbiguousNode` 是 M1 加的（宣告第 2.4 節只寫 `UnknownNode`、`BadWeight`）。重名時不知道指哪棵子樹；取第一個的話，節點順序一換遮罩就換。照 `BindByName` 的 `AmbiguousName` 拒收。記為 `model.zh-Hant.md` M-18（卡片自判，可推翻）。M2b 的 `BindFailure` 要多一個 `AmbiguousMaskNode`（或把 `MaskCode` 原樣帶進 detail），M2b 時定。

## 驗證（本機 Intel Mac x86_64）

- `gyo_model_animation_tests`：91 案、492 斷言全過。
- 突變（D184：新的 9 條＋find 在改動範圍的 4 條 `ma-additive-*`）：13/13 killed。log 在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M1/mutations.log`。
- 第一次跑時 4 條是 `no_case`：測試名裡的逗號被 doctest 的 `-tc` 當成分隔。改測試名（不含逗號）後重跑。另 2 條是 `wrong_failure`：expect 沒照 doctest 印出的格式（`REQUIRE_FALSE( … )` 內有空白；`GYO_CHECK_ASSERTS` 印的是 `expected GYO_ASSERT to fail: …`）。改 expect 後重跑，結果如上。
- L1：推送後由 PR 的 CI 跑，結果記在下一批的 dev_log。

## 設計審查與處置

審查者 Opus／high（唯讀），報告在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M1/design-review.md`。結論：沒有 must；`BuildMask` 放 model、子樹寫法、從 0 開始、`AmbiguousNode` 都判合理。

| # | 指摘 | 處置 |
|---|---|---|
| S1 should | 宣告第 2.6 節的貢獻權重是逐節點×逐屬性（「動到」），逐節點的 `ApplyAdditive` 表達不出：參考是 `baked`／`clip_at` 時，`SampleClip` 先把沒有 key 的屬性填成 rest（`Animation.cpp` `SampleClip`），會疊出假的差值。`same_clip_at`（M3 只用這種）沒有問題 | **留給 M2b**，開工前定形狀（審查建議：model 提供「只寫有 key 的屬性」的取樣，或逐屬性權重版），並加「baked＋只有旋轉 key → 位移不變」的測試。逐節點的 `Blend` 在 `Evaluate` 用不上（Override 的累加權重也是逐屬性），宣告「混合在 model」只成立一半，M2b 寫清楚。M1 的函式現在只有測試在用，M2b 要改形狀時代價低 |
| S2 should | `BindFailure` 逐碼對應 `MaskCode` 會變成兩份平行的碼表 | **留給 M2b**：用一個碼包住 `MaskFailure`（detail 帶遮罩名＋內層碼），不逐碼複製 |
| S3 should | `Bind` 只收 `MaskSpec`，作者給的逐節點權重沒有入口 | **留給 M2b**：評估開一個收權重的入口、`BuildMask` 當預設路徑 |
| S4 should | 「全身」只能 include 一個具名的根 | **留給 M2a**：Contract 明寫層的 `mask` 省略＝全 1 |
| N1 nit | `Animation.hpp` 的註解說遮罩是 0 和 1 | 改成「BuildMask 的權重在 0～1」 |
| N2 nit | `model.zh-Hant.md` 4.2 節還寫「呼叫者自己算權重」 | 改成指向 4.8 節 |
| N3 nit | 4.8 節偏離 Bevy 的說明少了極性相反與多群組；「spine 以下排除腿」的例子不對（腿不在 spine 下） | 補兩個衝突點（附 Bevy、Godot 的出處），例子改成「`spine_01` 以下、排除頭」 |
| N4 nit | M-18 補限界與 `FindNode` 反例 | 補上 |

## 時間

估 3 小時（宣告第 9 節），實際約 1.5 小時。
