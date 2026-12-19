# 地圖與模式分開：事前宣告（`v8-arch-gyo2-map-is-map`）

任務卡「地圖與模式分開」，2026-12-03。這一階段只寫事前宣告，交使用者「動工前核准」；核准前不寫實作程式。作者 Opus 5.5／high。

**修訂 1（2026-12-03）**：照使用者同日的三個更正改寫（HANDOFF `v8-arch-gyo2-map-is-map` 第 (3)(4)(6) 點，gyo2 `43943029`、`a71f6a42`；主會話轉交）：(3) 單人只有生存、不可選，地圖不限；(4) 訓練圖「不存檔、無限重生」由誰帶未定，列成問題；(6) 一局的規則＝「單人／多人」×「生存／合作」兩軸的組合；另加使用者的要求「不要用臨時方案，得從底層開始處理」。修訂 0（`d8a654791`）的「單人房間加模式按鈕」「訓練寫成模式」「`sets` 留給規則那一側的組」都撤回。

**修訂 2（2026-12-03）**：第 8 節 Q1～Q6 使用者全部照推薦（Q1 A、Q2 B、Q3 A、Q4 A、Q5 A、Q6 A；HANDOFF `v8-arch-gyo2-map-is-map-q1-q6`，side chat 轉主會話），記在第 8.1 節；#421 E1 先於本卡合併（`v8-arch-gyo2-421-e1-before-422`），第 7 節 #404、#421 兩列跟著改。**動工前核准還沒給**（要使用者在主會話說），核准前不實作。

**實作（2026-12-03）**：動工前核准 `v8-arch-gyo2-map-is-map-start-impl`。實作和本份不同的地方列在[合併前核准](map-is-map-merge-approval.zh-Hant.md)第 2 節；正文只改 6.3 `[pvp-rules-layers]` 的一句（加刪除線），其餘保留核准時的寫法。

出處：HANDOFF `v8-arch-gyo2-map-is-map`（決定全文）、`-mode-config-u3`、`-map-scene-split`、`-inventory-settlement`、`-save-loadout-c`／`-d`、`-keep-seat-seconds-in-config`、`-safehouse-414-rev4-answers`、`-game-flow-spec-1202`；`mode-config-declaration.zh-Hant.md`（#367）、`interact-door-declaration.zh-Hant.md`（#375）、`arena-rules-split-declaration.zh-Hant.md`（#379）、`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md` 3.3、`rebuild-batch-plan.zh-Hant.md`〈遊戲流程規格帶出的功能〉。基底 gyo2 `a71f6a42d`。

---

## 0. 前提與結論先講

### 0.1 遊戲的例子（這張卡要的結果）

- **改前**：小林單人進 `pvp_training_v1`，模式是已安裝清單的第一個（`core_pvp`），門、靶子、地上的槍都沒有；要看到它們，得用 Match `--mode sandbox` 再 Client `--connect`，或從多人大廳選「サンドボックス」。
- **改後**：小林單人進 `pvp_training_v1`——單人只有「生存」——門、靶子、地上的槍都在，因為那是這張地圖本身。多人大廳選「生存」進同一張圖，也一樣都在；之後有了「合作」，也一樣。小林進 `pvp_corners_v1`，那張圖沒有門和靶子，就沒有；任何規則都不會替它變出來或拿掉。
- **一局的規則**＝兩個軸各給一份：「單人」（本機跑、存檔在本機、暫停時世界停）或「多人」（連 Match、斷線保留座位、暫停時世界不停），配上「生存」（能打傷任何人、各自出生）或「合作」（不能打傷隊友、同一個安全屋出生）。單人只有生存，所以有三種組合：單人＋生存、多人＋生存、多人＋合作。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| **地圖就是地圖；規則不改地圖現狀**：地圖（場景檔）放的東西永遠照地圖生成；規則（移動、傷害、死亡、結算寫不寫回、重生等）不讓地圖上的東西出現或消失 | `v8-arch-gyo2-map-is-map` (1)(2) |
| **單人只有生存一種，不可選；地圖不限** | 同上 (3)（使用者原話「單人模式只有生存，但是不管你是什麼圖。」） |
| **一局的規則＝「單人／多人」×「生存／合作（聯機）」兩軸的組合**，兩軸各自是一份規則 | 同上 (6)（原話「單人和多人規則不同，生存和聯機也是另一種規則，這個是一個組合。」「對，聯機就是合作」） |
| 訓練圖「不存檔、無限重生」由誰帶未定，在本份列成問題 | 同上 (4) |
| **從底層修，不用臨時方案**：不接受只改內容檔或排序（把 `sandbox` 排第一、`arenas` 改空、讓單人走 sandbox）；結構本身要改，該拿掉的拿掉，不在上面疊一層去繞 | 使用者 2026-12-03（原話「不要用臨時方案，得從底層開始處理。」，主會話轉交） |
| 遊戲規則不綁定地圖；地圖適應規則，不由地圖決定規則；（模式，地圖）的組合「在策劃階段就應該決定，而不是在執行期判斷」 | `-mode-config-u3` |
| Map＝毛坯房；Scene＝裝修；arena＝一個 map＋一個 scene | `-map-scene-split` |
| 斷線保留座位的秒數 `hold_seconds` 是規則表的值、進 `rulesDigest`、程式碼沒有預設 | `-keep-seat-seconds-in-config`（A） |
| 遠征（`expedition`）＝房間選的「完整地圖」：一條照順序的段，每段＝arena＋規則；規格的訓練圖是一段的遠征、不經安全屋 | #414 P2、`-map-chain-is-mission`；#421 E1（未合併） |
| Engine 只給機制；ECS 相關以 Bevy 為主參考 | AGENTS §1、批次表〈每批的設計審查〉第 5 項 |

### 0.3 推翻、刪除的既有東西

| 位置 | 原本 | 改後 |
|---|---|---|
| `mode-config-declaration.zh-Hant.md:185`、`:266`；`:27`、`:229`（R1 的「component 只在組開著時放」） | 模式開組決定地圖物件放不放 | 地圖物件一律照 scene 放（使用者已推翻，本份落實） |
| #367 的**玩法組機制整個**（`mode-config-declaration.zh-Hant.md` 2.3 R1 的「帶模式條件的 set」、2.4、6 的 `lag_compensation`／`limb_consequences` 掛法）：模式檔 `sets`、`GameplaySet::readMode`、`ActiveMode::on`／`SetsOn`、`GameplaySetOn`（`pvp.mode.<組>` 條件）、`pvp.<組>.fixed`／`.frame` 兩個 Kernel set、`needs` | 模式開關一組 System 與它在地圖上的物件 | **刪除**（第 3.4 節）。理由：出貨的使用者全是地圖物件；剩下的預定使用者（PV3、G6 的後果）到時候用規則表的值當條件（Kernel 已有的帶值條件），不需要一張開關表 |
| `interact-door-declaration.zh-Hant.md:190`、`:200`、`:348`；`games/object_fps_pvp/docs/scene-format.zh-Hant.md:33,51-52,58` | 門放不放、`sceneDigest` 收哪些物件看模式 | 一律放、全部收 |
| **一張模式清單**（`modes/modes.json`：`core_pvp`、`sandbox`；單人取第一個、多人在清單裡選） | 兩軸壓成一張清單 | 改成兩軸各自的資料（第 2 節）；`sandbox` 模式**刪除**（Q3） |
| 模式檔的 `arenas`、`ModeContent::Plays`、`GameContent::Plays`、Match 的「模式不玩這張圖 → exit 2」 | 模式列能玩的地圖 | **刪除**（Q4 推薦） |
| game-flow 3.3（修訂 8）「模式用已安裝模式清單的第一個」 | 單人模式＝清單第一個 | 單人＝生存（資料說哪個隊伍規則能單人玩，第 2.4 節） |
| 修訂 0 本份的 Q1～Q4 與「單人房間加模式按鈕」 | — | 撤回 |

