<!-- batch: old-architecture-target-v2 -->
# 事前宣告：過場動畫（即時渲染）的機制——`timeline` 與 `world_timeline`（`v8-arch-gyo2-cutscene`）

任務卡（過場）2026-12-02（GYO2 重建主會話開；使用者原話「先把能排的機制層排上去，這些都是要做了。」，主會話列機制缺口時漏了過場，使用者補「機制還有一個你沒說，就是過場。」）。修訂 3（2026-12-04）：記下使用者對「素材晚到」的決定——「用Cod的解法，動畫是等加載完成之後才能跳過。」前提（同日更正，HANDOFF `v8-arch-gyo2-cutscene-premise-next-level`；使用者被問「載完＝下一個關卡載完？」時「那不然呢？我加載了個啥？」）：過場自己的素材在開始播之前就已經載好；背景在載的是過場之後要進的關卡，過場用來蓋住這段載入；「載完才能跳過」的「載完」＝下一個關卡載完。同日再更正（HANDOFF `v8-arch-gyo2-cutscene-assets-follow-scene`；使用者：「「過場自己的素材已經到齊」這個是上一個場景的過場需要載入的呀。這是個循環。」）：過場素材屬於它所在的場景（關卡），跟著那個場景載入；產品等下一個場景的 `Ready`，其中包含那個場景的過場素材；沒有另外的「開播前確認」。改第 6.2 節、第 6.9 節的「跳過」各一句。已定的兩點：Engine 只回答「到齊了沒」（`AssetView::Ready`），何時顯示跳過、何時呼叫 `Skip()` 由產品決定，播放器不改（原話「照建議」，HANDOFF `v8-arch-gyo2-cutscene-7a-engine-answers`；沒選的是「播放器拒絕 Skip」）；另開一批 `v8-arch-gyo2-asset-loader-deps` 讓 `TimelineLoader` 宣告片段的引用，讓場景的 `Ready` 群組自己帶上過場素材（「場景 → 過場的 timeline」那一層引用併進同一批），不放進本線，那一批合併之前產品自己列（原話「照建議」，HANDOFF `v8-arch-gyo2-cutscene-7b-loader-deps`；沒選的是「不做」與「只加列舉的純函式」）。細節在 [cutscene-merge-approval.zh-Hant.md](cutscene-merge-approval.zh-Hant.md) 第 7 節第 7 件。修訂 3 稍早的文字把「載完」寫成「過場用到的素材載完」，不成立，已改。修訂 3 不改程式。修訂 2（2026-12-02）：照使用者定的其餘六題改寫（「#416 其他照建議、」，HANDOFF `v8-arch-gyo2-cutscene-q1-q6-q7`、主會話 `1dc10f00`）——Q2 A、Q3 A、Q4 B、Q5 A、Q8 A、Q9 C；九題都有答案，整份宣告的動工前核准仍等使用者本人在主會話說。修訂 1（2026-12-02）：照使用者定的 Q1 A、Q6 A、Q7 A 改寫（HANDOFF `v8-arch-gyo2-cutscene-q1-q6-q7`），第一個用例改成安全屋出發的過場、產品批改名 `product-deploy-shot`；Q2–Q5、Q8、Q9 未動。題目的答案不等於動工前核准。修訂 0：初稿。這一階段只寫事前宣告，交使用者核准；**核准前不寫實作程式**。作者 Opus 5.5／high。

**讀過的程式**：`gyo2` `d522b479`（本卡的分支點）。研究 [cutscene-research.zh-Hant.md](cutscene-research.zh-Hant.md)（#373，以 `gyo2` 3d4da660 為準）引用的 GYO 行號，本份重新對到 `d522b479`；Bevy（`6a911653f`）與 Godot（`94fc09c`）和研究當時是同一個 commit，研究裡的 Bevy、Godot 行號本卡抽查過（`bevy_animation/src/lib.rs:105-111`、`:713`、`:724`、`:1316-1335`，`godot/scene/resources/animation.h:223-229`），仍然對。

**出處**：HANDOFF `v8-arch-gyo2-four-cards-2026-11-27`（開研究卡）、`-skill-cutscene-research-held`（11-28「先研究，很多東西都沒定下來。」Q1–Q8 擱著）、`-research-373-374-merge`（研究併入 gyo2，推薦未經核准）、`-396-373-374-merged`、`-anim-layers-decisions`（D1 第 2 層播放器不進 Engine、D3 `CrossedEvents` 放進 model）、`-model-pose-ik-u1-u2`（U1 A：一次呼叫每個事件最多報一次）、`-mode-config-u2`（Kernel 的帶值 run condition）、`-render-b3-q5-b`／`-403-merged`（熱重載）、`-master-merge-back-timing`（三個工具先不動）、`-render-pipeline-scope`（渲染清單照原樣全做）、`-linux-scope-remote` 與 12-02 的 docker 限制（主會話交代）、`-cutscene-q1-q6-q7`（修訂 1：Q1 A、Q6 A、Q7 A；修訂 2：其餘六題照建議）。安全屋的門與兩期分法以研究 `research/safehouse-prep-phase-research.zh-Hant.md` 修訂 5（PR #414 head `ce824fe24`，本修訂時還沒併入 `gyo2`）為準。批次表 [rebuild-batch-plan.zh-Hant.md](rebuild-batch-plan.zh-Hant.md)〈每批的設計審查〉。

---

## 0. 結論先講

1. **Engine 要提供的是「照時間排的多條軌道」這個機制，不是過場的規則。** 新增兩個 Module，照 `ui`／`world_ui` 的分法：
   - `timeline`（函式庫，`library_only`）：軌道與 key 的型別、插值、`Sample(t)`、事件越過、播放頭（速度、wrap、seek、跳過）、驗證、資料契約 `gyo.timeline` v1 的 codec 與 asset loader。不連 World、不讀時鐘。
   - `world_timeline`（World 端）：播放器元件、綁定表、每幀推進的 System、**軌道種類的登記**（種類名 → 一個有自己存取宣告的 System）、內建種類（`Transform` 三個欄位、`Camera::active`、`PerspectiveProjection::verticalFov`、`Letterbox`）、事件與結束的 `Message`。
2. 「過場」「撤離」「直升機」「安全屋」「出發」不進 Engine（AGENTS §1-6）；名字用 `timeline`（中性）。編輯工具與 Game 只經 `gyo.timeline` 交接（§1-7），**這一條線不做工具**（Q5）。
3. **鎖輸入、相機接管不是 timeline 的職責**：鎖輸入用 Kernel 已有的帶值 run condition（`ResourceEquals`，`engine/ecs/kernel/include/engine/kernel/Conditions.hpp:46`）或 `state_machine` 的 `InState`（`engine/modules/state_machine/include/engine/state_machine/Conditions.hpp:27`）；接管＝另一台相機，timeline 寫它的 `Camera::active`（`engine/modules/camera/include/engine/camera/Camera.hpp:45-48`）。研究的這兩個前提在研究之後都有了答案（第 4 節）。
4. **聯機**：表演性的 timeline 只在 Client 的 Frame World 播、不進模擬、不進一致性雜湊；要「大家同時看」的作者用遊戲自己的訊息帶開始時刻、`Seek` 到對的位置——Engine 不加複製（Q3）。
5. Q1–Q8 重看後，要使用者定的有 8 點、新增 1 點（Q9 淡入淡出），見第 7 節。**九題都已定**：Q1 A（兩個都是 Engine 的 Module）、Q6 A（第一個用例＝安全屋出發的過場）、Q7 A（景深、動態模糊另開渲染 G，排在 D3 之後）（修訂 1）；Q2 A、Q3 A、Q4 B、Q5 A、Q8 A、Q9 C（修訂 2，照建議）。題目的答案不等於動工前核准。
6. 拆成 6 批（照決定），都是 Opus／high；Engine 四批（`audio-offset`、`timeline-core`、`timeline-contract`、`world-timeline`）＋Blender 相機一批＋產品第一個用例一批（`product-deploy-shot`），粗估合計 52～80 小時（未量，只用來排序）。產品那一批等安全屋 S1（`deploy` 門）合併後才動工，開工時再查 `ClientWorld.cpp` 有沒有別的寫者（同一批遊戲檔案不兩個寫者）。

