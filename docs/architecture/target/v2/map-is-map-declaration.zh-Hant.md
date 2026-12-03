# 地圖與模式分開：事前宣告（`v8-arch-gyo2-map-is-map`）

任務卡「地圖與模式分開」，2026-12-03。這一階段只寫事前宣告，交使用者「動工前核准」；核准前不寫實作程式。作者 Opus 5.5／high。

出處：HANDOFF `v8-arch-gyo2-map-is-map`（決定全文）、`v8-arch-gyo2-mode-config-u3`（「遊戲規則也不應該綁定地圖」）、`v8-arch-gyo2-map-scene-split`（Map／Scene 分層）、`v8-arch-gyo2-inventory-settlement`、`v8-arch-gyo2-save-loadout-c`／`-d`；`mode-config-declaration.zh-Hant.md`（#367）、`interact-door-declaration.zh-Hant.md`（#375）、`arena-rules-split-declaration.zh-Hant.md`（#379）、`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md` 3.3、`rebuild-batch-plan.zh-Hant.md`〈遊戲流程規格帶出的功能〉。基底 gyo2 `a9b51a3b6`。

---

## 0. 前提與結論先講

### 0.1 遊戲的例子（這張卡要的結果）

小林開單人房間，選地圖 `pvp_training_v1`。

- **改前**：模式固定是「核心 PvP」（已安裝清單第一個），進去後門、靶子、地上的槍都沒有；要看到它們，只能去多人大廳選「サンドボックス」。
- **改後**：不管選哪個模式，進 `pvp_training_v1` 都有門、靶子、地上的槍——那是這張地圖本身。模式只改這一局的規則：選「訓練」，死了照樣重生、撤離時存檔不動；選「核心 PvP」，撤離時照核心 PvP 的規則寫回。單人房間和大廳一樣，可以切換模式。
- 反過來，小林在「訓練」模式下進 `pvp_corners_v1`：那張圖沒有門和靶子，所以就沒有；「訓練」不會替它變出來。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| **地圖就是地圖；遊戲模式只改規則，不改地圖現狀。**地圖（場景檔）放的東西永遠照地圖生成，不看模式開不開組；模式檔只放規則（`movement`、`damage`、`death`、結算寫不寫回、重生等）。單人房間和大廳一樣可選模式。訓練「不存檔」寫成模式的規則 | `v8-arch-gyo2-map-is-map`（使用者，2026-12-03） |
| 遊戲規則不綁定地圖；地圖適應規則，不由地圖決定規則 | `v8-arch-gyo2-mode-config-u3`（使用者，11-27） |
| Map＝毛坯房；Scene＝裝修（門、箱子、NPC、可撿的東西），另一個配置檔；arena＝一個 map＋一個 scene | `v8-arch-gyo2-map-scene-split` |
| 玩法組固定登記（R1）：component、`Replicate`、authority、System 在每個模式、每一端都登記；protocol hash 不隨模式變 | `mode-config-declaration.zh-Hant.md` 2.3（核准） |
| 這局結果寫不寫回放在模式的規則表 `result`（C1）；訓練不寫回（D2，之後由 #414 T 的 `entry.carried:false` 改成「不讀不寫」，D13 B） | `-save-loadout-c`、`-save-loadout-d`、`-safehouse-414-rev4-answers` |
| Engine 只給機制；Kernel 的職責是 ECS；ECS 相關以 Bevy 為主參考 | AGENTS §1、批次表〈每批的設計審查〉第 5 項 |

### 0.3 推翻的已核准內容（使用者 12-03 已決定，本份只落實）

| 位置 | 原文 | 改成 |
|---|---|---|
| `mode-config-declaration.zh-Hant.md:185` | 「模式沒開那個組時，資料照樣解析、不用」 | scene 的物件一律放（arena 的 `sets` 區塊本身已由 #379 拿掉） |
| `mode-config-declaration.zh-Hant.md:266`（6「門」那一列） | 「不開：沒有門的實體、沒有 `DoorState` 的格子」 | 地圖有門就有門，和模式無關 |
| `mode-config-declaration.zh-Hant.md:27`、`:229`（R1 的「component 只在開啟時放到實體上」） | 對 scene 物件的種類不再成立 | 只對「規則那一側的組」（第 2.3 節）成立 |
| `interact-door-declaration.zh-Hant.md:190`（3.1「這一場有沒有門」＝規則）、`:200`、`:348`（5.4 `sceneDigest` 只算開著的組） | 模式決定門放不放；digest 只算開著的組 | 門照 scene 放；`sceneDigest` 收 scene 的全部物件 |
| `games/object_fps_pvp/docs/scene-format.zh-Hant.md:33,51-52,58`（資料契約頁） | `set` 是「模式配置檔 `sets` 的組名」；只放、只比開著的組 | `set` 是物件的種類；全部放、全部比 |
| 門卡第 6 步自定的 `"arenas": ["pvp_training_v1"]`（`assets/object_fps_pvp/modes/sandbox.json:15`） | sandbox 只玩一張圖（卡片自定、未經使用者） | 見決策點 Q2 |
| `game-flow-declaration.zh-Hant.md` 3.3（修訂 8） | 單人房間的模式＝已安裝清單第一個，只顯示 | 單人房間可切換模式（第 4 節） |

### 0.4 結論

**前提：這是作者能處理的。**哪些東西屬於地圖、哪些屬於規則，是遊戲的資料契約與遊戲層的膠水；Engine 已經有要用的機制（Kernel 的 System、Query、帶值的 run condition；net 的 `Placed`），不新增機制。

