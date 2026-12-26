# 移動屬性分兩邊：事前宣告（`v8-arch-gyo2-movement-split`）

任務卡「移動屬性分兩邊」，2026-12-04。這一階段只寫事前宣告，交使用者「動工前核准」；核准前不寫實作程式。作者 Opus 5.5／high。基底 gyo2 `6f95a527`（#422 已合併）。

**修訂 1**（2026-12-04）：寫進使用者對第 9 節的答案（HANDOFF `v8-arch-gyo2-movement-sound-q`；是題目的答案，不是動工前核准）——Q1 B（起跳速度，另給作者換算的範例與預設參數，新增 4.3）；Q2 B（`sprint_speed_scale` 搬到角色、照舊沒作用）。改了 0.3、0.4、1.3、2.1、2.2、3.1、3.3、4.1、4.2、4.3（新）、5、6.1～6.4、7、8、9、10。

出處：HANDOFF `v8-arch-gyo2-movement-split`（使用者原話與同日補充）；`rebuild-batch-plan.zh-Hant.md`〈遊戲流程規格帶出的功能〉「移動屬性分兩邊」、〈每批的設計審查〉、〈機制層總覽〉；`map-is-map-declaration.zh-Hant.md` 第 2 節與[合併前核准](map-is-map-merge-approval.zh-Hant.md)（規則三層、一種一層、`RuleKind`、`rulesDigest` tag `rules/6`）；`arena-rules-split-declaration.zh-Hant.md`（#379，決策點 B）。

---

## 0. 前提與結論先講

### 0.1 遊戲的例子（這張卡要的結果）

- **改前**：「走多快、跳多高、重力多大」全寫在共通規則 `rules/movement_rules.json`。想做一個比重裝兵跑得快的偵察兵，只能改規則——那會讓每個角色都變快。
- **改後**：走多快、蹲下時慢多少、腿有多大力（跳躍）寫在角色資料 `characters/player/character.json` 的 `movement`；重力（之後還有空氣阻力這一類）留在共通規則。這一局實際的值由兩邊合算：偵察兵的腿力×這個世界的重力＝他跳多高。現在只有一個角色、世界只有重力，所以改前改後同一局逐位元相同。
- 使用者原話：「我能跑多快，一個是我的能力，另一個是空氣阻力，一個是世界的限制，另一個是角色的能力。」補充：「『走多快、跳多高』這個是一類屬性，而不是特指這2個。」——所以第 2 節逐值判，連程式裡寫死的、暗含的都列。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| 規則三層（共通 `rules/`、端 `plays/`、隊伍規則 `team_rules/`），一種規則只在一層；組合＝聯集 | `-map-is-map-q1-q6`（Q1 A）、#422 |
| 身體的形狀（站姿、蹲姿的高度、半徑、眼高）在角色資料 `character.json` 的 `body`，進 `characterDigest` | #379 決策點 C、`sim/BodySize.hpp` |
| 角色與規則各持基準值，用到的地方讀「最後值」（`FinalStats`；之後物品的修正也在這裡加） | inventory-i1 宣告 2.5、`world/FinalStats.hpp:3-7` |
| Engine 只給機制；Engine 的 `MoveAndSlide` 不含重力、斜坡、台階、貼地 | AGENTS §1.1、`engine/physics_3d/MoveAndSlide.hpp:9-10` |
| 本卡不動 `plays/`（#404 正把 `seat` 放進 `plays/multi.json`） | 任務卡注意事項 |

### 0.3 推翻的既有東西

| 什麼 | 原本 | 本份 | 依據 |
|---|---|---|---|
| #379 決策點 B | (a) 移動速度、跳高放模式的 `movement` 表（理由之一：「快節奏的模式」、只有一個角色） | 角色能力那一半進角色資料 | 使用者 2026-12-04 的決定（HANDOFF `v8-arch-gyo2-movement-split`）。#379 自己的判準「基準和倍率同表、不跨檔相乘」照舊成立：走速與蹲下倍率一起搬到角色 |

#379 P11「`sprintSpeedScale` 沒有效果：不採、原樣搬」不推翻：Q2 B 照舊搬（這次搬到角色），仍沒有作用。

### 0.4 結論

1. **分法**：現有六個值——`movement_speed`、`crouch_speed_scale`、跳躍、`sprint_speed_scale`（Q2 B，照舊沒作用）→ **角色能力**；`gravity` → **世界規則**；`hold_jump` → 留共通規則（對所有角色都一樣的操作規則，歸世界這一邊）。程式裡寫死或暗含的十項列在 2.3，**本卡都不搬成資料**（判準：沒有作用的值不新加進資料），只記下將來歸哪邊。
2. **合算**：照 avian、Godot、Jolt 的共同形狀——世界給「場」（重力加速度、阻尼），角色給「能力」與「對場的係數」（`GravityScale`）。合算函式在遊戲層 `world/FinalStats`（新加 `FinalMovement`），Engine 不改。現在沒有一個量同時出現在兩邊，所以合算＝各取各的；之後同一個量兩邊都有時的規則寫在 3.2。
3. **跳躍用什麼表示**：Q1 B——角色帶起跳速度 `jump_speed`，跳多高由世界的重力決定。給作者的換算範例與預設參數在 4.3。
4. **資料與 digest**：角色那邊 → `character.json` version 3 → 4 的 `movement`，進 `characterDigest`；世界那邊 → `movement_rules.json` version 3 → 4（只剩 `gravity`、`hold_jump`，拒收未知欄位），進 `rulesDigest`（tag `rules/6` → `rules/7`）。`MatchInfo`、wire、Codec 版本都不變。
5. **A/B**：#422 的 (a)、(b′) 兩組，改前改後逐位元相同。

---

## 1. 成熟方案

### 1.1 各家把移動的值放在哪

