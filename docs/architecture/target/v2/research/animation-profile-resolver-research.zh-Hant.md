<!-- batch: v2-animation-profile-resolver-research -->
# 動畫：統一資源管理與資料驅動的選擇與組合：研究（`v8-research-animation-profile`）

- **狀態**：研究。**使用者 2026-12-08 已定 Q1～Q5**（Q1＝A′、其餘都是 A；第 14 節）。第 6 節照 A′ 拆成兩個函式庫重寫。不實作、不改程式。
- **作者**：研究卡「動畫統一資源管理與資料驅動組合」，GYO2 重建主會話開出；Opus 5.5／high。
- **依據**：使用者 2026-12-08 的需求全文（主會話原樣轉來，下稱「需求」，章節號照需求原文）。
- **基準**：`gyo2` f15c53dfc。行號都是這個 commit 的。

## 0. 結論先講

### 0.1 用遊戲的例子

玩家拿步槍走路，按下換彈；換彈還沒完又舉鏡瞄準；之後穿上外骨骼。

- 現在的程式：走路時下半身播 `walk`，上半身**一律**換成「瞄準姿勢＋動作相對第一幀的增量」（`CharacterRig.cpp:417-458`）。所以就算有一支已經含持槍姿勢的 `Rifle_Walk`，它的上半身也會被丟掉；要加「舉鏡走路」這種新狀態，得改 C++ 的列舉 `Clip`、`UpperClip`、`ResolveActions` 的 if-else 和 `ComposeBody` 的 switch。
- 建議的做法：角色有一份 Profile（資料檔），列出「哪個層、在什麼條件下、播哪支片段、用哪個骨骼遮罩、怎麼混」。遊戲每一步只交出「現在的狀態」（拿什麼、在不在換彈、走多快）；Engine 依 Profile 選出每一層要播的片段（Resolver），再照層的順序取樣、混合（Evaluate）。加「舉鏡走路」只要在 Profile 加一條規則：`base` 層在 `{equipment: rifle, movement: walk, posture: ads}` 時播 `Rifle_ADS_Walk`，並壓掉 `aim` 層；`action` 層的換彈不受影響。

### 0.2 結論

1. **使用者的前提成立**：Bevy、Godot、Unity、Unreal 四家都沒有「上半身動畫／下半身動畫」這種資源分類；上下半身都是「遮罩＋層」的用法（第 4.5 節）。現在 GYO2 的 Engine（`model`）本來就沒有分類；把上下半身寫死的是**遊戲層**的 `ComposeBody` 與 `ResolveActions`（第 2.3 節）。
2. **可以保留的很多**：`model` 的取樣、逐骨權重混合、additive、retarget、IK、事件全部沿用；片段的身分（`ClipRef`＝目錄 id＋片段名）與「同一支片段只 retarget 一次」的池子也已經有（第 3 節）。缺的是「層」與「規則」這兩件事，以及載入時的骨架相容檢查。
3. **已定的做法**（第 14 節 Q1＝A′）：新增兩個 Engine 函式庫 Module（和 `model`、`timeline` 一樣只有資料與純函式，不進 ECS）：
   - `animation_select`（暫名）：Profile 的格式與載入器、Resolver、播放方案（Plan）、淡出狀態。**不依賴 `model`**，2D 遊戲也能只用它。
   - `animation`：把 Plan 套到骨骼上（遮罩定義、片段綁定、Evaluate）；依賴 `model` 與 `animation_select`。

   規則的**內容**是作者的資料（Profile 是外部檔，Engine 只定格式與讀取）；選規則的**方法**（條件比對、優先序、壓制、fallback）和層的混合是機制。遊戲只負責把自己的狀態翻成 Profile 宣告的維度值。（研究原本推薦的 A 是一個 `animation` 包全部；A′ 是使用者在 side chat 提出的拆法，第 12、14 節。）
4. **這改動了兩個已定的決定**（使用者已知情並選定，第 14 節；原本照 AGENTS §2.6 先問）：11-23 的「分層、additive、瞄準是遊戲規則」（`v8-arch-gyo2-skeletal-animation-layers`）要改成「層的機制進 Engine、哪些層是作者的資料」；11-27 D1「第 2 層（播放器）不進 Engine」照舊成立——推薦的設計沒有每個實體的播放器，時間仍由遊戲從 tick 推。另外，#410 的 P1（手寫的 additive 不換成 `Model::ApplyAdditive`）當時明寫「留給需要逐骨遮罩的那一批」，就是這一批（Q5）。
5. **確定性**：Match 與 Client 都跑 Resolver（Match 擺命中形狀、Client 畫畫面）。選擇是整數比對、和檔案裡規則的順序無關；同等級又可能同時成立的規則在**載入時**就拒絕（Q3）。Profile 要進 content digest，兩端用同一份。浮點的姿勢照 PV6 不要求逐位元相同（第 8 節）。
6. **遷移**分 7 批（M2 照 A′ 拆成 M2a、M2b），約 7.5～9 個卡片工作日（第 9 節）。第一批先把現在的 `ComposeBody` 結果存成基準，最後一批前每批都和基準比。
7. **素材限制**：UAL1／UAL2 沒有步槍片段（`third-person-holding-states.zh-Hant.md` 第 7 節），需求第 8 節的「Rifle_Walk、Rifle_ADS_Walk」在 Engine 測試裡用自造的骨架與片段驗證；遊戲層的實景驗收等使用者給素材。

## 1. 前提表

| 前提 | 誰定的、出處 | 掛在它上面的 | 本卡的關係 |
|---|---|---|---|
| 骨骼動畫三層：第 1 層（骨架、片段、取樣、混合、retarget，純函式）放 `model`；第 2 層播放器先不做，PvP 由遊戲照 tick 推；第 3 層蒙皮放 render。**hitbox、切片段、分層、additive、瞄準、附掛是遊戲規則** | 使用者 2026-11-23，HANDOFF `v8-arch-gyo2-skeletal-animation-layers`（`HANDOFF.md:899`） | `model`、`PlayerAnimation`、`CharacterRig` | **部分改動**：「分層」的機制改進 Engine（Q1）；第 2 層播放器照舊不做 |
| D1 第 2 層不進 Engine；D3 逐骨權重混合、additive、CrossedEvents 放 `model`；D4 基本組＋每把武器的覆寫表；D5 (b) Match 也跑 IK；D6 Match 用 crossfade 中的姿勢擺判定形狀 | 使用者 2026-11-27，HANDOFF `v8-arch-gyo2-anim-layers-decisions`（`HANDOFF.md:419`） | #377、#410 | D1、D3、D5、D6 **沿用**；D4 **延伸**：覆寫表變成 Profile 的規則片段（第 6.6 節） |
| 換槍經垂手姿勢（Q1＝A）；空手是拳擊架式（Q5） | 使用者 2026-12-02，HANDOFF `v8-arch-gyo2-tp-holding-q1-q5`（`HANDOFF.md:677`） | #410 | **沿用**，改成 Profile 的層與參數表達 |
| #410 P1＝A：手寫的 additive 不換成 `ApplyAdditive`，「留給需要逐骨遮罩的那一批」 | 使用者 2026-12-02，HANDOFF `v8-arch-gyo2-tp-holding-approved`（`HANDOFF.md:684`）；`tp-holding-declaration.zh-Hant.md:560` | `ComposeBody` 的 additive 迴圈 | **到期重問**（Q5） |
| 持握類型批（`rifle`／`pistol` 具名持握、武器寫 `"hold"`、組攤平成 role 描述表），排在「加第三把武器」之前 | 使用者 2026-12-04，HANDOFF `v8-arch-gyo2-tp-holding-dev-log-q3`（`HANDOFF.md:745`）；批次表 `rebuild-batch-plan.zh-Hant.md:127` | 未開工 | **重疊**：本設計可以吸收它（Q4） |
| 8 方向移動、依部位受擊、多段死亡要做；移動素材由使用者提供 | 使用者 2026-12-03／12-06，HANDOFF `v8-research-anim-inventory-q1-q5`、`v8-arch-gyo2-anim-locomotion-set-from-user`（`HANDOFF.md:726`、`:841`） | 未開工 | 本設計要能用資料表達（第 6.3 節的 blend1d；8 方向要 2D，第 10 節 R2） |
| 取樣結果跨平台不保證逐位元相同；只在「每台機器自己判」的地方用；命中只在 Match 算 | `model` 標頭（`Animation.hpp:22-25`）；PvP 盤點 PV6 | 第 8 節 | **沿用** |
| ECS 相關機制以 Bevy 為主參考，偏離要寫衝突點與膠水量 | 使用者 2026-11-23（批次表〈每批的設計審查〉第 5 項） | 第 4 節 | **沿用** |

## 2. 現況與耦合點

### 2.1 Engine：`model` 函式庫（第 1 層）

純函式，不存狀態（`engine/modules/model/include/engine/model/Animation.hpp:11-15`）：

