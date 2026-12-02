# 第三人稱持握：事前宣告（`v8-arch-gyo2-tp-holding`）

依「手上拿什麼」切換第三人稱的姿勢與動畫。#409 研究的 T1（研究裡的代號 `v8-product-pvp-tp-holding`，同一批）。

## 0. 狀態與根據

- **狀態**：**使用者 2026-12-02 動工前核准**（「#410 照建議」，P1～P4 都選 A；同時改判烘的腳本不進 repo，第 3.6 節）。實作等 #384 合併。作者 Opus 5.5／high（任務卡「第三人稱持握批」，GYO2 重建主會話開出，HANDOFF `v8-arch-gyo2-tp-holding-card`）。
- **上段**：資料格式（`animations.animset.json` 升版、`weapon.json` 加 `third_person`）；姿勢進 Match 的命中形狀（決定性：Match 與 Client 要推出同一個姿勢）。
- **動工條件**：#384 換槍合併進 `gyo2`，再把 `gyo2` merge 進本分支（不 rebase、不 force push）。
- **順序**（Q4＝A，使用者定）：#384 換槍 → 本批 → #397 揮拳（修訂 7 已照本批的介面改寫）。
- **讀的版本**：
  - `gyo2` `bd539952`（含 #409 合併 `e728f69a`）。
  - #384 `origin/claude/gyo2-weapon-switch` `b08b77cd`（未合併）。主會話 brief 寫的分支名 `claude/nervous-bohr-72d3d6` 在 origin 上不存在；#384 的程式以這個分支為準。
  - #397 `origin/claude/gyo2-unarmed-punch` `50fe324a`（修訂 7，未合併）。
  - #363 研究 `animation-layers-ik-stance-research.zh-Hant.md`（D1～D9 已定）。
- **依據**：
  - #409 研究 `research/third-person-holding-states.zh-Hant.md`（`487cef06`，含使用者的 Q1～Q5，第 9 節）。
  - HANDOFF `v8-arch-gyo2-tp-holding-q1-q5`。原話照錄：Q1「可以Q1照建議」；Q2「Q2 照建議，其實是有動畫的，但是要付錢，所以目前，先這麼作，但是，不要寫成硬編碼，直接在切成性的fbx。統一的資產管理。」複述後「對，烘成新的 FBX」；Q3「A 和 B 不衝突，可以先 A 當過渡，等你做好 B 再換。」「我自己。我做好B後給妳換。」；Q4「Q4 照建議」；Q5「Q5 換成拳擊姿勢，沒有單純的空手。（拳擊的第一人稱我自己調）」。
  - HANDOFF `v8-arch-gyo2-linux-hold-1202`：用 Linux 的工作等使用者說可以。

### 0.1 用遊戲的例子

你手上沒拿槍（現在是 `ActiveItem.slot` 指到空格；#397 之後是拿拳頭）。對手看到你雙拳舉在臉前，這是拳擊架式。

你撿起射釘槍、按 `1`。射釘槍舉起，姿勢和今天一模一樣。

再按 `2` 換 AK：
1. 收槍 0.367 秒，雙手垂到身側（`lowered`）。
2. 手垂到底的那一刻，槍模型換成 AK。
3. 拔槍 0.6 秒，手從身側舉起。

AK 現在借手槍的姿勢。等你在 Blender 做好 AK 的持槍姿勢交給卡片，卡片只改 AK 那張表的指向。

這段時間對手打你的頭，Match 算的頭的位置，就是對手畫面上「垂手到一半」的那個頭。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 誰定的、出處 | 掛在它上面的 |
|---|---|---|
| 第 2 層（播放器）不進 Engine，遊戲從 tick 推算 | 使用者，HANDOFF `v8-arch-gyo2-anim-layers-decisions` D1 | 第 3.3 節：過渡權重是 tick 的函式 |
| 逐骨混合、additive、two-bone IK 已在 model | 同上 D2、D3；已實作（`engine/modules/model/include/engine/model/Animation.hpp:57-123`） | Engine 不改 |
| 第三人稱＝基本組＋每把武器的覆寫表；覆寫表放 `weapon.json` | D4；U1（`v8-arch-gyo2-weapon-model-u1-folders`） | 第 3.1 節 |
| Match 用混合中的姿勢擺命中形狀 | D6 | 第 3.5、4 節 |
| 左手 IK 兩端都跑（Match 也跑） | D5 (b)；#363 第 8 節的 G3 `v8-product-pvp-left-hand-ik` | 第 7 節：IK 不在本批 |
| 換槍經垂手的中間姿勢，不加同步狀態 | Q1＝A | 第 3.3 節 |
| 拳擊架式烘成新的 FBX、走統一的資產管理，不寫進程式與組合規則 | Q2 | 第 3.6 節 |
| AK 先借手槍組；使用者做好 AK 的靜止姿勢後只改指向 | Q3 | 第 3.1 節 AK 的表 |
| 基本組就是拳擊架式，沒有單純空手；拳擊第一人稱使用者自己調 | Q5 | 第 3.1 節；第一人稱不在本批 |
| `ActiveItem{slot, target, since, readyTick}` 公開複製、回滾；收槍期間 `slot` 是舊欄，收完換成新欄 | #384 宣告第 4.2 節；`world/Components.hpp:234-246`（#384 分支） | 第 3.3 節：兩段都只看 `slot` |

**這件事 Engine 要解決，還是作者能處理？** 作者能處理（#409 第 1、3 節）。取樣、混合、additive 都在 model。「拿什麼用哪組」「怎麼過渡」「空手長什麼樣」都是遊戲的規則與資料。本批不改 Engine。

### 0.3 結論

- 角色的基本組從手槍組改成拳擊架式。架式來自一個新的 FBX：卡片用 Blender 從 UAL1 的片段烘出來。執行期只把它當成一般的片段庫，不知道它是怎麼做出來的。
- 每把武器在 `weapon.json` 寫 `third_person` 覆寫表。射釘槍與 AK 的表都指向今天的 `Pistol_*`，所以拿射釘槍時的姿勢逐位元不變。
- `CharacterRig` 改成「片段池＋組」：允許多個片段庫，同一個片段只 retarget 一次。基本組是第 0 組，第 w 把武器是第 w+1 組。
- 持握的組與垂手的權重，都從 `ActiveItem`、手上的武器、靜態資料和 tick 推出來。不加複製狀態。
- Match（`JudgeShots`）和 Client（`PoseCharacters`）用同一組函式組出輸入，再用同一個 `ComposeBody`。
- 介面留給 #397：一個 role 可以寫片段陣列；`AnimationInput` 帶片段序號；覆寫表可以改開槍動作的跨度。

## 1. 成熟方案

各家的對照在 #409 第 2 節（Bevy、Source、Unity、Lyra、Godot 的源碼與文件），這裡不重抄。本批用到的幾點：

