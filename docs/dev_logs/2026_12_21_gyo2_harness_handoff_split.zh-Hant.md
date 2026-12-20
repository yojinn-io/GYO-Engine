<!-- batch: v8-arch-gyo2-harness-handoff-split -->
# 2026-12-21 harness-handoff-split：HANDOFF 拆開

宣告：`docs/architecture/target/v2/harness-handoff-split-declaration.zh-Hant.md`（主會話 12-20 核准）。時段：主會話 12-21 00:3x 起不寫 HANDOFF、不合併動 HANDOFF 的 PR，到本卡回報「時段結束」。

## 做了什麼

- `git mv HANDOFF.md handoff-2026-11-14_2026-12-21.zh-Hant.md`，第一行 `<!-- spec -->`、第二行一句封存檔頭，其餘原樣。
- 新 `HANDOFF.md`：入口三行（封存檔在哪、怎麼找決定 id、合併列只寫一行）、`## 現況` 原樣搬、`## 決定（使用者）` 表頭＋本批一列 `v8-arch-gyo2-1220-handoff-split`。「經過」「下一步」拿掉（方案 D1）。
- `v2/README.md:6` 改指兩份。
- #549（`harness-process-doc`）在舊檔「決定」表加的列，由 #549 跟上 master 時自己搬進新 `HANDOFF.md`，不留在封存檔（主會話 12-21）。

## 檢證

- 封存檔去掉前兩行和 base（`47a2a3620`）的 `HANDOFF.md` 用 `cmp` 比對：相同。
- 新 `HANDOFF.md` 的「現況」和拆開前逐行相同（非空 25 行 ≤40）；沒有「經過」「下一步」。
- 讀 HANDOFF 的程式只有 `hint_hook` 與 `local_check`，兩者只讀「## 現況」；沒有程式用行號或錨點讀「決定」「經過」（停止條件 (3) 不觸發）。
- 本批 head 上：
  - `local_check.py` 的文件段：0 條（HANDOFF 現況與封存檔的標記都不報）。
  - `hint_hook.py session-start` 注入的「現況」從新 `HANDOFF.md` 讀到，內容和拆開前相同。
  - `git grep -l -- '<id>' docs/architecture/target/v2/`：`-1216-merge-when-done`、`-1219-merge-grant-to-master`、`-1210-defaults-in-data-all-modules` 都在封存檔找到（第一個在新檔的入口也有）；`-1220-handoff-split` 兩份都有。
- 不跑突變（只改文件）；L1 由 `ci_scope` 判。