| 能力 | 位置 | 需求對應 |
|---|---|---|
| 取樣（Clamp／Loop） | `SampleClip`，`Animation.hpp:44-45`、`Animation.cpp:101-114` | Animation Sampling |
| 整體權重混合；逐骨權重混合（遮罩是 0／1 權重） | `Blend` 兩個多載，`Animation.hpp:50-56` | Cross Fade、Bone Mask、Override Blending |
| additive：`base + weight × (motion − reference)`，reference 由呼叫端給 | `ApplyAdditive`，`Animation.hpp:58-65`、`Animation.cpp:128-145` | Additive Blending（需求 3.5 的「正確的參考姿態」） |
| 事件時刻的區間穿越 | `CrossedEvents`，`Animation.hpp:85-86` | — |
| two-bone IK | `SolveTwoBoneIK`，`Animation.hpp:115-116` | 需求 5 的 IK |
| model space 矩陣 | `ComputeModelSpace`，`Animation.hpp:120-121` | — |
| retarget（依名字綁、參考姿勢相對） | `BindByName`、`Retarget`，`Retarget.hpp:65`、`:96-102` | 需求 5 的 Retargeting（獨立問題） |
| 片段綁一個節點清單；拿去別的清單取樣是程式錯誤 | `AnimationClip::nodeCount`，`ModelData.hpp:146-154`；`Animation.cpp:104` 的 assert | 需求 8 的「不相容的 Skeleton」 |

`model` 裡沒有「上半身」「下半身」「武器」任何字。`timeline_model` 用 `SampleClip` 讓過場的節點跟著片段走（`TimelineModelModule.cpp:102`），和角色動畫無關。

### 2.2 遊戲層：誰呼叫、算幾次

- **Match**：有人開槍時，替每個目標現算姿勢擺命中形狀（`games/object_fps_pvp/src/world/PvpWorld.cpp:722-729`）；每一步推進步態 `Locomotion`（`PvpWorld.cpp:781`）。
- **Client**：每幀替每個看得到的玩家算姿勢給蒙皮（`ClientWorld.cpp:943-948`）。
- **content digest**：片段池與各組進摘要（`ContentHash.cpp:198-226`），兩端讀的是同一份。
- **第一人稱**：另一條路（`ViewmodelClipAt`，`ClientWorld.cpp:1061-1089`），本卡不改，第 10 節 R8。

### 2.3 遊戲層：上下半身寫死在哪裡（耦合點）

| # | 耦合點 | 位置 | 和需求衝突的地方 |
|---|---|---|---|
| C1 | **角色的 role 是 C++ 列舉**：17 個（idle、walk、jog、shoot、reload、jump_*、death、aim_*、hit、hit_head、crouch_*、lowered），名字表與「武器可以覆寫哪些 role」也寫死 | `CharacterRig.hpp:44-47`；`CharacterRig.cpp:31-33`（`kClipNames`）、`:37-38`（`kWeaponRoles`） | 加「舉鏡走路」「外骨骼走路」都要改程式（需求 5、8 的「新增武器姿態不需要修改 Engine 核心程式碼」——這裡是遊戲核心程式） |
| C2 | **合成的結構固定是「下半身＋上半身」**：下半身＝步態／跳躍；上半身＝瞄準姿勢（上中下混）→ 往垂手混 → 加「動作相對第一幀的增量」；只有死亡是整身 | `ComposeBody`，`CharacterRig.cpp:376-459`（死亡 `:392-396`、下半身 `:398-414`、上半身 `:415-458`） | 含持槍姿勢的完整片段（`Rifle_Walk`）上半身會被覆蓋；不能「直接播完整片段」（需求 4） |
| C3 | **遮罩只有一個**：`upper_body_root` 以下全是 1，其他是 0 | `CharacterRig.cpp:318-323`；`presentation.json` 的 `upper_body_root` | 不能定義 LeftArm、ArmsAndSpine、Head（需求 3.5） |
| C4 | **優先序與互斥寫在 if-else**：死亡 > 跳躍相位 > 步態；上半身 hit > reload > shot | `ResolveActions`，`PlayerAnimation.cpp:207-262`（`:246-260`）；`LowerClip`／`UpperClip` 列舉 `PlayerAnimation.hpp:140-157` | 需求 6 禁止「大量 if-else 或 switch 維護動畫組合」 |
| C5 | **選組只有一個維度**：`sets[holding]`，`holding`＝武器表的序號＋1；一把武器沒有某個 role 就退回角色的組 | `CharacterRig.hpp:69-73`、`:90-94`；`RoleClip`，`CharacterRig.cpp:368-374` | 姿勢（站、蹲、舉鏡）不能和裝備組合出不同片段；fallback 只有「退回角色組」一種 |
| C6 | **additive 的參考是隱含的**：一律「同一支片段的第 0 幀」；手寫迴圈，縮放取 base（和 `ApplyAdditive` 的數學不同） | `CharacterRig.cpp:441-458` | 需求 3.5：「不能將普通 Clip 直接視為 Additive Clip」——現在每支動作片段都被當成相對第一幀的 additive |
| C7 | **過渡只有兩種**：站↔走的權重緩動（`Locomotion::moveWeight`，`PlayerAnimation.cpp:167-172`）、換槍的垂手權重；動作之間（開槍→換彈）、蹲↔站、組之間沒有 crossfade | `PlayerAnimation.cpp:160-195`、`:236-245` | 需求 8：「切換不產生非預期的姿態跳變」 |
| C8 | **骨架相容沒檢查**：依名字綁定後，綁不到的節點不報；整個換成別的骨架也只會得到靜止姿勢 | `ClipPool::LibraryOf`，`CharacterRig.cpp:143-150` | 需求 8：「不相容的 Skeleton 可以被明確檢測」 |
| C9 | `AnimationInput` 的欄位固定（`crouched`、`reloadStart`、`hideStart`…） | `PlayerAnimation.hpp:95-119` | 這是遊戲自己的狀態，放在遊戲是對的；問題只在它直接決定片段（C4），不經資料 |

C1～C7 都在**遊戲層**，Engine 沒有違反需求 6 的「硬編碼 Rifle、Pistol」；但遊戲層把「組合策略」寫成程式，這正是需求要改的。

### 2.4 依賴關係

```
資料檔 ──────────────────────────────┐
 animations.animset.json（role→片段）  │
 weapon.json third_person（覆寫表）     │  LoadCharacterRig（CharacterRig.cpp:255 起）
 presentation.json（秒數、遮罩根、掛點）│  讀檔 → 依名字綁骨架 → retarget 進池子 → ClipSet
 character.json（骨架、retarget 設定）  │
──────────────────────────────────────┘
        │ CharacterRig { clips 池, sets, upperMask, rules }
        ▼
AnimationInputOf(複製來的狀態, tick) → Advance(Locomotion) → ResolveActions → ActionPose{LowerClip, UpperClip, …}
        │                                                                     │
        └──────────────────────────────► ComposeBody（取樣、混合：model）◄──┘
                                              │ 局部姿勢
                                              ▼
                              ComputeModelSpace → 命中形狀（Match）／SkinPose（Client）
```

資源（`clips` 池）與播放狀態（`Locomotion`、`AnimationInput`）已經分開；片段是不可變的。

## 3. 可以保留、復用的

| 項目 | 位置 | 為什麼留 |
|---|---|---|
| `model` 全部的純函式 | 第 2.1 節 | 需求 3.5 列的取樣、Cross Fade、遮罩、Override、Additive 的數學都在；只差一個「逐骨權重的 additive」多載（第 6.2 節） |
| 片段身分 `ClipRef{model, clip}` | `ClipTable.hpp:14-19` | 需求 3.1 的「穩定的資源識別方式」：目錄 id＋片段名，不看目錄結構 |
| 片段池：同一支片段只 retarget 一次，各組用索引引用 | `ClipPool::Index`，`CharacterRig.cpp:117-131` | 需求 3.1 的「不因組合方式複製資源」「同一資源被多個 Profile 引用」 |
| 時間從 tick 推、不存播放器 | `AnimationInputOf`、`Advance`；D1 | 回滾與兩端一致的基礎（第 8 節） |
| 步態 `Locomotion`（相位、站走權重、走跑權重、跳躍相位） | `PlayerAnimation.cpp:149-195` | 這些是**遊戲規則**（多快算走、相位怎麼累積），留在遊戲；它的輸出改成 Profile 的參數與時鐘（第 6.3 節） |
| 摘要的做法 | `ContentHash.cpp:198-226` | 改成把編譯後的 Profile 也放進去 |
| 既有測試 | `tests/common/model/AnimationTests.cpp`、`tests/object_fps_pvp/AnimationTests.cpp`、`tests/object_fps_pvp/world/HoldingTests.cpp` | 遷移的回歸基準（第 11 節第 9 項） |

要拿掉的：`Clip`、`LowerClip`、`UpperClip` 三個列舉、`kClipNames`、`kWeaponRoles`、`ClipSet`、`upperMask`、`ComposeBody` 的固定結構、`ResolveActions` 的優先序、`presentation.json` 的 `upper_body_root`（改成遮罩定義）。

## 4. 成熟實作對照

### 4.1 Bevy（主參考；`~/Code/GitHome/bevy` 6a911653f，`crates/bevy_animation`）

這一版把 `AnimationGraph` 改名為 `BlendGraph`。

