# 合併前核准：過場的 Engine 五批（`v8-arch-gyo2-cutscene`）

更新：2026-12-04（寫入閘照使用者的決定重建，第 4.4 節）。**狀態：等使用者合併前核准。合併要使用者另外說「合併」。** 宣告：[cutscene-declaration.zh-Hant.md](cutscene-declaration.zh-Hant.md)（修訂 2，使用者 2026-12-02 動工前核准「#415 #416 #417 #418 #419 #420 核准」，HANDOFF `v8-arch-gyo2-approve-415-420`）。dev_log：[2026_12_03_gyo2_cutscene.zh-Hant.md](../../../dev_logs/2026_12_03_gyo2_cutscene.zh-Hant.md)。產品批 `product-deploy-shot` 不在本頁：等安全屋 S1。

## 1. 做了什麼

| 批 | 內容 | 頁 |
|---|---|---|
| `audio-offset` | `PlayRequest::clipOffset`：從 clip 中段開始播；loop 只有第一輪從偏移 | [audio.zh-Hant.md](audio.zh-Hant.md) 第 2 節、DI 10、RC 2、RC 6 |
| `timeline-core` | core 的 `engine/math/scalar/Keyframes.hpp`（model 與 timeline 共用 key 搜尋、wrap、事件越過）；`timeline` Module：資料、`Validate`、取樣、播放頭 | [timeline.zh-Hant.md](timeline.zh-Hant.md) 第 1、2 節 |
| `timeline-contract` | `gyo.timeline` v1 的 codec 與 loader | 同上第 3 節 |
| `world-timeline` | `world_timeline` Module：播放器、綁定、種類的登記口、6 個內建種類、標記／結束／片段的 Message | 同上第 4 節 |
| `model-node-track` | 膠水 Module `timeline_model`：`model.node` 片段軌讓實體跟著 model 的節點（Blender 的相機） | 同上第 4.1 節 |

## 2. 和宣告不同、卡片自己判的（要核准）

1. **種類的登記口是型別**：`RegisterTimelineKind<K>(setup)`，K 帶 `kName`、`Value`、`Target`、`bool Write(...)`。宣告寫 `RegisterTimelineKind<Value, Component>(setup, "kind", 寫法)`；GYO 的 System 不能帶捕獲（`engine/ecs/kernel/include/engine/kernel/SystemTraits.hpp:16-19`），名字與寫法只能在型別上。形同 Bevy 的 `BlendableProperty`（`bevy_animation/src/animation_curves.rs:190-203`）。
2. **失敗的告知放在 `TimelineStatus::issues`，不寫日誌**：宣告寫「logging 的 warn」。狀態元件是 Engine 已有的做法（`UiRootState`），日誌會每幀重複。代價：沒有人讀 issues 時看不到（產品要讀）。
3. **片段的進出帶原因**（`Time`、`Run`、`Jump`、`Replace`、`Loop`），暫停也發離開：混音器不跟遊戲暫停（audio DI 3），音效要知道停與續的時點；原因讓骨骼的使用者能分辨「暫停」與「結束」（設計審查 DR-3）。`Loop` 繞過結尾時全部先離開再進入（DR-2）。第一次給 timeline 的進入也記成 `Replace`。
4. **作者直接寫 `playhead.time` 是跳躍**，等於 `Seek(t, Silent)`（正式規則，DR-8）。
5. **`camera.letterbox` 的值是寬高比**：`Letterbox` 是 width:height（`Camera.hpp:106-109`），不是宣告寫的「比例」。
6. **熱重載的判定與寫入的時機**：比較 `TimelineRef` 本身（`Handle`／`shared_ptr` 的相等）與 `AssetView::Revision`，不比解析後的位址（DR-1、純淨審查 S7）。寫不寫軌在播放器那一層決定：推進的 System 算 `TimelineStatus::activity`（`Idle`／`Playing`／`Paused`／`Ended`）與 `writing`（純函式 `WritesTracks`：在播＝每幀；持有＝每幀；放手＝只在有變化的那一幀，不重試），寫軌的 System 經 `WriteTracks<Body>` 只在它為真時寫（2026-12-04 重建，第 4.4 節）。`AssetView` 沒有 `Handle` 版的 `Life`，不用 `Detail` 的 API。
7. **片段的 `payload`**：核心不讀、讀片段的種類自己解讀的字串（同標記的 `payload`）；`timeline_model` 拿它當節點名（空＝軌的 `binding`）。批 5 審查 DM-4 原本加了 `node` 欄位，純淨審查 S1 指出那是 model 專屬欄位進了通用格式，改成中性的 `payload`。`clip` 照宣告第 5.2 節保留（片段名對骨骼、相機、之後的其他片段都通用）。這是 `gyo.timeline` v1 的欄位，交核准。
8. **模型空間用 TRS 一層層組**（均勻縮放精確，同 model 的 IK），不從矩陣分解：Math 沒有分解函式，model 的公開介面不碰（宣告第 8 節）。批 5 的設計審查 DM-2 指出「節點的模型空間姿勢」因此有三份（`ComputeModelSpace`、IK 的 `FrameOf`、`timeline_model` 的 `ModelSpaceOf`），建議在 model 加一個公開函式統一——**要改 model 的公開介面，交使用者決定（第 7 節第 4 件）**。
9. **`timeline_model` 的測試用 model 既有的合約檔 `skinned_bar.fbx`**（Blender 做的）的骨頭 `Upper`，不另做相機 FBX；相機的軸向慣例留給產品批在實機看。
10. **`Timeline::Place` 公開**：熱重載時留住時刻是播放頭的規則，`world_timeline` 呼叫它（DR-7）。
11. **宣告裡的 Bevy 引用寫反了**：宣告第 5.2、5.6 節寫「補發／不補發＝`set_seek_time`／`seek_to`」，實際是 `seek_to` 會觸發、`set_seek_time` 不觸發（`bevy_animation/src/lib.rs:713-728`）。程式與 timeline 頁照實際；宣告是核准過的文字，沒有改，在此記下。
12. **片段軌也可以由自己取樣的 System 寫**：`world_timeline` 的 `TimelineOf`、`WriteTracks`、`AddTrackWriter` 公開（DM-1 時公開的是 `TimelineSystemOptions`；2026-12-04 改成 `AddTrackWriter`，掛載的選項回到 `Detail`，見第 17 條）。
13. **`model.node` 在最後一個片段結束後停在它的 end**（同曲線保持最後一個 key；DM-3）；**`NoSource`**：片段指的 asset 載入失敗或沒有那個片段、節點（DM-5）。
14. **暫停、播完時持不持有實體是作者的選項**（`Hold`、`Release` 各自的行為在 2026-12-04 重建時定成兩家的形，見第 15 條）（再審 S1，主會話判 B〔HANDOFF `v8-arch-gyo2-cutscene-hold-policy`〕，照 AGENTS §1-1、§1-10）：`TimelinePlayer::whilePaused`、`afterEnd`（`TimelineHolding::Hold`／`Release`）。兩家的預設不同：**Bevy** 暫停的動畫只跳過事件、曲線照樣每幀套用（`bevy_animation/src/lib.rs:1235`、`:1262-1290`），播完的動畫 `update` 直接返回（`:580-582`）但留在 `active_animations`、每幀照套，只有 `stop()` 拿掉（`:888-891`）——暫停、播完都持有。**Godot** 的 `pause()` 是 `_stop_internal(false, false)`、關掉 process（`scene/animation/animation_player.cpp:651-653`、`:835`），播完時 `playing = false` 並 `_set_process(false)`（`:363-364`）——都不再寫、值留在原地；`stop()` 才跳回起點（`:655-657`、`:823-830`）。**採用**：暫停預設 `Hold`（照 Bevy：暫停是暫時的、期待繼續，期間別的 System 不該搬走過場的相機）；播完預設 `Release`（照 Godot：過場結束，控制權回到遊戲，不必再 despawn 播放器）。**Unity**（2026-12-04 補；本機無源碼，讀公開鏡像與官方文件，見第 4.4 節）把同一個選擇給作者：`PlayableDirector.extrapolationMode`（`DirectorWrapMode`：`Hold`＝到尾端保持最後一幀、`None`＝不再播）。Unreal 的源碼拿不到，不當出處。
15. **`Release` 不重試、`Hold` 每幀寫（2026-12-04，使用者選 B 重建；HANDOFF `v8-arch-gyo2-cutscene-rebuild-b`）**：宣告沒有寫「停下之後寫不寫」，第二輪審查後卡片自己加了「放手，但重試到全部寫進去才放手」，四輪 blocker 都出在這裡（第 4.4 節）。現在：`Hold`＝每幀寫（Bevy），晚到的東西下一幀就寫；`Release`＝只在有變化的那一幀寫，之後不寫、沒寫成的不補（Godot）；`TimelineBindings` 改了算結構變化、照新綁定寫一次。**行為上和之前交核准的版本不同的地方**：預設 `afterEnd = Release` 之下，播完或 Skip 之後才載完的 model、才加上的元件不會被寫（之前會）；怎麼避免交使用者決定（第 7 節第 7 件）。
16. **`TimelineStatus` 的形狀**（同一次重建）：`ready` 改成 `activity`（狀態 enum）＋ `Ready()`；`issues` 的意思從「這一幀的」改成「最後一次寫軌那一幀的」（不寫的幀留著，放手的播放器仍看得到缺了什麼；issue 不再影響寫不寫）；一條軌最多一個 issue（型別不合的軌不再同時得到 `NoBinding`）；登記的曲線種類底下放片段＝`WrongType`（之前沒有任何告知）。`WriteTracks` 改成 `WriteTracks<Body>`，writer 直接拿到軌的內容（第四輪 S6、N3）。
17. **讀哪個種類要登記，片段的種類也是**（重建後的純淨審查 S1，主會話判要修；HANDOFF `v8-arch-gyo2-cutscene-rebuild-review`）：`TimelineKinds` 從「名字 → 值型別」改成「名字 → 軌的形狀」（`Timeline::TrackShape`），新的公開口 `AddTrackWriter<Body, &System>(setup, 名字)`（加寫軌的 System 並登記它的種類，一次做完；`RegisterTimelineKind` 與 `timeline_model` 都走它）與 `RegisterTrackReader<Body>(setup, 名字)`（只登記）。讀 `TimelineSegment` 播片段的一方（產品的音效）也要登記自己的種類名，否則那條軌會有 `UnknownKind`（只是告知，Message 照發）。宣告第 5.5 節只寫了曲線種類的登記口，這是多出來的公開介面。`TrackBody`、`BodyOf`、`TrackShape` 放在 `timeline` Module 的 `Timeline.hpp`，和 `Track` 在一起（N4）。

