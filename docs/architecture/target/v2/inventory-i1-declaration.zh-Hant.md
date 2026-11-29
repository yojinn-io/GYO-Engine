# I1 武器實體掛在玩家的裝備欄：事前宣告（`v8-arch-gyo2-inventory-i1`）

任務卡（原 W1 卡）2026-11-29；修訂 1（同日）反映 net 批 #393（head `5463c8c3`）的四條契約（第 3.3、3.5 節；Q-A、Q-C 依 #393 的決定）；修訂 2（2026-11-30）統合宣告的 A 已定為 (A1)（HANDOFF `v8-arch-gyo2-inventory-i1-a`）；修訂 3（同日）B 已定為 (B1)（`-inventory-i1-b`，第 1 節第 6 點）；修訂 4（同日）C 已定（`-inventory-settlement`：結算屬於遊戲層、寫不寫回由地圖或模式定；I1 不碰）。這份是 I1 的事前宣告，交使用者核准；核准前不寫實作程式。作者 Opus 5.5／high。

**來歷**：原本是 W1 的宣告（`v8-arch-gyo2-weapon-data`，檔名 `weapon-data-declaration.zh-Hant.md`，head `cd3bdf22`、`fee16c81`）。使用者審過以後把 W1 併進 I1、當第一步（`v8-arch-gyo2-weapon-data-merge-into-i1`，推翻 F1），A、B、C 三點定為 A1、B（武器圖鑑、不用過渡期寫法、只有訓練圖擺武器）、C3（`-weapon-data-a`／`-b`／`-c`）。W1 的內容沿用在第 2 節。

**和統合宣告的關係**：共用的形狀（S1～S9）、各系統的邊界與先後在 [inventory-integration-declaration.zh-Hant.md](inventory-integration-declaration.zh-Hant.md)。這一份只寫 I1 自己怎麼做 S1～S6 與 S7 的 Match 端入口；和統合宣告不一致時以統合宣告為準，要改形狀先改那一份。

出處：統合宣告第 0.2 節的前提表（不重抄）；HANDOFF `-inventory-u3`（核心 PvP 的射釘槍變成實體、比結果）、`-inventory-u4`（回滾範圍）；#387（head `a909f6ba`）的 `Relationship.hpp`、`Registry.hpp`；#382 第 3.1、3.3、4.1、4.2、7.2、12.4 節；門宣告 `interact-door-declaration.zh-Hant.md` 第 9.3 節（比結果的做法）。

---

## 0. 結論先講

**前提：這是作者能處理的**（遊戲層的資料、component、System；Engine 不改，Kernel 只用 #387 的入口）。

1. **第 1 步（原 W1）**：武器規則表 `weapons/weapons.json` 與 `weapons/nailer_v2/weapon.json`（`rules` 6 欄＋`viewmodel`＋`world`）；`sim::WeaponRules`；`CombatRules` 只剩生命與部位倍率；程式不留武器的預設數值。
2. **物品與裝備**：物品定義表 `items/items.json` 與 `items/nailer_v2/item.json`；角色資料加裝備欄（`primary`、`secondary`）；物品實體（`Item`、`Magazine`、`WeaponTiming`）、`ItemIn{holder, slot}`（遊戲宣告的關係）、`ActiveItem{slot}`。`PlayerCombat` 拿掉 `ammo`、`nextShotTick`、`reloadEndTick`。
3. **進場的「身上」**：Match 端（單機也一樣）照一份清單生成物品實體、掛進裝備欄。I1 沒有人填這份清單（存檔批填）；測試與 A/B 直接給它。
4. **讀的地方**：`UseWeapons`、`JudgeShots`、死亡、重生、換彈動畫、HUD、第一人稱、第三人稱，全部改讀 `ActiveItem` 指的那一件。
5. **證明**：核心 PvP 每個玩家用入口拿一把 Nailer 的場次，結果（位置、命中、血量、彈藥與時序）逐步相同；權威 digest 的組成會變（`-inventory-u3` 已核准這個放寬）。
6. I1 合併後，出貨的遊戲裡沒有人拿得到槍，直到撿起批（I2）與存檔批合併（統合宣告決策點 B，已定 B1：I1 → I2 → 存檔批接著合）。I1 合併到存檔批合併之間核心 PvP 不能實際遊玩，這是已知、使用者接受的空窗期（統合宣告第 2.1 節末）；I1 的測試與 A/B 直接給 S7 的清單，不受影響。

---

## 1. 範圍

