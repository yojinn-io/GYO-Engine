# 空手揮拳：事前宣告（`v8-arch-gyo2-unarmed-punch`）

任務卡 2026-11-30。這份是事前宣告，交使用者在主會話核准；核准前不寫實作程式。實作排在 I1（#390）合併之後，和其他批的先後見第 6 節決策點 F。作者 Opus 5.5／high。

修訂 1（2026-11-30）：照主會話轉來的使用者問題「第一人稱的動畫，能不能用第三人稱的來改？」，第 2.4 節加 `Model::Retarget` 的查證與兩套 rest pose 的比較，第 3 節加網路查證（UAL 能不能做第一人稱），第 4.7 節的決策點 E 改成主會話給的三個方向（E1 離線、E2 執行期、E3 真第一人稱）加 E4（E2 原型→E1 精修）、E5（不畫）。推薦不變（E1）。

修訂 2（2026-11-30）：**使用者動工前核准**（HANDOFF `v8-arch-gyo2-render-b2-b4-punch-approved`）。原話：引用主會話列的「等你核准的：換槍 #384、I1 #390、B2 #394、B4 #396、揮拳 #397」回「核准」（head `3787d44c`）。使用者沒有逐題選，視為照推薦：**A1、B1、C1、D1、E1、F1**；第 10 節「卡片自己判」的各項一起核准。照 F1，實作等換槍 #384 合併進 `gyo2` 後才開工（#384 排在 I1 之後），由主會話通知。第 4.7.1 節加第一人稱手臂片段的交付規格（E1，給使用者）。

**使用者原話**：「我要加一個功能，應該不算複雜，就是空手的情況下如果是用使用射擊鍵（鼠標左鍵）就是揮拳，動畫應該在UAL系列裡面有。」

**依據**：HANDOFF `v8-arch-gyo2-inventory-i1-a`～`-f`、`-inventory-i1-approved`、`-inventory-settlement`、`-authority-hash-not-fixed-needs`、`-weapon-switch-*`、`-weapon-model-draw-hide-emptyhand`；#390 分支（`claude/infallible-mayer-554ad2`，head `04816cb7`）的 `inventory-integration-declaration.zh-Hant.md`、`inventory-i1-declaration.zh-Hant.md`；#384 分支（`claude/gyo2-weapon-switch`，head `2132e237`）的 `weapon-switch-declaration.zh-Hant.md`；`origin/gyo2` `3eac99d5` 的程式。

---

## 0. 結論先講

### 0.1 用遊戲的例子

你在訓練圖剛進場，身上沒有槍（I1 之後，裝備欄沒有武器＝`ActiveItem{0}`，空手）。按滑鼠左鍵：

1. 第一人稱看到手臂打出一拳；第三人稱的對手看到你的上半身打出一記刺拳，下一拳換另一隻手。
2. 按下那一步，Match 從你的眼睛沿視線往前判 1.5 m：打到人就扣血（打頭照被打的人的部位倍率加倍），打到牆就停在牆上。
3. 0.5 秒內再按不會再打（冷卻）。
4. 撿起槍（I2）以後，左鍵就回到開槍；拳頭不佔裝備欄，也不是物品。

### 0.2 結論

- **前提：作者能處理**。全部是遊戲層的資料、component、System；Engine 不改（命中判定用現有的 `CastRay`，第一人稱若選 E2 用現有的 `Model::Retarget`）。
- **拳頭是角色的身體能力，不是物品**（推薦 A1）：數值放角色資料 `character.json` 的 `unarmed`（基礎值），經 I1 的「取最終值」函式 `FinalCharacterStats` 讀。空手的意思不變（`ActiveItem{0}`、身上沒有武器實體）。
- **`PlayerInput` 不改**：左鍵仍是 press `Fire`；它的意思由規則決定——拿著武器＝開槍，空手＝揮拳。和 lightyear 一樣，輸入只帶「按了攻擊」，伺服器看狀態決定做什麼。
- **照開槍的路**：Client 預測自己的揮拳時序，Match 判命中；命中判定與傷害和 `JudgeShots` 共用同一段（射線、hitbox 姿勢、牆、`Shootable`、`ShotRecord`、`HitRecord`）。新加一個 component `UnarmedTiming`（在玩家身上，固定登記、一律存在；公開複製、回滾）。
- **命中判定**：視線射線，長度＝`reach`（推薦 B1）；**時間點**：按下那一步就判（推薦 C1）。
- **第三人稱**：UAL1 的 `Punch_Jab`、`Punch_Cross` 輪流（推薦 D1），疊在上半身（照 `Shoot` 的做法）；Match 的 hitbox 姿勢也跟著動。
- **第一人稱**：手臂的骨架和 UAL 完全不同（共同骨名 0 個；rest pose 一邊 T-pose、一邊持握姿勢，第 2.4 節），照 `BindByName` 對骨套不上，一定要轉換一次。推薦 E1：使用者在 Blender 把 UAL 的拳 retarget 到手臂骨架、從相機角度調好，匯出成手臂片段（和 Nailer、AK 的第一人稱片段同一套骨架、同一個載入路徑）。執行期 retarget（E2）用 Engine 現有的 `Retarget`＋two-bone IK 做得到、Engine 不改，但 rest pose 校正與從眼睛看的位置都沒試過。
- **只拿 Nailer 的場次結果逐步相同**（沒有人空手、沒有人揮拳）；權威 digest 的組成會變（多了 `UnarmedTiming`）。

---

## 1. 前提表

| # | 前提 | 誰解決 | 依據／掛在它上面的決定 |
|---|---|---|---|
| P1 | 「空手」＝`ActiveItem{0}`、身上沒有武器實體 | 作者（I1 引入） | I1 宣告第 3.3 節表（`ActiveItem`：`slot`，0＝空手）、統合 S6；本份的「什麼時候揮拳」掛在它上面 |
| P2 | 攻擊的輸入是 press `Fire`；#384 起 `automatic` 的武器看 hold `Fire` | 作者 | `Components.hpp:127-132`（`PressKey::Fire`）；#384 第 4.2 節（I2，`-weapon-switch-i`）；本份不改 `PlayerInput`（第 4.2 節） |
| P3 | 數值是資料：基礎值＋修正值，讀的地方經「取最終值」函式 | 作者 | `-inventory-i1-f`（F 選 A）、統合 S10；拳頭的數值放哪（決策點 A）掛在它上面 |
| P4 | 數值跟擁有者走（部位倍率、生命上限跟角色走） | 作者 | `-inventory-i1-f`、`-inventory-i1-approved`（H1）；A1 的理由 |
| P5 | 權威 hash 不依賴固定的玩法需求 | 作者（遊戲的 hash 寫法）；Kernel 的 per-component `HashValue` 是 Engine 已有的機制 | `-authority-hash-not-fixed-needs`；`UnarmedTiming` 一律存在、用 per-component hash（第 4.5 節） |
| P6 | Match 判命中、Client 預測自己的時序；只回滾輸入改的值 | 作者（規則）；預測與回滾的機制是 Engine 的 net、rollback Module（不改） | `PvpWorld.cpp:1227-1229`（`UseWeapons` 兩端跑、`JudgeShots` 只在 Match）；`-inventory-u4` (a) |
| P7 | 射線查詢 `CastRay` 對 Ball、Capsule、Cuboid、BoxSet 都能用；**球掃掠打 Capsule 沒有實作**；球與 Capsule 的重疊（`FindContact`）有 | Engine（已有，不改） | `engine/modules/physics_3d/include/engine/physics_3d/Queries.hpp:11-18`；決策點 B 掛在它上面（B3 要改 Engine） |
| P8 | 片段搬到另一套骨架：`Model::Retarget` 吃作者給的骨對照（`JointBinding`），`BindByName` 只是其中一種做法 | Engine（已有，不改） | `engine/modules/model/include/engine/model/Retarget.hpp:11-14`、`:47-51`、`:96-102`；決策點 E 的 E2 掛在它上面 |
| P9 | 第三人稱的片段全部來自同一個片段庫（目前 UAL1） | 作者（`CharacterRig` 的規則） | `CharacterRig.cpp:166-174`（"the clips come from more than one model"）；決策點 D 的 D3 要改它 |
| P10 | 空手的第一人稱片段放 `characters/player/arms/animations/`，有需求才建；手臂一樣照骨名複製姿勢，Engine 不改 | 作者 | `-weapon-model-draw-hide-emptyhand` (4)；E1 照它 |
| P11 | 換槍 `select` 指到空格時不理；有武器的玩家不會變成空手 | 作者（#384） | #384 第 4.2 節規則 1、統合 2.2 節 #384 那一列；所以揮拳只發生在身上沒有任何武器時（第 7 節「不做」） |
| P12 | I1、I2、存檔批三批接著合，中間不插別批 | 使用者 | `-inventory-i1-b`（B1）；決策點 F 掛在它上面 |

