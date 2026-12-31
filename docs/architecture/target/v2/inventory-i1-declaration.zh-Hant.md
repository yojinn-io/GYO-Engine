<!-- batch: old-architecture-target-v2 -->
# I1 武器實體掛在玩家的裝備欄：事前宣告（`v8-arch-gyo2-inventory-i1`）

任務卡（原 W1 卡）2026-11-29；修訂 1（同日）反映 net 批 #393（head `5463c8c3`）的四條契約（第 3.3、3.5 節；Q-A、Q-C 依 #393 的決定）；修訂 2（2026-11-30）統合宣告的 A 已定為 (A1)（HANDOFF `v8-arch-gyo2-inventory-i1-a`）；修訂 3（同日）B 已定為 (B1)（`-inventory-i1-b`，第 1 節第 6 點）；修訂 4（同日）C 已定（`-inventory-settlement`：結算屬於遊戲層、寫不寫回由地圖或模式定；I1 不碰）；修訂 5（同日）D 已定為 (D2)（`-inventory-i1-d`）：子彈在 I1 就是物品實體、換彈從身上扣（第 2.3、3.1～3.5、4、6、7、8 節）；修訂 6（同日）E 已定為 (E1)（`-inventory-i1-e`，第 5 節寫出 `:181`、`:265` 的新句子）；修訂 7（同日）F 已定為「重看」（`-inventory-i1-f`）：數值分給武器、角色、模式，只放基礎值，讀的地方經「取最終值」的函式（第 2.1、2.4、2.5、3.2、3.5、4、6、7、8、9 節）；G（`respawnSeconds`）、H（`CombatRules` 拆不拆）是新的核准項，在統合宣告第 5 節，這一份照它們的推薦（G1、H1）寫。修訂 8（同日）：使用者核准本份與統合宣告（HANDOFF `v8-arch-gyo2-inventory-i1-approved`；使用者在主會話的原話「#390 照推薦，核准」，head `9481047b`）；G 定為 (G1)、H 定為 (H1)、`mode-config-declaration.zh-Hant.md:267` 定為 A（併進本批，第 5 節）；第 9 節卡片自判的各項一起核准。**開工條件**：net 批 #393 合併進 `gyo2` 之後（主會話通知）。修訂 9（同日）：#393 的 Q-A、Q-C 已定（#393 已核准，HANDOFF `v8-arch-gyo2-net-relationship-approved`：Q-A 選 A、Q-A1 選 (i)、Q-A2 選 (a″)；Q-C 選 A，`-net-relationship-qc`），第 3.3、7.1、10 節照它寫：`ItemIn` 登記成跟隨持有者、目標不在時扣下整個物品實體。修訂 10（同日）：揮拳批 #397 定了 A4（HANDOFF `v8-arch-gyo2-unarmed-punch-a4-holster`：拳頭是武器圖鑑裡的一把預設武器、不是物品），使用者選 J1（`-unarmed-punch-g-j`，原話「weapon.json 拆兩層的改動誰來做：照建議」）：I1 一開始就把 `weapon.json` 做成兩層——`rules` 必填傷害、最大傷害、射程、冷卻、`body_action`，選填的 `rules.magazine` 放容量、換彈、口徑；`world` 改選填（第 0、1、2.1、2.3、2.5、3.1、3.3～3.6、4、6、6.2、7、8、9、10 節）。I1 只出貨 Nailer，Nailer 有 `magazine`，行為與 A/B 不變；拳頭本身、`default_weapon`、`ActiveItem{0}`＝預設武器是揮拳批的。這是改已核准的宣告；使用者已確認修訂 10（HANDOFF `v8-arch-gyo2-inventory-i1-two-layer-confirmed`；使用者在 side chat 的原話「OK沒問題。」，head `bcab3b9c`，主會話轉告）：兩層形狀、第 6.2 節的兩處放寬與兩處收緊、第 9 節修訂 10 的卡片自判、突變約 33 個與時間多 1.5 小時一起確認。修訂 11（同日，實作中）：實作時發現兩處和宣告對不上，問主會話，使用者兩題都選 A（使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-inventory-i1-impl-q1-q2`）：Q1 權威模組的 `Component<T>` 認得關係來源、`ItemIn` 進權威 digest（第 1、3.3、6.1、7 節）；Q2 `WeaponTiming` 改公開（第 3.3、7.1 節）。這份是 I1 的事前宣告，交使用者核准；核准前不寫實作程式。作者 Opus 5.5／high。

**來歷**：原本是 W1 的宣告（`v8-arch-gyo2-weapon-data`，檔名 `weapon-data-declaration.zh-Hant.md`，head `cd3bdf22`、`fee16c81`）。使用者審過以後把 W1 併進 I1、當第一步（`v8-arch-gyo2-weapon-data-merge-into-i1`，推翻 F1），A、B、C 三點定為 A1、B（武器圖鑑、不用過渡期寫法、只有訓練圖擺武器）、C3（`-weapon-data-a`／`-b`／`-c`）。W1 的內容沿用在第 2 節。

**和統合宣告的關係**：共用的形狀（S1～S10）、各系統的邊界與先後在 [inventory-integration-declaration.zh-Hant.md](inventory-integration-declaration.zh-Hant.md)。這一份只寫 I1 自己怎麼做 S1～S6 與 S7 的 Match 端入口；和統合宣告不一致時以統合宣告為準，要改形狀先改那一份。

出處：統合宣告第 0.2 節的前提表（不重抄）；HANDOFF `-inventory-u3`（核心 PvP 的射釘槍變成實體、比結果）、`-inventory-u4`（回滾範圍）；#387（head `a909f6ba`）的 `Relationship.hpp`、`Registry.hpp`；#382 第 3.1、3.3、4.1、4.2、7.2、12.4 節；門宣告 `interact-door-declaration.zh-Hant.md` 第 9.3 節（比結果的做法）。

---

## 0. 結論先講

**前提：這是作者能處理的**（遊戲層的資料、component、System；Engine 不改，Kernel 只用 #387 的入口）。

1. **第 1 步（原 W1）**：武器規則表 `weapons/weapons.json` 與 `weapons/nailer_v2/weapon.json`（`rules` 兩層：每一把都有的 4 個數值＋`body_action`，選填的 `magazine`：容量、換彈、口徑；`viewmodel`＋選填的 `world`）；`sim::WeaponRules`；程式不留武器的預設數值。生命上限與部位倍率搬進角色資料（F）；`respawnSeconds` 搬進模式規則表 `death`（G1）；`CombatRules` 拆掉（H1）。開槍、換彈、傷害、生命上限一律經 `FinalWeaponRules`／`FinalCharacterStats` 讀（統合 S10），現在原樣回傳基礎值。
2. **物品與裝備**：物品定義表 `items/items.json` 與 `items/nailer_v2/item.json`、`items/nail_ammo/item.json`（子彈，D2）；角色資料加裝備欄（`primary`、`secondary`、口袋 `pocket_1`～`pocket_4`）；物品實體（`Item`、`Magazine`、`WeaponTiming`、`Stack`）、`ItemIn{holder, slot}`（遊戲宣告的關係）、`ActiveItem{slot}`。`PlayerCombat` 拿掉 `ammo`、`nextShotTick`、`reloadEndTick`。
3. **進場的「身上」**：Match 端（單機也一樣）照一份清單生成物品實體、掛進裝備欄。I1 沒有人填這份清單（存檔批填）；測試與 A/B 直接給它。
4. **讀的地方**：`UseWeapons`、`JudgeShots`、死亡、重生、換彈動畫、HUD、第一人稱、第三人稱，全部改讀 `ActiveItem` 指的那一件。換彈從口袋裡同口徑的子彈扣（備彈不再無限）。
5. **證明**：核心 PvP 每個玩家用入口拿一把 Nailer 與夠用的子彈的場次，結果（位置、命中、血量、彈匣與時序）逐步相同；另比子彈守恆（彈匣裝進的＝口袋扣掉的）；權威 digest 的組成會變（`-inventory-u3` 已核准這個放寬）。
6. I1 合併後，出貨的遊戲裡沒有人拿得到槍，直到撿起批（I2）與存檔批合併（統合宣告決策點 B，已定 B1：I1 → I2 → 存檔批接著合；「接著合、中間不插別批」2026-12-01 已解除，I1 合併後換槍 #384 可以先合，使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-i1-b-lifted`）。I1 合併到存檔批合併之間核心 PvP 不能實際遊玩，這是已知、使用者接受的空窗期（統合宣告第 2.1 節末）；I1 的測試與 A/B 直接給 S7 的清單，不受影響。

---

## 1. 範圍