### 0.4 結論

**前提：這是作者能處理的。**哪些東西屬於地圖、規則怎麼分軸、怎麼組合，是遊戲的資料契約與遊戲層的膠水；Engine 已經有要用的機制（Kernel 的 Query、帶值 run condition；net 的 `Placed`），不新增機制。

1. **地圖物件與規則脫鉤**：每一端在 `Prepare` 照 scene 放全部物件；它們的 System 不帶任何模式條件，照 Query 有沒有東西做事。玩家的功能（按 E、撿地上的東西）一律在。#367 的玩法組機制整個拿掉。
2. **規則分三層、各一份資料**：共通規則（兩軸都不屬於：移動、墜落傷害、交互距離…）、**端軸**（單人／多人：`plays/solo.json`、`plays/multi.json`，多人那份放 `seat`）、**隊伍軸**（生存／合作：`teams/*.json`，現在只有 `survival`）。一局＝共通＋端＋隊伍，照固定順序組成；同一個規則種類只能出現在一層（第 2 節，Q1）。
3. **訓練圖的「不存檔、無限重生」**：推薦由遠征的段帶（「場地規則」，Q2）；它不是第三個玩家可選的軸，是策劃期寫在遠征裡的組合。本卡只定格式與歸屬，實作落在 #421 T（它本來就要做訓練不存檔）。
4. **畫面**：大廳選隊伍規則（現在只有「生存」）＋地圖；單人房間不選規則，固定顯示「生存」，地圖不限。
5. **格式**：模式檔換成隊伍規則檔（新目錄、新欄位）；`MatchInfo` 的 `modeId` 改名 `teamId`、Codec 版本加一；`rulesDigest` 改成三層組成後的值；`sceneDigest` 收 scene 的全部物件；Go 房間服務的模式清單改讀隊伍規則清單（第 5 節）。

---

## 1. 成熟方案

查證等級：**源碼**（本機 `~/Code/GitHome`，附檔名與行號）、**未確認**（憑記憶、本機沒有源碼）。

### 1.1 場景物件 vs 規則

| 家 | 位置 | 看到的 |
|---|---|---|
| **Bevy**（主參考，`bevy` 6a911653f） | `crates/bevy_world_serialization/src/dynamic_world.rs:92-111` | scene 寫進 World：檔裡**每一個**實體都生成，沒有「依模式挑」的參數 |
| | `examples/showcase/alien_cake_addict.rs:30,40,124` | `OnEnter(Playing)` 跑 `setup` 生成整張棋盤；狀態決定**什麼時候**生成與哪些 System 跑（`run_if(in_state(...))`），不挑關卡裡的物件 |
| | `crates/bevy_ecs/src/schedule/condition.rs:1199-1201` `any_with_component` | 「有這種東西才跑」是選用的條件；System 預設每次都跑，空 Query 沒有工作 |
| **Unity Entities**（`com.unity.entities` 4630ff5） | `Unity.Entities/SystemState.cs:666-700` `ShouldRunSystem` | `RequireForUpdate`／`[RequireMatchingQueriesForUpdate]`（`RequireMatchingQueriesForUpdateAttribute.cs:26`）時看 Query 有沒有東西；都沒有時一律跑（`:699`） |
| | `Unity.Scenes/SceneSystem.cs:381`；`LoadParameters`（`:36-53`） | 載入 subscene＝它的全部實體；參數只有 `AutoLoad`、`Flags`、`Priority`，沒有模式 |
| **Godot**（`godot` 94fc09c） | `scene/resources/packed_scene.cpp:222` `SceneState::instantiate` | 實例化場景＝建出全部節點；`scene/`、`core/` 沒有遊戲模式的型別 |

共同點：**關卡照檔生成全部物件；規則管行為與流程**。GYO 照做。

### 1.2 「端」與「規則」是兩個軸

| 家 | 位置 | 看到的 |
|---|---|---|
| **lightyear**（`736e1695`） | `examples/common/src/cli.rs:309-365` `enum Mode { Client, P2P, Server, Separate, HostClient }`；`examples/fps/src/main.rs:43-57` 依 `cli.mode` 掛 client／server 的 plugin | 「這個程序是哪一端」由啟動方式決定，和遊戲規則（共用的 plugin）分開；同一套遊戲規則在每一種端都用 |
| **Bevy** | `crates/bevy_state/src/state/computed_states.rs:68` `ComputedStates`；`examples/state/computed_states.rs:145-174`（`Tutorial` 由 `(TutorialState, InGame, Option<IsPaused>)` 算出） | 兩個獨立的狀態各自存在，需要「組合後的結果」時另算一個；組合不寫成一張攤平的列舉 |
| **GYO 現況** | `games/object_fps_pvp/include/object_fps_pvp/world/PvpWorld.hpp:31` 三種端（Match、Client、Local）；`src/client/ClientWorld.cpp:2482-2484` 單人的暫停讓 `Solo` World 停（「a Match does not wait」） | 端軸的**行為**已經在程式裡（Local 沒有 net、暫停會停）；缺的是它的**規則值**（例：`seat`）沒有自己的家 |
| **Unreal**（**未確認**，本機沒有源碼） | `ENetMode`（`NM_Standalone`、`NM_DedicatedServer`、`NM_ListenServer`、`NM_Client`）由啟動方式決定；`AGameModeBase` 是規則，只存在於伺服器（或單機），同一個 GameMode 類別在單機與伺服器都能用，需要時用 `GetNetMode()` 分支 | 端（NetMode）與規則（GameMode）是兩個軸 |
| **Unreal／Lyra、TF2**（**未確認**） | `AWorldSettings` 可替這張地圖指定預設 GameMode；Lyra 的 `DefaultGameplayExperience`；TF2 用放在地圖裡的邏輯實體決定玩法 | **地圖決定規則**——和使用者的原則相反，不採用 |
| **L4D**（**未確認**） | mission 檔列一條地圖鏈；同一張圖在戰役、對抗等「模式」下玩，模式是玩家在大廳選的 | 地圖鏈（≈ GYO 的遠征）與模式分開 |

共同點：**端（單機、伺服器、Client）由程式怎麼啟動決定，規則是另一份資料**；兩者需要組合時另算，不攤平成一張清單。GYO 的現行「一張模式清單」正是把兩軸攤平了。

### 1.3 和 Bevy 的接合點

- scene 的種類＝把 component 放上實體的資料（Bevy 的 scene；GYO 沒有 reflection，每個種類一個 reader，#375 1.4 已定）。
- 端軸＝程式的端種類（lightyear 的 `Mode`）加上它的規則值；隊伍軸＝一個 Resource；組合後的規則＝各規則表的 Resource（照 `ComputedStates` 的「組合另算」）。
- 不再有「帶模式條件的 System set」。沒有新的偏離。

