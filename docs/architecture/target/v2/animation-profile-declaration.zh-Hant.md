# 動畫：資料驅動的選擇與組合：事前宣告（`v8-arch-gyo2-animation-profile`）

照 #460 研究（`research/animation-profile-resolver-research.zh-Hant.md`）與使用者 2026-12-08 的 Q1～Q5、F1，實作「統一資源管理、資料驅動的動畫選擇與組合」，分 M0～M5 七批。

## 0. 狀態與根據

- **狀態**：**使用者 2026-12-08 動工前核准，附一處修訂**（side chat「btw: 一個個來」逐題定，主會話轉來，HANDOFF `v8-arch-gyo2-approve-462`）。本文件是**修訂 1**：遮罩與混合模式改照 Bevy（第 1.1、2.6 節），其餘照原宣告（`c92b2b52c`）。作者 Opus 5.5／high（任務卡「動畫 Profile 實作」，GYO2 重建主會話照使用者「合併開實作卡」開出，HANDOFF `v8-arch-gyo2-1208-merge-460`）。
- **上段**：新的公開介面（兩個 Engine Module、`model` 的兩個多載）、新的資料格式（Profile、規則片段、遮罩檔三個 JSON Data Contract；`weapon.json`、`character.json` 改版）、Match 的命中形狀（決定性）。
- **讀的版本**：`gyo2` `fcf431fe6`（含 #460 合併 `26117f3f0`）。下文行號都是這個 commit 的。
- **依據**：
  - #460 研究第 6 節（A′ 的形狀）、第 9 節（M0～M5）、第 11 節（驗證計劃）、第 12 節（問題）、第 14 節（使用者的決定）。
  - HANDOFF `v8-arch-gyo2-animation-profile-q1-q5`：Q1＝A′、Q2＝A、Q3＝A、Q4＝A、Q5＝A、F1（只用 JSON）。原話照錄：「Q1 選 A′，下一個」「Q2 選 A，下一個」「Q3 選 A，下一個」「Q4 選 A，下一個」「Q5 選 A」「對了那個profile不用藥Yaml，用json就可以了，否則又多一個文件格式。」
  - 使用者的原始需求（研究的「需求」），驗收標準是需求第 8 節的 9 個場景。

### 0.1 用遊戲的例子

對手拿著射釘槍蹲著走，開了一槍，接著換彈；換彈到一半被打中頭。

- **今天**：遊戲的 `ResolveActions`（`PlayerAnimation.cpp:207-262`）用 if-else 決定「下半身播蹲走、上半身播受擊」，`ComposeBody`（`CharacterRig.cpp:376-459`）照固定的「下半身＋上半身」結構混出姿勢。要加「舉鏡蹲走」這種新狀態，得改 C++ 的列舉和 switch。
- **之後**：遊戲每一步只交出狀態——`stance: crouch`、`firing: yes`、`reloading: yes`、`hit: head`，加上 `move`（走了多少）、`aim`（俯仰）這些數字和幾個時鐘。Engine 依角色的 Profile（JSON）選出每一層要播的片段：`gait` 層播蹲走，`action` 層在「受擊 priority 30 ＞ 換彈 20 ＞ 開槍 10」裡選受擊。再照層的順序取樣、混合，得到同一個姿勢。
- 加「舉鏡蹲走」只要在 Profile 加一條規則，C++ 不動。

Match 判命中用的頭的位置，和對手畫面上看到的頭，來自同一份 Profile（兩端的 content digest 不同就連不上）。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 誰定的、出處 | 掛在它上面的 |
|---|---|---|
| A′：選擇與骨骼分成兩個 Engine 函式庫；都不進 ECS、沒有播放器 | 使用者 2026-12-08，Q1 | 第 2 節 |
| 淡出狀態的值存在遊戲的元件；Engine 給型別與推進的純函式 | 使用者 2026-12-08，Q2 | 第 2.3、4.2 節 |
| 同層、同 priority、同具體度、可能同時成立的規則，載入時拒絕 | 使用者 2026-12-08，Q3 | 第 3.2、4.1 節 |
| 持握類型批由 M4 吸收；具名持握＝`equipment` 維度的值 | 使用者 2026-12-08，Q4 | M4 |
| M3 起統一用 `ApplyAdditive`（逐骨權重版）；M0 基準用容許誤差比較 | 使用者 2026-12-08，Q5 | M0、M3、第 8 節 |
| Profile 與遮罩檔只用 JSON | 使用者 2026-12-08，F1 | 第 3 節 |
| D1：第 2 層（每實體的播放器）不進 Engine，時間由遊戲從 tick 推 | 使用者 2026-11-27，HANDOFF `v8-arch-gyo2-anim-layers-decisions` | 第 2、4 節 |
| D6：Match 用 crossfade 中的姿勢擺命中形狀 | 同上 | 第 4.2 節 |
| 取樣結果不保證跨平台逐位元相同；命中只在 Match 算 | `Animation.hpp:22-25`；PvP 盤點 PV6 | 第 4.3、8 節 |
| 換槍經垂手（`lowered` 可由武器覆寫）；空手是拳擊架式 | HANDOFF `v8-arch-gyo2-tp-holding-q1-q5`、`-tp-holding-dev-log-q3` | M3、M4 的 Profile 內容 |
| 第一人稱另一條路（`ViewmodelClipAt`），本線不改 | 研究 R8 | 第 7 節 |

這些決定改掉了 11-23 `v8-arch-gyo2-skeletal-animation-layers` 的「分層、additive 是遊戲規則」那一半（使用者已知情並選定）；D1 不變。

### 0.3 結論

1. 兩個新 Engine Module：**`animation`**（選擇：Profile、Resolver、`PlaybackPlan`、`LayerFades`；不依賴 `model`）與 **`animation_model`**（骨骼：遮罩檔、綁定、Evaluate；依賴 `animation` 與 `model`）。名字和 Q1 原文的寫法不同（原文是 `animation_select`＋`animation`），理由在第 2.1 節；拆法不變。**已核准**（「選 A，下一個」）。
2. 三個 JSON Data Contract：`gyo.animation_profile`、`gyo.animation_rules`（規則片段）、`gyo.bone_masks`，版本都是 1（第 3 節）。
3. 一個 PR、一條功能線（第 6.2 節）。估約 68 小時（第 6.3 節；修訂 1 前約 61 小時）。
4. **P1 已定 A**（「選 A，下一個」）：M3 出貨的 Profile 淡入淡出全部 0；M5 用獨立的 commit 開（第 10 節）。
5. **修訂 1**：規則可以帶自己的遮罩與混合模式；淡入淡出逐骨頭、逐屬性累加權重，照 Bevy（第 1.1、2.6 節）。

## 1. 成熟方案與偏離（照批次表〈每批的設計審查〉第 5 項）

研究第 4 節已讀過 Bevy（`~/Code/GitHome/bevy` 6a911653f）與 Godot（94fc09c）的原始碼；這裡只列和實作有關的取捨。

| Bevy | 本線 | 衝突點 | 膠水 |
|---|---|---|---|
| `BlendGraph` 是可序列化的資源（`crates/bevy_animation/src/graph.rs:104-132`） | Profile 是 JSON 資源，`asset` 的載入器 | 無 | 照 `TimelineLoader`（`engine/modules/timeline/include/engine/timeline/TimelineLoader.hpp`） |
| 節點 DAG：Clip、Blend、Add（`graph.rs:214-239`） | 固定兩級：層 → 來源（單支、變體、1D 混合） | 不做任意巢狀（需求 6 禁止完整的 Graph Framework） | 0：常見的圖都攤得成「層＋來源」 |
| 遮罩是節點的位元欄，子節點繼承（`graph.rs:179-185`、`:383`、`:1052-1054`） | 具名遮罩 → 逐骨權重（0～1），掛在層（預設）或規則上 | 多了軟邊；只有層→規則兩級，沒有更深的繼承 | 0：`Model::Blend` 已吃逐骨權重。詳見第 2.6 節 |
| `AnimationPlayer`、`AnimationTransitions` 是 Engine 的元件，時間由 `Time` 累積（`lib.rs:748-750`、`transition.rs:78-101`） | 沒有播放器；`LayerFades` 是值，由遊戲存 | D1、Q2：時間要是 tick 的函式，Match 才能判 | 遊戲每個角色多一個欄位、每步一次 `Resolve` |
| Add 節點直接加片段值（`animation_curves.rs:464-517`） | Additive 層必須宣告參考 | 需求 3.5 | 0：`Model::ApplyAdditive` 已吃 reference |
| 沒有選擇規則（使用者的 System 呼叫 `play`） | Resolver（條件、priority、具體度、壓制、fallback） | Bevy 沒有對應物 | 新寫約 600～900 行（研究 4.1 的估計）。Godot 狀態機同 priority 取陣列最後一個（`scene/animation/animation_node_state_machine.cpp:1095-1110`），本線照 Q3 拒絕 |

### 1.1 修訂 1：遮罩與混合模式照 Bevy（推翻原宣告的 Unity 式）

**原宣告**（`c92b2b52c` 第 1 節末）：每層只有一個遮罩與一種混合模式，規則不能覆寫（Unity Animator 的 layer 做法）。理由寫的是「同一層的新舊兩條規則若遮罩不同，混合的定義會分岔」。

**使用者的決定**（2026-12-08，`v8-arch-gyo2-approve-462` 第 3 項）：原話「選 A ，現在這個時代，實作是最便宜的，下一個」。A＝照 Bevy：規則可以帶自己的遮罩與混合模式，淡入淡出逐骨頭、逐屬性累加權重（研究 6.3 原本的寫法）。比過 B＝原宣告的 Unity 式。

**原宣告的理由為什麼不成立**：它的前提是「一層先混成一個姿勢，再以一個權重疊上去」。在這個前提下，新舊兩條規則遮罩不同時，那一個姿勢在某些骨頭上確實沒有定義。但 Bevy 不是這樣算的：

- 遮罩是節點的位元欄，子節點繼承（`crates/bevy_animation/src/graph.rs:179-185`、`computed_masks` `:383`、累積 `:1052-1054`）；求值時，被遮掉的片段對那個目標整支跳過（`lib.rs:1218-1226`）。
- 混合是**逐目標、逐屬性**的累加暫存器：每個貢獻 `W += w`、`v = interpolate(v, 值, w / W)`（`animation_curves.rs:464-517` 的 `combine`、`:520-533` 的 `initialize_blend_register`）。
- 淡入淡出只是降低舊動畫的權重（`transition.rs:111-142`）。

