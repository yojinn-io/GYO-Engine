<!-- batch: v2-third-person-holding-states -->
# 第三人稱依「手上拿什麼」切換姿勢與動畫：研究（`v8-research-tp-holding`）

更新：2026-12-02（同日記入使用者對 Q1～Q5 的決定，第 9 節；照 Q2 的條件改第 0、4、6、7、8 節）。Owner：研究卡（GYO2 重建主會話開出，HANDOFF `v8-arch-gyo2-tp-holding-research-pending`）。**狀態：研究，不實作。Q1～Q5 使用者已定（HANDOFF `v8-arch-gyo2-tp-holding-q1-q5`，`gyo2` 1dcc316f），決策點已收完。**

查的版本：`gyo2` 68605503；換槍 #384 `claude/gyo2-weapon-switch` 1dc99ada（未合併）；揮拳 #397 `claude/gyo2-unarmed-punch` 299809da（修訂 6，未合併）。本地參考源碼：Bevy 6a911653f、Godot 94fc09c、Unity Netcode for Entities 7.2.0（`~/Code/GitHome/com.unity.netcode` c4cabf4）。本機沒有的，從 GitHub 公開 repo 抓原始檔來讀（只讀、不執行）：Source SDK 2013（`ValveSoftware/source-sdk-2013` 3e957b70）、Unity C# reference（`Unity-Technologies/UnityCsReference` 8e8c216c，Unity 7000.0.0a23）。Lyra 的源碼要 Epic 帳號，沒拿到，只引用官方文件頁（標「文件」）；只在社群頁看到的標「社群」，查不到的標「未確認」。

這份研究**接在 #363 的動畫研究後面**（`docs/architecture/target/v2/animation-layers-ik-stance-research.zh-Hant.md`，D1～D9 已定）。#363 已經比過 Bevy、Godot、Unity、Unreal 的三層與姿勢組（它的第 1、3 節），這裡不重抄，只補「持握狀態」這一件要的部分：空手、每把武器的組、換槍的過渡、Source 的做法，以及和 #384、#397 的介面。

## 0. 結論先講

### 0.1 用遊戲的例子

你剛進場，手上沒有槍。對手看到你雙拳舉在臉前（拳擊架式），左鍵打出刺拳或直拳。撿起射釘槍、按 `1`：拳頭先放下（0.1 秒），手垂到身側，再舉起射釘槍（0.833 秒）。再按 `2` 換 AK：射釘槍放下、手垂下、舉起 AK，AK 有自己的握法。對手開槍打你頭的時候，Match 算的頭的位置，跟你在對手畫面上的頭一樣是「舉拳」「舉槍」「換槍放下一半」那一刻的姿勢。

### 0.2 結論

- **前提：作者能處理**。Engine 要的機制（取樣、逐骨權重混合、additive、IK）model 已經有（`engine/modules/model/include/engine/model/Animation.hpp:39-123`）。持握狀態、姿勢組、過渡都是遊戲的規則與資料，**Engine 不改**。
- **基本組＝拳擊架式**（Q5，使用者定：沒有另外的「單純空手」）：角色的 `animations.animset.json` 從「手槍組」改成拳擊架式。每把武器在 `weapon.json` 寫一張覆寫表，只換它要換的 role（#363 D4 已定「基本組＋每把武器的覆寫表」，U1 已定覆寫表放 `weapon.json`）。
- **持握狀態不加新的複製狀態**：由 #384 的 `ActiveItem{slot, target, since, readyTick}`（公開複製、回滾）＋手上的物品＋武器資料推出來。#384 已經把收槍、拔槍的時刻放進 `AnimationInput`（給第一人稱用），第三人稱用同一組時刻。
- **換槍的過渡用一個「放下」的中間姿勢**（Q1，使用者定）：收槍期間從舊組混到「放下」，拔槍期間從「放下」混到新組。這樣拔槍期間不需要知道舊武器是哪一把（#384 換到新欄後就不記舊欄），所以不用加狀態。Match 用同一個混合中的姿勢擺命中形狀（#363 D6 已定）。
- **和 #397 的介面**：架式是基本組（姿勢的底），出拳是拳頭這把武器的覆寫表裡 `shoot` 那一格的片段（疊在底上，現在的 additive 寫法不變）。「這一拳播 Jab 還是 Cross」由 #397 決定，用公開的值算一個片段序號交給動畫；本卡只定「一個 role 可以有多個片段，序號從 sim 來」。
- **素材缺口**：UAL1、UAL2 沒有拳擊待機、沒有步槍的任何片段（第 7 節）。拳擊架式先用現有片段（`Punch_Jab` 第 0 幀＋`Idle_Loop` 的呼吸）在 Blender 裡**烘成一個新的 FBX**，走統一的資產管理，程式與組合規則不知道它是怎麼做出來的；之後換成付費動畫只換檔（Q2，使用者定）。AK 先用手槍組，使用者做好 AK 的靜止持槍姿勢後只改動畫集的指向（Q3，使用者定）。

## 1. 前提表

