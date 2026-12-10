# 2026-12-10 物品漏斗的整理：事前宣告（`v8-arch-gyo2-item-funnel-refactor`）

Owner：Object_FPS_PVP（GYO2 主會話開的 #450 重構卡）。分支 `claude/gyo2-item-funnel-refactor-28935b`（開向 `gyo2`，draft PR）。模型／檔位：宣告 Opus 5.5／high。

## 為什麼

#450（背包 I4-move）合併時，使用者決定把純淨 Code Review 的建議 #1、#3～#6、#8、#11，加上 #2「`ActiveItem` 改由 `SwitchWeapons` 單獨寫」集中成一張重構卡，在 I4-ui 之前做（HANDOFF `v8-arch-gyo2-1209-approve-450-merge`，原話「#450 照建議，合併，轉給主會話」）。「記下、不改」的 #7（`PlanPickup` 的 `height = 1` 預設值）也一起拿掉。

## 本次（宣告，未實作）

宣告：[item-funnel-refactor-declaration.zh-Hant.md](../architecture/target/v2/item-funnel-refactor-declaration.zh-Hant.md)（修訂 2）。

- 讀 gyo2 `59cfd3e87` 的漏斗（`GroundItems.*`、`ItemRequests.*`、`Wielding.hpp`、`PvpWorld.cpp` 的 `SwitchWeapons`、Client 的 `ItemRequestsSent.*`、`GroundView.cpp`、`CarriedPlacer.cpp`），逐項對照：九項都還成立，行號在宣告第 1 節。審查者的原始輸出沒有留存，「六種走訪」「五種深度慣例」是照程式重新數的。
- 讀並行卡的分支（只讀）：I4-search 把 `OwnTree` 改成 `HeldTree`、`Carry` 加第二棵樹與 `NotRevealed`，正好是 `PlanMove` 要吸收的形；I4-death 加 `ItemMoveSet`、`DropPlace` 改用 `GroundUnder`。所以實作排在兩卡都合併之後（宣告第 2 節）。
- 別家對照：Bevy `RelationshipQuery`（樹的走訪集中）、flecs `ecs_get_depth`（根 0 的深度慣例）、Bevy `NextState`＋`take_next_state`（單一套用者）、Bevy `Commands`。
- 預告要改的判定三個（`[pvp-i4m-s6-draw]`；Q1 選 A 或 B 時另有 `[ws-pickup-ak]`、`[ws-pickup-change]`），五點在宣告第 7.2 節。
- 修訂 1：主會話判卡 1 #473 先走、不等本卡（`v8-arch-gyo2-1210-card1-before-refactor`），本卡動工時 merge gyo2 吸收它在 `ClientWorld.cpp` 的改動。
- 要使用者決定：Q1（空手撿到武器的自動拔出改由誰告訴 `SwitchWeapons`，推薦 A 訊息）、Q2（重生與入場設 `ActiveItem` 初值算不算「寫」，推薦 A 不動）。
- 動工前核准（2026-12-10，`v8-arch-gyo2-1210-approve-483-start`，使用者原話「核准，照建議」）：範圍是修訂 1 全部，Q1＝A、Q2＝A。

## 驗證

沒有改程式，沒有跑建置與測試。

## 下一步

等 I4-death #476、I4-search #475 合併 → B0 merge gyo2、重核行號、取核心 PvP 基準。
