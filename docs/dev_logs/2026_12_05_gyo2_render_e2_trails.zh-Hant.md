<!-- batch: 2026_12_05_gyo2_render_e2_trails -->
# 2026-12-05 渲染管線線 E2：拖尾（`v8-arch-gyo2-render-e2`）

Owner：渲染 E 段的任務卡。本機分支 `claude/gyo2-render-e2-local`（從 #418 的 `0eb9cd615`）。作者 Opus 5.5／high。宣告：[E 段小宣告](../architecture/target/v2/render-effects-declaration.zh-Hant.md)第 E.5 節（下段）。

## 前提

- 主會話 2026-12-05：使用者決定 #418 合不合併之前，PR 的 head 停在 `0eb9cd615`；E2 先在本機另一條分支做，#418 合進 `gyo2` 後再從 `gyo2` 接著推。所以這一批的 commit 只在本機，還沒推、沒 L1。
- 開工時 `origin/gyo2` 比 `0eb9cd615` 多了 #397 與 HANDOFF 的文件，沒有碰到渲染（`render`、`mesh_render`、`world_render`、`effect_render`、`sdl_gpu`）的檔案；合進來要等 #418 合併後一起做。
- 停止條件（第 E.5.5 節）：要加 pass 種類、改 `Vertex3D`、ABI 或 E0 的 variant 表才做得出來 → 停。都沒碰到：`trail.vert` 是內建的材質 vertex 階段，讀 `Vertex3D` 各欄的方式是它自己的（同 E1 的粒子），頂點格式、`Instance3D`、view 的 uniform 都沒動。

## 事前宣告（D184）

- **判定**：第 E.5.3 節的 T1～T4。標籤 `[fx-trail-*]`（`render.data`，純函式）、`[er-trail-*]`（`effect_render.module`）、`[ge-trail-*]`（`sdl_gpu.effects`，gpu）。
- **突變**：`effects_mutations.json` 加 5 個（門檻 5），就是第 E.5.4 節預定的 5 個：`ef-trail-side-world-axis`（側向是固定的世界軸）、`ef-trail-width-not-by-age`（半寬不照年齡）、`ef-trail-points-kept`（舊點不丟）、`ef-trail-every-frame`（不看 `minVertexDistance`）、`ef-trail-head-lags`（頭端不接到這一幀的位置）。
- **既有判定的改動（五點）**：沒有。E1 的測試一個字都沒改。
- **既有突變的重跑**：`effect_render` 的抽取與排隊整理過，`Effects.cpp`、粒子的兩支 shader（include 改名）也動了——`effects_mutations.json` 整份重跑。其他目錄 find 落在本批改的檔（`ShaderAbi.hpp` 只在粒子一段後面加、`WorldRenderModule.cpp` 只多一行登記）的 16 個，逐一對過位置都不在改動的行附近，不重跑。

## 卡片判（偏離宣告或宣告沒寫到的地方）

