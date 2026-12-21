<!-- batch: v2-anim-inventory-research -->
# 骨骼動畫需求盤點：研究（`v8-research-anim-inventory`）

2026-12-03。Owner：研究卡（GYO2 重建主會話開出）。使用者原話：「開一張研究卡，看一下我們現在需要什麼骨骼動畫。把研究成果做成列表。」

**讀過的程式**：`gyo2` `cbb59c976`。開著的 PR 讀它們的分支頭：#384 `87b6a43fa`、#397 `67caef0db`、#410 `debf5d194`、#411 `21a5b17ad`、#412 `0ef804e64`、#414 `ce824fe24`、#416 `c6c5ef867`、#421 `94f181f3a`、#422 `5ec3ce7ef`。已合併的研究 #380、#409、#363 照 `gyo2` 上的檔。

**只研究**：不改程式、不下載素材。FBX 的片段名用 `strings` 從檔案抽 `Armature|` 開頭的名字（和 #409 第 7 節同一個做法），沒有用 loader 逐一確認長度。

**修訂 1（2026-12-03）**：記下使用者對 Q1–Q5 的決定（HANDOFF `v8-research-anim-inventory-q1-q5`，第 7 節）。列表裡相關的列（T8、T11、T12、T15、T16、M1～M8、N1～N3）、第 0、4、5 節跟著改。

**修訂 2（2026-12-03）**：加上使用者對 Q5 的補充「雖然怪物是方塊，但是要有的機能也要有，只不過沒有動畫和模型。」（同一條 HANDOFF，`gyo2` `13f91c255`）：第 0.2、2.5、7 節。

---

## 0. 結論先講

### 0.1 用遊戲的例子

小林進訓練圖。手上沒槍：第一人稱看到兩個拳頭護臉，左鍵打出一拳；對手在第三人稱看到他擺拳擊架式、打刺拳或直拳。撿起射釘槍，按 `2` 換 AK：第一人稱播射釘槍的收槍、AK 的拔槍；第三人稱的上半身從射釘槍的持槍姿勢混到「放下」，再混到 AK 的持槍姿勢。他往左側移，對手看到的是「往前走的腿」橫著滑過去——現在沒有側移的片段。

到了安全屋，牆邊的商人現在是一個盒子；全員開門後播一段出發的過場，鏡頭是 Blender 做的相機動畫。正式地圖的怪物，每一種要有自己的待機、移動、攻擊、受擊、死亡。

### 0.2 結論

- **訓練圖（P1）要的片段，素材上只缺兩樣**：拳頭的第一人稱三段（`Fists_FPS_Idle`、`Punch_L`、`Punch_R`，使用者在 Blender 做，#397 E1），以及 AK 的第三人稱靜止持槍姿勢（使用者做，#409 T2；在那之前 AK 借手槍的片段）。拳擊架式由 #410 從 UAL1 烘出來，是佔位。其餘都已經在 repo 裡（UAL1 的 16 個、Nailer 的 5 個、#384 分支上 AK 的 6 個）。
- **品質上的缺口，使用者已定做法（第 7 節）**：側移、後退做 8 方向移動混合（Q1 A），依部位的受擊照 DOOM 3 的退路（Q2 A），死亡做多段片段、不做 ragdoll（Q3 A）；Q1、Q3 的素材由使用者準備。原地轉身、衝刺（`Sprint_Loop` 有素材但沒接，`sprint_speed_scale` 現在是 1.0）仍沒有排。
- **安全屋（P2）**：商人維持盒子、不做模型與動畫（Q4 B）；功能要有「按 E 交流，再打開交易頁」，已轉 #411。出發過場的相機動畫（#416 Q4 B 的 `model-node-track` 批）。門是 `Transform` 轉動，不用骨骼片段。
- **正式地圖（P3）**：怪物照 #412 U1 A，每個種類自己帶片段集。最小集＝待機、移動、近戰攻擊、受擊、死亡（Source、DOOM 3 都是這個底，第 3 節）。使用者定先用方塊佔位、之後給模型與動畫替換（Q5），所以怪物系統一開始就不能假設人形骨架；功能（移動、攻擊、受擊、部位、死亡、掉落）照做，缺的只有動畫和模型（Q5 的補充）；已轉 #412。
- **要 Engine 機制才做得到的，P1 一個都沒有**。model 已經有取樣、逐骨權重混合、additive、事件、two-bone IK、retarget（`engine/modules/model/include/engine/model/Animation.hpp:46-121`）。要 Engine 的只剩過場的相機（節點）動畫軌（P2，已排成 #416 的 `model-node-track`）。ragdoll 照 Q3 A 不做。root motion 現在用不到（UAL 只放了沒有 root motion 的 Standard 版），用到時作者讀得到片段的 track（`ModelData.hpp:137-153`），不一定要 Engine（第 4 節）。

### 0.3 數量摘要

| 對象 | 列出 | 已有 | 素材有、沒接 | 佔位 | 缺 | 不要／不是片段 | 最先要的（P1） |
|---|---|---|---|---|---|---|---|
| 第一人稱手臂（每把武器） | 19 | 10（Nailer 5、AK 5〔#384 分支〕） | 1（AK `Charge`） | 0 | 7（拳頭 3＝P1；空彈匣換彈等 4＝沒有宣告） | 1（拳頭拔收） | 拳頭 3 段 |
| 第三人稱玩家身體 | 37 | 16 | 6（衝刺、互動 5 種） | 6（拳擊架式 4、AK 持槍 2） | 6（側移與後退〔Q1，使用者備素材〕、蹲移、轉身、依部位受擊〔Q2〕、多種死亡〔Q3，使用者找素材〕、左手 IK 的握點） | 3 | AK 靜止持槍姿勢（換掉佔位）；左手 IK 與依部位受擊在 P1 後段 |
| 武器本身 | 3 | 1（零件動作已含在手臂片段） | 1（`Charge`，同上一列） | 0 | 0 | 1 | — |
| NPC | 3 | 0 | 0 | 0 | 0 | 3（Q4 B：維持盒子） | — |
| 怪物（每個種類） | 8 | 0 | 0 | 0 | 8（Q5：先用方塊佔位，使用者之後給模型與動畫） | 0 | —（P3） |
| 過場 | 3 | 0 | 0 | 0 | 2 | 1（門不用骨骼） | —（P2） |

數法照第 2 節的列；「已有」包括開著的 PR 分支上的檔。「缺」裡標「—」優先的，是沒有任何宣告要、列出來讓使用者看見的。

