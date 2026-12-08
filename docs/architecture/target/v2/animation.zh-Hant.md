# 動畫的選擇與組合（`engine/modules/animation`、`engine/modules/animation_model`）

更新：2026-12-09（`v8-arch-gyo2-animation-profile` M2a `animation-resolver`：`animation` 的 Profile、規則片段、`Compile`、`Resolve`；`animation_model` 在 M2b 補上）。草稿，最終文字在合併前核准定稿。

由來：[事前宣告](animation-profile-declaration.zh-Hant.md)（修訂 1，使用者 2026-12-08 動工前核准，HANDOFF `v8-arch-gyo2-approve-462`）。實作和宣告不同之處列在第 5 節，每一條附理由。

## 一個例子

對手拿著射釘槍蹲著走，開了一槍，接著被打中頭。遊戲每一步只交出狀態：維度值（`stance: crouch`、`firing: yes`、`hit: head`）、參數（`move`、`run`）、時鐘（`gait`、`fire`）與變體（第幾發）。`Resolve` 依角色的 Profile 選出每一層要播的規則：`gait` 層播蹲走，`action` 層在「受擊 priority 30 ＞ 開槍 10」裡選受擊；開槍那條在受擊的淡入時間裡淡出。結果是 `PlaybackPlan`：每層的條目、各自的權重、取樣的片段與時刻。骨骼怎麼混（`animation_model::Evaluate`）是下一步，`animation` 不認得骨架。

要加「舉鏡蹲走」只要在 Profile 加一條規則（測試「a profile with an ADS walk rule…（scenario 3）」）；要加一種裝備，只要在規則片段寫新的值（「a new equipment value and its rules come from data alone（scenario 8）」）。C++ 不動。

## 1. 位置與依賴

```text
GYO::Base、GYO::Math ◄── GYO::Animation ──► GYO::Asset（loader 介面）、GYO::Json（私有）
```

- `animation`：`library_only`、`default=no`；依賴 `asset`，私有 `json`。公開連結 `GYO::Base`、`GYO::Math`（`Math::TimeWrap`）。連結由 `gyo_expect_links(gyo_animation GYO::Base GYO::Math GYO::Asset GYO::Json)` 查（`tests/common/animation/CMakeLists.txt`）。
- 不依賴 `model`、World、render。只要選擇的作者（2D）只連它，自己解釋 Plan。
- 不用 Resolver 的作者：`PlaybackPlan` 是公開的資料，可以自己填（AGENTS §1-10）。

## 2. 它是什麼

### 2.1 文件、編譯、序號

- `ParseProfile`／`ParseRules` 讀 JSON 成 `ProfileDocument`／`RulesDocument`（名字仍是字串；純資料，作者也能在程式裡組）。`ProfileLoader`、`RulesLoader` 是 asset 型別 `animation_profile`、`animation_rules` 的 loader（格式 `json`）。
- `Compile(profile, fragments)` 把名字換成序號、查第 4 節的每一條規則，回不可變的 `CompiledProfile`，所有實體共用。`Fragment` 是一份規則片段＋呼叫端加的 scope（每條規則多一組條件，例 `weapon: nailer_v2`）＋id 前綴。scope 對規則自己的條件取交集；scope 的維度是 `open` 時可以帶新值（排序後接在後面），封閉維度要已有（`ClosedDimension`）。片段加進 open 維度的值，別的片段與 Profile 的規則也能引用；這樣寫的規則要那個片段在場才編得過（拿掉一把武器就拿掉它的值），作者自己留意。
- 序號（`DimensionId`、`ValueId`、`ParamId`、`ClockId`、`VariantId`）是 `uint32_t` 的 enum class。`Find*` 在載入時查一次（找不到回 `nullopt`），每步只用序號。
- `CompiledProfile` 裡指向規則、遮罩、參數、時鐘的 `uint32_t` 索引用 `kNone` 表示「沒有」（層沒有遮罩＝全身、層的權重不是參數、層這一步沒有規則）。
- `CanonicalBytes` 是 content digest 要雜湊的位元組（`gyo.animation_profile.compiled/1`，小端序）：編譯後的正規順序，和檔案裡規則的順序、片段的順序無關。

### 2.2 正規順序

每層的規則依（priority 降、具體度降、id 升）排；`rules` 陣列本身照「層 → 順位」重排，所以規則序號也不受檔案順序影響。片段池（`clips`，`{library, clip}`）與遮罩名（`masks`）去重後排序。具體度＝寫了幾個維度。