1. **scene 物件的種類**（門、靶子、擺放點；之後的商人、倉庫、撤離點、怪物生成點）**和模式脫鉤**：每一端在 `Prepare` 照 scene 放全部物件；它們的 System 不帶模式條件，照 Query 有沒有東西做事（地圖沒有門，`OperateDoors` 就沒有門可轉）。
2. **玩家的功能**（按 E 交互、撿地上的東西）也和模式脫鉤：它們作用在「世界裡有的東西」上，不只 scene 的物件（I4 的屍體、掉落物也是）。
3. **模式檔只放規則**：`rules` 的規則表（`movement`、`damage`、`death`；#404 加 `result`、`seat`；#414 T 加 `entry`）；這次把「伸手多遠」從 `sets` 搬進新的規則表 `interaction`。出貨的兩個模式的 `sets` 都變空。`sets` 的機制留給「規則那一側的組」（例：PV3 的延遲補償）。
4. **單人房間可切換模式**，和大廳同一個模式清單。
5. **比對值**：`MatchInfo` 的欄位與 Codec 版本不變；`sceneDigest` 改成收 scene 的全部物件（不看模式），`rulesDigest` 的值因 `sets`／`interaction` 表而變。protocol hash 不變；consistency fingerprint 因拿掉模式條件而變（兩端同一個 build，照樣相同）。

---

## 1. 成熟方案：場景物件 vs 遊戲模式

查證等級：**源碼**（本機 `~/Code/GitHome`，附檔名與行號）、**未確認**（憑記憶、本機沒有源碼）。

### 1.1 Bevy（主參考，`bevy` 6a911653f）

| 什麼 | 位置 | 看到的 |
|---|---|---|
| 把一份 scene 寫進 World | `crates/bevy_world_serialization/src/dynamic_world.rs:92-111` | `write_to_world_with` 對檔裡的**每一個**實體都生成、寫入它的 component；沒有「依某個模式或狀態挑幾個」的參數 |
| 遊戲範例：關卡與狀態 | `examples/showcase/alien_cake_addict.rs:30`（`OnEnter(GameState::Playing)` 跑 `setup`）、`:40`（遊戲的 System 帶 `run_if(in_state(Playing))`）、`:124` 起（`setup` 生成整張棋盤，掛 `DespawnOnExit(Playing)`） | 狀態決定**什麼時候**生成、什麼時候清掉；關卡裡有什麼由 `setup`（關卡本身）決定，狀態不挑物件 |
| 「有這種東西才跑」的條件 | `crates/bevy_ecs/src/schedule/condition.rs:1199-1201` `any_with_component<T>`：`!query.is_empty()` | 選用的條件；System 預設每次都跑，沒有東西時 Query 是空的 |
| state 的條件 | `crates/bevy_state/src/condition.rs:103` `in_state` | 依狀態決定 System 跑不跑（規則／流程那一側） |

Bevy 沒有「遊戲模式」的型別；模式是遊戲用 Resource 或 State 寫的規則。關卡（scene）照檔生成全部物件。

### 1.2 Unity Entities（`com.unity.entities` 4630ff5）

| 什麼 | 位置 | 看到的 |
|---|---|---|
| System 跑不跑 | `Unity.Entities/SystemState.cs:666-700` `ShouldRunSystem` | 有 `RequireForUpdate` 時：要的 Query 都不空才跑；有 `[RequireMatchingQueriesForUpdate]`（`Unity.Entities/RequireMatchingQueriesForUpdateAttribute.cs:26`）時：至少一個 Query 有東西才跑；**都沒有時一律跑**（`:699`） |
| 載入 subscene | `Unity.Scenes/SceneSystem.cs:381` `LoadSceneAsync(world, sceneReference, LoadParameters)`；`LoadParameters`（`:36-53`）只有 `AutoLoad`、`Flags`、`Priority` | 載入一個 subscene＝它烘焙出的全部實體；參數裡沒有「模式」 |

Unity 的做法：場景（subscene）裡有什麼就生成什麼；System 依「世界裡有沒有它要的東西」決定跑不跑（`RequireMatchingQueriesForUpdate`），或者乾脆一律跑。玩法的開關是另一回事（#367 1.2 記過的 `RequireForUpdate<某個 singleton>`）。

### 1.3 Godot（`godot` 94fc09c）

- `scene/resources/packed_scene.cpp:222` `SceneState::instantiate`：實例化一個 `.tscn` 就是建出它的全部節點。
- `scene/`、`core/` 裡沒有遊戲模式的型別（`git grep -i "gamemode\|game_mode"` 沒有結果）：模式是遊戲腳本的事，場景照檔建。

### 1.4 本機沒有源碼的（**未確認**，憑記憶）

- **Unreal**：關卡的 Actor（門、拾取物）照關卡載入；`AGameModeBase` 管規則（出生、重生、計分）。但 `AWorldSettings` 可以替這張地圖指定預設 GameMode（`DefaultGameMode`），URL 的 `?game=` 可以覆寫——**地圖可以決定模式**，和使用者的原則相反。Lyra 的 `ALyraWorldSettings::DefaultGameplayExperience` 也是地圖指定 Experience。
- **Source（TF2）**：模式由放在地圖裡的邏輯實體決定（例 `tf_logic_arena`）——同樣是地圖決定規則。
- **DOOM 3**：實體的 spawnArgs 可以寫 `not_multiplayer` 之類，讓這個物件在某種遊戲類型下不生成——是**地圖上的物件自己**說何時出現，不是模式替地圖挑。
- 這三家的取捨不採用：它們讓地圖與模式互相綁住；使用者的兩條原則（U3、12-03）都要求兩邊分開。

### 1.5 共同點與 GYO 的取捨

1. **關卡／場景照檔生成全部物件**（Bevy、Unity、Godot 源碼一致）；模式或狀態管的是規則與流程。GYO 照做：scene 的物件不看模式。
2. **System 預設一律跑，空的 Query 就沒有工作**（Bevy、Unity 的預設）；「有這種東西才跑」是選用的條件（Bevy `any_with_component`、Unity `RequireMatchingQueriesForUpdate`）。GYO 照預設：scene 種類的 System 拿掉模式條件，不另加條件（第 2.4 節）。
3. **和 Bevy 的接合點**：scene 的種類＝把 component 放上實體的資料（Bevy 的 scene／`DynamicWorld`，GYO 沒有 reflection，所以每個種類一個 reader，#375 1.4 已定）；模式＝Resource（`ActiveMode`）＋規則表，條件只留給規則那一側的組。沒有新的偏離。

