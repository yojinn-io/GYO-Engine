<!-- batch: 2026_12_16_gyo2_render_g3_timeline_render -->
# 2026-12-16 渲染管線線 G3：過場的軌道寫景深（`v8-arch-gyo2-render-g`）

Owner：渲染 G 段的任務卡。分支 `claude/gyo2-render-g-35f83e`，draft PR #525。作者 Opus 5.5／high。宣告：[G 段小宣告](../architecture/target/v2/render-pipeline-g-declaration.zh-Hant.md)第 3 節，實作時的變動在第 3.4 節。

## 前提

- 動工前核准同 G1、G2（使用者 2026-12-16「照建議，都核准」，HANDOFF `v8-arch-gyo2-1216-approve-wave1`）。
- 先例：`timeline_model`（`world_timeline` 與 model 之間的膠水）；種類的口 `RegisterTimelineKind<K>`（`camera.fov` 的寫法）。
- 突變上限 6。估時 4～6 h。

## 做了什麼

- 新 Module `timeline_render`（`engine/modules/timeline_render/`；`config/modules.csv` 一列，`default=no`，依賴 `world_timeline;render;world_render`）：`float` 曲線的種類 `depthOfField.focalDistance`、`depthOfField.apertureFStops`，寫綁定實體的 `DepthOfField`。
- `config/modules.csv` 的 `world_render` 說明跟著 G2 改（motion 相機、`CameraCut`）。
- 文件：[timeline.zh-Hant.md](../architecture/target/v2/timeline.zh-Hant.md) 新第 4.2 節；G 宣告第 3.4 節。

## 測試

- 新 `TimelineRenderTests.cpp`（ctest `timeline_render.module`，`cpu`）3 案：`[tr-kinds]`、`[tr-kind-names]`；`[tr-focal-distance]`、`[tr-aperture]`、`[tr-other-fields]`、`[tr-no-issue]`；`[tr-no-target]`、`[tr-released]`。
- `timeline_model.module`、`world_timeline.module`、`cmake.UnitRegistry`、`cmake.ProjectComposition`、`naming.guard`、`naming.guard_selftest` 全過（`ctest-g3.log`）。`gyo.timeline` 的格式沒動，既有的格式測試不受影響。

## 改判定的檢證

無（既有測試的判定沒改）。

## 突變

`tests/common/world_timeline/mutations.json` 加 4 個，4/4 killed（`mutations-g3.log`）：`tr-focal-name-wrong`、`tr-focal-writes-aperture`、`tr-focal-not-registered`、`tr-aperture-not-registered`。宣告第 3.3 節的「`NoTarget` 時仍寫」「寫入時不看 `writing`」不做：兩者在 `world_timeline` 的 `ApplyKind`／`WriteTracks`，膠水裡沒有這個決定（`wtl-` 突變已有）。

## 沒做／之後

- 第二次的設計審查（Opus／high）與純淨 Code Review（Fable／high）：G2＋G3。
- 過場的產品接上景深：feature-lines 的待開卡（觸發：本 PR 合併）。
