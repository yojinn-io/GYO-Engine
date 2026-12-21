<!-- batch: 2026_12_10_gyo2_render_d3_taa -->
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
- `sdl_gpu.linkage`：motion 的組合（Engine 的 motion vertex × 4 支 motion fragment，Engine 的 3D vertex × 4 支 static），E3 合併後 416 組（fullscreen pixel 13 支）。
- 突變跑出來後加的判定（宣告第 3.11 節第 5 點）：`sdl_gpu.msaa` 的 `[ga-over-hdr-curve]`；`sdl_gpu fxaa` 的 Hdr 案加暗的邊；TAA 的抽取案加 `Fxaa`（`[taa-world-order]` 多比一段）；前一幀的案的 mesh 移離原點；`[pp-write-tonemapping]` 的 `REQUIRE` 加訊息。
- 測試本身的錯：`[pp-world-next-frame]` 在下一幀之後還用指向 `seen` 元素的參照，`seen` 伸長搬家後是懸空的；整支跑時容量夠沒搬，單獨跑（突變執行器的 baseline）時 Linux 崩潰、Mac 判錯。改成下一幀重新取。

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

照 D184 選：新的 `taa_mutations.json` 31 個、find 落在本線改動行上的、殺它的測試被改的（排除 boot_logo、state_machine、reload、file_watch 因共用標籤字串被誤選的），加上 gyo2 上已對不上而改寫的 3 個，共 80 個。Linux（docker `gyo-linux`，Lavapipe）：

| 目錄 | 結果 |
|---|---|
| `taa_mutations.json` | 31/31 killed |
| `render_mutations.json` | 5/5 |
| `antialias_mutations.json` | 9/9 |
| `hdr_mutations.json` | 16/16 |
| `instancing_mutations.json` | 3/3 |
| `lod_fade_mutations.json` | 3/3 |
| `material_mutations.json`、`material_shader_mutations.json` | 1/1、1/1 |
| `phase_mutations.json` | 2/2 |
| `postprocess_mutations.json` | 4/4 |
| `ssao_mutations.json` | 4/4 |
| `lighting_mutations.json` | 1/1 |

第一輪沒殺的與處理：
- `taa_mutations.json` 整份 baseline 失敗：上面「測試本身的錯」的懸空參照。修好後重跑。
- `taa-jitter-shifted`（wrong_failure）：被 `[taa-jitter-cycle]` 殺（重設幀不在 jitter 0），expect 改成它；`[taa-jitter-values]` 比的是表本身，這個突變不動表。
- `taa-reset-settled-same-frame`（survived）：原本把寫回移到 Last，和 Note 同一個 stage 時 Settle 先跑，結果與正確的一樣（等價突變）。改成「寫回不看 render World 有沒有畫過」（拿掉 `SeenTaaResets` 的檢查），被 `[taa-world-reset-again]` 殺（遊戲的重設一次都沒畫到）。
- `taa-previous-new-identity`（survived）：測試的 mesh 在原點，現在的位置就是單位矩陣。mesh 移離原點。
- `pp-fxaa-before-tonemapping`、`pp-bloom-after-tonemapping`（wrong_failure）：作者 System 夾在中間的案裡，順序反過來是排程的環。改看 TAA 的抽取案（`[taa-world-order]`，該案加了 `Fxaa`）。
- `gp-fxaa-linear-luma-as-is`（survived）：亮的邊兩種 luma 都偵測到。加暗的邊。
- `ga-over-tonemap-not-remultiplied`（survived）：`None` 不跑 tonemapping。加 `[ga-over-hdr-curve]`。
- `cp-hdr-no-tonemapping`（wrong_failure）：`REQUIRE` 沒有訊息，加上。`cp-hdr-tonemapping-after-overlay`（wrong_failure）：被 `[cp-hdr-output-placed]`（輸出 pass 緊接在 `PostProcess` 之後）殺，expect 改成它。

PR 線合併前的完整重跑另外背景跑（D184）。

