# 換槍：事前宣告（`v8-arch-gyo2-weapon-switch`）

任務卡「武器模型分檔的套用」接著做的第二批，2026-11-29。這一階段只寫事前宣告、交使用者核准；核准前不寫實作程式。作者 Opus 5.5／high。屬上段：改輸入、網路協議（PlayerInput 與 PlayerCombat 的 codec）、權威資料、資料格式（模式配置、武器定義）。

出處：

- 使用者的原話：「Patchwood AK也要加到 repo 中，這個版本我想看到在遊戲中出現。第一人稱和第三人稱都要有。」（2026-11-29）
- 同日的四個選擇：「遊戲中按鍵換槍」「照交付放兩份」「先照 Nailer 的比例（推薦）」「我算初值，你看畫面調（推薦）」。
- 選 (b)：留在這張卡，#381 合併後開新的 PR。
- 主會話轉來「這個開始先寫宣告」，要求寫清楚四件事：和 W1 的關係、第三人稱的槍歸誰、輸入／協議／權威資料對照參考實作、已定的細節。
- HANDOFF：`v8-arch-gyo2-weapon-system-split`、`v8-arch-gyo2-weapon-model-u1-folders`、`v8-arch-gyo2-weapon-model-draw-hide-emptyhand`。
- 批次表：`rebuild-batch-plan.zh-Hant.md` 第 90 行（W1／W2）。
- 前一批的宣告與 dev_log：`weapon-model-apply-declaration.zh-Hant.md`、`docs/dev_logs/2026_11_28_gyo2_weapon_model_apply.zh-Hant.md`。

base：`origin/gyo2` 的 `1e9b1b7d`（含 #381 的合併 `ba02aa57`）。

---

## 0. 前提與結論先講

### 0.1 用遊戲的例子

你拿著射釘槍（Nailer），按 `2`：

1. 第一人稱的射釘槍播 `Hide`，收下去。
2. 收完的那一刻，手上換成 Patchwood AK，播 AK 的 `Draw`，拿上來。
3. 拿好以前不能開槍、不能換彈；拿好以後照 AK 自己的數值打：傷害、射速、彈匣、換彈時間都是 AK 的。

對手在第三人稱看到的是：你手上的槍在「收完」的那一刻從射釘槍變成 AK。按 `1` 換回去。射釘槍沒打完的子彈還在，每把槍各自記彈匣。死了重生：回到第 1 把，所有彈匣裝滿。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| 換槍＝舊武器 `Hide` 播完 → 換網格與片段來源 → 新武器 `Draw`；不另做換槍片段 | `v8-arch-gyo2-weapon-model-draw-hide-emptyhand` (2) |
| U1 (a)：武器檔帶片段；手臂檔只帶骨架與網格；取樣一次，照骨名複製；Engine 不改 | `v8-arch-gyo2-weapon-model-u1-folders` |
| 武器系統是遊戲層 `object_fps_pvp` 的規則，不抽 Module；切換由 Match 判定、Client 預測 | `v8-arch-gyo2-weapon-system-split` |
| AK 的檔照交付放：`viewmodel/` 與 `world/` 各一份貼圖（兩份） | 使用者 2026-11-29「照交付放兩份」 |
| AK 換彈聲 `magazine_in` 照 Nailer 的比例：1.727 s（Nailer 1.887 s／3.733 s × AK 3.417 s） | 使用者 2026-11-29「先照 Nailer 的比例」 |
| 擺放（第一人稱的位置、第三人稱的握法）的初值由這張卡算，使用者看畫面調 | 使用者 2026-11-29「我算初值，你看畫面調」 |
| 素材用 art-source 的 `patchwood_ak/version03/export/`（符合第 7 條：單位 100、Armature 與根物件縮放 1） | 前一批 dev_log「第三次交付」 |
| FBX 匯出標準與讀檔檢查（素材標準第 3.1 節第 7 條） | 使用者 2026-11-29「b，第7條和讀檔檢查都加」 |

### 0.3 結論

