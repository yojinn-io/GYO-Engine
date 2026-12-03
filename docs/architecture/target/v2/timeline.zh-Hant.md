# 時間軸 Module（`engine/modules/timeline`）

更新：2026-12-03（`v8-arch-gyo2-cutscene` 的 `timeline-core`、`timeline-contract`、`world-timeline`：新建；照[過場的事前宣告](cutscene-declaration.zh-Hant.md)，使用者 2026-12-02 動工前核准〔HANDOFF `v8-arch-gyo2-approve-415-420`〕，Q1 A、Q2 A、Q3 A〔HANDOFF `v8-arch-gyo2-cutscene-q1-q6-q7`〕。**最終文字在合併前核准時定**）。

## 一個例子

過場的相機：一條「位置」曲線（三個 key、`smooth`）、一條「啟用」曲線（`step`）、一個在結尾的標記。誰播、綁到哪台相機、播到哪裡，都在 World 端（`world_timeline`）；這個 Module 只回答「t 秒時這條曲線是多少」「從 a 走到 b 越過了哪些標記」。

```cpp
using namespace GYO::Engine::Timeline;
auto timeline = Timeline::Make(std::move(data));  // 先 Validate
Playhead playhead;                                 // time 0、speed 1
std::vector<std::uint32_t> crossed(timeline->Data().markers.size());
const Step step = Advance(playhead, *timeline, deltaSeconds, crossed);
const auto& keys = std::get<CurveKeys<Math::Vec3>>(std::get<CurveValues>(timeline->Data().tracks[0].body));
const Math::Vec3 position = Sample(keys, playhead.time);
```

## 1. 位置與依賴

- `timeline`：函式庫（`config/modules.csv` 的 `library_only`），不屬於任何 World。連 `GYO::Base`、`GYO::Math`、asset 的 loader 介面（公開）與 JSON（私有）（TL-1）。
- `world_timeline`：World 端（`default=no`），依賴 `timeline`、`world_time`、`world_asset`、`transform`、`camera`；不依賴 audio、ui、render、model（宣告第 5.1 節）。
- key 搜尋、時間的 wrap、事件越過放在 core 的 `engine/math/scalar/Keyframes.hpp`，model 的骨骼片段與本 Module 共用同一份（宣告 Q2 A；TL-3）。`Model::Wrap` 是 `Math::TimeWrap` 的別名，`Timeline::Wrap` 也是。
- 不讀時鐘（`Advance` 收經過的秒數）、不連 World、不認得任何「種類」：種類是 World 端的（宣告第 5.2、5.4 節）。

## 2. 資料與函式

### 2.1 型別（`Timeline.hpp`）

- `TimelineData`：`duration`（秒）、`wrap`（`Clamp`／`Loop`，語意同 model）、`tracks`、`markers`。
- `Track`：`kind`（寫什麼，World 端查）、`binding`（寫誰，播的一方對到實體）、`body`＝曲線或片段列。**種類名與綁定名是值，不是欄位**（TL-2）。
- 曲線 `CurveKeys<T>`：每個 key 有時刻、值、離開它往下一個 key 的插值。值的型別（`ValueType`）：`Float`、`Vec3`、`Quat`、`Color`（線性 RGBA）、`Bool`、`String`。
- 插值 `Interp`：`Step`（保持到下一個 key）；`Linear`（`Quat` 走最短路徑 slerp）；`Smooth`（經過每個 key 的 Catmull-Rom，照 key 的時刻，Barry–Goldman 的形；只有 `Float`、`Vec3`、`Color`）。不做帶切線的 Hermite（宣告 7.1 第 4 條）。
- 片段 `Segment`：`start`、`end`、`asset`（asset id）、`clip`（asset 裡的片段名，可空）、`offset`、`speed`、`payload`（讀它的種類自己解讀的參數，核心不讀）。同一條軌的片段可以重疊（音效可以疊放）。在 t ∈ [start, end) 時播，片段內的時刻＝offset＋(t − start)×speed。
- 標記 `Marker`：`time`、`name`、`payload`、`onSkip`（`Skip` 經過時也報）。

### 2.2 規則（`Validate`、`Timeline::Make`）

照下列順序檢查，回第一條違反的錯誤碼（`TimelineCode`），detail 寫是第幾條軌、第幾個 key／片段／標記：

