<!-- batch: 2026_12_10_gyo2_render_d1_2_fog_shadow -->
# 2026-12-10 渲染管線線 RC-D1-2：霧的散射照方向光陰影衰減（`v8-arch-gyo2-render-d1-2`）

Owner：渲染 D 段的任務卡。分支 `claude/gyo2-render-d1-2`（從 D3 的 `claude/gyo2-render-d3` 開；#480 合併後 merge gyo2 再開 PR）。作者 Opus 5.5／high。宣告：[D 段小宣告](../architecture/target/v2/render-pipeline-d-declaration.zh-Hant.md)第 6 節。

## 前提

- 動工前核准：2026-12-10，Q-RC-D1-2-1＝A（unlit 也衰減），使用者「選 A」（HANDOFF `v8-arch-gyo2-1210-rc-d1-2-approve-a`）。
- 估時 6～9 h，停止條件 13.5 h，或 unlit 的 ABI 改動波及 C 段以外的 shader 表。
- 參考：Bevy `apply_fog`（`bevy_pbr/src/render/pbr_functions.wesl:865-920`，`6a911653f`）。

## 做了什麼

- `Fog.hlsli`：在 `GYO_VIEW_SHADOWS` 下 include `ViewTextures.hlsli` 與 `Shadows.hlsli`，方向光的散射每盞乘 `DirectionalShadow(view, i, worldPosition, -direction)`。法線用視線方向，不看 `receivesShadows`（照 Bevy）。
- `StandardUnlit.hlsli`：定義 `GYO_VIEW_SHADOWS`。unlit 的六支 shader 都讀 view 的陰影（格 0，t1）。
- 後端與 `ShaderAbi` 沒改：shader 工具照反射讀到的名字給格位，後端照 `viewTextures` 的位元綁。
- `FogReference.hpp`：`Light` 加 `shadow`（預設 1）。

## 卡片判

- 陰影貼圖的 bias 設 0，讓測試的陰影只由貼圖決定，光的方向只管散射的對齊。這樣測的是「乘不乘陰影、在哪裡取樣」，不是 C1 的 bias。
- D1-2-4 用 `test_fog_unshadowed` 的資源數判：不讀 view 貼圖就不可能衰減，不另畫一案。這支測試 shader 不是內建的，不進 `sdl_gpu.linkage` 的表（組數不變）。

## 測試

- `sdl_gpu.fog`：新案 `a directional light's shadow takes its inscattering away, lit or unlit, whatever the mesh receives`，判定 `[gf-shadow-taken]`、`[gf-shadow-lit]`、`[gf-shadow-not-receiver]`、`[gf-shadow-unlit]`、`[gf-shadow-none]`。
- `sdl_gpu.shader_data`：`[gs-fog-unshadowed]`。
- ABI 判定的期望值跟著改：`[gl-abi-resources]`、`[gd-abi-resources]` 的 unlit 多陰影一格。

## 突變

`postprocess_mutations.json` 加 4 個，Mac（Metal）上用手動執行器（套用、建置、跑該案、還原）逐個跑，全部在預期的判定上失敗：

| id | 殺它的判定 |
|---|---|
| `pp-fog-shadow-not-taken` | `[gf-shadow-taken]` |
| `pp-fog-shadow-at-camera` | `[gf-shadow-taken]` |
| `pp-fog-shadowless-light-dark` | `[gf-shadow-none]` |
| `pp-fog-unlit-unshadowed` | `[gf-shadow-unlit]` |

不加的與原因寫在目錄的 description。Linux（Lavapipe）上的突變執行器沒跑這 4 個（當時 Linux 的 volume 在跑 #480 的完整重跑），看 L1 的判定結果。

## 驗證

- Mac（Intel，Metal）：全部重建 0 warning；`sdl_gpu` 的 gpu 24/24；`ctest -L "cpu|shader" -R "render|sdl_gpu|shader"` 22/22。
- Linux（Lavapipe）與 Windows：還沒跑，PR 開了以後看 L1。

## 合併 gyo2（#480、C2 #484 等，2026-12-11）

#480 合併後（`4b1a2a840`），把 `origin/gyo2`（`86fcf2204`）merge 進來（不 rebase）。三處衝突：

- `render.zh-Hant.md` 的「更新」行與 RD-4：兩邊都是插入（RC-D1-2 的 unlit 讀陰影、C2 的 `GpuPointLight` 與格 1），都留。
- `LightingTests.cpp`、`DecalTests.cpp` 的 ABI 期望值：lit 用 C2 的（多 point shadows，格 1），unlit 用 RC-D1-2 的（只多 directional 的陰影，格 0）。

和 C2 的對照：

- C2 開始用 view 貼圖格 1（`viewPointShadows`），開關是 `GYO_VIEW_POINT_SHADOWS`，只有 `StandardMaterial.hlsli` 定義；unlit 只定義 `GYO_VIEW_SHADOWS`，所以仍只讀格 0（底色貼圖之後：t1），宣告 §6.8 與上面的 ABI 說明不用改。
- `Shadows.hlsli` 被 C2 改寫（`ArrayShadow` 抽出來、加聚光與點光），`DirectionalShadow(view, i, position, normal)` 的簽名沒變；point shadow 的函式 unlit 不呼叫，反射不會多出格 1（`[gl-abi-resources]`、`[gd-abi-resources]` 通過即為證）。

驗證：

- Mac（Intel，Metal）：0 warning；`sdl_gpu` 的 gpu 24/24；`ctest -L "cpu|shader"` 全部 316/316。
- 突變（D184：`Fog.hlsli`、`StandardUnlit.hlsli` 上的全部 7 個，含 RC-D1-2 新加的 4 個；`[gl-abi-resources]`、`[gd-abi-resources]` 沒有突變以它們為 expect）：Mac 上用 `run_mutations.py` 跑，6 killed、1 stale。
  - stale 的是 `pp-fog-scattering-no-exposure`：RC-D1-2 自己在散射那行後面加了 `* shadow`，`find` 對不上（和合併無關，是 RC-D1-2 當時只跑新加的 4 個而漏掉的）。`find`／`replace` 跟著補上 `* shadow`，重跑 killed（`[gf-scattering]`）。
- Linux（Lavapipe）：這次沒跑。`docker --context gyo-linux` 連不上主機（`192.168.3.20:22` Connection refused），看 L1 的 linux-x64。
- L1（PR #495，run 48694487631，head `045f2e0f0`）：linux-x64（含 Lavapipe 的 GPU 測試）、windows-x64、macos-arm64 全綠。