---

## 1. 現況

### 1.1 骨架與片段檔

| 檔 | 骨架 | 片段 | 誰在用 | 程式位置 |
|---|---|---|---|---|
| `assets/object_fps_pvp/animations/ual_mannequin/UAL1_Standard.fbx`（catalog `object_fps_pvp.model.animation.ual1_mannequin`，`meshes`／`textures` 關） | UAL mannequin（`Armature`，`pelvis`、`spine_01`…，Unreal 式命名） | 約 45 段（第 1.2 節） | 第三人稱玩家身體的 16 個 role | `characters/player/animations.animset.json`；`games/object_fps_pvp/src/character/CharacterRig.cpp:29-31`（`kClipNames`）、`:210-233`（只准一個片段庫、`BindByName`＋`Retarget`） |
| `animations/ual_mannequin/UAL2_Standard.fbx`（`…ual2_mannequin`） | 同上 | 約 45 段 | **沒有人用**（HANDOFF `v8-arch-gyo2-ual2-standard`：「用哪些片段之後的批定」） | catalog 有列，animset 沒有指到 |
| `characters/player/models/Player_V20.fbx` | 玩家身體（節點名和 UAL 相同，`character.json` 的 `animation_binding` 以 `compatible_reference_pose`、`translation_scale` 0.3125、略過 `Mannequin` 節點 retarget） | 無 | 第三人稱的身體、hitbox（`hitbox.json` 掛在 `Head`、`spine_*`、`pelvis`、腿） | `CharacterRig.hpp:57-82` |
| `characters/player/arms/models/Arms.fbx` | 手臂骨架（`Armature`→`Mark23_Root`，53 根；來源未確認，`LICENSES/SOURCES.zh-Hant.md:15`） | 無（U1 (a)：手臂檔只帶骨架與網格） | 第一人稱的手臂 | `nailer_v2_viewmodel.json` 的 `arms_model_asset_id` |
| `weapons/nailer_v2/viewmodel/animations/Nailer_FPS_{Idle,Shoot,Reload,Draw,Hide}.fbx` | 手臂骨架＋槍的節點（`main_j`、`Mag_j`…） | 各 1 段 | 第一人稱 Nailer | `viewmodel.animset.json`；`games/object_fps_pvp/src/client/ClientWorld.cpp:2623-2628`（載入，`Idle` 設 `Loop`）、`:960-973`（`ViewmodelClipAt`：換彈 → 開槍 → 新命的 `Draw` → `Idle`）、`:1016`（取樣） |
| `weapons/nailer_v2/viewmodel/viewmodel.anim_events.json` | — | `Reload` 1.887 s 的 `magazine_in` | 換彈聲 | `ClientWorld.cpp:1052-1059`（現在是手寫的時間比較，#363 G4 要改成 `CrossedEvents`） |
| `weapons/nailer_v2/world/models/Nailer_TPS.fbx` | 剛體 | 無 | 第三人稱的槍，掛在 `hand_r`（`presentation.json` 的 `weapon`） | `CharacterRig.hpp:80-81`、`:106-107` |
| #384 分支：`weapons/patchwood_ak/viewmodel/animations/Patchwood_AK_{Idle,Shoot,Reload,Draw,Hide,Charge}.fbx` | 手臂骨架＋槍（61 節點）；`Charge` 只有槍的 7 個節點 | 各 1 段（`Idle` 4.958 s、`Draw` 0.792 s、`Hide` 0.792 s、`Shoot` 0.458 s、`Reload` 3.417 s、`Charge` 0.533 s；#384 宣告第 3.1 節） | 第一人稱 AK；`Charge` 放進 repo 不播（K1，`v8-arch-gyo2-weapon-switch-k`） | #384 的 `viewmodel.animset.json` 只列五個 |

**gyo2 上的 `Hide`**：Nailer 的 `Hide` 已載入（`ClientWorld.cpp:2627`），但 `ViewmodelClipAt` 沒有收槍的分支，現在不播；#384 合併後才接上。

### 1.2 片段庫裡有什麼、沒什麼

- **UAL1**：`Idle_Loop`、`Walk_Loop`、`Walk_Formal_Loop`、`Jog_Fwd_Loop`、`Sprint_Loop`、`Crouch_Idle_Loop`、`Crouch_Fwd_Loop`、`Jump_{Start,Loop,Land}`、`Roll`、`Death01`、`Hit_Chest`、`Hit_Head`、`Pistol_{Idle_Loop,Aim_Up,Aim_Neutral,Aim_Down,Shoot,Reload}`、`Punch_Jab`、`Punch_Cross`、`Sword_{Idle,Attack}`、`Interact`、`PickUp_Table`、`Push_Loop`、`Fixing_Kneeling`、`Idle_Talking_Loop`、`Idle_Torch_Loop`、`Sitting_*`、`Spell_Simple_*`、`Swim_*`、`Driving_Loop`、`Dance_Loop`、`A_TPose`。
- **UAL2**：`Hit_Knockback`、`Melee_Hook`(`_Rec`)、`OverhandThrow`、`Consume`、`Chest_Open`、`ClimbUp_1m`、`Slide_{Start,Loop,Exit}`、`NinjaJump_{Start,Idle_Loop,Land}`、`LayToIdle`、`Walk_Carry_Loop`、`Idle_FoldArms_Loop`、`Idle_Lantern_Loop`、`Idle_No_Loop`、`Idle_TalkingPhone_Loop`、`Idle_Rail_*`、`Yes`、`Zombie_{Idle_Loop,Walk_Fwd_Loop,Scratch}`、`Sword_*`、`Shield_*`、`Farm_*`、`TreeChopping_Loop`、`A_TPose`(`B`)。
- **兩個庫都沒有**：側移、後退、原地轉身、蹲著側移、步槍（雙手長槍）的任何片段、拳擊待機、依部位的受擊（手、腿）、多種死亡、怪物的四足或非人形。

### 1.3 第三人稱現在怎麼合成

`ComposeBody`（`CharacterRig.cpp:291` 起）：

