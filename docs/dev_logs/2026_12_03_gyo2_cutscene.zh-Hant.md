<!-- batch: 2026_12_03_gyo2_cutscene -->
# 2026-12-03 過場的機制（`v8-arch-gyo2-cutscene`）

Owner：GYO2 主會話開的任務卡（過場）。分支 `claude/gyo2-cutscene-ca25f2`（開向 `gyo2`，PR #416）。模型／檔位：宣告與實作 Opus／high（實際是 Opus 5.5）。

## 為什麼

使用者 12-02 補「機制還有一個你沒說，就是過場。」；宣告 [cutscene-declaration.zh-Hant.md](../architecture/target/v2/cutscene-declaration.zh-Hant.md) 修訂 2（九題都定：Q1 A、Q2 A、Q3 A、Q4 B、Q5 A、Q6 A、Q7 A、Q8 A、Q9 C），使用者 12-02 在主會話動工前核准（「#415 #416 #417 #418 #419 #420 核准」，HANDOFF `v8-arch-gyo2-approve-415-420`）。主會話交代：Engine 的批先做，產品批（安全屋出發的過場）等安全屋 S1；過場的相機軌若要碰 `engine/modules/render`、`plugins/sdl_gpu` 先停下回報。

## 批 1：`audio-offset`（Q8 A）

- **做了什麼**：`PlayRequest::clipOffset`（clip 內的起始 frame）。經 Play 命令帶到音訊執行緒，voice 的 `position` 從偏移開始；loop 只有第一輪從偏移；偏移 ≥ clip 長度＝不出聲、在起點結束、照一般播放記數。`Playhead::clipFrame` 從 clip 的第 0 個 frame 數，所以含偏移。晚到只移動輸出裡的起點，不移動 clip 裡的起點。
- **文件**：`audio.zh-Hant.md` 第 2 節加一點、晚到那一點補一句、DI 10 補偏移的貢獻範圍、RC 6 補重驗的內容（草稿，合併前核准定稿）。RC 2（送出後的 seek）不觸發：偏移是送出時的參數。
- **測試**：`GainLoopTests.cpp` 六案（起點、loop 第一輪與之後、`clipFrame`、偏移 ≥ 長度的三個值×loop 與否＋voice 空出、晚到從偏移、切 block 不影響輸出）；`RenderAllocTests.cpp` 一案（不配置、播完下一次呼叫放掉 clip）。
- **突變**：新 2 條（`au-offset-not-applied`、`au-offset-not-carried`）；`au-loop-flag-dropped` 的 find 跟著那一行改（守的性質不變）。3／3 killed（本機 macOS）。沒加的：「loop 之後每一輪仍從偏移」——voice 起播之後不再持有偏移，沒有一處文字能改成這個錯（寫不出單一替換）；「晚到時把偏移加上晚到的量」同樣沒有對應的程式。

## 批 2：`timeline-core`

- **core**：`engine/math/scalar/Keyframes.hpp`（`TimeWrap`、`FirstAtLeast`／`FirstAbove`、`WrapTime`、`FindKeySpan`、`CrossedInstants`）。原本在 `Animation.cpp` 的 key 搜尋、wrap、事件越過搬過來，文字照舊（`std::upper_bound`／`lower_bound` 換成不依賴 `<algorithm>` 的二分搜尋，結果相同；`std::clamp` 換成 `Math::Clamp`）。`Model::Wrap` 改成 `Math::TimeWrap` 的別名，`CrossedEvents` 呼叫 `CrossedInstants`。model 的公開簽名不變，`tests/common/model/` 一條沒改。
- **Module**：`engine/modules/timeline`（`GYO::Timeline`，`library_only`，連 `GYO::Base`、`GYO::Math`）。`Timeline.hpp`（型別、`Validate`、`Timeline::Make`）、`Sample.hpp`（曲線取樣、片段）、`Playhead.hpp`（`Advance`、`Seek`、`Skip`）。`Smooth` 照 Godot `Math::cubic_interpolate_in_time`（Barry–Goldman，兩端的鄰居用 key 自己）。
- **文件**：新頁 `timeline.zh-Hant.md`（TL-1～TL-3 草稿）；`config/modules.csv` 一列；`docs/architecture/target/v2/README.md` 三列。
- **測試**：`tests/common/timeline/TimelineTests.cpp`。
- **突變**：model 的 15 條（`ma-sample-no-interpolation`、`ma-loop-*`、`ma-events-*`）find 搬到 `Keyframes.hpp`（`Wrap::Clamp` 寫成 `TimeWrap::Clamp`，其餘文字相同），守的性質不變；15／15 killed（`ma-events-loop-as-clamp` 第一次 build_failed：replace 裡的 `Wrap::Loop` 漏改，改成 `TimeWrap::Loop` 後 killed）。新 `tl-` 14 條（`tests/common/timeline/mutations.json`），14／14 killed（第一次 `tl-step-as-linear`、`tl-skip-all-markers` 存活：`cases` 含逗號，doctest 的 `-tc` 把它當成兩個名字、一案都沒跑；filter 改掉逗號後 killed）。

## 批 3：`timeline-contract`

- **做了什麼**：`TimelineCodec.hpp`（`ParseTimeline`、`SerializeTimeline`，`TimelineFileCode`：`BadJson`、`BadVersion`、`BadField`、`BadTimeline`）、`TimelineLoader.hpp`（asset 型別 `timeline`、格式 `json`、沒有 settings）。合約沒有的欄位拒收；選填欄位的預設值：`wrap`＝clamp、`interp`＝bool／string 用 step、其他用 linear、片段的 `clip`／`offset`／`speed`、標記的 `payload`／`on_skip`。讀到最後一定經 `Timeline::Make`。loader 不替片段的 asset id 宣告引用（型別是使用者的）。`SerializeTimeline` 回 `Result`：手做的 timeline 若有不是 UTF-8 的字串，JSON Writer 寫不出來，不吞掉這個錯。
- **文件**：`timeline.zh-Hant.md` 第 3 節、TL-2；`config/modules.csv` 的 `timeline` 加 `asset`（公開）與 `json`（私有）。
- **測試**：`tests/common/timeline/TimelineContractTests.cpp`（範例檔 `contract/shot.json` 的每個欄位與預設、讀→寫→讀與再寫同文字、每種拒收與 JSON pointer、`BadTimeline` 帶 `Validate` 的碼、UTF-8、經 AssetStore 載入與失敗碼 `contract/broken.json`）。
- **突變**：`tc-` 5 條，5／5 killed。

## 批 4：`world-timeline`

- **做了什麼**：`engine/modules/world_timeline`（`GYO::WorldTimeline`，`default=no`）。`TimelinePlayer`（timeline＝無／Handle／`shared_ptr`、playhead、clock、`Seek`／`Skip` 的要求）、`TimelineBindings`、`TimelineStatus`（`ready`、issues、推進 System 的記憶）；Message `TimelineMarker`、`TimelineFinished`、`TimelineSegment`；Resource `TimelineKinds`。`AdvanceTimelines` 與每個種類一個 System，在 `kTimelineSet`（`Main`／`PostUpdate`，排在 `kPropagateSet`、`kUpdateSet` 之前）。內建 6 個種類。
- **和宣告不同、卡片自己判的**（交合併前核准）：
  1. 種類的登記口是 `RegisterTimelineKind<K>(setup)`，K 是型別（`kName`、`Value`、`Target`、`bool Write(...)`）。宣告寫的是 `RegisterTimelineKind<Value, Component>(setup, "kind", 寫法)`；GYO 的 System 不能帶捕獲（`SystemTraits.hpp:16`），名字與寫法要在型別上，所以改成型別；形和 Bevy 的 `AnimatableProperty` 相同。
  2. 失敗的告知放在 `TimelineStatus::issues`（同 `UiRootState`），不寫日誌：宣告寫「logging 的 warn」，但那要讓 `world_timeline` 依賴 logging，而且每幀重複；狀態元件是 Engine 已有的做法。
  3. 片段「在播」的定義含「播放頭沒暫停、時鐘在走」，暫停發離開、繼續發進入（帶片段內的時刻）：混音器不跟遊戲暫停（audio DI 3），音效的使用者需要這兩個時點。作者直接改 `playhead.time` 也當成跳躍。
  4. `camera.letterbox` 的值是寬高比（`Letterbox` 是 width:height，不是「比例」）。
  5. 熱重載的判定看 timeline 的位址與 `AssetView::Revision`（`AssetView` 沒有 `Handle` 版的 `Life`，不用 `Detail` 的 API）。
- **測試**：`tests/common/world_timeline/WorldTimelineTests.cpp`（10 案；Product 用 world_time 的 ManualDelta 每幀 1/16 秒——預設固定步長 1/64 秒、每幀最多 5 步，每幀 0.25 秒會被截成 0.078 秒，第一次寫錯就是這樣）。`World::Insert` 不給 initial value，測試自己插 `TimelineStatus`、`GlobalTransform`。熱重載只用換 `shared_ptr` 驗（同一條路；asset 的 `Revision` 那一半沒有用真的重載驗）。
- **突變**：`wtl-` 11 條，11／11 killed（`wtl-runs-while-paused` 第一次是 wrong_failure：前一行的 `REQUIRE` 先擋下，expect 改指那一行）。

## 批 5：`model-node-track`（Q4 B）

