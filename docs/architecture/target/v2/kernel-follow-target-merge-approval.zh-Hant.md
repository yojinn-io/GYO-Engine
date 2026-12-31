<!-- batch: old-architecture-target-v2 -->
# Kernel 子實體跟著關係目標消失（跟隨＋`TargetDespawned<R>`）合併前核准材料

- PR：https://github.com/yojinn-io/GYO-Engine/pull/505（base gyo2，draft）
- 批次代號：`v8-arch-gyo2-kernel-follow-target`
- head：本頁的 commit（只改文件；前一個是 `f071d811f`，只改 dev_log；程式與測試的最後一個 commit 是 `c9bf23edf`，L1 沿用它；merge gyo2 `e433ee94d` 在 `3f53a448f`）
- commit：
  - `fb0849dcb` S0：旗標整理成 `Detail::Application`
  - `ca259159c` S1、S1w：跟隨、第 2b 步、銷毀紀錄與窗口
  - `2656c99c1` S1e：`TargetDespawned<R>`
  - `5143a73e9` S2～S4：新案 33 個、突變、條文
  - `6541e1b9e` S5：審查修正、宣告修訂 5、MSVC `/bigobj`
  - `4fc9aca3a`：MSVC C4456 改名
  - `9ee79e57a`：完整重跑沒殺的 4 條 kr 突變（測試加第二個根）
  - `c9bf23edf`：`-Wmissing-field-initializers`
- 記錄：
  - 宣告 `docs/architecture/target/v2/kernel-follow-target-declaration.zh-Hant.md`（修訂 5）
  - dev_log `docs/dev_logs/2026_12_13_gyo2_kernel_follow_target.zh-Hant.md`
- 證據：主 checkout `build/evidence/v8-arch-gyo2-kernel-follow-target/`、`build/evidence/kernel-follow-target-full/`（Linux 完整重跑）

## 做了什麼（用遊戲講）

- **跟著消失**：同一個同步點裡，玩家撿起的槍掛到背包上（`ChildOf`），而背包在同一窗被刪，槍不再變成「沒有主人的孤兒」，會跟著消失。
  - 本次才生成的槍：直接不生成（幽靈），沒有 hook、沒有紀錄。
  - 原本就在的槍：照連帶刪除刪掉（第 2b 步），OnRemove 照跑。
- **拆開類（`Detach`，如 `ItemIn`）**：物品留下，關係拿掉，不留 `TargetNotAlive` 紀錄。
- **`TargetDespawned<R>`**：Kernel 推送一則事件，告訴來源「你的目標被刪了」。作者分得出「目標被刪」和「自己拿掉」。
  - observer 的 R 沒有登記成關係時，報 R-E4／R-6。
- 決定：Q1＝C、Q2＝A、Q3＝A、Q4＝A、Q5＝A（使用者 2026-12-12）。

## 偏差（相對動工前核准的宣告）

| 項目 | 內容 | 誰判 |
|---|---|---|
| S0b（F-1）取消 | #498 合併前已用 B 案修好（`84925596f`）；宣告 5.8 (b) 與 #498 的突變相反 | 主會話 12-13 判 A（修訂 4） |
| 改判定，修訂 4 補列 | `[kr-net-replace-then-despawn]`、`[krg-net-detach-records]` 的 once／back／replaced：#498 在宣告寫完後才加的，照已核准語意改 | 主會話 12-13 判 A；五點在宣告 6.3 |
| 改判定，修訂 5 | `[ktf-replacement-old-child]`：目標被刪、同一次又用同 id 生成時，第 2、2b 步處理掉的舊來源**要送**事件（照 Bevy `on_despawn`／`on_discard`、flecs OnDeleteTarget）；本次才掛的來源照舊不送 | 主會話 12-14 判 A；五點在宣告 6.4 |
| 補強測試（完整重跑發現） | `[kr-same-parent-then-despawn]`、`[kr-net-back-then-despawn]`、`[kr-net-replace-then-despawn]` 加第二個根、斷言整串 `rm:` 順序；後者原本只看開頭 `rm:10 rm:20`，沒驗到「第 2b 步在所有根之後」。判定只收緊 | 我判，dev_log「合併前完整重跑」 |
| 突變拿掉 | `ktf-restore-follows`：等價（`Restore` 的紀錄 `windowStart` 是最大值，也不產生幽靈） | 我判，理由在 dev_log |
| 突變換掉 | 宣告的「舊跟隨者併入 despawns」寫成突變會停不下來（逾時），換成 `ktf-notice-destroyed-as-own` | 我判 |
| 估時 | 53 h → 50 h（修訂 4） | 主會話 12-13 |

宣告 6.2 表的前兩個（`[kr-despawn-and-attach]`、E-12）照動工前的核准改。

## 驗證