| 前提 | 誰定的、出處 | 掛在它上面的 |
|---|---|---|
| 第 2 層（每個實體的播放器）不進 Engine，遊戲從 tick 推算 | 使用者 2026-11-27，HANDOFF `v8-arch-gyo2-anim-layers-decisions` D1 | 第 4、5 節：持握狀態也照 tick 推 |
| 逐骨權重混合、additive、`CrossedEvents`、two-bone IK 進 model | 同上 D2、D3；**已實作**（`Animation.hpp:57`、`:66`、`:86`、`:116`） | 第 3 節：Engine 不用再加 |
| 第三人稱＝基本組＋每把武器的覆寫表 | 同上 D4 | 第 4.3 節的資料格式 |
| Match 用 crossfade 中的姿勢擺判定形狀 | 同上 D6 | 第 5 節 |
| 覆寫表放 `weapon.json`；武器專屬的第三人稱片段放 `weapons/<w>/world/animations/`，共用庫的片段留在 `animations/<library>/` | 使用者 2026-11-28，HANDOFF `v8-arch-gyo2-weapon-model-u1-folders` | 第 4.3 節 |
| 只有 Match 判命中；取樣跨平台不保證逐位元相同（PV6） | PvP 移植宣告 PV3、PV6；model 頁 4.5 節 | 第 5 節 |
| 換槍：`ActiveItem{slot, target, since, readyTick}` 公開複製、回滾；收槍期間 `select` 不理、拔槍途中可以再換；空手撿起武器直接拿在手上，不經收槍拔槍 | #384 宣告第 4.2 節；使用者 2026-12-01 `v8-arch-gyo2-weapon-switch-draw-interrupt`、`-weapon-switch-after-i1` | 第 4.4、5 節 |
| 拳頭是武器圖鑑裡的預設武器（`ActiveItem{0}`＝用預設武器），各 0.1 s 拔收、不做片段；開槍時上半身播什麼寫在 `rules.body_action` | 使用者 2026-11-30，#397 A4、H1（HANDOFF `v8-arch-gyo2-unarmed-punch-approved`） | 第 6 節 |
| 「空手用拳擊姿勢；揮拳 `Punch_Jab`＋`Punch_Cross` 隨機放；持有武器時每把武器的姿勢與動畫不同」 | 使用者 2026-12-02（在 #384） | 全文；「隨機」屬 #397 |
| ECS 相關機制以 Bevy 為主參考，偏離要寫衝突點與膠水量 | 使用者 2026-11-23 | 第 2、3 節 |

**這件事 Engine 要解決，還是作者能處理？** 作者能處理。理由：要的運算（取樣、混合、additive）model 都有；「拿什麼就用哪組」「怎麼過渡」「空手是什麼樣子」都是會因產品而變的規則（射擊遊戲、動作遊戲、怪物各不相同）。四家裡面，**只有 Unity 把「換一組片段」做成 Engine 的功能**（第 2 節），而它的前提是 Engine 本身有播放器與狀態機；gyo2 已經定了播放器不進 Engine（D1），所以這一層的「換組」也沒有地方放進 Engine。

## 2. 各家怎麼做「依手上的東西換一組動畫」

### 2.1 Bevy（主參考）

Bevy 沒有「換組」的專用功能，作者用三個原語組：

- 片段是 `BlendGraph` 的葉節點 `BlendNodeType::Clip(Handle<AnimationClip>)`（`crates/bevy_animation/src/graph.rs:214-218`）；`Blend` 節點把子節點的權重正規化（`:224`），`Add` 節點把子節點加上去（`:225-238`，註解的例子就是「跑步時疊一個揮武器的動作」）。
- 每個節點有 `weight`（`graph.rs:205`）與遮罩 `mask`（`:176-185`，1 的位元＝這個節點與子樹不動那一組骨）；骨頭分組放在圖上的 `mask_groups`（`:131`），`add_target_to_mask_group`（`:731`）。
- 轉場：`AnimationTransitions::play` 把舊的主動畫以每秒 `1/duration` 淡出（`crates/bevy_animation/src/transition.rs:78-100`）；淡出的權重在 `advance_transitions` 用 `time.delta_secs()` 減（`transition.rs:111-130`，`:126`）。

照這些原語，「依武器換組」有三條路（#363 第 3 節）：(a) 換實體的 `BlendGraphHandle`；(b) 改圖 asset 裡的 `Clip(handle)`——`examples/animation/animation_masks.rs:313-341` 就是改 asset 上節點的 `mask`，asset 共用，會影響所有玩家；(c) 所有組都放進同一張圖，切權重。**選哪一條、何時切、切多久，都是作者的 system**（範例由遊戲的 system 決定播什麼，`examples/animation/animated_mesh_control.rs`）。

**和 gyo2 的對照**：gyo2 的做法等於 (c) 的「純函式版」：所有組的片段都在 `CharacterRig` 裡，`ComposeBody` 照 sim 給的權重混。和 Bevy 的衝突點只有一個：Bevy 的權重與播放頭是 `Time` 的 delta 累積（`transition.rs:126`），gyo2 是 tick 的函式（D1 已定、偏離的理由寫在 #363 R1）。膠水：不需要新的型別，`ComposeBody` 多一個「組」的參數、多一次 `Blend`（第 4.5 節）。

### 2.2 Source（Valve，Source SDK 2013）

兩層對照，**武器給「動作的種類」，角色模型給「片段」**：