---

## 2. 每個玩法組的分類

判準（使用者的原則）：**換一個模式，這東西還在不在地圖上？**在 → 地圖的內容（scene 的種類）。**換一張地圖，這條規則還是同一條嗎？**是 → 模式的規則。另一類是**玩家的功能**：作用在「世界裡有的東西」上，不屬於地圖、也不是一條可調的規則。

### 2.1 現有的四個組（`games/object_fps_pvp/src/world/GameSets.cpp:12`）

| 組 | 現在有什麼 | 分類 | 理由 | 改成 |
|---|---|---|---|---|
| `doors` | scene 物件（`DoorShape`、`DoorState`）；`PoseDoors`、`OperateDoors`（`src/world/Doors.cpp:146-162`）；`needs: [interaction]` | **地圖的內容** | 門是裝修（`-map-scene-split`），換模式門還在 | 照 scene 放；System 拿掉模式條件 |
| `targets` | scene 物件（`TargetShape`、`TargetState`）；`DamageTargets`、`ResetTargets`（`src/world/Targets.cpp:151-171`） | **地圖的內容** | 靶子是場上的物件（#372 O7：「靶子在 `pvp_arena` 的 scene」） | 同上 |
| `pickups` | scene 的擺放點（`PickupPoint`、`PickupSlot`）＋`SpawnPickups`；地上的物品（`PoseGroundItems`）；撿起（`PickUpItems`）；模式設定 `reach`（`src/world/Pickups.cpp:228-241,298-327`） | **兩半**：擺放點＝**地圖的內容**；撿起與地上物品的姿勢＝**玩家的功能**；`reach`＝**規則** | 擺放點是地圖上的東西；但「撿地上的東西」對 I4 的屍體、掉落物（不是 scene 物件）也要能用；伸手多遠換地圖還是同一條 | 擺放點照 scene 放；`PoseGroundItems`、`PickUpItems` 拿掉模式條件（作用在全部 `OnGround` 的物品）；`reach` 搬進規則表 `interaction`（2.2） |
| `interaction` | `Interactable`、`InteractionReach`、`InteractionRules`；`JudgeInteractions`；模式設定 `reach`（`src/world/Interaction.cpp:73-109`） | **玩家的功能**；`reach`＝**規則** | 按 E 是玩家的能力，對門、地上的物品、之後的商人與屍體都一樣；地圖沒有可交互的東西時它就沒有工作 | `JudgeInteractions` 拿掉模式條件；`reach` 搬進規則表 `interaction` |

`needs`（`include/object_fps_pvp/world/GameplaySets.hpp:71-73`，讀模式時檢查 `src/world/Modes.cpp:175-185`）：原本防「開了門卻沒開交互」。交互一律在，這個檢查沒有對象了——**拿掉**（「該不該存在」：不該）。

### 2.2 `reach` 去哪：新的規則表 `interaction`

- `rules/interaction_rules.json`：`{ "version": 1, "reach": 1.5, "ground_item_reach": 2.0 }`。`reach`＝`InteractionRules::reach` 的現值（1.5，`include/object_fps_pvp/world/Interaction.hpp:29-31`）；`ground_item_reach`＝sandbox 的 `pickups.reach`（2.0，`assets/object_fps_pvp/modes/sandbox.json:12`），沒有就是 `reach`（照 `PickupRules` 現在的語意，`include/object_fps_pvp/world/Pickups.hpp:71-75`）。
- 兩個出貨模式的 `rules` 都列 `"interaction": "rules/interaction_rules.json"`（同值共用一個檔，照 `movement_rules.json` 的共用法）；進 `rulesDigest`（照其他規則表）。
- 理由：和 #379 B（移動速度放模式的 `movement` 表，「這一場跑多快是模式的玩法」）同一個判準。別家把伸手距離放角色上（記憶、未確認），和 #379 B 的取捨相同，不另開決策點。
- 門的 scene 資料可以帶自己的 `reach`（`InteractionReach`，#375）：那是「這扇門多遠能按」，地圖的內容，不動。

### 2.3 規則那一側的組：`sets` 的機制留著

模式檔的 `sets` 與 #367 的 R1（固定登記、帶模式條件的 Kernel set、`ActiveMode::on`）**留著**，給「一套規則要多跑幾個 System」的情況：已預定的使用者是 PV3 的 `lag_compensation`（`mode-config-declaration.zh-Hant.md:268`）與 G6 的 `limb_consequences`（`:267`）。改後出貨的兩個模式 `sets` 都是 `{}`。

一個組**不能同時**有 scene 物件又受模式開關：`GameplaySet` 拆成兩張表（實作細節，第 6 節第 1 步）：

| 表 | 每一列 | 跟不跟模式 |
|---|---|---|
| scene 的種類（`SceneKind`） | 名字（scene 檔 `objects[].set` 的值）、登記函式、`readScene` | 不跟：物件照 scene 放、System 不帶模式條件 |
| 規則的組（`GameplaySet`） | 名字（模式檔 `sets` 的鍵）、登記函式、`readMode` | 跟：照 R1 |

scene 檔的欄位名 `set` 不改（資料格式不變、檔不用重寫）；資料契約頁把它的意思寫成「物件的種類」。

### 2.4 System 跟著「地圖上有沒有這種物件」跑：不加條件

| | 做法 | 判定 |
|---|---|---|
| (S1) | **拿掉模式條件，不加別的條件**：System 每步都跑，Query 空就沒有工作 | **採用**。Bevy、Unity 的預設（1.5 第 2 點）；「跟著有沒有物件」由 Query 本身表達，不必再說一次 |
| (S2) | Kernel 加 `AnyWith<T>` 條件（Bevy `any_with_component`、Unity `RequireMatchingQueriesForUpdate`） | 不採：Engine 的新公開介面，現在沒有量到空 Query 的代價；GYO 的條件能不能收唯讀 Query **未確認** |
| (S3) | 遊戲層放一個「這一場放了哪些種類」的 Resource，條件讀它 | 不採：同一件事記兩次（Query 已經知道） |

