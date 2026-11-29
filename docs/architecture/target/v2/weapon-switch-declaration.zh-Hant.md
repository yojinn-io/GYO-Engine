# 換槍：事前宣告（`v8-arch-gyo2-weapon-switch`）

任務卡「武器模型分檔的套用」接著做的第二批。2026-11-29 寫，同日照使用者的 U2 決定改寫。

這一階段只寫事前宣告、交使用者核准；核准前不寫實作程式。作者 Opus 5.5／high。

屬上段：會改輸入、網路協議（`PlayerInput` 的 codec）、權威資料（新的 component）、資料格式（武器定義、模式配置）。

**排序：這批排在兩批之後**（HANDOFF `v8-arch-gyo2-inventory-u2-kernel-relationship` (3)）。

- ① Kernel 通用 Relationship：`v8-arch-gyo2-kernel-relationship-general`（#387）。
- ② I1：武器實體掛在玩家的裝備欄。
- ③ 這批：換槍，切換 `ActiveItem`。
- ④ 背包、容器、搜屍：I4 起。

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
- HANDOFF：
  - `v8-arch-gyo2-inventory-u2-kernel-relationship`
  - `v8-arch-gyo2-inventory-u3`、`v8-arch-gyo2-inventory-u4`、`v8-arch-gyo2-inventory-u4-search-budget`（`gyo2` 3d76bbfa 起）
  - `v8-arch-gyo2-weapon-system-split`
  - `v8-arch-gyo2-weapon-model-u1-folders`
  - `v8-arch-gyo2-weapon-model-draw-hide-emptyhand`
- 研究 #382：`inventory-equipment-research.zh-Hant.md`，分支 `claude/gyo2-inventory-research-d29919` 的 `960ef8b6`。用到第 3.1、3.3、4.1～4.3、5、7、10 節。
- 模式配置宣告第 6 節：`mode-config-declaration.zh-Hant.md:265`，W1 與 W3 `loadout_switch`。
- 批次表：`rebuild-batch-plan.zh-Hant.md` 第 90 行（W1／W2）。
- 前一批：`weapon-model-apply-declaration.zh-Hant.md`、`docs/dev_logs/2026_11_28_gyo2_weapon_model_apply.zh-Hant.md`。

base：`origin/gyo2` 的 `1e9b1b7d`（含 #381 的合併 `ba02aa57`）。

---

## 0. 前提與結論先講

### 0.1 用遊戲的例子

你在練習場拿著射釘槍（Nailer，主武器欄），按 `2`：

1. 第一人稱的射釘槍播 `Hide`，收下去。
2. 收完的那一刻，手上換成副武器欄的 Patchwood AK，播 AK 的 `Draw`，拿上來。
3. 拿好以前不能開槍、不能換彈。拿好以後照 AK 自己的數值打：傷害、射速、換彈時間都是 AK 的。
4. 彈匣本來就各在各的槍上（② 之後，`Magazine` 是武器實體的 component）。

對手在第三人稱看到：你手上的槍在「收完」那一刻從射釘槍變成 AK。按 `1` 換回去。死了重生，回到主武器欄。

核心 PvP 模式照舊只有射釘槍，沒有換槍（第 3.5 節 L）。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| 物品是實體。角色本身是 holder，身上的格子（主／副武器…）是裝備欄，用 `ItemIn{holder, slot}` 表示；`ItemIn` 建在 Kernel 的通用 Relationship 上。不做 `Loadout` 暫代 | `v8-arch-gyo2-inventory-u2-kernel-relationship` (1)(2) |
| 「目前拿哪一把」不是位置：玩家身上的 `ActiveItem{slot, since}`。`since` 是換槍開始的 tick，`Hide`→`Draw` 從它推算 | 研究 #382 第 3.3 節、第 5 節 |
| 換槍是每一步的輸入：`PlayerInput` 加 `std::uint8_t select`（0＝沒按） | 研究 #382 第 4.3 節 |
| 換槍＝舊武器 `Hide` 播完 → 換網格與片段來源 → 新武器 `Draw`；不另做換槍片段 | `v8-arch-gyo2-weapon-model-draw-hide-emptyhand` (2) |
| 切換是玩法組 `loadout_switch`：component 固定登記；核心 PvP 不開，就只有一把、不出現切換的 component | 模式配置宣告第 6 節（`mode-config-declaration.zh-Hant.md:265`） |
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
- W1 推薦先單獨做（第 3.1 節 F1）：它不依賴 ①②，可以和 ① 同時進行，而且 ② 的前置就是 W1。
- 第三人稱的握法歸武器（第 3.2 節 H1）。
- AK 做成全自動（第 3.3 節 I2）。
- 換槍只在練習場（sandbox）開（第 3.5 節 L1）。
- Engine 不改：剛體網格的零件照節點擺，renderer 已支援（`Pipeline3d.cpp:194-197`）。
- #382 的 U3、U4 已定，都是 (a)，和這份原本的假設一致（第 0.2 節）。
- 換槍不生成、不刪除物品，也不改 `ItemIn`：只改玩家身上的 `ActiveItem`，以及舊武器 `WeaponTiming` 的換彈中止。所以 U4 的防複製要求（物品操作的冪等、守恆）不經過這批的程式。第 5 節仍加一條守恆的確認：換槍前後，每把武器的 `ItemIn` 與總數不變。