所以兩條規則的遮罩不同時，每個骨頭、每個屬性上照樣有定義：兩邊都有的骨頭在新舊之間淡；只有舊遮罩的骨頭，舊姿勢淡出、露出下面的層；只有新遮罩的骨頭，新姿勢從下面的層淡入（第 2.6 節）。

**原宣告為什麼會這樣寫**：Unity 的做法是從官方文件推的，沒有回頭讀 Bevy 的求值程式就下了「沒有定義」的結論。批次表〈每批的設計審查〉第 5 項（Bevy 為主參考，偏離要寫衝突點與膠水量）本應在宣告時抓到；實際上是使用者在 side chat 讀原始碼時抓到的。**規則對照**：該抓到的＝設計審查第 5 項（由宣告作者在寫宣告時套用）；實際抓到的＝使用者（side chat）。

**選 A 的好處**：層數少；新增局部動作（局部受擊、單手後座力）只要加規則，不用改層的結構。

## 2. 模組與界線

### 2.1 兩個 Module

```text
engine/modules/model            （已有）M1 補兩個函式（第 2.4 節）
engine/modules/animation        （新）選擇。library_only=yes、default=no；depends: asset；private: json
    Profile 的格式、載入器（兩種文件）、Compile、Resolve、PlaybackPlan、LayerFades、CanonicalBytes
engine/modules/animation_model  （新）骨骼。library_only=yes、default=no；depends: animation;model;asset；private: json
    遮罩檔的格式與載入器、Bind、Evaluate、CheckCoverage
```

**名字**（卡片照命名規範自判，N11、N17）：同一組 API 的先例是 `timeline`（純資料、載入器、取樣，不依賴 `model`）＋`timeline_model`（`config/modules.csv` 的描述「Between world_timeline and model」）＋`world_timeline`（ECS）。照這個寫法：

- 不依賴骨骼的那一塊叫 `animation`（對應 `timeline`），namespace `GYO::Engine::Animation`。
- 接到 `model` 的那一塊叫 `animation_model`（對應 `timeline_model`），namespace `GYO::Engine::AnimationModel`。
- 之後要 ECS 的播放（研究 6.1 的重開條件）就叫 `world_animation`；2D 的套用端例如 `animation_sprite`。
- `animation_select` 不用：GYO 的 `X_Y` 是「在 X 與 Y 之間」（`window_camera`、`camera_render`、`timeline_model`），`select` 不是一個 Module，會讀錯。

和 Q1 原文的對應：原文的 `animation_select`＝本宣告的 `animation`；原文的 `animation`＝本宣告的 `animation_model`。拆法、依賴方向、各自的內容都照 Q1。

兩個都是自己維護、介面是我們的 → Module（GYO2 用詞）；不碰第三方函式庫，沒有 Plugin。Object_Connect 不連進來（`default=no`）。

### 2.2 Engine、遊戲、資料的界線

| 能力 | 歸屬 | 在哪 |
|---|---|---|
| 取樣、混合、逐骨權重、additive、IK | Engine | `model`（已有；M1 補逐骨權重的 additive） |
| 遮罩的**定義方式**（子樹、排除、軟邊）→ 逐骨權重 | Engine | `model::BuildMask`（M1）；遮罩檔由 `animation_model` 讀 |
| **哪些**遮罩（`UpperBody`＝`spine_01` 以下） | 資料 | 每副骨架一份的遮罩檔 |
| 規則的比對方法（條件、priority、具體度、壓制、fallback、平手拒絕）、淡入淡出的推進、時間模式的換算 | Engine | `animation` |
| 層的疊法（依序 Override／Additive、遮罩、權重） | Engine | `animation_model::Evaluate` |
| **哪些**層、哪些維度與值、規則的內容 | 資料 | Profile、規則片段 |
| 遊戲狀態 → 維度值、參數、時鐘（拿著什麼、走多快、換彈進度） | 遊戲 | 取代 `ResolveActions` 的遊戲函式 |
| 步態（相位、站走權重）、跳躍相位、垂手權重、俯仰換算 | 遊戲 | `Locomotion`、`AnimationRules`（不變） |
| 每層淡出狀態的保存 | 遊戲存值、Engine 推進 | Match 的 `PlayerMotion`、Client 的角色表 |
| 片段池（同一支片段只 retarget 一次）、retarget 設定 | 遊戲 | `ClipPool`（`CharacterRig.cpp:110` 起） |
| 命中形狀、掛點、IK 目標 | 遊戲 | 不變（11-23） |

**不用 Resolver 的作者**：`PlaybackPlan` 是公開的資料，`Evaluate` 不依賴 `Resolve`；作者可以自己填 Plan（研究 6.7，AGENTS §1-10）。**只要選擇的遊戲**（2D）：只連 `animation`，Plan 由自己的套用端解釋。2D 套用端本線不做。

### 2.3 `animation` 的公開介面（形狀；欄位名在 M2a 照命名規範定稿）

```cpp
namespace GYO::Engine::Animation {

// The two documents as read: names are still strings. Plain data, so an author can also build one in code.
struct ProfileDocument final { /* dimensions, params, clocks, variants, layers, rules */ };
struct RulesDocument final { /* rules only (a fragment) */ };
// gyo.animation_profile / gyo.animation_rules, version 1 (section 3). Through the json Module.
Base::Result<ProfileDocument, ProfileFileFailure> ParseProfile(std::string_view utf8Json);
Base::Result<RulesDocument, ProfileFileFailure> ParseRules(std::string_view utf8Json);
class ProfileLoader;  // asset type "animation_profile", format json
class RulesLoader;    // asset type "animation_rules", format json

// A fragment and the conditions added to each of its rules (the caller's: a weapon's id, say), and the prefix of its
// rule ids.
struct Fragment final { const RulesDocument* rules; std::vector<std::pair<std::string, std::string>> scope; std::string idPrefix; };

// Names to indices, every rule of section 4.1 checked, each layer's rules sorted. Immutable, shared by every entity.
Base::Result<CompiledProfile, ProfileFailure> Compile(const ProfileDocument& profile, std::span<const Fragment> fragments);

// Looked up once at load; every step uses the indices only.
std::optional<DimensionId> FindDimension(const CompiledProfile&, std::string_view);
std::optional<ValueId> FindValue(const CompiledProfile&, DimensionId, std::string_view);
std::optional<ParamId> FindParam(const CompiledProfile&, std::string_view);
std::optional<ClockId> FindClock(const CompiledProfile&, std::string_view);
std::optional<VariantId> FindVariant(const CompiledProfile&, std::string_view);
std::span<const ClipName> ClipNames(const CompiledProfile&);   // {library asset id, clip name}
std::span<const std::string> MaskNames(const CompiledProfile&);

// The bytes the content digest hashes: the compiled rules in their sorted order, independent of the order of the
// file and of the fragments.
std::vector<std::byte> CanonicalBytes(const CompiledProfile&);

struct ResolveInput final {
    double now;                          // the caller's seconds (a tick's time)
    std::span<const ValueId> values;     // one per dimension
    std::span<const float> params;       // one per param
    std::span<const double> clocks;      // one per clock
    std::span<const std::uint32_t> variants;  // one per variant
};
// Per layer: the current rule and the rules still fading out, each with when it was replaced (Bevy's transitions,
// transition.rs:33-36). capacityPerLayer is the author's: when a layer is full, the oldest fading rule is dropped.
struct LayerFades final { /* per layer: current rule + up to capacityPerLayer fading rules, each with since */ };
LayerFades MakeFades(const CompiledProfile&, std::size_t capacityPerLayer);
PlaybackPlan MakePlan(const CompiledProfile&);   // sized once; Resolve allocates nothing

// Picks each layer's rule, applies the suppressions, moves the fades, writes the samples with their times (seconds
// with a wrap, or normalized 0..1) and weights. Pure but for fades and out.
void Resolve(const CompiledProfile&, const ResolveInput&, LayerFades& fades, PlaybackPlan& out);

} // namespace GYO::Engine::Animation
```

- **Plan 的形狀**：每層一筆（層的序號、層權重），層裡是條目：現在的規則與淡出中的規則（至多 `capacityPerLayer` 條），每條帶自己的權重、**混合模式、遮罩序號**（規則沒寫就是層的）；每條一個取樣，1D 混合時兩個取樣與混合比例；Additive 的條目帶自己的參考取樣。條目的順序固定：最舊的淡出規則在前、現在的規則在後。取樣＝片段序號、時間模式（`Seconds`＋`Math::TimeWrap`，或 `Normalized`）、時間。選擇端不知道片段多長（研究 6.1 第 2 點）。
- **Wrap** 用 `Math::TimeWrap`（`engine/math`，`Model::Wrap` 本來就是它的別名，`Animation.hpp:34`），不經 `model`。研究 14 節留給實作批的這一題，就此定。
- **錯誤**（AGENTS §1-9，N25 的 `…Failure`＝E2，只說發生什麼）：
  - `ProfileFileCode`：`BadJson`、`BadVersion`、`BadField`（detail 帶 JSON pointer）。和 `TimelineFileCode` 同形。
  - `ProfileCode`：`DuplicateName`、`DuplicateId`、`UnknownDimension`、`UnknownValue`、`UnknownLayer`、`UnknownParam`、`UnknownClock`、`UnknownVariant`、`ClosedDimension`（片段的 scope 給了封閉維度沒有的值）、`AmbiguousRules`（detail 帶兩條規則的 id 與重疊的條件）、`SuppressionCycle`、`MissingDefault`、`AdditiveWithoutReference`、`BadTime`、`BadBlend`（1D 混合的點不足、不遞增、非有限）、`BadWeight`。
- **呼叫端的誤用**（`values` 長度不對、值越界）是程式錯誤，`GYO_ASSERT`。

### 2.4 `model` 的補充（M1）

```cpp
// Per-node weights: out[i] = ApplyAdditive of node i with weights[i].
void ApplyAdditive(std::span<const LocalTransform> base, std::span<const LocalTransform> motion,
                   std::span<const LocalTransform> reference, std::span<const float> weights,
                   std::span<LocalTransform> out);

struct MaskSpec final {
    std::vector<std::string> include;                    // subtree roots (the node and every descendant)
    std::vector<std::string> exclude;                    // subtrees taken out of include
    std::vector<std::pair<std::string, float>> weights;  // one node's own weight, set last
};
// MaskCode: UnknownNode, BadWeight (not finite or outside 0..1).
Base::Result<std::vector<float>, MaskFailure> BuildMask(std::span<const Node> nodes, const MaskSpec& spec);
```

### 2.5 `animation_model` 的公開介面（形狀）

