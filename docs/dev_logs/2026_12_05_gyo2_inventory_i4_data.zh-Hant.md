<!-- batch: 2026_12_05_gyo2_inventory_i4_data -->
# 2026-12-05 容器與背包的穿戴格、「身上」的樹、存檔第 2 版與 wire 第 2 版（`v8-arch-gyo2-inventory-i4-data`）

Owner：Object_FPS_PVP（GYO2 主會話開的 I4 統合卡）。分支 `claude/gyo2-inventory-i4-data`（開向 `gyo2`，PR #432）。模型／檔位：實作 Opus／high（實際 Opus 5.5）；審查 Opus／high（general-purpose）；純粹 Code Review Fable／high（`pure-code-reviewer`，報告自述 Fable 5.2）。

## 為什麼

背包 I4 統合（`inventory-i4-integration-declaration.zh-Hant.md` 修訂 5）的 S2′、S5′、S7′：物品可以是容器，玩家身上的東西是一棵樹（角色 → 穿戴格 → 容器 → 裡面的件）。使用者 2026-12-05（side chat，主會話轉，HANDOFF `v8-arch-gyo2-i4-data-no-rig`）：「玩家身上只有背包，裝備欄（頭、胸、腳），技能/寵物欄位（1個），這麼多。不做胸掛這種額外容器……不過你的「一棵樹：角色 → 穿戴格 → 容器 → 裡面的東西。」也可以，未來變更也會方便。」宣告修訂 3 照這條拿掉胸掛；動工前核准「#432 核准」（HANDOFF `v8-arch-gyo2-approve-432`，head `02d86789a`）。

## 經過

宣告：[inventory-i4-data-declaration.zh-Hant.md](../architecture/target/v2/inventory-i4-data-declaration.zh-Hant.md)（修訂 3）。

- 動工前 fetch＋merge `origin/gyo2`（`8ec3a9b20`）。
- 第 1～3 步一個 commit（`baa5ca120`）：三步互相依賴（出貨的背包要樹才能進場、樹要存檔與 wire 才能帶出），分開 commit 的中間狀態測試不過。
- 第 4 步：相關突變、核心 PvP 改前改後、兩份審查、審查修正、本紀錄、L1。

## 做了什麼

### 第 1 步 資料

- `item.json` 第 3 版：選填 `container`（格的清單，和角色的 `equipment_slots` 同形）。讀檔收第 2 與第 3 版；第 2 版寫 `container` 是錯。`container` 空、和 `stack` 同時有、格的形狀不對、名字或種類不是 1～32 bytes、名字重複都是錯。
- 角色與容器共用一個讀格清單的函式 `sim::ReadEquipmentSlots`（`src/sim/EquipmentSlotsJson.cpp`）。
- `ground.color` 改選填，預設中灰 `[0.5, 0.5, 0.5]`（宣告第 4.1 節，寫死必填審查 G9）。
- 物品載入的「種類有地方放」改成：角色的穿戴格，或任一物品的 `container` 裡有。讀完整張物品表才檢查（容器可以排在放進它的物品之後）。
- `character.json` 加 `backpack` 穿戴格（第 7 格）；出貨 `pack_basic`（`pack_1`～`pack_6`，種類 `pack`）；彈藥的 `slots` 加 `pack`、兩把槍加 `pack`。物品檔全部改第 3 版。
- `HashValue(ItemDefinition)` 收 `container`（`rulesDigest` 跟著變，預期）。

### 第 2 步 樹

- `CarriedItem::contents`；`kMaxCarriedDepth = 8`、`kMaxCarriedItems = 65535`；`CarriedCount`。
- `PlanCarried`：每一層照那一層 holder 的格清單檢查（角色查 `rules.slots`，容器查它的 `container`），被拒件的 `index` 是整棵樹的前序編號；被拒的容器連內容一起被拒、只記一件，編號跳過它的整棵子樹。`ActiveItem` 只看角色自己的格。
- `PlannedItem::parent`；`MakeCarried` 先生成容器再生成內容（`ItemIn.holder` 是父的實體）。
- `CarriedOf` 遞迴：每層照格序，格名查那一層 holder 的格清單。
- `Depart` 遞迴刪除（宣告第 4.8 節，從 I4-death 提前）。