| 家 | 世界那一邊 | 角色那一邊 | 合算 | 出處 |
|---|---|---|---|---|
| **avian**（Bevy 生態，主參考） | `Gravity` Resource（預設 −9.81） | `GravityScale` Component（每個 body）；`LinearDamping` Component（文件：「similar to air resistance」）；角色範例的 `MovementAcceleration`、`JumpImpulse`、`MaxSlopeAngle` 都是角色上的 Component | 重力＝`gravity.0 * gravity_scale`（乘） | `src/dynamics/integrator/mod.rs:120-161`、`:267`、`:300`；`src/dynamics/rigid_body/mod.rs:567-574`、`:576-597`；`crates/avian3d/examples/dynamic_character_3d/plugin.rs:42-56`、`main.rs:44-52`（`GravityScale(2.0)`） |
| avian 的 kinematic 角色範例 | （範例把重力放在角色的 `CharacterMovementSettings`，不讀 `Gravity`） | `acceleration`、`damping`、`jump_impulse`、`gravity`、`terminal_velocity` 都在角色 Component | 範例自己寫 | `crates/avian3d/examples/kinematic_character_3d/plugin.rs:49-77`、`:206-262`。這是範例的簡化，avian 本體是上一列 |
| **Godot**（Jolt module） | 專案設定 `physics/3d/default_gravity`（9.8）→ World 的預設 Area；`Area3D` 可局部覆寫重力與阻尼 | `RigidBody3D.gravity_scale`、`linear_damp_mode`（COMBINE／REPLACE）；`CharacterBody3D` 的 `floor_max_angle`、`floor_snap_length`、`max_slides`；FPS 範本的 `SPEED`、`JUMP_VELOCITY` 在角色腳本 | 重力＝（各 Area 疊加或覆寫）×`GravityFactor`；阻尼＝世界＋自己（COMBINE）或只用自己（REPLACE） | `servers/physics_3d/physics_server_3d.cpp:554`、`scene/resources/3d/world_3d.cpp:61`；`modules/jolt_physics/objects/jolt_body_3d.cpp:292-352`；`scene/3d/physics/rigid_body_3d.h:73-75`；`scene/3d/physics/character_body_3d.h:143-150`；`modules/gdscript/editor/script_templates/CharacterBody3D/basic_movement.gd:6-17` |
| **Jolt** | `PhysicsSystem::mGravity` | `MotionProperties::mGravityFactor`；`CharacterBase::mMaxSlopeAngle`；`CharacterVirtual` 的 `mMaxStrength`、`mCharacterPadding`；`ExtendedUpdateSettings::mWalkStairsStepUp`（台階 0.4） | 角色範例：`new_velocity += GetGravity() * dt`，跳躍＝`sJumpSpeed * up`（速度） | `Jolt/Physics/PhysicsSystem.h:194-195`、`:392`；`Jolt/Physics/Body/MotionProperties.h:100-101`、`:307`；`Jolt/Physics/Character/CharacterBase.h:42`；`CharacterVirtual.h:40-55`、`:395`、`:429-432`；`Samples/Tests/Character/CharacterVirtualTest.cpp:137-159`、`CharacterBaseTest.h:77-79` |
| **rapier** | （重力在 `PhysicsPipeline::step` 的參數，角色控制器不管） | `KinematicCharacterController` 的 `max_slope_climb_angle`、`min_slope_slide_angle`、`autostep`、`snap_to_ground`、`offset` | 控制器只解碰撞 | `src/control/character_controller.rs:173-205` |
| **lightyear**（Bevy 生態，網路） | 範例在共用 plugin 插 `Gravity` Resource（兩端同值） | 範例的 `MAX_SPEED`、`MAX_ACCELERATION` 寫在共用的移動函式 | — | `examples/avian_3d/src/shared.rs:197-198`；`examples/avian_2d/src/shared.rs:79` |
| Unreal（**未確認**，憑記憶，本機無源碼） | `AWorldSettings` 的重力（`GlobalGravityZ`）、Physics Volume | `UCharacterMovementComponent` 的 `MaxWalkSpeed`、`MaxWalkSpeedCrouched`、`JumpZVelocity`、`GravityScale`、`AirControl`、`MaxAcceleration`、`GroundFriction`、`MaxStepHeight`、`WalkableFloorAngle` | `GetGravityZ()`＝世界或 Volume 的重力 × `GravityScale` | 未確認 |
| Source（**未確認**，憑記憶；本機 `source-sdk-2013-files` 只有 6 個檔，沒有 `gamemovement.cpp`） | `sv_gravity`、`sv_friction`、`sv_accelerate`、`sv_airaccelerate`、`sv_maxspeed`、`sv_stepsize`（伺服器 ConVar） | 每個玩家的 `MaxSpeed()`（TF2 各兵種不同）、實體的重力倍率 `GetGravity()` | 重力＝`sv_gravity` × 實體倍率；最高速受 `sv_maxspeed` 夾 | 未確認 |

（版本：avian `e496f4a7`、Godot `94fc09c6`、Jolt `1a14e5e6`、rapier `475caa3f`、lightyear `736e1695`。`bevy_tnua` 本機沒有，不引用。）

### 1.2 共同點與分歧

- **共同點**（avian、Godot、Jolt、Unreal〔未確認〕、Source〔未確認〕）：
  1. **重力是世界的一個值**，角色帶一個**倍率**（`GravityScale`／`gravity_scale`／`GravityFactor`），最後值是**相乘**。
  2. **走速、跳躍、加速度、斜坡上限、台階高度都在角色（或角色控制器）上**。
  3. **跳躍用速度（或衝量）表示**：avian `JumpImpulse`、Godot `JUMP_VELOCITY`、Jolt `sJumpSpeed`、Unreal `JumpZVelocity`〔未確認〕。跳多高是它和重力合出來的。
  4. **空氣阻力**有兩種放法：世界給（Godot 的 Area 阻尼）或每個 body 給（avian `LinearDamping`），Godot 兩邊都有時用 COMBINE（相加）或 REPLACE。
  5. **地面摩擦**是兩個表面之間的事（avian `Friction` 的 `CoefficientCombine`，`physics_material.rs:12`、`:138-150`）：不屬於角色、也不屬於世界，是**地圖的材質**＋角色的鞋。