| 做 | 不做（誰做） |
|---|---|
| 統合 S1 武器規則表、S2 物品定義表、S3 物品實體、S4 `ItemIn`、S5 裝備欄、S6 `ActiveItem`；S7 的 Match 端入口 | S7 的 Client 端、wire、回覆、這局結果的寫回（存檔批）；結算的內容與畫面、這局怎樣算結束（遊戲與地圖）；Gateway D7 的存檔服務（存檔批拿掉） |
| C3：Client 從 `weapon.json` 找第一人稱與第三人稱定義檔，畫 `ActiveItem` 那一件 | 多把同時的切換顯示、收槍拔槍片段、第三人稱 `sockets`／`grip`（#384） |
| `rulesDigest` 收武器表與物品表；`CharacterDigest` 收裝備欄 | `OnGround`、撿起、訓練圖的那一把（I2） |
| 物品實體與 `ActiveItem` 的登記（權威、複製、回滾） | 作者關係的複製機制（net 批；I1 只登記 `ItemIn` 要被複製） |
| `mode-config-declaration.zh-Hant.md:181`、`:265` 的改寫（統合決策點 E 選 (E1) 時） | 商人、彈藥物品、備彈從身上扣（商人批，統合決策點 D） |
| 核心 PvP 結果的 A/B | `PlayerInput` 與它的 codec（版本 3）、`select`、AK（#384） |

**不碰**：Kernel（`engine/ecs/kernel/`，#387 的範圍）；Engine 的其他 Module；素材檔（FBX、PNG）；部位倍率與生命規則（G6 與之後）；`presentation.json` 的 `weapon`（第三人稱的擺放，#384 H1 才改）。

---

## 2. 第 1 步：武器規則表（原 W1）

### 2.1 欄位分類

判準：**換一把槍，這個值會不會跟著換？** 會 → 武器規則表。

| 欄位（現在 `sim/CombatRules.hpp:20-32`） | 去哪 | 依據 |
|---|---|---|
| `shotDamage`、`maximumShotDamage`、`shotRange`、`magazineCapacity`、`cooldownSeconds`、`reloadSeconds` | `weapon.json` 的 `rules` | 每把槍不同（#384 J 表：AK 與 Nailer 不同） |
| `headPermille`、`bodyPermille`、`legPermille` | 留在 `CombatRules` | 部位倍率歸肢體傷害批 G6（部位資料化 (1c)） |
| `maximumHp`、`respawnSeconds` | 留在 `CombatRules` | 生命規則，不是武器的 |

這個切法原本寫在 #384 第 3.1 節「W1 怎麼切欄位」，使用者以「照推薦」選了 F1。F1 推翻的是「W1 單獨一批」這個排法；切法本身只看「換槍會不會換」，和排法無關，這一份照用。**待使用者確認**（第 9 節）。

`CombatRules` 這個名字留著：剩下的仍是「戰鬥規則」；G6 會再動它，現在改名多一次搬動。

### 2.2 武器規則表 `weapons/weapons.json`（version 1，新）

```json
{ "version": 1, "weapons": ["nailer_v2/weapon.json"] }
```

