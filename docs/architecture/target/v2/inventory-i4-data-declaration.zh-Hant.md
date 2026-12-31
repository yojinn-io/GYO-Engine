<!-- batch: old-architecture-target-v2 -->
# I4-data 容器與穿戴格、「身上」的樹：事前宣告（`v8-arch-gyo2-inventory-i4-data`）

任務卡 2026-12-04（I4 統合卡接著做）。I4 統合宣告（[I4 統合](inventory-i4-integration-declaration.zh-Hant.md)，修訂 3 head `4467a3950`；使用者核准 HANDOFF `v8-arch-gyo2-1204-merge-410-approve-413-425`，原話「#413 核准」）第 3.2 節的 I4-data 一批。#404 已合併（gyo2 `78d5eb7b0`；主會話轉告使用者原話「合併#430、#417、#425、#404」）。
本份只寫 I4-data 的範圍、怎麼做、怎麼驗。形狀（S2′、S5′、S7′）由 I4 統合定，這裡不改；要改就照 I4 統合第 7 節第 1 條停下來。

修訂 0（2026-12-04）：初稿。

修訂 1（2026-12-04）：照安全屋 T 的 Q-T1～Q-T3（都選 A，主會話轉告）改第 8.2 節和 T 的交界：T 也碰 `ContentHash.cpp`、`InventoryTests.cpp` 與存檔的讀寫時機（`entry{carried}`、第一次上繳時讀）；本批不改讀寫時機，碰到同一處以 T 為準。本份沒有引用 `result`。

修訂 2（2026-12-04）：併入寫死必填審查的 G9（主會話通知，使用者原話「如果對應的功能還有活動的任務卡的話，只是通知就好」；報告 `build/evidence/gyo2-required-assets-review/report-2026-12-04.zh-Hant.md`）：本批本來就改 `item.json` 的讀檔，所以順手把 `ground.color` 改成選填（第 4.1 節、第 7 節、第 9.2 節第 11 條）。`ground.size` 是撿起用的碰撞箱，屬規則，維持必填。

修訂 3（2026-12-05）：不做胸掛（HANDOFF `v8-arch-gyo2-i4-data-no-rig`，使用者在 side chat 的原話，主會話轉告：「不做胸掛這種額外容器（有的話也是開一個裝備欄，裝胸掛）」「武器要留的2格要留，胸掛，可以做成裝備，未來如果有飾品欄位就可以裝。不用特別去做胸掛欄。」「口袋留著（等背包做完了，轉去放背包），四格這次不加」）。不出貨 `rig_basic`、不加 `rig` 穿戴格與 `rig_pouch` 格種類；背包照做（`backpack` 格號 7、`pack_basic` 六格）。樹的形狀照 I4 統合不變（I4 統合修訂 5 只改 S5′ 的格數）；出貨的遊戲裡最多兩層，三層以上只在測試。口袋轉背包記成待辦（第 9.3 節）。改第 0、2.1、3.1、4.2、4.3、4.9、4.11、4.12、8、9.2、9.3、10 節。測試與突變的條目沒有用到胸掛，不變。只改資料、不改形狀，不觸發停止條件 1。

---

## 0. 結論先講

例：玩家在存檔裡帶一個背包（裡面一把 AK、兩疊釘子）進訓練圖。Match 照存檔的樹生成：先生成背包，掛在角色的 `backpack` 格；再生成裡面的件，`ItemIn` 的 holder 是那個背包，`slot` 是背包的第幾格。這一局結束時，`CarriedOf` 沿著 `ItemIn` 往下走，把同一棵樹寫回結果；存檔照樹存。

1. **資料**：`item.json` 升到第 3 版，加選填的 `container`（格的清單，和角色的 `equipment_slots` 同形）。角色資料加 `backpack` 一種穿戴格（只是資料，`character.json` 不升版）。出貨一個背包。胸掛不做（修訂 3）。
2. **「身上」的樹**：`CarriedItem` 加 `contents`。`PlanCarried` 照樹檢查與排序（父在子前），`MakeCarried` 先生成容器再生成內容，`CarriedOf` 遞迴。
3. **存檔第 2 版**：`save.json` 的 `carried` 與 `stash` 每件可帶 `contents`；第 1 版當成沒有 `contents` 的第 2 版讀（`SaveVersion::Policy{2, 1}`）。
4. **wire**：`HandInCarried`、`CarriedOut` 的 codec 升到第 2 版，遞迴寫 `contents`；被拒件的 `index` 改成「樹的前序第幾件」。
5. **刪 holder 前先刪下面的件**：`Depart` 改成遞迴刪除，從 I4-death 提前到本批（第 4.8 節）。I4-death 之後照規則換成留屍體。
6. **進場不加容量檢查**（I4 統合修訂 3，Q4 撤題）：拒收只有 #404 原有的幾種（不認得的物品、格名不對、種類不對、同格重複、狀態不對），套到容器裡的那一層照樣適用。