## 3. Design Invariants 與 Replacement Criteria 的最終文字（要核准）

- timeline 頁的 **TL-1～TL-5**（新）：照 [timeline.zh-Hant.md](timeline.zh-Hant.md)〈Design Invariants〉。
- audio 頁：**DI 10** 補「起始偏移 o 的 voice 恰好貢獻 [start, min(start + clip frames − o, stop))」；**RC 2** 補「暫停與跳轉由使用者以 `Stop`＋帶偏移的 `Play` 模擬，混音器不長出 seek」；**RC 6** 補起始偏移的重驗。

## 4. 設計審查（Opus／high，唯讀）

報告：主 checkout `build/evidence/v8-arch-gyo2-cutscene/design-review-batches-1-4.md`（批 1～4）、`design-review-batch-5.md`（批 5）。批 1～4：blocker 1／should 3／nit 5，處理：

| id | 處理 |
|---|---|
| DR-1 blocker（換 timeline 後解參照舊的 raw pointer，可能 use-after-free） | 改：在播的片段記（軌、片段）索引，離開不讀 timeline；舊位址只比較；作者的 `shared_ptr` 另握 |
| DR-2 should（Loop 繞圈時片段內時刻跳回卻不通知） | 改：繞圈時離開再進入，`cause=Loop`；測試與突變 `wtl-loop-no-restart` |
| DR-3 should（離開分不出原因） | 改：`TimelineSegmentCause` |
| DR-4 should（告知散在兩處） | 改：`UnknownKind`、`WrongType`、`NoBinding` 集中到 `AdvanceTimelines`，種類的 System 只判 `NoTarget` |
| DR-5、DR-6 nit（Bevy 引用） | 改引用（宣告的同一處見第 2 節第 11 條） |
| DR-7 nit（`Place` 兩份） | 改：`Timeline::Place` |
| DR-8 nit（跳躍兩個入口、記憶在公開元件） | 文件寫明直接寫時刻＝Silent 跳躍；記憶留在公開元件（`UiRootState` 先例），註解寫明不是作者寫的 |
| DR-9 nit（播放語意在 core math） | 不改（宣告 5.1 核准）。**建議主會話在 HANDOFF 記搬家條件**：出現第三個使用者，或 math 又要加播放規則時，改成 library_only 的 `curve` Module |

批 5（`timeline_model`）：blocker 0／should 5／nit 1，處理：

| id | 處理 |
|---|---|
| DM-1 should（借用 `world_timeline` 的 `Detail`） | 改：`TimelineOf`、`TimelineSystemOptions` 公開（第 2 節第 12 條） |
| DM-2 should（節點的模型空間姿勢三份） | 交使用者（第 7 節第 4 件） |
| DM-3 should（播完或 Skip 後相機停在半路） | 改：最後一個片段結束後停在它的 end；測試「tm-end-held」、突變 `tm-end-not-held` |
| DM-4 should（節點＝綁定名） | 改：片段的選填欄位 `node`（第 2 節第 7 條）；突變 `tm-node-ignored`、`tc-node-not-written` |
| DM-5 should（載入失敗不告知；缺片段記成 NoTarget） | 改：`NoSource`；突變 `tm-failed-model-silent` |
| DM-6 nit（一直握著 Handle） | 頁面寫明（第 4.1 節）：播完仍要取樣終點，不放 |

### 4.1 純淨 Code Review（Fable 5.2／high，`cc53dabb6..580cb8814 -- engine tests`）

報告：主 checkout `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-580cb881.md`。blocker 0／should 15／nit 14。分類照「契約要補、誤用不補、逐欄細項不補」：

| id | 分類 | 處理 |
|---|---|---|
| S1 通用 `Segment` 帶 model 專屬欄位 | 改 | `node` 改成核心不讀的 `payload`（第 2 節第 7 條）；`clip` 照宣告第 5.2 節保留；`model.node` 的 `clip` 必填由 `timeline_model` 在使用時判（`NoSource`） |
| S2 資產引用沒走 `context.Reference`，播放時才用字串載入 | **交使用者（第 7 節第 5 件）** | `LoadContext::Reference<U>` 要 C++ 型別，函式庫層的 loader 不知道片段的 asset 是什麼型別；要讓 loader 宣告引用，得在 asset 那一側加「型別名的引用」或在 loader 加「種類 → 型別」的登記，動到 asset 的契約。格式不受影響（asset 欄位仍是 id），可以晚做 |
| S3 每幀用字串重新解析；判斷散兩處 | 不改 | 沒有量到的壓力（宣告第 9 節沒有效能的判定）；「先解析成計畫」是最佳化，要時另排。兩處的判斷是「回報」（`AdvanceTimelines`）與「跳過」（種類的 System），由 `wtl-unknown-kind-silent`、`wtl-no-binding-silent`、`wtl-wrong-type-written` 守回報那一邊 |
| S4 每幀無條件寫入；播完後永久佔著目標 | 改 | 只在值可能變了的時候寫，播完後實體回到作者手上。第一版用 `TimelineStatus::moved` 做，再審 B1 指出晚到的輸入寫不進去，改成 `TimelineWrites`（見第 4.2 節）。突變 `wtl-writes-while-still` |
| S5 world_timeline 綁死 camera／transform | **交使用者（第 7 節第 6 件）** | 宣告第 5.1 節核准 `world_timeline` 依賴 transform、camera 並內建 6 個種類；拆成膠水 Module（同 `timeline_model`）會推翻那一點 |
| S6 型別、列舉、字串表靠位置對齊 | 改（一部分） | `static_assert` 綁住 variant 的順序與 `ValueType`；`kTypes`／`kInterps` 的字串表照 `ValueType`／`Interp` 的值排，沒有再做配對表（讀寫的 round-trip 測試守） |
| S7 私有簿記在公開元件；用裸指標比身分 | 改（身分）／不改（位置） | 身分改比 `TimelineRef` 本身加 revision，拿掉位址比較與 `seenHeld`。記憶留在公開元件：`UiRootState` 先例，設計審查 DR-8 已判 |
| S8 跳轉兩條路；`Jump` 是帶旗標的 struct | 改 | `Jump`＝`variant<SeekTo, SkipToEnd>`；「直接寫時刻＝Silent 跳躍」是正式規則（DR-8），補測試與突變 `wtl-direct-write-not-jump` |
| S9 loop 被 Skip 後 finished，和「loop 不會 finished」矛盾 | 不改行為、改註解 | Skip 是作者的「現在結束」，是 loop 唯一的結束方式，宣告第 5.6 節寫 Skip 發 `TimelineFinished`。矛盾在註解：`Step::finished` 改寫成「Advance：只有 Clamp；Skip：兩種 wrap」 |
| S10 `AdvanceTimelines` 太長；原因由賦值順序決定；轉圈算式重寫 | 改 | `Step::wrapped` 由 `Advance` 回報（不再重算）；原因照 `Replace`＞`Jump`＞`Loop` 一次取一個、只離開一次；跳躍拆成 `ApplyJump`；突變 `tl-wrapped-not-reported` |
| S11 片段偵測是取樣、和標記不一致；兩個來源；重疊未定 | 不改、寫明 | 片段要回答「現在在播嗎」（音效的停與續），所以逐幀取樣；短於一幀的片段可能被跨過，要不漏的時點用標記。重疊允許（音效疊放），`timeline_model` 取在播的第一個。姿勢（取樣）與事件（`TimelineSegment`）規則不同是有意的。都寫進 timeline 頁 |
| S12 同名種類被靜默吞掉 | 不改 | Kernel 拒絕同名 System（`engine/ecs/kernel/src/Registry.cpp:591`），第二次登記同名種類是啟動錯誤，不是靜默 |
| S13 JSON 嚴格讀取的 helper 重複 | 不改（後續） | 把嚴格 reader 提到 json Module 是 json 的公開介面，超出本線範圍；建議主會話另排 |
| S14 測試 | 改（一部分） | 拿 `Model::CrossedEvents` 自己比自己的那案改成手寫期望值，timeline 的測試不再連 model；round-trip 改成逐欄、逐位元比較；標題改正。不改：harness 重複、全域 `Log()`、寫死的 id、一案驗多件（測試寫法，不是契約） |
| S15 duration 0：標記永遠不觸發卻會 finished | 改 | `Validate`：duration 0 的 timeline 帶標記＝`BadMarker`；突變 `tl-duration-zero-markers` |
| N1 手寫二分搜尋 | 不改 | core math 不依賴 `<algorithm>`（`Scalar.hpp` 的理由），`Keyframes.hpp` 的註解有寫 |
| N2 `WrapTime` 的 Clamp 不 clamp | 不改 | model 既有的語意（key 都在範圍內，不必改時刻），註解有寫；夾住時刻的是播放頭的 `Place` |
| N3 `CrossedInstants` 的形狀與位置 | 不改 | 從 model 搬來的既有邏輯，model 的 `ma-events-*` 守著；放在 core 是宣告第 5.1 節核准、搬家條件已記 HANDOFF（DR-9） |
| N4 `SmoothBetween` 的參數與死分支 | 不改 | 照 Godot 原式（`math_funcs.h:422-432`），保留逐行對照 |
| N5 codec 的零碎 | 改（一部分） | 版本錯誤的訊息用 `kSchema`／`kVersion`、pointer 改成單一；其餘不改 |
| N6 三個線性的 name→value 表 | 不改 | 表都很小，線性找最簡單 |
| N7 每次執行都配置 `crossed` | 改 | 放進 `Local` |
| N8 寫死的時間細節 | 不改 | 兩個時鐘是宣告 Q3 A 定的；`paused` 讀法照 world_time 的公開 Resource |
| N9 issue 代碼語義不準 | 不改 | `NoTarget` 的定義含「寫不進去」，`NoSource` 含「載入失敗」與「找不到名字」，都寫在列舉的註解 |
| N10 timeline_model 的零碎 | 不改 | 父鏈合成見 DM-2（交使用者）；Clamp 是片段的語意；預設用 binding 名是作者方便（§1-10） |
| N11 訊息的形狀 | 不改 | `entered`＋`cause` 已能分事件；標記帶名字是讀的一方方便 |
| N12 片段軌的種類沒人檢查 | 不改 | 片段軌沒有種類的登記表（宣告的設計：讀 `TimelineSegment` 或自己取樣） |
| N13 同一個 enum 三個名字 | 不改 | 別名是刻意共用一份規則（TL-3） |
| N14 audio 的零碎 | 不改 | 位置引數是既有寫法；`clipOffset`（frame）與 `Segment::offset`（秒）的單位各自寫在文件；呼叫者是產品批 |