### 第 3 步 存檔與 wire

- 存檔第 2 版（`SaveVersion::Policy{2, 1}`）：`carried` 與 `stash` 每件可帶 `contents`；第 1 版當成沒有 `contents` 的第 2 版讀，第 1 版帶 `contents` 是 `BadSave`；層數超過 8 是 `BadSave`。被拒件照前序編號整件移進倉庫（`SplitRefused`）。
- wire：`HandInCarried`、`CarriedOut` 的 codec 第 2 版，遞迴寫 `contents`；讀時層數超過 8 或整棵樹超過 65535 件回 false；寫時照前序只寫前 65535 件。`CarriedReceived` 維持第 1 版（編碼沒變，`index` 的意義跟著 `HandInCarried` 第 2 版）。
- 物品統合（`inventory-integration-declaration.zh-Hant.md`）修訂 16：S7 的定義者欄記實作狀態。

### 和宣告不同的地方（實作時的判斷）

1. **角色的穿戴格也拒收多的欄位**：宣告第 4.1 節要容器的格「有別的欄」是錯；角色和容器共用一個讀檔函式（「這件放得進這格嗎」只有一條檢查，同一個形狀只有一種讀法），所以 `character.json` 的 `equipment_slots` 也開始拒收多的欄。出貨的檔沒有多的欄，照讀；`character.json` 不升版。測試加一案（角色的格多 `size`）。
2. **載入檢查移到整張表之後**：宣告寫「種類是角色裝備欄的，或是任一個物品的 `container` 裡有的」，沒寫什麼時候查。`pack_basic` 排在物品表最後，逐件查時 `nail_ammo` 的 `pack` 會先失敗，所以讀完整張表再查。後果：拿掉 `pack_basic`，四件會帶 `pack` 的物品載入失敗（和宣告的逐種類判法一致）。
3. **`Depart` 的守恆測試在 `HandInTests`**：宣告第 7.1 節列在 `InventoryTests`。上繳一棵樹→重生→離場→結算這一串要 `HandInSession`（多人的 Rig），放在同一個案例裡。
4. **新突變 19 條**：宣告寫約 11 條。多的是讀檔的兩種錯、hash、拒收原因、編號、wire 的件數與截斷、存檔的層數，以及審查後加的兩條（見下）。

## 改判定的檢證

宣告第 6 節要求不改既有測試的判定；改到的都是宣告第 4、7 節寫定的形狀：

**(a) 存檔版本**（`SaveTests`，#404 的測試）

1. 守的性質：Client 不讀它不懂的版本，寫出的是自己的版本。
2. 放寬面：版本 2 從「拒收」變成「照讀」；寫出的版本從 1 變 2（宣告第 4.9 節）。
3. 收緊面：版本 3（下一個不懂的）、版本 0 拒收；訊息帶 Policy 的原因（`save-version-too-new`／`-too-old`）與收的範圍。版本 1 照讀另有一案（`[pvp-i4d-save-v1]`）。
4. 放寬的部分由誰守：第 2 版照讀、寫出第 2 版由 `SaveTests` 的寫出案例（`"version":2`）與 v2 來回的案例守；沒有突變直接改「v2 照讀」。突變 `sv-save-version-unchecked` 守的是收緊面（不懂的版本拒收），`pvp-i4d-save-v1-refused` 守 v1 照讀，兩輪都被殺。

**(b) `item.json` 版本**（`InventoryRulesTests`）：「不支援的版本拒收」從版本 3 改成版本 4；第 2、3 版都讀另有一案（第 2 版＝沒有 `container` 的第 3 版）。