1. **抽取的 Resource 改成 `ExtractedEffects{delta, emitters, trails}`**（原 `ExtractedEmitters`）：發射器與拖尾共用同一幀的步長，拆成兩個 Resource 會把 `delta` 寫兩份。粒子與拖尾的材質與狀態（材質、blend、深度、cull）收成 `EffectMaterial`，抽取（`ExtractEffectMaterial`）與排隊（`EffectDraw`）各一處——E1 審查 M4 說的 data clump 在 `effect_render` 裡面先收掉；跨 `render`／`mesh_render` 的那部分仍是後續候選。
2. **`ParticleFacing.hlsli` 改名 `CameraFacing.hlsli`**：`trail.vert` 也要用相機的三軸；拖尾 include 一個叫 Particle 的標頭是名不符實。E1 的 dev_log 照當時的名字，不改寫。
3. **`widthEnd` 是 `optional<float>`**：宣告寫「預設同 `width`」。給一個固定預設值時，作者只改 `width` 會得到頭尾不同寬；`nullopt` 才是「同 `width`」。
4. **暫停時點列不變、帶照樣接到實體**：`AdvanceTrail` 在 dt 0 時什麼都不做（不記、不老化，`[fx-*]`、`[er-trail-paused]`）；頭端是排隊時以這一幀的位置接上的、不存進 `TrailStore`，所以暫停中實體被移動時帶仍跟著（第 E.5.2 節第 2 點「帶不會落後實體」）。
5. **點在年齡「超過」`lifetime` 時丟**（嚴格大於），同 E1 的粒子（`age > lifetime` 才死）。
6. **頭端只在和最新的點不同時加**（位置完全相同才省）：剛記下的點就在實體上，再加一個頭端會多一段長度 0 的線段。
7. **站著不動的實體留一點**：點全部老化後同一步又記一點（點列空了就記），所以 `TrailStore` 裡是 1 點、線少於兩點不畫。
8. **長度 0 的線段沒有方向**：`TrailVertices` 用 `NormalizeOrZero`，方向是 0 的點在 `trail.vert` 走「沿視線」的分支（相機右軸），不出 NaN（`render.data` 的「長度 0 的線段」一案、`[ge-trail-sight]`）。（審查後改：方向是 0 的點沿用同一條線上最近的非零方向，見〈審查〉。）
9. **法線取帶的平面法線、朝相機**：cross(側向, 方向)；不是側向來自相機的那個分支時翻到相機那一側，仍是 0 時用相機的反前方。宣告只寫「朝相機」。（審查後改：沿視線的分支一律用相機的反前方，見〈審查〉。）
10. **索引的繞向**：側向＝方向 × (相機 − 點)，從相機看是方向逆時針轉 90°；每段 `{a, a+2, a+3, a, a+3, a+1}` 在畫面上逆時針（正面，同 E1 粒子的 quad），cull `Back` 時照畫（`[ge-trail-front]`）。
11. **`Trail` 由 `world_render` 登記**（同 `ParticleEmitter`），`HashValue` 空的。
12. **`EffectRenderStatus::TrailPoints`** 數的是 `TrailStore` 裡記下的點（不含頭端），同 `ParticlesAlive` 在 `QueueEffects` 寫；畫不了的拖尾也算。
13. **T3 的「從斜上方」改成「從正上方」的正交相機**：`trail.vert` 用的是相機位置，正交相機也一樣；從正上方看時固定世界軸（上）的帶正好側對相機、什麼都畫不出來，突變最好抓。這台相機離帶 96 m，深度用 0～200 的正交投影。透視另外一案（同一條帶在 4 m 與 2 m，寬 2 與 4 個像素）。

## 做了什麼

- **`render` 的拖尾**（`Effects.hpp`／`Effects.cpp`）：`Trail`（Unity `TrailRenderer` 的子集，預設照它）、`TrailPoint`；純函式 `AdvanceTrail`（老化、丟舊點、照 `minVertexDistance` 記點）、`TrailLine`（頭端＋點，新的在前）、`TrailHalfWidth`、`TrailVertices`（每點兩個頂點、方向與半寬在 tangent、uv＝(年齡 / 壽命, 0／1)、每段兩個三角形、包圍球）。
- **拖尾的 vertex 階段**：`trail.vert.hlsl`（側向＝normalize(方向 × (相機位置 − 點))，沿視線時用相機右軸；法線朝相機、tangent 沿方向，再交給 `Mesh3DVaryingOf`）；ABI 寫在 `ShaderAbi.hpp` 的拖尾一段（`kTrailVertexSource`）；`sdl_gpu` 嵌入。
- **`effect_render`**：`ExtractEffects` 多抽 `Trail`（位置、layers、材質；材質沒有 vertex 階段時補 `trail.vert`）；新 System `SimulateTrails`（`TrailStore`；來源替換時清空、沒抽到的實體丟掉，和粒子共用 `KeepExtracted`）；`QueueEffects` 每條拖尾組一次中心點列，每台看得到的 3D 相機一個 `Queued3dDraw`（pass 自己的頂點、一個單位矩陣的實例、顏色＝`Trail::color`）；`EffectRenderStatus::TrailPoints`。
- **文件**：render 頁 RD-25 補拖尾的點列與預設規則、守衛加 `sdl_gpu.effects` 的 `[ge-trail-*]`；宣告第 E.5.4 節加 RD-18＝RD-25 的註記；`config/modules.csv` 的 `effect_render` 說明加拖尾。

## 驗證