## 驗證

- Mac（Intel，Metal）：建置 0 warning；`ctest -L "cpu|shader"` 310/310；`sdl_gpu` 的 gpu 23/23。
- Linux（docker `gyo-linux`，映像 `gyo-linux-toolchain:l1-20261112`，Xvfb＋Lavapipe）：全部重建 0 warning；`ctest -R "^(render|sdl_gpu)\."` 43/43。
- L1 第一輪（run 48505052844）：linux-x64 過；windows-x64 兩處是本批的錯：`sdl_gpu.linkage` 的計數算錯（fullscreen pixel 是 7 支內建＋6 支測試＝13，配對 416，原寫 12／415；只有 DXIL 建置會檢查，Mac 與 Linux 看不到），以及 `GPUDevice.cpp` 的區域陣列 `targets` 遮蔽成員（C4458，超出警告基準），改名 `colourDescriptions`。macos-arm64 失敗的是 `object_fps_pvp.client.4` 逾時。
- L1 第二輪（run 48516193397）：windows-x64、linux-x64 過；macos-arm64 仍是 `object_fps_pvp.client.4` 逾時（300.05 秒），其餘 309 個過。gyo2 最近三次 L1 的 client.4 是 282.57、293.70、284.87 秒（逾時 300 秒），本來就快撞線。
- 本批有沒有讓它變慢：本機（Mac Intel，RelWithDebInfo）把本批與 E3（#478 的 head `ba8dc7dd6`，等於 D3 之前的 gyo2）的 client 測試交替各跑兩次：`1:6` 區段 E3 19／20 秒、D3 19／20 秒；`31:` 區段（client.4）E3 125／117 秒、D3 117／128 秒。沒有差別。第一次不交替量到的 2.5 倍是機器負載（load average 約 22），不算。本批的新 System 在沒有 TAA 相機時都提早返回。
- 所以 client.4 逾時是 gyo2 既有的餘裕不足，不是本批造成。E2 #469 的 `41c3701cd` 已照耗時把 client 測試重切成四段；#469 合併後 merge gyo2 重跑 L1。

## 合併 gyo2（#469、#468）

- 編號：主會話給 D3 的正式號 RD-31（TAA）、RD-32（前一幀）；RD-30 是 C3 的環境。改了 `render.zh-Hant.md`、兩處註解、`taa_mutations.json` 的 guard。
- 衝突 7 個檔，解法寫在合併 commit。要記的兩件：
  - C3 把 3D pass 的 instance 綁定延到第一個 draw（天空先畫時，D3D12 會讀到沒綁的 slot）。TAA prepass 的前一幀 instance 綁定跟著移到同一處。手動突變（拿掉這個綁定）讓 `sdl_gpu taa` 在 Metal 上 SIGABRT，表示有走到；不是判定抓的，所以不算判定殺掉。
  - 語意衝突：C3 的 `sdl_gpu environment` Hdr 案假設 tonemapping pass 會編碼。修訂 1 之後它寫線性光，改用 `AppendTonemapped`（tonemapping 加輸出 pass）。`PipelineFullscreen` 多了 `moreFormats`，天空的初始化補 `{}`。