| 碼 | 規則 |
|---|---|
| `BadDuration` | duration 有限且不小於 0 |
| `BadTrack` | 軌的 kind 與 binding 不是空字串 |
| `BadKeys` | 曲線至少一個 key；時刻、值、插值一樣多；時刻有限、嚴格遞增、在 [0, duration]；值有限 |
| `BadInterp` | 每個 key 的插值是那個型別收的（`Bool`、`String` 只有 `Step`；`Quat` 沒有 `Smooth`），最後一個 key 也算 |
| `BadSegment` | 片段的數字有限；0 ≤ start ≤ end ≤ duration；asset 不是空的 |
| `BadMarker` | 標記的時刻有限、在 [0, duration]、遞增（相同時刻可以）；duration 為 0 的 timeline 不能有標記（不會有時間經過，標記永遠不會被越過） |

`Timeline` 是通過檢查、不可變的值，另外備好標記的時刻（`MarkerTimes`）。

### 2.3 取樣（`Sample.hpp`）

- `Sample(keys, t)`：第一個 key 之前是它的值，最後一個 key 之後是它的值，key 上是 key 的值；兩個 key 之間照前一個 key 的插值。`Smooth` 用兩個 key 外側的鄰居（兩端用 key 自己），照 Godot `Math::cubic_interpolate_in_time`（`godot/core/math/math_funcs.h:422-432`）。和歷史無關（TL-3）。
- `Plays(segment, t)`、`ClipTime(segment, t)`：見 2.1。

### 2.4 播放頭（`Playhead.hpp`）

`Playhead` 是純值：`time`、`speed`（可為負）、`paused`、`finished`（已報過「到了它前往的那一端」）。三個函式移動它，並把越過的標記寫成索引（越過的順序），規則就是 `Math::CrossedInstants`（＝`Model::CrossedEvents`，U1 A：向前 [from, to)、向後 (to, from]、到端點那一段也報端點上的、一次呼叫每個最多一次）。

| 函式 | 做什麼 | 參考 |
|---|---|---|
| `Advance(delta)` | 移動 delta×speed；暫停不動、不報。`Clamp` 停在兩端，到達前往的那一端時報一次 `finished`（移動之後才可能再報）；`Loop` 繞圈、播放時不結束，繞過結尾時報 `wrapped` | Bevy `ActiveAnimation`（`bevy_animation/src/lib.rs:576-598`） |
| `Seek(t, Report／Silent)` | 跳到 t（夾住或繞進去）；`Report` 報路上的標記，`Silent` 不報；清掉 `finished` | Report＝Bevy `seek_to`（`lib.rs:724-728`，下一次更新觸發中間的事件）／Silent＝`set_seek_time`（`lib.rs:713-717`，不觸發） |
| `Place(t)` | 把時刻夾進（`Clamp`）或繞進（`Loop`）這份 timeline；換了 timeline（熱重載）時用它留住時刻 | — |
| `Skip()` | 跳到前往的那一端並暫停，曲線讀最後的值；只報路上標了 `onSkip` 的標記；沒報過就報 `finished`。`Loop` 也結束：Skip 是作者的「現在結束」，是 loop 唯一的結束方式（宣告第 5.6 節：Skip 發 `TimelineFinished`） | Unreal 的 Go to End and Stop＋Keep State |

## 3. Data Contract `gyo.timeline`（`TimelineCodec.hpp`、`TimelineLoader.hpp`）

JSON（經 JSON Module，嚴格 RFC 8259）；asset 型別 `timeline`、格式 `json`，loader `TimelineLoader`（產品照 `AssetLoaderRegistry::Register<TimelineLoader>()` 登記，同 `gyo.ui`）。範例：`tests/common/timeline/contract/shot.json`。

```json
{
  "schema": "gyo.timeline", "version": 1, "duration": 6.0, "wrap": "clamp",
  "tracks": [
    { "kind": "transform.translation", "binding": "shot_camera", "type": "vec3",
      "keys": [ { "t": 0.0, "value": [0, 2, 8], "interp": "smooth" }, { "t": 6.0, "value": [4, 6, 0] } ] },
    { "kind": "sound", "binding": "sfx", "segments": [ { "start": 0.5, "end": 4.0, "asset": "sounds.wind" } ] }
  ],
  "markers": [ { "t": 6.0, "name": "done", "payload": "next", "on_skip": true } ]
}
```

