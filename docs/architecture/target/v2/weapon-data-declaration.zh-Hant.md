# 武器數值資料化：事前宣告（`v8-arch-gyo2-weapon-data`）

任務卡「W1（G1）武器資料化」，2026-11-29（同日依 `v8-arch-gyo2-save-loadout-rules`、`v8-arch-gyo2-authority-hash-not-fixed-needs` 修訂：武器定義不放模式配置，決策點 B 改寫）。這一階段只做事前宣告，交使用者核准；核准前不寫實作程式。作者 Opus 5.5／high。

出處：HANDOFF `v8-arch-gyo2-weapon-switch-f`（本批單獨一批、一個 PR，和 #387 並行）、`v8-arch-gyo2-save-loadout-rules`（裝備來自 Client 存檔的「身上」，模式設定不放起始裝備、不限制能帶什麼）、`v8-arch-gyo2-authority-hash-not-fixed-needs`（權威 hash 不依賴武器數量這類固定需求）、`v8-arch-gyo2-weapon-system-split`、`v8-arch-gyo2-asset-folder-structure`、`v8-arch-gyo2-weapon-model-draw-hide-emptyhand`、`v8-arch-gyo2-weapon-model-u1-folders`、`v8-arch-gyo2-weapon-switch-h`／`-i`／`-j`／`-l`（參考）；批次表 `rebuild-batch-plan.zh-Hant.md:90`（W1 那一列）；模式配置宣告 `mode-config-declaration.zh-Hant.md` 第 3.2、3.3、6 節（`:181`、`:187`、`:265`）；換槍宣告 #384（`claude/gyo2-weapon-switch`，head `d61ab271`）第 2.1、3.1 節；背包研究 #382 `inventory-equipment-research.zh-Hant.md` 第 3.1、7 節；武器模型研究 `weapon-model-research.zh-Hant.md` 第 5.2 節。

---

## 0. 前提與結論先講

### 0.1 已定的前提（這份宣告不推翻）

| 前提 | 出處 | 掛在它上面的決定 |
|---|---|---|
| W1 單獨一批、一個 PR，和 #387 並行；W1 是純搬家、不改行為，可逐位元 A/B | `v8-arch-gyo2-weapon-switch-f`（使用者「照推薦」） | 第 6、7 節 |
| 玩家的裝備來自 Client 存檔的「身上」；模式設定不放起始裝備、不限制能帶什麼；新玩家沒有預設裝備，找商人拿射釘槍＋120 發 | `v8-arch-gyo2-save-loadout-rules`（2026-11-29，使用者） | 第 3.2 節、決策點 B、第 5 節 |
| 權威 hash 不能依賴武器數量、格數這類固定需求；這類內容只放資料，hash 的機制對任何內容都成立 | `v8-arch-gyo2-authority-hash-not-fixed-needs`（2026-11-29，使用者） | 第 3.2、3.4 節、決策點 B |
| 規則表的值進 `rulesDigest`，兩端不同就擋下 | `mode-config-declaration.zh-Hant.md` 第 3.3 節（#367 已核准） | 第 3.4 節 |
| ~~模式配置的 `rules` 在 W1 加 `weapons`（武器定義檔的清單）~~：**和上面第一列衝突**（模式列出的清單＝這個模式只認得這些武器＝限制能帶什麼），決策點 B 提議改掉 | `mode-config-declaration.zh-Hant.md:181`、`:265`（#367 已核准） | 決策點 B |
| 搬進武器定義的是 6 個欄位：`shotDamage`、`maximumShotDamage`、`shotRange`、`magazineCapacity`、`cooldownSeconds`、`reloadSeconds`；`maximumHp`、`respawnSeconds`、部位倍率不動（部位倍率歸 G6） | #384 第 3.1 節「W1 怎麼切欄位」（F 那一題的本文；使用者以「照推薦」選 F1） | 第 2 節 |
| 「有哪些武器的定義」和「身上帶什麼」是兩件事；身上帶什麼由 I1 的裝備欄（「身上」）表示 | #384 第 3.1 節；#382 第 3.1、7 節；`v8-arch-gyo2-save-loadout-rules` | 決策點 B |
| 物品定義 `items/<item>/item.json` 以路徑引用 `weapon.json`，W1 的格式 I1 不改 | #382 `inventory-equipment-research.zh-Hant.md:136`、`:144` | 第 3.1 節 |
| `weapon.json` 的數值之後由使用者自己改 | `v8-arch-gyo2-weapon-switch-j`（「先這麼做後面要改我可以自己來。」） | 決策點 A |
| 路線 (A)：核心 PvP 是回歸基準，結果逐位元一致，用權威 digest 的 A/B 證明 | `v8-arch-gyo2-object-pvp-route-a`；#367 第 5 節 | 第 6 節 |

### 0.2 批次表那一列的另一半已經做完

批次表 `:90` 的 W1 寫了兩半：武器數值資料化，和素材資料夾結構。**資料夾結構那一半已在 #381（`v8-arch-gyo2-weapon-model-apply`，`ba02aa57` 合進 `gyo2`）做完**，這一批不再做。照 `8f8dfa3e` 的 `gyo2` 查：

