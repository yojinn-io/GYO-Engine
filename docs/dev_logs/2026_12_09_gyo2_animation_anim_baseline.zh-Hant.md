<!-- batch: 2026_12_09_gyo2_animation_anim_baseline -->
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
- **檔案**：`tests/object_fps_pvp/data/animation_baseline.json`，931,496 bytes（SHA-256 `2cc6663a…`）。環境變數 `GYO_WRITE_ANIMATION_BASELINE` 有設時才寫檔；平常只比對。〔M2a 改：MSVC 對 `getenv` 警告 C4996，L1 的 warning gate 擋下（run 48091018446 windows-x64）；寫檔改成另一個標 `doctest::skip()` 的測試案「world: write the third person's pose baseline」，用 `-tc=… --no-skip` 單獨跑。〕
- **`tests/object_fps_pvp/CMakeLists.txt`**：world 測試加進新檔、連 `GYO::Json`、定義 `PVP_TEST_DATA_DIR`。
- 產品程式沒有改動。

## 照宣告調整的地方

- **檔案大小**：第一版（每個情境 2 個時刻、`%.7g`）是 1.17 MB，超過宣告的 1 MB。照宣告「減時刻數，不減情境」：數字改成固定小數、去掉尾端的 0；死亡、蹲、落地、收槍、拔槍這 5 個情境只留一個時刻（192 → 172 筆）。〔審查後更正：原寫「第二個時刻只是時鐘平移」不對，只有蹲是這樣；收槍、拔槍的垂手量與死亡、落地的片段時刻都會變，拿掉的是不同的姿勢。宣告寫每情境 3～4 個時刻，實作是 1～2 個，落差記在宣告的 M0 列。〕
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
- 現行「換彈＋開槍同時、組沒有換彈片段時播 idle 的增量」：第一版矩陣其實收了（拳頭×換彈），審查後排除，見下節。

## 設計審查與處置（同日，第二個 commit）

審查者 Opus／high（唯讀），報告在主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/M0/design-review.md`。結論：姿勢那一半可以用到 M5 之後；選擇那一半照第一版不能用在 M3～M5。

| # | 指摘 | 處置 |
|---|---|---|
| 1 must | 選擇的紀錄用 `ComposeBody` 內部的語彙（`lower_seconds` 同時裝秒與進度、權重 0 的片段有的列有的不列、沒記 `moveWeight`／`jogWeight`）；M3 得手寫「Plan → 舊語彙」的轉換，M5 後 `Pose()` 編譯不過 | **改**。每筆改存中立的樣本 `{part, clip, seconds, wrap, weight, reference_seconds（additive 才有）}`，權重是巢狀 Blend 之後的有效權重，只留權重 > 0 的。產生它的 `TodaySamples` 和比較端分開；M3 加 Plan 的生產端對同一個檔比，M5 刪 `TodaySamples`（宣告第 8 節）。檔案版本 1 → 2 |
| 2 must | `reload_over_shot/fists` 2 筆正是宣告第 7 節說「基準不會出現」的情形 | **改**。拳頭沒有彈匣、不換彈（`PvpWorld.cpp` `UseWeapons`），換武器停掉換彈（`Wielding.hpp` `StopReload`），比賽到不了：矩陣去掉拳頭×含換彈的 4 個情境（8 筆），理由寫在 `Cases()`。角色組×開槍的 8 筆照現行可以重現（Profile 的開槍規則只寫在有片段的組，角色組落到預設 idle），保留；M4 的 `equipment` 歸類要再確認，寫進宣告第 7 節 |
| 3 should | 情境的輸入沒存進檔；組用序號綁死 | 不改。加一把出貨武器時基準本來就要重產（宣告第 8 節的改判定流程），測試失敗是該有的訊號 |
| 4 should | 覆蓋缺口（蹲＋跳、往後走、俯仰≠0 同時垂手等） | 不改。這些是 `ResolveActions` 的輸入組合，M3 由 `ResolveInput` 的測試（宣告第 8 節第 3 列）逐條對應；基準管的是「同樣的選擇得到同樣的姿勢」，現有矩陣已走過每個分支（`matrix holds every pick`） |
| 5 should | 時刻用 double 完全相等比 | **改**。時刻與權重寫 6 位小數，比較容許 1e-5（float 存 16 s 附近的時刻差到 1e-6）；片段名、部位、wrap、additive 仍完全相同。寫進宣告 M0 列。卡片自判，可推翻 |
| 6 should | dev_log「只是時鐘平移」不對；時刻數和宣告不同 | **改**（上一節的更正、宣告 M0 列） |
| 7 should | 沒存縮放，量不到 Q5 放鬆的那一面 | 不改檔案（1 MB）；M3 期間在記憶體裡直接比新舊兩條路，寫進宣告第 8 節 |
| 8 nit | 位置用 model 單位、容許誤差是世界單位；沒存節點名 | 不改。比較時乘 `rig.scale` 換成世界單位（原本就是）；節點名由 `nodes` 數＋骨架不變守，骨架換了基準本來就要重產 |
| 9 nit | `aim`、`lowered` 用 Approx；死亡 ×4 組重複；片段紀錄是重寫的邏輯 | 前兩項隨第 1 點消失或保留（死亡的片段由角色組提供，4 組相同是現行的事實，M3 要重現）；第三項寫進 `TodaySamples` 的註解 |

另外，審查確認了武器組的 idle 同時是下半身的 idle（`CharacterRig.cpp:407`），寫進宣告第 7 節：M3 的 `base` 層 idle 規則也要帶 `weapon: <id>`。

### 驗證（本機 Intel Mac x86_64）

- 新舊基準的姿勢資料（positions、rotations、shapes）對 164 筆**逐字相同**，少的 8 筆是排除的拳頭×換彈。新檔 886,180 bytes（SHA-256 `e9a066fb…`）。
- 比較 2／2 案通過；負控制 6 種（時刻 +2e-5、權重 −0.01、片段改名、少一個樣本、wrap 改、additive 欄拿掉）各失敗 1 處，還原後通過（`baseline-v2-compare.log`）。
- CTest `object_fps_pvp.world`、`object_fps_pvp.logic` 2／2 通過（`ctest-world-logic-v2.log`）。
- L1：第一個 commit 的 run 還在跑；這個 commit 推送後的 run 一起看。