- **做了什麼**：膠水 Module `engine/modules/timeline_model`（`GYO::TimelineModel`，`default=no`，依賴 `world_timeline`、`model`、`world_asset`、`transform`）。種類 `model.node` 的片段軌：名字和 `binding` 相同的節點，用片段的 clip 在片段內的時刻擺好，取模型空間的姿勢寫進綁定實體的 `Transform`。System 掛在 `kTimelineSet`、`AdvanceTimelines` 之後。
- **卡片自己判的**（交合併前核准）：
  1. 節點用 `binding` 的名字找（宣告沒寫節點怎麼指定）。`Segment` 不加欄位、格式不動；代價是 Blender 裡相機物件的名字要等於綁定名。
  2. 模型空間用 TRS 一層層組（均勻縮放精確），不從矩陣分解：Math 沒有分解函式，model 的公開介面不碰（宣告第 8 節）。
  3. 測試用 model 既有的合約檔 `skinned_bar.fbx`（Blender 做的）的骨頭 `Upper`，不另做相機的 FBX；相機軸向的慣例（FBX 相機看哪個方向）留給產品批在實機看。
- **測試**：`tests/common/world_timeline/TimelineModelTests.cpp`（經 world_asset 載入 FBX 與一份 timeline asset：timeline 的 Handle 在載入前不前進；節點的位置與三個軸和 `ComputeModelSpace` 相同；沒有的片段是那條軌的 issue）。

## 設計審查與修正

- 審查（Opus／high，唯讀，批 1～4）：blocker 1／should 3／nit 5。報告在主 checkout `build/evidence/v8-arch-gyo2-cutscene/design-review-batches-1-4.md`，處理對照在 [合併前核准頁](../architecture/target/v2/cutscene-merge-approval.zh-Hant.md) 第 4 節。
- DR-1（blocker）：換掉 timeline 時 `LeaveAll` 解參照舊的 raw pointer——作者的 `shared_ptr` 被換掉就釋放，是 use-after-free（照程式邏輯判，沒用 ASan 重現）。我自己寫的測試「another value of the timeline keeps the time」就走這條路卻沒抓到。改成在播的片段記（軌、片段）索引、舊位址只比較、另握作者的 `shared_ptr`。
- DR-2～DR-4、DR-5～DR-8 照改；DR-9 不改，搬家條件轉主會話記。
- **規則對照**：DR-1、DR-2 沒有該抓到它們的既有規則（DR-1 是實作的錯，DR-2 是宣告第 5.6 節沒寫 Loop 的情形），實際由設計審查抓到。

## 批 5 的設計審查與修正

- 審查（Opus／high，唯讀）：blocker 0／should 5／nit 1。報告在主 checkout `build/evidence/v8-arch-gyo2-cutscene/design-review-batch-5.md`，處理對照在合併前核准頁第 4 節。
- 改的：DM-1（`TimelineOf`、`TimelineSystemOptions` 公開，片段軌也可以由取樣的 System 寫）、DM-3（最後一個片段結束後停在它的 end）、DM-4（片段的選填欄位 `node`，格式還沒發佈）、DM-5（`NoSource`）、DM-6（頁面寫明一直握著 Handle）。`Segment::node` 放在欄位的最後，既有的 aggregate 初始化不受影響。
- 交使用者：DM-2（在 model 加公開函式統一「節點的模型空間姿勢」，碰到宣告第 8 節「不碰 model 的公開介面」）。
- **規則對照**：DM-3、DM-4 沒有該抓到它們的既有規則；DM-1 該被〈每批的設計審查〉第 2 項（契約以外的 API）在實作時就擋下，實際由審查抓到。

## 純淨 Code Review 與修正

- 純淨審查（Fable 5.2／high，主會話開，`cc53dabb6..580cb8814 -- engine tests`）：blocker 0／should 15／nit 14。報告在主 checkout `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-580cb881.md`，29 條的處理對照在合併前核准頁第 4.1 節。
- 改的：S1（`node` → 核心不讀的 `payload`）、S4（`moved`：只在動了的幀寫，播完後實體回到作者手上）、S6（`static_assert`）、S7（身分比 `TimelineRef`）、S8（`Jump` variant、直接寫時刻的測試）、S9（只改註解）、S10（`Step::wrapped`、原因一次定）、S14（手寫期望、逐欄 round-trip）、S15（duration 0 不能有標記）、N5、N7。
- 交使用者：S2（loader 宣告片段的 asset 引用，要動 asset 的契約）、S5（內建種類拆到膠水 Module，會推翻宣告第 5.1 節）。
- 不改並寫理由：S3、S11、S12、S13 與其餘 nit（核准頁第 4.1 節）。
- **規則對照**：S4（Engine 裡寫死作者不能選的規則）該被 AGENTS §1-10「既定值方便、不綁作者」在設計時擋下，實際由純淨審查抓到。S1 該被 §1-6（產品／特定 Module 的詞不進通用格式）擋下，DM-4 時我自己加的，也是純淨審查抓到。

## 純淨再審與修正

- 再審（Fable 5.2／high，主會話開，`580cb8814..fe05e6cc9 -- engine tests`）：blocker 1／should 8／nit 9。報告在主 checkout `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-fe05e6cc9.md`，對照在合併前核准頁第 4.2 節。
- **B1**：上一輪為 S4 加的 `moved`（只在時刻變、跳、換 timeline 的幀寫）讓晚到的輸入永遠寫不進去，是我的修正帶來的退化。照 AGENTS §2 先寫三個失敗的測試（Skip 後才載完的 model、播完後才給的綁定、播完後才加的元件），再改成 `TimelineWrites`：記住每條軌上次成功寫入的（`generation`、時刻、實體），沒變不寫、寫不進去每幀重試。
- 其餘照對照表。S1（暫停、播完時持不持有實體）回報主會話，主會話判 B（交作者選，HANDOFF `v8-arch-gyo2-cutscene-hold-policy`）：讀了 Bevy 與 Godot 的源碼，兩家預設不同（Bevy 都持有、Godot 都放手），暫停預設 `Hold`、播完預設 `Release`，理由在核准頁第 2 節第 14 條。
- **規則對照**：B1 該被「先問失效的來源列全了沒」擋下——沒有對應的規則，是再審抓到的。S2（沒有消費者的寫回機制）該被 `no-shit-mountain`（先問該不該存在）擋下，我上一輪自己加的。

## 純淨第三輪與修正

- 第三輪（Fable 5.2／high，`fe05e6cc9..9bfe9483f -- engine tests`）：blocker 1／should 6／nit 8。報告在主 checkout `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-9bfe9483f.md`，對照在核准頁第 4.3 節。
- 寫入的閘門連三輪出 blocker：第一輪 S4（每幀寫）→ 我加 `moved` → 第二輪 B1（晚到的輸入寫不進）→ 我加逐軌備忘 `TimelineWrites` → 第三輪 B1（備忘在 World 外、不淘汰、鍵會撞）。這次先讀 Bevy（`bevy_animation/src/lib.rs:1096-1120`、`:1262-1297`）與 Godot（`animation_mixer.cpp:1026-1033`、`animation_player.cpp:306-310`、cache 失效 `:2404`、`:586-599`）：兩家都在播放器那一層、看播放器的狀態決定寫不寫，沒有逐軌的寫入備忘。照這個拿掉備忘，改成 `TimelineStatus::writing`（動了、持有、或停下後還沒有一幀乾淨地寫完），記憶隨播放器生滅。
- 先寫兩個失敗的測試：重建播放器並 Skip（B1）、速度 0（S6）。
- **規則對照**：該被 `copy-mature-solutions-first`（連修多輪仍有洞時先查別家）在第二輪就擋下；實際在主會話第三輪的提醒後才做。

## 第四輪停手與寫入閘重建（2026-12-04）

- 第四輪（Fable 5.2／high，`9bfe9483f..2ebb4d579 -- engine tests`）：blocker 1／should 6／nit 6，B1 又在「播放器停下後寫不寫」。照主會話的停止條件停手、不修，把四輪的根因、兩家的對照、選項寫進核准頁第 4.4 節（`520824831`）。
- 使用者 2026-12-04 選 **B：重建**，實作者改用 Fable 5.2／high（只限本卡的一次例外），並要求同時參考其他家（HANDOFF `v8-arch-gyo2-cutscene-rebuild-b`）。先一般 merge `gyo2`（`c498bc3d4`，無衝突）。
- **根因**：第二輪之後我自己加了前提「放手（Release），但重試到全部寫進去才放手」。Bevy 是一直寫、Godot 是停了就不寫也不補，兩家都沒有這個前提；四輪的修正都在替它補洞。
- **重建成兩家的形**（`TimelinePlayer.hpp`）：
  - `TimelineActivity`（`Idle`／`Playing`／`Paused`／`Ended`）＝`ActivityOf(有沒有 timeline, running, finished)`。
  - `WritesTracks(activity, changed, whilePaused, afterEnd)`：`Playing` 每幀寫；`Paused`／`Ended` 持有（`Hold`）時每幀寫（Bevy `bevy_animation/src/lib.rs:1096-1120`、`:1262-1297`、`:888-891`）；放手（`Release`）時只在有變化的那一幀寫、之後不寫不補（Godot `animation_player.cpp:651-653`、`:363-364`、`:306-310`）。「有變化」＝播放頭到了新地方（時間、跳躍、換 timeline）或 `TimelineBindings` 改了（結構變更，寫一次）。
  - 兩個都是 constexpr 的純函式，逐格測（第四輪 S1）。`Memory` 的 `stopped`、`settled` 與「讀回上一幀的 `writing`／`issues` 當重試訊號」拿掉。
  - `issues` 改成「最後一次寫軌那一幀的」，不寫的幀留著；只是告知，不影響寫不寫。