| 批次表要的 | 現況 | 證據 |
|---|---|---|
| 3 個 FBX 搬到 `models/` | `characters/player/models/Player_V20.fbx`、`weapons/nailer_v2/viewmodel/models/Nailer_FPS.fbx`（原 `Nailer1_FPS.fbx`）、`weapons/nailer_v2/world/models/Nailer_TPS.fbx`（原 `Nailer2_TPS.fbx`） | `git ls-files assets/object_fps_pvp`；dev_log `2026_11_28_gyo2_weapon_model_apply.zh-Hant.md:14` |
| catalog 只改 `path`、AssetId 不改 | 已改（行號已移到 `asset_catalog.json:80`、`:105`、`:113`） | 同上 dev_log「catalog」段 |
| `ClientWorld.cpp:2027` 的路徑與 `LoadViewmodel` 寫死的檔名 | 已拿掉：`LoadViewmodel` 經 catalog 讀（`ClientWorld.cpp:2130-2150`），檔裡沒有 `.fbx` 字串（`grep -n '\.fbx' ClientWorld.cpp` 零命中；正例：同一個 grep 在 `asset_catalog.json` 命中 10 行） | `games/object_fps_pvp/src/client/ClientWorld.cpp` |
| `assets.zh-Hant.md` 第 2、3 節、資料夾擴充四條、`arms/animations/`、`Draw`／`Hide` 規則 | 已寫：第 2 節的樹（`arms/animations/` 在 `:33`）、第 3.1 節第 1～5 條 | `docs/object_fps_pvp/assets.zh-Hant.md:20-104`（第 3.1 節第 1～5 條在 `:97-101`） |

所以這一批只做**武器數值資料化**。批次表 `:90` 那一列由主會話更新（本卡不改批次表與 HANDOFF）。`assets.zh-Hant.md` 這一批仍要改一點：第 2 節的樹與第 3 節的表加 `weapon.json`（第 4 節）。

### 0.3 結論

**前提：這是作者能處理的**（遊戲層的資料契約；Engine 只讀 JSON、算 hash，不改 Engine，不碰 Kernel）。

1. 新增武器定義檔 `assets/object_fps_pvp/weapons/nailer_v2/weapon.json`（version 1），只有 `rules`：6 個欄位，值＝現在 `CombatRules` 的預設值。
2. 武器定義是遊戲的內容，不是模式的設定：新增安裝清單 `weapons/weapons.json`（照 `maps/arenas.json`），列出裝了哪些武器定義；模式配置不動（決策點 B）。
   I1 之前沒有「身上」的資料，所以清單只能列一把、每個玩家都拿它；這是 I1 之前的暫時限制，I1 改成從「身上」決定拿哪把時拿掉（第 3.2 節）。
3. 程式：`sim::CombatRules` 拆出 `sim::WeaponRules`（6 欄）；`GameContent`、`GameRules` 帶裝了的武器定義（張數不寫死）；`UseWeapons`、`JudgeShots`、`FreshCombat`、換彈動畫的起點、Client HUD 的彈匣上限改讀武器。`ShotDamage` 改成同時收武器與 `CombatRules`。
4. `rulesDigest` 改成收武器定義的值（標籤 `rules/2` → `rules/3`），值會變；它不在每一幀的 digest 裡，A/B 不受影響，另用 probe 確認讀到的值和舊預設相同（第 6.1 節）。
5. 所有值不變，所以核心 PvP 的權威 digest 與 report 逐位元相同是預期，A/B 驗證。

---

## 1. 成熟方案（源碼）

| 對照 | 看到的 | 位置 | 這一批怎麼用 |
|---|---|---|---|
| lightyear FPS 範例 | 武器的時序狀態 `.replicate().predict()`，開槍冷卻用「上次的 tick」算 | `lightyear/examples/fps/src/protocol.rs:167`、`shared.rs:200-223`（#384 第 1 節查的） | 現在的 `PlayerCombat` 已是這個形；W1 只改「冷卻幾秒」從哪裡讀 |
| Bevy 生態、flecs 的背包範例 | 物品定義是資料，實例是實體上的 component | flecs `examples/cpp/game_mechanics/inventory_system/src/main.cpp:279-281`（#384、#382 查的） | W1 只做「定義是資料」；實例（武器實體）是 I1 |
| GYO 自己的規則表 | `movement`、`damage` 是「一種規則一個檔」，模式檔以種類列出，讀完的值進 `rulesDigest`；值的雜湊經 `HashValue`，不比檔案的位元組 | `src/world/Modes.cpp:144-170`、`:187-207`；`world/ContentHash.hpp` 數值檔照同一條路（讀成值、`HashValue` 進 `rulesDigest`）；不同處：武器定義是遊戲內容，照 `maps/arenas.json` 的安裝清單列，不經模式的 `rules` |
| Unreal Lyra 的 `WeaponInstance`／EquipmentDefinition | 武器數值在定義資產上 | 本機沒有源碼，**未確認**（#382 第 11 節同樣標未確認） | 不當依據 |

