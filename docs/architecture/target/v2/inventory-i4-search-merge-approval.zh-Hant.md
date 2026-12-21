<!-- batch: v2-inventory-i4-search -->
# 合併前核准：翻找（`v8-arch-gyo2-inventory-i4-search`）

日期：2026-12-11。分支 `claude/gyo2-inventory-i4-search-115668`（draft PR #475，base `gyo2`，已 merge 跟上 `d07f14b91`）。事前宣告：[inventory-i4-search-declaration.zh-Hant.md](inventory-i4-search-declaration.zh-Hant.md)（修訂 7 動工前核准「核准 #476 #475 動工」；實作後修訂 8）。經過與證據：[dev_log](../../../dev_logs/2026_12_10_gyo2_inventory_i4_search.zh-Hant.md)。

**請你核准的**（兩段式的第二段）：第 3 節（和宣告不同的地方，其中兩條是實作中自己定的規則）、第 4 節（I4 統合的修訂草稿）、第 5 節（沒做、交出去的事）。改判定 B、C 已確認（HANDOFF `v8-arch-gyo2-1210-475-judgment-b-c`）。核准後你說「合併」才合併。

## 1. 判定的結果

| 項目 | 結果 | 證據 |
|---|---|---|
| 本機全量 ctest（macOS x86_64，`-L "cpu\|shader"`） | 第 1～4 步 307/307；merge gyo2 後 309/309；審查修正後 309/309 | dev_log「驗證」 |
| 核心 PvP 改前改後（宣告第 7 節） | `res` 16868 行逐行相同，coverage、`own`、`land`、`fall`、`lone` 相同（第 1～4 步之後與審查修正之後各一次）；不同的是權威 digest、protocol hash 與新登記，都是預期的 | 主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-search/core_ab.md` |
| 量測（宣告第 6 節） | T1 最大 848 µs（門檻 1.56 ms）、T2 最大 1.51 ms（3.9 ms）、T4 p99 811 B（58＋2048）、T5 16 幀（≤ 18）；T3 沒有直接量（第 3 節第 5 列） | 同上 `budget.txt`；dev_log 第 4 步的表 |
| 相關突變（D184，本機） | merge 後 55 條 54 killed → 審查修正後 56/56 killed（逐輪見 dev_log） | 同上 `mut_related.log`、`mut_review_fixes.log` |
| 完整突變重跑（範圍 A，Linux 主機 `docker --context gyo-linux`） | head `8651345d7`、base `d07f14b91`：299/299 killed，有效（3 段，K＝3）。容器與 volume 已清 | 主 checkout `build/evidence/i4s-8651345d7/summary.txt` |
| L1 三平台 | `8651345d7`（run 48570044785）：linux-x64、macos-arm64 通過，windows-x64 的警告基準擋下 MSVC C4458（測試的區域變數 `next` 遮住成員）→ 改名 `due`（`6de9af9e8`）。`6de9af9e8`（run 48583036059 第 1 次）：windows-x64 通過；linux-x64 的 `client: departure cutscene: multiplayer: seen late` 偶發失敗（rebuild-batch-plan〈後續小事〉的那一列，gyo2 `e170a3eef`；過場卡 dev_log `2026_12_03_gyo2_cutscene` 第 280～284 行），macos-arm64 沒分配到 runner（排隊 15 分鐘後 cancelled，沒有 step）。重跑失敗的 job（第 2 次）：linux-x64、windows-x64、macos-arm64 與 CI gate 全部通過 | GitHub Actions |
| 設計審查（Opus／high） | 沒有 blocker；照改 1、2、3、4、6（部分）、7 | dev_log「第 5 步 審查之後的修正」 |
| 純淨 Code Review（Fable 5.2／high，`pure-code-reviewer`，只給 git 範圍） | 沒有確定的 bug；本批照改 1、3（部分）、4、5（部分）、6（部分）、11（部分），結構的交主會話 | 同上 |

完整重跑跑的是 `8651345d7`；之後的 `6de9af9e8` 只改了測試裡一個區域變數的名字，不影響突變的結果。

## 2. 改判定（已確認）

- A（宣告第 7 節預期的）：實際在 `ItemRequestTests.cpp`（第一次 E 只開始搜、第二次 E 整個撿起）。
- B：`HandInTests` 的拒絕原因邊界 11／12 → 12／13，加 `NotRevealed == 11` 固定值。
- C：`PickupTests` 守恆 (f) 加「地上且已翻給自己 → Client 要有、holder 相同」。
- 五點的檢證在 dev_log「改判定的檢證」。使用者原話「確認」（side chat 2026-12-10，主會話轉交）。

## 3. 和宣告不同的地方（宣告修訂 8）

| # | 宣告 | 實際 | 理由 |
|---|---|---|---|
| 1 | `SearchItems` 在 FixedUpdate/PostUpdate、`MoveItems` 之後 | FixedUpdate/Last | Kernel 的指令在 stage 結尾才套用；同在 PostUpdate 時讀到舊的 `ItemIn`，把放的人剛翻出的件清掉（`[pvp-i4s-put-unrevealed]` 失敗才發現） |
| 2 | 開始搜由 `SearchItems` 讀 `Interacted` | **E 只由 `MoveItems` 處理**：E 對沒在搜的地上容器時寫 `Searching{holder, 0}`，`SearchItems` 照 `next == 0` 設時間（時間不變）；「搜還是撿」由共用的 `EStartsSearch` 判（伺服器與 Client 提示同一個） | 純淨 Code Review 第 1 點；不改時撿起的那個 E 被 `SearchItems` 再讀一次（新測試抓到）。**實作中自己定的，請確認** |
| 3 | 4.5 沒定「放到沒翻出的件上」 | 目標格裡的件沒翻給自己 → `NotRevealed`（排在 `BadCount` 之後、`SlotTaken` 之前） | 設計審查第 2 點：原本會併進看不到的疊（放的人的件在 Client 上消失）或回 `SlotTaken`（透露那格有東西）。**實作中自己定的，請確認** |
| 4 | — | 這一步才從地上撿起的件，同一步的 `Drop` → `OutOfReach` | 設計審查第 1 點追下去：Kernel 的同步點先套所有 Remove 再套所有 Insert（`engine/ecs/kernel/src/World.cpp:1000`、`:1120`），同一步撿起又丟下的件同時有 `ItemIn` 與 `OnGround`。**I4-move 起就有的缺陷**（任何件都會），本批的測試抓到；漏斗端修，Kernel 不動 |
| 5 | 6.3 的 T3 | 沒有直接量 | 要量每 tick 新實體的位元組得動 net Module（第 9.2 節第 5 條）；N2 的逐 tick 上限由 net 的測試（#415）守 |
| 6 | 4.8 加 `refusal.item.not_revealed` | 沒加 | gyo2 還沒有 Client 的物品拒絕文字表（卡 1 的範圍），交卡 1／I4-ui |
| 7 | 6.1 的執行檔 `object_fps_pvp_search_budget` | `gyo_object_fps_pvp_search_budget` | 同組名字 |

## 4. I4 統合的修訂（草稿，還沒改檔）

照「改文件前先給使用者看」，草稿在共用筆記 `gyo2-i4-search-i4-integration-draft.zh-Hant.md`：開頭加修訂 7（I4-death 先加就改號 8）；§0.1 的例子改成「按 E 開始翻找；正在翻的時候再按一次 E，整個背包連內容撿起來」；S12 一列的「定義者」欄補實作狀態。宣告寫「物品統合 S12 的狀態一格」，但物品統合沒有 S12 這一列（S12 在 I4 統合），所以實作狀態放在 I4 統合。核准後與本批同一個 PR 改。

## 5. 沒做、交出去的事

- **交主會話**：
  - 第 3 節第 4 列的缺陷（I4-move 起就有）。
  - 純淨 Code Review 的結構項（held tree 獨立成最下層、player bundle 的單一出處、`Revealed` 具名 struct、`Carry` 拆開；和 I4-move 純淨 Code Review 第 1、4～6、8、11 點同一張重構卡）。
  - 突變 `pvp-character-not-shown`（`cases` 是 `client:*`）在 gyo2 上基準就超過 runner 的 300 秒。這次不在範圍 A 內，沒碰到；之後改到 `ClientWorld.cpp` 的線會卡住。
- **交 I4-ui**：`Searching` 每個玩家都有（`holder == 0`＝沒在搜）；`Revealed` 要不要繼續送到 Client（Client 可以從件有沒有送來知道翻出了什麼；每次變動整份重送）。
- **交 I4-death**：`SearchItems` 在 Last；`ShowPlayers` 的屍體一條由本批的規則取代（後合的一方處理）；`Rules.cpp` 的 digest 標籤後合的一方再加一。
- **測試缺口**：Client 層看「自己放進去的件」、A 拿走之後照 I4-move 可見性，由 Match 層判定與 I4-move 的測試守，記為缺口。
- **之後**：I4-death 合併後的屍體一案（搜的對象認 `Corpse`、屍體的交互、「調べている」提示、測試）。
