<!-- batch: 2026_12_11_gyo2_net_sync_diff_research -->
# 2026-12-11 Engine 的同步差分機制：研究（`v8-arch-gyo2-net-sync-diff`）

Owner：研究卡「同步差分」（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-1211-i4ui-q4-revealed-not-sent` 的補充）。分支 `claude/hopeful-perlman-bd22e8`（開向 `gyo2`）。作者 Opus 5.5／high。研究頁：[net-sync-diff-research.zh-Hant.md](../architecture/target/v2/research/net-sync-diff-research.zh-Hant.md)。

## 前提

1. 使用者的核心：「把底層機制建立起來」，不是為了 `Revealed` 這個 case；Q4＝A 不變（`Revealed` 不送）。
2. 開工時 `gyo2` 是 `d9223c522`。只研究、不改程式。
3. 不參考 master 的網路算法、常數、數據（`gyo2-no-master-algorithms-data`）；本份沒有引用 master 與 09-25 dev_log。

## 做了什麼

- 自己讀 GYO 的 `engine/modules/net`（`Replication.hpp`、`Replication.cpp`、`Codec.hpp`）、`authority` 的 digest、`rollback` 的 Inbox、遊戲端的複製登記與集合型元件（研究頁第 3 節）。
- 子代理四個（都是 Opus／high、只讀、背景）：bevy_replicon `0.45.5`、lightyear `0.31.0`、Unity Netcode `7.2.0` 讀源碼；Unreal 只讀文件（未讀源碼）。主筆抽查了關鍵行（研究頁標〔抽查〕的），並更正子代理的路徑（replicon `registry/rule_fns.rs`、lightyear 的 crate 路徑）與一處說法（Unity buffer 的 FIXME 講的是遮罩位元，不是「沒有插入差分」）。筆記放主 checkout `build/evidence/gyo2-net-sync-diff/ref-*.md`。

## 發現

- **GYO 的差分單位是「一個實體的一個元件，整份」**；確認點是每 Peer 每實體的 change stamp，丟包時從確認點起重送目前的值——和 replicon 預設同形。沒有元件內差分。
- **lightyear 在 0.31 刪掉自己的狀態式 delta（`f71ce1c0`），改用 replicon 的 `Diffable`**（作者定義的操作記錄＋每 Client 每元件游標＋超出歷史就退回整份）。replicon 註解的理由：Bevy 的變更偵測只到元件、對集合算 diff 很貴——GYO 的 `ChangeStamp` 同樣只到元件。
- **容器內容在 GYO 已經是「每件物品一個實體＋`ItemIn` 關係」**，元素級增減由結構通道做；brief 建議的 `ItemIn` 當第一個使用者驗不到新機制。
- GYO 的「處理完才確認」與「兩端同號」讓 replicon 的兩塊膠水（`DiffBuffer` 的 ack 競態、差分內實體不對映）不需要。
- 順便看到：結構有變的實體帶全部複製元件（replicon 只帶有變的），是否有意未查，列後續小事候選。

## 結論（交使用者）

Q1 推薦 B（replicon 型操作記錄，機制約 30 h）；A 不做元件內差分（1 h）；C 元素版本容器（Unreal FastArray 型，約 46 h，Bevy 生態無對應）。Q2 第一個使用者推薦 `HitRecord` → `HitLog`（這一命的命中清單，Client 的受擊回饋讀它、會回滾，約 8 h）。研究頁第 7.1 節附〈機制層總覽〉的一列，由主會話決定是否補進。

## 時間

約 2.5 h（估 5 h）。

## 修訂 1：使用者已定 Q1 B、Q2 A

同日使用者在 side chat 回「照建議」，主會話核對原話後轉來：Q1＝B（replicon 型操作記錄）、Q2＝A（`HitRecord` → `HitLog`），合計約 38 h、停止門檻 57 h。記在 HANDOFF `v8-arch-gyo2-1211-sync-diff-q1b-q2a`，研究頁末尾加「修訂 1」，研究原文不改寫。實作要不要開卡，由使用者另外決定。