- 角色的動畫狀態先決定一個通用的 activity，例 `ACT_HL2MP_IDLE`、`ACT_HL2MP_RUN`、`ACT_HL2MP_GESTURE_RANGE_ATTACK`（`src/game/server/hl2mp/hl2mp_player.cpp:820-850`）。
- 每把武器有一張 `acttable_t { baseAct, weaponAct, required }`（`src/game/shared/basecombatweapon_shared.h:76-82`），例：手槍把 `ACT_HL2MP_IDLE` 換成 `ACT_HL2MP_IDLE_PISTOL`（`src/game/shared/hl2mp/weapon_pistol.cpp:131-144`），撬棍換成 `ACT_HL2MP_IDLE_MELEE`（`src/game/shared/hl2mp/weapon_crowbar.cpp:50-62`）。查表在 `ActivityOverride`：找不到就原樣回傳（`basecombatweapon_shared.cpp:2470-2488`）。
- **沒有武器時**，`Weapon_TranslateActivity` 直接回傳原本的 activity（`src/game/server/basecombatcharacter.cpp:1035-1049`）：空手＝基本組。
- activity 再由角色模型選出實際的 sequence：`SelectWeightedSequence( Weapon_TranslateActivity( idealActivity ) )`，找不到就退回沒換過的 activity（`hl2mp_player.cpp:872-880`）。開槍、換彈是疊在上面的 gesture（`RestartGesture`，`:851-866`）。
- 舊的做法是武器腳本的 `anim_prefix` 字串（`src/game/shared/weapon_parse.cpp:368`，`GetAnimPrefix`，`basecombatweapon_shared.cpp:345-349`），sequence 名字用前綴組出來。
- **網路**：伺服器自己跑動畫狀態（sequence、cycle、各層），命中回溯時把這些**動畫輸入**存起來、回溯時還原再擺骨（`src/game/server/player_lagcompensation.cpp:45-124` 的 `LayerRecord`、`m_masterSequence`、`m_masterCycle`；寫入 `:325-332`，還原 `:645-686`）。也就是說，**持握狀態影響命中形狀，Source 是靠伺服器自己推出同一個 sequence**，不是把姿勢傳出去。

### 2.3 Unity（Animator Override Controller）

- `AnimatorOverrideController : RuntimeAnimatorController`（`Modules/Animation/ScriptBindings/AnimatorOverrideController.bindings.cs:144`）：沿用一個 controller 的狀態機與參數，只換片段。原始註解的範例類別就叫 `SwapWeapon`（`:44-67`，`animatorOverrideController["shot"] = weaponAnimationClip[...]`；`:102-133` 一次換多個：`SingleAttack`、`ComboAttack`…）。
- 換成同一個 controller 的 override 時，**不重設狀態機的目前狀態**（`:27`；`Animator.bindings.cs:2808`）。
- 每次 `this[...]` 都會重新配置綁定，換多個要用 `ApplyOverrides`（`:35-38`、`:198`）。
- 換組的資料就是「原片段 → 替代片段」的表（`AnimationClipPair { originalClip, overrideClip }`，`:20-21`）。

### 2.4 Unreal Lyra（linked anim layer）

- 主 ABP 放 locomotion 與上下半身的分層；武器那一部分透過 Animation Layer Interface（`ALI_ItemAnimLayers`），每把武器一個子 ABP（例 `ABP_PistolAnimLayers`），**子 ABP 只指定動畫資產與變數**；`Link Anim Class Layers` 在執行時換。文件建議用一段 Montage 遮住切換。（文件：https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-in-lyra-sample-game-in-unreal-engine 、https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-blueprint-linking-in-unreal-engine ；#363 第 3 節已引用）
- 依角色體型挑哪個子 class 的規則（`PickBestAnimLayer`）只在社群頁：https://x157.github.io/UE5/LyraStarterGame/CharacterParts/CharacterPart （社群，源碼未確認）。
- 空手時 Lyra 用什麼 layer：**未確認**（官方頁沒寫）。

### 2.5 Godot（補充）

沒有專用的「換組」：可以換同名的 `AnimationLibrary`（`scene/animation/animation_mixer.cpp:295`、`:332`），或在混合樹裡用 `AnimationNodeTransition` 在每把武器的子圖之間選，它有 `xfade_time`（`scene/animation/animation_blend_tree.h:356-374`）。

### 2.6 網路下的動畫狀態（補充 #363 第 5 節）

Unity Netcode 的 `GhostPlayableBehaviour.PreparePredictedData(serverTick, deltaTime, isRollback)`（`Runtime/Hybrid/GhostAnimationGraphAsset.cs:23-33`）：動畫圖要用的資料放在 ECS 的元件裡，預測與回滾時由這個回呼讀寫（`GhostAnimationController.cs:130-182`）。和 Source 一樣：**傳的是動畫的輸入，不是姿勢**。

### 2.7 共同點

| | 換組的資料 | 誰決定用哪一組 | 空手 | 遮住切換 |
|---|---|---|---|---|
| Bevy | 作者自己組（圖的節點） | 作者的 system | 作者定 | 作者定（`AnimationTransitions` 淡出） |
| Source | 武器的 activity 對照表＋模型的 sequence | 目前武器（`m_hActiveWeapon`） | 沒有武器＝不轉換（基本組） | 未確認 |
| Unity | 原片段 → 替代片段的表 | 作者指定 `runtimeAnimatorController` | 作者定 | 作者定（狀態不重設） |
| Lyra | 每把武器一個子 ABP，只填資產 | 裝備的武器 | 未確認 | Montage（文件建議） |

1. **基本組＋覆寫**是主流形狀（Source、Unity、Lyra 都是），#363 D4 已照這個定。
2. **空手＝基本組**：Source 明寫（`basecombatcharacter.cpp:1035-1049`）。
3. **影響命中的動畫狀態，伺服器自己推**（Source 的 lag compensation、Unity Netcode 的 ghost 元件）。
4. 切換時有一段動作遮住（Lyra 文件）；結構不變，所以不必重設播放狀態（Unity）。

## 3. 層次歸屬