- 照 `maps/arenas.json`（`PvpWorld.cpp:1051-1057` 讀它、`sim::ParseArenaList`）：路徑相對 `weapons/`，順序就是表的順序；列幾把都可以（`-weapon-data-b` (1)）。
- `LoadGameContent` 讀它、讀每個 `weapon.json`，放進 `GameContent::weapons`（`std::vector<sim::WeaponDefinition>`）。壞路徑（空段、`..`、`\`、`:`、絕對路徑）、同一路徑兩次、零把、檔讀不到、解析失敗都是讀檔錯誤，訊息帶清單與檔名。零把是錯誤，因為物品定義表裡的武器要指到它（第 3.1 節）；遊戲裡沒有武器時，表與物品定義一起是空的——那時再放寬，現在沒有使用者。
- catalog 加兩列：`object_fps_pvp.weapons`（`weapons/weapons.json`，照 `object_fps_pvp.arenas`，`asset_catalog.json:4`）、`object_fps_pvp.weapon.nailer_v2.definition`（`weapons/nailer_v2/weapon.json`；`object_fps_pvp.weapon.nailer_v2` 已是第一人稱定義檔，`asset_catalog.json:101`，AssetId 是契約、不改）。
- 模式配置不提武器（`-weapon-data-b` (1)）。

### 2.3 武器定義 `weapons/<w>/weapon.json`（version 1，新）

```json
{
  "version": 1,
  "rules": {
    "shot_damage": 25,
    "maximum_shot_damage": 50,
    "shot_range": 100,
    "magazine_capacity": 12,
    "cooldown_seconds": 0.16666666666666666,
    "reload_seconds": 1.5
  },
  "viewmodel": "viewmodel/nailer_v2_viewmodel.json",
  "world": "world/character.json"
}
```

- **`rules`**：傷害寫點數，讀進來 ×1000 成 milli-points、必須是整數 milli-points（照 `damage_rules.json` 的 `points_per_metre`，`src/sim/DamageRules.cpp:30-36`）。`cooldown_seconds` 寫 `1.0 / 6.0` 的最短往返十進位；Json 模組用 fast_float 解析（`engine/modules/json/src/adapters/fast_float/DecimalToDouble.cpp:14`，正確捨入），讀到的 double 和 `1.0 / 6.0` 逐位元相同。每個欄位必填，程式不留預設（A1）。讀檔錯誤：不是 version 1、少欄位或型別不對、傷害不是 0 以上的整數 milli-points、`shot_range`／`reload_seconds`／`cooldown_seconds` 不是有限正數、`magazine_capacity` 不是 1 以上的整數。#384 在 `rules` 同一層加 `hide_seconds`、`draw_seconds`、`automatic`。
- **`viewmodel`、`world`**（C3）：第一人稱、第三人稱定義檔，路徑相對武器資料夾（`assets/object_fps_pvp/weapons/nailer_v2/viewmodel/nailer_v2_viewmodel.json`、`.../world/character.json`，`origin/gyo2` 上都有）。兩個都必填；路徑規則同上；Match 只檢查路徑的形，**Client** 讀到 Presentation 時才讀檔（Match 不讀畫面的檔，現在也是）。
- 兩個視角檔**不進 `rulesDigest`**：它們是畫面，不是判定；現在第一人稱的內容也不在任何比對值裡（`ContentHash.cpp` 只有規則與角色，`:162`）。
- 型別：`sim::WeaponRules`（6 欄，`operator==`，沒有初值以外的預設；`sim/WeaponRules.hpp/.cpp`，照 `MovementRules` 的檔案切法）與 `world::WeaponDefinition{WeaponRules rules; std::string viewmodel; std::string world;}`（Match 與 Client 共用的讀法）。

### 2.4 `ShotDamage`

`ShotDamage(const WeaponRules&, const CombatRules& rules, HitPart, targetHp)`：`shotDamage`、`maximumShotDamage` 讀武器，倍率讀 `rules`（參數名不改，突變 `pvp-head-multiplier-ignored` 的 find 照舊命中）。

---

## 3. 物品與裝備

### 3.1 物品定義表 `items/items.json` 與 `items/<i>/item.json`（version 1，新；統合 S2）

```json
{ "version": 1, "items": ["nailer_v2/item.json"] }
```
```json
{ "version": 1, "id": "nailer_v2", "slots": ["primary"], "weapon": "nailer_v2/weapon.json" }
```

- `id`：1～64 字元、表內唯一；存檔與 S7 用它（跨版本穩定）。wire 上的 `Item` 用表的索引（統合第 5 節卡片自判）。
- `slots`：這件能放進哪幾格（S5 的格名）；空陣列是錯誤（I1 只有武器；彈藥之類不進裝備欄的物品，商人批再放寬）。
- `weapon`：武器規則表裡的一把（路徑相對 `weapons/`，必須在 `weapons/weapons.json` 裡）。選填（之後的彈藥沒有）；I1 的唯一一件有。
- catalog 加 `object_fps_pvp.items`、`object_fps_pvp.item.nailer_v2`。

### 3.2 裝備欄（統合 S5）

`characters/player/character.json` version 2 → 3，加必填的 `"equipment_slots": ["primary", "secondary"]`。

- 格名 1～32 字元、唯一；可以是空陣列（沒有裝備欄的角色）。`ItemIn.slot`＝這個清單的第幾個（1 起算；0 不用，`ActiveItem{0}`＝空手）。
- 兩格是 `-weapon-switch-l`（L2）定的「所有模式都是主、副兩把」；放在角色資料、不放程式（`-authority-hash-not-fixed-needs`）。
- `CharacterDigest`（`ContentHash.cpp:162`）收格名清單：兩端格子不同時 `MatchInfo::characterDigest` 擋下。
- 物品定義的 `slots` 裡有角色沒有的格名：讀檔錯誤（`LoadGameContent` 讀完兩邊時對照）。

### 3.3 component（統合 S3、S4、S6）

| component | 在哪 | 內容 | 權威（Mark） | 複製 | 回滾 |
|---|---|---|---|---|---|
| `Item` | 每件物品 | `definition`：物品定義表的索引 | 是 | 公開 | 不（只在 Match 改，`-inventory-u4`） |
| `Magazine` | 武器物品 | `rounds` | 是 | **私人**（holder 的擁有者） | 是 |
| `WeaponTiming` | 武器物品 | `nextShotTick`、`reloadEndTick`（從 `PlayerCombat` 搬來） | 是 | 私人 | 是 |
| `ItemIn` | 每件在 holder 裡的物品 | `holder`、`slot`；`kRelationship{.source = "ItemIn", .target = "HeldItems"}`（`Detach`、`Many`） | 是 | 公開；Codec 由遊戲寫（I1），複製的機制是 net 批 #393 的 | 不 |
| `HeldItems` | holder | `RelationshipTarget<ItemIn>`，Kernel 維護 | **不 Mark** | **不複製**：Client 的 Kernel 從收到的 `ItemIn` 推出 | 不 |
| `ActiveItem` | 玩家 | `slot`（0＝空手） | 是 | 公開 | 是 |

- `ItemIn` 的寫法照 #387 的入口（`Relationship.hpp:63-75`、`Registry.hpp:225`）：

  ```cpp
  struct ItemIn final {
      K::EntityId holder = 0;
      std::uint32_t slot = 0;
      static constexpr K::RelationshipKind kRelationship{.source = "ItemIn", .target = "HeldItems"};
      static K::EntityId TargetOf(const ItemIn& v) noexcept { return v.holder; }
      friend bool operator==(const ItemIn&, const ItemIn&) = default;
  };
  using HeldItems = K::RelationshipTarget<ItemIn>;
  ```
  只能插入或拿掉，不能就地寫（`Relationship.hpp:219`）；I1 只在進場時插入。
- **`ItemIn` 的 Codec**：`holder`（實體編號）＋`slot`（`std::uint32_t`），I1 寫（#393 的契約 1）。
- **兩端的 `HeldItems` 順序不保證相同**（依 #393 Q-C 的決定）：遊戲裡所有「哪一件在哪一格」「第 1 個有武器的格」都照 `ItemIn.slot` 與裝備欄的格序，不照 `HeldItems` 的順序；`HeldItems` 只用來找「這個 holder 有哪幾件」。所以不 Mark `HeldItems`（它的雜湊帶順序，`Relationship.hpp` 的 `HashValue` 先寫數量再逐件寫）。
- **Client 看不到持有者時**，Client 上的物品沒有 `ItemIn`（#393 的契約 2；誰判斷持有者在不在這個 Client，依 #393 Q-A 的決定）。I1 裡物品的持有者都是玩家，玩家的可見性照 `ShowPlayers`（`PvpWorld.cpp:760`）；Client 的讀法要容許「看得到物品、它沒有 `ItemIn`」：那一件不畫、不算在任何人身上。
- **私人複製**：`Magazine`、`WeaponTiming` 照 #382 第 4.1 節用 `Replicate<T>(…, {.privateComponent = true})`＋`ShowPrivate<T>(擁有者)`（`Replication.hpp` 的私人資料，#382 引 `:638-664`、`:474-482`，實作時照當時的行號）。擁有者＝`ItemIn.holder` 的 `Owner`；由一個 Match 端 System 每 tick 對照（照 `ShowPlayers`，`PvpWorld.cpp:760`）。
- **`PlayerCombat`** 剩 `hp`、`life`、`lives`、`lifeTick`、`respawnTick`、`lastShotTick`、`shots`；它的 Codec 跟著改（交換內容在同一段一起改：若 G2、G6 在附近合併，codec 版本一起升）。
- `ActiveItem` 的初值：生成、重生時＝裝備欄裡第 1 個有武器的格（照 #384 第 4.2 節的規則）；沒有＝0。#384 加 `since` 與目標，`slot` 的意思不變。

### 3.4 進場的「身上」：Match 端入口（統合 S7）

```cpp
struct CarriedItem final {
    std::string item;     // the item definition's id (S2)
    std::string slot;     // the equipment slot's name (S5)
    std::uint32_t rounds; // a weapon's Magazine
};
```

- **資料從哪裡來**：一個 Resource `CarriedAtEntry`：`userId` → `std::vector<CarriedItem>`。存檔批由 wire（聯機）或磁碟（單機）填它；**I1 裡沒有人填**，出貨的遊戲每個玩家拿到空的清單（空手）。測試與 A/B 直接寫這個 Resource。這不是過渡期寫法：入口是最終的形，I1 只是還沒有資料的來源（統合決策點 B）。
- **誰用**：`SeatPlayers`（`PvpWorld.cpp:646`，聯機）與 `SpawnLocalPlayer`（`:781`，單機）在生成玩家**之後**，照清單生成物品實體：`Item`、武器另加 `Magazine{rounds}`、`WeaponTiming{}`、`ItemIn{玩家, 格的序號}`；再設 `ActiveItem`。一個 System 做完，沒有中間狀態（防複製要求 3）。
- **清單不對時**：不認得的 `id`、角色沒有這一格、這件不能放這一格、兩件放同一格（`#387 Q6 (a)` 交給遊戲）、`rounds` 大於彈匣：**那一件不生成**，留一筆診斷（物品、格、原因），其他照放。只告訴外面發生了什麼，不替存檔批決定怎麼處理（`-error-levels`、errors-inform）。存檔批要不要回報給 Client，由它定。
- **重生**：物品留在身上；每件武器的 `Magazine` 補滿、`WeaponTiming` 歸零（核心 PvP 現在的行為：`FreshCombat`，`PvpWorld.cpp:599-602`，`RespawnPlayers` `:627`）。死亡時進行中的換彈作廢（`Die`，`:405-411`）改成作廢 `ActiveItem` 那一件的 `reloadEndTick`。
- **實體編號**：物品實體在玩家之後生成，第 1 個玩家的編號不變；**第 2 個玩家起的編號會位移**（中間多了第 1 個玩家的物品）。`ShotRecord::target`、`HitRecord::attacker` 存的是玩家的編號（`Components.hpp:76`、`:88`），所以第 6 節的比對把編號換成 `Owner::userId` 再比。權威 digest 不含實體編號（門宣告 4.4）。