- **死亡**：整副身體歸 `death`（`Clamp`）。
- **下半身**：跳的三段，或步態＝`idle` 混 `walk`／`jog`（`jogWeight` 依速度、`moveWeight` 依有沒有在動）；蹲時 `crouch_idle` 混 `crouch_move`。步態的相位是「走過的週期數」，**往後走時倒數**（`games/object_fps_pvp/src/sim/PlayerAnimation.cpp:115-119`：只看位移在視線方向的正負，側移時正負由微小分量決定，播的仍是前進的步態）。
- **上半身**（`upperMask`＝`spine_01` 與以下，`CharacterRig.cpp:241-244`）：`aim_neutral` 第 0 幀混 `aim_up`／`aim_down` 第 0 幀（依俯仰），再疊動作片段（受擊 ＞ 換彈 ＞ 開槍；`PlayerAnimation.cpp:165-180`）相對它第 0 幀的動作量。動作的跨度映到整段片段（`upperProgress`）。
- Match 每一步用同一套擺 hitbox（#397 宣告第 2.2 節），所以第三人稱片段會改判定、進 `CharacterDigest`。

---

## 2. 需求列表

欄位說明：

- **現況**：已有＝在 repo（含開著的 PR 分支）且有地方會播；佔位＝能播但不是最後的樣子（借別的片段、烘的替代品）；缺＝沒有素材或沒有接上。
- **分層**：下＝下半身（`upperMask` 以外）；上＝上半身（`upperMask`）；全＝整副身體；靜＝取第 0 幀當靜止姿勢；加＝疊「相對第 0 幀的動作量」（additive）；IK＝two-bone IK。
- **優先**：P1 訓練圖、P2 安全屋、P3 正式地圖（HANDOFF `v8-arch-gyo2-core-first-training-safehouse`）；「—」＝沒有任何宣告或決定要它（列出來是讓使用者看見，不算缺）。

### 2.1 第一人稱手臂（每把武器）

| # | 對象 | 片段名 | 用在哪（出處） | 現況 | 循環／一次 | 分層 | 優先 |
|---|---|---|---|---|---|---|---|
| F1 | Nailer | `Idle` | 待機（`ClientWorld.cpp:972`） | 已有 | 循環 | 整副手臂＋槍節點（不分層，照骨名複製局部值，#397 第 2.3 節） | P1 |
| F2 | Nailer | `Shoot` | 開槍（`:966-967`） | 已有 | 一次（原速） | 同上 | P1 |
| F3 | Nailer | `Reload` | 換彈，拉到 `reload_seconds`（`:962-964`）；事件 `magazine_in`（`viewmodel.anim_events.json`） | 已有 | 一次（拉伸） | 同上 | P1 |
| F4 | Nailer | `Draw` | 新命（`:969-970`）；#384 起也用在換槍，拉到 `draw_seconds` | 已有 | 一次 | 同上 | P1 |
| F5 | Nailer | `Hide` | 換槍的收槍（#384 第 4.3 節；`v8-arch-gyo2-weapon-model-draw-hide-emptyhand` (1)(2)） | 已有（gyo2 上載入未播，#384 接上） | 一次（拉伸） | 同上 | P1 |
| F6 | AK | `Idle` | 同 F1（#384） | 已有（#384 分支） | 循環 | 同上 | P1 |
| F7 | AK | `Shoot` | 同 F2；AK 是 `automatic`、冷卻 0.1 s，片段 0.458 s 會被下一發切掉 | 已有（#384 分支） | 一次 | 同上 | P1 |
| F8 | AK | `Reload` | 同 F3，3.417 s 壓到 2.0 s；事件 1.727 s | 已有（#384 分支） | 一次（拉伸） | 同上 | P1 |
| F9 | AK | `Draw` | 同 F4，0.792 s 壓到 0.6 s | 已有（#384 分支） | 一次（拉伸） | 同上 | P1 |
| F10 | AK | `Hide` | 同 F5，0.792 s 壓到 0.4 s | 已有（#384 分支） | 一次（拉伸） | 同上 | P1 |
| F11 | AK | `Charge` | 只有槍的節點；K1「之後空彈匣換彈可能用到」，這批不播（`v8-arch-gyo2-weapon-switch-k`） | 素材有、沒接（#384 分支） | 一次 | 只動槍的 7 個節點 | — |
| F12 | 拳頭 | `Fists_FPS_Idle`（`Armature\|Idle`） | 拳擊架式的待機（#397 第 4.7、4.7.1 節，E1；#409 Q5「拳擊的第一人稱我自己調」） | **缺**（使用者在 Blender 做） | 循環（約 1 s，末幀＝第 0 幀） | 手臂骨架 53 根不改 | P1 |
| F13 | 拳頭 | `Fists_FPS_Punch_L` | 出拳，和第三人稱同一個序號選左右（#397 第 4.6 節 D4 隨機、修訂 9 只選動畫） | **缺**（同上） | 一次（0.4～0.5 s，最遠在第 3～5 幀） | 同上 | P1 |
| F14 | 拳頭 | `Fists_FPS_Punch_R` | 同上 | **缺**（同上；只做得出一段時交一段也可以） | 一次 | 同上 | P1 |
| F15 | 拳頭 | 拔出、收起 | 不做：`draw_seconds`／`hide_seconds` 各 0.1 s，期間播待機（#397 H1） | 不要 | — | — | — |
| F16 | 每把槍 | 空彈匣換彈（reload empty） | 沒有宣告；AK 的 `Charge` 是候選素材（F11） | 缺 | 一次 | — | — |
| F17 | 每把槍 | 空扣扳機（dry fire） | 沒有宣告 | 缺 | 一次 | — | — |
| F18 | 每把槍 | 衝刺、走路的晃動 | 沒有宣告；衝刺倍率現在 1.0（`rules/movement_rules.json`）；許多遊戲用程序化晃動 | 缺 | 循環 | 加 | — |
| F19 | 每把槍 | 檢視（inspect）、瞄準鏡（ADS） | 遊戲沒有這兩個功能 | 缺 | — | — | — |

### 2.2 第三人稱玩家身體

**步態與身體（基本組，所有持握共用；#410 第 3.1 節：這些不能被武器覆寫）**