- **分歧**：Source 把加速度、摩擦都放成伺服器規則（世界），avian、Godot、Unreal 放在角色上。GYO 照多數（角色）。Source 的做法是「整個遊戲只有一種手感」，正好是使用者要拆開的那一種。

### 1.3 和 Bevy 的接合點、衝突點、膠水

- **接合點**：世界規則＝Resource（GYO 的 `GameRules.tables.movement`，同 avian 的 `Gravity`、lightyear 範例兩端同值）；角色能力＝角色的資料。合算是遊戲的 System 讀兩邊（`StepBody`），和 avian 角色範例的 `movement`、`apply_gravity` System 同形。
- **衝突點 1（角色能力的存放）**：avian 把角色設定放在**每個實體的 Component**；GYO 現在只有一個角色，角色的值（`body`、`stats`）是**一份複本放在 `GameRules` Resource**（`world/Components.hpp:279-283`）。本份照 GYO 現狀放 `GameRules`，不改成 Component。理由：同一個限制 `body`、`stats` 已經有了，多角色是另一個 Feature（要決定角色怎麼選、怎麼同步）；`FinalCharacterStats` 已經收 `EntityId`（`world/FinalStats.hpp:28`），`FinalMovement` 照抄這個簽名，多角色來時只改「基準從哪讀」，呼叫的一方不變。**膠水：現在 0 行**；多角色時是一個查表。
- **原本的衝突點 2（跳躍的表示）**：GYO 現在用「跳多高」，四家都用速度。Q1 定 B（用速度），和四家一致，不再是衝突點。
- **不碰 Engine**：Engine 的 `MoveAndSlide` 已經照 avian 刻意不含重力等（`MoveAndSlide.hpp:9-10`），合算全在遊戲層。

---

## 2. 逐值對照表

### 2.1 判準（之後新增的同類屬性也照這張）

依序問，第一個「是」就定：

| # | 問 | 是 → | 例 |
|---|---|---|---|
| 1 | 這是解算器的容差或迭代次數嗎（量的是數值誤差，不是遊戲裡的東西）？ | **都不是**：留在程式（Engine 的 `MoveAndSlideConfig` 或遊戲的常數） | skin width、ground probe、slide 次數 |
| 2 | 是兩個表面之間的事嗎（摩擦、彈性）？ | **地圖的材質**（＋角色的鞋，之後要時用合算規則） | 冰面滑、泥地慢 |
| 3 | 換一個「地方」就不同嗎（水中、低重力區）？ | **場地規則或 scene 物件**（Godot 的 `Area3D` 做法），不是這兩邊 | 安全屋、太空站的一區 |
| 4 | 換一個角色，值會不同嗎（偵察兵和重裝兵、怪物和玩家）？ | **角色能力**（`character.json` 的 `movement`） | 走速、跳躍、加速度、空中控制、能爬的坡、能跨的台階 |
| 5 | 同一個世界裡所有身體都受它、描述環境本身嗎？ | **世界規則**（共通規則 `movement`） | 重力、空氣阻力、（整個遊戲的）連跳規則 |
| 6 | 同一個量兩邊都有（世界的重力、角色的重力倍率）？ | 兩邊各放自己那一份，合算規則照 3.2 | — |

另一條：**沒有作用的值不新加進資料**（AGENTS §2.2）。程式裡寫死、但現在任何地圖都不會讓它起作用的值，只記下歸屬，等它有作用的那一批再搬。這一條只管「要不要新加」；已經在資料裡、使用者決定為之後保留的值（Q2 B 的 `sprint_speed_scale`）照上面的判準歸邊、照舊搬。

### 2.2 現在資料裡的值（`rules/movement_rules.json` version 3）

| 值 | 現在 | 歸 | 理由 | 別家 |
|---|---|---|---|---|
| `movement_speed`（3） | 共通規則 | **角色能力** | 判準 4：偵察兵比重裝兵快 | avian 角色 Component、Godot `SPEED`、Jolt `sCharacterSpeed`、Unreal `MaxWalkSpeed`（未確認）、Source 每人 `MaxSpeed()`（未確認） |
| `crouch_speed_scale`（0.5） | 共通規則 | **角色能力** | 判準 4；#379 的判準「基準和倍率同表、不跨檔相乘」：跟著走速走。蹲姿的身體已經在角色（`body.crouch_height`） | Unreal `MaxWalkSpeedCrouched`（未確認） |
| `jump_height`（0.6） | 共通規則 | **角色能力**，改寫成起跳速度 `jump_speed`（4.64758；Q1 B） | 判準 4：腿力是角色的。「跳多高」是腿力和重力合出來的（0.1、1.2 第 3 點），所以角色只帶腿力 | 四家都是角色上的速度或衝量 |
| `gravity`（18） | 共通規則 | **世界規則** | 判準 5：所有身體都受它 | avian `Gravity` Resource、Godot `default_gravity`、Jolt `PhysicsSystem::mGravity`、Unreal WorldSettings（未確認）、Source `sv_gravity`（未確認） |
| `hold_jump`（true） | 共通規則 | **世界這一邊（留共通規則）** | 不是物理，是「按住跳躍鍵算不算每次落地都再跳」的操作規則；判準 4 不成立（不因角色而不同）、對所有角色一樣。程式上它在 Client 把按住換成按下（`sim::StepJumps`，`ClientWorld.cpp:652-708`），進 `rulesDigest` 讓兩端一致 | Source 的自動連跳是伺服器 ConVar（未確認） |
| `sprint_speed_scale`（1.0） | 共通規則 | **角色能力**（Q2 B），照舊沒有作用 | 讀了、進 digest，但沒有任何程式用它：沒有衝刺鍵（`git grep sprintSpeedScale` 只有讀檔與 hash）。使用者：之後要用，現在作者就是我們自己。歸角色：判準 4（衝刺倍率是腿的事，和走速同表、照 #379「基準和倍率同表」）；Unreal 的 `MaxWalkSpeed` 系列也在角色（未確認） | — |