---

## 2. 規則的兩軸與共通規則

### 2.1 判準

| 問 | 是 → |
|---|---|
| 換一個模式（任何軸），這東西還在不在地圖上？ | 在 → **地圖的內容**（scene 物件），不是規則 |
| 單人與多人時這條規則不同嗎？ | 不同 → **端軸** |
| 生存與合作時這條規則不同嗎？ | 不同 → **隊伍軸** |
| 兩個都不是 | **共通規則**（遊戲本身的規則） |
| 換一個「地方」（訓練場、安全屋、正式地圖）就不同 | **場地規則**（Q2 已定 B：由遠征的段帶） |

### 2.2 現有規則逐項歸屬

| 規則（現在在哪） | 歸屬 | 理由 |
|---|---|---|
| `movement`（`rules/movement_rules.json`，模式的 `rules`） | **共通** | 走多快、跳多高，單人多人、生存合作都一樣 |
| `damage` 的墜落傷害（`rules/damage_rules.json`） | **共通** | 同上 |
| 友傷（還沒有，#414 S1 預定加在 `damage`） | **隊伍軸** | 規格：生存與合作的差別之一是能不能打傷隊友 |
| 安全屋「不受傷」（還沒有，#414 S1） | **場地規則**（Q2） | 是「這個地方」的規則，不分軸 |
| `death`（`rules/death_rules.json`：3 秒後重生） | **共通**；訓練的「無限重生」與正式地圖的「死了就結算」是**場地規則**（Q2） | 單人多人、生存合作的死亡處理相同；不同的是地方 |
| 伸手距離（模式 `sets.interaction.reach`、`sets.pickups.reach`） | **共通**（新表 `interaction`） | 按 E 能伸多遠，各軸都一樣（照 #379 B 的判準放規則表） |
| `seat`（斷線保留座位，#404 加在模式的 `rules`） | **端軸：多人** | 單人沒有連線、沒有座位 |
| 結算：**寫在哪**（單人寫本機存檔；多人上繳給 Match、Match 回 `CarriedOut`，#404） | **端軸**（程式的行為，不是值） | 單人與多人的存檔流程不同 |
| 結算：**寫不寫回**（`result.write_back`，#404 C1 放模式） | **場地規則**（Q2） | 訓練場不寫、正式地圖寫；和單人多人、生存合作無關 |
| 結算：**撤離後去哪**（`result.after_extract`，#414 S2：合作等、生存走） | **隊伍軸** | 規格的生存／合作差別 |
| 進場收不收「身上」（`entry.carried`，#414 T） | **場地規則**（Q2） | 安全屋與訓練場不收、正式地圖收 |
| 從同一個安全屋出生（規格） | **隊伍軸** | 規格的生存／合作差別 |
| 暫停時世界停不停（`ClientWorld.cpp:2484`） | **端軸**（程式的行為） | 已在程式裡，不需要資料 |
| 自動重連、上繳重送、net 秒數（`client.json`、`match.json`） | 不是規則（端的運作參數，`-keep-seat-seconds-in-config`） | 照舊 |

### 2.3 資料放哪、怎麼組合（Q1 已定 A）

```
assets/object_fps_pvp/
├── rules/rules.json          共通規則：{ version, rules: { movement, damage, death, interaction } }
├── plays/solo.json           端軸「單人」：{ version, rules: {} }
├── plays/multi.json          端軸「多人」：{ version, rules: { seat } }（seat 由 #404 帶進來）
├── teams/teams.json          隊伍軸的安裝清單（照 maps/arenas.json；第一個是大廳的預設）
├── teams/survival.json       { version, id: "survival", name: "生存", solo: true, rules: {} }
└── （之後）teams/coop.json   { …, id: "coop", name: "合作", solo: false, rules: { 友傷、after_extract… } }
```

- **組合**：一局的規則表＝共通 ∪ 端（單人或多人，由這個 World 的端決定，不是選的）∪ 隊伍（房間選的；單人＝`solo: true` 的那一個）∪ 場地（Q2）。**同一個種類只能出現在一層**：讀檔時兩層都列同一個種類就是讀取失敗（說哪兩層）。不做「後面的蓋前面」：哪一層擁有哪個種類一眼就看得出來，也不會有「這局的移動速度到底是哪一份」的問題。
- **為什麼端軸也是資料檔、不只是程式**：它的行為（暫停、存檔流程）在程式裡，但它有自己的規則值（`seat.hold_seconds`，使用者定的「給作者設定、進 `rulesDigest`」）；放在隊伍軸會讓「生存」帶一個單人用不到的值。
- **單人只有生存怎麼寫成資料**：隊伍規則檔的 `solo`（單人能不能玩這個隊伍規則）。單人房間用 `solo: true` 的那一個；出貨只有 `survival` 是。讀取時：`solo: true` 的不是剛好一個 → 讀取失敗（使用者定「單人只有生存」：一個，不是選）。合作 `solo: false`。
- **程式的型別**：`ModeContent` 拆成 `TeamRules`（隊伍軸）與 `PlayRules`（端軸）；`CommonRules`；組合後的 `RoundRules`（每種規則表一個欄位，`GameRulesOf` 由它組 `GameRules`）。

### 2.4 現行程式裡的「模式」要改的地方（全列）

| 現在 | 改後 |
|---|---|
| `include/object_fps_pvp/world/Modes.hpp`、`src/world/Modes.cpp`（`ModeFile`、`ModeContent`、`LoadModes`、`RulesDigest`、`Plays`） | 拆成 `Rules`（共通）、`Plays`（端）、`Teams`（隊伍）三個讀檔；`Plays()` 刪除 |
| `world::WorldOptions::mode`（模式的 index） | `team`（隊伍規則的 index）；端由 `WorldOptions` 既有的端種類決定 |
| `ActiveMode`（`id`、`rulesDigest`、`on`） | 刪除 `on`；改名 `ActiveRules`（`teamId`、`rulesDigest`），不是決策資料 |
| `GameContent::modes`、`FindMode`、`Plays`、`SceneDigest(mode, arena)`、`GameRulesOf(content, mode, arena)` | `teams`、`FindTeam`；`Plays` 刪除；`SceneDigest(arena)`；`GameRulesOf(content, end, team, arena)` |
| `ModeChoice`（`id`、`name`、`maps`）、`ModeText` | `TeamChoice`（`id`、`name`）；地圖清單不再依模式（全部） |
| Match `--mode ID`（`src/match_main.cpp`） | `--team ID`；沒有就用 `teams.json` 的第一個；「這個模式不玩這張圖」的 exit 2 刪除 |
| `ScreenChange::mode` | `team` |
| `SoloScreen.cpp:113-130`（`modes.front()`、「モード: …（固定）」） | `solo: true` 的隊伍規則；顯示「ルール: 生存」 |

---

## 3. 地圖物件與模式脫鉤

### 3.1 現有四個玩法組的分類（`src/world/GameSets.cpp:12`）