| 欄位 | 必填 | 值 |
|---|---|---|
| `schema`、`version` | 是 | `"gyo.timeline"`、整數 `1`；不是就 `BadVersion` |
| `duration` | 是 | 秒 |
| `wrap` | 否（`"clamp"`） | `"clamp"`、`"loop"` |
| `tracks[]` | 是 | 曲線軌：`kind`、`binding`、`type`（`float`／`vec3`／`quat`／`color`／`bool`／`string`）、`keys[]`；片段軌：`kind`、`binding`、`segments[]`。兩種不能混在一條軌 |
| `keys[]` | — | `t`、`value`（`float`＝數字、`vec3`＝3 個數字、`quat`＝`[x, y, z, w]`、`color`＝線性 `[r, g, b, a]`、`bool`、`string`）、`interp`（否；`bool`、`string` 預設 `step`，其他預設 `linear`） |
| `segments[]` | — | `start`、`end`、`asset`（asset id）；`clip`（否，`""`）、`offset`（否，0）、`speed`（否，1）、`payload`（否，`""`：讀這個片段的種類自己解讀，核心不讀，同標記的 `payload`；`timeline_model` 拿它當節點名） |
| `markers[]` | 否（`[]`） | `t`、`name`；`payload`（否，`""`）、`on_skip`（否，`false`） |

- 欄位名只有中性的詞；種類名、綁定名、標記名、asset id 是值（TL-2）。合約沒有的欄位、少了必填欄位、型別或字不對＝`BadField`，detail 是 JSON pointer。欄位都讀得懂但違反第 2.2 節＝`BadTimeline`，detail 以 `Validate` 的碼開頭。
- `SerializeTimeline` 寫同一個格式：兩格縮排、上表的欄位順序、選填欄位也寫、結尾一個換行；讀回來是同一份資料、再寫一次是同一份文字。手做的 timeline 裡不是 UTF-8 的字串寫不出來（`BadField`）。
- loader 不替片段的 asset id 宣告引用：它們的型別是使用者的（音效、模型），播片段的一方自己載入。

## 4. World 端：`world_timeline`（`WorldTimelineModule.hpp`、`TimelinePlayer.hpp`）

- **元件**：`TimelinePlayer`（`timeline`＝無／asset 的 `Handle`／作者自己做的 `shared_ptr`；`playhead`；`clock`＝`Active`〔遊戲暫停時停，預設〕或 `Real`；`Seek(t, crossing)`、`Skip()` 請推進的 System 下一次執行時跳（`Jump`＝`SeekTo` 或 `SkipToEnd`）；作者直接寫 `playhead.time` 也是跳躍，推進的 System 照 `Seek(t, Silent)` 處理〔夾進範圍、清掉 `finished`〕；寫成和上一幀相同的值看不出來，要重設到同一點請用 `Seek`）；`TimelineBindings`（綁定名 → 實體，由開始播的一方給）；`TimelineStatus`（`TimelinePlayer` 帶來：`ready`、`writing`〔這一幀寫不寫軌〕、這一幀的 `issues`，與推進的 System 自己的記憶 `memory`）。推進的 System 只在值變了時寫回播放器與狀態（Kernel 的 `Mut::Get` 會標成 changed；同 camera、visibility 的寫法），靜止而放手的播放器不會每幀被標成 changed。
- **Message**：`TimelineMarker`（越過的標記：播放器、索引、名字、payload）、`TimelineFinished`（`Clamp` 到達前往的那一端，或被 Skip）、`TimelineSegment`（片段開始播／停止播；帶原因 `cause`：`Time`、`Run`、`Jump`、`Replace`、`Loop`；開始時帶片段內的時刻）。
- **System**（公開的 set `kTimelineSet`，預設 `Main`／`PostUpdate`，排在 transform 的 `kPropagateSet` 與 camera 的 `kUpdateSet` 之前；照 Bevy `advance_animations`＋`animate_targets` 在 `TransformSystems::Propagate` 之前，`bevy_animation/src/lib.rs:1316-1335`）：
  - `AdvanceTimelines`：先做要求的跳躍，再用它時鐘的這一幀時間推進播放頭；發標記、`finished`、片段的進出；記下沒有 System 寫的種類（`UnknownKind`）。
  - 每個種類一個 System（`RegisterTimelineKind<K>`），排在 `AdvanceTimelines` 之後：在播放頭的時刻取樣該種類的每條曲線，寫進綁定實體的元件。