代價：沒有門的地圖上，`PoseDoors` 等每步多跑一次空的 Query（約 8 個 System）。核心 PvP 的權威 digest 不受影響（沒有物件就沒有格子）；S5 不重量（讀圖與建牆的程式不改）。

### 2.5 之後的種類（照同一個判準，先寫下來，各批照做）

| 種類 | 出處 | 分類 | 對那一批的影響 |
|---|---|---|---|
| `merchants`（商人） | #411、#414 5.2 | 地圖的內容（安全屋 scene 的 NPC） | #411 H1「安全屋模式開它」改成「安全屋的 scene 有它就有」 |
| `stash`、`deploy`（倉庫箱、出發的門） | #414 6.1、6.2 | 地圖的內容 | #414 例 `modes/safehouse.json` 的 `sets`（`research/safehouse-prep-phase-research.zh-Hant.md:313`）拿掉；安全屋模式只留規則（不受傷、`entry`） |
| `extracts`（撤離點） | #414 6.4（`:366`） | 地圖的內容；走到之後怎麼辦（`result.after_extract`）是規則 | #414 第 366 行「模式開了那個玩法組，scene 裡那一組的物件才放」改掉 |
| `monsters` 的生成點 | #412 2.4 | **決策點 Q4** | #412 2.4「開關」那一列 |
| 戰利品點 | #412 P13、統合宣告 S8 | 地圖的內容（和擺放點同一路） | — |
| `lag_compensation`、`limb_consequences` | #367 6 | 規則的組（2.3） | 不變 |

---

## 3. 模式檔：只放規則

### 3.1 改後的兩個出貨模式

`modes/core_pvp.json`：`rules` 加 `interaction`；`sets` `{}`；`arenas` 照 Q2。

訓練模式（現 `modes/sandbox.json`，名字照 Q1）：

```json
{
  "version": 1,
  "id": "training",
  "name": "訓練",
  "rules": {
    "movement": "rules/movement_rules.json",
    "damage": "rules/damage_rules.json",
    "death": "rules/death_rules.json",
    "interaction": "rules/interaction_rules.json"
  },
  "sets": {}
}
```

- 「不存檔」：#404 合併時在這裡加 `"result": "rules/result_no_write_back.json"`（D2）；#414 T 再換成 `entry`（`carried: false`，D13 B）。**本卡不做**：`result` 的種類還不在 gyo2（#404 未合併），本卡不搶 #404 的範圍（第 5 節）。
- 「無限重生」：現在兩個模式的 `death` 都是 3 秒後重生（`rules/death_rules.json`），已經是無限重生；不改。
- 「靶子、地上槍彈」：是 `pvp_training_v1` 這張**地圖**的內容，不寫在模式裡。
- 「不經安全屋」：是遠征（#414／#421 E1）的形狀，不寫在模式裡。

### 3.2 `arenas` 欄位：決策點 Q2

現在：`ModeContent::Plays`（`src/world/Modes.cpp:89-90`）＝`arenas` 空或包含那張圖；大廳、單人房的地圖清單照它（#367 11.2「`ModeChoice::maps`」）；Match 選錯以 exit 2 拒絕（U3 (a)）；#421 E1 的 `Offers`（模式能選哪些遠征）也照它。三個選項與推薦見第 7 節 Q2。

---

## 4. 單人房間可選模式（game-flow 3.3 修訂 9）

- **現在**：`SoloScreen.cpp:113-130`：`SoloRoomState state{modes.front(), 0}`，模式那一行顯示「モード: …（固定）」；按鈕是「開始」「マップ」「戻る」（game-flow 3.3 修訂 6）。
- **改後**：單人房間多一個「モード」按鈕（`pvp.mode`，和大廳同一個動作 id，`LobbyScreen.cpp:104-106`）：在已安裝的模式之間切換；切換後地圖清單換成那個模式能玩的（照 Q2），選中的地圖若還在就留著，不在就回第一個。「開始」→ `ScreenChange{SoloGame, map, mode}`（欄位已有）。loading 的「中止」回單人房間時帶回模式與地圖（現在只帶地圖）。
- **game-flow 宣告 3.3 的文字**（修訂 9）：「~~模式用已安裝模式清單的第一個（只顯示它的名字）~~（修訂 9）模式和大廳一樣可切換（已安裝的模式清單）」；按鈕列加「モード」。
- 預設：清單第一個（`core_pvp`），和現在相同；所以沒有切換時的行為不變。
- **和 #421 E1 的關係**：E1 把單人房的地圖清單改成遠征（`ExpeditionChoice`）、模式那一行照「段自帶模式時怎麼顯示」交 S1 定。本卡若先合，E1 合併時把「模式」按鈕接到它的遠征清單上（`Offers(mode, expedition)`）；E1 若先合，本卡照 E1 的形狀加按鈕。第 5 節。

---

## 5. 牽動清單：進行中的 PR／卡

查的時間：2026-12-03，`gh pr list --base gyo2`。