**要使用者決定的**：F、H、I、J、K、L 六項（第 3 節）。每項都有推薦；照推薦核准時寫「照推薦」即可。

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
- 模式規則表有 `weapons`（W1）與 `items`（I1），兩者都進 `rulesDigest`。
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

| 選項 | 做法 |
|---|---|
| I1 | 半自動：一次點擊一槍，和 Nailer 一樣，開火輸入不改 |
| **I2（推薦）** | 全自動：`weapon.json` 的 `rules` 加 `automatic`；`PlayerInput` 的 `holds` 加 `Fire` 一位（按住）。`automatic` 的武器按住就照 `cooldownSeconds` 連發；Nailer 維持一次一槍 |

推薦 I2 的理由：

- AK 是自動步槍。半自動的 AK 和 Nailer 只差數值，換槍的意義小。
- 這批 `PlayerInput` 的 codec 本來就要升版（`select`），同一次加這一位，比之後再升一次便宜。

### 3.4 J：AK 的數值初值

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

### 3.5 L：哪些模式能換槍（新增的決策點）

模式配置宣告第 6 節已定：換槍是玩法組 `loadout_switch`，核心 PvP 不開。

| 選項 | 做法 |
|---|---|
| **L1（推薦）** | 只有練習場（`sandbox`）開 `loadout_switch`：裝備欄有主、副兩把（Nailer、AK）。核心 PvP 不動，只有射釘槍 |
| L2 | 兩個模式都開 |

推薦 L1 的理由：

- 照模式配置宣告的原意，核心 PvP 不出現切換的 component。
- 你要「在遊戲中看到 AK」，在練習場就能看到，第一人稱、第三人稱都有（兩個 Client 連進練習場）。
- 核心 PvP 的對戰規則不因為這批改變。

### 3.6 K：AK 的 `Charge` 片段（只有槍、0.533 s，推測是拉機柄）

| 選項 | 做法 |
|---|---|
| **K1（推薦）** | 照交付放進 repo、登記進 catalog，這批不播 |
| K2 | 不放 |

推薦 K1：

- 使用者說「照交付放」，之後的「空彈匣換彈」可能要用。
- 這批只有五個角色（idle、shoot、reload、draw、hide），沒有能接上 `Charge` 的時機。

---

## 4. 做法（照推薦 F1、H1、I2、J 表、L1、K1 寫；核准的選項不同時照它改）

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

**模式**：

- `sandbox` 的 `weapons` 與 `items` 加 AK，`sets` 加 `loadout_switch`。
- 起始裝備（副武器欄放 AK）寫在 ② 定的「起始裝備」資料裡，格式照 ②。
- 核心 PvP 不動。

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
  - `1`、`2`（數字鍵）選欄。
  - 滑鼠左鍵按下＝press `Fire`，按住＝hold `Fire`。
  - 滾輪這批不做。
- 研究 #382 第 7 節與 `animation-layers-ik-stance-research.zh-Hant.md:324` 要求「交換內容在同一段一起改」：G2 或 G6 在附近合併時，codec 版本跟它們一起升，不各升一次。

**權威資料**：

- 新 component `ActiveItem{slot, since}`，放在玩家身上。
  - 屬玩法組 `loadout_switch`：固定登記，組開著才放。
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
2. 收槍：`now < since + ticks(舊.hideSeconds)` 的期間不能開槍、不能換彈，`select` 不理。
3. 到 `since + ticks(舊.hideSeconds)` 那一步：目前的欄＝目標。
4. 拔槍：到 `since + ticks(舊.hide) + ticks(新.draw)` 為止，一樣不能開槍、不能換彈。
5. 開槍：`automatic` 的武器看 hold `Fire`，其他看 press `Fire`；冷卻、彈藥、傷害讀目前那一欄的武器。
6. 重生：目前的欄回到第 1 個武器欄。重生時補不補彈匣，是 ② 的規則，照 ②。
7. `JudgeShots`：傷害與射程讀「開那一槍時那一欄的武器」。開槍與判定在同一步，所以就是那一步的目前欄。

**內容比對**：

- 兩把槍的規則都在 `rulesDigest` 裡。
- Client 與 Match 的武器或數值不同時，照現有的 `ContentMismatch` 擋下來。

**預期的權威差異**：

- 練習場：多了 `ActiveItem`、`PlayerInput` 的欄位，digest 會變。
- 核心 PvP：`loadout_switch` 不開，沒有 `ActiveItem`。只有 `PlayerInput` 多一個 `select` 欄，而且永遠是 0。第 6 節證明核心 PvP 的狀態逐幀不變。

### 4.3 第 3 步：呈現（第一人稱、第三人稱）與擺放初值

**第一人稱**：

- `PresentationContent::viewmodels`：每把武器一個 `ViewmodelDefinition`，從 `weapon.json` 的視角索引讀。拿掉寫死的 `kViewmodelWeapon`。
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

