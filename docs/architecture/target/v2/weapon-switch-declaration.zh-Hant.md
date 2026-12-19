# 換槍：事前宣告（`v8-arch-gyo2-weapon-switch`）

任務卡「武器模型分檔的套用」接著做的第二批。2026-11-29 寫，同日照使用者的 U2 決定改寫，再照第 3 節六項的決定（F1、H1、I2、J 表、**L2**、K1）修訂。

**2026-12-01 動工前對照 I1（#390 合併後的 gyo2 `2711c750`）**：新卡「任務卡」換槍 #384 接手。對照結果與兩題的決定寫在第 0.6 節；正文裡「待 I1 定案後照改」的地方，以第 0.6 節為準。

這一階段只寫事前宣告、交使用者核准；核准前不寫實作程式。作者 Opus 5.5／high。

屬上段：會改輸入、網路協議（`PlayerInput` 的 codec）、權威資料（新的 component）、資料格式（武器定義、模式配置）。L2 之後，**核心 PvP 的對戰行為也會變**（第 0.4 節）。

**排序：這批排在兩批之後**（HANDOFF `v8-arch-gyo2-inventory-u2-kernel-relationship` (3)）。

- ① Kernel 通用 Relationship：`v8-arch-gyo2-kernel-relationship-general`（#387）。
- （net 批）
- ② I1：武器實體掛在玩家的裝備欄。
- （I2：撿起，訓練圖那一把）
- （存檔批：`v8-arch-gyo2-save-loadout-rules` 的「身上」上繳、結算傳回、撤 D7）
- ③ 這批：換槍，切換 `ActiveItem`。
- ④ 背包、容器、搜屍：I4 起。

整體順序 #387 → net 批 #393 → I1（含 W1）→ I2 → 存檔批 → 換槍 → I4 起；I1、I2、存檔批三批接著合（`v8-arch-gyo2-inventory-i1-b`，改了 `-weapon-switch-review-7` 的順序；兩者使用者都是「照建議」）。這批要等 ①② 合併；存檔批和這批的先後，使用者沒有另外指定（影響第 4.1 節的出貨內容，見第 0.5 節）。

①② 合併以前，這份宣告只是計畫：

- 第 2 節寫的是「②做完後的形」，不是現在的程式。
- ①② 的宣告定下的名字與格式，和這裡不同時，以它們為準，這份照著改。

出處：

- 使用者 2026-11-29：
  - 原話：「Patchwood AK也要加到 repo 中，這個版本我想看到在遊戲中出現。第一人稱和第三人稱都要有。」
  - 同日四個選擇：「遊戲中按鍵換槍」、「照交付放兩份」、「先照 Nailer 的比例（推薦）」、「我算初值，你看畫面調（推薦）」。
  - 選 (b)：留在這張卡，#381 合併後開新的 PR。
- 主會話轉來的兩次要求：
  - 第一次：「這個開始先寫宣告」，要寫清楚四件事：W1 的關係、第三人稱的槍歸誰、輸入／協議／權威資料對照參考實作、已定的細節。
  - 第二次：U2 的決定、排在 ①② 之後、不設計 `Loadout` 之類的暫代、以 #382 的 I1～I7 為準。
  - 第三次：使用者對第 3 節六項的決定（side chat 2026-11-29），照它們修訂；L 選的是 L2，不是推薦的 L1。
- HANDOFF：
  - `v8-arch-gyo2-weapon-switch-f`、`-h`、`-i`、`-j`、`-l`、`-k`（`gyo2` 8f8dfa3e 起）
  - `v8-arch-gyo2-authority-hash-not-fixed-needs`（34e954e8）、`v8-arch-gyo2-save-loadout-rules`（a9790ca8）
  - `v8-arch-gyo2-weapon-switch-review-1`～`-7`（`-2a`、`-2b`）：使用者審 bd7873f7 第 10 節 7 項（dd8e13dc）
  - `v8-arch-gyo2-weapon-switch-approved`：使用者核准 b9dfeb4e（「#384 #389 核准，動工」），順序不變
  - `v8-arch-gyo2-inventory-i1-a`（`ActiveItem` 由 I1 引入）、`-b`（順序）、`-d`（子彈在 I1 做成物品）、`-e`（`:265` 在 I1 改）（`gyo2` 692bc14a 起）
  - `v8-arch-gyo2-inventory-u2-kernel-relationship`
  - `v8-arch-gyo2-inventory-u3`、`v8-arch-gyo2-inventory-u4`、`v8-arch-gyo2-inventory-u4-search-budget`（`gyo2` 3d76bbfa 起）
  - `v8-arch-gyo2-weapon-system-split`
  - `v8-arch-gyo2-weapon-model-u1-folders`
  - `v8-arch-gyo2-weapon-model-draw-hide-emptyhand`
- 研究 #382：`inventory-equipment-research.zh-Hant.md`，分支 `claude/gyo2-inventory-research-d29919` 的 `960ef8b6`。用到第 3.1、3.3、4.1～4.3、5、7、10 節。
- 模式配置宣告第 6 節：`mode-config-declaration.zh-Hant.md:265`，W1 與 W3 `loadout_switch`。那一句被 L2 與 `-review-2b`（拿掉開關）覆蓋；**改寫在 I1 的 PR（#390）裡做**，句子照 `-review-3`，這批不改（`v8-arch-gyo2-inventory-i1-e`，第 4.4 節）。
- I1 統合宣告（#390）：`inventory-integration-declaration.zh-Hant.md`，分支 `claude/infallible-mayer-554ad2` 的 `c64dbfc6`。第 2.3 節列了這份要跟著改的地方，照第 0.5 節處理。
- 批次表：`rebuild-batch-plan.zh-Hant.md` 第 90 行（W1／W2）。
- 前一批：`weapon-model-apply-declaration.zh-Hant.md`、`docs/dev_logs/2026_11_28_gyo2_weapon_model_apply.zh-Hant.md`。

base：`origin/gyo2` 的 `8f8dfa3e`（含 #381 的合併 `ba02aa57`）。第 2.1 節的行號是 `1e9b1b7d` 時讀的；到 `8f8dfa3e` 之間遊戲與 Engine 的程式只有同一行內的改動（每個 hunk 的增減行數相同），行號不變。

---

## 0. 前提與結論先講

### 0.1 用遊戲的例子

你在核心 PvP 或練習場拿著射釘槍（Nailer，主武器欄），按 `2`：

1. 第一人稱的射釘槍播 `Hide`，收下去。
2. 收完的那一刻，手上換成副武器欄的 Patchwood AK，播 AK 的 `Draw`，拿上來。
3. 拿好以前不能開槍、不能換彈。拿好以後照 AK 自己的數值打：傷害、射速、換彈時間都是 AK 的。
4. 彈匣本來就各在各的槍上（② 之後，`Magazine` 是武器實體的 component）。

對手在第三人稱看到：你手上的槍在「收完」那一刻從射釘槍變成 AK。按 `1` 換回去。死了重生，回到主武器欄。

兩個模式的換槍規則一樣，都能換（第 3.5 節 L2）。練習場練的，就是戰場打的。身上帶什麼不由模式決定，由玩家自己的存檔決定（`v8-arch-gyo2-save-loadout-rules`）；這批的換槍只看「裝備欄裡有幾把」。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| 物品是實體。角色本身是 holder，身上的格子（主／副武器…）是裝備欄，用 `ItemIn{holder, slot}` 表示；`ItemIn` 建在 Kernel 的通用 Relationship 上。不做 `Loadout` 暫代 | `v8-arch-gyo2-inventory-u2-kernel-relationship` (1)(2) |
| 「目前拿哪一把」不是位置：玩家身上的 `ActiveItem{slot, since}`。`since` 是換槍開始的 tick，`Hide`→`Draw` 從它推算 | 研究 #382 第 3.3 節、第 5 節 |
| 換槍是每一步的輸入：`PlayerInput` 加 `std::uint8_t select`（0＝沒按） | 研究 #382 第 4.3 節 |
| 換槍＝舊武器 `Hide` 播完 → 換網格與片段來源 → 新武器 `Draw`；不另做換槍片段 | `v8-arch-gyo2-weapon-model-draw-hide-emptyhand` (2) |
| **換槍不設玩法組**（原話「拿掉開關。」）：武器實體與 `ActiveItem` 固定登記、一律存在；能不能換由裝備欄裡有幾把決定，只有一把時 `select` 不理。推翻模式配置宣告第 6 節的 `loadout_switch`（`:265`） | `v8-arch-gyo2-weapon-switch-review-2b` |
| **L2：所有模式都開換槍**（當時的原話另說「所有模式的裝備欄目前都是主、副兩把」「裝備內容由模式設定決定」；裝備從哪裡來，後來由下一列改定）。覆蓋 `:265`「核心 PvP 不開＝只有一把、不出現切換的 component」 | `v8-arch-gyo2-weapon-switch-l`；方向同 `v8-arch-gyo2-mode-config-u3`「遊戲規則也不應該綁定地圖」 |
| **存檔與裝備的規則**：裝備來自 Client 存檔的「身上」那一塊；模式設定不放起始裝備、不限制能帶什麼；新玩家沒有預設裝備，找商人拿一把射釘槍＋120 發（商人的資料）；Gateway D7 的存檔服務撤掉（不在這批） | `v8-arch-gyo2-save-loadout-rules` |
| F1：W1 單獨一批，和 #387 並行，由主會話另開卡 | `v8-arch-gyo2-weapon-switch-f` |
| H1：角色只寫掛點 `sockets`，握法 `grip` 寫在武器的 `world/` | `v8-arch-gyo2-weapon-switch-h` |
| I2：AK 全自動；`rules.automatic`，`holds` 加 `Fire` | `v8-arch-gyo2-weapon-switch-i` |
| J：第 3.4 節的表當初值，之後使用者自己改 `weapon.json` | `v8-arch-gyo2-weapon-switch-j` |
| K1：`Charge` 放進 repo、登記 catalog，這批不播 | `v8-arch-gyo2-weapon-switch-k` |
| U1 (a)：武器檔帶片段；手臂檔只帶骨架與網格；取樣一次，照骨名複製；Engine 不改 | `v8-arch-gyo2-weapon-model-u1-folders` |
| AK 的檔照交付放：`viewmodel/` 與 `world/` 各一份貼圖 | 使用者 2026-11-29「照交付放兩份」 |
| AK 換彈聲 `magazine_in` 在 1.727 s：照 Nailer 的比例，1.887 s／3.733 s × AK 的 3.417 s | 使用者 2026-11-29「先照 Nailer 的比例」 |
| 擺放（第一人稱的位置、第三人稱的握法）的初值由這張卡算，使用者看畫面調 | 使用者 2026-11-29「我算初值，你看畫面調」 |
| U3 (a)：核心 PvP 的射釘槍也是武器實體，掛玩家裝備欄，彈藥與冷卻在武器上，開槍只有一條路。權威 digest 的組成會變；核心 PvP 的結果（位置、命中、血量）要逐位元相同，用 A/B 證明 | `v8-arch-gyo2-inventory-u3` |
| U4 (a)：只回滾每一步輸入改的值（`ActiveItem`、`Magazine`、`WeaponTiming`）；撿起、丟下、搬動只在 Match 改，Client 不預測。使用者附帶要求防複製：只有 Server 生成、刪除物品，操作請求冪等，守恆測試 | `v8-arch-gyo2-inventory-u4`、`-u4-search-budget` |
| 素材用 art-source 的 `patchwood_ak/version03/export/`。它符合素材標準第 3.1 節第 7 條：單位 100，Armature 與根物件縮放 1 | 前一批 dev_log「第三次交付」；使用者「b，第7條和讀檔檢查都加」 |