- **圖是資源**：`BlendGraph { graph, root, mask_groups }`（`src/graph.rs:115-132`），可序列化成 `.blendgraph.ron`（`graph.rs:104-106`）。節點三種：Clip、Blend（子節點權重正規化）、Add（不正規化、依序相加）（`graph.rs:214-239`）。
- **遮罩**：每個骨頭屬於若干「遮罩組」，節點的 `mask` 是 64 位元的位元欄，1＝這個節點和它的子樹不動那一組（`graph.rs:131`、`:185`、`:489`、`:731-733`）。只有開關，沒有 0.5 這種軟邊。
- **播放實例與資源分開**：`AnimationPlayer { active_animations: HashMap<BlendNodeIndex, ActiveAnimation> }`（`lib.rs:748-750`）；`ActiveAnimation` 存權重、速度、`elapsed`、`seek_time`（`lib.rs:522-545`）。同一份圖、同一支片段，每個實體各自的播放狀態。
- **過渡**：`AnimationTransitions::play` 把舊的主動畫放進淡出清單，每秒按固定速度降權重（`transition.rs:33-36`、`:78-101`）。
- **additive**：Add 節點把子節點的值**直接乘權重相加**（`animation_curves.rs:464-517`；`Vec3A` 的 `blend` 是 `value += weight × input`，`blendable.rs:106-116`）。Engine 不減參考姿勢，片段本身必須已經是差值資料。
- **選擇規則**：**沒有**。播哪個節點由使用者的程式呼叫 `play` 決定；Bevy 沒有狀態機、條件或優先序。

**為什麼這樣做**：Bevy 把「怎麼混」做成資料（圖），「什麼時候播什麼」留給 ECS 的 System——規則用 Rust 寫在遊戲裡。這符合 Bevy「Engine 給機制」的風格，也是 GYO2 11-23 的分法的來源。

**和 GYO2 相似、能用多少**：

| Bevy | GYO2 推薦 | 能直接用 | 要改裝 |
|---|---|---|---|
| 圖是資源、可序列化 | Profile 是資源（json，`asset` 的載入器） | 概念 | 格式照 GYO 的 json（`timeline` 的載入器是先例，`TimelineLoader.hpp`） |
| Clip／Blend／Add 三種節點的 DAG | 固定兩級：層（Override／Additive，有遮罩與權重）→ 來源（單支片段或 1D 混合） | Blend＝層內多來源的正規化混合；Add＝Additive 層 | 不做任意巢狀（需求 6：不引入完整的 Animation Graph Framework）。Bevy 圖的常見用法都能攤成「層＋來源」；要巢狀時再加 |
| 遮罩組（位元、開關） | 具名遮罩 → 每個節點一個權重（0～1） | 0／1 就是 Bevy 的遮罩 | 多了軟邊；`model::Blend` 已經吃逐骨權重，膠水 0 |
| `AnimationPlayer`（每實體的時間狀態，`Time` 的 delta 累積） | **不做**；片段時間由遊戲給的時鐘算 | — | 衝突：Bevy 的時間在 `PostUpdate` 累積，不是 tick 的函式，進不了 Match 的判定（#363 R1）。照 D1 偏離 |
| `AnimationTransitions`（淡出清單是元件狀態） | 每層的淡出狀態是一個值，由遊戲存在自己的元件裡，Engine 給純函式推進（第 6.4 節，Q2） | 淡出的數學（固定速度降權重） | 狀態由誰存：Bevy 是 Engine 的元件，GYO2 是遊戲的元件。膠水：遊戲每個角色多一個欄位、每步一次呼叫 |
| Add 節點直接加片段值 | Additive 層必須宣告參考（同片段某時刻、另一支片段的某時刻、或已烘成差值） | — | **刻意偏離**：需求 3.5 要求「建立在正確的參考姿態及差值資料之上」。`model::ApplyAdditive` 已經吃 reference |
| 沒有選擇規則 | Resolver（條件、優先序、壓制、fallback） | — | **Bevy 沒有對應物**，是新寫的。依據：需求 3.3、3.4。最接近的是 Godot 狀態機的條件與優先序（第 4.2 節）、Unity 的 Override Controller、Lyra 依武器換 linked layer（第 4.3 節） |

**偏離 Bevy 的膠水量**（估）：Resolver 與 Profile 編譯是新程式（約 600～900 行 C++，含驗證與錯誤碼）；層的 Evaluate 約 150～250 行；淡出狀態約 80 行。其他（取樣、混合、遮罩權重、additive）直接用 `model`。

### 4.2 Godot（`~/Code/GitHome/godot` 94fc09c，`scene/animation`、`scene/resources`）

- **AnimationLibrary**：名字 → `Animation` 資源的對照表（`scene/resources/animation_library.h:37-62`，`RBMap<StringName, Ref<Animation>>`）；Mixer 掛多個 library（`animation_mixer.h:72-103`），播放時用「library/名字」引用。和需求 3.1 的 Animation Library 幾乎同一個概念；GYO2 的對應是 `ClipRef` ＋片段池。
- **遮罩＝filter**：每個 blend tree 節點有一組骨頭路徑與 `filter_enabled`（`animation_tree.h:73-86`）；Blend2、Add2、OneShot 都能開（`animation_blend_tree.h:139-301` 的 `has_filter`）。
- **動作疊加＝OneShot**：一次性的動作，有淡入淡出、混合模式 Blend／Add、filter（`animation_blend_tree.h:139-223`）。和「走路中換彈（上半身）」同一種用法。
- **additive 的參考**：Godot 的所有混合都以「初始值」為基準取差值：`t->loc += (loc − init_loc) × blend`（`animation_mixer.cpp:1431`），旋轉 `interpolate_via_rest`（`:1519`）；初始值是骨架的 rest 或 RESET 動畫的第一個 key（`:822-855`）。所以 Add2 加的是「片段相對 rest 的差」——任何片段都被當成相對 rest 的 additive。這正是需求 3.5 警告的情形；GYO2 要讓參考可以指定。
- **選擇規則＝狀態機**：轉移有條件（`advance_condition`、`advance_expression`）、淡入時間、優先序（`animation_node_state_machine.h:42-63`）。自動轉移挑 priority 最小的；**同 priority 時取陣列裡最後一個符合的**（`animation_node_state_machine.cpp:1095-1110` 的 `<=`）——平手由儲存順序決定。需求 3.4 不允許這樣；GYO2 在載入時拒絕平手（Q3＝A）。
- **確定性旗標**：Mixer 的 `deterministic`（`animation_mixer.h:329`）控制權重要不要正規化（`animation_mixer.cpp:1281-1282`）；和網路的確定性無關，是「權重和不到 1 時要不要補」的混合語意。

**和 GYO2 相似、能用多少**：Library、filter、OneShot、狀態機的條件與淡入，概念都對得上；但 Godot 是節點圖＋編輯器的整套框架（AnimationTree 一棵樹、每個節點一個資源），規模遠大於需求要的。取它的**概念**：library 與播放分開、遮罩掛在混合步驟上、動作疊加有淡入淡出、轉移有優先序。**不取**：任意巢狀的節點圖、以 rest 為隱含參考的 additive、平手看順序。

### 4.3 Unity、Unreal（**未讀原始碼**，本機沒有）

引用 #363（`animation-layers-ik-stance-research.zh-Hant.md` 第 1.3、1.4、3 節，當時讀的是官方文件）：

- **Unity Mecanim**：Animator Controller 有多個 layer，每層一個 Avatar Mask、權重、Override 或 Additive；每層一個狀態機，轉移有條件。Animator Override Controller 保留狀態機、只換片段（依武器換一組）。
- **Unreal**：Layered blend per bone（依骨頭分支混合）、Montage 的 slot（動作疊在指定的骨骼分支上）；Lyra 依武器類型換 Linked Anim Layer（子動畫藍圖），主動畫圖不變。Lyra 的部分 #363 標過「憑文件，本機無源碼」。

### 4.4 各家都把什麼放在 Engine

| | 片段資源與播放分開 | 遮罩 | 層／混合節點 | additive 參考 | 選擇規則 | 每實體播放器 |
|---|---|---|---|---|---|---|
| Bevy | 是 | 位元組 | DAG（Blend／Add） | 無（片段須是差值） | 無（使用者程式） | 有 |
| Godot | 是（Library） | filter | 節點樹 | 隱含 rest／RESET | 狀態機 | 有 |
| Unity（文件） | 是 | Avatar Mask | 層 | 依設定（文件） | 狀態機＋Override Controller | 有 |
| Unreal（文件） | 是 | 依骨頭分支 | 動畫圖 | 依設定（文件） | 狀態機＋Linked Layer | 有 |
| **GYO2 推薦** | 是（已有） | 具名遮罩→逐骨權重 | 固定兩級 | **必須宣告** | Profile 規則（Resolver） | **無**（D1） |

### 4.5 共同點

1. **沒有一家把「上半身／下半身」當資源分類**。片段就是片段；上下半身是「遮罩＋層」的用法。使用者的前提成立。
2. 四家都把資源與播放實例分開；GYO2 已經是。
3. 選擇規則：Bevy 留給程式；其他三家用狀態機。需求要的是「條件 → 片段」的對照（3.3）與確定的優先序（3.4），比狀態機小：不需要狀態之間的轉移圖，只需要「現在的狀態選哪條規則」＋「規則換了怎麼淡」。這是本卡推薦「規則表」而不是「狀態機」的原因（Q1 的 C 是狀態機與播放器）。

## 5. 劃界：Engine 的機制，還是作者的規則

先寫前提：「Engine 要解決（只有 Engine 做得到、或每個產品都要），還是作者能處理」。