- **第三家**：Unity Timeline **本機無源碼**（`~/Code/GitHome` 沒有 `com.unity.timeline`）。改讀公開鏡像 `needle-mirror/com.unity.timeline` 1.8.13 與 `UnityCsReference`（行號是 2026-12-04 的 master）；`PlayableDirector` 的本體是原生程式，語意只有官方文件。Unity 把「播完持不持有」交給作者（`DirectorWrapMode.Hold`／`None`，`PlayableDirector.bindings.cs:56-61`），個別軌另有 `PostPlaybackState`（`ActivationTrack.cs:17`、`:23-44`，graph 銷毀時套用一次，`ActivationMixerPlayable.cs:24-44`）；沒寫成的不補（clip 是 null 就是 `Playable.Null`，`AudioPlayableAsset.cs:88-91`，要 `RebuildGraph()`）。三家對照表在核准頁第 4.4 節 (e)。
- **改寫的測試**（AGENTS §2-5：不為了通過而改判定；下面寫明原本守什麼、現在誰守）：
  1. `TimelineModelTests`「a model that loads after the timeline was skipped to its end is still written at the end」→「…is written by a player that holds, not by one that let go」。
     - 原本守的：Skip 之後才載完的 model，終點的姿勢仍會寫進綁定的實體（`[tm-late-model]`），載入中有 `Waiting`（`[tm-waiting-issue]`）。
     - 現在：`afterEnd = Hold` 那一半用**同一個判定**（`CheckPose(…, 終點)`，`[tm-late-model]`）守原性質；`afterEnd = Release` 那一半守新性質「放手後不補」（`[tm-release-no-retry]`：`Transform` 還是原值，`Waiting` 留著）。`[tm-waiting-issue]` 加嚴成檢查 code（第四輪 S5）。
     - 緩了什麼：預設（`Release`）之下「晚到的 model 會被寫」不再成立。這是使用者選 B 時知道的代價（核准頁第 4.4 節 (c)），怎麼避免在第 7 節第 7 件。
  2. `WorldTimelineTests`「a target that gets its component after the end is written; NoTarget lasts until then」→「what arrives after the end is written by a player that holds, not by one that let go」。
     - 原本守的：播完後才加上元件的實體會被寫（`[wtl-late-target]`）；在那之前 `NoTarget` 一直看得到（`[wtl-no-target-lasts]`）。
     - 現在：`Hold` 那一半守原性質（`[wtl-hold-late-target]`，同一個值 100）；`Release` 那一半守「不補」（`[wtl-release-no-retry]`）。「`NoTarget` 看得到」由 `[wtl-no-target-shown]`（播完時）與 `[wtl-issue-kept]`（放手之後仍在）守。
  3. `WorldTimelineTests`「a binding given after the end is written, and its missing-binding issue lasts until then」：**判定沒有改**。停手時我把它算成「拿掉前提後不成立」，動手後發現不對：使用者定的「換綁定算結構變更」之下，播完後給綁定就是 `TimelineBindings` 改了，會寫一次。原本的三個判定（播完時 issue 一條、給綁定後 x == 2、issue 清空）原樣保留，標題改成「…is written once…」，另加 `[wtl-rebound-once]`（寫一次之後不因此變成持有）。
- **新加的測試**：`[wtl-release-with-issue]`（第四輪 B1 的情境）、`[wtl-playing-writes]`、`ActivityOf`／`WritesTracks` 逐格、`[wtl-one-issue-a-track]`、`[wtl-segments-under-curve-kind]`。
- **B1 的重現**（AGENTS §2-5）：第四輪的 B1 是審查讀程式推出來的，沒有跑過。把 `[wtl-release-with-issue]` 放到舊的閘（`2ebb4d579` 的 `world_timeline`／`timeline_model`）上建置、只跑這一案：3 個斷言失敗（`X(w)` 是 2 不是 99、每幀有 2 個元件被標成 changed、`writing` 仍為真），和審查的逐行推演一致；新的閘上通過。輸出在主 checkout `build/evidence/v8-arch-gyo2-cutscene/b1-repro-old-gate-2ebb4d579.md`。順序上是先寫了新的閘、再回頭在舊的閘上重現，不是先有失敗的測試——照實記下。
- **第四輪其餘的指出**：S2（`TimelinePlayer` 加 `==`，兩邊整份比較；Kernel 的 `set_if_neq` 轉主會話）、S3（改一半，理由在核准頁）、S4（production 的 `Segment`／`Marker` `==` 拿掉，測試恢復逐 bit）、S5、S6（一條軌最多一個 issue；`WriteTracks<Body>`）、N1、N2、N3、N6 改；N4 不改。逐條在核准頁第 4.4 節 (g)。
- **素材晚到的風險**：比了三家（都在載入那一層解決：Bevy 沒載完不前進 `lib.rs:1071-1076`；Godot `[ext_resource]` 依賴 `resource_format_text.cpp:128-172`；Unity 序列化引用 `AudioPlayableAsset.cs:20`），提案在核准頁第 7 節第 7 件，交使用者決定；卡片推薦 (2) loader 宣告引用（＝第 5 件 S2 A），做完前產品批照 (1)。
- **突變**：退 2 條（`wtl-release-never-settles`、`wtl-settles-with-issues`：守的機構 `settled` 已拿掉，mutation README 第 7 條）；改 find 或 replace 9 條（`wtl-unknown-kind-silent`、`wtl-wrong-type-written`、`wtl-no-binding-silent`、`wtl-runs-while-paused`、`wtl-speed-zero-runs`、`wtl-rebind-not-seen`，以及搬到 `TimelinePlayer.hpp` 純函式上的 `wtl-pause-not-held`、`wtl-end-as-paused`、`wtl-end-not-held`；守的性質不變），`tm-waiting-counted-written` 只改 `what`（`Waiting` 不再是控制訊號，守的是「載入中要有告知」）；新加 7 條（`wtl-end-as-playing`、`wtl-playing-only-on-change`、`wtl-arrival-not-written`、`wtl-issues-cleared-when-released`、`wtl-segments-under-curve-kind-silent`、`wtl-other-body-unbound-reported`、`wtl-still-player-marked`），每條的 `what` 寫了別條抓不到的錯。
- **規則對照**：該抓到的是 `copy-mature-solutions-first`（連修多輪仍有洞時先查別家、找自己多加的前提）與 AGENTS §2-2（先問該不該存在）；實際是第四輪由主會話的停止條件停下、使用者決定重建。這次自己抓到的：停手時「三個測試不成立」的估計錯了一個（綁定那一案），動手對照決定的條文才發現。

## 重建後的純淨審查與修正（2026-12-04）

- 審查（Opus／high，主會話開；作者是 Fable，所以換模型）：`2ebb4d579..cb32c3810`，blocker 1／should 3／nit 7。報告在主 checkout `build/evidence/v8-arch-gyo2-cutscene/pure-code-review-cb32c3810-opus.md`，對照在核准頁第 4.4 節 (i)。主會話的判定：HANDOFF `v8-arch-gyo2-cutscene-rebuild-review`；修完不再開再審。
- **B1 不改程式**：`Release`＋Skip＋model 還在載入＝終點寫不進去，就是交使用者決定的「素材晚到」。審查的替代案（`Waiting` 時重試）是四輪失敗的前提。它的兩點（結果取決於 IO 快慢；timeline 晚到有 `Replace` 補寫、model 晚到沒有）補進核准頁第 7 節第 7 件當佐證。
- **S1**：`TimelineKinds` 改記軌的形狀（`Timeline::TrackShape`）。第一版加了 `RegisterTrackReader<Body>`、讓 `timeline_model` 另外登記 `model.node`，但突變 `tm-reader-not-registered`（拿掉那一行登記）**存活**：寫軌的 System 每個寫入幀都會設定自己那條軌的 issue，把 `UnknownKind` 蓋掉，登記有沒有做看不出來——「有 System 寫」和「有登記」可以不一致，而且不一致時狀態會每幀被改兩次。改成一個入口 `AddTrackWriter<Body, &System>(setup, 名字)`：加 System（掛載的選項回到 `Detail`，原本公開的 `TimelineSystemOptions` 拿掉）並登記，`RegisterTimelineKind` 與 `timeline_model` 都走它；`RegisterTrackReader` 留給只讀 `TimelineSegment` 的一方。那條突變退掉（不一致已經寫不出來），理由寫在目錄的說明裡。曲線與片段同一套檢查（沒登記＝`UnknownKind`、形狀不同＝`WrongType`）。測試的 `AuthorModule` 替 `sound` 片段登記（讀 `TimelineSegment` 的一方該做的事）。
- **S2**：推進的 System 不再每個寫入幀清空 issues；每個 System 只在自己那條軌的結果和記著的不同時才改（`IssueOf`／`SetIssue`，照軌排序）。主會話轉來的做法是「暫存＋收尾點比較」，我採審查列的另一個做法（不多一個 System 與排序），守的性質相同。新測試 `[wtl-hold-with-issue]`（`Hold` 之下一直存在的 issue 不標 changed）；沒有先在 `cb32c3810` 上跑它，改用突變 `wtl-issues-restarted-every-write`（把舊行為放回去）確認它會失敗。
- **S3**：`Memory::hadTimeline`。查過 `AssetView::Revision`（`AssetView.hpp:130-137`：第一個值是 1、沒有紀錄是 0，新的 life 會重來）：只比引用與 revision 不夠（新的 life 同 revision），所以這個記憶要留。
- **nit**：N1（16 列寫死的期望表）、N2（斷言前重新 `Get`）、N4（`TrackBody`／`BodyOf` 搬到 `Timeline.hpp`）、N6（抽出 `TakeReplacement`、`Conclude`）、N7（照軌排序）改；N3 改一半（測試的逐欄比較改用 structured bindings，加欄位就不能編譯；production 不加只有測試用的 `==`）；N5 不改（理由在核准頁）。
- **突變**：改 find／replace 6 條（`wtl-unknown-kind-silent`、`wtl-wrong-type-written`、`wtl-segments-under-curve-kind-silent`、`wtl-issues-cleared-when-released`、`wtl-rebind-not-seen`、`wtl-reload-resets-time`，都是所在的程式搬了位置，守的性質不變）；新加 2 條（`wtl-unknown-segment-kind-silent`〔S1〕、`wtl-issues-restarted-every-write`〔S2〕）；`tm-reader-not-registered` 加了又退（見上）。`Memory::hadTimeline` 沒有突變：測試裡沒有 life 結束的 asset，寫在目錄的說明裡。
- **規則對照**：S1（登記只管一半的名字空間）該被「機制要對稱」的設計審查抓到，重建時我只把片段種類的檢查寫成註解「片段沒有登記的種類」就放過了，是純淨審查抓到的。S2 是重建時「issues 改成留著」之後，我沒有回頭對照「值變了才寫回」這條既有的性質。