---

## 2. 現況（`origin/gyo2` `3eac99d5`；I1 合併後會改的地方標「I1 後」）

### 2.1 開槍的路

- **輸入**：`PlayerInput`（`world/Components.hpp:149-166`）的 `presses`、`holds`；`PressKey::Fire`（`:127-132`）。Client 把左鍵按下變成 `step.fire`，寫進 press `Fire`（`client/ClientWorld.cpp:580` 讀滑鼠、`:632` `input.Press(PW::kPressFire, step.fire)`）。
- **時序（兩端）**：`UseWeapons`（`world/PvpWorld.cpp:444-468`）：活著、沒在換彈、press `Fire`、有彈、過了冷卻 → 扣彈、設 `nextShotTick`、`lastShotTick = now`、`++shots`。I1 後改讀 `ActiveItem` 那一件的 `Magazine`、`WeaponTiming`，`lastShotTick`、`shots` 留在 `PlayerCombat`（I1 宣告第 3.3 節末）。
- **判定（只在 Match）**：`JudgeShots`（`PvpWorld.cpp:472-544`）：`lastShotTick == now` 的玩家，`ViewRay` 沿視線（`:484`），牆（`:488` `P::CastRay(walls, ray, range)`）、地板、每個活著的對手在**這一步的姿勢**上的 hitbox capsule（`:499-516`，`ResolveActions`＋`ComposeBody`＋`PlaceHitShapes`），取最近的（`sim::ChooseShotOutcome`），寫 `ShotRecord`、扣血（`:532` `sim::ShotDamage`）、寫被打的人的 `HitRecord`、`Die`。
- **登記**：`PvpWorld.cpp:1227-1230`：`UseWeapons` 兩端（Client 預測），`AnimatePlayers`、`JudgeShots`、`RespawnPlayers` 只在 Match（`Fixed(..., networked)` 的最後一個參數是 `OnServer`，`:961-969`）。
- **數值**：現在是 `sim::CombatRules`（`sim/CombatRules.hpp:20-35`）的程式預設；I1 後武器 6 欄進 `weapon.json`、部位倍率與生命上限進角色資料的 `health`、經 `FinalWeaponRules`／`FinalCharacterStats` 讀（I1 宣告第 2.1、2.5 節）。

### 2.2 第三人稱的動畫與 hitbox

- `sim::AnimationInput`（`sim/PlayerAnimation.hpp:64-78`）有 `shotSeconds`、`reloadStart/End`、`hitSeconds`；`UpperClip { Aim, Shoot, Reload, Hit, HitHead }`（`:100`）。
- `ResolveActions`（`src/sim/PlayerAnimation.cpp:139-182`）：受擊優先、換彈次之、開槍再次之，每個動作的時間跨度映到整段片段（`upperProgress`）。
- `ComposeBody`（`src/character/CharacterRig.cpp:248` 起）：上半身＝瞄準姿勢＋動作片段相對第 0 幀的差（`:286-318`），只套在 `upperMask` 的骨頭上，下半身照走路。
- 片段的角色清單寫死在 `kClipNames`（`CharacterRig.cpp:29-31`，16 個），由 `characters/player/animations.animset.json` 指到 UAL1（全部 `object_fps_pvp.model.animation.ual1_mannequin`）。片段庫只能一個（`:166-174`），載入時 `BindByName`＋`Model::Retarget` 搬到 `Player_V20`（`:176-190`）。
- Match 每一步用同一套算 hitbox 的姿勢（`AnimatePlayers`、`JudgeShots` 的 `AnimationInputOf`，`PvpWorld.cpp:1380-1405`）：**第三人稱的上半身動作會改變 hitbox**。
- `CharacterDigest`（`world/ContentHash.cpp:162-176`）收所有片段的每一個 key 與 `AnimationRules`：兩端片段不同時 `MatchInfo::characterDigest` 擋下。

### 2.3 第一人稱

- 第一人稱定義 `weapons/nailer_v2/viewmodel/nailer_v2_viewmodel.json`：槍的模型、手臂模型 `object_fps_pvp.model.player.arms`、片段集（`Idle`、`Shoot`、`Reload`、`Draw`、`Hide`）、`anchor_node: main_j`、擺放。
- 片段接到模型：`BindViewmodelNodes`（`ClientWorld.cpp:2535-2570`）——`BindByName`，並要求每個對上的骨頭在兩邊的父骨頭也對上、rest scale 相同；**直接複製局部值，不經 `Retarget`**。
- 片段的選法：`ViewmodelClipAt`（`ClientWorld.cpp:920-933`）：換彈 → 開槍 → 新命的 `Draw` → `Idle`。
- 現在只有一把：`kViewmodelWeapon`（`ClientWorld.cpp:2416`）；I1 後照 `weapon.json` 的 `viewmodel` 讀，空手時不畫（I1 宣告第 3.6 節）。

### 2.4 骨架查證（本卡用 FBX 讀檔腳本列出節點樹）

證據：主 checkout `build/evidence/gyo2-unarmed-punch/`（`bones_*.txt`、`durations.txt`、`compare.txt`，腳本 `fbxbones.py`、`fbxdur.py`；只讀 FBX 二進位的節點與連結）。

| 檔 | 根 | 骨頭 | 對照 |
|---|---|---|---|
| `characters/player/arms/models/Arms.fbx` | `Armature` → `Mark23_Root` | 53 個：`Spine2_1` → `LeftShoulder1` → `LeftArm1` → `LeftForeArm1` → `LeftHand1` → 手指 `LeftHandIndex1_1`…（右手同），另有槍骨 `main_j`、`Mag_j`、`side_j` | 和 `Nailer_FPS_Idle.fbx`、AK 的 `Patchwood_AK_Idle.fbx`（art-source version03）**骨頭清單完全相同** |
| `animations/ual_mannequin/UAL1_Standard.fbx` | `Armature` → `root` | 65 個（Unreal mannequin 式）：`pelvis` → `spine_01`～`spine_03` → `clavicle_l` → `upperarm_l` → `lowerarm_l` → `hand_l` → `index_01_l`…；腿 `thigh_l`… | 和 `Player_V20.fbx` 同名（所以 `BindByName` 對得上） |
| UAL2 `UAL2_Standard.fbx`（使用者的原始檔 `Unity/`；#395 未合併） | 同上 | 65 個 | 和 UAL1 **骨頭清單完全相同** |

- **UAL 與手臂共同的骨名：0 個**（`compare.txt`）。所以照 `BindByName` 對骨，UAL 的片段一根骨頭都對不上手臂；`BindViewmodelNodes` 也要求父子關係一致（UAL 的 `clavicle_l` 在 `spine_03` 下、手臂的 `LeftShoulder1` 在 `Spine2_1` 下，中間沒有 `pelvis`、`spine_01`、`spine_02`）。
- 手臂骨架的來源仍未確認（`SOURCES.zh-Hant.md:14`）；使用者 `~/Documents/3DModel/` 的兩個 FPS 槍包的檔案清單裡沒有 `Mark23` 或揮拳片段（只看了 zip 的檔名，沒解壓）。但 AK 的第一人稱片段就是在這套骨架上做的，所以在 Blender 用這套骨架做新片段是走得通的路（E1）。
- **`Model::Retarget` 能不能吃骨名對照表**：能。它收的是 `JointBinding{source, target}` 的清單（`Retarget.hpp:47-51`），是兩邊節點的**索引**，不看名字；`BindByName` 只是產生這份清單的一種做法（`Retarget.hpp:11-14`）。實作只檢查每個索引在範圍內、每個節點最多綁一次、綁到的節點上面的 rest scale 是均勻的正數（`Retarget.cpp:123-154`）。每個節點的父座標各自從自己那一邊的參考姿勢算（`Retarget.cpp:138-141`、`:165-168`），所以兩邊的骨頭層數不同也可以（UAL 的 `clavicle_l` 上面有 `pelvis`～`spine_03`，手臂的 `LeftShoulder1` 上面只有 `Spine2_1`）。參考姿勢可以由作者給（`sourceReference`、`targetReference`，`Retarget.hpp:96-102`；不給就用 rest）。**沒有實際跑過 UAL → 手臂的 retarget**，畫面好不好看不知道。
- **兩套 rest pose 差多少**（`fbxrest.py`：用 FBX 的 `Lcl Translation`／`Lcl Rotation`／`Lcl Scaling` 加 `PreRotation`、`PostRotation`、Euler XYZ 算出模型空間的關節位置；方向用兩肩連線當「右」、胸椎到兩肩中點當「上」建一個身體座標，兩邊的軸向慣例不同也能比。Engine 讀 FBX 時另外轉成左手 Y 朝上、1 m（`engine/modules/model/src/adapters/ufbx/UfbxImport.cpp:65-68`），兩邊都轉，不影響這裡比的角度。檔裡沒有非零的 pivot 或其他旋轉順序）：

  | | UAL1（`upperarm`→`lowerarm`→`hand`） | 手臂 `Arms.fbx`（`LeftArm1`→`LeftForeArm1`→`LeftHand1`） |
  |---|---|---|
  | 姿勢 | **T-pose**：上臂水平朝外（右手 (1.00, 0.01, −0.02)） | **持握姿勢**：右上臂朝前上 (0.05, 0.58, 0.81)，左上臂朝前上、往中間 (0.41, 0.33, 0.85) |
  | 手肘的角度 | 178°（幾乎打直） | 右 122°、左 129° |
  | 上臂、前臂長／肩寬 | 0.72、0.71 | 0.75、0.78～0.80 |
  | 兩邊上臂方向差 | — | 右 約 87°、左 約 114° |

  意思：照 rest 當參考姿勢做 retarget，UAL 的「從 T-pose 到出拳」的旋轉差會疊到手臂的「持握姿勢」上，拳會打到別的方向。所以 E2 一定要另給參考姿勢（例：UAL 一段出拳前的待機幀對手臂 `Idle` 的第 0 幀），再用 IK 把拳頭拉到相機前方。比例也不同（肩寬的單位不同：UAL 0.384、手臂 0.334，檔案單位），位移要用 `translationScale` 或不帶位移。