| 能力 | 判斷 | 理由 |
|---|---|---|
| 取樣、混合、逐骨權重、additive、IK | **Engine**（已在 `model`） | 數學，和遊戲無關 |
| 骨骼遮罩的**定義方式**（子樹、排除子樹、軟邊權重）→ 逐骨權重 | **Engine**（`model` 的 `BuildMask`；遮罩檔由 `animation` 讀） | 每個產品都要；只看節點名與階層 |
| **哪些**遮罩（UpperBody＝`spine_01` 以下） | **作者的資料** | 骨架不同、需求不同 |
| 層的疊法（依序 Override／Additive、遮罩、權重、淡入淡出）＝ Evaluate | **Engine**（`animation`；權重與淡入由 `animation_select` 算好放進 Plan） | 現在的 `ComposeBody` 是它的一個實例；怪物、NPC 都會要 |
| **哪些**層、每層的遮罩與模式 | **作者的資料** | 需求 3.5：「上下半身組合僅為 Bone Mask 與 Layer 的一種應用方式」 |
| 規則的比對方法（條件、優先序、具體度、壓制、fallback、平手的處理） | **Engine**（已定，Q1＝A′：`animation_select`，不依賴骨骼） | 這是「怎麼選」的機制，和遊戲概念無關；放在遊戲就每個產品重寫一次。作者若不要這套方法，可以自己組 Plan 直接呼叫 Evaluate（第 6.7 節）——預設方便、不綁作者（§1-10） |
| 規則的**內容**（rifle＋walk＋ads → `Rifle_ADS_Walk`） | **作者的資料** | §1-6：Rifle、ADS 不進 Engine，也不進 C++，只在資料裡 |
| 維度與值的**名字**（`equipment`、`rifle`） | **作者的資料** | Engine 只看到「維度 #0 的值 #2」 |
| 遊戲狀態 → 維度值（拿著什麼、走多快、在不在換彈） | **遊戲** | 遊戲自己的狀態；`AnimationInputOf` 的位置 |
| 片段的時間從哪來（步態相位、這條命開始後幾秒、換彈開始後的進度） | **遊戲**給時鐘的值；**資料**選用哪個時鐘與模式；**Engine**換算 | 時鐘的推法是遊戲規則（D1）；換算（相位→秒、進度→秒、Clamp／Loop）是機制 |
| 每層淡出狀態的保存 | **遊戲**存值；**Engine**（`animation_select`）給型別與推進的純函式 | D1：Engine 不建每實體的播放器（Q2） |
| 命中形狀、掛點、IK 目標 | **遊戲** | 不變（11-23） |

Module／Plugin：`animation_select` 與 `animation` 都是自己維護、介面是我們的 → **Module**（GYO2 用詞）。不碰第三方函式庫，所以沒有 Plugin。

## 6. 模組劃分、資料結構與 API 草案

### 6.1 模組（Q1＝A′：選擇與骨骼分成兩個函式庫）

```
engine/modules/model             （已有）取樣、混合、additive、retarget、IK；補：逐骨權重的 additive、遮罩定義 → 權重（6.2）
engine/modules/animation_select  （新，暫名）函式庫，library_only，default=no；依賴 asset、json；不依賴 model
    ProfileDocument   載入器的輸出：json 解析後的資料
    CompiledProfile   編譯後：維度、值、參數、時鐘、層、規則都變成索引；規則排好序；片段與遮罩只是名字表的索引
    Resolve           (CompiledProfile, ResolveInput, LayerFades&) → PlaybackPlan
    LayerFades        每層的淡出狀態（值；由遊戲存）
engine/modules/animation         （新）函式庫，library_only，default=no；依賴 model、animation_select、asset、json
    MaskSet           骨骼遮罩的定義檔（每副骨架一份；載入器）
    SkeletalBinding   把 CompiledProfile 的片段名與遮罩名綁到骨架：片段池索引、逐骨權重、骨架相容檢查
    Evaluate          (SkeletalBinding, PlaybackPlan) → 局部姿勢
games/object_fps_pvp             遊戲狀態 → ResolveInput；Locomotion 留下；命中形狀、掛點、IK 不變
```

**拆開的界線**：凡是要知道「骨架、片段長度、姿勢」的都在 `animation`；只要知道「狀態、規則、時間、權重」的都在 `animation_select`。由這條界線推出三個形狀上的後果：

1. **片段在選擇端只是名字**：Profile 裡的片段引用（目錄 id＋片段名）在 `animation_select` 編成「片段名表」的索引；換成真正的片段（3D 的 retarget 後片段池、2D 的 sprite 序列）是套用端的事。
2. **時間在選擇端不換成秒**：選擇端不知道片段多長，所以 Plan 的時間帶「模式」：`seconds`（已是秒，帶 Clamp／Loop）或 `normalized`（0～1，`phase`、`progress`、`still` 都換成這個）。套用端乘上片段長度（3D）或幀數（2D）。
3. **遮罩在選擇端只是名字**：層寫 `"mask": "UpperBody"`；`UpperBody` 是哪些骨頭，在每副骨架一份的遮罩檔（`animation` 讀）。同一副骨架的多份 Profile 共用一份遮罩檔；2D 套用端可以不認遮罩，或照自己的意思解釋（例如 sprite 的部件）。

`world_animation`（ECS 的 System，每實體存淡出狀態、寫 `SkinPose`）**現在不做**。等出現「不進判定、只要播」的產品（NPC、模型檢視器）再加，重用同兩個函式庫——就是 11-23 寫的重開條件。

**為什麼現在就拆**（使用者的理由，第 14 節）：Resolver 和骨骼無關，未來的 2D 動作遊戲可以只用選擇那一塊；Godot、Unity、Bevy 都是「選擇的機制共用、套用的對象分開」（Godot 的 AnimationMixer 同時驅動屬性軌與骨骼軌；Bevy 的 `AnimationClip` 以 `AnimationTargetId` 指向任何可動畫的對象，`lib.rs:98-187`；Unity 依官方文件）；格式定了再拆要改很多。不用 3D 的遊戲（Object_Connect）不連進這兩個函式庫（`library_only`、`default=no`），沒有影響。

### 6.2 `model` 的兩個補充（小）

```cpp
// 逐骨權重的 additive（ApplyAdditive 現在只有一個 weight）
void ApplyAdditive(std::span<const LocalTransform> base, std::span<const LocalTransform> motion,
                   std::span<const LocalTransform> reference, std::span<const float> weights,
                   std::span<LocalTransform> out);

// 遮罩定義 → 每個節點的權重
struct MaskSpec final {
    std::vector<std::string> include;   // 子樹的根（含自己與所有後代）
    std::vector<std::string> exclude;   // 從 include 裡挖掉的子樹
    std::vector<std::pair<std::string, float>> weights;  // 個別節點的軟邊權重（覆寫）
};
Base::Result<std::vector<float>, MaskFailure> BuildMask(std::span<const Node> nodes, const MaskSpec& spec);
// MaskFailure：UnknownNode（名字不在骨架裡）、BadWeight（不在 0..1 或非有限）
```

### 6.3 Profile 的資料形狀（草案；json，照 GYO 既有的載入器形式）

**格式只用 JSON**，不引入 YAML（需求 3.3 的 YAML 只是表達意圖；使用者 2026-12-08：「用json就可以了，否則又多一個文件格式」，第 14 節 F1）。讀取用 Engine 的 `json` Module，載入器照 `TimelineLoader` 的形式。以下只表達意圖，欄位名稱在實作批的宣告定。

```json
{
  "version": 1,
  "dimensions": {
    "equipment": ["unarmed", "rifle", "pistol", "armor"],
    "posture":   ["none", "ads"],
    "movement":  ["idle", "walk", "run"],
    "reloading": ["no", "yes"],
    "firing":    ["no", "yes"],
    "entering":  ["no", "yes"]
  },
  "params": ["move", "run", "aim", "lowered"],
  "clocks": ["life", "gait", "reload", "fire", "enter"],
  "layers": [
    { "name": "base",   "mask": "FullBody",  "blend": "override", "fade_seconds": 0.15, "required": true },
    { "name": "aim",    "mask": "UpperBody", "blend": "override", "fade_seconds": 0.1 },
    { "name": "action", "mask": "UpperBody", "blend": "override", "fade_seconds": 0.08 }
  ],
  "rules": [
    { "id": "base.default", "layer": "base", "when": {},
      "source": { "blend1d": { "param": "move", "points": [
        [0, { "clip": ["object_fps_pvp.model.animation.ual1_mannequin", "Armature|Idle_Loop"], "time": { "clock": "life", "wrap": "loop" } }],
        [1, { "clip": ["object_fps_pvp.model.animation.ual1_mannequin", "Armature|Walk_Loop"], "time": { "clock": "gait", "mode": "phase" } }] ] } } },
    { "id": "base.rifle.walk", "layer": "base", "when": { "equipment": "rifle", "movement": "walk" },
      "source": { "clip": ["lib.rifle", "Rifle_Walk"], "time": { "clock": "gait", "mode": "phase" } } },
    { "id": "base.rifle.ads_walk", "layer": "base", "when": { "equipment": "rifle", "movement": "walk", "posture": "ads" },
      "source": { "clip": ["lib.rifle", "Rifle_ADS_Walk"], "time": { "clock": "gait", "mode": "phase" } },
      "suppresses": ["aim"] },
    { "id": "aim.rifle.ads", "layer": "aim", "when": { "equipment": "rifle", "posture": "ads" },
      "source": { "clip": ["lib.rifle", "Rifle_ADS"], "time": { "still": 0 } } },
    { "id": "action.rifle.reload", "layer": "action", "when": { "equipment": "rifle", "reloading": "yes" }, "priority": 20,
      "source": { "clip": ["lib.rifle", "Rifle_Reload"], "time": { "clock": "reload", "mode": "progress" } } },
    { "id": "action.rifle.fire", "layer": "action", "when": { "equipment": "rifle", "firing": "yes" }, "priority": 10,
      "source": { "clip": ["lib.rifle", "Rifle_Fire"], "time": { "clock": "fire", "mode": "progress" } },
      "blend": "additive", "reference": { "same_clip_at": 0 } },
    { "id": "base.armor.enter", "layer": "base", "when": { "entering": "yes" }, "priority": 100,
      "source": { "clip": ["lib.armor", "Armor_Enter"], "time": { "clock": "enter", "mode": "progress" } },
      "suppresses": "*" }
  ]
}
```