| 做 | 不做（誰做） |
|---|---|
| 統合 S1 武器規則表、S2 物品定義表、S3 物品實體、S4 `ItemIn`、S5 裝備欄、S6 `ActiveItem`；S7 的 Match 端入口 | S7 的 Client 端、wire、回覆、這局結果的寫回（存檔批）；結算的內容與畫面、這局怎樣算結束（遊戲與地圖）；Gateway D7 的存檔服務（存檔批拿掉） |
| C3：Client 從 `weapon.json` 找第一人稱與第三人稱定義檔，畫 `ActiveItem` 那一件 | 多把同時的切換顯示、收槍拔槍片段、第三人稱 `sockets`／`grip`（#384） |
| `rulesDigest` 收武器表與物品表；`CharacterDigest` 收裝備欄 | `OnGround`、撿起、訓練圖的那一把（I2） |
| 物品實體與 `ActiveItem` 的登記（權威、複製、回滾） | 作者關係的複製機制（net 批；I1 只登記 `ItemIn` 要被複製） |
| 權威模組的 `Component<T>` 認得關係來源（Q1 A，第 3.3 節）；權威頁 DI-A 11 補一句、第 4 節限界改寫 | — |
| `mode-config-declaration.zh-Hant.md:181`、`:265` 的改寫（統合決策點 E 已定 E1；新句子見第 5 節） | 商人（商人批） |
| 子彈物品 `nail_ammo`、`Stack`、口袋、換彈從身上扣、扣到 0 由 Match 刪（統合決策點 D 已定 D2） | 訓練圖擺子彈、撿起與併疊、口袋滿了的處理（I2） |
| 核心 PvP 結果的 A/B | `PlayerInput` 與它的 codec（版本 3）、`select`、AK（#384） |
| `weapon.json` 的兩層形狀與讀檔規則（J1）：`rules.magazine` 選填、沒有＝不用彈藥不能換彈；`world` 選填；`body_action` 必填、I1 只認 `shoot`；沒有 `magazine` 的**武器物品**照這條規則開槍（第 3.5 節） | 拳頭 `weapons/fists/weapon.json`、角色資料的 `default_weapon`、`ActiveItem{0}`＝用預設武器、`body_action` 的 `punch` 與 hitbox 姿勢、第一人稱片段集的 `Reload` 改選填、收槍（揮拳 #397） |
| 統合 S10：角色資料的 `health`、模式規則表 `death`（G1）、`FinalWeaponRules`／`FinalCharacterStats`、拆掉 `CombatRules`（H1） | 修正值的 component 與疊加（修正值批，另排）；**背包完成後重新設計數值分布**：哪些值屬於武器、角色、裝備、模式，修正值怎麼疊加（`v8-arch-gyo2-stat-layout-redesign-after-inventory`，批次表排在 I4 之後） |

**不碰**：Kernel（`engine/ecs/kernel/`，#387 的範圍）；Engine 的其他 Module；素材檔（FBX、PNG）；部位的種類與部位血池（G6）；`MovementRules`、`DamageRules`、`InteractionRules`、`AnimationRules`（這次只動 `CombatRules`，`-inventory-i1-f` 的範圍）；`presentation.json` 的 `weapon`（第三人稱的擺放，#384 H1 才改）。

---

## 2. 第 1 步：武器規則表（原 W1）

### 2.1 欄位分類

判準：**換一把槍，這個值會不會跟著換？** 會 → 武器規則表。

| 欄位（現在 `sim/CombatRules.hpp:20-32`） | 去哪 | 依據 |
|---|---|---|
| `shotDamage`、`maximumShotDamage`、`shotRange`、`cooldownSeconds` | `weapon.json` 的 `rules` | 每把槍不同（#384 J 表：AK 與 Nailer 不同） |
| `magazineCapacity`、`reloadSeconds` | `weapon.json` 的 `rules.magazine`（修訂 10，J1） | 每把槍不同；只有用彈匣的武器有（拳頭沒有，A4） |
| `headPermille`、`bodyPermille`、`legPermille` | 角色資料 `character.json` 的 `health.part_permille`（第 3.2 節） | 跟著角色走、每個玩家可能因裝備而不同（F，`-inventory-i1-f`）；傷害讀**被打的人**的 |
| `maximumHp` | 角色資料的 `health.maximum_hp` | 跟著角色走（F） |
| `respawnSeconds` | 模式規則表 `death` 的 `after_death.respawn.seconds`（G1，第 2.6 節） | 死亡後怎麼處理是模式的規則（統合決策點 G 的推薦） |
| （新）`caliber` | `weapon.json` 的 `rules.magazine` | 吃哪一種彈，每把槍不同（D2）；不是從 `CombatRules` 搬來的，不影響第 9 節 F 問的 6 欄切法；沒有彈匣就沒有口徑 |
| （新）`body_action` | `weapon.json` 的 `rules` | 開槍時第三人稱上半身播哪一組（J1）；會改 Match 算 hitbox 的姿勢，所以是規則、進 `rulesDigest`；I1 只有 `shoot` |

武器 6 欄的切法（「換槍會不會換」）照原樣，6 欄裡和彈匣有關的兩欄再分到 `rules.magazine`（第二個判準：**沒有彈匣的武器有沒有這個值？** 沒有 → `magazine`）；其他四欄原稿寫「留在 `CombatRules`」，使用者在 F 重看後改成跟著角色走，`respawnSeconds` 與 `CombatRules` 本身是核准項 G、H（第 9 節）。

所有欄位都是**基礎值**。讀的地方不直接讀表，經第 2.5 節的函式拿最終值（基礎值＋修正值；修正值另排一批，現在原樣回傳）。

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
    "cooldown_seconds": 0.16666666666666666,
    "body_action": "shoot",
    "magazine": { "capacity": 12, "reload_seconds": 1.5, "caliber": "nail" }
  },
  "viewmodel": "viewmodel/nailer_v2_viewmodel.json",
  "world": "world/character.json"
}
```

- **`rules`**：傷害寫點數，讀進來 ×1000 成 milli-points、必須是整數 milli-points（照 `damage_rules.json` 的 `points_per_metre`，`src/sim/DamageRules.cpp:30-36`）。`cooldown_seconds` 寫 `1.0 / 6.0` 的最短往返十進位；Json 模組用 fast_float 解析（`engine/modules/json/src/adapters/fast_float/DecimalToDouble.cpp:14`，正確捨入），讀到的 double 和 `1.0 / 6.0` 逐位元相同。程式不留預設（A1）。
- **兩層**（修訂 10，J1）：`rules` 這一層是**每一把武器都有的**——`shot_damage`、`maximum_shot_damage`、`shot_range`、`cooldown_seconds`、`body_action`，全部必填。`rules.magazine` **選填**：有＝這把用彈匣，裡面的 `capacity`、`reload_seconds`、`caliber` 三個都必填；沒有＝這把不用彈藥、不能換彈。不把三個欄各自改成選填：「有彈匣」是一件事，三個欄要一起有或一起沒有。沒有 `magazine` 不是「用預設的彈匣」：程式裡沒有彈匣的預設值（A1 照舊）。
- **`body_action`**：開槍時第三人稱上半身播哪一組，Match 算 hitbox 的姿勢看它（`AnimationInputOf`，`PvpWorld.cpp:1380`）。I1 只認 `shoot`（現在的 `Pistol_Shoot`，姿勢和現在相同，I1 不加讀它的分支）；其他值是讀檔錯誤，揮拳批加 `punch` 與照它選片段。放在 `rules`、進 `rulesDigest`，不放 Client 才讀的 `world` 檔。
- 讀檔錯誤：不是 version 1、`rules` 這一層少欄位或型別不對、傷害不是 0 以上的整數 milli-points、`shot_range`／`cooldown_seconds` 不是有限正數、`body_action` 不是 `shoot`；`magazine` 不是物件、三欄缺一或型別不對、`reload_seconds` 不是有限正數、`capacity` 不是 1 以上的整數、`caliber` 不是 1～32 字元的字串。#384 在 `rules` 這一層（不在 `magazine` 裡）加 `hide_seconds`、`draw_seconds`、`automatic`。
- **`viewmodel`、`world`**（C3）：第一人稱、第三人稱定義檔，路徑相對武器資料夾（`assets/object_fps_pvp/weapons/nailer_v2/viewmodel/nailer_v2_viewmodel.json`、`.../world/character.json`，`origin/gyo2` 上都有）。`viewmodel` 必填；`world` **選填**（修訂 10）：沒有＝第三人稱手上不畫東西（拳頭）；Nailer 有；路徑規則同上；Match 只檢查路徑的形，**Client** 讀到 Presentation 時才讀檔（Match 不讀畫面的檔，現在也是）。
- 兩個視角檔**不進 `rulesDigest`**：它們是畫面，不是判定；現在第一人稱的內容也不在任何比對值裡（`ContentHash.cpp` 只有規則與角色，`:162`）。
- 型別（`sim/WeaponRules.hpp/.cpp`，照 `MovementRules` 的檔案切法；`operator==`，沒有初值以外的預設）：

  ```cpp
  enum class BodyAction : std::uint8_t { Shoot };  // the punch batch adds Punch
  struct MagazineRules final {
      std::uint32_t capacity = 0;
      double reloadSeconds = 0.0;
      std::string caliber;
  };
  struct WeaponRules final {
      std::uint32_t shotDamage = 0;         // milli-points
      std::uint32_t maximumShotDamage = 0;  // milli-points
      double shotRange = 0.0;
      double cooldownSeconds = 0.0;
      BodyAction bodyAction = BodyAction::Shoot;
      std::optional<MagazineRules> magazine;  // empty: uses no ammunition, cannot reload
  };
  ```

  `world::WeaponDefinition{WeaponRules rules; std::string viewmodel; std::optional<std::string> world;}`（Match 與 Client 共用的讀法）。

### 2.4 `ShotDamage`

`ShotDamage(const WeaponRules& weapon, const CharacterStats& target, HitPart, targetHp)`：`shotDamage`、`maximumShotDamage` 讀開槍那一把的最終值，部位倍率讀**被打的人**的最終值（`JudgeShots` 從 `FinalWeaponRules`、`FinalCharacterStats` 拿）。參數改了，突變 `pvp-head-multiplier-ignored` 的 find 要改寫（第 7.2 節）。

### 2.5 取最終值（統合 S10；F 選 A）

```cpp
// sim/CharacterStats.hpp: a character's base values (character.json "health").
struct CharacterStats final {
    std::uint32_t maximumHp = 0;      // milli-points
    std::uint32_t headPermille = 0;
    std::uint32_t bodyPermille = 0;
    std::uint32_t legPermille = 0;
    friend bool operator==(const CharacterStats&, const CharacterStats&) = default;
};