### 4.2 純淨再審（Fable 5.2／high，`580cb8814..fe05e6cc9 -- engine tests`）

報告：主 checkout `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-fe05e6cc9.md`。blocker 1／should 8／nit 9。

| id | 分類 | 處理 |
|---|---|---|
| B1 `moved` 只看時間與換 timeline，晚到的輸入永遠寫不進去（S4 的修正帶來的退化） | 改 | 先重現：三個失敗的測試（Skip 之後才載完的 model、播完後才給的綁定、播完後才加的元件；`NoTarget` 只出現在有寫的幀）。修：拿掉 `moved`，寫軌的 System 用 `TimelineWrites` 記住上次成功寫入的（`generation`、時刻、實體），寫不進去就每幀重試、每幀回報。再補「綁定換到別的實體」的測試。突變 `wtl-failed-write-remembered`、`wtl-target-not-in-memo`、`tm-model-not-loaded-remembered`、`wtl-writes-while-still` |
| S1 「不動就不寫」是釘死在 Engine 的規則；暫停與播完是不同的決定 | 改（主會話判 B） | `TimelinePlayer::whilePaused`（預設 `Hold`）、`afterEnd`（預設 `Release`），預設值的源碼對照見第 2 節第 14 條；兩種選項在暫停（播放頭與時鐘）、播完、Skip 各有測試；突變 `wtl-pause-not-held`、`wtl-end-not-held`、`wtl-end-as-paused` |
| S2 整份複製再比較的寫回：沒有消費者、還有不一致 | 改 | 先問該不該存在：沒有 `Changed<TimelinePlayer>`／`Changed<TimelineStatus>` 的讀者，拿掉，改回就地修改（目標實體的變更偵測由 `TimelineWrites` 顧，不靠這個） |
| S3 `TimelineStatus` 裝了三種責任；外部的 `ready` 被當成記憶 | 改（一部分） | `ready` 不再當記憶，換 timeline 的判定改看私有的 `hadTimeline`；`moved` 拿掉。記憶仍留在同一個公開元件（`UiRootState` 先例，DR-8）；issue 不改成 Message（作者是輪詢狀態的用法） |
| S4 `issues` 兩種壽命 | 改 | 寫不進去就每幀重試、每幀回報：所有 issue 都是「問題還在就在」。限制：已經寫進去之後才出現的問題（實體後來少了元件），在靜止時不會再試、不回報 |
| S5 直接寫時刻靠影子值偵測、不走 `Seek` | 改（一部分） | 偵測到就照 `Timeline::Seek(t, Silent)` 處理（夾進範圍、清 `finished`）。寫成和上一幀相同的值看不出來，文件寫明要用 `Seek`。保留這條規則（DR-8 定為正式規則） |
| S6 `ValueType` 對應三份清單 | 改 | `TimelineValue` 與 `kValueTypeOf` 從 `CurveValues` 的 alternative 導出，一個來源 |
| S7 鍵改了、`kVersion` 沒動 | 不改 | **前提：沒有流通中的 v1 文件**——格式還沒發佈（本 PR 未合併），repo 裡的 `gyo.timeline` 文件只有本線的測試檔（`tests/common/timeline/contract/`、`TimelineModelTests.cpp` 裡的字串），都已照新鍵寫。`version` 1 從合併那一刻起才算數；之後改鍵就要升版 |
| S8 duration 0 拒絕標記的寫法與歸類 | 改（寫法）／不改（規則） | 提到迴圈外、獨立訊息與 detail `markers`。規則保留：上一輪審查 S15 指出「會 finished 但標記永遠不觸發」，拒收比較明確 |
| nit 1 `holds_alternative`＋`std::get` | 改 | `std::visit` 加 overloaded |
| nit 2 標記與 finished 寫兩次 | 改 | `Report(step)` |
| nit 3 `wrapped` 的平行計算；Skip 後的 Loop 停在 duration；回傳形狀 | 改（一部分） | `wrapped` 加 `to != from`（delta 0 不算繞圈）；回傳形狀不改 |
| nit 4 `ready`／`TimelineOf` 重複查；作者的取樣 System 要照抄 | 改 | 拿掉 `ready`／`moved` 的閘門；寫入的判斷收進 `TimelineWrites`，作者的 System 也用它 |
| nit 5 `!(a == b)` | —（隨 S2 拿掉） | |
| nit 6 相等一半在產品、一半在測試 | 改 | 拿掉 `Segment`、`Marker`、`Playhead` 的 `operator==`（engine 沒用到），相等全部留在測試，segment／marker 也逐位元比 |
| nit 7 測試缺：暫停、晚到的輸入 | 改 | 加暫停、晚到的 model／綁定／元件、綁定換實體 |
| nit 8 `CrossedInstants` 的規則測試放在 model | 不改（後續） | 規則測試搬到 math 的測試是 core 的測試結構，超出本線；建議另排 |
| nit 9 測試標籤、codec 的重複條件、include 順序 | 改（一部分） | codec 的條件先算成 bool、include 排序。標籤是突變 expect 的錨點（同 camera 測試的寫法），不改 |

### 4.3 純淨第三輪（Fable 5.2／high，`fe05e6cc9..9bfe9483f -- engine tests`）

報告：主 checkout `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-9bfe9483f.md`。blocker 1／should 6／nit 8。寫入的閘門連三輪出 blocker（第一輪 S4、第二輪 `moved` 的退化、第三輪 `TimelineWrites` 的壽命），這一輪先讀成熟實作再定結構：

- **Bevy**：只要動畫還在 `active_animations`，`animate_targets` 每幀對每個被驅動的實體取樣並 `commit_all`（`bevy_animation/src/lib.rs:1096-1120`、`:1262-1297`）；沒有「寫過就跳過」的記錄，要停只有 `stop()`（`:888-891`）。
- **Godot**：處理中的播放器每個 tick 都 `_process_animation`（`scene/animation/animation_mixer.cpp:1026-1033`）；`_blend_pre_process` 發現沒在播就關掉處理（`animation_player.cpp:306-310`）。它的 cache（`_update_caches`，`animation_mixer.cpp:662-1017`）只是「軌 → 物件」的對應，在結構變化時失效（節點移除 `:2404`、動畫庫改變 `:170`、停止時 `_clear_caches` `:586-599`），不是寫入備忘。
- **結論**：「寫不寫」在播放器那一層、看播放器的狀態決定，逐軌的備忘不該存在。

| id | 分類 | 處理 |
|---|---|---|
| B1 `TimelineWrites` 在 World 外、以（id, track）為鍵、不淘汰、會撞 | 改（結構） | 先重現：「同一實體重新插入播放器並 Skip，終點沒寫」寫成失敗的測試。拿掉 `TimelineWrites`、`generation`、`Holds`：推進的 System 算 `TimelineStatus::writing`（動了；或靜止而持有；或停下後還沒有一幀停著且沒有 issue），寫軌的 System 只在它為真時寫全部的軌。記憶在 `TimelineStatus::memory`，隨播放器生滅；綁定改了用 Kernel 的 `Changed<TimelineBindings>` 重來。model 還在載入改成 issue `Waiting`。突變 `wtl-release-never-settles`、`wtl-settles-with-issues`、`wtl-rebind-not-seen`、`tm-waiting-counted-written` |
| S1 每幀無條件 `Mut::Get()` | 改 | 定一條規則：timeline 的 System 只在值變了時寫元件（Kernel 的 `Mut::Get` 會標 changed，這就是公開元件的消費者；camera `CameraModule.cpp:69`、`:82`、visibility `VisibilityModule.cpp:65-67` 同寫法）。在副本上算、不同才寫回（第二輪 S2 拿掉它的理由「沒有消費者」不成立：Kernel 的變更偵測就是）。測試與突變 `wtl-still-marked-changed` |
| S2 寫軌的兩段式協定抄兩份 | 改 | `WriteTracks`（Template Method）：找綁定、判 `writing`、記 issue 都在裡面，寫軌的 System 只給「寫一條軌，回傳成功或 issue」 |
| S3 `wasRunning` 兩種讀法；`ready` 與 `hadTimeline` 恆等 | 改 | 記憶收進 `TimelineStatus::Memory`；`ran`（上一幀在跑）與 `stopped`（這一幀推進後停著）分開；`hadTimeline` 拿掉；對外只有 `ready`、`writing`、`issues` |
| S4 issue 的存續規則不一致 | 改 | 任何 issue 都讓放手的播放器繼續寫，所以問題還在就每幀都在；資料的 issue（`UnknownKind`、`WrongType`）每幀判。限制寫明：寫好、停下後才出現的問題不再試（同 Godot 只在結構變化時失效） |
| S5 `kValueTypeOf` 放在 World 端、`+1` 兩份 | 改 | `Timeline::CurveValue`、`kValueTypeFor`、`ValueTypeAt` 移到 `Timeline.hpp`，`ValueTypeOf` 也用 `ValueTypeAt`；World 端只留別名 |
| S6 `speed == 0` 不受 whilePaused／afterEnd 管 | 改 | 「在跑」＝時鐘走、沒暫停、速度不為 0；速度 0 歸 `whilePaused`。測試與突變 `wtl-speed-zero-runs` |
| N1 `wrapped` 判輸入不判結果 | 改 | `wrapped`＝Loop 且時刻被放回範圍（`Place(to) != to`） |
| N2 `Overloaded` 第二份、deduction guide 多餘 | 改（一部分） | 拿掉 deduction guide；提到 Base 共用超出本線 |
| N3 `AlternativeIndex` 的寫法、include 順序 | 改 | 陣列加迴圈；include 排序 |
| N4 命名 | 改 | `generation`、`TimelineWrites` 隨 B1 拿掉；`Report` → `SendStep`；`otherSchema` → `schemaMismatch` |
| N5 `index` 重算 | 改 | 隨 `WriteTracks` 消失 |
| N6 `!(duration > 0.0F)` | 改 | `duration == 0.0F` |
| N7 測試手寫逐欄比較、新欄位不會察覺 | 改 | `Segment`、`Marker` 的 defaulted `==` 放回，測試用它；curve 仍逐位元比（math 型別沒有 `==`） |
| N8 測試 | 改（一部分） | 加：重建播放器後 Skip、速度 0、靜止不標 changed、播完後 seek 再寫。不改：helper 抽取、`SUBCASE` |