### 3.5 讀的地方

| 處 | 改成 |
|---|---|
| `UseWeapons`（`PvpWorld.cpp:444-468`） | 玩家的 `ActiveItem` → `HeldItems` 裡 `ItemIn.slot` 相同的那一件（逐件比 `slot`，不用清單位置） → 它的 `Item` → 物品定義的 `weapon` → `WeaponRules`；寫那一件的 `Magazine`、`WeaponTiming`。`ActiveItem{0}` 或那一格是空的：不開槍、不換彈 |
| `JudgeShots`（`:472` 起） | 射程（`:477`）與傷害讀開槍那一步的那一件 |
| `Die`（`:405-411`）、`FreshCombat`（`:599-602`）、`RespawnPlayers`（`:607`） | 第 3.4 節的重生規則 |
| 換彈動畫的起點（`:1396`） | 讀那一件的 `reloadSeconds` 與 `WeaponTiming` |
| HUD（`client/ClientWorld.cpp:1096` 附近） | 那一件的 `Magazine` 與彈匣上限；空手時不顯示彈藥 |
| `GameRules`（`Components.hpp:172-189`） | 加 `std::vector<WeaponDefinition> weapons`、`std::vector<ItemDefinition> items`（從 `GameContent` 複製） |
| `ContentHash` | `HashValue(Hasher&, const WeaponRules&)`、物品定義（`id`、`slots`、`weapon` 的索引）；`CombatRules` 那個少 6 欄 |