- **找不到就用基本組**：Source 的 `ActivityOverride` 查不到就回原值（`basecombatweapon_shared.cpp:2470-2488`）。Unity 的 override 沒填就用原片段（`AnimatorOverrideController.bindings.cs:20-21`）。本批的覆寫表照這個做。
- **伺服器自己推出影響命中的動畫輸入，不傳姿勢**：Source 的 lag compensation（`player_lagcompensation.cpp:45-124`）、Unity Netcode 的 ghost 元件（`GhostAnimationGraphAsset.cs:23-33`）。本批照這個做：兩端從同一組公開的值推。
- **Bevy（主參考）**：片段是圖的葉節點，「選哪組、何時切」由作者的 system 決定（`crates/bevy_animation/src/graph.rs:214-238`、`transition.rs:78-130`）。和 gyo2 的差別只有時間來源：Bevy 用 `Time` 的 delta，gyo2 用 tick（D1，#363 R1）。本批不加新型別：`ComposeBody` 多吃「組」與「垂手權重」，多一次 `Model::Blend`。
- **烘出來的片段和原有片段走同一條路**：asset 處理宣告（`asset-processing-declaration.zh-Hant.md` 第 2 節）裡，Bevy 與 Godot 的共同點是「作者與 loader 只看見來源的名字；沒有處理器的檔原樣用」。烘好的 FBX 是來源檔，FBX 沒有處理器，組裝時原樣複製。本批不加處理器。

## 2. 現況（#384 分支 `b08b77cd`）

- **只有一組片段**：`Clip` 是 16 個 role（`character/CharacterRig.hpp:38-42`），`rig.clips` 是 `std::array<AnimationClip, 16>`（`:72`）。名字寫死在 `kClipNames`（`CharacterRig.cpp:29-31`）。只准一個片段庫，多一個就報錯（`:210-217`）。
- **基本組全是手槍**：`characters/player/animations.animset.json`（version 1）的 `idle`、`aim_*`、`shoot`、`reload` 是 `Pistol_*`，其他是 UAL1 的走跑跳蹲死。
- **合成**（`CharacterRig.cpp:290-362`）：
  - 下半身：`Idle`／`Walk`／`Jog` 混（或跳、死）。
  - 上半身：`AimNeutral` 第 0 幀與 `AimUp`／`AimDown` 第 0 幀混，再疊「動作片段相對它第 0 幀的動作量」（手寫的迴圈 `:350-361`）。
- **換槍不影響身體**：`AnimationInputOf` 的 `change` 預設 `{}`，註解寫「the body's do not」（`world/PvpWorld.hpp:276-289`）。`JudgeShots` 不傳 `change`（`PvpWorld.cpp:683-690`）。`ResolveActions` 不讀 `hideStart`～`drawEnd`（`sim/PlayerAnimation.cpp:161-204`）。
- **Client 的對手**：`PoseCharacters` 用 `AnimationInputOf(..., ReloadOf(HeldView), seen, step)`，也不傳 `change`（`client/ClientWorld.cpp:895-901`）。只有第一人稱讀 `HeldView.change`（`:1024`、`:2724-2725`）。
- **`HeldChange` 只在 Client 組**：`HeldViewOf` 用 `FinalWeaponRules` 的 `hideSeconds`／`drawSeconds`（`ClientWorld.cpp:1957-1959`）。
- **摘要**：`CharacterDigest` 收 16 個片段的每個 key（`world/ContentHash.cpp:192-210`）。
- **`body_action`**：`weapon.json` 必填、只能是 `"shoot"`（`sim/WeaponRules.cpp:77-79`），只進 `rulesDigest`（`ContentHash.cpp:55`），沒有別的程式讀它。
- **hitbox**：掛在 `pelvis`、`spine_01`、`spine_03`、`Head` 與腿（`characters/player/hitbox.json`）。手臂沒有形狀。上半身的根是 `spine_01`（`presentation.json`）。

## 3. 做法

### 3.1 資料格式

**角色的基本組** `characters/player/animations.animset.json`，version 1 → **2**：

```json
{
  "version": 2,
  "clips": {
    "idle":        { "model_asset_id": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Idle_Loop" },
    "aim_up":      { "model_asset_id": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Aim_Up" },
    "aim_neutral": { "model_asset_id": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Aim_Neutral" },
    "aim_down":    { "model_asset_id": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Aim_Down" },
    "lowered":     { "model_asset_id": "object_fps_pvp.model.animation.ual1_mannequin", "clip": "Armature|Idle_Loop" },
    "walk": "（照舊）", "jog": "（照舊）", "jump_start": "（照舊）", "jump_loop": "（照舊）", "jump_land": "（照舊）",
    "death": "（照舊）", "hit": "（照舊）", "hit_head": "（照舊）", "crouch_idle": "（照舊）", "crouch_move": "（照舊）"
  }
}
```

- role 共 17 個：今天的 16 個加 `lowered`（換槍的垂手姿勢）。
- 基本組必須有 `shoot`、`reload` 以外的 15 個。`shoot`、`reload` 可以不寫：基本組不開槍、不換彈。
- `aim_*`、`lowered` 是靜止姿勢，取片段的第 0 幀（今天的寫法，`CharacterRig.cpp:329-333`）。不加「取哪一刻」的欄位。研究初稿的 `at_seconds` 照 Q2 拿掉了（#409 第 4.3 節）。
- 每個 role 的值是一個片段 `{ "model_asset_id", "clip" }`，或片段的陣列（至少一個）。陣列給 #397 的出拳用（第 3.4 節）。

**武器的覆寫表** `weapons/<w>/weapon.json` 頂層加選填的 `third_person`。version 不變（1），因為沒有這一欄的舊檔意思不變：用基本組。

```json
"third_person": {
  "clips": {
    "idle":        { "model_asset_id": "object_fps_pvp.model.animation.ual1_mannequin", "clip": "Armature|Pistol_Idle_Loop" },
    "aim_up":      { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Aim_Up" },
    "aim_neutral": { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Aim_Neutral" },
    "aim_down":    { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Aim_Down" },
    "shoot":       { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Shoot" },
    "reload":      { "model_asset_id": "…ual1_mannequin", "clip": "Armature|Pistol_Reload" }
  },
  "shot_seconds": 0.1666667
}
```

- `clips` 和基本組的 `clips` 同一個形狀，只寫要換的 role。沒寫的用基本組。
- **能覆寫的 role**：`idle`、`aim_up`、`aim_neutral`、`aim_down`、`lowered`、`shoot`、`reload`、`hit`、`hit_head`。
  - `walk`、`jog`、`jump_*`、`crouch_*`、`death` 不能覆寫，寫了是讀檔錯誤。
  - 理由：步態的長度決定 `walkCycleDistance` 等規則（`MakeAnimationRules`，`PlayerAnimation.cpp:95-111`）。`Locomotion` 是每個玩家帶著走的狀態，不能因為換槍而變。死亡整個身體歸死亡片段，和手上拿什麼無關。
  - 這是卡片自判。研究只寫「只寫要換的 role」，沒有限制。