## 素材晚到：使用者的決定與提案（2026-12-04）

（這一節有幾條是照錯的前提寫的，留著當紀錄；更正在下一節。）

- **使用者的決定**（side chat 轉主會話轉本卡）：「用Cod的解法，動畫是等加載完成之後才能跳過。」先前提的 (1) 產品等載完才播、(2) loader 宣告引用、(3) `afterEnd` 預設改 `Hold` 都沒採。這不是合併核准。
- **這一輪只改文件**：合併核准頁第 7 節第 7 件改寫成提案，宣告加修訂 3（記下決定，改第 6.2、6.9 節各一句）。程式沒動，head 的程式仍是 `dd457a879` 的內容。
- **讀程式時發現的一點**：只擋 Skip 不夠。`timeline_model` 是播到片段才第一次要求 model（`TimelineModelModule.cpp:35-41`、`:89`），還沒播到的片段（含決定終點姿勢的最後一個）在 Skip 之前沒有人要求載入；要有人先把整份 timeline 指的 asset 要求一遍。
- **提案的三點**（待使用者定，推薦都標在核准頁）：
  - 7a 層次：Engine 只回答「到齊了沒」、產品決定顯不顯示與接不接受（推薦）；不由播放器拒絕。三家的跳轉都沒有條件，「到齊」都是載入層的查詢（Bevy `bevy_asset/src/server/mod.rs:1163`、Godot `core/io/resource_loader.cpp:887`；Unity 本機無源碼，公開鏡像 `PlayableDirector.bindings.cs:131`）。
  - 7b 誰回答：另開一批讓 `TimelineLoader` 宣告片段的引用（第 5 件 S2＝A），之後 `AssetView::Ready({timeline}).complete` 就是答案；那一批合併之前產品自己列。
  - 7c 自然播完時素材還沒到：寫入端不處理，產品用同一個查詢決定等或補。這個情況新解不蓋，核准頁照實列出。
- **7a 已定 B**（同日，使用者回答 side chat，原話「照建議」；HANDOFF `v8-arch-gyo2-cutscene-7a-engine-answers`）：Engine 只回答「到齊了沒」（`AssetView::Ready`），產品決定何時顯示跳過、何時呼叫 `Skip()`；播放器不改。比過、沒選的是「播放器拒絕 Skip」。7b、7c 還在問使用者；這一步也只改文件，沒有動工。
- **7b 已定 A**（同日，原話「照建議」；HANDOFF `v8-arch-gyo2-cutscene-7b-loader-deps`）：另開一批 `v8-arch-gyo2-asset-loader-deps`（主會話定的代號，已列進批次表〈機制層總覽〉，還沒開卡）讓 `TimelineLoader` 宣告片段的引用；不放進 #416，#416 本身 0 行程式；那一批合併之前產品自己列。比過、沒選的是「不做」與「只加列舉的純函式」。7c 還在問使用者；這一步只改文件。
- **更正自己先前寫的**：先前 (2) 那一列寫「timeline 的 asset 要等依賴都載完才算好」不準確。`AssetView::Get` 只看 asset 自己是不是 `Loaded`（`AssetView.cpp:61-67`），宣告引用不會讓播放器等。已在核准頁標出。
- **沒驗的**：「Skip 的那一幀 `timeline_model` 第一次要求 model，因為依賴握住同一個 life、當幀讀得到」是照 `AssetView.cpp:38-45` 與 `AssetStore.cpp:1022-1056` 讀的，沒有跑過；列在那一批的測試裡。
- **規則對照**：該抓到的規則＝AGENTS §1-1（機制與可換的規則分開）、§2-3（講現況先看程式）。實際由誰抓到＝「Skip 要等素材」是使用者定的；「還沒播到的片段沒有人要求載入」與 (2) 那一列的不準確，是這一輪重讀 asset 與 `timeline_model` 的程式時卡片自己抓到的。

## 素材晚到：前提更正（2026-12-04）

- **使用者的話**（HANDOFF `v8-arch-gyo2-cutscene-premise-next-level`）：對 7c 的前提「？？？？你先看看你的前提」；被問「載完＝下一個關卡載完？」時「那不然呢？我加載了個啥？」
- **更正後的前提**：過場自己的素材在開始播之前就已經載好；背景在載的是過場之後要進的關卡，過場蓋住這段載入；「載完才能跳過」的「載完」＝下一個關卡載完。
- **上一節不成立的敘述**：「過場本身照舊邊載邊播」；「只擋 Skip 不夠，要有人在 Skip 之前把整份 timeline 指的 asset 要求一遍」（讀到的程式事實還在：`timeline_model` 是播到片段才要求 model；但它影響的是「開始播之前怎麼確認」，不是 Skip）；7b 的理由「為了回答 Skip 的到齊了沒」；7c 整題。
- **結論的變化**：7a 的 B 不變，理由改成「產品要等的是下一個關卡的 Handle，播放器不認得」。7b 的 A 不變，理由改成「在開始播之前確認過場自己的素材到齊」。7c 撤回。合併核准頁第 7 節第 7 件整件改寫，宣告修訂 3 的四處一起改；第 4.4 節兩處加了更正的指向。
- **跟著要確認的四點**（卡片不自己定，列在合併核准頁第 7 件，交主會話）：「(1)(2)(3) 都沒採」這句紀錄；誰保證「開始播之前已載好」（產品問 `Ready`，或播放器在依賴 Complete 之前不前進）；產品批第一個用例裡「下一個關卡」指什麼；批次表對新批次的說明。
- **只改文件**，程式沒動，沒有重跑建置、測試、L1。
- **規則對照**：該抓到的規則＝交設計前先列前提表、誰定的要寫明（宣告第 3 節的做法）。實際由誰抓到＝使用者。卡片的漏處：把「載完」的意思當成已知，沒有列成要確認的前提；提案裡甚至寫了「多半是連下一個場景一起算」，卻標成推測、沒有去問，還在它上面多開了一題 7c。

## 素材晚到：前提再更正（2026-12-04）

- **使用者的話**（HANDOFF `v8-arch-gyo2-cutscene-assets-follow-scene`）：對「開始播之前誰保證過場自己的素材到齊」這一問，「「過場自己的素材已經到齊」這個是上一個場景的過場需要載入的呀。這是個循環。」；看完各家對照後「可以，轉給主會話」。
- **前提**：過場素材屬於它所在的場景，在上一段過場期間跟著那個場景遞迴載入。例：大廳按出發 → 播出發過場 A（A 的素材在大廳時已載好），背景載戰場；「戰場載完」＝戰場＋撤離過場 B 的素材；撤離時播 B，背景載大廳。起點由啟動的載入畫面處理。
- **結論的變化**：四點的第 2 點（開播前誰保證）撤回，先前列的兩個形（產品問 `Ready` 後才交播放器／播放器在依賴到齊前不前進）都不選；它和 7a 是同一件事——產品等下一個場景的 `Ready` 群組，群組本來就含那個場景的過場素材。7b 的 A 不變，理由改成「讓場景的群組自己帶上過場素材」；缺的「場景 → 過場的 timeline」那一層引用併進同一批 `v8-arch-gyo2-asset-loader-deps`（主會話定）。7a 的 B 不變。
- **改的文件**：合併核准頁第 7 節第 7 件（標題、前提、表、現況、7a 與 7b 的理由、(三)、(四) 的表、第 2 點）與第 5 件 S2 的一句；宣告修訂 3 的六處。
- **讀到的程式事實**：`engine/modules` 裡會宣告引用的 loader 只有 UI 文件、material、voxel map、FBX 四個，沒有一個指向 timeline（`UiDocumentLoader.cpp:20`、`MaterialLoader.cpp:71`、`VoxelMapLoaders.cpp:39`、`FbxLoader.cpp:101`）。
- **卡片對過的出處**：Bevy `bevy_asset/src/server/mod.rs:1160-1171`、Godot `scene/resources/resource_format_text.cpp:128-150`，行號與內容對得上。主會話轉述的「四家都沒有讓播放器確認素材」：Bevy 的播放器在 clip 自己沒載到時不推進（`bevy_animation/src/lib.rs:1071-1076`），看的只是 clip 這一個 asset、不看依賴；Unity 與 CoD 這一句沒有源碼可對。
- **只改文件**，程式沒動，沒有重跑建置、測試、L1。(四) 的案數與突變估計沒有重估。
- **規則對照**：該抓到的規則＝交設計前先列前提表。實際由誰抓到＝使用者。卡片的漏處：上一次更正只照字面把「開始播之前已載好」當成一個要有人回答的確認點，沒有往回問「它是什麼時候、跟著誰載的」，所以多列了一個待確認的問題。