| PR／卡 | 狀態 | 碰到的地方 | 衝突？ | 誰先合、怎麼接 |
|---|---|---|---|---|
| **#404 存檔批**（`claude/gyo2-save-loadout`，head `2d1fcc619`） | draft；等 Linux 的 K5 | `result` 規則表（`core_pvp` 寫回、`sandbox` 不寫回，宣告 6.5）；`seat` 表；兩個模式檔的 `rules`；宣告 C1 的已知取捨 (2)「`core_pvp` 包含訓練圖」；`match_main.cpp` | **檔重疊**：`modes/*.json` 的 `rules`（各加一行，不同鍵）；若 Q1 改名，#404 的 `sandbox` 要跟著改成新 id（模式檔名、測試裡的 `FindMode("sandbox")`、宣告文字）。**設計不衝突**：C1／D2 已經把「不寫回」放在模式，正是本卡的原則。C1 的取捨 (2) 在本卡變得更明顯（Q3） | **本卡先合**（批次表把本卡排在訓練圖的最前面）。#404 合併時 merge gyo2、照 Q1 的 id 改名；本卡不動 `result`／`seat` |
| **#421 安全屋第一期**（`claude/gyo2-safehouse-phase1-e785a1`） | draft；E1 完成，T 等 #404 | E1：`Plays`→`Offers`、`ModeChoice::maps`→`expeditions`、`SoloScreen.cpp`、`LobbyScreen.cpp`、`match_main.cpp`；T：訓練的 `entry`；S1：安全屋模式與 scene 組（`merchants`、`stash`、`deploy`） | **檔重疊**：`SoloScreen.cpp`（本卡加模式按鈕、E1 改地圖清單）、`Modes.cpp`（`Plays`）、`GameplaySets`／`GameSets.cpp`（S1 要加種類）。**設計**：S1 的 scene 組照本卡的「scene 的種類」表加，不進模式的 `sets`；安全屋模式只放規則；T 的「訓練圖的模式填 `carried:false`」改成「訓練模式填」——意思相同，訓練＝模式。Q2 選 B 時 `Offers` 簡化（`room` 段一律可選，只剩固定段要檢查遠征本身） | **本卡先合**；#421 E1 已完成、在等 #404，合併時 merge gyo2 處理重疊（按鈕接到遠征清單；種類放 `SceneKind` 表）。本卡不改 E1 的檔以外的部分 |
| **#414 安全屋研究**（`claude/gyo2-safehouse-research-3e0811`） | draft（研究，第一期已核准） | `:313` 安全屋模式的 `sets`；`:366` 撤離點「模式開組才放」；`:17`「小林在房間選『訓練圖』」（遠征的名字） | **文字衝突**：`:313`、`:366` 照本卡改；`:17` 的「訓練圖」是遠征，不衝突（訓練模式＋任一遠征也成立） | 研究不再改版；改寫的地方由 #421 S1 開工時照本卡做，記在 #421 的宣告 |
| **#413 背包 I4 統合**（`claude/gyo2-inventory-i4-545dab`） | draft（宣告，Q1～Q3 已定，動工前核准未給） | Q3：`sandbox` 模式死亡留屍體（`death` 表）；例子「（sandbox 模式）A 撿到一個背包」 | **不衝突**：Q3 是規則、本來就放模式的 `death` 表；例子裡的背包是地上的物品，改後在任何模式的那張圖都撿得到。**改名**：Q1 選 A 時 `sandbox`→`training` | 本卡先合；I4 開工時照新 id |
| **#415 I4-net**（`claude/gyo2-i4-net-c875df`） | draft（宣告） | 追隨實體的隱藏、新實體的上限（net） | **不衝突**（宣告沒提模式、玩法組、scene） | 無先後 |
| **#411 商人**（`claude/gyo2-merchant`） | draft（宣告） | H1：「scene 有 `merchants` 組…安全屋模式開它」；H2 | **文字衝突**：H1 的「安全屋模式開它」改成「scene 有它就放」；`merchants` 是 scene 的種類，不進模式的 `sets`。程式還沒寫 | 本卡先合；商人卡開工時照 2.3 的表 |
| **#412 怪物研究**（`claude/gyo2-monster-ai-research-010289`） | draft（研究，U1～U6 已定） | 2.4「開關：模式沒列 `monsters` 就不生成」；「刷新、波次在模式的 `sets.monsters`」；P4；U1 (A)「模式只帶整體規則」 | **2.4「開關」那一列和原則衝突**（模式讓地圖上的怪物出現或消失）——決策點 Q4。U1 (A) 不衝突（部位規則跟種類、模式只帶整體規則，正是「模式只放規則」）。刷新、波次是規則，留在模式（Q4 選 A 時寫成規則表 `monsters`，不是 `sets`） | 怪物線排在正式地圖那一期；M1 開卡時照 Q4 |
| **#384 換槍**（`claude/gyo2-weapon-switch`） | draft（實作，L1 待合併前核准） | 不設玩法組（`-review-2b`）；AK 擺放點在 `scenes/pvp_arena.json`；測試對兩個出貨模式各跑一次 | **不衝突**：換槍本來就不跟模式。測試用 `FindMode("sandbox")` 的地方照 Q1 改名；改後 `core_pvp` 也撿得到 AK，換槍的測試照樣成立（它不依賴裝備從哪裡來） | 誰先合都可以；後合的 merge 時改 id |
| **#397 素手**（`claude/gyo2-unarmed-punch`） | draft（宣告） | 沒提模式、玩法組（`grep` 沒有 `sandbox`／`sets`） | 不衝突 | — |

### 5.1 比對值與 `MatchInfo`

| 值 | 改不改格式 | 值的變化 |
|---|---|---|
| `MatchInfo` 的欄位、`MatchInfoCodec` 的版本 | **不改** | — |
| `sceneDigest` | 不改格式（u64）；**語意改**：`GameContent::SceneDigest(mode, arena)` → `SceneDigest(arena)`，收 scene 的全部物件（`src/world/Scene.cpp:60-66` 拿掉 `on.Has` 的篩選） | `core_pvp` 在 `pvp_training_v1`：從空集合的值變成含門、靶子、擺放點；其他沒有 scene 的圖不變 |
| `rulesDigest` | 不改 | 兩個模式都變：`rules` 多 `interaction` 表；sandbox 的 `sets` 變空、`arenas` 照 Q2 |
| `arenaDigest`、`wallsDigest`、`characterDigest` | 不改 | 不變 |
| protocol hash | 不改 | 不變（登記固定，R1；種類表與規則組表的順序照現在的組表順序） |
| consistency fingerprint | — | 變：scene 種類與玩家功能的 System 拿掉 `pvp.mode.<組>` 條件與所屬的帶條件 set（兩端同一個 build，照樣相同） |
| `MismatchKind`、比對順序 | 不改 | `Scene` 不一致現在對所有模式都會發生（同一張圖兩端 scene 不同時） |