- **種類**：一個型別（`kName`、`Value`、`Target`、`bool Write(Target&, const Value&)`；Bevy 的 `BlendableProperty`，`bevy_animation/src/animation_curves.rs:190-203`，它的欄位由 `AnimatedField` 的閉包寫，`:215`）。GYO 的 System 不能帶捕獲（`SystemTraits.hpp:16-19`），名字與寫法放在型別上；Kernel 要每個 System 宣告寫入，所以每個種類是自己的 System（宣告第 5.5 節）。內建：`transform.translation`、`transform.rotation`、`transform.scale`、`camera.active`、`camera.fov`（弧度；只寫透視投影，正交的＝`NoTarget`）、`camera.letterbox`（寬高比 width／height，寫成 `Letterbox{比, 1}`）。作者的種類用同一個口登記。片段軌沒有種類的 System：播片段指的東西的一方讀 `TimelineSegment`。
- **片段的進出**：片段「在播」＝播放頭的時刻在 [start, end)、播放頭沒暫停、它的時鐘在走（`Active` 時鐘看 `VirtualTime::paused`）。狀態變了才發，並帶原因（只告訴外面發生了什麼，怎麼處理是讀的一方的：音效在 `Run` 時停，骨骼的姿勢可以保持）：時間進出（`Time`）、暫停與繼續（`Run`）；跳躍（`Jump`：要求的 Seek／Skip，或作者直接改了 `playhead.time`）、換了 timeline 或它的值（`Replace`，第一次給 timeline 也是）、`Loop` 繞過結尾（`Loop`：片段可能在兩邊都在播，但片段內的時刻跳回去了）時，在播的全部先離開一次（原因照 `Replace`＞`Jump`＞`Loop` 的優先序取一個）、再照新時刻進入。離開只用（軌、片段）的索引，不讀舊的 timeline。片段的狀態是逐幀取樣（「現在在播嗎」），不是區間越過：短於一幀的片段可能整個被跨過、不進入；要不漏的時點用標記。音效的使用者在進入時以 `clipTime` 換成 `PlayRequest::clipOffset` 播、離開時 `Stop`（audio DI 3：混音器不跟遊戲暫停）。
- **什麼時候寫**（照成熟實作：Bevy 只要動畫還在就每幀套用，`bevy_animation/src/lib.rs:1096-1120`、`:1262-1297`；Godot 播放器在處理時每個 tick 套用，`scene/animation/animation_mixer.cpp:1026-1033`，不播了就停止處理，`animation_player.cpp:306-310`。兩家都在播放器那一層決定、沒有逐軌的寫入備忘）：推進的 System 每幀算出 `TimelineStatus::writing`，寫軌的 System 只在它為真時把那個播放器的軌全部寫一次。為真的時候：播放頭動了（時刻、跳躍、換 timeline）；或它靜止而且持有實體（播完看 `afterEnd`，否則看 `whilePaused`；靜止＝播完、暫停、時鐘暫停或速度 0；預設暫停 `Hold`、播完 `Release`，出處見合併前核准頁第 2 節第 14 條）；或它靜止、但停下之後還沒有一幀「停著、而且沒有 issue」——放手的播放器會一直寫到這樣的一幀為止（model 還在載入＝`Waiting`、綁定沒給、實體沒有元件都是 issue），之後就不寫，直到再動或綁定改了（`Changed<TimelineBindings>`）。所以晚到的輸入仍寫得進去，播放器重建時記憶隨元件重來。寫軌的 System 用 `WriteTracks`（作者自己寫的也用）。
- **熱重載**：換了 timeline 或它的值（比較 `TimelineRef` 本身與 asset 的 `AssetView::Revision`；`TimelineStatus` 握著它見過的那份引用，不比解析後的位址）時，播放頭的時刻留著、以 `Timeline::Place` 夾進新的長度；`finished` 不清。
- **失敗只告知**：沒登記的種類（`UnknownKind`）、型別不合（`WrongType`）是 timeline 資料的問題，由 `AdvanceTimelines` 每幀判（`TimelineKinds` 存了每個種類的值型別）；綁定沒給（`NoBinding`）由 `WriteTracks` 判；綁到的實體沒有那個元件或寫不進去（`NoTarget`）由種類的 System 判；片段指的 asset 載入失敗或裡面沒有那個名字（`NoSource`）、還在載入（`Waiting`）由取樣片段的 System 判。都記在 `TimelineStatus::issues`，那一條軌不寫，其他照跑（AGENTS §1-9；同 `UiRootState`）。寫軌的 System 的 issue 只在寫的幀出現，但 issue 會讓放手的播放器繼續寫，所以問題還在就每幀都在；已經寫好、停下之後才出現的問題（實體後來少了元件）不會再試（同 Godot 的 cache 只在結構變化時失效，`animation_mixer.cpp:2404`）。沒有人讀 issues 時沒有任何可見的提示：產品要讀它。
- **不做**：鎖輸入、藏 HUD、切場景、播完還原（Unreal 的 Restore State：原值是作者的）、despawn 播完的播放器、進一致性雜湊（TL-5）。
- **以後接景深**（宣告 Q7 A，渲染 G）：G 加了元件之後，加 `float` 曲線的種類去寫它；格式不變。