## 合併準備（2026-12-04）

- **核准**：合併核准頁由使用者在主會話核准（原話「#428 核准，#416 核准」，head `470ffa3cf`；HANDOFF `v8-arch-gyo2-1204-approve-428-416`）。核准不是合併指示。
- **merge**：`gyo2` `be7bb4e2e` 用一般 merge 併入（`0be5d4f23`）。衝突只有 `docs/architecture/target/v2/README.md` 的 dev_log 清單一處——兩邊各加一行，兩行都留；沒有同一欄位不同決定的情況。`gyo2` 那一側從上次 merge（`c498bc3d4`）之後沒有改本線的 Module（timeline、world_timeline、timeline_model、asset、world_asset、model、audio）與 `config`；改到的是 render、net、mesh_render、render_world、visibility、world_render，和 math 的 `Aabb.hpp`（只有新增）。
- **本機**（`0be5d4f23`，`test` preset）：建置完成，本線的程式沒有編譯警告（log 裡的 3 個 warning 是 DXC host tool 的 CMake 警告）；`ctest -L "cpu|shader"` 291／291 通過。
- **突變**（D184）：本線的兩份清單整份跑——timeline 22／22、world_timeline 35／35（`wtl-` 28、`tm-` 7），全部 killed。model、audio、`config/modules.csv` 從上次完整重跑（`c6c5ef867`）之後兩邊都沒有改，沒有重跑。
- **L1 三平台**：`0be5d4f23` 手動 dispatch（run 47344054373），linux-x64、windows-x64、macos-arm64 都 success。這一節是之後加的純文件 commit，沒有另外 dispatch。
- **沒驗的**：同下面「驗證」一節的「沒驗的」；這一次沒有新增。Linux 實機沒有跑。
- 輸出在主 checkout `build/evidence/v8-arch-gyo2-cutscene/`，檔名以 `merge-prep-0be5d4f23-` 開頭。

## 產品批 product-deploy-shot：動工與第 1 步（2026-12-05）

- **動工前**：S1（#441）、#437 合併後 merge `gyo2`。小宣告（`cutscene-product-deploy-shot-declaration.zh-Hant.md`）經修訂 1（U1 A、U2 B'、U3 A、U4 A）、修訂 2（U5 B：「生存」各顧各的）後，使用者在主會話說「#443 核准，U6～U8 都 A，改回 Opus」。卡片會話從這裡起是 Opus 5.5／high；實作者是 Opus／high 子 Agent，卡片會話核對後提交。
- **第 0 步（宣告第 0 節 (h)）**：先把兩個推論寫成測試。
  - 「兩人中一人結算、另一人照常玩」：現有的 `EndRound`／`SettleRounds` 就成立，程式不用改（`[pvp-depart-settle-one]`）。
  - 已結算的 user 用新的請求再進同一個 Match：安全屋不收存檔物品，會照常入座；但 `Departures` 還記著他，`each` 下他會被算成已出發、也拿不到新紀錄。處理放在本批的 `CountDepartures`：只在 `each` 時，把玩家已不在的 user 從 `Departures` 拿掉（`[pvp-depart-each-again]`）。計數與成立條件、`SettleRounds`、入座、Match 的結束條件都沒動，`together`（S1）的行為不變，不算停止條件。
- **第 1 步（出發規則與分流，不含過場）**：
  - 規則種類 `departure`（`{version, together}`，沒指名＝`together`）；出貨 `rules/departure_each.json`，`survival.json` 指名它；rules digest 標記 `/10` → `/11`。
  - `DepartureRecord{tick}`：放在 core（`Components.hpp`、`PvpWorld.cpp` 登記、`NoRollback`、複製），不是 J18 寫的由 `DeployKind` 登記——`EndLeg` 在 core 要讀它，core 不 include `Fixtures.hpp`；和 `LegEnd` 同一個分法。
  - `CountDepartures`：`each` 在按下那一步只給按的人寫紀錄；`together` 在成立那一步給每個玩家（含保留座位）寫同一個 tick。它寫不回滾的決策資料，照 `GroundItems.cpp` 的先例加 `SkipDuringResimulation`（第一次 ctest 6 個 target 因 AU-E6 失敗後補上；宣告沒寫）。
  - `EndLeg`：有紀錄的玩家、或 `LegEnd` 成立時的每個玩家，各送 `EndRound`。第 1 步沒有等待，tick 的比較留到第 2 步。
  - 提示（U7 A）：`each` 時只顯示「[E] 出発する」。
- **改判定**：第 5.2 節的 S1 多人案判定不改、輸入換成 `together` 的內容複本（world `[pvp-safe-deploy-*]`、client `[pvp-safe-prompt-count]`／`[pvp-safe-client-deploy]`）。宣告第 5.2 節沒列、但跟著 U5 B／U7 A 改的既有斷言三處：單人 client 案與商人案 `[mc-focus-prompt]` 的提示期待值（「[E] 出発する（0/1 人）」→「[E] 出発する」）、`RuleLayerTests` 的 team rule a、b 加指名 `departure_each`（「值相同 → digest 相同」的判定不變）。
- **命名**：子 Agent 回報宣告用的 `pvp-shot-` 前綴和武器射擊既有的 18 個撞名；卡片會話把本批的標籤與突變 id 改成 `pvp-depart-`（宣告一併改）。
- **規則對照**：`SkipDuringResimulation` 由 AU-E6 的檢查在第一次 ctest 抓到；`Departures` 不清的問題由宣告第 0 節 (h) 的「動工第一件先查」抓到；前綴撞名由實作者讀突變目錄時抓到。
- **驗證**：見「驗證」一節的「產品批」。

## 產品批 product-deploy-shot：第 2 步，過場本身（2026-12-05）

- **做了的**：出發口的 scene 資料可指名過場（`shot`，標記 `deploy/2`，長度進 scene digest）；出貨過場 `timelines/safehouse_team_deploy.json`（3.5 s：相機拉遠、門滑開、音效）。Match 的 `EndLeg` 等 `tick − record.tick ≥ shotTicks` 才送那個玩家的 `EndRound`。Client 看到自己的 `DepartureRecord` 就從那個 tick 播、`Seek` 到現在；過場中鎖輸入（`StepInput::locked`）、畫自己的身體、關第一人稱武器；Space 跳過，要回去的畫面的 UI 文件載完之前不接受；單人播完或跳過才 `EndSoloLeg`。
- **和宣告不同處**：
  - `DepartureRecord` 是 `{tick, gate, shotTicks}`，不是 J18 的 `{tick}`：Match 的 `EndLeg` 讀不到 kind 的門，Client 也要靠門找過場。
  - 沒有過場時 `shotTicks` 明寫 0：`sim::TicksFor(0)` 回 1，照用會讓 S1 晚一步。
  - `together` 的紀錄用該步最後一個被按的門（該步沒人按時用第一個門）。
  - scene 的讀取改收 `SceneTables{items, timelines}`（原 `ItemTables`），Doors、Targets、Pickups 的讀取跟著換型別；`SceneData::timelines` 讓 Frame 在場景載入時就要過場（J2）。
  - 過場相機在過場開始時才加相機的 component：一開始就在的話，既有 client 測試會把它當成世界相機（第一次完整 ctest 的 `client.1`、`client.4` 失敗，改程式不改測試）。
  - `kShotPlayer` 在 Prepare 建：`commands.Insert` 插到不存在的實體會被丟掉。
  - quat 軌用 linear（Engine 不允許 quat 用 smooth）。
- **U4 A（第 5.1 節）**：S1 兩案 client 測試只改輸入——多人的等待上限加上 `kShotFrames`，單人等過場開始、30 幀後按 Space；第 1 步的 `each` client 案的上限一併加長（不是 S1 案，只改輸入）。改前改後的 diff 在證據 `step2-test-input-changes.diff`。
- **突變**：本步新加 13 條、更新 10 條既有突變的 `find`。`pvp-depart-endleg-no-wait`、`pvp-depart-vacant-ended-at-once` 第一次是 wrong_failure：結算提早時，沒有標籤的 REQUIRE 先失敗；那幾個 REQUIRE 守的是同一個「過場中還在」，補上標籤後受影響的 8 條 8／8 killed。`pvp-depart-segments-not-waited`（載入不等過場）存活後拿掉：讀取失敗的資產照遊戲流程宣告修訂 4 不擋載入（`AssetView.cpp:23-25`、`TrackReadiness`），壞的 timeline 檔在 `LoadGameContent` 就讀不過（`PvpWorld.cpp` `LoadTimelines`），拿掉等待只改時序；要殺得加「單一資產延遲」的測試支援（約 2～3 h），卡片會話判定不做——過場素材列進場景 Ready 群組（#416 核准頁第 7 件 7b）由設計審查看。
- **規則對照**：既有的 client 測試抓到「一開始就在的過場相機」；突變的 wrong_failure 抓到沒有標籤的判定；載入等待看不到的缺口由突變存活揭露，沒有規則能在動工前抓到（宣告第 5 節把它列成可殺）。

