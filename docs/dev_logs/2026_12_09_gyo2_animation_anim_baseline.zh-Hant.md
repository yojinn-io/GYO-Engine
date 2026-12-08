# 2026-12-09 動畫 Profile 線 M0：現行第三人稱姿勢的基準（`v8-arch-gyo2-animation-profile` M0 `anim-baseline`）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1（`df7681272`）。使用者 2026-12-08 動工前核准（HANDOFF `v8-arch-gyo2-approve-462`）。
2. M0 的任務：在任何改動之前，把現行 `ComposeBody`／`PoseBody` 的結果存成基準，供 M3～M5 比對（宣告第 6.1、8 節）。
3. 開工前 merge `origin/gyo2` `0cb66fa35`（`36879b65a`）。

## 做了什麼

- **`tests/object_fps_pvp/world/AnimationBaselineTests.cpp`（新）**，兩個測試案：
  - 「poses match the baseline」：24 個情境 × 4 個組（角色、`nailer_v2`、`patchwood_ak`、`fists`）× 1～2 個時刻，共 172 筆。每筆用 `PoseBody` 擺姿勢，和 `data/animation_baseline.json` 比：
    - **選擇**：`ResolveActions` 的結果（下半身、上半身、時刻、俯仰、垂手、開槍片段的序號）、idle 的秒數、步態相位必須**完全相同**；每個 role 用到的片段名稱也必須完全相同。
    - **姿勢**：77 個節點的 model space 位置與旋轉、7 個命中形狀的端點（世界座標），容許誤差是位置 0.05 mm、旋轉 0.01°（宣告第 8 節：只吸收平台之間的浮點差）。
  - 「matrix holds every pick」：確認矩陣真的走過每個分支（5 種下半身、5 種上半身、垂手、俯仰上下、第二種拳）。
- **情境**：站、走、跑、走跑之間、起步、蹲、蹲走、跳三相位、死亡、俯仰上與下、收槍、拔槍、開槍（兩種拳分在兩個時刻）、換彈、胸部受擊、爆頭、受擊壓過換彈、換彈壓過開槍、收槍中開槍、走路中開槍加俯仰、空中換彈。
- **檔案**：`tests/object_fps_pvp/data/animation_baseline.json`，931,496 bytes（SHA-256 `2cc6663a…`）。環境變數 `GYO_WRITE_ANIMATION_BASELINE` 有設時才寫檔；平常只比對。
- **`tests/object_fps_pvp/CMakeLists.txt`**：world 測試加進新檔、連 `GYO::Json`、定義 `PVP_TEST_DATA_DIR`。
- 產品程式沒有改動。

## 照宣告調整的地方

- **檔案大小**：第一版（每個情境 2 個時刻、`%.7g`）是 1.17 MB，超過宣告的 1 MB。照宣告「減時刻數，不減情境」：數字改成固定小數、去掉尾端的 0；死亡、蹲、落地、收槍、拔槍這 5 個情境，第二個時刻只是時鐘平移，只留一個時刻（192 → 172 筆）。
- **旋轉的比法**：一開始用 `2·acos(|dot|)`，存 6 位有效數字後在同一台機器剛寫完就差到 0.0029 rad——dot 接近 1 時 `acos` 會放大四捨五入的誤差。改用弦長 `4·asin(|a−b|/2)`。另外試過只存 xyz、由 w ≥ 0 推回 w，但接近 180° 的節點（w≈0）誤差會變成 3.7e-4 rad，所以改回存完整的 xyzw。
- 改完後，經過檔案的四捨五入，同一台機器的最大差是節點位置 2.68e-6 m、旋轉 1.92e-6 rad、命中形狀 8.5e-8 m，離容許誤差至少一個數量級。

## 測試

本機（Intel Mac，`test` preset，`GYO_GAMES=object_fps_pvp`、`GYO_TOOLS=`；證據在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M0/`）：

- 基準比對 2／2 案、141,580 個斷言通過（`baseline-compare.log`）。
- **負控制**：把基準第一筆的第一個位置加 0.00005 model 單位（世界約 0.16 mm），並把一個片段名稱改掉：兩處都抓到（`0.000162252 <= 5e-05`、`Walk_LoopX == Walk_Loop`），其他通過；還原後通過。
- CTest `object_fps_pvp.world`（65 秒）與 `object_fps_pvp.logic` 2／2 通過（`ctest-world-logic.log`）。world 的 CTest 逾時是 120 秒，多出的時間在本機可忽略；Windows／Linux 看 L1。
- **還沒跑的**：L1 三平台。平台之間的差有沒有在 0.05 mm／0.01° 內，要等 L1（宣告第 6.4 節第 2 條、第 11 節）。

## 突變（D184）

本批沒有改產品程式，沒有新的突變；既有突變的 `find` 都不在改動範圍內，殺它們的測試也沒有改。基準測試能不能分辨改動，由上面的負控制確認。

## 改判定

沒有。新增的是判定，沒有改既有測試的期望值。

## 留給下一批

- 宣告第 6.4 節第 3 條：M3 起，選擇（片段與時刻）必須和本基準完全相同。
- 現行「換彈＋開槍同時、組沒有換彈片段時播 idle 的增量」：出貨資料沒有這種組，所以基準裡沒有這種情形（宣告第 7 節）。