**(c) `ground.color` 選填**（`InventoryRulesTests`）：拿掉「缺 `color` 是錯」那一案（宣告第 4.1 節 G9）。收緊面：顏色超出 0～1 照舊是錯（加 -0.1 一案）；缺了是中灰（`[pvp-item-ground-color-default]`，突變 `pvp-i4d-ground-color-default` 被殺）。顏色本來就不進 `rulesDigest`（`RuleLayerTests` 加「顏色不是規則」一案）。

**(d) 跟著出貨內容或測試前提的**

- 出貨的穿戴格 6→7、物品 4→5：期望的清單跟著出貨內容。
- 「種類哪裡都沒有」的案例，輸入的種類從 `backpack` 換成 `holster`：`backpack` 現在是真的種類，不換的話就不是在測「沒有的種類」。期望的訊息多了「, nor does any item's container」（收緊）。
- character digest 的案例（把最後一格的種類改掉、digest 要變）：出貨的最後一格現在就是 `backpack`，照舊改成 `backpack` 等於沒改、digest 不變，所以換成 `holster`。判定不變（突變 `pvp-character-digest-no-slots` 被殺）。
- `SwitchTests` 的 `REQUIRE(sidearm == 7U)`：測試的前提（加的第三把槍的格排在出貨的格之後）。第一次實作改成 `== 8U`；審查修正時一度改成 `> 2U`，檢證者指出那樣放寬了「緊接在出貨的格之後」、超出宣告，改成 `REQUIRE(sidearm == shipped + 1)`（`shipped` 是出貨角色的格數）：守的性質和原本相同，不再寫死格數；出貨的格數本身由 `InventoryTests` 的出貨清單守。
- 輸入跟著出貨內容改、判定沒變弱的：`InventoryRulesTests` 出貨四件的 `slots` 多 `pack`；`InventoryTests` 角色 32 bytes 的案例與 `kShippedSlots` 多 `backpack` 格（`pack_basic` 要有這一格才載得進來）。
- 檢證：Opus／high（general-purpose，不是實作者），以 `963b9afad` 跑存檔、物品讀檔、內容載入、digest、三把槍的案例（存檔 15／15、物品 3／3、world 8／8），(a) 部分成立（突變的歸屬寫錯，已改）、(b)(c) 成立、(d) 部分成立（digest 的理由、`SwitchTests` 超出宣告，已改）。整份測試 diff 沒有沒說明而變弱的判定。

## 驗證（本機 macOS x86_64，`test` preset）

- 測試（`baa5ca120`）：`object_fps_pvp.logic` 通過；`object_fps_pvp.world` 198／198（ctest 在背景構建搶 CPU 時超過 120 秒逾時，直接跑執行檔約 51 秒全過）；`object_fps_pvp.client.1`～`4` 通過。建置 0 條警告。
- 核心 PvP 改前改後（宣告第 6 節；base＝`8ec3a9b20` 另開 worktree 建置，比完刪掉）：
  - 一般輸出 23173 行逐行相同（`res` 行、coverage 行 diff 0）；`--check` 兩邊 exit 0。
  - `--report` 只差 4 行：Match／Client 的協議雜湊 `883f05dd7fb10cda` → `34f964822572c160`，`m CarriedOut v1` → `v2`（codec 升版，預期）。腳本不印 `rulesDigest`，它的變化由 `RuleLayerTests` 驗。
- 相關突變（D184）：本批新加的 17 條、find 改指的 8 條（`pvp-item-slot-kind-unchecked`、`pvp-active-fixed-first`、`pvp-entry-slot-taken-unchecked`、`sv-save-version-unchecked`、`sv-refusal-index`、`sv-settle-no-write-back-restores-refused`、`ks-items-orphaned`、`sv-refused-index-unchecked`），加上 find 落在改動範圍或殺它的測試被改到的 29 條，共 54 條。第一輪 52／54：
  - `pvp-i4d-wire-no-count` 存活：手寫的訊息宣告 65536 件就結束，突變下一樣因為讀不到第一件子件的位元組而失敗，判定是空的（審查也指出）。改成每件都寫完整的 65536 件訊息，另加 65535 件讀到結尾的一案。
  - `pvp-i4d-container-kind-unchecked` wrong_failure：突變下出貨內容在案例開頭的 `REQUIRE` 就載入失敗，那一行沒有標籤。出貨的彈藥本來就靠容器的種類，給那一行加標籤 `[pvp-content-item-container-kind]`。