---

## 1. 依據

- AGENTS.md §1：§1-1（Engine 只提供機制）、§1-6（產品的詞不進 Engine）、§1-7（Tool 與 Game 只經資料格式）、§1-9（誤り以 `Result` 回、只告知）、§1-10（預設方便、不綁作者）；§2-1（Bevy 為主參考、讀源碼附行號）。
- 批次表〈每批的設計審查〉第 5 項：偏離 Bevy 時寫衝突點與膠水量。
- 研究 #373 第 1 節的四家比較（Unity Timeline、Unreal Sequencer、Godot `Animation`／`AnimationPlayer`、Bevy `bevy_animation`）本份不重抄；這裡只寫研究之後變了的、和設計要用的。

## 2. 現況（`gyo2` `d522b479`）：研究之後多了什麼、還缺什麼

| 研究當時的前提 | 現在 | 出處 |
|---|---|---|
| model 的事件越過要自己寫 | **已有** `Model::CrossedEvents`（含跨 loop、倒播；U1 A：一次呼叫每個事件最多報一次） | `engine/modules/model/include/engine/model/Animation.hpp:69-87`；HANDOFF `-model-pose-ik-u1-u2` |
| 骨骼取樣與混合 | 第 1 層純函式：`SampleClip`、`Blend`（含逐骨權重）、`ApplyAdditive`、`ComputeModelSpace`；`AnimationClip` 只有 TRS 三個 channel | `Animation.hpp:46-67`、`:121`；`ModelData.hpp:146-155` |
| 第 2 層（播放器）放哪 | **D1：骨骼的第 2 層不進 Engine，遊戲從 tick 推算**（理由：Match 要從 tick 推姿勢、rollback 只有一份狀態） | HANDOFF `-anim-layers-decisions` |
| 鎖輸入要什麼機制 | **已有** Kernel 的帶值 run condition `ResourceEquals<R>(name, value)`；`state_machine` 的 `InState`／`NotInState` | `Conditions.hpp:9`、`:46`；`state_machine/Conditions.hpp:27-35`；HANDOFF `-mode-config-u2` |
| 相機接管 | `Camera{order, active}`、`Letterbox{width, height}`、`PerspectiveProjection{verticalFov,…}`；PvP 的 `PlaceCamera` 寫**所有** `Camera3d` 的 `Transform`（`K::Query<K::Write<T::Transform>, K::With<C::Camera3d>>`） | `Camera.hpp:45-48`、`:66-70`、`:106-109`；`games/object_fps_pvp/src/client/ClientWorld.cpp:765-772` |
| 時鐘 | `ActiveTime{delta, elapsed}`：一般 System 讀到的是這一幀的 virtual time（可暫停）；`RealTime`；單人的暫停＝virtual time 停（`TimeControl`） | `engine/modules/world_time/include/engine/world_time/TimeTypes.hpp:65`、`:93-97`；`ClientWorld.cpp:2222` |
| 音效從中段播 | **仍缺**：`PlayRequest{clip, at, gain, loop}`，只能從第一個 frame 播 | `engine/modules/audio/include/engine/audio/Mixer.hpp:37-55` |
| 音效在 World 裡 | **沒有** World 端的 audio Module：遊戲自己把 `Submitter` 包成 Resource | `ClientWorld.cpp:376`、`:416-417`；`config/modules.csv` 沒有 `world_audio` |
| UI 的連續不透明度 | **仍缺**：顏色來源只有 `Color`、`Select` | `engine/modules/ui/include/engine/ui/UiDocument.hpp:112-122` |
| 開場 | 改成 Engine 的 `boot_logo`（不能跳過、淡出由它做）；`Screen::Splash` 在它底下讀資料 | `engine/modules/boot_logo/include/engine/boot_logo/BootLogoModule.hpp:34-50`；`games/object_fps_pvp/include/object_fps_pvp/client/Screens.hpp:36` |
| 撤離 | 仍是暫停選單的一個按鈕：`SceneRequest{Menu}`＋本機結算；沒有直升機、沒有撤離點。撤離點屬正式地圖、排在第二期（`-core-first-training-safehouse`）；單人撤離後回本機安全屋跳結算彈框（#414 D18） | `games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:104`；`safehouse-prep-phase-research.zh-Hant.md`（`ce824fe24`）第 7 節、D18 |
| 安全屋的門 | **還沒有**：S1 才加 scene 組 `deploy`；「所有在玩的人都開了門」＝這一段結束，第一期回大廳、第二期（E2）換下一段 | `safehouse-prep-phase-research.zh-Hant.md`（`ce824fe24`）`:296`、`:372`、`:501`、`:510` |
| 熱重載 | **已有**（B3 #403）：asset 改了發 `Modified`，改動來源可注入 | HANDOFF `-render-b3-q5-b`、`-403-merged` |
| 渲染 | A 段、B 段已合併（含 `Exposure`、光照與 PBR）；C–F 進行中 | HANDOFF `-396-373-374-merged`；`render-pipeline-declaration.zh-Hant.md:210-229` |
| timeline 的程式 | **沒有**：`git grep -il "timeline\|cutscene" -- engine plugins games` 只命中無關的插值與 net 註解 | 本卡 2026-12-02 查 |

## 3. 前提表

### 3.1 已定、本份不推翻的

| 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|
| Engine 只提供機制；Kernel 的職責是 ECS | AGENTS §1-1、§1-2 | timeline 放 Module，不進 Kernel |
| 產品的詞不進 Engine | AGENTS §1-6 | 名字 `timeline`；格式的欄位名中性 |
| Tool 與 Game 只經資料格式 | AGENTS §1-7 | `gyo.timeline` 由 `timeline` Module 持有 |
| 誤り只告知、不規定處理 | AGENTS §1-9；HANDOFF 異常分級 | 綁不到的實體、沒登記的種類＝告知、不中斷 |
| Bevy 為主參考 | 批次表〈每批的設計審查〉第 5 項 | 第 5.5 節的衝突點表 |
| D1 骨骼第 2 層不進 Engine | `-anim-layers-decisions` | Q1 要說明為什麼 timeline 的播放器和 D1 不衝突（第 7 節 Q1） |
| D3 `CrossedEvents` 在 model；U1 A | `-anim-layers-decisions`、`-model-pose-ik-u1-u2` | timeline 的事件越過照同一條規則，共用一份實作（第 5.2 節） |
| 暫停不作用在混音器上（audio DI 3） | audio 重審 | 過場暫停時配音要 `Stop`，續播靠起始偏移（Q8） |
| 工具線先不動，等基礎功能穩定 | `-master-merge-back-timing` | Q5 A（已定） |
| 渲染清單照原樣全做；景深、動態模糊另加渲染 G（排在 D3 之後） | `-render-pipeline-scope`；`-cutscene-q1-q6-q7`（Q7 A，推翻渲染總宣告第 8 節的這兩項） | 本線不做 G；相機軌道留接景深參數的口（第 6.1 節） |
| 第一個用例＝安全屋出發的過場；播完之後接門原本的行為 | `-cutscene-q1-q6-q7`（Q6 A；「播完之後」是主會話判，照 #414 修訂 5） | 過場只負責在門的觸發與後續之間播完，不定義後續（第 6.9 節） |