### 0.3 結論

- 這批做三件事：
  - 在 ② 的武器實體與裝備欄上，加 `ActiveItem` 與 `select`，做 Match 判定、Client 預測的換槍。
  - 放進 AK 的素材與定義。
  - 第一人稱、第三人稱照 `ActiveItem` 畫。
- W1 單獨一批，和 ① 並行，由主會話另開卡（第 3.1 節 F1，已定）。
- 第三人稱的握法歸武器（第 3.2 節 H1，已定）。
- AK 做成全自動（第 3.3 節 I2，已定）。
- **所有模式都能換槍**（第 3.5 節 L2，已定）。核心 PvP 的對戰行為因此改變，影響見第 0.4 節。
- **裝備從哪裡來不寫死**：換槍規則只要裝備欄裡有 N 把（0 把也成立），不管是存檔、商人、測試還是暫時的開發設定放進去的（第 4.1 節「裝備怎麼放」）。
- Engine 不改：剛體網格的零件照節點擺，renderer 已支援（`Pipeline3d.cpp:194-197`）。
- #382 的 U3、U4 已定，都是 (a)，和這份原本的假設一致（第 0.2 節）。
- 換槍不生成、不刪除物品，也不改 `ItemIn`：只改玩家身上的 `ActiveItem`，以及舊武器 `WeaponTiming` 的換彈中止。所以 U4 的防複製要求（物品操作的冪等、守恆）不經過這批的程式。第 5 節仍加一條守恆的確認：換槍前後，每把武器的 `ItemIn` 與總數不變。

**六項都已定**（第 3 節）。動工前核准要看的是第 10 節的清單。

### 0.4 L2 改變了什麼

L1 時，核心 PvP 只多一個永遠是 0 的 `select`，整個核心 PvP 可以拿來逐位元比。L2 之後不再是這樣：

| 項目 | L1 時（舊稿） | L2 之後 |
|---|---|---|
| 核心 PvP 的裝備欄 | 只有 Nailer | 帶什麼照玩家的裝備（第 4.1 節），可以有 AK。帶 AK 的玩家多一個武器實體 |
| `ActiveItem` | 只在練習場 | 一律存在（不設開關，`-review-2b`） |
| `select`、hold `Fire` | 核心 PvP 永遠 0 | 兩個模式都真的會用到 |
| 核心 PvP 的 `rulesDigest` | 不變 | 不設玩法組，`sets` 不變。AK 的定義若放進模式的清單（照 W1／I1，第 9 節）才變。**待 I1 定案後照改**：照 #390，AK 加進遊戲內容的安裝清單，模式不列，`rulesDigest` 因清單多一把而變（第 0.5 節） |
| 核心 PvP 的權威 digest | 只有 `PlayerInput` 那一欄 | 多了 `ActiveItem`、AK 的武器實體（`Item`、`Magazine`、`WeaponTiming`、`ItemIn`） |
| 實體編號 | 不變 | 可能位移：帶的武器實體數不同，之後生成的實體拿到的編號會不同（第 6 節的投影照 `Owner` 對應） |
| 存檔與 Match 對外的回報 | 不變 | 這批不碰。Gateway D7 的存檔服務（`PlayerSave.hpp`、`SaveSync.hpp`、`MatchSaves`）照 `v8-arch-gyo2-save-loadout-rules` 會撤掉，另一批做、時機待定；這批不讀不寫它，也不靠它給裝備，所以撤掉在這批之前或之後都不用改這批。「身上」上繳 Match、結算傳回 Client 的資料結構與 codec 是存檔那一批的事，這批不加 |
| 驗證 | 整個核心 PvP 逐位元比 | 分兩部分：只拿 Nailer、不換槍的場次逐位元比結果；換槍與 AK 的場次另寫 world、rollback、network 測試（第 5、6 節） |
| `mode-config-declaration.zh-Hant.md:265` | 照舊 | I1 的 PR 裡改成 `-review-3` 的句子，這批不改（`-inventory-i1-e`，第 4.4 節） |

使用者審過：「沒問題」（`v8-arch-gyo2-weapon-switch-review-1`）。

審過後定下的兩項：

- **不設 `loadout_switch` 玩法組**（`-review-2b`，原話「拿掉開關。」）。武器實體與 `ActiveItem` 固定登記、一律存在；能不能換只看裝備欄裡有幾把，只有一把時 `select` 不理。理由：留開關就有兩條程式路徑（有／沒有 `ActiveItem`），之後的背包、等級都得顧到「沒開」那條；開關原本的前提是 11-27 的「核心 PvP 只有一把」，已經被 L2 覆蓋。
- **不採「起始裝備寫在模式配置」**（`-review-2a`，原話「這個有問題，玩家應該把裝備、武器配置寫在自己的存檔裡。而不是公共的模式設定裡。」）。裝備來源照 `v8-arch-gyo2-save-loadout-rules`，這批不寫死裝備從哪裡來；換槍規則只依賴「裝備欄裡有 N 把武器實體」；兩個模式的 json 都不放起始裝備；測試直接給定裝備欄的內容（第 4.1 節 T1）。裝備欄有哪幾格（現在是主、副）仍照 #382 放角色資料。

**權威 hash 不依賴固定的玩法需求**（使用者原則，`v8-arch-gyo2-authority-hash-not-fixed-needs`）：

- 武器幾把、裝備欄幾格、有沒有等級，只放在資料裡（玩家的存檔、角色資料、模式配置的規則）。
- digest 是每個 component 各自的 `HashValue`，實體與 component 有幾個就算幾個，不寫死數量；`ActiveItem.slot` 是 `std::uint8_t` 的欄位編號；`select` 指到沒有武器的欄就不理。所以 1 把、2 把、N 把都成立。
- 這份宣告裡的「兩把」「Nailer＋AK」「主、副」都是**資料**，不是規則、判定或 hash 的前提。測試的規則部分用 0、1、2、3 把的裝備各跑（第 5 節）。

### 0.5 待 I1 定案後照改（#390 統合宣告第 2.3 節）

I1 統合宣告（#390，`c64dbfc6`）第 2.3 節列了這份要跟著改的地方。它們照的是使用者已定的決定（`-inventory-i1-a`、`-b`、`-d`、`-e`、`-weapon-data-b`），不必重新核准；但 I1 還沒定案、還沒合併，所以這裡只**標明**，正文原句留著，旁邊標「待 I1 定案後照改」。I1 合併後、開工時照 I1 的定案改寫正文；改的時候若發現某一處改變了已核准的規則意思，照第 8.2 節停下。

