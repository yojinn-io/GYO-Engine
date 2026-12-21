<!-- batch: v2-map-is-map -->
# 合併前核准：地圖與模式分開（`v8-arch-gyo2-map-is-map`）

日期：2026-12-03。分支 `claude/gyo2-map-is-map`（PR #422，base `gyo2`）。事前宣告：[map-is-map-declaration.zh-Hant.md](map-is-map-declaration.zh-Hant.md)（修訂 2；動工前核准 `v8-arch-gyo2-map-is-map-start-impl`「#422 核准」；Q1～Q6 照推薦 `v8-arch-gyo2-map-is-map-q1-q6`）。紀錄：[dev_log](../../../dev_logs/2026_12_03_gyo2_map_is_map.zh-Hant.md)。

**請你核准的**：第 2 節（和宣告不同的地方）、第 3 節（改了的資料格式、wire 與命令列）。

## 1. 判定的結果

| # | 結果 | 證據 |
|---|---|---|
| 1 | 本機 macOS x86_64（Apple clang，preset `test`，head `d6d4fa06`）：`ctest -R 'object_fps_pvp\.\|asset\.catalog\|build\.assembly'` 20／20（含 Go `./services/...`） | dev_log「第 2～3 步審查後的修正」 |
| 2 | A/B（宣告 6.2）：(a) 改前 `core_pvp`＠`pvp_corners_v1` ＝ 改後 `--team-rules survival --arena pvp_corners_v1`；(b′) 改前 `sandbox`＠`pvp_training_v1` ＝ 改後 `--team-rules survival --arena pvp_training_v1`；一般與 `--report` 兩份都**逐位元相同**。第 1 步、merge E1、第 2～3 步、審查修正後各比一次 | 主 checkout `build/evidence/gyo2-map-is-map/ab/`（`before/`、`step1/`、`review-fix/`、`merge-e1/`、`step23/`、`review-step23/`） |
| 3 | 相關突變（D184）。第 1 步 57 條，56 killed，1 條補測試後 killed。第 1 步審查修正 34 條，33 killed，1 條移判定後 killed。merge E1 31／31。第 2～3 步審查修正後 294／294。catalog 共 540 條，每條 `find` 唯一。等價、沒加的：「依端必填」（#404 的 `seat` 進來時加）、`PlayingEndOf` | 主 checkout `build/evidence/gyo2-map-is-map/mutations/` |
| 4 | 審查：第 1 步設計審查（Opus／high）0 blocker；純淨 Code Review（Fable／high）0 blocker 8 should 6 nit；第 2～3 步純淨 Code Review（Fable／high）0 blocker 6 should 11 nit、設計審查（Opus／high）0 blocker 4 should 5 nit。處置的範圍由主會話判（HANDOFF `v8-arch-gyo2-map-is-map-review-step23`），修完不再審 | 主 checkout `build/evidence/v8-arch-gyo2-map-is-map/` |
| 5 | L1 三平台：第 2～3 步＋merge gyo2 的 run 47112114167（`79d3c87b`）success；審查修正後的 run 47150817180（`d6d4fa06`）三平台 success（linux-x64、windows-x64、macos-arm64）；之後的 commit 只改文件 | PR #422 |

PR 線合併前的完整突變重跑（D184，`d6d4fa06`）：539／539 killed（catalog 540 條，扣掉本卡之前就建置失敗的 `pvp-solo-moves-ignored`；主 checkout `build/evidence/gyo2-map-is-map/mutations/full-before-merge.log`）。

## 2. 和宣告不同的地方

1. **第 2、3 步合成一個 commit**（`3bcf29bb`）。規則分層改了 `WorldOptions`、`MatchInfo` 與畫面拿到的選項，Go 的房間欄位和大廳、房間畫面跟著它；分開提交，中間會有一個沒有大廳可用的狀態。
2. **`ground_items` 是共通規則自己的種類**（宣告 3.1 是 `interaction` 表裡的兩個值 `reach`、`ground_item_reach`）。主會話同意 B（`v8-arch-gyo2-map-is-map-review-s4`）。理由：交互機制不點名目標種類；地上物品是動態生成、沒有 scene 資料，需要自己的表。資料：`rules/ground_item_rules.json`（`{reach}`）。
3. **遠征的段只有 `{arena}`**（宣告第 7 節 #421 列寫 `{arena, stage}`），依據 `v8-arch-gyo2-map-is-map-segment-arena-only`：`stages/` 的讀檔由 #421 T 建立，本卡期間 `stage` 沒有東西可解析；T 加上。另外遠征檔和段改成拒收未知欄位（`OnlyMembers`），遠征檔升 version 2（version 1 讀取失敗；照 repo「格式不相容就升版」的慣例）。
4. **型別的形狀**（宣告 2.3／2.4 寫三個型別 `CommonRules`、`PlayRules`、`TeamRules` 與 `GameRulesOf(content, end, team, arena)`）。實際：
   - 一個 `world/Rules.hpp`：三層的檔格式只差隊伍規則多 `id`／`name`／`solo`，讀法同一個。每個檔讀成一個 `RuleLayer` 分開存在 `InstalledRules{common, ends, teamRules, solo}`。
   - `LoadRules` 對每個 World 能玩的組合（每個隊伍規則×多人端、`solo` 那個×單人端）各驗一次「一種一層」和「必填」，所以建 World 時的 `ComposeRules` 不會失敗。
   - `GameContent::RulesOf(WorldEnd, roomTeamRules)` → `PlayedRules{teamRules, tables, digest}` → `GameRulesOf(content, tables, arena)`。單人玩哪個隊伍規則只在 `RulesOf` 決定：Local World 一律 `rules.solo`，不讀房間的；單人「開始」不帶隊伍規則。
   - 必填依端標（`RuleKind::requiredAt`）：現有種類都是兩端必填或可缺；#404 的 `seat` 是只在多人端必填。