| # | 片段名（role → 片段） | 用在哪（出處） | 現況 | 循環／一次 | 分層 | 優先 |
|---|---|---|---|---|---|---|
| T1 | `walk` → `Walk_Loop` | 步態（`CharacterRig.cpp:319`） | 已有 | 循環（相位＝走過的週期） | 下（和 `idle`、`jog` 混） | P1 |
| T2 | `jog` → `Jog_Fwd_Loop` | 同上（`:320`） | 已有 | 循環 | 下 | P1 |
| T3 | `crouch_idle` → `Crouch_Idle_Loop` | 蹲（`:315`） | 已有 | 循環 | 下 | P1 |
| T4 | `crouch_move` → `Crouch_Fwd_Loop` | 蹲著走（`:316`） | 已有 | 循環 | 下 | P1 |
| T5 | `jump_start` → `Jump_Start` | 跳（`:309`；跨度 0.1 s） | 已有 | 一次（拉伸） | 下 | P1 |
| T6 | `jump_loop` → `Jump_Loop` | 空中（`:310`） | 已有 | 循環 | 下 | P1 |
| T7 | `jump_land` → `Jump_Land` | 落地（`:311`；跨度 0.1 s） | 已有 | 一次（拉伸） | 下 | P1 |
| T8 | `death` → `Death01` | 死亡（`:301-304`）；Q3 A 之後是多段死亡的其中一段（T16） | 已有 | 一次（`Clamp`） | 全 | P1 |
| T9 | `hit` → `Hit_Chest` | 受擊，頭以外（`PlayerAnimation.cpp:171`；跨度 1/3 s） | 已有 | 一次（拉伸） | 上・加 | P1 |
| T10 | `hit_head` → `Hit_Head` | 頭部受擊（同上） | 已有 | 一次（拉伸） | 上・加 | P1 |
| T11 | 8 方向移動：前、後、左、右與四個斜向，走、跑各一組 | **Q1 A（已定）**：做 8 方向移動混合（第 7 節）。現在側移播前進步態、後退倒播（第 1.3 節） | **缺**：使用者準備素材（UAL1／UAL2 都沒有） | 循環 | 下；依「移動方向相對 yaw」的 2D 混合（遊戲用 `Blend` 串接，第 3 節） | 未排（開卡時定；素材到了才能做） |
| T12 | 蹲著的 8 方向移動 | 使用者原話沒有分站、蹲；要不要一起做，開 T11 那一批時看使用者給的素材 | 缺 | 循環 | 下 | 未排（同 T11） |
| T13 | 原地轉身 | 沒有宣告。現在身體跟著 yaw 直接轉 | 缺 | 一次或循環 | 下 | — |
| T14 | 衝刺 → `Sprint_Loop` | 沒有宣告；衝刺倍率現在 1.0，速度超過 `jog_native_speed` 時 `jogWeight` 卡在 1 | 素材有、沒接 | 循環 | 下 | — |
| T15 | 依部位受擊（手、腿） | #363 G6 肢體傷害「Client 的受擊片段看部位的表現標籤」（`limb-damage-research.zh-Hant.md:111`、#412 第 2.2 節表）。**Q2 A（已定）**：照 DOOM 3，被打的部位有片段就播，沒有就退回 `hit` | 缺（UAL2 只有 `Hit_Knockback`）；沒有片段時退回 T9，所以不擋 G6 | 一次 | 上・加（腿可以是全） | P1 後段（跟 G6） |
| T16 | 多段死亡 | **Q3 A（已定）**：多段死亡片段，用已同步的值選一段（照揮拳的序號做法），不做 ragdoll | 缺：使用者找素材；現在只有 `Death01` | 一次 | 全 | 未排（素材到了再開） |

**持握組（#410 已核准、未實作；#409）**

| # | 持握 | 片段名（role → 片段） | 用在哪（出處） | 現況 | 循環／一次 | 分層 | 優先 |
|---|---|---|---|---|---|---|---|
| T17 | 基本組＝拳擊架式 | `idle` → `Boxing_Idle_Loop`（`characters/player/animations/boxing_guard.fbx`） | 空手的待機；下半身也取這一組的 `idle`（#410 第 3.4 節） | **佔位**：#410 第 1 步從 `Punch_Jab` 第 0 幀＋`Idle_Loop` 的呼吸烘出來；之後換付費動畫只換檔（Q2） | 循環 | 上（靜＋呼吸）；下 | P1 |
| T18 | 基本組 | `aim_neutral` → `Boxing_Aim_Neutral` | 俯仰的中間（#410 第 3.6 節） | **佔位**（同上） | 靜 | 上・靜 | P1 |
| T19 | 基本組 | `aim_up` → `Boxing_Aim_Up` | 往上看 | **佔位**（同上） | 靜 | 上・靜 | P1 |
| T20 | 基本組 | `aim_down` → `Boxing_Aim_Down` | 往下看 | **佔位**（同上） | 靜 | 上・靜 | P1 |
| T21 | 基本組 | `lowered` → `Idle_Loop` 第 0 幀 | 換槍的中間姿勢：收槍期間從舊組混到它，拔槍期間從它混到新組（#409 第 4.4 節，Q1） | 已有（素材）；接法 #410 實作 | 靜 | 上・靜（`Blend`） | P1 |
| T22 | 拳頭 | `shoot` → `[Punch_Jab, Punch_Cross]` | 出拳，序號＝`hash(Owner.userId, PlayerCombat.shots)`，兩段都拉到 0.5 s（#397 第 4.6 節） | 已有（UAL1） | 一次（拉伸） | 上・加 | P1 |
| T23 | 射釘槍 | `idle` → `Pistol_Idle_Loop` | 持槍待機（#410 第 3.1 節的覆寫表） | 已有 | 循環 | 上；下 | P1 |
| T24 | 射釘槍 | `aim_up`／`aim_neutral`／`aim_down` → `Pistol_Aim_*` | 俯仰 | 已有 | 靜 | 上・靜 | P1 |
| T25 | 射釘槍 | `shoot` → `Pistol_Shoot` | 開槍（跨度 `shot_seconds` 1/6 s） | 已有 | 一次（拉伸） | 上・加 | P1 |
| T26 | 射釘槍 | `reload` → `Pistol_Reload` | 換彈（跨度＝`reload_seconds`） | 已有 | 一次（拉伸） | 上・加 | P1 |
| T27 | AK | `idle`、`aim_*`（4 個 role） | 步槍的持槍姿勢 | **佔位**：先指 `Pistol_*`（Q3 A）；使用者做 AK 的**靜止**持槍姿勢 FBX 後只換指向（Q3 B、T2） | 循環／靜 | 上・靜 | P1 |
| T28 | AK | `shoot`、`reload` | 步槍的開槍、換彈 | **佔位**：借 `Pistol_Shoot`、`Pistol_Reload` 的動作量（#409 第 7 節） | 一次（拉伸） | 上・加 | —（真的步槍動作沒排） |
| T29 | AK | 左手握護木 | #363 G3 `v8-product-pvp-left-hand-ik`；D5 (b) Match 也跑 | 缺（不是片段：要每把武器的握點資料） | 每幀 | IK（混合之後、`ModelSpace` 之前，#410 第 9 節） | P1 後段（G3） |
| T30 | 每把武器 | 第三人稱的拔槍、收槍片段 | 不做：用 `lowered` 混（#409 Q1）；「有了拔收片段 → `lowered` 換成片段」記成 RC（#410 第 9 節） | 不要（現在） | 一次 | 上 | — |

