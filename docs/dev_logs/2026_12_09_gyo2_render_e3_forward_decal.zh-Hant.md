<!-- batch: 2026_12_09_gyo2_render_e3_forward_decal -->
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
| `sdl_gpu.linkage` 的 DXIL 計數（`material.size()` 42→48、`pairs.checked` 335→377，只在 Windows 判） | 每個 shader 都找到 DXIL，沒有 pair 被跳過 | 無（只是數目跟著表長大） | 無 | 同一判定：數目＝表的長度 × 3D vertex stage 7 個 | material 表多 4 個內建 decal shader 加 `test_view_slot_5`（測試 shader 各有 dither 變體，算 2 個）：42＋4＋2＝48；pair 多 7 × 6＝42。macOS 與 Linux 不編 DXIL，所以本機沒抓到，L1 第 2 次（run 48331119778，windows-x64）實測就是 48、377 |
| `ssao_mutations.json` 的 `pp-ssao-no-normals`（只改 `find`／`replace` 的字面） | SSAO 帶出法線 prepass | 無（突變的語意不變） | 無 | 同一個突變 | `PrepassNeed` 的建構改成 designated initializer（審查第 5 項），find 只取 `.normals = …` 那一段 |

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

純粹 Code Review：Fable 5.2／high（`pure-code-reviewer`），只給 git 範圍 `df9589974..b60e8a88a`。E3 是機制級（view ABI、`PassDepth`、prepass），照試行規則用 Fable。審查者沒有 build、沒有跑測試，結論是讀碼推論。共 12 項。

**改了的：**

| 項 | 指出 | 處理 |
| --- | --- | --- |
| 1 | 正交相機下 V 錯（寫死指向相機位置），表面不在四邊形平面上時 uv、alpha 橫移 | `ForwardDecal.hlsli`：由 `viewFromClip` 的 w 欄判正交（同 `CameraFacing.hlsli` 的判法），正交時 V＝−forward（`-normalize(viewDepth.xyz)`）。Bevy 兩種都用指向位置（`forward.wesl:27`），這裡偏離，理由是正交 3D 相機在 engine 裡是支援的。新判定 `[gd-ortho]`、`[gd-ortho-outside]`：手動把 V 改回後，`[gd-ortho]` 失敗。沒加進突變目錄（門檻 10 已滿，加了會觸發停止條件）。 |
| 4 | MSAA 相機有 depth prepass，拒絕訊息卻寫「no depth prepass」 | 訊息改成「no depth prepass, or a multisampled one」。不另做 module 層的計數：SSAO 的 `SsaoSkipped` 是因為 compute pass 整個不排；decal 是逐 draw 的，backend 的 `skippedDraws` 就是它的計數。 |
| 5（附帶） | `PrepassNeedOf` 的位置式 aggregate init 夾著 `std::nullopt` 佔位 | 改成 designated initializer。`pp-ssao-no-normals` 的 find 跟著改（見五點表）。 |
| 7 | 四個 decal fragment shader 整段複製基底 shader | 改成和 dither 變體一樣的寫法：基底 shader 加 `#ifdef GYO_FORWARD_DECAL` 分支，decal 檔只剩 `#define` 加 `#include`。非 decal 的輸出是 `min(saturate(a), 1.0)`，位元相同，`sdl_gpu.lighting`、`sdl_gpu.material` 的期待值不動（全套測試通過）。 |

**沒改的（理由）：**

| 項 | 指出 | 不改的理由 |
| --- | --- | --- |
| 1（替代） | 改用 inverse view-projection 直接重建表面的 world position | `position.xy / 尺寸` 換到 NDC 要知道相機的 viewport 在 target 裡的位置，view buffer 沒有這個資訊。現在的做法只用 depth 一個維度，加上正交的修正後兩種投影都對。 |
| 2 | `instanceScale` 與 `viewFromClip` 進了所有 mesh 共用的 ABI；decal 的 shader 綁死四邊形的 layout | 宣告已核准的形狀：E.6.2 定了 `Mesh3DVarying` 的 `instanceScale`，`viewFromClip` 是 C 段 view buffer 的追加。四邊形 layout 的限制已記在宣告第 E.6.7 節的「限制」。改成 projected decal（替代 A）是另一種 decal，不在 E3 的範圍。 |
| 3 | `AppendViewTextures` 是逐 slot 的 if 鏈；「沒有 fallback」借用了 `ViewFallback` 的表示 | 有道理，但這是 C 段既有的結構，E3 只是照樣加一格；改成表驅動要動 C 段的 slot 0–4，和開著的 #468（C3）衝突。列為後續小事，轉主會話。 |
| 5 | `PrepassNeed::depthCopy` 是由 `samples` 導出的；沒有讀 slot 5 的 material 也照樣複製 | 宣告 X-1 定的是「prepass 後複製」，「有人讀才複製」要讓 backend 看後續的 pass，是另一種設計。成本：每台 1-sample 的 prepass 相機多一張 Depth target 與一次複製，記進後續小事。 |
| 6 | 視差後的 uv 超出 [0,1] 時不 clip | 和 Bevy 一樣（`forward.wesl` 沒有 clip），宣告也沒要求。測試的貼圖外圈透明，這點寫在 `DecalCase` 的註解。 |
| 8 | `ForwardDecalMaterialOf(StandardMaterial{})` 是 Opaque，fade 不起作用 | Bevy 一樣：`forward.rs:94` 寫明 Opaque 時沒有效果，由作者選 blend。不替作者改 blend（AGENTS §1.10「既定值便利但不縛作者」）。 |
| 9 | `ViewLighting` 已不只裝 lighting；`ExtractedCamera` 逐欄攤平 `PrepassPictures` | 既有結構的延伸，E3 照 C4 的 `normals`、`ssaoPictures` 同樣接法。改名或整併屬渲染管線整體，轉主會話。 |
| 10 | `Inverse(clipFromView)` 每台相機每 frame 算三次，不可逆時三處行為不同 | 不可逆的投影只會來自作者的錯誤投影參數；decal 留 identity 時畫錯，SSAO 與陰影放棄。統一屬既有結構，列後續小事。 |
| 11 | `CopyDepth` 被拒時舊 picture 仍可被取樣，沒有計數 | 觸發條件是複製目標與 prepass target 的尺寸或格式暫時不一致；兩者都 `FollowTarget` 同一個 output，同一 frame 內不會不一致。不改。 |
| 12 | 測試裡第 14 份 `Device()`／`Picture`；`Decal()` 重述材質的 depth 狀態；裸數字 | 共用 helper 屬 sdl_gpu 測試整體的整理，列後續小事。`Decal()` 的 depth 狀態另有 `[rd-decal-material-depth]` 判 `ForwardDecalMaterialOf` 的輸出。 |

