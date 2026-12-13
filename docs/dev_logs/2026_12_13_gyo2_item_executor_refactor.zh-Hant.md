# 2026-12-13 物品套用 executor 重構（`v8-arch-gyo2-item-executor-refactor`）

Owner：Object_FPS_PVP（GYO2 主會話開的任務卡「物品套用 executor 重構」）。分支 `claude/gyo2-item-executor-refactor-fe8030`（draft PR #512，base `gyo2`）。宣告：[item-executor-refactor-declaration.zh-Hant.md](../architecture/target/v2/item-executor-refactor-declaration.zh-Hant.md)。

## 為什麼

#483（物品漏斗純函式化）的純淨 Code Review 指出套用層的結構問題：#2 撿起不走 plan→apply，#4 步內的數量存了三份，#5 同一步撿起又丟下回 `OutOfReach`。使用者 2026-12-12 決定把它們連同小項 #7、#9、#10、#13、#14、#15 開成這張卡（HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`），觸發條件是 #506 合併。#483 宣告第 10.4 節的兩件（帳本拆三個 Resource、`MoveItems` 簽名整理）也等 #506，一起做。

## 宣告（2026-12-13，修訂 0 `9dce2c1b9`）

- 讀 gyo2 `5794f272c` 的套用層（`MoveItems.cpp`、`ItemPlans.*`、`ItemTree.*`、`ItemRequests.*`、`Wielding.hpp`、`Search.cpp`、`PvpWorld.cpp` 的 `SwitchWeapons`、Client 的 `ItemRequestsSent.*`、`CarriedPlacer.cpp`），逐項對照：十一項都還成立，行號在宣告第 1 節。
- #5 的現況在本機實測（宣告第 2 節）：暫時拿掉 `MoveItems.cpp:139-143` 的擋法後，同一步撿起又丟下會成功，背包只在地上（#498 之後沒有雙重狀態）；但另一個人翻出的件不會被忘掉。擋法現在唯一的作用是 I4-search 的 `Revealed` 規則。暫時的改動跑完就還原，沒有提交。
- 別家對照：Bevy `CommandQueue::apply`、`SystemBuffer`／`Deferred`、`#[derive(SystemParam)]`、`Children`；flecs 物品範例的 `stage.merge()` 與只存在物品上的 `Amount`。
- 動工前核准（2026-12-13，HANDOFF `v8-arch-gyo2-1213-approve-512-q1a`，使用者原話「照建議」）：範圍＝修訂 0 全部，**Q1＝A**（擋法搬進 `PlanMove`，回 `TakenThisStep`）。宣告改成修訂 1，只記下核准。

## B0（2026-12-13）：merge gyo2、重核行號、核心 PvP 基準、Q1＝A 的暫時量測

模型／檔位 Opus 5.5／low。

- `git merge origin/gyo2`（`354a4ed1c`，含 #511、#513、#514）→ `b164f6513`，沒有衝突。`git diff --stat 5794f272c HEAD -- games/object_fps_pvp tests/object_fps_pvp` 為空：宣告第 1 節的行號都不變。
- **核心 PvP 改前基準**（`gyo_object_fps_pvp_core_script`，`test` preset，本機 Intel Mac；主 checkout `build/evidence/gyo2-item-executor-refactor/`）：一般輸出 `core_b0.txt`（exit 0，26885 行）；`--report --check` `core_b0_report.txt`（exit 0，27090 行，match／client protocol `9b164f167dd51f9c`）。之後每批照這兩份逐位元組比對。
  - 和 #483 的 `core_b6*.txt` 不同（行數不同）：#483 合併後 gyo2 又合了別的卡。本卡以 B0 為準。
- **Q1＝A 的暫時量測**（宣告第 7.1 節的未確認項）：`ItemRefusal` 暫時加 `TakenThisStep = 12`、`kItemRefusals` 改成 13，重建後一般輸出與 `--report --check` 都和 B0 **逐位元組相同**，protocol hash 不變（`core_b0_q1a_probe*.txt`）。protocol hash 只算登記名與 codec 的版本（`engine/modules/net/src/Replication.cpp:23-45`），不算 enum 的值。codec 的版本照 #475 加 `NotRevealed` 的前例維持 1（升版本會改 protocol hash，就是第 9.2 節的停止條件）；舊版 Client 收到不認識的原因會把那則結果當壞資料丟掉（`ItemRequests.cpp:95`），Match 與 Client 本來就要同版本。暫時改動已還原。
- **ctest**（`-L "cpu|shader" -j4`）：`b164f6513`，328/328 通過（`b0_ctest.log`）。
