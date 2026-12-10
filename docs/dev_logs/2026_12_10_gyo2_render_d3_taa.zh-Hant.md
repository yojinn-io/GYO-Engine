# 2026-12-10 渲染管線線 D3：TAA，與修訂 1「目前的畫面」延伸到 tonemapping 之後（`v8-arch-gyo2-render-d3`）

Owner：渲染 D 段的任務卡。分支 `claude/gyo2-render-d3`（從 `gyo2`），PR 見 HANDOFF。作者 Opus 5.5／high。宣告：[D 段小宣告](../architecture/target/v2/render-pipeline-d-declaration.zh-Hant.md)第 3 節、修訂 1 在第 3.10 節，實作後的對照在第 3.11 節。

## 前提

- 動工前核准：D 段 2026-12-03（HANDOFF `v8-arch-gyo2-approve-415-420`）；修訂 1「#420 D3 核准」（HANDOFF `v8-arch-gyo2-approve-433-rev2-420-d3`）。開工：使用者「叫醒渲染 D、E 卡開工 D3、E3」。
- D3-5 停在停止條件（收斂到 4× MSAA ±8 達不到），主會話轉使用者的決定 A（「照建議，選 A」，HANDOFF `v8-arch-gyo2-1210-render-d3-taa-reference-a`）：改成對 CPU 參考逐幀比。
- 門檻：突變 32（修訂 1）。估時 35～49 h（修訂 1 後），D3-5 改判定另加 3～5 h。
- 不碰：Kernel、camera、net、object_fps_pvp。參考：Bevy `bevy_anti_alias/src/taa`（`mod.rs`、`taa.wesl`）、`bevy_render/src/camera.rs` 的 `jitter_projection`、`bevy_pbr/src/prepass`、`bevy_core_pipeline` 的 `post_process_write`。

## 做了什麼

- **修訂 1**（`9d6e08cf5`）：相機的畫面兩張互換（`TakeSecondPicture`、`TakePostProcessWrite`、`CurrentPicture`）；tonemapping、FXAA、bloom 改成 `camera_render` 的 System，順序 TAA → bloom → tonemapping → FXAA；tonemapping 寫線性的光，`None` 不跑；輸出 pass 只有一種（`OutputPass`：bytes 複製、線性經 `output_linear.frag`）；FXAA 在線性畫面上取 luma 的平方根。
- **TAA**（`Taa.hpp/.cpp`、`taa.frag.hlsl`）：`TemporalAntiAliasing{reset}`、`kTaaJitter`（Halton(2, 3)−0.5）、`JitterProjection`、`TaaHistories`＋`SyncTaaHistories`、`CameraTaaPass`（MRT：畫面與歷史）；`taa.frag` 照 `taa.wesl` 移植（深度方向與 bytes 畫面兩處不同，寫在檔頭）。
- **前一幀**：`world_render` 的 `NoteTaaResets`／`SettleTaaResets`（`reset` 的寫回）與 `KeepPreviousMeshes`（`PreviousGlobalTransform`、`PreviousSkinPose`）；`mesh_render` 的 `ExtractPreviousMeshes3d`；`Queue3d` 在 TAA 相機的 pass 旁給 `PreviousGeometry`；`PrepassOf` 放進 `PassDepth` 的 motion 欄位。
- **motion prepass**：`Rg16Float` 的 motion target（`PrepassTargets`）；`prepass_motion.vert`＋`prepass_motion*.frag`、材質自己的 vertex 階段配 `prepass_motion_static*.frag`；後端的 depth-only pass 多一個顏色 target。
- **camera_render**：`ExtractCameraTaa`（新 System；MSAA 的相機不畫、計數）、`QueueTaaPasses`。
- **D3-5 改判定**（本次）：`plugins/sdl_gpu/tests/TaaReference.hpp`（CPU 參考），`sdl_gpu.taa` 改成逐幀比對與覆蓋率的弱判定。
- **E3 合併**：`MotionVarying::previousWorldPosition` 改成 `TEXCOORD8`（E3 的 `instanceScale` 佔 `TEXCOORD7`）。E3 的 `sdl_gpu.decals` 的 Hdr 案以 tonemapping pass 把畫面放上目標；修訂 1 之後 tonemapping 寫線性的光，改成輸出 pass（`OutputPass`，Linear），判定不變。E3 讓三個既有突變的 find 在 gyo2 上已對不上（`tm-colour-space-encoded`：C4 把 `ColourSpaceOf` 改成 switch；`sm-linear-tonemapped`、`pp-fog-after-curve`：E3 的 decal alpha），照現在的程式改寫。

## 卡片判