```cpp
namespace GYO::Engine::AnimationModel {

struct BoneMasks final { /* name -> Model::MaskSpec */ };
Base::Result<BoneMasks, BoneMasksFileFailure> ParseBoneMasks(std::string_view utf8Json);  // gyo.bone_masks v1
class BoneMasksLoader;  // asset type "bone_masks", format json

// The clip names of a profile bound to the caller's clip pool, the mask names to per-node weights. Immutable.
using ResolveClip = std::function<Base::Result<std::uint32_t, BindFailure>(const Animation::ClipName&)>;
Base::Result<SkeletalBinding, BindFailure> Bind(const Animation::CompiledProfile& profile,
                                                std::span<const Model::Node> skeleton, const BoneMasks& masks,
                                                const ResolveClip& resolve, std::span<const Model::AnimationClip> pool);

// Starts from the rest pose and applies each layer in order, per node and per property (section 2.6): a layer's
// override entries are accumulated as Bevy's combine does, then blended onto the stack by min(W, 1) x layer weight;
// its additive entries follow, each by its mask x entry weight x layer weight. Normalized times are multiplied by the
// clip's duration here.
void Evaluate(const SkeletalBinding&, std::span<const Model::AnimationClip> pool, const Animation::PlaybackPlan&,
              std::span<const Model::Node> skeleton, std::span<Model::LocalTransform> out, EvaluateScratch&);

// The skeleton check of a name binding (section 5): every target node is bound, or named in `unanimated`.
Base::Result<void, BindFailure> CheckCoverage(const Model::NameBinding&, std::span<const Model::Node> target,
                                              std::span<const std::string> unanimated);

} // namespace GYO::Engine::AnimationModel
```

- `BindFailure` 的 code：`UnknownMask`、`UnknownMaskNode`、`BadMaskWeight`（後兩個來自 `BuildMask`）、`UnknownClip`（`resolve` 回的）、`IncompatibleSkeleton`。
- 片段池用 `std::span<const AnimationClip>`、取得用一個函式，不定義虛擬的介面類別（研究 6.5 的 `ClipSource`）：呼叫端只需要「名字 → 序號」一個動作，類別多出生命週期與繼承，沒有收益。
- `EvaluateScratch` 持有暫存的姿勢，呼叫端每個執行緒一份；`Evaluate` 不配置。
- `Bind` 為每支用到的片段預先算好「節點 × 屬性（位移、旋轉、縮放）有沒有關鍵影格」的位元，`Evaluate` 用它判斷一條規則有沒有動到某個骨頭的某個屬性（第 2.6 節）。

### 2.6 混合怎麼算（修訂 1：照 Bevy，逐骨頭、逐屬性累加權重）

用遊戲的例子：對手在走路（`gait` 層，全身），右手正在開槍的後座力（`action` 層，規則帶遮罩 `RightArm`），這時被打中胸口，`action` 層換成受擊（規則帶遮罩 `UpperBody`），淡入 0.1 秒。這 0.1 秒內：右手上，後座力淡出、受擊淡入；右手以外的上半身，走路的姿勢逐漸被受擊蓋過；下半身不受影響。

`Evaluate` 照層的順序處理；「堆疊」從靜止姿勢開始。對一層：

1. **條目的權重**（`Resolve` 算好放在 Plan）：照 Bevy 的貪婪分配（`transition.rs:111-142`）：從最新的淡出規則往舊的走，每條拿「自己的淡出權重 × 剩下的」；現在的規則拿最後剩下的。淡出權重＝1 − (now − since) / fade_seconds，夾在 0～1；降到 0 就從 `LayerFades` 移除。`fade_seconds` 是被換掉的那一刻、新規則的（規則沒寫就是層的）；0 時直接移除，等於瞬間切換。層被壓掉或沒有規則可選時，現在的規則是「沒有」，只剩淡出中的條目。
2. **貢獻權重**：條目 e 在骨頭 i、屬性 c 上的 `w = 條目權重 × 遮罩權重(e 的遮罩, i) × 動到(e 的片段, i, c)`。「動到」是 0 或 1：片段在節點 i 的軌道上這個屬性有關鍵影格；1D 混合取兩支片段的聯集；`still` 也算（它取的是片段某一刻的值）。
3. **Override 的條目**：逐骨頭、逐屬性累加，照 Bevy `combine`（`animation_curves.rs:483-510`）：暫存器 (v, W)；第一個 `w > 0` 的貢獻 `v = 值`、`W = w`；之後每個 `W += w`、`v = interpolate(v, 值, w / W)`（位移、縮放線性，旋轉最短弧 slerp）。
4. **疊到堆疊上**：`stack[i].c = interpolate(stack[i].c, v, min(W, 1) × 層權重)`。`W == 0`（這一層沒有條目動到這個骨頭的這個屬性）時不碰。
5. **Additive 的條目**：在 Override 之後，照條目的順序對堆疊套 `Model::ApplyAdditive`（M1 的逐骨權重版），權重 `w × 層權重`，參考是條目自己的。

**遮罩不同時的三種骨頭**（舊規則遮罩 A、新規則遮罩 B，新規則淡入到 α）：

| 骨頭 | W | 結果 |
|---|---|---|
| 在 A 也在 B | 1 | 在舊與新之間淡（等於 `Blend(舊, 新, α)`） |
| 只在 A | 1 − α | 舊姿勢淡出，露出下面的層 |
| 只在 B | α | 新姿勢從下面的層淡入 |
| 都不在 | 0 | 這一層不碰 |

**和 Bevy 的對照**（批次表〈每批的設計審查〉第 5 項）：

| Bevy | 本線 | 衝突點 | 膠水 |
|---|---|---|---|
| 遮罩是位元、子節點繼承，被遮掉的片段整支跳過（`graph.rs:179-185`、`:1052-1054`；`lib.rs:1218-1226`） | 遮罩是逐骨權重，掛在層（預設）或規則上 | 多了軟邊；只有兩級，規則的遮罩就是有效遮罩 | 0 |
| 逐目標、逐屬性的累加暫存器，片段只貢獻它有曲線的屬性（`animation_curves.rs:464-533`） | 同（第 2、3 點） | Bevy 看曲線存不存在；本線看軌道的屬性有沒有關鍵影格（`Model::SampleClip` 會把沒有關鍵影格的屬性填成靜止值，所以要另外記） | `Bind` 預算位元，約 30 行 |
| 權重只在貢獻者之間正規化：只有一個貢獻者時，權重多少都取它的值（`:520-533`） | 層內照 Bevy 正規化；疊到下面的層時用 `min(W, 1) × 層權重`，下面的層等於隱含的貢獻者 | **偏離**：Bevy 要表達「走路以 0.3 疊在待機上」，得在圖裡放 Blend 節點、讓兩個子節點各帶權重；本線用層的權重（`gait` 層權重 `move`）。照 Bevy 做就要把層換成圖節點，等於回到需求 6 禁止的 Graph Framework | 0：層權重就是現行 `ComposeBody` 的 `Blend(lower, gait, moveWeight)` |
| 淡出清單不限長度（`transition.rs:33-36`、`:78-101`） | 每層至多 `capacityPerLayer` 條淡出中（作者在 `MakeFades` 給） | **偏離**：`Resolve` 不配置（每步在 Match 跑）；滿了就丟最舊的一條，那一條剩下的權重會一次消失 | 0。只在 `fade_seconds` 內連續切換超過容量次才發生；第 9 節場景 4 掃描連續切換 |
| Additive 是 `value += weight × input`，片段須是差值（`blendable.rs:106-116`） | `ApplyAdditive`＋宣告的參考 | 原宣告第 1 節已寫（需求 3.5） | 0 |

**條目的順序為什麼固定**：Bevy 的 `interpolate(v, 值, w / W)` 對旋轉不嚴格交換（slerp 的浮點），順序不同結果的最後幾位會不同。本線固定「最舊的淡出規則在前、現在的在後」，和檔案順序無關，第 4.1 節的確定性不受影響。

## 3. JSON Data Contract（三份，版本 1）

共通的規則（照 `gyo.timeline` 的寫法，`TimelineCodec.hpp`）：

- 頂層有 `"schema"` 與 `"version"`；`schema` 不對或 `version` 不是 1 → `BadVersion`。
- 欄位缺、型別錯、出現契約沒有的欄位 → `BadField`（detail 帶 JSON pointer）。不認識的欄位不忽略，打錯字在載入時就看得到（研究 R4）。
- 名字是非空的 UTF-8 字串；同一類裡不重複（`DuplicateName`）。
- 數字都要有限。數量沒有固定上限（序號是 `uint16_t`，超過 65535 → `BadField`）。

### 3.1 `gyo.animation_profile`

```json
{
  "schema": "gyo.animation_profile",
  "version": 1,
  "dimensions": [
    { "name": "stance", "values": ["stand", "crouch"] },
    { "name": "firing", "values": ["no", "yes"] },
    { "name": "weapon", "values": ["none"], "open": true }
  ],
  "params": ["move", "run", "aim", "lowered"],
  "clocks": ["life", "gait", "jump", "fire"],
  "variants": ["shot"],
  "layers": [
    { "name": "base", "mask": "FullBody", "blend": "override", "required": true },
    { "name": "gait", "mask": "FullBody", "blend": "override", "weight": { "param": "move" } },
    { "name": "action", "mask": "UpperBody", "blend": "additive", "fade_seconds": 0.0 }
  ],
  "rules": [
    { "id": "base.idle", "layer": "base", "when": {},
      "source": { "clip": { "library": "object_fps_pvp.model.player.boxing_guard", "clip": "Armature|Boxing_Idle_Loop" },
                  "time": { "mode": "seconds", "clock": "life", "wrap": "loop" } } },
    { "id": "gait.stand", "layer": "gait", "when": { "stance": "stand" },
      "source": { "blend1d": { "param": "run", "points": [
        { "at": 0, "clip": { "library": "object_fps_pvp.model.animation.ual1_mannequin", "clip": "Armature|Walk_Loop" } },
        { "at": 1, "clip": { "library": "object_fps_pvp.model.animation.ual1_mannequin", "clip": "Armature|Jog_Fwd_Loop" } } ] },
        "time": { "mode": "phase", "clock": "gait" } } },
    { "id": "action.shoot", "layer": "action", "when": { "firing": "yes" }, "priority": 10,
      "source": { "variants": { "by": "shot", "clips": [ { "library": "…", "clip": "…" } ] },
                  "time": { "mode": "progress", "clock": "fire" } },
      "reference": { "same_clip_at": 0 } }
  ]
}
```