| 需要的 | 前提 | 放哪 | 現況 |
|---|---|---|---|
| 取樣、逐骨權重混合、additive、IK | Engine 機制（D2、D3） | model | 已有（`Animation.hpp:46-123`） |
| 「持握狀態」＝目前拿哪一組、過渡進度 | 作者能處理：由 sim 狀態推（D1） | 遊戲 `sim/PlayerAnimation` | 沒有（`ResolveActions` 不看武器） |
| 姿勢組的資料（基本組、覆寫表） | 作者能處理：資料（D4） | 遊戲：角色 `animations.animset.json`、武器 `weapon.json` | 只有一組（全 `Pistol_*`） |
| 依組合成姿勢、換組時混合 | 作者能處理：`ComposeBody` 多一個參數 | 遊戲 `character/CharacterRig` | 沒有 |
| 片段來自多個片段庫 | 作者能處理：遊戲自己的限制 | 遊戲 | 限一個庫（`CharacterRig.cpp:210-217`） |
| 出拳播哪一段（Jab／Cross） | 規則 | 遊戲，屬 #397 | #397 宣告第 4.6 節 |

**沒有 Engine 的批次**。Bevy 也把「選哪個、何時切」交給作者的 system；差別只在時間來源（第 2.1 節）。

## 4. 建議做法

### 4.1 持握狀態由什麼決定

```text
持握的組 = 
  ActiveItem.slot 那一格有武器      → 那把武器的組
  ActiveItem.slot == 0               → 角色的預設武器（#397 後：拳頭）的組；#397 前：基本組
  slot 指到空格或非武器（邊角）      → 基本組
```

組＝基本組套上那把武器的覆寫表。拳頭（#397）的覆寫表只換 `shoot`（出拳），所以拿拳頭時看起來就是基本組的架式。

### 4.2 基本組＝拳擊架式

角色的 `animations.animset.json` 改成拳擊架式。**沒有另外的「單純空手」**：基本組就是拳擊架式（Q5，使用者定）。現在的 `Pistol_*` 搬進射釘槍的覆寫表。理由：

- Source 的空手就是「不轉換」（第 2.2 節）：基本組本來就是沒拿東西的樣子。
- 拳頭是預設武器，拿拳頭＝不拿東西；拳頭的表只放出拳，不用再寫一份架式。
- 之後的怪物、NPC 角色，基本組是牠自己沒拿東西的樣子；拿武器時武器的表蓋上去。

### 4.3 資料格式

**基本組**（`characters/player/animations.animset.json`，version 1 → 2）：

```json
{
  "version": 2,
  "clips": {
    "idle":        { "model_asset_id": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Idle_Loop" },
    "aim_up":      { "model_asset_id": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Aim_Up" },
    "aim_neutral": { "model_asset_id": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Aim_Neutral" },
    "aim_down":    { "model_asset_id": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Aim_Down" },
    "lowered":     { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Idle_Loop" },
    "walk": "…", "jog": "…", "jump_start": "…", "jump_loop": "…", "jump_land": "…", "death": "…",
    "hit": "…", "hit_head": "…", "crouch_idle": "…", "crouch_move": "…"
  }
}
```

- **拳擊架式是一個新的 FBX**（Q2，使用者定：「不要寫成硬編碼」「烘成新的 FBX」「統一的資產管理」）。它和 UAL 的片段一樣，是 catalog 裡的一個模型、動畫集用名字指過去；程式與組合規則只認「這個 role 是哪個片段」，不知道架式是從 `Punch_Jab` 第 0 幀＋`Idle_Loop` 的呼吸湊的。之後換成付費的拳擊動畫，只換檔或改指向。做法與位置見第 7.1 節。
- 架式的俯仰也烘進同一個 FBX（`Boxing_Aim_Up`／`Boxing_Aim_Down`），所以**不加**「沒有 `aim_up` 時用別組的瞄準偏移」這種組合規則（初稿有，照 Q2 拿掉）。
- `shoot`、`reload` 在基本組裡**可以不寫**：基本組不會開槍、換彈（拿拳頭時，出拳由拳頭的表給，第 6 節）。
- 新 role `lowered`：換槍過渡的中間姿勢（第 4.4 節）。和 `aim_*` 一樣是靜止姿勢的 role（取片段的第 0 幀，`CharacterRig.cpp:330-333` 的現有寫法），不加「取哪一刻」的欄位；初值指向 `Idle_Loop`，要換只改指向。

**武器的覆寫表**（`weapons/<w>/weapon.json`，`rules` 旁邊的新成員；位置照 U1）：

```json
{
  "version": 2,
  "rules": { "…": "…", "body_action": "shoot" },
  "third_person": {
    "idle":        { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Idle_Loop" },
    "aim_up":      { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Aim_Up" },
    "aim_neutral": { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Aim_Neutral" },
    "aim_down":    { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Aim_Down" },
    "shoot":       { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Shoot" },
    "reload":      { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Reload" }
  },
  "viewmodel": "…", "world": "…"
}
```

- 表裡只寫要換的 role；沒寫的用基本組（Source 的 `ActivityOverride` 找不到就回原值，Unity 的 override 沒填的就用原片段）。
- 一個 role 可以寫**片段的陣列**（給 #397：拳頭的 `shoot` 寫 `[Punch_Jab, Punch_Cross]`），播哪一段由 sim 給的序號決定（第 6 節）。
- 武器專屬的片段放 `weapons/<w>/world/animations/`，`model_asset_id` 指到它的 catalog 項目；共用庫的留在原處（U1）。
- 載入：`CharacterRig` 要允許多個片段庫（`CharacterRig.cpp:210-217` 的「只有一個庫」拿掉），基本組與每把武器各一張已 retarget 的片段表。

**卡片自判的細節**（照源碼與命名可答，不列決策點）：

- 放 `weapon.json` 的頂層 `third_person`，不放 `rules` 裡：`rules` 是會被修正值改的數值（`FinalWeaponRules`），片段不是。
- 進摘要：覆寫表的片段會改 Match 的命中形狀，所以要像基本組一樣進 `CharacterDigest`（`games/object_fps_pvp/src/world/ContentHash.cpp:189-210` 已經收每個片段的每個 key），Client 和 Match 的片段不同時在連線時擋下。
- 角色的 `presentation.json` 不動（#384 已經把握法搬到武器的 `world/character.json`）。