讀「玩家的那一件」只有一個函式（玩家 → `ActiveItem` → `HeldItems` → 那一件），`UseWeapons`、`JudgeShots`、動畫、HUD 都用它。它不是 W1 稿的 `HeldWeapon()`：它照 `ActiveItem` 與裝備欄找，一格、N 格都一樣，換槍批不用拿掉它。

### 3.6 Client 的畫面（C3）

- **第一人稱**：`PresentationContent` 對武器規則表的每一把讀 `viewmodel` 指的定義檔（`LoadViewmodel`，`ClientWorld.cpp:2649`）；拿掉寫死的 `kViewmodelWeapon`（`:2416`）。畫自己 `ActiveItem` 那一件的那一組；空手時不畫。I1 只有一把，畫面和現在相同。多把同時存在時的切換顯示、收槍拔槍片段是 #384。
- **第三人稱**：每個玩家畫 `ActiveItem` 那一件的 `world` 定義檔；擺放仍讀 `presentation.json` 的 `weapon`（`ClientWorld.cpp:2526`），#384 H1 才換成 `sockets`／`grip`。空手時不畫槍。
- 空手時的手臂：現在沒有空手片段（`-weapon-model-draw-hide-emptyhand`「有才建」），第一人稱什麼都不畫。

---

## 4. 比對值

- `rulesDigest`：標籤 `gyo.object_fps_pvp.rules/2` → `rules/3`。組成：模式（id、組、arena）＋ `movement` ＋ `damage` ＋ **武器規則表（張數＋每張的 `WeaponRules`，表的順序）** ＋ **物品定義表（件數＋每件的 `id`、`slots`、`weapon` 的索引）** ＋ `CombatRules`（剩下的欄位）。兩張表是遊戲共用的，每個模式的 `rulesDigest` 都收同一份。值會變；舊 Client 連新 Match 判成「規則不同」，這是對的。
- `characterDigest`：收裝備欄（第 3.2 節）。值會變。
- 兩者都不在每一幀的權威 digest 裡（`GameRules`、`MatchInfo` 的 `HashValue` 是空的：`PvpWorld.cpp:110-111`）。