- 片段長度（`durations.txt`）：UAL1 `Punch_Jab` 0.867 s、`Punch_Cross` 1.000 s、`Pistol_Shoot` 0.633 s；UAL2 `Melee_Hook` 0.467 s、`Melee_Hook_Rec` 0.600 s。UAL1 另有 `A_TPose`（E2 可當參考姿勢）、`Idle_Loop`（不拿槍的待機）。

---

## 3. 別家對照

| 參考 | 看到的做法 | 讀了原始碼？ | 這份怎麼用 |
|---|---|---|---|
| lightyear `demos/projectiles/src/hit_detection/server_current.rs:32-60`、`server_rewound.rs:133-170` | 即時命中（hitscan）在伺服器用射線判；回溯版用 lag compensation 的 `cast_ray_predicate_with_sample` | 讀了 | 揮拳的判定走同一種「伺服器射線」，只是短 |
| lightyear `crates/integration/avian/src/lag_compensation/query.rs:99-190` | lag compensation 只提供射線（`cast_ray`、`cast_ray_predicate`），沒有形狀掃掠 | 讀了 | 成熟的網路方案也把「打到誰」收斂成射線；B1 的依據之一 |
| avian `src/spatial_query/system_param.rs:478` `cast_shape` | 物理引擎本身有形狀掃掠 | 讀了（只看介面） | GYO 的 physics_3d 沒有做 Ball→Capsule 的掃掠（P7），B3 要改 Engine |
| lightyear `demos/projectiles/src/protocol.rs:113-133`（#384 第 1 節引） | 影響遊戲的動作放在預測的輸入裡 | #384 卡讀了 | 輸入只帶「按了攻擊」，不另加「揮拳」位元（第 4.2 節） |
| Source SDK 2013 的鈍器（`CBaseHLBludgeonWeapon::Swing`，HL2 的撬棍） | 按下就先射一條短線（約 75 單位），沒打到再用一個方塊做 hull trace 補；動畫在判定之後播 | **未讀原始碼（憑記憶）**，本機沒有 | B2（射線＋體積補）與 C1（按下就判）的參考 |
| CS 系列的刀 | 刀是固定在身上的一格；按下就判、很短的距離 | **未讀原始碼（憑記憶）** | C1 的參考 |
| GTA 系列的 `WEAPON_UNARMED` | 空手被當成一種「武器」放在武器表裡、一直在身上 | **未讀原始碼（憑記憶）** | A2 的參考 |
| Tarkov 的近戰欄 | 近戰武器是一件物品、佔專用的一格（刀鞘欄）；我記得的是沒有徒手揮拳 | **未讀原始碼、憑記憶**（閉源） | 近戰武器將來若做成物品，就照 S2 的物品＋專用格；和空手揮拳是兩件事（第 4.1 節） |
| Unreal Lyra 的近戰（`GA_Melee`）與 Unreal GAS 的 base＋modifier | 近戰是一個 ability，用膠囊掃掠；數值 base＋modifier | **未讀原始碼**（本機沒有 Unreal 原始碼，`reference-engines-local`） | 不當依據；只列為「有另一種做法」 |
| Bevy 生態（bevy、lightyear、bevy_replicon、avian） | 本機 `git grep -i "melee\|punch"` 沒有近戰的範例 | 查了，0 件 | — |
| Unity Netcode 7.2.0 | 同上，0 件；伺服器回溯的文件只講射線 | 查了 | — |

**第一人稱的片段**：CoD、Tarkov 這類 FPS 的第一人稱手臂片段是另外做的，不從第三人稱搬（**憑記憶，未讀原始碼**）。本 repo 的 Nailer、AK 也是：第一人稱片段在手臂骨架上，第三人稱片段在 UAL 上，兩套分開（第 2.3、2.4 節）。

**UAL 能不能拿來做第一人稱（網路查證；使用者要求查，主會話給網址，本卡派 web-fetch 子 agent 打開原文確認，Opus／medium，2026-11-30）**：

| 來源 | 原文確認的結果 | 和決策點 E 的關係 |
|---|---|---|
| Quaternius UAL1、UAL2 官方頁（`quaternius.com/packs/universalanimationlibrary.html`、`…library2.html`） | **部分確認**：兩頁都寫用通用人形骨架做、可用於 Unreal、Godot、Unity。頁面沒有寫「第三人稱」「全身」，也沒有提第一人稱或只有手臂的內容（沒寫，不等於「沒有」） | 官方沒有第一人稱的片段可以直接用 |
| Godot 商店 UAL 頁（`store.godotengine.org/asset/quaternius/universal-animation-library/`） | 一則「不推薦」評論（2026-08-08）確認寫了：UpperChest 的骨頭彎太多，套到別的角色上很難看。主會話摘要裡的「Rigify 上臂轉錯、改手動 X 軸或用 Rigodotify」**在這頁的 12 則評論裡找不到**（出處未確認）。商店說明寫「Compatible with other common rigs (Mixamo for example)」 | 執行期 retarget（E2）若把胸椎也對上，會帶進 UpperChest 的彎曲；只對手臂可避開 |
| 作者 Patreon `posts/universal-120-124709737` | **頁面打不開（403），未讀原文** | — |
| Codeberg `jamesonBradfield/Quaternius_IK_Rigged_with_animations` | 確認：Godot 4.6＋的 CC0 外掛，Quaternius 角色的手腳加 two-bone IK（`TwoBoneIK3D`），附已 retarget 好的 UAL1 片段；README 自稱「a foundation, not a finished system」 | 社群把 UAL 套到別的骨架時配 two-bone IK，和 E2 的做法相同方向 |
| Cascadeur `help/first_person_camera` | 確認：相機拖到頭的關節上、跟著頭動；頭的網格擋視線時藏起來 | 真第一人稱（E3）的做法 |
| Opsive `?p=985` | **部分**：只讀到模型做的摘要，提到跟著頭、沒有頭骨時取頭的位移平均；沒有讀到「相機綁頭骨、藏頭」的原文 | 同上，不當依據 |
| Unreal `first-person-rendering`（頁面標題是 5.9 文件） | 確認：第一人稱的物件用自己的 FOV 與縮放畫；進階設定另放一個世界可見的全身網格給影子與反射，第一人稱網格本身是手臂（可加腿）。**頁面沒有寫「beta」，也沒有 UE-250355**（主會話摘要裡這兩點未確認） | 這是渲染線的功能，不放在本批（第 7 節） |

---

## 4. 設計

### 4.1 拳頭的數值放在哪（決策點 A）

**推薦 A1：角色資料的 `unarmed`**（`characters/player/character.json`，I1 後是 version 3 → 本批 version 4）：

```json
"unarmed": {
  "damage": 15,
  "maximum_damage": 30,
  "reach": 1.5,
  "cooldown_seconds": 0.5
}
```

- 讀成 `sim::UnarmedRules{ std::uint32_t damage; std::uint32_t maximumDamage; float reach; double cooldownSeconds; }`（傷害寫點數、讀成 milli-points，規則照 I1 的 `weapon.json` 傷害欄）。四欄都必填，程式不留預設（A1 of W1 的規則）。讀檔錯誤：少欄、型別不對、傷害不是 0 以上的整數 milli-points、`reach`／`cooldown_seconds` 不是有限正數。
- `sim::CharacterStats`（I1 第 2.5 節）多一欄 `UnarmedRules unarmed`；`FinalCharacterStats(world, character)` 一起回傳。修正值批之後加「拳套加傷害」時只改函式裡面（S10 的形狀不變）。
- 進 `CharacterDigest`（和 `health` 同一處）。
- 初值是我定的（第 9.4 節），使用者實際打過再改，照 `-weapon-switch-j` 的做法。
- 部位倍率照被打的人的 `health.part_permille`（和開槍一樣，`-inventory-i1-f`）。