### 3.2 Engine 還是作者（逐項）

判法：Engine 要解決＝只有 Engine 做得到，或多個產品都要、作者各寫一份會分歧（含資料格式要有一個持有者）。

| 項目 | 歸屬 | 理由 |
|---|---|---|
| 軌道、key、插值、事件越過、播放頭 | **Engine**（`timeline`） | 純計算作者寫得出來，但資料格式要讓 Tool 與 Game 交接，格式的持有者必須是大家都依賴的地方；四家裡三家放引擎或官方套件 |
| `gyo.timeline` 格式 | **Engine**（`timeline` 持有） | 同 `gyo.ui` 由 `ui` 持有、資料在產品 |
| 播放器元件、推進、綁定、種類的登記 | **Engine**（`world_timeline`），Q1 A 已定 | 綁定與「種類 → 寫法」的語意要和工具的預覽一致；作者各寫一份會分歧 |
| 內建種類（`Transform`、`Camera`、`Letterbox`） | **Engine**（便利，§1-10） | 寫的是 Engine 的元件 |
| 產品元件的種類（旋翼轉速、`UiBindings` 字幕、音效） | **作者**（用 Engine 的登記口） | 寫的是產品的資料或產品包的 `Submitter`；UI 與音效的理由見第 6.4、6.3 節 |
| 何時播、播的時候遊戲怎麼樣（鎖輸入、藏 HUD、切場景） | **作者** | 遊戲規則；用現有的 run condition、`state_machine` |
| 聯機時誰看得到、要不要同時看 | **作者** | 遊戲規則；Engine 給 `Seek` 就夠（Q3） |
| 編輯工具 | **作者／Tool**（之後） | 「Engine 不承擔工具職能」；Q5 |
| 音效從中段播 | **Engine**（`audio`），Q8 | 只有混音器做得到 |
| UI 的連續不透明度、全畫面淡入淡出 | **Engine**（`ui` 或渲染），Q9 | 只有 UI／渲染做得到；但不是本線的機制 |

## 4. Q1–Q8 照現在的 gyo2 重看

| # | 研究的問題 | 研究之後有沒有答案 | 本份的處理 |
|---|---|---|---|
| Q1 | 播放器放哪 | 研究之後多了 D1（骨骼第 2 層不進 Engine），要說明兩者的差別 | **已定 A**（修訂 1） |
| Q2 | 和動畫片段共用格式 | **部分**：D3 把 `CrossedEvents` 放進 model，所以「共用插值」的那一份已經有了落點；合不合一仍沒定 | **已定 A**（修訂 2） |
| Q3 | 時鐘 | **部分**：`ActiveTime`／`RealTime` 都有了（`TimeTypes.hpp:65`、`:93`）；Frame World 與 Sim World 分開（`ClientWorld.cpp` 的 Frame／Sim）；DET-0（跨平台浮點）仍未解 | **已定 A**（修訂 2；併入聯機的問題） |
| Q4 | 鏡頭路徑的來源 | **部分**：使用者 12-02 在持握線說「烘成新的 FBX、統一資產管理」、自己做 Blender（`-tp-holding-q1-q5`）——Blender 已是使用者的動畫工具 | **已定 B**（修訂 2） |
| Q5 | 編輯工具什麼時候做 | **部分**：熱重載已有（#403），手寫 JSON 能即時看；使用者 11-28「三個工具先不動，等基礎功能穩定」 | **已定 A**（修訂 2） |
| Q6 | 第一個用例 | **前提變了**：開場已改成 Engine 的 `boot_logo`、不能跳過，研究推薦的 (a)「開場換成 timeline」不成立 | **已定 A**（修訂 1；side chat 重寫的選項：安全屋出發的過場） |
| Q7 | 景深、動態模糊 | **沒有**：渲染總宣告第 8 節仍把 DOF、motion blur 列在「不做／留給別條線」（`render-pipeline-declaration.zh-Hant.md:259`，「Bevy 有，清單沒點名」），修訂 0 時沒有決定改它 | **已定 A**（修訂 1；另開渲染 G） |
| Q8 | 音效從中段播 | **沒有**：`PlayRequest` 仍無起始偏移（`Mixer.hpp:37-55`） | **已定 A**（修訂 2） |
| （研究 3.1） | 鎖輸入要不要進 timeline | **有**：帶值 run condition 已實作（`Conditions.hpp:46`） | 不列決策點；卡片判「不進 timeline」（第 7.1 節） |
| （研究 3.1） | 相機接管 | **有**：`Camera::active`、`order` 照 Bevy（`bevy_camera/src/camera.rs:392`、`:395`） | 不列決策點；卡片判「另一台相機＋activation 軌道」 |
| （新） | 淡入淡出 | 研究 3.4 的 UI alpha 缺口仍在，且研究的 A、B 只為「開場」用例而問 | 新題 Q9：**已定 C**（修訂 2） |

## 5. 設計

### 5.1 分層與依賴

```text
games/object_fps_pvp（觸發、綁定表、字幕與音效的種類、鎖輸入、跳過的按鍵、切場景）
        │
world_timeline（播放器元件、推進 System、種類的登記口、Transform／Camera／Letterbox 的種類、Message）
        │      依賴：timeline、world_time、world_asset、transform、camera
timeline（函式庫：軌道、key、插值、事件越過、播放頭、驗證、gyo.timeline 的 codec 與 loader）
        │      依賴：math、json、asset
core（math）← model 與 timeline 共用的 key 搜尋與事件越過（第 5.2 節）

tools/（之後，Q5）：timeline 編輯器，只認 gyo.timeline 與 timeline 的取樣函式
```

`world_timeline` 不依賴 `audio`、`ui`、`world_ui`、`world_render`、`model`；寫那些東西的種類由各自的使用者用登記口加（第 6 節）。Q4 選 B 時，「model 節點」種類放在 `model-node-track` 那一批定的位置（第 9 節）。

### 5.2 `timeline`：函式庫

- **三種軌道**（研究 1.5 節「四家的共同點」）：
  - **曲線軌**（curve）：key＝（時刻、值、插值）。值的型別：`float`、`vec3`、`quat`、`color`（線性 RGBA）、`bool`、`string`。插值：`step`、`linear`（`quat` 用最短路徑 slerp）、`smooth`（Catmull-Rom，經過每個 key；`vec3`、`float`、`color`）。`bool`、`string` 只能 `step`。
  - **片段軌**（segment）：區段＝（開始、結束、asset id、片段名或空、片段內的起始偏移、速度）。用來放「某段時間播某個 clip」：骨骼片段、音效、Q4 的 Blender 相機。取樣回答「t 時有哪些區段在播、各自播到片段的第幾秒」（Unity 的 clip on track、Godot `AudioKey::start_offset`）。
  - **標記**（marker）：（時刻、名字、payload 字串、跳過時發不發）。
- **取樣**：連續值在任何 t 都能求（和歷史無關）；標記只在「越過」時報。事件越過的規則**和 `Model::CrossedEvents` 同一份**（`Animation.hpp:69-87`：向前 `[from, to)`、向後 `(to, from]`、Clamp 碰到端點報一次、Loop 跨圈、一次呼叫每個最多一次）。共用的做法：把 key 的二分搜尋與事件越過提到 `core` 的 math（model 與 timeline 都呼叫）；`model` 的公開函式簽名與行為不變，`tests/common/model/` 的測試一條不改就是守衛（第 10 節）。
- **播放頭**（`Playhead`，純值）：時刻、速度（可為負）、wrap（`Clamp`／`Loop`，沿用 model 的語意）、暫停。`Advance(delta)` 回傳越過的標記；`Seek(t, 補發／不補發)`（照 Bevy `set_seek_time` `lib.rs:713`／`seek_to` `lib.rs:724`）；`Skip()`＝跳到結尾、套用最後的值、只報標了「跳過時也發」的標記（照 Unreal 的 Go to End and Stop＋Keep State）。
- **驗證**：時刻有限且遞增、值有限、型別與插值相容、片段區段的開始 ≤ 結束、時長 ≥ 每個時刻。違反回 `Result` 的錯誤碼（§1-9）。
- **不做**：不讀時鐘（推進收 delta，同 model 第 1 層）、不連 World、不認得任何「種類」（種類是 World 端的）。