### 4.4 換槍的過渡（Q1）

```text
tick:    since ────── hideEnd ────── drawEnd(readyTick)
上半身:  舊組 ──混──→ lowered ──混──→ 新組
槍模型:  舊槍         │換│            新槍        （#384：收槍結束那一刻換）
```

- 收槍期間：從舊組混到 `lowered`，權重＝`(now − hideStart) / (hideEnd − hideStart)`。
- 拔槍期間：從 `lowered` 混到新組，權重＝`(now − drawStart) / (drawEnd − drawStart)`。
- 四個時刻 #384 已經算好放進 `AnimationInput`（`hideStart`、`hideEnd`、`drawStart`、`drawEnd`；#384 分支 `PvpWorld.cpp:1749-1757`、`PlayerAnimation.hpp:97-100`），現在只給第一人稱用；第三人稱讀同一組。
- 混合用 `Model::Blend`（單一權重即可，也可以只混上半身）。換組的期間要合成兩次姿勢（舊組或新組各一次＋`lowered`），只在換槍的 0.2～1 秒內。

**為什麼要中間姿勢**：#384 在收槍結束時把 `slot` 換成新欄、`target` 清 0（`Components.hpp` 的 `ActiveItem`，#384 分支 `:234-246`），**拔槍期間已經不知道舊武器是哪一把**。直接「舊組 → 新組」混過整段（收＋拔），拔槍期間就要多存一個「舊武器」的欄位（新的複製、回滾狀態）。用中間姿勢，收槍只看舊（`slot`）、拔槍只看新（`slot`），不加狀態。這也是 Lyra 文件「用一段動作遮住切換」的意思：槍在手垂下時換掉。

**邊角**（卡片自判，記下）：

- 拔槍途中再換（#384 允許）：新的收槍從「正在拔的那把」的完整姿勢開始混，畫面會跳一下（拔到一半的姿勢 → 那把武器的完整姿勢）。要不跳，就要存「中斷時的權重」＝新狀態；第一人稱同樣從 `Hide` 的開頭播，兩邊一致，所以接受。
- 空手撿起武器（不經收拔，#384 的決定）、重生：直接換組，不混。和第一人稱相同。

### 4.5 合成（`ComposeBody`）的改法

現在的結構已經是「靜止的持握姿勢（`aim_*` 第 0 幀）＋動作相對第 0 幀的動作量（additive）」（`CharacterRig.cpp:327-362`）。換組只要：

1. `ComposeBody` 多吃「用哪一組」（從 `ActionPose` 來）。
2. 換組期間合成兩個姿勢，`Model::Blend` 混。
3. 手寫的 additive 迴圈（`CharacterRig.cpp:351-362`）改用 model 的 `ApplyAdditive`＋`Blend(weights)` 遮罩（E1 已經做好，遊戲還沒換過去）。

`Locomotion`（`PlayerMotion`）不變：步態與跳躍不看手上拿什麼。

### 4.6 替代方案

| | 做法 | 好處 | 代價 |
|---|---|---|---|
| **A（建議）** | 基本組＝空手；武器覆寫表；換槍用 `lowered` 中間姿勢；狀態全從 `ActiveItem` 推 | 不加複製狀態；資料形狀和 Source／Unity／Lyra 相同；#397 的拳頭只寫出拳 | 每把武器要一張表；`CharacterRig` 要支援多庫、多組 |
| B | Source 式兩層：武器只寫一個「持握種類」（`pistol`、`rifle`、`melee`…），每個角色的動畫集為每個種類各寫一組 | 武器不知道角色的骨架；怪物拿同一把槍用自己的片段 | 多一層對照；和 U1（片段放武器的 `world/animations/`、表在 `weapon.json`）相反，要使用者推翻 U1 |
| C | 不換組：維持一組手槍姿勢，只靠左手 IK（#363 G3）對到每把槍的握點；空手另做一個特例 | 最少資料 | 空手、步槍都「像拿手槍」；使用者已說每把武器的姿勢要不同 |

**B 的重開條件**（記成 Revisit Condition）：出現第二種骨架（怪物、非人形）也要拿同一把武器時，再看要不要加「持握種類」這一層。現在只有玩家一種骨架。

## 5. 決定性

### 5.1 哪些狀態要進複製、回滾

| 用到的 | 來源 | 複製、回滾 | 這批要加嗎 |
|---|---|---|---|
| 目前的欄、換到哪一欄、開始的 tick、可以用的 tick | `ActiveItem{slot, target, since, readyTick}` | 公開複製（codec 版本 2）、回滾、進權威 hash（#384 分支 `PvpWorld.cpp:121-126`、`:201-209`、`:1502`、`:1551`） | 不加（#384 已有） |
| 那一格是哪件物品 | `ItemIn`（物品掛在持有者下） | I1 已複製 | 不加 |
| 物品 → 武器 → 覆寫表、收拔秒數 | 靜態資料（`weapon.json`） | 不複製；進摘要 | 進 `CharacterDigest`（第 4.3 節） |
| 預設武器 | 角色資料的 `default_weapon`（#397） | 靜態資料 | #397 加 |
| 出拳的序號 | #397 的規則（`shots` 奇偶，或公開值的 hash） | 從已複製的值算 | #397 定 |
| 步態 | `PlayerMotion`（只有 Match 有，不複製） | — | 不變 |