// world/FinalStats.hpp: the values the rules act with -- the base values and, later, their modifiers.
[[nodiscard]] sim::WeaponRules FinalWeaponRules(const StatView& world, K::EntityId weapon, K::EntityId holder);
[[nodiscard]] sim::CharacterStats FinalCharacterStats(const StatView& world, K::EntityId character);
```

- **參數是實體**（武器那一件、持有者、角色），不是表的某一列：之後的修正值（裝備、配件上的 component）由這兩個函式自己去找，呼叫的地方不用改。`StatView` 是這兩個函式要讀的東西（`GameRules` 與 `Item` 等 Query）綁在一起的小結構，I1 只放基礎值要用的；修正值批再加它要讀的 Query。
- **I1 的內容**：`FinalWeaponRules` 回傳那一件的 `Item` → 物品定義 → `weapon` 的 `WeaponRules`；`FinalCharacterStats` 回傳角色資料的 `health`。沒有修正值，原樣回傳。這是最終的形，不是過渡期寫法（`-inventory-i1-f`）。
- **參數形狀不變**（J1）：兩層只改 `WeaponRules` 的內容，`FinalWeaponRules(world, weapon, holder)` 照舊；揮拳批讓 `weapon == 0` 時回傳持有者角色的預設武器，也不改參數。
- **誰用**：`UseWeapons`（彈匣、冷卻、換彈）、`JudgeShots`（射程、傷害、被打的人的部位倍率）、`FreshCombat`／重生（生命上限）、HUD（彈匣上限、生命上限）。不直接讀 `GameRules` 的表；這條由設計審查看，不加守衛（AGENTS §3）。
- **最終值不存**：不放成 component、不進 hash；要用的時候算。之後的修正值是 component，進 per-component 的 `HashValue`（`-authority-hash-not-fixed-needs`）。
- `caliber` 也經 `FinalWeaponRules` 讀（它在 `WeaponRules::magazine` 裡）；修正值會不會改口徑，由修正值批與數值分布重新設計定。

### 2.6 死亡後的處理：模式規則表 `death`（統合決策點 G 的推薦 G1）

```json
{ "version": 1, "after_death": { "respawn": { "seconds": 3 } } }
```

- 檔案 `rules/death_rules.json`；`modes/core_pvp.json`、`modes/sandbox.json` 的 `rules` 加 `"death": "rules/death_rules.json"`。`death` 是必填的種類：少了是讀取失敗。
- `after_death` 只能有一個鍵；I1 只認 `respawn`（`seconds` 是有限正數）。「進結算」由帶來這局結束的那一批加（它要用遊戲層的結算，`-inventory-settlement`）；現在寫別的鍵是讀取失敗。
- `sim::DeathRules{ double respawnSeconds; }`（`ParseDeathRules`，照 `ParseDamageRules` 的寫法，`sim/DamageRules.hpp`）；`Die`（`PvpWorld.cpp:408`）讀它。
- G 選 G2 時這一節不做，`respawnSeconds` 留在程式裡（H 也只能選 H2）。

---

## 3. 物品與裝備

### 3.1 物品定義表 `items/items.json` 與 `items/<i>/item.json`（version 1，新；統合 S2）

```json
{ "version": 1, "items": ["nailer_v2/item.json", "nail_ammo/item.json"] }
```
```json
{ "version": 1, "id": "nailer_v2", "slots": ["primary"], "weapon": "nailer_v2/weapon.json" }
```
```json
{ "version": 1, "id": "nail_ammo", "slots": ["pocket"], "stack": 60, "ammo": { "caliber": "nail" } }
```

- `id`：1～64 字元、表內唯一；存檔與 S7 用它（跨版本穩定）。wire 上的 `Item` 用表的索引（統合第 5 節卡片自判）。
- `slots`：這件能放進哪幾種格（S5 的格的**種類**）；空陣列是錯誤（I1 的物品都放在裝備欄的格裡：武器在武器格、子彈在口袋）。
- `weapon`：武器規則表裡的一把（路徑相對 `weapons/`，必須在 `weapons/weapons.json` 裡）。選填；`nailer_v2` 有、`nail_ammo` 沒有。指到沒有 `magazine` 的武器可以（之後的刀：沒有彈匣的武器物品）。
- `stack`（D2）：一疊最多幾個，1 以上的整數；選填，有＝可堆疊（實體帶 `Stack`）。`60`：商人給的 120 發＝兩疊。
- `ammo`（D2）：`{ "caliber": 字串 }`，這是哪一種彈；選填。有 `ammo` 的必須有 `stack`；同時有 `weapon` 與 `stack` 是讀檔錯誤（武器不堆疊）。`caliber` 沒有任何武器用到，不是錯誤（之後可以先放子彈再放槍）。
- catalog 加 `object_fps_pvp.items`、`object_fps_pvp.item.nailer_v2`、`object_fps_pvp.item.nail_ammo`。

### 3.2 裝備欄（統合 S5）

`characters/player/character.json` version 2 → 3，加必填的 `equipment_slots` 與 `health`（F）：

```json
"equipment_slots": [
  { "name": "primary",   "kind": "primary" },
  { "name": "secondary", "kind": "secondary" },
  { "name": "pocket_1",  "kind": "pocket" },
  { "name": "pocket_2",  "kind": "pocket" },
  { "name": "pocket_3",  "kind": "pocket" },
  { "name": "pocket_4",  "kind": "pocket" }
],
"health": { "maximum_hp": 100, "part_permille": { "head": 2000, "body": 1000, "leg": 750 } }
```

- `name` 1～32 字元、唯一（S7 與存檔用它）；`kind` 1～32 字元（物品定義的 `slots` 對它）。可以是空陣列（沒有裝備欄的角色）。`ItemIn.slot`＝這個清單的第幾個（1 起算；0 不用，`ActiveItem{0}`＝空手）。
- 武器兩格是 `-weapon-switch-l`（L2）定的「所有模式都是主、副兩把」；口袋 4 格照塔科夫（統合第 5 節卡片自判）。都放在角色資料、不放程式（`-authority-hash-not-fixed-needs`）。
- （2026-12-22：`character.json` 版本 7 起 `part_permille` 改成部位清單 `parts`，見部位傷害資料化的宣告（冷庫：`tools/cold_lookup.py v8-product-pvp-limb-damage-data`）第 2.1 節；以下是當時的宣告。）
- **`health`**（F）：角色的基礎數值。`maximum_hp` 寫點數、讀成 milli-points（必須是 1 以上的整數 milli-points，照武器的傷害）；`part_permille` 的 `head`、`body`、`leg` 都必填、0 以上的整數（部位名照 `sim::HitPart`；G6 把部位資料化時再改成表）。讀成 `sim::CharacterStats`（第 2.5 節）；值＝現在的 `CombatRules` 預設。
- 一格放一件；一疊子彈算一件（flecs 的 `Amount` 也是一疊佔一格，`inventory_system/src/main.cpp:255-256`）。
- `CharacterDigest`（`ContentHash.cpp:162`）收格的清單（格數＋每格的 `name`、`kind`）與 `health` 的四個值：兩端格子不同時 `MatchInfo::characterDigest` 擋下。
- 物品定義的 `slots` 裡有沒有任何格是這個種類：讀檔錯誤（`LoadGameContent` 讀完兩邊時對照）。

### 3.3 component（統合 S3、S4、S6）

| component | 在哪 | 內容 | 權威（Mark） | 複製 | 回滾 |
|---|---|---|---|---|---|
| `Item` | 每件物品 | `definition`：物品定義表的索引 | 是 | 公開 | 不（只在 Match 改，`-inventory-u4`） |
| `Magazine` | **有彈匣的**武器物品（`rules.magazine` 有） | `rounds` | 是 | **私人**（holder 的擁有者） | 是 |
| `WeaponTiming` | 武器物品（有沒有彈匣都有） | `nextShotTick`、`reloadEndTick`（從 `PlayerCombat` 搬來；沒有彈匣的武器 `reloadEndTick` 一直是 0） | 是 | **公開**（已定 Q2 A，見下） | 是 |
| `Stack` | 可堆疊的物品（子彈） | `count`（1～`stack`；Match 刪掉之前，預測裡可以是 0） | 是 | 私人（holder 的擁有者） | 是（換彈每 tick 會扣它，`-inventory-u4` (a)） |
| `ItemIn` | 每件在 holder 裡的物品 | `holder`、`slot`；`kRelationship{.source = "ItemIn", .target = "HeldItems"}`（`Detach`、`Many`） | 是（`authority.Component<ItemIn>`，已定 Q1 A，見下） | 公開、**跟隨持有者**、持有者不在時扣下整個物品（Q-A、Q-A2）；Codec 由遊戲寫（I1），複製的機制是 net 批 #393 的 | 不 |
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
- **兩端的 `HeldItems` 順序不保證相同**（#393 Q-C 選 A，`-net-relationship-qc`）：遊戲裡所有「哪一件在哪一格」「第 1 個有武器的格」都照 `ItemIn.slot` 與裝備欄的格序，不照 `HeldItems` 的順序；`HeldItems` 只用來找「這個 holder 有哪幾件」。所以不 Mark `HeldItems`（它的雜湊帶順序，`Relationship.hpp` 的 `HashValue` 先寫數量再逐件寫）。
- **`ItemIn` 的可見性**（#393 已核准，HANDOFF `v8-arch-gyo2-net-relationship-approved`：Q-A 選 A、Q-A1 選 (i)、Q-A2 選 (a″)；Q-C 選 A，`-net-relationship-qc`）：登記寫成 `net.Replicate<ItemIn>("ItemIn", ItemInCodec(), {.visibility = FollowTarget, .whenTargetAbsent = WithholdEntity})`（選項名照 #393 實作定的名字；#393 宣告第 6.2 節的暫名）。
  - **跟隨持有者**（Q-A 選 A，照「物品的可見性跟著持有者」）：物品的有效可見性＝持有者的。I1 的持有者都是玩家，玩家的可見性照 `ShowPlayers`（`PvpWorld.cpp:760`：開打前每個 Peer 只看得到自己的玩家與 `Placed`，開打後全部）；所以開打前別人的物品跟著別人一起不送，自己的物品跟著自己送。`ShowPlayers` 不用為物品加任何一行。
  - **跟隨優先**（Q-A1 (i)）：遊戲的規則和跟隨衝突時，跟隨贏；I1 的規則本來就沒有單獨列物品，不會衝突。
  - **扣下整個物品**（Q-A2 (a″) 在 `ItemIn` 上選預設 `WithholdEntity`）：持有者不在那個 Client 時，物品整個不送、已送過的刪掉，持有者回來時一起生成。不選「只扣那一格」：那樣 Client 會出現「別人的槍沒有 `ItemIn`、看起來躺在地上」，伺服器從來沒有這種狀態（#393 宣告第 6.4 節）。
  - 所以 Client 上**不會**有「物品在、`ItemIn` 不在」的持有物；I1 的讀法照舊容許沒有 `ItemIn` 的物品（不畫、不算在任何人身上），那是 I2 起地上的物品。
  - 私人元件（`Magazine`、`Stack`）不跟隨，照下面的 `ShowPrivate`。
  - 這是照已定決定的細節，不另交核准（主會話 2026-11-30）。
- **彈藥數放在哪裡**（D2）：彈匣裡的在武器的 `Magazine::rounds`，備彈在每一疊的 `Stack::count`。沒有「玩家的總備彈」這種彙總 component；要總數時走 `HeldItems` 加起來（HUD）。每一幀的權威 digest 多了 `Stack` 的 `HashValue`（`count`），疊數、口袋幾格都不寫死（`-authority-hash-not-fixed-needs`）。
- **扣到 0 的那一疊**：Match 端（`end != WorldEnd::Client`，`PvpWorld.cpp:1225` 的同一種條件；單機也是）的 System `RemoveEmptyStacks` 排在 `UseWeapons` 之後，同一步刪掉那個實體（`ItemIn` 跟著不見，`HeldItems` 由 Kernel 更新）；Client 預測裡不刪，`Stack{0}` 留到收到 Match 的刪除（#382 第 4.2 節末段）。
- **`WeaponTiming` 公開**（已定 Q2 A，使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-inventory-i1-impl-q1-q2`）：Match 算 hitbox 姿勢時讀 `reloadEndTick`（`AnimationInputOf`，`JudgeShots`、`AnimatePlayers`），Client 畫對手的第三人稱也讀它（`PoseCharacters`）；私人的話對手的換彈動作畫不出來，畫面和判定用的姿勢不一致。「何時換彈、何時能再開槍」這兩個時刻在 I1 之前就在公開的 `PlayerCombat` 裡，不是新增的洩漏。對手看不到的是彈匣與備彈數（`Magazine`、`Stack`）。比過的：B 照原稿私人、接受換彈時畫面與 hitbox 不一致。
- **`ItemIn` 進權威 digest**（已定 Q1 A，使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-inventory-i1-impl-q1-q2`）：原稿寫「權威 Mark `ItemIn`」，但權威模組的 `AuthorityEntry::Component<T>` 內部呼叫 `Registrar::Component<T>`，Kernel 對關係來源在編譯期拒絕（`Registry.hpp:214`，要用 `Relationship<R>()` 一起登記），`Mark<T>` 只收 Resource；#393 宣告第 6.3 節的 `Mark<ItemIn>()` 也是假設。做法：在本批的 PR 裡讓權威模組的 `Component<T>` 遇到 `kRelationshipSource<T>` 時改用 `Registrar::Relationship<T>()` 登記（`engine/modules/authority/include/engine/authority/Registrations.hpp` 的 `Detail::RegisterComponent`），目標側照舊不能登記（編譯期拒絕）。三件事：
  1. **只是接上 Kernel 已有的關係機制**：權威不多做事——登記、digest（照 DI-A 12 對來源的每個值雜湊）、回滾選項都是現有的；`ItemIn` 用 `NoRollback`。
  2. **突變**：`au-relationship-source-not-registered`（來源不走 `Relationship` 登記時，權威測試 `authority registrations: a relationship's source…` 的 `[au-relationship-in-kernel]` 要紅）、`au-relationship-source-not-digested`（digest 不收來源的值時 `[au-relationship-digest]` 要紅），在 `docs/architecture/target/v2/scripts/authority_mutations.json`。
  3. **權威模組的 DI／RC**：沒有新的 DI，DI-A 11（代為登記進 Kernel）補一句「進 Kernel 用 Kernel 已有的登記：關係來源用 `Relationship<T>`」；第 4 節的限界那條（原寫 `Mark<ItemIn>`）改寫；RC 不動（`authority.zh-Hant.md`）。
  比過的：B 不 Mark `ItemIn`，物品位置不在 digest 與一致性指紋裡，之後另一批補。理由：`UseWeapons` 用 `ItemIn.slot` 決定拿哪一把，它是決策資料。