上段（資料格式：item、save、wire），模型／檔位：實作 Opus／high、審查 Opus／high、檢證 Opus／high、純淨 Code Review Fable／high。粗估 2.5～3 天（I4 統合的估計；加了 `Depart` 遞迴，約多 2 小時，仍在範圍內）。

---

## 1. 現況（讀程式得到的，gyo2 `78d5eb7b0`）

| 處 | 現在 | 證據 |
|---|---|---|
| 物品定義 | `item.json` 第 2 版：`id`、`slots`、`weapon`、`stack`、`ammo`、`ground`；讀檔時檢查每個 `slots` 的種類都是角色裝備欄有的 | `src/sim/ItemDefinition.cpp:39`；`src/world/PvpWorld.cpp:1680-1685` |
| 角色裝備欄 | `character.json` 第 4 版的 `equipment_slots`（六格：`primary`、`secondary`、`pocket_1`～`pocket_4`）；`GameRules::slots` | `assets/object_fps_pvp/characters/player/character.json`；`PvpWorld.cpp:1757` |
| 「身上」 | `CarriedItem{item, slot, rounds, count}`，平的清單 | `include/object_fps_pvp/world/Carried.hpp` |
| 進場生成 | `PlanCarried` 照清單檢查（格名查 `rules.slots`）、`MakeCarried` 照順序生成、`ItemIn{player, slot}` | `src/world/Carried.cpp:61`；`Carried.hpp` 的 `MakeCarried` |
| 帶出 | `CarriedOf` 只讀 holder 的直屬件，格名查 `rules.slots[in->slot - 1]` | `Carried.hpp` 的 `CarriedOf` |
| 存檔 | `save.json` 第 1 版（`kSaveVersion = 1`，自己比對、不用 `SaveVersion::Policy`）；`carried`、`stash` 都是平的；被拒的件照 `index` 移進倉庫 | `src/client/Save.cpp:93-95`、`:240-297` |
| wire | `HandInCarried`、`CarriedReceived`、`CarriedOut` 的 codec 第 1 版；清單最多 65535 件；`RefusedEntry::index` 是清單裡的位置 | `src/world/CarriedWire.cpp` |
| 離場 | `Depart` 刪直屬的件再刪玩家 | `PvpWorld.cpp:907-912` |
| 其他讀 `ItemIn.slot` 的 | 重生補彈匣（`PvpWorld.cpp:846-859`）、`ShowPrivate` 給自己的件（`:1422-1428`）、`Wielding.hpp`、`PlanPickup`（`GroundItems.cpp:39`）：都只讀**角色的直屬件**，格號查角色裝備欄 | 各行 |
| `rulesDigest` | 物品定義與角色裝備欄都進 hash | `src/world/ContentHash.cpp:69`、`:102`、`:227` |

---

## 2. 前提表

### 2.1 已定的前提（本份不推翻）

| # | 前提 | 誰定的 | 掛在上面的 |
|---|---|---|---|
| A1 | 容器的格清單和角色裝備欄同形，放在 `item.json` 的 `container`；能不能套娃只看種類對不對得上，程式沒有常數 | I4 統合 S2′、6.1 第 3 條（使用者核准） | 4.1、4.3 |
| A2 | 角色多背包一種穿戴格，種類名由本批定；胸掛不做專用格，以後當一般裝備；武器兩格與口袋四格保留 | I4 統合 S5′（修訂 5）；使用者（`-i4-data-no-rig`） | 4.2、4.3 |
| A3 | 「身上」是一棵樹（`contents`），不用平的清單加父索引；倉庫的一件也可以帶 `contents`；層數上限是 wire 的安全上限，不是玩法上限 | I4 統合 S7′、6.1 第 4、5 條 | 4.4～4.10 |
| A4 | 舊的 `save.json`（v1）當成沒有 `contents` 的新版讀，細節由本批定 | I4 統合 6.1 第 9 條 | 4.9 |
| A5 | 進場不會放不下，不為容量加拒收或移倉庫的路；#404 原有的拒收原因不碰 | 使用者（Q4 撤題，`-i4-rev2-q3-q4`） | 4.5 |
| A6 | `ActiveItem` 只指角色的格 | I4 統合 S6′ | 4.6 |
| A7 | 刪一個 holder 之前，它下面的件先處理；`ItemIn` 的 `Detach` 不改 | I4 統合 S4′、6.1 第 8 條 | 4.8 |
| A8 | 商人只寫存檔的「身上」、不碰倉庫；商人先合就由 I4-data 保留 `contents`，I4 先合就由商人照樹寫 | I4 統合第 3.3 節商人一列 | 3.2 |