- **`shot_seconds`**（選填，有限正數）：這把武器開一槍時上半身動作的跨度。沒有就用角色 `presentation.json` 的 `actions.shot_seconds`。#397 的拳頭填 0.5。研究的寫法不同，見第 10 節 P3。
- **合起來的檢查**（讀檔錯誤，訊息帶武器檔名）：
  - 每把武器合起來（基本組＋它的表）都要有 `shoot`：每把武器都會開槍。
  - 有 `rules.magazine` 的武器還要有 `reload`。
- 誰讀：`ParseWeapon` 讀成純資料，不碰模型。Match 與 Client 都讀，因為片段會改命中形狀。`viewmodel`、`world` 照舊只有 Client 讀。

**出貨的資料**：

| 檔 | 改成 |
|---|---|
| `characters/player/animations.animset.json` | version 2；`idle`、`aim_*` 指向拳擊架式 FBX；加 `lowered`（UAL1 `Idle_Loop`）；拿掉 `shoot`、`reload` |
| `weapons/nailer_v2/weapon.json` | 加 `third_person`：上面那張表（今天基本組的 6 個 `Pistol_*`），`shot_seconds` 等於今天 `presentation.json` 的值（0.1666667） |
| `weapons/patchwood_ak/weapon.json` | 加同一張表（Q3 的 A：先借手槍組）。之後使用者交 AK 的靜止姿勢 FBX（Q3 的 B），卡片只改 `aim_*`（和 `idle`）的指向，加一列 catalog |
| `asset_catalog.json` | 加 `object_fps_pvp.model.player.boxing_guard`（第 3.6 節） |

射釘槍的 `shot_seconds` 寫出來而不是省略，是為了讓這把槍的開槍動作不依賴角色檔的值。數值相同，姿勢不變。

### 3.2 載入：片段池與組

`CharacterRig` 的片段從「16 格的陣列」改成「片段池＋組」：

- `clips`：片段池（`std::vector<Model::AnimationClip>`），每個都已 retarget 到身體上。同一個（`model_asset_id`、`clip`）只 retarget 一次。射釘槍與 AK 的 `Pistol_*` 共用同一批。
- `sets`：第 0 組是基本組，第 w+1 組是武器表第 w 把（`weapons/weapons.json` 的順序）。每組是「role → 片段池的序號清單」（空＝用基本組）＋`shotSeconds`（選填）。
- 每個片段庫（`model_asset_id`）只讀一次 FBX，各自 `BindByName`，用角色 `character.json` 的 `animation_binding`（`ignored_source_nodes`、`translation_scale`）。
  - 今天的程式把 binding 寫成整個角色一份；拳擊架式 FBX 烘在 UAL 的骨架上，用同一份。
  - 以後出現骨架不同、要別的 binding 的片段庫：記成 RC，不在本批。
- 載入順序：
  1. 角色（基本組）。
  2. 武器表與物品表（`LoadWeaponsAndItems`，`PvpWorld.cpp:1249`）。
  3. 每把武器的組（新的函式，在 `LoadGameContent` 裡、武器讀完之後）。
- 讀檔錯誤（`std::optional`＋錯誤字串，照現有寫法）：
  - animset 不是 version 2。
  - 基本組少了必填的 role。
  - role 是空陣列，或不是物件也不是陣列。
  - 覆寫表寫了不能覆寫的 role，或不認得的 role。
  - 片段庫沒有那個片段，或 catalog 沒有那個 id。
  - 合起來少 `shoot`，或有彈匣卻少 `reload`。
  - `shot_seconds` 不是有限正數。
- **`CharacterDigest`**（`ContentHash.cpp:192`）：版本字串 `character/3` → `character/4`。
  - 收片段池的每個片段（照今天 `HashClip` 收每個 key）。
  - 收每組的 role → 序號與 `shotSeconds`。
  - 不收武器的規則：它們已在 `rulesDigest` 裡。
  - 覆寫表的片段會改 Match 的命中形狀，所以要進摘要：Client 和 Match 的表不同時，連線就會擋下。

### 3.3 持握與過渡（`sim/PlayerAnimation`，純函式）

`AnimationInput` 加兩欄：

- `holding`（`uint32`）：用哪一組。0＝基本組，w+1＝武器 w。
- `shotClip`（`uint32`，預設 0）：開槍那一格播第幾段（`shoot[shotClip % 段數]`）。本批的出貨內容沒有陣列，一律 0。#397 定規則、填值。

`ActionPose` 加三欄：

- `holding`：照抄 `AnimationInput.holding`。
- `lowered`（`float`，0～1）：垂手的權重。
- `shotClip`：照抄 `AnimationInput.shotClip`。

`ResolveActions` 算 `lowered`。四個時刻 #384 已經放進 `AnimationInput`：

```text
收槍中  hideStart ≤ now < hideEnd   lowered = (now − hideStart) / (hideEnd − hideStart)    0 → 1
拔槍中  drawStart ≤ now < drawEnd   lowered = 1 − (now − drawStart) / (drawEnd − drawStart)  1 → 0
其他                                lowered = 0
死亡                                lowered = 0（死亡整個身體歸死亡片段）
```

- **兩段都看 `slot`**：
  - 收槍時 `slot` 還是舊欄，`holding` 是舊武器的組：舊組混到垂手。
  - 收完的那一 tick，#384 把 `slot` 換成新欄、`target` 清 0（`PvpWorld.cpp:557-566`）。
  - 拔槍時 `holding` 是新武器的組：垂手混到新組。
  - 所以拔槍期間不需要知道舊武器，不加狀態（Q1）。
- **收槍優先**：拔槍途中再換（#384 允許），兩個區間會重疊。這時照收槍算，和第一人稱一樣（`ClientWorld.cpp:2724-2725` 先看 `Hide`）。
  - 新的收槍從新武器的完整姿勢開始混，畫面跳一下。研究第 4.4 節已接受。
- **收槍時間是 0**：手上是空格或沒有武器時（`PutAwayTick` 收到 `nullopt`，`PvpWorld.cpp:482`），同一 tick 就收完。收槍區間是空的，直接進拔槍。
- **不混的情況**：重生、空手撿起武器（#384 的決定：不經收拔）。直接換組。和第一人稱相同。
- **開槍的跨度**：上半身的 `Shoot` 區間改用「這一組的 `shotSeconds`，沒有就用 `rules.shotSeconds`」。做法是 `AnimationRules` 帶每組的值，`ResolveActions` 照 `holding` 取。

