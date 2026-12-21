<!-- batch: v2-mouse-sensitivity -->
# 合併前核准：滑鼠靈敏度（`v8-arch-gyo2-mouse-sensitivity`）

更新：2026-12-16。**狀態：等合併前核准。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#521](https://github.com/yojinn-io/GYO-Engine/pull/521)（draft，base `gyo2`）。宣告：[mouse-sensitivity-declaration.zh-Hant.md](mouse-sensitivity-declaration.zh-Hant.md)（動工前核准：HANDOFF `v8-arch-gyo2-1216-approve-521-522`，使用者原話「照建議，都核准」）。dev_log：[2026_12_16_gyo2_mouse_sensitivity.zh-Hant.md](../../../dev_logs/2026_12_16_gyo2_mouse_sensitivity.zh-Hant.md)。

主選單 →「設定」多一列「マウス感度」滑桿（0.10～3.00，預設 1.00＝原本的手感），按「適用」生效並存進 Client 設定檔。舊設定檔照讀（沒有這一項時是 1.00）。要你看的是第 2 節的出入、第 3 節「審查提出、我建議不改的」、第 4 節的待開卡。

## 1. 做了什麼

- **設定檔**：`ClientSettings::mouseSensitivity`（`double`，預設 1）。`EncodeSettings` 一律寫 `"mouseSensitivity"`；`DecodeSettings` 沒有這一鍵時是 1，有但轉成 `float` 後不是有限正數（`0`、負數、`1e39`、`1e-50`、非數值）時整份判壞，和其他欄位的規則一樣。版本仍是 1。
- **視角**：`ControlsFrame::mouseSensitivity`（預設 1）；`Controls::Apply` 用 `MouseRadiansPerCount × mouseSensitivity` 轉 yaw／pitch；`ReadControls` 每幀從 `Res<ClientSettings>` 填入。
- **設定頁**：`pvp_menu.json` 的 `settings` canvas 加 `horizontal_slider`（0.10～3.00、步進 0.05、兩位小數；鍵盤左右鍵也能調），`focus_order` 跟著加。`SettingsActions` 收滑桿的數值放進編輯中的設定，和其他四項同樣按「適用」生效並存檔。
- 沒有改 Engine 與 Module。

## 2. 和宣告的出入

| 處 | 宣告 | 實際 | 理由 |
|---|---|---|---|
| 4.2 判壞的條件 | 「不是有限的正數」 | 轉成 `float`（controls 實際用的型別）後不是有限正數 | 設計審查 S1：`1e39` 是有限的 double，轉 float 成 inf，yaw／pitch 變 NaN 送到 Match；`1e-50` 轉 float 成 0、視角不轉。照既有的 `data::Positive`；`ClientSettings` 仍存 `double`，檔案文字不變 |
| 4.5 版面 | 「下方各列與面板往下挪」 | 面板改成 y 32、高 656，各列往上移 | 往下挪會超出 720 的設計畫布 |
| 5 突變 | `Controls::Apply` 的 yaw／pitch 兩處 | 倍率先收成一個變數；另加只漏 pitch 的突變、`float` 溢位的突變，共 10 條 | 設計審查 N3、S1 |
| 5 畫面截圖 | 本機開 Client 截設定頁 | **使用者定不截圖（A）** | 2026-12-16 使用者「照建議，選 A，下一個」（HANDOFF `v8-arch-gyo2-1216-521-no-screenshot`）。理由：設定頁的文件與滑桿已由 `[pvp-settings-shown]` 確認；全螢幕控制會佔住使用者的滑鼠鍵盤。使用者下次開遊戲時順便看，有問題再開小修 |
| 2 現況 | 「產品還沒用過 `horizontal_slider`」 | `pvp_game.json` 已把它當讀取進度條用（不可互動） | 設計審查 N6；本卡是產品第一次用可互動的滑桿 |
| 2 現況 | 測試用到常數的地方列了三處 | `ClientTests.cpp` 另有 9 處直接寫字面值 `0.0025F` | 都在預設 1 下跑、不受影響；列進第 4 節 |
| 5 既有測試 | 「判定不改」 | 判定一條沒改；三個設定頁測試的 **Tab 次數**跟著焦點順序加一 | 焦點順序多一個元素；這是操作步驟，不是判定，所以沒寫五點檢證 |

估時 4.5 h、停止門檻 6.75 h：實作與審查沒有碰到。本機的突變、測試曾因主會話要求讓出本機而停掉一次（等待時間不計入）。

## 3. 審查提出、我建議不改的

兩份審查：設計審查（Opus 5.5／high）blocker 0、should 1（已採用，第 2 節）；純淨 Code Review（`pure-code-reviewer`，**Opus**／high，遊戲層不用 Fable、和實作同模型）沒有 bug。逐項處置見 dev_log〈審查〉。下面幾項我建議不改：

