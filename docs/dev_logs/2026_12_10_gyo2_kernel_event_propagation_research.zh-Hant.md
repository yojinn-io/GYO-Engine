<!-- batch: 2026_12_10_gyo2_kernel_event_propagation_research -->
# 2026-12-10 Kernel 推送式事件的傳播：研究（`v8-research-kernel-event-propagation`）

Owner：「研究卡」Kernel 事件傳播（GYO2 主會話 2026-12-10 開）。分支 `claude/gyo2-kernel-event-propagation-9241d9`（從 gyo2 `364be0557` 開，開向 `gyo2`）。研究 Opus 5.5／high；flecs 與 Unity Entities 的偵察交給一個子 agent（general-purpose，Opus／high，只讀）。

## 前提

1. picking #479 的 Q2 使用者選 C（兩種都發，Kernel 補「沿 `ChildOf` 傳播」），先後選 B（Kernel 先）：HANDOFF `v8-arch-gyo2-1210-479-q2-c-and-kernel-propagation`、`-1210-479-order-b-kernel-first`。
2. 只研究、不實作；交研究頁與選項。

## 做了什麼

- 讀 Bevy 6a911653f 的 `Traversal`、`PropagateEntityTrigger`、`On::propagate`、derive、`trigger_with`、`bevy_picking` 與 `bevy_input_focus` 的路徑、傳播的測試與範例。
- 子 agent 讀 flecs 09790b5f7（核心的 up 往下傳、不能停；`script.input` 手寫往上冒泡可停）與 Unity Entities 1.5.0（沒有推送式事件）；本卡抽查五處引用，相符。
- 讀 GYO Kernel：三條觸發路徑都匯到 `World::RunObservers`（`World.cpp:755`）；找下一跳可用現成的 `RelationshipOps::targetOf`；observer 只有全域的、`On<E>` 唯讀。
- 研究頁 `docs/architecture/target/v2/research/kernel-event-propagation-research.zh-Hant.md` 修訂 0：四個選項（A Bevy `Traversal`／B 只 `ChildOf`／C flecs 式 observer 端 up／D 沿一種關係），推薦 D；三個問題（Q1 選項、Q2 事件可不可改、Q3 跳的先後與 RC 21）；實作批範圍草案約 15 h。

## 沒做的

- 沒有寫程式、沒有跑建置或測試（研究卡）。
- 「全域 observer 每跳篩選」的成本沒有量測（研究頁 5.3 標未量測）。

## 時間

約 2.5 h（估 4–6 h）。

## 決定之後：研究頁修訂 1 與事前宣告修訂 0

- 使用者定 Q1＝D、Q2＝不可、Q3＝承諾（原話「Q1 D、Q2 不可（把交給System處理寫到文檔中。）、Q3 承諾」，HANDOFF `v8-arch-gyo2-1210-481-propagation-d-noedit-order`，主會話轉交）。
- 研究頁修訂 1：記下決定與比過的選項；第 4 節「逐層改數值」改成交給 System（使用者要求寫進文件）；UI 那一段照 #482 的 B（每個元素一個實體）改寫。
- 事前宣告 `docs/architecture/target/v2/kernel-event-propagation-declaration.zh-Hant.md` 修訂 0（`v8-arch-gyo2-kernel-event-propagation`）：介面（`PropagateAlong`、`StopPropagation()`、`OriginalTarget()`、`TriggerOptions`）、語意、環回 `PropagationCycle`、沿未登記的關係用既有 R-E4、DI-KS 10 草稿（含「交給 System」一段）、RC 31～33、System 契約說明頁第 21 節（實作時寫）、16 案與 13 條突變、子批 0～5、實作 13 h。
- 查過：J-18、J-20、`InitialValueTests.cpp:651` 的 golden 登記裡沒有事件，加 `EventInfo::propagateAlong` 預期不改 golden（第 0 步實測）；Engine 的 Module 與遊戲目前沒有登記推送式事件或 observer。
- 宣告的敵對式檢查（Opus／high，脈絡分離）：1 blocker、8 should、5 nit，全部採納 → 宣告修訂 1。要點：環的突變靠逾時會被 `run_mutations.py` 記成存活（改成 observer 數次數、以標記失敗）；環改成診斷紀錄 `PropagationCycle`（不是錯誤）；權威一致性指紋收 `propagateAlong`；路不變的理由改引 DI-KS 29，並寫明當場寫的值下一跳讀得到、stamp 與游標照各條路現行規則；RC 21 限定「同一個觸發點內」；實作估時 13 h → 16 h。
