<!-- batch: old-architecture-target-v2 -->
# 合併前核准：`MatchInfo` 不再帶 leg 的 id（`v8-arch-gyo2-matchinfo-leg-ids`）

更新：2026-12-19。**狀態：實作完成，沒有待決。**

**要你定的事：沒有。**（範圍、做法都照主會話的卡片指示；以下是交代。）

起因：[rebuild-batch-plan.zh-Hant.md](rebuild-batch-plan.zh-Hant.md)〈後續小事〉「#527 World 世代閘門留下的後續」第 (6) 項。健檢 H 的 game 突變 `pvp-stage-info-not-said` 存活：#527 起 Client 從 `WorldLeg` 知道 Match 的場地，`MatchInfo.stageId` 成了重複欄位，殺它的 Client 測試必過。使用者 2026-12-19：「MatchInfo 的重複欄位現在處理了吧，反正突變還在跑」。

範圍：遊戲層 Object_PvP 的 `MatchInfo`／`MatchInfoCodec`，與讀寫它的程式、測試、突變清單。不碰 Engine／net，不加新功能，不動 (6) 以外的後續項目。

---

## 1. 該不該存在

| 欄位 | #527 之後誰負責這件事 | 判斷 |
|---|---|---|
| `MatchInfo::arenaId`、`teamRulesId`、`stageId` | `WorldLeg`（Match World 連線時告訴每個 Peer；`TellWorldLeg`）＋ `ThisLeg`（兩端各自建 World 用的段）。Client World 只加入自己那一段的 Match World（`FollowWorldLeg` 的 `SameLeg`），段不同就換段重建 | **不該存在**：同一件事兩個來源。拿掉 |
| `MatchInfo` 其餘欄位（`wallsDigest`、`rulesDigest`、`characterDigest`、`arenaDigest`、`sceneDigest`、`phase`、`startTick`、`matchId`） | 只有 `MatchInfo` 帶 | 留。`WorldLeg` 是「建 World 的鍵」，`MatchInfo` 是「同一段的內容摘要與比賽狀態」 |

[world-transition-protocol-design.zh-Hant.md](world-transition-protocol-design.zh-Hant.md)〈未定〉「描述與 `MatchInfo` 重複」已建議同一個分法（描述只放建 World 的鍵，`MatchInfo` 留內容摘要給 `ContentMismatch`）。本批照它做。

## 2. 改了什麼

1. `MatchInfo`（`Components.hpp`）拿掉三個 id；`MatchInfoCodec` 版本 11 → 12（協議 hash 跟著變）。
2. **「Match 已報出牆」的訊號**：原本 `FollowMatchContent` 開頭判 `arenaId.empty() || wallsDigest == 0`。兩個欄位只在 `LoadArena` 的同一處、同一個條件（`announce`）一起寫，所以 `arenaId` 非空與 `wallsDigest != 0` 是同一個時點；拿掉 `arenaId` 後只判 `wallsDigest == 0`，不加新欄位。（`BoxSet::Digest` 恰好是 0 的情況，修改前後同樣被當成「還沒報」，行為不變。）
3. **reason 文字與 `ContentMismatch::matchArena`／`matchTeamRules`**：改用 Client World 自己的 `ThisLeg`（`FollowMatchContent` 多讀一個 `Res<ThisLeg>`，依賴寫在簽名上；純淨審查 L1）。Client World 只跟同一段的 Match World 比內容（第 1 節），兩者的值相同；Client 畫面上的文字不變。
4. Match／Local World 建 `MatchInfo` 時不再寫 `teamRulesId`、`stageId`；`LoadArena` 只寫 `wallsDigest`。
5. 註解：`MatchInfo`、`GameRules`、`ContentMismatch`、`kMaxContentIdBytes`、`FollowMatchContent`、`ArenaLoading::announce`。

`MatchInfo` 是 `kInSummary = false`，沒有 `HashValue`；不進 Summary，也不在 Local World 以外的地方被讀到這三個欄位（`git grep` 確認：寫入只有 `BuildWorld` 與 `LoadArena`，讀取只有 `FollowMatchContent` 與測試）。

## 3. 和純淨審查第 10 項「同一個三元組有三種形狀」的關係