- 本機（macOS arm64、Metal，preset `test`）：標籤 cpu／shader／gpu（network 以外）310/310 過（`modules.csv` 與 CMake 的說明改完、重新 configure 後再跑一次，仍 310/310）。新案：`render.data` 6 案（`[fx-trail-*]` 等）、`effect_render.module` 3 案、`sdl_gpu.effects` 3 案（`sdl_gpu.effects` 共 9 案 62 個斷言，Metal 上一次就過）。既有的期待值沒改。
- 本批新寫的測試，我自己算錯過兩處期待（點在 0.5 s 時還沒「超過」0.5 s 的壽命；World 測試的幀數少算一幀），照實作的規則（嚴格大於）改了期待並寫明算式；實作沒為測試改。
- 突變（D184）：`effects_mutations.json` 整份 20/20 killed——E2 的 5 個（門檻 5）與 E1 的 15 個（`effect_render` 整理過後重跑；`ef-alpha-unsorted` 的 find 改寫成 `e.material.blend`、`cameras->cameras[i].view.viewFromWorld`，意思不變）。
- 時間：宣告估 12 h、停止條件 18 h；實作到驗證約 2 小時（牆鐘），沒有單一問題超過 2 小時。
- L1：還沒跑（本機 commit，等 #418 合併後推）。

## 審查（設計審查 Opus／high、純粹 Code Review Fable／high；範圍 `0eb9cd615..b520bc1ae`）

報告原文的摘錄在主 checkout `build/evidence/v8-arch-gyo2-render-e2/`（`design-review-opus.md`、`pure-code-review-fable.md`）。設計審查記 D*，純粹審查記 P*；重疊的合成一列。

**要修（本批修完）**：

| 項 | 問題 | 修法與判定 |
|---|---|---|
| D1＝P4 | 宣告第 E.5.2 節第 2 點「瞬移、重生前關掉就不會拉出長線」不成立：關掉→瞬移→再開，新點接到舊點 | **照宣告的保證修，不加 API**：`emitting` 為 false 時最新的點標 `TrailPoint::ends`（暫停中也標），再開時一定記新點、`TrailVertices` 不連 `ends` 那一點與更新的點、`TrailLine` 不從 `ends` 的點接頭端。作者要讓渲染 World 看到一幀關著（同一個遊戲幀裡關了又開看不到，寫在 `Trail::emitting` 的註解）。`[fx-trail-restart]`、`[er-trail-restart]` |
| D2 | 「預設照 Unity」說過頭：Unity 的 `time`、寬度預設不是 0.5 s、0.1 m〔知〕 | 註解與測試名改成「`minVertexDistance` 照 Unity，壽命與寬度是 gyo2 的」；期待值不動 |
| D4 | 方向沿視線的點用相機右軸、不看相鄰點：那一段可能背對相機，cull `Back` 時缺像素 | vertex 階段沒有相鄰點，修不掉；寫進 `ShaderAbi.hpp` 拖尾一段與 RD-25 |
| D5 | 註解錯位與沒跟著改的說明（`Image()` 插在 `HdrPicture` 的註解下、`EffectRenderOptions`、`Materials()`、`EffectRenderStatusLink`） | 都改 |
| D6 | `AdvanceTrail` 假設點列照年齡排（RD-25 允許作者改 `TrailStore`） | `std::erase_if` |
| D7 | 沿視線的點的法線 ≈ ±上，不朝相機 | 沿視線的分支用相機的反前方（`WidenTrail`） |
| D8 | T2 沒驗暫停中帶仍接到實體 | `[er-trail-head]` 加一個暫停中的檢查 |
| D9 | `Build` 的 `SystemOptions`／`Mount` 四份 | `AddSystemAt<System>(name, schedule, stage, before)` |
| P2 | 拖尾頂點借用 `Vertex3D` 各欄的編碼沒有具名，只在兩個檔的實作裡 | C++ 側 `ShaderAbi::TrailVertex`（`TrailVertices` 用它），HLSL 側 `CameraFacing.hlsli` 的 `WidenTrail`（`trail.vert` 只呼叫它；作者自己的拖尾 vertex 階段可以重用） |
| P7 | 兩支 shader 重複「軸 × toCamera、太小退回」與 `1e-12f` | `CameraFacing.hlsli` 的 `UnitCross` 與具名的 `kParallel`；`particle_velocity.vert` 改用它（行為不變） |
| P8（一部分） | 方向為 0（重合點、折返）時相鄰頂點的側向不一致 | 沿用同一條線上最近的非零方向（先往尾端找）；本批自己的「長度 0 的線段」一案的期待從「方向 0」改成「下一段的方向」（新測試，不是既有判定） |
| 低（P） | `sdl_gpu` 測試的區域變數叫 `far`、`near`：Windows 的 `windef.h` 把它們定義成空巨集，MSVC 編不過（PR #152、#163 踩過） | 改成 `distant`、`close` |