| 組 | 現在有什麼 | 分類 | 改成 |
|---|---|---|---|
| `doors` | scene 物件（`DoorShape`、`DoorState`）；`PoseDoors`、`OperateDoors`（`src/world/Doors.cpp:146-162`） | **地圖的內容** | scene 的種類；System 不帶條件 |
| `targets` | scene 物件（`TargetShape`、`TargetState`）；`DamageTargets`、`ResetTargets`（`src/world/Targets.cpp:151-171`） | **地圖的內容** | 同上 |
| `pickups` | 擺放點（`PickupPoint`、`PickupSlot`、`SpawnPickups`）；地上物品的姿勢（`PoseGroundItems`）；撿起（`PickUpItems`）；`reach`（`src/world/Pickups.cpp:228-241,298-327`） | 擺放點＝**地圖的內容**；撿起與地上物品＝**玩家的功能**（I4 的屍體、掉落物也要能撿）；`reach`＝**共通規則** | 擺放點是 scene 的種類；`PoseGroundItems`、`PickUpItems` 一律登記、不帶條件；`reach` 進 `interaction` 表 |
| `interaction` | `Interactable`、`InteractionReach`、`InteractionRules`；`JudgeInteractions`（`src/world/Interaction.cpp:73-109`） | **玩家的功能**；`reach`＝**共通規則** | 一律登記、不帶條件；`reach` 進 `interaction` 表 |

新的規則表 `rules/interaction_rules.json`：`{ "version": 1, "reach": 1.5, "ground_item_reach": 2.0 }`（現值：`InteractionRules::reach` 1.5，`include/object_fps_pvp/world/Interaction.hpp:29-31`；sandbox 的 `pickups.reach` 2.0，`assets/object_fps_pvp/modes/sandbox.json:12`）。門自己的 `reach`（scene 資料、`InteractionReach`）是地圖的內容，不動。

### 3.2 scene 的種類

- `GameplaySet` 換成 `SceneKind`：名字（scene 檔 `objects[].set` 的值）、登記函式、`readScene`。表是遊戲程式的一張固定表（`GameSets()` 改名 `SceneKinds()`），登記一律做（和現在一樣固定登記，protocol hash 不變）。
- `PutScene(scene, world)`、`SceneDigest(scene, kinds)`：不收 `SetsOn`（`src/world/Scene.cpp:60-66,78-81` 的 `on.Has` 篩選刪除）。
- scene 檔的欄位名 `set` 不改（檔不用重寫）；資料契約頁把意思寫成「物件的種類」。這是名字的取捨：改成 `kind` 要改三份出貨 scene 與所有測試的 scene，換來的是名字更準；**卡片判不改**，要改就說。

### 3.3 System 跟著「地圖上有沒有這種物件」跑：不加條件

| | 做法 | 判定 |
|---|---|---|
| (S1) | **不帶任何條件**：每步都跑，Query 空就沒有工作 | **採用**：Bevy、Unity 的預設（1.1）；「跟著有沒有物件」由 Query 本身表達 |
| (S2) | Kernel 加 `AnyWith<T>`（Bevy `any_with_component`） | 不採：Engine 的新公開介面，沒有量到空 Query 的代價；GYO 的條件能不能收唯讀 Query **未確認** |
| (S3) | 遊戲層記「這一場放了哪些種類」的 Resource，條件讀它 | 不採：同一件事記兩次 |

代價：沒有門的地圖上每步多跑約 8 個空 Query 的 System（門 2、靶子 2、撿起 3、交互 1）。

### 3.4 #367 玩法組機制的刪除

刪除：模式檔的 `sets`；`GameplaySet::readMode`、`SetReader`、`SetData`、`SetBlocks`、`ReadSetBlocks`（`include/object_fps_pvp/world/GameplaySets.hpp:37-47,115-122`）；`SetsOn`、`ActiveMode::on`（`:99-112`）；`GameplaySetOn`、`GameplaySetFixed`／`GameplaySetFrame` 與兩個 Kernel set（`:80-82,124-125`）；`needs`（`:71-73`）與它的讀檔檢查（`src/world/Modes.cpp:175-185`）；`GameplaySetSystem` 換成不帶 set 的 `SceneKindSystem`（只留 schedule、stage、after、authority）。

**保留**：Kernel 的帶值 run condition（`Condition<&Fn>(name, value)`、`ResourceEquals` 等，#367 第 12 節，Engine 的機制，有 Kernel 自己的測試）。

**之後要「這套規則多跑幾個 System」的批怎麼做**（PV3 延遲補償、G6 的部位後果）：規則表帶它的設定（例：`lag_compensation: { max_rewind_ms }`），System 用 Kernel 的帶值條件讀那張表的 Resource（`ResourceExists<LagCompensationRules>`）。這是 Bevy 的 `run_if(resource_exists::<T>)` 的寫法；不需要模式層的開關表。各批照自己的宣告做。

**測試**：`tests/object_fps_pvp/world/GameplaySetTests.cpp` 的 probe 組與 `[pvp-set-off-*]`、`[pvp-set-on-*]` 驗的是被刪除的機制，**整檔刪除**；「關著的東西不跑、不同步」改由規則表的條件在各批自己測。突變 `mode-config` 那一組裡 find 落在刪除範圍的，一併刪除並在 dev_log 列出（改判定的檢證，6.2）。

---

## 4. 訓練圖的「不存檔、無限重生」由誰帶（Q2）

規格的訓練圖（批次表〈遊戲流程規格帶出的功能〉）：不存檔、靶子、地上槍彈、無限重生、不經安全屋。其中**靶子、地上槍彈**是 `pvp_training_v1` 這張地圖的內容（第 3 節）；**不經安全屋**是遠征的形狀（一段，#414）；剩下**不存檔、無限重生**要有一個家。選項與推薦見第 7 節 Q2。這裡寫推薦的 (B) 長什麼樣：

- 遠征的段：`{ "arena": "pvp_training_v1", "stage": "training" }`——#421 E1 的段是 `{arena, mode}`，`mode` 是模式 id 或 `room`；改成 **`stage`（場地規則）**，房間選的隊伍規則一律套用（不再有 `room` 這個值，也不再有「段固定模式」：段固定的是場地，不是隊伍）。
- 場地規則檔 `stages/<id>.json`：`{ version, id, rules: { … } }`，種類是「換一個地方就不同」的那幾種：`result`（寫不寫回）、`entry`（收不收「身上」）、`death`（訓練＝重生、正式地圖＝結算）、安全屋的不受傷。共通規則裡的同種類就要拿掉（同一種類只能在一層，2.3）。
- 出貨：`stages/training.json`（`entry.carried: false`、`death` 重生）給 `pvp_training_v1` 那個遠征；其他五張圖的一段遠征用 `stages/field.json`（現在的行為：寫回、重生）；安全屋（#421 S1）用 `stages/safehouse.json`。
- **實作不在本卡**：#421 T（`v8-product-training-no-save`）本來就要加 `entry` 並讓訓練圖不讀不寫；Q2 選 (B) 時，T 把它寫在 `stages/training.json`，不寫在模式。本卡只在第 2.2 節把歸屬定下、在 #421 的牽動裡寫明。
- 為什麼不是第三個「軸」：玩家不選它，房間選的是遠征（「完整地圖」），場地規則是策劃期寫在遠征裡的（U3「在策劃階段就應該決定」）。

---

## 5. 會刪除、會改格式的東西（全列）

