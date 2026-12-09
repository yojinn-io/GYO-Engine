# 2026-12-09 渲染管線線 E3：forward decal（`v8-arch-gyo2-render-e3`）

Owner：渲染 E 段的任務卡。分支 `claude/gyo2-render-e3`（從 `origin/gyo2` `df9589974`）。作者 Opus 5.5／high。宣告：[E 段小宣告](../architecture/target/v2/render-effects-declaration.zh-Hant.md)第 E.6 節（上段：公開介面、ABI、資料形式），實作記錄在第 E.6.7 節。

## 前提

- 使用者經主會話開工（原話「叫醒渲染 D、E 卡開工 D3、E3」）。宣告已核准（`-render-e-q`、`-approve-415-420`）。
- 前置：B4 已合併；C4 已合併（#465，`f1019e0ff`）。C4 沒做可取樣的深度（#465 記「未決」），所以 X-1 落到 E3。
- 協調：動工前用 SendMessage 告訴渲染 C3（#468）與 D3 的卡這一批要碰的檔。
- C 卡回覆（2026-12-09）：
  - #468 在 `GpuView` 末尾加 `environment`、`environmentRotation[3]`。後合併的一方把 `viewFromClip` 接在最後，改 static_assert 與 `[rd-abi-view-from-clip-last]`。
  - D3D12 的陷阱：SPIRV-Cross 從 ByteAddressBuffer 單獨載入向量陣列成員時會截斷。`viewFromClip` 是 float4x4，不受影響。
  - C2 的陰影 pass 沿用 `PassDepth`：`depthCopy` 是 optional、預設不填。

## 事前宣告（D184）

- **判定**：第 E.6.3 節的 D1～D5（D1 在 `render.data` 的新檔 `tests/common/render/DecalTests.cpp`；D2 在 `sdl_gpu.shaders`；D3 在 `render.pipeline3d`、`render.extract`；D4 在新 `sdl_gpu.decals`）。
- **突變**：新 `tests/common/render/decal_mutations.json`，門檻 10。
- **停止條件**：`sdl_gpu.lighting`、`sdl_gpu.material` 的像素期待值要改；突變超過 10；時間超過 42 h（X-1 落到 E3）；單一問題超過 2 小時。

## 做了什麼

- `render`：
  - view 的貼圖表多格 5 `viewPrepassDepth`（`ViewTextures.h`、`ShaderAbi.hpp` 的 `kViewPrepassDepthTexture`）。
  - `ViewLighting` 加 `prepassDepth`、`viewFromClip`（`ViewLightingOf` 填）；`GpuView` 最後加 `viewFromClip`。
  - `PassDepth` 加 `depthCopy`；`WritesOf` 算它的寫，`ReadsOf(Pass3D)` 算 `prepassDepth` 的讀。
  - `PrepassNeed::depthCopy`、`PrepassPictures::depthCopy`（一個 sample 的 prepass 相機配一張 Depth）；`ExtractedCamera::depthCopy`；`PrepassOf` 帶進 prepass。
  - `ForwardDecalModel()`、`ForwardDecalMaterialOf()`（`StandardMaterial.hpp/.cpp`；參數打包抽成 `ParametersOf`）；`ShaderAbi::ForwardDecalParameters` 與四個 decal shader 的名字。
  - shader：`Mesh3DVarying` 最後加 `instanceScale`；`Lighting.hlsli` 的 `GpuView` 加 `viewFromClip`；`StandardMaterialParameters.hlsli` 在 `GYO_FORWARD_DECAL` 下多一個 float4；新 `ForwardDecal.hlsli` 與 `standard_decal*.frag`、`standard_unlit_decal*.frag`。
- `camera_render`：抽 `depthCopy`。`mesh_render`：主 pass 的 view 填 `prepassDepth`。
- `sdl_gpu`：嵌四支 decal shader；prepass 畫完後 `CopyDepth`（`SDL_CopyGPUTextureToTexture`，cycle）；格 5 綁複製（nearest），沒有時拒絕（沒有備用的）。
- 文件：RD-4 的 E3 補、新 RD-29（暫定號）、宣告第 E.6.7 節。

## 既有判定的改動（五點）

