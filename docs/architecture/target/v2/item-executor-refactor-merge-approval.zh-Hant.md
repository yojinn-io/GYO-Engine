<!-- batch: v2-item-executor-refactor -->
# 合併前核准：物品套用 executor 重構（`v8-arch-gyo2-item-executor-refactor`）

日期：2026-12-16。分支 `claude/gyo2-item-executor-refactor-fe8030`（draft PR #512，base `gyo2`）。事前宣告：[item-executor-refactor-declaration.zh-Hant.md](item-executor-refactor-declaration.zh-Hant.md)（修訂 0 動工前核准；實作後修訂 2、3、4）。經過與證據：[dev_log](../../../dev_logs/2026_12_13_gyo2_item_executor_refactor.zh-Hant.md)。

**請你核准的**（兩段式的第二段）：
1. 第 2 節：`--report` 多三行（B′ 登記新 message 的結果）。
2. 第 3 節：和宣告不同的地方（修訂 2、3、4）。
3. 第 4 節：純淨 Code Review 由和實作者同一個模型做。
4. 第 5 節：沒做、交出去的事。

**核准**：2026-12-16，使用者接受第 2～4 節，原話「照建議，都核准」（HANDOFF `v8-arch-gyo2-1216-approve-512-526-500`）。第 5 節交主會話的兩件，合併時記進〈後續小事〉。

照常設授權（HANDOFF `v8-arch-gyo2-1216-merge-when-done`）：本頁沒有待你決定的項、最後一個程式 commit 的 L1 三平台綠、突變 VALID 且存活都已分類、merge-tree 乾淨時，由主會話直接合併，事後通知你。

## 1. 判定的結果

| 項目 | 結果 | 證據 |
|---|---|---|
| 核心 PvP 改前改後（宣告第 7.1 節，以 B0 為準） | B1～B5：一般輸出與 `--report --check` 都逐位元組相同。B6（B′ 之後）：一般輸出相同；`--report` 多三行（第 2 節） | 主 checkout `build/evidence/gyo2-item-executor-refactor/core_b*.txt` |
| 本機 ctest（macOS x86_64） | B0～B3 328/328；B4 326/328（Engine 的 OS 測試 2 條逾時，單獨重跑通過）；B5 331/331；B6 367/367（不帶標籤過濾）。補「原地丟回」測試之後只跑 `world: search:*` 11/11 | dev_log 各批「驗證」 |
| 相關突變（D184，本機） | B1 57/57、B2 44/44、B3 22/22、B4 39/39、B5 60/60、B6 82/82 killed | dev_log 各批；主 checkout `build/evidence/gyo2-item-executor-refactor/b*_mutations*.log` |
| 完整突變重跑（Linux 主機 `docker --context gyo-linux`） | `item-exec-b6`（head `8e1e9271e`、base `42be5a1eb`，changed-files，500 條，2 段，g++-14）：**VALID**，499 killed、0 survived、1 `wrong_failure`。那 1 條是 `fc-pickup-info-without-action`（焦點卡的突變），照宣告第 97 行與 #483 的分類為 `base`：突變的 `GroundView.cpp` 第 49～52 行在 `42be5a1eb..8e1e9271e` 沒改（本卡只改第 84 行），#483 已在 gyo2 的 base 單獨跑確認為 `wrong_failure`；這次沒再跑 classify。`e8bb085a2` 只改 `ItemTree::Take` 的迴圈，沒有突變落在那裡 | 主 checkout `build/evidence/item-exec-b6/` |
| 合併 gyo2（`24a2dc793`，含 #504 翻找屍體） | 4 檔衝突，以本卡的 `ItemStep` 為主接上屍體搜尋（dev_log〈合併 gyo2〉）。ctest 373/373；核心 PvP 對 gyo2 tip：一般輸出相同、`--report` 只多第 2 節的三行；相關突變 5/5 killed（含新補的 `pvp-step-corpse-not-searched`） | 主 checkout `build/evidence/gyo2-item-executor-refactor/merge504_*`、`core_gyo2_24a2dc793*.txt`、`core_merge504*.txt` |
| L1 三平台 | 合併 gyo2 後的 `4af540acc`，run 49898104750（手動 dispatch）：linux-x64、windows-x64、macos-arm64 全部 success。合併前 `e8bb085a2`（run 49793212487）也是三平台 success。前一次 `8e1e9271e`（run 49780089052）被 linux-x64 的警告基準擋下（GCC 14 對 `ItemTree::Take` 的 `-Wstringop-overflow` 誤報），`e8bb085a2` 把 range insert 改成逐個 `push_back` | GitHub Actions；dev_log 〈驗證（B′ 之後）〉 |
| 設計審查 1（B4，Opus 5.5／high） | 修正後可以提交；照改，和宣告不同的寫成修訂 2 | dev_log B4 |
| 設計審查 2（B5，Opus 5.5／high） | 沒有 must；照改 1～3、5～7，第 4 點不改，第 8 點交主會話 | dev_log B5 |
| 純淨 Code Review（B6，Opus 5.5／high，`pure-code-reviewer`，只給 git 範圍 `42be5a1eb..5624c05d7`） | 9 點：第 1 點交你（→ B′），照改 3（部分）、4、7、8（部分）、9（部分），其餘不改並寫明理由 | dev_log B6 的表 |

## 2. `--report` 多三行（請確認）

B6 的 B′ 新登記一個 authority message `TakenOffGround`（接在 `WeaponTaken` 之後），`--report` 在 match、client、local 的 authority 資料表最後各多一行：