| 東西 | 刪除／改格式 | 內容 |
|---|---|---|
| `assets/object_fps_pvp/modes/`（`modes.json`、`core_pvp.json`、`sandbox.json`） | **刪除** | 換成 `rules/rules.json`、`plays/solo.json`、`plays/multi.json`、`teams/teams.json`、`teams/survival.json`（2.3） |
| `rules/interaction_rules.json` | **新增** | 3.1 |
| 模式檔的 `sets`、`arenas` 欄位 | **刪除** | 隊伍規則檔沒有這兩欄 |
| `asset_catalog.json` 的 `mode.core_pvp`、`mode.sandbox` | 改 | `team.survival`、`play.solo`、`play.multi`、`rules.common`（照現有命名） |
| scene 檔（`scenes/*.json`） | **格式不變**；語意改（`set`＝物件的種類、全部放） | 資料契約頁 `scene-format.zh-Hant.md` 改寫第 33、51-52、58 行 |
| `MatchInfo` | **改格式**：`modeId` → `teamId`；`MatchInfoCodec` 版本加一 | 欄位的意思變了（隊伍規則，不是一張攤平清單的項目），改名讓舊 Client 不會把它讀成模式。端軸不進 `MatchInfo`：Match 與 Client 都是多人，單人（Local）沒有 `MatchInfo` |
| `rulesDigest` | 值的組成改 | 共通＋端（多人）＋隊伍（＋場地，Q2 (B) 由 #421 T 加）組成後的每張規則表；不再含 `sets`、`arenas`。Client 與 Match 都用「多人」端算，兩端相同 |
| `sceneDigest` | 值的組成改 | scene 的全部物件（不看模式） |
| `arenaDigest`、`wallsDigest`、`characterDigest` | 不變 | — |
| `MismatchKind::Mode` | 改名 `Team` | 原因字串照改 |
| protocol hash | 變（`MatchInfoCodec` 版本） | — |
| consistency fingerprint | 變（拿掉 `pvp.mode.*` 條件與帶條件的 set） | 兩端同一個 build，照樣相同 |
| Go 房間服務（`games/object_fps_pvp/services/rooms/rooms.go:44-47,73,109,242-264`、`cmd/services/main.go` 讀 `modes/modes.json`） | **改格式**：房間的 `mode` → `team`，清單改讀 `teams/teams.json`；`unknown_mode` → `unknown_team` | Gateway 外部協議的房間欄位名變 |
| Go matches 服務（`services/matches/local.go`） | 改：帶 `--team` | — |
| 大廳（`LobbyScreen.cpp`：`pvp.mode` 動作、「モード: …」） | 改 | 「ルール」切換隊伍規則（出貨只有「生存」）；地圖清單不再依模式 |
| 單人房間（`SoloScreen.cpp`） | 改 | 固定 `solo: true` 的隊伍規則、顯示「ルール: 生存」；地圖照全部（現在 `core_pvp` 的 `arenas` 空，所以單人本來就是全部地圖，這點不變） |
| 房間畫面（`GatewayScreen.cpp` 的 `ModeText`、`GameOf`） | 改 | `TeamText` |
| game-flow 宣告 3.3、3.4 | 改（修訂 9） | 單人＝生存、地圖不限；大廳選隊伍規則 |

---

## 6. 批次

**一條線、一個 PR**（這份宣告的 draft PR #422 接著放實作）。全程上段：資料格式（規則檔的結構、`MatchInfo`）、交換（`MatchInfoCodec`、Gateway 房間欄位）、推翻已核准的 #367／#375 決定。

```
v8-arch-gyo2-map-is-map（一個 PR，開向 gyo2）
├─ 第 0 步｜Opus/high  ｜下段｜核心 PvP 腳本可指定 arena；改前輸出先存（6.2 的兩組）
├─ 第 1 步｜Opus/high  ｜上段｜地圖物件脫鉤：SceneKind、PutScene／SceneDigest 不看模式、#367 玩法組機制刪除、interaction 規則表
├─ 第 2 步｜Opus/high  ｜上段｜規則分層：rules.json／plays／teams、組合與「一個種類一層」、刪 modes/、MatchInfo teamId、rulesDigest、Match --team
├─ 第 3 步｜Opus/high  ｜上段｜服務與畫面：Go 房間 team、matches --team、大廳「ルール」、單人房間固定 solo 隊伍、房間畫面
└─ 第 4 步｜Opus/medium｜下段｜A/B、相關突變、文件同步、dev_log；設計審查 Opus/high、純淨 Code Review Fable/high
```

| 步 | 內容 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 |
|---|---|---|---|---|---|
| 0 | `CorePvpScript` 能指定 arena 與那一局的規則（預設照舊）；用改前的 gyo2 存兩組：(a) `core_pvp`＠`pvp_corners_v1`、(b) `sandbox`＠`pvp_training_v1`。證據：主 checkout `build/evidence/gyo2-map-is-map/` | 下段（測試工具，不動行為與資料契約） | Opus／high | 併入第 4 步 | Opus／high（navigator：上段的輸入不用小模型） |
| 1 | 第 3 節全部；依賴舊行為的測試照 6.3 的新判定改（`DoorTests.cpp:167`、`InteractionTests.cpp:187-213` 的 `[pvp-interact-off]`，`SceneTests.cpp` 的 `[pvp-scene-digest]`，`ModeTests.cpp` 的 `needs` 與組的案） | **上段**：scene 的語意與 `sceneDigest`、推翻 #367／#375 | Opus／high | Opus／high | Opus／high |
| 2 | 第 2 節、第 5 節的資料與 `MatchInfo` 那幾列 | **上段**：資料格式、wire（`MatchInfoCodec`） | Opus／high | Opus／high | Opus／high |
| 3 | 第 5 節的 Go 與畫面那幾列 | **上段**：Gateway 房間欄位（外部協議的欄位名） | Opus／high（Go＋C++ 多檔） | Opus／high | Opus／high |
| 4 | A/B（6.2，macOS）；相關突變（D184）；文件（0.3 表的每一處加刪除線與指向本份、`scene-format`、game-flow 3.3／3.4 修訂 9、`docs/object_fps_pvp/assets.zh-Hant.md` 的目錄樹）；dev_log；設計審查（Opus／high，唯讀）；純淨 Code Review（Fable／high，只給 git 範圍） | 下段（執行與紀錄）；檢驗的是上段的成果，檢證者不用小模型 | Opus／medium | — | Opus／high |

- 模型都不超過主會話（Opus）；Fable 只在純淨 Code Review（navigator 規則，不另問）。
- 預計時間（推定）：第 0 步 1～2 h；第 1 步 5～7 h；第 2 步 6～9 h；第 3 步 4～6 h；第 4 步 4～5 h。合計約 20～29 h。超過 1.5 倍就停下回報。
- Linux 主機不用（S5 不重量：讀圖、建牆不改）。Windows 只跑 L1。L1 在 draft PR 上手動 dispatch。

### 6.1 停止條件

- **要用臨時方案才做得下去時停**（使用者「從底層開始處理」）：例如為了少改而保留 `modes/`、`sets` 或 `arenas` 當相容層、用「排序」或「預設值」讓單人走到某個規則、在舊結構上加一層轉換。碰到時停下回報，不自己選。
- 第 1 步做完，(a) 的 A/B 不是逐位元相同 → 停（沒有 scene 的地圖也被改到了）。
- 第 2 步做完，(b)→(b′) 出現 6.2 預期以外的差異 → 停。
- 動工時 #404 或 #421 已經先合進 gyo2：照它們的形狀把 `seat`、`result`、遠征的段接到本份的分層上；接不上（要另立一層或保留它們的模式欄）就停下補宣告。
- 要改 `engine/**` 才做得到 → 停（本份前提是 Engine 不改）。