**互動與其他（沒有任何宣告要身體動作）**

| # | 片段名 | 用在哪 | 現況 | 循環／一次 | 分層 | 優先 |
|---|---|---|---|---|---|---|
| T31 | 開門、按 E（`Interact`） | 門（#375）、商人（#411）、倉庫箱（#414）：現在按 E 身體不動 | 素材有（UAL1）、沒接 | 一次 | 上・加 | —（P2 可選） |
| T32 | 撿起（`PickUp_Table`） | 撿地上物品（I2） | 素材有、沒接 | 一次 | 上或全 | — |
| T33 | 開箱、搜屍（`Chest_Open`、`Fixing_Kneeling`） | I4 的翻找（`v8-arch-gyo2-inventory-u4-search-budget`） | 素材有、沒接 | 一次／循環 | 全 | —（P3 可選） |
| T34 | 使用消耗品（`Consume`） | 沒有消耗品的功能 | 素材有 | 一次 | 上 | — |
| T35 | 二段跳、滑鏟等技能（`NinjaJump_*`、`Slide_*`） | 技能研究 #374 擱著（`v8-arch-gyo2-skill-cutscene-research-held`） | 素材有 | — | 下或全 | — |
| T36 | 手臂的命中形狀 | #363 G6：擺在 IK 之後的姿勢上 | 不是片段（形狀） | — | — | P1 後段（G6） |
| T37 | 頭跟著看的方向（look-at） | 沒有宣告；現在頭由 `aim_*` 的俯仰帶動 | 不要（現在） | — | — | — |

### 2.3 武器本身

| # | 對象 | 片段名 | 用在哪 | 現況 | 循環／一次 | 分層 | 優先 |
|---|---|---|---|---|---|---|---|
| W1 | AK | `Charge`（拉機柄） | 同 F11 | 素材有、沒接 | 一次 | 只動槍的節點 | — |
| W2 | 第一人稱的槍零件 | 彈匣、滑套等 | 已經在每段手臂片段裡（`main_j`、`Mag_j`、`side_j` 是同一副骨架的節點，#397 第 4.7.1 節） | 已有（含在 F1～F10） | — | — | — |
| W3 | 第三人稱的槍 | 換彈時彈匣、開槍時滑套 | 沒有宣告；第三人稱的槍是剛體，掛 `hand_r`（`presentation.json`） | 不要（現在） | — | — | — |

### 2.4 NPC

| # | 對象 | 片段名 | 用在哪 | 現況 | 循環／一次 | 分層 | 優先 |
|---|---|---|---|---|---|---|---|
| N1 | 商人 | 模型＋骨架 | 安全屋的商人畫成盒子（#411 宣告第 4.1 節）。**Q4 B（已定）**：外觀維持盒子，不做佔位模型 | 不要（現在） | — | — | — |
| N2 | 商人 | 待機 | 同上：Q4 B 不做動畫 | 不要（現在） | — | — | — |
| N3 | 商人 | 說話 | 同上。對話這個**功能**要有：按 E 和商人交流，再打開交易頁（Q4 的原話，已轉 #411）；身體不動 | 不要（現在） | — | — | — |

任務白板、倉庫箱、門：不用骨骼片段（門照 `DoorState` 轉 `Transform`，`interact-door-declaration.zh-Hant.md:203`）。

### 2.5 怪物（#412；U1 A：片段集跟種類走）

#412 第 2.2 節：片段集現在是人形玩家的 16 個、都必填（`CharacterRig.hpp:36-39`），M1 要把它改成「每個種類宣告自己的片段集」。下表是「每個種類」最少要的，數量 × 種類數。

**Q5（已定，第 7 節）**：先用方塊佔位，之後使用者給替換用的模型與動畫。所以下表每一列現在都是「缺，等使用者給」，UAL2 的 `Zombie_*` 不當替代品；怪物系統一開始就不能假設人形骨架（片段集、骨架、部位都是種類的資料，方塊這一種沒有骨架也要能跑）。已轉 #412。

**Q5 的補充（同日）**：「補充：雖然怪物是方塊，但是要有的機能也要有，只不過沒有動畫和模型。」所以下表的片段缺著，**不擋功能**：移動、攻擊、受擊、部位、死亡、掉落照 #412 的 M1～M4 做，只是畫面上是一個方塊、不播片段。和 Q4 的商人同一個做法（盒子外觀、功能照做）。

本卡的推論（未經使用者確認，給 #412 判）：方塊沒有骨頭，所以「部位」的形狀要能不掛在骨頭上定義。現在玩家的 `hitbox.json` 每個形狀都掛在骨頭上（`bone`、`from`／`to`）。

| # | 片段（每種一份） | 用在哪（出處） | 現況 | 循環／一次 | 分層 | 優先 |
|---|---|---|---|---|---|---|
| M1 | 待機 | M1 生成、M2 巡邏與睡著（#412 第 9 節） | 缺（方塊佔位，使用者之後給） | 循環 | 全 | P3 |
| M2 | 移動：走 | M1／M2（第 2.2.4 節：種類選移動方式） | 缺（同上） | 循環 | 全或下 | P3 |
| M3 | 移動：第二種（跑、爬、飛…） | M1「至少走以外再一種，驗證不是人形專用」 | 缺（同上） | 循環 | 全 | P3 |
| M4 | 近戰攻擊 | M2「直線移動與近戰」；例子裡的撲咬（第 0 節） | 缺（同上） | 一次 | 全或上 | P3 |
| M5 | 受擊（通用） | M1「被打」；DOOM 3 `pain`、Source `ACT_SMALL_FLINCH`（第 3 節） | 缺（同上） | 一次 | 上・加 | P3 |
| M6 | 受擊（依部位） | #412 第 2.2 節：看部位的表現標籤；Q2 A 照 DOOM 3「`pain_<部位>`，缺了退回」，和玩家同一條規則 | 缺（同上；有退路） | 一次 | 上・加 | —（可選） |
| M7 | 死亡 | M1「死亡」→ M4 屍體；Q3 A：片段、不做 ragdoll | 缺（同上） | 一次 | 全 | P3 |
| M8 | 拿武器的怪物（掠奪者）、Boss | M5（#412 第 9.1 節） | 未定；掠奪者用不用玩家的身體，等使用者給的素材 | — | — | P3 後段 |