**不修（理由）**：

| 項 | 理由 |
|---|---|
| D3＝P3（正交相機時側向用相機位置，偏離光軸處帶變窄） | 宣告第 E.4.2、E.5.2 節定的是「相機位置」，E1 的 `[ge-velocity-camera-position]` 以正交相機的位置為期待；改成「正交用 −forward」會改既有判定，交主會話（批次表〈後續小事〉已有「正交相機的 `Velocity`」一列，拖尾併入同一列）。別家：Godot 用相機的 view 軸（設計審查引 `particles_copy.glsl:260-273`） |
| P1（拖尾的材質取同一實體的 `MeshMaterial3d`，和網格共用；為網格寫的 vertex 階段套到拖尾上帶寬為 0） | 宣告第 E.5.2 節第 1 點「材質同 E1：同一個實體的 `MeshMaterial3d`」；改成效果自己持材質（Unity `TrailRenderer.material`、Godot 的節點材質、hanabi 的 effect asset〔知〕）是公開介面的決定，交主會話；現在的迂迴是子實體 |
| P5（每加一種效果要改五處） | 兩種還撐得住；`Build` 已收（D9）。每種效果一組 System、`EntityStore<State>` 列後續候選（同 E1 的 M1） |
| P6（`mesh_render`／`effect_render` 重複的規則：depthWrite 預設、四欄狀態、`MaterialOf`、`LayersOf`） | 跨 Module 的重構，同 E1 審查 M4 其餘，後續候選 |
| P8 其餘（頭與最新點用嚴格相等） | 頭離最新點極近時方向是雜訊；門檻要另定一個數，實體原地抖動才會碰到，記後續候選 |
| 低（P）：負的寬度、ring buffer、尾端不平滑縮短、點數無上限、`widthEnd` 與 `sizeEnd` 慣例不同（各照 Unity、Godot）、沒有 `colorEnd`（宣告第 E.5.2 節第 4 點：漸層在貼圖，RC-E2-2）、命名、每幀複製、`flags` 0（同粒子）、`TrailPoints` 在 queue 數（同 `ParticlesAlive`）、Store 在公開標頭（同 E1）、空 `HashValue`（既有慣例，主會話已記 #433 C2 落地後改）、測試的 helper | 誤用不加守衛、既有慣例或後續候選；尾端平滑與點數上限若要做列 RC |

**修完後的驗證**（本機 macOS arm64，Metal）：

- 測試：標籤 cpu／shader／gpu（network 以外）310/310 過；拖尾與 `effect_render` 的 19 案 384 個斷言、`sdl_gpu.effects` 9 案都過。E1 與既有的期待值沒改（之後正交相機那一節改了一個，見那一節的五點）。
- 突變：`effects_mutations.json` 20/20 killed（`ef-trail-side-world-axis`、`ef-trail-points-kept`、`ef-trail-head-lags` 的 find 隨程式改寫，意思不變；`ef-velocity-forward` 的 find 沒動；之後被正交相機那一節改寫）。
- 審查後加的判定，各注入一次它守的錯誤確認會失敗（scratchpad 的臨時目錄，不進 repo：第 E.5.4 節的門檻 5 已用滿）：`TrailVertices` 不看 `ends`（`[fx-trail-restart]`）、關掉時不標 `ends`（`[er-trail-restart]`）、沒有方向的點不找最近的方向（「沒有方向的點」一案），3/3 失敗在對應處。沿視線分支的法線（D7）只影響打光，沒有判定。

## 正交相機的朝向（主會話判，HANDOFF `v8-arch-gyo2-render-e-ortho-facing`）

主會話 2026-12-05：「透視相機照舊用相機位置；正交相機改用 −forward。粒子和拖尾一起改，放在 E2 的 PR 裡做」；E1 的 `[ge-velocity-camera-position]` 期待會變時照「改判定的檢證」寫；宣告 E.4.2、E.5.2 補上正交相機。主會話核對過 Godot `servers/rendering/renderer_rd/shaders/particles_copy.glsl:260-273` 一律用 view 軸（透視相機在畫面邊緣會偏），所以不全照它。