### 2.3 `Resolve`

`Resolve(profile, input, fades, out)` 每步替一個實體跑一次。除了 `fades` 與 `out` 是純的；不配置：`MakeFades`、`MakePlan` 先依容量把每層的格子配好（淡出清單 `capacity` 格、條目 `capacity + 1` 格），`Resolve` 只寫格子與使用數（`count`），讀的時候用 `LayerFade::Fading()`、`PlanLayer::Entries()`。複製 `LayerFades`／`PlaybackPlan` 會連格子一起複製，所以在複本上跑 `Resolve` 也不配置（Match 判命中時用淡出狀態的複本，宣告第 4.2 節）。一份 Plan 可以給容量不超過它的任何實體用。

1. **選**：每層取第一條條件全部成立的規則（每個維度：沒寫，或輸入的值在規則的值集合裡）。
2. **壓制**：所有層選完後，照編譯時的拓撲順序（`suppressionOrder`）套。被壓掉的層等於沒有規則，它的規則的 `suppresses` 不生效。
3. **淡入淡出**（第 2.4 節）。
4. **寫條目**：每條帶規則序號、權重、有效的混合模式與遮罩序號（規則沒寫就是層的；層也沒寫＝`kNone`＝全身）、取樣、1D 混合的比例與 additive 的參考取樣。層帶自己的權重（數字或參數；參數照原樣交出，夾到 0～1 是套用端的事，`animation_model::Evaluate` 在 M2b 定）、這一步選中的規則與是否被壓掉（給作者自己的套用端與除錯看）。
   - 時間：`seconds` 給時鐘值（秒）與 wrap；`phase` 取時鐘值的小數、Loop；`progress` 夾在 0～1、Clamp；`still` 是固定的 `at`。取樣只說「秒＋wrap」或「0～1」，選擇端不知道片段多長。
   - 1D 混合：參數落在哪兩點之間就取那兩點與比例；在兩端之外取端點。變體：`變體值 mod 數量`。
   - 參考：`same_clip_at`（同一支片段的 `at`；1D 混合的兩個取樣各有一個）、`clip_at`（另一支片段）、`baked`（片段本身已是差值）。

呼叫端的誤用（span 的長度不對、值越界）是程式錯誤，`GYO_ASSERT`。

### 2.4 淡入淡出

狀態是 `LayerFades`：每層現在的規則與淡出中的規則（至多 `capacity` 條），值由遊戲存（Q2），Engine 只推進。

- 規則換了（或從有到沒有、從沒有到有），被換掉的那條連同這次切換（時刻 `since`、新規則的淡入時間；新的是「沒有」就用層的 `fade_seconds`）放進清單。淡入時間 0、容量 0、或是第一次 `Resolve`，清單清空、直接切。清單滿了丟最舊的一條。
- 權重從最新的切換往回算：每次切換的新規則拿 `淡入 = clamp((now − since) / fadeSeconds, 0, 1)` 乘上剩下的權重，最舊的那條拿剩下的全部。淡入到 1 的切換把比它舊的全部移除。
- 等價的寫法：從最舊的往新的巢狀插值，`Blend(…Blend(Blend(r0, r1, α0), r2, α1)…, current, α_{n−1})`，α 是各次切換的淡入。所以權重和是 1（含「沒有規則」的份；那幾份不寫條目，層從沒有規則淡入、或淡到沒有規則時，可見的權重和小於 1，露出下面的層）。
- 切換發生的那一刻不移動任何權重，連續切換也一樣；之後每個權重每步的變化不超過 Σ step / fadeSeconds_j（j 是淡入中的切換）。
- 被打斷的淡入不凍結：新規則淡入的同時，被打斷的那條在它下面繼續淡入，之後才隨新規則淡出，所以它的權重不單調（例：受擊淡入到 0.5 時切回 idle，受擊 30 ms 後升到 0.56 才開始降；測試「a changed rule fades out…」有這組數字）。
- 清單滿了丟最舊的一條：它剩下的權重一次移給下一條最舊的（和不變；下一條是「沒有」時可見的和會掉）。這是宣告第 2.6 節的已知代價；測試「switching swept at 1/240 s…（scenario 4）」以容量 4（不丟）與 3（丟）各掃一次。
- 條目的順序：最舊的淡出規則在前、現在的規則在後。同一條規則可能出現兩次（換走又換回），各自是一筆。