## 第 4 步：審查（對 `8ec3a9b20..baa5ca120`）

- 審查：Opus／high，general-purpose，只讀，經 git 讀 commit（突變正在改 working tree）。沒有建置或執行（自述）。
- 純粹 Code Review：Fable／high，`pure-code-reviewer`，只給範圍。沒有建置或執行（自述）。
- 兩份都沒有找到 production 的錯。

| 指摘 | 處理 |
|---|---|
| 審查 1：`pvp-i4d-wire-no-count` 殺不掉 | 修（見上） |
| 審查 2：Match 端沒有釘住「保留的容器之後」的編號：遞迴拿 `next` 的拷貝時，背包之後的件編號錯、Client 把錯的件移進倉庫 | 補：`HandInTests` 的上繳在背包後加一件不認得的物品（期望 6）；`InventoryTests` 的拒收迴圈在背包後加一件（期望 4＋那件的內容數）。新突變 `pvp-i4d-plan-next-copied` |
| 審查 3：寫入截斷跨層沒有釘住 | 補：滿的背包後面再一件，期望只寫背包、後面那件被截。新突變 `pvp-i4d-wire-cut-flat` |
| 審查：版本錯誤訊息寫死「1 to」、丟掉 Check 的原因 | 修：訊息帶 Policy 的原因碼與 detail（「taken: 1 to 2」由 Policy 產生） |
| 純粹 5：同格重複的檢查掃整份 plan（O(n²)，輸入可能來自 Client） | 修：每層一個 `taken` |
| 純粹 6：`KeptOf` 兩個輸出、兩個呼叫者各丟一半、整棵樹走兩次 | 修：`SplitRefused` 一次回 `{kept, refused}`；旗標改名 `isRefused` |
| 純粹 2：`kMaxCarriedItems` 和 wire 的 `Count` 沒綁 | 修：`CarriedWire.cpp` 加 `static_assert` |
| 純粹 2：`CarriedDepth` 只有測試用 | 修：從 production 拿掉，測試用 `CarriedTestSupport.hpp` 的 `Depth` |
| 純粹 4：版本號寫成字面 | 修：存檔與 `item.json` 各一個 `kContainersSince` |
| 純粹 7：`ReadEquipmentSlots` 沒有自己的 .cpp、include 寫法不一、訊息寫死 32、前綴不全 | 修：`EquipmentSlotsJson.cpp`；include 都用 `sim/…`；訊息由 `kMaxSlotBytes` 組；名字與種類的訊息也帶前綴 |
| 純粹 8：`LoadItems` 第二個迴圈重寫錯誤格式、每個種類重掃全部容器 | 修：先收集種類的集合；錯誤格式共用一個 `fail(path, why)` |
| 純粹 10：`Entry` 三份、`SwitchTests` 寫死格數 | 修：`tests/object_fps_pvp/world/CarriedTestSupport.hpp`；`SwitchTests` 見上 (d) |
| 純粹順帶：`made[*parent]`、`slots[in->slot - 1]` 沒有檢查 | 修：兩處 `GYO_ASSERT`（程式錯誤：plan 保證父在子前、`ItemIn` 的格號在 holder 的清單裡） |
| 純粹 1：前序編號在 World、Client、wire 各寫一份 | 不改：wire 的截斷是另一件事（寫幾件），不是編號。World（`PlanLevel`）與 Client（`KeptOf`）的編號各有測試釘住，而且兩端都用 `CarriedCount` 跳過子樹；這次補了 Match 端「保留的容器之後」的案例。共用走訪要把 World 的規劃（每層查定義）和 Client 的分割綁在一起，先記 |
| 純粹 2：截斷、深度停止沒有回報；writer 不管深度 | 不改：宣告第 4.7、4.10 節寫定（寫時截在 65535；`CarriedOf` 最深到 8，世界裡只有 `PlanCarried` 造得出巢狀、它已經擋了）。所有來源都已限在 8 層 |
| 純粹 3：`ShowPlayers`、重生補彈匣、`RoundStacks`、`HeldEntries` 只看一層 | 不改：宣告第 4.12 節列為 I4-move 前的過渡。審查另指出撿起的一疊不會併進背包裡的同種疊，記給 I4-move |
| 純粹 3：`SlotsOf` 的解析寫兩次；走訪 `HeldItems` 的迴圈多一份 | 不改（先記） |
| 純粹 4：v1 帶 `contents`、第 2 版帶 `container` 的拒收該不該存在 | 不改：宣告第 4.1、4.9 節寫定（格式錯誤要明說）；突變 `pvp-i4d-save-v1-refused` 守 |
| 純粹 5：`PlannedItem` 逐欄抄 `ItemInstance`、`PlanLevel` 參數多 | 不改（先記）：改 `PlannedItem` 的形狀會動到 `MakeCarried` 與測試 |
| 純粹 6：`StashedItem` 與 `CarriedItem` 重複 | 不改：S7′ 定的存檔形狀（倉庫的件沒有格名） |
| 純粹 9：預設色寫在 `sim` 結構裡 | 不改：宣告第 4.1 節寫定（`sim::GroundLook` 的預設值） |
| 純粹 10：以錯誤訊息的子字串當判定 | 不改：repo 既有的寫法 |
| 審查：角色的格也拒收多的欄、載入檢查移後 | 記在「和宣告不同的地方」 |