- **做法**：`CameraFacing.hlsli` 的 `Orthographic()`（`clipFromWorld` 的 w 欄前三格平方和小於具名的 `kOrthographicW`：正交相機的 clip w 不隨位置變，透視相機的是 view z、w 欄是長度 1 的前方軸）與 `ToCamera(at)`（透視：相機位置 − at；正交：−forward）；`particle_velocity.vert` 與 `WidenTrail` 都改用 `ToCamera`。沒有加 uniform、沒改 ABI。`ShaderAbi.hpp` 粒子與拖尾兩段、宣告 E.4.2、E.5.2、RD-25 補上正交相機。
- **新判定**：`[ge-velocity-camera-position]`（改成透視相機：粒子在 (2, 0, 4)、速度沿 +z，朝位置時橫軸是直的、帶伸到第 7 欄；朝前方時是 2 × 2 的方塊、到不了第 7 欄）、`[ge-velocity-orthographic]`、`[ge-trail-perspective-position]`（沿 +z 的帶在 x 2：朝位置時立著、4 個像素；朝前方時平躺、側對相機）、`[ge-trail-orthographic]`。

**改判定的檢證（五點）**：E1 的 `sdl_gpu effects: a particle along its velocity ...` 一案最後一段。

1. **原本守的性質**：`Velocity` 的橫軸朝「這個 pass 的相機位置」，不是相機的前方軸（`[ge-velocity-camera-position]`：正交投影、相機位置放在粒子正下方時，quad 側對畫面、0 個像素）。
2. **放寬的面**：正交相機不再看位置——同一個輸入（正交投影、相機在正下方）的期待從 0 個像素改成 12 個（quad 朝相機的反前方，同第一段的畫面），標籤改成 `[ge-velocity-orthographic]`。這是主會話的判定，不是為了讓測試通過。另一面（審查 D1 指出、原本沒寫到）：既有用 `Ortho()` 的判定——`[ge-velocity-long]`、`[ge-velocity-front]`、`[ge-velocity-fallback]`、`[ge-trail-band]`、`[ge-trail-front]`、`[ge-trail-fade]`、`[ge-trail-view]`、`[ge-trail-sight]`——期待值沒變，但現在驗的是 −forward 分支，不再驗「位置」分支；兩個 cull Back 的判定（`*-front`）因此不再守透視分支的正反面。
3. **收緊的面**：正交相機的朝向有判定了（原本沒有任何判定說正交相機該怎樣）；拖尾也有同樣一對（`[ge-trail-orthographic]`、`[ge-trail-perspective-position]`）。
4. **放寬的性質是否仍由別的判定守著**：「透視相機朝位置」改由同一案的透視一段守（`[ge-velocity-camera-position]`，新輸入，審查後加上 `Count` 8），拖尾由 `[ge-trail-perspective-position]` 守；透視分支的正反面（D1）由審查後加的兩個 cull Back 判定守（`[ge-velocity-perspective-front]`、`[ge-trail-perspective-front]`，同一輸入、期待同樣的像素數）；兩支 shader 共用 `ToCamera`。突變 `ef-velocity-forward`（透視相機用前方軸）的 find 隨程式改寫到 `ToCamera` 的透視分支，仍被 `[ge-velocity-camera-position]` 殺掉。
5. **根據與證據**：主會話的判定（HANDOFF `v8-arch-gyo2-render-e-ortho-facing`）；Godot `particles_copy.glsl:260-273`（view 軸）；本機 Metal 上 `sdl_gpu.effects` 9 案 69 個斷言過；scratchpad 的臨時目錄注入「正交時仍用位置」（粒子、拖尾各一次）與「透視時用前方軸」（拖尾），見下。

**驗證**（本機 macOS arm64、Metal，`-L 'cpu|shader|gpu' -LE network`）：