### 2.2 Engine 還是作者

全部是作者（遊戲層）的事：物品定義、角色資料、存檔、遊戲的 wire 訊息都在 `games/object_fps_pvp`。本批不碰 Engine、Kernel、net。用到的 Engine 機制只有兩個，都照現有介面用：Kernel 的 `Relationship`（`ItemIn` 已經是 `Many`，容器當 holder 不用改登記），`save_version` Module 的 `Policy`。

---

## 3. 範圍

### 3.1 做

- `item.json` 第 3 版與 `container` 的讀檔、檢查、hash（4.1）。
- 角色資料的背包穿戴格、出貨的背包、現有物品可放進哪些容器格（4.2、4.3）。
- `CarriedItem::contents`；`PlanCarried`、`MakeCarried`、`PutCarried`、`TakeCarried`、`CarriedOf` 照樹（4.4～4.7）。
- `Depart` 遞迴刪除（4.8）。
- `save.json` 第 2 版：讀 v1 與 v2、寫 v2；倉庫的件帶 `contents`；被拒件與結算照樹處理（4.9）。
- `HandInCarried`、`CarriedOut` 的 codec 第 2 版（4.10）。
- 測試、相關突變、dev_log、物品統合 S7 那一格的實作狀態。

### 3.2 不碰

- 漏斗、`ItemRequest`、拆疊、丟下、撿起的放法（`PlanPickup`）：I4-move。
- 容器內容的可見性（別人看不到）、`ShowPrivate` 走到容器裡：I4-move（用 I4-net 的 N1）。
- 屍體、死亡與離場的規則：I4-death（本批的 `Depart` 只把「刪除」改成遞迴，不改「刪除」本身）。
- 翻找、UI：I4-search、I4-ui。
- 換彈從哪些格拿子彈、重生補彈匣：不變（只看角色的直屬件，見 4.12）。
- 商人（#411 未合併）、安全屋倉庫頁（#421 S4 未合併）：之後誰合照 I4 統合第 3.3 節，照樹寫。
- Engine、Kernel、net Module。

---

## 4. 設計

### 4.1 物品定義的 `container`（S2′）

```json
{ "version": 3, "id": "pack_basic", "slots": ["backpack"],
  "container": [ { "name": "pack_1", "kind": "pack" }, { "name": "pack_2", "kind": "pack" } ],
  "ground": { "size": [0.4, 0.5, 0.25], "color": [0.3, 0.35, 0.25] } }
```

- `sim::ItemDefinition` 加 `std::vector<EquipmentSlot> container`（空＝不是容器）。和角色裝備欄同一個型別，「這件放得進這格嗎」只有一條檢查。
- 讀檔檢查（每種錯誤一案）：不是陣列；空陣列（寫了 `container` 就要有格）；一格不是 `{name, kind}` 物件或有別的欄；名字或種類不是 1～32 bytes；同一個容器裡名字重複；`container` 和 `stack` 同時有（一疊不能裝東西）。
- 第 2 版的檔照第 2 版讀：`item.json` 照現有的寫法每次改形狀就升版，讀檔收 2 與 3（第 2 版沒有 `container`）。出貨的檔全部改成第 3 版。
- 物品載入時「`slots` 的種類都要有地方放」的檢查（`PvpWorld.cpp:1680-1685`）改成：種類是角色裝備欄的，**或**是任一個物品的 `container` 裡有的。兩者都沒有＝這件物品放不進任何格，照舊載入失敗。
- `HashValue(ItemDefinition)` 收 `container`（`rulesDigest` 跟著變，預期）。
- **`ground.color` 改選填**（寫死必填審查 G9）：顏色只是地上那件的畫法，缺了用預設色（中灰 `[0.5, 0.5, 0.5]`，寫在 `sim::GroundLook` 的預設值，第 2、3 版都適用）。寫了就照舊檢查每個值在 0～1。顏色本來就不進 `rulesDigest`（`ContentHash.cpp:78-79` 只收 `size`）。`ground.size` 是撿起用的碰撞箱（`GroundItems.cpp:29`），屬規則，維持必填。