## 驗證

- 本機（macOS arm64，Metal）CTest `-L 'cpu|shader|gpu' -LE network`：第一次全套只有 `render.data` 失敗（`[rd-decal-model-tangents]`，見上一節）；修正後 render、sdl_gpu、camera、mesh、effect 相關的 45 個全過。
- 突變（第一輪，繞向修正前；結果不採用，只記錄）：
  - `decal_mutations.json` 10/10 被殺。
  - `ssao_mutations.json` 中相關的 6 個 6/6 被殺（含改了 find 的 `pp-ssao-no-normals`）。
  - `view_fallback_mutations.json` 8/10、`view_texture_mutations.json` 5/6，沒被殺的 3 個都是 wrong_failure，判定是既有問題、不是這一批造成的：
    - `rv-array-plane-bound`、`rv-array-as-plane-texture`：Metal 的驗證層先 abort（本機手動重現：SIGABRT）。F1 的 dev_log 與批次表〈後續小事〉已記。
    - `vt-loader-unread`：本機手動重現的訊息是「the stage is not one of ShaderStage … a variant's key」，和 expect 的「ends inside a part」不同。這一批沒碰 `ShaderLoader` 與 shader 檔的格式，推測是 E0 改 variant 的鍵之後 expect 沒跟上。〔未在 HEAD 上確認〕
- 突變（第二輪，繞向修正後）：`decal_mutations.json` 10/10 被殺。
- 審查修正後：全套 CTest `-L 'cpu|shader|gpu' -LE network` 331/331 通過（本機 macOS arm64，Metal）。突變（第三輪）：`decal_mutations.json` 10/10、`pp-ssao-no-normals` 1/1 被殺。
- 既有的壞 find：`hdr_mutations.json` 的 `tm-colour-space-encoded` 在 HEAD 上就對不到（count 0），不是這一批造成的。
- L1 第 1 次（run 48318520593，head `acaab998c`）：
  - macos-arm64 成功。
  - linux-x64 只有 `os.file_watch` 失敗（`FileWatchTests.cpp:298`，`CHECK(1 == 2)`）。這是已知的偶發失敗：測試數的是整個程序的執行緒，見 HANDOFF `-1209-gateway-mutations-file-watch-card`，#470 在修。E3 不碰 os。Lavapipe 的 gpu 測試全過。
  - windows-x64 編譯失敗：`tests/common/render/DecalTests.cpp:53` 的 `CHECK(shared_ptr == shared_ptr)`。doctest 要把兩邊印出來，MSVC 找不到 `shared_ptr<const ModelData>` 的 `<<`（C2676）。改成比較 `.get()`。
- L1 第 2 次（run 48331119778，head `471104ee1`）：
  - linux-x64 的測試全過（含 Lavapipe），但診斷關卡擋下 GCC 的 `-Wmissing-field-initializers`：`Prepass.cpp:70` 的 designated initializer 漏了 `ssaoViewport`。已補上 `.ssaoViewport = std::nullopt`。
  - windows-x64 有兩處：
    - 診斷關卡擋下 C4458：`GPUDevice.cpp` 的區域變數 `depth` 遮住了 `State::depth`，已改名 `prepassDepth`。
    - `sdl_gpu.linkage` 的 DXIL 計數要跟著 material 表長大，見五點表。
  - macos-arm64 被取消（cancelled）。
  - 修正後本機相關的 45 個測試全過；`pp-ssao-no-normals`、`dm-no-prepass-depth-drawn` 重跑都被殺。
- L1 第 3 次：見 PR。

## 後續小事（轉主會話）

1. `view_texture_mutations.json` 的 `vt-loader-unread`：expect 和實際的拒絕訊息不同（wrong_failure），不是這一批造成的，推測是 E0 之後沒跟上〔未在 HEAD 上確認〕。
2. `hdr_mutations.json` 的 `tm-colour-space-encoded`：find 在 HEAD 上就對不到原始碼。
3. 審查第 3 項：sdl_gpu 的 view 貼圖綁定改成表驅動（每格一筆：sampler、來源、缺時用 fallback 或拒絕）。等 #468 合併後再做。
4. 審查第 5 項：深度複製改成「有 material 讀第 5 格才複製」。
5. 審查第 9、10 項：`ViewLighting` 的名字與內容；`ExtractedCamera` 改持有 `PrepassPictures`；`Inverse(clipFromView)` 算一次、不可逆時各效果的處理一致。
6. 審查第 12 項：sdl_gpu 測試共用的 `Device()`／`Picture` 抽到共用 header。
7. decal 沒有 dither 變體（`ShaderAbi::DitheredFragmentOf` 沒有 decal 的條目），設了可見距離淡入淡出的 decal 不交叉淡化。