### 6.2 核心 PvP 的證明（改判定的檢證）

| 組 | 改前 | 改後 | 判定 | 守的性質 |
|---|---|---|---|---|
| (a) | `core_pvp`＠`pvp_corners_v1` | 多人＋`survival`＠`pvp_corners_v1` | 權威 digest 逐位元相同 | 沒有 scene 的地圖上，規則的值沒動（共通＋多人＋生存＝改前的 `core_pvp`） |
| (b)→(b′) | `sandbox`＠`pvp_training_v1` | 多人＋`survival`＠`pvp_training_v1` | 權威 digest 逐位元相同 | 「生存進訓練圖」看到的地圖內容＝改前 sandbox 看到的；兩者的規則表是同幾個檔，伸手距離的值不變 |

- **緩的面**：`core_pvp`＠`pvp_training_v1` 的舊基準（沒有門、靶子、擺放點）不再成立，這是使用者推翻的行為本身。**緊的面**：(b)→(b′) 是新的逐位元判定；新測試「每一種規則組合進有 scene 的圖，scene 的物件都在」。**緩掉的性質由誰守**：「核心 PvP 的規則沒變」由 (a) 與 (b)→(b′) 一起守。
- `[pvp-set-off-*]`、`[pvp-set-on-*]` 與它們的突變隨機制刪除（3.4）：守的性質「關著的組不跑、不同步」不再存在（沒有組可關）；之後的規則表條件由各批自己測。
- 之後的批（I4、換槍、#404）用 (a)、(b′) 的腳本當回歸基準。

### 6.3 新的、改的測試（本機＋L1 三平台）

| 測試 | 判定 |
|---|---|
| world `[pvp-map-is-map]` | 單人＋生存、多人＋生存進 `pvp_training_v1`：門、靶子、擺放點的實體都在、狀態照 scene 初值；進 `pvp_corners_v1`：一個都沒有 |
| world `[pvp-scene-digest]`（改） | scene 任一物件改一個值 → `sceneDigest` 變；同一張圖、不同的隊伍規則 → 相同 |
| world `[pvp-rules-layers]` | 三層各讀；同一種類列在兩層 → 讀取失敗、說哪兩層；~~缺共通的種類 → 讀取失敗~~（實作後改，合併核准頁第 2 節第 8 項）一個組合（每個隊伍規則×多人端、`solo` 那個×單人端）的每一層都沒有那一端必填的種類 → 讀取失敗、說是哪個組合；`solo: true` 不是剛好一個 → 讀取失敗；多人的組合含 `seat`（#404 合併後）、單人不含 |
| world `[pvp-team-mismatch]`（原 `[pvp-mode-*]`） | Match 與 Client 隊伍規則不同 → `ContentMismatch{Team}`；同 id 不同內容 → `Rules` |
| world `[pvp-interact-off]`（改） | 沒有可交互物件的地圖上按 E：除 `PlayerInput` 外的決策資料都和沒按相同 |
| client `[pvp-solo-team]` | 單人房間顯示「ルール: 生存」、不能切換；地圖清單是全部已安裝的；「開始」帶出 `survival` |
| client `[pvp-lobby-team]` | 大廳的「ルール」切換 `teams.json` 的清單；地圖清單不隨它變 |
| Go `./services/...` | 房間的 `team` 欄、`unknown_team`；清單讀 `teams/teams.json`；matches 帶 `--team` |

相關突變（預定方向）：`PutScene` 又篩、`SceneDigest` 又篩、同種類兩層不報錯、`solo` 的檢查拿掉、單人用了清單第一個而不是 `solo: true` 的、`teamId` 沒比、多人組合漏 `plays/multi.json`。

---

## 7. 牽動清單：進行中的 PR／卡

查的時間：2026-12-03，`gh pr list --base gyo2`。