- **私人複製**：`Magazine`、`Stack` 照 #382 第 4.1 節用 `Replicate<T>(…, {.privateComponent = true})`＋`ShowPrivate<T>(擁有者)`（`Replication.hpp` 的私人資料，#382 引 `:638-664`、`:474-482`，實作時照當時的行號）。擁有者＝`ItemIn.holder` 的 `Owner`；由一個 Match 端 System 每 tick 對照（照 `ShowPlayers`，`PvpWorld.cpp:760`）。
- **`PlayerCombat`** 剩 `hp`、`life`、`lives`、`lifeTick`、`respawnTick`、`lastShotTick`、`shots`；它的 Codec 跟著改（交換內容在同一段一起改：若 G2、G6 在附近合併，codec 版本一起升）。
- `ActiveItem` 的初值：生成、重生時＝裝備欄裡第 1 個有武器的格（照 #384 第 4.2 節的規則）；沒有＝0。#384 加 `since` 與目標，`slot` 的意思不變。

### 3.4 進場的「身上」：Match 端入口（統合 S7）

```cpp
struct CarriedItem final {
    std::string item;     // the item definition's id (S2)
    std::string slot;     // the equipment slot's name (S5)
    std::uint32_t rounds; // a weapon's Magazine (0 for items without a magazine)
    std::uint32_t count;  // a stackable item's Stack (0 for others)
};
```

- **資料從哪裡來**：一個 Resource `CarriedAtEntry`：`userId` → `std::vector<CarriedItem>`。存檔批由 wire（聯機）或磁碟（單機）填它；**I1 裡沒有人填**，出貨的遊戲每個玩家拿到空的清單（空手）。測試與 A/B 直接寫這個 Resource。這不是過渡期寫法：入口是最終的形，I1 只是還沒有資料的來源（統合決策點 B）。
- **誰用**：`SeatPlayers`（`PvpWorld.cpp:646`，聯機）與 `SpawnLocalPlayer`（`:781`，單機）在生成玩家**之後**，照清單生成物品實體：`Item`、武器另加 `WeaponTiming{}`（有彈匣的再加 `Magazine{rounds}`），可堆疊的另加 `Stack{count}`、`ItemIn{玩家, 格的序號}`；再設 `ActiveItem`。一個 System 做完，沒有中間狀態（防複製要求 3）。
- **已知缺口：斷線後物品成為孤兒**（I2 卡與存檔批卡讀 I1 實作時發現）：連線結束時 `SeatPlayers` 刪掉玩家，`ItemIn` 是 `Detach`，他的物品留在 Match 上、不在任何人身上。I1 不修，照現狀合併；由斷線保留座位那一批修（斷線不刪玩家、同一個 userId 重連接回原本的實體，`ItemIn` 維持 `Detach`；#406，`v8-arch-gyo2-disconnect-keep-seat`；使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-i1-gap1-deferred`）。
- **清單只用一次**（實作時 I2 卡與存檔批卡讀 I1 實作發現，主會話 2026-12-01 轉來）：生成玩家時把那個使用者的清單從 `CarriedAtEntry` 拿掉。用過的清單不會再生成一份物品（不拿掉的話，Match 會複製物品）；斷線保留座位（#406）之後仍然成立。測試 `world: the entry's list is used once…` 只斷言清單用完就不在、物品只生成一次。
- **進場時的數值**：玩家生成時還沒有物品，最終值＝角色的基礎值（`FreshCombat(rules->stats)`）；清單的 `rounds` 也對武器的基礎彈匣檢查。修正值批要讓進場也有修正值時再改這兩處（設計審查 S4）。
- **清單不對時**：不認得的 `id`、角色沒有這一格、這件不能放這一格、兩件放同一格（`#387 Q6 (a)` 交給遊戲）、`rounds` 大於彈匣、`count` 是 0 或大於 `stack`、不是有彈匣的武器卻給了 `rounds`、不能堆疊卻給了 `count`：**那一件不生成**，留一筆診斷（物品、格、原因），其他照放。只告訴外面發生了什麼，不替存檔批決定怎麼處理（`-error-levels`、errors-inform）。存檔批要不要回報給 Client，由它定。
- **重生**：物品留在身上；每件有彈匣的武器的 `Magazine` 補滿、每件武器的 `WeaponTiming` 歸零，**不扣**身上的子彈、`Stack` 不變（核心 PvP 現在的行為，第 6 節的比對靠它；要不要扣是模式規則，之後再定）（核心 PvP 現在的行為：`FreshCombat`，`PvpWorld.cpp:599-602`，`RespawnPlayers` `:627`）。死亡時進行中的換彈作廢（`Die`，`:405-411`）改成作廢 `ActiveItem` 那一件的 `reloadEndTick`。
- **實體編號**：物品實體在玩家之後生成，第 1 個玩家的編號不變；**第 2 個玩家起的編號會位移**（中間多了第 1 個玩家的物品）。`ShotRecord::target`、`HitRecord::attacker` 存的是玩家的編號（`Components.hpp:76`、`:88`），所以第 6 節的比對把編號換成 `Owner::userId` 再比。權威 digest 不含實體編號（門宣告 4.4）。

