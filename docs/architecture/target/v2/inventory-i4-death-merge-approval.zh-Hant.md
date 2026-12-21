<!-- batch: v2-inventory-i4-death -->
# 合併前核准：屍體、死亡與離場（`v8-arch-gyo2-inventory-i4-death`）

日期：2026-12-11。分支 `claude/gyo2-inventory-i4-death-277fd2`（draft PR #476，base `gyo2`，已 merge 跟上 `ab62079b6`，含 #475 I4-search）。事前宣告：[inventory-i4-death-declaration.zh-Hant.md](inventory-i4-death-declaration.zh-Hant.md)（修訂 0～9；修訂 6 已核准，Q1＝A、Q2＝D、Q3＝A）。經過與證據：[dev_log](../../../dev_logs/2026_12_10_gyo2_inventory_i4_death.zh-Hant.md)。

**請你核准的**（兩段式的第二段）：第 2 節（既有測試的改判定）、第 3 節（和宣告不同的地方）、第 4 節（I4 統合的修訂 9）、第 5 節（沒做、交出去的事）。核准後你說「合併」才合併。

## 1. 判定的結果

| 項目 | 結果 | 證據 |
|---|---|---|
| 本機 pvp 測試（macOS x86_64，`test` preset） | 審查修正後、merge `0f86bf595` 後：`object_fps_pvp.(logic\|world\|core_script\|client.[1-4])` 7/7。merge `ab62079b6`（`955d749de`）後：logic 122/122、world 313/313（1 skipped）、client 213/213 | dev_log「驗證」 |
| 核心 PvP 改前改後（宣告第 6 節第 2 條），merge 前 | base `69ffb7285`、after `3f4e52d54`：(a′) `on_death = keep` 三個 arena 整場逐位元相同；(b′) 每個 session 的第一個差異＝第一個死亡那一步；`--report` 只差協議 hash 與 `Corpse`、`LeaveAsDead`、`LeaveCorpses` 的登記 | 主 checkout `build/evidence/gyo2-inventory-i4-death/ab/` |
| 同上，merge `ab62079b6` 後 | before `ab62079b6`、after `955d749de`：權威 digest 從第一步就不同，原因是 `Corpse` 排在 `RegisterSearch` 之前，`Searching`、`Revealed` 的登記序號 19、20 移成 20、21（值不變）。這是宣告第 6 節第 2 條預先寫的情況，改比結果：(a′) 拿掉 digest 後三個 arena 整場逐位元相同；(b′) 同一個 binary 的 keep 對 after，每個 session 的第一個差異＝第一個死亡那一步（fall 69、lone 116、net m 225、net c1／c2 231） | 同上 `ab-merged/README.zh-Hant.md` |
| 相關突變（D184，本機） | 批次 1～3 31/31、3b 21/21、`pvp-character-not-shown` 1/1（1800 秒逾時）、審查修正後 17/17 killed | 同上 `mutations/` |
| 完整突變重跑（範圍 A，Linux 主機 `docker --context gyo-linux`） | head `1b140189f`、base `0f86bf595`：488/488 killed，有效（6 段）。排除 `pvp-character-not-shown`（`client:*` 基準超過 runner 的 300 秒，I4-search 也排除；本機已 killed）。容器與 volume 已清 | 同上 `full/i4-death-full/summary.txt` |
| merge 後的重跑（D184） | head `955d749de`、base `969ec95b8`（與 `origin/gyo2` 的 merge-base）：選 (範圍 A ∩ merge 改到的) 293 條，加上殺它的 `TEST_CASE` 本文被 merge 改到的 4 條（`pvp-i4death-parse-default`、`pvp-loading-no-wait-start`、`pvp-loading-not-shown`、`pvp-loading-not-told`），共 297 條：**297/297 killed，有效**（3 段）。範圍 A 其餘的沿用上一列。容器與 volume 已清 | 同上 `full/i4-death-merge/summary.txt` |
| L1 三平台 | `fe1da81c4`：windows-x64 的警告基準擋下 MSVC C4456 → 改名 `poseOne`（`c811c0d9d`）。`3f4e52d54`（run 48570313435）三平台與 CI gate 通過（macos-arm64 第一次沒分配到 runner，只重跑該 job）。`955d749de`（run 48624033661）：linux-x64、windows-x64、macos-arm64 與 CI gate 全部通過 | GitHub Actions |
| 設計審查（Opus／high） | 照改 5 項（宣告修訂 8 (1)～(5)），其餘不採用的理由在修訂 8 (7) | dev_log「設計審查與純粹 Code Review」 |
| 純淨 Code Review（Fable／high，`pure-code-reviewer`，只給 git 範圍） | 和設計審查重疊的兩項（Client 隱藏屍體、同一 frame 入座又被拒絕）照改；`LeaveOnCorpse` 收成一個函式；結構整理記為之後 | 同上 |

## 2. 改判定（宣告第 6.1 節）