| PR／卡 | 碰到的地方 | 衝突？ | 誰先合、怎麼接 |
|---|---|---|---|
| **#404 存檔批**（draft，等 Linux K5） | `result` 加在模式 `rules`（C1）；`seat` 加在模式 `rules`；兩個模式檔；宣告的「sandbox 不寫回（D2）」；`match_main.cpp` | **結構衝突**：本份刪掉模式檔。(1) **`seat` 換位置**：從模式的 `rules` 移到端軸 `plays/multi.json`（值、必填、進 `rulesDigest`、程式無預設都不變，`-keep-seat-seconds-in-config` 照舊）。(2) **「寫不寫回」改由場地規則決定**（Q2 B，`-map-is-map-q1-q6`；改 #404 C1「放模式的規則表」的位置，C1 的理由「不綁地圖」不變）：`result` 是場地規則的種類，寫在 `stages/<id>.json`；`stages/` 由 #421 T 建立，在那之前 `result`（出貨值 `true`，和現在單人撤離寫回一致）暫放共通規則 `rules/rules.json`，T 把它移到 `stages/field.json`、`stages/training.json`（訓練不讀不寫，D13 B）。(3) D2「sandbox 不寫回」的對象不存在了（Q3 A 拿掉 sandbox），由 T 的「訓練不讀不寫」承接 | **本卡先合**。#404 合併時 merge gyo2：`seat` 表放進 `plays/multi.json`、`result` 表放進當時 `result` 所在的那一層（本卡之後、T 之前＝共通；T 之後＝場地規則）；宣告第 6.5、17.2 節照改。這是放的位置變，值與語意不變 |
| **#421 安全屋第一期**（draft；E1 完成，T 等 #404） | E1：遠征的段 `{arena, mode}`、`mode: room`、`Offers`、`ModeChoice::maps`→`expeditions`、`SoloScreen.cpp`、`LobbyScreen.cpp`、`match_main.cpp`；T：訓練的 `entry`；S1：安全屋模式、scene 組（`merchants`、`stash`、`deploy`） | **結構衝突**：(1) **E1 先合，比本卡早**（`v8-arch-gyo2-421-e1-before-422`，使用者「A，下一個」）：本卡實作時，把已經合進 gyo2 的 E1 遠征段欄位從 `{arena, mode}` 改成 `{arena, stage}`，`room` 值與 `Offers` 拿掉。要改的檔案與測試（E1 合併後照合進來的程式，第 2～3 步做完）：`world/Expeditions.hpp`／`.cpp`（段的 `mode`、`kRoomMode`、`ResolveExpedition` 的模式檢查刪除）、`world/PvpWorld.hpp`／`.cpp`（`Offers`、`Leg` 的模式刪除）、`assets/object_fps_pvp/expeditions/*.json` 六檔、`client/Screens.hpp`（`ModeChoice` → `TeamRulesChoice`＋`ExpeditionChoice`＋`RoomChoices`）、`SoloScreen.cpp`、`LobbyScreen.cpp`、`RoomScreen.cpp`、`GatewayScreen.cpp`、`ScreenBuilds.hpp`、`ClientWorld.cpp`、`match_main.cpp`；測試 `ExpeditionTests.cpp`（重寫）、`ClientTests.cpp` 的遠征與房間各案。**和本列不同**（`v8-arch-gyo2-map-is-map-segment-arena-only`，主會話判 A）：本卡的段收成 `{arena}`，不加 `stage`——`stages/` 的讀檔由 #421 T 建立，本卡期間 `stage` 沒有東西可解析；`stage` 由 T 加上。(2) **T**：訓練圖的「不存檔、無限重生」寫在 **`stages/training.json`**（Q2 B），不寫在模式；`entry`（收不收「身上」）、`result`（寫不寫回）、`death`（重生或結算）是場地規則的種類；其他五張圖的一段遠征用 `stages/field.json`（現在的行為）。T 建立 `stages/` 的讀檔與「一個種類只在一層」的檢查（照本份 2.3）。(3) **S1**：安全屋的「模式」改成場地規則 `stages/safehouse.json`（不受傷、不收「身上」）；S1 的 scene 組是 scene 的種類（`SceneKind`），不進任何規則檔。(4) Match 的 `--expedition` 與本份的 `--team` 並存 | E1 先合（使用者定）；本卡在 E1 之後、T 之前合；T 與 S1 在本卡之後照本份的分層做，#421 的宣告第 1 節與 T、S1 的範圍照改 |
| **#414 安全屋研究**（draft，第一期已核准） | `:227`（`result.after_extract`）、`:307-319`（`modes/safehouse.json` 的 `sets`、`entry`）、`:366`（撤離點「模式開組才放」）、`:404,411`（段的 `mode: room`） | **文字衝突**：照本份改寫（`after_extract`＝隊伍軸；安全屋＝場地規則；撤離點＝scene 的種類；段帶 `stage`） | 研究不再改版；#421 的宣告記下改寫 |
| **#413 背包 I4 統合**（draft，Q1～Q3 已定） | Q3：「sandbox 模式死亡留屍體、core_pvp 死亡照舊」（`death` 表）；例子「（sandbox 模式）A 撿到背包」 | **衝突**：Q3 的兩個對象（sandbox、core_pvp 模式）都不存在了；`death` 是共通規則或場地規則（2.2）。Q3 原意「這規則之後會改」，要照新分層重問：死亡留屍體是「每個地方都一樣」還是「看地方」 | 本卡先合；I4 開工前照新分層重問 Q3（交使用者） |
| **#411 商人**（draft，宣告） | H1：「scene 有 `merchants` 組…安全屋模式開它」 | **文字衝突**：`merchants` 是 scene 的種類，有就放 | 本卡先合；商人卡開工時照 3.2 |
| **#412 怪物研究**（draft） | 2.4「開關：模式沒列 `monsters` 就不生成」；刷新、波次在模式的 `sets.monsters` | **衝突**：`sets` 刪除；生成點是不是地圖的內容（Q5） | 怪物線開卡（M1）時照 Q5 |
| **#384 換槍**（2026-12-03 已合進 gyo2，`cdd3402e`） | `tests/object_fps_pvp/world/SwitchTests.cpp:31-38` 的 `ModeOf`、`kModes = {"core_pvp", "sandbox"}`，`:137-233` 的四個案對兩個模式各跑一次；`:343` 的 `SwitchMatch match(ModeOf("core_pvp"), content)`；core script 的 `--mode`、`--carry-ak` | **測試要改**（第 2 步）：`SwitchMatch` 是 Match 的 World（多人端），`kModes` 的兩個模式收成一種組合「多人＋生存」，`:343` 同；換槍本身不設組、不受影響。兩個模式原本的差別是 scene 開不開（core_pvp＠訓練圖沒有擺放點），第 1 步之後兩者在訓練圖上已相同（6.2 的 (b′)） | #384 先合（已合）；本卡第 2 步刪模式時照改 |
| **#415 I4-net**、**#397 素手** | 沒提模式、玩法組、scene（`grep` 確認） | 不衝突 | — |
| **#416 過場**、**#417～#420 描畫** | 不碰 | 不衝突 | — |

---

## 8. 要使用者決定的點

只列推翻已定、和別家不同、或原則套上去拿不準的。

| # | 問題（遊戲的例子） | 選項 | 推薦 |
|---|---|---|---|
| **Q1** | 兩軸的資料怎麼放、怎麼組合？例：多人＋生存這一局的移動速度、斷線保留秒數、友傷，各從哪個檔來？ | **(A) 三層各一份資料**（2.3）：共通 `rules/rules.json`、端軸 `plays/solo.json`／`plays/multi.json`、隊伍軸 `teams/*.json`；一個種類只在一層，組合＝聯集<br>(B) 兩軸各一份，共通規則放進每個隊伍規則檔（現在 `core_pvp`、`sandbox` 那樣各自列一遍 `movement` 等）<br>(C) 三種組合各一個檔（單人生存、多人生存、多人合作） | **(A)**。機制：使用者說「兩軸各自是一份規則」——(C) 又是一張攤平的清單；(B) 讓「移動」這種不屬於任何軸的規則看起來像隊伍規則，每加一個隊伍規則就複製一份。別家：lightyear 的端由啟動方式決定、規則是共用的 plugin（1.2）；Bevy 的狀態各自存在、組合另算。取捨：(A) 多三種小檔；「一個種類只在一層」不允許隊伍規則覆寫移動速度（#379 B 想像過「快節奏的模式」）——真的出現時，把 `movement` 從共通移到隊伍軸，每個隊伍規則各給一份，仍是一層 |
| **Q2** | 訓練圖的「不存檔、無限重生」由誰帶？例：小林單人（＝生存）進 `pvp_training_v1` 撿了 AK、撤離——存檔要不要多一把？同樣是「生存」，進正式地圖撤離就要寫回 | (A) **地圖帶**：arena 檔加 `rules`（例 `write_back: false`）。符合 `-inventory-settlement` 原話「存檔要不要放在地圖裡」的字面；Unreal 的 `AWorldSettings`、TF2 的地圖邏輯實體也是地圖帶（未確認）。但和 U3「地圖不決定規則」、#379 把 arena 拆成只放地形相反<br>**(B) 遠征的段帶「場地規則」**（第 4 節）：段＝`{arena, stage}`，`stages/training.json` 帶不存檔與重生；地圖還是地圖，同一張 `pvp_training_v1` 也可以被另一個遠征當正式地圖用。L4D 的 mission 檔（未確認）是同一類「策劃期的組合」<br>(C) scene 裡放一個「規則區」物件（像 Godot 的 `Area3D` 改重力，`scene/3d/physics/area_3d.cpp:39-45`）：地圖上的東西決定規則<br>(D) 主選單另開「訓練」入口：等於又一個模式，和「單人只有生存」衝突 | **(B)**。機制：「這一局結果留不留」換一個地方就不同、換軸不變，所以不屬於兩軸；U3 說組合「在策劃階段就應該決定」，遠征正是策劃期的資料（#414 已定：房間選的就是遠征）。(A)、(C) 讓地圖決定規則。取捨：(B) 改 #421 E1 已做完的段欄位（`mode` → `stage`），並把 #404 C1「寫不寫回放模式」的位置改成場地規則（C1 的理由「不綁地圖」不變，位置變）；安全屋的「模式」（#414）也變成場地規則。實作在 #421 T，不在本卡 |
| **Q3** | `sandbox` 模式留還是拿掉？ | **(A) 拿掉**：它開的四個組改由地圖帶（第 3 節），它的規則表和 `core_pvp` 是同幾個檔，`arenas` 只是卡片自定的綁定；Q2 (B) 時它想表達的「訓練」由 `stages/training.json` 表達<br>(B) 留著改成場地規則 `stages/training.json` 的前身（同一個檔改位置）<br>(C) 留成隊伍軸的一個值 | **(A)**。機制：使用者已指出它不屬於任何一軸（HANDOFF 第 (6) 點）；(C) 讓單人選得到它就違反「單人只有生存」，不給單人又是一個沒有軸的選項。(B) 和 (A) 結果相近，但會留下「訓練＝sandbox」的名字聯想；`training` 由 #421 T 新寫。取捨：拿掉後到 #421 T 之前，訓練圖沒有「不存檔」——這和現況相同（gyo2 現在還沒有 `result`，單人撤離照樣寫回），不是退步 |
| **Q4** | 隊伍規則要不要列「能玩哪些地圖」（現在模式的 `arenas`）？例：之後的「合作」要不要限定只能進有撤離點的圖？ | **(A) 拿掉**：每個隊伍規則都能配每張地圖；組合的限制由遠征（策劃期）表達<br>(B) 留著 | **(A)**。機制：U3「遊戲規則也不應該綁定地圖」——列地圖 id 就是綁；sandbox 那行 `"arenas": ["pvp_training_v1"]` 就是這條路造成的。取捨：#421 E1 的 `Offers` 跟著刪；Match 的 exit 2 檢查刪掉（「規則×地圖」沒有不合法的組合了） |
| **Q5** | 怪物的生成點算地圖的內容還是規則？例：之後撤離圖放了 6 個生成點，「生存」與「合作」進去都會有怪；那如果有一個「純 PvP」的隊伍規則呢？#412 寫「模式沒列 `monsters` 就不生成」 | **(A) 生成點是地圖的內容**：有就生；刷新、波次、上限是規則（場地規則或共通，不是開關），不設「上限 0＝不生」；要沒有怪物，就用沒有生成點的 scene（或遠征）<br>(B) 有沒有怪物算規則，可以整個關掉 | **(A)**。機制：「規則不讓地圖上的東西出現或消失」；(B) 等於把被推翻的 #367 第 185 行留給怪物。取捨：同一張撤離圖要做純 PvP 得另一份 scene（另一個 arena＝同一個 map＋另一個 scene，#375 的分層本來就允許）。怪物線開卡時照做 |
| **Q6** | `core_pvp` 要不要改名？例：大廳現在寫「核心 PvP」，規格的詞是「生存」 | **(A) 改成 `survival`、「生存」**（本份 2.3 的寫法）；「核心 PvP」只留作回歸基準腳本的名字<br>(B) 隊伍規則叫 `survival`，但顯示名留「核心 PvP」 | **(A)**。機制：拆軸之後它就是隊伍軸的「生存」；名字越晚改越貴。取捨：`core_pvp` 在文件裡出現很多次（歷史紀錄不改寫，只改現行的程式、資料與宣告） |