- D184：find 落在解衝突寫出的行上的突變：0 個。`render_mutations.json` 的 4 個 find（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`）在 gyo2 上本來就找不到，不是這次造成。
- Mac：建置 0 warning；cpu|shader 312/312；sdl_gpu 的 gpu 24/24。L1 見 PR。

## D184 合併前完整突變重跑（2026-12-11）

- 範圍：`tests/common/render/*_mutations.json` 的 23 個目錄，加 `docs/architecture/target/v2/scripts/render_mutations.json`，共 689 個。head `4ea469dbb`，Linux（`gyo-linux` docker、Lavapipe、Xvfb），用 `run_mutations.py` 逐目錄跑。基線：全部重建 0 warning；`render.*`、`sdl_gpu.*` 44/44。
- 結果：680 killed，3 survived，2 wrong_failure，4 stale。
- 本批造成的 3 個，在本批修好（Linux 上用 `--only` 重跑，3/3 killed）：
  - `ga-over-tonemap-coverage-curved`（wrong_failure）：其實被修訂 1 加的 `[ga-over-hdr-curve]` 殺掉了，是 expect 沒跟上。把 expect 改成這個判定。
  - `gh-pixel-stretched`（survived）：修訂 1 之後，tonemapping 寫整張畫面，只有輸出 pass 有 viewport。`[gh-pixel-mapped]` 的案用 None，只跑輸出 pass。所以把突變改指 `output_linear.frag.hlsl`，案名改成「the output pass reads …」。在 tonemapping 的 shader 裡做同樣的改法，讀到的 texel 相同，不算突變。
  - `pp-grading-none-grades`（survived）：修訂 1 讓相機在 None 時不跑 tonemapping pass，`[gg-none]` 那一列改走 `AppendTonemapped` 後，就沒走到 curve 的 None 分支。但 material 在 shader 裡做 tonemapping 時仍會走到。把這一列改成直接給 tonemapping pass None，再接輸出 pass。
- 不是本批造成的，列為後續：
  - `cp-phase-order-reversed`（survived）：`Compose.hpp` 的 `operator[]` 寫和讀走同一個，反轉兩邊一起換，是等價突變。gyo2（`497347a16`）的 `Compose.cpp` 同樣用 `phases[phase]`，本來就是這樣。要守相位順序，突變要改到 `ComposePasses` 的相位迴圈。
  - `vt-loader-unread`（wrong_failure）：已經是批次表的 E3 後續 (1)。實際訊息是 `ShaderDataTests.cpp:60` 的 `REQUIRE(loaded.has_value())`，expect 寫的截斷訊息沒出現。
  - `render_mutations.json` 的 4 個 stale（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`）：在 gyo2 上本來就找不到。
- 附帶：E3 後續 (2) 的 `tm-colour-space-encoded`，D3 改過 find，這次是 killed。
- L1（`adee68da9`，run 48601475563）：linux-x64、windows-x64 綠。macos-arm64 第一次在 58 分鐘時被取消，一個步驟都沒跑（沒分到 runner）；重跑失敗的 job 後綠。

## 合併 gyo2（#475、#487、#482、#484 等，2026-12-11）

- 主會話用 `git merge-tree` 查到和 gyo2（`a67b26189`）有衝突，fetch 後 merge（不 rebase）。
- 文字衝突 2 個檔：
  - `render.zh-Hant.md`：開頭的更新紀錄，與 RD-4。兩邊都保留：D3 的條目在 C2 之前；RD-4 的「D3 補」放在原位，「C2 補」照 gyo2 接在最後。
  - `GPUDevice.cpp` 陣列 target 的深度 pass：斷言保留 D3 的 `!pass.motion`，註解用 C2 的（陣列與 cube 陣列）。
- 語意衝突 1 處：C2 把 `GPUTarget::array` 換成 `shape`，「是平面」改用 `!Layered()`。D3 的兩處（prepass 的 motion target、全畫面 pass 的其他 target）照同樣的寫法改，否則編不過。
- D184：find 落在解衝突寫出的行上的突變有 0 個；`decal_mutations.json` 的 `dm-no-depth-copy` 在衝突處的上一行。GPUDevice 的 C2 與 D3 改動自動合併的部分，重跑 `shadow_mutations.json`、`taa_mutations.json`、`decal_mutations.json` 全部（Linux）。結果見下。
- 驗證（`f75b1eaa4`）：
  - Mac：建置 0 warning；`sdl_gpu` gpu 24/24；cpu|shader 316/316。
  - Linux：建置 0 warning；`render.*`、`sdl_gpu.*` 44/44。突變 `shadow` 25/25、`taa` 31/31、`decal` 10/10，全部 killed。
  - L1（run 48628225521）：三平台綠。