### 4.2 角色的穿戴格（S5′）

`characters/player/character.json` 的 `equipment_slots` 加一格：`{ "name": "backpack", "kind": "backpack" }`，排在口袋之後（格號 7；前六格的格號不變，存檔與測試裡的格名都不受影響）。`character.json` 的形狀沒變，不升版。

- 不加胸掛格（修訂 3）：胸掛以後當一般裝備，有飾品欄時裝在那裡。頭、胸、腳、技能／寵物欄這次也不加。
- `primary`、`secondary`、`pocket_1`～`pocket_4` 保留。口袋「等背包做完了，轉去放背包」是待辦，時機交 I4 後續批（第 9.3 節）。

### 4.3 出貨的資料

| 物品 | `slots` | `container` |
|---|---|---|
| `pack_basic`（背包，新） | `["backpack"]` | 六格 `pack_1`～`pack_6`，種類 `pack` |
| `nail_ammo`、`rifle_ammo` | `["pocket", "pack"]` | — |
| `nailer_v2` | `["primary", "pack"]` | — |
| `patchwood_ak` | `["secondary", "pack"]` | — |

- 背包不能放進背包（`pack_basic` 的 `slots` 只有 `backpack`）：出貨的遊戲裡的樹最多兩層（背包 → 裡面的件），遞迴的路在出貨的遊戲裡走得到；三層以上只在測試的資料裡（測試自己定一件能放進容器的容器）。
- 格數與種類都是資料，之後改不動程式。`ground` 的大小與顏色照現有物品的寫法給一個值。
- 訓練圖的擺放點要不要放一個背包：本批不放（撿起容器、放進穿戴格是 I4-move 的漏斗；現在的 `PlanPickup` 雖然放得進空背包，但本批不擴大撿起的範圍）。

### 4.4 `CarriedItem` 的樹（S7′）

```cpp
struct CarriedItem final {
    std::string item;
    std::string slot;                   // 最外層：角色的格名；contents 裡：這個容器的格名
    std::uint32_t rounds = 0;
    std::uint32_t count = 0;
    std::vector<CarriedItem> contents;  // 這件（容器）裡面的件
};
```

- 層數上限 `kMaxCarriedDepth = 8`（最外層算第 1 層），和 `kMaxItemIdBytes` 同類：防壞資料讓遞迴無底，不是玩法上限。存檔與 wire 讀到更深的＝格式錯誤（存檔 `BadSave`、wire 丟掉這則訊息），不是被拒件。
- 整棵樹的件數上限沿用 wire 的 65535（以前是清單長度，現在是整棵樹的件數）。
- **前序編號**：一棵樹的件照「先自己、再依序每個 `contents`」編號，從 0 起。被拒件的 `index`、`CarriedRefusal::index` 都是這個編號。平的清單（沒有 `contents`）的編號和以前完全一樣，所以 v1 的意思不變。

### 4.5 `PlanCarried` 照樹（拒收的原因不加容量類）

- 照前序走。每件照現有的順序檢查：物品 `id` 認得、格名在 **holder 的格清單**裡（最外層是角色的，`contents` 裡是那個容器的 `container`）、種類對得上、同一個 holder 裡沒有更早的件佔了這格、狀態（`rounds`、`count`）合法。
- 多一種原因：「給了 `contents`，但這件不是容器」。這不是容量，是資料和物品定義對不上（例：舊存檔的物品之後改版拿掉了 `container`），和 #404 的「不認得的物品」同類。
- **被拒的件連同它的 `contents` 一起被拒**：子樹不再檢查、不生成；`refused` 只記這一件（它的前序編號）。存檔那邊整件（含 `contents`）移進倉庫，不拆（I4 統合 6.1 第 5 條：拆了就要決定裡面的件去哪）。
- `PlannedItem` 加 `parent`（`plan.items` 裡的位置；`std::nullopt`＝角色），`slot` 是 parent 的格清單的第幾格。`plan.items` 照前序排，所以父一定在子之前。
- `ActiveItem`：`FirstWeaponSlot` 只看最外層的件（A6）。