Profile 不寫骨架，也不寫遮罩的內容：哪副骨架、哪份遮罩檔，由角色的資料（`character.json`）指定，`animation` 綁定時讀。遮罩檔（`animation` 的格式，每副骨架一份）：

```json
{
  "version": 1,
  "masks": {
    "FullBody":     { "include": ["root"] },
    "UpperBody":    { "include": ["spine_01"] },
    "LowerBody":    { "include": ["root"], "exclude": ["spine_01"] },
    "ArmsAndSpine": { "include": ["spine_02"], "exclude": ["neck_01"] }
  }
}
```

對照需求 3.3 要的十項能力：

| 需求 3.3 | 草案 |
|---|---|
| 指定基礎動畫 | `required` 的層（`base`）的規則 |
| 指定疊加動畫 | 其他層的規則 |
| 指定 Bone Mask | 層的 `mask`（名字；規則可覆寫）＋遮罩檔的定義 |
| 指定 Blend Mode | 層的 `blend`（`override`／`additive`；規則可覆寫） |
| 指定 Blend Weight | 層的 `weight`（常數或 `param`）；`blend1d` 的點 |
| 指定動畫優先級 | 規則的 `priority`；層的順序＝疊的順序 |
| 指定動畫過渡策略 | 層的 `fade_seconds`（規則可覆寫）；第 6.4 節 |
| 指定動畫適用條件 | 規則的 `when`（每個維度一個值或一組值；沒寫的維度＝不管） |
| 指定互斥及覆蓋規則 | 同層只選一條（互斥）；`suppresses`（壓掉指定的層，`"*"`＝全部，即 Exclusive） |
| 指定明確的 Fallback | 同層裡條件較少的規則就是 fallback；`required` 的層必須有一條 `when: {}` 的規則（載入時檢查）。第 12 節 Q3 附「值的 fallback 鏈」作為延伸 |

**時間的模式**（Engine 只認這幾種，時鐘的值由遊戲給）：`seconds`（時鐘值就是秒，配 `wrap`）、`phase`（時鐘值的小數部分 × 片段長度，步態用）、`progress`（時鐘值是 0～1 的進度，× 片段長度，Clamp）、`still`（固定時刻，瞄準的靜態姿勢）。

**1D 混合**（`blend1d`）：現在的「站↔走↔跑」「瞄準上中下」都是它；點依參數值排序，取相鄰兩點混。8 方向移動要 2D（第 10 節 R2），第一版不做。

### 6.4 選擇：`animation_select` 的型別與 API 草案

```cpp
namespace GYO::Engine::AnimationSelect {

// 載入器的輸出：json 解析過、型別檢查過，名字還是字串
struct ProfileDocument final { /* dimensions, params, clocks, layers, rules：字串與數字 */ };
class ProfileLoader;  // asset 型別 "animation_profile"、格式 json（照 TimelineLoader）

// 編譯：名字 → 索引；驗證；把每層的規則排好序。不可變，多個實體共用。
// 片段與遮罩只收進名字表（ClipName{library, clip}、遮罩名），不檢查它們存不存在
Base::Result<CompiledProfile, CompileFailure> Compile(const ProfileDocument& document);

// 遊戲在載入時查一次名字，之後每步只用索引
struct DimensionId { std::uint16_t value; };
struct ValueId     { std::uint16_t value; };
struct ParamId     { std::uint16_t value; };
struct ClockId     { std::uint16_t value; };
std::optional<DimensionId> FindDimension(const CompiledProfile&, std::string_view);
std::optional<ValueId>     FindValue(const CompiledProfile&, DimensionId, std::string_view);
std::optional<ParamId>     FindParam(const CompiledProfile&, std::string_view);
std::optional<ClockId>     FindClock(const CompiledProfile&, std::string_view);
std::span<const ClipName>    ClipNames(const CompiledProfile&);  // 套用端綁定用
std::span<const std::string> MaskNames(const CompiledProfile&);

// 每步：遊戲填的狀態（長度由 Profile 決定；固定容量，不配置）
struct ResolveInput final {
    double now = 0;                       // 呼叫端的時鐘（tick 換算的秒）
    std::span<const ValueId> values;      // 每個維度一個值
    std::span<const float> params;        // 每個參數一個值
    std::span<const double> clocks;       // 每個時鐘一個值
};

// 每層的淡出狀態：遊戲存在自己的元件裡（Match 的 PlayerMotion、Client 的角色表）
struct LayerFade final {
    std::uint32_t current = kNoRule;  // 現在選中的規則
    std::uint32_t previous = kNoRule; // 淡出中的規則
    double since = 0;                 // 換規則的時刻
};
struct LayerFades final { std::vector<LayerFade> layers; };  // 長度＝層數

// 播放方案：每層要播的取樣（含淡出中的舊規則），已算好權重與時間。不含姿勢、不含片段長度
enum class TimeMode : std::uint8_t { Seconds, Normalized };
enum class Wrap : std::uint8_t { Clamp, Loop };  // 實作時看能否直接用 Math::TimeWrap（engine/math，不經 model）
struct PlanSample final {
    std::uint32_t clip;     // ClipNames 的索引
    TimeMode mode;
    double time;            // Seconds：秒；Normalized：0～1
    Wrap wrap;
    float weight;           // 層內權重（已含 blend1d 與淡入淡出）
};
struct PlanLayer final {
    std::uint32_t layer;
    BlendMode mode;         // Override／Additive
    std::uint32_t mask;     // MaskNames 的索引
    float weight;           // 層權重（param × 淡入）
    std::span<const PlanSample> samples;
    std::optional<PlanSample> reference;  // Additive 的參考
};
struct PlaybackPlan final { /* 固定容量的 PlanLayer 與 PlanSample */ };

// Resolver：選規則、更新淡出狀態、算時間與權重。純函式（狀態只在參數 fades）
void Resolve(const CompiledProfile&, const ResolveInput&, LayerFades& fades, PlaybackPlan& out);

} // namespace GYO::Engine::AnimationSelect
```

`CompileFailure` 的錯誤碼（照 AGENTS §1-9，只說發生什麼）：`UnknownDimension`、`UnknownValue`、`UnknownLayer`、`UnknownParam`、`UnknownClock`、`AmbiguousRules`（第 8.2 節）、`SuppressionCycle`、`MissingDefault`（`required` 的層沒有 `when: {}`）、`AdditiveWithoutReference`、`BadTime`（時間模式與時鐘不合）、`DuplicateId`。

### 6.5 骨骼：`animation` 的型別與 API 草案

```cpp
namespace GYO::Engine::Animation {

// 每副骨架一份的遮罩檔
struct MaskSet final { /* 名字 → Model::MaskSpec */ };
class MaskSetLoader;  // asset 型別 "bone_masks"、格式 json

// 片段的取得由呼叫端給（遊戲的片段池；骨架對不上要在這裡報錯，6.8）
class ClipSource {
public:
    virtual Base::Result<std::uint32_t, BindFailure> Resolve(const AnimationSelect::ClipName& name) = 0;  // → 池的索引
    virtual const Model::AnimationClip& Clip(std::uint32_t index) const = 0;
};

// 綁定：CompiledProfile 的片段名表 → 池的索引；遮罩名表 → 逐骨權重（Model::BuildMask）。不可變
Base::Result<SkeletalBinding, BindFailure> Bind(const AnimationSelect::CompiledProfile& profile,
                                                std::span<const Model::Node> skeleton,
                                                const MaskSet& masks, ClipSource& clips);

// Evaluate：照方案取樣、混合（Normalized 的時間乘上片段長度）。只用 model 的函式
void Evaluate(const SkeletalBinding&, const ClipSource&, const AnimationSelect::PlaybackPlan&,
              std::span<const Model::Node> skeleton, std::span<Model::LocalTransform> out, EvaluateScratch&);

} // namespace GYO::Engine::Animation
```

`BindFailure` 的錯誤碼：`UnknownMask`（Profile 用了遮罩檔沒有的名字）、`UnknownMaskNode`、`UnknownClip`、`IncompatibleSkeleton`（6.8）。

### 6.6 武器的覆寫表變成規則片段（D4 的延伸）

`weapon.json` 的 `third_person` 現在是「role → 片段」的表（`ClipTable.hpp:26-32`）。改成：武器寫 `"hold": "rifle"`（＝`equipment` 維度的值）和自己的規則片段（只寫 `when` 與 `source`，`when` 自動加上 `weapon: <武器的 id>`）。載入時把角色的 Profile 與所有武器的片段合成一份再編譯。合成的順序不影響結果（選擇與規則順序無關，第 8.2 節）。

- 好處：武器檔仍擁有自己的動畫（拿掉一把武器，其他照樣成立，§1-8）；具名持握（持握類型批）變成 `equipment` 的值，不用另一套結構（Q4）。
- 「武器的規則比角色的具體」：武器片段的規則多一個 `weapon` 條件，具體度天然比角色的高，不用特別規定。