## 產品批 product-deploy-shot：審查與修正（2026-12-05～06）

- **審查**：merge `gyo2`（#445、#433、#436、#446、#447）到 `97f12c8b9` 之後，設計審查（Opus／high）與純淨 Code Review（Fable／high，`pure-code-reviewer`）同時跑。設計審查：沒有 blocker、6 條 should；純淨審查：13 條，沒有明顯 bug。
- **交使用者決定（轉主會話）**：R1 出發的事實只留一份（`Departures` 與 `DepartureRecord` 兩份表示、`each` 的清理段；要動計數那一行，碰停止條件）；R2 多人的跳過（現在只跳鏡頭，Match 照樣等過場長度）。這兩題這次沒動。
- **卡片自己修的**（實作者 Opus／high）：
  1. 門的位置：設計審查指出出貨 timeline 的門會浮起 1.1 m（`BoxModel` 樞軸在底面中心）；加「門只沿 +z 在地面滑動」的 client 判定。
  2. 跳過改用合併核准頁第 7 件的 `Ready(...).complete`（原為 `.allFinished`）；新案用壞字型讓文件 `allFinished` 但不 `complete`，確認不給跳。
  3. 重連或 timeline 晚到：原本 `PlayShot` 第一次沒拿到 timeline 就不再重試；改成狀態 `Waiting` 等它載完再從出發 tick 播，只有讀取失敗才走 J16（`Without`）。
  4. 單人不跳過也會回單人房：補案（宣告第 5.1 節第 4 點原本沒有測試守）。
  5. 過場中的商人頁：出發時關掉 Talk／Shop 頁，過場中 `OpenTalk` 不動作。
  6. 跳過之後不再顯示「[Space] スキップ」。
  7. 改名：過場相關的 `shot` 全改成 `cutscene`（和開槍撞名）；scene JSON 鍵改 `cutscene`，標記 `deploy/3`。突變 id 前綴 `pvp-depart-` 不變。
  8. 結構：過場狀態改成狀態機 `Cutscene`（`None`／`Waiting`／`Playing`／`Ended`／`Without`），程式拆到 `client/Cutscene.hpp`、`src/client/DepartureView.*`（另拆 `SoundOut.hpp`）；HUD 整組靠 layer 切換隱藏；過場相機在 `Prepare` 建好、過場開始才打開；第一人稱相機由程式關，出貨 timeline 拿掉兩條 `camera.active`。
  9. 片段音效每個 timeline 只展開一次。
  10. Match 讀 timeline 改用 Engine 的 `asset::ReadContent`，只讀 scene 指名的；沒被指名的壞 timeline 不再讓內容讀取失敗。
  11. 測試：`HeldAssetThreads` 改用 `std::latch`；client 過場案改用測試專用 timeline，不綁出貨的長度與座標；兩個 together 輔助函式合一；`EndLegSystem` 改用產品輸出的 tag。
  12. 零碎：過時註解、具名常數、`DeployPrompt` 改收規則。
- **不修的**：純淨審查的「Match 也擋輸入」——防誤用，AGENTS §3 不加，J9 已核准；`SceneData::timelines` 的泛化；World 換掉時停音效（出貨資料碰不到）。
- **既有測試的改動**：多了一台平時不啟用的過場相機，6 處既有測試找相機時加「`active`」條件；判定不變，只改查找。
- **規則對照**：門的位置、`.complete`、timeline 晚到、單人不跳過、商人頁，都是審查先抓到的，既有測試與突變都沒抓到（舊的 `skip-before-ready` 分不出 `.complete` 與 `.allFinished`）。`content.json` 多複製一份由 `client.3` 抓到；商人案少了抓指標，由突變 `pvp-depart-talk-after-departure` 存活揭露。

## 產品批 product-deploy-shot：修訂 3，過場與 loading 原則（2026-12-06）

- **決定**：R1 B（`DepartureRecord` 是唯一的事實，HANDOFF `v8-arch-gyo2-cutscene-r1-b`）；R2 改成原則（`v8-arch-gyo2-cutscene-loading-principle`）——過場是體驗、可插可拔；loading 是流程；所有過場都能跳、載好才能跳、跳了顯示預設進度條；權威端只在同步點等 Client 回報「好了」，不知道過場長度。推翻 J4（Match 等滿過場長度）。GameFlow 文件 `games/object_fps_pvp/docs/game-flow.zh-Hant.md`。修訂 3 與 V1 A、V2 A、V3 A 使用者核准（`v8-arch-gyo2-cutscene-rev3-approve`）；V4 B 交 E2。
- **Engine**：不用改。換 World、`AssetView::Ready`、`TimelinePlayer::Skip`、輸入的 hold 位元都已有；預設進度條與「等全員好了」是產品的事。
- **做了的（範圍 A）**：
  - `DepartureRecord{gate}`：拿掉 tick 與過場長度；過場 id 移到 `DeployCutscene`，不進 digest，scene 標記回 `deploy/1`；Match 不再讀 timeline（`ContentTimelines`、`GameContent::timelines`、world 函式庫的 `GYO::Timeline` 拿掉，scene 讀取回到 `ItemTables`）。
  - `CountDepartures`：`each` 只寫紀錄、`ready` 看紀錄，拿掉清理段；`together` 照舊。
  - 「好了」：hold 位元 `kHoldReadyToGo`，經 `StepInput::readyToGo` 送，鎖輸入時也照送。Client 的「好了」＝下一處的群組載完（`allFinished && dependenciesFinished`）∧ 過場 `Ended`／`Without`；過場結束到離開前顯示 Loading 頁。
  - `EndLeg` 是同步點：保留座位中的人或送了「好了」的人可以走；`together` 要全員都好了。同步點之後照 S1-J6（多人回大廳、單人回單人房），進戰場由 E2 補。
  - 晚到或重連的人從頭播（拿掉 `Seek`）。出發時倉庫頁（S4）也關，過場中不能再開。
- **和宣告不同處**：第 5.1 節第 2 點的多人上限寫成 `210（出貨過場 3.5 s）+ 30（下一處載入）+ 400（固定餘裕）= 640` 幀；用出貨的 timeline，因為這兩案本來就用出貨內容（主會話的條件字面是「測試專用 timeline」）；載入 30 幀與餘裕 400 沒量。`together` 的 client 案裡，另一個玩家由測試給輸入，一開始就帶 `kHoldReadyToGo`（同第 8.8 節的 world 案，判定不改）。
- **規則對照**：
  - 測試名含逗號，doctest 的 `-tc` 把逗號當分隔，一案都沒跑，突變 `pvp-depart-record-not-sent` 假存活——實作者從突變結果追出來，沒有規則事先擋。
  - `pvp-loading-no-wait-start` 的 `find` 失效——逐條計數的腳本抓到。
  - `ContentFolder` 退回 `gyo2` 時漏了 `content.json`——完整 ctest 的 `client.3` 抓到。
  - 4 條 `ready-*` 的 wrong_failure——突變執行器抓到（沒帶標籤的 REQUIRE 先失敗）。

## 產品批 product-deploy-shot：修訂 3 的審查修正（2026-12-06～07）

- **審查**：修訂 3（`3c9e1ee0e`）之後再跑設計審查（Opus／high）與純淨 Code Review（Fable／high）。實作者 Opus／high，卡片會話核對。
- **主會話的條件（第 5.1 節）**：多人上限不再寫死 210。上限＝從 Client 載入的 timeline 讀長度換成幀（`GateCutsceneFrames`）＋下一處載入 30 幀＋餘裕 12 幀；另加緊界「好了之後 ≤ 6 幀離開」。實測（無延遲、出貨的門過場，連跑 3 次一樣）：過場 224 幀；從出發到結算 together 233、each 231；好了到離開 4。餘裕 12＝實測超出過場的 9 幀＋3；載入 30 幀是給較慢的資產執行緒留的，CI 上沒量。證據 `step5-departure-frames.txt`。
- **修了的**：
  1. 出發後的 Loading 頁沒有「中止」：新 canvas `departing`（設計 S1）。要不要留出口屬 B3。
  2. 等遊戲顯示（`ready && started`）才開始播；重連或 Match 還沒開始時停在 `Starting`（設計 S2）。
  3. `each` 各走各的：A 好了先走、B 留下（設計 S4）。
  4. 鎖輸入（stale）時照送「好了」（設計 S5）。
  5. 過場讀取失敗時記一行 Warning（設計 S6，對照 Bevy `crates/bevy_asset/src/server/mod.rs:508`）。
  6. 進度照 `TrackReadiness` 的算法；`each` 的等待文字改「出発しています…」；`value_or` 移進 `together` 分支（設計 nit）。
  7. 衍生資源 `DeparturePhase`，每幀由 `DeriveDeparturePhase` 算出，各 System 只讀它（純淨 #2，對照 Bevy `ComputedStates`，`crates/bevy_state/src/state/computed_states.rs:68`；Engine 沒有，放在產品端）。出發時要關的頁收成 `ClosesOnDeparture` 一處。
  8. 畫面自己提供要預載的文件：`LobbyDocument()`、`RoomDocument()`、`SoloRoomDocument()`（純淨 #4）。
  9. 改名（純淨 #8）：`Departure…` 指整個出發，`Cutscene…` 只指影片。`client/Cutscene.hpp` → `client/Departure.hpp`；狀態 `Cutscene{None, Waiting, Playing, Ended, Without}` → `Departure{Staying, Starting, InCutscene, AfterCutscene, NoCutscene}`；`CutsceneSetup` 拆成 `DepartureViewSetup` 與 `CutscenePlayback`；`SetOffNow` → `SetOff`。宣告與本檔前面各節的舊名照當時寫的留著。
  10. 共用的掛載輔助收進 `SystemMounts.hpp`，entity id 與 layer 收進 `FrameEntities.hpp`；跳過鍵與提示文字同一來源（純淨 #7、#9、#10）。
  11. 測試整理：具名常數、具名參數、輔助函式合一、相機判定統一。