### 4.4 寫入閘門：修還是重建（交使用者；第四輪純淨審查後停手）

第四輪（Fable 5.2／high，`9bfe9483f..2ebb4d579 -- engine tests`，報告 `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-2ebb4d579.md`）：blocker 1／should 6／nit 6。B1 又落在「播放器靜止時寫不寫軌」的閘門：連續第四輪。照主會話的停止條件，`world_timeline`、`timeline_model` 的程式停在 `2ebb4d579`，不修，交使用者決定。

**(a) 每一輪 blocker 的根因**

| 輪 | 當時的做法 | 根因 |
|---|---|---|
| 1（純淨第一輪 S4，should） | 每幀無條件寫 | 「播完、暫停後要不要放手」被釘死成「永遠持有」，作者不能選 |
| 2（再審 B1） | `moved`：只在時刻變、跳、換 timeline 的幀寫 | 失效的來源只列了時間；晚到的輸入（model 載完、綁定、元件）永遠寫不進去 |
| 3（第三輪 B1） | 逐軌備忘 `TimelineWrites`（`Local`，鍵＝實體 id＋軌） | 狀態放在 World 外、鍵會撞、不淘汰（重放同一實體再 Skip，終點不寫） |
| 4（第四輪 B1） | 播放器的 `settled`：停下後有一幀「沒有 issue」才放手 | 把給作者看的 `issues` 當成重試訊號；任何一條永久的 issue（沒綁定、`UnknownKind`）讓整個播放器永遠在寫，Release 失效 |

共同的根因：每一輪都在逼近同一個前提——**「Release，但重試到全部寫進去才放手」**——卻每次只做了它的一部分（第 2 輪少了重試，第 3 輪狀態放錯地方，第 4 輪粒度與訊號混在一起）。

**(b) 這個前提在兩家都沒有（確認主會話的看法）**

- **Bevy**：只要動畫還在 `active_animations`，`animate_targets` 每幀都寫（`bevy_animation/src/lib.rs:1096-1120`、`:1262-1297`），暫停、播完都一樣，要停只有 `stop()`（`:888-891`）。實體缺元件時回報 `ComponentNotPresent`（`:501`）、下一幀照寫——它的「重試」只是「一直寫」的副作用。＝**全部 Hold**。
- **Godot**：處理中每個 tick 套用（`scene/animation/animation_mixer.cpp:1026-1033`），暫停或播完就關掉處理（`animation_player.cpp:651-653`、`:363-364`、`:306-310`）；解析不到的軌只發警告、跳過（`animation_mixer.cpp:736`），要等 cache 在結構變化時失效才重解析（`:2404`、`:170`、`:586-599`）。停了之後不會為了晚到的東西再寫。＝**Release、不重試**。
- 兩家都沒有「停下之後、為了晚到的輸入繼續重試，等全部成功再放手」。這是本線第二輪審查（晚到的 model）之後我自己加上的前提。

**(c) 拿掉這個前提（Hold＝每幀寫；Release＝停下那一幀寫完就不再寫，晚到的輸入不補）會丟掉什麼**

| 測試／行為 | 拿掉之後 |
|---|---|
| `TimelineModelTests`「a model that loads after the timeline was skipped to its end is still written at the end」 | 預設 `afterEnd = Release` 時不成立：Skip 時 model 還沒載完，相機停在原地。要嘛作者選 `Hold`，要嘛播放前確保 asset 已載入（見下） |
| `WorldTimelineTests`「a binding given after the end is written…」 | 不成立（播完才給的綁定不寫）；`NoBinding` 只在寫的幀出現 |
| `WorldTimelineTests`「a target that gets its component after the end is written; NoTarget lasts until then」 | 不成立 |
| `WorldTimelineTests`「a binding moved to another entity after the end writes the new entity」 | 可以保留：把「綁定改了」當成結構變化、重寫一次（同 Godot cache 失效），不需要重試 |
| `WorldTimelineTests`「a player put again on the same entity and skipped writes the end」 | 保留（Skip 那一幀是「動了」，會寫） |
| issue 碼 `Waiting` | 不再是控制訊號；可以留作診斷或拿掉 |
| 「靜止而放手的播放器不標 changed」 | 保留，而且不再被別條軌的 issue 破壞（第四輪 B1 消失） |

**預設值要不要改**：

- 拿掉前提後，`afterEnd = Release` 的風險是「asset 還沒載完就播完或被 Skip」。對策有兩種，都不在寫入閘門裡：
  1. **產品在播放前等 asset 載完**（`TimelineStatus::ready` 之外也看 model 的狀態），或
  2. **第 7 節第 5 件（S2）選 A**：讓 `TimelineLoader` 宣告片段的 asset 引用，timeline 的 asset 就會等它的依賴都載完才算好（asset 的 `WithDependencies`），播放器在那之前不前進——晚到的 model 這個情況在源頭消失。（**更正，2026-12-04**：宣告引用不會讓播放器等，`AssetView::Get` 只看 asset 自己；要等是產品問 `Ready` 之後做的。見第 7 節第 7 件 (二)。）
- 若不做上面兩者，預設改成 `afterEnd = Hold`（照 Bevy）可以避開，但過場結束後控制權不會自動交回遊戲，作者要自己移除播放器或改成 `Release`。
- `whilePaused = Hold` 不受影響（Hold 本來就每幀寫）。

**選項**（交使用者）：

- **A：修**（保留前提，照第四輪審查的建議）：`Memory` 放逐軌的 pending 索引；writer 回傳明確的三態（寫了／不屬於我／之後再試）加上可選的 issue；非動、非持有的幀只對 pending 的軌呼叫；`UnknownKind`、`WrongType` 不進 pending；寫入的決策收成一個狀態 enum 加一個可單測的轉移函式（第四輪 S1）。估 4～6 小時（未量）；寫入閘門會比兩家都複雜。
- **B：重建成兩家的形**（拿掉前提）：Hold＝每幀寫（Bevy），Release＝停下那一幀寫完就不再寫、晚到的輸入不補（Godot），綁定改了算結構變化、重寫一次。丟掉上表三個測試（改寫成「Release 不補、Hold 會補」），`settled`／`stopped`／`Waiting` 的控制用途拿掉。晚到的 asset 交給 asset 那一層（上面的對策 1 或 2）。估 2～3 小時（未量）。
- **卡片推薦 B**：兩家成熟實作都是這兩種之一；重試是 asset 載入的問題，該在 asset 那一層解決（S2 A），不該讓寫入閘門承擔。

**結案（2026-12-04）：重建**。使用者選 B（原話「B，用Fable來跑。並同時參考其他家的實作。」；HANDOFF `v8-arch-gyo2-cutscene-rebuild-b`）。這一輪的實作者是 Fable 5.2／high（使用者核准的一次例外，只限本卡），之後的純淨 Code Review 由主會話改用 Opus。上面 (a)(b)(c) 與選項是停手時交出去的材料，照原樣留著；下面是重建實際做的。

**(d) 重建後的寫入判斷**（`TimelinePlayer.hpp` 的 `ActivityOf`、`WritesTracks`，都是 constexpr 的純函式，`WorldTimelineTests.cpp` 逐格測）

| 播放頭在做什麼（`TimelineActivity`） | 寫不寫 | 出處 |
|---|---|---|
| `Idle`：沒有 timeline | 不寫 | — |
| `Playing`：時鐘在走、沒暫停、速度不是 0、還沒播完 | 每幀 | 三家都一樣 |
| `Paused`／`Ended`，持有（`Hold`） | 每幀 | Bevy `bevy_animation/src/lib.rs:1096-1120`、`:1262-1297`；只有 `stop()` 移除 `:888-891` |
| `Paused`／`Ended`，放手（`Release`） | 只在有變化的那一幀（播放頭到了新地方、換了 timeline、`TimelineBindings` 改了）；之後不寫、不補 | Godot `scene/animation/animation_player.cpp:651-653`、`:363-364`、`:306-310` |

拿掉的：`Memory` 的 `stopped`、`settled`，以及「上一幀的 `writing`＋`issues` 讀回來當重試訊號」的跨幀握手。「沒在動」只剩一個定義（`running`），片段的進出與寫入判斷共用。`issues` 只是告知。

**(e) 第三家：Unity Timeline（本機無源碼）**。`~/Code/GitHome` 沒有 `com.unity.timeline`；改讀公開鏡像 `needle-mirror/com.unity.timeline`（1.8.13）與 `Unity-Technologies/UnityCsReference`（2026-12-04 讀的 master，行號以當時為準）。`PlayableDirector` 的本體是原生程式、沒有公開源碼，那一段只有官方文件。