### 6.7 不用 Resolver 的作者，與只要選擇的遊戲

`PlaybackPlan` 是公開的資料，`Evaluate` 不依賴 `Resolve`。作者要用自己的選法（狀態機、腳本、AI 的混合樹），自己填 Plan 就好。Resolver 是預設，不是唯一入口（§1-10）。

反過來，不用骨骼的遊戲（例如之後的 2D 動作遊戲）只連 `animation_select`：同一份 Profile 格式、同一個 Resolver，Plan 由自己的套用端解釋（片段名 → sprite 序列、`Normalized` 時間 → 幀）。2D 的套用端不在本設計；`fade_seconds: 0` 就是直接切換，可中斷幀之類的需要在 2D 真的出現時再加欄位（使用者 2026-12-08，第 14 節 Q2）。

### 6.8 骨架相容（需求 5、8）

- `animation::Bind` 透過 `ClipSource::Resolve` 取片段；遊戲的 `ClipSource`（現在的 `ClipPool`）在 retarget 前檢查 `BindByName` 的 `unmatchedTarget`：骨架宣告的「可以沒有動畫的節點」以外，還有沒綁到的就回 `IncompatibleSkeleton`（現在 `CharacterRig.cpp:143-150` 不檢查，C8）。
- 不假設跨骨架可以直接用：沒有 retarget 設定的片段庫，`nodeCount` 不等於骨架就是 `IncompatibleSkeleton`（載入時報，不讓它走到 `SampleClip` 的 assert）。
- 跨骨架的 retarget 本身照需求 5 當獨立問題，不在本設計。

## 7. 配置解析、載入、Runtime 的界線

| 階段 | 函式庫 | 何時 | 做什麼 | 輸入 → 輸出 | 錯了怎麼辦 |
|---|---|---|---|---|---|
| 解析 | `animation_select`（Profile）、`animation`（遮罩檔） | asset 載入（`ProfileLoader`、`MaskSetLoader`） | json 語法、版本、型別、必填欄位、名字不重複 | bytes → `ProfileDocument`、`MaskSet` | `LoaderFailure`（照 `TimelineLoader`） |
| 編譯 | `animation_select` | 角色載入（兩端都在 World 建立前，照現在的 `LoadCharacterRig`） | 維度、值、參數、時鐘、層、規則的名字 → 索引；平手、壓制循環、缺預設、additive 缺參考、時間模式；每層規則依（priority 降、具體度降）排好；每條規則的條件編成「每維度一個值的位元集」；片段與遮罩收進名字表 | `ProfileDocument`（＋武器的規則片段，6.6）→ `CompiledProfile` | `CompileFailure`，角色讀不起來（現在的 `LoadCharacterRig` 回 nullopt 的同一條路） |
| 骨骼綁定 | `animation` | 同上，緊接編譯 | 片段名 → 池的索引（retarget 一次）；骨架相容；遮罩名 → 逐骨權重 | `CompiledProfile`＋骨架＋`MaskSet`＋片段庫 → `SkeletalBinding` | `BindFailure`，同上 |
| 遊戲綁定 | 遊戲 | 遊戲載入 | 遊戲用名字查一次自己要填的維度、值、參數、時鐘的索引 | 名字 → `DimensionId` 等 | 查不到＝遊戲讀檔失敗（Profile 少宣告了遊戲要的東西） |
| 每步／每幀 | 兩者 | Match 的命中判定、Client 的畫面 | 遊戲填 `ResolveInput`（整數與浮點）→ `Resolve`（`animation_select`）→ `Evaluate`（`animation`）→ `ComputeModelSpace` | 無字串、無 json、無配置 | 不會失敗（輸入的值都在編譯時驗過範圍；越界是程式錯誤） |

每步的成本：每層掃過自己排好的規則，第一條符合的就停（條件是位元集的 AND）；規則數少（每層十幾條），不需要全量搜尋。需求 7 的「避免每一幀重新解析配置或全量規則搜索」由編譯階段保證。

## 8. 確定性

### 8.1 兩端各跑什麼

| | 跑 Resolver 嗎 | 用途 | 一致的要求 |
|---|---|---|---|
| Match | 是（開槍時替目標算；做 PV3 回溯時每步算） | 命中形狀 | 唯一的判定者 |
| Client（遠端玩家） | 是（每幀） | 畫面 | 選中的規則與片段要和 Match 相同（結構一致）；浮點不要求逐位元 |
| Client（自己） | 第三人稱身體不畫 | — | 回滾不碰動畫（照現在） |

### 8.2 規則比對為什麼和順序無關

1. **輸入**：維度值都從已複製的狀態或 tick 推得（照現在的 `AnimationInputOf`）。浮點門檻（多快算走）留在遊戲的 `Locomotion`，和現在一樣。
2. **排序依據**：每層的候選依（`priority` 降、具體度降）排序；具體度＝`when` 寫了幾個維度。
3. **平手**（推薦 Q3＝A）：同層、同 priority、同具體度的兩條規則，如果**存在**某個輸入讓兩條同時成立（每個維度：兩條都沒寫、或兩條的值集合有交集），編譯時回 `AmbiguousRules`，指出兩條規則的 id。檢查是兩兩比較，O(n²)，n 是一層的規則數，只在載入時做。
   - 所以執行時同一層最多只有一條「最優」的規則，結果不依賴檔案裡的順序、容器的走訪順序、合成武器片段的順序。
   - 對照：Godot 同 priority 取陣列最後一個（`animation_node_state_machine.cpp:1105`），是看順序的；本設計刻意不這樣。
4. **壓制**：`suppresses` 在所有層選完之後一起套用。壓制關係要無循環（編譯時檢查 `SuppressionCycle`）；被壓掉的層，它選中的規則的 `suppresses` 不生效；照編譯時排好的拓撲順序套用，所以結果唯一。
5. **驗證方法**：第 11 節第 6 項（打亂規則與武器片段的順序，編譯結果與每個輸入的方案要相同）。

### 8.3 摘要、淡出、浮點

- **content digest**：`CompiledProfile`（或合成後的 Profile 原文）放進 `CharacterDigest`（`ContentHash.cpp:222` 一帶），兩端不同就連不上。否則 Client 看到的姿勢和 Match 判的不同。
- **淡出狀態**（Q2＝A）：和 `Locomotion` 同一種東西——Match 每步推、存在 `PlayerMotion`；Client 每幀推、存在自己的角色表。Client 中途加入時，淡出狀態和 Match 不同，最多持續一個 `fade_seconds`（0.1～0.2 s），只影響畫面；這和現在 `Locomotion` 的步態相位兩端本來就不同是同一個已接受的條件（`PlayerAnimation.hpp:17-21`）。
- **D6**（Match 用 crossfade 中的姿勢）：Match 也推淡出狀態，所以成立。
- **浮點**：照 PV6，只有 Match 判，不要求跨平台逐位元相同。要求的是：同一台機器、同一個 build、同一串輸入 → 同一個結果（測試用）。

### 8.4 回滾與複製

不加新的複製或回滾狀態。維度值、參數、時鐘都是已複製狀態與 tick 的函式；淡出狀態只在 Match 的權威端（不回滾）與 Client 的畫面端。加新維度時（例如舉鏡），對應的遊戲狀態要能複製（例如 ADS 的開始 tick），這是遊戲的設計，不是動畫系統的。

## 9. 漸進式遷移

每批一條 PR、base `gyo2`，照「先宣告、核准、實作」。估時是卡片工作日（含測試、突變、審查），不含使用者核准的等待。

| 批 | 內容 | 上段／下段 | 估時 |
|---|---|---|---|
| M0 `anim-golden` | 把現在 `ComposeBody`／`PoseBody` 的結果存成基準：情境矩陣（站、走、跑、蹲、蹲走、跳三相位、死亡、瞄準上中下、垂手 0／0.5／1、開槍、換彈、受擊、爆頭）×（角色組、射釘槍、AK、拳頭）× 幾個時刻；存選中的片段與時刻、局部姿勢、model space、Match 的命中形狀 | 上段（命中形狀） | 0.5～1 |
| M1 `model-mask-additive` | `model`：逐骨權重的 `ApplyAdditive`、`BuildMask`；測試與突變 | 上段（公開介面） | 0.5 |
| M2a `animation-select` | 新 Module `animation_select`：`ProfileDocument`＋載入器、`Compile`（全部錯誤碼）、`Resolve`、`LayerFades`；測試只看 Plan（不需要骨架） | 上段（新 Module、資料格式） | 1.5～2 |
| M2b `animation-skeletal` | 新 Module `animation`：`MaskSet`＋載入器、`Bind`、`Evaluate`；測試用自造的骨架與片段（含 Rifle_Walk 類的情境） | 上段（新 Module、公開介面） | 1～1.5 |
| M3 `pvp-profile` | 遊戲：寫出重現現況的角色 Profile（含 blend1d、垂手、動作的 additive）；`ClipPool` 實作 `ClipSource`＋骨架相容檢查；`AnimationInputOf` → `ResolveInput`；`PvpWorld`、`ClientWorld` 改呼叫 `Resolve`＋`Evaluate`；Profile 進摘要；和 M0 比 | 上段（命中形狀） | 2 |
| M4 `pvp-weapon-fragments` | `weapon.json` 的 `third_person` → `hold`＋規則片段；吸收持握類型批（Q4＝A 時） | 上段（資料格式） | 1 |
| M5 `pvp-anim-cleanup` | 拿掉 `Clip`、`LowerClip`、`UpperClip`、`kClipNames`、`kWeaponRoles`、`ClipSet`、`upperMask`、`ResolveActions`、`ComposeBody`、`presentation.json` 的 `upper_body_root`；文件 | 下段 | 0.5～1 |
| 合計 | | | **7.5～9** |

