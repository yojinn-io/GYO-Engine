# 2026-12-13 Kernel 子實體跟著關係目標消失（`v8-arch-gyo2-kernel-follow-target`）

Owner：「任務卡」Kernel 子實體跟著關係目標消失（GYO2 重建主會話開出，回報主會話）。分支 `claude/charming-moser-e88fb9`，PR #505（開向 `gyo2`）。宣告：[kernel-follow-target-declaration.zh-Hant.md](../architecture/target/v2/kernel-follow-target-declaration.zh-Hant.md) 修訂 2＋修訂 3（使用者 2026-12-12 核准動工，HANDOFF `v8-arch-gyo2-1212-approve-505-start`），實作開始時的修訂 4（主會話 2026-12-13 判）。實作者 Opus 5.5／high（本卡）。

本卡取代兩個舊決定，那兩份宣告是當時的紀錄，不改：
- KR 宣告第 5.6 節 Q3 第 2 點（同一階段掛到被刪目標的來源「留下、沒有關係、留紀錄」）。
- #498 的 N4＝A（子實體留下＋拒絕紀錄，「跟著消失」另開卡；本卡就是那張卡）。

## 開工：跟上 gyo2、修訂 4（2026-12-13）

- #498、#506 合併後 `git fetch`＋`git merge origin/gyo2`（merge `87c5a8b46`），沒有衝突。
- **S0b（F-1）取消**：#498 合併前已經用 B 案修好（`84925596f`）。宣告第 5.8 節的 (b)「Remove 再 Insert 同一個目標不進 `rewired`」和 #498 的突變 `kr-net-replace-as-same`、`NetOf` 的替換規則相反，不做。估時 53 h → 50 h，停止 80 h → 75 h。
- **停止條件第 2 條**：#498 為 F-1 新加的 `[kr-net-replace-then-despawn]` 與 `[krg-net-detach-records]` 的 once／back／replaced，在已核准的語意下要改判定，不在第 6.2 節。停下問主會話；主會話判 A（照已核准語意改判定、補進第 6.2 節、五點檢證）。不採 B（排除「拿掉後又掛回同一個要被刪的目標」）：同一個淨結果目標會因為中間有沒有一筆 Remove 而有兩種結果，等於替 Q1＝C 開例外。宣告修訂 4（`2adff8cfa`）。

## S0：旗標整理（`fb0849dcb`）

- `Detail::Derive` 與 `Detail::Relationships::Mode` 合成 `Detail::Application`（`Kind::Change`／`Kind::Restore`、`givenTargets`）。三個使用處（`RelationshipPath`、`Despawn` 的展開、第 5a 步的初始值）各自讀 `kind`，所以一條突變只翻一件事。
- 突變：`ks-restore-derives-initial-values` 從 `RestoreFrom` 的呼叫點移到第 5a 步的使用處；其餘 8 條 find 跟著改名。
- 驗證：Kernel ctest 57 項全綠；這 9 條突變 9/9 killed（證據 `s0-mutations.log`）。

## S1、S1w：跟隨、第 2b 步、銷毀紀錄與窗口（`ca259159c`）

- **銷毀紀錄**：World 每銷毀一個實體就給下一個序號（`destroyCount_`），`destroyedAt_` 留每個 id 最後一次的序號。最外層 `Run` 結束、丟棄紀錄（`DiscardDeferred`）、`Restore` 之後清空；序號一直增加，所以清空之前取的開始點不會命中清空前的銷毀。Kernel 的守衛 K2 不准 `unordered_map`，用 `std::map`。
- **窗口開始點**：`Detail::Record::windowStart`。紀錄都經過 `Detail::Push`：System 的取該層的 `RunLevel::windowStart`（層開始、每個同步點結束時更新）；hook 與 observer 的取 `applicationStart_`（每次 `phase` 開始、`RunTriggered` 開始時設）；當場改（`ImmediateFrom`）取呼叫當下。預設值是最大值（沒有窗口，什麼都不算），漏設時退回舊行為（`TargetNotAlive`）。
- **第 2 步的展開**抽成 `expand(roots)`，第 2b 步用同一個；「這次自己也要刪的來源留給自己的 despawn」的判斷改用這次展開的根。
- **`NetOf`** 多輸出 `ghosts`（走法裡用 Spawn 建立過身分、最後沒有身分的 id，升冪）。仍是純函式。
- **跟隨**（宣告第 5.2 節）：淨結果裡每個來源格（`net.inserts`，或留下的 spawn 的 bundle 沒被 `taken`、沒被 insert 覆寫的那一格）取目標 T。T「在記錄的窗口裡被銷毀、是幽靈、或是新跟隨者」而且「套用結束時不活著」時跟隨：
  - `Despawn` 類、本次生成的身分：新跟隨者，用 worklist 依目標算閉包；最後從淨結果拿掉它的 spawn 與 insert（不算 `DroppedMissingEntity`）。
  - `Despawn` 類、套用前就活著的：舊跟隨者，依 EntityId 用 `expand` 跑第 2b 步，然後重跑 `NetOf`（它的起點變成不存在，E1 的例外）。每輪至少刪一個活著的實體，所以會結束。
  - `Detach` 類：第 5、5b 步遇到不成立時，不呼叫 `rejectRelationship`。
  - `Restore` 不跟隨。