| | 播完之後 | 暫停 | 沒寫成的會不會補 |
|---|---|---|---|
| Bevy | 一直寫（等於 Hold），`stop()` 才放 | 一直寫，只跳過事件（`lib.rs:1235`） | 每幀都寫，所以下一幀就寫到；沒有另外的重試 |
| Godot | 寫完最後一幀就停止處理（Release） | `pause()` 立刻停止處理 | 不補；解析不到的軌只警告（`animation_mixer.cpp:736`），cache 在結構變化時才失效（`:2404`、`:586-599`） |
| Unity | 作者選：`DirectorWrapMode.Hold`（保持最後一幀）或 `None`（不再播）（`Modules/Director/ScriptBindings/PlayableDirector.bindings.cs:56-61`；語意只有官方文件 `ScriptReference/Playables.DirectorWrapMode`）。個別軌另有播完後的狀態：`ActivationTrack.PostPlaybackState`（`Active`／`Inactive`／`Revert`／`LeaveAsIs`，預設 `LeaveAsIs`；`Runtime/Activation/ActivationTrack.cs:17`、`:23-44`），在 graph 銷毀時套用一次（`ActivationMixerPlayable.cs:24-44`） | `Pause()` 停止 graph 的時間（`PlayableDirector.bindings.cs:150-151` 的說明） | 不補：建 graph 時 clip 是 null 就得到 `Playable.Null`（`Runtime/Audio/AudioPlayableAsset.cs:88-91`、`Runtime/Animation/AnimationPlayableAsset.cs:225-228`），要 `RebuildGraph()` 才重來（`PlayableDirector.bindings.cs:154-159`） |

三家都沒有「停下之後為了晚到的輸入重試」。Unity 和我們一樣把「播完持不持有」交給作者；我們的 `whilePaused`／`afterEnd` 多了暫停那一個選項（Bevy 與 Godot 在暫停上不同）。

**(f) 改寫的測試**（AGENTS §2-5；逐條的「原本守什麼、現在誰守」在 dev_log）

停手時估三個，實際改寫判定的是兩個：

| 原測試 | 原本守的性質 | 改寫後 |
|---|---|---|
| `TimelineModelTests`「a model that loads after the timeline was skipped to its end is still written at the end」 | Skip 之後才載完的 model，終點的姿勢仍寫得進去 | 同一案分 `Hold`／`Release`：`Hold` 用同一個判定守原性質（`[tm-late-model]`）；`Release` 守新性質「不補」（`[tm-release-no-retry]`），`Waiting` 仍看得到 |
| `WorldTimelineTests`「a target that gets its component after the end is written; NoTarget lasts until then」 | 播完後才加的元件寫得進去；在那之前 `NoTarget` 一直看得到 | 分 `Hold`／`Release`：`Hold` 守原性質（`[wtl-hold-late-target]`）；`Release` 守「不補」（`[wtl-release-no-retry]`）；`NoTarget` 看得到由 `[wtl-no-target-shown]`、`[wtl-issue-kept]` 守 |
| `WorldTimelineTests`「a binding given after the end is written, and its missing-binding issue lasts until then」 | 播完後才給的綁定寫得進去；在那之前 `NoBinding` 看得到 | **判定沒有變**：照決定「換綁定算結構變更」，給綁定就是 `TimelineBindings` 改了，會寫一次。原判定全部保留，另加一個「只寫一次、不因此變成持有」（`[wtl-rebound-once]`）。停手時我把這一案算成「不成立」是錯的 |

新加：`[wtl-release-with-issue]`（第四輪 B1 的情境：一條好軌＋一條沒綁定的軌＋`Release`，播完後不再寫、狀態不再被標成 changed）、`[wtl-playing-writes]`（在播時每幀寫，沒有時間經過的幀也寫）、`ActivityOf`／`WritesTracks` 的逐格表、`[wtl-one-issue-a-track]`、`[wtl-segments-under-curve-kind]`。

**(g) 第四輪的 should 與 nit**（停手時沒處理，這次一起）

| 項 | 處理 |
|---|---|
| B1 | 重建後消失：issue 不再是控制訊號；`[wtl-release-with-issue]` 守 |
| S1 隱性的 state machine | 改：`TimelineActivity` ＋ 純函式 `ActivityOf`、`WritesTracks`，單獨測 |
| S2 整份 copy 再比較、兩個元件的寫回條件不對稱 | 改一半：`TimelinePlayer` 加 defaulted `==`，兩邊都整份比較。「不同才寫」做成 `Kernel::Mut` 的機制（Bevy 的 `set_if_neq`）是 Kernel 介面的變更，不在本線；每幀的複製成本沒量過。轉主會話 |
| S3 `Memory` 在公開元件裡 | 改一半：`writing`、`issues` 不再被讀回當記憶；`Memory` 少了兩欄。沒搬成私有元件：`World::Insert` 不給 initial value，型別私有的元件測試與直接組實體的程式放不進去。`activity` 是狀態機的狀態，推進的 System 讀自己上一幀的答案來判「timeline 來了或走了」，寫在欄位的註解裡 |
| S4 `Segment`／`Marker` 的 `==` 只有測試在用 | 改：production 的 `==` 拿掉，測試恢復自己的逐 bit 比較（round trip 要連 `-0` 都一樣） |
| S5 測試的判定比聲稱的弱 | 改：`[tm-waiting-issue]` 檢查 code；`changed` 改成三個欄位；補「好軌＋壞軌＋`Release`」 |
| S6 同一條軌的檢查拆在兩個 System、規則不一致 | 改：一條軌最多一個 issue（`WriteTracks<Body>` 只處理內容是 `Body` 的軌）；`ApplyKind` 不再自己判型別、靜默略過 |
| N1 別名重複 | 改：`TimelineValue`、`kValueTypeOf` 拿掉，直接用 `Timeline::CurveValue`、`Timeline::kValueTypeFor` |
| N2 `ValueTypeAt` 公開了表示法 | 改：搬進 `Detail`；`AlternativeOf` 的成員統一成 `kSame`／`kCount`／`kIndex` |
| N3 `WriteTracks` 的 `F` 沒有約束 | 改：concept `TrackBody`、`TrackWriter`；`nullopt` 只表示「寫了」 |
| N4 `step.wrapped` 由浮點不等式推出 | 不改：審查自己標信心中低，`AdvanceTimelines` 的路徑上不會發生；這是第三輪照審查改成「以結果判斷」的寫法 |
| N5 小冗餘 | 重建後消失 |
| N6 `whilePaused` 的名字比範圍窄 | 改：`TimelineActivity::Paused` 定義成「沒在跑也沒播完」，`whilePaused` 對應它 |
| 範圍外兩件（`FollowState::models` 只增不減；每個種類的 System 每幀比字串、都拿 `Write<TimelineStatus>` 不能並行） | 不在本線，轉主會話 |

**(h) 規則對照**：該抓到的是 `copy-mature-solutions-first`（連修多輪仍有洞時先查別家、找自己多加的前提）與 AGENTS §2-2（先問「它該不該存在」）。實際：第三輪由主會話提醒才去讀兩家，第四輪由主會話的停止條件停下，最後由使用者決定重建。

**(i) 重建後的純淨審查**（Opus／high，作者是 Fable 所以審查換模型；`2ebb4d579..cb32c3810`，報告 `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-cb32c3810-opus.md`）：blocker 1／should 3／nit 7。主會話的判定在 HANDOFF `v8-arch-gyo2-cutscene-rebuild-review`；修完不再開再審。

| 項 | 處理 |
|---|---|
| B1 `Release`＋Skip 時 model 還在 `Waiting`，終點的姿勢永遠寫不進去 | **不改程式**（主會話判）：這就是交使用者決定的「素材晚到」（第 7 節第 7 件；使用者的前提是過場自己的素材在開始播之前就載好，這個情境不會發生）；審查提的替代案「`Waiting` 時重試」正是四輪失敗的那個前提。審查的兩點佐證補進第 7 件 |
| S1 `TimelineKinds` 只認得曲線種類 | 改：記軌的形狀；`DataIssue` 對兩種內容一視同仁（第 2 節第 17 條）。寫軌的 System 一律經 `AddTrackWriter` 加進 World（同時登記），所以直接用 `WriteTracks` 的曲線不會被誤報；只讀 Message 的一方用 `RegisterTrackReader`。第一版是「System 另外登記」，突變 `tm-reader-not-registered` 存活（寫軌的 System 自己會蓋掉那條軌的 issue，拿掉登記看不出差別），才收成一個入口 |
| S2 每幀都寫的播放器有持續的 issue 時，狀態每幀被標成 changed | 改：審查給了兩個做法，採第二個——推進的 System 不清空、每個 System 只在它那條軌的結果和記著的不同時才改（`TimelineStatus::IssueOf`／`SetIssue`）。不用暫存區與收尾的 System（少一個 System 與它的排序），順帶讓 `issues` 照軌排序（N7）。主會話轉來的寫法是第一個（暫存＋收尾點比較）；兩者守的性質相同，這是卡片的判斷。`[wtl-hold-with-issue]` 守；突變 `wtl-issues-restarted-every-write` 把舊行為放回去會被它殺掉 |
| S3 `activity` 兼任推進的記憶 | 改：`Memory::hadTimeline`；`Ready()` 只是查詢 |
| N1 `WritesTracks` 的測試和實作公式一樣 | 改：`Paused`／`Ended` 的 16 列寫死的期望表 |
| N2 測試沿用之前拿到的元件參考 | 改：每次斷言前重新 `Get` |
| N3 `==` 的政策不一致（`Segment`／`Marker` 拿掉、`TimelinePlayer` 加上） | 改一半：production 仍不加只有測試用的 `==`（第四輪 S4 的判定；`TimelinePlayer` 的 `==` 是 production 用來「不同才寫回」的）。審查擔心的「加欄位時手寫比較靜默漏比」用 structured bindings 解決：欄位數變了測試就不能編譯 |
| N4 `TrackBody`／`BodyOf` 放在 world_timeline | 改：搬到 `Timeline.hpp` |
| N5 `WritesTracks`、`ActivityOf` 的參數寫法 | 不改：`WritesTracks` 同時收兩個持有選項，是因為「哪個狀態看哪個選項」正是這個函式要回答、期望表要測的事，讓呼叫端先選就把判斷搬出了純函式。`ActivityOf` 的三個 bool 只有一個 production 呼叫處；換成 struct 多一個型別，暫不做 |
| N6 `AdvanceTimelines` 職責太多 | 改：抽出 `TakeReplacement`（換 timeline 的偵測與記憶）與 `Conclude`（activity、writing、issues） |
| N7 多個 System 寫 issue 的先後沒有定義 | 改：`SetIssue` 照軌的索引插入，順序和排程無關（`[wtl-issues-by-track]`） |