**3.1 寫入端（`SettingsActions`）沒檢查，範圍只靠 UI 文件的 `minimum`**（純淨審查第 1 點）
- 審查擔心：有人把 UI 文件的 `minimum` 改成 0，就能存出讀不回的檔案，連帶整份設定作廢。
- 建議不改：滑桿的範圍是 UI 文件的資料，payload 的型別由 UI 載入時驗證（`engine/modules/ui/src/UiValidation.cpp:465-486`）。在寫入端再檢查一次，是防「文件寫錯」的守衛（AGENTS §3「誤用を防ぐためのガードは足さない」）。

**3.2 靈敏度放在逐幀的 `ControlsFrame`，不是 `Controls` 自己的設定**（純淨審查第 2 點）
- 審查的建議：`Controls` 加 setter，或放進 `ControlsSettings`，只在設定改變時推一次。
- 建議不改：這是宣告 4.4 核准的形。每幀帶入，`Controls` 不留一份要同步的狀態，「適用」後下一幀就生效。`ControlsSettings` 是 `controls/controls.json`（遊戲資料）讀出來的，玩家的偏好放進去會把兩種來源混在一起。

**3.3 檔案的值超出滑桿範圍時，畫面顯示夾住的值**（設計審查 N4、純淨審查第 4 點）
- 例：手改設定檔寫 `7.5`，設定頁顯示 `3.00`、實際是 7.5；按一次方向鍵會跳回 2.95 或 3.00。
- 建議照舊：宣告 4.3 刻意讓檔案接受任何正數（AGENTS §1.10），只有手改檔案才會遇到。要怎麼呈現範圍外的值，交給設定頁重整卡（第 4 節）。

**3.4 量化的浮點誤差寫進檔案**（設計審查 N5）
- 例：`0.9500000000000001`。畫面顯示兩位小數，看不到；根源在 Engine 的 `QuantizeSlider`，不在本卡範圍。

## 4. 待開卡清單（不擋合併）

| 項 | 出處 | 觸發條件 |
|---|---|---|
| 暫停頁也能調靈敏度、X／Y 分開、反轉 Y；範圍外的值怎麼顯示（3.3）；測試改用「依 id 移焦點」的 helper，不數 Tab（純淨審查第 5 點）；設定頁改用排版容器，不手排座標（純淨審查第 6 點，Engine UI 目前沒有 vertical stack） | 宣告第 7 節（主會話判併入）、本卡審查 | 設定頁重整＋開發者模式卡開卡時（gyo2 搬到 master 之後，且 #500 已合併；`feature-lines.zh-Hant.md` 遊戲流程線的待開卡） |
| `present::ClientView` 沒有產品呼叫者；`MouseRadiansPerCount` 定義在 `HitFeedback.hpp`（純淨審查第 3 點建議移到 `Controls.hpp`） | 宣告第 7 節（主會話判進〈後續小事〉）、純淨審查第 3 點 | 下一次動 `present/HitFeedback.cpp` 或 `PlaceCamera` 的批；或下次 object_fps_pvp 的純淨 Code Review |
| `ClientTests.cpp` 有 9 處直接寫 `0.0025F`，和 `MouseRadiansPerCount` 重複 | 本卡實作時發現 | 同上一列（一起改成用常數） |

## 驗證

證據在主 checkout `build/evidence/v8-arch-gyo2-mouse-sensitivity/`。細節見 dev_log〈驗證〉。

- **本機**（Intel macOS，preset `test`，`a7d5515f1`）：建置 exit 0，沒有警告；`object_fps_pvp` cpu 測試 11／11（world 在負載約 154 下逾時一次，單獨重跑通過）。
- **突變範圍 A**（本機）：23／23 killed。第 24 條 `pvp-character-not-shown`（`client:*`）的基準線在本機負載下逾時，改由 Linux 完整重跑涵蓋。
- **L1**：run 49754441047（`a7d5515f1`）：linux-x64、macos-arm64、windows-x64 都 success，CI gate success。之後的 commit 只改 docs。
- **Linux 完整重跑**（`docker --context gyo-linux`，`container_run.py`，head `3e54247a4`，改動檔案上的 260 條）：**VALID，260／260 killed**（survived 0、wrong_failure 0、stale 0；object_fps_pvp 258、performance_overlay 2；兩段各 2 CPU／4 GiB，seed 4 CPU／8 GiB，主機 16 CPU）。`3e54247a4` 之後只改了文件。證據：主 checkout `build/evidence/v8-arch-gyo2-mouse-sensitivity/linux-full/summary.{json,txt}`；容器與 volume 已清除。