- **相容現有資源**：FBX 與片段庫不動；`animations.animset.json` 的內容搬進 Profile（M3），舊檔在 M5 刪。M3～M4 之間新舊兩套不並存：M3 一次換掉呼叫點，用 M0 的基準證明行為不變。
- **M3 和基準的比法**：選中的片段與時刻要**完全相同**；姿勢與命中形狀在容許誤差內——差異只來自 Q5（additive 的數學）。Q5 選 B 時要求逐位元相同。
- **新功能**（完整 Rifle_Walk、Rifle_ADS_Walk、外骨骼）：程式在 M2a、M2b 就能做；遊戲層的實景等使用者給素材，屆時只加資料。

## 10. 風險

| # | 風險 | 影響 | 對策 |
|---|---|---|---|
| R1 | 命中形狀改變 | Match 的判定 | M0 基準；M3 只容許 Q5 造成的差，量出上限寫進宣告 |
| R2 | 規模長成框架 | 需求 6 禁止 | 固定兩級（層→來源）、來源只有單支與 1D；不做巢狀、不做表達式、不做狀態機。8 方向的 2D 混合在素材到時另批評估（加一種來源，不改結構） |
| R3 | 效能 | Match 每次開槍替每個目標算；層多了取樣數變多 | 現在一次姿勢約 12 次取樣（#363 第 5.3 節引用盤點 0.44 ms）；新設計：每層最多「新＋舊」兩條規則 × blend1d 兩點。M2 量一次，寫進 dev_log |
| R4 | 錯誤從編譯期移到載入期 | 列舉變字串，打錯字不再是編譯錯誤 | 每個錯誤碼都有測試；錯誤訊息帶規則 id 與名字；兩端在 World 建立前就失敗 |
| R5 | 兩端的 Profile 不同 | Client 畫的和 Match 判的不同 | 進摘要（第 8.3 節） |
| R6 | 平手規則太嚴 | 作者常被 `AmbiguousRules` 擋 | 錯誤訊息列出兩條規則與重疊的條件；作者加 priority 或條件就解；Q3 的 B 是放寬方案 |
| R7 | 骨架相容檢查擋到現有素材 | 現在 UAL 片段庫可能有綁不到的節點 | M3 先列出現有的 unmatched 清單，宣告裡寫明哪些要列為「可以沒有動畫」 |
| R8 | 第一人稱是另一條路 | 兩套選片段的方法 | 本卡不改；之後第一人稱也可以用一份 Profile（手臂骨架、`equipment`、`action`），另評估 |
| R9 | 怪物的片段集 | M1（#412）要「每個種類宣告自己的片段集」 | 正好是「每種一份 Profile」，不用再設計一次 |
| R10 | A′ 的界線漏掉 3D 的前提 | `animation_select` 的格式裡有 `mask`、`additive`、`reference` 這些骨骼味的欄位，2D 用時可能不合 | 它們在選擇端都只是名字與模式，不帶骨骼語意；2D 的套用端可以不認。真的要 2D 時（使用者已點名的未來方向）先做一個最小的 2D 套用端驗證界線，缺的欄位再加，不改選擇端的結構 |

## 11. 驗證計劃（需求第 8 節逐條）

不以編譯成功當驗收。每項都算實際的姿勢或方案。Engine 的測試用自造的小骨架（例如 8 個節點：root、pelvis、兩腿、spine、頭、兩手）與自造片段；遊戲的測試用現有素材。

| # | 需求 8 的場景 | 測試方式 | 在哪一批 |
|---|---|---|---|
| 1 | 完整的 Rifle_Walk 可以直接播 | Profile 只有 `base` 一層、一條規則；`Evaluate` 的局部姿勢與 `SampleClip(clip, t)` 逐位元相同（同一個 build），多個時刻 | M2b |
| 2 | Rifle_Walk＋Rifle_Reload 用遮罩正確組合 | `action` 層 UpperBody Override：遮罩內的節點＝換彈片段的取樣，遮罩外＝走路的取樣（逐位元）；軟邊節點＝兩者以權重混；遮罩邊界的父子關係對 | M2b |
| 3 | Rifle_ADS_Walk 用配置替換通用組合 | 同一個 binary 載入兩份 json（有／沒有 `base.rifle.ads_walk`）；輸入 `{rifle, walk, ads}`：有規則時方案的 base＝ADS_Walk、`aim` 層被壓掉；同時 `reloading: yes` 時 `action` 層的換彈**仍在**（需求 4：不應無條件阻止換彈） | M2a（方案）、M2b（姿勢） |
| 4 | 切換不產生非預期的跳變 | 以小步長（例如 1/240 s）掃過 base 換規則、`action` 層出現與消失、組（`equipment`）切換；每步每個節點的 model space 位置變化與旋轉角變化 ≤ 由片段本身速度與淡入時間推出的上限；**負控制**：`fade_seconds = 0` 時同一個掃描要超過上限（證明測試抓得到跳變） | M2a（淡出權重）、M2b（自造骨架的姿勢）、M3（現有素材） |
| 5 | 同一片段被多個 Profile 引用，播放狀態獨立 | 兩份 Profile 引用同一個 `ClipRef`：片段池只 retarget 一次（同一個索引）；兩個實體各自的 `LayerFades` 與時鐘不同，結果各自等於單獨評估的結果；評估前後片段資料的 hash 不變（資源不可變） | M2b、M3 |
| 6 | 優先級、互斥、覆蓋的確定性 | （a）把規則與武器片段的順序全排列（小組）與隨機打亂（大組，固定種子），`CompiledProfile` 的排序結果與每個輸入的方案都相同；（b）同 priority、同具體度、條件重疊 → `AmbiguousRules`；條件互斥（同一維度值不同）→ 不報；（c）壓制循環 → `SuppressionCycle`；（d）priority 高的規則贏、具體的贏一般的 | M2a |
| 7 | 無效引用與不相容骨架被明確檢測 | 每個錯誤碼一個測試：不存在的片段庫、片段名、遮罩節點、維度、值、層、參數、時鐘；片段庫的骨架有骨架未宣告為「可以沒有動畫」的未綁節點 → `IncompatibleSkeleton`；`nodeCount` 不合 → `IncompatibleSkeleton`（不走到 assert） | M2a（Profile 內的名字）、M2b（片段、遮罩、骨架）、M3 |
| 8 | 新增武器姿態不需要改 Engine 核心程式碼 | 測試只用資料加一個新的 `equipment` 值、它的規則、一把寫 `"hold": "<新值>"` 的武器 fixture，跑 3 的同一組檢查；程式碼不變。另外 Engine 的原始碼不含產品詞由純粹的 Code Review 看（AGENTS §3），不加守衛 | M2a（Engine）、M4（遊戲） |
| 9 | 現有動畫沒有非預期的回歸 | M0 的基準：選中的片段與時刻完全相同；姿勢、model space、命中形狀在 Q5 的容許誤差內；既有的 `tests/object_fps_pvp/AnimationTests.cpp`、`tests/object_fps_pvp/world/HoldingTests.cpp`、Match 判定的情境測試**不改判定**照過（要改就照「改判定的檢證」）；三平台 L1 | M3～M5 |

突變：照 D184，每批只跑相關的（新增的、find 落在改動範圍的）；重點守 8.2 節的平手與壓制、6.3 節的時間模式、遮罩的邊界、淡出的方向。

## 12. 請使用者決定（**已定**，2026-12-08；決定與理由見第 14 節。以下保留當時的選項當紀錄）

### Q1 Profile 與 Resolver 放哪一層

| | 做法 | 取捨 | 證據 |
|---|---|---|---|
| **A（推薦）** | 新 Engine 函式庫 `animation`：Profile、Resolver、Plan、Evaluate；不進 ECS、沒有播放器 | 怪物、NPC、之後的產品都用同一套；Engine 不含產品詞（維度與值都是資料）。代價：改 11-23「分層是遊戲規則」那一半；Resolver 是 Bevy 沒有的新程式（第 4.1 節的膠水量） | 第 4.4、4.5、5 節；需求 2「Engine 提供通用的播放、採樣、混合及骨骼遮罩能力」 |
| B | Engine 只加遮罩與層的 Evaluate（`model` 或 `animation`）；Profile 與 Resolver 寫在 `object_fps_pvp` | 不動 11-23；但怪物（#412 M1）與之後的產品要再寫一次選擇規則；規則比對的確定性要每個產品各自證明 | 第 5 節；#412 第 2.2 節 |
| **A′（使用者選定）** | A 再把「選擇」和「骨骼混合」拆成兩個函式庫：`animation_select`（暫名；Profile 格式、Resolver、Plan、`LayerFades`，不依賴 `model`）＋`animation`（遮罩檔、骨骼綁定、Evaluate；依賴 `model` 與 `animation_select`） | 有 A 的全部好處；2D 遊戲可以只用選擇那一塊；Plan 的時間要帶模式（秒或 0～1）、片段與遮罩在選擇端只是名字（6.1 節）。現在拆成本低，格式定了再拆要改很多 | side chat 2026-12-08 提出；第 6.1、14 節 |
| C | 照 Bevy 全套：Engine 加 `AnimationPlayer`（每實體的時間狀態）、圖資源、Transitions，加上狀態機 | 和 Bevy 最接近；但時間不是 tick 的函式，進不了 Match 判定（#363 R1），推翻 D1；規模是需求 6 禁止的「完整 Animation Graph Framework」 | 第 4.1 節；`HANDOFF.md:419` D1 |