### 2.6 過場（#416）

| # | 片段 | 用在哪 | 現況 | 循環／一次 | 分層 | 優先 |
|---|---|---|---|---|---|---|
| C1 | 安全屋出發的相機動畫（Blender FBX 的相機節點） | Q6 A 第一個用例；Q4 B「key＋Blender 的 FBX 相機動畫，多一批 `model-node-track`」（#416 宣告 Q4、Q6、第 6.9 節） | 缺 | 一次 | 節點動畫（不是蒙皮） | P2（等 S1） |
| C2 | 過場裡的門打開 | 同上：門的 `Transform` 曲線軌，或門的 model 片段，產品批照 S1 的門選（第 6.9 節） | 不要骨骼（現在的門是轉 `Transform`） | 一次 | — | P2 |
| C3 | 撤離登機等角色動作 | 研究 #373 的例子；撤離屬正式地圖，Q6 已改用例 | 缺 | 一次 | 全（遊戲讀 `TimelineSegment` 自己取樣，D1） | P3 |

---

## 3. 別家的最小片段集與分法

讀的源碼都在 `~/Code/GitHome`（路徑從各 repo 的根算起）。本機的 Source SDK 2013 只有 6 個檔、DOOM 3 只有 5 個（#412 下載的那批），**玩家與武器的 activity 表、`multiplayer_animstate.cpp`、weapon script 都不在本機**，所以 Source 玩家的 `ACT_MP_*`、第一人稱 `ACT_VM_*`、9 向移動的片段數**沒有源碼證據**，不引用。

| 家 | 片段集怎麼定 | 分層／遮罩 | additive | 移動方向、瞄準 | IK | root motion | 事件 |
|---|---|---|---|---|---|---|---|
| **Bevy**（主參考） | 範例只有狐狸的 Idle／Walk／Run（`examples/animation/blend_graph.rs:45-49`）；沒有 FPS 的例子 | 每個節點一個 `u64` mask，mask group 是一組骨頭（`crates/bevy_animation/src/graph.rs:82-90`）；範例分頭、四腿、尾 6 組（`examples/animation/animation_masks.rs:20-25`） | `Add` 節點，註解的例子就是「跑步時疊攻擊」（`graph.rs:226-238`） | 只有手動調 `Blend` 權重（正規化，`:220-224`）；沒有 blend space | **沒有**（`crates/`、`examples/` 搜 `root_motion`、`two_bone`、`inverse kinematic` 零筆） | **沒有** | `add_event_to_target`（`examples/animation/animated_mesh_events.rs:170-173`） |
| **Godot** | Engine 不規定片段集，只給節點 | 每個節點的 filter：PASS／STOP／BLEND（`scene/animation/animation_tree.h:73-86`） | `Add2`／`Add3`、`OneShot` 的 `MIX_MODE_ADD`（`animation_blend_tree.h:139-164`） | `BlendSpace1D`、`BlendSpace2D`（三角剖分，`animation_blend_space_2d.h:43-45`） | `TwoBoneIK3D`（`scene/3d/two_bone_ik_3d.h:35`）、FABRIK、CCD、`LookAtModifier3D` | `root_motion_track`（`scene/animation/animation_mixer.h:332`、`:443`） | method／audio 軌道 |
| **Source**（NPC，本機有的檔） | NPC 的底：`ACT_IDLE`、`ACT_WALK`、`ACT_RUN`、轉身、攻擊、`ACT_SMALL_FLINCH`、`ACT_DIERAGDOLL`（`src/game/server/hl2/npc_headcrab.cpp:336`、`:341`、`:1934`；`npc_strider.cpp:701`）；怪物另補自己的（headcrab 的跳、鑽地，`npc_headcrab.cpp:169-182`） | gesture 層疊在 activity 上（`npc_strider.cpp:3148`） | flinch 依 hitgroup，每種有全身版與 gesture 疊加版（`src/game/server/ai_basenpc.cpp:435-485`） | pose parameter `aim_pitch`、`aim_yaw`、`move_yaw`（`ai_basenpc.cpp:2613-2615`） | — | — | `HandleAnimEvent`：換彈、拔收、腳步（`ai_basenpc.cpp:8131`） |
| **Source**（武器） | **一套身體給所有武器**：`TranslateActivity` → 武器的轉譯表把通用 activity 換成武器版（`ai_basenpc.cpp:5976-6002`）；持握批 #409 已照這個比過（B 案） | | | | | | |
| **DOOM 3** | 每個 actor 一定有 `idle`；受擊 `<prefix>_pain_<部位>` → `pain_<部位>` → 退回，**片段集是每個模型自己的，程式只約定命名、缺了有退路**（`neo/game/Actor.cpp:2255-2270`） | HEAD、TORSO、LEGS、EYELIDS 四個 channel（`Actor.cpp:1135-1141`） | — | 頭的注視是程序化的（`neo/game/ai/AI.cpp:775-793`） | 腳的 IK `idIK_Walk`（`Actor.h:237`） | `MOVETYPE_ANIM` 是預設，位移從動畫取（`AI.h:56`、`AI.cpp:2512-2516`） | — |
| **Unity Netcode** | 沒有片段命名或角色範例；`GhostAnimationController` 可以在預測裡手動更新（`com.unity.netcode/Runtime/Hybrid/GhostAnimationController.cs:220-243`） | | | | | | |

**共同點，和 gyo2 的對照**：

1. **上半身動作疊在下半身步態上**：四家都有（Bevy mask、Godot filter、Source gesture、DOOM 3 channel）。gyo2 已有（`upperMask`＋疊動作量）。
2. **一套身體＋武器的覆寫**：Source 的轉譯表、Unity override、#410 的 `third_person` 覆寫表是同一個形。gyo2 已定。
3. **受擊的最小集是一段通用的**，依部位是可選、有退路（Source 的 SMALL／BIG flinch、DOOM 3 的命名退路）。這支持 T15、M6 先用 `hit` 退回。
4. **死亡交給 ragdoll**：DOOM 3（`Actor.cpp:1603`、`:1622`）、Source（`ACT_DIERAGDOLL`）。gyo2 用片段；`physics_3d` 沒有關節（只有 `Collider`、`MoveAndSlide`、`Queries`、`Shapes`），改 ragdoll 要 Engine。使用者定維持片段、不做 ragdoll（Q3 A，第 7 節）。
5. **移動方向**：Godot 用 `BlendSpace2D`、Source 用 pose parameter `move_yaw`。gyo2 沒有方向的片段（T11），也沒有方向的混合；作者用現有的 `Blend` 串起來做得到（不是 Engine 缺口）。
6. **root motion**：Godot、DOOM 3 有，Bevy 沒有。gyo2 的 UAL 只放了 in-place 的 Standard 版（`-ual2-standard`），現在用不到。