## 3. Data Contract（版本 1）

`gyo.animation_profile` 與 `gyo.animation_rules` 照宣告第 3.1、3.2 節，下列是實作定下的細節：

- 頂層 `schema` 不對或 `version` 不是 1 → `BadVersion`；不是 JSON → `BadJson`；欄位缺、型別錯、多出契約沒有的欄位、名字是空字串 → `BadField`，detail 帶 JSON pointer。
- `dimensions`、`params`、`clocks`、`variants` 可省（＝空）。`priority` 是 int32 範圍內的整數字面值。
- `time` 依 `mode` 決定欄位：`seconds` 要 `clock` 與 `wrap`（`clamp`／`loop`）；`phase`、`progress` 要 `clock`；`still` 要 `at`。多寫別的欄位是 `BadField`。
- `source` 恰好一個 `clip`／`variants`／`blend1d`。`reference` 是 `"baked"`、`{"same_clip_at": t}` 或 `{"clip_at": {"library", "clip", "at"}}`。`suppresses` 是 `"*"` 或層名的陣列。
- 範例：`tests/common/animation/contract/profile.json`、`rules.json`（每種欄位與預設值各至少一次）；`broken.json` 是載入失敗的例子。

`gyo.bone_masks` 在 M2b 加。

## 4. 錯誤

只說發生什麼（AGENTS §1-9）。

- `ProfileFileCode`（讀檔）：`BadJson`、`BadVersion`、`BadField`。
- `ProfileCode`（編譯）：`BadName`、`DuplicateName`、`DuplicateId`、`UnknownDimension`、`UnknownValue`、`UnknownLayer`、`UnknownParam`、`UnknownClock`、`UnknownVariant`、`ClosedDimension`、`AmbiguousRules`（detail 帶兩條規則的 id 與兩條都寫的維度）、`SuppressionCycle`（detail 帶排序到不了的層：環上的與它之後的）、`MissingDefault`、`AdditiveWithoutReference`、`UnusedReference`、`BadTime`、`BadBlend`、`BadWeight`。每個碼一條以上的測試（`CompileTests.cpp`）。一個碼可以涵蓋幾種情形，寫在 `CompiledProfile.hpp` 的 enum 註解（例 `UnknownValue`：值不存在、維度沒給值、scope 讓規則的條件沒有值）。

## 5. 和宣告不同之處

| 宣告 | 實作 | 理由 |
|---|---|---|
| 序號 `uint16_t`，超過 65535 → `BadField`（第 3 節） | `uint32_t`，不設上限 | 上限沒有使用者；`uint16_t` 只省幾個位元組，卻要多一條檢查與一個錯誤路徑 |
| 淡出照 Bevy 的貪婪分配（第 2.6 節第 1 點，`transition.rs:111-142`） | 每次切換的新規則拿它的淡入乘剩下的權重（第 2.4 節） | Bevy 在 `play` 時記下舊主動畫的權重（`transition.rs:84-91`，對整層的絕對值），之後每幀卻把它當成「剩下的權重的比例」（`:117-134`）：淡入中再切換時，較舊的條目一起被重新縮放而跳（照這個寫法實作時，1/240 s 掃描在一步內 0.458 → 1）。宣告第 9 節場景 4 不容許。Bevy 切回正在淡出的那支動畫時，`retain` 直接移除它的轉移（`:95-98`），也會跳。改用淡入因子的乘積後，切換那一刻不移動權重，資料形狀與「由新往舊」的迴圈和 Bevy 相同。也比過 Godot `AnimationPlayer` 的做法（`scene/animation/animation_player.cpp:259-266`、`:291-300`、`:500-504`）：切換時舊規則記下絕對權重、各自線性降到 0，現在的規則拿其餘；同樣連續，被打斷的淡入凍結再降，但每條要多存一個權重。兩者複雜度相當，取衝突點少的這一個；行為差別見第 2.4 節「被打斷的淡入不凍結」 |
| `MakePlan(profile)` | `MakePlan(profile, capacity)` | 條目的上限是淡出容量＋1，要知道容量才能預先配好、`Resolve` 不配置。不從 `LayerFades` 取：一份 Plan 可以給多個實體輪流用 |
| `LayerFades`、Plan 用 `std::vector` 的形狀（第 2.3 節） | 每層固定格數＋使用數，讀用 `Fading()`／`Entries()` | 複製 `std::vector` 只留 size 不留 capacity，複本上的 `Resolve` 就得配置；固定格數讓複本照樣不配置（M2a 設計審查 S1） |
| `ClipNames(profile)`、`MaskNames(profile)` 這類存取函式 | `CompiledProfile` 是公開的 struct（`clips`、`masks`、`rules`…直接讀）；另有 `FindRule` | 和 `PlaybackPlan` 一樣是純資料，`Resolve` 每步直接讀它的表；不變量由 `Compile` 建立，作者自己改它就自己負責（不替誤用加守衛）。timeline 的 `Timeline` 是只能由 `Make` 造的 class，這裡不照做的理由是存取函式只是把欄位換個名字 |
| 層的 `mask` 必填（第 3.1 節的例子） | 可省；省略＝全身（`kNone`） | 全身不必取名；`animation_model` 把 `kNone` 當全身（M1 設計審查 S4） |
| 錯誤碼沒有 `BadName`、`UnusedReference` | 加上 | 空名字在程式組的文件裡也要擋（`BadField` 只在讀 JSON 時）；override 的規則寫了 `reference` 也要擋，而且規則有效的混合模式取決於它的層（規則沒寫 `blend` 時），讀檔時看不到層，做不成宣告第 3.1 節寫的讀檔時 `BadField` |
| scope 加進每條規則的 `when` | 對規則自己寫的同一維度取交集 | 規則寫了 `weapon: [a, b]`、scope 是 `weapon: a` 時，「加進去」的意思不明；取交集讓片段只能收窄自己的規則。交集為空的規則永遠不會成立，編譯時回 `UnknownValue` |