- **和指示不同處**：
  - sound track 的 binding 改綁 `cutscene_camera`，沒刪：Engine 要求每條 track 都有 binding（`engine/modules/timeline/src/Timeline.cpp:91`）。門的絕對座標保留：Engine 沒有相對 track。兩者都不改 Engine。
  - 突變 `pvp-depart-skip-after-end` 是等價的：`RunCutscene` 的「播到結尾不給跳」與離開 `InCutscene` 時的 `CloseSkip` 都會收掉跳過，拿掉哪一個都觀察不到。兩處職責不同（前者是「播完就不給」，後者是「離開狀態就收」），都留，這條突變退掉（目錄 932 → 931）。同理新加的 `pvp-depart-skip-left-open`（拿掉 `CloseSkip`）也存活，實作者沒登記。
  - `pvp-depart-solo-no-wait` 改成「過場結束就走、不等載完」；原本「不等過場」由 `pvp-depart-ready-ignores-cutscene` 守。
- **不修的**：
  - 純淨 #1「Match 也擋輸入」：防誤用，AGENTS §3 不加，J9 已核准；同步點的等待上限、已出發的人能不能被打屬 B3／E2，安全屋是 `harm_none`，現在走不到。
  - 純淨 #3 `together` 改 enum：規則現在只有兩種。
  - 純淨 #6 `SceneData::timelines` 的泛化；純淨 #11／設計 N2 World 換掉時停音效；`Setup` 改 options struct、`TestCutscene` 的字串手術；設計 nit 7 `wrap: loop` 的讀取失敗。
  - `BeginCutscene` 的保護分支沒有測試：要在進 `InCutscene` 那一幀讓 timeline 或紀錄消失，正常流程走不到。
- **留作後續**：`InteractionView.cpp` 的 `InFrameUpdate`、`Screens.cpp` 的 `InScreenUpdate`／`OnPage` 與 `SystemMounts.hpp` 重複；4 條既有突變的 `cases` 含逗號，可能一案都沒跑（`pvp-gw-seat-kept`、`pvp-gw-admission-token-ignored`、`pvp-gw-seat-newer-refused`、`pvp-character-digest-no-movement`），沒查。
- **規則對照**：
  - `cases` 含逗號：`pvp-depart-ready-dropped-stale` 第一次假存活，重跑突變時才抓到，沒有守衛事先擋（第二次）。
  - 等價突變：突變執行抓到。
  - S2 的新案第一次失敗（測試裡另一個 Client 沒有畫面、永遠不 ready）：ctest 抓到。

## 產品批 product-deploy-shot：merge `gyo2` 之後的 L1 與完整重跑（2026-12-07～08）

- **merge**：`dc4b1f633` 之後 merge `origin/gyo2`（含 #449、#451，`ae2e0e7c9`），沒有衝突；本機建置 0 warning，`ctest -L "cpu|shader"` 295／295。
- **L1 run 47669629036（`73e4a7770`）失敗**：失敗的是 linux-x64 的「Compare compiler warnings with the baseline」，測試本身都通過。GCC 對 `TestCutsceneOptions` 的 designated initializer 報 4 個 `-Wmissing-field-initializers`（只省略了沒有預設值的 `timeline`；有預設值的 `together`、`sceneNamesIt` 沒報；macOS 的 clang 不報）。`timeline` 補上 `= std::nullopt`（`f9f56ba8c`）。和下面的測試不穩無關。
- **完整重跑**（PR 線改動檔案上的突變，`gyo2` 上 find 本來就對不到的兩條除外）：480 條，477 killed。沒殺的：`pvp-gw-kick-old-removes-player`（survived）、`pvp-gw-kick-same-endpoint-respawns`（wrong_failure），兩條在 `gyo2` 上本來就這樣；`pvp-depart-place-all-cameras`（wrong_failure），單獨重跑 killed，追查見下。花了約 25 小時 22 分（2026-12-07 00:53～12-08 02:15）；`3c9e1ee0e` 那次 439 條約 6 小時。為什麼慢了這麼多沒有查；下次完整重跑前先估時（條數 × 每條的建置與案例時間）。
- **「seen late」案例的不穩**（`client: departure cutscene: multiplayer: seen late ...`）：
  - 重現：單獨跑 12／12 通過；同一案例 6 個並行跑，12 次失敗 5 次，失敗在提示（舊 7372 行）或過場開始（舊 7378 行）。step3 那次「原因未確認」的 wrong_failure 很可能也是這件事。
  - 根本原因：失敗的那幾次，自己玩家的 yaw 在 Client 的 Sim 與 Match 都是 0；通過的是 π/2。案例假設「Client 開始時面向 +X」，但開始的朝向取決於時序：Client 第一次看到自己的玩家時，`ReadControls` 把視角對齊那時 body 的 yaw（`812fb3ed7`，2026-11-24 起）；如果 Client 在那之前送出的輸入（視角 0）已經被 Match 套用，看到的就是 0。這是 CI 機器快慢會影響的測試前提，產品沒有晚到。
  - 修正：新的輔助函式 `TurnTo` 用滑鼠把視角轉到 +X，等 Client 的 Sim 與 Match 都是 π/2 才把玩家放到門邊。判定沒改，只把原本隱含的前提變成案例自己做的事。
  - 窗口：曾經把按 E 到過場開始的等待從 120 幀放寬到 600 幀，已改回 120。實測正常時是 18～21 幀（單獨 4 次、12 個並行裡通過的 19 次），120 有 6 倍餘裕。放寬到 600 之後，12 個並行仍有 5／24 失敗，且 601 幀後 Match 端都沒有出發紀錄：E 沒有被 Match 收下，視角與提示都正確。只有延遲 8 的這個案例會這樣；推測是超載下輸入晚於 Match 的步而被丟掉，未確認。這不是窗口能解決的事，也不是本批的程式。
  - 7455、7531 行的 120 幀（「the skip is not offered while ...」「set off before the game shows」）：照同一個判準不改。兩案在 12 個並行 × 24 次的壓力測試裡都沒有失敗，沒有證據顯示它們的窗口不夠。
  - **改判定的檢證**：
    - 守住的性質：按 E 之後過場會播（`[pvp-depart-shot-plays]`），以及之後的晚到從頭播、跳過、相機等判定。
    - 這次沒有改判定：窗口回到 120，所有 CHECK／REQUIRE 不變；改的是前提（先轉視角）。
    - 鬆了哪一面：案例不再檢查「Client 開始時面向 +X」。這不是本卡的契約；開始朝向的競爭屬出生朝向，列為後續。
    - 證據：主 checkout `build/evidence/v8-arch-gyo2-cutscene-product-deploy-shot/` 的 `step6-diagnosis.txt`（失敗時的 yaw、出發紀錄、幀數）、`step6-stress.txt`（修正後 6 個並行 24／24）、`full-73e4a7770-rerun-place-all-cameras.log`。
- **轉主會話的後續**：Client 的開始朝向有競爭（Client 第一次看到自己的玩家之前，送出的視角 0 可能已被 Match 套用，於是新的一條命不一定面向出生點）。這段程式在本卡之前就有，本卡沒有改。其他用 `kAtGateEnd`（假設面向 +Z）的案例在壓力測試裡沒有失敗，但前提相同。
- **規則對照**：
  - 開始朝向的時序前提：完整突變重跑的 wrong_failure 抓到（step3 時也出現過一次，但當時沒追）。單獨跑的 ctest 和 L1 都沒抓到。
  - GCC 的警告：L1 的警告閘門抓到；本機 clang 不報。
  - 放寬窗口：主會話依 AGENTS §2.5 指出，於是做了實測；結果顯示放寬沒有根據，改回 120。

## 產品批 product-deploy-shot：merge #453、#454 之後（2026-12-08）

- **merge**：`e4a0c4891` 之後 merge `origin/gyo2`（`7857b0bc7`，含 #453 進場自動拿指標、#454）。兩處衝突：
  - 遊戲流程宣告：兩邊都加了修訂 17。#453 先合進 `gyo2`，保留修訂 17；本卡的改成修訂 18，排在後面。
  - `ClientWorld.cpp` 的 `GamePage` 掛法：本卡把掛法收到 `SystemMounts.hpp` 的 `OnState`／`inPage`，#453 多掛了 `EnterPlaying`。保留本卡的寫法，用 `OnState` 加上 `EnterPlaying`，兩邊的行為都在。