---

## 4. 缺口分兩種

### 4.1 只缺素材（程式的路已經有，或接法已定）

| 缺口 | 列 | 誰做 | 優先 |
|---|---|---|---|
| 拳頭第一人稱 3 段 | F12～F14 | 使用者（Blender，E1 已定） | P1 |
| AK 第三人稱靜止持槍姿勢 | T27 | 使用者（T2，Q3 B 已定） | P1 |
| 拳擊架式（換成正式的） | T17～T20 | 現在 #410 烘佔位；之後付費動畫只換檔（#409 Q2） | P1（佔位）／— |
| 8 方向移動（站；蹲看素材） | T11、T12 | 使用者（Q1 A） | 未排 |
| 原地轉身 | T13 | 未定 | — |
| 依部位受擊 | T15、M6 | 未定（Q2 A：缺了退回 `hit`，不擋） | P1 後段（G6） |
| 多段死亡 | T16 | 使用者找（Q3 A） | 未排 |
| 步槍的開槍、換彈 | T28 | 未定 | — |
| 過場相機動畫 | C1 | 產品批（Blender） | P2 |
| 怪物每種一套 | M1～M8 | 使用者之後給；先用方塊（Q5） | P3 |

商人（N1～N3）照 Q4 B 維持盒子，不列在缺口裡。

### 4.2 要遊戲層的程式（作者能處理，Engine 不改）

| 缺口 | 列 | 已有的 Engine 機制 | 排在哪 |
|---|---|---|---|
| 片段池、多片段庫、持握組、換槍混合 | T17～T30 | `SampleClip`、`Blend`（`Animation.hpp:46-57`）、`Retarget` | #410（已核准） |
| 出拳序號 | T22、F13～F14 | — | #397（已核准） |
| 收槍、拔槍的第一人稱 | F5、F10 | — | #384 |
| 左手 IK | T29 | `SolveTwoBoneIK`（`:116`） | #363 G3 |
| 事件 → 聲音改用 `CrossedEvents` | F3、F8 | `CrossedEvents`（`:86`） | #363 G4 |
| 8 方向移動的方向混合 | T11、T12 | `Blend` 串接（Godot `BlendSpace2D` 的作者版） | 未排（Q1 A；素材到了開卡） |
| 衝刺接上 | T14 | 同上 | 未排 |
| 依部位選受擊片段、缺了退回 | T15、M6 | — | G6（Q2 A） |
| 多段死亡選一段（已同步的值 hash） | T16 | — | 未排（Q3 A；素材到了開卡） |
| 怪物每個種類的片段集與合成；方塊（沒有骨架）也要能當一個種類 | M1～M8 | 同玩家 | #412 M1（Q5） |

### 4.3 要 Engine 機制

| 缺口 | 列 | 現況 | 別家 | 排在哪 |
|---|---|---|---|---|
| FBX 的相機（節點）動畫軌 | C1 | `timeline` 的片段軌已在 #416；讀 FBX 相機節點的那一批還沒做 | Unity／Unreal 的 Animation 軌引用片段（#373 第 1.5 節） | #416 Q4 B 的 `model-node-track` 批（P2） |
| ~~ragdoll（物理關節）~~ | T8、T16、M7 | `physics_3d` 沒有關節 | DOOM 3 AF（`AFEntity.cpp`）、Source `ACT_DIERAGDOLL` | **不做**（Q3 A，使用者 2026-12-03） |
| `SolveTwoBoneIK` 回報「到達／夾住」 | T29 | 只回姿勢 | — | 批次表「後續小事」，G3 開批時判（`rebuild-batch-plan.zh-Hant.md:141`） |
| root motion | — | 沒有；作者讀得到片段的 track（`ModelData.hpp:137-153`），自己算根節點的位移做得到 | Godot、DOOM 3 有；Bevy 沒有 | 不排：現在的素材是 in-place。出現有位移的片段（攀爬、翻滾、怪物撲擊）且第二個產品也要時再看 |

**P1 不需要任何 Engine 的新機制。**

---

## 5. 要使用者決定的問題（**五題都已定**，見第 7 節；以下保留原本的選項當紀錄）

### Q1 側移與後退（T11～T13）

**遊戲的例子**：小林在掩體後面往左側移探頭。對手看到的是「往前走的腿」橫著滑過去；往後退時看到前進的步態倒著播。

- **A（建議）**：先找含 8 向移動的素材（付費或另一個 CC0 庫），遊戲用 `Blend` 依「移動方向相對 yaw」混（Godot `BlendSpace2D` 的作法），排在訓練圖後段。素材要和 UAL 同骨架、in-place。
- **B**：維持現在（滑步），等正式動畫一起換。
- **C**：使用者在 Blender 從 `Walk_Loop`、`Jog_Fwd_Loop` 改出側移與後退（像拳擊架式那樣烘）。

### Q2 依部位的受擊（T15、M6）

**遊戲的例子**：小林的腿中了一槍。現在對手看到的是「胸口中彈」的動作；肢體傷害 G6 做完後，腿會掉血，但動作還是胸口。

- **A（建議）**：照 DOOM 3 的命名退路：部位有自己的受擊片段就播，沒有就退回 `hit`。G6 只做「選片段、缺了退回」，片段之後再補。
- **B**：G6 先不動受擊片段，只分頭與其他（現狀）。
- **C**：G6 同時補手、腿的受擊片段（要素材，UAL 沒有）。

### Q3 死亡（T8、T16、M7）

**遊戲的例子**：從背後打死一個人，他和從正面打死時往同一個方向倒（`Death01` 只有一段）。