## Design Invariants

1. **AN-1 中立。** `GYO::Animation` 只認得維度、值、參數、時鐘、變體、層、規則與片段名；沒有角色、武器、遊戲狀態的名字。哪些層、哪些維度是資料。守衛：審查。
2. **AN-2 和順序無關。** 同一份規則與片段，不論檔案裡的順序、片段的順序，`CanonicalBytes` 相同，每個輸入的 Plan 也相同；同層、同 priority、同具體度、可能同時成立的兩條規則在編譯時拒絕（`AmbiguousRules`），所以執行時每層至多一條最優規則。守衛：「the compiled profile and every plan do not depend on the order of the rules or the fragments（scenario 6）」「refuses ties of one layer and rank that share an input…（scenario 6）」。
3. **AN-3 決定性。** 同一份 `CompiledProfile`、同樣的 `fades` 與輸入，Plan 與推進後的 `fades` 逐位元相同。不要求跨平台逐位元相同（宣告第 4.4 節）。守衛：「the same inputs from the same fades give the same plan bit for bit」。
4. **AN-4 不配置。** `Resolve` 不配置、不釋放，在 `MakeFades`／`MakePlan` 造的物件與它們的複本上都一樣；容量在那時定。守衛：「Resolve allocates nothing…」（`gyo_animation_tests` 裡替換全域 `operator new` 計數，序列填滿到容量、再在複本上跑；附正對照）、「copies of the fades and of the plan run on as the originals do」。
5. **AN-5 淡入淡出連續。** 切換那一刻不移動權重；之後每個權重每步的變化不超過 Σ step / fadeSeconds_j（j 是淡入中的切換）；只有容量滿時丟掉的那一條例外。切換用新規則的淡入時間（新的是「沒有」就用層的）。守衛：「switching swept at 1/240 s…（scenario 4）」（掃過連續切換、層被壓掉再回來、換裝；負控制：淡入時間 0 時跳 1）、「a changed rule fades out…」「a switch fades in over the incoming rule's own fade time…」「a full layer drops its oldest fading rule」。

### Replacement Criteria

下列任一成立時，不再修補，交使用者決定修還是重建。

1. 需要任意巢狀的混合圖（Blend 之下再 Blend、2D 混合空間、狀態機的轉移條件），「層 → 來源」兩級攤不平。
2. 需要每實體的播放器（Engine 擁有時間、事件回呼）或 ECS 的播放（研究 6.1 的重開條件），D1 的前提變了。
3. 淡出容量的丟棄跳變在實際的 Profile 上看得到，而加大容量不夠（需要姿勢快照或 inertialization 這類不靠清單的過渡）。