### 2.3 程式裡寫死或暗含的同類值（本卡不搬，只定歸屬）

| 值 | 在哪 | 現在的值 | 歸 | 為什麼現在不搬 | 別家 |
|---|---|---|---|---|---|
| 能站的最陡坡 | `kGroundNormalY`（`PvpWorld.cpp:347`） | 法線 y > 0.5（約 60°） | **角色能力** | 牆是 box（`BoxSet`）：面的法線只有水平或垂直，(0, 1) 之間任何門檻結果都一樣；現在沒有作用。地圖 mesh 轉化（〈機制層總覽〉）帶來斜面時搬 | avian `MaxSlopeAngle`、Godot `floor_max_angle`（45°）、Jolt `mMaxSlopeAngle`（50°）、rapier `max_slope_climb_angle` |
| 台階高度 | 沒有（不能自動跨上台階） | 0 | **角色能力** | 加它是新行為，不是拆分 | rapier `autostep`、Jolt `mWalkStairsStepUp`（0.4）、Unreal `MaxStepHeight`（未確認）、Source `sv_stepsize`（未確認，世界） |
| 加速度 | 沒有（速度立即到位，`StepBody` 直接用速度×時間，`PvpWorld.cpp:415-419`） | 無限大 | **角色能力** | 新行為 | avian `MovementAcceleration`、Unreal `MaxAcceleration`（未確認）；Source `sv_accelerate` 放世界（未確認） |
| 煞停／地面摩擦 | 沒有（放開鍵立即停） | 無限大 | **地圖材質＋角色**（判準 2） | 新行為；要有地圖材質才有意義 | avian `Friction`＋`CoefficientCombine`；Unreal `GroundFriction`（角色）、物理材質（地面）（未確認） |
| 空中控制 | 空中照樣用全速轉向（`StepBody` 不分地面空中） | 1（全控制） | **角色能力** | 新行為 | Unreal `AirControl`（未確認）、Jolt 範例 `sControlMovementDuringJump`；Source `sv_airaccelerate` 放世界（未確認） |
| 空氣阻力 | 沒有 | 0 | **世界規則**（角色可再帶自己的，合算照 3.2） | 新行為（改了會讓 A/B 不同） | Godot Area 阻尼＋body 阻尼 COMBINE；avian `LinearDamping`（每個 body） |
| 終端速度 | 沒有（`Fall` 是解析式，不夾） | 無 | 由阻力合出來（世界＋角色）；不單獨立值 | 新行為 | avian 角色範例 `terminal_velocity`（範例的簡化） |
| 重力倍率 | 沒有 | 1 | **角色能力**（對世界重力的係數） | 沒有角色需要它 | avian `GravityScale`、Godot `gravity_scale`、Jolt `GravityFactor`、Unreal `GravityScale`（未確認） |
| 連跳次數 | 只能從地面跳（`StepBody` 的 `grounded` 條件，`PvpWorld.cpp:425`） | 1 | **角色能力**（技能研究 #374 的 `double_jump` 也會從這裡改） | 新行為 | — |
| 地面探測距離、`MoveAndSlideConfig` 的迭代次數與 skin width、`Fits` 的 `kTouch` | `PvpWorld.cpp:346`、`:349`、`:362`；`MoveAndSlide.hpp:59-68` | 0.002、4 次、avian 預設、1e-4 | **都不是**（判準 1） | — | avian 的 `MoveAndSlideConfig` 預設、Godot `safe_margin`、Jolt `mCharacterPadding` 也是控制器的數值參數 |

### 2.4 鄰接、但不在這一類的

| 值 | 在哪 | 為什麼不在本卡 |
|---|---|---|
| 身體形狀（身高、半徑、眼高、蹲姿） | `character.json` 的 `body` | 已經在角色（#379 C） |
| 墜落傷害 `safe_height`、`points_per_metre` | `rules/damage_rules.json` | 傷害類，不是移動類。它用重力換算高度（`LandingDamage(gravity, …)`，`PvpWorld.cpp:519`），本卡改成讀最後值的重力 |
| `floor`、`kill_height`、範圍 | 地圖檔（arena） | 由地形決定（#379 第 2 節） |
| 視角俯仰上限 89° | `sim/ViewLimits.hpp:9` | 視角，不是移動；也不因角色而不同 |

---

## 3. 兩邊怎麼合起來

### 3.1 這一版的合算（沒有一個量同時在兩邊）

```
角色能力 MovementAbility（character.json movement）   世界規則 MovementRules（rules/movement_rules.json）
  movement_speed、crouch_speed_scale、jump_speed、        gravity、hold_jump
  sprint_speed_scale（沒有作用）
                 \                                        /
                  FinalMovement(view, character)  ── 遊戲層 world/FinalStats
                       速度 = movement_speed（蹲下 × crouch_speed_scale）
                       起跳速度 = jump_speed
                       重力 = gravity
                                    │
                     StepBody、LandingDamage 讀它（PvpWorld.cpp:415、:426、:434、:519）
```

- `hold_jump` 不進 `FinalMovement`：它不是身體的物理，在 Client 把按鍵換成輸入（`StepInputOf`），照舊讀 `rules.tables.movement`。
- `sprint_speed_scale` 也不進 `FinalMovement`（`sim::Movement` 沒有它）：沒有讀它的人。做衝刺的那一批在 `FinalMovement` 加「衝刺時 × `sprint_speed_scale`」，和蹲下同一處。
- 最後值不存（`FinalStats.hpp:6-7`「Final values are not kept」），每次用時算。
- 之後物品的修正（例：重的背包讓人變慢）插在「角色基準 → **物品修正** → 和世界合算」的中間，和 `FinalWeaponRules` 同一個位置。本卡不做。