### 5.2 依賴舊行為的測試（改判定，第 6.2 節列檢證）

| 測試 | 舊判定 | 為什麼要改 |
|---|---|---|
| `tests/object_fps_pvp/world/DoorTests.cpp:167` `[pvp-interact-off]` | 核心 PvP 沒有門的實體 | 被推翻的行為本身（0.3） |
| `tests/object_fps_pvp/world/InteractionTests.cpp:187-213` `[pvp-interact-off]` | 核心 PvP 按 E 不產生 `Interacted`、沒有 `InteractionRules` | 同上：交互改成玩家的功能 |
| `SceneTests.cpp:95-101` 一帶、`[pvp-scene-digest]` | 沒開的組的物件不進 `sceneDigest` | 0.3：`sceneDigest` 收全部物件 |
| `ModeTests.cpp`、`GameplaySetTests.cpp` 中用 `needs` 或「scene 組受模式開關」的案 | `needs` 的錯誤；組關著時 scene 物件不放 | 2.1 拿掉 `needs`；2.3 拆表 |
| 核心 PvP 腳本 `tests/object_fps_pvp/script/CorePvpScript.cpp:395,591,604,708`（`arena = 0`＝`pvp_training_v1`、模式＝預設 `core_pvp`） | A/B 的基準：這張圖在核心 PvP 下沒有門、靶子、擺放點 | 改後這張圖在核心 PvP 下有它們——權威 digest **照設計會變**（6.2） |

---

## 6. 批次

**一條線、一個 PR**（這份宣告的 draft PR 接著放實作）。上段：資料格式（模式檔、scene 的語意、`sceneDigest`／`rulesDigest` 的內容）＋推翻已核准決定。

```
v8-arch-gyo2-map-is-map（一個 PR，開向 gyo2）
├─ 第 0 步｜Opus/high  ｜下段｜核心 PvP 腳本加模式參數；改前的輸出先存（三組，6.2）
├─ 第 1 步｜Opus/high  ｜上段｜scene 種類與模式脫鉤：SceneKind 表、PutScene／SceneDigest 不看模式、System 拿掉模式條件、needs 拿掉、interaction 規則表
├─ 第 2 步｜Opus/high  ｜上段｜模式檔：sandbox 照 Q1、arenas 照 Q2、Plays 與大廳／Match 的檢查、Go 服務（照 Q2）
├─ 第 3 步｜Opus/high  ｜下段｜單人房間的模式按鈕（game-flow 3.3 修訂 9）、中止帶回模式
└─ 第 4 步｜Opus/medium｜下段｜A/B、相關突變、文件同步、dev_log；審查 Opus/high、純淨 Code Review Fable/high
```

| 步 | 內容 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 |
|---|---|---|---|---|---|
| 0 | `CorePvpScript` 加 `--mode ID`（預設照舊）；用改前的 gyo2 跑三組存下：(a) `core_pvp`＠`pvp_corners_v1`、(b) `sandbox`＠`pvp_training_v1`、(c) `core_pvp`＠`pvp_training_v1`。證據放主 checkout `build/evidence/gyo2-map-is-map/` | 下段（測試工具，不動行為與資料契約） | Opus／high（要懂權威與網路的測試支援） | 併入第 4 步 | Opus／high（navigator：上段計畫的輸入不用小模型） |
| 1 | 2.1～2.4：`GameplaySet` 拆成 `SceneKind` 與規則的組；`PutScene`、`SceneDigest` 不收 `SetsOn`；`doors`、`targets`、`pickups` 的擺放點與 `interaction`、撿起的 System 不帶模式條件；`needs` 與它的讀檔檢查拿掉；`rules/interaction_rules.json` 與讀取；`InteractionRules`、`PickupRules` 改由規則表放；資料契約頁 `scene-format.zh-Hant.md` 改；5.2 的測試照新判定改 | **上段**：資料格式（模式檔的規則種類、scene 的語意）、比對值的內容、推翻 #367／#375 已核准的部分 | Opus／high | Opus／high | Opus／high |
| 2 | 3.1、3.2：照 Q1 改模式的 id／名字（`modes.json`、`asset_catalog.json` 的 `mode.*`、測試、Go `main_test.go` 的清單）；照 Q2 改 `arenas`、`Plays`、`ModeChoice::maps`、Match 的檢查與 exit 2 的測試 | **上段**：資料格式（模式檔的欄位）、Match 的命令列契約 | Opus／high | Opus／high | Opus／high |
| 3 | 第 4 節：單人房間的「モード」按鈕、清單、中止帶回模式；`pvp_room.json` 的按鈕；client 測試 | 下段（UI；`ScreenChange::mode` 已有，不改交換的形狀） | Opus／high（Client 多檔） | Opus／high | Opus／high |
| 4 | A/B（6.2）在 macOS；相關突變（D184：新的、find 在改動範圍、殺它的測試被改）；文件：`mode-config-declaration` 第 185、266 行等（0.3 表）加刪除線與指向本份、`interact-door-declaration` 3.1／5.4、`scene-format`、game-flow 3.3 修訂 9、批次表那一列；dev_log；每批的設計審查（Opus／high，唯讀）；純淨 Code Review（Fable／high，只給 git 範圍） | 下段（執行與紀錄）；但檢驗的是上段的成果，檢證者不用小模型 | Opus／medium | — | Opus／high |

- 模型都不超過主會話（Opus）；Fable 只在純淨 Code Review（navigator 規則，不另問）。
- 預計時間（推定）：第 0 步 1～2 h；第 1 步 4～6 h；第 2 步 2～4 h（Q2 選 B 時多 Go 與 Match 檢查的拆除）；第 3 步 2～3 h；第 4 步 3～4 h。合計約 12～19 h。超過 1.5 倍就停下回報。
- Linux 主機：不用（S5 不重量：讀圖、建牆的程式不改；A/B 在 macOS）。Windows 只跑 L1。L1 在 draft PR 上手動 dispatch。