**共同點**：武器的數值是武器定義（資料）的一部分，不是模式或角色的常數。**這一批和別家不同的地方**：沒有。

---

## 2. 欄位分類

判準：**換一把槍，這個值會不會跟著換？** 會 → 武器定義。

| 欄位（現在 `CombatRules.hpp:20-32`） | 去哪 | 依據 |
|---|---|---|
| `shotDamage`、`maximumShotDamage` | `weapon.json` 的 `rules` | 每把槍不同（#384 J 表：AK 與 Nailer 不同） |
| `shotRange` | 同上 | 同上 |
| `magazineCapacity`、`cooldownSeconds`、`reloadSeconds` | 同上 | 同上 |
| `headPermille`、`bodyPermille`、`legPermille` | 留在 `CombatRules`（程式的預設） | 部位倍率歸肢體傷害批 G6（部位資料化 (1c)），這裡不搶（#384 第 3.1 節） |
| `maximumHp`、`respawnSeconds` | 留在 `CombatRules`（程式的預設） | 生命規則，不是武器的；搬進資料是別的批 |

`CombatRules` 這個名字留著：剩下的是生命與部位倍率，仍是「戰鬥規則」；G6 會再動它，現在改名多一次搬動。

---

## 3. 新格式

### 3.1 武器定義 `weapons/<weapon>/weapon.json`（version 1，新）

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
  }
}
```

- 位置：武器資料夾的最上層（`assets.zh-Hant.md` 第 2 節「定義放在對象資料夾的最上層」；檔名就是 schema 名，第 3 節）。
- 傷害的單位是點數，讀進來 ×1000 成 milli-points，必須是整數 milli-points（照 `damage_rules.json` 的 `points_per_metre`，`src/sim/DamageRules.cpp:30-36`）。
- `cooldown_seconds` 寫 `1.0 / 6.0` 的最短往返十進位 `0.16666666666666666`。Json 模組用 fast_float 解析（`engine/modules/json/src/adapters/fast_float/DecimalToDouble.cpp:14`，正確捨入），讀到的 double 和 `1.0 / 6.0` 逐位元相同；測試直接比。
- `rules` 包一層：#384 的換槍批在同一層加 `hide_seconds`、`draw_seconds`、`automatic`；I1 之後若有非規則的欄位（兩個視角的索引，見決策點 C）放在 `rules` 外，不混在一起。
- 每個欄位必填（決策點 A）。讀檔錯誤：不是 version 1、少欄位或型別不對、傷害不是 0 以上的整數 milli-points、`maximum_shot_damage` 小於 0、`shot_range`／`reload_seconds`／`cooldown_seconds` 不是有限正數、`magazine_capacity` 不是 1 以上的整數。錯誤訊息帶檔名與欄位名（照 `LoadModes` 的寫法）。
- catalog 加一列：`{"id": "object_fps_pvp.weapon.nailer_v2.definition", "type": "text", "path": "weapons/nailer_v2/weapon.json"}`。`object_fps_pvp.weapon.nailer_v2` 這個 id 已經是第一人稱定義檔（`asset_catalog.json:101`），AssetId 是契約、不改（`assets.zh-Hant.md` 第 5 節），所以新的列另取一個 id。安裝清單以路徑引用它（和 `rules/*.json` 相同：列在 catalog、依路徑讀）；清單 `weapons/weapons.json` 本身也加一列 `object_fps_pvp.weapons`（照 `object_fps_pvp.arenas`，`asset_catalog.json:4`）。

### 3.2 武器的安裝清單 `weapons/weapons.json`（version 1，新）；模式配置不動

```json
{
  "version": 1,
  "weapons": ["nailer_v2/weapon.json"]
}
```

- 照 `maps/arenas.json`（`PvpWorld.cpp:1051-1057` 讀它、`sim::ParseArenaList`）：路徑相對 `weapons/`，順序就是讀進來的順序。
- 讀檔：`LoadGameContent` 讀清單、讀每個 `weapon.json`，放進 `GameContent::weapons`（`std::vector<sim::WeaponRules>`，張數不寫死）。壞路徑（空段、`..`、`\`、`:`、絕對路徑）、同一路徑兩次、檔讀不到、解析失敗都是讀檔錯誤，訊息帶清單與檔名。
- **模式配置不加 `weapons`**（決策點 B）：模式不列「這個模式有哪些武器」，也不列起始裝備（`v8-arch-gyo2-save-loadout-rules`）。`core_pvp.json`、`sandbox.json` 不改。
- **I1 之前的暫時限制（決策點 B）**：現在沒有「身上」的資料，玩家拿哪把只能由程式決定。做法：
  - 清單只能列一把；零把或兩把以上是讀檔錯誤（`"until the loadout batch (I1), exactly one weapon is installed"`）。
  - 「拿著的那把」只從一個函式拿：`const sim::WeaponRules& HeldWeapon(const GameRules&)`（回傳 `weapons[0]`）；`UseWeapons`、`JudgeShots`、`FreshCombat`、換彈動畫、HUD 都呼叫它，不直接寫 `weapons[0]`。
  - 函式的註解與清單的讀檔錯誤都寫「I1 拿掉」。
- **I1 怎麼拿掉**：I1 給每個玩家放「身上」的裝備（進場時由 Client 存檔傳給 Match），裡面的武器以 `weapon.json` 的路徑（或之後的 id）指到 `GameRules::weapons` 的一張。那時：
  1. 刪掉「只能一把」的讀檔錯誤（清單可以列任意張）；
  2. `HeldWeapon(const GameRules&)` 換成從玩家的裝備找那張定義，五個呼叫處跟著換參數；
  3. 新玩家「身上」是空的（沒有預設裝備），I1 定空手時 `UseWeapons` 怎麼走。
  W1 留給 I1 的只有這兩處（一個檢查、一個函式），不留別的「一把」的假設：`GameRules::weapons` 與它的 `HashValue` 都對任意張成立。
- **權威 hash 不依賴張數**：W1 不在玩家身上加任何武器的欄位（`PlayerCombat` 不動），每一幀的權威 digest 和 W1 前一樣；武器定義只進 `rulesDigest`，雜湊逐張走過清單（第 3.4 節），一張或 N 張都一樣算。

### 3.3 程式

| 處 | 改成 |
|---|---|
| `sim/CombatRules.hpp` | 新增 `struct WeaponRules`（6 欄，`operator==`）與 `ParseWeaponRules`（`sim/WeaponRules.hpp/.cpp`，照 `MovementRules` 的檔案切法）；`CombatRules` 只剩 `maximumHp`、三個部位倍率、`respawnSeconds` |
| `ShotDamage` | `ShotDamage(const WeaponRules&, const CombatRules& rules, HitPart, targetHp)`：`shotDamage`、`maximumShotDamage` 讀武器，倍率讀 `rules`（參數名不改，`pvp-head-multiplier-ignored` 的 find 照舊命中） |
| `world/PvpWorld.hpp/.cpp` 的 `GameContent`、`LoadGameContent` | 加 `std::vector<sim::WeaponRules> weapons`；讀 `weapons/weapons.json` 與每個 `weapon.json`（第 3.2 節）；把它交給 `LoadModes` |
| `world/Modes.hpp/.cpp` | `LoadModes` 多收裝了的武器（照它收 `arenas`、`combat` 的方式）；`RulesDigest` 收武器（第 3.4 節）；模式檔的格式不變 |
| `world/Components.hpp` 的 `GameRules` | 加 `std::vector<sim::WeaponRules> weapons`（從 `GameContent` 複製）；`GameRulesOf` 填它；加 `HeldWeapon(const GameRules&)`（I1 之前的暫時函式，第 3.2 節） |
| `world/PvpWorld.cpp` | `UseWeapons`（`:442-468`）、`JudgeShots` 的射程（`:474`）與傷害、`FreshCombat`（`:592-598`）、換彈動畫的起點（`:1388`）讀 `HeldWeapon` |
| `client/ClientWorld.cpp:1061` | HUD 的彈匣上限讀 `HeldWeapon` |
| `world/ContentHash.hpp/.cpp` | 加 `HashValue(Hasher&, const WeaponRules&)`；`CombatRules` 那個少 6 欄 |
| `world/Modes.hpp:11-12` 的註解 | 「combat rules are still the game's defaults」改成只說生命與部位倍率 |

`GameContent::combat` 照舊是程式的預設值（只剩生命與部位倍率）。

### 3.4 比對值 `rulesDigest`

- 組成：模式（id、組、arena）＋ `movement` ＋ `damage` ＋ **裝了的武器：張數＋每張的 `WeaponRules`（安裝清單的順序）** ＋ `CombatRules`（剩下的欄位）。武器定義是遊戲共用的，每個模式的 `rulesDigest` 都收同一份；一端多裝或少裝一把也擋得下。
- 標籤 `gyo.object_fps_pvp.rules/2` → `rules/3`：組成變了。**值會變**；舊建置的 Client 連新建置的 Match 會判成「規則不同」，這是對的（兩邊讀的格式不同）。
- 不保留舊的位元組順序：舊順序是武器欄與生命欄交錯（`ContentHash.cpp:50-62`），要一模一樣就得把兩個型別拆開交錯著雜湊，等於讓雜湊綁住舊的結構。
- `rulesDigest` 不在每一幀的權威 digest 裡（`GameRules`、`MatchInfo`、`ActiveMode` 的 `HashValue` 都是空的：`PvpWorld.cpp:109-110`、`GameplaySets.cpp:10`），也不在 A/B 腳本的 `report` 行裡（`CorePvpScript.cpp:503-516`、`:557-567`）。所以 A/B 照樣要求完全相同；值的改變另由第 6.1 節的 probe 交代。

---

## 4. 文件

- `docs/object_fps_pvp/assets.zh-Hant.md`：第 2 節的樹在 `weapons/` 下加 `weapons.json`（武器的安裝清單），`weapons/<weapon>/` 那一行寫 `weapon.json`（武器定義：規則數值）；第 3 節的「定義」那一列加 `weapon.json`；開頭的「更新」行。第 6 節（`test_asset_catalog.py`、`RETAINED`）不動：那個守衛在 `gyo2` 上沒有，#381 已記下不整理。
- `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md:20`（產品自己的資料那一列）加 `weapons/*/weapon.json`。
- `world/Modes.hpp` 開頭的格式說明不加武器（模式不管武器）；`PvpWorld.hpp` 的 `GameContent` 註解寫安裝清單。
- 模式配置宣告 `mode-config-declaration.zh-Hant.md:181`（「之後 W1 加 `weapons`」）與 `:265`（W1 那一列）：決策點 B 選 (B1) 時，這一批同一變更改寫成「武器定義是遊戲內容的安裝清單，模式不列」，並註明出處 `v8-arch-gyo2-save-loadout-rules`；選 (B2) 時不改。
- `docs/architecture/target/v2/README.md` 加這份宣告的連結。
- dev_log：實作時和該批同一個變更提交（`docs/dev_logs/2026_11_29_gyo2_weapon_data.zh-Hant.md`）。
- 不改：批次表、HANDOFF（主會話寫）。

---

## 5. 不碰的範圍

- **Kernel**（`engine/kernel/`、`include/engine/kernel/`）：#387 在改。這一批只用現有的 `Hasher`。
- **換槍與 `ActiveItem`**（#384）：不加 `hide_seconds`、`draw_seconds`、`automatic`、`select`、`Fire` hold；`PlayerInput` 與它的 codec（版本 3）不動；不加 AK 的素材與定義；`kViewmodelWeapon` 與 `LoadViewmodel` 不動（#384 第 4.3 節拿掉它）；第三人稱的槍（`presentation.json` 的 `weapon`）不動。
- **背包與裝備欄**（I1）：不加 `items`、`Item`、`Magazine`、`WeaponTiming`、`ItemIn`；`PlayerCombat` 的欄位不動（彈藥與時序仍在玩家上）。
- **存檔、商人、新玩家沒有預設裝備**（`v8-arch-gyo2-save-loadout-rules`）：不做。W1 之後每個玩家照舊拿著射釘槍、彈匣滿（現有行為，A/B 要求不變）；改成由「身上」決定、新玩家空手，是 I1 與之後的批。
- **部位倍率、生命規則**：不搬進資料（G6 與之後的批）。
- **素材檔**：不搬、不改任何 FBX、PNG（第 0.2 節：#381 已做完）。
- **網路**：沒有 component、resource、message、input 的登記或 Codec 改動；`MatchInfo` 的 wire 不變（只有 `rulesDigest` 的值變）。
- **Engine**：不改。

---

## 6. 核心 PvP 不變的證明、測試、突變

### 6.1 A/B（權威 digest）與 probe

照 #379 第 6.1 節：主 checkout `build/evidence/gyo2-weapon-model-apply/ab.py` 複製到 `build/evidence/gyo2-weapon-data/`（`gyo_object_fps_pvp_core_script --report --check`）。

| 項目 | 方法 | 判定 |
|---|---|---|
| 權威 digest（每一幀，位置、命中、HP 都在裡面） | base＝這一批最後合進來的 `gyo2` commit，head＝改後；同一台 macOS 建兩次、跑同一支腳本，逐位元組比 | 完全相同 |
| coverage 行 | 同上（`fire`、`reload`、`landing` 等，`CorePvpScript.cpp:352`、`:386`） | 完全相同 |
| report（net 的登記與決策資料） | 同一支程式的 `report` 行 | **完全相同**（沒有登記、Codec 的改動） |
| 讀到的武器值 | probe（照 #381 的 `digest_probe/`：借 core script 的編譯與連結命令）：head 印 `LoadGameContent` 的 `weapons[0]`（唯一的一張）6 欄（`%a` 十六進位浮點）、base 印 `CombatRules{}` 的同 6 欄，兩邊逐位元比；兩邊各印 `rulesDigest` | 6 欄完全相同；`rulesDigest` 兩邊不同（預期，第 3.4 節），寫進 dev_log |
| Linux | 同上，在 Linux 主機 | 完全相同。**建議做**（上段的資料格式），使用者說主機可用時跑；沒跑就寫未跑 |

#387 若在這一批之前合進 `gyo2`：這一批 `git merge origin/gyo2` 之後重跑 A/B，base 換成合進來的那個 commit（Kernel 的改動不能算到這一批的頭上）。

證據放主 checkout `build/evidence/gyo2-weapon-data/`。

### 6.2 測試（外部可驗；本機＋L1 三平台）

- **既有測試不改期望值**。用到武器 6 欄的測試只改「從哪裡讀這個值」，斷言照舊：
  - `tests/object_fps_pvp/RulesTests.cpp:219-233`（`ShotDamage` 的期望值 25 000／50 000／18 750 不變；`ShotDamage` 多收一個 `WeaponRules`）；
  - `world/WorldTestSupport.hpp:410-413`、`world/WorldTests.cpp`（`:45`、`:199`、`:274`、`:382`、`:495`、`:811`）、`world/DoorTests.cpp:145`、`world/InteractionTests.cpp:169`、`script/CorePvpScript.cpp:270`、`:352`；
  - 讀的是出貨內容的測試（`CorePvpScript` 用 `LoadGameContent(PVP_CONTENT_ROOT)`，`:116`）改讀內容裡的武器，不讀程式的值（決策點 A）。
- 新測試：
  - `ParseWeaponRules`：出貨的 `weapon.json` 讀出 6 欄，`cooldownSeconds == 1.0 / 6.0`（逐位元）等於舊的預設；第 3.1 節每一種讀檔錯誤一案。
  - 安裝清單：讀到、順序照檔；不是 version 1、`weapons` 不是陣列、陣列裡不是字串、同一路徑兩次、壞路徑（空段、`..`、`\`、`:`、絕對路徑）、檔讀不到、檔解析失敗都被拒；零把、兩把被拒（I1 之前的暫時限制，I1 連同這兩案一起改）。
  - 模式：模式檔寫 `rules.weapons` 是「不認得的種類」（既有的錯誤，加一案確認模式不收武器）。
  - 比對值：武器 6 欄各改一個值，`rulesDigest` 都變；張數不同（直接造兩張的 `GameContent` 交給 `RulesDigest`，不經安裝清單的暫時限制）也變；`CombatRules` 剩下的欄位照舊（既有的 `legPermille` 那一案，`ModeTests.cpp:105-107`）。
  - 行為：兩個臨時 content 資料夾裝不同的 `weapon.json`（彈匣 12 與 3、冷卻、換彈、射程、傷害），World 裡開槍、換彈、射程外、傷害照各自的表（照 `world/WorldTestSupport.hpp` 的 `ModeFolder` 造資料夾）。
- 命令：本機 preset `test`，`object_fps_pvp.*` 全部；L1 三平台由 PR 的 dispatch 跑。

### 6.3 相關突變（D184：新的、find 在改動範圍、殺它的測試被改）

- **新增**（約 10 個）：`weapon.json` 的版本檢查；整數 milli-points 檢查；`magazine_capacity` 的下限；`UseWeapons` 的彈匣、冷卻、換彈改讀程式的值（不讀表）；`JudgeShots` 的射程與傷害不讀表；`FreshCombat` 的彈匣不讀表；`rulesDigest` 不收武器或不收張數；安裝清單「只能一把」拿掉；同一路徑兩次不檢查；`HeldWeapon` 改成不讀表。
- **find 會變的既有條目**：照實作後的程式查一次（`git grep` 每一條 find，零命中的改寫）。已知：`pvp-head-multiplier-ignored`（`CombatRules.cpp`，參數名不改就不變）、`pvp-cooldown-ignored`（`PvpWorld.cpp`，`now >= next.nextShotTick` 不變）。
- 只跑上面這些與殺它們的測試被改到的；整條線的完整重跑不在這一批（D184）。

### 6.4 §14.4 判定

| 項目 | 判定 |
|---|---|
| 要改判定的測試 | **沒有**。第 6.2 節列的既有測試只換「值從哪裡讀」（API 換了），期望值、條件、容差、skip、執行對象都不變 |
| 受入判定或 Design Invariants 的守衛 | **不改**。A/B 腳本（核心 PvP 的受入判定）不改判法；`CorePvpScript.cpp` 的 coverage 條件照舊（`:352` 仍是「換彈後彈藥等於彈匣上限」，上限改從內容讀） |
| 刪除或合併的測試 | 沒有 |
| 突變 | 第 6.3 節；沒有要拿掉的條目 |

所以不需要 §14.4 的 1～5 說明與另外的驗證者。實作時若發現非改期望值不可，就停下回報（第 8 節）。

---

## 7. 和並行的卡會不會碰到同一批檔、合併順序

2026-11-29 查各分支對 `origin/gyo2`（`8f8dfa3e`）的差異（`git diff --name-only origin/gyo2...origin/<branch>`）。

| 卡 | 現況 | 會重疊的檔（這一批改的 × 那張卡改的） |
|---|---|---|
| **#387** Kernel 通用 Relationship（`claude/gyo2-kernel-relationship-general`，draft） | 只有宣告；計畫改的是 Kernel 與 transform、physics_3d、rollback 的測試；宣告寫明 `object_fps_pvp.*` 不改程式（宣告 `:392`） | **沒有程式的重疊**。文件：`docs/architecture/target/v2/README.md`（各加一行，相鄰） |
| **#384** 換槍（`claude/gyo2-weapon-switch`，draft，宣告修訂中） | 分支改了宣告、`LICENSES/SOURCES.zh-Hant.md:14-17`、`games/object_fps_pvp/docs/porting-inventory.zh-Hant.md` | `SOURCES.zh-Hant.md`（這一批改 `:20`，相鄰列）。實作排在 I1 之後，**建在這一批上面**：它在 `weapon.json` 的 `rules` 加欄位、加 AK 的定義（#384 第 3.1、4.1 節寫在 `sandbox.json` 的 `weapons`；照 `v8-arch-gyo2-save-loadout-rules` 主會話已要它改成「裝備從哪裡來不寫死」，若這一批選 (B1)，AK 改成加進安裝清單，且要等 I1 拿掉「只能一把」），所以這一批先合 |
| **#372** 頭頂 UI（`claude/gyo2-overhead-ui-f702b2`，draft，**已實作到第 5 步**） | 改了 `sim/CombatRules.hpp/.cpp`（`ChooseShotOutcome` 的 `WorldHitCandidate`）、`world/PvpWorld.cpp`（`JudgeShots`）、`world/Components.hpp`、`client/ClientWorld.cpp`、`RulesTests.cpp`、`docs/mutations.json`、`asset_catalog.json`、`modes/sandbox.json`（`sets` 加 `targets`）、`README.md` | 同一批檔，但改的地方不同：`CombatRules.hpp` 這一批改上面的 struct，#372 改下面的射擊結果；`JudgeShots` 這一批只改射程與傷害讀哪裡（`:474` 與 `ShotDamage` 那行），#372 改世界命中的候選；`sandbox.json` 這一批選 (B1) 就不改（選 (B2) 才改 `rules`，#372 改 `sets`）。都是幾行的鄰接改動 |
| #381 後續（`claude/gyo2-weapon-model-apply-4230d1`） | PR 已合併；分支對 `gyo2` 沒有新差異 | 沒有 |

**建議的順序**：

1. #372 若先合：這一批在實作前或中途 `git merge origin/gyo2`（不 rebase），照上表解衝突，A/B 的 base 換成合進來的 commit。
2. 這一批先合也可以：#372 那邊 merge 時衝突在同樣的幾處。兩者誰先都行，由主會話依核准時間排。
3. 這一批合併後，#384 在它上面做；I1 讀 `GameRules::weapons`，並拿掉第 3.2 節的兩處暫時限制。
4. 為了讓衝突小：這一批不順手整理上表那些檔的其他地方。

---

## 8. 批次

```
v8-arch-gyo2-weapon-data（一個 PR，開向 gyo2；這份宣告的 draft PR 接著放實作）
├─ 第 1 步｜Opus/high  ｜上段｜格式與讀取：weapon.json v1、安裝清單 weapons.json、WeaponRules、GameContent／GameRules／HeldWeapon、
│                              五處讀值、rulesDigest、catalog、assets 文件、測試、突變表
├─ 第 2 步｜Opus/medium｜下段｜A/B＋probe（macOS；Linux 看主機）、相關突變、dev_log、本宣告的實作結果
└─ 第 3 步｜Opus/high＋Fable/high｜審查：設計審查（Opus/high）、純粹的 Code Review（Fable/high，只給 git 範圍）、處置、dispatch 三平台 L1
```

| 步 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 |
|---|---|---|---|---|
| 1 | **上段**：資料格式（新的武器定義檔、武器的安裝清單）與內容比對值 | Opus／high（本卡） | Opus／high（設計審查）；純粹的 Code Review Fable／high | Opus／high |
| 2 | 下段（執行與紀錄）；檢驗上段的成果，不用小模型 | Opus／medium | — | Opus／high |
| 3 | 審查與處置 | 處置 Opus／high | 同第 1 步 | Opus／high |

- 除純粹的 Code Review 的 Fable，模型都不超過主會話（Opus）。Fable 不能用時用 Opus，報告寫明。
- **時間**：第 1 步約 4 小時；第 2 步約 2 小時（建兩次＋probe＋突變）；第 3 步約 2 小時。超過 1.5 倍就停下回報。
- **停下回報的條件**：
  1. A/B 的權威 digest、coverage 或 report 有任何一行不同；probe 的 6 欄有任何一欄不同。
  2. 有既有測試的期望值非改不可（第 6.4 節）。
  3. 要動第 5 節「不碰」裡的東西才做得下去（Kernel、`PlayerInput`、`PlayerCombat` 的欄位、viewmodel 的讀法、素材檔）。
  4. #372 或 #387 合進 `gyo2` 後，衝突超出第 7 節列的地方。
  5. 決策點的答案改變第 2 節的分類或第 3 節的格式。

---

## 9. 要使用者決定的點

只列兩份文件不一致、或不照現有慣例的。

| # | 問題 | 選項 | 推薦 | 證據 |
|---|---|---|---|---|
| **A**（不照 `MovementRules` 的慣例） | `WeaponRules` 在程式裡留不留預設數值 | **(A1) 不留**：6 欄在 `weapon.json` 都必填，struct 的初值是 0；測試要數值時讀出貨內容，或自己寫一份 `weapon.json` (A2) 留：struct 的初值＝現在的數字（照 `MovementRules.hpp:12-19`），測試照舊用 `WeaponRules{}` | **(A1)**。機制：J 已定「之後由使用者自己改 `weapon.json`」；留著預設值就有兩份數字，使用者改了檔以後，程式裡的那份還是舊值，讀出貨內容的測試（`CorePvpScript.cpp:352`：換彈後彈藥＝上限）會用錯的那份去比，改數值就讓測試失敗。取捨：測試要多寫一行「從內容讀」或一份臨時檔；`MovementRules` 留預設是因為它有選填欄位（`movement_speed` 等），武器沒有選填欄位 | `v8-arch-gyo2-weapon-switch-j`；`sim/MovementRules.hpp:12-19`；`tests/object_fps_pvp/script/CorePvpScript.cpp:116`、`:270`、`:352` |
| **B**（已核准的 #367 和 2026-11-29 的存檔與裝備規則不一致） | 武器定義放在哪裡；I1 之前玩家拿哪把 | **(B1) 武器定義是遊戲內容**：安裝清單 `weapons/weapons.json`（照 `maps/arenas.json`），模式配置不提武器；I1 之前清單只能列一把、每個玩家拿它（一個讀檔錯誤＋一個 `HeldWeapon` 函式，I1 拿掉，第 3.2 節）；同一變更改寫 #367 `:181`、`:265` (B2) 照 #367：模式的 `rules.weapons` 列「這個模式有哪些武器定義」，I1 之前只能列一把 (B3) 不要清單：`LoadGameContent` 掃 `weapons/*/weapon.json` | **(B1)**。機制：模式列出的清單就是「這個模式只認得這些武器」，玩家「身上」帶了清單外的武器就不能用，等於模式限制能帶什麼，違反 `v8-arch-gyo2-save-loadout-rules`；(B1) 讓「有哪些定義」（遊戲內容）和「身上帶什麼」（I1 的存檔）分開，模式兩邊都不管。(B3) 靠資料夾在不在決定裝了什麼，和 arena 的明確清單不同，順序也要另外排。權威 hash：三案都不在玩家身上加欄位、`rulesDigest` 逐張雜湊，都不依賴張數。取捨：(B1) 推翻 #367 的 W1 列（已核准的文件），所以交使用者決定；I1 之前不能先裝 AK（#384 的 AK 本來就在 I1 之後） | `v8-arch-gyo2-save-loadout-rules`；`v8-arch-gyo2-authority-hash-not-fixed-needs`；`mode-config-declaration.zh-Hant.md:181`、`:265`；`PvpWorld.cpp:1051-1057`；#382 `inventory-equipment-research.zh-Hant.md:143-144` |
| **C**（兩份文件不一致） | `weapon.json` 現在寫不寫兩個視角的索引（第一人稱、第三人稱定義檔的 id） | **(C1) 不寫**：W1 只有 `rules`；換槍批讀它們時再加（#384 第 4.3 節拿掉 `kViewmodelWeapon` 的那一步） (C2) 現在寫，但 Client 照舊用 `kViewmodelWeapon`，I1／換槍批之前沒人讀 (C3) 現在寫，Client 也改成從拿著的那把讀第一人稱與第三人稱（拿掉 `kViewmodelWeapon`） | **(C1)**。武器模型研究第 5.2 節寫「W1：規則數值、兩個視角檔的 id」，#384 第 3.1 節寫「W1 只搬現有的欄位」。機制：(C2) 放一份沒人讀的資料，錯了也沒有測試發現；(C3) 把換槍批的 Client 改動搬進來，W1 不再只是「規則從哪裡讀」，而且和 #384 第 4.3 節重疊。取捨：換槍批要多改一次 `weapon.json` 的格式（加欄位，不改舊欄位；version 照舊或 +1 由那一批定） | `weapon-model-research.zh-Hant.md:179-184`；#384 第 3.1、4.3 節；`ClientWorld.cpp:2123`、`:2346` |

卡片自己判、不交決定的（使用者可推翻）：

- `rulesDigest` 的值變、標籤 `rules/3`，不保留舊的位元組順序（第 3.4 節）。
- 新 catalog id `object_fps_pvp.weapon.nailer_v2.definition`（`object_fps_pvp.weapon.nailer_v2` 已被第一人稱定義檔用掉，第 3.1 節）。
- JSON 的傷害寫點數、讀進來成 milli-points（照 `damage_rules.json`）；`rules` 包一層。
- `weapon.json` 不帶 `id`：安裝清單與 I1 的 `item.json` 都以路徑引用；要 id 的批再加。
- `CombatRules` 不改名；`ShotDamage` 的參數名不改。
- 批次表 `:90` 的「資料夾結構」那一半由主會話標成 #381 已做（本卡不改批次表）。

---

## 10. 沒查到、未確認的

- Unreal Lyra 的武器定義與 `WeaponInstance` 的欄位：本機沒有源碼，**未確認**。
- 有沒有別處造 content 資料夾（例如證據腳本寫的合成內容）而少了 `weapons/weapons.json`：repo 內只有出貨內容與測試裡的 `ModeFolder`；主 checkout `build/evidence/` 下的腳本未逐一查，實作時 `grep 'arenas.json'` 一次。
- #372 合併時 `JudgeShots` 的最終樣子：照它分支的 `c7fa90f4` 看，之後若再改，第 7 節的衝突範圍以合併時為準。
