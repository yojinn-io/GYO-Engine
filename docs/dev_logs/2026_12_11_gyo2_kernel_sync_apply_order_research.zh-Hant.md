<!-- batch: 2026_12_11_gyo2_kernel_sync_apply_order_research -->
# 2026-12-11 Kernel 同步點套用延遲指令的順序：研究（`v8-arch-gyo2-kernel-sync-apply-order`）

Owner：研究卡（GYO2 重建主會話開出；使用者 2026-12-11 在主會話說「現在開研究卡」）。分支 `claude/gyo2-kernel-sync-apply-order-research`（開向 `gyo2`）。作者 Opus 5.5／high。研究頁：[kernel-sync-apply-order-research.zh-Hant.md](../architecture/target/v2/research/kernel-sync-apply-order-research.zh-Hant.md)。

## 前提

1. I4-search（#475）實作時發現：同步點先套全部 Remove 再套全部 Insert，同一步撿起又丟下的件同時有 `ItemIn` 與 `OnGround`；遊戲層用 `OutOfReach` 擋，Kernel 沒動。
2. 開工時 `gyo2` 是 `91e90e2f3`。只研究、不改程式。

## 做了什麼

- 讀 `World::ApplySync`（`World.cpp:822` 起）、`Executor.cpp` 的 recSeq、`ExclusiveWorld::Restore`（`Params.hpp:1266`）、遊戲端 `GroundItems.cpp:408`～`:414`。
- 翻歷史：spec F.1、F.2、F.7、F.8 取捨 1、entity-store DI 4、DI-KS 5、DI-KS 9、LIM-2、HANDOFF `v8-arch-gyo2-sync-order-keep`（11-14）與 `-no-ambiguity-detection`（11-16）；`git log -S` 找到規格 `2975e7c0f`、實作 `882486d05`、骨架測試 `ce156f23d`。
- Bevy `6a911653f` 自己讀源碼；flecs `09790b5f7`、Unity Entities、MassSample 交一個子代理（Opus／high，Explore 唯讀），主筆抽查了 flecs `commands.c:1058`～`:1063`、`:1096`～`:1100`，Unity `EntityCommandBuffer.cs:1583`～`:1592`，MassSample `README.md:716`～`:731`。

## 發現

- 原理由（spec F.8 取捨 1、entity-store DI 4）是「結果不依 System 之間的記錄先後」，不是執行緒時序。
- 使用者 2026-11-14 已決定維持（`v8-arch-gyo2-sync-order-keep`），知道「先加上再移除→元件還在」；核心是 despawn 的位置。兩天後的 DI-KS 5 拿掉了「System 之間不依登記順序」這個前提。
- 規格 F.2 承諾「同一 System 內依程式順序」，I4 是同一個 System，現況沒守住；Remove 紀錄帶著 planPos／recSeq，但第 3 步不看。
- Bevy、flecs、Unity 同一格都照記錄先後（Insert → Remove ＝不在）；flecs 為效率批次合成但特地保住同一格的先後。Mass 的外掛原始碼不在本機，只有 README 說照種類分組（Add 先於 Remove）。
- 骨架測試 `SkeletonTests.cpp:345`～`:346` 把現行行為釘住，選 C／D1 要改判定。

## 結論（交使用者）

推薦 C（保留分階段，同一格的 Remove／Insert 照 (planPos, recSeq) 合成最後狀態；約 1 個工作天；推翻 11-14 決定的 Remove／Insert 那一半，despawn 那一半不動）。A 維持（文件 1 h）；B 照記錄順序重寫（4～6 天）；D1 只修同 System；D2 只偵測。附帶問題 Q-C1（淨變化為零不跑 hook）、Q-C2（生成勝出這次不改）、Q-C3（I4 的 `OutOfReach` 交 I4 的卡判）。

## 時間

約 2 h（估 3 h）。

## 修訂 1（同日，使用者決定後）

使用者經決策卡（#494）決定 Q1 C、Q2 A、Q3 B、Q4 A（HANDOFF `v8-arch-gyo2-1211-kernel-sync-net-result`）。研究頁加了「修訂 1」：開頭一段、第 4 節 C 的範圍註記、第 7 節的對照表（決策頁 Q2～Q4＝本頁 Q-C1～Q-C3）。和本頁建議不同的只有 Q-C2：「先生成再刪除」這次一起照淨結果規則改。研究原文保留，不改寫。
