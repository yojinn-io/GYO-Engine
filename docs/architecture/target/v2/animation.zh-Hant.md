# 動畫的選擇與組合（`engine/modules/animation`、`engine/modules/animation_model`）

更新：2026-12-09（`v8-arch-gyo2-animation-profile` M2a `animation-resolver`：`animation` 的 Profile、規則片段、`Compile`、`Resolve`；M2b `animation-model`：`animation_model` 的遮罩檔、`Bind`、`CheckCoverage`、`Evaluate`）；2027-01-01（`v8-product-pvp-player-anims`：遮罩從哪裡開始，那裡的旋轉就以身體為準，第 7.1、7.3 節）。草稿，最終文字在合併前核准定稿。

由來：[事前宣告](animation-profile-declaration.zh-Hant.md)（修訂 1，使用者 2026-12-08 動工前核准，HANDOFF `v8-arch-gyo2-approve-462`）。實作和宣告不同之處列在第 5 節，每一條附理由。

## 一個例子

對手拿著射釘槍蹲著走，開了一槍，接著被打中頭。遊戲每一步只交出狀態：維度值（`stance: crouch`、`firing: yes`、`hit: head`）、參數（`move`、`run`）、時鐘（`gait`、`fire`）與變體（第幾發）。`Resolve` 依角色的 Profile 選出每一層要播的規則：`gait` 層播蹲走，`action` 層在「受擊 priority 30 ＞ 開槍 10」裡選受擊；開槍那條在受擊的淡入時間裡淡出。結果是 `PlaybackPlan`：每層的條目、各自的權重、取樣的片段與時刻。`animation` 不認得骨架；骨骼怎麼混是 `animation_model::Evaluate` 的事：開槍的後座力只在右手（遮罩 `RightHand`）、受擊在整個上半身（`UpperBody`），淡入的 0.1 秒裡，右手在兩者之間淡、右手以外的上半身從走路淡到受擊、下半身不受影響（第 7.3 節）。

要加「舉鏡蹲走」只要在 Profile 加一條規則（測試「a profile with an ADS walk rule…（scenario 3）」）；要加一種裝備，只要在規則片段寫新的值（「a new equipment value and its rules come from data alone（scenario 8）」）。C++ 不動。

## 1. 位置與依賴

```text
GYO::Base、GYO::Math ◄── GYO::Animation ──► GYO::Asset（loader 介面）、GYO::Json（私有）
                              ▲
GYO::Model ◄──────── GYO::AnimationModel ──► GYO::Asset、GYO::Json（私有）
```

- `animation`：`library_only`、`default=no`；依賴 `asset`，私有 `json`。公開連結 `GYO::Base`、`GYO::Math`（`Math::TimeWrap`）。連結由 `gyo_expect_links(gyo_animation GYO::Base GYO::Math GYO::Asset GYO::Json)` 查（`tests/common/animation/CMakeLists.txt`）。
- 不依賴 `model`、World、render。只要選擇的作者（2D）只連它，自己解釋 Plan。
- `animation_model`：`library_only`、`default=no`；依賴 `animation`、`model`、`asset`，私有 `json`。連結由 `gyo_expect_links(gyo_animation_model GYO::Base GYO::Math GYO::Animation GYO::Model GYO::Asset GYO::Json)` 查（`tests/common/animation_model/CMakeLists.txt`）。
- 不用 Resolver 的作者：`PlaybackPlan` 是公開的資料，可以自己填，`Evaluate` 不依賴 `Resolve`（AGENTS §1-10）。

## 2. 它是什麼

### 2.1 文件、編譯、序號

