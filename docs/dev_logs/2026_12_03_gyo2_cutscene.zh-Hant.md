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

## 驗證

- **本機**（macOS 26.7.1，x86_64，`test` preset）：
  - `1bac9ecaa`（批 1～4）：完整建置無警告（`_deps` 以外），`ctest -L "cpu|shader"` 288／288 通過。
  - `c6c5ef867`（審查修正＋批 5）：完整建置，`ctest -L "cpu|shader"` 289／289 通過（多的一個是 `timeline_model.module`）。
  - `580cb8814`（批 5 審查修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過。
  - 第三輪修正之後（本次提交）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 28／28（`wtl-` 21、`tm-` 7）。B1 與 S6 先寫成失敗的測試再修；`tm-waiting-counted-written` 第一次存活，查出 late-model 那一案靠別的軌的 `NoBinding` 才通過，改用只有一條軌的 timeline 後 killed。
  - `9bfe9483f`（再審 S1）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 world_timeline 26／26（`wtl-` 19、`tm-` 7）；timeline 的檔案這一輪沒改。
  - `46f1ee92a`（純淨再審修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 23／23（`wtl-` 16、`tm-` 7）。B1 先寫成三個失敗的測試再修。
  - `fe05e6cc9`（純淨審查修正）：完整建置無警告，`ctest -L "cpu|shader"` 289／289 通過；突變 timeline 22／22、world_timeline 20／20（`wtl-` 14、`tm-` 6）。model、audio 的檔案這一輪沒有改。
- **突變**：
  - 各批相關的（新加的、find 在改動範圍的、殺它的測試被改的）：audio 3／3、model 15／15、timeline 20／20、world_timeline 18／18（`wtl-` 12、`tm-` 6，批 5 審查修正後重跑）。wrong_failure 三次（`wtl-runs-while-paused`、`tm-no-parent-chain`、`tm-clip-time-ignores-offset`）都是 expect 指到沒失敗的那一行；實際在前一行失敗，改指那一行後 killed。
  - **合併前的完整重跑**（D184，`c6c5ef867`，改動檔案上的全部既有突變）：model 36／36、audio 85／85、timeline 19／19、world_timeline 15／15；`config/modules.csv` 上的 6 條（authority、camera、entity_ids、orchestration、rollback、transform 各 1）5／6。沒殺的 `ei-not-default` 是 build_failed：`gyo2` 的 `net` 列預設帶上、又依賴 `entity_ids`，把 `entity_ids` 改成預設不帶時 configure 就失敗（`GyoUnitRegistry.cmake:192`）。本線沒動這兩列，這條突變在 `gyo2` 上已經過時，轉主會話。audio 的 `mutations-asan.json`、`mutations-tsan.json` 各 1 條要 sanitizer 建置，沒跑。
- **Linux**：沒有跑（本線都是 `cpu` 測試，沒有 Linux 專屬的程式）。
- **L1 三平台**：`c6c5ef867` 手動 dispatch（run 46929728046），linux-x64、windows-x64、macos-arm64 都 success；`580cb8814` 是 run 47058372991；`fe05e6cc9` 是 run 47062091653；`46f1ee92a` 是 run 47066089853；`9bfe9483f` 是 run 47067319660；本次的 head 另外 dispatch。
- **沒驗的**：asset 的 `Revision` 那一半熱重載只用換 `shared_ptr` 驗（同一段程式）；DR-1 的 use-after-free 沒在 AddressSanitizer 下重現過，修正是照程式邏輯拿掉解參照；FBX 相機的軸向慣例留給產品批。