- 實際改到的既有測試 7 條，五點（守的性質、緩的面、緊的面、緩掉的由誰守、證據）列在宣告第 6.1 節的表。
- merge `ab62079b6` 時多一處：`PickupTests` 守恆案 (f) 兩線都改了（本線加「屍體上的件誰都看不到」、I4-search 加「地上且已翻給自己 → Client 要有」）。合成的條件是「容器裡或屍體上、不是自己的樹、沒翻出 → 藏」，翻出的照 I4-search 的判定。兩邊的改法各自已在自己那一線列過五點；屍體還不能翻（第 5 節），所以屍體上的件實際上仍全藏，本線那一條的緊的面不變。
- `RuleLayerTests` 的 digest 案例：merge 時 Tables 加上 I4-search 的 `shippedSearch`，判定不動。

## 3. 和宣告不同的地方

| # | 宣告 | 實際 | 出處 |
|---|---|---|---|
| 1 | 第 4.7 節：死者顯示成死的那一刻起畫屍體 | 加條件：顯示的 tick ≥ `Corpse::tick` 才畫（遠端玩家照內插的時間軸，比確認的狀態晚） | 修訂 5 (1) |
| 2 | 第 7.3 節突變 `pvp-i4death-every-tick` | 不加（等價突變：死者之後每一步身上都是空的） | 修訂 5 (2) |
| 3 | 第 4.8 節：`NoteLeft` 由 `LeaveAsDead` 記 | 留在做決定的地方立刻記（同一 frame 的另一個上繳要看到「已離開」）；清單加入時去重 | 修訂 7 (1)(2)，理由更正見修訂 8 (6) |
| 4 | 第 4.7 節：死者是本人時不畫屍體（以 user 為準） | 只隱藏「這一次死亡」的屍體（`user → lifeTick`）。原寫法讓同一個 user 再死時早先的屍體也消失 | 修訂 8 (1)，兩邊審查都抓到 |
| 5 | 修訂 7 (3)：這一 frame 才入座又被拒絕的人物照舊 `Depart` | 留在清單到下一個 frame 再照規則處理（`Depart` 會讓同一 frame 生成的件失去 holder；修訂 6 以前就有） | 修訂 8 (2) |
| 6 | 第 4.8 節沒寫換彈 | 離場在 `corpse` 時也停掉換彈，和死亡一致 | 修訂 8 (3) |
| 7 | 第 4.6 節：最外層 holder 是屍體 → 對所有 Peer 藏 | merge 後改用 I4-search 的規則（和地上的樹一樣，只給 `Revealed` 有它的連線）。翻找還不認屍體，行為仍是全藏 | 修訂 9 (1) |
| 8 | 修訂 1：`kRulesDigestTag` 加一 | `rules/13`（兩卡都從 11 改成 12，本線後合再加一） | 修訂 9 (2) |

## 4. I4 統合的修訂

已改在 [inventory-i4-integration-declaration.zh-Hant.md](inventory-i4-integration-declaration.zh-Hant.md)，隨本 PR：

- **修訂 8**（S11；原修訂 7，I4-search 先占了 7）：死亡的轉移不進漏斗，和漏斗同屬 `ItemMoveSet`、排在漏斗之前；離場共用同一個函式。使用者原話「S11 照稿」，已核准。
- **修訂 9**（原修訂 8，**待你核准**）：`death` 的 `items` 只留 `on_death`，`on_departure` 拿掉（手動退出與拒絕重連等同死亡、照 `on_death`；掉線類與撤離都刪除）。這是宣告修訂 6（已核准）在統合宣告上的對應改法。

## 5. 沒做、交出去的事

- **交 I4-search 的後續（屍體一案）**：搜的對象認 `Corpse`、屍體的 `Interactable` 與碰撞盒（用規則的 `interaction.reach`）、「調べている」提示、測試。`ShowPlayers` 已照 I4-search 的規則寫，屍體一案只要讓翻找認屍體。
- **交 I4-ui**：屍體的格清單照 `Corpse::character`；屍體上的件本線不畫。
- **交怪物線 M1／M4**：M1 改角色表時把「照 `character` 取格清單」一起改；M4 生成怪物屍體用 `LeaveOnCorpse` 那一套，「空的也留」由 M4 定。
- **之後的整理**（修訂 8 (7) 沒採用的）：Client 畫面交換拆檔、`PoseCharacters` 改成產出一份「要畫的身體」、`CorpseMatch` 改用 `PlayedMatch`。
- **已知、接受**：離場那一 frame 直屬件多可見一個 frame（第 4.6 節）；遠端畫面屍體出現與人物移除可能差一個 tick（未確認）。
- **交主會話**：
  - 突變 `pvp-character-not-shown` 在 gyo2 上基準就超過 runner 的 300 秒（I4-search 核准頁第 5 節同一件）。
  - `origin/gyo2` 上 `performance_overlay` 的 `rs-graph-element-ignored`、`rs-missing-colour-kept` 兩條 find 對不上（#482 改了 `WorldPerformanceOverlayModule.cpp`），hdr 的 `tm-colour-space-encoded` 也一樣。不是本線造成，本線沒改。