- **A（建議）**：維持片段；之後多加幾段，照揮拳的方式用已複製的值 hash 選一段（不影響判定、不加複製狀態）。
- **B**：改 ragdoll。要 Engine 的物理關節（`physics_3d` 沒有），而且屍體會被 I4 搜，屍體的姿勢要不要兩端一致要另外判。
- **C**：玩家用片段、怪物用 ragdoll。

### Q4 商人的樣子（N1～N3）

**遊戲的例子**：小林走進安全屋，牆邊站的是一個盒子，看著它按 E 會跳出「[E] 話しかける」。

- **A（建議）**：先用玩家的身體 `Player_V20` 換顏色＋UAL1 `Idle_Loop`（站著）當佔位，走現有的 `CharacterRig` 路；正式模型之後換檔。
- **B**：維持盒子，等正式的商人模型。
- **C**：用 `Idle_Talking_Loop`、`Idle_FoldArms_Loop` 做出待機與說話兩種，對話批時接。

### Q5 第一隻怪物的素材（M1～M7）

**遊戲的例子**：#412 的爬行者是四足，在倉庫裡巡邏、撲咬。repo 裡沒有任何四足的模型或片段。

- **A**：先用人形的殭屍：UAL mannequin＋UAL2 的 `Zombie_Idle_Loop`、`Zombie_Walk_Fwd_Loop`、`Zombie_Scratch`，受擊、死亡借 UAL1。馬上能做，但 M1 要的「走以外再一種移動方式」、「不是人形專用」驗不到。
- **B**：直接找四足的模型與片段（素材另找）。
- **C（建議）**：兩種都做：人形先驗流程，再加一種非人形驗「片段集跟種類走」。素材清單由怪物線開卡時列。

---

## 6. 出處

- 現況：`assets/object_fps_pvp/asset_catalog.json:81-121`、`characters/player/*.json`、`weapons/nailer_v2/**/*.json`、`LICENSES/SOURCES.zh-Hant.md:11-19`；程式見第 1 節。
- 決定：HANDOFF `v8-arch-gyo2-anim-layers-decisions`（D1～D7）、`-weapon-model-u1-folders`、`-weapon-model-draw-hide-emptyhand`、`-weapon-switch-k`、`-ual2-standard`、`-tp-holding-q1-q5`、`-tp-holding-approved`、`-unarmed-punch-*`、`-monster-u1-a`、`-cutscene-q1-q6-q7`、`-core-first-training-safehouse`。
- 宣告與研究：#363 `animation-layers-ik-stance-research.zh-Hant.md` 第 8 節（G1～G6）、#380 `weapon-model-research.zh-Hant.md`、#384 `weapon-switch-declaration.zh-Hant.md`、#397 `unarmed-punch-declaration.zh-Hant.md` 第 4.6、4.7 節、#409 `research/third-person-holding-states.zh-Hant.md` 第 4、7 節、#410 `tp-holding-declaration.zh-Hant.md` 第 3 節、#411 `merchant-declaration.zh-Hant.md`、#412 `research/monster-ai-research.zh-Hant.md` 第 2.2、9 節、#414、#416 `cutscene-declaration.zh-Hant.md` 第 6.9 節與 Q4、Q6、#421、#422（後三份沒有骨骼動畫的需求）。
- 參考實作：第 3 節的檔名行號。調查由子 agent（Explore，Opus／high）做，第 3 節引用的每一個行號，本卡都打開檔案再核對過一次，都對得上。

---

## 7. 使用者的決定（2026-12-03）

出處：HANDOFF `v8-research-anim-inventory-q1-q5`（`gyo2` `0e7c25a5d`）。使用者在 side chat `local_0e686213`「btw: 一個個來」裡回答，主會話記進 HANDOFF 後轉給本卡。

| 題 | 原話 | 定下的 | 比過、沒選的 | 改到的列 | 另外轉給 |
|---|---|---|---|---|---|
| Q1 側移、後退 | 「A，素材我來準備，下一個。」 | **A**：做 8 方向移動混合，素材由使用者準備 | B 維持滑步；C 使用者在 Blender 從現有片段改 | T11、T12；第 4.1、4.2 節 | — |
| Q2 依部位受擊 | 「A，下一個」 | **A**：照 DOOM 3，被打的部位有片段就播，沒有就退回 `hit` | B 只分頭與其他（現狀）；C G6 同時補手、腿的片段 | T15、M6；第 4.1、4.2 節 | — |
| Q3 死亡 | 「A，素材我來找，下一個」 | **A**：多段死亡片段，用已同步的值選一段；不做 ragdoll；素材由使用者找 | B ragdoll（要 Engine 的物理關節）；C 玩家用片段、怪物用 ragdoll | T8、T16、M7；第 4.1～4.3 節 | — |
| Q4 商人的樣子 | 「B，但是可以交流，然後打開交易頁」 | **B**：外觀維持盒子，不做佔位模型與動畫。功能要有：按 E 和商人交流，再打開交易頁 | A 玩家身體換色＋`Idle_Loop` 當佔位；C 做待機與說話兩種 | N1～N3；第 4.1 節 | #411（交流 → 交易頁的流程） |
| Q5 第一隻怪物的素材 | 「先用方塊站位置。後續我會給你替換用的模型和動畫。」；同日補充：「補充：雖然怪物是方塊，但是要有的機能也要有，只不過沒有動畫和模型。」 | **A／B／C 都不選**：先用方塊佔位，之後使用者給替換用的模型與動畫。怪物系統一開始就不能假設人形骨架。**功能照做**（移動、攻擊、受擊、部位、死亡、掉落），缺的只有動畫和模型（和 Q4 商人同：盒子外觀、功能照做） | A 人形殭屍（UAL2 `Zombie_*`）；B 直接找四足素材；C 兩種都做（本卡原推薦） | M1～M8；第 4.1、4.2 節 | #412（不假設人形骨架） |

**理由**（HANDOFF 的記錄）：Q1～Q3 用 Engine 現有的機制就做得到，只缺素材；Q4、Q5 使用者決定先不在外觀上花工夫，等正式的素材。

**對 Engine 的影響**：Q3 A 拿掉了唯一一個「選了才要 Engine」的項目（ragdoll）。現在要 Engine 的只剩過場的相機動畫軌（#416 的 `model-node-track`）。

**接下來誰做**：

- Q1、Q3 的素材由使用者準備；素材到了再開遊戲層的批（8 方向混合、多段死亡選一段）。現在不開卡。
- Q2 跟著 G6（肢體傷害）做。
- Q4、Q5 主會話已轉 #411、#412，本卡不改那兩份宣告。