| 項目 | 結果 |
|---|---|
| `gyo_kernel_tests`（`3f53a448f`，core preset） | 606 案、4473 斷言全綠；`_reversed` 全綠 |
| `gyo_world_inspection_tests` | 全綠（golden 多一行 `OnUndocked`） |
| 突變（本機） | S3 範圍 A 67 條 66 killed（未殺的那條換掉，見偏差）；S5 審查修正後 25/25；修訂 5 後 30/30；C4456 改名後 2/2；world_inspection 1/1 |
| L1 `6541e1b9e`（run 49134161756） | linux、macos 綠；windows 卡在警告閘 C4456，已修 |
| L1 `3f53a448f`（run 49713451377） | 三平台綠 |
| L1 `9ee79e57a`（run 49781225055） | 測試三平台都過；linux、macos 警告閘（`-Wmissing-field-initializers`），已修 |
| L1 `c9bf23edf`（run 49791285840） | 三平台綠（linux-x64、windows-x64、macos-arm64；CI gate success） |
| 本機 test preset（`ctest --preset test`，cpu\|shader，`3f53a448f`，macOS arm64） | 331/331（`build/evidence/v8-arch-gyo2-kernel-follow-target/test-preset.log`） |
| Linux 完整重跑（D184 範圍 A，`container_run.py`，680 條，`3f53a448f`） | VALID：killed 676；沒殺的 4 條 kr-* 經 `classify` 都是 `this-change`（base 上 killed）：`kr-restore-no-maintain` 的 replace 漏了 S0 改名（build_failed），另外 3 條是跟隨後只差先後、單根測試看不出（survived 2、wrong_failure 1）。`9ee79e57a` 補強測試（第二個根、整串 `rm:` 順序，判定不放寬），本機 4/4 killed |
| Linux 4 條重跑（`c9bf23edf`，`--only-file`） | VALID，4/4 killed（gcc 14；`build/evidence/kernel-follow-target-fix4/`） |

沒跑：network 標籤的測試（本卡不碰網路；Client 端的事件集合見 LIM-11）。

## 審查

### 設計審查（Opus 5.5／high）

- 0 blocker、3 should、8 nit。
- S-1：宣告自相矛盾，即替換的目標。轉主會話判 A，寫成修訂 5。
- S-2：`deliver` 裡跑的 observer，窗口起點改成那一步開始時。
- S-3：補測試三件，涵蓋後續輪次、2b 多輪、world_inspection 文字。
- nit：N-1、N-2、N-3、N-5、N-6、N-7 採納；N-4 不採，和純淨 #1 一起做。

### 純淨 Code Review（**Opus 5.5／high**；當時 Fable 停用，所以不是 Fable）

- 沒有正確性錯誤，結構意見 11 件。
- 採納：#2（窗口起點）、#3（`livedInWindow`）、#7（迴圈形狀與終止的 assert）。
- 不採，理由都在 dev_log S5：
  - #1：`phase` 拆成 Method Object。
  - #4：通知在動作當下決定。條件 1、3 要看重取後的淨結果，所以做不到。
  - #5、#6、#8、#9：都不影響正確性。
  - #10：名字照同組 API。
  - #11：拆測試檔。

## 新的限制

- **LIM-11**：Client 端的 `TargetDespawned<R>` 集合和伺服器不同。
  - 伺服器上的新跟隨者不會複製到 Client。
  - 伺服器上被連帶刪的子實體，在 Client 上要看 net 套用刪除的先後。
  - 這是從程式讀出的，沒有跑過。
  - 解除條件：有產品需要 Client 也收到一致的事件時，由 net Module 決定。

## 時間

- 估 50 h，停止 75 h；實際沒有超過。
- 實際的小時數沒有逐批計時，只能說在估時之內。

## 要交使用者判斷的

**沒有要使用者決定的項目。**

- 修訂 5 的語意已由主會話判 A（2026-12-14，HANDOFF `v8-arch-gyo2-1214-505-replaced-target-notice-a`）：目標被刪、同一次又用同一個 id 生成時，原本掛著、被連帶刪除或拆開的來源也收到 `TargetDespawned`。這裡只是列出來讓讀者知道，不需要再決定。
- 偏差表裡的其他項，都已由主會話判定，或照規則判定（理由寫在 dev_log）。

## 後續小事（建議記進〈後續小事〉）

- 純淨 #1 一組：`ApplySync` 的 `phase` 拆成 Method Object，一起處理：
  - 通知 identity 的型別
  - `Kind*` 與索引統一
  - 銷毀紀錄清除時機集中
  - 旗標計算的位置
  - N-4（第 5、5b 步的 `notice` 合併）
- `RelationshipTests.cpp` 的 ktf 一節拆成獨立檔，測試工具共用。已經大到 MSVC 要 `/bigobj`。
- 窗口起點放進 `SystemContext`。兩份審查都提了。
- render 突變清單有 4 條 find 已對不上，不在本卡範圍：`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`。