### 3.5 讀的地方

| 處 | 改成 |
|---|---|
| `UseWeapons`（`PvpWorld.cpp:444-468`） | 玩家的 `ActiveItem` → `HeldItems` 裡 `ItemIn.slot` 相同的那一件（逐件比 `slot`，不用清單位置） → 它的 `Item` → 物品定義的 `weapon` → `WeaponRules`；寫那一件的 `Magazine`、`WeaponTiming`。`ActiveItem{0}` 或那一格是空的、那一件不是武器：不開槍、不換彈。**沒有 `magazine` 的武器**（J1）：開槍只看冷卻與活著、不扣彈，按 `R` 不理（不開始換彈）。**換彈**（D2）：開始時要 `rounds` 小於彈匣、而且身上至少有 1 發同 `caliber` 的子彈（`Stack.count` 大於 0 的疊），否則不開始；結束時（現在 `:453-455` 補滿的那一步）要裝 `彈匣 − rounds` 發，照 S5 的格序逐疊扣（不照 `HeldItems` 的順序），不夠就裝多少算多少 |
| `JudgeShots`（`:472` 起） | 射程（`:477`）與傷害讀開槍那一步的那一件的 `FinalWeaponRules`；部位倍率讀被打的人的 `FinalCharacterStats` |
| `Die`（`:405-411`）、`FreshCombat`（`:599-602`）、`RespawnPlayers`（`:607`） | 第 3.4 節的重生規則；重生秒數讀 `DeathRules`（`:408`，G1）；生命上限讀 `FinalCharacterStats`（`:601`） |
| 換彈動畫的起點（`:1396`） | 讀那一件的 `magazine->reloadSeconds` 與 `WeaponTiming`；沒有 `magazine` 的武器不會在換彈 |
| HUD（`client/ClientWorld.cpp:1096` 附近） | 那一件的 `Magazine` 與彈匣上限，加身上同 `caliber` 的備彈總數（走 `HeldItems` 加 `Stack`）；空手、或那一把沒有 `magazine` 時不顯示彈藥 |
| `GameRules`（`Components.hpp:172-189`） | 加 `std::vector<WeaponDefinition> weapons`、`std::vector<ItemDefinition> items`、`sim::CharacterStats character`、`sim::DeathRules death`（從 `GameContent` 複製）；拿掉 `combat`（H1） |
| `ContentHash` | `HashValue(Hasher&, const WeaponRules&)`（4 個數值、`body_action`、`magazine` 有沒有，有的話再寫容量、換彈、`caliber`）、物品定義（`id`、`slots`、`weapon` 的索引、`stack`、`ammo.caliber`）；`CharacterStats`（進 `CharacterDigest`）、`DeathRules`（進 `rulesDigest`）；`CombatRules` 那個拿掉（H1） |

讀「玩家的那一件」只有一個函式（玩家 → `ActiveItem` → `HeldItems` → 那一件），`UseWeapons`、`JudgeShots`、動畫、HUD 都用它；那一件的數值再經 `FinalWeaponRules`（第 2.5 節）。它不是 W1 稿的 `HeldWeapon()`：它照 `ActiveItem` 與裝備欄找，一格、N 格都一樣，換槍批不用拿掉它。

### 3.6 Client 的畫面（C3）

- **第一人稱**：`PresentationContent` 對武器規則表的每一把讀 `viewmodel` 指的定義檔（`LoadViewmodel`，`ClientWorld.cpp:2649`）；拿掉寫死的 `kViewmodelWeapon`（`:2416`）。畫自己 `ActiveItem` 那一件的那一組；空手時不畫。I1 只有一把，畫面和現在相同。多把同時存在時的切換顯示、收槍拔槍片段是 #384。
- **第三人稱**：每個玩家畫 `ActiveItem` 那一件的 `world` 定義檔（那一把沒有 `world` 時手上不畫東西）；擺放仍讀 `presentation.json` 的 `weapon`（`ClientWorld.cpp:2526`），#384 H1 才換成 `sockets`／`grip`。空手時不畫槍。
- 空手時的手臂：現在沒有空手片段（`-weapon-model-draw-hide-emptyhand`「有才建」），第一人稱什麼都不畫。

---

## 4. 比對值

- `rulesDigest`：標籤 `gyo.object_fps_pvp.rules/2` → `rules/3`。組成：模式（id、組、arena）＋ `movement` ＋ `damage` ＋ **武器規則表（張數＋每張的 `WeaponRules`：4 個數值、`body_action`、`magazine` 有沒有（1 位元組）＋有的話容量、換彈、`caliber`；表的順序）** ＋ **物品定義表（件數＋每件的 `id`、`slots`（個數＋每個）、`weapon` 的索引、`stack`（沒有＝0）、`ammo.caliber`（沒有＝空字串））** ＋ `death`（`DeathRules`，G1）。`CombatRules` 拿掉（H1），生命上限與部位倍率改進 `characterDigest`。兩張表是遊戲共用的，每個模式的 `rulesDigest` 都收同一份。值會變；舊 Client 連新 Match 判成「規則不同」，這是對的。
- `characterDigest`：收裝備欄（第 3.2 節：格數＋每格的 `name`、`kind`）與 `health`（生命上限、三個部位倍率）。值會變。
- 每一幀的權威 digest：多了 `Stack` 的 `HashValue`（`count`），和 `Magazine` 一樣是 per-component、Kernel 走過現有實體來算；子彈幾疊、口袋幾格都不寫進 hash 的程式（`-authority-hash-not-fixed-needs`）。
- 兩者都不在每一幀的權威 digest 裡（`GameRules`、`MatchInfo` 的 `HashValue` 是空的：`PvpWorld.cpp:110-111`）。

---

## 5. 文件