| # | 這份的位置 | 原句 | #390 第 2.3 節的改法 | 會不會改變已核准規則的意思 |
|---|---|---|---|---|
| 1 | 第 2.2 節 | 模式規則表有 `weapons`、`items` | 遊戲內容的兩張安裝清單（S1、S2），模式不列 | 不會：原句本來就寫「照 W1／I1」 |
| 2 | 第 4.1 節「模式」、第 0.4 節、第 4.2 節 `rulesDigest`、第 8.3 節 (b) | AK 放進 W1／I1 定的清單；放在模式裡才改模式 json、才變 `rulesDigest` | AK 加進 `weapons/weapons.json`、`items/items.json`，兩個模式 json 都不動；`rulesDigest` 因清單多一把而變；`ModeTests.cpp:42-56` 不動 | 不會：原句已列「不在模式裡」這一支 |
| 3 | 第 4.1 節「裝備怎麼放」、第 5 節、第 8.2 節 | 測試 T1；出貨 S1／S2／S4 | T1 用 I1 的 S7 入口；S2（暫時的開發參數）、S4（I1 的暫時給法）不再需要 | 換槍規則不變；**出貨的選項變少**：存檔批在這批之後才合時，S1 用不了、S2 也沒了，照第 8.2 節停下（不是規則意思的改變，是動工條件） |
| 4 | 第 4.2 節「權威資料」 | 這批新加 `ActiveItem{slot, since}` | `ActiveItem{slot}` 由 I1 引入（固定登記、初值＝第 1 個有武器的格，照裝備欄的格序）；這批加 `since` 與目標 | 不會：初值、存在、複製、回滾的規則與已核准的相同，只是換一批做（`-inventory-i1-a`） |
| 5 | 第 4.3 節「第一人稱」 | 這批把 `viewmodels` 改成從 `weapon.json` 讀、拿掉 `kViewmodelWeapon` | I1 已做（C3）；這批只做多把切換顯示與收槍、拔槍片段 | 不會：這批的範圍變小 |
| 6 | 第 6 節第一部分 | 「只拿 Nailer」照 I1 或存檔批留下的給法 | 用 S7 入口給每個玩家一把 Nailer（I1 第 6 節的同一個做法） | 不會：`-review-5` 已寫由 I1 重寫 |
| 7 | 第 4.2 節規則 1（`-inventory-i1-d` 帶來的，不在第 2.3 節） | 換槍中止換彈，彈藥不補 | 子彈在 I1 做成物品、換彈從身上扣；「不補」＝中止的換彈不改彈匣、也不扣身上的子彈 | 看 I1 的扣法：換彈結束才扣→不會；換彈開始就扣→會，照第 8.2 節停下 |
| 8 | 第 4.4 節 | 這批改 `:265` | I1 的 PR 改（`-inventory-i1-e`） | 已改（使用者定的，從核准清單拿掉，第 10 節） |

### 0.6 I1 合併後的對照（2026-12-01）與動工前的兩個決定

對照的是 I1 合併後的程式（`origin/gyo2` `2711c750`，I1 merge `6edddf26`），不是 #390 的宣告文字。下表 12 項都只是位置、名字、單位或「I1 已做」，照 I1 的形狀寫，規則的意思不變；第 0.5 節的 8 列都包含在內。

| # | 這份原寫 | I1 合併後的程式 | 這批怎麼寫 |
|---|---|---|---|
| 1 | 模式 `rules` 的 `weapons`、`items`（第 2.2、4.1 節） | 遊戲內容的安裝清單 `weapons/weapons.json`、`items/items.json`，讀進 `GameRules::weapons`、`items`；模式不列 | AK 加進兩張清單，兩個模式 json 不動；`rulesDigest` 因清單多一把而變 |
| 2 | `weapon.json` 的 `rules` 平鋪 `shotDamage`…`reloadSeconds`，加 `hideSeconds`、`drawSeconds`、`automatic`（第 3.1、3.4 節） | 兩層（`WeaponRules.cpp`）：`rules` 有 `shot_damage`、`maximum_shot_damage`、`shot_range`、`cooldown_seconds`、`body_action`；選填的 `rules.magazine{capacity, reload_seconds, caliber}`；鍵名 snake_case；傷害寫「點」，程式換成 milli | AK：`shot_damage` 20、`maximum_shot_damage` 40（J 表的 20,000、40,000 milli）；`magazine{30, 2.0, "rifle"}`；`body_action` `shoot`；`hide_seconds`、`draw_seconds`、`automatic` 放在 `rules` 那一層，三個都必填（程式不留預設，和 S1 同一個原則）；Nailer 照 J 表填 0.367、0.833、false |
| 3 | `ActiveItem{slot, since}`，`slot` 是 `std::uint8_t`（第 0.4、4.2 節） | I1 引入 `ActiveItem{slot}`，`slot` 是 `std::uint32_t`；生成與重生＝`FirstWeaponSlot`；公開複製、回滾 | 這批只加 `since` 與目標 |
| 4 | `select` 1～9＝第 n 個「武器欄」（第 4.2 節） | 裝備欄含口袋：`primary`、`secondary`、`pocket_1`～`pocket_4`（S5，`ItemIn.slot` 1 起算） | `select`＝S5 的格號（含口袋）；指到沒有武器的格（空格、口袋裡的子彈）不理 |
| 5 | 測試 T1：I1 的入口或測試 helper（第 4.1 節） | S7：`CarriedAtEntry`、`PlanCarried`、`PutCarried`（`world/Carried.hpp`） | T1 用 `PutCarried`／`CarriedAtEntry` |
| 6 | 規則 1「換槍中止換彈，彈藥不補」；第 0.5 節第 7 列 | 子彈是物品（`Stack`），**換彈結束那一步**才從同 `caliber` 的疊扣（`PvpWorld.cpp` `UseWeapons`） | 中止＝`reloadEndTick = 0`：彈匣不改、身上的子彈不扣。第 0.5 節第 7 列的「不會」那一支，不停 |
| 7 | 第一人稱：`viewmodels` 從 `weapon.json` 讀、拿掉 `kViewmodelWeapon`、每把各一組、只畫目前那把（第 4.3 節） | I1 已做（`AddViewmodel` 每把一組，`PoseViewmodel` 只畫 `HeldView.weapon` 那組） | 這批只加收槍的 `Hide`、拔槍的 `Draw` 片段與拉伸 |
| 8 | 第三人稱：每把各生成、只顯示目前那把（第 4.3 節） | I1 已做（`heldWeapons`，照 `HeldView` 換）；**握法仍在角色 `presentation.json` 的 `weapon`**（`CharacterRig::weaponMount` 一個） | H1（角色 `sockets`＋武器 `world/character.json` 的 `grip`）這批做 |
| 9 | `mode-config-declaration.zh-Hant.md:265`（第 4.4 節） | 已是 `-review-3` 的句子（I1 的 PR 改，含「武器實體的 component 與 `ActiveItem` 固定登記」那一處） | 不改 |
| 10 | `PlayerInput` codec 3 → 4、`holds` 加 `Fire`（第 4.2 節） | 仍是 3；`presses` 用 4 位（多了 `Interact`）、`holds` 用 2 位 | 照原寫。I2（#401）、揮拳（#397）、斷線保留座位（#406）都不改 `PlayerInput`，沒有要一起升的 |
| 11 | 第 6 節「只拿 Nailer」場次的給法 | I1 第 6 節：S7 給每人一把 Nailer 與子彈 | 照 I1 |
| 12 | 測試用 0、1、2、3 把（第 5 節） | 出貨的角色只有兩個武器格（`primary`、`secondary`） | 3 把的情況用測試自己的 `GameRules`（多一個武器格）；換槍規則不讀出貨的角色資料 |

**兩題的決定**（HANDOFF `v8-arch-gyo2-weapon-switch-after-i1`；使用者原話「照建議」，主會話轉來）：

1. **現在動工（A）**。第 8.2 節「動工時存檔批還沒合併（S1 用不了）就停」這一條，由使用者 12-01 的 `v8-arch-gyo2-i1-b-lifted`（「換槍 #384 只等 I1」）取代。換槍本身用測試驗（S7 的 `PutCarried`／`CarriedAtEntry`）。
2. **AK 用新的口徑與新的子彈物品（B）**，不和 Nailer 共用 `nail`：`caliber` 為 `rifle`；子彈物品 `items/rifle_ammo/item.json`（`slots: ["pocket"]`、`stack: 60`、`ammo{caliber: "rifle"}`，照 `nail_ammo` 的形）。

**遊戲裡拿到 AK 的來源**（同一個 HANDOFF 代號，主會話轉來）：訓練圖的擺放點擺一把 AK 與幾盒步槍子彈，這筆資料在 #384 加（AK 與子彈物品要等 #384 才有）。

- I2（#401）先合：照它的擺放點（item.json version 2 的 `ground`）寫。
- I2 後合：#384 先合；I2 合併後 merge gyo2 再補上（I2 宣告第 9.3 節：#384 先合時，I2 把 `item.json` 升 version 2 時連 AK 一起加 `ground`）。
- 數量（卡片定）：AK 一把（`rounds` 30），步槍子彈兩盒（各 `count` 60）；重生秒數照 I2 訓練圖的寫法（武器 30 s、子彈 15 s）。
- **（2026-12-01 實作）** I2 先合（merge `9b29dba7`），照它的擺放點格式加在 `scenes/pvp_arena.json`：id 204 AK 在 (6.5, 0, 6.5)、id 205／206 步槍子彈在 (7.3, 0, 6.3)／(7.7, 0, 6.3)（Nailer 那一組的旁邊、離出生點 (5, 0, 5)、(5, 0, 7.5) 都近）。AK 與 `rifle_ammo` 的 `item.json` 升 version 2，加 `ground`：AK `size` [0.9, 0.12, 0.25]、`color` [0.45, 0.3, 0.2]；步槍子彈 `size` 同釘子盒、`color` [0.4, 0.55, 0.25]（和釘子盒分得出來）。

**拔槍途中可以換**（HANDOFF `v8-arch-gyo2-weapon-switch-draw-interrupt`，使用者原話「拔槍途中可以換」）：實作時卡片原本把拔槍期間也算成「在換」而不理 `select`（設計審查 #11 指出、交使用者），使用者選 B：拔槍途中可以再換，收槍期間照規則 2 不理。改在第 4.2 節規則 4。

**AK 第一人稱的擺放初值改算**（2026-12-02，試玩時使用者「第一人稱的AK沒有出來」）：原本讓兩把槍的 `main_j` 對齊，但 AK 是剛體、沒掛在 `main_j` 上（AK 片段裡整副手臂繞著槍的原點擺，`main_j` 不是握槍點），結果 AK 在畫面下緣之外。改成讓兩邊片段 Idle 第 0 幀的右手 `RightHand1` 落在同一點：`offset_meters` (0.066573, -0.177881, 0.532821)，旋轉同 Nailer。仍是初值，使用者看畫面再調。