- 一個 PR，分四步做；第 1 步是 W1，單獨做逐位元 A/B（第 3.1 節 F2）。
- 武器的狀態放在玩家身上的一個 component，照 lightyear 的做法（第 3.2 節 G1）。這一點和 11-26 的「武器 entity 掛玩家下」不同，要使用者決定。
- 第三人稱的握法歸武器（第 3.3 節 H1）。
- AK 做成全自動（第 3.4 節 I2）。
- Engine 不改：剛體網格的零件照節點擺，renderer 已支援（`Pipeline3d.cpp:194-197`）。

**要使用者決定的**：F、G、H、I、J、K 六項（第 3 節）。每項都有推薦；照推薦核准時寫「照推薦」即可。

---

## 1. 成熟方案（源碼）

| 參考 | 看到的做法 | 這批怎麼用 |
|---|---|---|
| lightyear `demos/projectiles/src/protocol.rs:92-95` | 武器的狀態 `Weapon { last_fire_tick }` 是**玩家 entity 上的一個 component** | G1 照這個做 |
| 同上 `protocol.rs:167` | `app.component::<Weapon>().replicate().predict()`：權威端複製、自己的 Client 預測 | `PlayerCombat` 已經是複製＋預測（`PvpWorld.cpp:1203`），武器欄位加進去就一起走 |
| 同上 `shared.rs:410` | 玩家生成時就帶 `Weapon::default()`，不是另一個 entity | 同上 |
| 同上 `shared.rs:200-223` | 開槍的冷卻用「上次開槍的 tick」算；rollback 重播時，預測的狀態先還原，再跑同一段 | 現在的 `nextShotTick` 是同一個想法；切換的時間點也用 tick 記 |
| 同上 `protocol.rs:113-133` | 會影響遊戲的動作（`Shoot`）放在**預測的輸入**裡；UI 的切換（`Cycle*`）另開一個 `ignore_rollbacks` 的輸入 | 換槍會影響能不能開槍，是**遊戲的動作**：放進 `PlayerInput`，跟著預測與 rollback |
| bevy_replicon `src/lib.rs:328-330` | 訊息裡帶 entity 時要實作 `MapEntities`（兩端的 entity 編號要對應） | G2 需要這件事：武器 entity 掛玩家下，要網路複製 `ChildOf`，也就是兩端的 entity 對應。GYO 的 net 現在沒有（`engine/modules/net/include` 沒有 `ChildOf` 或 entity 對應） |
| Bevy `examples/camera/first_person_view_model.rs:99` | 第一人稱的手臂是相機的子 entity | 前一批已照做（`AddViewmodel`），這批每把槍各一組 |
| GYO 自己 `ClientWorld.cpp:887-898`（`ViewmodelClipAt`） | 換彈片段**拉長或壓縮到規則的換彈時間**（`progress × Duration()`），畫面跟著權威的時間走 | `Hide`／`Draw` 照同一個方式：片段拉到規則的收槍、拔槍時間 |

沒看到源碼的：Unreal Lyra 的 QuickBar（`ActiveSlotIndex` 複製、Server RPC 換槍）與 EquipmentDefinition（武器自帶 `AttachSocket`、`AttachTransform`）。Unreal 的源碼這台機器上沒有，只能憑文件的記憶，**未確認**，所以不當依據。

---

## 2. 現況（讀程式與檔案得到的）

### 2.1 權威

- `sim::CombatRules`（`CombatRules.hpp:20-32`）一個 struct 裝了**生命**與**武器**兩種規則：
  - 生命：`maximumHp`、`respawnSeconds`。
  - 部位倍率：`headPermille`、`bodyPermille`、`legPermille`。
  - 武器：`shotDamage`、`maximumShotDamage`、`shotRange`、`magazineCapacity`、`cooldownSeconds`、`reloadSeconds`。
- 數值是程式的預設值，不在資料裡（`Modes.hpp:11-12`：「The combat rules are still the game's defaults」）。數值會進 `rulesDigest`（`RulesDigest(... combat)`）。
- `PlayerCombat`（`Components.hpp:55-70`）只有一份彈藥：`ammo`、`nextShotTick`、`reloadEndTick`。codec 版本 2（`PvpWorld.cpp:153-172`）。
- `UseWeapons`（`PvpWorld.cpp:442-468`）：換彈到時補滿，按 `R` 開始換彈，按左鍵開一槍（`kPressFire` 是 press，一步一次）。
- `PlayerInput`（`Components.hpp:140-158`）：`presses` 用了 4 位（Jump、Fire、Reload、Interact），`holds` 用了 2 位（Crouch、Ready）。codec 版本 3（`PvpWorld.cpp:201-220`）。持有的輸入會把 press 清掉（`options.held`）。
- 模式配置（`modes/core_pvp.json`、`sandbox.json`）的 `rules` 只有 `movement`、`damage` 兩種。