純淨審查要重審的範圍見第 5 節。

## 5. 驗證

- **本機**（macOS 26.7.1，x86_64，`test` preset）：
  - `1bac9ecaa`（批 1～4）：完整建置無警告（`_deps` 以外），`ctest -L "cpu|shader"` 288／288 通過。
  - `c6c5ef867`（審查修正＋批 5）：完整建置，`ctest -L "cpu|shader"` 289／289 通過（多的一個是 `timeline_model.module`）。
  - `580cb8814`（批 5 審查修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過。
  - 第三輪修正之後（本次提交）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 28／28（`wtl-` 21、`tm-` 7）。B1 與 S6 先寫成失敗的測試再修；`tm-waiting-counted-written` 第一次存活，查出 late-model 那一案靠別的軌的 `NoBinding` 才通過，改用只有一條軌的 timeline 後 killed。
  - `9bfe9483f`（再審 S1）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 world_timeline 26／26（`wtl-` 19、`tm-` 7）；timeline 的檔案這一輪沒改。
  - `46f1ee92a`（純淨再審修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 23／23（`wtl-` 16、`tm-` 7）。B1 先寫成三個失敗的測試再修。
  - `fe05e6cc9`（純淨審查修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 20／20（`wtl-` 14、`tm-` 6）。model、audio 的檔案這一輪沒有改。
  - 寫入閘重建之後（2026-12-04，先 merge `gyo2` `c498bc3d4`）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 world_timeline 33／33（`wtl-` 26、`tm-` 7）、timeline 22／22，第一次就全殺；之後整理兩處（`moved` 的初值、issues 的分支）再重跑 find 在那一段的 5 條，5／5。第四輪 B1 在舊的閘（`2ebb4d579`）上以新測試重現（3 個斷言失敗），輸出在主 checkout `build/evidence/v8-arch-gyo2-cutscene/b1-repro-old-gate-2ebb4d579.md`。
  - 重建後的純淨審查（Opus）修正之後（2026-12-04）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 world_timeline 整份 35／36（存活的 `tm-reader-not-registered` 揭露「寫軌的 System 與登記可以不一致」，改成 `AddTrackWriter` 一個入口後退掉那一條，現在 35 條：`wtl-` 28、`tm-` 7）、timeline 整份 22／22；改成一個入口之後重跑 find 在改動處與 `timeline_model` 的 11 條，11／11。
- **突變**：
  - 各批相關的（新加的、find 在改動範圍的、殺它的測試被改的）：audio 3／3、model 15／15、timeline 20／20、world_timeline 18／18（`wtl-` 12、`tm-` 6，批 5 審查修正後重跑）。wrong_failure 三次（`wtl-runs-while-paused`、`tm-no-parent-chain`、`tm-clip-time-ignores-offset`）都是 expect 指到沒失敗的那一行；實際在前一行失敗，改指那一行後 killed。
  - **合併前的完整重跑**（D184，`c6c5ef867`，改動檔案上的全部既有突變）：model 36／36、audio 85／85、timeline 19／19、world_timeline 15／15；`config/modules.csv` 上的 6 條（authority、camera、entity_ids、orchestration、rollback、transform 各 1）5／6。沒殺的 `ei-not-default` 是 build_failed：`gyo2` 的 `net` 列預設帶上、又依賴 `entity_ids`，把 `entity_ids` 改成預設不帶時 configure 就失敗（`GyoUnitRegistry.cmake:192`）。本線沒動這兩列，這條突變在 `gyo2` 上已經過時，轉主會話。audio 的 `mutations-asan.json`、`mutations-tsan.json` 各 1 條要 sanitizer 建置，沒跑。
- **Linux**：沒有跑（本線都是 `cpu` 測試，沒有 Linux 專屬的程式）。
- **L1 三平台**：`c6c5ef867` 手動 dispatch（run 46929728046），linux-x64、windows-x64、macos-arm64 都 success；`580cb8814` 是 run 47058372991；`fe05e6cc9` 是 run 47062091653；`46f1ee92a` 是 run 47066089853；`9bfe9483f` 是 run 47067319660；`2ebb4d579`（第四輪審的版本）是 run 47071019609；重建後的 `cb32c3810` 是 run 47247429000（Opus 審的版本）；審查修正後的 head 另外 dispatch，run id 由卡片回報主會話。
- **純淨審查要重審的範圍**（重建之後）：（Opus 已審 `2ebb4d579..cb32c3810`；主會話判修完不再開再審）`git diff 2ebb4d579..HEAD -- engine/modules/timeline engine/modules/world_timeline engine/modules/timeline_model tests/common/timeline tests/common/world_timeline`（中間 merge 了 `gyo2`，所以用路徑限定；這幾個目錄 `gyo2` 那一側沒有改動）。
- **沒驗的**：重建後的行為只在本機與 L1 的 `cpu` 測試驗過，沒有產品在用（產品批等 S1）；Unity 的行為只讀了源碼與文件，沒有在 Unity 裡跑；asset 的 `Revision` 那一半熱重載只用換 `shared_ptr` 驗（同一段程式）；DR-1 的 use-after-free 沒在 AddressSanitizer 下重現過，修正是照程式邏輯拿掉解參照；FBX 相機的軸向慣例留給產品批。

## 6. 突變的數量（mutation README 第 8 條）

本線新加的突變：audio 2（`au-offset-*`）、timeline 22（`tl-` 16、`tc-` 6）、world_timeline 28（`wtl-`；重建時退 2 條、加 7 條，其審查後再加 2 條）、timeline_model 7（`tm-`），合計 59；改了 find 的既有突變：model 15、audio 1。新的 Design Invariants 是 TL-1～TL-5 五條（上限 25），audio 改 DI 10、RC 2、RC 6。超過的理由：timeline 這一頁同時是三個 Module（函式庫、World 端、膠水）的契約，突變多半守宣告第 10 節逐批的判定（每種錯誤碼、各插值、Seek 兩種、Skip 只發 on_skip、片段進出的每種原因）與第 3、4 節的規則，不是同一條 DI 的重複；每條的 `what` 寫了它抓、別條抓不到的錯。

## 7. 要使用者決定的