### 3.4 合成（`ComposeBody`）

簽名不變（`rig`、`locomotion`、`actions`、`crouched`、`idleSeconds`、`out`）。`actions` 多帶 `holding`、`lowered`、`shotClip`。

- 「role 的片段」＝`sets[holding]` 有就用它，沒有就用 `sets[0]`。`shoot` 取 `[shotClip % 段數]`，其他 role 取第一段。
- 下半身：照舊，用這一組的 `idle`。死亡、步態、跳、蹲照舊，片段來自基本組（第 3.1 節：這些不能覆寫）。
- 上半身：
  1. 照舊用這一組的 `aim_*` 混出俯仰。
  2. `lowered > 0` 時，再以 `lowered` 為權重，`Model::Blend` 混到這一組 `lowered` 片段的第 0 幀（只在上半身的節點）。
  3. 照舊疊動作量。
- **`lowered == 0` 時不呼叫 `Blend`**，走和今天完全相同的運算。所以拿射釘槍、不在換槍時，姿勢逐位元不變（第 6 節 A/B 守這件事）。
- 換槍期間每次多一次 `SampleClip` 與一次 `Blend`。只在換槍的 0.2～1 秒內。
- 手寫的 additive 迴圈（`CharacterRig.cpp:350-361`）**本批不換**成 `Model::ApplyAdditive`。兩者的數學不同：
  - `ApplyAdditive` 把 scale 也疊上去；手寫迴圈保留 base 的 scale。
  - `ApplyAdditive` 的旋轉經過 `Slerp(identity, change, 1)`；手寫迴圈直接乘。
  - 換了會讓射釘槍的命中形狀有微小改變，A/B 就不能逐位元比。研究 T1 列了這一項，所以列成第 10 節 P1。

### 3.5 Match 與 Client 用同一組輸入

在 `world/PvpWorld.hpp` 加兩個兩端共用的函式，並改 `AnimationInputOf`：

- `HeldChange HeldChangeOf(const ActiveItem&, const std::optional<sim::WeaponRules>& inHand)`：用手上那把的最終值（`hideSeconds`、`drawSeconds`），組法同今天的 `ClientWorld.cpp:1958`。`inHand` 沒有時，兩個秒數是 0。
- `std::uint32_t HoldingOf(std::optional<std::uint32_t> weapon)`：沒有武器時回 0，否則回 `weapon + 1`。#397 之後，`slot 0` 會回傳預設武器（拳頭），這個函式不用改。
- `AnimationInputOf` 的 `change` 拿掉預設值 `= {}`，加 `holding` 參數。這樣每個呼叫處都要明寫，不會有一端靜靜地少傳。註解改成「身體也讀」。

接線：

| 呼叫處 | 改法 |
|---|---|
| Match `JudgeShots`（`PvpWorld.cpp:683-690`） | 目標的 `ActiveItem`＋`WieldedBy` 的結果 → `HeldChangeOf`、`HoldingOf`。`Wielded` 要帶武器表的序號（今天只有 `item` 與 `rules`，`Wielding.hpp:46-49`） |
| Match `AnimatePlayers`（`:741`） | 一樣傳，讓兩處的輸入一致。`Advance` 不讀這些欄，結果不變 |
| Client `HeldViewOf`（`ClientWorld.cpp:1957-1959`） | 改用 `HeldChangeOf` |
| Client `PoseCharacters`（`:895-901`） | 傳 `HeldView` 的 `change`，以及從 `HeldView.weapon` 算出的 `HoldingOf`。沒有 `HeldView`（手上沒武器）時，傳 `{}` 與 0 |

**為什麼兩端會一致**：

- `ActiveItem` 是公開複製的。
- 手上的武器（`ItemIn`、`Item.definition`）是 I1 複製的。
- 武器的規則與覆寫表是靜態資料，有 `rulesDigest`、`characterDigest` 擋。
- 時刻都是 tick。

所以兩端的 `holding`、`lowered` 是同一組值的同一個函式。跨平台不要求逐位元相同，只有 Match 判命中（PV6）。

**回滾**：Client 預測的是自己。自己的第三人稱身體不畫，所以只要 `ActiveItem` 能回滾（#384 已經可以）。

### 3.6 拳擊架式 FBX：怎麼烘、放哪、怎麼進資產管理

**工具**：本機的 Blender 4.5.8 LTS（`/Applications/Blender.app`，`--version` 2026-12-02 讀到），用 headless 跑：

```bash
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python <art-source>/boxing_guard.py -- <UAL1_Standard.fbx> <輸出.fbx> <輸出.blend>
```

`<art-source>`＝主 checkout 的 `build/art-source/object_fps_pvp/characters/player/boxing_guard/version01/`。

**腳本不進 repo**（使用者 2026-12-02 已定）：

- 原話：對「怎麼烘只寫在腳本 `games/object_fps_pvp/animations-src/` 裡」，使用者回「不需要，直接給我修改好的fbx就可以。不要污染repo」。經主會話轉來。
- 腳本放上面那個 art-source 資料夾（git 不追蹤），和 `.blend`、烘的紀錄放在一起。repo 不加 `animations-src/` 資料夾。
- **卡片的理解**：「不要污染 repo」指的是烘的腳本，不是 FBX 本身。遊戲執行時要讀得到 FBX，所以 FBX 照下面的「放哪」進 repo、登記 catalog，和其他角色動畫一樣。理解不對時，使用者會再說。
- 「架式＝`Punch_Jab` 第 0 幀＋`Idle_Loop` 的呼吸」這個配方，只在 art-source 的腳本與烘的紀錄裡。
- 執行期（C++）與資料（animset、覆寫表）只看到「`idle` 是 `Armature|Boxing_Idle_Loop`」。這就是 Q2 的「不寫死在程式或組合規則」。

**交付**：實作段烘好後，先用 SendUserFile 把 `boxing_guard.fbx` 直接交給使用者看。再照下面的「放哪」放進 `characters/player/animations/`、登記資產管理。

**烘的內容**（全部在 UAL mannequin 的骨架上、UAL 的節點名）：

| 片段 | 長度 | 內容 |
|---|---|---|
| `Boxing_Idle_Loop` | 同 `Idle_Loop` | 每一幀：上半身（`spine_01` 與以下）＝架式疊上 `Idle_Loop` 這一幀相對它第 0 幀的動作量（和執行期疊動作量的算法相同：平移相加、旋轉在節點自己的空間右乘）；下半身＝`Idle_Loop` 這一幀 |
| `Boxing_Aim_Neutral` | 一幀 | 架式（`Punch_Jab` 第 0 幀，全身） |
| `Boxing_Aim_Up`／`Boxing_Aim_Down` | 一幀 | 架式；只有軀幹到頭（`spine_01`、`spine_02`、`spine_03`、`neck_01`、`Head`）再疊上 `Pistol_Aim_Up`（或 `_Down`）相對 `Pistol_Aim_Neutral` 的旋轉。手臂保持架式的局部姿勢，所以拳頭跟著軀幹抬低 |