| 選項 | 放哪 | 好處 | 代價 |
|---|---|---|---|
| **A1（推薦）** | 角色資料 `unarmed`，經 `FinalCharacterStats` | 拳頭是身體的能力，跟擁有者走（P4）；怪物可以有自己的「徒手」數值；空手的意思不變（沒有物品、`ActiveItem{0}`）；S10 的函式形狀不變 | 拳頭和槍的數值在兩個地方（角色、武器）；判定與傷害共用一段程式靠 4.3 節的抽法 |
| A2 | 武器圖鑑裡一把隱含武器 `weapons/fists/weapon.json`，角色資料寫 `unarmed_weapon` 指向它 | 和 GTA 的 `WEAPON_UNARMED` 一樣，所有攻擊都是「武器」 | `weapon.json` 的 `magazine_capacity`、`reload_seconds`、`caliber` 是必填（I1 第 2.3 節），拳頭沒有，要改成選填＝改 S1 的形狀（先改統合宣告）；`FinalWeaponRules(武器那一件, 持有者)` 的參數是實體，拳頭沒有實體，要多一個不帶實體的版本，或讓拳頭變成一直在身上的物品——後者讓「空手＝沒有武器實體」不成立（I1 的 `ActiveItem{0}`、`:265` 的新句子都要改） |
| A3 | 模式規則表新種類 `unarmed`（`rules/unarmed_rules.json`） | 一個模式一套，改起來集中 | 和 P4「數值跟擁有者走」相反（同 `-inventory-i1-f` 推翻部位倍率放模式表的理由）；怪物、不同角色不能不同 |

**近戰武器（刀）將來怎麼放**：刀是物品（S2）、放專用格（S5），數值在它的 `weapon.json`；那時要不要讓 `weapon.json` 有「近戰」這一種，是那一批的事（RC-1）。本批不預先做。

### 4.2 什麼時候算揮拳、`PlayerInput` 要不要改

- **不改 `PlayerInput`，不升 codec 版本**。左鍵照舊是 press `Fire`；#384 加的 hold `Fire` 也照舊。
- 規則（`UseWeapons` 裡同一個分支點）：玩家活著、可以操作（`Playable`）、press `Fire`：
  - 拿著武器（`ActiveItem` 指到一件武器）→ 開槍（照 I1、#384）。
  - 空手（`ActiveItem{0}`）→ 揮拳：`now >= UnarmedTiming.nextTick` 時，`nextTick = now + TicksFor(cooldown)`、`lastTick = now`、`++count`。
  - 只看 press，不看 hold：按住不會連打（和 Nailer 一樣，一按一拳）。這是我自己判的，不交決定；要連打時在 `unarmed` 加 `automatic`，照 #384 的 I2。
- **#384 之後的收槍、拔槍期間**：#384 的規則 2、4 是「不能開槍、不能換彈」；從空手拔槍（撿起後換到那一格）的拔槍期間也不能揮拳。`ActiveItem.slot` 在收完那一步才變成目標（#384 規則 3），所以「空手」以 `ActiveItem.slot == 0` 且不在換槍中為準。這條寫進實作的規則，排在 #384 之後時照 #384 合併後的欄位名寫（決策點 F）。
- 理由：輸入只說玩家按了什麼，意思由狀態決定（lightyear 的 `Shoot` 也是）；多一個「揮拳」位元會讓 Client 自己判斷「現在是不是空手」，兩端判斷不同時就是一個新的分歧點。

### 4.3 命中判定（決策點 B）

**推薦 B1：視線射線，長度＝`reach`，和開槍同一段程式。**

- 把 `JudgeShots` 裡「射線 → 牆、地板、`Shootable`、對手 hitbox → `ChooseShotOutcome` → 寫 `ShotRecord`、扣血、寫 `HitRecord`、`Die`」抽成一個函式（暫名 `JudgeAttack(shooter, ray, range, damage)`），開槍與揮拳各給自己的射程與傷害。`JudgeShots` 每一步對 `lastShotTick == now` 的玩家（武器的值）與 `UnarmedTiming.lastTick == now` 的玩家（拳頭的值）各叫一次。順序照現在：實體編號由小到大（`PvpWorld.cpp:481` 的註解）；同一個玩家同一步不會同時開槍又揮拳（4.2 節的分支）。
- 傷害：`sim::ShotDamage` 照 I1 改成吃「傷害、最大傷害」與被打的人的 `CharacterStats`（I1 第 2.4 節）；揮拳給 `unarmed.damage`、`unarmed.maximumDamage`。
- `ShotRecord` 照舊寫（打中的人、部位、距離）：Client 的命中標記（`ClientWorld.cpp:348-349`、`:502` 起，看自己的 `ShotRecord`）不用改就會亮。`ShotRecord` 的意思從「最後一槍」變成「最後一次攻擊」：只改註解，不改名（改名是另一件事，設計審查看）。
- 牆擋：射線先碰到牆就停在牆上，隔牆打不到。

| 選項 | 做法 | Engine | 代價 |
|---|---|---|---|
| **B1（推薦）** | 視線射線，長度 `reach` | 不改（`CastRay`） | 要對準：1.5 m 內、hitbox capsule 的粗細就是容錯 |
| B2 | 先射線；沒打到人時，在 `眼睛 + 視線 × reach` 放一顆半徑 `radius` 的球，用 `FindContact`（Ball→Capsule，已支援）找重疊的對手，再用一條射線確認中間沒有牆 | 不改 | `unarmed` 多一欄 `radius`；多一段要測的程式（重疊時多人取誰、牆的確認）；Source 的鈍器是這種（憑記憶） |
| B3 | 球沿視線掃掠 | **要改 physics_3d**：Ball→Capsule 的 `CastShape` 沒有實作（`Queries.hpp:14-18`） | 改 Engine 不在本批，要另開批；不推薦 |

### 4.4 打擊的時間點（決策點 C）

**推薦 C1：按下那一步就判**（和開槍同一步：`UseWeapons` 設 `lastTick`，同一步 post-update 的 `JudgeShots` 判）。

| 選項 | 做法 | 代價 |
|---|---|---|
| **C1（推薦）** | 按下那一步判 | 畫面上拳頭還沒伸出去就扣血；第三人稱的片段用 `punch_seconds` 壓短（第 4.6 節）讓差距小。沒有「出拳中」的狀態，死亡、換槍、回滾都不用多處理。CS 的刀、Source 的撬棍是這種（憑記憶） |
| C2 | `unarmed` 多一欄 `impact_seconds`；按下後 `impactTick = now + TicksFor(impact)`，到那一步才判 | 多一個「出拳中」狀態：中途死亡要作廢、#384 的換槍要作廢、回滾要還原；命中看的是 `impactTick` 那一步的姿勢與位置。打擊感比較對 |

### 4.5 權威、複製、回滾（照開槍的路）

新 component（`world/Components.hpp`）：

```cpp
// A player's punches (unarmed-punch declaration 4.5): the tick the next may come (0: any time), the tick of the
// last (0: none yet) and how many so far (the side of the next: even left, odd right).
struct UnarmedTiming final {
    std::uint64_t nextTick = 0;
    std::uint64_t lastTick = 0;
    std::uint32_t count = 0;
    friend bool operator==(const UnarmedTiming&, const UnarmedTiming&) = default;
};
```

| 項目 | 做法 | 依據 |
|---|---|---|
| 在哪 | 玩家身上，固定登記、一律存在（生成時給、和 `ActiveItem` 同一處） | 不設開關（`-weapon-switch-review-2b` 同理）；有槍的玩家也有，只是用不到 |
| 權威（Mark） | 是；`HashValue` 寫三欄 | per-component，數量不寫死（P5） |
| 複製 | 公開（對手要看 `lastTick`、`count` 播第三人稱片段；和 `PlayerCombat.lastShotTick` 一樣公開） | `PvpWorld.cpp:1212` 一帶的 `net.Replicate` |
| 回滾 | 是（每一步輸入改的值，同 `WeaponTiming`） | `-inventory-u4` (a) |
| 重生 | `nextTick = 0`；`lastTick`、`count` 不歸零（片段只看「這一命之後」，`ResolveActions` 的 `within` 已比 `lifeSeconds`） | 和 `lastShotTick` 一樣 |
| Codec | 遊戲寫（兩個 `uint64`、一個 `uint32`） | 照 `ShotCodec`（`PvpWorld.cpp:174-188`） |