### 審查修正後

- 測試：`object_fps_pvp.logic`、`.world`、`.client.1`～`4` 全過（ctest，6／6）。建置 0 條警告。
- 相關突變（D184）：find 改指的 12 條（`pvp-item-weapon-not-in-table`、`pvp-item-slot-kind-unchecked`、`pvp-entry-slot-taken-unchecked`、`sv-save-version-unchecked`、`sv-save-refused-not-stashed`、`sv-receipt-refused-not-stashed`、`sv-settle-stashes-entered`、`sv-settle-no-write-back-restores-refused`、`sv-settle-no-write-back-empty`、`sv-refused-index-unchecked`、`pvp-i4d-container-kind-unchecked`、`pvp-i4d-refused-index-flat`）、新加的 2 條（`pvp-i4d-plan-next-copied`、`pvp-i4d-wire-cut-flat`）、第一輪沒殺掉的 2 條，加上殺它的測試被改到、或 find 在改到的檔的 15 條，共 31 條：31／31 被殺。目錄共 718 條。
- 核心 PvP：修正後的一般輸出、`--report`、`--check` 和修正前的 head 逐位元組相同（審查修正不改遊戲行為）。
- 證據：主 checkout 的 `build/evidence/gyo2-inventory-i4-data/`（`ab/` 改前改後的輸出與 diff，`mutations/` 兩輪的 log 與選取腳本）。
- 檢證後改 `SwitchTests`：那一案 1／1 通過；`pvp-ws-select-two-slots`、`pvp-ws-digest-switch` 2／2 被殺。
- 完整的突變重跑照 D184 在 PR 線合併前背景跑。

## merge `gyo2`（2026-12-05，主會話轉使用者「叫各卡 merge gyo2 解衝突」）