---

## 5. 文件

- `docs/object_fps_pvp/assets.zh-Hant.md`：第 2 節的樹加 `weapons/weapons.json`、`weapons/<w>/weapon.json`、`items/items.json`、`items/<i>/item.json`；第 3 節的「定義」列；開頭的「更新」行。
- `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md:20`（產品自己的資料那一列）加 `weapons/weapons.json`、`weapons/*/weapon.json`、`items/**`。
- 角色資料的格式說明（`character.json` version 3）寫在它現在的地方（實作時查，第 10 節）。
- 統合決策點 E 選 (E1) 時：`mode-config-declaration.zh-Hant.md:181`（「之後 W1 加 `weapons`」→「武器與物品是遊戲內容的安裝清單（統合宣告 S1、S2），模式不列」）、`:265`（W1 那一列改成 I1；W3 那句照 `-weapon-switch-review-3` 的原文），註明出處。
- `README.md`（本目錄）兩份宣告的連結（已改）。
- dev_log：`docs/dev_logs/2026_11_xx_gyo2_inventory_i1.zh-Hant.md`，和該批同一個變更提交。
- 不改：批次表、HANDOFF（主會話寫）、#384 的宣告（#384 卡照統合第 2.3 節改）。

---

## 6. 核心 PvP 結果不變的證明

照門宣告第 9.3 節的比法（#374 第 7.3 節 (a)）：先在**未改動**的程式上讓腳本多印結果，改前改後都有這些行，再逐步比。

- **第 0 步（改任何東西之前，單獨一個 commit）**：`tests/object_fps_pvp/script/CorePvpScript.cpp` 每一步多印（每個玩家一行，依 `Owner::userId` 排序）：
  - `PlayerBody` 全部欄位（`%a` 十六進位浮點）；
  - `PlayerCombat` 的 `hp`、`life`、`lives`、`lifeTick`、`respawnTick`、`lastShotTick`、`shots`；
  - 「拿著的那把」的彈藥與時序：改前＝`PlayerCombat` 的 `ammo`、`nextShotTick`、`reloadEndTick`；改後＝那一件的 `Magazine::rounds`、`WeaponTiming` 的兩欄；
  - `ShotRecord`、`HitRecord`，實體編號換成 `userId`。
- **玩家怎麼拿到槍**：改後，腳本在每個玩家進場前寫 `CarriedAtEntry`：一件 `nailer_v2` 在 `primary`、`rounds = 12`。改前照現在（`PlayerCombat` 自帶）。
- **比對**：主 checkout `build/evidence/gyo2-inventory-i1/ab.py`（從 `gyo2-weapon-model-apply/ab.py` 複製，加這種比法）。上面的行每一步逐位元組相同；coverage 行（`fire`、`reload`、`empty`、`kill`、`respawn`、`landing`、`net-*`，`CorePvpScript.cpp:321-386`、`:534-552`）完全相同。
- **允許不同的**：每一幀的權威 digest（組成變了：彈藥從 `PlayerCombat` 搬到物品實體、多了 `Item`、`ItemIn`、`ActiveItem`）；`--report` 的 protocol hash 與 `DatasetReport` 的列（新 component、`PlayerCombat` 的 Codec）；`rulesDigest`、`characterDigest` 的值。每一種寫進 dev_log，說明為什麼不同。
- **probe**（照 #381 的 `digest_probe/`）：head 印 `LoadGameContent` 的武器表第 1 把 6 欄（`%a`）、base 印 `CombatRules{}` 的同 6 欄，逐位元比。
- **在哪跑**：macOS（本機）；Linux 主機建議跑（上段的資料格式與交換內容），使用者說主機可用時跑，沒跑就寫未跑。Windows 只跑 L1。
- **什麼時候跑**：第 0 步之後（兩邊都有新行）、第 3 步之後、最後。
- 證據放主 checkout `build/evidence/gyo2-inventory-i1/`。

### 6.1 §14.4 判定（改了判定的地方）

| 項目 | 改了什麼 | 依據 |
|---|---|---|
| 核心 PvP 的受入判定 | 從「每一幀權威 digest 逐位元相同」改成「結果逐步相同」（上面的比法） | `-inventory-u3` (a)，使用者已核准這個放寬 |
| `CorePvpScript.cpp:270-273`、`:333`、`:346`、`:352` | 彈藥從 `PlayerCombat.ammo` 改讀那一件的 `Magazine`；`:352` 的上限從 `CombatRules{}` 改讀內容的武器表（A1：程式沒有預設值） | 值相同；第 6 節的逐步對照證明 |
| 用到 `PlayerCombat.ammo` 等三欄的既有測試（`world/WorldTests.cpp`、`DoorTests.cpp`、`InteractionTests.cpp`、`world/WorldTestSupport.hpp` 等，實作時 `git grep` 列全） | 玩家怎麼拿到槍改成寫 `CarriedAtEntry`；斷言照舊、讀的位置換 | 期望值不變 |
| 刪除或合併的測試 | 沒有 | — |

