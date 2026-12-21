<!-- batch: v2-item-funnel-refactor -->
# 合併前核准：物品漏斗的整理（`v8-arch-gyo2-item-funnel-refactor`）

日期：2026-12-12。分支 `claude/gyo2-item-funnel-refactor-28935b`（draft PR #483，base `gyo2`；B0 merge 的 gyo2 是 `ffed5c8c2`）。事前宣告：[item-funnel-refactor-declaration.zh-Hant.md](item-funnel-refactor-declaration.zh-Hant.md)（修訂 1 動工前核准；實作後修訂 3）。經過與證據：[dev_log](../../../dev_logs/2026_12_10_gyo2_item_funnel_refactor.zh-Hant.md)。

**請你核准的**（兩段式的第二段）：

- 第 3 節：和宣告不同的地方。其中第 3、4、7 列是實作中自己定的。**已確認**（HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`）。
- 第 5 節：純淨 Code Review「記下、不改」的各項。**已決定開待開卡**（同上）。

第 2、4 節已由你決定過，這裡只列出來。核准後你說「合併」才合併。

## 1. 判定的結果

| 項目 | 結果 | 證據 |
|---|---|---|
| 核心 PvP 改前改後（宣告第 7.1 節） | B1～B6 每批結束時，一般輸出都和 B0 逐位元組相同。`--report --check`：B1～B3 和 B0 相同；B4 多了 `message WeaponTaken` 一行（已接受，第 2 節）；B4 之後都和 `core_b4_report_accepted.txt` 相同。protocol hash 全程不變（`9b164f167dd51f9c`） | 主 checkout `build/evidence/gyo2-item-funnel-refactor/core_b*.txt` |
| 本機全量 ctest（macOS x86_64，`-L "cpu\|shader" -j4`） | 每批 318/318（B6 修正後 318/318） | 同上 `b*_ctest.log` |
| 相關突變（D184，本機） | B1 41/41、B2 69/69、B3 48/48、B4 42/42、B5 23/23、B6 12/12 killed（B2、B4 的第一輪各有 2 條沒 killed，處理見 dev_log） | 同上 `b*_mutations.log` |
| 完整突變重跑（範圍 A，Linux 主機 `docker --context gyo-linux`） | `ifr-bfacb9ff5`（`ffed5c8c2..bfacb9ff5`，508 條，5 段），VALID：507 killed、1 `wrong_failure`。那 1 條是 `fc-pickup-info-without-action`（焦點卡的突變），classify 判為 `base`：在 gyo2 的 base 單獨跑也是 `wrong_failure`，不是本卡帶進的。Mac 本機重現時 `[pvp-focus-card-no-lines]` 有出現（會算 killed），Linux 上為什麼對不上未確認 | 主 checkout `build/evidence/ifr-bfacb9ff5/`（`summary.txt`、`classification.txt`、`fc_pickup_mac_repro.log`） |
| L1 三平台 | run 48959141176（`2f94a7c1b`，手動 dispatch）：linux-x64、windows-x64、macos-arm64 與 CI gate 全部通過 | GitHub Actions |
| 設計審查 1（B3 後）、2（B5 後），Opus／high | 沒有 blocker。設計審查 2 的 should 是第 4 節第 1 列 | dev_log B3、B5 |
| 純淨 Code Review（Opus 5.5／high，`pure-code-reviewer`，只給 git 範圍，**和實作者同模型**，宣告第 9.3 節核准） | 沒有正確性錯誤。16 項中本批照改 #1、#3、#6、#11、#16（部分）；#12 查過不成立；其他見第 5 節 | dev_log B6 |

## 2. 你已決定的（列出供對照）

| 決定 | HANDOFF |
|---|---|
| 動工前核准，Q1＝A（`WeaponTaken` 訊息）、Q2＝A | `v8-arch-gyo2-1210-approve-483-start` |
| B4 的 `--report` 多一行 `message WeaponTaken`：接受，之後以 B4 的輸出為基準 | `v8-arch-gyo2-1212-483-b4-report-accept` |
| `Revealed` 的 pair 換成具名 struct `RevealedItem{holder, item}`（wire 不變） | `v8-arch-gyo2-1212-483-revealed-named` |
| 帳本仍是一個 Resource，內分 `record`／`inbox`／`outbox`；拆成三個 Resource 等 Kernel SystemParam 卡合併後（宣告第 10.4 節） | `v8-arch-gyo2-1212-483-b5-a-and-systemparam-card` |
| 同一步換同型槍跳過拔槍時間：不修，記成已知差別 | `v8-arch-gyo2-1212-483-swap-same-step-known` |
| 第 3 節第 3、4、7 列確認；第 5 節開待開卡「物品套用 executor 重構」；第 4 節第 2 列補前提。原話「3 件都確認，開重構待開卡，第 4 節補前提」 | `v8-arch-gyo2-1212-483-merge-approval-3-5` |

改判定只有宣告第 7.2 節 (1) `[pvp-i4m-s6-draw]`，在動工前核准範圍內。(2)(3) `[ws-pickup-ak]`、`[ws-pickup-change]` 結果不用改（dev_log B4）。

## 3. 和宣告不同的地方（宣告修訂 3）

| # | 宣告 | 實際 | 理由 |
|---|---|---|---|
| 1 | 4.5：帳本拆成三個 Resource，各 System 只宣告自己碰的 | 一個 Resource 內分三部分 | Kernel 的參數上限 16（`SystemTraits.hpp:296`）；你已決定（第 2 節） |
| 2 | 4.3 草圖：`WeaponTaken{actor, slot, tick}` | `{actor, item, tick}`。在不在自己的格、在哪一格，由 `SwitchWeapons` 從 `ItemIn` 讀 | 原本 `MoveItems` 和 `SwitchWeapons` 各判斷一次同一件事（等價突變 `pvp-i4m-wield-in-pack` 存活） |
| 3 | 4.4：Local 的入列 System 在 Main/Update | Main/PostUpdate；`SendItemResults` 不再排在 `AskItemRequests` 之後 | Client 在 Main/Update 送出，入列排在它之後，時間和以前相同（`[pvp-i4m-drop-solo]` 不變）。原本的排序只是為了讓 `NoPlayer` 在同一幀回覆，已經沒用。實作中自己定的，**使用者已確認**（`v8-arch-gyo2-1212-483-merge-approval-3-5`） |
| 4 | 4.4 沒提 | 已記下的編號、玩家不在時再送一次：兩條路都先回記下的結果（以前 Match 先回 `NoPlayer`） | 入列不查玩家之後兩條路合一；既有判定與核心 PvP 不變。實作中自己定的，**使用者已確認**（`v8-arch-gyo2-1212-483-merge-approval-3-5`） |
| 5 | 7.3：`NoPlayer` 的 Local 一例 | 做不出來，改測「經 `ItemRequest` 入列、記在本地 user 名下」 | Local World 在處理第一個請求前就生成本地玩家 |
| 6 | 7.1：`--report` 預告三項差別 | 都沒有出現 | report 不列帳本、不列存取，核心 PvP 也沒有 Local 的入列 |
| 7 | 4.2：`ItemTree::Of` 公開，呼叫端傳根深度 | `Of` 改成私有，對外只有 `OfPlayer`（根 0）與 `OfGround`（根 1）；截斷改用絕對深度 | 純淨 Code Review #3、設計審查 2：根深度的慣例原本在六個呼叫端各寫一次，截斷也和 `Places`／`CheckPlace` 不一致。差別只在地上容器底下第 8 層，照放入規則做不出來。實作中自己定的，**使用者已確認**（`v8-arch-gyo2-1212-483-merge-approval-3-5`） |
| 8 | 4.1：`GroundView` 算出的高度「就是 1」 | 搜出來的件 Client 看得到，所以高度可能大於 1，和權威端相同 | 描述不精確，行為比原本的預設值更接近權威端 |

## 4. 已知差別（核心 PvP 不受影響）

1. **同一步換同型槍跳過拔槍時間**（你已決定不修）：
   - 情境：同一步先把手上的槍移進背包，再把另一把同型槍放進同一格，新那把直接在手上。
   - 誰能觸發：正常操作與出貨的 Client 都做不到，只有改過的 Client 從 wire 送 Move 才行。
   - 後續：批次表〈後續小事〉的「防作弊」一列；重現測試沒有提交。
2. **撿起武器的自動拔出改在下一步判斷**：
   - 前提：自動拔出只在空手時發生，也就是 `ActiveItem` 在 slot 0、而且不在換武器中（`PvpWorld.cpp:599-603`、`MoveItems.cpp:250-253`）。所以這項差別只出現在「空手撿起，又在同一步移動」的情況；手上已經有武器時，以前和現在都不會自動拔出。
   - 同一步撿起又移進容器：以前會有一小段「換武器中」，現在沒有。
   - 同一步撿起又移到自己的另一格：現在從新的那一格拔出。

## 5. 純淨 Code Review「記下、不改」（已決定開待開卡）

本卡的範圍是宣告第 4.1 節的「規則與套用分開」。下面這些要重寫套用的架構，或在範圍外：

- **#2**：撿起不走 plan→apply。`PickupPlan` 用哨兵欄位，`MovePlan` 用 variant；`CarriedPlacer` 另有一份合併迴圈。
- **#4**：步內的數量有三份（樹、`StepChanges::counts`、`Stack`）。審查者建議把步內的樹當唯一來源（Unit of Work），由一個 executor 一次套完。
- **#5**：同一步撿起又丟下的件回 `OutOfReach`，理由對玩家不實。和 Kernel 同步點的順序有關，研究卡 local_83da49c2 已在查。
- **#7**：規則層另收 `rules`；未知定義的防衛只在樹裡有。
- **#9**：`ItemPlans.hpp` 經 `ItemRequests.hpp` 帶進 net／orchestration 的 header。
- **#10**：沒有玩家的請求走 actor 0，並替 entity 0 建空樹。
- **#13**：`BuildItemRequests` 用可為 null 的指標區分 Sim 與 Solo。
- **#14**：`SwitchWeapons` 退回預設武器的分支，重複了「拿出武器」的計算。
- **#15**：`ItemTree` 用平面 vector，`HeightOf` 約 O(n²)；`SlotItem`、`rootOf` 自己走樹。
- **#8**：`DepthOf`／`Within` 的前提只靠檢查順序保證。照 AGENTS §3「誤用不加守衛」，不加 Assert。
- **設計審查 2 的 nit**：`HeldPlace::depth`／`kind` 產品程式碼沒人讀。但 I4-move 的 `[i4m-places]` 在讀，拿掉就要改第 7.2 節以外的判定（第 9.2 節的停止條件），所以只記下。

我的建議：#2、#4、#5 是同一件事（套用收成一個 executor，數量只留一份），合成一張重構卡，等 Kernel SystemParam 卡（宣告第 10.4 節）之後做，那時 `MoveItems` 的簽名也要整理。其餘小項放進那張卡的範圍。

**決定**（HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`）：照建議開待開卡「物品套用 executor 重構」，登記在 feature-lines.zh-Hant.md 背包線的「待開卡：物品套用 executor 重構」一列，本頁只引用。

- 範圍：#2、#4、#5，併入小項 #7、#9、#10、#13、#14、#15。#8 不加 Assert；`HeldPlace` 的 nit 只記錄。
- 觸發：#506（Kernel SystemParam 打包）合併後，而且本卡已合併。
- #5 的修法等研究卡 local_83da49c2 的結論。

## 6. 沒做、交出去的事

- **交 I4-ui #474**：宣告第 10.3 節的三件介面。樹的讀法現在是 `ItemTree::OfPlayer`／`OfGround`（不是 `Of`），I4-ui 宣告第 4 節那一句要跟著改。
- **待開卡**（宣告第 10.4 節）：帳本拆成三個 Resource、`MoveItems` 簽名整理，觸發條件是 Kernel SystemParam 卡合併後；防作弊那一列在〈後續小事〉；物品套用 executor 重構那一列在 feature-lines 背包線（第 5 節）。