- ctest 310/310 過。
- `effects_mutations.json` 20/20 killed（`ef-velocity-forward` 改寫後仍被殺）。
- scratchpad 的臨時檢查 3/3 killed（不進目錄，E2 的突變配額已用完）：`rv-ortho-ignored-velocity`（正交時粒子仍朝位置）、`rv-ortho-ignored-trail`（正交時拖尾仍朝位置）、`rv-perspective-forward-trail`（透視時拖尾用前方軸）。
- L1 還沒跑：E2 等 #418 合併後從 gyo2 開新 PR 再 dispatch。

### 審查（設計審查 Opus／high、純粹 Code Review Fable／high；範圍 `4abe9c07b`）

證據摘錄在主 checkout 的 `build/evidence/v8-arch-gyo2-render-e2/`（不進 git）。

修了的：

| 代號 | 指摘 | 怎麼修 |
| --- | --- | --- |
| D1（必修） | 既有的 cull Back 判定改走 −forward，透視分支的正反面沒有判定；五點沒寫 | 加 `[ge-velocity-perspective-front]`、`[ge-trail-perspective-front]`；五點第 2、4 點補述；臨時檢查「透視分支 toCamera 反向」粒子、拖尾各一 |
| D2 | `ShaderAbi.hpp` 的「w column」是 HLSL 的看法 | 改寫成 Matrix4 的 values[3]、[7]、[11]＝HLSL 的 clipFromWorld[0..2].w |
| D3 | 「forward axis of unit length」只在沒縮放時成立 | 改成「forward axis over its z scale」 |
| D5 | 宣告 E.4.2 的 cross 順序和程式差一個負號（既有） | 改成 cross(相機位置 − 粒子位置, Y) |
| D6、P3 | `[ge-velocity-camera-position]` 沒有 `Count` | 加 `Count` 8 |
| D7、P7 | `ef-velocity-forward` 改的是共用的 `ToCamera`，`what` 只講粒子 | `what` 補上拖尾共用 |
| D8 | 前一節的「find 沒動」「期待值沒改」已被這一節取代 | 加指向這一節的一句 |
| P2a、P2b、P6 | 判定用絕對 epsilon，值與 `kParallel` 同、意義不同；`Orthographic()` 是謂詞卻和回傳矩陣的同名 | 改成精確比較 `all(w == 0)`（Bevy `bevy_pbr/src/decal/clustered.wesl:159-161`、Godot `scene/resources/material.cpp:1344` 都是精確比較；Engine 的 `Inverse` 對仿射矩陣算出精確的 0），刪 `kOrthographicW`，改名 `CameraIsOrthographic()` |
| P3 | 透視矩陣、「下方的相機」重複，四分之一圈寫字面值 | 加 `Perspective()`、`Below()`，改用 `M::HalfPi`（同一個 float 值） |
| P4 | 「下方的相機」只改 `worldFromView`，要心算才知道和 `Ortho()` 是同一台相機 | `Below()` 的註解寫明：偏心的正交視錐，畫面同 `Ortho()` |
| P5 | `ToCamera` 兩個分支的長度意義不同 | 註解寫明（透視是距離長、正交是單位長；只拿去 cross）；現在的呼叫者都只交給與長度無關的 `UnitCross` |

不修的：

| 代號 | 指摘 | 理由 |
| --- | --- | --- |
| P1 | fragment 端（`StandardMaterial.hlsli:58-59`）的 V 仍用相機位置，正交相機下打光與拖尾的朝向不一致；正交的判定只在效果的標頭 | 是所有材質在正交相機下的既有行為，不是這次加的；改 fragment 的 V 會改變既有材質的打光，超出主會話判定的範圍（粒子和拖尾的朝向）。轉主會話當後續（Bevy 的 `calculate_view` 用同一個 `is_orthographic` 給 view vector；可以把「某點的視線」做成兩個 stage 共用的 view 函式） |
| P2c | near > far 的正交相機（`Default2d`）或斜平行投影時，「朝相機」的符號相反 | near／far 只改深度的對應，不改畫面上 x、y 的投影；正反面（cull）由畫面上的繞向定，所以 −forward 仍是面向畫面的一側。斜平行投影目前沒有（`Projection` 只有兩種、`MakeOrthographic` 沒有 shear），與 D4 一起記錄：要支援時可以從 `clipFromWorld` 的 x、y、w 三列求齊次零向量當眼點，兩個分支合一 |
| D4 | 帶 shear 的斜正交投影會判成正交、視線卻不是 −forward | 同上，現在碰不到，記錄 |
| P3（拆案） | velocity 一案裝了五個情境、標題成清單 | 突變目錄用標題前綴選案例；拆案要同時改目錄的 `cases`，收益小；標籤已逐項區分 |
| P7（反向突變、find 的排版） | 新方向（正交用 −forward）沒有目錄條目；find 綁排版 | E2 的門檻 5 已用滿，新方向由臨時檢查注入確認；find 含前導空白是目錄的既有寫法 |