### 2.2 呈現（Client）

- 第一人稱只有一把：`kViewmodelWeapon = "object_fps_pvp.weapon.nailer_v2"`，`PresentationContent::viewmodel` 是一個 `ViewmodelDefinition`。
- 第三人稱的槍：`characters/player/presentation.json` 的 `weapon`，內容是 `character_asset_id`、`node: hand_r`、平移、旋轉、`scale 0.107491`。它屬於**角色**，一個角色一把槍。`CharacterRig` 讀它，`character::WeaponToWorld` 用它擺。
- `weapons/nailer_v2/world/character.json` 只有 `model_asset_id`。

### 2.3 Patchwood AK（`version03/export/`）

| 項目 | 內容 |
|---|---|
| 模型 | `Patchwood_AK_FPS.fbx` 與 `Patchwood_AK_TPS.fbx` 內容相同（53 節點、51 個網格、15 個材質）。**沒有 skin**：剛體零件掛在節點上 |
| 片段 | `Idle` 4.958 s、`Draw` 0.792 s、`Hide` 0.792 s、`Shoot` 0.458 s、`Reload` 3.417 s：各 61 節點，手臂的骨架加槍的物件節點。另有 `Charge` 0.533 s：只有槍的 7 個節點 |
| 貼圖 | 15 張 × 2 份（11 張 768×384，4 張 4×4）。總大小：viewmodel 8.4 MB、world 3.2 MB |
| 縮放 | 單位 100、根物件縮放 1（前一批第三次交付的檢查）；槍約 1.01 × 0.33 × 0.11 m，手臂約 0.92 m |

Nailer 的片段長度，做比較用：`Draw` 0.833 s、`Hide` 0.367 s、`Reload` 3.733 s、`Shoot` 0.333 s。

---

## 3. 決策點

### 3.1 F：和 W1 的關係

W1＝`CombatRules` 的武器欄位搬進武器定義，模式配置 `rules` 加 `weapons`。W1 的另一半（素材資料夾結構）已經在 #381 做完了。換槍要兩把槍各有自己的數值，所以要有 W1 的結果。

| 選項 | 做法 | 好處 | 壞處 |
|---|---|---|---|
| F1 | W1 先單獨開一批、一個 PR，合併後再做換槍 | W1 的 A/B 乾淨 | 多一個 PR（使用者偏好 PR 少開） |
| **F2（推薦）** | 併進這批，當第 1 步。第 1 步結束時單獨做一次逐位元 A/B（數值不變，digest 應該全部相同），之後才動協議 | 一個 PR；W1 的證據仍然獨立 | PR 比較大 |
| F3 | 這批兩把槍共用 `CombatRules`，W1 之後再做 | 這批最小 | AK 的數值和 Nailer 一樣，不符合「兩把槍各有自己的數值」；W1 之後還要再改一次 wire |

推薦 F2 的理由：W1 不改行為，可以用逐位元 A/B 證明；換槍改行為，digest 預期會變。兩件事放在同一個 PR 的前後兩步，證據不會混在一起。

W1 怎麼切欄位：

- 搬進武器：`shotDamage`、`maximumShotDamage`、`shotRange`、`magazineCapacity`、`cooldownSeconds`、`reloadSeconds`，加上新的 `hideSeconds`、`drawSeconds`（第 4.3 節）。
- 留在模式：`maximumHp`、`respawnSeconds`，以及部位倍率（head／body／leg permille）。
- 部位倍率不搬進武器的理由：肢體傷害批（G6，部位資料化 (1c)）已定成「`hitbox.json` 標籤＋模式規則表」，這批不搶那一批的決定。

### 3.2 G：武器的狀態放哪裡