| 欄位 | 意思 | 編譯時查的 |
|---|---|---|
| `dimensions[]` | `name`、`values`（至少一個）、`open`（預設 false：片段的 scope 可不可以加值） | 名字不重複 |
| `params[]`、`clocks[]`、`variants[]` | 遊戲每步給的浮點、時鐘（秒或週期）、整數 | 名字不重複 |
| `layers[]` | 依序疊。`name`、`mask`（遮罩名，只是名字）、`blend`（`override`／`additive`）、`weight`（數字或 `{"param": …}`，預設 1）、`fade_seconds`（≥ 0，預設 0）、`required`（預設 false） | `required` 的層要有一條 `when: {}` 的規則（`MissingDefault`）；權重的數字在 0～1（`BadWeight`） |
| `rules[].id` | 規則的身分，錯誤訊息用 | 不重複（`DuplicateId`） |
| `rules[].when` | 維度 → 一個值或值的陣列；沒寫的維度＝不管。具體度＝寫了幾個維度 | 維度與值存在 |
| `rules[].priority` | 整數，預設 0；大的先 | — |
| `rules[].source` | 三種之一：`clip`（單支）、`variants`（`by` 一個變體，`clips` 依 `變體值 mod 數量` 取）、`blend1d`（`param`、`points[]` 的 `at` 與 `clip`，至少 2 點、`at` 遞增）；都帶 `time` | `BadBlend`、`UnknownParam`、`UnknownVariant` |
| `time` | `seconds`（時鐘值就是秒，`wrap` 必填）、`phase`（時鐘值的小數部分，Loop）、`progress`（時鐘值是 0～1，Clamp）、`still`（`at`：0～1 的固定時刻） | `BadTime` |
| `rules[].mask` | 遮罩名（只是名字）；沒寫就用層的 `mask`（修訂 1） | — （名字在 `Bind` 時對遮罩檔查，`UnknownMask`） |
| `rules[].blend` | `override`／`additive`；沒寫就用層的 `blend`（修訂 1） | `BadField` |
| `rules[].reference` | 有效的混合模式（規則的或層的）是 additive 時必填：`same_clip_at`（0～1）、`clip_at`（另一支片段＋0～1）、`"baked"`（片段本身已是差值：參考＝位移 0、旋轉單位、縮放 1）；有效的混合模式是 override 時不可寫 | `AdditiveWithoutReference`、`BadField` |
| `rules[].fade_seconds` | 這條規則被選中時的淡入時間（覆寫層的） | ≥ 0 |
| `rules[].suppresses` | 層名的陣列，或 `"*"`（其他全部層） | 層存在；壓制關係無循環（`SuppressionCycle`） |

- 層的 `mask`、`blend` 是預設；規則可以帶自己的（修訂 1，第 1.1、2.6 節）。
- Profile 不寫骨架、不寫遮罩的內容；用哪份遮罩檔由角色的資料（`character.json`）指定。

### 3.2 `gyo.animation_rules`（規則片段）

```json
{ "schema": "gyo.animation_rules", "version": 1, "rules": [ /* 和 3.1 的 rules 同形 */ ] }
```

- 呼叫端（遊戲）合成時給 `scope`（例：`weapon: nailer_v2`）與 id 的前綴。Engine 把 scope 加進每條規則的 `when`；scope 的維度是 `open` 時，值可以是 Profile 沒列的（編譯時加進該維度），封閉維度則要已有（`ClosedDimension`）。
- 片段的規則和 Profile 的規則一起排序、一起做平手檢查；合成的順序不影響結果（第 4.1 節）。
- 規則的欄位和 3.1 完全相同，包括修訂 1 的 `mask`、`blend`、`reference`。
- 用途：一把武器擁有自己的動畫（拿掉一把武器，其他照樣成立，AGENTS §1-8），具名持握以外的個別覆寫（持握類型批的「個別再覆寫」）。

### 3.3 `gyo.bone_masks`

```json
{
  "schema": "gyo.bone_masks",
  "version": 1,
  "masks": [
    { "name": "FullBody", "include": ["root"] },
    { "name": "UpperBody", "include": ["spine_01"] },
    { "name": "LowerBody", "include": ["root"], "exclude": ["spine_01"] },
    { "name": "ArmsAndSpine", "include": ["spine_02"], "exclude": ["neck_01"], "weights": [{ "node": "spine_02", "weight": 0.5 }] }
  ]
}
```

- 節點名在 `Bind` 時對骨架查（`UnknownMaskNode`）；讀檔只查形狀。
- `masks` 用陣列（不用物件）：名字的順序在檔案裡看得到，和 Profile 的 `layers` 一樣。

### 3.4 遊戲的資料改版

| 檔 | 改在 | 改了什麼 |
|---|---|---|
| `characters/player/character.json` | M3 | version 5 → 6：`animation_set_asset_id` 換成 `animation_profile_asset_id`、`bone_masks_asset_id`；`animation_binding` 加 `unanimated_nodes`（第 5 節） |
| `characters/player/animation_profile.json`、`bone_masks.json`（新） | M3 | 重現現況的 Profile 與遮罩檔；catalog 登記型別 `animation_profile`、`bone_masks` |
| `characters/player/presentation.json` | M5 | 拿掉 `upper_body_root`（改由遮罩檔表達）；version 1 → 2。〔M5 實作：`locomotion` 改成指名步態的兩支片段 `walk`／`jog`（`{ clip, native_speed }`），週期距離的片段長度原本取自動畫集合；理由見 M5 dev_log〕 |
| `characters/player/animations.animset.json` | M5 | 刪除（內容在 M3 已搬進 Profile）；catalog 拿掉 |
| `weapons/*/weapon.json` | M4 | `third_person` 換成 `{ "hold": "<equipment 的值>", "rules": "<gyo.animation_rules 的 asset id，可省>", "shot_seconds": … }`；version 1 → 2（第 11 節） |

## 4. 確定性

### 4.1 規則比對和任何順序無關

1. **輸入**：維度值、參數、時鐘都是已複製的狀態與 tick 的函式（照現在的 `AnimationInputOf`）。浮點門檻（多快算走）留在遊戲的 `Locomotion`。
2. **排序**：每層的規則依（priority 降、具體度降）排。每條規則的條件編成「每個維度一個值的位元集」；比對是位元 AND，第一條符合的就停。
3. **平手**（Q3）：同層、同 priority、同具體度的兩條規則，若存在某個輸入讓兩條同時成立（每個維度：兩條都沒寫，或值集合有交集），編譯時回 `AmbiguousRules`。所以執行時每層至多一條最優規則，結果不依賴檔案順序、容器走訪順序、片段的合成順序。
4. **壓制**：所有層選完後一起套；壓制關係無循環，照編譯時的拓撲順序套；被壓掉的層，它的規則的 `suppresses` 不生效。被壓掉的層等於「沒有規則」，照該層的 `fade_seconds` 淡出。
5. **驗證**：把規則與片段的順序全排列（小組）與固定種子打亂（大組），`CanonicalBytes` 與每個輸入的 Plan 都相同（第 9 節場景 6）。

### 4.2 兩端各跑什麼

| | `Resolve` | `Evaluate` | 淡出狀態 |
|---|---|---|---|
| Match | 每一步替每個玩家跑（推進淡出狀態，和 `Advance(Locomotion)` 同一個 System，`PvpWorld.cpp:775-784` 一帶） | 只在判命中時（`PvpWorld.cpp:722-729` 一帶）；判命中用淡出狀態的**複本**跑 `Resolve`，不改狀態（今天判命中只讀 `locomotion`，同一個做法） | 存在 `PlayerMotion` |
| Client（遠端玩家） | 每幀 | 每幀（`ClientWorld.cpp:943-948` 一帶） | 存在角色表（`characters->locomotion` 旁邊） |
| Client（自己） | 第三人稱身體不畫 | — | 回滾不碰動畫（照現在） |

- **選中的規則與片段**：兩端相同（結構一致）。這是 Profile 進 digest 加上第 4.1 節保證的。
- **淡出狀態**：Match 每步推、Client 每幀推，換規則的時刻相差至多一幀；Client 中途加入時頭一個 `fade_seconds` 和 Match 不同。只影響畫面，和 `Locomotion` 的步態相位今天兩端本來就不同是同一個已接受的條件（`PlayerAnimation.hpp:17-21`）。
- **D6**：Match 也推淡出狀態，命中形狀用的就是 crossfade 中的姿勢。
- **不加複製、不加回滾狀態**（研究 8.4）。

### 4.3 content digest

- `CharacterDigest`（`ContentHash.cpp:214` 起）的版本字串 `gyo.object_fps_pvp.character/6` → `/7`（M3）。〔M4：→ `/8`，多收 `equipment` 維度依 holding 的值。〕
- 收：`CanonicalBytes(compiled)`（合成片段之後）、每個遮罩的逐骨權重、片段池的每支片段（照現在的 `HashClip`）、`Bind` 的片段序號。拿掉 `sets`、`upperMask`（M5 前在 M3 就不再收，因為 M3 起它們不再決定姿勢）。
- 兩端的 Profile、片段、遮罩任一不同，digest 就不同，連不上（研究 R5）。

### 4.4 浮點

照 PV6，不要求跨平台逐位元相同。要求：同一台機器、同一個 build、同一串輸入 → 同一個結果（測試用）。

## 5. 骨架不相容要能明確檢測

> 2026-12-31 已被[真實大小的宣告](asset-real-size-declaration.zh-Hant.md)取代：`animation_binding` 整段刪掉，哪些節點可以不動改由皮膚決定，倍率由兩副骨架算出。下面是當時的紀錄。

今天的漏洞：`ClipPool::LibraryOf`（`CharacterRig.cpp:143-150`）用 `BindByName` 綁節點，只濾掉 `ignored_source_nodes`，**不看 `unmatchedTarget`**：片段庫少了身體的某些節點、甚至整個換成別的骨架，都只會得到靜止的姿勢，不報錯。

做法：

1. **名字對不上**：`animation_model::CheckCoverage`（M2b）——身體的每個節點，要嘛綁到片段庫的某個節點，要嘛列在角色資料的 `animation_binding.unanimated_nodes` 裡；否則 `IncompatibleSkeleton`，detail 列出沒綁到的節點名。遊戲的 `ClipPool::LibraryOf` 在 retarget 前呼叫它（M3）。
2. **節點數對不上**：`Bind` 檢查每支用到的片段 `nodeCount == skeleton.size()`，否則 `IncompatibleSkeleton`——在載入時報，不讓它走到 `SampleClip` 的 assert（`Animation.cpp:104`）。
3. 兩端都在 World 建立前失敗（`LoadCharacterRig` 回 `nullopt` 的同一條路）。
4. **現有素材**：M3 先實際列出 UAL1、`boxing_guard` 對 `Player_V20` 的 unmatched 清單，寫進 `unanimated_nodes`，清單與每個節點的理由寫進 dev_log。命中形狀、遮罩根、掛點用到的節點出現在清單裡就停（第 6.4 節第 5 條）。
5. 跨骨架的 retarget 本身照需求 5 是獨立問題，不在本線。