- **改判定**（宣告第 6.2 節的四個）：`[kr-despawn-and-attach]`、`[net-e12-ghost-target]`（案名改成「a child of a target that never existed never exists either, with no record」）、`[kr-net-replace-then-despawn]`、`[krg-net-detach-records]` 的 once／back／replaced。
- 驗證：Kernel 測試 569 案在改測試之前只有這四案失敗（9 個斷言），沒有第 6.2 節以外的改判定；改完 Kernel ctest 57 項全綠。

## S1e：`TargetDespawned<R>`（`2656c99c1`）

- `Params.hpp`：`TargetDespawned<R>`、`ObserverTrigger::TargetDespawned`（加在列舉最後）、`ObservedOf` 的特化、`On<TargetDespawned<R>>::DespawnedTarget()`（`Target()` 是來源）。名字照同組的 `Target()`／`OriginalTarget()`。
- `Registry.hpp`：R 不是關係來源型別時編譯期拒（`GYO_KERNEL_REJECT_TARGET_DESPAWNED_NOT_RELATIONSHIP`，照 `PropagateAlong` 的寫法）。
- `Registry.cpp`：`RelationshipRecord::targetDespawnedObserved` 在每一輪算；後續輪次的登記只擋 `Add`／`Remove` 的 observer（「已有的格沒跑過 Add、卻會跑 Remove」不適用於本事件）。
- `World.cpp`：候選從四處收集：展開時銷毀的實體的每一格、展開時拆開的 `Detach` 來源、舊／新跟隨者、第 5、5b 步的 `Detach` 不成立。套用結束時照三個條件定出（來源身分, 關係）→ 目標的集合：
  - 條件 1：套用前就活著的來源，以「它被銷毀前最後一輪的淨結果」裡那一種的紀錄為準（拿掉的不送），沒有紀錄時用候選帶的格。
  - 條件 2：同跟隨的判準。
  - 條件 3：這次套用自己有 Despawn 紀錄的不送。
  - 同一個鍵出現兩個不同目標時 `GYO_ASSERT`（停止條件第 8 條的訊號）。
- 送出時在 `deliver` 裡排在 `Commands::Trigger` 之前，各次套用的先後照順序，每次套用內依 (EntityId, 關係表, 身分) 排序，走既有的 `RunObservers`（不另寫執行路徑，停止條件第 7 條沒碰到）。observer 錯誤的文字加上本事件的名字。
- world_inspection：新值的文字 `target_despawned`。authority 的登記比對資料是把 `trigger` 以整數寫入、元件用名字，不用改格式（停止條件第 9 條沒碰到，讀程式確認）。
- 驗證：Kernel ctest 57 項全綠。

## S2：新案例與改判定的事件斷言

- 子 agent（Opus 5.5／high，只給宣告第 3、5、6.2、7 節與實作位置）寫了宣告第 7 節的 33 個 `[ktf-…]`（`RelationshipTests.cpp` 末的 kernel-follow-target 一節），並在第 6.2 節的四個改判定測試補了 `TargetDespawned<R>` 斷言（`[kr-despawn-and-attach]`、`[net-e12-ghost-target]`、`[kr-net-replace-then-despawn]`、`[krg-net-detach-records]` 的 once／back／replaced 各一則；dropped／moved 零則）。`Rewire` 系列的 rig 也登記了事件的 observer，`[kr-net-back-then-despawn]`、`[kr-net-last-decides]` 的判定不變、照樣通過。
- 和表格不同之處：
  - `ktf-chain`：「`NetOf` 只跑一次」沒有讀得到的計數，只從結果確認（沒有舊跟隨者就沒有第 2b 步）。
  - `ktf-unordered-systems`：「不衝突」以 TieBreaks 不把兩個 System 配成一對來確認。
  - `ktf-notice-none` 的 `Displaced` 用 `SeatedIn`（`ChildOf`、`ItemIn` 不會被取代）。
- S3 的突變找出兩個少掉的形狀，我補上（見 S3）：`ktf-chain` 加「孫的 id 比子小」；`[ktf-replacement]` 加「P 有舊子 C，同一次刪 P 再 `SpawnWithId(P)`」，照第 3.5.3 節條件 2 的字面，C 被刪、沒有事件（列在發現）。
- 驗證：`gyo_kernel_tests` 603 案、4445 斷言全綠，`gyo_kernel_tests_reversed` 一樣。

## S3：突變（D184 範圍 A）

