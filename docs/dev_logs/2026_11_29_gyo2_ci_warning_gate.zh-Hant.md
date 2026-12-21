<!-- batch: 2026_11_29_gyo2_ci_warning_gate -->
# 2026-11-29 gyo2 的 L1 警告關卡（`v8-arch-gyo2-ci-warning-gate`）

Owner：「任務卡」CI 警告關卡（由 GYO2 重建主會話開出）。分支 `claude/gyo2-ci-warning-gate`，PR #389（開向 `gyo2`）。作者 Opus 5.5／high；查 GitHub 文件用一個 web-fetch 子 agent（Sonnet／low）。

## 前提

- 決定：HANDOFF `v8-arch-gyo2-ci-warnings-baseline`（C：數警告、跟基準比、有增加才擋）、`v8-arch-gyo2-ci-warnings-maybe-uninit`（5 個 GCC 誤報不處理）。
- 宣告：`docs/architecture/target/v2/ci-warning-gate-declaration.zh-Hant.md`。Q1～Q4 使用者照建議（B／B／B／A，HANDOFF 75bdee29），2026-11-29 在主會話核准動工（575a37c3）。

## 1. 做了什麼

| 檔案 | 內容 |
|---|---|
| `build/ci/common/warning_gate.py` | `check`／`update`。解析規則照 #385 的 `table.py`；鍵是「檔案＋種類」，值是不重複行數（Q1 B） |
| `build/ci/common/warning_baseline.json` | linux-x64 三項（共 5 行），macos-arm64、windows-x64 空 |
| `.github/workflows/cross-platform.yml` | L1 的 `id: warnings` 步驟，在 core 建置之後；數 `build.log`，有 `core-build.log` 就一起數（Q2 B） |
| `tests/common/ci/test_warning_gate.py` | 19 項：三種編譯器的解析、路徑正規化、note／inlined from 不算、基準內外、少於基準、annotation 等級與上限、跳脫、兩份 log 合併、`update` |
| `tests/common/ci/test_workflow_gates.py` | 步驟的條件、命令、位置；基準的平台和 `RELEASE_PLATFORMS` 一致 |

和 `table.py` 不同的三處：

- 路徑先做 `normpath`。#385 修改前的 linux log 裡，`tests/object_fps_pvp/client/../world/WorldTestSupport.hpp:210` 和 `tests/object_fps_pvp/world/WorldTestSupport.hpp:210` 是同一個檔案的同一行，`table.py` 算成兩個，所以附錄 A 的 290 在這裡是 289。
- 只有絕對路徑才轉成 `<std>/…`。相對路徑裡的 `/include/` 不會被誤認成系統標頭。
- 行首的時間戳只去掉 ISO 8601 的形式（`table.py` 是 `^\S+Z `）。

annotation 的上限：官方文件 REST「Check runs」的 `output.annotations` 說明寫每個 step 10 個 warning、10 個 error。宣告初稿憑記憶寫的「每個 job 50 個」，官方文件沒有寫（那份文件裡的 50 是 Checks API 每個請求的上限），已更正宣告。

## 2. 驗證

本機（macOS，Python 3）：

- `python -m unittest discover -s tests/common/ci`：294 項通過。
- 手動突變 4 個，都被 `test_warning_gate.py` 抓到：比較改成 `>=`（5 failures）、拿掉 `normpath`（1）、相對路徑也轉 `<std>`（1）、拿掉 annotation 上限（1）。
- 用已下載的 log 跑 `check`（證據在主 checkout 的 `build/evidence/gyo2-ci-warning-gate/`）：

| log | linux-x64 | macos-arm64 | windows-x64 |
|---|---|---|---|
| gyo2 run 46233816164（基準） | exit 0，新增 0、基準內 5，5 個 `::warning` | exit 0，0 | exit 0，0 |
| #385 修改前（run 46178965547） | exit 1，新增 284、基準內 5 | exit 1，新增 27 | exit 1，新增 29 |

L1：

| run | head | linux-x64 | macos-arm64 | windows-x64 |
|---|---|---|---|---|
| 46268289935（PR 分支） | `26a6747a` | 綠；5 個 `::warning`（基準的 5 個） | 綠；沒有編譯警告的 annotation | 綠；沒有 annotation |
| 46268292428（驗證分支 `claude/gyo2-ci-warning-gate-probe`） | `d3d51e44` | 紅，失敗在 `Compare compiler warnings with the baseline`；`::error` `Executor.cpp:47` `-Wunused-variable`，加上 5 個 `::warning` | 紅，同一步；`::error` `Executor.cpp:47` `-Wunused-variable` | 紅，同一步；`::error` `Executor.cpp:47` C4189 |

- 驗證分支只有一個 commit：在 `engine/ecs/kernel/src/Executor.cpp` 的 `WorldExecutor::Attach()` 加一個沒用到的 `int`。驗完已刪掉遠端與本機分支，PR 裡沒有它。
- 沒有檔案連結的警告（`<std>/…`），GitHub 把 annotation 掛在 `.github`；訊息開頭有檔案:行，看得出是哪一個。
- macos 的 notice 是 GitHub 自己的（macOS arm64 runner 排隊），不是這個步驟出的。

## 3. 之後怎麼用

- 新警告：能修就修。決定不修時，同一個 PR 用 `python build/ci/common/warning_gate.py update --baseline build/ci/common/warning_baseline.json --platform <平台> --root <checkout> --log <L1 的 build.log> [--log <core-build.log>]` 更新基準，補上 `reason`，PR 說明寫為什麼不修。
- step summary 寫了「基準可以調低」時，誰都可以順手調低（Q3 B，不強制）。
- runner image 換了 GCC 版本時，`<std>/c++/14/…` 會變成新的鍵，L1 會紅，當天由處理 image 的卡更新基準。