## 6. 分批

### 6.1 七批的範圍與完成條件

每批：先 `git fetch`＋`git merge origin/gyo2`（不 rebase）；實作與測試；設計審查（批次表〈每批的設計審查〉）；相關突變（D184）；dev_log 和該批同一個變更提交（`docs/dev_logs/2026_12_xx_gyo2_animation_<批>.zh-Hant.md`）。

| 批 | 代號 | 範圍 | 完成條件 |
|---|---|---|---|
| M0 | `anim-baseline` | 把現在 `ComposeBody`／`PoseBody` 的結果存成基準。情境矩陣：站、走、跑、走跑之間、蹲、蹲走、跳三相位、死亡、俯仰上中下與中間值、垂手 0／0.5／1、開槍（兩種拳）、換彈、受擊、爆頭、收拔槍中開槍 ×（角色組、射釘槍、AK、拳頭）× 每情境 1～2 個時刻（實作時為守 1 MB 減到這個數，M0 dev_log）。每筆存：用到的片段（名字；角色表不保留片段庫 id）、部位、時刻、wrap、權重、是否 additive（M0 審查後的中立形狀，§6.1 附註）；所有節點的 model space 位置與旋轉；Match 的七個命中形狀的端點。檔案 `tests/object_fps_pvp/data/animation_baseline.json`，產生它的是標 `doctest::skip()` 的測試案，單獨以 `--no-skip` 跑時寫檔（原寫環境變數 `GYO_WRITE_ANIMATION_BASELINE`；MSVC 的 C4996 被 warning gate 擋下，M2a 改） | 現行程式對基準的比較測試在本機與 L1 三平台通過：片段與時刻完全相同、位置與旋轉在平台容許誤差內（第 8 節）；檔案 ≤ 1 MB（超過就減時刻數，不減情境）；時刻與權重在 1e-5 內算相同（float 存 16 s 附近的時刻差到 1e-6；M0 審查第 5 點） |
| M1 | `model-mask-additive` | `model`：逐骨權重的 `ApplyAdditive`、`MaskSpec`＋`BuildMask`；`model.zh-Hant.md` 補一節 | 測試：權重 0／1 各等於 base／單一權重版；混合權重逐節點；遮罩的子樹、排除、軟邊、根、未知節點、壞權重；突變照 D184 |
| M2a | `animation-resolver` | 新 Module `animation`：兩份文件的讀檔與載入器、`Compile`（全部錯誤碼）、`Resolve`、`LayerFades`、`PlaybackPlan`、`CanonicalBytes`；`modules.csv` 登記；新文件 `docs/architecture/target/v2/animation.zh-Hant.md`（兩個 Module 合一份） | 測試只看 Plan，不需要骨架：第 9 節場景 3、4、6、7、8 的選擇端；每個錯誤碼一條；`Resolve` 不配置（以配置計數的測試確認，做不到就寫明改用什麼確認） |
| M2b | `animation-model` | 新 Module `animation_model`：遮罩檔的讀檔與載入器、`Bind`、`Evaluate`、`CheckCoverage`；文件同上 | 自造骨架（8 個節點：root、pelvis、兩腿、spine、頭、兩手）與自造片段：第 9 節場景 1、2、3、4、5、7 的姿勢端；淡入淡出時新舊規則的遮罩**部分重疊**與**不重疊**兩種情形，逐骨頭驗第 2.6 節的四種 W；只動旋轉的片段不改位移（逐屬性）；量一次「每個姿勢的取樣數與時間」寫進 dev_log（研究 R3） |
| M3 | `pvp-profile` | 遊戲：`player` 的 Profile 與遮罩檔（重現現況：`base`、`gait`、`aim`、`lowered`、`action` 五層，見第 7 節）；武器的 `third_person` 表**在載入時轉成記憶體裡的片段**（暫時的轉換，M4 刪）；`ClipPool` 呼叫 `CheckCoverage`、`unanimated_nodes`；遊戲狀態 → `ResolveInput` 的函式（取代 `ResolveActions` 的判斷，`lowered`、`aim`、進度的算法不變）；`PvpWorld`、`ClientWorld` 改呼叫 `Resolve`＋`Evaluate`；淡出狀態存進 `PlayerMotion` 與角色表；digest `/7`；量 Q5 的差 | 基準比較：片段與時刻完全相同；位置、旋轉、命中形狀在 Q5 容許誤差內，實測的最大差寫進 dev_log 與本宣告（改判定，第 8 節）；既有的 Match 判命中情境測試不改判定照過；姿勢的時間 ≤ 現行的 2 倍（同一台機器） |
| M4 | `pvp-hold` | `weapon.json` 的 `third_person` → `hold`＋可省的 `rules` 片段；Profile 加 `equipment` 維度（`unarmed`／`pistol`／`rifle`），手槍、步槍、空手的規則搬進角色的 Profile；刪 M3 的暫時轉換。出貨資料：射釘槍 `pistol`、AK `rifle`（`rifle` 的規則暫指 `Pistol_*` 片段，行為和今天相同，步槍素材到了只改資料）、拳頭 `unarmed`（兩種拳是 `unarmed` 的開槍規則） | 基準比較同 M3（結構完全相同）；第 9 節場景 8 的遊戲端：只用資料加一個新的 `equipment` 值和一把寫 `"hold"` 的武器 fixture，程式不變；`weapon.json` 讀檔測試照第 8 節改 |
| M5 | `pvp-anim-cleanup` | 拿掉 `Clip`、`LowerClip`、`UpperClip`、`kClipNames`、`ResolveActions`、`ParseAnimationSet`、`animations.animset.json`、`presentation.json` 的 `upper_body_root`；文件（`docs/object_fps_pvp/` 的動畫與資產說明、`model.zh-Hant.md` 的現況） | `git grep` 不再有上列名字（文件的歷史紀錄除外）；基準比較與全部測試照過；L1 三平台綠 |

- **基準留著**：M5 之後基準測試保留，當「現有動畫沒有非預期的回歸」的長期判定。之後有意改動作（新素材、P1 開淡入），照「改判定的檢證」重產基準。
- **新功能**（完整的 Rifle_Walk、Rifle_ADS_Walk、外骨骼）：機制在 M2a、M2b 就有，遊戲實景等素材，屆時只加資料（第 9 節）。

### 6.2 PR：一個

一個 PR、一條功能線，base `gyo2`。這個 draft PR 先放本宣告，核准後同一個分支接著做 M0～M5。

- **不拆的理由**：兩個新 Module 在 M3 之前沒有別的使用者，先合 Engine 不會讓誰早一點用到；M0 的基準要在任何改動之前產生，放在同一條線最穩；合併觸發全量 CI，一次就好（`fewer-prs`）。
- **大小的對策**：每批結束有設計審查；純淨 Code Review 分兩次、各給一段 git 範圍（第 6.5 節），不必一次讀完整條線。
- **和別的卡的交會**：I4-move 卡也改 `PvpWorld.cpp`、`ClientWorld.cpp`。每批開始先 merge `gyo2`；衝突只在呼叫點時照合併，語意衝突就停（第 6.4 節第 8 條）。

### 6.3 估時

卡片工作的小時數，含測試、相關突變、設計審查與處置；不含使用者核准的等待、合併前完整突變的機器時間。

| 批 | 估時 | 研究的估計（工作日） |
|---|---|---|
| M0 | 5 小時 | 0.5～1 |
| M1 | 3 小時 | 0.5 |
| M2a | 14 小時（修訂 1 ＋2：規則的遮罩與混合模式、淡出清單） | 1.5～2 |
| M2b | 12 小時（修訂 1 ＋4：逐骨頭逐屬性的累加、屬性位元、遮罩重疊的測試） | 1～1.5 |
| 純淨 Code Review①（Engine：M1～M2b）與處置 | 3 小時 | — |
| M3 | 15 小時（修訂 1 ＋1：逐屬性可能讓沒有關鍵影格的屬性露出下面的層，見第 11 節） | 2 |
| M4 | 7 小時 | 1 |
| M5 | 4 小時 | 0.5～1 |
| 純淨 Code Review②（遊戲：M0、M3～M5）與處置 | 3 小時 | — |
| 合併前：L1 三平台、核准頁 | 2 小時 | — |
| **合計** | **約 68 小時**（修訂 1 前約 61 小時，1.11 倍） | 7.5～9 |

任一批超過估計的 1.5 倍、或單一問題卡超過 2 小時，就停下回報。

### 6.4 停下回報的條件

停下時不 commit 半成品。回報開頭寫：停下的理由、用掉的時間、知道了什麼。

1. 任一批超過估計 1.5 倍，或單一問題卡超過 2 小時。
2. M0：現行程式對基準的比較在某個 L1 平台超出平台容許誤差（基準的做法要重想）。
3. M3：片段或時刻有任何一筆和基準不同（結構不同＝Profile 沒有重現現況，或第 7 節的層結構表達不了）。
4. M3：Q5 的實測差超過上限（位置 0.5 mm、旋轉 0.1°，第 8 節）。
5. M3：`unanimated_nodes` 需要列進命中形狀、遮罩根、掛點用到的節點。
6. 既有測試的期望值非改不可，而且不在第 8 節的清單裡。
7. 要改的公開介面或 Data Contract 和第 2、3 節的形狀不同到「欄位的意思變了」（只是名字或位置不同時照改，寫進 dev_log）。
8. merge `gyo2` 後，`AnimationInputOf`、`PlayerMotion`、判命中的呼叫點的意思變了（只是名字或位置變時照改）。
9. 要改本線範圍外的 Engine Module（`asset`、`json`、`render` 等）才做得下去。
10. M3 姿勢的時間超過現行的 2 倍。
11. 合併前的完整突變估時超過 8 小時（第 6.6 節）。
12. 要跑重的本機量測、看畫面、用 Linux 主機（docker context `gyo-linux`）：先問。

### 6.5 模型與檔位

這條線是**上段**：新的公開介面與資料格式（第 0 節），M3、M4 又碰 Match 的命中形狀。

