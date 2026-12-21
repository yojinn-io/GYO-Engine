<!-- batch: 2026_12_19_gyo2_matchinfo_leg_ids -->
# 2026-12-19 `MatchInfo` 不再帶 leg 的 id（`v8-arch-gyo2-matchinfo-leg-ids`）

Owner：任務卡「MatchInfo 的 leg id」（GYO2 主會話開）。分支 `claude/gyo2-matchinfo-leg-ids-d6331c`（開向 `gyo2`，基礎 `1061632d7`）。作者 Opus 5.5／high。核准頁：[matchinfo-leg-ids-merge-approval.zh-Hant.md](../architecture/target/v2/matchinfo-leg-ids-merge-approval.zh-Hant.md)。

## 前提

1. 起因：批次表〈後續小事〉#527 的後續第 (6) 項；健檢 H 的 game 突變 `pvp-stage-info-not-said` 存活（佇列卡的分類：主 checkout `build/evidence/v8-arch-gyo2-mutation-queue/gyo2-health-game-classification.md`）。
2. 使用者 2026-12-19：「MatchInfo 的重複欄位現在處理了吧，反正突變還在跑」。主會話原本判成搬 master 後再做。
3. 範圍：遊戲層 Object_PvP 的 `MatchInfo`／`MatchInfoCodec`；不碰 Engine／net、不加新功能。
4. 算力：Mac（Intel，`test` preset）；L1 三平台由 CI 跑。Linux 主機被健檢 H 佔用，沒有用。
5. 突變照 12-17 原則：改動行上的、新加或改過的、殺它的測試被改過的；只跑 game 層。

## 做了什麼

- 先問「該不該存在」：#527 起 Client 的場地身分由 `WorldLeg`（`TellWorldLeg` 送、`FollowWorldLeg` 比 `SameLeg`）與 `ThisLeg` 負責；`MatchInfo` 的 `arenaId`、`teamRulesId`、`stageId` 是同一件事的第二個來源。拿掉三個欄位，`MatchInfoCodec` 11 → 12。
- `arenaId` 兼任的「Match 已報出牆」：讀 `LoadArena`，`arenaId` 與 `wallsDigest` 在同一處、同一個條件一起寫，所以只判 `wallsDigest == 0` 就是同一個時點，不加欄位。
- `FollowMatchContent` 的 reason 與 `ContentMismatch::matchArena`／`matchTeamRules` 改用 Client 自己的 `GameRules::arena.id`、`ActiveRules`（Client World 只跟同一段的 Match World 比內容，值相同）。
- 測試 11 處改判定（核准頁第 4 節）；突變退役 2 條、改寫 2 條（第 5 節）。
- 純淨審查第 10 項（三元組三種形狀）：`MatchInfo` 是其中一種，本批做到它不再是；剩下的留在〈後續小事〉(5)。

## 審查

純淨 Code Review（`pure-code-reviewer`，Opus／high，範圍 `1061632d7..f1e95e2eb`）：High 0、Medium 3、Low 4。L1（reason 從 `ThisLeg` 取）、L2（兩行恆真斷言刪掉）、L3（看鏡像的世代）、檔尾換行修了（`81a62ed2e`）；M1 補進改判定的檢證第 12 條、欄位不刪；M2 列 (5)；M3 照卡片不加欄位。逐條見核准頁 6.1。

途中一次：第一次建置時 `LocalTests`、`MapLoadTests`、`WorldTests` 各有一處讀 `MatchInfo::arenaId` 編不過——先前的 `git grep` 輸出被 `head` 截斷而漏看。補成第 4 節第 9～11 條。

## 驗證

- 測試：logic 136/136、world 345/345（1 skipped）、client 251/251。
- 突變：game 層 22 條，22/22 killed（核准頁 6.2）。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-matchinfo-leg-ids/`。
- L1：PR #537。