**結論：不加新的複製或回滾狀態**。持握的組與過渡權重是 `(ActiveItem, 手上的物品, 靜態資料, tick)` 的函式。前提是第 4.4 節的中間姿勢；改成「舊組直接混到新組」就要多存舊武器（第 9 節 Q1 的 B）。

### 5.2 Match 與 Client 怎麼一致

- Match：`JudgeShots` 在開槍那一步替每個目標算姿勢（`PvpWorld.cpp:611-627`）。#384 分支的 `JudgeShots` 傳的是預設的 `HeldChange{}`（`PvpWorld.cpp:684-687`），也就是**換槍不影響 Match 的姿勢**（#384 宣告第 4.3 節明寫）。持握批要改成傳真的 `HeldChange`，並把「目前的組」放進 `AnimationInput`。
- Client：遠端玩家在內插時間軸上用同一個 `AnimationInputOf`、同一個 `ComposeBody`（`ClientWorld.cpp:854-880`）。`ActiveItem` 是複製來的，所以兩端推出同一組、同一個權重。
- 跨平台：同 PV6，兩端只要求結構一致，不要求逐位元相同；只有 Match 判。
- 回滾：Client 預測的是自己的玩家；自己的第三人稱身體不畫，所以回滾只要 `ActiveItem` 能回滾（已經可以）。
- 命中回溯（PV3，#363 D7）：以後存的是擺好的形狀，持握的組已經算在形狀裡，不用另存。

### 5.3 這件事為什麼影響判定

上半身的根是 `spine_01`（`presentation.json` 的 `upper_body_root`），頭與軀幹的命中形狀掛在它下面（`characters/player/hitbox.json`）。舉拳、舉槍、換槍時手垂下，頭和胸的位置都不同。所以持握狀態一定要兩端推得出來，不能只在 Client 畫。

## 6. 和 #397（揮拳）的介面

### 6.1 誰負責什麼

| | 本卡（持握） | #397（揮拳） |
|---|---|---|
| 架式（拿拳頭時的上半身底） | 基本組（第 4.2 節） | 不做（#397 第 7 節原本就列「不做」） |
| 出拳的片段放哪 | 拳頭 `weapon.json` 的 `third_person.shoot`：`[Punch_Jab, Punch_Cross]` | 填這兩個片段 |
| 這一拳播哪一段 | 只定介面：`AnimationInput` 帶一個片段序號，`ComposeBody` 取 `shoot[序號 % 數量]` | 定規則：輪流（D1，`shots` 奇偶）或隨機（使用者 12-02，種子候選 `hash(Owner.userId, shots)`） |
| 出拳播多久 | 片段的跨度（第 6.2 節） | 數值（初值 0.5 s） |
| 傷害、射程、冷卻、判定時機 | 不碰 | #397 |

### 6.2 疊法

```text
上半身 = 架式（基本組的 aim_*，拳擊架式 FBX 的 Boxing_Aim_*）
       ＋ 出拳片段相對它第 0 幀的動作量（additive，只在 upperMask）
```

這就是現在開槍的疊法（`CharacterRig.cpp:345-362`），不用改。架式 FBX 若從 `Punch_Jab` 的第 0 幀烘出來，疊 `Punch_Jab` 的動作量就接近原片段；`Punch_Cross` 的第 0 幀是不是同一個架式（**未確認**，烘的時候看畫面）。

### 6.3 #397 宣告要跟著改的地方（Q4＝A，使用者已定）

| #397 現在寫的 | 修訂 7 之後 | 理由 |
|---|---|---|
| 角色 `animations.animset.json` 加 `punch_left`、`punch_right`；`kClipNames` 加兩個（第 4.6 節） | 改成拳頭 `weapon.json` 的 `third_person.shoot` 陣列 | 出拳是拳頭這把武器的，不是角色的；放角色會讓每個角色都多兩個 role |
| `UpperClip` 加 `PunchLeft`、`PunchRight`；`AnimationInput` 加 `shotAction` | `UpperClip::Shoot` 不變；`AnimationInput` 加片段序號 | 開槍與出拳是同一格（「揮拳＝用預設武器開一槍」，#397 A4） |
| `rules.body_action`（`shoot`／`punch`） | 只剩「選序號的規則」或拿掉；選片段改看覆寫表 | 片段已經由覆寫表決定；`body_action` 原本的用途（選片段）被表取代 |
| `presentation.json` 加 `punch_seconds`（version 2） | 改成覆寫表裡的跨度，例 `"shoot": { "clips": […], "span_seconds": 0.5 }` | 每把武器自己的開槍動作長度；射釘槍的 `shot_seconds` 也可以搬過來 |
| 拿拳頭時上半身仍是手槍的瞄準姿勢（第 4.6 節末、RC-3） | 是基本組的架式 | 使用者 12-02 的要求 |

`body_action` 已經在 `gyo2`（`games/object_fps_pvp/include/object_fps_pvp/sim/WeaponRules.hpp:26,42`，只有 `Shoot`）。Q4 已定 A（持握批先），拿不拿掉在 #397 修訂 7 一起定。

### 6.4 先後（Q4）

兩張都等 #384 合併。三種排法：

- **A（使用者已定）**：持握批先做（基本組、覆寫表、過渡），#397 接著做，只寫拳頭的表與出拳規則。#397 的宣告照第 6.3 節改一次（修訂 7），不用先做再搬。
- B：#397 照現在的宣告先做（角色多兩個 role、`body_action` 加 `punch`），持握批之後把它們搬進拳頭的表、拿掉 `PunchLeft`／`PunchRight`。兩批都改同一段；突變與測試要改兩次。
- C：兩張合成一批。範圍變大，#397 已核准的部分要重新核准。

## 7. 素材缺口