**審查後的驗證**（本機 macOS arm64、Metal；`origin/gyo2` 一般 merge 之後）：

- merge 後的全量（審查修正前）：308/310，`gyo_os_tests`、`os.wake_fallback` 逾時；當時本機 load 約 61（`case-timing` 記錄），兩者在這條線沒有改動，load 降下後單獨重跑 2/2 過。
- 審查修正後：`sdl_gpu.effects` 9 案 73 個斷言過；標籤 shader／gpu 18/18、`render.*` 8/8 過。
- `effects_mutations.json` 20/20 killed。
- scratchpad 的臨時檢查 5/5 killed：`rv-ortho-ignored-velocity`、`rv-ortho-ignored-trail`（精確比較改成永不正交）、`rv-perspective-forward-trail`、`rv-perspective-mirrored-velocity`、`rv-perspective-mirrored-trail`（透視分支 toCamera 反向，被兩個新的 cull Back 判定殺掉）。
- L1（PR #440，dispatch run 47424900766，head `940e94128`）：linux-x64、windows-x64、macos-arm64 都 success，CI gate success。merge 後、審查修正前那一次（run 47421797877，`04d18115e`）因 head 換掉而取消。

## 跟上 gyo2（#438、#439 合併後）

主會話 2026-12-05：#440 與 gyo2 衝突（#439 是 Summary 的「不進摘要」宣告）；fetch 後一般 merge `origin/gyo2`，照 #439 的寫法解：Resource 不寫空的 `HashValue`，改成 `static constexpr bool kInSummary = false;`。

- **衝突兩檔**（`EffectRenderModule.hpp`、`EffectRenderModule.cpp`），解法：
  - `ExtractedEffects`、`TrailStore` 宣告 `kInSummary = false`（`ParticleStore` 用 #439 的），刪掉三個空的 `HashValue`。這是主會話在批次表〈後續小事〉記的「H1 補的三個空 `HashValue`，由 #418 和 #433 之中後合併的一方改」——C2 由 #439 落地，E2 的兩個在這次 merge 一起改。
  - 排序目標照 #439 改成型別標籤：`kSimulateParticles`／`kSimulateTrails`／`kQueueEffects` 三個公開常數拿掉（#439 已拿掉前兩個的等價物；Repo 內沒有別的使用者），`.cpp` 的匿名 namespace 有 `ExtractEffectsSystem`、`SimulateParticlesSystem`、`SimulateTrailsSystem`、`QueueEffectsSystem`；`AddSystemAt<System, Label>` 從標籤取名字、`before` 收 `Kernel::OrderTarget`（`QueueEffectsSystem{}`、`MeshRender::Queue3dPassesSystem{}`）。
- **自動合併但編不過的一處**：`Effects.hpp` 的 `Trail` 還用空的 `HashValue`（#439 已拿掉 `Hasher` 的 include）→ 照 `ParticleEmitter` 改成 `kInSummary = false`；`[fx-*]` 的 `Trail` 既定值一案照 #439 對 `ParticleEmitter` 的改法，把「hash 是空的」改成 `static_assert(ExcludedFromSummary<Trail> && !Hashable<Trail>)`（同一性質的編譯期寫法，不是放寬：沒有 hash 函式就不可能進 authority digest）。
- **文件**：RD-25、宣告第 E.2 節第 2 點、E.4.2 第 5 點、E.4.3 的「`HashValue` 不寫」改成「不進摘要（`kInSummary = false`）」。

**驗證**（本機 macOS arm64、Metal，merge 之後）：

- ctest（`-L 'cpu|shader|gpu' -LE network`）310/310 過。
- `effects_mutations.json` 20/20 killed（衝突處的 `Build` 改寫後，find 都還找得到）。
- scratchpad 的臨時檢查：正交相機 5/5、E2 審查 3/3 killed。
- L1：見 PR。