#527 核准頁附錄 A.5.4 的純淨 10（證據 `build/evidence/v8-arch-gyo2-world-generation-gate/review-s6-pure.md`：「arena/teamRules/stage 三元組三種形狀」，原文只有這一句，沒有列出是哪三種）。本批照 #527 合併時（`2528e3ff5`）的程式讀成：`WorldLeg`（結構）、`MatchInfo` 的三個散欄位、`ClientView::MatchLeg`（Client 程式讀的 `ClientView::movedTo`）。

**是同一件事的一部分**：`MatchInfo` 的散欄位是其中一種形狀，本批拿掉後剩兩種（`WorldLeg`、`ClientView::MatchLeg`），還有 `ActiveRules`（`teamRulesId`、`stageId`）與 `ContentMismatch`（`matchArena`、`matchTeamRules`）兩處部分重複。照卡片指示只做到「`MatchInfo` 不再是其中一種」，剩下的留在〈後續小事〉第 (5) 項。

## 4. 判定的變更（改判定的檢證）

| # | 測試（標籤） | 修改前 | 修改後 | 守的性質 | 緩的面 | 緊的面 | 緩的性質由誰繼續守 |
|---|---|---|---|---|---|---|---|
| 1 | `LegSwitchTests` `CheckOnLeg`（`[pvp-leg-info]`；legs 測試 6 處呼叫） | Client 的 `MatchInfo.arenaId`／`stageId` ＝新段的 | (a) Client 鏡像的那個世代在 `KnownLegs` 有段，(b) 那一段和 Match World 的 `ThisLeg` 相同（`SameLeg`：arena、team rule、stage 三個都比），(c) Client World 建在新段上（自己的 `ThisLeg` 名到的 arena、stage＝新段） | 換段後 Client 知道並玩 Match 的新段 | 不再看「複製來的 `MatchInfo` 帶 id」（欄位已不存在） | 多比 team rule；多確認「被告知」與「自己建在那段」兩件事各自成立 | 「Match 告訴 Client 段」：(a)(b)＋`[pvp-legs-told]`（逐世代比 `LegNamed`）；突變 `pvp-legs-world-leg-unsent`、`pvp-legs-legs-not-by-generation`、新的 `pvp-leg-*-not-told` |
| 2 | 同上，函式末 | Match 的 `MatchInfo.arenaId`＝新段的 arena | Match 的 `ThisLeg` 名到的 arena、stage＝新段 | Match 換到新段 | — | 多比 stage | — |
| 3 | `Trip::StartedAtGate` 的等待條件 | 等到 Match 的 `MatchInfo.arenaId` 非空 | 等到 Match 的 `MatchInfo.wallsDigest != 0` | 等 Match 的地圖建好 | — | — | 同一時點（第 2 節第 2 條） |
| 4 | 同上 `[pvp-legs-match-leg]` | Match 的 `MatchInfo.arenaId`／`stageId`＝進度上的段 | Match 的 `ThisLeg.arenaId`／`stageId`＝進度上的段 | Match 玩進度上的段 | 不再經過 `MatchInfo` | — | `ThisLeg` 就是 `TellWorldLeg` 送出的內容 |
| 5 | `[pvp-legs-next-leg]`、`[pvp-legs-first-again]` | Match 的 `MatchInfo.stageId` | Match 的 `ThisLeg.stageId` | 同上 | 同上 | — | 同上；各案另有 `CheckOnLeg`（第 1 條） |
| 6 | `[pvp-legs-told]` 的 team rule | 告知的段的 team rule＝Match 的 `MatchInfo.teamRulesId` | ＝Match 的 `ThisLeg.teamRulesId` | 告知的段帶 Match 的 team rule | 同上 | — | 同上 |
| 7 | `WorldTests`「the Match says its team rule…」第 1 段 | Match 與 Client 的 `MatchInfo.teamRulesId`＝`survival` | Match 的 `ThisLeg.teamRulesId`＝`survival`；Client 收到的最新段（`KnownLegs`）的 team rule＝`survival`（新標籤 `[pvp-team-rules-told]`） | Match 告訴 Client 它的 team rule | 不再經過 `MatchInfo` | Client 端看的是實際收到的訊息 | 新突變 `pvp-leg-team-rules-not-told` |
| 8 | `[pvp-leg-rejected]` 的訊息文字 | 印 Client 的 `MatchInfo.arenaId` | 印 Client 自己的 `ThisLeg.arenaId` | 判定不變（只有診斷文字） | — | — | — |
| 9 | `LocalTests`「a Local World seats its own player…」 | Local World 的 `MatchInfo.arenaId`＝arena 0 的 id | `MatchInfo.wallsDigest != 0` | Local World 地圖建好後報出牆 | 不再看「報出的是哪個 arena」：Local World 沒有 `ThisLeg`，也沒有任何程式讀它報出的 arena id；`GameRules::arena` 直接從 `WorldOptions` 拷貝，斷言它是恆真式（純淨審查 L2），所以不換成它 | 原本 `arenaId` 非空只是間接表示「牆已報出」，現在直接斷言 `wallsDigest` | 玩的 arena 由同一案的 `[pvp-local-spawn]`（玩家在 arena 0 的出生點 1）守 |
| 10 | `MapLoadTests`「a World generates until its map's regions are read…」（牆建好那一幀） | `MatchInfo.arenaId`＝`kiriyu_town_graybox` | 刪掉這一行；下一行 `MatchInfo.wallsDigest == digest` 照舊 | 報出的牆就是建好的牆 | 不再看報出的 arena id（同第 9 條，換成 `GameRules` 會是恆真式） | — | 「報出」由照舊的 `wallsDigest == digest` 守；讀的是哪張圖由同一案的區塊數（`total == 4`）守 |
| 11 | `WorldTests`「two Clients connect, each gets a player, controls its own and sees the other」 | Client 的 `MatchInfo.arenaId`＝`pvp_training_v1` | Client 的 `ThisLeg.arenaId`＝`pvp_training_v1`；Client 的 `MatchInfo.wallsDigest`＝Match 的，且非 0 | Client 玩 Match 的 arena，收到 Match 報出的牆 | 不再經過 `MatchInfo` 看 arena 的 id | 多斷言 Client 收到的牆摘要＝Match 的 | 段的一致由 `FollowWorldLeg`（只加入同一段）與第 1 條守 |