- TAA 用 MRT 同時寫畫面與歷史（宣告第 3.3 節第 6 點寫不用 MRT）：修訂 1 之後，歷史若當目前的畫面，bloom 會加在下一幀要讀的歷史上。Bevy 也是 MRT。寫進第 3.11 節第 2 點。
- 前一幀的 `clipFromWorld` 放在 `TaaHistories` 的每台；材質自己的 vertex 階段的 motion 寫 0（RC-D3-6）；jitter 一個式子；bytes 畫面在編碼後的值上混。同上。
- 兩個新 System 是因為既有的抽取 System 參數已到 16 個上限。
- `CameraPictures::Of` 的非 const 版改成委給 const 版（兩份相同的迴圈讓 `tm-sync-picture-shared` 的 find 有兩處）。

## 測試

- `render.data`：新 `TaaTests.cpp`（`[taa-jitter-*]`、`[taa-history-*]`、`[taa-pass-*]`）。
- `render.extract`（`PipelineWorldTests.cpp`）4 案：prepass 與 motion、TAA 在 `PostProcess` 第一個、之後 bloom 與 tonemapping 讀它寫的（`[taa-world-tonemapping-reads]` 本次加）、`reset` 在下一個 First 寫回；MSAA 的相機不畫、拿掉放掉、加回是新的；`world_render` 的前一幀；蒙皮的前一幀。
- `render.pipeline3d`（`Pipeline3dTests.cpp`）2 案：`Queue3d` 的 jitter 與並列的前一幀；prepass 的 motion。`[pp-write-tonemapping-curve]` 本次加。
- 新 ctest `sdl_gpu.taa`（gpu）：bytes 與 Hdr 的靜止斜邊各 32 幀對 CPU 參考（`[gt-reference]`、`[gt-reference-hdr]`）、bytes 的覆蓋率（`[gt-coverage]`）、平移的 motion 對 CPU 算的（`[gt-motion]`、`[gt-motion-elsewhere]`）、重設幀等於沒有 TAA 的畫面（`[gt-reset]`、`[gt-reset-history]`）。
- `sdl_gpu.linkage`：motion 的組合（Engine 的 motion vertex × 4 支 motion fragment，Engine 的 3D vertex × 4 支 static），E3 合併後 415 組。

## 改判定的檢證

D3-5：宣告第 3.11 節第 1 點的表（改了什麼、守的性質、原判定達不到的證據、緊的面、緩的面與誰接著守、容差的實測）。實測：

- 停止時（Metal，`e023c98ba`）每幀離 4× MSAA 最遠的像素：`1:128 2:128 3:60 4:66 5:48 6:32 7:41 8:49 9:56 10:63 11:46 12:53 13:37 14:22 15:32 16:41 … 30:15 31:25 32:34`。
- 改判定後，每幀離 CPU 參考最遠的像素：Lavapipe bytes 全 0、Hdr 最多 1；Metal bytes 最多 1、Hdr 最多 1。邊緣像素 (3, 3) 的紅逐幀與參考相同（Lavapipe bytes 32 幀全同）。
- 覆蓋率（bytes，第 25～32 幀平均 對 8 個 jitter 的覆蓋率 95.6）：內側 93.6（Lavapipe）／93.1（Metal），四角 104.25（兩邊相同），最大差 8.6，容差 10。

修訂 1 的判定改動在 `9d6e08cf5` 的 commit 說明（既有 `sdl_gpu.hdr`／`msaa`／`fxaa` 期待值與容差不變，tonemapping 到輸出 pass 的組合照新形狀改寫）。

### 既有突變的 find 跟著改（29 個）

D3 與修訂 1 改動的行上的既有突變：25 個照新的程式改寫 find（意思不變；`pp-ssao-no-normals` 合併時取 E3 的寫法；`aa-msaa-no-copy`、`aa-fxaa-thresholds-swapped`、`cp-hdr-*` 四個、`pp-bloom-after-tonemapping`、`pp-bloom-before-resolve` 的 expect 或 what 跟著新的形狀改），1 個（`tm-sync-picture-shared`）在 `CameraPictures::Of` 的重複拿掉後 find 恢復唯一，3 個隨被拿掉的機制退役：

- `aa-sync-tonemapped-not-made`：`Hdr`＋`Fxaa` 的輸出前畫面拿掉了；第二張畫面的「有 pass 取才配」由 `pp-second-every-frame`（`[cp-second-lazy]`）守。
- `aa-hdr-fxaa-tonemaps-target`：Compose 的 `Hdr`＋`Fxaa` 分支拿掉了；順序由 System 決定，`pp-fxaa-before-tonemapping` 守。
- `pp-bloom-after-author-post`：bloom 是 System 之後，作者的 pass 在 bloom 前或後由作者自己的 System 決定。

## 突變

MUT_RESULT

## 驗證

LINUX_RESULT