| 選項 | 做法 | 改哪裡 |
|---|---|---|
| **G1（推薦）** | 玩家身上一個 component 記：現在拿哪把、切換到哪一刻、每把槍各自的彈藥與換彈。lightyear 的做法（第 1 節） | 遊戲層：`PlayerCombat` 加欄位，或另開一個 component。Engine 不改 |
| G2 | 每把槍一個 entity，用 `ChildOf` 掛在玩家下，各自帶彈藥與冷卻。11-26 `v8-arch-gyo2-weapon-system-split` 寫的形狀 | 要網路複製 `ChildOf`，也就是兩端的 entity 編號對應（bevy_replicon 的 `MapEntities`）。GYO 的 net 沒有，**要改 Engine 的 net Module**，得先另開一批 |

推薦 G1，理由有三：

1. 兩把槍、背包還沒做（W3），一個 component 就裝得下。
2. 不必等 net 的 entity 對應。
3. 預測與 rollback 不用改：`PlayerCombat` 本來就在複製＋預測的路上。

G1 的代價：之後做撿丟（W4）、地上的槍時，槍要能獨立存在，那時大概要改成 entity。也就是現在選 G1，到 W4 會重做一次。

這一點和 11-26 使用者肯定過的分層（「武器 entity 掛玩家下自帶彈藥冷卻」）不同，所以照 AGENTS §2.6 先問。選 G2 的話，這批要先開「net 複製 entity 關係」一批（上段，改 Engine），換槍排在它後面。

G1 裡「加進 `PlayerCombat`」還是「另開 `PlayerWeapons`」，我自己判：另開 `PlayerWeapons`。生命（hp、lives、respawn）與武器分開，和 W1 的拆法一致。它一樣照 `PlayerCombat` 的方式註冊複製與預測。

### 3.3 H：第三人稱的槍歸誰

前一批純粹 Code Review 第 3 項記下的後續：第三人稱的槍現在掛在**角色**的 `presentation.json` 底下，一個角色一把槍。

| 選項 | 做法 |
|---|---|
| **H1（推薦）** | 角色只寫「手上的掛點」：`sockets: { "hand_r": "hand_r" }`，即掛點名對骨名。武器的 `world/` 定義寫「我掛在哪個掛點、怎麼握」：`grip: { socket, translation, rotation_xyzw, scale }` |
| H2 | 角色的 `presentation.json` 寫一張表，每把槍一列握法 |
| H3 | 不動，兩把槍共用同一個握法 |

推薦 H1 的理由：

- 換一把槍不用改角色檔；換一個角色也不用改每把槍，只要它有同名的掛點。
- 11-26 的分層把「掛點」列在武器定義裡；`u1-folders` (2) 也說「敵人拿槍用武器的 `world/`」，敵人和玩家共用握法時，握法就應該在武器那邊。
- Lyra 的 EquipmentDefinition 也是武器自帶 socket 與 transform，但那是憑記憶，**未確認**（第 1 節）。

H2 讓角色知道每一把槍；H3 讓 AK 的握法跟著 Nailer，AK 一定擺不對。

H1 對權威沒有影響：第三人稱的槍不進 hitbox，也不進 digest。`CharacterDigest` 不含 `weapon`，前一批已確認。所以 `character.json` 少掉 `weapon` 不改權威。

### 3.4 I：AK 怎麼開槍

| 選項 | 做法 |
|---|---|
| I1 | 半自動：一次點擊一槍，和 Nailer 一樣，開火輸入不改 |
| **I2（推薦）** | 全自動：武器定義加 `automatic`。`PlayerInput` 的 `holds` 加 `Fire` 一位（按住），`automatic` 的武器按住就照 `cooldownSeconds` 連發；Nailer 維持一次一槍 |

推薦 I2 的理由：

- AK 是自動步槍。半自動的 AK 打起來和 Nailer 只差數值，換槍的意義小。
- 這批 `PlayerInput` 的 codec 反正要升版（第 4.3 節的 `select`）。現在加一位，比之後再升一次版便宜。

### 3.5 J：AK 的數值初值

規則數值是遊戲平衡，使用者決定。下表是初值，使用者可以照實際打的感覺改。Nailer 的數值不變，等於現在的程式預設值。