- `docs/object_fps_pvp/assets.zh-Hant.md`：第 2 節的樹加 `weapons/weapons.json`、`weapons/<w>/weapon.json`、`items/items.json`、`items/<i>/item.json`、`rules/death_rules.json`（G1）；第 3 節的「定義」列；開頭的「更新」行。
- `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md:20`（產品自己的資料那一列）加 `weapons/weapons.json`、`weapons/*/weapon.json`、`items/**`、`rules/death_rules.json`。
- 角色資料的格式說明（`character.json` version 3）寫在它現在的地方（實作時查，第 10 節）。
- `mode-config-declaration.zh-Hant.md`（統合決策點 E 已定 E1，`-inventory-i1-e`；#384 不改這兩行；`:267` 由核准時的 A 併進）：
  - **`:181`**（`rules` 那一列的說明）：「種類由遊戲程式認得：第一批只有 `movement`；之後 W1 加 `weapons`、G6 加 `damage`」→「種類由遊戲程式認得：第一批只有 `movement`；之後 G6 加 `damage`、I1 加 `death`（死亡後的處理，G1 時）。武器與物品不是模式的規則表：它們是遊戲內容的安裝清單（`weapons/weapons.json`、`items/items.json`，物品統合宣告 S1、S2），模式不列，也不列起始裝備（`v8-arch-gyo2-weapon-data-b`、`v8-arch-gyo2-save-loadout-rules`）」。
  - **`:265`**（W1 那一列）整列改成 I1：
    - 批：「**I1 物品與裝備**（含 W1 武器資料化，`v8-arch-gyo2-weapon-data-merge-into-i1`）」。
    - 怎麼掛：「不掛在模式上：武器規則表與物品定義表是遊戲內容（物品統合宣告 S1、S2），模式不列武器、物品、起始裝備，也不限制能帶什麼；`CombatRules` 裡武器的欄位搬進 `weapon.json`；`UseWeapons`／`JudgeShots` 讀 `ActiveItem` 指的那一件；換彈從身上的子彈物品扣（`v8-arch-gyo2-inventory-i1-d`）」。
    - 核心 PvP 模式：「玩家照進場的『身上』（S7）拿裝備；A/B 給每個玩家一把 Nailer 與夠用的子彈，結果相同（I1 宣告第 6 節）。」接著放 `-weapon-switch-review-3` 定的句子，照 I1 改一處：「W3 的換槍不另設玩法組：武器實體的 component 與 `ActiveItem` 固定登記，`ActiveItem` 一律在玩家身上（I1 引入，`v8-arch-gyo2-inventory-i1-a`）；能不能換，由裝備欄裡有幾把武器決定（只有一把時 `select` 不理）。練習場和戰場同一套規則（`v8-arch-gyo2-weapon-switch-l`）。裝備從哪裡來見 `v8-arch-gyo2-save-loadout-rules`。」
    - **和 `-weapon-switch-review-3` 原句的差異**（使用者說對不上就照 I1 改、寫出差異）：原句是「W3 的換槍不另設玩法組：武器實體與 `ActiveItem` 固定登記、一律存在；能不能換，由裝備欄裡有幾把武器決定（只有一把時 `select` 不理）。練習場和戰場同一套規則（`v8-arch-gyo2-weapon-switch-l`）。裝備從哪裡來見 `v8-arch-gyo2-save-loadout-rules`。」。「武器實體與 `ActiveItem` 固定登記、一律存在」讀起來像每個玩家一定有武器實體；I1 裡登記的是 component（`Item`、`Magazine`、`WeaponTiming`、`ItemIn`、`ActiveItem`、`Stack`），一律在玩家身上的只有 `ActiveItem`；武器實體照 S7 的清單生成，清單是空的就沒有（空手，`ActiveItem{0}`）。所以改成「武器實體的 component 與 `ActiveItem` 固定登記，`ActiveItem` 一律在玩家身上」，並註明 `ActiveItem` 由 I1 引入。其他字照原句。I1 多了口袋（D2），`select` 指到口袋時不理是 #384 的事（統合第 2.3 節），不寫進這句。
  - **`:267`**（G6 那一列，`-inventory-i1-approved` 選 A：併進本批）：「核心 PvP 模式」欄的「傷害表＝頭 2000‰、軀幹 1000‰、腿 750‰、沒有部位血池」→「部位倍率跟著角色走（角色資料的 `health.part_permille`：頭 2000‰、軀幹 1000‰、腿 750‰，物品統合宣告 S10，`v8-arch-gyo2-inventory-i1-f`）；傷害表沒有部位血池」；「怎麼掛」欄的「形狀標籤 → 規則部位（(1c)）」留著（部位的種類仍是 G6 的），但註明「每個部位的倍率在角色資料，不在模式的 `damage` 表」。其他字不動。
  - 三處都註明出處（`:181`、`:265`：`v8-arch-gyo2-inventory-i1-e`；`:267`：`v8-arch-gyo2-inventory-i1-approved`）。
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
- **玩家怎麼拿到槍與子彈**：改後，腳本在每個玩家進場前寫 `CarriedAtEntry`：一件 `nailer_v2` 在 `primary`、`rounds = 12`；`nail_ammo` 4 疊各 60 發，放 `pocket_1`～`pocket_4`（共 240 發）。改前照現在（`PlayerCombat` 自帶、備彈無限）。
- **比對的基準**（D2）：基準是**未改動的程式**（無限備彈）在第 0 步印出的行。改後的場次給每個玩家夠用的子彈，讓「備彈有限」在這場裡永遠不會被碰到；這樣換彈每一次都和無限備彈裝一樣多，結果行就應該逐位元相同。「夠不夠」不用猜：第 0 步在基準上多印每個玩家**累計裝進彈匣的發數**（每次換彈結束時 `彈匣 − 換彈前的 rounds`，加總），改後開跑前檢查它不超過 240；超過就停下回報（第 8 節停止條件 1），不加口袋、不改 `stack` 去湊。
- **必須相同**：`PlayerBody` 全部欄位；`PlayerCombat` 剩下的七欄；拿著的那一把的彈匣（`rounds`）與時序（`nextShotTick`、`reloadEndTick`）；`ShotRecord`、`HitRecord`（編號換成 `userId`）；coverage 行；累計裝進彈匣的發數。
- **預期會變、另外比的**：改後才有的行——每個玩家每一疊的 `Stack::count` 與身上的備彈總數。它們沒有基準可比，改比**子彈守恆**：每一步「240 − 身上的備彈總數」＝「到這一步累計裝進彈匣的發數」（基準印的那一行）。`Stack` 從不增加；扣到 0 的那一疊在同一步被 Match 刪掉（這場給 240 發，若累計到 60 的倍數就會碰到）。
- **比對**：主 checkout `build/evidence/gyo2-inventory-i1/ab.py`（從 `gyo2-weapon-model-apply/ab.py` 複製，加這種比法）。上面的行每一步逐位元組相同；coverage 行（`fire`、`reload`、`empty`、`kill`、`respawn`、`landing`、`net-*`，`CorePvpScript.cpp:321-386`、`:534-552`）完全相同。
- **允許不同的**：每一幀的權威 digest（組成變了：彈藥從 `PlayerCombat` 搬到物品實體、多了 `Item`、`ItemIn`、`ActiveItem`、`Stack`）；實體編號（每個玩家多了 5 件物品，第 2 個玩家起位移更多；比對已換成 `userId`）；`--report` 的 protocol hash 與 `DatasetReport` 的列（新 component、`PlayerCombat` 的 Codec）；`rulesDigest`、`characterDigest` 的值。每一種寫進 dev_log，說明為什麼不同。
- **probe**（照 #381 的 `digest_probe/`）：head 印 `LoadGameContent` 的武器表第 1 把 6 欄（`rules` 的 4 個＋`magazine` 的容量與換彈）、角色的 `health` 4 個值、`DeathRules` 的秒數（`%a`）；base 印 `CombatRules{}` 的同 11 欄，逐位元比。
- **在哪跑**：macOS（本機）；Linux 主機建議跑（上段的資料格式與交換內容），使用者說主機可用時跑，沒跑就寫未跑。Windows 只跑 L1。
- **什麼時候跑**：第 0 步之後（兩邊都有新行）、第 3 步之後、最後。
- 證據放主 checkout `build/evidence/gyo2-inventory-i1/`。

### 6.1 §14.4 判定（改了判定的地方）

| 項目 | 改了什麼 | 依據 |
|---|---|---|
| 核心 PvP 的受入判定 | 從「每一幀權威 digest 逐位元相同」改成「結果逐步相同」（上面的比法） | `-inventory-u3` (a)，使用者已核准這個放寬 |
| 核心 PvP 的備彈 | 從「無限」改成「身上的子彈」；A/B 給夠用的子彈，所以結果行不變，另比子彈守恆（上面的比法） | `-inventory-i1-d`（D2），使用者的選擇 |
| `CorePvpScript.cpp:270-273`、`:333`、`:346`、`:352` | 彈藥從 `PlayerCombat.ammo` 改讀那一件的 `Magazine`；`:352` 的上限從 `CombatRules{}` 改經 `FinalWeaponRules` 讀（A1：程式沒有預設值；H1：`CombatRules` 拿掉） | 值相同；第 6 節的逐步對照證明 |
| 用到 `PlayerCombat.ammo` 等三欄的既有測試（`world/WorldTests.cpp`、`DoorTests.cpp`、`InteractionTests.cpp`、`world/WorldTestSupport.hpp` 等，實作時 `git grep` 列全） | 玩家怎麼拿到槍改成寫 `CarriedAtEntry`；斷言照舊、讀的位置換 | 期望值不變 |
| `world/TargetTests.cpp` 的 `BodyHit`、`Targets.cpp` 的 `DamageTargets`（設計審查 S5） | 靶子受的傷害從「軀幹一擊（`shotDamage × bodyPermille / 1000`，封頂）」改成「沒有部位的一擊（`sim::ShotDamage(weapon, hp)`：`shotDamage`，封頂）」：部位倍率跟著角色走（F），靶子不是角色、沒有部位。值不變（出貨的軀幹是 1000‰）；角色的軀幹倍率不再影響靶子 | F（`-inventory-i1-f`）；`sim::ShotDamage` 不分部位的版本有自己的單元測試 `[pvp-damage-partless]` |
| `world/WorldTests.cpp` 網路一案「兩個 Client 都看得到一號的彈藥」 | 二號 Client 看得到一號的槍、看不到它的 `Magazine` | 宣告第 3.3 節（`Magazine` 私人） |
| 模式檔的測試（`ModeTests`、`InteractionTests` 等寫的模式） | `rules` 多寫 `death`（必填） | G1 |
| 刪除或合併的測試 | 沒有 | — |

§14.4 的 1～5 寫在 dev_log，檢證者 Opus／high 照實際資料確認（第 8 節）。

### 6.2 修訂 10（兩層）相對已核准稿的讀檔判定

既有程式裡沒有 `weapon.json`，所以這裡比的是**已核准稿（修訂 9）的讀檔判定**，不是既有測試；既有測試與第 6 節的 A/B 不因兩層而變（Nailer 有 `magazine`，值相同）。

| 判定 | 修訂 9 | 修訂 10 | 放寬或收緊 | 守著的性質、由誰守 |
|---|---|---|---|---|
| `weapon.json` 少了彈匣、換彈、口徑 | 讀檔錯誤 | 三個一起沒有＝合法的「沒有彈匣的武器」 | **放寬** | 「程式不留預設」（A1）：沒有 `magazine` 不會變成預設的彈匣，是另一種武器。守住出貨的 Nailer 不會「忘了 `magazine` 變成無限彈」：讀檔測試「出貨內容讀出的值等於舊 `CombatRules`」（含容量 12、換彈 1.5）、A/B 的 `reload`／`empty` coverage 行與彈匣行、`rulesDigest` 收 `magazine` 有沒有 |
| `weapon.json` 少了 `world` | 讀檔錯誤 | 合法，第三人稱不畫 | **放寬** | C3「Client 從 `weapon.json` 找第三人稱定義檔」：出貨內容測試斷言 Nailer 的 `world` 是 `world/character.json`；`viewmodel` 仍必填 |
| `magazine` 三欄缺一 | （三欄各自必填，缺一是錯誤） | 缺一仍是錯誤 | 不變 | 每種缺一各一案 |
| `body_action` | 沒有這一欄 | 必填、只認 `shoot` | **收緊** | 缺少、不認得的值各一案 |
| `CarriedItem.rounds` 給了沒有彈匣的武器 | （沒有這種武器） | 那一件不生成、留診斷 | **收緊** | 第 3.4 節的清單錯誤測試加一案 |