5. **命名**（宣告用 `team`／`teamId`／`teams/`／`--team`）：房間選的那一軸一律叫 teamRules（`team` 留給之後的「玩家在哪一隊」）。C++ `TeamRulesContent`、`TeamRulesChoice`、`FindTeamRules`、`WorldOptions::teamRules`、`ActiveRules::teamRulesId`、`MismatchKind::TeamRules`；wire `MatchInfo::teamRulesId`；Gateway 與 Go `team_rules`、`unknown_team_rules`；目錄 `team_rules/`；UI 動作 `pvp.team_rules`。Go services 的旗標 `--modes` 改成 `--team-rules`（宣告沒寫這個旗標）。
6. **`asset_catalog.json` 比宣告第 5 節多兩項**：`object_fps_pvp.team_rules`（隊伍規則的清單檔）、`object_fps_pvp.ground_item_rules`（第 2 項）。
7. **`rulesDigest` 不再收任何 id**，tag 升 `rules/6`：照種類表的順序收組好的各種類的值。隊伍規則的 id 另外比（`MismatchKind::TeamRules`）；同 id 不同內容是 `Rules`。
8. **宣告 6.3 `[pvp-rules-layers]` 的措辭**：「缺共通的種類 → 讀取失敗」改成程式的判定「一個組合的每一層都沒有那一端必填的種類 → 讀取失敗、說是哪個組合」（宣告本文同時改）。
9. **宣告 6.3 `[pvp-solo-team]` 的「開始帶出 `survival`」**：單人「開始」不帶隊伍規則；判定改成「單人 World 玩的是 `solo: true` 那個」，不論它在清單第幾個。
10. **game-flow 的修訂號**：宣告第 4 步寫「game-flow 3.3／3.4 修訂 9」，修訂 9、10 已被啟動 Logo 與 E1 用掉，實際是修訂 11。

## 3. 改了的資料格式、wire 與命令列

| 對象 | 改前 | 改後 |
|---|---|---|
| 規則資料 | `modes/modes.json`＋`core_pvp.json`、`sandbox.json`（`id`、`name`、`arenas`、`sets`、`rules`） | `rules/rules.json`（共通）、`plays/solo.json`、`plays/multi.json`（端）、`team_rules/team_rules.json`（清單，key `team_rules`）＋`team_rules/survival.json`（`id`、`name`、`solo`、`rules`）；全是 version 1、拒收未知欄位 |
| 遠征檔 | version 1，段 `{arena, mode}`，`mode: room` | version 2，段 `{arena}`，拒收未知欄位 |
| scene digest | 只收模式開著的組的物件（tag `scene/1`） | 全部物件（tag `scene/2`） |
| `MatchInfo` | `modeId` | `teamRulesId`（`MatchInfoCodec` v7） |
| `rulesDigest` | 模式 id＋組的設定＋規則（tag `rules/4`；第 1 步 `rules/5` 拿掉組） | 組好的各種類的值，不收 id（tag `rules/6`） |
| Gateway HTTP | 房間 `mode`、錯誤 `unknown_mode` | `team_rules`、`unknown_team_rules` |
| 命令列 | Match、core script、Go matches `--mode`；Go services `--modes` | 都是 `--team-rules`；Match 沒給時用清單第一個 |
| Match 退出 | 模式不玩這張圖 → exit 2 | 刪除（Q4） |

## 4. 之後的事（不在本卡）

- #404：`seat` 放進 `plays/multi.json`，種類表標 `kMultiEnd`；`result` 暫放共通（宣告第 7 節）。
- #421 T：加場地層（`LayersOf` 多一層、`LoadRules` 的組合清單多一維）與段的 `stage`（遠征檔再升版）。
- `pvp-solo-moves-ignored` 突變建置失敗（`PlayerInput::ready` 在 `0cd2b438` 拿掉，本卡之前就壞）：要重寫或刪除。
- `docs/object_fps_pvp/assets.zh-Hant.md` 第 6 節指向的 `tests/object_fps_pvp/test_asset_catalog.py` 已不存在（本卡之前就過時）。