### 5.3 資料契約 `gyo.timeline` v1

- JSON，經 JSON Module；asset 型別 `timeline`；loader 由 `timeline` 提供、產品在 `Configure` 登記（同 `gyo.ui`）。
- 欄位只寫中性的東西：`schema`、`version`、`duration`、`wrap`；`tracks[]`：`kind`（種類名，字串）、`binding`（綁定名，字串）、`type`（值的型別）、`keys[]` 或 `segments[]`；`markers[]`。
- **種類名與綁定名是值，不是欄位名**；產品的詞只出現在值裡（例：`"binding": "shot_camera"`、marker 的 `"name": "done"`）。
- 資料裡寫 `type`，是因為 loader 在函式庫裡、看不到 World 端的種類登記；World 端綁定時再比「種類要的型別」與資料的 `type`，不合＝告知（第 5.4 節）。
- 引用別的 asset（音效、模型）用 asset id；字幕的值放 line ID（Ink 研究 Q4 的約定），字串表由產品。
- 例子（只示意形狀；最終的欄位名在 `timeline-contract` 那一批定，交合併前核准）：

```json
{
  "schema": "gyo.timeline", "version": 1, "duration": 6.0, "wrap": "clamp",
  "tracks": [
    { "kind": "transform.translation", "binding": "shot_camera", "type": "vec3",
      "keys": [ { "t": 0.0, "value": [0, 2, 8], "interp": "smooth" }, { "t": 6.0, "value": [4, 6, 0] } ] },
    { "kind": "camera.active", "binding": "shot_camera", "type": "bool",
      "keys": [ { "t": 0.0, "value": true } ] },
    { "kind": "subtitle", "binding": "hud", "type": "string",
      "keys": [ { "t": 1.0, "value": "line.depart" } ] },
    { "kind": "sound", "binding": "sfx", "segments": [ { "start": 0.5, "end": 4.0, "asset": "sounds/wind.wav", "offset": 0.0 } ] }
  ],
  "markers": [ { "t": 6.0, "name": "done", "on_skip": true } ]
}
```

### 5.4 `world_timeline`：World 端

- **元件**：`TimelinePlayer`（asset handle、`Playhead`、時鐘 `Active`／`Real`，預設 `Active`）；`TimelineBindings`（綁定名 → `EntityId`，由觸發的一方給：Unity `SetGenericBinding`、Unreal Possessable）。
- **推進 System**：`Main`／`PostUpdate`，在 `TransformPropagate`（`engine/modules/transform/include/engine/transform/TransformModule.hpp:35`）與 camera 的 `CameraUpdate` 之前（照 Bevy `advance_animations`＋`animate_targets` 在 `PostUpdate`、`.before(TransformSystems::Propagate)`，`lib.rs:1316-1335`）。讀 `ActiveTime`（遊戲暫停時過場也停）或 `RealTime`；越過的標記發 `TimelineMarker` Message（播放器實體、名字、payload）；Clamp 播到結尾發一次 `TimelineFinished`；片段軌的區段進入／離開發 `TimelineSegment` Message（給音效、骨骼這類「要在開始那一刻做事」的使用者）。
- **種類的登記口**：`RegisterTimelineKind<Value, Component>(setup, "kind", 寫法)` 掛一個 System：讀播放器、對每條該種類的軌取樣、寫綁定實體的元件。每個種類是**自己的 System、有自己的存取宣告**（Kernel 要求宣告寫入）；寫法是作者給的小函式（`Transform` 的一個欄位約 5 行）。
- **內建種類**：`transform.translation`、`transform.rotation`、`transform.scale`、`camera.active`、`camera.fov`（`PerspectiveProjection::verticalFov`）、`camera.letterbox`（`Letterbox` 的比例）。
- **失敗只告知**：綁定名沒給、實體沒有那個元件、種類沒登記、型別不合——發一則診斷（logging 的 warn，照異常分級），那一條軌不寫、其他軌照跑。
- **熱重載**：asset 發 `Modified` 時播放器換新的資料、時刻不變（工具預覽與手寫 JSON 的迴圈靠它）。
- **不做**：不鎖輸入、不藏 HUD、不切場景、不改相機以外的 Engine 狀態；不進一致性雜湊；不 despawn 播放器（播完留著，作者決定）；不還原狀態（Unreal 的 Restore State：原值是作者的，要還原的作者自己記）。

### 5.5 和 Bevy 的衝突點與膠水量

| 點 | Bevy | GYO | 衝突的原因 | 膠水 |
|---|---|---|---|---|
| 寫到任意欄位 | curve 帶閉包（`animated_field!`，`animation_curves.rs:794-801`），`curves` 標 `#[reflect(ignore)]`（`lib.rs:106-107`），所以任意欄位的 clip 進不了檔案 | 資料只放種類名；寫法查登記口 | §1-7 要資料檔單獨存在、Tool 不認得產品程式；GYO 沒有反射 | 每個種類一個小函式＋一個 System（內建 6 個） |
| 誰寫目標 | 一個 `animate_targets` System、`ambiguous_with_all()`（`lib.rs:1325-1330`），用 `EntityMutExcept` 寫任何元件 | 每個種類一個 System，存取宣告各自寫 | GYO 的 Kernel 要宣告寫入；一個「什麼都寫」的 System 會和所有 System 衝突 | 登記口的模板（約 40 行） |
| 目標的識別 | `AnimationTargetId`（UUID，由名字雜湊，`lib.rs:1344`）＋`AnimatedBy` | 綁定名 → `EntityId`，觸發的一方給 | GYO 不在實體上放 UUID；同一份 timeline 要能綁不同的實體（Unity、Unreal 的 binding） | 綁定表元件 |
| timeline 與骨骼片段 | 同一個 `AnimationClip` | 分開；timeline 的片段軌引用 model 的片段（Q2） | 骨骼片段來自 FBX、已核准的 `AnimationClip` 只有 TRS | 共用 key 搜尋與事件越過（提到 core） |
| 核心有沒有 timeline | 沒有（生態的 tween crate 沒有檔案格式） | 有 | §1-7 的格式要有持有者 | — |

### 5.6 跳過、暫停、seek

| 操作 | 規則 | 根據 |
|---|---|---|
| 暫停 | `Active` 時鐘跟著遊戲暫停；或播放頭暫停。連續值停在當下 | 四家都有 |
| 改速度 | `speed`，可為負 | Bevy `lib.rs:576-598`；Godot `play_backwards` |
| 跳轉 | `Seek(t, 補發／不補發)` | Bevy `lib.rs:713`、`:724` |
| 跳過 | 到結尾、套用最後的值、只發 `on_skip` 的標記；發 `TimelineFinished` | Unreal Go to End and Stop＋Keep State |
| 音效在暫停、跳轉、跳過時 | 片段軌的 `TimelineSegment` 告訴使用者「離開了」「從第幾秒進入」；使用者 `Stop`、再以偏移 `Play`（Q8） | audio DI 3；Godot `AudioKey::start_offset` |

## 6. 和其他線的關係

### 6.1 相機（`camera`）

