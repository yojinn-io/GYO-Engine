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

（驗證、審查的結果在下面補。）