- **為什麼不放進 `PlayerCombat`**：I1 把武器的時序從 `PlayerCombat` 搬到武器實體（`WeaponTiming`），`PlayerCombat` 只留生命與統計；拳頭的時序是另一個攻擊來源的時序，放在它的擁有者（玩家）身上的自己的 component，`PlayerCombat` 的 codec 不用再改。
- **Client 的預測**：`UseWeapons` 兩端跑，所以自己的揮拳在 Client 先播；Match 的判定結果經 `ShotRecord`、`HitRecord` 回來（和開槍一樣）。

### 4.6 第三人稱的片段（決策點 D）

**推薦 D1：UAL1 `Punch_Jab`、`Punch_Cross` 輪流**（`count` 是偶數那一拳用 Jab、奇數用 Cross）。

- `kClipNames`（`CharacterRig.cpp:29-31`）加 `punch_left`、`punch_right`；`animations.animset.json` 加兩列，指到 UAL1 的 `Armature|Punch_Jab`、`Armature|Punch_Cross`（同一個片段庫，P9 不變）。實作時先在 Blender 或第一幀看 Jab 出的是哪一隻手，名字照實際的手。
- `sim::AnimationInput` 加 `punchSeconds`（`optional<double>`）與 `punchRight`（`bool`）；`AnimationInputOf`（`PvpWorld.cpp:1380`）從 `UnarmedTiming` 填。
- `UpperClip` 加 `PunchLeft`、`PunchRight`；`ResolveActions` 的優先順序：受擊 > 換彈 > 開槍 > 揮拳（揮拳和開槍不會同時有）。跨度＝`presentation.json` 新欄 `punch_seconds`（version 1 → 2；初值 0.5，等於冷卻），整段片段映到這個跨度（照 `shot_seconds` 的做法：`Pistol_Shoot` 0.633 s 映到 1/6 s）。
- 只疊在上半身（`upperMask`），下半身照走路。片段裡的下半身動作不會用到。
- **Match 的 hitbox 跟著動**：hitbox 掛在 `pelvis`、`spine_01`、`spine_03`、`Head` 與腿上，手臂沒有（`characters/player/hitbox.json`）；上半身的片段從 `spine_01`（`presentation.json` 的 `upper_body_root`）往上套，所以出拳時的轉身會讓軀幹與頭的 hitbox 跟著動（和開槍、換彈的片段一樣），手臂伸出去不會多出可以被打的地方。`CharacterDigest` 收片段與 `AnimationRules`，兩端不同時擋下。
- **空手時的上半身姿勢**：現在一律是拿手槍的瞄準姿勢（`Pistol_Aim_*`），空手也一樣，只是手上沒有槍。改成空手的待機姿勢是另一件事（第 7 節「不做」、RC-3）。

| 選項 | 片段 | 代價 |
|---|---|---|
| **D1（推薦）** | UAL1 `Punch_Jab`（0.867 s）＋`Punch_Cross`（1.000 s）輪流 | `count` 要複製（已是公開的）；兩段片段進 `CharacterDigest` |
| D2 | 只用 `Punch_Jab` | 最簡單；連打時每一拳都同一隻手 |
| D3 | UAL2 `Melee_Hook`（0.467 s，另有收招 `Melee_Hook_Rec` 0.600 s） | 要等 #395 合併；`CharacterRig` 要改成可以從多個片段庫取片段（`:166-174` 的「一個庫」規則），兩個庫各自 `BindByName`＋`Retarget`。骨頭清單相同（第 2.4 節），技術上可行 |

### 4.7 第一人稱的動畫（決策點 E）

UAL 的片段照骨名套不上手臂（第 2.4 節：共同骨名 0 個），一定要經過一次轉換。使用者問「第一人稱的動畫，能不能用第三人稱的來改？」，主會話給了三個方向（A 離線、B 執行期、C 真第一人稱），這裡寫成 E1～E4；E5 是不做。

**不管選哪一個，Client 這一側都要的**（E3 除外）：

- 空手的手臂片段放 `characters/player/arms/animations/`（P10）：例 `Arms_FPS_Unarmed_Idle.fbx`、`Arms_FPS_Punch_L.fbx`、`Arms_FPS_Punch_R.fbx`；`Armature` 縮放 1（素材標準第 3.1 節第 7 條）。E2 時不放檔，片段在載入時從 UAL 算出來。
- 一份空手的第一人稱定義 `characters/player/arms/unarmed_viewmodel.json`：只有手臂模型（沒有槍）、片段集、擺放。I1 後 Client 畫 `ActiveItem` 那一件的 `viewmodel`；空手時改畫這一份（I1 的「空手什麼都不畫」改成「畫空手的手臂」）。
- `LoadViewmodel`（`ClientWorld.cpp:2649` 一帶）要能讀「沒有槍的定義」：`model_asset_id` 改選填，或只列手臂。`anchor_node` 用手臂裡的骨頭（`Arms.fbx` 有 `main_j`，或 `RightHand1`），擺放初值照片段第 0 幀算，使用者看畫面調（照 `-weapon-switch-placement`）。
- `ViewmodelClipAt` 加揮拳：`punchSeconds` 這一命內、還沒播完 → `Punch`（左右照 `punchRight`）；其他 → 空手 `Idle`。

| 選項 | 做法 | Engine | 代價 |
|---|---|---|---|
| **E1（推薦；主會話的 A，主會話也傾向這個）** | 使用者在 Blender 把 UAL 的 `Punch_Jab`／`Punch_Cross`（或 `Melee_Hook`）retarget 到 `Arms` 的骨架，只留手臂，從相機的角度調姿勢，再匯出成手臂片段；也可以直接在手臂骨架上做。待機一樣做一段 | 不改；載入走 `BindViewmodelNodes`，和 Nailer、AK 同一條路 | 要使用者動手。社群把 UAL 套到別的骨架時碰過手臂轉錯（摘要說要改上臂的軸向，原文未確認，第 3 節），在 Blender 裡看得到、當場調。實作可以先做判定與第三人稱，第一人稱等素材（第 9.1 節第 3 步） |
| E2（主會話的 B） | 執行期 retarget：一張骨名對照表（資料檔：`clavicle_l`→`LeftShoulder1`、`upperarm_l`→`LeftArm1`、`lowerarm_l`→`LeftForeArm1`、`hand_l`→`LeftHand1`、手指 `index_01_l`～`index_04_leaf_l`→`LeftHandIndex1_1`～`LeftHandIndex4_1` 等，右手同；胸椎 `spine_03`→`Spine2_1` 要不要對，試了再定，對上會帶進 UpperChest 的彎曲）→ `Model::Retarget`（E2 的第一層）；拳頭的位置用 `Model::SolveTwoBoneIK` 拉到相機前方（第二層，必要時） | 不改：`Retarget` 吃任意的 `JointBinding`、可以給參考姿勢（第 2.4 節）；two-bone IK 已有（`Animation.hpp:89-117`，實作 `Animation.cpp:231` 起，照 Godot `TwoBoneIK3D`） | 兩件要處理：(1) **rest pose 校正**：UAL 是 T-pose、手臂是持握姿勢，上臂方向差 87°～114°（第 2.4 節），不能用 rest 當參考，要另選參考姿勢（例：UAL 出拳前的那一幀對手臂 `Idle` 的第 0 幀）；(2) **位置**：UAL 的拳從胸口的高度往身體前方打，從眼睛看位置不對，要加偏移或用 IK 把拳頭拉到畫面裡。兩件都**沒有試過**，要先做一版給使用者看畫面 |
| E3（主會話的 C） | 真第一人稱：畫全身、相機放在頭上，第三人稱的片段原樣用（Cascadeur 的做法，第 3 節） | 不改 Engine，但改動大：第一人稱整套要換掉（`AddViewmodel`、`PoseViewmodel`、兩支相機的 FOV、近平面），頭要藏起來，開槍、換彈的第一人稱片段也要改成看全身的。Unreal 的 First Person Rendering 是渲染線的做法（第 7 節） | 主會話不建議；不在本批 |
| E4 | E2 先做原型、看過畫面後再用 E1 精修 | 同 E2 | 程式要寫 E2 的對照表、參考姿勢、IK；E1 的片段到了以後，E2 的程式要不要留下來，到時再定（留下＝兩條路都要測） |
| E5 | 第一人稱不畫手臂（照 I1 的「空手什麼都不畫」），只有判定、第三人稱、命中標記 | 不改 | 自己看不到出拳，只靠準星與命中標記 |

推薦 E1 的理由：轉換做一次、在 Blender 裡看著調，結果是和 Nailer、AK 一樣的手臂片段，程式只有一條路；E2 的兩件校正都沒有試過，效果不知道；業界的第一人稱片段多是另外做的（第 3 節，憑記憶）。