**AK 第一人稱的旋轉改算**（2026-12-02，試玩截圖：槍和雙手整組橫著，使用者「你槍口完全不對位置呀」）：上一段只改了位置，旋轉沿用 Nailer 的 `[8.2115, 180, 0]`；但兩把槍的錨點軸向不同（Nailer 的 `main_j` 有自己的轉向；AK 的錨點是模型根節點，槍管沿 +X），AK 的槍管因此朝左。改成 `rotation_degrees` `[0, -90, 0]`（+X 轉到正前方 +Z，上方不變；沒有照搬 Nailer 的 8.2° 傾角，那會讓 AK 槍口上翹 8°），`offset_meters` 照同一個條件（右手 `RightHand1` 落在 Nailer 的右手位置）重算為 (0.146573, -0.168916, 0.737641)。使用者看了畫面：「槍的位置方向對了。但是你得往後移動」——整組往鏡頭拉近 0.3 m（z 0.737641 → 0.437641；槍托末端離鏡頭約 0.06 m、右手約 0.3 m，不再對齊 Nailer 的右手）。拉近的量是卡片定的。再看畫面：「位置還得往後一些」，並給了參考圖（CS2 的 AK 第一人稱：看不到槍托，機匣尾端出畫面右下，準星在畫面中心偏右下）。照參考圖定：深度再往後 0.15 m（槍托退到鏡頭後面），槍口（槍管最前端）落在參考圖量到的 NDC (0.215, -0.17)，`offset_meters` (0.184273, -0.165416, 0.287641)。使用者看了三種遠近的截圖選了這個距離，再要「槍放低，看得到頂面、槍托在畫面外」，看了三種放低的截圖選「抬 7°、整把往下 3 cm」，並要「槍口的延長線對準準心」。定為：槍管前端在相機座標 (0.1827, -0.1113, 0.9185) m，槍管指向視線中軸上 1.825 m 的點（上抬 6.86°、往內轉 11.40°），`rotation_degrees` [-149.336, -76.7208, 148.6504]（＝先繞 Y 轉 -90°，再往內轉、上抬；X→Y→Z 的 Euler 寫出來不直觀）、`offset_meters` (0.304093, -0.285369, 0.316210)。擺放的數值之後由使用者做工具來調：測試只守機制（每把武器照它的定義擺放、照它的檔案組握法），不檢查數值好不好看；「槍管延長線通過準心」是使用者的要求，交給調整工具支援。AK 第三人稱握法也重算（原本的軸對應把槍管對到 Nailer 的握把方向、且沒算手骨的縮放）：槍管對角色前方、真實大小，見 dev_log。不設綁數值的突變（使用者：「這個不用突變，我後續會做一個工具來調整」；Nailer 同樣，原本寫死 Nailer 第三人稱握法數值的兩處測試改成讀檔比對）。

**撿起與換槍**（卡片判，主會話同意）：空手撿到武器直接拿在手上（I2 第 4 節第 6 條），不經收槍、拔槍，`since` 與目標都不動。

**I2、存檔批的對照**：規則不衝突。存檔批（#404）、#406 和這批是 `PvpWorld.cpp` 同檔不同段；#406 的空座位把 `PlayerInput` 寫成 `{}`，`select` 是 0，相容。

---

## 1. 成熟方案（源碼）

| 參考 | 看到的做法 | 這批怎麼用 |
|---|---|---|
| lightyear `demos/projectiles/src/protocol.rs:113-133` | 會影響遊戲的動作（`Shoot`）放在**預測的輸入**裡；UI 的切換（`Cycle*`）另開一個 `ignore_rollbacks` 的輸入 | 換槍會影響能不能開槍，是遊戲的動作。`select` 放進 `PlayerInput`，跟著預測與 rollback |
| 同上 `protocol.rs:167`、`shared.rs:200-223` | 武器的時序狀態 `.replicate().predict()`。開槍的冷卻用「上次的 tick」算；rollback 重播時，預測的狀態先還原 | `ActiveItem.since` 是同一個想法：用 tick 記，重播時跟著還原 |
| Bevy `bevy_ecs/src/relationship/mod.rs:60-100`、flecs `examples/cpp/game_mechanics/inventory_system/src/main.cpp:279-281` | 物品是實體，位置用 Exclusive 的關係；機制在 Kernel | ①② 的事；這批只讀「玩家的某一欄裡是哪個實體」 |
| Bevy `examples/camera/first_person_view_model.rs:99` | 第一人稱的手臂是相機的子 entity | 前一批已照做（`AddViewmodel`）；這批每把槍各一組 |
| GYO 自己 `ClientWorld.cpp:887-898`（`ViewmodelClipAt`） | 換彈片段**拉長或壓縮到規則的換彈時間**（`progress × Duration()`），畫面跟著權威的時間走 | `Hide`、`Draw` 照同一個方式：片段拉到規則的收槍、拔槍時間 |

沒看到源碼的：Unreal Lyra 的 QuickBar（`ActiveSlotIndex`）與 EquipmentDefinition（武器自帶 `AttachSocket`、`AttachTransform`）。研究 #382 第 11 節同樣標了**未確認**，所以不當依據。

---

## 2. 現況，與 ② 之後的形

### 2.1 現在的程式（`1e9b1b7d`）

- `sim::CombatRules`（`CombatRules.hpp:20-32`）同時裝了生命、部位倍率、武器的數值：
  - 生命：`maximumHp`、`respawnSeconds`。
  - 部位倍率：`headPermille`、`bodyPermille`、`legPermille`。
  - 武器：`shotDamage`、`maximumShotDamage`、`shotRange`、`magazineCapacity`、`cooldownSeconds`、`reloadSeconds`。
- 這些值是程式的預設值，不在資料裡（`Modes.hpp:11-12`）。
- `PlayerCombat`（`Components.hpp:55-70`）帶一份 `ammo`、`nextShotTick`、`reloadEndTick`。
- `UseWeapons`（`PvpWorld.cpp:442-468`）：按 `R` 換彈，按左鍵開一槍。`kPressFire` 是 press，一步一次。
- `PlayerInput`（`Components.hpp:140-158`）：
  - `presses` 用了 4 位、`holds` 用了 2 位。
  - codec 版本 3（`PvpWorld.cpp:201-220`）。
  - 持有的輸入會清掉 press（`options.held`）。
- 第一人稱只有一把：`kViewmodelWeapon = "object_fps_pvp.weapon.nailer_v2"`。
- 第三人稱的槍掛在**角色**的 `presentation.json` 的 `weapon` 底下（`node: hand_r`、平移、旋轉、`scale`），一個角色一把槍。

### 2.2 ② 做完後的形（照 #382 第 3.1、3.3、7 節；名字照 ② 的宣告為準）

- 物品定義 `items/<item>/item.json`：
  - `slots` 寫能放哪種欄。
  - `weapon` 引用 W1 的 `weapon.json`。
- 模式規則表有 `weapons`（W1）與 `items`（I1），兩者都進 `rulesDigest`。**（待 I1 定案後照改）**：照 #390，是遊戲內容的兩張安裝清單 `weapons/weapons.json`、`items/items.json`（統合宣告 S1、S2），模式不列；兩者都進 `rulesDigest`。
- 武器實體帶 `Item`（定義的索引）、`Magazine`（私人）、`WeaponTiming`（`nextShotTick`、`reloadEndTick`，私人）。
- 武器實體以 `ItemIn{holder = 玩家, slot = 主武器}` 掛在玩家的裝備欄。裝備欄的清單放角色資料。
- `UseWeapons` 讀玩家「目前那一欄」的武器實體。② 只有一欄，那一欄就是主武器。

### 2.3 Patchwood AK（`version03/export/`）

| 項目 | 內容 |
|---|---|
| 模型 | `Patchwood_AK_FPS.fbx` 與 `Patchwood_AK_TPS.fbx` 內容相同：53 節點、51 個網格、15 個材質。**沒有 skin**，剛體零件掛在節點上 |
| 片段 | 各 61 節點（手臂的骨架加槍的物件節點）：`Idle` 4.958 s、`Draw` 0.792 s、`Hide` 0.792 s、`Shoot` 0.458 s、`Reload` 3.417 s。另有 `Charge` 0.533 s，只有槍的 7 個節點 |
| 貼圖 | 15 張 × 2 份（11 張 768×384，4 張 4×4）。總大小：viewmodel 8.4 MB、world 3.2 MB |
| 縮放 | 單位 100、根物件縮放 1；槍約 1.01 × 0.33 × 0.11 m，手臂約 0.92 m |

Nailer 的片段長度，做比較用：`Draw` 0.833 s、`Hide` 0.367 s、`Reload` 3.733 s、`Shoot` 0.333 s。

---

## 3. 決策點

### 3.1 F：W1（武器數值資料化）怎麼併

**已定：F1**（`v8-arch-gyo2-weapon-switch-f`；原話「照推薦」）。W1 由主會話另開卡，這張卡不做。

W1＝`CombatRules` 的武器欄位搬進 `weapons/<w>/weapon.json`，模式配置 `rules` 加 `weapons`。這是「武器定義的清單」，不是「身上帶什麼」；身上帶什麼由 ② 的裝備欄表示。

W1 的另一半（素材資料夾結構）已在 #381 做完。#382 第 7 節把 W1 列為 I1（②）的前置。