- `ParseProfile`／`ParseRules` 讀 JSON 成 `ProfileDocument`／`RulesDocument`（名字仍是字串；純資料，作者也能在程式裡組）。`ProfileLoader`、`RulesLoader` 是 asset 型別 `animation_profile`、`animation_rules` 的 loader（格式 `json`）。
- `Compile(profile, fragments)` 把名字換成序號、查第 4 節的每一條規則，回不可變的 `CompiledProfile`，所有實體共用。`Fragment` 是一份規則片段＋呼叫端加的 scope（每條規則多一組條件，例 `weapon: nailer_v2`）＋id 前綴。scope 對規則自己的條件取交集；scope 的維度是 `open` 時可以帶新值（排序後接在後面），封閉維度要已有（`ClosedDimension`）。片段加進 open 維度的值，別的片段與 Profile 的規則也能引用；這樣寫的規則要那個片段在場才編得過（拿掉一把武器就拿掉它的值），作者自己留意。
- 序號（`DimensionId`、`ValueId`、`ParamId`、`ClockId`、`VariantId`）是 `uint32_t` 的 enum class。`Find*` 在載入時查一次（找不到回 `nullopt`），每步只用序號。
- `CompiledProfile` 裡指向規則、遮罩、參數、時鐘的 `uint32_t` 索引用 `kNone` 表示「沒有」（層沒有遮罩＝全身、層的權重不是參數、層這一步沒有規則）。
- `CanonicalBytes` 是 content digest 要雜湊的位元組（`gyo.animation_profile.compiled/2`，小端序）：編譯後的正規順序，和檔案裡規則的順序、片段的順序無關。位元組的形狀和 1 相同；改成 2 是因為 `Evaluate` 變了（第 7.3 節），同一份 Profile 在改變前後擺出不同的姿勢，兩邊的程式不該算出同一個 digest。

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

`gyo.bone_masks` 見第 6 節。

## 4. 錯誤

只說發生什麼（AGENTS §1-9）。

- `ProfileFileCode`（讀檔）：`BadJson`、`BadVersion`、`BadField`。
- `ProfileCode`（編譯）：`BadName`、`DuplicateName`、`DuplicateId`、`UnknownDimension`、`UnknownValue`、`UnknownLayer`、`UnknownParam`、`UnknownClock`、`UnknownVariant`、`ClosedDimension`、`AmbiguousRules`（detail 帶兩條規則的 id 與兩條都寫的維度）、`SuppressionCycle`（detail 帶排序到不了的層：環上的與它之後的）、`MissingDefault`、`AdditiveWithoutReference`、`UnusedReference`、`BadTime`、`BadBlend`、`BadWeight`。每個碼一條以上的測試（`CompileTests.cpp`）。一個碼可以涵蓋幾種情形，寫在 `CompiledProfile.hpp` 的 enum 註解（例 `UnknownValue`：值不存在、維度沒給值、scope 讓規則的條件沒有值）。
- `BoneMasksFileCode`（讀遮罩檔）：`BadJson`、`BadVersion`、`BadField`（`BoneMasksContractTests.cpp`）。
- `BindCode`（`BuildMasks`、`Bind`、`CheckCoverage`）：`BadMask`（`BuildMask` 拒絕的遮罩，detail 是 `Base::CauseDetail` 的形式「遮罩名; `MaskCode`: 它的 detail」；或直接給的權重不是一個節點一個、不在 0～1）、`DuplicateMask`、`UnknownMask`、`UnknownClip`（呼叫端的 `ResolveClip` 回的）、`IncompatibleSkeleton`（片段的節點數不合；或 `CheckCoverage` 的節點既沒綁到又沒宣告）。每個碼一條以上的測試（`BindingTests.cpp`）。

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
| `Bind` 收 `BoneMasks`（第 2.5 節） | `Bind` 收 `MaskWeights`（每個遮罩名一列逐節點權重）；`BuildMasks(BoneMasks, skeleton)` 另外做 | 作者可以不經遮罩檔、用別的方法算權重（M1 設計審查 S3）；遮罩檔只是其中一種來源 |
| `BindFailure` 的碼 `UnknownMaskNode`、`BadMaskWeight`（第 2.5 節） | `BadMask` 一個碼包住 `Model::MaskCode`（`UnknownNode`、`AmbiguousNode`、`BadWeight`），另加 `DuplicateMask` | 不重複定義 `model` 已有的錯誤分類，`BuildMask` 加了碼也不必跟著改（M1 設計審查 S2）；`AmbiguousNode` 宣告沒列到。同名的兩個遮罩原本沒有碼 |
| `EvaluateScratch`（第 2.5 節，沒有寫怎麼造） | `MakeScratch(binding)` | 和 `MakeFades`／`MakePlan` 一樣，大小在造的時候定，之後 `Evaluate` 不配置 |
| 未寫（宣告第 2.6 節的 Bevy 對照只寫累加） | 每次 `Evaluate` 從靜止姿勢開始；沒有任何層動到的屬性是靜止值 | Bevy 每幀不重設，沒有曲線的屬性保留實體目前的 Transform（`lib.rs:1300` 的 `commit_all` 只寫有 evaluator 的屬性）。本線的姿勢只由 Plan 決定、不帶上一步的狀態：Match 在判命中時要從同一個 Plan 重算出同一個姿勢（宣告第 4.2 節），而且姿勢不必存。代價：要保留遊戲另外改過的屬性，作者得把它放進片段或自己在 `Evaluate` 之後寫 |
| scope 加進每條規則的 `when` | 對規則自己寫的同一維度取交集 | 規則寫了 `weapon: [a, b]`、scope 是 `weapon: a` 時，「加進去」的意思不明；取交集讓片段只能收窄自己的規則。交集為空的規則永遠不會成立，編譯時回 `UnknownValue` |