### 3.2 之後同一個量兩邊都有時的合算規則（照別家，寫進判準、這一版不實作）

| 量 | 世界 | 角色 | 合算 | 依據 |
|---|---|---|---|---|
| 重力 | 加速度 g | 倍率 s（預設 1） | g × s | avian `integrator/mod.rs:300`、Jolt（Godot）`jolt_body_3d.cpp:343` |
| 空氣阻力 | 阻尼 d_w | 阻尼 d_c、模式 | 相加（預設）或角色覆寫 | Godot `jolt_body_3d.cpp:345-352`（COMBINE／REPLACE） |
| 地面摩擦 | 地圖材質 | 鞋（之後） | 兩表面的合算規則（min、乘、平均…）由作者選 | avian `CoefficientCombine`（`physics_material.rs:12`） |
| 最高速度 | （若要）世界上限 | 角色的走速 | min | Source `sv_maxspeed`（未確認） |

合算規則是作者會選的規則（Godot、avian 都讓作者選 combine 模式），所以留在遊戲層，不進 Engine（AGENTS §1.1、§1.10）。

### 3.3 放哪

- `sim/MovementAbility.hpp`（新）：角色能力的型別（`movementSpeed`、`crouchSpeedScale`、`jumpSpeed`、`sprintSpeedScale`）與讀檔 `ParseMovementAbility(characterText)`，照 `sim/BodySize.hpp` 的 `ParseBodySize` 同形（讀 `character.json` 的一個成員）。
- `sim/MovementRules.hpp`（改）：只剩 `gravity`、`holdJump`；`MoveSpeed`、`JumpSpeed` 改收最後值 `sim::Movement`（`movementSpeed`、`crouchSpeedScale`、`jumpSpeed`、`gravity`）。
- `world/FinalStats.hpp`（加）：`sim::Movement FinalMovement(const StatView&, K::EntityId character)`。
- `character::CharacterRig` 多 `movement`（`MovementAbility`），`GameRules` 照 `body`、`stats` 多一份複本（`PvpWorld.cpp:1335-1336` 那兩行旁）。
- Engine：不改。

---

## 4. 資料放哪、digest

### 4.1 資料

**角色**（`characters/player/character.json`，version 3 → **4**）：

```json
"movement": {"movement_speed": 3, "crouch_speed_scale": 0.5, "jump_speed": 4.64758, "sprint_speed_scale": 1}
```

- `movement` 與其中每一個值都選填，缺了用程式的預設（＝現在出貨的值），和 `body` 同一種寫法（`sim/BodySize.hpp:21-25`，AGENTS §1.10）。出貨檔照樣全寫。
- 檢查：各值有限正數；`crouch_speed_scale` 在 (0, 1]、`sprint_speed_scale` 在 (0, 3]（兩條照現在 `MovementRules.cpp:23-24` 搬過來）；`movement` 不是物件或有未知成員 → 讀取失敗。
- 升版的理由：version 3 的檔沒有 `movement` 會靜靜地拿到預設，而作者原本的值寫在規則檔——升版讓舊內容讀取失敗、說清楚。

**世界**（`rules/movement_rules.json`，version 3 → **4**）：

```json
{"version": 4, "gravity": 18, "hold_jump": true}
```

- 種類名 `movement` 不改：它是「所有身體都守的移動規則」，名字還對；角色那邊叫「能力」（`MovementAbility`）。不新增規則種類、不改 `rules/rules.json`、不動 `plays/`、`team_rules/`。
- **拒收未知成員**（`OnlyMembers`，#422 的遠征檔同做法）：作者在規則檔留著 `movement_speed` 改了卻沒作用，這種錯要在讀檔時說出來。
- `gravity` 選填（預設 18）、`hold_jump` 必填，照現狀。

### 4.3 給作者的範例與預設參數（Q1 B 的附註）

使用者：「可以給作者一個 examples 來做參考，或者有一些預制參數。」

**別家怎麼給**：

| 家 | 預設參數 | 範例 | 換算 |
|---|---|---|---|
| Godot | 範本腳本裡的常數 `JUMP_VELOCITY = 4.5`（`basic_movement.gd:7`），新建角色就帶著 | 同一個範本 | 不給 |
| avian | — | 角色範例生成角色時傳入 `with_movement(30.0, 0.92, 7.0, 30°)`（加速度、阻尼、跳躍衝量、坡度上限；`dynamic_character_3d/main.rs:44-49`） | 不給 |
| Jolt | — | 範例常數 `sJumpSpeed`（`CharacterBaseTest.h:79`） | 不給 |
| Unreal（未確認） | `JumpZVelocity` 的預設值放在元件的建構子 | — | 不給（作者自己試） |

共同點：預設參數放在**程式的預設值或範本**，範例就是**出貨或範例裡實際用的那份資料**；四家都不在資料裡寫換算。

**GYO 的做法**：

1. **預設參數＝程式的預設值**：`movement` 或 `jump_speed` 沒寫時用 4.64758（重力 18 下跳 0.6 m），和 Godot 範本的常數同一個角色（4.1）。新角色不寫 `movement` 就有一組能玩的值。
2. **範例＝出貨的 `characters/player/character.json`**：全寫，作者照抄改值。
3. **換算寫在文件**：`docs/object_fps_pvp/assets.zh-Hant.md` 加一節「角色的移動能力」，寫每個值的意思、預設、範圍，以及換算 `jump_speed = √(2 × 重力 × 跳多高)`、`跳多高 = jump_speed² ÷ (2 × 重力)`，附重力 18 的對照表：

   | 想跳多高 | `jump_speed` |
   |---|---|
   | 0.4 m | 3.79473 |
   | 0.5 m | 4.24264 |
   | 0.6 m（出貨） | 4.64758 |
   | 0.8 m | 5.36656 |
   | 1.0 m | 6 |
   | 1.2 m | 6.57267 |

   （本份用 IEEE float32 算的，六位有效數字。）

