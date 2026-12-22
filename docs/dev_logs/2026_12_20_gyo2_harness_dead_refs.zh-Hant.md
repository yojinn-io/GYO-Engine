<!-- batch: v8-arch-gyo2-harness-dead-refs -->
# 2026-12-20 斷參照與規則文字（`v8-arch-gyo2-harness-dead-refs`）

Owner：任務卡 `harness-dead-refs`（GYO2 主會話開）。分支 `claude/harness-dead-refs-8089aa`，開向 `master`，基礎 `907740ff9`（#528 合併後）。實作 Opus 5.5／medium。宣告：[harness-dead-refs-declaration.zh-Hant.md](../architecture/target/v2/harness-dead-refs-declaration.zh-Hant.md)。

## 前提

1. 規格：`harness-adjustment-proposal.zh-Hant.md` 第 2 節 `harness-dead-refs` 列、第 3 節標 `dead-refs` 的列、M3、D5。
2. 使用者 12-19 定 U1（常設授權延伸到 master，規則類 PR 除外）；AGENTS §4 還寫「只有『合併』」，這批補上。
3. 停止條件：正確指向要改規則的意思才寫得通 → 那一處停，交主會話。

## 做了什麼

- **規則文字**：AGENTS §4 第 1 項照 U1 改；`navigator.md:27` 的例子換成 `pure-code-reviewer`（D6）；`navigator.md:53-54` 照 U2 改成「機構級 Fable，其他 Opus，報告寫理由」；`pure-code-reviewer.md` 刪 `model: fable`，本文改指 navigator；批次表〈每批的設計審查〉的模型說明照 D3。
- **斷參照**：`tests/common/mutation/README.md` 的 §14.x 改指 navigator 的検証者、刪第 5 項與「（AGENTS §3）」，另刪第 19 行的「AGENTS §2」（舊 §2 的「観測された Pressure」，現行 §2 意思不同）；第 5 項刪掉後不重排編號（第 7、8 項引用項號）。健檢兩份 README 刪舊 §11、§13；文件健檢 README 的 §15 改指批次表〈開卡 brief 的固定項〉。`docs/architecture/README.md` 改 `:5`（AGENTS 沒有指過來）、`:64`（§7 → §1 第 8 項）、`:75`（kernel 計畫改成「已結束、參考」）。三個測試檔的註解：§14、§14.3 → §2-5；§7（合成 Test Data，已刪）刪引用。
- **掃描**：`git grep -P 'AGENTS(\.md)?\s?§\s?(1[0-6]|[5-9])(?![0-9])'` 命中 322 檔；D5 範圍內的路徑另用腳本對樹檢查。分類見宣告第 3.3 節。
- **U2 試行結果**：子 agent（Opus／medium，唯讀）整理 12-09～12-20 的純淨審查 67 輪；本卡抽查 6 列與核准頁一致。結果見附件 `harness-dead-refs-u2-trial.zh-Hant.md`；判定寫 R3（宣告第 4 節）。

## 沒做的（交主會話）

- 現行設計文件引用舊 AGENTS 節（約 21 檔、55 行，宣告第 3.3 節）：逐行要判「換成 §1 的哪一項」或「刪引用」，碰停止條件。`docs/checkup/documentation/README.md:16` 的「規則的遵守」例子全是舊節，要照現行規則重寫，屬規則內容。
- `effort-gearbox.md:28,39` 的「事前宣言の停止条件」沒有寫法說明（方案 C2）：不是路徑斷，寫法說明屬 `harness-process-doc`。

## 驗證

- 突變：不跑（只改註解與文件，`-1217-mutation-principle` 三種都是 0）。
- L1：PR 上跑（三個測試檔的註解讓 `ci_scope` 判成非只改文件）。
- 敵對式檢查（Opus／high，只給 diff 與方案第 3 節的表）：blocker 0、should 7、nit 7。修了漏掃的兩處（反引號形式、§1～§4 的舊引用）、`README:64` 改成刪引用（§1-8 不講複製）、U2 子統計照表重算；`navigator.md:64` 交主會話，主會話判在本 PR 改；批次表 brief 固定項「合併與分支」也改指 AGENTS §4；舊 AGENTS 節的設計文件引用交圖書管理員（〈後續小事〉）。處置表在宣告第 8 節。

## 教訓

- 方案給的掃描式只抓 §5～§16、且不容許反引號；節號仍存在但意思換掉的舊引用（§1～§4）掃不到，要逐條看。