| 選項 | 做法 | 好處 | 壞處 |
|---|---|---|---|
| **F1（推薦）** | W1 現在單獨開一批、一個 PR。不等 ①，可以和 ① 同時做（遊戲層的 `sim`、`world`、資料檔，和 Kernel 不碰同一批檔） | 不改行為，逐位元 A/B 乾淨；② 開工時前置已經在 | 多一個 PR |
| F2 | 併進 ②（I1）當第一步，第一步結束時單獨 A/B | 少一個 PR | ② 要等 ①，W1 也跟著等；② 本來就大 |
| F3 | 併進這批（③） | — | 做不到：② 要先有 W1 的武器定義，才能生成武器實體 |

推薦 F1：

- W1 是純粹的搬家，現在就能做、能證明。
- 排在 ① 旁邊同時跑，不佔用 ①→②→③ 這條線的時間。

W1 怎麼切欄位：

- 搬進 `weapon.json` 的 `rules`：`shotDamage`、`maximumShotDamage`、`shotRange`、`magazineCapacity`、`cooldownSeconds`、`reloadSeconds`。
- 留在模式：`maximumHp`、`respawnSeconds`、部位倍率。部位倍率由肢體傷害批（G6，部位資料化 (1c)）決定，這裡不搶。
- 這批（③）在 `weapon.json` 的 `rules` 加 `hideSeconds`、`drawSeconds`、`automatic`。W1 不加：W1 只搬現有的欄位。

### 3.2 H：第三人稱的槍歸誰

**已定：H1**（`v8-arch-gyo2-weapon-switch-h`；原話「照推薦」）。

這是前一批純粹 Code Review 第 3 項記下的後續。現在第三人稱的槍掛在**角色**的 `presentation.json` 底下，一個角色一把槍。

| 選項 | 做法 |
|---|---|
| **H1（推薦）** | 角色只寫「手上的掛點」：`sockets: { "hand_r": "hand_r" }`（掛點名 → 骨名）。武器的 `world/` 定義寫「我掛在哪個掛點、怎麼握」：`grip: { socket, translation, rotation_xyzw, scale }` |
| H2 | 角色的 `presentation.json` 寫一張表，每把槍一列握法 |
| H3 | 不動，兩把槍共用同一個握法 |

推薦 H1 的理由：

- 換一把槍不用改角色檔；換一個角色也不用改每把槍，只要它有同名的掛點。
- 和 #382 的分法一致：裝備欄的清單放角色資料，物品自己帶它的東西。
- `u1-folders` (2) 寫「敵人拿槍用武器的 `world/`」：敵人和玩家共用握法，握法就在武器那邊。

H2 讓角色要知道每一把槍。H3 讓 AK 用 Nailer 的握法，AK 一定擺不對。

H1 對權威沒有影響：第三人稱的槍不進 hitbox，也不進 digest。`CharacterDigest` 不含 `weapon`，前一批已確認。

這一項可以放進 ②。② 要不要順便做，由 ② 的宣告決定；沒做就在這批做。

### 3.3 I：AK 怎麼開槍

**已定：I2**（`v8-arch-gyo2-weapon-switch-i`；原話「照推薦。」）。

| 選項 | 做法 |
|---|---|
| I1 | 半自動：一次點擊一槍，和 Nailer 一樣，開火輸入不改 |
| **I2（推薦）** | 全自動：`weapon.json` 的 `rules` 加 `automatic`；`PlayerInput` 的 `holds` 加 `Fire` 一位（按住）。`automatic` 的武器按住就照 `cooldownSeconds` 連發；Nailer 維持一次一槍 |

推薦 I2 的理由：

- AK 是自動步槍。半自動的 AK 和 Nailer 只差數值，換槍的意義小。
- 這批 `PlayerInput` 的 codec 本來就要升版（`select`），同一次加這一位，比之後再升一次便宜。

### 3.4 J：AK 的數值初值

**已定：照下表當初值**，之後使用者自己改 `weapon.json`（`v8-arch-gyo2-weapon-switch-j`；原話「先這麼做後面要改我可以自己來。」）。

規則數值是遊戲平衡，使用者決定。下表是我提的初值，使用者照實際打的感覺改。Nailer 的數值不變，等於現在的程式預設值。

| 欄位 | Nailer（不變） | AK（提案） | 依據 |
|---|---|---|---|
| `shotDamage` | 25,000 | 20,000 | 射速快，單發低一點 |
| `maximumShotDamage` | 50,000 | 40,000 | 同一倍率上限（2×） |
| `shotRange` | 100 m | 100 m | 地圖不大，不分 |
| `magazineCapacity` | 12 | 30 | AK 的常見彈匣 |
| `cooldownSeconds` | 1/6 s | 0.1 s | 600 發／分 |
| `reloadSeconds` | 1.5 s | 2.0 s | 比 Nailer 長；片段 3.417 s 壓到 2.0 s（Nailer 是 3.733 s 壓到 1.5 s） |
| `hideSeconds` | 0.367 s | 0.4 s | Nailer 用片段原長；AK 片段 0.792 s 壓到約一半，換槍不拖 |
| `drawSeconds` | 0.833 s | 0.6 s | Nailer 用片段原長；AK 片段 0.792 s 略壓 |
| `automatic` | false | true | 第 3.3 節 |

### 3.5 L：哪些模式能換槍

**已定：L2，所有模式都開**（`v8-arch-gyo2-weapon-switch-l`）。這不是推薦的 L1。

- 原話：「L2，現在，PvP的規則是所有地圖有一樣的，否則，練習場裡實驗，然後去戰場PK，又是另一套規則。簡直了。」
- 裝備內容的原話：「目前是如此，應為其他的物品，包括背包還不成熟，所以先用這2個。」
  - 所有模式的裝備欄目前都是主、副兩把（Nailer、AK）。
  - 裝備內容由模式設定決定，現在每個模式填的都一樣。

| 選項 | 做法 |
|---|---|
| L1（原推薦） | 只有練習場（`sandbox`）開 `loadout_switch`；核心 PvP 只有射釘槍 |
| **L2（已定）** | 兩個模式都能換。當時寫的「都開 `loadout_switch`」後來由 `-review-2b` 改成不設開關、一律能換 |

L1 當初的理由只是沿用 `mode-config-declaration.zh-Hant.md:265`，加上驗證比較方便。那一句是寫模式配置宣告的卡片加的；使用者 11-27 以「全部照推薦」核准，沒有寫為什麼核心 PvP 只能一把。L2 的理由：練習場練的和實戰打的必須是同一套規則。

這個決定的後果寫在第 0.4 節，做法在第 4 節，驗證在第 5、6 節，停止條件與判定的變更在第 8 節。

### 3.6 K：AK 的 `Charge` 片段（只有槍、0.533 s，推測是拉機柄）

**已定：K1**（`v8-arch-gyo2-weapon-switch-k`；原話「照推薦」）。

| 選項 | 做法 |
|---|---|
| **K1（推薦）** | 照交付放進 repo、登記進 catalog，這批不播 |
| K2 | 不放 |

推薦 K1：

- 使用者說「照交付放」，之後的「空彈匣換彈」可能要用。
- 這批只有五個角色（idle、shoot、reload、draw、hide），沒有能接上 `Charge` 的時機。

---

## 4. 做法（照已定的 F1、H1、I2、J 表、L2、K1）

W1 照 F1 另開一批，這一節不寫。下面三步都在 ①② 合併之後做。

### 4.1 第 1 步：AK 的素材與定義

**檔案**：

- 從 `build/art-source/object_fps_pvp/weapons/patchwood_ak/version03/export/` 照原樣放到 `assets/object_fps_pvp/weapons/patchwood_ak/`。
  - 子資料夾：`viewmodel/{models,animations,textures}/`、`world/{models,textures}/`。
  - 貼圖兩份；FBX 的檔名照交付。
  - repo 大約多 11.6 MB。

**定義檔**（照 Nailer 的形）：

- `viewmodel/patchwood_ak_viewmodel.json`
- `viewmodel.animset.json`：五個角色對五個片段檔；`Charge` 不接。
- `viewmodel.anim_events.json`（v2）：`Reload` 的 `magazine_in` 在 1.727 s。
- `viewmodel.event_sounds.json`：`magazine_in` 用同一個 `gun_reload.wav`。
- `world/character.json`：`model_asset_id`，加上 H1 的 `grip`。
- `weapon.json`：J 表的數值。
- `items/patchwood_ak/item.json`：② 的格式，`slots: ["secondary"]`。欄位名照 ②。

**catalog**：

- 加模型、片段（含 `Charge`）、貼圖、定義的列。
- id 照 Nailer 的命名，例如 `object_fps_pvp.weapon.patchwood_ak`、`object_fps_pvp.model.weapon.patchwood_ak.viewmodel`。

**模式**（L2）：

- 不設玩法組（`-review-2b`），不放起始裝備、不限制能帶什麼（`-review-2a`、`v8-arch-gyo2-save-loadout-rules`）。
- AK 的武器與物品定義放進 W1／I1 定的定義清單。W1 的計畫是模式 `rules` 的 `weapons`；「模式不限制能帶什麼」之後還放不放在模式裡，由 W1／I1 照存檔規則定，這批照它們（第 9 節）。放在模式裡時，`core_pvp.json` 與 `sandbox.json` 都加 AK；不在模式裡時，兩個 json 都不動。
  - **（待 I1 定案後照改）**：照 #390，AK 加進 `weapons/weapons.json` 與 `items/items.json`，兩個模式的 json 都不動；`rulesDigest` 因清單多一把而變。
- 兩個模式其他的規則（移動、傷害、arena、其他玩法組）不動。

**裝備怎麼放**（換槍規則不管來源；這裡只定這批的測試與出貨內容怎麼讓玩家手上有槍）