`UAL1_Standard.fbx`、`UAL2_Standard.fbx` 的片段名（用 `strings` 從 FBX 抽 `Armature|` 開頭的名字，沒用 loader 逐一確認）：

- UAL1：`Idle_Loop`、`Pistol_{Idle_Loop, Aim_Up, Aim_Neutral, Aim_Down, Shoot, Reload}`、`Punch_Jab`、`Punch_Cross`、`Sword_Idle`、`Sword_Attack`、`Spell_Simple_*`、走跑跳蹲、受擊、死亡等。
- UAL2：`Melee_Hook`、`Idle_Shield_Loop`、`Idle_FoldArms_Loop`、`Sword_*`、`Shield_*`、`Zombie_*` 等。
- **兩個庫都沒有步槍（雙手長槍）的片段，也沒有拳擊待機**。

| 持握 | 要的 role | 有 | 缺 | 替代做法 |
|---|---|---|---|---|
| 拳擊架式（基本組） | 架式 `aim_*`、待機呼吸 `idle`、`lowered` | `Punch_Jab`、`Punch_Cross`、`Idle_Loop` | 拳擊待機循環、架式的俯仰 | **已定（Q2）**：用現有片段烘成新的 FBX（第 7.1 節）；之後換成付費動畫只換檔。比過：使用者在 Blender 另做、另找素材 |
| 拳頭（#397） | `shoot` ×2 | `Punch_Jab`、`Punch_Cross` | 無 | — |
| 射釘槍 | idle、aim ×3、shoot、reload | `Pistol_*` 全有 | 無（第三人稱拔收不用片段，第 4.4 節） | — |
| AK | idle、aim ×3、shoot、reload | 無 | 全部 | **已定（Q3）**：先 A，AK 的表指向手槍組（＋左手 IK 握護木，#363 G3）；使用者在 Blender 做好 B（AK 的**靜止**持槍姿勢，獨立的 FBX）後交給卡片，只改 AK 覆寫表的指向。開槍、換彈先疊手槍的動作量 |

**為什麼最少只要靜止姿勢**：`ComposeBody` 的上半身是「靜止的持握姿勢＋動作量」（第 4.5 節），持握的樣子幾乎全由靜止姿勢決定；開槍、換彈的動作量可以先借手槍的。這是每把武器最便宜的起點。

**未確認、要在實作時看畫面的**：`Punch_Jab`、`Punch_Cross` 的第 0 幀是不是架式；烘出來的架式俯仰好不好看；`Idle_Loop` 第 0 幀當 `lowered` 好不好看。

### 7.1 拳擊架式 FBX 怎麼做（Q2 的條件；卡片自判的細節標「自判」）

- **在 Blender 烘**：在 UAL mannequin 的骨架上，用 `Punch_Jab` 第 0 幀當架式、把 `Idle_Loop` 的呼吸（相對它第 0 幀的動作量）疊上去，烘成一段循環 `Boxing_Idle_Loop`；俯仰的上、中、下三個靜止姿勢 `Boxing_Aim_Up`／`Boxing_Aim_Neutral`／`Boxing_Aim_Down` 也烘進同一個檔。由持握批（T1）的卡片做，使用者看畫面調。
- **骨架與 UAL 相同**：烘在 UAL mannequin 上，載入時和 UAL 的片段走同一條 `BindByName`＋`Retarget`（`CharacterRig.cpp:218-233`），程式不分「烘的」與「原有的」。
- **位置（自判）**：只給玩家角色用，照 U1「只給一個對象用的片段放對象資料夾裡」放 `assets/object_fps_pvp/characters/player/animations/boxing_guard.fbx`，catalog 登記一個模型 id（例 `object_fps_pvp.model.player.boxing_guard`）。第二個角色要用時再搬到 `animations/<library>/`。
- **出處與授權**：由 UAL1（CC0）衍生，`LICENSES/SOURCES.zh-Hant.md` 與 `docs/object_fps_pvp/assets.zh-Hant.md` 照現有規則記一列。Blender 原始檔放主 checkout 的 `build/art-source/`（git 不追蹤）。
- **之後換付費動畫**：新 FBX 換進來，改動畫集的指向或覆寫同一個檔；程式不改。

## 8. 如果採用建議：批次

```text
持握線（#384 合併後）
├─ T1 high｜持握狀態與姿勢組：基本組＝拳擊架式（烘成 FBX）、武器覆寫表、多片段庫、換槍過渡、Match 用同一姿勢
├─ #397 high｜揮拳（照 T1 改宣告修訂 7：拳頭的表＋出拳規則）
└─ T2 —｜素材：AK 靜止持槍姿勢（使用者在 Blender，交卡片換指向；不是程式批）
```

| 代號 | 內容 | 上段／下段 | 實作者／審查者／檢證者（模型／檔位） |
|---|---|---|---|
| T1 `v8-product-pvp-tp-holding` | 烘拳擊架式 FBX 並登記 catalog（第 7.1 節）；`animations.animset.json` version 2（`lowered`、基本組可省略 `shoot`／`reload`）；`weapon.json` 的 `third_person`；`CharacterRig` 多庫、每把武器一張片段表、進 `CharacterDigest`；`AnimationInput` 加「目前的組」；`ResolveActions` 算過渡權重；`ComposeBody` 依組合成、換組時混；`JudgeShots`、`AnimatePlayers` 傳真的 `HeldChange`；additive 改用 `ApplyAdditive`。測試：拿不同武器時 Match 的頭的形狀跟著組走、換槍途中兩端（同一函式）得到同一權重、覆寫表缺 role 時用基本組、片段不同時摘要不同 | 上段（資料格式；判定姿勢） | Opus／high；審查 Opus／high；檢證者 Opus／high；純粹的 Code Review Fable／high |
| #397 修訂 7 | 第 6.3 節的對照改宣告；使用者再核准 | 上段（已是） | 照 #397 原本的指派 |
| T2 | AK 的靜止持槍姿勢（Q3 的 B） | — | 使用者做，卡片只改 AK 覆寫表的指向 |