1. 第 2 節的 17 條（照現狀核准，或指出要改的；第 7 條在純淨審查後改成 `payload`；第 14 條的選項由主會話判 B，交核准的是預設值；第 15～17 條是 2026-12-04 重建與其審查帶來的）。
2. 第 3 節的最終文字。
3. 第 6 節超過上限的理由（新突變 59 條；重建前是 52 條）。
4. **DM-2**：要不要在 model 加一個公開函式（例：`Model::NodeModelSpace(nodes, pose, node)`，均勻縮放時精確），讓 IK 的 `FrameOf` 與 `timeline_model` 都呼叫它。A：加（動 model 的公開介面，宣告第 8 節列在「不碰」；要另開一批或在本 PR 補）／B：照現狀（同一套知識在 model 與 timeline_model 各一份，結果一致）。卡片推薦 A，另開一批：本 PR 不再擴大範圍。
5. **S2**（純淨審查）：片段的 asset 引用要不要讓 loader 經 `context.Reference` 宣告。A：另開一批，在 asset 那一側加「型別名的引用」或在 `TimelineLoader` 加「種類 → asset 型別」的登記（動 asset 的契約）／B：照現狀（播放時由讀片段的一方以 id 載入，`timeline_model` 已這樣做）。卡片推薦 A，另開一批；格式不受影響。A 的作用是讓場景的 `Ready` 群組自己帶上過場素材（過場素材隨它所在的場景載入，產品等下一個場景的 `Ready`；第 7 件 (二)），不是讓播放器等。**已定 A**（2026-12-04，同第 7 件 7b）：另開一批 `v8-arch-gyo2-asset-loader-deps`。
6. **S5**（純淨審查）：內建 6 個種類要不要從 `world_timeline` 拆到膠水 Module（`timeline_transform`、`timeline_camera`，同 `timeline_model`），讓 `world_timeline` 不依賴 transform、camera。A：拆（推翻宣告第 5.1 節）／B：照宣告。卡片推薦 B：transform 與 camera 是每個 3D 產品都帶的 Module（`default=yes`），過場最常寫的就是它們；`timeline_model` 拆出去是因為 model 是 `library_only`、不是每個產品都有。
7. **素材晚到：過場素材隨它所在的場景載入，Skip 等下一個場景載完**（2026-12-04 使用者定；**7a 已定 B、7b 已定 A、7c 撤回、「開播前誰保證」撤回**。同日前提更正兩次，照第二次的前提改寫。這一件只改文件，程式沒動）。

   **使用者的話與前提**
   - 決定：「用Cod的解法，動畫是等加載完成之後才能跳過。」和先前三個候選的關係（主會話判）：(1) 開播前素材到齊就是前提本身、(2) 的宣告就是 7b、(3) 不需要。
   - 前提更正（HANDOFF `v8-arch-gyo2-cutscene-premise-next-level`）：對 7c 的前提「？？？？你先看看你的前提」；被問「載完＝下一個關卡載完？」時「那不然呢？我加載了個啥？」
   - 前提再更正（HANDOFF `v8-arch-gyo2-cutscene-assets-follow-scene`）：對「開始播之前誰保證過場自己的素材到齊」這一問，「「過場自己的素材已經到齊」這個是上一個場景的過場需要載入的呀。這是個循環。」；看完各家對照後「可以，轉給主會話」。
   - 現在的前提（CoD 的做法；「場景」就是先前寫的「關卡」）：
     1. 過場素材屬於它所在的場景，跟著那個場景一起載入（遞迴：場景 → 過場的 timeline → 片段指的 asset）。所以開始播的時候它已經載好。
     2. 背景在載的是過場之後要進的場景，過場用來蓋住這段載入。
     3. 「載完才能跳過」的「載完」＝下一個場景載完，其中包含下一個場景裡要播的過場的素材。
     4. 起點（遊戲啟動後的第一段）由啟動的載入畫面處理，也就是產品第一次等 `Ready`；不需要新機制。
   - 例：大廳按出發 → 播出發過場 A（A 的素材在大廳時已經載好），背景載戰場；「戰場載完」＝戰場＋戰場結束時要播的撤離過場 B 的素材；撤離時播 B，背景載大廳……
   - 本件前幾版（`3552e3004`、`32d0b213d`、`5c623a72c`）把「載完」讀成「過場自己用到的素材載完」，並寫「過場邊載邊播自己的素材」。**不成立**，已改掉。主會話先前記的 `-cutscene-late-asset-cod` 也以新的一列為準。
   - 之後兩版（`5d4d45b49`、`d53b87210`）把「開始播」寫成另一件事——產品在把 timeline 交給播放器之前另外確認一次——並把「誰保證」列成待確認。這一問**撤回**（下面「跟著要確認的」第 2 點），這一版改掉。

   **照這個前提，是一件事：產品等下一個場景的 `Ready`**

   | | 要到齊的是什麼 | 什麼時候問 | 誰決定 |
   |---|---|---|---|
   | Skip（也就是換場景） | 下一個場景的 `Ready` 群組：場景自己的素材，加上那個場景裡要播的過場的素材（timeline，和它的片段指的 asset） | 顯示「按鍵跳過」、呼叫 `Skip()` 之前 | 產品 |
   | 開始播 | 不另外問。過場素材在它所在的場景的群組裡；那個群組在上一段過場期間（起點是啟動的載入畫面）已經等到 `complete` | — | — |

   查詢是 `AssetView::Ready(handles).complete`（`AssetView.hpp:69-87`、`:163-165`）。「開始播之前誰保證」和 7a 是同一件事：沒有第二個查詢點，播放器也不確認。

   **現況（程式是 `dd457a879` 的內容）**
   - `Skip()` 沒有條件：它只記下 `jump`（`TimelinePlayer.hpp:116`），`AdvanceTimelines` 下一次執行就跳（`WorldTimelineModule.cpp:161-165`）。照 7a 不改。
   - 播放器不等片段的素材：timeline 自己 `Loaded` 就開始播（`WorldTimelineModule.cpp:322`；`AssetView::Get` 只看 asset 自己，`AssetView.cpp:61-67`）。照前提不用它等：過場素材在所在場景的群組裡，產品等那個群組的時候已經確認過。
   - 場景的 `Ready` 群組現在不會自己帶上過場素材，缺兩層引用：
     - 過場 → 片段的素材：timeline 的 loader 不宣告片段指的 asset（`TimelineLoader.hpp:5-7`）；`timeline_model` 是播到那個片段才第一次要求 model（`TimelineModelModule.cpp:35-41`、`:89`）。
     - 場景 → 過場的 timeline：`engine/modules` 裡會宣告引用的 loader 只有四個（UI 文件 `UiDocumentLoader.cpp:20`、`:51`；material `MaterialLoader.cpp:71`、`:107`；voxel map `VoxelMapLoaders.cpp:39`；FBX `FbxLoader.cpp:101`），沒有一個指向 timeline。
     - 所以現在要到齊，產品得自己把過場的 timeline 和片段指的 asset 一個個要求、放進群組。
   - loader 宣告的引用由 store 自動要求並握住（`AssetStore.cpp:1022-1056`）。差的是上面兩層的宣告，都由 7b 那一批補。

   **(一) 7a「不能 Skip」放哪一層——已定 B**

   - **決定**（2026-12-04，使用者回答 side chat，原話「照建議」；HANDOFF `v8-arch-gyo2-cutscene-7a-engine-answers`）：Engine 只回答「到齊了沒」（`AssetView::Ready`），什麼時候顯示跳過、什麼時候呼叫 `Skip()` 由產品決定；播放器不改。比過、沒選的是 A（播放器拒絕 Skip）。
   - **理由（前提更正後改寫，決定不變）**：產品要等的是下一個場景的 `Ready` 群組，群組本來就含那個場景的過場素材。播放器不認得下一個場景，沒辦法替產品判斷。「開始播之前誰保證」也是這同一件事，沒有另一個要播放器或產品回答的問題。
   - 仍然成立的旁證：
     - 三家的跳轉都沒有條件，「到齊了沒」都由載入層回答。
       - **Bevy**（主）：`set_seek_time`、`seek_to`（`bevy_animation/src/lib.rs:713-728`）；`AssetServer::is_loaded_with_dependencies`（`bevy_asset/src/server/mod.rs:1163`；本身、依賴、遞迴依賴三個都 `Loaded` 才算，`:1160-1171`）、`recursive_dependency_load_state`（`:1140`）、`AssetEvent::LoadedWithDependencies`（`bevy_asset/src/event.rs:60`）；要不要等是用的人的程式在判（`examples/animation/animated_mesh_control.rs:104`、`examples/large_scenes/zero_day/src/main.rs:408`）。
       - **Godot**：`AnimationPlayer::seek` 不看資源的狀態（`scene/animation/animation_player.cpp:674-714`）；`ResourceLoader::load_threaded_get_status`（`core/io/resource_loader.cpp:887`，狀態在 `core/io/resource_loader.h:122-125`）。
       - **Unity**：**本機無源碼**。公開鏡像 `Unity-Technologies/UnityCsReference`（2026-12-04 的 master）裡 `PlayableDirector.time` 是沒有條件的 setter（`Modules/Director/ScriptBindings/PlayableDirector.bindings.cs:131`）；native 那一側看不到。
       - CoD 沒有源碼可對；依據是使用者說的做法。
     - UI 在按鍵之前就要知道顯不顯示提示，所以查詢無論如何都要有。
     - 播放器拒絕 Skip 多出來的只有防誤用的守衛（AGENTS §3）。
   - **作廢的敘述**（照舊前提寫的）：A 的做法寫成「timeline 的依賴還沒 Complete 就不跳」、「`Seek` 與手做的 timeline 蓋不全」、A 的膠水量（5 個測試、4 條突變）、「載完算到哪裡是卡片的推測」。更正後不是推測：要等的就是下一個場景。

   **(二) 7b loader 宣告引用——已定 A，理由改寫**

   - **決定**（2026-12-04，使用者回答 side chat，原話「照建議」；HANDOFF `v8-arch-gyo2-cutscene-7b-loader-deps`）：另開一批 `v8-arch-gyo2-asset-loader-deps`（代號主會話定，已列進批次表〈機制層總覽〉，還沒開卡），讓 `TimelineLoader` 宣告片段的引用；不放進 #416，#416 本身 0 行程式。**那一批合併之前，產品自己列。** 比過、沒選的是 B（不做，一直由產品自己列）與 C（`timeline` 只加一個列出片段素材的純函式）。
   - **理由（前提再更正後改寫，決定不變）**：**過場素材隨它所在的場景載入，產品等下一個場景的 `Ready`**。loader 宣告引用，是讓那個群組自己帶上過場素材，產品不用另外列。
     - 要兩層引用都宣告，群組才會遞迴到片段的素材：「場景 → 過場的 timeline」與「過場的 timeline → 片段指的 asset」。7b 原本只有後一層；前一層併進同一批 `v8-arch-gyo2-asset-loader-deps`（主會話定，批次表已改；關卡格式由那一批與產品批定）。
     - 宣告之後，store 自動要求並握住；`Ready({下一個場景的 Handle}).complete` 就包含「那個場景的過場素材到齊了」。
     - 宣告不會讓播放器等，也不需要它等：`AssetView::Get` 只看 asset 自己是不是 `Loaded`（`AssetView.cpp:61-67`），播放器用的就是它（`WorldTimelineModule.cpp:322`）。先前 (2) 那一列寫「timeline 要等依賴都載完才算好」不準確，以這裡為準。
     - 各家都由載入層宣告引用、跟著場景載入（side chat 本地核對，主會話轉述）：Bevy `is_loaded_with_dependencies` 要本身與遞迴依賴都 `Loaded`（`bevy_asset/src/server/mod.rs:1160-1171`）；Godot 場景檔的 `[ext_resource]` 隨場景解析載入（`scene/resources/resource_format_text.cpp:128-150`）；Unity 是序列化的引用。卡片對過 Bevy 與 Godot 這兩處，行號與內容對得上。
     - 主會話轉述的另一句是「四家都沒有讓播放器確認素材」。卡片照實補一點：Bevy 的播放器在 clip 自己還沒載到時不推進（`bevy_animation/src/lib.rs:1071-1076`），它看的只是 clip 這一個 asset，不看依賴；Unity 與 CoD 這一句卡片沒有源碼可對。
     - 先前引的 Bevy `LoadContext::load`（`bevy_asset/src/loader.rs:735`、`:672`）：`:735` 是 `LoadContext::load`；`:672` 是同檔取帶 label 的 Handle 時記進 `dependencies` 的那一行，`load` 自己經 `load_builder` 記依賴的那一段卡片沒有追。
   - **作廢的理由**：
     - 第一版的「為了回答這一段過場 Skip 的到齊了沒」「要有人在 Skip 之前把整份 timeline 指的 asset 要求一遍」：Skip 等的是下一個場景，不是正在播的這一段過場的素材。
     - 上一版的「為了在開始播之前用 `Ready({timeline 的 Handle})` 另外確認一次」「產品這時才把 timeline 交給播放器（或才解除暫停）」：沒有這個另外的確認點。
   - `timeline_model` 不用改：開始播的時候 model 已經被握住（那一批之後是依賴的邊，之前是產品自己的 Handle），是同一個 life，它第一次要求的那一幀就讀得到（`AssetView.cpp:38-45`）。這一點是照程式讀的，沒跑過，列在那一批的測試裡。
   - 那一批合併之前「產品自己列」的內容：載一個場景時，把那個場景要播的過場的 timeline 也 `Load`，走一遍它的片段、照種類 `Load`，這些 Handle 都放進場景的 `Ready` 群組一起等（片段要等 timeline 自己 `Loaded` 才讀得到，所以分兩步進群組）。約 20～30 行（先前的估計，沒有重估），產品要知道「種類 → asset 型別」（`model.node` → `Model::ModelData`）。作者手做的 timeline（`shared_ptr`）不經 loader，一直走這條路。

   **(三) 晚到的不對稱（timeline 有 `Replace`、片段的 model 沒有補寫）——不用處理；7c 撤回**

   - 照前提，過場素材跟著它所在的場景載入，開始播的時候已經到齊。播的期間、Skip 的那一幀、自然播完，都不會遇到 `Waiting`。寫入端不補，`Release` 的定義不變（第 2 節第 15 條）。
   - **7c 撤回**（使用者：「？？？？你先看看你的前提」）。7c 問的是「自然播完時素材還沒到怎麼辦」，它的前提是「過場邊載邊播自己的素材」；前提不成立，這個情況不會發生。先前在這裡寫的兩種補法（到齊後 `Seek` 到終點一次、那個播放器用 `afterEnd = Hold`）跟著拿掉。
   - 照實留一句：產品沒有把過場素材放進場景的群組就開始播，行為是現在程式的樣子——那條軌是 `Waiting`，在播或持有的播放器等它載完的下一幀就寫，已經放手的不補（`[tm-release-no-retry]`）。Engine 告知，不補。

   **(四) 改動範圍、測試、突變的估計**

   | | #416（本 PR） | `v8-arch-gyo2-asset-loader-deps`（另開，還沒開卡；下面是卡片的估計，那一批的宣告為準） |
   |---|---|---|
   | 程式 | 0 行 | asset：`LoadContext` 加一個「用型別名宣告引用」的入口（`RecordId` 已經收型別名字串，`LoadContext.cpp:12-16`；現在公開的 `Reference<U>` 要 C++ 型別，`LoadContext.hpp:89-94`）。timeline：`TimelineLoader` 照「種類 → asset 型別名」的表宣告片段的引用；loader 可以帶狀態（`AssetStore.hpp:251`），表由產品在登記 loader 時給，格式 `gyo.timeline` 不變。world_timeline、timeline_model 不改。**另加「場景 → 過場的 timeline」那一層的宣告**（主會話併進這一批；關卡格式由這一批與產品批定，卡片沒有估） |
   | 文件 | 核准後：`timeline.zh-Hant.md` 第 4 節加一段「過場與素材」——過場素材隨它所在的場景載入；產品等下一個場景的 `Ready` 群組（含那個場景的過場素材），到齊後才顯示跳過。宣告已在修訂 3 | asset 宣告 5.17 補一句、`timeline.zh-Hant.md` 第 3 節、`TimelineLoader.hpp` 的說明 |
   | 測試 | 不變。`[tm-release-no-retry]` 留著 | 約 8 案：用型別名宣告的引用被記下；catalog 的型別不同＝`TypeMismatch`；表裡沒有的種類不宣告；timeline `Loaded` 而 model 未到時 `complete` 為假；model 到了 `complete` 為真；群組 `complete` 之後才開始播的 timeline，第一次寫的那一幀就沒有 `Waiting`，Skip 到終點時 `Release` 的播放器寫到終點姿勢；引用的 id 不在 catalog 時 `failures` 告知；沒有 loader 的型別算 skipped |
   | 突變 | 不變（59 條） | 估 6～8 條，照 D184 只跑相關的 |
   | Skip 等下一個場景 | Engine 沒有要加的：`Ready` 的群組查詢是 asset 既有的；本線不加測試 | — |
   | 沒定的 | — | loader 怎麼知道型別有兩個形：登記表（格式不變，卡片目前傾向）或檔案裡把型別寫在 asset id 旁邊（Godot 的 `[ext_resource type=…]`，`scene/resources/resource_format_text.cpp:128-172`；要動格式）。由那一批的宣告定 |

   這張表的案數與突變估計是併入「場景 → 過場的 timeline」那一層之前做的，沒有重估；那一層的範圍、測試、突變由那一批的宣告定。

   **要使用者決定的**：本件沒有待決定的。7a 已定 B、7b 已定 A、7c 撤回、「開播前誰保證」撤回。

   **前提更正後跟著要確認的（卡片不自己定，交主會話）**

   1. **「(1)(2)(3) 都沒採」這句紀錄**——主會話已判（2026-12-04）：更正後，(1) 開播前素材到齊就是前提本身、(2) 的宣告就是 7b、(3) 不需要。HANDOFF 的舊列不改寫，以 `v8-arch-gyo2-cutscene-premise-next-level` 為準。下面「先前的候選」的表保留原樣當紀錄。
   2. **誰保證「開始播之前自己的素材已經載好」**——**撤回**（2026-12-04，HANDOFF `v8-arch-gyo2-cutscene-assets-follow-scene`）。使用者：「「過場自己的素材已經到齊」這個是上一個場景的過場需要載入的呀。這是個循環。」；看完各家對照後「可以，轉給主會話」。
      - 先前列的兩個形都不選：A 產品問 `Ready` 之後才交給播放器；B 播放器在依賴 Complete 之前不前進（Bevy 對 clip 的形，`bevy_animation/src/lib.rs:1071-1076`）。
      - 前提：過場素材屬於它所在的場景，在上一段過場期間跟著那個場景遞迴載入。所以這一問和 7a 是同一件事——產品等下一個場景的 `Ready` 群組，群組本來就含那個場景的過場素材。起點由啟動的載入畫面處理（產品第一次等 `Ready`），不需要新機制。
      - 缺口：7b 只有「過場 → 片段的素材」那一層；「場景 → 過場的 timeline」那一層併進同一批 `v8-arch-gyo2-asset-loader-deps`（主會話定，批次表已改）。
   3. **產品批 `product-deploy-shot`**（宣告第 6.9 節）：第一個用例裡「下一個關卡」指什麼（第一期回大廳、第二期換 World；多人時後續的時間由 Match 決定）。宣告那一句這一版只改了「載完」的意思，做法留給產品批動工前定。——主會話已判（2026-12-04）：留給產品批的宣告定（等 S1），本卡不處理。
   4. **批次表〈機制層總覽〉對 `v8-arch-gyo2-asset-loader-deps` 的說明**——主會話已改（`gyo2` `cf6b40731`）：兩層（過場 → 片段的素材；場景／關卡 → 過場的 timeline），讓下一個場景的 `Ready` 群組遞迴含它的過場素材。卡片先前在這裡建議的寫法「開始播之前確認過場自己的素材」照的是上一次的前提，作廢。那個檔由主會話維護，卡片沒有改。

   **先前的候選（2026-12-04 稍早的提案；留作紀錄，其中的前提已被上面更正）**

   重建之後，預設 `afterEnd = Release` 的播放器在播完或被 Skip 的那一幀如果片段指的 asset（`model.node` 的 model）還沒載完，那條軌不會被寫，之後也不補（`Waiting` 留在 `issues`）。在播的期間晚到沒有問題（每幀寫）。三家怎麼避開：
   - **Bevy**：clip 還沒載入時播放器不前進（`advance_animations` 只在 `animation_clips.get(clip_handle)` 有值時才 `update`，`bevy_animation/src/lib.rs:1071-1076`）；寫的那一邊沒載入就跳過這一幀（`:1231-1233`）。也就是「引用的東西到了才開始走」。
   - **Godot**：動畫引用的資源是它的依賴，跟著場景或動畫庫一起載入（`[ext_resource]`，`scene/resources/resource_format_text.cpp:128-172`；音訊軌的 key 直接握著資源 `Ref<Resource> stream`，`scene/resources/animation.h:224`）。播放時已經在記憶體裡。
   - **Unity**：clip 是 timeline asset 裡序列化的物件引用（`Runtime/Audio/AudioPlayableAsset.cs:20`、`Runtime/Animation/AnimationPlayableAsset.cs:38`），跟著 asset 一起載入。
   - 三家都是「**引用的素材在開始播之前就到齊**」，是載入那一層的性質；沒有一家靠寫入端重試，也沒有一家靠「播完持有」來補。

   | 候選 | 做法 | 代價 |
   |---|---|---|
   | (1) 產品等載入完才播 | 產品在給播放器 timeline 之前，自己確認片段指的 asset 都載完（`AssetView::State`） | Engine 不用改，今天就能做；每個產品都要自己記得做，忘了就是「Skip 之後相機停在原地」，只有 `Waiting` 一條 issue 提示 |
   | (2) loader 宣告引用的素材（第 5 件 S2＝A） | `TimelineLoader` 把片段的 asset id 宣告成依賴，timeline 的 asset 要等依賴都載完才算好（**這一句不準確，更正在上面 (二)**）；播放器本來就在 timeline 好了之前不前進（`Idle`），所以晚到的情況在源頭消失 | 要動 asset 的契約（片段的 asset 型別是使用者的，loader 要能用型別名宣告引用，或在 `TimelineLoader` 登記「種類 → asset 型別」），另開一批；作者手做的 timeline（`shared_ptr`）不經 loader，仍要靠 (1) |
   | (3) `afterEnd` 預設改成 `Hold` | 播完繼續每幀寫，晚到的下一幀就寫 | 過場結束後控制權不會自動回到遊戲，每個產品都要自己移除播放器或改回 `Release`；推翻第 14 條的預設；三家裡只有 Bevy 是這個預設（Godot 放手，Unity 的 `extrapolationMode` 由作者選） |

   **重建後的純淨審查（Opus）把這件事列為 B1**，主會話判不改程式、當作這一件的佐證：
   - **具體情境**：預設 `afterEnd = Release`，過場被 Skip 的那一幀 model 還在載入（`Waiting`）——之後 model 載完也不寫，綁定的實體（相機）最後停在哪個姿勢取決於 IO 的快慢；同一份資料在不同機器、不同載入時機會得到不同結果。`TimelineModelTests` 的 `[tm-release-no-retry]` 把現在的行為記成了測試。
   - **不對稱**：timeline 的 asset 自己晚到時，載完那一幀是 `Replace`、算有變化、會寫一次；片段引用的 model 晚到時沒有這個補寫。
   - 審查提的替代案是「上一次寫的 issue 裡有 `Waiting` 就算有變化／還沒到達」。不採：這是用寫入端重試去補載入端的缺口，就是四輪 blocker 的前提（第 4.4 節 (a)）。

   當時卡片推薦 (2)，在它做完之前產品批先照 (1)。主會話當時轉來的紀錄是三個都沒採；**前提更正後改成**：(1) 開播前素材到齊就是前提本身、(2) 的宣告就是 7b、(3) 不需要。