§14.4 的 1～5 寫在 dev_log，檢證者 Opus／high 照實際資料確認（第 8 節）。

---

## 7. 測試、突變

### 7.1 新測試（本機＋L1 三平台；network 照檔案原本的標籤）

- **讀檔**：武器規則表、`weapon.json`、物品定義表、`item.json`、`equipment_slots` 的每一種讀檔錯誤一案；出貨內容讀出的 6 欄等於舊的 `CombatRules` 值（`cooldownSeconds == 1.0 / 6.0` 逐位元）。
- **比對值**：6 欄各改一個、武器張數、物品的 `slots`、裝備欄的格名，各自讓 `rulesDigest`／`characterDigest` 變。
- **入口**：空清單＝空手（`ActiveItem{0}`、按開火沒有 `ShotRecord`）；`primary` 一把＝`ActiveItem{1}`；只有 `secondary` 一把＝`ActiveItem{2}`；第 3.4 節每一種清單錯誤：那一件不生成、留診斷、其他照放；物品實體在玩家之後生成。
- **行為**：兩個臨時 content 資料夾裝不同的 `weapon.json`（彈匣 12 與 3、冷卻、換彈、射程、傷害），開槍、換彈、射程外、傷害照各自的表（照 `world/WorldTestSupport.hpp` 的 `ModeFolder`）；重生補滿每一件、死亡作廢換彈。
- **複製與回滾**（`network` 標籤、只在本機，照現有規則）：對手看得到 `Item`、`ItemIn`、`ActiveItem`，看不到 `Magazine`、`WeaponTiming`；Client 的 `HeldItems` 成員和 Match 相同（不比順序）；兩件物品以相反的順序插入時，`UseWeapons` 仍拿 `ActiveItem.slot` 那一件；Client 預測開槍後被修正時 `Magazine` 回到 Match 的值；`ItemIn` 不回滾。
- **畫面**：`kViewmodelWeapon` 拿掉後第一人稱照武器表讀；空手時不畫槍。

### 7.2 突變（D184：新的、find 在改動範圍、殺它的測試被改）

- **新增**（約 15 個）：武器表與物品表的版本檢查、零把、同一路徑兩次、`weapon` 不在表裡；整數 milli-points 檢查；`magazine_capacity` 的下限；`UseWeapons` 讀程式的值或第一件而不是 `ActiveItem` 那一件；`JudgeShots` 的射程與傷害不讀那一件；重生不補滿；`rulesDigest` 不收武器表或物品表；`CharacterDigest` 不收裝備欄；入口的格名對照拿掉、兩件同一格不檢查；`ActiveItem` 的初值改成固定 1；私人複製拿掉。
- **find 會變的既有條目**：實作後 `git grep` 每一條 find，零命中的改寫（已知：`pvp-cooldown-ignored`、`pvp-head-multiplier-ignored`；`PlayerCombat` 的 Codec 相關）。
- 只跑上面這些與殺它們的測試被改到的；完整重跑不在這一批。

---

## 8. 批次

```text
v8-arch-gyo2-inventory-i1（一個 PR：#390，開向 gyo2）
├─ 第 0 步｜Opus/medium｜下段｜CorePvpScript 多印結果（未改動的程式），ab.py 的比法，跑一次 base
├─ 第 1 步｜Opus/high  ｜上段｜W1：武器規則表、weapon.json、WeaponRules、CombatRules 拆欄、ShotDamage、rulesDigest、catalog
├─ 第 2 步｜Opus/high  ｜上段｜物品定義表、裝備欄、Item／Magazine／WeaponTiming／ItemIn／ActiveItem、CarriedAtEntry 入口、
│                              五處讀值、PlayerCombat 拆欄與 Codec、登記（權威、複製、回滾）
├─ 第 3 步｜Opus/high  ｜上段｜Client：C3 的第一人稱與第三人稱、HUD
├─ 第 4 步｜Opus/medium｜下段｜A/B＋probe（macOS；Linux 看主機）、相關突變、文件、dev_log、§14.4 的 1～5
└─ 第 5 步｜Opus/high＋Fable/high｜審查：設計審查（Opus/high）、純粹的 Code Review（Fable/high，只給 git 範圍）、處置、dispatch 三平台 L1
```