使用者已確認這張表（`-inventory-i1-two-layer-confirmed`）。兩處放寬都由**出貨內容的斷言**與 A/B 接住（**實作後檢證**：檢證者 Opus／high 2026-12-01 確認第 6.1、6.2 節的判定改動全部成立；拿掉 Nailer 的 `magazine` 實跑，讀檔測試、出貨內容測試與 A/B 都紅，見 dev_log `2026_11_30_gyo2_inventory_i1`）；檢證者 Opus／high 在第 4 步照實際資料確認（突變：拿掉 Nailer 的 `magazine` 時，讀檔測試與 A/B 要紅）。

---

## 7. 測試、突變

### 7.1 新測試（本機＋L1 三平台；network 照檔案原本的標籤）

- **讀檔**：角色資料的 `health`（每個欄位缺少、型別、範圍）、`death_rules.json`（版本、`after_death` 沒有鍵或多個鍵、不認得的鍵、秒數不是有限正數）、模式少了 `death`；武器規則表、`weapon.json`（含 `caliber`；兩層：`magazine` 三欄一起沒有＝沒有彈匣、缺一是錯誤、`magazine` 不是物件、`body_action` 缺少或不是 `shoot`、`world` 沒有可以、`viewmodel` 沒有是錯誤）、物品定義表、`item.json`（含 `stack`、`ammo`、兩者的組合錯誤）、`equipment_slots`（`name`、`kind`）的每一種讀檔錯誤一案；出貨內容讀出的 6 欄等於舊的 `CombatRules` 值（`cooldownSeconds == 1.0 / 6.0` 逐位元），而且 Nailer 有 `magazine`、`world` 是 `world/character.json`（第 6.2 節的兩處放寬靠它）。
- **比對值**：`health` 四個值各改一個讓 `characterDigest` 變、`death` 的秒數讓 `rulesDigest` 變；6 欄與 `caliber` 各改一個、`magazine` 拿掉（有沒有）、武器張數、物品的 `slots`、`stack`、`ammo.caliber`、裝備欄的格數、`name`、`kind`，各自讓 `rulesDigest`／`characterDigest` 變。
- **入口**：空清單＝空手（`ActiveItem{0}`、按開火沒有 `ShotRecord`）；`primary` 一把＝`ActiveItem{1}`；只有 `secondary` 一把＝`ActiveItem{2}`；第 3.4 節每一種清單錯誤：那一件不生成、留診斷、其他照放；物品實體在玩家之後生成。
- **行為**：兩個臨時 content 資料夾裝不同的 `weapon.json`（彈匣 12 與 3、冷卻、換彈、射程、傷害），開槍、換彈、射程外、傷害照各自的表（照 `world/WorldTestSupport.hpp` 的 `ModeFolder`）；重生補滿每一件、死亡作廢換彈。**沒有 `magazine` 的武器物品**（臨時 content 加一把）：開槍不扣彈、只看冷卻，連按超過容量次數也照冷卻開；按 `R` 不開始換彈；實體沒有 `Magazine`；HUD 不顯示彈藥；`CarriedItem.rounds` 給了非 0 時那一件不生成、留診斷。
- **最終值**（F）：臨時角色資料改部位倍率與生命上限，傷害照**被打的人**的倍率、重生後的生命照角色資料；臨時 `death_rules.json` 改秒數，重生時間跟著變。
- **換彈從身上扣**（D2）：身上沒有同口徑的子彈時不開始換彈；只有別種 `caliber` 時也不開始；結束時不夠就裝多少算多少；兩疊時先扣格序前面的那一疊——兩疊以相反順序插入時結果相同（不照 `HeldItems` 的順序）；扣到 0 的那一疊 Match 同一步刪掉、Client 預測裡留著 `Stack{0}` 直到收到刪除；重生不扣子彈；子彈守恆（彈匣多的＝疊少的）；HUD 的備彈總數。
- **複製與回滾**（`network` 標籤、只在本機，照現有規則）：對手看得到 `Item`、`ItemIn`、`ActiveItem`、`WeaponTiming`（Q2 A），看不到 `Magazine`、`Stack`；Client 預測換彈後被修正時 `Stack` 回到 Match 的值；開打前另一個玩家與他的物品都不在這個 Client、開打時兩者在同一 tick 一起到、`ItemIn` 指向他（跟隨＋扣下整個實體）；Client 的 `HeldItems` 成員和 Match 相同（不比順序）；兩件物品以相反的順序插入時，`UseWeapons` 仍拿 `ActiveItem.slot` 那一件；Client 預測開槍後被修正時 `Magazine` 回到 Match 的值；`ItemIn` 不回滾。
- **畫面**：`kViewmodelWeapon` 拿掉後第一人稱照武器表讀；空手時不畫槍；沒有 `world` 的武器第三人稱不畫。
- **實作後的分類：測試保護的是機制，不是功能**（使用者 2026-12-01 在 side chat 定，HANDOFF `v8-arch-gyo2-i1-client-test-gaps`，選 A。原話：「首先，你做一次分類判斷，這些測試，是保證機制還是保證功能，我一直說的是保護機制，但是不防止無用。你也沒有辦法保證一個會把代碼寫壞的人。但是機制暢通，就不會有奇葩代碼（用垃圾方式反而會繞遠路）」「但是機制也是要分層級喔，engine的機制還是module的機制，還是遊戲層自己的機制。」「選A，另外我那個判斷理由請記下來。」）。機制分 Engine、Module、遊戲層三層，每一層只測自己的機制；用到下層的機制只確認接線，不重測下層的行為。上面「複製與回滾」「畫面」兩項裡，設計審查列為缺口的照這個分：
  | 項 | 屬於 | 處理 |
  |---|---|---|
  | 1 Client 預測錯了被修正 | rollback Module 的機制：`tests/common/rollback/StrategyTests.cpp:376`、`:841`（R-8）、`:1377`（resource 版）已測；遊戲只登記，由 A/B 與權威的一致性指紋守接線 | 不在遊戲層重測 |
  | 2 物品以相反順序插入 | 「兩端順序不保證」是 net Module 的約定；「照格號找、不照順序」是遊戲層的機制（`ItemIn{holder, slot}`、`UseWeapons`） | 只測遊戲層那一半。Client 與 Match 跑同一份 `UseWeapons`，測一端就夠：`world: a reload takes from the lower slot's stack first…`（`[pvp-reload-slot-order]`）、`world: the weapon a player uses is the one in its ActiveItem's slot…`（`[pvp-held-by-slot]`）；突變 `pvp-reload-held-order`、`pvp-held-not-active-slot` 殺掉 |
  | 3 Client 預測的空疊 `Stack{0}` 留到 Match 刪除送到 | 遊戲層自己的規則（`RemoveEmptyStacks` 只在權威端） | 補：`world: a Client keeps the stack its predicted reload emptied…`（`[pvp-client-keeps-empty-stack]`）；突變 `pvp-client-removes-stack`（讓它在 Client 也跑）殺掉 |
  | 4 HUD 的彈藥文字、5 實際畫面 | 功能 | 不測 |
  | 6 `ItemIn` 不回滾 | Kernel／權威的登記機制，那一層已有測試（`authority registrations: the rollback options…` 的 `[au-norollback]`） | 不在遊戲層重測 |

### 7.2 突變（D184：新的、find 在改動範圍、殺它的測試被改）

- **新增**（約 33 個）：武器表與物品表的版本檢查、零把、同一路徑兩次、`weapon` 不在表裡；整數 milli-points 檢查；`magazine.capacity` 的下限；`UseWeapons` 讀程式的值或第一件而不是 `ActiveItem` 那一件；`JudgeShots` 的射程與傷害不讀那一件；重生不補滿；`rulesDigest` 不收武器表或物品表；`CharacterDigest` 不收裝備欄；入口的格名對照拿掉、兩件同一格不檢查；`ActiveItem` 的初值改成固定 1；私人複製拿掉；（D2）換彈不檢查身上有沒有子彈、不比 `caliber`、照 `HeldItems` 的順序扣、不夠時照樣裝滿、扣到 0 不刪、Client 也刪、重生扣子彈、`Stack` 不進 `HashValue`、`rulesDigest` 不收 `stack` 或 `caliber`；（F）傷害讀開槍的人的部位倍率（不是被打的人）、生命上限不讀角色資料、重生秒數不讀 `DeathRules`、`characterDigest` 不收 `health`、`rulesDigest` 不收 `death`。（J1）沒有 `magazine` 時當成有（扣彈或不開槍）、沒有 `magazine` 的武器按 `R` 照樣換彈、`magazine` 缺一欄照樣接受、`world` 沒有時當錯誤、`rulesDigest` 不收 `magazine` 有沒有。「讀的地方繞過最終值函式直接讀表」在現在原樣回傳時殺不掉，由設計審查看；`rulesDigest` 不收 `body_action` 在 I1 殺不掉（只有一個值），揮拳批加 `punch` 時補。
- **find 會變的既有條目**：實作後 `git grep` 每一條 find，零命中的改寫（已知：`pvp-cooldown-ignored`、`pvp-head-multiplier-ignored`（`ShotDamage` 的參數改了）、`CombatRules` 的欄位相關、`PlayerCombat` 的 Codec 相關）。
- 只跑上面這些與殺它們的測試被改到的；完整重跑不在這一批。

---

## 8. 批次