另一台相機實體（綁定名由產品取），timeline 寫它的 `Transform`、`verticalFov`、`active`；遊戲相機不改。**產品要改一處**：`PlaceCamera` 現在寫所有 `Camera3d` 的 `Transform`（`ClientWorld.cpp:767`），會蓋掉過場相機；產品批給玩家相機加一個標記並改 query（產品的程式，不改 Engine）。遊戲相機與過場相機之間的混合（Unreal Can Blend、Cinemachine Ease）第一版不做；要做時是一種種類（兩個 `Transform` 依權重），不改 camera。

**以後接景深**（Q7 A，渲染 G 排在 D3 之後）：G 加了景深的元件（例：焦距、光圈；名字與放在哪由 G 定）之後，`world_timeline` 這一側或 G 的膠水加 `float` 曲線軌的種類去寫它，**`gyo.timeline` 格式不變**、`version` 不升——同內建的 `camera.fov`。Bevy 也是這個形：`DepthOfField` 是掛在相機實體上的普通元件（`bevy/crates/bevy_post_process/src/dof/mod.rs:76-79`，欄位 `focal_distance` `:88`、`aperture_f_stops` `:115`），`MotionBlur` 同樣（`motion_blur/mod.rs:73-76`，`shutter_angle` `:98`）；動畫寫它們和寫 `Projection` 一樣是寫元件的欄位。本線不替 G 寫設計，`world-timeline` 那一批也不先放空的種類。

### 6.2 輸入（`input`）

Engine 沒有 action map（`engine/modules/input/include/engine/input/Input.hpp` 只有鍵、滑鼠、文字）。鎖輸入＝遊戲把自己的操作 System 掛 `ResourceEquals` 或 `InState` 的 run condition；跳過＝遊戲讀按鍵、呼叫 `Skip`。**過場之後要進的關卡載完之後才能跳過**（修訂 3，使用者 2026-12-04）：顯不顯示「按鍵跳過」、接不接受按鍵、什麼時候呼叫 `Skip` 由遊戲決定；Engine 只回答「到齊了沒」（`AssetView::Ready`，遊戲把下一個關卡的 Handle 放進群組），播放器不擋 `Skip`。過場素材跟著它所在的場景載入，開始播的時候已經載好；下一個場景的「載完」包含那個場景的過場素材，沒有另外的開播前確認。另一批 `v8-arch-gyo2-asset-loader-deps` 補上「場景 → 過場的 timeline → 片段的素材」的引用宣告之後，問下一個場景的 Handle 就涵蓋；那一批合併之前，遊戲自己把過場的 timeline 與片段指的 asset 照種類 `Load`、放進場景的群組一起問。細節在合併核准頁第 7 節第 7 件。timeline 不加「鎖輸入」旗標（Unreal 能內建是因為 PlayerController 有移動輸入的概念）。

### 6.3 音訊（`audio`）

- 片段軌的區段進入時，使用者（第一版是遊戲）呼叫 `Submitter::Play`，`at`＝那一幀的時間基準＋區段開始與那一幀的差；混音器把時間點換成取樣位置，聲音對得準。
- 從中段播（暫停後續播、跳轉、熱重載後）要 `PlayRequest` 的起始偏移（Q8）。
- **音效的種類放遊戲**：Engine 沒有 World 端的 audio Module，`Submitter` 由遊戲包成 Resource（`ClientWorld.cpp:416-417`）。`world_timeline` 只發 `TimelineSegment`，不碰混音器。
- 碰到的檔：`engine/modules/audio/include/engine/audio/Mixer.hpp`、`src/VoiceMixer.cpp`、`src/PlayheadBoard.hpp`（只在 `audio-offset` 那一批）。

### 6.4 model 動畫

- 骨骼片段軌：區段給（片段、片段內時刻、權重），使用者（遊戲的擺姿勢 System）呼叫 `SampleClip`。timeline 不擺骨頭，和 D1「第 2 層不進 Engine」一致。
- 共用 key 搜尋與事件越過：`timeline-core` 動 `engine/modules/model/src/Animation.cpp` 的內部；公開簽名與行為不變。
- Q4 選 B：Blender 的相機動畫經現有的 FBX loader 烘成片段，「model 節點」種類取某個節點在 t 的模型空間位置、寫進相機的 `Transform`。fov 不從 FBX 讀（要改 `fbx` 格式加版本；用 timeline 的 `camera.fov` 軌）。

### 6.5 UI 字幕（`ui`、`world_ui`、`text`）

字幕＝`string`、`step` 的曲線軌；種類由遊戲登記，寫產品的 `UiBindings` 的一個 key，UI 文件照 binding 顯示。**種類放遊戲而不放 Engine 的理由**：`world_timeline` 依賴 `world_ui` 會把 `ui`、`text`、`input`、`window` 都拉進來；為一個約 15 行的種類開一個膠水 Module（先例 `window_camera`、`camera_render`）在只有一個使用者時成本大於收益。這是卡片的判斷（第 7.1 節），使用者要它進 Engine 就在 `world-timeline` 那一批加一個膠水 Module。連續的不透明度見 Q9。

### 6.6 網路

- timeline 只在 Client 的 Frame World；Sim World、Match 不知道它；不進一致性雜湊、不複製。
- 觸發來自遊戲狀態：「全員開了門」「撤離成功」這種事要在 Match 的模擬裡定（tick、權威），Client 收到後各自播。
- 「大家同時看」：Match 用遊戲自己的訊息帶開始的 tick，Client 換成時間、`Seek` 到對的位置——Engine 不必加東西（Q3 B 才要 Engine 承擔 Sim World 的決定性）。
- 和 I4-net（`local_e64fe334`，進行中）：不碰同一批檔案。撤離的過場不在本線（Q6 A 改成安全屋出發），之後要做時由撤離那條線（#414 S2）決定怎麼觸發。

### 6.7 渲染（C–F 進行中）

timeline 機制不依賴渲染批；unlit 下也能完整驗收。寫渲染參數的種類（`Exposure`〔B4 已有〕、光的強度、D1 的 grading）是之後由 `world_render` 這一側或膠水加的種類，**不改 `gyo.timeline` 格式**。和 C–F 四張卡不碰同一批檔案。景深、動態模糊是渲染 G（Q7 A），本線不做；接法見第 6.1 節。

### 6.8 其他

- 模式配置（`v8-arch-gyo2-mode-config`）：這個模式掛不掛過場的 System 與哪些 timeline asset，由模式決定。
- Ink（對話）：Ink 的指令讓產品開一段 timeline、timeline 的標記讓產品推 Ink；都是產品的膠水，本線不做。
- 持握線 #410、出拳 #397：改 `ClientWorld.cpp` 的動畫部分；產品批開工時再查它們合併了沒有（第 9.2 節）。

### 6.9 安全屋的門（第一個用例，Q6 A）

- **觸發與後續都是門的**：「所有在玩的人都開了門」由 S1 判（多人在 Match、單人在 `Solo` 槽）；後續照 #414 修訂 5——第一期照 `after_last: leave` 回大廳（單人回單人房），第二期（E2）換到下一段。過場只插在兩者之間、播完才接後續；**過場不定義後續**（主會話判）。
- **過場**：全員開門後播一段（相機拉遠、門打開）。門打開＝門的實體的 `Transform` 曲線軌（內建種類），或門的 model 片段（片段軌，遊戲擺）；產品批照 S1 放的門選。
- **多人時「播完才接後續」由誰等**：後續是 Match 的動作（第一期回大廳、第二期換 World），Client 各自播（Q3 A 的路）。產品批的做法是 Match 照 timeline 的長度延後後續、Client 收到開始的 tick 後 `Seek` 到對的位置；長度從同一份 `gyo.timeline` 讀（`timeline` 是不連 World 的函式庫，TL-1，Match 也能讀）。這是遊戲的程式，不改 Engine。
- **跳過**：過場之後要進的關卡載完之後才能跳過（修訂 3）；在那之前不顯示、不接受跳過。過場素材跟著它所在的場景載入，開始播的時候已經載好；下一個關卡的「載完」包含它的過場素材。多人時後續由 Match 決定時間，本機跳過只能提早看到最後一格、不能提早換段；單人可以真的提早接後續。這一點由產品批動工前列出、照 S1 的「全員開門」計數一起定（第 9.1 節第 6 條）。
- **鎖輸入**：過場中玩家的操作 System 掛 run condition（第 6.2 節）；門已開、段要結束，不必還原。
- **依賴**：S1 合併（`deploy` 組與「全員開門」）；第二期的換段（E2）不是前置——過場只接「後續」這個點，第一期和第二期接法相同。