### 4.1 跟著 model 的節點：`timeline_model`（`TimelineModelModule.hpp`，宣告 Q4 B）

- `world_timeline` 與 model 之間的膠水 Module（同 `window_camera` 在 window 與 camera 之間；`default=no`），依賴 `world_timeline`、`model`、`world_asset`、`transform`。`world_timeline` 本身不依賴 model（宣告第 5.1 節）。它的 System 用 `world_timeline` 公開的 `TimelineOf` 與 `TimelineSystemOptions` 掛進 `kTimelineSet`：**片段軌也可以由自己取樣的 System 寫**（不只讀 `TimelineSegment`），這是 `world_timeline` 的第二個擴充口。
- 種類 `model.node` 的片段軌：片段的 `asset`＝model 的 asset id、`clip`＝片段名、`payload`＝節點名（空＝軌的 `binding`）。那個節點在片段內的時刻擺好、取模型空間的姿勢，寫進綁定實體的 `Transform`（translation、rotation、scale）。「寫給誰」（binding）與「讀哪個節點」（payload）分開，同一條路徑可以驅動任何綁定名的實體。`clip` 對這個種類是必填：空的或找不到＝`NoSource`。同一條軌的片段重疊時，取在播的第一個。寫入的時機同上（`TimelineWrites`）。
- 哪一個片段決定姿勢：在播的那一個；沒有片段在播時，**已經結束的最後一個片段停在它的 end**（同曲線在最後一個 key 之後保持；播完或 Skip 之後相機停在路徑的終點）；第一個片段之前不寫。和歷史無關（TL-3）。
- 模型空間的姿勢從祖先的 translation、rotation、scale 一層層組起來：均勻縮放時精確（同 model 的 IK）。model 還沒載入時 `Transform` 保持原樣。issue：綁定沒給（`NoBinding`）、model 載入失敗或沒有那個片段、節點（`NoSource`）、綁到的實體沒有 `Transform`（`NoTarget`）。
- System 一直握著它要過的每個 model 的 `Handle`，直到 World 結束（播完之後仍要取樣終點的姿勢）。
- fov 不從 FBX 讀（要改 `fbx` 格式）：用 `camera.fov` 曲線。產品要自己把 model 的 loader（`FbxLoader`）登記到 asset store。

## 5. 不在本 Module

- 骨骼的擺姿勢（片段軌只回答片段與時刻；擺骨頭的是遊戲，D1）、混音器的呼叫（遊戲讀 `TimelineSegment`）、字幕（遊戲的種類寫 `UiBindings`）、鎖輸入（run condition）、相機的混合。
- 編輯工具（宣告 Q5 A）。

## Design Invariants

1. **TL-1 函式庫不連 World、不讀時鐘。** 同樣的資料與時刻給同樣的值（同一個 build）。守衛：連結的檢查（`tests/common/timeline/CMakeLists.txt` 的 `gyo_expect_timeline_links`：只有 `GYO::Base`、`GYO::Math`、`GYO::Asset`、`GYO::Json`）；審查。
2. **TL-2 欄位名只有中性的詞。** 種類名、綁定名、標記名、asset id 是值。守衛：`TimelineContractTests.cpp`（合約沒有的欄位＝`BadField`）、突變 `tc-unknown-field-accepted`；審查。
3. **TL-3 連續值和歷史無關；標記只在越過時報，規則和 `Model::CrossedEvents` 是同一份實作。** 守衛：`TimelineTests.cpp` 的取樣各案與「Advance crosses markers as the model Module's CrossedEvents does」；model 的 `CrossedEvents` 各案（`tests/common/model/AnimationTests.cpp`）與其突變 `ma-events-*`（find 在 `Keyframes.hpp`）。
4. **TL-4 `world_timeline` 只經登記的種類寫綁定的實體。** 不改輸入、場景、遊戲狀態；寫不進去的軌記成 issue、其他軌照寫。守衛：`WorldTimelineTests.cpp`（作者的種類、四種 issue、相機的種類）、突變 `wtl-unknown-kind-silent`、`wtl-no-binding-silent`、`wtl-wrong-type-written`；連結的檢查（`gyo_expect_world_timeline_links`：沒有 audio、ui、render、model）；審查。
5. **TL-5 timeline 的狀態不進一致性雜湊。** `TimelinePlayer`、`TimelineBindings`、`TimelineStatus` 與三個 Message 的 `HashValue` 是空的（宣告 Q3 A：只在 Frame World、各 Client 本地播）。守衛：審查。