- `docs/object_fps_pvp/assets.zh-Hant.md`：第 4.1 節的改動。
- `Modes.hpp` 檔頭註解：`loadout_switch`。
- dev_log。
- HANDOFF 由主會話記。

---

## 5. 測試（外部確認）

**換槍的規則**（world 測試，固定步長，練習場的配置）：

- 按 2 → 收槍期間開不了槍 → 收完目前的欄改變 → 拔槍期間開不了槍 → 拔完可以開。
- 換槍會中止舊武器的換彈。
- 兩把槍的 `Magazine` 各自扣。
- 重生回到第 1 個武器欄。
- `select` 指到空欄、或指到同一欄時不理。
- 持有的輸入不會重複換。
- 全自動按住會連發、照冷卻；Nailer 按住只開一槍。
- 核心 PvP 配置下，沒有 `ActiveItem`，`select` 不理。
- 守恆（U4）：反覆換槍、換槍中死亡與重生之後，每把武器的 `ItemIn` 不變，武器實體的總數不變。

**預測**（rollback 測試）：

- Client 預測的換槍和 Match 判定一致。
- 延遲下預測錯了、rollback 之後也一致。

**網路**（`network` 標籤，本機）：

- 對手的 Client 收到 `ActiveItem`，第三人稱換成 AK。
- 對手看不到別人的 `Magazine`（私人，照 ②）。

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
- 核心 PvP 也放了 `ActiveItem`。

---

## 6. 權威的證明（A/B）

base＝② 合併後的 `origin/gyo2`。

- **核心 PvP**：
  - `loadout_switch` 不開，只有 `PlayerInput` 多一個永遠是 0 的 `select`。
  - 先跑前一批的 `ab.py`：若 `PlayerInput` 的 hash 照「多一欄」改，每一幀的 digest 會變。
  - 這時改用投影 probe：每一幀投影出結果，逐幀逐位元比較，預期全部相同。
  - 比的是結果，照 U3 的要求：位置（`PlayerBody`）、命中（`ShotRecord`、`HitRecord`）、血量與生死（`PlayerCombat`），加上武器實體的 `Magazine`／`WeaponTiming`、`PlayerInput` 除了 `select` 以外的欄。
  - 門與交互（#374 7.3 (a)）改 `PlayerInput` 時用的是同一種證明；U3 也指定這種比法（`v8-arch-gyo2-inventory-u3`）。
- **練習場**：沒有可以逐位元比的基準（多了 `ActiveItem`），由第 5 節的規則測試與 rollback 測試確認。
- 不同時停下回報，不改測試、不調資料去湊。
- probe 放 `build/evidence/gyo2-weapon-switch/`，不進 repo。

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

## 8. 分批、模型與檔位

上段：輸入、網路協議、權威資料、資料格式。一個 PR、一條功能線，目標 `gyo2`，在 ①② 合併後開工。

| 步驟 | 內容 | 模型／檔位 |
|---|---|---|
| 1 | AK 素材與定義（第 4.1 節） | 實作 Opus／high（這張卡） |
| 2 | 權威、輸入、協議（第 4.2 節）＋world／rollback／network 測試 | 實作 Opus／high |
| 3 | 呈現與擺放初值（第 4.3 節）＋Client 測試 | 實作 Opus／high |
| 4 | 第 6 節的證明、相關突變、文件、dev_log | 檢證 Opus／high |
| 5 | 設計審查；純粹的 Code Review | 審查 Opus／high；純粹的 Code Review Fable／high |
| 6 | draft PR，手動 dispatch L1；使用者看畫面調擺放 | — |

- 第 2 步的時間點規則屬「決定性、容易錯」。照使用者 2026-11-19 的指示，xhigh 只用在調查，所以仍然 high，改用測試與突變守住。
- 本機只跑 CPU 建置、core script 與 network 測試。看畫面（第 6 步）要使用者在場，先問。
- 第 1 步的素材沒有 ①② 的依賴。使用者想早一點看到 AK 的檔進 repo 的話，可以提前，但畫面上要等第 3 步。

## 9. 未確認

- **②、① 的定案**：`ActiveItem` 的欄位、`select` 的位置、起始裝備的格式、裝備欄的名字（`primary`、`secondary`），都照 #382 的暫定名寫。① 與 ② 的宣告定案後照它們改。
- **U3、U4**：已定，都是 (a)（`v8-arch-gyo2-inventory-u3`、`v8-arch-gyo2-inventory-u4`，`gyo2` 3d76bbfa 起）。這份的假設不用改，不再是未確認。
- AK `Idle` 第 0 幀的錨點節點名，以及握把零件是哪個網格：第 4.3 節的初值要在第 3 步讀檔後才知道。
- AK 的 TPS 和 FPS 是同一個模型（51 個網格）。第三人稱每個對手多 51 個網格的成本沒量過；沒觀測到問題就不處理。
- Lyra 的 QuickBar／EquipmentDefinition 的細節：沒有源碼。
- J 表的數值是提案，沒有試打。