最終的形（`v8-arch-gyo2-save-loadout-rules`）：Client 存檔的「身上」進場時交給 Match，Match 生成武器實體掛進裝備欄；新玩家沒有裝備，找商人拿射釘槍＋120 發。這要等 I1 與存檔那一批。

測試：

| 選項 | 做法 | 暫時？ |
|---|---|---|
| **T1（推薦）** | 測試直接把 N 把（0～3）武器實體掛進玩家的裝備欄：有 I1 的「裝備進場」入口就用它，沒有就由測試的 helper 生成實體＋`ItemIn`。**（待 I1 定案後照改）**：照 #390，用 I1 的 S7 入口（統合宣告的「身上」清單） | 不是暫時：換槍規則本來就只看裝備欄 |
| T2 | 測試寫一份 Client 存檔的「身上」，走進場的路 | 要等存檔那一批；換槍測試會綁在存檔的格式上 |

推薦 T1：換槍測的是「有 N 把時怎麼換」，不該跟著存檔格式改。存檔怎麼變成裝備，由存檔那一批自己測。

出貨內容（讓你在遊戲裡看到 AK）：

| 選項 | 做法 | 暫時？ |
|---|---|---|
| **S1（推薦，存檔那一批先做完時）** | 照最終的形：Client 存檔的「身上」帶 Nailer＋AK。AK 沒有在遊戲裡拿到的途徑（商人只給射釘槍），要看就手寫自己的存檔，或另定 AK 從哪裡拿 | 不是暫時 |
| **S2（推薦，存檔那一批還沒做時）** | Match 的開發用啟動參數（例 `--dev-loadout nailer_v2,patchwood_ak`）：每個進場的玩家都掛上這幾把。不進模式設定、不進 `rulesDigest`、不改協議；沒給參數時沒有裝備 | **暫時**：存檔「身上」上繳做好時拿掉 |
| S3 | 商人的資料暫時加 AK | 暫時；改了使用者定的商人內容（只給射釘槍＋120 發），要使用者同意；商人在這批之前存不存在也未確認 |
| S4 | I1 若自己定了 I1 之前或存檔之前的暫時給法，照它 | 照 I1 |

S2 的理由：開發參數只在 Match 端、一行就能拿掉，換槍規則不知道它的存在；和最終方向一樣是「Match 照進場時給的清單生成武器實體」，只是清單暫時從參數來，不是從 Client 的存檔來。

動工時先看 I1 與存檔那一批的進度，再在 S1、S2、S4 之間選；選 S2 或 S4 時，PR 與 dev_log 寫明是暫時做法和拿掉的條件。

**（待 I1 定案後照改）**：照 #390，S2、S4 不再需要（I1 沒有暫時給法；`-weapon-data-b` (2) 不用過渡期寫法），出貨只剩 S1（和 S3，要使用者同意）。存檔批若在這批之後才合，S1 用不了，照第 8.2 節停下（第 0.5 節）。

**文件**：

- `LICENSES/SOURCES.zh-Hant.md` 加 AK 的列：使用者本人製作（2026-11-28 回答「全部自己做的」）。
- `docs/object_fps_pvp/assets.zh-Hant.md`：第 2 節的樹、第 3 節的列加 AK。

### 4.2 第 2 步：權威、輸入、協議

**輸入**：`PlayerInput`，codec 版本 3 → 4。

- 加 `std::uint8_t select = 0`：
  - 0＝沒要換；n＝要換到第 n 個武器欄（1 起算，照角色資料的武器欄順序）。
  - 和 press 一樣只算一步：`options.held` 也把它清成 0，持有的輸入不會一直換。
- `HoldKey` 加 `Fire`（I2）。
- 鍵位我自己判：
  - 數字鍵 `1`～`9` 各對第 1～9 個武器欄（`select` = 1～9）。欄不存在或是空的，Match 照規則不理，Client 不用知道有幾格。
  - 滑鼠左鍵按下＝press `Fire`，按住＝hold `Fire`。
  - 滾輪這批不做。
- 研究 #382 第 7 節與 `animation-layers-ik-stance-research.zh-Hant.md:324` 要求「交換內容在同一段一起改」：G2 或 G6 在附近合併時，codec 版本跟它們一起升，不各升一次。

**權威資料**：

- 新 component `ActiveItem{slot, since}`，放在玩家身上。**（待 I1 定案後照改）**：照 #390 與 `-inventory-i1-a`，`ActiveItem{slot}`（固定登記、一律存在、初值、公開複製、回滾）由 I1 引入；這批只加 `since` 與目標。下面四點的規則不變，只是改由 I1 做。
  - 固定登記、一律存在，不屬任何玩法組（`-review-2b`）。
  - 生成或重生時，`slot`＝第 1 個有武器的欄；裝備欄空的時候 `slot`＝0（沒拿槍）。
  - 公開複製：對手要知道你拿哪一把。
  - 預測，在 U4 (a) 的回滾範圍裡（`v8-arch-gyo2-inventory-u4`）。
- 加一個收槍、拔槍的「目標」，記要換到哪一欄、收完才生效。放法：
  - A：`ActiveItem` 多一個 `target` 欄。
  - B：`slot` 在收完那一步才改。
  - 實作時照 ② 的 `ActiveItem` 定案決定，規則照下面。
- 彈藥（`Magazine`）、時序（`WeaponTiming`）在各自的武器實體上，是 ② 的東西，這批不改它們的形。

**規則**（`UseWeapons` 與一個新的 `SwitchWeapons`；Match 判定、Client 預測，同一段程式）：

1. 開始換：玩家活著、沒在換，`select` 指到另一個有武器實體的欄。
   - `since = now`，記下目標。
   - 舊武器的換彈中止：`WeaponTiming.reloadEndTick = 0`，彈藥不補。
   - **（待 I1 定案後照改）**：子彈在 I1 做成物品，換彈從身上的子彈物品扣（`-inventory-i1-d`）。「彈藥不補」的意思是中止的換彈不改彈匣、也不扣身上的子彈；I1 若在換彈開始時就扣，中止時怎麼算就是規則的意思改變，照第 8.2 節停下。
2. 收槍：`now < since + ticks(舊.hideSeconds)` 的期間不能開槍、不能換彈，`select` 不理。
3. 到 `since + ticks(舊.hideSeconds)` 那一步：目前的欄＝目標。
4. 拔槍：到 `since + ticks(舊.hide) + ticks(新.draw)` 為止，一樣不能開槍、不能換彈。**（2026-12-01 使用者定）拔槍途中可以再換**（HANDOFF `v8-arch-gyo2-weapon-switch-draw-interrupt`，原話「拔槍途中可以換」）：拔槍期間 `select` 指到另一個有武器的格，就從那一步開始收起正在拔的那把（照它的 `hideSeconds`）、再拔新的那把；收槍期間仍然不理（規則 2）。拔槍期間不能開槍、不能換彈不變。
5. 開槍：`automatic` 的武器看 hold `Fire`，其他看 press `Fire`；冷卻、彈藥、傷害讀目前那一欄的武器。
6. 重生：目前的欄回到第 1 個有武器的欄。重生時補不補彈匣，是 ② 的規則，照 ②。
7. `JudgeShots`：傷害與射程讀「開那一槍時那一欄的武器」。開槍與判定在同一步，所以就是那一步的目前欄。

**內容比對**：

- 模式列出的每把槍的規則都在 `rulesDigest` 裡（現在是兩把；幾把都照同一個方式算）。
- Client 與 Match 的武器或數值不同時，照現有的 `ContentMismatch` 擋下來。

**預期的權威差異**（兩個模式相同）：

- 多了 `ActiveItem`（每個玩家都有）；帶 AK 的玩家多了 AK 的武器實體（`Item`、`Magazine`、`WeaponTiming`、`ItemIn`）；`PlayerInput` 多了 `select` 與 hold `Fire`。每一幀的權威 digest 都會變。
- `rulesDigest`：AK 的定義放進模式的清單時才變（第 4.1 節）。**（待 I1 定案後照改）**：照 #390 一定變（安裝清單多一把）。舊版的 Client 連新版的 Match，codec 版本 4 不同；`rulesDigest` 不同時照現有的 `ContentMismatch` 擋下來。
- 帶的武器實體數不同時，之後生成的實體編號可能位移。
- 只拿 Nailer、不換槍的場次，對戰結果逐位元不變（第 6 節第一部分）。

### 4.3 第 3 步：呈現（第一人稱、第三人稱）與擺放初值

**第一人稱**：

- `PresentationContent::viewmodels`：每把武器一個 `ViewmodelDefinition`，從 `weapon.json` 的視角索引讀。拿掉寫死的 `kViewmodelWeapon`。**（待 I1 定案後照改）**：照 #390，這一條 I1 已做（統合宣告 C3）；這批只做多把同時載入後的切換顯示與收槍、拔槍片段。
- `AddViewmodel`：每把武器各生成一組零件；`ViewmodelPart` 加武器的定義索引。
- `PoseViewmodel`：只畫目前那一欄的武器那一組，其他組的 `RenderLayers` 遮罩為 0。
- 片段的選法（`ViewmodelClipAt`）加兩段，排在換彈之前：
  - 收槍期間：舊武器的 `Hide`，拉到 `hideSeconds`。
  - 拔槍期間：新武器的 `Draw`，拉到 `drawSeconds`。
  - 做法和換彈的 `progress × Duration()` 相同。
- `sim::AnimationInput` 加換槍的時間點。第三人稱身體的動畫（`ResolveActions`）**不讀**這兩個欄位，所以 Match 的 hitbox 姿勢不變。

**剛體的 AK**：

