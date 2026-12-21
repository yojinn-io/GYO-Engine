<!-- batch: 2026_12_05_gyo2_render_e2_effect_material -->
# 2026-12-05 渲染管線線 E2 後續：效果自己的材質（`v8-arch-gyo2-render-e2-effect-material`）

Owner：渲染 E 段的任務卡。分支 `claude/gyo2-render-e2-effect-material`（從 `origin/gyo2` `751ef0b56`）。作者 Opus 5.5／high。宣告：[E 段小宣告](../architecture/target/v2/render-effects-declaration.zh-Hant.md)第 E.5.6 節（上段：效果的材質元件是公開介面）。

## 前提

- 使用者 2026-12-05 在 side chat 定 A：效果自己持有材質，照 hanabi 的形狀（HANDOFF `v8-arch-gyo2-effect-material-ownership`，主會話記）。
- 本卡擬的形狀 1～6 由使用者經主會話核准（原話「核准」）；核准列也由主會話記，本卡不記。
- 抽查 hanabi：`bevy_hanabi/src/lib.rs:733-741`（`738b353`）的 `EffectMaterial` 是效果專用元件、和 `ParticleEffect` 掛在同一個實體上；但它只放貼圖，shader 在效果的模組、混合在 `EffectAsset`（`src/asset.rs:116`）。gyo2 取形狀、內容沿用 `Material3d`。

## 事前宣告（D184）

- **判定**：`effect_render.module` 的 `[er-effect-material-own]`、`[er-mesh-material-not-effects]`、`[er-mesh-keeps-mesh-material]`（新案：同一個實體的網格與效果各用各的材質）；既有測試照過。
- **突變**：`effects_mutations.json` 加 3 個（門檻 3）：`em-emitter-reads-own`、`em-trail-reads-own`、`em-none-built-in-unlit`。
- **既有判定的改動（五點）**：寫在宣告第 E.5.6 節。`effect_render` 的四案只把輸入元件從 `MeshMaterial3d` 換成 `EffectMaterial3d`，期待值與標籤不動。

## 做了什麼

- `render`：`Effects.hpp` 加 `EffectMaterial3d`（欄位同 `MeshMaterial3d`，`kInSummary = false`）。
- `world_render`：登記 `EffectMaterial3d`。
- `effect_render`：`ExtractEffects` 讀 `EffectMaterial3d`，不再讀 `MeshMaterial3d`；抽出後的材質 `EffectMaterial` 改名 `ExtractedEffectMaterial`。
- 文件：RD-25、宣告第 E.2（例子）、E.4.2、E.5.2 節的材質說法，宣告新第 E.5.6 節。

## 審查

純粹 Code Review：Fable／high（`pure-code-reviewer`，只給 git 範圍 `751ef0b56..eccb63c24`）。

| # | 指出 | 處理 |
|---|---|---|
| 3 | 新測試靠粒子數量（`Burst(3)`／`Burst(2)`）辨認發射器的 draw | 修：兩個發射器給不同顏色，以實例色辨認 |
| 5 | 續行對齊沒跟著改名調、`Effects.hpp` 的 include 順序 | 修 |
| 5 | `ExtractedEffectMaterial` 與 `ExtractEffectMaterial` 只差 `ed` | 不改：render 的 `ExtractMaterial` 回傳 `ExtractedMaterial`，照同一個慣例 |
| 5 | `extracted` 為 nullopt 時其他欄仍有值 | 不改：既有形狀，不在這一批 |
| 1 | 同一個實體同時有發射器與拖尾時只有一個 `EffectMaterial3d`，兩者共用（作者給的 vertex 階段會套到另一種效果；被拒的材質記兩次） | 不改：核准的形狀是「粒子和拖尾都讀它」；轉主會話（替代：效果各自的欄位、各一個元件，或拆子實體） |
| 2 | `EffectMaterial3d` 與解析規則是 `MeshMaterial3d`／`MaterialOf` 的複本；`effect_render` 沒有測試走 `file` 分支 | 不改：核准的形狀是「欄位同 `MeshMaterial3d`」；共用型別與單一解析函式會動 render 的 `MaterialOf`，轉主會話。`file` 分支的缺口自 E1 就有 |
| 4 | `Effects.hpp` 多依賴 `Drawables.hpp` | 不改：核准的位置是 `Effects.hpp`；併入第 2 點一起交主會話 |
| 6 | 只帶 `MeshMaterial3d` 的效果靜默改畫內建 unlit | 不改：這就是新契約（`[er-mesh-material-not-effects]`）；repo 內沒有舊用法 |

## 驗證

- 本機（macOS arm64）CTest `-L 'cpu|shader|gpu' -LE network`：審查前 311 個中 309 過；`gyo_os_tests`、`os.wake_fallback` 在負載約 55 下逾時，負載降到約 39 後單獨重跑都過（這一批沒碰 OS 層）。審查修正後重跑 `effect_render.module`、`render.data` 也都過。
- 突變：`effects_mutations.json` 全部 23 個都被殺，其中這一批新加的 3 個在審查修正後又重跑一次，也都被殺。
- 新案第一次跑失敗：拖尾的帶在只有一段時也是 6 個 index，`ParticleDraws` 把它一起算進去（4 個 draw，不是 2 個）。修的是測試的辨認方式，期待值不動。
- L1：見 PR。

## 使用者的決定與跟上 gyo2（#420 合併後）

- 使用者經主會話（原話「#446 第 1 點選 A，合併 #446」）：審查第 1 點選 A，維持形狀，寫成限制。限制寫在宣告第 E.5.6 節「限制」與 RD-25。被拒材質記兩次、第 2／3 點由主會話記進〈後續小事〉，這一批不做；第 4 點是新契約，不改。
- #420（渲染 D）合進 gyo2 後，#446 有衝突。照主會話指示，以一般 merge 跟上 `origin/gyo2`（`6fc7c6c76`），不 rebase、不強推。
- 衝突只在 `render.zh-Hant.md` 的更新列：兩邊的條目都保留，這一批的放在最前面。
- `WorldRenderModule.cpp` 自動合併，其中帶進了 gyo2 的程式，所以本機重跑相關測試、L1 重跑。
- 本機（合併後）：建置過；CTest 中 render、effect、sdl_gpu 相關的 38 個全過（`cpu|shader|gpu`，不含 network）；新加的 3 個突變 3/3 被殺。L1：見 PR。