- 骨頭清單是腳本的常數。節點名以 UAL1 實際的名字為準，實作時用腳本列出來確認。
- 匯出：只匯出 Armature 與這四段 action，不帶網格（catalog 設 `meshes: false`）。
- 座標軸、單位、Armature 縮放照 UAL1 原檔：匯入時記下來，匯出時照設。
- 這一點是風險：#381 的 AK 片段吃過 Armature 縮放的虧（`weapon-model-apply-declaration.zh-Hant.md:110`）。所以有下面的 probe，對不上就停（第 9.3 節）。

**放哪**（照 #409 第 7.1 節）：

| 東西 | 位置 | git |
|---|---|---|
| 烘好的 FBX | `assets/object_fps_pvp/characters/player/animations/boxing_guard.fbx` | 追蹤 |
| catalog | `asset_catalog.json` 加 `{"id": "object_fps_pvp.model.player.boxing_guard", "type": "model", "path": "characters/player/animations/boxing_guard.fbx", "settings": {"meshes": false, "textures": false}}` | 追蹤 |
| 出處 | `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md` 加一列（衍生自 UAL1，CC0；在 Blender 烘出、原始檔與腳本在 art-source；Blender 版本；輸出 SHA-256）；`docs/object_fps_pvp/assets.zh-Hant.md` 照現有規則加一列 | 追蹤 |
| 烘的腳本、`.blend` 與烘的紀錄（輸入與輸出的 SHA-256、Blender 版本、骨頭清單） | 主 checkout 的 `build/art-source/object_fps_pvp/characters/player/boxing_guard/version01/`。給使用者之後在 Blender 裡手調 | 不追蹤 |
| 對齊的 probe 與輸出 | 主 checkout 的 `build/evidence/gyo2-tp-holding/bake/` | 不追蹤 |

**進資產管理**：

- 照 asset 處理宣告：catalog 的 `path` 是來源檔。FBX 沒有處理器，組裝時原樣複製。部署與打包從部署的 catalog 推必要檔（`package_contract.py`）。不加處理器，不改建置。
- 執行期和 UAL 片段同一條路：`LoadFbx` → `BindByName` → `Retarget`。

**對齊的 probe**（一次性，證據不進 repo）：用遊戲的載入路徑讀烘好的 FBX，retarget 到 `Player_V20` 後比：

1. `Boxing_Aim_Neutral` 第 0 幀與 `Punch_Jab` 第 0 幀：上半身每個節點的模型空間位置差 ≤ 1 mm。
2. `Boxing_Idle_Loop` 與 `Idle_Loop`：長度相同；在 0、¼、½、¾ 處，下半身每個節點的位置差 ≤ 1 mm。
3. `Boxing_Aim_Up` 與 `Boxing_Aim_Neutral` 的 `Head` 位置差，和手槍組的同一個差，方向相同。

這三條只用來確認烘這一次對不對，**不做成 repo 的測試**。之後換成付費動畫時，這些條件本來就不該成立（測試守機制，不守這一次的配方）。

**看畫面**：架式、俯仰、`lowered`（`Idle_Loop` 第 0 幀）好不好看，要使用者看。研究第 7 節列的三件未確認在這裡收：

- `Punch_Jab` 第 0 幀是不是架式。
- 烘出來的俯仰好不好看。
- `Idle_Loop` 第 0 幀當 `lowered` 好不好看。

看畫面要使用者在場，先問。

**之後換付費動畫**：新 FBX 進 `characters/player/animations/`、catalog 加一列（或沿用同一個 id、換檔），改 animset 的指向。程式不改。付費素材能不能放進公開 repo，由使用者確認授權。

**重烘的位元組**：Blender 的 FBX 輸出是否逐位元可重現，**未確認**。進 repo 的檔是資產本身，出處表記它的 SHA-256。重烘得到不同位元組時，以進 repo 的那一份為準。

### 3.7 文件（和實作同一個 PR）

- 程式頭的契約註解：`sim/WeaponRules.hpp:1-17`（`third_person`）、`character/CharacterRig.hpp:3-13`（片段池、組）、`sim/PlayerAnimation.hpp`（`holding`、`lowered`、`shotClip`）、`world/PvpWorld.hpp` 的 `AnimationInputOf`（「身體也讀」）。
- `docs/object_fps_pvp/assets.zh-Hant.md`、`LICENSES/SOURCES.zh-Hant.md`（第 3.6 節）。
- 其他提到 animset 的文件：實作時用 `git grep` 找，只改現行的契約文件，不改舊計畫與 dev_log。
- dev_log：`docs/dev_logs/2026_12_xx_gyo2_tp_holding.zh-Hant.md`。和最後一步同一個變更，記：
  - 烘的紀錄。
  - A/B 的結果。
  - 允許不同的摘要。
  - 改判定的檢證。

## 4. 決定性

| 用到的 | 來源 | 複製、回滾 | 本批要加嗎 |
|---|---|---|---|
| `slot`、`target`、`since`、`readyTick` | `ActiveItem` | 公開複製、回滾、進權威 hash（#384） | 不加 |
| 那一格是哪把武器 | `ItemIn`＋`Item.definition` | I1 已複製 | 不加 |
| 收拔秒數 | 武器最終規則（`FinalWeaponRules`） | 靜態資料＋已複製的物品 | 不加 |
| 覆寫表、片段、`shot_seconds` | `weapon.json`、FBX | 不複製；進 `characterDigest` | 摘要加 |
| 片段序號 `shotClip` | #397 的規則 | #397 定（從已複製的值算） | 本批固定 0 |

**結論：不加複製或回滾狀態，不改交換內容，`PlayerInput` 的 codec 不變。**

**權威 digest**：不變。持握與姿勢都不進權威 hash；命中的結果（`ShotRecord`、`HitRecord`、`hp`）會因姿勢而變，只在空手或換槍中被打時才會。

## 5. 測試（外部確認；本機 CPU＋L1 三平台；標籤照檔案原本的）

**讀檔**（`object_fps_pvp.logic`，cpu）：

- `third_person`：一個片段、片段陣列、`shot_seconds` 讀得進來。
- 以下是錯誤：
  - 不認得的 role。
  - 不能覆寫的 role（`walk`、`death` 各一）。
  - 空陣列。
  - role 不是物件也不是陣列。
  - `shot_seconds` 是 0、負數、非數字。
  - `third_person` 不是物件，或 `clips` 不是物件。
- animset：version 1 是錯誤；少 `lowered` 是錯誤；沒有 `shoot`、`reload` 讀得進來。

