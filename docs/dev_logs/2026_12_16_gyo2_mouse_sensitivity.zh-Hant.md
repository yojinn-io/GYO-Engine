# 2026-12-16 滑鼠靈敏度（`v8-arch-gyo2-mouse-sensitivity`）

Owner：Object_FPS_PVP（GYO2 主會話開的任務卡）。分支 `claude/gyo2-mouse-sensitivity-11add8`（開向 `gyo2`，draft PR #521）。模型／檔位：實作 Opus 5.5／high。

## 為什麼

聯機測試回報滑鼠靈敏度要能調；視角轉速是寫死的 `MouseRadiansPerCount = 0.0025F`，設定頁沒有這一項。範圍 B：本卡只在現有設定頁加一項，設定頁重整與開發者模式排到 gyo2 搬 master 之後（HANDOFF `v8-arch-gyo2-1216-settings-scope-b`）。

## 宣告與核准

宣告：[mouse-sensitivity-declaration.zh-Hant.md](../architecture/target/v2/mouse-sensitivity-declaration.zh-Hant.md)。上段（Client 設定檔是資料格式）。主會話判第 7 節兩項的去處（`19d6c659a`）。動工前核准（2026-12-16，HANDOFF `v8-arch-gyo2-1216-approve-521-522`，使用者原話「照建議，都核准」）。估時 4.5 h，停止門檻 6.75 h。

## 實作（2026-12-16）

`git merge origin/gyo2` → `a230059f2`，沒有衝突。

- 設定檔：`ClientSettings::mouseSensitivity`（`double`，預設 1）；`EncodeSettings` 一律寫 `"mouseSensitivity"`；`DecodeSettings` 缺這一鍵時留預設，有但不是有限正數時整份判壞。版本仍是 1。
- 視角：`ControlsFrame::mouseSensitivity`（預設 1），`Controls::Apply` 用 `MouseRadiansPerCount × mouseSensitivity`；`ReadControls` 每幀從 `Res<ClientSettings>` 填入。
- 設定頁：`pvp_menu.json` 的 `settings` canvas 在「パフォーマンス表示」與「適用」之間加 `horizontal_slider`（`mouse_sensitivity`，0.10～3.00，步進 0.05，兩位小數；顏色用既有的 `backdrop`／`accent`／`text`），`focus_order` 跟著加；面板改成 y 32、高 656，各列上移以放下一列。`ShowSettings` 寫數值綁定，`SettingsActions` 收 `pvp.mouse_sensitivity` 的數值。
- 既有測試：三個設定頁測試的 **Tab 次數**跟著焦點順序加一（`the sizes offered in turn…` 在「パフォーマンス表示」後多按一次 Tab、`the start's settings…` 5→6、`the resolution is physical…` 4→5）。斷言一條都沒改；這是操作步驟，不是判定。
- 宣告第 2 節漏列：`ClientTests.cpp` 另有 9 處直接寫字面值 `0.0025F` 換算滑鼠量（本卡加測試後的行號 `:641`、`:1616`、`:1721`、`:5311`、`:5316`、`:5342`、`:5350`、`:8089`、`:8276`），都在預設倍率 1 下跑，不受影響；本卡不改（和常數重複一份，記進合併前核准頁的待開卡）。

## 驗證

（實作後補上：本機測試、突變、L1、Linux 完整重跑。）
