<!-- batch: 2026_12_16_gyo2_mouse_sensitivity -->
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

## 審查（範圍 `a230059f2..659f4b162`）

兩份都在背景跑、沒有 build。設計審查（`general-purpose`，Opus 5.5／high，給宣告＋diff）：blocker 0、should 1、nit 8。純淨 Code Review（`pure-code-reviewer`，Opus 5.5／high；遊戲層不用 Fable，和實作同模型）：沒有 bug，七點。

| 指摘 | 處置 |
|---|---|
| 設計 S1：檔案的「有限正數」用 double 判，轉 `float` 後 `1e39` 成 inf（yaw／pitch 變 NaN 送到 Match）、`1e-50` 成 0 | 採用：判定改用轉成 `float` 後的值（同 `data::Positive`），`ClientSettings` 仍存 `double`（0.55 往返、檔案文字不變）；`[pvp-settings-sensitivity-bad]` 加 `1e39`、`1e-50`；突變 `pvp-ms-decode-float-overflow` |
| 設計 N3：`[controls-sensitivity-pitch]` 沒有突變用到 | 採用：突變 `pvp-ms-controls-pitch-unscaled` |
| 設計 N7、純淨 7：`ReadControls` 參數行過長 | 採用：換行 |
| 設計 N1：宣告 4.5 寫「往下挪」，實際是面板加高、各列上移 | 記進合併前核准頁第 2 節 |
| 設計 N6：`horizontal_slider` 產品已在 `pvp_game.json` 當讀取進度條用（不可互動） | 記進核准頁第 2 節；本卡是產品第一次用可互動的滑桿 |
| 設計 N2：沒測「設定頁適用 → 遊戲 World」整條 | 不補：中間的 `CarryOver<ClientSettings>` 由既有 `[pvp-settings-carried]` 守 |
| 設計 N4、純淨 4：檔案值超出滑桿範圍時，畫面顯示夾住的值，按一次方向鍵會跳回範圍內 | 不改（宣告 4.3 刻意接受：只有手改檔案才會遇到）；列進核准頁待開卡，歸設定頁重整卡 |
| 設計 N5：量化的浮點誤差寫進檔案（如 `0.9500000000000001`） | 不改：根源在 Engine `QuantizeSlider`，畫面兩位小數看不到 |
| 純淨 1：寫入端（`SettingsActions`）沒檢查，範圍只靠 UI 文件的 `minimum` | 不改：payload 型別由 UI 載入時驗證（`UiValidation.cpp:465-486`），範圍是 UI 文件的；在寫入端加檢查是防誤用的守衛（AGENTS §3）。核准頁第 3 節說明 |
| 純淨 2：設定值放進逐幀的 `ControlsFrame` | 不改：宣告 4.4 核准的形；每幀帶入不留要同步的狀態。核准頁第 3 節說明 |
| 純淨 3：`present::ClientView::Turn` 沒有產品呼叫者 | 已在〈後續小事〉（主會話 2026-12-16 判） |
| 純淨 5：測試用 Tab 次數綁焦點順序；純淨 6：UI 版面是絕對座標 | 不改（既有寫法、Engine 的現況）；列進核准頁待開卡，歸設定頁重整卡 |
| 純淨 7：turn 測試的 `Frames(20)` | 不改：同 `:641` 既有的轉向測試 |

## 驗證

證據在主 checkout `build/evidence/v8-arch-gyo2-mouse-sensitivity/`。

- **本機**（Intel macOS，preset `test`，`a7d5515f1`）：完整建置 exit 0，`object_fps_pvp` 的檔沒有警告；`ctest -R "^object_fps_pvp\." -L cpu -j 4` 10／11，`object_fps_pvp.world` 逾時（120 s；當時本機負載約 154，其他卡的建置與突變同時在跑）。world 單獨重跑通過（106 s）。world 測試不碰本卡改的檔。新加的兩個 client 案例與 logic 案例單獨跑也通過（logic `PvP controls*` 15／15；client `client: settings*` 5／5）。
- **設定頁截圖**：沒做。Client 是沒有 bundle 的執行檔，computer-use 的背景 app 工具找不到它；全螢幕控制要使用者核准。`--frames 30` 啟動正常結束（exit 0）；設定頁的文件能讀、`settings` canvas 能顯示，由 `[pvp-settings-shown]` 確認。使用者定不截圖（A，HANDOFF `v8-arch-gyo2-1216-521-no-screenshot`）：全螢幕控制會佔住使用者的滑鼠鍵盤；下次開遊戲時順便看，有問題再開小修。
- **突變範圍 A**（新 10＋既有 14）：
  - 既有 14 條：`find` 在改動範圍內的 `pvp-take-not-spent`；`cases` 涵蓋被改 Tab 次數的三個設定頁測試的 `pvp-settings-*` 12 條與 `pvp-character-not-shown`（`client:*`）。
  - 第一次本機跑到一半，因主會話要求本機讓出（使用者要用機器）而停掉，沒有結果；停掉後 `git status` 乾淨。
  - 恢復後（主會話要求 ninja -j4、突變一次一條）：24 條的基準線 `client:*` 逾時（整個 client 測試在負載下超過執行器時限）。`pvp-character-not-shown` 改由 Linux 完整重跑（它在 `ClientWorld.cpp`，在那 260 條裡），本機跑其餘 23 條：**23／23 killed**（`mutations-rangeA.log`，`CMAKE_BUILD_PARALLEL_LEVEL=4`）。跑完 `git status` 乾淨。
- **L1**：run 49754441047（`a7d5515f1`，手動 dispatch）：linux-x64、macos-arm64、windows-x64 都 success，CI gate success。
- Linux 完整重跑（`docker --context gyo-linux`，`container_run.py`，head `3e54247a4`，base `8fa37a653`，改動檔案上的 260 條）：**VALID，260／260 killed**（survived 0、wrong_failure 0、stale 0；object_fps_pvp 258、performance_overlay 2；兩段各 2 CPU／4 GiB，seed 4 CPU／8 GiB，主機 16 CPU）。`3e54247a4` 之後只改了文件。證據：主 checkout `build/evidence/v8-arch-gyo2-mouse-sensitivity/linux-full/summary.{json,txt}`；容器與 volume 已清除。每條平均秒數：client tests 86、logic tests 3。