## 6. 遮罩檔（`animation_model`）

`gyo.bone_masks` 版本 1 照宣告第 3.3 節：`masks` 是陣列，每個遮罩有 `name`（必填），以及可省的 `include`（子樹的根，整棵子樹權重 1）、`exclude`（之後把子樹設回 0）、`weights`（`{node, weight}`，只設那個節點自己，照順序最後設）。讀檔只看形狀（錯誤碼同第 3 節，`BoneMasksFileCode`）；節點名在不在骨架上、權重在不在 0～1 由 `BuildMasks` 看，遮罩名有沒有重複由 `Bind` 看。

- `ParseBoneMasks` → `BoneMasks`（`NamedMask{name, Model::MaskSpec}`，照檔案的順序）。`BoneMasksLoader`：asset 型別 `bone_masks`、格式 json、上限 4 MiB、沒有 settings。
- `BuildMasks(masks, skeleton)` → `MaskWeights`：每個遮罩過一次 `Model::BuildMask`（M1），變成每個節點一個權重。`BuildMask` 拒絕的遮罩回 `BadMask`，detail 是 `Base::CauseDetail` 的形式「遮罩名; `MaskCode`: `BuildMask` 的 detail」。
- 作者也可以不經檔案，直接給 `MaskWeights`（每個節點一個 0～1 的權重；M1 設計審查 S3）。`Bind` 收的是 `MaskWeights`。
- 範例：`tests/common/animation_model/contract/masks.json`（每種欄位至少一次）、`broken.json`（載入失敗）。

## 7. 綁定與評估（`animation_model`）

### 7.1 `Bind`

`Bind(profile, skeleton, masks, resolve, pool)` 在載入時做一次，得到 `SkeletalBinding`：

- `clips`：Profile 的每支片段（`CompiledProfile::clips` 的順序）在呼叫端片段池裡的序號。名字 → 序號由呼叫端的 `ResolveClip` 決定；它回的失敗（例 `UnknownClip`）原樣傳回。序號超出池是 Programmer Error。
- `keyed`：每支片段、每個節點的屬性位元（`kKeyedTranslation`、`kKeyedRotation`、`kKeyedScale`）：那個節點的軌道在這個屬性上有沒有關鍵影格。`Model::SampleClip` 會把沒有關鍵影格的屬性填成靜止值，所以「這條規則有沒有動到這個屬性」要另外記（宣告第 2.6 節第 2 點）。
- `masks`：Profile 用到的每個遮罩名（`CompiledProfile::masks` 的順序）的逐節點權重。
- `edges`：Profile 的每一層，遮罩的**邊界**是哪些節點：這一層的 Override 規則用到的任何一個遮罩，在那個節點的權重和父節點不同。例：從脊椎開始的 `UpperBody` 只有脊椎一個；軟邊的遮罩，權重每變一次就有一個。沒有邊界的層是空的。照層算、不照當下播的規則算：只看當下的話，淡出的規則離開的那一刻，它的邊界會換一種混法而跳一下。根節點沒有父節點，不算。Additive 規則的遮罩也不算：疊加在 model space 裡算的是每個節點的差（第 7.3 節），不需要知道遮罩從哪裡開始；算進去的話，中彈的遮罩去掉手指，同一層的 Override 規則就會多出手指的邊界。
- 檢查的順序（回第一個不合的）：`MaskWeights` 逐個遮罩依序看名字重複（`DuplicateMask`）、權重數不是一個節點一個、權重不在 0～1（`BadMask`）；接著 Profile 的每個遮罩名在不在 `MaskWeights` 裡（`UnknownMask`）；最後逐支片段：`resolve` 的失敗、`nodeCount` 不是骨架的節點數（`IncompatibleSkeleton`，在載入時報，不走到 `SampleClip` 的 assert）。
- 前提：池裡的片段都通過 `Model::Validate`（軌道的節點在範圍內、每個關鍵影格一個值）。

### 7.2 `CheckCoverage`