| 欄位 | Nailer（不變） | AK（提案） | 依據 |
|---|---|---|---|
| `shotDamage` | 25,000 | 20,000 | 射速快，單發低一點 |
| `maximumShotDamage` | 50,000 | 40,000 | 同一倍率上限（2×） |
| `shotRange` | 100 m | 100 m | 地圖不大，不分 |
| `magazineCapacity` | 12 | 30 | AK 的常見彈匣 |
| `cooldownSeconds` | 1/6 s | 0.1 s | 600 發／分 |
| `reloadSeconds` | 1.5 s | 2.0 s | 比 Nailer 長；片段 3.417 s 壓到 2.0 s（Nailer 是 3.733 → 1.5） |
| `hideSeconds` | 0.367 s | 0.4 s | Nailer 用片段原長；AK 片段 0.792 s 壓一半，避免換槍拖太久 |
| `drawSeconds` | 0.833 s | 0.6 s | Nailer 用片段原長；AK 片段 0.792 s 略壓 |
| `automatic` | false | true | 第 3.4 節 |

### 3.6 K：AK 的 `Charge` 片段（只有槍、0.533 s，推測是拉機柄）

| 選項 | 做法 |
|---|---|
| **K1（推薦）** | 照交付放進 repo、登記進 catalog，這批不播 |
| K2 | 不放 |

推薦 K1：使用者說「照交付放」，而且之後的「空彈匣換彈」可能要用。這批只有五個角色（idle、shoot、reload、draw、hide），沒有可以接上 `Charge` 的時機。

---

## 4. 做法（照推薦 F2、G1、H1、I2、J 表、K1 寫；核准的選項不同時照它改）

### 4.1 第 1 步：W1（行為不變）

- 新檔 `weapons/nailer_v2/weapon.json`（version 1）：`id: nailer_v2`；`rules` 放第 3.1 節搬過來的欄位，值等於現在的預設值；`presentation` 放 `viewmodel_asset_id`、`world_asset_id`。
- Match 只讀 `rules`；`presentation` 不進 `rulesDigest`。
- 新檔 `rules/loadout_core.json`（version 1）：`weapons: ["weapons/nailer_v2/weapon.json"]`，順序＝槽位（第 1 把是預設）。
- 兩個模式的 `rules` 加 `"weapons": "rules/loadout_core.json"`。`weapons` 是必填的 rule kind，沒寫時讀檔失敗；新模式一律寫，不留「沒寫就用程式預設」。
- `sim::CombatRules` 拆成兩個 struct：
  - `sim::LifeRules`：`maximumHp`、`respawnSeconds`、部位倍率。
  - `sim::WeaponRules`：搬過來的欄位，加 `hideSeconds`、`drawSeconds`、`automatic`。第 1 步裡這三個欄位不讀。
  - `GameRules` 改帶 `life` 與 `weapons`（`std::vector<WeaponRules>`）。
- `ShotDamage` 改吃 `(LifeRules, WeaponRules, part, hp)`。`UseWeapons`、`JudgeShots` 讀 `weapons[0]`；第 1 步只有一把，行為不變。
- `ContentHash` 與 `RulesDigest`：hash 的值與順序盡量照舊。`rulesDigest` 的值會變（多了 `weapons` 這個 kind 與檔），這是預期的差異：兩端用同一套算法，比較照舊。
- 驗證：A/B 以 `1e9b1b7d` 為 base，每一幀的權威 digest **全部相同**（第 6 節）。

### 4.2 第 2 步：AK 的素材

- 從 `build/art-source/object_fps_pvp/weapons/patchwood_ak/version03/export/` 照原樣放到 `assets/object_fps_pvp/weapons/patchwood_ak/`：
  - `viewmodel/{models,animations,textures}/`
  - `world/{models,textures}/`
  - 貼圖兩份；FBX 的檔名照交付。
- 加大約 11.6 MB。
- 定義檔，照 Nailer 的形：
  - `viewmodel/patchwood_ak_viewmodel.json`（`model_asset_id`、`arms_model_asset_id`、animset、anim_events、event_sounds、`anchor_node`、`muzzle`、`offset_meters`、`rotation_degrees`、fov 等）。
  - `viewmodel.animset.json`：五個角色對五個片段檔，`Charge` 不接。
  - `viewmodel.anim_events.json`（v2）：`Reload` 的 `magazine_in` 在 1.727 s。
  - `viewmodel.event_sounds.json`：`magazine_in` 用同一個 `gun_reload.wav`。
  - `world/character.json`（`model_asset_id`＋第 4.4 節的 `grip`）。
  - `weapon.json`：J 表的數值。