```text
v8-arch-gyo2-animation-profile（一個 PR，開向 gyo2）
├─ M0  anim-baseline        ｜Opus/high｜上段｜現行姿勢與命中形狀的基準
├─ M1  model-mask-additive  ｜Opus/high｜上段｜model 的兩個函式
├─ M2a animation-resolver   ｜Opus/high｜上段｜Module animation：格式、Compile、Resolve
├─ M2b animation-model      ｜Opus/high｜上段｜Module animation_model：遮罩、Bind、Evaluate
├─ 純淨 Code Review①        ｜Fable/high｜Engine 的 git 範圍（M1～M2b）
├─ M3  pvp-profile          ｜Opus/high｜上段｜遊戲換到 Resolve＋Evaluate；Q5 量差
├─ M4  pvp-hold             ｜Opus/high｜上段｜weapon.json 改版、具名持握
├─ M5  pvp-anim-cleanup     ｜Opus/high｜下段｜刪舊碼、文件
└─ 純淨 Code Review②        ｜Fable/high｜遊戲的 git 範圍（M0、M3～M5）
```

| 批 | 上段／下段（根據） | 實作者 | 審查者（設計審查） | 檢證者（改判定） |
|---|---|---|---|---|
| M0 | 上段：命中形狀的基準 | Opus／high（本卡） | Opus／high | Opus／high |
| M1、M2a、M2b | 上段：公開介面、資料格式 | Opus／high（本卡） | Opus／high | — （不改既有判定） |
| M3、M4 | 上段：命中形狀、資料格式 | Opus／high（本卡） | Opus／high | Opus／high（不是實作者；只拿第 8 節、基準比較的輸出與 dev_log） |
| M5 | 下段：刪除與文件；但刪掉的測試屬改判定 | Opus／high（本卡） | Opus／high | Opus／high |
| 純淨 Code Review ①② | navigator 的規則 | — | `pure-code-reviewer`（Fable／high），prompt 只寫 git 範圍 | — |