`CheckCoverage(names, target, unanimated)`：目標骨架的每個節點，要嘛是某個綁定的目標，要嘛名字列在 `unanimated` 裡；否則 `IncompatibleSkeleton`，detail 依節點順序列出兩者都不是的節點名（以空白分隔）。看的是 `names.bindings`，不是 `unmatchedTarget`：呼叫端在 retarget 前拿掉的綁定，它的節點也算沒綁到。`names` 通常是 `Model::BindByName(片段庫的骨架, 身體)`；遊戲在 retarget 前呼叫（宣告第 5 節，M3）。

### 7.3 `Evaluate`

`Evaluate(binding, pool, plan, skeleton, out, scratch)` 從靜止姿勢開始，照層的順序處理 Plan，逐節點、逐屬性（宣告第 2.6 節）：

1. 層權重夾到 0～1；不大於 0（含 NaN）的層跳過。
2. 這一層的 Override 條目（條目權重大於 0 的）：條目在節點 i 的貢獻 `w = 條目權重 × 遮罩權重(i)`（沒有遮罩＝1），只算在它的片段有關鍵影格的屬性上（1D 混合取兩支片段的聯集）。照 Bevy `combine` 累加：第一個貢獻 `v = 值、W = w`；之後 `W += w、v = interpolate(v, 值, w / W)`（位移、縮放線性，旋轉 `Math::Slerp`）。條目照 Plan 的順序（最舊的淡出規則在前），所以結果和檔案的順序無關。邊界的節點（第 7.1 節 `edges`）累加的旋轉是它在 **model space**（以身體為準的座標）裡的朝向，不是相對父節點的。
3. 疊到堆疊：`W > 0` 的屬性 `stack = interpolate(stack, v, min(W, 1) × 層權重)`；係數是 1 時直接取 `v`（同一個旋轉，四元數的符號可能和 interpolate 到 1 的結果相反；讓單層全權重的姿勢逐位元等於取樣：場景 1）。`W == 0` 的屬性不碰。邊界的節點先把 `v` 換算成相對父節點的旋轉（父節點用這一層已經算好的朝向），再從它原本的關節角往那裡內插；其他節點的 `v` 本來就是關節角。從關節角出發，係數趨近 0 時就等於這一層不碰它（跟著父節點），所以規則淡出離開的那一刻不跳，父節點被同一層的另一條規則轉動時也一樣。
4. 這一層的 Additive 條目，照 Plan 的順序：`Model::ApplyAdditive`（逐節點權重版），節點 i 的權重 `條目權重 × 遮罩權重(i) × 層權重`；參考是條目自己的（`baked` 用單位變換，否則照參考的取樣，1D 混合時兩個參考取樣也照 `mix` 混）。片段沒有關鍵影格的屬性，動作值設成參考值，所以不疊出假的差值（M1 設計審查 S1）；這個代換在 1D 混合的兩個取樣混合**之前**做（M2b 設計審查 M1）。**有遮罩、參考又是取樣的條目**，旋轉改在 model space 裡算：動作和參考在那裡差多少，就把節點在那裡轉多少（差先乘權重），每個有旋轉關鍵影格的節點都這樣算；位移與縮放照舊。`baked` 的片段只有關節的差，沒有姿勢可以換算成 model space 裡的差，所以有遮罩時也照關節疊。
5. 一條條目的姿勢：一個取樣；1D 混合是兩個取樣以 `mix` 做 `Model::Blend`，照 Bevy 的 Blend 節點（`animation_curves.rs:481-485`、`lib.rs:1174-1190`）：某個屬性只有一支片段有關鍵影格時，Override 的條目取那一支的值（另一支不貢獻），Additive 的條目把另一支當成不動（參考值），所以只疊 `mix` 份的差值。兩支都沒有的屬性不屬於這條條目（第 2、4 點）。`Normalized` 的時刻乘上片段長度變成秒。`Seconds` 的時刻在 `Loop` 時先以 `double` 取模，再轉成 `float` 交給 `SampleClip`：時鐘跑得再久（例如接世界時間），循環裡的位置也不損失精度（純淨 Code Review① S1）。和現行的 `float` 取樣差在 `float` 的一個刻度以內，M3 的基準比較照 Q5 的容許誤差判。

**遮罩那一塊的朝向以身體為準，不跟著遮罩外面的骨頭轉。** 例：上半身播瞄準、下半身播走路時，走路會轉骨盆；槍口仍然指著瞄準動作指的方向。作者要知道的：