**已定 E1**（`v8-arch-gyo2-render-b2-b4-punch-approved`）。

#### 4.7.1 第一人稱手臂片段的交付規格（E1，給使用者）

照現有的 Nailer 第一人稱片段檔的實際格式寫（`build/evidence/gyo2-unarmed-punch/clip_files.txt`：`Nailer_FPS_{Idle,Shoot,Reload,Draw,Hide}.fbx` 每個檔只有 `Armature`＋53 根骨頭、沒有網格，一個動作，30 fps，FBX 單位 100，`Armature` 縮放 1）。

| 項目 | 規格 |
|---|---|
| **要幾段** | **三段**：空手待機 1 段＋揮拳**左右手各 1 段**（D1 是左右輪流，第一人稱跟著輪流）。只做得出一段揮拳時，交一段也可以：兩拳都播它（交付時說一聲，程式照實際的段數讀） |
| **檔名** | `Arms_FPS_Unarmed_Idle.fbx`、`Arms_FPS_Punch_L.fbx`、`Arms_FPS_Punch_R.fbx`（照 `Nailer_FPS_<動作>.fbx` 的命名） |
| **放的位置** | repo 的 `assets/object_fps_pvp/characters/player/arms/animations/`（`-weapon-model-draw-hide-emptyhand` (4)）。使用者交 FBX 給卡片，卡片放進 repo、登記 catalog。Blender 原始檔放主 checkout 的 `build/art-source/object_fps_pvp/characters/player/arms/`（不進 git） |
| **骨架** | 沿用 `Arms.fbx` 的 `Armature` → `Mark23_Root`，53 根骨頭**一根都不改**：名字、父子關係、rest 都和 `Arms.fbx` 相同（載入時照骨名對、要求父骨頭也對上、rest scale 相同，`ClientWorld.cpp:2535-2570`）。槍骨 `main_j`、`Mag_j`、`side_j` 留著、不用動（空手時沒有槍，它們不畫） |
| **縮放與單位** | `Armature` 縮放 1；匯出的單位和現有的 Nailer 片段相同（FBX 的 UnitScaleFactor 100）。最簡單的做法：用匯出 Nailer 片段的同一組匯出設定 |
| **檔裡放什麼** | 只放骨架和一個動作（Armature only，不帶網格、材質、貼圖）。動作名：`Idle`、`Punch_L`、`Punch_R`（匯出後 FBX 裡是 `Armature|Idle`、`Armature|Punch_L`、`Armature|Punch_R`，和 Nailer 的 `Armature|Idle` 同一種） |
| **幀率** | 30 fps |
| **待機的長度** | 約 1 秒（30 幀，和 Nailer 的 `Idle` 一樣），**循環**：最後一幀等於第 0 幀 |
| **揮拳的長度** | **0.4～0.5 秒（12～15 幀），不要超過 0.5 秒**：冷卻是 0.5 秒（第 9.4 節初值），第一人稱的片段照原本的速度播，比冷卻長的話下一拳會把它切掉。拳頭打到最遠的那一幀放在 **0.1～0.15 秒（第 3～5 幀）**：命中在按下那一步就判（C1），拳頭要很快到位，畫面才不會比扣血晚太多 |
| **第 0 幀的姿勢** | **待機和兩段揮拳的第 0 幀都是同一個「舉拳護臉」的姿勢**；揮拳的最後一幀回到這個姿勢。這樣待機和揮拳互換時不會跳。從相機看：兩個拳頭在畫面下半部、左右兩側，不擋準星 |
| **從哪裡改** | 可以用 UAL1 的 `Punch_Jab`、`Punch_Cross` 在 Blender retarget 到 `Arms` 的骨架當底，再從相機的角度調；也可以直接在手臂骨架上做。UAL 是 T-pose、手臂是持握姿勢（第 2.4 節），retarget 時要先對好參考姿勢；社群碰過上臂轉錯（第 3 節，原文未確認） |
| **看畫面** | 相機的位置與角度照 `nailer_v2_viewmodel.json`（`vertical_fov_degrees` 55、`near_clip` 0.01）。擺放初值（`offset_meters`、`rotation_degrees`）由卡片照第 0 幀算，使用者看畫面調（`-weapon-switch-placement` 的做法） |
| **不用做** | 拔出、收起（`Draw`、`Hide`）：空手不做；新的一命開始時直接播待機 |

### 4.8 HUD、聲音

- HUD：空手時不顯示彈藥（I1 已是）；不加拳頭的圖示。
- 聲音：現在沒有揮拳、打中的音效素材。開槍聲是看 `lastShotTick`（`ClientWorld.cpp:1173-1188`），揮拳不寫 `lastShotTick`，所以不會播開槍聲。打中的人的受擊聲照 `HitRecord` 會播（和被槍打中同一個）。揮拳的音效有素材時另加（第 7 節）。

---

## 5. 比對值與權威 digest

- `characterDigest`：多收 `unarmed` 四欄、兩段新片段、`AnimationRules.punchSeconds`。值會變；舊 Client 連新 Match 判成「角色不同」，這是對的。
- `rulesDigest`：不變（拳頭不在模式、武器表、物品表裡）。選 A2 時會變（武器表多一把），選 A3 時也會變（模式多一種規則）。
- 每一幀的權威 digest：多了 `UnarmedTiming` 的 `HashValue`（每個玩家一份）。值會變。
- `--report` 的 protocol hash 與 `DatasetReport`：多了 `UnarmedTiming` 的 Codec。`PlayerInput` 的 codec 不變。

---

## 6. 和 I1、#384 碰到的檔、先後（決策點 F）

| 檔 | I1（#390） | #384 換槍 | 本批 |
|---|---|---|---|
| `world/PvpWorld.cpp` 的 `UseWeapons` | 改讀 `ActiveItem` 那一件 | 加收槍、拔槍、`automatic` | 加空手分支 |
| 同檔 `JudgeShots` | 讀那一件的最終值 | 讀「開那一槍時那一欄」 | 抽 `JudgeAttack`、加揮拳 |
| 同檔 `AnimationInputOf`、登記（`:1170-1230`） | 新 component 登記 | `ActiveItem.since`、目標 | `UnarmedTiming` 登記、填 `punchSeconds` |
| `world/Components.hpp` | 新 component、`PlayerCombat` 拆欄 | `PlayerInput.select`、hold `Fire` | `UnarmedTiming` |
| `sim/PlayerAnimation.{hpp,cpp}` | — | `AnimationInput` 加換槍的時間點 | 加 `punchSeconds`、`UpperClip` 兩種、`punch_seconds` |
| `character/CharacterRig.cpp`、`animations.animset.json`、`presentation.json` | — | `presentation.json` 的 `weapon` 換成 `sockets`（H1） | 加兩段片段、`punch_seconds` |
| `characters/player/character.json` | version 3（`equipment_slots`、`health`） | — | version 4（`unarmed`） |
| `client/ClientWorld.cpp` 的 `ViewmodelClipAt`、`LoadViewmodel`、`PoseViewmodel` | 照 `weapon.json` 讀、空手不畫 | 多把切換、`Hide`／`Draw` | 空手的手臂、揮拳片段 |

三批都改同一批檔，**不能並行**（兩個寫手同一批檔）。I1、I2、存檔批接著合、中間不插（P12）。

| 選項 | 排在哪 | 好處 | 代價 |
|---|---|---|---|
| **F1（推薦）** | 換槍 #384 合併之後 | #384 是已核准的宣告，不用改；本批照 #384 合併後的 `ActiveItem`（`since`、目標）與 hold `Fire` 寫「空手」的判斷 | 揮拳要等到 #384 之後 |
| F2 | 存檔批之後、#384 之前（使用者沒有定存檔批和 #384 的先後，`-weapon-switch-review-7`） | 早一點能揮拳 | #384 的宣告要加一條「從空手拔槍時揮拳怎麼算」，換槍卡照本批合併後的程式改；已核准的宣告要補，交使用者再看 |
| F3 | I1 之後馬上做 | 最早 | 違反 B1（I1、I2、存檔批之間不插別批），要使用者改 B1 |

**和 I1 的接口**：本批只用 I1 定的形狀（S5 角色資料、S6 `ActiveItem`、S10 `FinalCharacterStats`），不改它們的形狀；`CharacterStats` 多一欄是 S10「之後擴充」的範圍（角色資料多一組基礎值）。若實作時發現要改 S10 的函式形狀（參數、回傳），照統合宣告「改形狀先改統合宣告」停下（第 9.3 節）。

---

## 7. 不做