- 設計審查的子 agent：`general-purpose`，Opus／high，唯讀；給本宣告、該批的 git 範圍、Bevy 對照（第 1 節）。報告放主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/<批>/`。
- 純淨 Code Review 用 Fable，照 navigator 不另徵同意；其餘都不超過主會話（Opus）。
- 決定性、時間點容易錯的部分（平手檢查、壓制順序、淡出的方向）照 `xhigh-only-for-investigation` 仍用 high，改用測試與突變守住。
- 建置、測試、突變在本機 Mac（CPU）。I4-move 卡的長時間突變在背景跑，本線的測試照常跑、不另開重的量測。

### 6.6 突變（D184）

- 每批只跑相關的：新增的、`find` 落在改動範圍的、殺它的測試被改到的既有突變。
- 新增的重點（每批宣告在 dev_log，數量估約 70～90 個）：平手檢查漏掉值集合的交集、具體度不算或算反、priority 排序反向、壓制不等全部層選完就套、被壓掉的層的 `suppresses` 仍生效、淡出方向相反、淡出不夾在 0～1、`phase` 不取小數、`progress` 不夾、`still` 被當秒、`variants` 不取模、1D 混合取錯相鄰兩點、遮罩的 `exclude` 不生效、軟邊權重被子樹覆蓋、Additive 層用了 Override 的混合、Override 層權重 1 時不覆蓋、規則的遮罩被層的遮罩取代、規則的混合模式被層的取代、累加不除以 W（不正規化）、疊到堆疊時不取 `min(W, 1)`、`W == 0` 時仍覆寫、忽略「動到」的屬性位元、淡出清單的順序反了、貪婪分配不乘剩下的權重、容量滿時丟最新而非最舊、`CheckCoverage` 不看 `unanimated_nodes`、`Bind` 不查 `nodeCount`、`CanonicalBytes` 受片段順序影響、digest 不收 Profile／遮罩。
- **合併前的完整重跑**：`games/object_fps_pvp/docs/mutations.json` 現有 942 個，I4-move 卡的完整重跑約 20 小時，本線再加約 30 個 → **超過 8 小時，屆時先停下問**（停止條件第 11 條）。Engine 這邊（`model` 75 個＋新的兩個 Module）先估時，8 小時內就背景跑。

## 7. M3 的 Profile 怎麼重現現況

`ComposeBody`（`CharacterRig.cpp:376-459`）的結構，用五層表達。這是 M3 要逐筆和基準比的對象。

| 現行 | Profile |
|---|---|
| 下半身：`Blend(idle, Blend(walk, jog, jogWeight), moveWeight)`（`:398-414`） | `base` 層 `FullBody` override：`idle`（`seconds`、`life`、loop）；`gait` 層 `FullBody` override、權重 `move`：`blend1d(run)` 走↔跑（`phase`、`gait`） |
| 蹲：`Blend(crouch_idle, crouch_move, moveWeight)` | `base` 的 `{stance: crouch}` 規則播 `crouch_idle`；`gait` 的 `{stance: crouch}` 規則播 `crouch_move` |
| 跳三相位（`:400-402`） | `base` 的 `{jump: start|airborne|land}` 規則，priority 10，`suppresses: ["gait"]`；時鐘 `jump_start`、`jump_air`、`jump_land` 各一（M3 審查 must-1：一個時鐘在不同相位意思不同，淡出中的規則會取錯幀） |
| 死亡占整身（`:392-396`） | `base` 的 `{life: dead}` 規則，priority 100，`suppresses: "*"` |
| 上半身：瞄準中立往上／下混（`:420-424`） | `aim` 層 `UpperBody` override、權重 1：`blend1d(aim)` 三點 `aim_up`(-1)、`aim_neutral`(0)、`aim_down`(1)，`still 0` |
| 往垂手混（`:425-428`） | `lowered` 層 `UpperBody` override、權重 `lowered`：`still 0` 的 `lowered` |
| 動作相對第一幀的增量（`:429-458`） | `action` 層 `UpperBody` additive，`reference: {same_clip_at: 0}`：預設規則 `idle`（`seconds`、`life`、loop）；`{firing: yes}` 10、`{reloading: yes}` 20、`{hit: body}` 30、`{hit: head}` 30（`hit` 一個維度，值互斥，不會平手） |
| `upperMask`＝`upper_body_root` 以下（`:318-323`） | 遮罩檔 `UpperBody: {include: ["spine_01"]}` |
| 武器的組只換手的 role，缺的退回角色組（`RoleClip`，`:368-374`） | M3：轉換出的片段規則帶 `weapon: <id>`，比角色的規則具體；M4：改成 `equipment` 的規則＋可省的片段〔M4 實作：維度 `equipment`（開放，`none`／`unarmed`／`pistol`／`rifle`）；手上沒有武器（空格、非武器的物品）是 `none`，不併進 `unarmed`，所以下一條的 8 筆不變。`pistol`、`rifle` 各寫 `base`、`aim`、`action` 的 idle、開槍、換彈，條件只寫 `equipment`（和 M3 的 `weapon: <id>` 同具體度）；`unarmed` 只寫開槍（兩種拳，variant `shot`）。武器自己的 `rules` 片段的 scope 是 `{equipment: <hold>, weapon: <路徑>}`：比持握的規則多一個維度，且只屬於這把；`weapon` 維度因此保留〕 |

- **結構相同的前提**：現行在「換彈＋開槍同時、組沒有換彈片段」時播 idle 的增量；Profile 會改播開槍。出貨資料裡有開槍片段的組都有換彈片段，或不會換彈（拳頭）。M0 第一版的矩陣其實收了「拳頭×換彈」（`reload_over_shot/fists` 兩筆就是這種情形，M0 審查第 2 點）；拳頭沒有彈匣、不會換彈（`PvpWorld.cpp` `UseWeapons`），換武器會停掉被收起那把的換彈（`Wielding.hpp` `BeginChange`／`StopReload`），比賽裡到不了，所以矩陣改成只收到得了的組合（拳頭不配含換彈的 4 個情境，164 筆）。M3 若在基準裡看到它就是第 6.4 節第 3 條。
- **角色組在開槍、換彈時播 idle 的增量**（角色組沒有這兩個 role）：Profile 的開槍、換彈規則只寫在有片段的組（M3 是轉換出的 `weapon: <id>` 規則），角色組沒有規則命中，落到 `action` 層的預設 `idle`，和現行相同。M4 若把「手上沒有物品」和拳頭都歸成同一個 `equipment` 值，要另外確認這 8 筆（M0 審查第 2 點）。
- **武器組的 idle 同時是下半身的 idle**（`CharacterRig.cpp:407`：`clipFor(Clip::Idle)` 取的是手上那一組的）：`base` 層的 idle 規則也要帶 `weapon: <id>`，不只 `action` 層（M0 審查）。
- 權重 0 的層跳過、權重 1 且遮罩 1 的 override 直接複製：讓結構相同時姿勢盡量逐位元接近，Q5 的差才量得乾淨。
- **時鐘在動作或相位結束後不歸 0**（M3 審查 must-1，照 Bevy 淡出中的片段保留自己的時間，`bevy_animation/src/lib.rs:576-600`）：動作的進度在同一條命內夾在 1，跳的三個相位、死亡各自保持；遊戲輸入裡沒有的（換彈結束後的起訖、離地與落地、死亡的時刻）由 `Locomotion` 記住。被選中的規則的值和現行相同，M5 只改資料就能開淡入。

## 8. 改判定的檢證（AGENTS §2.5）

| 項目 | 批 | 改了什麼 | 守的性質與誰接著守 |
|---|---|---|---|
| 基準的容許誤差（Q5） | M0 → M3 | M0：位置 0.05 mm、旋轉 0.01°（只吸收平台差）；M3：放寬到「實測最大差 ×2」，上限位置 0.5 mm、旋轉 0.1°；選中的片段與時刻始終完全相同 | 守的：遷移不改動作。緩的面：姿勢多了 additive 數學的差（`ApplyAdditive` 把縮放的差也加上，`Animation.cpp:128-145`；現行縮放取 base，`CharacterRig.cpp:457`）。緊的面：選擇的結構逐筆相同；新增第 9 節的測試。實測值寫進本節與 dev_log |
| 〃（M3 實測） | M3 | **沒有放寬**：新路徑對基準的最大差是位置 2.77e-6 m、旋轉 2.32e-6 rad、命中形狀 2.25e-7 m（舊路徑對基準 2.68e-6 m、1.92e-6 rad），都在 M0 的平台容許誤差內，比較照用 M0 的值；記憶體裡新舊直接比：位移 2.4e-8 m、旋轉 2.7e-7 rad、縮放 5.5e-7（`kScaleTolerance` 1e-5）。片段與時刻：164 筆逐筆相同 | 判定比預定的緊；證據在 dev_log `2026_12_09_gyo2_animation_pvp_profile` |
| 場景 4 的上限量在 local 姿勢 | M3 | 第 9 節場景 4 的「每步每節點的位移與角度」從 model space 改成 local 姿勢的三個通道（淡入混合的通道：位移、縮放 lerp，旋轉 slerp），上限是「片段本身的速度＋每步移走的權重（步長／淡入時間）×兩側的距離」，乘 (1 + 1e-4) 再加 1e-6 給 float 混合的捨入（一側靜止時步長正好等於上限） | 守的：切換不跳。緩的面：model space 的路徑不再直接比。原因：兩側在 model space 的距離不是節點路徑的上限（鏈上的 slerp 讓節點離開弦：蹲下時腳兩端都在地上，中途離地；實測 model space 的比值到 3.7），而 model space 由 `ModelSpace` 從 local 姿勢算出，local 每步有界就推得出 model space 每步有界（檢證者確認）。緊的面：上限是推得出來的式子，不用 M2b 的 1.5 倍與 1.6 倍餘量；兩側各自在窗內不切換（每步斷言），「action 出現」與「消失」分開掃；負控制的比值 30～36 |
| `world/InventoryTests.cpp` 的 `WithWeapon`（Riveter、Knife） | M3 | fixture 加武器後，用新的武器表重新載入角色（同 `LoadGameContent`），digest 跟著重算 | 守的性質不變（第二把武器照自己的表開槍、換彈、射程、傷害）。原因：M3 起 `AnimatePlayers` 每步 `Resolve` 每個玩家，持有的組要在角色裡（`SetShotSeconds` 的 assert）；正式內容本來就一起載入，只有這個 fixture 會造出角色不認得的武器 |
| `AnimationTests.cpp` 的 `[pvp-lowered-dead]` | M3 | 死亡時的 `lowered` 值從 0 改成照算（0.25） | 守的：死了不垂手。改由 Profile 守：`base.death` 壓制 `"*"`（`[pvp-profile-death]`，突變 `pvp-profile-death-not-total`）；值本身不再隱含「死了就沒有」 |
| Q5 讓命中形狀改變 | M3 | 命中形狀的端點跟著姿勢在上限內移動 | 既有的 Match 判命中情境測試**不改判定**照過；要改就是第 6.4 節第 6 條 |
| `tests/object_fps_pvp/AnimationTests.cpp` 的 `ResolveActions` 檢查（`:67-168`，`LowerClip`／`UpperClip`） | M3 改、M5 刪舊 | 改成檢查新函式交出的維度值與參數，以及 Plan 選中的規則 id | 每條逐一對應：跳的相位、死亡、受擊＞換彈＞開槍（改由 Profile 的 priority＋Plan 的規則 id 守）、`[pvp-lowered-*]` 的算法（照舊檢查參數值）、俯仰換算、`[pvp-set-shot-seconds]` |
| `AnimationTests.cpp:173-191` 的 `ParseAnimationSet` | M5 | 刪除 | 檔案格式不存在了；Profile 的讀檔由 `animation` 的契約測試守 |
| `tests/object_fps_pvp/world/HoldingTests.cpp:41`、`world/WorldTests.cpp:568`、`:592`、`client/ClientTests.cpp:4917`（用 `ComposeBody`、`RoleClip`、`Clip::`） | M3 | 改成走 `Resolve`＋`Evaluate`；`:568` 的「16 個片段」改成數片段池〔M3 檢證者：HEAD 已沒有「16 個片段」的判定，這一項不適用〕 | 守的性質（持握換組、角色讀得進來、形狀數、頭的高度、蹲下頭變低）不變 |
| `world/ContentTests.cpp:16-62`（`[tp-digest-sets]` 等） | M3 | 改的對象從 `rig.sets` 換成 Profile、遮罩權重、片段序號 | 「內容變、digest 就變」仍守，範圍多了 Profile 與遮罩 |
| `InventoryRulesTests.cpp:87-246`、`:540`（`third_person` 的讀檔） | M4 | 改成 `hold`、`rules`、`shot_seconds` 的讀檔與拒絕 | 「武器檔壞了讀不起來」照守；「拳頭有兩種拳」改由 Profile 的 `unarmed` 開槍規則與基準守 |
| `world/AnimationBaselineTests.cpp` 的「舊路徑對基準」、記憶體裡新舊直接比、量姿勢的時間 | M4（原定 M5） | 刪除；寫基準的測試案改用 Profile 的生產端 | 舊路徑（`ComposeBody`、`RoleClip`、組）讀的是武器的 `third_person.clips`，M4 拿掉後沒有資料可讀，所以舊路徑在 M4 刪。「現有動畫沒有非預期的回歸」由「新路徑對基準」照守；新舊直接比與時間是 M3 的量測，數值留在第 8 節上面兩列與 M3 dev_log |
| `world/HoldingTests.cpp` 的組（`[tp-sets-count]`、`[tp-weapon-set]`、`[tp-fists-set]`、`[tp-table-*]`、`[tp-animset-own-shot]`、`[pvp-profile-aim-fallback]`） | M4 | 改成持握（`[pvp-equipment-*]`、第 9 節場景 8 的遊戲端） | 守的：每把怎麼拿（`hold` 對到 `equipment` 的值）、一個片段池、開槍的跨度、沒有開槍片段時播 idle 的動作量、拳頭的兩種拳（`[pvp-profile-variant]`）。「武器表不能給角色的 role」隨表消失：持握的規則都在角色的 Profile，武器自己的規則經 scope 只加在自己身上（`[pvp-equipment-own-rules]`） |
| `world/HoldingTests.cpp` 的動畫集合（`[tp-animset-*]`）、`AnimationBaselineTests.cpp` 的矩陣涵蓋（`ResolveActions`） | M5 | 刪動畫集合的判定，加 `presentation.json` 步態片段的判定；矩陣涵蓋改成 Profile 的每條規則都被選中 | 角色缺片段由 Profile 的 `MissingDefault` 與片段池的檢查守；涵蓋從五＋五個選擇變成全部規則（M5 dev_log） |
| `client/ClientTests.cpp` 的 `[tp-client-set]`「不是自己的組」的反事實（複製 Match 的淡出狀態、換持有） | M5（開淡入） | 改成從新的淡出狀態擺「一直都沒拿武器」的姿勢（`ShapesHeldAlong`）。守的性質不變（Client 用對手的組）；複製的狀態在開淡入後只會在同一刻開始淡入、權重 0，反事實失去意義；淡入 0 時兩種寫法逐位元相同，不是放寬（M5 開淡入的 dev_log） |
| `AnimationTests.cpp` 的 `[pvp-profile-clocks-held]` 中「死亡的時鐘活著時接著走」；跳躍情境的夾具（`jumpSince`）；`[pvp-profile-slots]` 的訊息 | review-2 | 活著時死亡時鐘為 0；夾具改設 `leftGround`／`landed`；訊息指名多出的名字 | 新生命清淡出狀態後，活著時沒有死亡片段，那個值觀察不到（審查 S3）；跳躍時鐘值相同、基準照過；訊息變緊（review-2 dev_log） |
| `world/SwitchTests.cpp` 的 `[tp-judge-set]`（期望的形狀） | 完整突變後 | 期望的形狀改成 `ShapesHeldAlong` 並用 holding 的契約字面值（不用被測的 `HoldingOf`），且多跑一輪淡入為 0 的同一套內容；斷言不變 | 守的：Match 用目標手上那一組的姿勢判命中。原因：判命中在淡出狀態的複本上 `Resolve`，錯的 holding 只會從權重 0 開始淡入，出貨的淡入下看不出來；舊的期望值用被測的函式算，off-by-one 時跟著一起錯。突變 `pvp-tp-judge-own-set`、`pvp-tp-holding-off-by-one` 由 survived 變成 killed（dev_log `2026_12_09_gyo2_animation_judge_set_mutants`） |
| `tests/common/animation_model/EvaluateTests.cpp` 的場景 4（M2b：model space＋經驗餘量） | M5 | 照上面 M3 那一列改到 local 姿勢與推導的上限，每種切換各掃一次，遮罩部分重疊與不重疊各一輪 | 緩的面：淡入中再切換不在姿勢掃描裡，權重端由 `animation` 的 `ResolveTests` 場景 4 守（M5 dev_log） |

- 每項的守的性質、緩的面、緊的面、其他判定是否繼續守、證據位置，寫進該批的 dev_log；檢證者 Opus／high 照實際資料確認。
- P1 選 A 時（第 10 節），開淡入是**有意的行為改變**。基準每筆是單一時刻、沒有前一刻的淡出狀態，開淡入**不改基準**（M0 審查第 1 點附帶）；過渡的行為由第 9 節的測試守，命中形狀只在過渡的時間窗內改變，A/B 量出來寫進 dev_log。
- **M3 的基準比較**：基準的選擇那一半由 `TodaySamples`（測試裡、照 `ComposeBody` 寫的生產端）產生；M3 加一個由 Plan 產生同形樣本的生產端，M3 期間兩個都對同一個檔比，M4 刪掉 `TodaySamples`（原定 M5，理由見上表 M4 列）。縮放沒有存進檔案（1 MB 上限）；Q5 緩的那一面（additive 加上縮放的差）在 M3 期間新舊兩條路都在時，於記憶體裡直接比（M0 審查第 7 點）。M4 起舊路徑沒有了，改成檢查每個節點的局部縮放和 rest 的差在 1e-5 內（出貨的片段不縮放；M4 量到最差 1.46e-6）。

## 9. 驗收：需求第 8 節的 9 個場景

不以編譯成功當驗收；每項都算實際的 Plan 或姿勢。Engine 的測試用自造的骨架與片段（UAL1／UAL2 沒有步槍片段，`third-person-holding-states.zh-Hant.md` 第 7 節）；遊戲的測試用現有素材。

| # | 場景 | 測試 | 批 | 要等素材 |
|---|---|---|---|---|
| 1 | 完整的 Rifle_Walk 直接播 | 單層、單規則：`Evaluate` 的姿勢＝`SampleClip(clip, t)`，多個時刻逐位元相同（同一個 build） | M2b | 遊戲實景：等使用者給步槍走路 |
| 2 | Rifle_Walk＋Rifle_Reload 用遮罩組合 | `action` 層 `UpperBody` override：遮罩內＝換彈的取樣、遮罩外＝走路的取樣（逐位元）、軟邊節點＝以權重混 | M2b | 遊戲實景：等步槍走路與換彈 |
| 3 | Rifle_ADS_Walk 用配置替換 | 同一個 binary 載入兩份 JSON（有／沒有 ADS 走路規則）：有時 base＝ADS_Walk、`aim` 層被壓掉；同時換彈時 `action` 層的換彈**仍在** | M2a（Plan）、M2b（姿勢） | 遊戲實景：等步槍舉鏡走路 |
| 4 | 切換不產生非預期的跳變 | 1/240 s 步長掃過 base 換規則、`action` 出現與消失、`equipment` 切換：每步每節點的 local 姿勢的位移與角度變化 ≤ 片段本身的速度加淡入推出的上限（M3 起量在 local 姿勢，第 8 節）；**負控制**：`fade_seconds = 0` 時同一掃描要超過上限 | M2a（權重、連續切換與容量）、M2b（自造骨架；新舊規則的遮罩部分重疊與不重疊兩種）、M3（現有素材，用測試用的 Profile 變體開淡入） | 實景的目視：使用者在場看畫面 |
| 5 | 同一片段被多個 Profile 引用、播放狀態獨立 | 兩份 Profile 引用同一支片段：池只 retarget 一次；兩個實體各自的 `LayerFades` 與時鐘，結果各等於單獨評估；評估前後片段資料的 hash 不變 | M2b、M3 | — |
| 6 | 優先級、互斥、覆蓋的確定性 | 第 4.1 節第 5 點的打亂；平手 → `AmbiguousRules`、互斥條件不報；壓制循環 → `SuppressionCycle`；priority 高者贏、具體者贏 | M2a | — |
| 7 | 無效引用與不相容骨架 | 每個錯誤碼一條；片段庫有未宣告的未綁節點 → `IncompatibleSkeleton`；`nodeCount` 不合 → `IncompatibleSkeleton`（不走到 assert） | M2a、M2b、M3 | — |
| 8 | 新增武器姿態不改 Engine 核心 | Engine：只用資料加一個新的 `equipment` 值與規則，跑場景 3 的檢查；遊戲：加一把寫 `"hold"` 的武器 fixture，程式不變 | M2a、M4 | — |
| 9 | 現有動畫沒有非預期的回歸 | M0 的基準：片段與時刻完全相同、姿勢與命中形狀在容許誤差內；既有測試照第 8 節；L1 三平台 | M3～M5 | — |

**等素材的項目**（使用者給素材後只加資料，不改程式）：場景 1～3 的遊戲實景、外骨骼的進入（研究 0.1 的例子）、步槍的 `rifle` 規則換成真的步槍片段。**等使用者在場**：場景 4 的實景目視、P1 開淡入後的畫面。8 方向移動（2D 混合）不在本線（研究 R2）。

## 10. 決策點

只列和研究、使用者決定不同，或需要使用者判斷的地方。

| # | 問題 | 選項 | 建議與理由 |
|---|---|---|---|
| **P1（已定 A）** | M3 出貨的 Profile 要不要有淡入淡出？今天動作之間（開槍→換彈）、蹲↔站、組之間都是瞬間切換（研究 C7）；`fade_seconds` 一開，過渡期間的姿勢與命中形狀就和今天不同（D6：Match 用 crossfade 中的姿勢） | **A** M3 出貨全部 `0`，證明遷移不改行為；M5 用一個獨立的 commit 開淡入（動作層 0.08 s、蹲站 0.15 s 這一類值），基準照第 8 節重產、A/B 只看過渡時間窗，之後請使用者在場看畫面再調。**B** 本線都維持 `0`，開淡入另開一批。**C** M3 就開 | **A**。「遷移不改行為」和「加淡入」分開證明，各自的差看得清楚；淡入是需求第 8 節場景 4 要的，放在本線收尾、不另開 PR（`fewer-prs`）。B 讓需求的一項延後；C 會讓 M3 的基準比較在過渡窗內失去結構相同的保證，Q5 的差和淡入的差混在一起量不出來 |

**卡片自判**（照命名規範、源碼與別家可答；核准時一起看）：

1. Module 名字 `animation`＋`animation_model`（第 2.1 節）。和 Q1 原文的寫法對應不同，拆法不變。
2. ~~規則不能覆寫 `mask`、`blend`（Unity 的 layer 做法）~~：**使用者推翻**（修訂 1，第 1.1 節），改照 Bevy，規則可以帶自己的遮罩與混合模式。
3. 規則片段是獨立的 JSON 文件 `gyo.animation_rules`，不嵌在 `weapon.json` 裡：Engine 的 Data Contract 都是整份文件（同 `gyo.timeline`），遊戲的檔案格式不夾 Engine 的 schema。
4. 片段池用 span＋一個函式，不定義 `ClipSource` 介面類別（第 2.5 節）。
5. `CheckCoverage` 放 Engine（`animation_model`），`unanimated_nodes` 是角色資料：檢測是機制，清單是作者的。
6. M3 先在載入時把現有 `third_person` 表轉成片段，`weapon.json` 的格式只在 M4 改一次（Q4 的理由）。
7. AK 在 M4 寫 `hold: rifle`，`rifle` 的規則暫指 `Pistol_*`（行為不變，步槍素材到了只改資料）。
8. 基準存成檔案、M5 之後保留（第 6.1 節）。
9. 研究 14 節留下的三題：正式名字（上面第 1 點）、`Wrap` 用 `Math::TimeWrap`（第 2.3 節）、遮罩檔名 `bone_masks.json`、asset 型別 `bone_masks`（第 3 節）。
10. 純淨 Code Review 分兩次（Engine、遊戲）。

**純淨 Code Review① 轉交的三題**（使用者核定：**維持**，2026-12-09，原話「#462 三題維持」，HANDOFF `-1209-462-s6-s7-s13-keep`；程式不改，審查的論點與替代在 dev_log `2026_12_09_gyo2_animation_pure_review_1`）：

1. S6：具體度照字面上寫了幾個維度算（第 3.2 節 `rules[].when`、第 4.1 節第 2 點）。
2. S7：壓制循環照層對層判，條件互斥的兩條規則互壓也拒絕（第 4.1 節第 4 點）。
3. S13：遮罩的套用順序固定為 include → exclude → weights（第 3.3 節）。

## 11. 未確認

- 基準的檔案大小（節點數 × 情境數）：估 0.3～0.8 MB，M0 實際產生後確認；超過 1 MB 減時刻數。
- 平台容許誤差 0.05 mm／0.01° 夠不夠吸收三平台的差：M0 跑過 L1 才知道（第 6.4 節第 2 條）。
- Q5 的實際差：推算很小（現行與 `ApplyAdditive` 的位移與旋轉數學相同，差在縮放與正規化的順序），M3 量。〔M3 實測：在 M0 的平台容許誤差內，沒有放寬，第 8 節。〕
- UAL1、`boxing_guard` 對 `Player_V20` 的 unmatched 清單（研究 R7）：沒有實際跑過，M3 第一步列。
- 姿勢的時間：現行一次約 12 次取樣（研究 R3 引用盤點的 0.44 ms），新的五層約 9～11 次取樣再加 additive 的參考；M2b、M3 量。〔M3 實測（Intel Mac）：每個姿勢 `ComposeBody` 36.5～38.1 µs、Profile 34.4～35.2 µs，比值 0.92～0.97。〕
- weapon.json 的版本：第 3.4 節沒有寫升版；M4 照其他改格式的檔（`character.json` 5 → 6、`presentation.json` 1 → 2）升 1 → 2，舊格式讀到時回 `unsupported version`。
- 重生時要不要重設淡出狀態（M3 審查 should-4）：照 Bevy，重生的姿勢會從死亡姿勢淡入，淡入期間的命中形狀也跟著；M5 開淡入時決定。Client 的淡出狀態接線測試也在 M5 開淡入前補。〔M5 決定：**重設**。Bevy、Unreal、Unity 都讓新的一條命從新的狀態開始（狀態跟著實體走，重生是新實體或 `Rebind`）；GYO 的 Match 沿用同一個實體，所以由遊戲的 `sim::Advance` 判「新的生命」、`ResolveBody` 重做 `MakeFades`，Engine 不動。Client 的接線測試已補（`[pvp-client-fades-kept]`；Match 的由 M3 的 `[pvp-profile-match-fades]` 守）。出處與 A/B 在 dev_log `2026_12_09_gyo2_animation_pvp_fades`。〕
- `Resolve` 不配置能不能用測試直接確認（GYO 有沒有配置計數的測試工具）：M2a 查，沒有就寫明改用什麼確認。
- 逐屬性（修訂 1）對現有素材的影響：retarget 後的片段，若某個骨頭只有旋轉的關鍵影格，那個骨頭的位移會露出下面的層，而不是今天的靜止值。推測差很小（不平移的骨頭，各片段的位移都接近靜止值），M3 的基準比較會量出來；超過 Q5 的上限就是第 6.4 節第 4 條。〔M3 實測：沒有超過，見上一條。〕
- Unity layer 的做法依官方文件，本機無原始碼（修訂 1 後不再採用）。

## 12. 動工前核准的清單

**已核准**：使用者 2026-12-08 在 side chat 逐題核准（主會話轉來，HANDOFF `v8-arch-gyo2-approve-462`）。1 Module 名字「選 A，下一個」；2 P1「選 A，下一個」；3 遮罩的歸屬「選 A ，現在這個時代，實作是最便宜的，下一個」（推翻原宣告的 Unity 式，本修訂 1）；4 其他照宣告「可以，轉給主會話」，並要求淡入淡出的測試涵蓋遮罩部分重疊與不重疊兩種（第 6.1 節 M2b、第 9 節場景 4）。重估約 68 小時，未超過原估 61 小時的 1.5 倍，照主會話的指示推送修訂後從 M0 開工。

核准時看的項目：

1. 第 2.1 節：兩個 Module 的名字（`animation`、`animation_model`）與依賴。
2. 第 2.2～2.5 節：Engine、遊戲、資料的界線；公開介面的形狀；錯誤碼。
3. 第 3 節：三份 JSON Data Contract（欄位、驗證、錯誤）；遊戲資料的改版（`character.json` v6、`weapon.json` 的 `third_person`、`presentation.json` v2、刪 `animations.animset.json`）。
4. 第 4 節：確定性（排序、平手、壓制、兩端各跑什麼、digest `/7`）。
5. 第 5 節：骨架不相容的檢測與 `unanimated_nodes`。
6. 第 6 節：七批的範圍與完成條件、一個 PR、估時約 68 小時、停止條件、模型與檔位、突變。
7. 第 8 節：改判定的檢證（基準容許誤差、Q5 的命中形狀、會改或刪的既有測試）。
8. 第 9 節：9 個場景的驗收，與要等素材、要等使用者在場的項目。
9. 第 10 節：**P1**（淡入淡出）；卡片自判 10 點。