- 沒有遮罩的層完全照關節混。全身一起換的層，沒有「一塊跟著另一塊轉」這件事。
- 邊界以內照關節混。整塊都用 model space 的朝向的話，淡入到一半時手和手指各走各的最短路，手指會轉到兩端都沒有的角度。
- 遮罩只含手或手指時也一樣：手的朝向以身體為準，**不跟著前臂**。想讓手跟著前臂，把前臂也放進遮罩。
- 一串骨頭逐節加權重時（例如把扭轉分給幾節腰），每一節的權重是「跟著父節點轉過之後，**剩下的差**」要補多少，不是總扭轉的比例。三節要平均分，寫 1/3、1/2、1，不是 1/3、2/3、1。
- 疊加的動作帶著手指、而手的朝向和參考動作差很多時，手指在 model space 裡的差套上去會彎錯方向。這種動作的遮罩把手指去掉（`exclude`），手指就維持原本的關節角、跟著手。
- 沒有旋轉關鍵影格的節點照舊不貢獻，維持相對父節點的角度；算朝向時，片段沒有關鍵影格的祖先用靜止值。所以**從邊界到要對準的骨頭，一路都要有旋轉關鍵影格**：中間少一根，它底下的就跟著它歪；邊界那根自己沒有，整塊照舊跟著遮罩外面轉。
- 同一層的 Override 規則，遮罩最好從同樣的骨頭開始。邊界是照層算的：多一條遮罩從手指開始的規則，這一層其他規則的手指淡到一半時也會照邊界的混法走，即使那條規則沒有在播。

成熟的做法：Unreal 的 Layered Blend per Bone 也有在 mesh space 混旋轉的選項，它對遮罩裡的每根骨頭都這樣做（看的是文件，不是原始碼）；這裡只用在邊界，理由是上面第二點。Bevy 只照關節混。

**遮罩不同的兩條規則淡入淡出時**（舊規則遮罩 A、新規則遮罩 B，新規則淡入到 α），每個骨頭的 W：A 與 B 都有＝1（舊與新之間淡）、只有 A＝1 − α（舊的淡出、露出下面的層）、只有 B＝α（新的從下面淡入）、都沒有＝0（不碰）。測試「…per bone W is 1, 1 - alpha, alpha or 0（masks overlapping in part, and not at all）」兩種遮罩各驗三個 α。

`EvaluateScratch` 是每個節點一份的暫存姿勢、model space 裡的朝向、權重與屬性位元，`MakeScratch(binding)` 造一次（每個執行緒一份）；之後 `Evaluate` 不配置。binding、池、骨架、scratch 不是同一套，Plan 的層數不是 Profile 的，或 `out` 不是一個節點一個，是 Programmer Error。

**和 Bevy 不同之處**沿用宣告第 2.6 節的對照表：層內照 Bevy 正規化，疊到下面的層用 `min(W, 1) × 層權重`；遮罩是逐骨權重（有軟邊），不是位元；遮罩的邊界與有遮罩的疊加在 model space 裡算（上面）。另外一條見第 5 節：每次從靜止姿勢開始。

## Design Invariants