### 4.6 `MakeCarried`、`PutCarried`

照 `plan.items` 的順序生成；每件的 holder＝角色或「parent 那一件剛生成的實體」。`spawn(Item, ItemIn)` 與 `insert` 兩個參數的形狀不變（Match 的 `Spawn` 與單機的 `PutCarried` 都照舊呼叫）。一件生成失敗就停（照舊），已生成的照舊由呼叫的人處理。

### 4.7 `CarriedOf` 遞迴

從 holder 的 `HeldItems` 開始；每一層照 `ItemIn.slot` 排序（照格序，不照 `HeldItems` 的順序），格名查**這一層 holder 的格清單**——holder 是角色查 `rules.slots`，holder 是物品查它的定義的 `container`。件是容器就往下走它自己的 `HeldItems`。最深到 `kMaxCarriedDepth`（世界裡不會更深：只有 `PlanCarried` 會造出巢狀，它已經擋了；I4-move 的漏斗之後擋環與深度）。

`CarriedOf` 要知道「這一層的 holder 是角色還是物品」：以 holder 有沒有 `Item` 判斷（物品實體一定有 `Item`，角色沒有）。

### 4.8 `Depart` 遞迴刪除（從 I4-death 提前）

I4 統合第 3.2 節把「`Depart` 遞迴走容器」放在 I4-death。但本批合併後，進場就可能生成容器；`Depart` 只刪直屬的件時，容器被刪、裡面的件因 `Detach` 失去 `ItemIn`，又沒有 `OnGround`——違反 S4′ 的「每件物品恰好有 `ItemIn` 或 `OnGround` 之一」。所以把「遞迴」這一半提前：`Depart` 先遞迴刪掉下面所有的件（深的先），再刪玩家。「刪除」本身不變；I4-death 照規則換成留屍體時，只換「怎麼處理」，走訪的路已經在。

這是改了 I4 統合的批次分工（不是形狀），列在第 9.2 節，隨本份一起核准。

### 4.9 存檔第 2 版

```json
{ "version": 2,
  "carried": [ { "item": "pack_basic", "slot": "backpack", "contents": [ { "item": "nail_ammo", "slot": "pack_1", "count": 60 } ] } ],
  "stash":   [ { "item": "pack_basic", "contents": [ { "item": "nail_ammo", "slot": "pack_1", "count": 30 } ] } ],
  "record":  { "games": 3, "deaths": 5 } }
```

- 版本照 `save_version` Module：`constexpr SaveVersion::Policy kSaveVersion{2, 1}`。`Check` 收 1 與 2；比 2 新＝太新、比 1 舊＝太舊，照現有的 `BadSave` 回報（細節寫原因）。寫一律寫 2。
- v1 的檔讀成沒有 `contents` 的 v2（v1 是 v2 的子集，讀法同一個函式，只是 v1 遇到 `contents` 當成格式錯誤：v1 沒有這一欄）。
- `contents` 只在不空時寫（同 `rounds`、`count`）。倉庫的件裡的 `contents` 每件有 `slot`（那個容器的格名）；倉庫的最外層照舊沒有 `slot`。
- `StashedItem` 加 `contents`（型別是 `std::vector<world::CarriedItem>`：裡面的件有格名，和「身上」的內容同一個型別）。
- 被拒件（`StashRefused`、`TakeReceipt`、`SettleMultiGame`）：照前序編號找到那一件，整件（含 `contents`）從「身上」的樹拿掉、放進倉庫的最外層。「身上」剩下的樹照原樣保留（父被拒時子跟著走，子被拒時父留下）。
- `SettleSoloGame` 與結算寫回：照收到的樹整棵寫（形狀已經是樹，不用改寫法）。

### 4.10 wire 第 2 版

- `HandInCarried`、`CarriedOut` 的件遞迴寫：`item`、`slot`、`rounds`、`count`、`contents` 的件數（u16）、每件。讀的時候層數超過 `kMaxCarriedDepth` 或整棵樹的件數超過 65535＝這則訊息不是合法的（`decode` 回 false，net 丟掉並計數）。
- 寫的時候照現有的 `WriteCount` 截在 65535：改成以整棵樹計數，截斷時照前序只寫前 65535 件（現有行為的延伸；正常資料到不了）。
- codec 的 `version` 1 → 2（`Codec.hpp:104`：編碼變了就改，兩端編碼不同就不會連上）。`CarriedReceived` 的編碼不變，但 `RefusedEntry::index` 的意思變成前序編號：它和 `HandInCarried` 同一組，`HandInCarried` 已經升版，兩端不會混用，所以 `CarriedReceived` 不另升。