卡片自己判的（不是決策點，列出來讓你知道；要改就說）：

- 第 3.1 節的分類（門、靶子、擺放點＝地圖；交互、撿起＝玩家的功能；伸手距離＝共通規則，進新表 `interaction`）。
- 第 3.3 節 (S1)：System 不帶條件。
- 第 3.4 節：#367 玩法組機制整個刪除，Kernel 的帶值條件保留；之後的批用規則表的 Resource 當條件。
- scene 檔的欄位名 `set` 不改（3.2）。
- 擺放點的 `respawn`（多久補一件）留在 scene（I2 Q5 使用者已定）：「這個點會補貨」是地圖的設計。
- `MatchInfo` 的 `modeId` 改名 `teamId`、升 Codec（第 5 節）：意思變了就改名，不沿用舊欄位。
- 端軸不進 `MatchInfo`（Match 與 Client 都是多人）。
- 本卡排在 #404、#421 之前合（第 7 節）。

### 8.1 使用者的決定（2026-12-03）

主會話轉交，出處 HANDOFF `v8-arch-gyo2-map-is-map-q1-q6`（side chat 決定、轉主會話）。**這不是動工前核准**：核准要使用者在主會話說，核准前不實作。

| # | 決定 | 原話 | 比過的選項 |
|---|---|---|---|
| Q1 | **(A)** 三層規則（共通 `rules/rules.json`、端軸 `plays/*.json`、隊伍軸 `teams/*.json`）各一份檔，每種規則只放一層，組合＝聯集 | 「A，下一個」 | (B) 共通規則放進每個隊伍規則檔；(C) 每種組合一份完整檔 |
| Q2 | **(B)** 訓練圖的「不存檔、無限重生」由遠征段的場地規則帶（`stages/training.json`）；段欄位 `{arena, stage}`；實作在 #421 T；#404「寫不寫回由模式決定」改成由場地規則決定 | 先問「遠征段 是什麼意思？」，side chat 用「安全屋 → 正式地圖 → 回安全屋」的例子說明後：「好名字，選B，下一個」（「好名字」指「遠征段／場地規則」這組詞） | (A) 地圖帶；(C) scene 放規則區；(D) 主選單另開訓練入口 |
| Q3 | **(A)** 拿掉 `sandbox` | 「A，下一個」 | (B) 留成場地規則的前身；(C) 留成隊伍軸的一個值 |
| Q4 | **(A)** 規則不列能玩的地圖：`arenas`、`Plays` 拿掉 | 「A，下一個」 | (B) 留著 |
| Q5 | **(A)** 怪物生成點算地圖的內容；刷新、波次、上限是規則，不設開關 | 「A，下一個」 | (B) 規則可以整個關掉 |
| Q6 | **(A)** `core_pvp` 改名 `survival`／「生存」；「核心 PvP」只留作回歸基準腳本的名字 | 「A，下一個」 | (B) id 改、顯示名留「核心 PvP」 |

卡片自己判的項目（第 8 節末），使用者沒有推翻，照本文進行。

## 9. 沒查到、未確認的

- Unreal（`ENetMode`、`AGameModeBase`、`AWorldSettings`、Lyra）、TF2、L4D：本機沒有源碼，憑記憶。
- GYO Kernel 的 run condition 能不能收唯讀 Query（3.3 (S2) 才需要）：沒查。
- 沒有門的地圖每步多跑約 8 個空 Query 的 System：沒量；預期微秒級。
- 第 0 步的腳本要在 Match＋Client 與 Local 各跑：Local 的 (a)、(b) 也照 6.2 比，若 Local 的路徑有 6.2 以外的差異，照停止條件處理。

## 修訂紀錄

- 修訂 0（2026-12-03，`d8a654791`）：初版。
- 修訂 2（2026-12-03）：記下 Q1～Q6 的決定（8.1）；第 7 節 #404（`seat` 換到 `plays/multi.json`、「寫不寫回」由場地規則決定）與 #421（E1 先合、T 的 `stages/training.json`）兩列照改。
- 修訂 1（2026-12-03）：照使用者同日的更正改寫：單人只有生存、地圖不限；兩軸組合；訓練的「不存檔、無限重生」列成 Q2；「從底層修」寫進範圍與停止條件；`sets` 機制整個刪除；列出刪除與改格式的全部項目。撤回修訂 0 的單人模式按鈕、訓練模式、留 `sets` 給規則組、Q1～Q4。