| 判定 | 守的性質 | 緩的面 | 緊的面 | 緩的性質由誰繼續守 | 根據與證據 |
|---|---|---|---|---|---|
| `render.data` 的 `[rd-abi-view-all]`、`[rd-abi-view-count]`（sampler 9／8 → 10／9） | 取樣器數＝貼圖數＋讀的格數 | 無（期待值照新的格數） | 無 | 同一個判定 | `ShadowTests.cpp:184-188`；view 的格從 5 變 6 |
| `sdl_gpu.shadow` 的 `[gs-fallbacks]`（跳過格 5） | 每一格都有備用的 | 格 5 不要求備用的 | 新 `[gs-fallbacks-prepass-depth]`：格 5 一定沒有備用的 | 沒有 prepass 時 decal 跳過並計數：`sdl_gpu.decals` 的 `[gd-no-prepass-counted]`，突變 `dm-no-prepass-depth-drawn` | 宣告第 E.6.2 節第 3 點（沒有就跳過、計數）；RD-29 |
| `ssao_mutations.json` 的 `pp-ssao-no-normals`（只改 `find`／`replace` 的字面） | SSAO 帶出法線 prepass | 無（突變的語意不變） | 無 | 同一個突變 | `PrepassNeed` 的建構多一個欄位 |

`sdl_gpu.lighting`、`sdl_gpu.material` 的像素期待值沒改（`GpuView`、`Mesh3DVarying` 變長後照過）。

## 實作中踩到的

- **`ForwardDecalModel` 的繞向寫反**：
  - 原因：engine 的模型空間是左手系（`ModelData.hpp:29`、`TangentTests` 的 Square），我照右手系寫，+Y 那一面成了背面。
  - 後果：材質是 `cull = Back`，從 mesh_render 走的 decal 會被剔除。
  - GPU 測試沒抓到：測試的 draw 預設 `cull = None`。
  - 連帶：MikkTSpace 的 `w` 跟著翻成 −1，v 方向的視差因此反向。
  - 發現經過：先在 `[gd-parallax*]` 加 row 的取樣點，row 11 被染紅；再對照 `TangentTests` 找到根因。
  - 修正：繞向改成左手系的正面；shader 維持「v 沿 bitangent 減少」（`Tangents.hpp`）；GPU 測試的 decal draw 改成 `cull = Back`，繞向再錯就畫不出來；D1 的 `[rd-decal-model-front]`、`[rd-decal-model-tangents]` 照左手系判。
- **Hdr 的比較只取 offset 0**：bytes 目標在編碼後的空間混合，線性目標在線性空間混合，半透明的像素本來就不同；B4 的「差 ≤ 2」也只比不透明的。所以 `[gd-hdr]` 只比 decal 不透明或全透明的像素（offset 0）。

## 審查

（待填）

## 驗證

- 本機（macOS arm64，Metal）CTest `-L 'cpu|shader|gpu' -LE network`：第一次全套只有 `render.data` 失敗（`[rd-decal-model-tangents]`，見上一節）；修正後 render、sdl_gpu、camera、mesh、effect 相關的 45 個全過。
- 突變（第一輪，繞向修正前；結果不採用，只記錄）：
  - `decal_mutations.json` 10/10 被殺。
  - `ssao_mutations.json` 中相關的 6 個 6/6 被殺（含改了 find 的 `pp-ssao-no-normals`）。
  - `view_fallback_mutations.json` 8/10、`view_texture_mutations.json` 5/6，沒被殺的 3 個都是 wrong_failure，判定是既有問題、不是這一批造成的：
    - `rv-array-plane-bound`、`rv-array-as-plane-texture`：Metal 的驗證層先 abort（本機手動重現：SIGABRT）。F1 的 dev_log 與批次表〈後續小事〉已記。
    - `vt-loader-unread`：本機手動重現的訊息是「the stage is not one of ShaderStage … a variant's key」，和 expect 的「ends inside a part」不同。這一批沒碰 `ShaderLoader` 與 shader 檔的格式，推測是 E0 改 variant 的鍵之後 expect 沒跟上。〔未在 HEAD 上確認〕
- 突變（第二輪，繞向修正後）：`decal_mutations.json` 10/10 被殺。
- 既有的壞 find：`hdr_mutations.json` 的 `tm-colour-space-encoded` 在 HEAD 上就對不到（count 0），不是這一批造成的。
- L1：見 PR。