- **自動合併後要跟著改的**：
  - #453 拿掉了測試的 `Capture`（進場自動拿指標）。本卡有 9 處還在呼叫；7 處在 `Shown()`／`PlaySolo` 之後，兩者已保證遊戲拿到指標，照 #453 的做法刪掉。
  - 另外 2 處在商人頁、倉庫頁的案例中間：出發關頁之後按 E 之前，原本靠那一下點擊讓遊戲拿回指標。照刪之後 `pvp-depart-talk-after-departure`、`pvp-depart-stash-after-departure` 存活：診斷顯示按 E 那一刻 `captured=false`，幾幀後才是 `true`，突變版的 E 也不算遊戲的輸入。改成按 E 之前等遊戲拿回指標（上限 20 幀，同 `PlaySolo`），判定不變。
  - 突變 `pvp-page-loading-stays`：`gyo2` 把 find 改長，自動合併取了那一版，對不到本卡改過的 `ShowLoading`。find 改成 `if (!departing && GameShows(*readiness, *sim))` 那一段，意圖不變（Loading 頁永遠不離開）。
- **規則對照**：
  - `Capture` 未宣告：建置抓到。第一次只看了前 5 個錯誤就刪，漏了 4 處，第二次建置才抓到；中間那次 ctest 跑的是舊的二進位檔，結果不算數。之後的腳本改成建置失敗就停。
  - 兩條突變存活：衝突區的相關突變抓到；ctest 沒抓到（測試本身仍通過）。
  - `pvp-page-loading-stays` 的 find：逐條計數的檢查抓到。

## 驗證

- **本機**（macOS 26.7.1，x86_64，`test` preset）：
  - `1bac9ecaa`（批 1～4）：完整建置無警告（`_deps` 以外），`ctest -L "cpu|shader"` 288／288 通過。
  - `c6c5ef867`（審查修正＋批 5）：完整建置，`ctest -L "cpu|shader"` 289／289 通過（多的一個是 `timeline_model.module`）。
  - `580cb8814`（批 5 審查修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過。
  - 第三輪修正之後（本次提交）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 28／28（`wtl-` 21、`tm-` 7）。B1 與 S6 先寫成失敗的測試再修；`tm-waiting-counted-written` 第一次存活，查出 late-model 那一案靠別的軌的 `NoBinding` 才通過，改用只有一條軌的 timeline 後 killed。
  - `9bfe9483f`（再審 S1）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 world_timeline 26／26（`wtl-` 19、`tm-` 7）；timeline 的檔案這一輪沒改。
  - `46f1ee92a`（純淨再審修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 23／23（`wtl-` 16、`tm-` 7）。B1 先寫成三個失敗的測試再修。
  - `fe05e6cc9`（純淨審查修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 20／20（`wtl-` 14、`tm-` 6）。model、audio 的檔案這一輪沒有改。
  - 寫入閘重建之後（2026-12-04，先 merge `gyo2` `c498bc3d4`）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 world_timeline 33／33（`wtl-` 26、`tm-` 7）、timeline 22／22（timeline 的 `Timeline.hpp` 與合約測試有改，整份重跑），第一次就全殺；整理兩處後重跑 find 在那一段的 5 條，5／5。
  - 重建後的純淨審查（Opus）修正之後（2026-12-04）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 world_timeline 整份 35／36（存活的 `tm-reader-not-registered` 揭露「寫軌的 System 與登記可以不一致」，改成 `AddTrackWriter` 一個入口後退掉那一條，現在 35 條：`wtl-` 28、`tm-` 7）、timeline 整份 22／22；改成一個入口之後重跑 find 在改動處與 `timeline_model` 的 11 條，11／11。
- **突變**：
  - 各批相關的（新加的、find 在改動範圍的、殺它的測試被改的）：audio 3／3、model 15／15、timeline 20／20、world_timeline 18／18（`wtl-` 12、`tm-` 6，批 5 審查修正後重跑）。wrong_failure 三次（`wtl-runs-while-paused`、`tm-no-parent-chain`、`tm-clip-time-ignores-offset`）都是 expect 指到沒失敗的那一行；實際在前一行失敗，改指那一行後 killed。
  - **合併前的完整重跑**（D184，`c6c5ef867`，改動檔案上的全部既有突變）：model 36／36、audio 85／85、timeline 19／19、world_timeline 15／15；`config/modules.csv` 上的 6 條（authority、camera、entity_ids、orchestration、rollback、transform 各 1）5／6。沒殺的 `ei-not-default` 是 build_failed：`gyo2` 的 `net` 列預設帶上、又依賴 `entity_ids`，把 `entity_ids` 改成預設不帶時 configure 就失敗（`GyoUnitRegistry.cmake:192`）。本線沒動這兩列，這條突變在 `gyo2` 上已經過時，轉主會話。audio 的 `mutations-asan.json`、`mutations-tsan.json` 各 1 條要 sanitizer 建置，沒跑。
- **Linux**：沒有跑（本線都是 `cpu` 測試，沒有 Linux 專屬的程式）。
- **L1 三平台**：`c6c5ef867` 手動 dispatch（run 46929728046），linux-x64、windows-x64、macos-arm64 都 success；`580cb8814` 是 run 47058372991；`fe05e6cc9` 是 run 47062091653；`46f1ee92a` 是 run 47066089853；`9bfe9483f` 是 run 47067319660；`2ebb4d579` 是 run 47071019609；重建後的 `cb32c3810` 是 run 47247429000；審查修正後的 head 另外 dispatch。
- **產品批 第 1 步**（2026-12-05，`test` preset，macOS x86_64）：完整建置通過，`ctest -L "cpu|shader"` 294／294 通過（子 Agent 跑一次，改名後卡片會話重跑一次）。相關突變（新加的、find 在 `Fixtures.cpp`／`FixtureView.cpp`／`Rules.cpp`／`EndLeg` 的、殺它的測試輸入有改的）61／61 killed；改名後重跑本批新的 13 條，13／13。network 標籤的測試、L1 這一步沒跑（第 2 步完成後一起）。輸出在主 checkout `build/evidence/v8-arch-gyo2-cutscene-product-deploy-shot/`，檔名以 `step1-` 開頭。
- **產品批 第 2 步**（2026-12-05，`test` preset，macOS x86_64）：完整建置 0 warning，`ctest -L "cpu|shader"` 294／294 通過（補標籤之後重跑整份）。相關突變 90 條：87 killed、2 wrong_failure（補標籤後受影響的 8 條 8／8）、1 存活後拿掉（見上）。network 標籤的測試、L1 待跑；過場沒有實機目視。輸出檔名以 `step2-` 開頭。
- **產品批 審查修正**（2026-12-06，`test` preset，macOS x86_64）：建置 0 warning，`ctest -L "cpu|shader"` 295／295 通過；相關突變 74 條第一次 72 killed（1 存活：商人案少抓指標，補上；1 wrong_failure：手動套用確認以正確標籤失敗，原因未確認），兩條重跑 2／2 killed；過場的 8 個 client 案連跑 5 次都通過。完整突變重跑、L1 待合併前。輸出檔名以 `step3-` 開頭。
- **產品批 修訂 3**（2026-12-06，`test` preset，macOS x86_64）：建置無新警告，`ctest -L "cpu|shader"` 295／295 通過（中間一次 294／295 見上）。相關突變 53 條，第一輪 48 killed，修正後 5／5、受影響的 12 條再跑 12／12，最後全殺；目錄 922 → 926 條。輸出檔名以 `step4-` 開頭。
- **產品批 修訂 3 審查修正**（2026-12-07，`test` preset，macOS x86_64）：建置 0 warning，`ctest -L "cpu|shader"` 第一次 294／295（S2 新案，見上），修正後 295／295。相關突變 61 條（新的、改過的、find 在改動處的、殺它的案例改過的），第一輪 57 killed，修正後重跑 2／2，最後 59／61，沒殺的 2 條都是等價、都退掉（`pvp-depart-skip-left-open` 是這一輪新加的，`pvp-depart-skip-after-end` 見上）。修訂 3 的 head `3c9e1ee0e`：L1 run 47626236752 三平台 success；完整突變重跑 437／439（沒殺的 `pvp-gw-kick-*` 兩條在 `gyo2` 上本來就這樣）。輸出檔名以 `step5-`、`full-` 開頭。
- **產品批 merge `gyo2` 與測試前提修正**（2026-12-08，`test` preset，macOS x86_64）：merge 後 `73e4a7770` 建置 0 warning、295／295；完整突變重跑 477／480（見上）。修正後建置 0 warning，`ctest -L "cpu|shader"` 295／295；殺手案例是「seen late」的突變 9／9；該案 6 個並行 24 次全過。L1：`73e4a7770` 是 run 47669629036（linux-x64 警告閘門失敗，見上），`6925ed490` 是 run 47962850147，三平台 success。輸出檔名以 `step6-`、`full-73e4a7770-`、`merge-73e4a7770-` 開頭。
- **產品批 merge #453、#454**（2026-12-08，`test` preset，macOS x86_64）：建置 0 warning，`ctest -L "cpu|shader"` 295／295。衝突區的相關突變 56 條（`gyo2` 這次帶進的、find 在衝突的掛法與 `EnterPlaying`／`PauseOnRelease` 那一段的、`pvp-page-loading-stays`）54 killed，存活的 2 條修正測試後，殺手案例是那兩案的 6 條重跑 6／6。輸出檔名以 `merge2-` 開頭。
- **沒驗的**：asset 的 `Revision` 那一半熱重載只用換 `shared_ptr` 驗（同一段程式）；DR-1 的 use-after-free 沒在 AddressSanitizer 下重現過，修正是照程式邏輯拿掉解參照；FBX 相機的軸向慣例留給產品批。

