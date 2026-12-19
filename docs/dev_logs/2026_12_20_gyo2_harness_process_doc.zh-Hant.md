<!-- batch: v8-arch-gyo2-harness-process-doc -->
# 2026-12-20 流程收到一處（`v8-arch-gyo2-harness-process-doc`）

Owner：「任務卡」harness 調整。分支 `claude/harness-process-doc`（從 origin/master `d7c0a3238` 開）。宣告 [harness-process-doc-declaration.zh-Hant.md](../architecture/target/v2/harness-process-doc-declaration.zh-Hant.md)，主會話 12-20 核准。

## 做了什麼

- **P1 流程文件** `docs/architecture/target/v2/card-flow.zh-Hant.md`（`<!-- spec -->`）：環節與關卡、brief 固定項、設計審查、驗證、合併、做完與後續、失敗退回表、風險 × 驗證器、里程碑、合併順序、工具與環境。批次表的〈每批的設計審查〉〈開卡 brief 的固定項〉〈後續的觸發與開卡〉搬過來，原處留一行指路。記憶的 16 條流程條目照 D7 收進來（對照表交主會話，U4）。
  - 失敗退回表有三列是本批補的（CI 本身、平台其他、合併交互），主會話 12-20 核可。
  - 風險 × 驗證器照現行規則整理；「下段的卡能不能只留動工前核准」標未定（主會話同意）。
- **P2** `tools/rule_paths.json`：規則類路徑的單一來源。
- **P3** `tools/merge_step.py`：`rule-class`、`milestone`、`cold-store` 三個子命令，只讀。
  - 用 #539 之後的 5 個 PR 實跑時，原本「改了帶 guards 突變的 `expect` 就算放寬」讓 #541 也成了規則類。主會話收窄（HANDOFF `-1220-guards-expect-review`）：刪除或拿掉 `guards` 才算規則類；改 `expect`／`find` 列進主會話核對清單。重跑：#540 規則類（刪 3 條），#541 不是（核對 1 條）。
  - `tools/milestones.json` 第一筆是 #539 的 `59df6e32c`（主會話 Q2）。`milestone` 在 `d7c0a3238` 上數到 5/23（#540 #541 #542 #545 #546）。
- **P5** PR 大小門檻 2000 行（additions＋deletions，含文件），超過只要宣告寫明拆不拆。10.1 的 30 個 PR：<500 行 9 個 0 失敗；500～1999 行 9 個中 3 個失敗；≥2000 行 12 個中 9 個失敗。相關、不是因果。時間盒 1.5 h，實際約 0.2 h。
- **P6** `docs/architecture/README.md` 的固定節：草稿交主會話轉圖書管理員（:5、:64、:75 已在 #546 處理）；圖書管理員約定 process-doc 與 resident-trim 合併後動工。
- **P8** 方案第 2 節加 12-20 的進度樹與重估：未開始的四批 36～53 h。
- **P4**（`tools/pr_timing.py`＋token）另一個 PR，不是規則類（主會話 Q1）。
- **P7**（`documents.blocking` 改 true）：等 `resident-trim`、`handoff-split` 合併後做。

## 驗證

- `tests/common/ci` 全過（含 `test_merge_step.py`）。
- 條款突變 `ps-*` 5/5 killed（Mac 本機）。
- 設計審查、純淨審查、敵對式檢查、L1：見下面補記。