**載入**（`object_fps_pvp.world`，cpu；出貨內容＋臨時內容）：

- 出貨：
  - 基本組的 `idle` 來自拳擊架式 FBX。
  - 射釘槍與 AK 的 `aim_neutral` 是同一個池序號：同一個片段只 retarget 一次。
  - 有兩個片段庫。
- 臨時內容：
  - 武器合起來沒有 `shoot` → `LoadGameContent` 的錯誤寫出武器檔名。
  - 有彈匣的武器沒有 `reload` → 同上。
  - 指到片段庫沒有的片段 → 錯誤寫出片段名。
  - 兩個片段庫有同名的片段、各被一組用 → 兩段不混用（池的鍵是 id＋片段名）。

**摘要**（`ModeTests.cpp:171` 那條擴充）：

- 改基本組 `lowered` 的指向、改一把武器表的一個片段、改 `shot_seconds`，`characterDigest` 都會變。
- 改不在任何組裡的東西時不變：例如 catalog 多一個沒用到的模型。

**過渡權重**（`AnimationTests.cpp`，純函式）：

- 收槍前 0。
- 收槍中段約 0.5，收槍結束的前一刻接近 1。
- 拔槍開始 1、中段約 0.5、結束後 0。
- 收槍與拔槍重疊時照收槍。
- 死亡時 0。
- `hideStart == hideEnd` 時不除以 0，直接看拔槍。
- 開槍的跨度照組：有 `shotSeconds` 的組用它，沒有用 `rules.shotSeconds`。

**合成**（`WorldTests.cpp:568` 附近，出貨內容）：

- 基本組與射釘槍的組，`Head` 的位置不同（差超過 1 cm）：組有被用到。
- `lowered = 1` 時，上半身節點等於「這一組 `lowered` 第 0 幀＋動作量」。下半身和 `lowered = 0` 時相同。
- `shoot` 有兩段時（臨時內容），`shotClip` 0、1、2 各取第 1、2、1 段。
- 覆寫表沒寫的 role 用基本組的片段。

**Match 判命中跟著組走**（`SwitchTests.cpp`，兩個模式各跑，cpu）：

- 射線由測試從 Match 的形狀算出來，不寫死座標：穿過「拿射釘槍時頭的形狀」、卻不碰「空手時任何形狀」的射線。
- 對手拿射釘槍時記成 `Head`；對手空手時是 `Miss`（或打到牆）。
- 換槍中段：Match 擺的頭，在「射釘槍的完整姿勢」與「垂手」之間。

**Match 與 Client 一致**（`SwitchTests.cpp` 的 `Session`，Match 與兩個 Client 在同一個行程，cpu）：

- 玩家 1 站著不動、由射釘槍換成 AK。在收槍前、收槍中、收完、拔槍中、拔完各取一點。
- 比較：Client 2 畫玩家 1 用的命中形狀（`ClientCharacters.shapes`，準星用的就是它），和 Match 在 Client 2 顯示的那個 tick 算出的形狀。
- 容許差：小於 1 mm。Client 用內插時間軸的秒數，兩邊浮點不逐位元相同（PV6）。
- **先確認這個測試分得出對錯**：動工時先量 `lowered` 0 與 1 的頭、胸位置差。差不到容許差的 10 倍時，改成直接比兩端交給 `ComposeBody` 的輸入（`holding`、四個時刻），並在 PR 裡寫明。
- 再比一次「空手 → 撿起射釘槍」：不混，兩端在同一個 tick 換組。

**既有的**：

- `ClientTests.cpp:1951`（第三人稱握法）、第一人稱的測試：不動。
- `AnimationTests.cpp:68` 的優先序：照舊，再多一條「垂手和受擊同時發生時，受擊的動作量照疊」。

## 6. A/B：只拿射釘槍時，核心 PvP 的結果不變

照 I1 第 6 節的腳本與比法（`CorePvpScript` 多印的結果行、`ab.py`）。base＝動工時的 `gyo2`（含 #384）。

- **設定**：每個玩家照 I1 的做法拿一把射釘槍與子彈。沒有人空手被打，沒有人換槍。
- **必須相同**：全部結果行（位置、命中、部位、血量、生死）。
- **允許不同**：
  - `characterDigest`：片段池、組、版本字串。
  - P2 選 A 時的 `rulesDigest`：拿掉 `body_action`。
  - `--report` 的 protocol hash 與 `DatasetReport`。
  - 每一種都寫進 dev_log。
- **不比**：空手、換槍、AK 的場次。這些本來就該變（Q1、Q5），由第 5 節的測試守。
- **probe 自己的檢出力**：故意把射釘槍表的 `aim_neutral` 指到 `Pistol_Aim_Down`，A/B 要報不同。
- 證據放主 checkout `build/evidence/gyo2-tp-holding/ab/`。

## 7. 不做

- **左手 IK**（Q3 的 A 寫了「＋左手 IK」）：這是 #363 的 G3 `v8-product-pvp-left-hand-ik`。照 D5 (b)，Match 也要跑，Match 要讀握點。研究 `487cef06` 第 8 節寫「和 T1 是不同批，誰先由主會話排」。本批 AK 先借手槍組，**左手不握護木**。見第 10 節 P4。
- 第一人稱的任何改動。拳擊的第一人稱使用者自己調（Q5）。
- 拳頭（`fists`）、`default_weapon`、出拳的序號規則：#397。
- AK 的靜止持槍姿勢：使用者在 Blender 做（Q3 的 B）。交來時只改 AK 表的指向，不另開批。
- 換槍時腿的過渡。腿在收完的那一 tick 從舊組的 `idle` 換到新組的。射釘槍與 AK 同是 `Pistol_Idle_Loop`，看不出來；空手與拿槍之間會跳一下，命中形狀兩端一致。記成 RC。
- 手寫的 additive 迴圈換成 `ApplyAdditive`：第 10 節 P1。
- `Locomotion` 依持握而變（拿重槍走得不同）：沒有需求。

## 8. DI 與 RC

**Design Invariants**（本批起守）：

1. 持握的組與垂手的權重，只從 `ActiveItem`、手上的武器、靜態資料與 tick 推出。不加複製或回滾狀態。
2. Match 擺命中形狀與 Client 畫對手，用同一組輸入函式（`HeldChangeOf`、`HoldingOf`、`AnimationInputOf`）與同一個 `ComposeBody`。
3. 執行期不分「烘的片段」與「原有的片段」。片段怎麼做出來的，只在 art-source（repo 外）的腳本與烘的紀錄裡。
4. 影響命中形狀的資料（片段、組、跨度）都進 `characterDigest`。

**Revisit Conditions**：

