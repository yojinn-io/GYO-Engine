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
8. **長度 0 的線段沒有方向**：`TrailVertices` 用 `NormalizeOrZero`，方向是 0 的點在 `trail.vert` 走「沿視線」的分支（相機右軸），不出 NaN（`render.data` 的「長度 0 的線段」一案、`[ge-trail-sight]`）。
9. **法線取帶的平面法線、朝相機**：cross(側向, 方向)；不是側向來自相機的那個分支時翻到相機那一側，仍是 0 時用相機的反前方。宣告只寫「朝相機」。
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