- 有槍的玩家主動收槍變空手（#384 的 `select` 指到空格不理，P11）。要的話另提，會改 #384 的規則。
- 空手時第三人稱的待機、瞄準姿勢（現在空手也是手槍的姿勢）。
- 揮拳、打中的音效（沒有素材）。
- 近戰武器（刀）、近戰欄（RC-1）。
- 按住連打、蓄力、組合技、格擋。
- 回溯判定（lag compensation）：開槍現在也不回溯，揮拳照開槍。
- `ShotRecord` 改名。
- 真第一人稱（畫全身、相機在頭上）、Unreal 那種第一人稱物件另用 FOV 與縮放畫：屬渲染線的功能（決策點 E 的 E3），要做時另開批。

---

## 8. DI／RC

### 8.1 Design Invariants（本批起要守的）

- **DI-UP-1** 攻擊的輸入只有 `Fire`；拿武器還是空手由 Match 與 Client 同一段規則從狀態判定，輸入不帶「揮拳」。
- **DI-UP-2** 打到誰只有一段程式（`JudgeAttack`）：開槍與揮拳只差射程、傷害；牆、地板、`Shootable`、hitbox、平手的部位順序都相同。
- **DI-UP-3** 拳頭不是物品：空手＝`ActiveItem{0}`、身上沒有武器實體（I1 的意思不變）；拳頭的數值是角色的基礎值，經 `FinalCharacterStats` 讀，不直接讀表。（A1 時；選 A2、A3 時改寫這一條）
- **DI-UP-4** `UnarmedTiming` 一律在玩家身上，不設開關；hash 是 per-component，沒有寫死的數量。

### 8.2 Revisit Conditions（什麼時候重看）

- **RC-1** 要做近戰武器（刀）時：重看「近戰的數值放 `weapon.json` 的哪一種」，和 `unarmed` 能不能共用同一個型別。
- **RC-2** 使用者覺得打不到（B1 太難對準）或打擊感不對（C1 先扣血）時：重看 B2、C2。
- **RC-3** 要做空手的第三人稱姿勢，或要讓有槍的人收槍變空手時：重看 4.6 節與 #384 的 `select`。
- **RC-4** 開槍加了回溯判定時：揮拳一起用同一套（DI-UP-2）。

---

## 9. 判定、測試、突變、分批、停止條件

### 9.1 分批、模型／檔位

上段：資料格式（角色資料 version 4、`presentation.json` version 2）、交換內容（新 component 與它的 Codec）、權威 digest 的組成、核心 PvP 的規則。一個 PR、一條功能線，目標 `gyo2`。

```text
v8-arch-gyo2-unarmed-punch（一個 PR，開向 gyo2；F1 時在 #384 合併後開工）
├─ 第 0 步｜Opus/medium｜下段｜git merge origin/gyo2；確認 I1、#384 的欄位名與本份一致；CorePvpScript 的 A/B 基準（照 I1 第 6 節的腳本）
├─ 第 1 步｜Opus/high  ｜上段｜角色資料 unarmed、UnarmedRules、CharacterStats、characterDigest；UnarmedTiming 與登記；UseWeapons 空手分支；
│                              JudgeAttack 抽出、JudgeShots 加揮拳；world／rollback／network 測試
├─ 第 2 步｜Opus/high  ｜上段｜第三人稱：kClipNames、animset、presentation punch_seconds、AnimationInput、ResolveActions；hitbox 測試
├─ 第 3 步｜Opus/high  ｜上段｜第一人稱（E1：素材交付後；E2、E4：retarget＋IK 試作給使用者看畫面；E3：不在本批；E5：不做）
├─ 第 4 步｜Opus/medium｜下段｜A/B、相關突變、文件、dev_log；改判定的檢證由另一個檢證者 Opus/high 照實際資料確認
└─ 第 5 步｜Opus/high＋Fable/high｜設計審查（Opus/high）、純粹的 Code Review（Fable/high，只給 git 範圍）、處置、dispatch 三平台 L1
```

| 步 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 |
|---|---|---|---|---|
| 0 | 下段（合併與基準，不改判定） | Opus／medium | — | 第 4 步一起 |
| 1～3 | **上段**：資料格式、交換內容、權威 digest、核心 PvP 規則 | Opus／high | 設計審查 Opus／high；純粹的 Code Review Fable／high | Opus／high |
| 4 | 下段（執行與紀錄）；檢驗上段的成果，不用小模型 | Opus／medium | — | Opus／high |
| 5 | 審查與處置 | 處置 Opus／high | 同第 1～3 步 | Opus／high |

- 除純粹的 Code Review 的 Fable，模型都不超過主會話（Opus）。
- 第 1 步的時序（冷卻、同一步開槍與揮拳的分支）屬「決定性、容易錯」；照 `xhigh-only-for-investigation`，仍 high，用測試與突變守住。
- 建置、測試、突變在 Linux 主機（`~/Workspace/unarmed-punch`）；GPU 測試用 Lavapipe 對照 CI。看第一人稱與第三人稱的畫面要使用者在場，先問。

### 9.2 估計

第 0 步 1 小時；第 1 步 5 小時；第 2 步 3 小時；第 3 步：E1 3 小時（素材交付後）、E2 6 小時（對照表、參考姿勢、IK、試作）、E4 為 E2＋E1、E5 0；第 4 步 2 小時；第 5 步 3 小時。超過估計 1.5 倍就停下回報。

### 9.3 停下回報的條件

1. 開工時 I1（F1 時加 #384）還沒合併進 `gyo2`。
2. I1、#384 合併後的 `ActiveItem`、`FinalCharacterStats`、`ShotDamage` 的形狀讓第 4.2～4.5 節的意思改變（只是名字或欄位位置不同時照改、不停）。
3. 要改 S10 的函式形狀（參數、回傳）才做得下去：先改統合宣告、交使用者。
4. 要改 Engine（physics_3d、model、net、rollback）才做得下去。
5. 第 9.5 節的 A/B 有任何一行不同。
6. 第 9.6 節以外，有既有測試的期望值非改不可。
7. E2、E4 的試作畫面使用者說不行：停下、回到決策點 E。E3 被選時：停下，另開渲染線的批（不在本批做）。
8. 片段載入後 Jab 與 Cross 的手和名字對不上，而改名之外還要改片段：停下回報。

### 9.4 初值（我定，使用者打過再改）

| 欄 | 初值 | 對照 |
|---|---|---|
| `unarmed.damage` | 15 點 | Nailer 一槍 25 點（`CombatRules.hpp:22`） |
| `unarmed.maximum_damage` | 30 點 | 打頭 2000‰＝30 點；Nailer 上限 50 點 |
| `unarmed.reach` | 1.5 m | 身體半徑 0.25 m（`character.json` 的 `body.radius`）；Source 的撬棍約 75 單位≈1.9 m（憑記憶） |
| `unarmed.cooldown_seconds` | 0.5 s | Nailer 1/6 s |
| `presentation.punch_seconds` | 0.5 s | 等於冷卻；`Punch_Jab` 0.867 s 播成 0.5 s |

### 9.5 核心 PvP 結果不變的證明（A/B）

照 I1 第 6 節的腳本與比法（`CorePvpScript` 多印的結果行、`ab.py`）。

- 每個玩家照 I1 的做法拿一把 Nailer 與子彈（`CarriedAtEntry`）：沒有人空手，所以沒有人揮拳。
- **必須相同**：I1 第 6 節列的全部結果行（`PlayerBody`、`PlayerCombat`、拿著的那一把的彈匣與時序、`ShotRecord`、`HitRecord`、coverage、累計裝彈數）。
- **允許不同**：每一幀的權威 digest（多了 `UnarmedTiming`）、`characterDigest`（多了 `unarmed`、兩段片段、`punchSeconds`）、`--report` 的 protocol hash 與 `DatasetReport`（新 Codec）。每一種寫進 dev_log。
- 多印每個玩家的 `UnarmedTiming`：整場都是 `{0, 0, 0}`。
- 證據放主 checkout `build/evidence/gyo2-unarmed-punch/`。

### 9.6 改判定的檢證

| 項目 | 改了什麼 | 依據 |
|---|---|---|
| 核心 PvP 的權威 digest | 組成變（多 `UnarmedTiming`）；驗收照 I1 的「結果逐步相同」 | `-inventory-u3` (a) 已核准的放寬；本批只多一個 component |
| I1 的測試「空清單＝空手、按開火沒有 `ShotRecord`」（I1 宣告第 7.1 節「入口」） | 空手按開火**會**揮拳；附近沒有人時 `ShotRecord` 是 `Miss`（或打到牆的 `World`）。這條改成「空手按開火沒有開槍（彈匣、`lastShotTick` 不變），而 `UnarmedTiming.lastTick` 是那一步」 | 使用者要的新行為；守的性質（空手不會開槍）不變、由新寫法繼續守 |
| I1 的「空手時第一人稱不畫」（I1 宣告第 3.6 節、第 9 節卡片自判） | E1、E2、E4 時改成畫空手的手臂；E5 時不變 | 決策點 E |
| 刪除或合併的測試 | 沒有 | — |