## 7. 要使用者定的（九題都已定：修訂 1、修訂 2）

修訂 2 的使用者原話：「#416 其他照建議、」。各題保留修訂 0 的選項與理由當紀錄；比過、沒選的選項與理由就是各題寫的那些。

### Q1 播放器放哪（**已定 A**，修訂 1）

使用者原話（依序）：「Q1：播放器能不能放在Module」、「Q1 選 A，Q6 選 A，Q7 選 A」。A 就是兩個都做成 Engine 的 Module、作者自選登記（形同 `ui`／`world_ui`）。以下保留修訂 0 的選項與理由當紀錄。

- **A**：`timeline`（函式庫）＋`world_timeline`（World 端播放器、推進、種類登記）都在 Engine。
- **B**：Engine 只放 `timeline`（函式庫＋格式）；播放器、推進、綁定由遊戲寫（和 D1 骨骼的分法一樣）。
- **C**：全在遊戲。

**修訂 0 推薦 A**。D1 讓骨骼的播放器不進 Engine，理由是「Match 要從 tick 推姿勢、rollback 只有一份狀態」——命中判定要用姿勢；timeline 是表演，只在 Frame World（Q3 A），沒有這個理由。綁定與「種類 → 寫法」的語意要和之後的工具預覽一致，作者各寫一份會分歧；Bevy 的 `AnimationPlayer` 也在 `bevy_animation` 裡（`lib.rs:1316-1335`）。B 便宜約 14～20 小時，但第二個產品要重寫播放器、種類的登記沒有共同的口。C 讓格式沒有持有者（§1-7）。證據：研究第 2.1 節、本份第 5.4、5.5 節。

### Q2 和骨骼片段共用格式（**已定 A**，修訂 2）

- **A**：分開。`gyo.timeline` 的片段軌引用 model 的片段（asset id＋片段名）；共用的只有 key 搜尋與事件越過（提到 core）。
- **B**：合一。把 `AnimationClip` 擴成任意欄位的軌道（Bevy、Godot 的形）。
- **C**：什麼都不共用，連事件越過也各寫一份。

**修訂 0 推薦 A**（已採）。偏離 Bevy：Bevy 能合一，是因為它的 curve 帶閉包、任意欄位的 clip 不進檔案；GYO 的 timeline 必須進檔案（§1-7），骨骼片段來自 FBX。B 要改已核准的 `AnimationClip`（只有 TRS，`ModelData.hpp:146-155`）並讓 model 依賴 World 端的寫法（違反 MD-3 的「沒有 World」）。C 讓 U1 A 的規則寫兩份、之後分歧。膠水：把兩個內部函式提到 core。證據：研究第 5 節；本份第 5.2 節。

### Q3 時鐘與聯機（**已定 A**，修訂 2）

- **A**：只在 Client 的 Frame World；預設 `ActiveTime`（遊戲暫停時停）、可換 `RealTime`；聯機時各 Client 本地播，要同時看的由遊戲帶開始時刻＋`Seek`。
- **B**：現在就承諾也能在 Sim World 照 tick 跑、各平台結果一致（要先解 DET-0 類的浮點一致性）。

**修訂 0 推薦 A**（已採），取樣保持純函式、不擋 B。B 沒有點名的需求（「直升機要在起飛前上去」是遊戲狀態，不是過場），而 model 第 1 層已寫明「各平台最後幾位可能不同」（`Animation.hpp:21-24`）。證據：研究第 4 節；本份第 6.6 節。

### Q4 鏡頭路徑從哪來（**已定 B**，修訂 2）

- **A**：只有 timeline 的 key（手寫 JSON＋熱重載）；Blender 相機之後再說。
- **B**：key＋Blender 的 FBX 相機動畫（多一批 `model-node-track`）。

**修訂 0 推薦 B**（已採，多一批 `model-node-track`）。使用者 12-02 已在持握線用 Blender 做動畫、要「烘成新的 FBX、統一資產管理」（`-tp-holding-q1-q5`）；沒有編輯工具時（Q5 A），複雜的鏡頭在 Blender 調比手寫 JSON 實際。代價：多 6～10 小時；座標要在 Blender 裡放地圖的參考；fov 不從 FBX 讀。A 省這一批，但第一個用例的鏡頭只能是幾個 key 的簡單移動。證據：研究第 6 節；本份第 6.4 節。

### Q5 編輯工具什麼時候做（**已定 A**，修訂 2）

- **A**：這條線不做。手寫 JSON＋Blender（Q4 B）＋熱重載。
- **B**：和 Engine 的四批同時做 `tools/` 的 timeline 編輯器。

**修訂 0 推薦 A**（已採）。使用者 11-28 定「三個工具先不動，等基礎功能穩定」（`-master-merge-back-timing`），timeline 編輯器也是工具線；熱重載（#403）已讓「改 JSON → 看畫面」成迴圈；預覽要的光照、陰影（C 段）還在做。成熟方案（Unity、Unreal、Godot）都有編輯器，所以工具遲早要做，不是「先手動」——是排在基礎穩定之後。

### Q6 第一個用例（**已定 A**，修訂 1；選項由 side chat 重寫）

- **A（已選）**：安全屋出發的過場——全員開門後播一段（相機拉遠、門打開），播完接門原本的後續（第一期回大廳、第二期換下一段）。等安全屋 S1 的 `deploy` 門。設計見第 6.9 節。
- B：進訓練圖時的短過場。
- C：產品先不接，只在測試場景驗收。
- D：整條過場線延後。

修訂 0 推薦的「單人撤離過場、播完回主選單」不成立，有兩個原因：撤離屬正式地圖、已往後排（`-core-first-training-safehouse`）；單人撤離後不回主選單，而是回本機安全屋跳結算彈框（#414 D18）。「播完之後」不由過場定義，接 #414 那扇門原本的行為（主會話判，PR #414 head `ce824fe24` 修訂 5）。A 照樣驗得到相機接管、鎖輸入、跳過，且多了多人的情況（Match 觸發、Client 各自播），正好走 Q3 A「遊戲帶開始時刻＋`Seek`」那條路。

### Q7 景深、動態模糊（**已定 A**，修訂 1；和修訂 0 的推薦 B 不同）

- **A（已選）**：加進渲染管線的清單，另開一批（渲染 G），排在 D3 之後。
- B：先不加（修訂 0 的推薦）。

**決定**：推翻渲染總宣告第 8 節把 DOF、motion blur 列為「不做／留給別條線」那一點（`render-pipeline-declaration.zh-Hant.md:259`）；批次表〈機制層總覽〉已加「G 景深＋動態模糊」（主會話 `8f843ffd`）。理由（使用者）：過場的鏡頭通常需要景深，事後再加就得回頭改渲染線。

**本線怎麼接**：不替 G 寫設計、不改格式；相機軌道那邊寫明以後可以接景深參數（第 6.1 節）。G 做出來之後加 `float` 曲線軌的種類即可。

### Q8 音效從中段播（**已定 A**，修訂 2）