順序（Q4＝A，使用者定）：T1 等 #384 合併；#397 改宣告修訂 7 後等 T1。AK 的表在 T1 先指向手槍組；左手 IK 握護木是 #363 的 G3，和 T1 是不同批，誰先由主會話排。核心 PvP「只拿射釘槍」的場次：射釘槍的表＝現在的 `Pistol_*`，所以拿射釘槍時姿勢不變；**空手（拳頭）時姿勢會變**（現在空手也是手槍姿勢），A/B 比對要分這兩種。拳擊的第一人稱由使用者自己調（Q5 原話），不在 T1。

## 9. 使用者的決定（2026-12-02）

出處：HANDOFF `v8-arch-gyo2-tp-holding-q1-q5`（`gyo2` 1dcc316f，`HANDOFF.md:677`），side chat 轉主會話、主會話轉本卡。

**原話**：Q1「可以Q1照建議」；Q2「Q2 照建議，其實是有動畫的，但是要付錢，所以目前，先這麼作，但是，不要寫成硬編碼，直接在切成性的fbx。統一的資產管理。」複述後「對，烘成新的 FBX」；Q3「A 和 B 不衝突，可以先 A 當過渡，等你做好 B 再換。」問 B 誰做：「我自己。我做好B後給妳換。」；Q4「Q4 照建議」；Q5「Q5 換成拳擊姿勢，沒有單純的空手。（拳擊的第一人稱我自己調）」。

| # | 問題 | 決定 | 比過的選項 | 和建議的關係 |
|---|---|---|---|---|
| Q1 | 第三人稱換槍怎麼過渡？ | **A**：經過垂手的中間姿勢（收槍舊組 → `lowered`，拔槍 `lowered` → 新組）；只用 `ActiveItem` 現有的時刻，不加同步狀態 | B 舊組直接混到新組（`ActiveItem` 要多舊武器欄位：新的複製、回滾、codec 升版）；C 每把武器做第三人稱拔收片段（素材全缺） | 照建議 |
| Q2 | 拳擊架式的素材從哪來？ | **A 加條件**：用 `Punch_Jab` 第 0 幀＋`Idle_Loop` 呼吸湊出架式，但**不寫死在程式或組合規則**，烘成新的 FBX、走統一的資產管理；之後買付費動畫只換檔（第 4.3、7.1 節） | B 使用者在 Blender 另做；C 另找素材 | 照建議，加「烘成 FBX」的條件。初稿「在組合規則裡取第 0 幀、沒有 `aim_up` 時用瞄準偏移」的寫法已改掉 |
| Q3 | AK 在有步槍片段之前用什麼？ | **先 A 再 B**：先用手槍組（＋左手 IK）過渡；B（AK 的靜止持槍姿勢）由使用者在 Blender 做、交給卡片換上；獨立的 FBX，只改動畫集的指向 | C 等完整步槍片段 | 建議是 B（A 當過渡），使用者定成先 A 再 B，B 由使用者做 |
| Q4 | 持握批和 #397 的先後？ | **A**：持握批（T1）先，#397 改宣告（修訂 7）後接著做 | B #397 先、持握批再搬；C 合成一批 | 照建議 |
| Q5 | 基本組改成空手，可以嗎？ | **A**：基本組就是拳擊架式，**沒有另外的「單純空手」**；拳擊的第一人稱使用者自己調 | B 基本組維持手槍、另寫空手覆寫表 | 照建議；補「沒有單純空手」 |

**理由**：使用者沒有另外說；Q2 的條件理由是「其實是有動畫的，但是要付錢」——現在先湊，之後換付費動畫時只換檔，所以不能寫進程式。卡片的理由見第 4.4、4.2 節與第 9 節原本的取捨（上表「比過的選項」）。

**不是本卡的決定**（記下以免混）：Jab／Cross 輪流還是隨機、隨機的種子（#397 第 4.6 節末、第 10.1 節 D）。本卡只要求：無論選哪個，序號都從兩端都有的公開值算，不用各自的亂數，因為出拳會動上半身、改 Match 的命中形狀。

## 10. Revisit Conditions

- 出現第二種骨架（怪物、非人形）要拿同一把武器 → 重看第 4.6 節 B（持握種類那一層）。
- 換槍的跳動（拔槍途中再換、撿起、重生）被試玩指出 → 重看要不要存中斷時的權重（新狀態）。
- 第三人稱有了拔收片段 → 第 4.4 節的 `lowered` 換成片段（時刻不變，仍由 `ActiveItem` 推）。

## 11. 沒查到、未確認的

- Lyra 的源碼（要 Epic 帳號）、空手時用哪個 layer、`PickBestAnimLayer` 的實作。
- Source 的第三人稱有沒有拔槍的 gesture（HL2MP 的 `SetAnimation` 沒看到，`hl2mp_player.cpp:739-880`；別的分支沒查）。
- `Punch_Jab`／`Punch_Cross`／`Idle_Loop` 第 0 幀的實際樣子（沒有開畫面看；T1 烘架式時看）。
- UAL 片段清單是用 `strings` 抽的名字，不是 loader 讀出來的（有幾個帶亂碼尾巴的重複名，例 `Pistol_Reloadtgj`，是 FBX 裡的其他字串，不當成片段）。
- 有沒有能放進公開 repo 的 CC0 步槍或拳擊片段。