| 步 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 |
|---|---|---|---|---|
| 0 | 下段（測試的輸出，不改判定） | Opus／medium | — | Opus／high（第 4 步一起） |
| 1～3 | **上段**：資料格式（四種新檔、角色資料 version 3）、交換內容（`PlayerCombat` 的 Codec、新 component）、核心 PvP 的 digest 組成、公開介面（入口） | Opus／high（本卡） | Opus／high（設計審查）；純粹的 Code Review Fable／high | Opus／high |
| 4 | 下段（執行與紀錄）；檢驗上段的成果，不用小模型 | Opus／medium | — | Opus／high（§14.4 的 1～5） |
| 5 | 審查與處置 | 處置 Opus／high | 同第 1～3 步 | Opus／high |

- 除純粹的 Code Review 的 Fable，模型都不超過主會話（Opus）。Fable 不能用時用 Opus，報告寫明。
- **前置**：#387 與 net 批合進 `gyo2`。實作前 `git merge origin/gyo2`（不 rebase）。
- **時間**：第 0 步 1 小時；第 1 步 3 小時；第 2 步 8 小時；第 3 步 3 小時；第 4 步 3 小時；第 5 步 3 小時。超過 1.5 倍就停下回報。
- **停下回報的條件**：
  1. 第 6 節的結果行、coverage 有任何一行不同；probe 的 6 欄有任何一欄不同。
  2. 第 6.1 節以外，有既有測試的期望值非改不可。
  3. 要動 Kernel、Engine、`PlayerInput` 才做得下去；或 net 批的機制不夠 `ItemIn` 用。
  4. 實作時發現統合宣告的形狀（S1～S7）要改（先改統合宣告、交使用者）。
  5. 統合決策點的答案改變這一份的範圍（例：B 選 (B3) 把存檔的交接併進 I1）。

---

## 9. 要使用者決定的點

這一份自己的決定點只有一個；其他的在統合宣告第 5 節（A～E），這一份照它們的推薦寫；A 已定為 (A1)（`-inventory-i1-a`）、B 已定為 (B1)（`-inventory-i1-b`）、C 已定（`-inventory-settlement`），D、E 待定。

| # | 問題 | 選項 | 推薦 | 證據 |
|---|---|---|---|---|
| **F** | F1 推翻之後，6 個欄位的切法（第 2.1 節）還算不算數 | **(F1') 照用**：切法只看「換槍會不會換」，和「W1 單獨一批」的排法無關 (F2') 重看 | **(F1')**。機制：被推翻的前提是「W1 是純搬家、不改行為」；欄位怎麼分不靠那個前提 | #384 第 3.1 節；`-weapon-data-merge-into-i1` |

卡片自己判、不交決定的（使用者可推翻）：

- 重生時物品留在身上、彈匣補滿、時序歸零（核心 PvP 現在的行為）；死亡掉落是 I2 的模式規則。
- 清單錯誤時「那一件不生成、留診斷、其他照放」，不整份拒收。
- 空手時第一人稱、第三人稱都不畫槍。
- `CarriedItem` 只有 `rounds` 一個實例欄位；`Stack` 之類由商人批加。
- 原 W1 的自判照舊：`rulesDigest` 的值變、不保留舊的位元組順序；新 catalog id 另取；傷害寫點數；`rules` 包一層；`CombatRules` 不改名；`ShotDamage` 的參數名不改。

---

## 10. 沒查到、未確認的

- net 批 #393 的 Q-A、Q-C 還沒定：第 3.3 節照「依 #393 的決定」寫，兩種答案下 I1 的讀法（只看 `slot`、容許沒有 `ItemIn`）都成立；Q-A 若選「Client 自己判斷」，Client 端的可見性寫法照 #393 改，不動 I1 的形狀。
- 私人複製的介面（`privateComponent`、`ShowPrivate`）的行號照 #382 的引用，合併後的現行行號實作時再查。
- 角色資料 `character.json` 的格式說明在哪份文件：未查，實作時 `git grep '"body"'` 找。
- 有沒有別處造 content 資料夾而少了新檔（證據腳本寫的合成內容）：repo 內只有出貨內容與 `ModeFolder`；主 checkout `build/evidence/` 下的腳本未逐一查，實作時 `grep 'arenas.json'` 一次。
- Unreal Lyra 的武器定義與 `WeaponInstance`：本機沒有源碼，未確認。
- 第 2 個玩家起的實體編號位移，是不是只影響 `ShotRecord`／`HitRecord` 的值：其他存玩家編號的地方（`PeerControls`、`Owner` 以外）實作時 `git grep EntityId` 查一次。