- 出現第二種骨架（怪物、非人形）要拿同一把武器 → 重看 #409 第 4.6 節 B（「持握種類」那一層）。
- 片段庫需要不同的 retarget 設定 → 每個庫帶自己的 binding。
- 換組時的跳動（拔槍途中再換、腿的換組、撿起、重生）被試玩指出 → 重看要不要存中斷時的權重，或讓腿也經過垂手。
- 第三人稱有了拔收片段 → `lowered` 換成片段，時刻照舊由 `ActiveItem` 推。
- G3 動工 → 握點放 `third_person` 旁或 `world/character.json`，由 G3 定；IK 套在第 3.4 節的混合之後、`ModelSpace` 之前。

## 9. 分批、估計、停止條件、改判定的檢證、突變

### 9.1 分批、模型／檔位

一個 PR、一條功能線，目標 `gyo2`。本 draft PR 先放宣告，核准後同一個分支接著實作（少開 PR）。

```text
v8-arch-gyo2-tp-holding（一個 PR，開向 gyo2；#384 合併、gyo2 merge 進來後開工）
├─ 第 0 步｜Opus/medium｜下段｜merge origin/gyo2；對照 #384 合併後的名字；A/B 基準
├─ 第 1 步｜Opus/high  ｜上段｜烘拳擊架式 FBX（腳本在 art-source）、對齊 probe；
│                              FBX 用 SendUserFile 交使用者，再進 repo、catalog、出處
├─ 第 2 步｜Opus/high  ｜上段｜animset v2、third_person、片段池與多庫、組、characterDigest；讀檔與載入測試
├─ 第 3 步｜Opus/high  ｜上段｜AnimationInput／ResolveActions／ComposeBody；HeldChangeOf、HoldingOf；
│                              Match 與 Client 接線；判命中與一致測試（兩個模式）
├─ 第 4 步｜Opus/medium｜下段｜A/B、相關突變、文件、dev_log；改判定的檢證由另一個檢證者 Opus/high 照實際資料確認
└─ 第 5 步｜Opus/high＋Fable/high｜設計審查（Opus/high）、純粹的 Code Review（Fable/high，只給 git 範圍）、
                               處置、dispatch L1 三平台；使用者看畫面
```

| 步 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 |
|---|---|---|---|---|
| 0 | 下段（合併、基準） | Opus／medium | — | 第 4 步一起 |
| 1～3 | **上段**：資料格式；姿勢進 Match 的命中形狀（決定性） | Opus／high | 設計審查 Opus／high；純粹的 Code Review Fable／high | Opus／high |
| 4 | 下段（執行與紀錄）；檢驗上段的成果，不用小的模型 | Opus／medium | — | Opus／high（不是實作者，只拿第 6 節、第 9.4 節與 probe 的輸出） |
| 5 | 審查與處置 | 處置 Opus／high | 同第 1～3 步 | Opus／high |

- 除了純粹的 Code Review 用 Fable，模型都不超過主會話（Opus）。
- 第 3 步的時間點（收拔區間的邊界、重疊）屬「決定性、容易錯」。照 `xhigh-only-for-investigation` 仍用 high，改用測試與突變守住。
- 建置、測試、突變在本機 Mac（CPU）。
- 驗收以 L1 三平台（linux-x64、windows-x64、macos-arm64）為主。看畫面要使用者在場，先問。
- **Linux 主機的驗收（實作段才做）**：在 Linux 主機（192.168.3.20，CI 的參考；SSH 只用 `~/.ssh/id_ed25519_karasu_yomi`＋`IdentitiesOnly`）重跑本批的 CPU 測試，並在合併前背景完整跑一次突變。照 `v8-arch-gyo2-linux-hold-1202`，要等使用者說可以才開始；主機開了也不自己開始。連不上就回報，不卡住。
- 宣告段不連 Linux 主機。寫宣告時，在讀到 `-linux-hold-1202` 之前試連過一次（只連線、沒有執行任何東西），結果是 `Connection refused`。

### 9.2 估計

| 步 | 估計 |
|---|---|
| 第 0 步 | 1 小時 |
| 第 1 步 | 3 小時（含 Blender 匯出設定的試錯） |
| 第 2 步 | 4 小時 |
| 第 3 步 | 5 小時 |
| 第 4 步 | 3 小時 |
| 第 5 步 | 3 小時（不含使用者看畫面） |

任一步超過估計 1.5 倍就停下回報。

### 9.3 停下回報的條件

停下時不 commit 修正。回報開頭寫：停下的理由、用掉的時間、知道了什麼。

1. 開工時 #384 還沒合併進 `gyo2`。
2. #384 合併後，`ActiveItem`、`HeldChange`、`AnimationInput` 四個時刻的意思和第 3.3 節不同。只是名字或位置不同時照改，不停。
3. 烘的 FBX 對不上 probe 的第 1、2 條（> 1 mm），改匯出設定也修不好。
4. 要改 Engine（model、asset、render、建置的處理器）才做得下去。
5. 第 6 節 A/B 有任何一行不同。
6. 第 9.4 節以外，有既有測試的期望值非改不可。
7. #397 在本批動工前，改成要不同的介面（例：片段序號不放在 `AnimationInput`、跨度欄名不同）。
8. 任一步超過估計 1.5 倍。
9. 要跑重的本機 GPU 量測、看畫面、用 Linux 主機：先問。

### 9.4 改判定的檢證

| 項目 | 改了什麼 | 守的性質與誰接著守 |
|---|---|---|
| `WorldTests.cpp:568`「the character loads with its skeleton, sixteen clips, seven hit shapes…」 | 「16 個片段」改成「基本組有 15 個必填 role、`lowered` 在內；片段池的大小」 | 守的性質（角色讀得進來、形狀 7 個、頭的高度範圍、蹲下頭變低）不變，只換數片段的方式 |
| `ModeTests.cpp:171` 的摘要測試 | 改的對象從 `rig.clips[i]` 換成片段池的片段；多三條（第 5 節） | 「片段變，摘要就變」仍守住，而且範圍更大 |
| #384 的「換槍不影響 Match 的姿勢」（#384 宣告第 4.3 節；`PvpWorld.hpp` 的註解） | 改成「影響」：換槍中的命中形狀跟著垂手 | 使用者的 Q1。新的判定由第 5 節「判命中跟著組走」「Match 與 Client 一致」守。今天沒有測試直接斷言舊的說法（2026-12-02 在 #384 分支 `git grep` 確認） |
| P2 選 A 時：`InventoryRulesTests.cpp:61,74,114,185,204-205` 的 `body_action` | 欄位拿掉，這幾條刪除 | 欄位不存在了，守的對象跟著消失；「選哪段片段」由覆寫表的讀檔測試守 |
| 刪除或合併的測試 | 只有 P2 選 A 的那幾條 | — |

守的性質、緩的面、緊的面、其他判定是否繼續守、證據位置，寫在 dev_log。檢證者 Opus／high 照實際資料確認。