- **不放資料檔註解**：GYO 的 JSON 是嚴格 RFC 8259、不收註解（`engine/json/Document.hpp:152`）；也不加 `"_comment"` 之類的成員，`movement` 拒收未知成員（4.1）。
- **不做換算工具**：作者現在是我們自己（使用者 Q2 的話），表加公式夠用；Godot、avian、Jolt 也沒有。
- **表和出貨值對得上**：6.2 `[pvp-final-movement]` 加一案——出貨的角色＋出貨的世界，跳到 0.6 m（容差內）。

### 4.2 digest

| digest | 收什麼 | 改什麼 |
|---|---|---|
| `characterDigest`（`ContentHash.cpp:196-214`） | 加 `MovementAbility` 的每個值（含沒有作用的 `sprint_speed_scale`：它在 `rulesDigest` 時也收，改了照樣被發現） | 版本字串 `character/N` 加一（#410 也加一；誰後合誰再加一，見第 8 節） |
| `rulesDigest`（`world/Rules.hpp:131-136`） | `MovementRules` 只收 `gravity`、`holdJump` | tag `rules/6` → `rules/7` |

兩邊都已經被 Client 拿來和 Match 比（`MatchInfo::characterDigest`、`rulesDigest`，不符時 `MismatchKind::Character`／`Rules`，`PvpWorld.cpp:1077-1110`），所以 wire 不用加欄位。行為的變化：Client 的角色走速和 Match 不同，以前報 `Rules`，之後報 `Character`。

---

## 5. 格式、wire、版本的變更表

| 對象 | 改前 | 改後 |
|---|---|---|
| `character.json` | version 3，沒有 `movement` | version 4，選填 `movement{movement_speed, crouch_speed_scale, jump_speed, sprint_speed_scale}` |
| `rules/movement_rules.json` | version 3，六個值，不拒收未知成員 | version 4，`gravity`（選填）、`hold_jump`（必填），拒收未知成員 |
| `characterDigest` | `character/3`（#410 合併後 `character/4`） | 加一，加收角色能力 |
| `rulesDigest` | tag `rules/6` | tag `rules/7`，`movement` 少四個值 |
| `MatchInfo`、`MatchInfoCodec` | — | **不變** |
| `PlayerInput`、協議、Gateway、Go 服務、存檔 | — | **不變** |
| `asset_catalog.json`、`rules/rules.json`、`plays/`、`team_rules/` | — | **不變** |
| 權威 digest（判定資料） | — | **不變**（`GameRules`、`MatchInfo` 的 `HashValue` 是空的，`PvpWorld.cpp:133-134`；模擬的數值逐位元相同，6.1） |

---

## 6. 判定與突變

### 6.1 A/B（改判定的檢證的主證據）

| 組 | 改前（gyo2 `6f95a527`） | 改後 | 判定 |
|---|---|---|---|
| (a) | 多人＋`survival`＠`pvp_corners_v1` | 同 | 一般與 `--report` 兩份輸出逐位元相同 |
| (b′) | 多人＋`survival`＠`pvp_training_v1` | 同 | 同上 |

用 #422 第 0 步的腳本（`CorePvpScript` 指定 arena 與隊伍規則）。證據放主 checkout `build/evidence/gyo2-movement-split/ab/`。

- **跳躍改用速度（Q1 B）後的逐位元**：現在的起跳速度是 float 的 `std::sqrt(2 * 18.0F * 0.6F)`＝`4.64758015F`；十進位 `4.64758` 讀成 float 就是這個值（本份用 IEEE float32 算過：`2 × 18 × 0.6` → `21.6000004`，開根號 → `4.64758015`，`4.64758` 往返相同）。A/B 會實際驗；不同就停（6.5）。
- 這一組腳本有跳躍、蹲下、落地，所以三個值的搬動都會被它碰到。沒有：低重力、不同角色——那是新行為的單元測試（6.2）。

### 6.2 新的、改的測試（本機＋L1 三平台）

| 測試 | 判定 |
|---|---|
| sim `[pvp-movement-ability-read]`（新） | `character.json` v4 的 `movement` 讀到四個值；缺 `movement` 或缺某值 → 預設；非有限正數、`crouch_speed_scale` > 1、`sprint_speed_scale` > 3、未知成員（含 `jump_height`）→ 讀取失敗；`crouch_speed_scale` 1、`sprint_speed_scale` 3 可以；version 3 → 讀取失敗 |
| sim `[pvp-movement-rules-v4]`（改，原 `RulesTests.cpp:132-169`） | v4 只讀 `gravity`、`hold_jump`；帶 `movement_speed`、`jump_height`、`sprint_speed_scale` 等舊成員 → 讀取失敗；version 3 → 讀取失敗 |
| world `[pvp-final-movement]`（新） | 速度、蹲下倍率、起跳速度來自角色；重力來自世界。同一個起跳速度 4，重力 8 跳到 1.0、重力 16 跳到 0.5（「跳多高由世界決定」）。出貨的角色＋出貨的世界跳到 0.6 m（4.3 的表對得上） |
| world `[pvp-character-digest-movement]`（新） | 改角色的 `movement_speed`、`crouch_speed_scale`、`jump_speed`、`sprint_speed_scale` → `characterDigest` 變、`rulesDigest` 不變；改 `gravity`、`hold_jump` → 反過來 |
| world「rules digest 跟著每個規則值」（改，`RuleLayerTests.cpp:130-175`） | 拿掉 `movement_speed`、`jump_height`、`crouch_speed_scale` 三個案（搬到上一列）；`gravity`、`hold_jump` 的案留 |
| world `[pvp-character-mismatch]`（加一案，`WorldTests.cpp:499` 旁） | Client 的角色走速和 Match 不同 → `MismatchKind::Character`（改前同樣的差異是 `Rules`） |
| 既有的跳躍高度、落下、落地傷害、蹲姿與速度的測試（`RulesTests.cpp:35-130`） | 改成給 `sim::Movement`（最後值）；判定的數值不變 |
| `ArenaTests.cpp:217` | 舊 arena 帶 `movement_speed` 被拒：不受影響，不改 |

