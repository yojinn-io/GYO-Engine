<!-- batch: old-architecture-target-v2 -->
# 合併前核准：移動後卡頓、VRAM 暴增——SDL 升到 3.4.22（`v8-arch-gyo2-move-stutter`）

更新：2026-12-13。**狀態：修正、審查、使用者試玩、Linux 完整重跑都完成，交使用者核准。合併要使用者另外說「合併」。**

決定：HANDOFF `v8-arch-gyo2-1211-move-stutter-sdl-upgrade`（使用者原話「如果SDL 有修好，就直接升級到 最新版本就好。」）。主機特例：HANDOFF `v8-arch-gyo2-1211-pr488-linux-host-exception`（這次沒有用到，見第 4 節）。dev_log：[2026_12_11_gyo2_move_stutter_sdl_metal_fence.zh-Hant.md](../../../dev_logs/2026_12_11_gyo2_move_stutter_sdl_metal_fence.zh-Hant.md)。PR：yojinn-io/GYO-Engine#488（base `gyo2`）。

要你定的三件：

1. **第 2 節**：判定的變更（改判定的檢證）——`sdl_window` 的兩個 test case。
2. **第 3 節**：新的 `sdl_gpu.fence_reuse` 不配突變。
3. **第 4 節**：Linux 完整重跑的判讀——工具判 NOT VALID，判讀為「沒有 #488 造成的回歸」。

---

## 1. 改了什麼

- **原因**：SDL 3.4.0 的 Metal 後端重用池子裡的 fence，並把完成旗標設回 0（`METAL_INTERNAL_AcquireFence`）。GPUDevice 每幀先看 fence、讀到做完就放掉，接著才拿新的 command buffer。結果舊的 command buffer 永遠讀不到做完，它引用的資源不歸還，SDL 每幀的 cycle 都新配一份。
  - 觸發條件：全螢幕（Direct）、vsync 關、幀率高過螢幕更新率，三個都要有。
  - 12-05 的基準 `6dbfe43d1` 同樣會爆，不是近期合併帶進的回歸。
- **修正**：SDL 3.4.0 → 3.4.22（上游五個 Metal fence 修正 commit，3.4.18 起才收齊）。
  - 改動：`plugins/sdl/CMakeLists.txt`、shader 工具的主機 SDL。
  - 補丁：兩個已被上游收錄，拿掉；`gyo-cocoa-ime-composing-keydown` 保留。
  - 連帶：3.4.22 的 Windows 輸入法位置改成 code point，`sdl_window` 的 UTF-16 換算整個拿掉。3.4.22 起 dummy driver 拒絕 `SetWindowResizable`，測試照第 2 節改。
- **修前修後**（全螢幕、vsync 關、一邊移動一邊量）：
  - 修前：5 秒到 7,150 MB，撞上限。
  - 修後：30 秒內最多 +452 MB，平穩。
  - 使用者實機試玩：「這個沒問題了。」（2026-12-11）

## 2. 判定的變更（改判定的檢證）

詳細的五點在 dev_log〈改判定的檢證〉。

1. **`sdl_window: the input method's positions become bytes of the composition`**
   - 緩的面：拿掉 UTF-16 換算與「依 video driver 選單位」的斷言。3.4.22 所有後端都給 code point，這兩種換算不再有對象（各後端的檔名與行號在 dev_log）。
   - 緊的面：BMP 以外的字元算一個 code point，新增斷言與突變 `sw-ime-codepoint-as-byte`。
2. **`sdl_window: the requests reach SDL a frame later, only when they change`**
   - 緩的面：不再送 `resizable = false` 的請求。dummy 本來就看不到效果，3.4.22 起還會回「不支援」。
   - 由誰繼續守：不能縮放的視窗由 `[sw-settings-not-resizable]` 守；被拒絕的請求由新增的 test case `a request SDL refuses …` 與突變 `sw-request-refused-not-counted` 守。

## 3. `sdl_gpu.fence_reuse` 不配突變

- 這個 test 守的是「我們連結的 SDL 會把做完的幀收回」，保護對象是 SDL 這個依賴，不是我們的程式。
- 所以沒有我們程式裡的突變可以對應。拿 3.4.0 跑，它會失敗（32 個 buffer，門檻 4），這就是它的紅燈證據（`fence-reuse-sdl3.4.0.txt`）。

## 4. Linux 完整重跑（D184，範圍 A）的判讀

- head `fd0b9265d`（已合入 gyo2 `046638f16`），148 條。
- 全部經 `docker --context gyo-linux`：沒有 bind mount、沒有 `--device`。這在一般規則的範圍內，主會話判斷用不到宿主機特例，由主會話放行。
- 工具判 NOT VALID，三個原因都不是 #488 的程式造成的：
  1. **GPU 126 條：125 killed，1 survived**。`sdlg-ml-not-wired` 在 Linux 上是等價突變（`KeepComposited` 在非 Metal 上回 `NotApplicable`，等於預設值），只有 macOS 殺得掉；目錄缺 `platforms`。沒有跑 classify，因為等價可以從程式碼確定。
  2. **視窗 20 條：基準失敗**。原因是工具對所有 runner 都設 `SDL_VIDEODRIVER=x11`，蓋掉了測試的 dummy driver（對照：x11 時失敗，dummy 時通過）。照 L1 的環境重跑：**20/20 killed**。
  3. 只分到 Linux 上跳過的 d3d12 兩條的那兩段，被判成 0/0。
- 合起來：Linux 上能跑的 146 條，145 killed，1 條是 Linux 上的等價突變。2 條 `d3d12-point-fallback-*` 只能在 Windows 跑。
- 證據：主 checkout `build/evidence/pr488-full-fd0b9265d/`。工具的兩件與目錄的一件已經記進〈後續小事〉（gyo2 `2b8da6f5b`）。

## 5. 審查與驗證

- **純粹 Code Review**：Opus／high（普通功能，照 12-09 的試行規則不用 Fable）。
  - 採用 1、3、4、5（新增 refused 的 test case 與突變、`FenceReuseTests` 的定位、具名常數、RAII）。
  - 不採用 2、6 和 4 的反向斷言，理由在 dev_log〈審查〉。
- **L1**：
  - `fd5dcae8e` 三平台綠（run 48618742741）。
  - 合入 D3 之後的 `fa4c2d91d` 三平台綠（run 48692597330）。
  - 合入 gyo2 之後的 head：見第 7 節。
- **D3D12 的疑慮：沒有證實**。從原始碼讀起來，D3D12 後端還是同樣的結構，但 `sdl_gpu.fence_reuse` 在 Windows L1（WARP）上通過。

## 6. 後續（不在本線）

| # | 內容 | 觸發條件 |
|---|---|---|
| 1 | D3D12 是否有同樣的洞：在實機的 D3D12（不是 WARP）上，用全螢幕、vsync 關跑一次 | 下一次 Windows 實機量測，或 Windows 回報卡頓 |
| 2 | `D3d12UploadReach` 在 3.4.22 上可能可以拿掉 | 下一次改 `GPUDevice.cpp` 的 D3D12 上傳 |
| 3 | macOS 的 L1 不跑 gpu 測試，Metal 上的回歸只有本機測得到 | 下一次升 SDL，或改 Metal 相關程式 |
| 4 | 工具的 `SDL_VIDEODRIVER=x11`、0/0 判定；目錄缺 `platforms` | 已記進〈後續小事〉（`2b8da6f5b`） |

## 7. 合併前的最後狀態

- head：見主會話轉交的訊息（推送本頁之後的 commit）。
- L1：同上。`fd0b9265d` 的 L1 被之後的推送取消，最後的 head 要重新確認。