- 先處理 #413（`claude/gyo2-inventory-i4-545dab`，只有 docs）：merge `origin/gyo2`（`5c79da6cc`），merge commit `821b92a4a`。衝突只在 `inventory-integration-declaration.zh-Hant.md` 的 S4～S9 列：`gyo2` 加的是揮拳批（#397）的字（S5 的 `default_weapon`、S6 的「0＝持有者角色的預設武器」、`FinalWeaponRules` 的註），本線加的是 I4 的字，兩邊都留。
- 再把 #413 merge 進本線（連帶 `gyo2`）。衝突五檔，都是機械性的：
  - `Carried.cpp`：`gyo2`（#439 摘要排除）拿掉空的 `HashValue(CarriedAtEntry)`、改用 `kInSummary`；本線加 `CarriedCount`。兩邊都留。`PlanCarried` 的 `ActiveItem`：`gyo2`（揮拳批 K3′）改成 `ActiveItem::Holding(...)`，本線改成只看角色自己的格（`held`），合成 `ActiveItem::Holding(FirstWeaponSlot(rules, held))`。
  - `Save.cpp`：`gyo2`（T，#431）拿掉 `writeBack`（結算一律寫回帶出的清單）。本線的 `split.kept` 只用在「不寫回」那一支，跟著拿掉；沒收到收據時被拒件照前序編號進倉庫不變。
  - `RuleLayerTests.cpp`：註解兩邊都留。
  - `mutations.json`：照突變的 id 三方合併（base、本線、`gyo2`）。`gyo2` 刪掉的 16 條（`writeBack` 與 `result` 相關，含本線改過 find 的 `sv-settle-no-write-back-restores-refused`、`sv-settle-no-write-back-empty`）照刪；兩邊都改的 `pvp-active-fixed-first` 合成新的 find；`gyo2` 新加的 `pvp-k3-entry-not-holding` 的 find 改指合併後的那一行。共 820 條，每條 find 唯一。
  - 物品統合宣告：同上（揮拳批的字和本線的修訂 16 都留）。
- 合併後編譯不過的一處：`SaveTests` 的被拒件案例呼叫了舊的 `SettleMultiGame(…, writeBack, …)`、`SettleSoloGame(…, writeBack, …)`。改成 T 之後的形：沒收到收據的結算，被拒的內容照前序編號進倉庫、「身上」是帶出的那棵樹（`[pvp-i4d-refused-index-flat] the settlement`）。原本測的「不寫回時身上＝進場的樹減被拒的內容」那個形態 T 已經拿掉，這不是放寬本批的判定。
- 合併後的測試（本機 macOS x86_64；機器負載高，ctest 的 300 秒逾時擋下 world 與 client.4，改成直接跑執行檔）：world 226／226、client 148／148（2 案 skipped）、logic 109／109（第二次 merge 時發現原本把 client 和 logic 的數字寫反，已更正）。
- 合併碰到的突變：`pvp-active-fixed-first`、`pvp-k3-entry-not-holding`、`pvp-i4d-plan-active-nested`、`pvp-i4d-refused-index-flat`、`sv-settle-stashes-entered`、`sv-receipt-refused-not-stashed`，6／6 被殺。
- 停止條件 4（宣告第 8.1 節）：`gyo2` 這段沒有商人或安全屋 S4 的「身上」改動（#441 只有倉庫箱的 fixture），不觸發。

## 第二次 merge `gyo2`（2026-12-05，主會話轉交；`gyo2` 又合了 #411 商人、#437、#445、#420、#444）

- #413：merge `origin/gyo2`（`6fc7c6c76`），merge commit `f78323cb5`。衝突只在物品統合宣告：(1) 修訂紀錄兩邊都加了「修訂 14」。商人的先合，而且商人的 dev_log 已經引用它，所以保留商人的修訂 14，I4 的兩次改號成修訂 15、16，另加修訂 17 記這次的解法；(2) S9 那一列以商人的版本為準（安全屋的 NPC、直接寫存檔、不碰倉庫、不經 Match），I4 只在後面加「改「身上」時保留已有件的 `contents`，`PlanPickup` 的輸入是「身上」的樹」；原本 I4 那一列「之後擴充」裡的「倉庫」照商人拿掉。
- 主會話轉交的商人那一件：I4 統合宣告修訂 6（commit `9eca573a5`）。S9′ 加上商人不經 Match、不生成物品實體，以及在收「身上」的場地（`GameOrigin::takesCarried`）不給、不寫存檔（商人宣告第 13 節第 8 點）；第 2.3 節 S9 一列、第 3.3 節商人一列、第 9 節照「商人先合」改。對照商人宣告與 `Merchants.cpp`：商人用 `PlanPickup`、全部放得進才寫、不碰倉庫，和 S9′ 一致，沒有要選邊的地方（宣告第 8.1 節停止條件 3 不觸發）。
- 再把 #413 merge 進本線。衝突兩檔：
  - `CMakeLists.txt`：Client 函式庫的連結清單，本線加 `GYO::SaveVersion`、`gyo2`（#445）加 `GYO::PerformanceOverlay`，兩個都留。商人那批給 Client 加的 MSVC `/bigobj` 自動合併進來，本線給 world 的 `/bigobj` 也在。
  - `mutations.json`：照 id 三方合併。`gyo2` 加 29 條、改 3 條（`pu-no-active-on-pickup`、`pu-point-content-unchecked`、`pvp-k3-pickup-not-holding`），本線加 19 條、改 12 條，沒有兩邊都改的；共 849 條。