### 4.11 `rulesDigest`

物品定義加了 `container`、出貨資料多一件、四件的 `slots` 變了、角色多一格：`rulesDigest` 的值會變（預期）。Match 與 Client 讀同一份資料，兩端照舊相等。

### 4.12 I4-move 合併前的過渡（知道、不在本批處理）

本批合併到 I4-move 合併之間，有三件事是「容器存在、但規則還沒到」：

1. **別人看得到你容器裡的件**（公開的 `Item`、`ItemIn`）：跟隨持有者照 I1 一路走到根，所以別人看得到你的玩家就看得到；藏起來是 I4-move 用 I4-net 的 N1 做。私人的 `Magazine`、`Stack` 不給別人（照舊）。
2. **自己也收不到容器裡的件的 `Stack`、`Magazine`**：`ShowPrivate` 只給角色的直屬件（`PvpWorld.cpp:1422-1428`）；走到容器裡是 I4-move 的範圍（I4 統合第 3.2 節）。沒有畫面顯示容器內容（I4-ui），所以看不到差別；結算的 `CarriedOf` 在 Match 上讀，數量正確。
3. **換彈只從角色的直屬件拿子彈**：背包裡的釘子換彈時拿不到。換彈要不要從穿戴的容器拿、照什麼順序，I4 統合沒有寫；它和 I4-move「口袋滿了往穿戴的容器放」的順序是同一類規則，交 I4-move 一起定（第 9.3 節轉主會話）。

出貨的遊戲裡新玩家的存檔是空的，只有自己手改存檔或之後的商人、倉庫頁才會帶容器進場；過渡期很短，不加臨時的程式。

---

## 5. 成熟方案

- **一種關係管所有位置**：flecs 的 `ContainedBy`（`flecs/examples/cpp/game_mechanics/inventory_system/src/main.cpp:279-281`；路徑相對 `~/Code/GitHome`），容器裡的物品和角色身上的物品是同一種關係，只差目標。本批的 `ItemIn` 已經是這個形，不改登記。I4 統合 6.1 第 2 條已比過。
- **存檔是樹還是平的**：塔科夫的設定檔據說是平的清單、每件記父 id 與格名（**未確認**，憑記憶，wiki 擋自動讀取）。I4 統合 6.1 第 4 條已選樹：樹的形狀本身就沒有環、不會指到不存在的件，平的清單要另外檢查這兩種錯誤。本份照樹。
- **前序編號當被拒件的位置**：平的清單的位置在樹上的自然延伸；JSON 與 wire 都是照前序寫，Client 用同一個走訪就找得到那一件。沒有找別家的同類設計，**未查**。
- Bevy 生態有沒有背包的 crate：本機沒有，未查（I4 統合第 9 節）。

---

## 6. 判定與比對值

- 不改既有測試的判定。#404 的存檔、wire、進場的測試照舊要過：平的清單（沒有 `contents`）的行為逐件相同。若實作時發現哪個既有判定非改不可，照「改判定的檢證」寫明守的性質、緩的面、緊的面，並停下回報。
- 核心 PvP（`object_fps_pvp_core_script`）：沒有人帶容器進場，`res` 行與 coverage 行改前改後要逐行相同；`rulesDigest` 的值因物品表與角色資料改了而變（預期，同 I2 第 7.2 節）。照「一台機器上比改前改後」做，用這台 Mac（Linux 主機照 `-linux-hold-1202` 不連）。

---

## 7. 測試、守恆、突變

### 7.1 新測試（本機＋L1 三平台；標籤照檔案原本的）