- catalog：模型、片段（含 `Charge`）、貼圖、定義的列。id 照 Nailer 的命名：`object_fps_pvp.weapon.patchwood_ak`、`object_fps_pvp.model.weapon.patchwood_ak.viewmodel` 等。
- `rules/loadout_core.json` 加第 2 把。
- 兩個模式都拿兩把。之後要不同的武器組合時，另寫一個 loadout 檔，模式指過去。
- `LICENSES/SOURCES.zh-Hant.md` 加 AK 的列：使用者本人製作（2026-11-28 回答「全部自己做的」）。
- `docs/object_fps_pvp/assets.zh-Hant.md`：第 2 節的樹與第 3 節的列加 AK，第 3.1 節加 `weapon.json`、loadout 的格式。

### 4.3 第 3 步：權威、輸入、協議

**輸入**（`PlayerInput`，codec 3 → 4）：

- 加 `std::uint8_t select = 0`：0＝沒要換；n＝要換到第 n 把（1 起算）。
- 它和 press 一樣只算一步：`options.held` 也把它清成 0，持有的輸入不會一直換。
- `HoldKey` 加 `Fire`（I2）。
- 鍵位我自己判：`1`、`2`（數字鍵）選槽，滑鼠左鍵按下＝press `Fire`，按住＝hold `Fire`。滾輪這批不做。

**權威資料**（新 component `PlayerWeapons`，codec 1；`PlayerCombat` 拿掉 `ammo`、`nextShotTick`、`reloadEndTick`，版本 2 → 3）：

- `current`：現在拿的槽。
- `target`：要換到的槽；等於 `current`＝沒在換。
- `switchTick`：切換開始的 tick。
- 每一槽各記 `ammo`、`reloadEndTick`。`nextShotTick` 只有一份，跟著人。
- 槽數上限：`kMaxWeapons = 4`，和 `PlayerName::kMaxBytes` 一樣是 wire 的上限。loadout 超過時讀檔失敗。
- 欄位用定長陣列：hash 與比較逐值，和其他 component 一樣。

**規則**（`UseWeapons`，Match 判定、Client 預測，同一段程式）：

1. 活著、沒在換、`select` 指到另一個存在的槽：開始換。`target = select - 1`，`switchTick = now`；換彈中止，`reloadEndTick = 0`，彈藥不補。
2. 收槍：`now < switchTick + ticks(舊.hideSeconds)` 的期間不能開槍、不能換彈；`select` 不理。
3. 到 `switchTick + ticks(舊.hideSeconds)` 那一步：`current = target`。
4. 拔槍：到 `switchTick + ticks(舊.hide) + ticks(新.draw)` 為止，一樣不能開槍、不能換彈。
5. 開槍：`automatic` 的武器看 hold `Fire`，其他的看 press `Fire`；冷卻、彈藥讀 `weapons[current]`。
6. 換彈完成時補滿 `weapons[current].magazineCapacity`。換彈的時間點記在槽上，所以換槍中止的換彈不會在別把槍上完成。
7. 重生（`FreshCombat`／`RespawnPlayers`）：`current = target = 0`，每一槽補滿。
8. `JudgeShots`：傷害與射程讀「開那一槍時的 `current`」。開槍與判定在同一步，所以就是那一步的 `current`。

**協議與內容比對**：

- `PlayerInput` codec 4、`PlayerCombat` codec 3、`PlayerWeapons` codec 1。
- MatchInfo 的 `rulesDigest` 含兩把槍的規則：Client 與 Match 的武器組合或數值不同時，照現有的 `ContentMismatch` 擋下來。

**預期的權威差異**：digest 會變，因為多了 component、`PlayerCombat` 的欄位變了。「不按 1／2 時，舊的欄位逐幀相同」用第 6 節的方式確認。

### 4.4 第 4 步：呈現（第一人稱、第三人稱）與擺放初值

**第一人稱**：