- **A**：`PlayRequest` 加起始偏移（以 frame 計；loop 的第一圈從偏移、之後從頭），一批 `audio-offset`。
- **B**：先不做：暫停、跳轉時配音只停、不續播。

**修訂 0 推薦 A**（已採：一批 `audio-offset`，排在產品批之前）。暫停後續播、跳轉、熱重載後的預覽都要；三個參考實作都有：kira `StaticSoundSettings::start_position`（`kira/crates/kira/src/sound/static_sound/settings.rs:12`）、Godot `AudioKey::start_offset`（`animation.h:225`）、miniaudio `ma_sound_seek_to_pcm_frame`（`miniaudio.h:384`）。改 audio 的公開介面（上段）。可以和 `timeline-core` 同時做（不碰同一批檔案）。

### Q9 淡入淡出（新；**已定 C**，修訂 2）

- **A**：`gyo.ui` 加「binding 給的不透明度」（契約 v3），另開 UI 的一批。
- **B**：全畫面的淡入淡出做成渲染或 camera 的功能（`boot_logo` 自己有一個淡出的 pass，`BootLogoModule.hpp:49-50`，可當參考）。
- **C**：這條線不做淡入淡出；第一個用例用切（cut）＋黑邊。

**修訂 0 推薦 C**（已採）。淡入淡出是 UI 或渲染的機制，不是 timeline 的：timeline 只要有 `float` 軌就能驅動它，等 A 或 B 做出來，加一個種類即可、格式不變。A 對 HUD、選單也有用，建議主會話另排進 UI 線（本卡不開；要不要排由主會話與使用者定）。

### 7.1 卡片照源碼、命名規範自己判的（隨動工前核准一併核准）

1. Module 名 `timeline`、`world_timeline`（中性；同 `ui`／`world_ui`）。
2. 鎖輸入、藏 HUD 不進 timeline（第 6.2 節；帶值 run condition 已有）。
3. 相機接管＝另一台相機＋`camera.active` 軌（Unity Activation、Unreal Camera Cut 同形）。
4. 三種軌道（曲線、片段、標記）；插值 `step`／`linear`／`smooth`（Catmull-Rom）；不做帶切線的 Hermite（glTF 的 cubic spline 有，手寫 JSON 用不到；要時加插值種類、`version` 不升）。
5. 事件越過與 model 共用一份、規則照 U1 A。
6. 每個種類一個 System（第 5.5 節第 2 列）。
7. 字幕、音效的種類放遊戲（第 6.3、6.5 節）。
8. 播完不 despawn、不還原狀態；熱重載換資料、時刻不變。
9. 失敗只告知、那一條軌不寫。

## 8. 範圍與不碰

**做**：第 9 節的批（照決定）。

**不碰**：Kernel、編排層；`net`、`authority`、`rollback`；Match 的流程與 Engine 側（產品批只在門的後續之前加「等過場的長度」，第 6.9 節）；`ui`、`world_ui` 的契約（Q9 C）；渲染的批（C–F）；`boot_logo`；工具（Q5 A）；`fbx` 格式（fov 不從 FBX 讀）；Ink；撤離（正式地圖，往後排）；渲染 G（景深、動態模糊，Q7 A 另開）；安全屋的門的觸發、計數與後續（S1、E2 的）；`model` 的公開介面與行為。

## 9. 拆批（照決定）

```text
v8-arch-gyo2-cutscene
├─ audio-offset         high｜混音器從 clip 中段開始播（Q8 A；和 core 同時）
├─ timeline-core        high｜timeline 函式庫：三種軌道、插值、播放頭、事件越過；和 model 共用一份
├─ timeline-contract    high｜gyo.timeline v1 的 codec、loader、範例檔
├─ world-timeline       high｜播放器、推進、種類的登記口、6 個內建種類、Message、熱重載
├─ model-node-track     high｜Blender 相機動畫：引用 model 片段的節點（Q4 B）
└─ product-deploy-shot  high｜安全屋出發的過場（Q6 A；等 S1 合併）
```

| 批 | 內容 | 段別（根據） | 實作者／審查者／驗證者（模型／檔位） | 前置 | 估 |
|---|---|---|---|---|---|
| `audio-offset` | `PlayRequest` 起始偏移；`VoiceMixer` 從偏移讀；loop 第二圈起從頭；`Playhead::clipFrame` 含偏移；`audio.zh-Hant.md` Contract 更新 | 上段（公開介面） | Opus／high、Opus／high、Opus／high | — | 6～10 h |
| `timeline-core` | 第 5.2 節；把 key 搜尋與事件越過提到 core、model 改呼叫它 | 上段（新公開介面；動 model 內部） | 同上 | — | 10～16 h |
| `timeline-contract` | 第 5.3 節；codec、loader（型別 `timeline`）、驗證、範例檔、新頁 `timeline.zh-Hant.md` | 上段（資料形式） | 同上 | core | 8～12 h |
| `world-timeline` | 第 5.4 節 | 上段（公開介面；相機的接管） | 同上 | contract | 14～20 h |
| `model-node-track` | 「model 節點」種類；Blender 匯出的測試 FBX（`tests/common/fixtures/`） | 上段（公開介面） | 同上 | world | 6～10 h |
| `product-deploy-shot` | 過場相機的標記與 `PlaceCamera` 的 query；全員開門 → 播 → 接門原本的後續（第 6.9 節；多人由 Match 照長度延後後續）；門打開的軌；鎖輸入；跳過鍵；音效的種類（Q8 A：用 `audio-offset` 的起始偏移續播）；安全屋的 timeline 檔 | 下段（產品內；不改 Engine 介面） | 同上 | world、S1 合併；開工時查 `ClientWorld.cpp` 的其他寫者（#410、#397） | 8～12 h |

- 每批的流程：實作 → 測試 → 相關突變 → **設計審查**（Opus／high，唯讀，報告放主 checkout `build/evidence/v8-arch-gyo2-cutscene-<批>/`）→ 交合併前核准。純淨 Code Review（Fable／high）由主會話照 navigator 排，範圍是這條線的 `engine/` 與 `games/` diff。
- PR：照 `fewer-prs`，本宣告的 draft PR 核准後，Engine 的五批在同一條分支、同一個 PR 各自 commit；產品批若要等的卡很晚才合併，由主會話判要不要另開 PR。
- 合計約 52～80 小時（含 Q4 B 的 `model-node-track` 與 Q8 A 的 `audio-offset`，各 6～10 小時）。

### 9.1 停止條件（每批）

1. 超過該批估時上限的 1.5 倍，或單一問題卡 2 小時以上（時間盒子）→ 停下回報。
2. `tests/common/model/` 有任何一條要改才能過（＝model 的行為變了）→ 停。
3. 要改 Kernel、編排層、`camera`／`transform` 的公開介面，或 `world_timeline` 要第 5.1 節以外的依賴 → 停。
4. 既有測試的判定要變（含 audio 的既有測試）→ 停，照「改判定的檢證」五點寫好交核准。
5. 已定的九題的前提被推翻（例：做 `audio-offset` 時發現 `PlayheadBoard` 的契約要改到別的使用者）→ 停。
6. 產品批：S1 未合併 → 不動工；開工時 `ClientWorld.cpp` 還有進行中的寫者（#410、#397 或其他）→ 等它合併。多人的跳過、斷線的人算不算「看完」若要改 S1 的「全員開門」計數或 Match 的換段流程 → 停，交主會話。

### 9.2 和其他卡碰不碰同一批檔案