### 9.5 突變（D184：新的、find 在改動範圍、殺它的測試被改）

新增約 16 個：

- `JudgeShots` 不傳 `holding`（一律基本組）。
- `JudgeShots` 傳 `HeldChange{}`。
- Client 的 `PoseCharacters` 不傳 `change`。
- `HoldingOf` 少加 1。
- 收槍與拔槍的權重對調。
- 收槍不優先（重疊時照拔槍）。
- `lowered` 不乘權重（一律 1）。
- `lowered` 也套到下半身。
- 覆寫表沒寫的 role 不回到基本組（用第 0 個池片段）。
- `shoot` 一律取第一段。
- 忽略 `shot_seconds`。
- 准許覆寫 `walk`。
- 拿掉「合起來要有 `shoot`」。
- 拿掉「有彈匣要有 `reload`」。
- 池的鍵只看片段名。
- `characterDigest` 不收組。

另外照 D184：

- 只跑這些，以及 find 落在改動範圍、或殺它的測試被改到的既有突變。
- 完整重跑在合併前背景跑一次（實作段）。要用 Linux 主機時照 `-linux-hold-1202`，等使用者說可以。

## 10. 決策點（只列和研究、使用者決定不同的地方）：已定

**已定（使用者 2026-12-02，主會話轉來）**：P1～P4 都照建議選 A。原話：「#410 照建議」。

| # | 問題 | 選項 | 建議與理由（已定：A） |
|---|---|---|---|
| **P1** | 研究 T1 列了「手寫的 additive 迴圈改用 `Model::ApplyAdditive`」，要在本批做嗎？ | **A** 本批不做。B 本批做，A/B 改成容許誤差比較 | **A**。兩者的數學不同（第 3.4 節）：射釘槍的命中形狀會微小改變，「只拿射釘槍時結果不變」就不能逐位元證明。它不是持握要的功能，留給需要逐骨遮罩的那一批 |
| **P2** | `rules.body_action` 留不留？#397 修訂 7 寫「留不留是持握批的事」，研究寫「在 #397 修訂 7 一起定」，兩邊互相交給對方。它是使用者 11-30 定的（#397 A4、H1：「開槍時上半身播什麼寫在 `rules.body_action`」） | **A** 拿掉：上半身播什麼由覆寫表的 `shoot` 決定，`body_action` 沒有程式讀，只進 `rulesDigest`。B 留著（只有 `"shoot"`） | **A**。覆寫表已經取代它的用途，留著就是一個沒有作用、卻必填的欄。拿掉會改 `rulesDigest` 與 I1 的讀檔測試（第 9.4 節） |
| **P3** | 開槍動作的跨度放哪？研究建議 `"shoot": { "clips": […], "span_seconds": 0.5 }` | **A** `third_person` 帶 `"clips"` 與 `"shot_seconds"` 兩欄（第 3.1 節）。B 照研究，跨度寫在 `shoot` 那一格裡 | **A**。role 的值只有一種形狀（片段或片段陣列），讀檔與錯誤訊息都簡單。跨度是這把武器的，不是某一段片段的。`clips` 和基本組同形；`shot_seconds` 和它覆寫的 `presentation.json` 的 `actions.shot_seconds` 同名。#397 要照選定的欄名寫 |
| **P4** | Q3 的 A 寫「AK 先用手槍組＋左手 IK」。左手 IK 要在本批做嗎？ | **A** 不在本批：AK 先借手槍組、左手不握護木；IK 是 G3，由主會話排（研究的寫法）。B 把 G3 併進本批 | **A**。照 D5 (b)，IK 要兩端都跑，Match 要讀武器的握點（今天只有 Client 讀 `world/character.json`）。這是另一個資料契約與判定面的改動，併進來會讓本批變大，A/B 也更難切 |

**卡片自判**（照源碼與命名可答，不列決策點；核准時一起看）：

- 覆寫表不能覆寫步態、跳、蹲、死亡（第 3.1 節）。
- ~~烘的腳本放 `games/object_fps_pvp/animations-src/` 進 repo~~：**使用者改判**（2026-12-02，原話「不需要，直接給我修改好的fbx就可以。不要污染repo」）。腳本放主 checkout 的 `build/art-source/`（git 不追蹤）；烘好的 FBX 先用 SendUserFile 交給使用者，再進 repo、登記 catalog。卡片的理解：「不要污染 repo」指腳本，不指 FBX（第 3.6 節）。
- `weapon.json` 版本不升、animset 升 2。
- 射釘槍的 `shot_seconds` 寫明。
- 收拔重疊時照收槍。

## 11. 未確認

- `Punch_Jab` 第 0 幀是不是好看的架式；烘出來的俯仰與 `lowered` 好不好看。第 1 步看畫面時收。
- UAL1 軀幹到頭的節點名是不是 `spine_01`～`spine_03`、`neck_01`、`Head`：hitbox 用的是 `Player_V20` 的名字，靠名字 retarget，所以推測相同。第 1 步用腳本列出確認。
- Blender 往返後 Armature 的縮放與座標軸是否和 UAL1 相同。由 probe 確認，不行就停。
- Blender 的 FBX 輸出是否逐位元可重現。
- #384 合併前會不會再改 `HeldChange`、`AnimationInputOf` 的形狀（第 9.3 節第 2 條）。
- `lowered` 0 與 1 的頭、胸位置差有多大（第 5 節「一致」測試的分辨力）。
- 付費拳擊動畫的授權能不能放公開 repo：使用者買的時候確認。

## 12. 動工前核准的清單

**已核准**：使用者 2026-12-02 在主會話「#410 照建議」（P1～P4 都選 A），經主會話轉來。同時改判一件：烘的腳本不進 repo（「不需要，直接給我修改好的fbx就可以。不要污染repo」），第 3.6 節、第 10 節的卡片自判已照改。實作照舊等 #384 合併；Linux 照舊等使用者的話。

核准時看的項目：

1. 第 3.1 節：資料格式。animset version 2（17 個 role、基本組可省 `shoot`／`reload`）；`weapon.json` 的 `third_person`（能覆寫的 role、合起來的檢查）；出貨的三個檔。
2. 第 3.3、3.4 節：垂手權重的算法、收槍優先；`lowered == 0` 不呼叫 `Blend`。
3. 第 3.5 節：Match 與 Client 共用 `HeldChangeOf`、`HoldingOf`；`AnimationInputOf` 拿掉 `change` 的預設值。
4. 第 3.6 節：烘 FBX 的工具、腳本位置、烘的內容、檔案位置、catalog、出處、probe 不做成測試。
5. 第 6 節：A/B 的範圍（只拿射釘槍的場次逐行相同）。
6. 第 9.3 節：停止條件；第 9.4 節：改判定的檢證。
7. 第 10 節：P1～P4。