```
report match dataset type 23 message TakenOffGround capacity=1024
report client dataset type 23 message TakenOffGround capacity=1024
report local dataset type 23 message TakenOffGround capacity=1024
```

既有的 0～22 號與其他每一行都不變，一般輸出和 B0 逐位元組相同。宣告第 9.2 節「和 B0 不同就停，你已接受的除外」：這三行是 B′ 必然的結果，請確認接受（宣告第 7.1 節修訂 4）。

## 3. 和宣告不同的地方

| 修訂 | 節 | 宣告 | 實際 | 理由 |
|---|---|---|---|---|
| 2 | 4.1 | `ItemStep` 是一個 class | 讀取來源的 class template `ItemStep<Held, Items, Stacks, Ground>`；`Changes()` 只回比對，寫指令的 `Commit` 在 `MoveItems.cpp` | 比對（純）與寫 Kernel 指令分開，不經 System 就能測比對；對應 Bevy `SystemBuffer` 的資料／apply 二分 |
| 2 | 4.1 | — | `Apply` 吃一個 `MoveEffect`，新疊的 id 與落點經 `WorldSays` 給；地上的件是 `LyingItem`（根的數量與 `OnGround` 在樹外） | 撿起的計畫有多個效果；每件仍只存一處 |
| 2 | 4.3 | `ItemTree.hpp` 以外走持有關係的只剩一個檔 | 不只一處（`DespawnHeld`、`ShowPlayers`、只讀一層的兩處、`Corpses.cpp`、`Carried.hpp`） | 盤點更正，設計審查 2 逐處判（修訂 3） |
| 3 | 4.3 | — | 只收 `ShowPlayers` 找最外層 holder 的迴圈（改呼叫 `ItemTree::RootOf`），其餘留著 | 留下的是寫入、或規則本來就是那個形狀；`CarriedIn` 在第 3.2 節排除，交主會話 |
| 3 | 4.5 | `ItemInbox`／`ItemOutbox` 各包一個 `StepQueue` | `StepQueue<ItemAsked>`、`StepQueue<ItemRequestResult>` 的別名 | Resource 的身分由 payload 型別決定，和 Bevy `Messages<M>` 同一模式 |
| 3 | 4.5 | `ItemStep` 拿整組 `ItemReads` | 仍收四個讀取來源 | `ItemStep.hpp` 是公開 header，收 System 的參數形狀依賴方向就反了 |
| 3 | 4.5 | `ItemWrites` 一組 | 再分 `ItemCommit{commands, despawn, taken}` 與 `ItemEffects{spawn, timings, weapons}` | 「只有 `Commit` 發位置與數量的指令」由結構守 |
| 4 | 0、3、4.6 | Q1＝A：同一步才從地上撿起的件不能丟（`TakenThisStep`） | **B′**：規則與 `TakenThisStep` 拿掉，wire 回到 B4 的形；`MoveItems` 的 Commit 對「步首在地上、這一步被接進樹的件」各發 `TakenOffGround`，`SearchItems` 讀它停搜、忘掉。範圍加 `Search.cpp`／`.hpp`、`Components.hpp`、`PvpWorld.cpp` 的登記；Engine 與 Kernel 不動 | 你 12-16 選定（HANDOFF `v8-arch-gyo2-1216-512-taken-by-message`）：何時發生不確定的事，輪詢是笨的方案 |
| 4 | 4.6 | — | `stale` 輪詢「被撿走」那一半拿掉，`RootOf(item) != holder` 留著 | 撿起又丟回後步尾看不出來，輪詢在原理上判不出；「件還在不在 holder 下」是現在的狀態，寫者不只一處，讀狀態才可靠 |
| 4 | 7.2 | 改判定 `[pvp-i4s-drop-taken]`：`refused == TakenThisStep` | `!refused`，且容器在地上、裡面的件仍在它裡面；另加「原地丟回」一案 | 五點檢證在宣告第 7.2 節修訂 4。丟到別處時 Commit 拿掉 Collider、搜尋本來就停，`TakenOffGround` 只有原地丟回時是唯一判據，所以加那一案（`pvp-i4s-taken-not-stopped` 由它殺） |

## 4. 純淨 Code Review 的模型

navigator 規定純淨審查用 Fable；12-16 主會話指示本卡只碰遊戲層，照原計畫用 Opus 5.5／high，和實作者（Opus 5.5）同一個模型。審查者沒有讀文件、設定、註解，也沒有建置。

## 5. 沒做、交出去的事

- **交主會話**：
  - 設計審查 2 第 8 點：`HeldQuery`／`ItemQuery` 與 `PickupHeldQuery`／`PickupInQuery` 是同一型別的兩個名字（既有問題）。
  - `Carried.hpp` `CarriedIn` 和 `ItemTree` 重複最多（過濾、深度上限、照格排序），第 3.2 節排除；要不要記成後續。
- **交 I4-ui #474**：`ApplyToTree` 併進 `ItemStep::Apply`，不再公開；要在 Client 預覽放下後的樹時，在它的宣告提出（宣告第 10.3 節）。`CheckPlace`／`PlanMove`／`PlanPickup` 少了 `rules` 參數。
- **只記下**：`HeldPlace::depth`／`kind` 的 nit（#483 核准頁第 5 節，本卡照舊）。
- **偶發**：B4 的 Engine OS 測試 2 條逾時、B5 的 client.4 一次失敗（單獨重跑都通過，未追；dev_log B4、B5）。