- 「商人先合：I4-data 讓商人的轉接保留 `contents`」（I4 統合第 3.3 節）：`GiveOffer` 複製整件 `CarriedItem`，合併後不用改程式就會保留 `contents`。加測試 `[mc-give-keeps-contents]`（背包裡有一盒釘子和一把 AK，商人給了之後背包與內容不變）與突變 `mc-give-contents-dropped`（給的時候清掉 `contents`），共 850 條。
- `gyo2` 的兩條突變 find 對不到程式（`pvp-lobby-ui-not-drawn`、`pvp-settings-not-saved`）：#445 改了 `ClientWorld.cpp` 的 `world.units` 與 `Screens.cpp` 的存設定，但沒改這兩條的 find；在 `origin/gyo2` 上就是 0 處，和本線無關。本線不改，交給主會話。
- 合併後的測試（本機 macOS x86_64，直接跑執行檔）：world 227／227、client 169／169、logic 110／110。
- 合併碰到的突變：商人的 `mc-*` 全部 24 條（商人的測試在合併後跑在 I4 的存檔與「身上」的樹上；含新加的 `mc-give-contents-dropped`），24／24 被殺。完整重跑（D184）在獨立的工作樹背景跑（head `1d7f99933`），結果另記。
- 完整重跑（D184，獨立的工作樹，head `1d7f99933`，850 條）：845／850 被殺。沒殺的 5 條都不是本線造成的：
  - `pvp-lobby-ui-not-drawn`、`pvp-settings-not-saved`：stale（find 對不到程式，上面那條；在 `gyo2` 上就是這樣）。
  - `pvp-gw-kick-old-removes-player` survived、`pvp-gw-kick-same-endpoint-respawns` wrong_failure：在純 `origin/gyo2`（`d389fd504`）上單獨跑也一樣（survived、wrong_failure），本線沒改它們守的程式與測試。
  - `pvp-loading-ignores-waiting` survived：完整重跑時機器負載高；在本線 head 上單獨重跑兩次都被殺，`gyo2` 上也被殺。本線沒改 `ClientWorld.cpp` 與那個測試，算不穩定，不是本線造成的。
  - 證據：`build/evidence/gyo2-inventory-i4-data/mutations/mutations-full-1d7f99933.log`、`-full-baseline-gyo2-d389fd504.log`、`-loading-rerun.log`、`-merge-2.log`。

## L1

- dispatch run `47386441583`（head `c317f0a99`）：檢證後的修正推上去時被取消（同一個 concurrency group）。
- dispatch run `47387744728`（head `4ad743568`，檢證後的修正）：通過；linux-x64、windows-x64、macos-arm64 三個 L1 job 都是 success。
- dispatch run `47506261218`（head `1c1e37ef5`，merge `gyo2` 之後）：通過；linux-x64、windows-x64、macos-arm64 三個 L1 job 都是 success，CI gate success。
- dispatch run `47517474221`（head `1d7f99933`，第二次 merge `gyo2` 之後）：通過；linux-x64、windows-x64、macos-arm64 三個 L1 job 都是 success，CI gate success。