| 檔 | 測什麼 |
|---|---|
| `tests/object_fps_pvp/InventoryRulesTests.cpp` | `container` 的讀檔：合法；每種錯誤一案（不是陣列、空、格的形狀、名字或種類長度、名字重複、和 `stack` 同時有）；第 2 版的檔照讀；沒有 `ground.color` 時用預設色、有寫但超出 0～1 照舊失敗；`slots` 的種類只在容器裡有時載入成功、哪裡都沒有時失敗；`container` 進 `rulesDigest` |
| `tests/object_fps_pvp/world/InventoryTests.cpp` | `PlanCarried` 照樹：兩層、三層；每種拒收在容器那一層；被拒的容器連內容一起被拒、只記一件、前序編號對；`ActiveItem` 不看容器裡的武器；`MakeCarried` 的 holder 對、父先生成；`CarriedOf` 遞迴、每層照格序；進場→`CarriedOf` 整棵樹相同；`Depart` 後沒有失去 `ItemIn` 又沒有 `OnGround` 的件（守恆） |
| `tests/object_fps_pvp/client/SaveTests.cpp` | v2 讀寫來回（含倉庫的 `contents`）；v1 的檔照讀成沒有 `contents`；v1 帶 `contents`、版本 3、版本 0 都是 `BadSave`；層數超過上限是 `BadSave`；被拒件照前序編號整件移進倉庫（父被拒、子被拒兩案） |
| `tests/object_fps_pvp/world/HandInTests.cpp` | wire 來回（兩層的樹）；層數超過、件數超過時 `decode` 回 false；上繳一棵樹→收據的 `index` 是前序編號→結算的 `CarriedOut` 含容器內容；單機進場→結算寫回整棵樹 |

### 7.2 守恆

I2 起的守恆測試加一段：帶容器進場、重生、離場、結算之後，每件物品恰好有 `ItemIn` 或 `OnGround` 之一、holder 都存在。

### 7.3 突變（D184：只跑相關的）

新突變（ids `pvp-i4d-`，加在 `games/object_fps_pvp/docs/mutations.json`）約 11 個，每個寫明殺它的測試與預期訊息：

| id | 改什麼 | 該被誰抓 |
|---|---|---|
| `pvp-i4d-container-empty-ok` | 讀檔收空的 `container` | `InventoryRulesTests` |
| `pvp-i4d-container-with-stack` | 讀檔收 `container` 和 `stack` 同時有 | 同上 |
| `pvp-i4d-ground-color-default` | 沒寫 `ground.color` 時預設色換成別的值 | 同上 |
| `pvp-i4d-plan-slot-from-character` | 容器裡的件格名查角色的格清單 | `InventoryTests` |
| `pvp-i4d-plan-keep-children` | 被拒的容器的子件照樣生成 | 同上 |
| `pvp-i4d-plan-active-nested` | `FirstWeaponSlot` 收容器裡的武器 | 同上 |
| `pvp-i4d-carriedof-flat` | `CarriedOf` 不遞迴 | 同上、`HandInTests` |
| `pvp-i4d-depart-flat` | `Depart` 只刪直屬件 | `InventoryTests`（守恆） |
| `pvp-i4d-save-v1-refused` | 讀檔不收 v1 | `SaveTests` |
| `pvp-i4d-refused-index-flat` | 被拒件照最外層位置找 | `SaveTests`、`HandInTests` |
| `pvp-i4d-wire-no-depth` | wire 讀檔不擋層數 | `HandInTests` |

另外跑 `find` 落在改動範圍、或殺它的測試被改到的既有突變（實作時照 `run_mutations.py` 的清單列出）。完整重跑在 PR 線合併前背景跑一次（D184）。

---

## 8. 批次（一條線、一個 PR：本 draft PR 接著放實作）

| 步 | 內容 | 模型／檔位 |
|---|---|---|
| 1 | 資料：`container`、背包穿戴格、出貨的背包與 `slots`、載入檢查、hash；測試 | Opus／high |
| 2 | 樹：`CarriedItem::contents`、`PlanCarried`、`MakeCarried`、`CarriedOf`、`Depart`；測試、守恆 | Opus／high |
| 3 | 存檔 v2、wire v2；測試 | Opus／high |
| 4 | 突變、核心 PvP 改前改後、審查（Opus／high）、純淨 Code Review（Fable／high）、dev_log、物品統合 S7 的實作狀態；L1 三平台 | 同左 |

### 8.1 停止條件

1. 要改 S2′、S5′、S7′ 的形狀（例：`contents` 不夠、要加欄）→ 停，回 I4 統合改，交使用者核准（I4 統合第 7 節第 1 條）。
2. #404 的既有測試要改判定才過 → 停，照「改判定的檢證」寫明再交。
3. 核心 PvP 的 `res` 行或 coverage 行改前改後不同 → 停，查原因。
4. 商人 #411 或安全屋 #421 S4 在本批合併前先合，且改「身上」的方式和樹衝突 → 停，交主會話（I4 統合第 7 節第 3 條）。
5. 超過估計的 1.5 倍（4.5 天），或單一問題查超過 2 小時 → 停，回報（`time-box-and-decision-gate`）。