| 卡 | 碰到的檔 | 處理 |
|---|---|---|
| 渲染 C–F（四張，進行中） | `engine/modules/render*`、`world_render`、`sdl_gpu` | 不碰 |
| I4-net（進行中） | `net`、Match、遊戲的物品／網路 | 不碰（撤離的過場已不在本線） |
| 安全屋 S1（`-safehouse-base`）、E2（`-expedition-legs`） | scene 組 `deploy`、「全員開門」、Match 的換段 | 產品批等 S1 合併；只在門的觸發與後續之間插入，不改它們的計數與流程 |
| 持握 #410、出拳 #397 | `ClientWorld.cpp`、角色動畫 | 產品批開工時還沒合併就等 |
| model 相關（無進行中的卡） | `engine/modules/model/src/Animation.cpp` | `timeline-core` 開工時再查一次有沒有新卡 |
| audio（無進行中的卡） | `engine/modules/audio` | `audio-offset` 開工時再查一次 |

## 10. 判定、測試、突變、驗收

標籤 `cpu`；驗收主要看 L1 三平台（linux-x64、windows-x64、macos-arm64）。突變照 D184：每批只跑新的、`find` 在改動範圍內的、殺它的測試被改的；整條線合併前背景完整跑一次。

| 批 | 判定（合併前要成立的） | 新測試（外部、只測自己這一層） | 突變（例） |
|---|---|---|---|
| `audio-offset` | 偏移 N 的第一個輸出取樣＝clip 的第 N 個 frame；偏移 ≥ 長度＝不發聲且照「晚到／結束」的規則計數；loop 第二圈從 0；偏移 0 的行為和現在逐位元相同 | `tests/common/audio/`：偏移、loop、偏移＋`at` 晚到、`Playhead::clipFrame` | 拿掉加偏移 → 失敗；loop 第二圈仍從偏移 → 失敗 |
| `timeline-core` | 各插值對手算值；`smooth` 經過每個 key；quat 走最短路徑；事件越過和 `Model::CrossedEvents` 對同一組輸入結果相同；`Seek` 兩種、`Skip` 只發 `on_skip`；速度為負；驗證的每個錯誤碼；`tests/common/model/` 零修改全過 | `tests/common/timeline/`（新） | `step` 改 `linear` → 失敗；Skip 發全部標記 → 失敗；向前區間改閉區間 → 失敗 |
| `timeline-contract` | 讀→寫→讀相同；`schema`／`version` 錯、型別與插值不合、時刻不遞增都回錯誤碼；範例檔經 `AssetStore` 載入 | 同上目錄，加 `fixtures/` | 不檢查遞增 → 失敗；忘了讀 `on_skip` → 失敗 |
| `world-timeline` | 綁定實體的 `Transform` 在同一幀的 `GlobalTransform` 就反映（排在 `TransformPropagate` 前）；`ActiveTime` 暫停時不前進、`RealTime` 前進；缺綁定／沒登記的種類只跳過那一條、其他照寫、有診斷；標記與 `TimelineFinished` 各一次；`camera.active` 切換；熱重載後時刻不變 | `tests/common/world_timeline/`（新；用 Kernel 的 World，不開視窗） | 拿掉 `before(TransformPropagate)` → 失敗；暫停時仍前進 → 失敗；`Finished` 發兩次 → 失敗 |
| `model-node-track` | 測試 FBX 的相機節點在 t 的位置＝`ComputeModelSpace` 的那個節點 | 同上＋fixture | 用 local 代替模型空間 → 失敗 |
| `product-deploy-shot` | 全員開門後先播、播完才接後續，後續和 S1 的相同（S1 的既有測試不改）；多人時後續延後的長度＝timeline 的長度；過場中操作的 System 不跑；單人跳過後到同一個後續；`PlaceCamera` 不寫過場相機 | `tests/object_fps_pvp/client/`、Match 側照 S1 的測試位置 | 拿掉 run condition → 失敗；`PlaceCamera` 的標記拿掉 → 失敗；後續不等過場 → 失敗 |

- **判定的變更**：本線預計**沒有**既有測試的判定要變；有的話照第 9.1 節第 4 條停。
- **驗證環境**：本機（macOS）建置與 ctest；Linux 只經 `docker --context gyo-linux`，映像 `gyo-linux-toolchain:l1-20261112`；不 bind mount 主機路徑、不 `--privileged`、不 host network／pid、不掛 docker.sock；資料只放 named volume（`gyo-cutscene-` 開頭，例 `gyo-cutscene-src`、`gyo-cutscene-build`）；不直接 SSH 到主機。本線都是 `cpu` 測試，Linux 主要用來在 L1 之前先跑一次完整突變。重的本機量測先講影響並取得同意。宣告段沒有跑任何東西。
- **實機**：產品批交出後請使用者在 Windows 看一次過場（CI 看不到畫面），多人時兩台各看一次；不是合併的條件。

## 11. Design Invariants（草稿；最終文字在各批的合併前核准時定）

- **TL-1**：`timeline` 不連 World、不讀時鐘；同樣的資料與時刻給同樣的值（同一個 build）。
- **TL-2**：`gyo.timeline` 的欄位名只有中性的詞；種類名、綁定名、標記名是值。
- **TL-3**：連續值在任何時刻可取樣、和歷史無關；標記只在越過時報，規則和 `Model::CrossedEvents` 是同一份實作。
- **TL-4**：`world_timeline` 只經登記的種類寫綁定的實體；不改輸入、場景、遊戲狀態。
- **TL-5**：timeline 的狀態不進一致性雜湊（Q3 A；之後要改成 B 時改寫）。

## 12. 沒查到、本機沒有的（交主會話）

本機沒有、本卡沒有下載的源碼：

1. Unity Timeline 套件（`com.unity.timeline`）與 Cinemachine 的 Timeline 整合——`com.unity.entities`／`com.unity.netcode` 裡沒有 `PlayableDirector`（研究已查）。
2. Unreal 的 MovieScene／LevelSequence 模組（Sequencer 的執行期）。
3. Bevy 生態：`bevy_tween`、`bevy_tweening`、`bevy_ecs_animations`、`bevy_time_runner`。

未確認（研究第 8.4 節沿用）：Unity Signal 的 Retroactive／Emit Once 的意思；Unreal `bReplicatePlayback` 的行為；跳轉時 Unreal 的事件觸不觸發。本設計的跳轉規則照 Bevy（呼叫者選補發與否），不依賴這三件。

## 13. 檢查與核准

- 本宣告修訂 0～2 都沒有送別的 Agent 檢查（宣告段；設計審查在各批實作之後）。主會話要先送檢查的話，照 navigator 用 Opus／high、只給本檔與研究檔。
- 已定（`-cutscene-q1-q6-q7`）：Q1 A、Q6 A、Q7 A（修訂 1）；Q2 A、Q3 A、Q4 B、Q5 A、Q8 A、Q9 C（修訂 2）。**整份宣告的動工前核准等使用者本人在主會話說**，範圍含：第 7.1 節卡片自判的九條、第 6.9 節的產品做法、第 9 節的拆批與估時。
- 修訂 3（2026-12-04）記的是使用者已定的方向與前提（過場素材跟著它所在的場景載入；下一個關卡載完之後才能跳過，「載完」包含那個關卡的過場素材）。層次（7a）已定：Engine 只回答、產品決定。宣告引用（7b）已定：另開 `v8-arch-gyo2-asset-loader-deps`，合併前產品自己列。7c 因前提不成立而撤回。前提更正後跟著要確認的四點列在合併核准頁第 7 節第 7 件：第 1 點主會話已判；第 2 點（開播前誰保證）撤回，它和 7a 是同一件事；第 3、4 點交主會話。修訂 3 沒有送別的 Agent 檢查。
- 核准後的順序：`audio-offset` 與 `timeline-core` 可同時開始 → `timeline-contract` → `world-timeline` →（Q4 B）`model-node-track` → 等 S1 合併後 `product-deploy-shot`。