```text
v8-arch-gyo2-inventory-i1（一個 PR：#390，開向 gyo2）
├─ 第 0 步｜Opus/medium｜下段｜CorePvpScript 多印結果與累計裝彈數（未改動的程式），ab.py 的比法，跑一次 base
├─ 第 1 步｜Opus/high  ｜上段｜W1：武器規則表、weapon.json、WeaponRules；角色 health、death 規則表、CombatRules 拆掉（F、G1、H1）；
│                              FinalWeaponRules／FinalCharacterStats、ShotDamage、rulesDigest、characterDigest、catalog
├─ 第 2 步｜Opus/high  ｜上段｜物品定義表、裝備欄（含口袋）、Item／Magazine／WeaponTiming／Stack／ItemIn／ActiveItem、CarriedAtEntry 入口、
│                              五處讀值、換彈從身上扣與 RemoveEmptyStacks、PlayerCombat 拆欄與 Codec、登記（權威、複製、回滾）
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
- **時間**：第 0 步 1 小時；第 1 步 5.5 小時（F 加角色數值、`death` 表、最終值函式約 2 小時；J1 兩層的讀檔約 0.5 小時）；第 2 步 12 小時（D2 加子彈物品與換彈扣除約 3 小時；J1 沒有彈匣的武器物品約 1 小時）；第 3 步 3 小時；第 4 步 3 小時；第 5 步 3 小時。超過 1.5 倍就停下回報。
- **停下回報的條件**：
  1. 第 6 節的結果行、coverage 有任何一行不同；子彈守恆有任何一步不成立；probe 的 6 欄有任何一欄不同；基準的累計裝彈數超過 240。
  2. 第 6.1 節以外，有既有測試的期望值非改不可。
  3. 要動 Kernel、Engine、`PlayerInput` 才做得下去；或 net 批的機制不夠 `ItemIn` 用。
  4. 實作時發現統合宣告的形狀（S1～S7）要改（先改統合宣告、交使用者）。
  5. 統合決策點的答案改變這一份的範圍（例：G 選 G2、H 選 H2 時第 2.6 節與 `CombatRules` 的拆法要改）。

---

## 9. 要使用者決定的點

這一份自己的決定點只有 F（已定）；其他的在統合宣告第 5 節（A～E、G1、H1 都已定，`-inventory-i1-approved`）；A 已定為 (A1)（`-inventory-i1-a`）、B 已定為 (B1)（`-inventory-i1-b`）、C 已定（`-inventory-settlement`）、D 已定為 (D2)（`-inventory-i1-d`）、E 已定為 (E1)（`-inventory-i1-e`）。

| # | 問題 | 選項 | 推薦 | 證據 |
|---|---|---|---|---|
| **F**（**已定：重看**） | F1 推翻之後，6 個欄位的切法（第 2.1 節）還算不算數 | **(F1') 照用**：切法只看「換槍會不會換」，和「W1 單獨一批」的排法無關 (F2') 重看 | **(F1')**。機制：被推翻的前提是「W1 是純搬家、不改行為」；欄位怎麼分不靠那個前提。**決定**：使用者選 (F2') 重看。原話依序：「重看」；「沒問題，respawnSeconds 這個，如果我的地圖沒有重生時間呢？例如，死亡直接進結算。」；「CombatRules 用來管理什麼的？」；「我們有幾種Rules？」；「headPermille、bodyPermille、legPermille 這些應該和角色走的，而且，每個玩家都可能不一樣。（裝備差別）。maximumHp 這個也是跟角色走的。但是我也有一些問題，例如，武器傷害，換彈時間這些，我如果有裝備加傷害加換單速度，我要如何調整？」；（side chat 回答「基礎值＋修正值」之後）「選A，不過記一個事，等背包完成後，我們需要重新設計這個分布。」。結果：武器 6 欄照原切法進 `weapon.json` 的 `rules`；部位倍率與 `maximumHp` 跟著角色走（推翻原稿的「留在 `CombatRules`、部位倍率歸 G6」）；形狀選 A——資料只放基礎值，開槍、換彈、受傷都經「取最終值」的函式讀，現在沒有修正值、原樣回傳，修正值系統另排一批（比過的：B 修正值現在就做進 I1；C I1 直接讀武器表、以後再改）。理由：部位倍率與生命上限會因裝備不同；基礎值＋修正值是成熟做法；修正值是物品實體上的 component，本來就進 per-component hash。使用者沒有明確回答的 `respawnSeconds`、`CombatRules` 拆不拆，列為統合宣告的核准項 G、H。待辦：背包完成後重新設計數值分布（`v8-arch-gyo2-stat-layout-redesign-after-inventory`）（HANDOFF `v8-arch-gyo2-inventory-i1-f`） | #384 第 3.1 節；`-weapon-data-merge-into-i1`；HANDOFF `-inventory-i1-f`、`-stat-layout-redesign-after-inventory` |

卡片自己判、不交決定的（已和本份一起核准（HANDOFF `v8-arch-gyo2-inventory-i1-approved`；使用者在主會話的原話「#390 照推薦，核准」，head `9481047b`））：

- 重生時物品留在身上、彈匣補滿、時序歸零（核心 PvP 現在的行為）；死亡掉落是 I2 的模式規則。
- 清單錯誤時「那一件不生成、留診斷、其他照放」，不整份拒收。
- 空手時第一人稱、第三人稱都不畫槍。
- `CarriedItem` 的實例欄位只有 `rounds`（武器）與 `count`（可堆疊）；不用的那一欄必須是 0。
- A/B 給每人 4 疊 240 發，夠不夠由基準的累計裝彈數判，不夠就停下（不改資料去湊）。
- 原 W1 的自判照舊：`rulesDigest` 的值變、不保留舊的位元組順序；新 catalog id 另取；傷害寫點數；`rules` 包一層；`ShotDamage` 的參數照 F 改成武器與被打的人的最終值（原稿「`CombatRules` 不改名、`ShotDamage` 的參數名不改」被 F、H1 取代）。
- 最終值函式的參數是實體、回傳整組值（不是一個值一個函式）：修正值批只改裡面；別家的做法未查到源碼（統合第 6 節）。

修訂 10 卡片自己判的（J1 的細節；已和修訂 10 一起確認，HANDOFF `v8-arch-gyo2-inventory-i1-two-layer-confirmed`，原話「OK沒問題。」）：

- **沒有 `magazine` 的武器物品，I1 就照規則跑**（不扣彈、不換彈、沒有 `Magazine`），不是「讀得進來但不支援」：讀檔接受的形狀，System 要能處理，不留一種半套的狀態；成本是 `UseWeapons`、重生、HUD、入口各一個分支。比過的：I1 讀到沒有 `magazine` 就當讀檔錯誤，等揮拳批再放開——那樣「兩層的讀法」在 I1 只定了一半，揮拳批還要改 I1 的讀檔與 `UseWeapons`。
- `body_action` 在 I1 只認 `shoot`、I1 不加讀它的分支（姿勢和現在相同）；`punch` 與照它選片段是揮拳批的。
- `magazine` 裡的鍵名 `capacity`、`reload_seconds`、`caliber` 照揮拳宣告修訂 3 第 4.1 節的寫法（`magazine_capacity` 進了 `magazine` 就不重複前綴）。
- 第一人稱片段集（`viewmodel.animset.json`）的 `Reload` 在 I1 照舊必填；沒有 `magazine` 的武器可以不寫 `Reload` 是揮拳批的（它才有沒有彈匣、有第一人稱的武器）。

---

## 10. 沒查到、未確認的

- #393 的 Q-A、Q-C 已定（#393 已核准，HANDOFF `v8-arch-gyo2-net-relationship-approved`：Q-A 選 A、Q-A1 選 (i)、Q-A2 選 (a″)；Q-C 選 A，`-net-relationship-qc`），第 3.3 節照它寫。登記選項的名字（`FollowTarget`、`WithholdEntity`）是 #393 宣告的暫名，實作時照 #393 合併後的名字；#393 合併後若跟隨或扣下的語意和它的宣告第 6.4 節不同，停下回報（第 8 節停止條件 3）。
- 私人複製的介面（`privateComponent`、`ShowPrivate`）的行號照 #382 的引用，合併後的現行行號實作時再查。
- 角色資料 `character.json` 的格式說明在哪份文件：未查，實作時 `git grep '"body"'` 找。
- 有沒有別處造 content 資料夾而少了新檔（證據腳本寫的合成內容）：repo 內只有出貨內容與 `ModeFolder`；主 checkout `build/evidence/` 下的腳本未逐一查，實作時 `grep 'arenas.json'` 一次。
- Unreal Lyra 的武器定義與 `WeaponInstance`、備彈的 tag 數值、GAS 的 base value＋modifier：本機沒有源碼，未確認（統合第 6 節）。
- `CombatRules` 拆掉以後，Client（HUD、ClientWorld）與測試讀 `rules.combat` 的地方：實作時 `git grep 'combat\.'`、`'CombatRules'` 列全，換成最終值函式或 `DeathRules`。
- Match 端刪掉物品實體（`RemoveEmptyStacks`）時，net 把刪除送到 Client、Client 的 `HeldItems` 跟著更新：刪除實體的複製是現有機制，`ItemIn` 那一側照 #393；實作時用第 7.1 節的測試確認。
- `CorePvpScript` 的累計裝彈數會不會超過 240：第 0 步跑了才知道。
- 沒有彈匣的武器在別家怎麼表示（Lyra 的近戰、Unity 範例）：本機沒有 Lyra 源碼，未查；兩層形狀照揮拳宣告（#397 修訂 3 第 4.1 節）與使用者的 J1。
- 第 2 個玩家起的實體編號位移，是不是只影響 `ShotRecord`／`HitRecord` 的值：其他存玩家編號的地方（`PeerControls`、`Owner` 以外）實作時 `git grep EntityId` 查一次。