### 8.2 和其他批碰不碰到同一批檔

- I4-net（#415）：碰 `engine/modules/net/**`，不重疊。
- 商人 #411、安全屋 #421 S4：都會碰 `Save.cpp` 或「身上」，誰後合誰 merge gyo2 照樹寫（I4 統合第 3.3 節）。
- #421 T（PR #431；Q-T1～Q-T3 使用者都選 A，HANDOFF `v8-arch-gyo2-safehouse-t-q1-q3`）：主要碰 `stages/` 與規則分層；和本批重疊的有 `ContentHash.cpp`（T 加 `entry` 的 hash，本批加 `container`）、`InventoryTests.cpp`，以及存檔的讀寫時機——寫不寫回由場地規則 `entry{carried}` 決定（收了才寫回、不收就不讀不寫，`result` 拿掉），多人時存檔的「身上」在第一次上繳時讀（Q-T3）。本批只改「身上」的形狀（樹）與存檔版本，不改何時讀寫；碰到同一處以 T 為準，後合的一方 merge gyo2（不 rebase）。

---

## 9. 決策點

### 9.1 要使用者決定的

沒有。形狀與選項都在 I4 統合定了；本份的選擇都是照它的細節（第 9.2 節列出，隨本份一起核准）。

### 9.2 卡片自己判的（隨本份核准）

1. **`Depart` 的遞迴從 I4-death 提前到本批**（4.8）：本批是第一個讓容器出現在世界裡的批，不遞迴就違反 S4′ 的不變式。只提前走訪，不改「刪除」。
2. **種類名**：穿戴格 `backpack`；容器格 `pack`（4.2、4.3）。I4 統合 S5′ 交本批定。
3. **出貨資料讓背包不能進背包**（4.3）：出貨的遊戲裡的樹最多兩層，三層以上只在測試。
4. **`item.json` 升到第 3 版、讀檔收 2 與 3；`character.json` 不升版**：照現有「改形狀就升版」的寫法；角色只多一筆資料，形狀沒變。
5. **`kMaxCarriedDepth = 8`、整棵樹最多 65535 件**：wire 與存檔的安全上限，不是玩法上限（I4 統合 S7′）。
6. **被拒件的位置用前序編號**；被拒的容器連內容整件進倉庫，不拆。
7. **多一種拒收原因「給了 `contents` 但不是容器」**：資料和定義對不上，不是容量（不違反 Q4 撤題）。
8. **存檔改用 `save_version` Module 的 `Policy{2, 1}`**：Module 已經有（`engine/modules/save_version`），存檔批自己比對整數是因為那時只有一個版本。遊戲現在沒連這個 Module，本批在 `games/object_fps_pvp` 的 CMake 加連結（遊戲依賴 Engine，方向不變）。
9. **`CarriedReceived` 的 codec 不升版**：編碼不變；意思的改變靠同組的 `HandInCarried` 升版擋住混用。
10. **訓練圖不放背包的擺放點**：撿起容器是 I4-move 的漏斗。
11. **`ground.color` 的預設色是中灰**（修訂 2，G9）：只是讓沒寫顏色的物品看得見；不加警告（讀檔函式只回「成功或錯誤」，沒有警告的出口；缺顏色不是錯誤）。

### 9.3 要轉給其他卡的（主會話轉）

- **I4-move**：換彈要不要從穿戴的容器拿子彈、照什麼順序（4.12 第 3 點）。和「撿起時口袋滿了往穿戴的容器放」的順序是同一類規則，建議一起定。
- **I4-death**：`Depart` 的遞迴走訪已在本批，I4-death 只換「怎麼處理」（4.8）。
- **I4 後續批（例 I4-move）**：口袋的待辦（修訂 3）。使用者原話「口袋留著（等背包做完了，轉去放背包）」：本批保留 `pocket_1`～`pocket_4`；口袋何時、怎麼轉到背包，由後續批定時機。

---

## 10. 沒查到、未確認的

- 塔科夫存檔是平的清單加父 id：憑記憶，**未確認**。
- 前序編號當被拒位置的別家做法：**未查**。
- 出貨的背包六格：沒有依據，只是讓兩層的樹在出貨資料裡走得到的值；數值之後由玩法定。