### Q2 淡入淡出的狀態

| | 做法 | 取捨 | 證據 |
|---|---|---|---|
| **A（推薦）** | Engine 給 `LayerFades` 這個值與推進它的純函式；遊戲存在自己的元件（Match 的 `PlayerMotion`、Client 的角色表），和 `Locomotion` 同一種 | 任何規則切換都能淡（含蹲↔站、組切換）；Client 中途加入的頭 0.1～0.2 s 和 Match 不同，只影響畫面（同 `Locomotion` 的已接受條件） | 第 8.3 節；`PlayerAnimation.hpp:17-21`；D6 |
| B | 不存狀態：只有遊戲給了開始時刻的事件能淡（換彈、開槍、換槍）；沒有時刻的維度切換（蹲↔站）就是瞬間切換，除非遊戲替它記時刻 | 完全無狀態、兩端完全一致；但需求 8 的「不產生非預期的姿態跳變」要遊戲替每個維度記並複製時刻 | 第 2.3 節 C7 |
| C | 淡出狀態進複製 | 兩端完全一致；多了每個玩家每層的複製資料，沒有收益（只有 Match 判） | 第 8.4 節 |

### Q3 同等級的規則同時成立時

| | 做法 | 取捨 | 證據 |
|---|---|---|---|
| **A（推薦）** | 載入時拒絕（`AmbiguousRules`），要作者用 priority 或條件分開 | 結果和任何順序無關，需求 3.4 的字面要求；作者偶爾要多寫一個 priority | 第 8.2 節；Godot 反例 `animation_node_state_machine.cpp:1105` |
| B | 不報錯，用規則 id 的位元組順序決定 | 兩端一致、和檔案順序無關；但「名字字母序小的贏」是作者看不出來的規則，容易出意外 | 第 8.2 節 |

（附帶的延伸，不是這題的選項：值的 fallback 鏈——例如 `pistol` 沒有某條規則時退回 `rifle` 的。第一版不做，用「條件較少的規則就是 fallback」表達；要的時候另加，不改結構。）

### Q4 和還沒開工的「持握類型」批（`v8-arch-gyo2-hold-type`）

| | 做法 | 取捨 | 證據 |
|---|---|---|---|
| **A（推薦）** | 本設計吸收它：具名持握＝`equipment` 維度的值，武器寫 `"hold"`（M4）；持握類型批取消 | 不做兩次資料格式的改動；「改名改形狀越早越省」（持握類型批自己的理由） | 第 6.6 節；`HANDOFF.md:745` |
| B | 持握類型批先照原計畫做，之後 M4 再改成規則片段 | 持握類型的成果早一點有；武器檔的格式改兩次 | 同上 |
| C | 兩者都暫緩，等第三把武器 | 不動現況；需求的方向延後 | 批次表 `rebuild-batch-plan.zh-Hant.md:127` |

### Q5 additive 的數學（#410 P1 到期）

現在手寫的迴圈：縮放取 base、參考是同片段第 0 幀（`CharacterRig.cpp:447-458`）。`Model::ApplyAdditive` 會把縮放的差也加上，算法順序不同。

| | 做法 | 取捨 | 證據 |
|---|---|---|---|
| **A（推薦）** | M3 起改用 `ApplyAdditive`（逐骨權重的多載），參考在 Profile 裡寫明（`same_clip_at: 0` 重現現況）；M0 基準改成容許誤差比較，量出命中形狀的最大變化寫進宣告 | 只有一套 additive；Profile 的 `additive` 有明確定義；代價：命中形狀有微小變化，基準不能逐位元比 | `tp-holding-declaration.zh-Hant.md:560`（P1「留給需要逐骨遮罩的那一批」）；`Animation.cpp:128-145` |
| B | Evaluate 保留兩種 additive（`ApplyAdditive` 與「保留 base 縮放」）；M3 用後者，基準逐位元比 | M3 能逐位元證明不變；Engine 多一種只有 PvP 用的模式 | 同上 |

## 13. 沒查到、未確認的

- Unity、Unreal、Lyra：本機沒有原始碼，第 4.3 節只引用 #363 當時讀的官方文件；本卡沒有重新查證。
- 效能（R3）：沒有量，只引用盤點的 0.44 ms／12 次取樣。
- 現有 UAL 片段庫對玩家骨架的 unmatched 節點清單（R7）：沒有實際跑過，M3 要先列。
- 「完整的 Rifle_Walk」等需求 8 的實景：素材不存在，只能用自造片段驗證機制。
- 本文件的型別與欄位名稱是草案；實作批的宣告再定（名字照命名規範，卡片自己判）。

## 14. 使用者的決定（2026-12-08）

Q1～Q5 由使用者在 side chat 逐題決定，side chat「btw: 一個個來」（`local_d6d278ef`）轉交本卡；F1 是使用者在本卡直接說的。每項照「原話、比過的選項、理由、出處」記。

| 項 | 原話 | 定下的 | 比過的選項 | 理由 | 出處 |
|---|---|---|---|---|---|
| Q1 | 「Q1 選 A′，下一個」 | **A′**：兩個 Engine 函式庫。`animation_select`（暫名；Profile 格式、Resolver、`PlaybackPlan`、`LayerFades`，不依賴 `model`）＋`animation`（骨骼 Evaluate，依賴 `model` 與 `animation_select`） | A 一個 `animation` 包全部（研究原推薦）／B 遊戲層，Engine 只加遮罩與層混合／C 照 Bevy 全套（播放器＋圖＋狀態機）／A′（side chat 提出） | 使用者先確認 Profile 的內容是外部資料，Engine 只定格式與讀取；再問到不需要 3D 的遊戲（Object_Connect：`library_only`、`default=no`，不連進來，沒有影響）和未來的 2D 動作遊戲。Resolver 和骨骼無關，2D 遊戲可以只用選擇那一塊；Godot、Unity、Bevy 也都是「選擇共用、套用對象分開」。現在就切成本低，等格式定了再拆會改很多 | side chat 2026-12-08（從研究卡分出） |
| Q2 | 「Q2 選 A，下一個」 | **A**：Engine（`animation_select`）定義 `LayerFades` 型別與推進函式；值存在遊戲的元件（Match 的 `PlayerMotion`、Client 的角色表） | A／B 不存狀態，只有帶時刻的事件能淡／C 進網路複製 | 使用者確認 `fade_seconds` 寫在外部 Profile，執行時的狀態由遊戲存；2D 也一樣（`fade_seconds: 0`＝直接切，可中斷幀之後再加欄位）；D6 成立、D1 不變 | 同上 |
| Q3 | 「Q3 選 A，下一個」 | **A**：同層、同 priority、同具體度又可能同時成立的規則，載入時拒絕（`AmbiguousRules`） | A／B 用規則 id 的字母序決定 | 結果和任何順序無關（需求 3.4）；B 是作者看不出來的規則；Godot 同 priority 取陣列最後一個是反例 | 同上 |
| Q4 | 「Q4 選 A，下一個」 | **A**：本設計吸收持握類型批（`v8-arch-gyo2-hold-type`），不另開；具名持握＝`equipment` 的值，在 M4 做 | A／B 持握類型批先做／C 兩批都暫緩 | `weapon.json` 的格式只改一次；具名持握＝`equipment` 的值，不需要另一套結構 | 同上；連帶要更新批次表 `rebuild-batch-plan.zh-Hant.md:127`（主會話） |
| Q5 | 「Q5 選 A」 | **A**：M3 起統一用 `ApplyAdditive`（逐骨權重的版本），參考寫在 Profile（`same_clip_at: 0` 重現現況），M0 基準改成容許誤差比較；命中形狀的變化在 M3 量出來寫進宣告 | A／B Evaluate 保留兩種 additive，M3 逐位元比對 | 只留一套 additive；B 會讓 Engine 多一個只為相容舊程式的模式 | 同上；`tp-holding-declaration.zh-Hant.md:560`（#410 P1 當時留到這一批） |
| F1 | 「對了那個profile不用藥Yaml，用json就可以了，否則又多一個文件格式。」 | Profile（與遮罩檔）只用 **JSON**，不引入 YAML | YAML（需求 3.3 的示例用的格式）／JSON | 不多一種檔案格式；GYO 既有的設定與資源都是 JSON（`json` Module、`TimelineLoader` 的形式） | 使用者在研究卡直接說，2026-12-08 |

**跟著改的地方（本文件內）**：第 0.2 節第 3、4、6 項；第 5 節表格標出函式庫；第 6 節照 A′ 重寫（6.1 模組與界線、6.3 遮罩移出 Profile、6.4 選擇、6.5 骨骼，原 6.5～6.7 改為 6.6～6.8）；第 7 節加「函式庫」欄、編譯與骨骼綁定分開；第 9 節 M2 拆成 M2a、M2b；第 10 節加 R10；第 11 節的批次欄；第 12 節加 A′。

**還沒定、留給實作批的**：`animation_select` 的正式名字（暫名，照命名規範由實作卡自判）；Plan 的 `Wrap` 用不用 `Math::TimeWrap`（不經 `model`）；遮罩檔的檔名與 asset 型別名。