### 6.3 改判定的檢證（改了判定的那幾條）

- **守的性質**：「作者改了走速、跳躍、蹲下倍率，Client 與 Match 不一致時會被發現」。
- **緩的面**：`rulesDigest` 不再因這三個值改變（`RuleLayerTests.cpp:171-175` 的三個案拿掉）。
- **緊的面**：`characterDigest` 開始因它們改變（`[pvp-character-digest-movement]`），`[pvp-character-mismatch]` 加的那一案驗到端對端。`sprint_speed_scale` 現在 `rulesDigest` 收、但沒有測試盯著；搬後由 `[pvp-character-digest-movement]` 盯（多一個面，不算緩）。
- **緩掉的性質由誰守**：同一個「不一致會被發現」改由 `characterDigest` 守，Client 本來就比它（`PvpWorld.cpp:1094`）。證據：上兩條測試與突變 M2。

### 6.4 相關突變（D184：新的，和 `find` 落在改動範圍內的）

| # | 突變 | 期望被誰殺 |
|---|---|---|
| M1 | `FinalMovement` 的速度改用預設、不讀角色 | `[pvp-final-movement]` |
| M2 | `CharacterDigest` 不收 `movement` 的某一個值（逐值一條，四條，含 `sprint_speed_scale`） | `[pvp-character-digest-movement]` |
| M3 | `HashValue(MovementRules)` 不收 `gravity` | `[pvp-character-digest-movement]`（反向那半）、`RuleLayerTests.cpp:130` 的 gravity 案 |
| M4 | `ParseMovementRules` 拿掉 `OnlyMembers` | `[pvp-movement-rules-v4]` |
| M5 | `character.json` 的 version 檢查放過 3 | `[pvp-movement-ability-read]` |
| M6 | 蹲下不乘 `crouch_speed_scale` | 既有 `MoveSpeed` 測試 |
| M7 | 起跳速度改回由重力與一個固定高度算（`sqrt(2 × gravity × 0.6)`） | `[pvp-final-movement]`（重力 8／16 那兩案） |
| M9 | `sprint_speed_scale` 的上限檢查拿掉 | `[pvp-movement-ability-read]` |
| M8 | `LandingDamage` 讀到角色以外的重力（例：常數 18） | 既有 `[pvp-landing-gravity]`（`RulesTests.cpp:91`） |
| — | `mutations.json` 既有的 `movement_speed`、`jump_height` 兩條（`:4483`、`:4496`）改 `find` 指到新的讀檔 | 原本殺它們的測試搬家後仍殺 |

### 6.5 停止條件

- A/B 任一組不是逐位元相同 → 停（拆分不該改任何一局）。
- 要改 `engine/**` → 停（本份前提是 Engine 不改）。
- 要動 `plays/`、`team_rules/`、`rules/rules.json` → 停。
- 要把角色能力做成每個實體的 Component 才接得起來 → 停（那是多角色的 Feature，1.3 衝突點 1）。
- 要用相容層（例：規則檔留著舊欄位當預設、兩邊都讀取「誰有就用誰」）才做得下去 → 停，不自己選。
- #410 或 #404 先合進 gyo2，`ContentHash.cpp`、`CharacterRig` 衝突不只是 tag 編號 → 停下補宣告。
- 時間超過估計的 1.5 倍 → 停下回報。

---

## 7. 步驟

**一條線、一個 PR**（這份宣告的 draft PR 接著放實作）。

```
v8-arch-gyo2-movement-split（一個 PR，開向 gyo2）
├─ 第 0 步｜Opus/low   ｜下段｜在 gyo2 上用 #422 的腳本存 (a)、(b′) 改前輸出
├─ 第 1 步｜Opus/high  ｜上段｜MovementAbility、MovementRules v4、FinalMovement、兩個 digest、資料檔、測試
└─ 第 2 步｜Opus/medium｜下段｜A/B、相關突變、文件同步、dev_log；設計審查 Opus/high、純淨 Code Review Fable/high
```

| 步 | 內容 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 |
|---|---|---|---|---|---|
| 0 | 第 6.1 的改前輸出 | 下段（跑既有腳本、存檔；ギアボックスの low） | Opus／low | — | — |
| 1 | 第 3、4 節；第 6.2 的測試 | **上段**：資料格式（`character.json`、`movement_rules.json` 升版）、digest 的組成 | Opus／high | Opus／high（設計審查） | Opus／high |
| 2 | 第 6.1、6.4；文件（`docs/object_fps_pvp/assets.zh-Hant.md` 第 2 節目錄樹裡 `character.json` 與 `rules/` 那兩行、新的一節「角色的移動能力」（4.3）、`world/Rules.hpp` 開頭的種類說明）；dev_log；設計審查（Opus／high，唯讀）；純淨 Code Review（Fable／high，只給 git 範圍） | 下段（執行與紀錄）；檢驗的是上段成果，檢證者不用小模型 | Opus／medium | — | Opus／high |

- 模型都不超過主會話（Opus）；Fable 只在純淨 Code Review（navigator，不另問）。
- 預計時間（推定）：第 0 步 0.5～1 h；第 1 步 4～6 h；第 2 步 3～4 h。合計約 7.5～11 h。
- 只用本機 macOS 與 L1 三平台（draft PR 上手動 dispatch）；不用 Linux 主機、不用 Windows 實機。
- 動工前先 fetch＋merge gyo2（不 rebase）。