- `PresentationContent::viewmodels`：每把槍一個 `ViewmodelDefinition`，照 loadout 的順序，從 `weapon.json` 的 `presentation.viewmodel_asset_id` 讀。拿掉寫死的 `kViewmodelWeapon`。
- `AddViewmodel`：每把槍各生成一組零件，`ViewmodelPart` 加 `weapon` 槽號。
- `PoseViewmodel`：只畫 `current` 那一組，其他組的 `RenderLayers` 遮罩是 0。
- 片段的選法（`ViewmodelClipAt`）加兩段，排在換彈之前：
  - 收槍期間：舊武器的 `Hide`，拉到 `hideSeconds`。
  - 拔槍期間：新武器的 `Draw`，拉到 `drawSeconds`。
  - 做法和換彈的 `progress × Duration()` 一樣。
- `sim::AnimationInput` 加切換的時間點。第三人稱身體的動畫（`ResolveActions`）**不讀**這兩個欄位，所以 Match 的 hitbox 姿勢不變。

**剛體的 AK**：

- AK 沒有 skin。對骨的檢查（`BindViewmodelNodes`）只要求 skin 的骨頭都對上，AK 的槍沒有 skin，照名字對上的物件節點照樣複製姿勢。
- renderer 把沒有 skin 的網格放在 `nodes[mesh.node]`（`Pipeline3d.cpp:194-197`），所以零件會跟著片段動。
- 前一批 N8 記下的「剛體階層要另外想」，結論是**不必改程式**：
  - 對上的節點必須是槍的物件節點（片段 61 節點裡的槍節點）。
  - 第 5 節加一個測試，確認 AK 每個網格的節點都有對上。

**第三人稱**（H1）：

- `characters/player/presentation.json`：`weapon` 換成 `sockets: { "hand_r": "hand_r" }`。
- `weapons/<w>/world/character.json` 加 `grip`。Nailer 的 `grip` 值等於現在 `weapon` 的平移、旋轉、縮放，所以畫面不變。
- `AddCharacters`：每個玩家每把槍各生成槍的網格，只顯示 `current`。換的時間點＝收槍結束（`current` 改變的那一步）。第三人稱沒有收槍、拔槍的片段，這批直接換。

**擺放初值**（我算，使用者看畫面調）：

- 第一人稱：AK 的 `offset_meters`、`rotation_degrees`，從 AK `Idle` 第 0 幀的錨點節點位置算。目標是讓 AK 的握把在畫面上的位置等於 Nailer 的握把位置。`muzzle` 取槍管最前端零件的節點位置。
- 第三人稱：AK 的 `grip`，讓 AK 握把零件的位置與方向，對到 Nailer `grip` 擺好時 Nailer 握把的位置與方向；`scale` 1（公尺）。
- 算法、輸入與輸出放 `build/evidence/gyo2-weapon-switch/placement/`，不進 repo。

**HUD**：彈藥顯示讀 `current` 那一槽，數字旁邊加槍名（`weapon.json` 的 `name`）。

### 4.5 文件

- `docs/object_fps_pvp/assets.zh-Hant.md`（第 4.2 節）。
- `Modes.hpp` 的檔頭註解（rule kinds 加 `weapons`）。
- dev_log `docs/dev_logs/2026_11_29_gyo2_weapon_switch.zh-Hant.md`。
- 批次表第 90 行的 W1 標成這批做完。HANDOFF 由主會話記。

---

## 5. 測試（外部確認）

- **W1**：`weapon.json`、loadout 讀檔的正例與錯誤，包括 version 不對、欄位缺、槽數超過 `kMaxWeapons`、模式沒寫 `weapons`。core script 的 A/B（第 6 節）。
- **換槍的規則**（world 測試，固定步長）：
  - 按 2 → 收槍期間開不了槍 → 收完 `current` 變 → 拔槍期間開不了槍 → 拔完可以開。
  - 換槍中止換彈。
  - 各槽彈藥分開記。
  - 重生回第 1 把並補滿。
  - `select` 指到不存在的槽、或指到同一把時不理。
  - 持有的輸入不會重複換。
  - 全自動按住連發、照冷卻；Nailer 按住只開一槍。