守的性質、緩的面、締的面、其他判定是否繼續守、證據位置，寫在 dev_log；檢證者 Opus／high 照實際資料確認。

### 9.7 新測試（本機＋L1 三平台；network 照檔案原本的標籤）

- **讀檔**：`unarmed` 每一欄少、型別錯、範圍錯；`character.json` version 4；`presentation.json` 的 `punch_seconds`；animset 少 `punch_left`／`punch_right` 時讀取失敗。
- **比對值**：`unarmed` 四欄各改一個、`punch_seconds`、兩段片段各換一段，`characterDigest` 都變；`rulesDigest` 不變。
- **規則**：空手 press `Fire` 揮拳、`count` 加一；冷卻內不揮；冷卻後可以；拿著武器時 press `Fire` 開槍、`UnarmedTiming` 不變；死亡時不揮；重生後 `nextTick` 歸零；#384 的拔槍期間不揮（F1 時）。
- **判定**：`reach` 內正面打到對手、扣 `damage`；`reach` 外打不到；中間有牆打不到；打頭照**被打的人**的部位倍率；`maximum_damage` 封頂；打死照 `Die`；打到 `Shootable` 寫 `World`；同一步兩個玩家互打的順序照實體編號；開槍與揮拳用同一個 `JudgeAttack`（射程、傷害換掉以外相同的結果）。
- **最終值**：臨時角色資料改 `unarmed`，傷害、距離、冷卻跟著變。
- **第三人稱**：`count` 偶數播左、奇數播右；`ResolveActions` 的優先順序（受擊 > 換彈 > 開槍 > 揮拳）；揮拳中 Match 的軀幹與頭的 hitbox 照揮拳片段的姿勢放（和不揮拳時的位置不同）。
- **複製與回滾**（`network` 標籤，只在本機）：對手看得到 `UnarmedTiming`；Client 預測揮拳後被修正時 `UnarmedTiming` 回到 Match 的值；Match 判的 `ShotRecord`、`HitRecord` 到 Client。
- **第一人稱**（E1、E2、E4）：空手時畫手臂、揮拳時播 `Punch`；拿槍時不畫空手的手臂。

### 9.8 突變（D184：新的、find 在改動範圍、殺它的測試被改）

新增約 16 個：空手判斷拿掉（空手也走開槍）、拿武器時也揮拳、冷卻不檢查、`count` 不加、重生不歸零 `nextTick`、`JudgeShots` 不判揮拳、揮拳用武器的射程或傷害、`reach` 不用、牆不擋、部位倍率讀揮拳的人、`maximum_damage` 不封頂、`UnarmedTiming` 不進 `HashValue`、不複製、`characterDigest` 不收 `unarmed`、`ResolveActions` 揮拳優先於開槍、左右顛倒。只跑這些與殺它們的測試被改到的；完整重跑不在這一批。

---

## 10. 要使用者決定的點

| # | 問題 | 選項 | 推薦（**已定：照推薦**（HANDOFF `v8-arch-gyo2-render-b2-b4-punch-approved`）） | 證據 |
|---|---|---|---|---|
| **A** | 拳頭的數值放在哪 | **A1** 角色資料 `unarmed`、經 `FinalCharacterStats`／A2 武器圖鑑裡的隱含武器 `weapons/fists/weapon.json`／A3 模式規則表 `unarmed` | **已定 A1**。**A1**：數值跟擁有者走（`-inventory-i1-f`）；空手的意思、S1 與 S10 的形狀都不用改。A2 要讓 `weapon.json` 的彈匣、換彈、口徑變選填、`FinalWeaponRules` 多一個沒有實體的版本；A3 和「跟擁有者走」相反 | 第 4.1 節；I1 宣告第 2.3、2.5 節 |
| **B** | 命中判定 | **B1** 視線射線、長度 `reach`／B2 射線＋球重疊補／B3 球掃掠（要改 Engine） | **已定 B1**。**B1**：和開槍同一段程式；Engine 不改；lightyear 的伺服器判定與回溯都是射線 | 第 4.3 節；`Queries.hpp:11-18`；lightyear `query.rs:99-190` |
| **C** | 什麼時候算打到 | **C1** 按下那一步／C2 延遲 `impact_seconds` | **已定 C1**。**C1**：和開槍同一步，沒有「出拳中」的狀態，死亡、換槍、回滾不用多處理；代價是先扣血、拳頭後到 | 第 4.4 節 |
| **D** | 第三人稱用哪幾段 UAL | **D1** UAL1 `Punch_Jab`＋`Punch_Cross` 輪流／D2 只用 `Punch_Jab`／D3 UAL2 `Melee_Hook`（等 #395、改成可多個片段庫） | **已定 D1**。**D1**：同一個片段庫（UAL1），不用改 `CharacterRig` 的規則；左右輪流看起來像連打 | 第 4.6 節；`durations.txt` |
| **E** | 第一人稱動畫從哪來（使用者問「能不能用第三人稱的來改」） | **E1** 離線：使用者在 Blender 把 UAL 的拳 retarget 到手臂骨架、從相機角度調、匯出手臂片段（主會話的 A）／E2 執行期：骨名對照表＋`Retarget`＋必要時 two-bone IK（主會話的 B）／E3 真第一人稱：畫全身、相機在頭上（主會話的 C，不在本批）／E4 E2 原型→E1 精修／E5 第一人稱不畫 | **已定 E1**。**E1**：轉換只做一次、在 Blender 裡看著調，結果和 Nailer、AK 的手臂片段同一條路；E2 Engine 不改（`Retarget` 吃任意對照、可給參考姿勢；IK 已有），但 rest pose 差 87°～114°（T-pose 對持握姿勢）的校正與從眼睛看的位置都沒試過 | 第 2.4、3、4.7 節；`build/evidence/gyo2-unarmed-punch/compare.txt`、`fbxrest.py` 的輸出 |
| **F** | 排在哪 | **F1** 換槍 #384 之後／F2 存檔批之後、#384 之前／F3 I1 之後馬上 | **已定 F1**。**F1**：三批都改 `UseWeapons`、`JudgeShots` 等同一批檔，不能並行；排在 #384 後，已核准的 #384 不用改 | 第 6 節；`-inventory-i1-b`、`-weapon-switch-review-7` |

**卡片自己判、不交決定的**（已和本份一起核准（HANDOFF `v8-arch-gyo2-render-b2-b4-punch-approved`））：

- `PlayerInput` 不改、不加「揮拳」位元（第 4.2 節）。
- 揮拳只看 press、不連打（第 4.2 節）。
- `UnarmedTiming` 是新的 component，不放進 `PlayerCombat`（第 4.5 節）。
- `ShotRecord` 沿用、只改註解成「最後一次攻擊」，不改名（第 4.3 節）。
- 第 9.4 節的初值表；之後使用者自己改。
- 空手的第三人稱姿勢、主動收槍變空手、音效都不在這一批（第 7 節）。
- `docs/architecture/target/v2/README.md` 的連結在實作的 PR 裡加（現在加會和 #390 改同一處）。

---

## 11. 沒查到、未確認的

- 手臂骨架的來源（`Mark23_Root`）：仍未確認；本卡只看了使用者兩個 FPS 槍包 zip 的檔名，沒有解壓。
- UAL1 `Punch_Jab` 出的是左手還是右手、`Punch_Cross` 是不是另一隻手：沒有看片段的內容，實作時看第 0 幀與中段的手的位置再定名字（第 9.3 節第 8 條）。
- Source、CS、GTA、Tarkov、Lyra 的做法都是憑記憶，沒有原始碼（第 3 節已標明）。
- E2 的效果：`Retarget` 的介面與實作讀過，UAL → 手臂沒有實際跑過；參考姿勢選哪一幀、胸椎要不要對、IK 的目標放在相機前多遠，都要試作才知道。
- rest pose 的比較是用 FBX 的原始屬性算的（`fbxrest.py`），沒有經過 Engine 的 ufbx 讀檔；兩邊的角度關係不受 Engine 的座標轉換影響，但數值和 Engine 讀到的不會逐位相同。
- 主會話摘要裡的「Rigify 上臂轉錯、改手動 X 軸或 Rigodotify」「Unreal First Person Rendering 5.6 是 beta、已知問題 UE-250355」：打開的原文裡找不到；作者 Patreon 那篇打不開（第 3 節）。
- I1、#384 合併後的實際欄位名與行號：本份照兩份宣告的文字寫，開工時照合併後的程式（第 9.3 節第 2 條）。
- `LoadViewmodel` 讀「只有手臂、沒有槍」的定義要改幾處：實作時查（E1、E2）。
- 揮拳片段的 `spine_01`、`spine_03` 轉多少（軀幹與頭的 hitbox 會移動多少）：沒有量，實作時用第 9.7 節的測試看。