### 6.1 停止條件

- 第 1 步做完，(a) 組的 A/B 不是逐位元相同 → 停，回報（表示「沒有 scene 的地圖」也被改到了）。
- 第 1 步做完，(b) 與 (c) 比對出 6.2 預期以外的差異 → 停，回報。
- 和 #404、#421 的檔重疊在動工時已經合進 gyo2（它們先合了）→ 照它們的形狀做，宣告裡的說法有出入就停下補宣告。

### 6.2 核心 PvP 的證明（改判定的檢證）

改後 `core_pvp`＠`pvp_training_v1` 的權威 digest **照設計會變**（地圖上的門、靶子、擺放點、地上的物品進來了）；這是使用者要的行為改變，不是回歸。所以基準改成下面三個比法：

| 組 | 改前 | 改後 | 判定 | 守的性質 |
|---|---|---|---|---|
| (a) | `core_pvp`＠`pvp_corners_v1`（沒有 scene） | 同左 | 權威 digest 逐位元相同 | 沒有 scene 的地圖上，核心 PvP 的規則沒動（只拿掉條件、搬 `reach`） |
| (b)→(c′) | `sandbox`＠`pvp_training_v1`（門、靶子、擺放點都開） | `core_pvp`＠`pvp_training_v1` | 權威 digest 逐位元相同 | 「核心 PvP 進訓練圖」＝改前「sandbox 進訓練圖」看到的地圖內容；兩個模式的 `movement`、`damage`、`death` 是同一個檔，`reach` 的值不變 |
| (c) | `core_pvp`＠`pvp_training_v1` | （只存證，不比） | 記下差異：門、靶子、擺放點、地上物品的格子 | 改判定前後的差異就是被推翻的那一條 |

- **緩的面**：`core_pvp`＠`pvp_training_v1` 不再和改前逐位元相同。**緊的面**：(b)→(c′) 是新的逐位元判定；`[pvp-interact-off]` 改成「沒有 scene 的地圖上，按 E 不產生 `Interacted`」（同一個性質換到沒有可交互物件的地圖）、加「任何模式進有 scene 的地圖，scene 的物件都在」。**緩掉的性質由誰守**：「核心 PvP 的規則沒變」由 (a) 與 (b)→(c′) 一起守。**證據**：主 checkout `build/evidence/gyo2-map-is-map/ab/`。
- 之後的批（I4、換槍、#404）用 (a) 與 (b)→(c′) 的同一支腳本當驗收的回歸基準。

### 6.3 新的測試（本機＋L1 三平台）

| 測試 | 判定 |
|---|---|
| world `[pvp-map-is-map]` | 每個出貨模式進 `pvp_training_v1`：門、靶子、擺放點的實體都在、狀態照 scene 的初值；進 `pvp_corners_v1`：一個都沒有 |
| world `[pvp-scene-digest]`（改） | scene 任一物件改一個值 → `sceneDigest` 變，和模式無關；同一張圖、兩個模式 → `sceneDigest` 相同 |
| world `[pvp-interaction-rules]` | 兩個模式的 `InteractionRules`／地上物品的伸手距離照 `rules/interaction_rules.json`；規則表的錯誤（缺欄、非正數、版本）各一案 |
| world `[pvp-interact-off]`（改） | 沒有可交互物件的地圖上按 E：除了 `PlayerInput` 之外的決策資料都和沒按時相同 |
| world `[pvp-set-off-*]`、`[pvp-set-on-*]`（留） | 規則的組照舊：關著不跑、不同步（測試自己的 probe 組） |
| client `[pvp-solo-mode]` | 單人房間按「モード」切換模式；地圖清單跟著換（照 Q2）；「開始」帶出選的模式；中止回來模式與地圖都留著 |
| Go `./services/...` | 出貨模式清單照 Q1 的 id；照 Q2 的 Match 檢查 |

相關突變（預定方向，實際在各步定）：`PutScene` 又看模式、`SceneDigest` 又篩組、scene 種類的 System 又帶模式條件、`interaction` 規則表的值沒放進 World、`ground_item_reach` 沒有時不退回 `reach`、單人房的模式按鈕不切換、中止不帶回模式。

---

## 7. 要使用者決定的點

只列推翻已定、和別家不同、或原則套上去拿不準的。