- AK 沒有 skin。對骨的檢查（`BindViewmodelNodes`）只要求 skin 的骨頭都對上；AK 的槍照名字對上物件節點，照樣複製姿勢。
- renderer 把沒有 skin 的網格放在 `nodes[mesh.node]`（`Pipeline3d.cpp:194-197`），所以零件會跟著片段動。
- 前一批 N8 記下的「剛體階層要另外想」，結論是**不必改程式**。第 5 節加一個測試：AK 每個網格的節點都有對上。

**第三人稱（H1）**：

- `characters/player/presentation.json` 的 `weapon` 換成 `sockets`。
- `weapons/<w>/world/character.json` 加 `grip`。Nailer 的 `grip` 值等於現在 `weapon` 的平移、旋轉、縮放，所以畫面不變。
- `AddCharacters`：每個玩家身上，裝備欄裡每把武器各生成網格，只顯示目前那一欄的。
  - 換的時間點＝收槍結束。
  - 第三人稱沒有收槍、拔槍的片段，這批直接換。

**擺放初值**（我算，使用者看畫面調）：

- 第一人稱：AK 的 `offset_meters`、`rotation_degrees`。
  - 從 AK `Idle` 第 0 幀的錨點節點位置算，讓 AK 握把在畫面上的位置等於 Nailer 握把的位置。
  - `muzzle` 取槍管最前端零件的節點位置。
- 第三人稱：AK 的 `grip`。
  - 讓 AK 握把零件的位置與方向，對到 Nailer `grip` 擺好時 Nailer 握把的位置與方向。
  - `scale` 1（公尺）。
- 算法、輸入與輸出放 `build/evidence/gyo2-weapon-switch/placement/`，不進 repo。

**HUD**：彈藥讀目前那一欄武器的 `Magazine`，數字旁加槍名（物品定義的名字）。

### 4.4 文件

- `mode-config-declaration.zh-Hant.md:265`：**這批不改**。`:181` 與 `:265` 都在 I1 的 PR（#390）裡一起改，`:265` 用 `-review-3` 定的句子（`v8-arch-gyo2-inventory-i1-e`，使用者「照建議」；理由：兩邊改同一行會衝突，兩行的前提都已被推翻，在 I1 一次對上新設計）。開工時確認 gyo2 上的 `:265` 已是 `-review-3` 的句子；不是時回報主會話，這批仍不改。
- `docs/object_fps_pvp/assets.zh-Hant.md`：第 4.1 節的改動。
- dev_log。
- HANDOFF 由主會話記。

---

## 5. 測試（外部確認）

**換槍的規則**（world 測試，固定步長）。同一組測試，兩個出貨模式（`core_pvp`、`sandbox`）各跑一次；另外用測試放的裝備（0、1、2、3 把，第 4.1 節 T1）各跑一次，規則不依賴裝備從哪裡來、也不依賴兩把：

- 裝備欄空的玩家：不能開槍、不能換彈，`select` 不理。
- 選另一個有武器的欄 → 收槍期間開不了槍 → 收完目前的欄改變 → 拔槍期間開不了槍 → 拔完可以開。
- 換槍會中止舊武器的換彈。
- 每把槍的 `Magazine` 各自扣。
- 重生回到第 1 個有武器的欄。
- `select` 指到空欄、不存在的欄（例：1 格時選 2、選 255）、或同一欄時不理。
- 持有的輸入不會重複換。
- 全自動按住會連發、照冷卻；Nailer 按住只開一槍。
- 裝備欄只有一把時，`select` 不理（`-review-4`）。
- 守恆（U4）：反覆換槍、換槍中死亡與重生之後，每把武器的 `ItemIn` 不變，武器實體的總數不變。

**出貨的內容**：

- 「兩個模式的武器與裝備相同」的內容測試不做（`-review-4`）。
- 選 S2 時：沒給開發參數，玩家沒有裝備；給了，就是參數列的那幾把。**（待 I1 定案後照改）**：S2 拿掉時這條一起拿掉（第 4.1 節）。

**預測**（rollback 測試，兩個模式各跑）：

- Client 預測的換槍和 Match 判定一致。
- 延遲下預測錯了、rollback 之後也一致。
- 換槍中途開槍被拒、AK 連發，rollback 之後也一致。

**網路**（`network` 標籤，本機）：

- 對手的 Client 收到 `ActiveItem`，第三人稱換成 AK。
- 對手看不到別人的 `Magazine`（私人，照 ②）。
- 核心 PvP 的端到端照舊通過：network cross 測試、Go `services` 的 `matches`、`stack` 測試（`--mode core_pvp`）。

**Client**：

- 每把槍的第一人稱零件都生成，只畫目前那一欄。
- 收槍期間取舊槍的 `Hide`、拔槍期間取新槍的 `Draw`，時間照拉伸。
- AK 每個網格的節點都有對上（剛體）。
- 第三人稱照目前的欄顯示。
- AK 的貼圖都是 catalog 裡的圖。

**內容**：出貨的 AK 檔都符合第 7 條，讀檔檢查通過。

**突變**：這批新加的規則各一個。例如：

- 收槍期間能開槍。
- 換槍不中止換彈。
- `select` 不清。
- 全自動看 press。
- 第三人稱不跟目前的欄。
- `Hide` 不拉伸。
- 裝備欄只有一把時，`select` 仍會換（例：換到空欄、`slot` 變成沒有武器的欄）。
- `select` 的上限寫死成 2（3 格的裝備選不到第 3 欄）。

---

## 6. 權威的證明（A/B）

base＝這批開工時的 `origin/gyo2`（② 已合併；存檔批若已合併也在裡面）。L2 之後分兩部分（`v8-arch-gyo2-weapon-switch-l` 的後果；使用者「可以。」，`-review-4`）。

**第一部分：只拿 Nailer、不換槍的場次，逐位元一致**（兩個模式各一場）

- 裝備和 base 相同：每個玩家一把 Nailer，用 base 那時的給法。I1 改成從存檔讀裝備之後，「只拿 Nailer」場次的設定方式要重寫，這件由 I1 宣告處理（`-review-5`）；這批照 I1（或存檔批）留下的給法設定，不另做。**（待 I1 定案後照改）**：照 #390，用 S7 入口給每個玩家一把 Nailer（I1 第 6 節的同一個做法）；子彈在 I1 做成物品（`-inventory-i1-d`），身上的子彈也照 I1 第 6 節的給法放。另加一個變體：同樣的場次但每個玩家再多帶一把 AK、從不換，結果也要相同（多一個實體不改結果）。
- 同一份輸入腳本：`select` 一直是 0；開槍用 press `Fire`。Nailer 不讀 hold `Fire`，腳本裡的 hold 照實際的按鍵寫。
- 整個權威 digest 會變（第 4.2 節），所以不用前一批的 `ab.py` 比 digest，改用投影 probe：每一幀投影出結果，逐幀逐位元比較，預期全部相同。
- 投影的內容，照 U3 的要求：
  - 位置：`PlayerBody`。
  - 命中：`ShotRecord`、`HitRecord`。
  - 血量與生死：`PlayerCombat`。
  - Nailer 那一個武器實體的 `Magazine`、`WeaponTiming`。
  - `PlayerInput` 除了 `select`、hold `Fire` 以外的欄。
- 玩家照 `Owner.userId` 對應。帶實體編號的欄（`ShotRecord.target`、`HitRecord.attacker`）換成那個玩家的 `userId` 再比。有編號對不到玩家時，算不同。
- 不比的（預期會變）：整個權威 digest、`rulesDigest`、`ActiveItem`、AK 的武器實體、實體編號本身。
- 門與交互（#374 7.3 (a)）改 `PlayerInput` 時用的是同一種證明；U3 也指定這種比法（`v8-arch-gyo2-inventory-u3`）。

**第二部分：換槍與 AK 的場次**

- 沒有可以逐位元比的基準。由第 5 節的新測試（world、rollback、network）與突變守，兩個模式各跑。

**共通**

- 第一部分有不同時停下回報，不改測試、不調資料去湊。
- probe 放 `build/evidence/gyo2-weapon-switch/`，不進 repo。
- probe 自己的檢出力：故意改一個 Nailer 的數值（例：冷卻多一 tick），第一部分要報不同。

---

## 7. 不做的

- W1：F1，另一批。
- ①、②：另兩批。
- 撿起、丟下（W4，#382 的 I2 裡的撿丟部分）、背包、容器（④）、滾輪換槍、快速切回上一把。
  - 撿丟排在哪一批，由 ② 或 ④ 的宣告決定，不在這批。
- 第三人稱的收槍、拔槍動畫，持槍姿勢依武器換上半身片段（stance）：沒有素材，屬 W3／G 系列。
- `Charge` 的播放（K1）、空手片段。
- 槍各自的開槍聲：兩把都用 `gun_shoot.wav`。要分開時，`weapon.json` 加欄位即可。
- 部位倍率搬家（肢體傷害批）。

## 8. 分批、模型與檔位、停止條件、判定的變更

### 8.1 分批、模型與檔位

上段：輸入、網路協議、權威資料、資料格式；L2 之後還包括**核心 PvP 的對戰行為**。一個 PR、一條功能線，目標 `gyo2`，在 ①② 合併後開工。

| 步驟 | 內容 | 模型／檔位 | 估計 |
|---|---|---|---|
| 1 | AK 的素材與定義（第 4.1 節） | 實作 Opus／high（這張卡） | 半天 |
| 2 | 權威、輸入、協議（第 4.2 節）＋world／rollback／network 測試，兩個模式各跑 | 實作 Opus／high | 一天 |
| 3 | 呈現與擺放初值（第 4.3 節）＋Client 測試 | 實作 Opus／high | 一天 |
| 4 | 第 6 節的兩部分、相關突變、文件（第 4.4 節；`:265` 不在這批）、dev_log；第 8.3 節 (a) 的 1～5 由另一個檢證者照實際資料確認 | 實作 Opus／high；檢證者 Opus／high（不是實作者，只拿第 6 節、第 8.3 節與 probe 的輸出） | 半天 |
| 5 | 設計審查；純粹的 Code Review | 審查 Opus／high；純粹的 Code Review Fable／high | 半天 |
| 6 | draft PR，手動 dispatch L1；使用者看畫面調擺放 | — | — |

