<!-- batch: v8-arch-gyo2-harness-resident-trim -->
# 2026-12-20 harness-resident-trim：常駐規則的精簡與文件段的兩條上限

宣告：`docs/architecture/target/v2/harness-resident-trim-declaration.zh-Hant.md`（主會話核准；規則文字使用者 12-20 同意）。

## 做了什麼

- 規則文字（`28a744b27`，T1～T7）：
  - `agents/effort-gearbox.md`：xhigh 只在需要調查時用（:11、:35，Q1＝A），刪 :17；切換原則 1 改成「宣告核准後執行」；〈ギアを決める人〉的同意規則併進 navigator〈モデルを決める人〉，這裡只留指路。
  - `agents/navigator.md`：:75 改成「寫進宣告（或計畫），以宣告的核准取得確認」；刪 11-25 的過渡條款；〈モデルを決める人〉改寫成模型與檔位兩者的同意規則。
  - `AGENTS.md` §2 第 7 項加一句（T7）：「コメントは、まず理由を書く。仕様の条番号は、説明の後に索引として付ける。」
- 文件段的上限照方案 10.9 改回兩條（改判定）：
  - `local_check.py` 的 `resident_lines()` 改成 `resident_size()`，回傳 AGENTS 本身的行數與連同匯入的總位元組。
  - `local_check.json` 加 `resident_bytes: 18655`（敵對式檢查的規則文字修正之後重量）；`resident_lines: 60` 改成只算 AGENTS。
  - `harness-hooks-declaration` 3.1、機制台帳的文件段那一列照實改。

## 檢證

- 五點與證據：宣告第 6 節。
- `tests/common/ci` 全部 OK（Mac 本機，374 個）；`harness_hooks_mutations.json` 21/21 killed（新加 2 條）。
- 第一版 `5ccfa2ee1`：L1 run 50638123206 三平台綠；本機檢查 passed（文件段 0 條，Mac 139 s、Linux 1891 s）。
- 敵對式檢查（Opus／high）：blocker 0、should 4、note 6；處置在宣告第 7 節（規則文字 4 處經主會話核可）。修正後 `b3780a0d8`：本機檢查 passed（文件段 0 條，Mac 141 s、Linux 152 s；跑完刪掉 volume `gyo-localcheck-claude-harness-resident-trim`）；L1 run 50641573792 三平台綠，CI gate success。