| # | 問題（遊戲的例子） | 選項 | 推薦 |
|---|---|---|---|
| **Q1** | `sandbox` 要不要改名成訓練模式？例：大廳的模式列現在寫「サンドボックス」，使用者自己說的是「訓練」（「訓練＝任何地圖＋訓練模式」，批次表）；#413 Q3 時也指出過「把訓練圖和 pvp 地圖混在一起了」 | **(A) id 改 `training`、名字「訓練」**；地圖 id `pvp_training_v1` 不動（那是地圖的名字，「訓練場」這張圖）<br>(B) id 留 `sandbox`，只改顯示名「訓練」<br>(C) 都不改 | **(A)**。機制：模式是一套規則，名字要說規則是什麼；改名越晚越貴（#404、#413、#384、#421 都已寫 `sandbox`，現在只有 35 處在程式與資料、都在進行中的卡裡）。取捨：#404、#384、#421 合併時要跟著改 id（第 5 節）；地圖 `pvp_training_v1` 與模式 `training` 同字，大廳上「訓練」＋「pvp_training_v1」看起來像重複——那是地圖的名字，之後要改地圖名另議 |
| **Q2** | 模式的 `arenas`（能玩哪些圖）留不留？例：改後的「訓練」要不要能進 `kiriyu_town_graybox`（沒有靶子的圖，進去就是不存檔的自由走動）？ | **(A) 留欄位，訓練改成 `[]`（全部）**：模式仍可以列能玩的圖<br>**(B) 拿掉 `arenas`**：每個模式都能玩每張圖；「這段該用哪個模式」這種策劃期的組合由遠征（#421 E1 的固定模式段）表達；`Plays` 拿掉，`Offers` 只剩遠征自己的檢查<br>(C) 換成「模式要求的物件種類」：模式寫 `needs_kinds: ["extracts"]`，scene 有那種物件的圖才算能玩（「地圖適應規則」的字面） | **(B)**。機制：使用者 U3 原話「遊戲規則也不應該綁定地圖」——模式列地圖 id 就是規則綁地圖；U3 同時說「這東西在策劃階段就應該決定」，而策劃期的組合現在有專門的資料：遠征（#414 P2、#421 E1，段可以固定模式）。(A) 改動最小，但留著一條綁定的路，sandbox 那行 `"arenas": ["pvp_training_v1"]` 就是這條路造成的。(C) 現在沒有模式真的需要（核心 PvP、訓練在哪張圖都能玩），有了撤離模式再看；屆時遠征也能先擋。取捨：(B) 要改 #421 E1 已完成的 `Offers` 與它的測試、Go 服務與 Match 的 exit 2 檢查，第 2 步多約 1～2 h；大廳上每個模式都列全部六張圖 |
| **Q3** | 「核心 PvP」進 `pvp_training_v1` 現在有地上的槍了——要不要擋「進訓練場撿槍、撤離帶回存檔」？例：小林單人選「核心 PvP」＋`pvp_training_v1`，撿 AK，Esc 撤離 → 單人撤離照核心 PvP 寫回（#404 C1）→ 存檔多一把 AK。`-inventory-settlement` 的理由正是「訓練圖不會變成反覆撿槍帶去 PvP 的地方」；#404 C1 也記過這個取捨（「`core_pvp` 包含訓練圖、排除要另改清單」） | **(A) 接受**：地上的槍是地圖的內容，帶不帶得走是模式的規則；想練習就選「訓練」（不寫回）。核心 PvP 進訓練場＝一張有戰利品的 PvP 圖<br>(B) 用遠征擋：出貨的遠征裡，`pvp_training_v1` 那一段固定「訓練」模式（#421 E1 的固定模式段），房間選這個遠征時模式由段決定<br>(C) 核心 PvP 的 `arenas` 排除 `pvp_training_v1`（Q2 選 A 才有） | **(A)**。機制：使用者的原則把「地圖上有什麼」和「結果留不留」分到兩邊；擋撿槍若靠「哪個模式能進哪張圖」，又回到規則綁地圖。商人給的射釘槍套組是免費、可重複領（#411 D1），撿 AK 帶回去的獲益有限；之後數值重設計（`-stat-layout-redesign-after-inventory`）再看。取捨：「訓練場撿槍帶走」這條路在核心 PvP 下會出現；(B) 不違反原則（遠征是策劃期的組合），想擋時是比 (C) 好的路，但會讓單人選了「核心 PvP」卻在玩「訓練」 |
| **Q4** | 怪物的生成點算地圖的內容還是規則？例：之後撤離圖的 scene 放了 6 個怪物生成點；一個「純 PvP」的模式進這張圖，怪物要不要出來？#412 2.4 寫「模式沒列 `monsters` 就不生成」，和原則衝突 | **(A) 生成點是地圖的內容**：有生成點就生怪；模式只帶刷新、波次、上限等規則（寫成規則表 `monsters`，不是 `sets`），且不設「上限 0＝不生」這種開關；想要沒有怪物的 PvP，就用沒有生成點的圖（或遠征）<br>(B) 生成點是地圖的內容，但「這一場有沒有怪物」算規則（像 PvE 開關）：模式可以整個關掉 | **(A)**。機制：「模式不讓地圖上的東西出現或消失」，生成點生出來的怪物就是地圖上的東西；(B) 等於把 #367 第 185 行的做法留給怪物。別家：L4D 的導演（記憶、未確認）依難度調刷怪的量，但生成區域屬於地圖。取捨：(A) 下同一張撤離圖不能直接拿來做純 PvP，要另一份 scene（另一個 arena＝同一個 map＋另一個 scene，#375 的分層本來就允許）。這條只寫進本份與 #412 的牽動，怪物線開卡（M1）時照做 |

卡片自己判的（不是決策點，列出來讓你知道；要改就說）：

- 2.1 的分類（門、靶子、擺放點＝地圖；交互、撿起＝玩家的功能；伸手距離＝規則）；`needs` 拿掉。
- 2.2：伸手距離進新的規則表 `interaction`（照 #379 B 的判準，不另開決策點）。
- 2.3：`sets` 的機制留給規則那一側的組；`GameplaySet` 拆成兩張表；scene 檔的欄位名 `set` 不改。
- 2.4 (S1)：System 拿掉模式條件、不加新條件（Bevy、Unity 的預設）。
- 擺放點的 `respawn`（多久補一件）留在 scene 的資料（I2 Q5 使用者已定，本份不重開）：它是「這個點會補貨」，屬於地圖的設計；之後若要「某模式補得比較快」，加成規則表的倍率，不把點拿掉。
- 3.1：「不存檔」的 `result`／`entry` 不在本卡加（#404、#414 T 的範圍）；本卡只把訓練模式的規則表準備好。
- 5、6.2：本卡排在 #404、#421 之前合；A/B 改成 6.2 的三組。

## 8. 沒查到、未確認的

- Unreal（`AWorldSettings`、Lyra 的 `DefaultGameplayExperience`）、Source（TF2 的 `tf_logic_*`）、DOOM 3（`not_multiplayer`）、L4D 的導演：本機沒有源碼（`source-sdk-2013-files`、`doom3-files` 只有怪物研究抓的幾個檔），憑記憶。
- GYO Kernel 的 run condition 能不能收唯讀 Query（2.4 (S2) 需要）：沒查，(S1) 用不到。
- 拿掉模式條件後，沒有門的地圖每步多跑約 8 個空 Query 的 System：沒有量；預期是微秒級，第 4 步若 A/B 的計時有明顯差異再量。

## 修訂紀錄

- 修訂 0（2026-12-03）：初版，交動工前核准。