- 第 2 步的時間點規則屬「決定性、容易錯」。照使用者 2026-11-19 的指示，xhigh 只用在調查，所以仍然 high，改用測試與突變守住。
- 本機只跑 CPU 建置、core script 與 network 測試。看畫面（第 6 步）要使用者在場，先問。
- 第 1 步的素材沒有 ①② 的依賴。使用者想早一點看到 AK 的檔進 repo 的話，可以提前，但畫面上要等第 3 步。

### 8.2 停下回報的條件

停下時不 commit 修正，回報開頭寫停下的理由、用掉的時間、知道了什麼。

- 開工時 ① 或 ② 還沒合併。
- I1 的裝備欄、`ItemIn` 的形狀讓第 4.2 節規則的意思改變時（`-review-6`；只是名字或欄位位置不同時，照 I1 改，不停）。
- 動工時 S1、S2、S4 都用不了（第 4.1 節）。**（待 I1 定案後照改）**：S2、S4 拿掉後＝動工時存檔批還沒合併（S1 用不了）。**（2026-12-01 取消）**：由 `v8-arch-gyo2-i1-b-lifted` 取代，見第 0.6 節第 1 題（`v8-arch-gyo2-weapon-switch-after-i1`）。
- I1 的子彈扣法讓「換槍中止換彈、彈藥不補」的意思改變時（第 4.2 節規則 1）。
- 第 6 節第一部分的投影有任何不同，或有實體編號對不到玩家。
- 核心 PvP 的既有測試（含 network cross、Go `services`）要改判定才能過，而第 8.3 節沒有列。
- 要改 Engine（renderer、Kernel、net Module、rollback Module）。
- G2 或 G6 同時在改 `PlayerInput` 的 codec：先問要不要一起升（研究 #382 第 7 節「交換內容在同一段一起改」）。
- rollback 測試在換槍或 AK 連發下失敗，原因不在這批的規則。
- 任何一步超過估計的 1.5 倍。
- 要跑重的本機 GPU 量測或看畫面：先問。

### 8.3 判定的變更（AGENTS.md §14.4）

**(a) 這批的驗收「核心 PvP 逐位元一致」的範圍變小**

舊稿與 U3 寫的是「核心 PvP 的結果逐位元相同」。L2 之後，核心 PvP 本身就有換槍與 AK，整場比不了。這是一個緩的面，所以列出 1～5，請使用者核准。

1. 守的性質：這批不改「只用原本那把槍時」的對戰結果（位置、命中、血量與生死）。
2. 緩的面（以前算不同、之後通過的）：
   - 核心 PvP 裡換槍、用 AK 的場次，不再和 base 比。
   - 整個權威 digest 不比，只比第 6 節的投影。
   - 實體編號本身不比，改照 `Owner` 對應。
3. 緊的面（以前不比、之後要比的）：練習場的「只拿 Nailer」場次也要逐位元一致（舊稿練習場整個不比）。
4. 緩掉的部分由誰守：
   - 換槍與 AK 的行為：第 5 節的 world、rollback、network 測試與突變，兩個模式各跑。
   - 實體對應錯了：「有編號對不到玩家就算不同」那一條。
   - 「只拿 Nailer 時對戰不變」：仍是第一部分。
5. 根據與證據：`v8-arch-gyo2-weapon-switch-l` 的後果；`v8-arch-gyo2-inventory-u3`；probe 與輸出放 `build/evidence/gyo2-weapon-switch/`。

使用者「同意。」（`-review-5`）。核准這份宣告＝核准這個方向。第 4 步做完後，由另一個檢證者照實際資料確認 1～5，並跑 probe 的檢出力（第 6 節最後一條）。結果附在 PR，合併前再給使用者看。

**(b) 既有測試，只改輸入、不改判定**

- `ModeTests.cpp:42-56`（同樣的值換一種寫法，digest 相同）：AK 的定義放進模式的清單時，測試寫的兩份（`core_pvp`、換寫法的 `copy`）跟著加；不放時不動。判定不變。**（待 I1 定案後照改）**：照 #390 模式不列武器，這條不動；`rulesDigest` 的比較改成 I1 之後的形，照 I1。
- `ModeTests.cpp:30-40`、`WorldTests.cpp:456`：比的是出貨的 `rulesDigest`，判定不變。
- `GameplaySetTests`、`InteractionTests`、`SceneTests` 用的是測試自己寫的 `core_pvp`（沒有組），不受出貨內容影響，不動。
- Go `services/cmd/services/main_test.go:16`：模式清單不變。

**(c) 預期沒有的**

- Design Invariants 的守衛測試：預期不碰。碰到就停下問。

---

## 9. 未確認

- **②、① 的定案**：`ActiveItem` 的欄位、`select` 的位置、裝備進場的入口、裝備欄的名字（`primary`、`secondary`），都照 #382 的暫定名寫。① 與 ② 的宣告定案後照它們改（衝突時照第 8.2 節停下）。
- **U3、U4**：已定，都是 (a)（`v8-arch-gyo2-inventory-u3`、`v8-arch-gyo2-inventory-u4`，`gyo2` 3d76bbfa 起）。L2 只改了 U3「核心 PvP 逐位元相同」的適用範圍（第 8.3 節 (a)），U4 不受影響。
- 實體編號會不會位移：看 ② 的武器實體從哪個編號範圍分配。第 6 節照 `Owner` 對應，位移或不位移都能比。
- AK `Idle` 第 0 幀的錨點節點名，以及握把零件是哪個網格：第 4.3 節的初值要在第 3 步讀檔後才知道。
- AK 的 TPS 和 FPS 是同一個模型（51 個網格）。第三人稱每個對手多 51 個網格的成本沒量過；沒觀測到問題就不處理。L2 之後核心 PvP 也有這個成本。
- Lyra 的 QuickBar／EquipmentDefinition 的細節：沒有源碼。
- J 表的數值是初值，沒有試打。L2 之後 AK 也進核心 PvP，平衡由使用者打過再調（J）。
- 武器與物品的定義清單放哪裡：W1 的計畫是模式 `rules` 的 `weapons`。「模式不限制能帶什麼」之後，玩家帶進一把模式清單沒有的槍時怎麼辦，要 W1／I1 照存檔規則定。這批照它們，不自己定。#390 的答案：遊戲內容的安裝清單、模式不列（第 0.5 節），I1 合併後照改。
- 存檔批與這批誰先：整體順序寫存檔批在前，但使用者沒有另外指定兩者的先後（`-review-7`）。動工時看存檔批合併了沒，決定第 4.1 節選 S1 還是 S2。
- AGENTS.md §14.4 的條文：現在的 AGENTS.md 已拿掉第 14 節，`agents/navigator.md` 仍引用「§14.4 的 1～5」。第 8.3 節照 `9dbed417^` 的 AGENTS.md 第 14.4 節寫。

## 10. 動工前核准的清單

**已核准**：使用者 2026-11-29 在主會話「#384 #389 核准，動工」，核准的是 head `b9dfeb4e` 的這份清單，第 8.3 節 (a) 的驗收放寬一併核准；順序不變，#387 與 I1 都合併後由主會話通知開工（`v8-arch-gyo2-weapon-switch-approved`）。

核准後的兩次調整（都照使用者已定的決定，不重新核准）：

- 原第 4 項「`:265` 換成 `-review-3` 的句子」拿掉：改在 I1 的 PR 做（`v8-arch-gyo2-inventory-i1-e`，使用者「照建議」）。
- 第 3、8 項旁加註：第 0.5 節的「待 I1 定案後照改」；順序照 `-inventory-i1-b`。

核准時看的項目（編號照核准時，第 4 項已拿掉）：

1. 第 0.4 節：L2 的影響範圍（審過，「沒問題」）。
2. 第 0.2、0.4 節：不設 `loadout_switch` 玩法組，`ActiveItem` 一律存在（`-review-2b`）；裝備從哪裡來不寫死、模式 json 不放起始裝備（`-review-2a`）；「權威 hash 不依賴固定的玩法需求」一段。
3. 第 4.1 節「裝備怎麼放」：測試 T1；出貨 S1／S2（S2 是存檔批之前的暫時做法）。待 I1 定案後照改：T1 用 S7 入口，S2、S4 拿掉（第 0.5 節第 3 列）。
4. （拿掉：`:265` 改在 I1 的 PR，`-inventory-i1-e`。）
5. 第 5、6 節：第一部分不變；第二部分由新測試守；「只有一把時 `select` 不理」的測試與突變；拿掉「兩個模式的武器與裝備相同」（審過，「可以。」）。
6. 第 8.3 節 (a)：驗收範圍的 1～5；「只拿 Nailer」場次的設定方式由 I1 宣告重寫（審過，「同意。」）。
7. 第 8.1、8.2 節：停止條件與估計，已照 `-review-6` 改三處（審過，「可以。」）。第 8.2 節多兩條標注（第 0.5 節第 3、7 列）。
8. 順序：#387 → net 批 → I1 → 存檔批 → 換槍 → I4 起；這批在 #387 與 I1 合併後開工（審過，「照建議」）。之後由 `-inventory-i1-b` 改成 #387 → net 批 #393 → I1 → I2 → 存檔批 → 換槍 → I4 起；開工條件不變。