1. **AN-1 中立。** `GYO::Animation` 只認得維度、值、參數、時鐘、變體、層、規則與片段名；沒有角色、武器、遊戲狀態的名字。哪些層、哪些維度是資料。守衛：審查。
2. **AN-2 和順序無關。** 同一份規則與片段，不論檔案裡的順序、片段的順序，`CanonicalBytes` 相同，每個輸入的 Plan 也相同；同層、同 priority、同具體度、可能同時成立的兩條規則在編譯時拒絕（`AmbiguousRules`），所以執行時每層至多一條最優規則。守衛：「the compiled profile and every plan do not depend on the order of the rules or the fragments（scenario 6）」「refuses ties of one layer and rank that share an input…（scenario 6）」。
3. **AN-3 決定性。** 同一份 `CompiledProfile`、同樣的 `fades` 與輸入，Plan 與推進後的 `fades` 逐位元相同。不要求跨平台逐位元相同（宣告第 4.4 節）。守衛：「the same inputs from the same fades give the same plan bit for bit」。
4. **AN-4 不配置。** `Resolve` 不配置、不釋放，在 `MakeFades`／`MakePlan` 造的物件與它們的複本上都一樣；容量在那時定。守衛：「Resolve allocates nothing…」（`gyo_animation_tests` 裡替換全域 `operator new` 計數，序列填滿到容量、再在複本上跑；附正對照）、「copies of the fades and of the plan run on as the originals do」。
5. **AN-5 淡入淡出連續。** 切換那一刻不移動權重；之後每個權重每步的變化不超過 Σ step / fadeSeconds_j（j 是淡入中的切換）；只有容量滿時丟掉的那一條例外。切換用新規則的淡入時間（新的是「沒有」就用層的）。守衛：「switching swept at 1/240 s…（scenario 4）」（掃過連續切換、層被壓掉再回來、換裝；負控制：淡入時間 0 時跳 1）、「a changed rule fades out…」「a switch fades in over the incoming rule's own fade time…」「a full layer drops its oldest fading rule」；姿勢端：「Evaluate swept at 1/240 s across a switch…（scene 4）」（自造骨架，新舊規則的遮罩部分重疊與不重疊兩種；每個節點在它的目標所在的空間裡量：遮罩的邊界是 model space 裡的朝向，其他是關節角；這樣量成立，是因為這些遮罩的邊界，父節點都沒被同一層動到，或總權重是 1；負控制：淡入時間 0 時每個切換點都超過上限）、「as a fading rule leaves a layer of two masks: no node jumps…」。
6. **AN-6 依賴。** `GYO::AnimationModel` 只連 `GYO::Base`、`GYO::Math`、`GYO::Animation`、`GYO::Model`、`GYO::Asset` 與（私有）`GYO::Json`；沒有 World、時鐘、裝置。選擇（`animation`）不反過來依賴它。守衛：`gyo_expect_links(gyo_animation_model …)`（`tests/common/animation_model/CMakeLists.txt`）與 AN-1 的 `gyo_expect_links(gyo_animation …)`。
7. **AN-7 逐骨頭、逐屬性；遮罩那一塊的朝向以身體為準。** Override 的條目只動它的片段有關鍵影格、遮罩權重大於 0 的屬性，其餘留給下面的層（逐位元不變）；Additive 的條目在沒有關鍵影格的屬性上不疊差值（語意上不變；旋轉經過 `ApplyAdditive` 的乘法與正規化，最後幾位可能不同）。1D 混合照兩支片段各自的關鍵影格（第 7.3 節第 5 點）。遮罩不同的規則淡入淡出時，每個骨頭的 W 是第 7.3 節的四種之一。有遮罩的層，遮罩裡的朝向不隨遮罩外的骨頭改變：Override 在權重滿時，從邊界到它一路都有旋轉關鍵影格的骨頭，在 model space 裡的朝向和片段自己的相同；Additive（`baked` 除外）在 model space 裡轉的角度與方向，不隨下面的姿勢改變。守衛：「a masked override over hips turned any way…」「a masked additive entry: one motion turns each node the same way…」「a masked additive entry leaves a node without keys on its parent…」「a masked override whose clip has no rotation keys where the mask begins…」「Bind marks per layer the nodes where a mask…」；「…per bone W is 1, 1 - alpha, alpha or 0（masks overlapping in part, and not at all）」「…with soft edges…」「an override clip of rotations only leaves the translations below it」「additive entries: … a property without keys unchanged」「an additive 1D blend: a property one clip has no keys for adds nothing from that clip」「a 1D blend: the two samples mixed…」「one layer fading from an override rule to an additive one…」「a masked override…（scene 2）」。
8. **AN-8 評估不配置。** `MakeScratch` 之後，`Evaluate` 不配置、不釋放。守衛：「Evaluate allocates nothing…」（`gyo_animation_model_tests` 裡替換全域 `operator new` 計數；序列含淡入淡出、1D 混合、Additive、層權重）。
9. **AN-9 骨架不合在載入時報。** 片段的節點數不是骨架的、或片段庫的骨架沒綁到身體的節點又沒宣告為 unanimated，`Bind`／`CheckCoverage` 回 `IncompatibleSkeleton`，不走到取樣的 assert、也不靜默地得到靜止姿勢。守衛：「Bind refuses each broken binding with its code（scene 7）」「CheckCoverage takes a skeleton…（scene 7）」。

### Replacement Criteria

下列任一成立時，不再修補，交使用者決定修還是重建。

1. 需要任意巢狀的混合圖（Blend 之下再 Blend、2D 混合空間、狀態機的轉移條件），「層 → 來源」兩級攤不平。
2. 需要每實體的播放器（Engine 擁有時間、事件回呼）或 ECS 的播放（研究 6.1 的重開條件），D1 的前提變了。
3. 淡出容量的丟棄跳變在實際的 Profile 上看得到，而加大容量不夠（需要姿勢快照或 inertialization 這類不靠清單的過渡）。