- **既有的 find 對不上**：Kernel 目錄 783 條裡 34 條對不上，全部是本卡造成的（`87c5a8b46` 都對得上）：
  - 20 條只差縮排（第 2 步移進 `expand`），find 與 replace 一起平移。其中 `hf-round-skips-remove`、`sr-same-call-removes-dropped` 平移後指到跟隨迴圈新加的 `net.removes` 迴圈（第一次跑存活），改成帶第 3 步的註解行定位。
  - 7 條在第 2 步裡（`despawns`→`roots`、註解、銷毀紀錄、`notice`），用同一套轉換改 find 與 replace。`kr-erase-no-drop` 只拿掉 `detach`、留著 `notice`；`td-adv-despawn-all-entities-onremove-before-any-destroy` 延後銷毀時，銷毀紀錄跟著延後。
  - `kr-after-initial`、`kr-after-onadd` 是 S0 改名就對不上、S0 當時漏數的（S0 只數了 9 條）；`rb-restore-derives-initial-values`（rollback 目錄）也是，照 `ks-restore-derives-initial-values` 移到第 5a 步的使用處。
  - 其餘 7 條（`ns-nested-end-ready`、`ns-segment-whole-window`、`ks-s6-no-stamp`、`ks-s8-zone-b-despawn-of-zone-c-dropped`、`obs-later-round-allowed`、`obs-round-triggers-not-delivered`、`prop-next-trigger-interleaves`）照新的鄰近程式改 find，改動本身不變。
- **新增 `ktf-` 23 條**（宣告第 8 節）。和宣告不同：
  - 「舊跟隨者併入 `despawns`」照字面寫會停不下來（逾時）：跟隨者的起點變成活著，它的 Insert 每輪都回來。改成 `ktf-notice-destroyed-as-own`（條件 3 用「這次被銷毀」判、不用「自己的紀錄」）。
  - 「`Restore` 也跟隨」（`ktf-restore-follows`）是等價突變，從清單拿掉：`Restore` 的紀錄沒有窗口（`windowStart` 是最大值），拿掉迴圈條件也沒有來源跟隨。兩處守的是同一個性質，留給 S5 的審查判斷。
  - 「從沒存在過的目標也送」沒有寫：候選只從 Kernel 照 `OnTargetDespawn` 處理的地方收，指向從沒存在過的目標不會成為候選，拿掉條件 2 的「活過」看不出差別（等價）。改寫「目標結束時活著也送」（`ktf-notice-replaced-target`）。
  - 另加 `ktf-detach-recorded-step5`（第 5 步的 `Detach` 不成立，和第 5b 步分開）、`ktf-notice-detach-silent`（第 2 步拆開的 `Detach` 來源）、`ktf-immediate-not-logged`。
- **結果**：範圍 A 67 條（新 24＋find 改過的 43）第一次 61/67；處理上面幾條之後重跑 6 條，5 killed、`ktf-restore-follows` 存活（等價，拿掉）。rollback 目錄 1/1 killed。輸出在證據資料夾 `s3-mutations.log`、`s3-mutations-rerun.log`、`s3-mutations-rollback.log`。
- render 目錄有 4 條 find 對不上（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`），檔案本卡沒碰，不在範圍，回報主會話。
- 完整重跑：PR 線合併前在 Linux 主機背景跑，先找主會話排時段。

## 驗證（本機，macOS arm64，core preset）

- 全部目標建置；ctest `-L cpu -j 8`：297 項 295 通過。兩項逾時：
  - `gyo_os_tests`：單獨重跑通過。
  - `os.wake_fallback`：單獨重跑仍逾時（60 秒），卡在「loses no signal sent while the waiter checks its flag」；case-timing 記到機器 load 190。這個執行檔只連 `GYO::Base` 與 Threads，`engine/core`、`tests/common/os` 從 `87c5a8b46` 起沒有差異，和本卡無關，以 L1 為準。
- 輸出在證據資料夾 `s5-core-ctest.log`、`s5-os-rerun.log`。games 與 plugins 不在 core preset，看 L1。

## S4：條文

- `kernel.zh-Hant.md`：DI-KS 9（推送式事件那一步先送 `TargetDespawned<R>`；despawn 階段含第 2b 步）、DI-KS 10（新事件）、DI-KS 31（`TargetNotAlive` 收窄）、DI-KS 32（「本次套用掛上的來源」與「`TargetDespawned<R>`」兩段、守衛與突變名單）、DI-KS 34（兩種動作的補句）。
- 說明頁第 7 節第 5 點：生成又刪除的父實體那一句改成本卡的語意。
- 限制頁：LIM-10 補一句（後果傳到跟隨者與事件，三種形狀）；新增 LIM-11（Client 端的事件集合和伺服器不同，本卡發現、不修）。

## 發現

- **同一次套用裡先刪再生的目標**：照第 3.5.3 節條件 2 的字面，目標套用結束時活著就不送事件。所以「P 被刪、同一次 `SpawnWithId(P)`」時，第 2 步照 DI-KS 32 連帶刪掉的舊子實體沒有 `TargetDespawned`（它的 `Remove<T>` 與 OnRemove 照跑）。照字面實作，`[ktf-replacement]` 的第二案釘住這個行為（突變 `ktf-notice-replaced-target`），列在合併前核准頁請使用者確認。
- commit 標題裡我寫了簡體字「跟随」（`ca259159c`、`2adff8cfa`、`2656c99c1` 的本文）。已推送，不 amend、不 force push。