---

## 8. 牽動清單：進行中的 PR／卡

| PR／卡 | 碰到什麼 | 怎麼辦 |
|---|---|---|
| #410 第三人稱持握（draft） | `CharacterRig`、`ContentHash.cpp`；`CharacterDigest` tag `character/3` → `/4` | 後合的那一個 merge gyo2 後把 tag 再加一；兩邊加的欄位不同，不是結構衝突 |
| #404 存檔（draft，正在 merge gyo2） | `ContentHash.hpp／.cpp`；`plays/multi.json` 的 `seat` | 本卡不動 `plays/`；`ContentHash` 是各加各的函式，merge 時照合 |
| I4（#413、#415）、商人（#411） | `FinalStats` 之後會加物品修正 | 3.1 已留位置（角色基準 → 物品修正 → 和世界合算）；不衝突 |
| 技能研究 #374（擱著） | `double_jump`、`sprint_boost` 會改角色能力 | 走 `FinalMovement`；`sprint_boost` 要等衝刺本身，那時改的是角色的 `sprint_speed_scale`（Q2 B） |
| 地圖 mesh 轉化（〈機制層總覽〉，未排） | 斜面出現後 `kGroundNormalY` 有作用 | 那一批把它搬到角色能力（2.3 第一列） |
| 安全屋「不受傷」、場地規則（#421 T） | 場地層 | 判準 3：「換地方就不同」的移動值（例：低重力區）歸場地或 scene，不歸這兩邊 |

---

## 9. 要使用者決定的點（修訂 1：兩題都已答）

答案（HANDOFF `v8-arch-gyo2-movement-sound-q`，2026-12-04，side chat 轉主會話；是題目的答案，不是動工前核准）：

- **Q1：B**（照推薦）。原話：「選B，可以給作者一個examples 來做參考，或者有一些預制參數。」→ 本文照 B 寫；範例與預設參數見 4.3。
- **Q2：B**（不採推薦的 A）。原話：「B，這個未來需要使用的，目前作者就是我們自己。下一個」→ `sprint_speed_scale` 搬到角色資料，照舊沒作用、不在本批接上行為（2.2、4.1）。

下表是當時問的原樣：

| Q | 問 | 選項 | 推薦與理由 |
|---|---|---|---|
| **Q1** | 角色的跳躍能力寫成「跳多高」還是「起跳速度」？例：之後有一張重力只有一半的地圖，偵察兵在那裡跳多高？ | **(A) 跳多高**（`jump_height` 0.6）：角色在任何重力下都跳 0.6 m，起跳速度由合算用 `sqrt(2 g h)` 反推<br>**(B) 起跳速度**（`jump_speed` 4.64758）：角色的腿力固定，重力一半就跳到 1.2 m；跳多高＝腿力和世界合出來的 | **(B)**。機制：使用者的比喻「我的能力＋世界的限制」——(A) 讓世界的重力完全管不到跳多高，世界那一邊只剩落下的快慢，「跳多高」其實沒分到兩邊。別家：avian `JumpImpulse`（`dynamic_character_3d/plugin.rs:50`）、Godot `JUMP_VELOCITY`（`basic_movement.gd:7`）、Jolt `sJumpSpeed`（`CharacterBaseTest.h:79`）、Unreal `JumpZVelocity`（未確認）都用速度。取捨：地圖作者想的是「台子多高跳得上去」，(B) 要換算（現在 4.64758 ↔ 0.6 m，重力 18）；改重力會連帶改所有台子能不能上，(A) 不會。A/B：兩者都能逐位元相同（6.1） |
| **Q2** | `sprint_speed_scale`（1.0，沒有任何程式用它）怎麼辦？ | **(A) 刪除**：衝刺做的那一批再加（那時才知道它是倍率還是一個速度、放角色哪裡）<br>**(B) 搬到角色**，照舊沒有作用 | **(A)**。機制：AGENTS §2.2「先問該不該存在」；它讀了、進 digest、卻沒有作用，作者改了不會有反應。取捨：#379 P11 當時「原樣搬過來」是為了不擴大那張卡的範圍；本卡本來就要改這張表的格式（升 version 4），刪它不多花成本。之後做衝刺時多一個欄位 |

不列成問題、自己判的（判準與別家都寫在上面，主會話可推翻）：`hold_jump` 留共通規則（2.2）；寫死的十項這一版都不搬（2.3，沒有作用的值不新加進資料）；角色能力照 `body`、`stats` 放 `GameRules` 的一份複本、不做每實體 Component（1.3）；世界那邊的種類名 `movement` 不改（4.1）；`movement` 的各值選填、有預設（4.1，照 `body`）。修訂 1 新增：範例與預設參數放「程式預設值＋出貨的 `character.json`＋`assets.zh-Hant.md` 的換算表」、不放資料檔註解、不做換算工具（4.3）；`sprint_speed_scale` 不進 `FinalMovement`（3.1）。

---

## 10. 沒查到、未確認的

- Unreal（`MaxWalkSpeed` 在 `UCharacterMovementComponent`、重力在 `AWorldSettings`、`GetGravityZ` × `GravityScale`）：憑記憶，本機沒有源碼。
- Source 的 `gamemovement.cpp`（`sv_gravity` 等 ConVar、`MaxSpeed()`、實體重力倍率）：本機 `source-sdk-2013-files` 只取了 6 個怪物相關的檔，沒有它；未下載（任務卡：不下載新東西）。
- `bevy_tnua`：本機沒有。
- Unreal 的 `JumpZVelocity` 預設值放在建構子（4.3 的表）：憑記憶。
- 跳躍改用速度後的逐位元：只在本機用 IEEE float32 算過，實作時由 A/B 實際驗（三平台的 L1 也跑既有的跳躍高度測試）。