| 12 | `ContentTests`（`matchArena == "pvp_training_v1"`）、`SceneTests`（`matchArena`＝Match 的 arena 0）、`WorldTests` mismatch 段（`matchTeamRules == "survival"`）——**測試文字沒改，意義變了**（純淨審查 M1 指出） | `ContentMismatch` 帶的是 Match 經 `MatchInfo` 報來的 id | 帶的是 Client World 自己的 `ThisLeg` 的 id | 內容不符時，給玩家的文字指出是哪個 arena／team rule | 不再證明「Match 報來的 id 被抄進去」：Client 只加入同一段的 Match World，兩者必然相同 | — | Client 與 Match 同一段：`FollowWorldLeg` 的 `SameLeg`、`[pvp-legs-other-leg]`（段不同時不加入）、第 1 條 |

`ContentMismatch::matchArena`／`matchTeamRules` 本身沒拿掉（純淨審查 M1 建議刪）：玩家看的文字由 Client 程式的 `MismatchText` 從 `ContentMismatch` 拼，刪掉就得讓 `ClientView` 另帶一份 arena／team rule 的 id，等於再多一個形狀。名字裡的 match 仍然成立（同一段），註解已寫明取自本 World。要不要連同第 3 節其餘的形狀一起整理，留在〈後續小事〉第 (5) 項。

## 5. 突變

- **退役 2 條**（`find` 的行已不存在）：`pvp-team-rules-info-not-sent`（Match 不在 `MatchInfo` 寫 team rule）、`pvp-stage-info-not-said`（不寫 stage；健檢 H 存活的那條）。
- **改寫成守新契約的 2 條**（同位置換掉）：`pvp-leg-team-rules-not-told`（`TellWorldLeg` 送出的段不帶 team rule；world 的「the Match says its team rule*」、`[pvp-team-rules-told]`）、`pvp-leg-stage-not-told`（不帶 stage；client 的「a game whose Match plays another stage*」、`pvp-stage-followed`）。
- 清單的 `description` 補一句退役與替代。
- **本機重跑**（12-17 原則：改動行上的、新加或改過的、殺它的測試被改過的；只跑 game 層）：見第 6 節。Linux 主機被健檢 H 佔用，沒有碰。