- **預測**（rollback 測試）：Client 預測的換槍與 Match 判定一致；延遲下預測錯了 rollback 之後也一致。
- **網路**（`network` 標籤，本機）：對手的 Client 收到 `PlayerWeapons`，第三人稱換成 AK。
- **Client**：
  - 每把槍的第一人稱零件都生成，只畫 `current`。
  - 收槍期間取的是舊槍的 `Hide`、拔槍取新槍的 `Draw`，時間照拉伸。
  - AK 每個網格的節點都對上（剛體）。
  - 第三人稱照 `current` 顯示。
  - AK 的貼圖都是 catalog 裡的圖。
- **內容**：出貨的 AK 檔都符合第 7 條（單位 100、根物件縮放 1），讀檔檢查通過。
- **突變**：這批新加的規則各一個。例如：收槍期間可以開槍、換槍不中止換彈、彈藥共用一份、`select` 不清、全自動看 press、第三人稱不跟 `current`、`Hide` 不拉伸。

---

## 6. 逐位元一致（A/B）

- **第 1 步結束時**：用前一批的 `ab.py`（複製到 `build/evidence/gyo2-weapon-switch/`），base `1e9b1b7d`。預期每一幀的權威 digest **全部相同**。`report` 的差異只有 `rulesDigest` 相關的行（若有）。不同時停下回報，不改測試、不調資料去湊。
- **第 3 步之後**：digest 一定不同（多了 component）。改用一支 probe：在 base 與 head 跑同一份 core script（沒有人按 1／2），每一幀投影出舊欄位，逐幀逐位元比較。
  - 舊欄位：`PlayerBody`、`hp`、`life`、`lives`、`lifeTick`、`respawnTick`、`lastShotTick`、`shots`、`ShotRecord`、`HitRecord`，以及 `ammo`、`nextShotTick`、`reloadEndTick` 在 head 對應的 `PlayerWeapons` 第 0 槽。
  - 預期全部相同。
  - probe 放證據資料夾，不進 repo。

---

## 7. 不做的

- 背包、撿丟（W3 的背包部分、W4）、滾輪換槍、快速切回上一把。
- 第三人稱的收槍、拔槍動畫，持槍姿勢依武器換上半身片段（stance）：沒有素材，屬 W3／G 系列。
- `Charge` 的播放（K1）、空手片段。
- 槍各自的開槍聲：兩把都用 `gun_shoot.wav`。要分開時，`weapon.json` 的 `presentation` 加欄位即可。
- 部位倍率搬家（肢體傷害批）。
- net 複製 entity 關係（只有選 G2 才需要，另一批）。

## 8. 分批、模型與檔位

上段：輸入、網路協議、權威資料、資料格式。一個 PR、一條功能線，目標 `gyo2`。

| 步驟 | 內容 | 模型／檔位 |
|---|---|---|
| 1 | W1（第 4.1 節）＋測試＋A/B | 實作 Opus／high（這張卡）；檢證 Opus／high |
| 2 | AK 素材與定義（第 4.2 節） | 實作 Opus／high |
| 3 | 權威、輸入、協議（第 4.3 節）＋world／rollback／network 測試 | 實作 Opus／high |
| 4 | 呈現與擺放初值（第 4.4 節）＋Client 測試 | 實作 Opus／high |
| 5 | 第 6 節的 probe、相關突變、文件、dev_log | 檢證 Opus／high |
| 6 | 設計審查；純粹的 Code Review | 審查 Opus／high；純粹的 Code Review Fable／high |
| 7 | draft PR，手動 dispatch L1；使用者看畫面調擺放 | — |

- 第 3 步的時間點規則屬「決定性、容易錯」。照使用者 2026-11-19 的指示，xhigh 只用在調查，所以這裡仍然 high。改用測試與突變守住。
- 本機只跑 CPU 建置、core script 與 network 測試。看畫面（第 7 步）要使用者在場，先問。

## 9. 未確認

- AK `Idle` 第 0 幀的錨點節點名，以及握把零件是哪個網格：第 4.4 節的初值要在第 4 步讀檔後才知道。`Receiver`／`Stock` 底下的名字還沒逐一看。
- AK 的 TPS 和 FPS 是同一個模型（51 個網格）。第三人稱的成本（每個對手多 51 個網格）有沒有問題沒量過，沒觀測到問題就不處理。
- Lyra 的 QuickBar／EquipmentDefinition 的細節：沒有源碼（第 1 節）。
- J 表的數值是提案，沒有試打。