## 6. 審查與驗證

### 6.1 純淨 Code Review（`pure-code-reviewer`，Opus／high；範圍 `1061632d7..f1e95e2eb`，只給 git 範圍）

遊戲層的普通重構，照「純淨審查只在機制級別用 Fable」用 Opus。結果：High 0、Medium 3、Low 4。

| 指摘 | 處理 |
|---|---|
| M1 `ContentMismatch::matchArena`／`matchTeamRules` 現在是本 World 的值，名不副實、三個測試成了恆真式 | **記錄**：第 4 節第 12 條補上改判定的檢證；欄位不刪（刪了要在 `ClientView` 另帶一份 id）。和第 3 節其餘形狀一起留 (5) |
| M2 leg 的 id 在 `ThisLeg` 與 `ActiveRules` 各一份 | **不在本批**：本批之前就有；Local World 沒有 `ThisLeg`，單人的 team rule 只在 `ActiveRules`（`[pvp-solo-team-rules]` 讀它）。列進 (5) |
| M3 「已報出牆」用 `wallsDigest == 0` 當哨兵，建議 `optional` 或另加 bool | **不採納**：卡片指示「`wallsDigest != 0` 已經是同一件事就直接用，不加新欄位」；`== 0` 的判斷本批之前就在同一行（第 2 節第 2 條） |
| L1 `FollowMatchContent` 依賴「同一段」看不出來，建議讀 `ThisLeg` | **修**：reason 與 `ContentMismatch` 的 id 改從 `Res<ThisLeg>` 取（第 2 節第 3 條） |
| L2 `LocalTests`、`MapLoadTests` 改成 `GameRules::arena.id` 是恆真式 | **修**：刪掉兩行（第 4 節第 9、10 條） |
| L3 「已知的段」一處看最新、一處看鏡像的世代 | **修**：`WorldTests` 也改看鏡像的世代 |
| L4 兩條新突變都錨在 `TellWorldLeg`，不證明 `ThisLeg` 建得對；`mutations.json` 檔尾換行被刪 | 換行**修**。錨點照舊：這兩條替代的是「Match 說出它的段」；`ThisLeg` 建錯由 `[pvp-legs-match-leg]` 等段的斷言守 |

### 6.2 本機驗證（Intel Mac，`test` preset；證據在主 checkout `build/evidence/v8-arch-gyo2-matchinfo-leg-ids/`）

- 全量建置成功（`81a62ed2e`）。
- 測試（`81a62ed2e`）：logic 136/136、world 345/345（1 skipped）、client 251/251（`tests-*.txt`）。
- 突變（`81a62ed2e`，`run_mutations.py --only`，game 層 22 條）：**22/22 killed**（`mutations-game-22.txt`）。範圍照 12-17 原則：新加的 2 條（`pvp-leg-team-rules-not-told`、`pvp-leg-stage-not-told`），以及殺它的測試本批改過的 20 條：`pvp-local-spawn-fixed`、`pvp-map-not-held`、`pvp-walls-not-held`、`pvp-steps-before-walls`、`pvp-rules-digest-unseen`、`pvp-character-mismatch-unseen`、`pvp-character-not-sent`、`pvp-ws-digest-switch`、`pvp-exp-match-arena-first`、`pvp-legs-end-round-sent`、`pvp-legs-switch-before-ready`、`pvp-legs-each-first-ready-moves`、`pvp-legs-same-arena`、`pvp-legs-never-replaces`、`pvp-legs-vacant-kept`、`pvp-legs-expect-everyone`、`pvp-legs-world-leg-unsent`、`pvp-legs-join-other-leg`、`pvp-legs-legs-not-by-generation`、`pvp-legs-known-not-carried`。改動行上沒有既有突變（`FollowMatchContent` 的 `find` 錨在沒改的行上；全清單的 `find` 在本批後都唯一命中，沒有 stale）。退役的 2 條不跑。
- Linux 主機：沒用（被健檢 H 佔用）。沒有需要 Linux 的項目。
- L1：PR #537 的 CI（結果見 PR；主會話合併前核對）。
