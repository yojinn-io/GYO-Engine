<!-- batch: 2026_12_05_gyo2_render_e1_particles -->
# 2026-12-05 渲染管線線 E1：粒子與加色混合（`v8-arch-gyo2-render-e1`）

Owner：渲染 E 段的任務卡。分支 `claude/gyo2-render-e-f678de`（從 `gyo2`），PR #418（base `gyo2`）。作者 Opus 5.5／high。宣告：[E 段小宣告](../architecture/target/v2/render-effects-declaration.zh-Hant.md)第 E.4 節（Q-E1-1 B：面向相機在 vertex shader 算；Q-E1-2 A：一張參數表）。

## 前提

- 主會話 2026-12-04「E0 的下一步」：E0 的審查開出去後 E1 就可以開工，照已核准的小宣告做；E3 仍等 C4。
- 開工前 fetch＋一般 merge `origin/gyo2`（`06aff6542`），不 rebase。照第 E.4.8 節第 6 點查：`Queue3d`、`Pass3D`、`ColorTarget` 沒被 C、D、F 改成接不上的形狀，不停。
- 不碰：Kernel、camera、object_fps_pvp 的遊戲程式；E0 的 variant 表與 vertex ABI；`Instance3D` 的欄位（第 E.4.8 節）。都沒碰到。

## 事前宣告（D184）

- **判定**：第 E.4.3 節的 P1～P6。標籤 `[fx-*]`（`render.data`，純函式）、`[mf-add]`（材質檔）、`[q3-*]`（`render.pipeline3d`，`Queued3dDraw`）、`[er-*]`（新 ctest `effect_render.module`）、`[ge-*]`（新 ctest `sdl_gpu.effects`，gpu）。
- **突變**：新 `tests/common/render/effects_mutations.json`，15 個（門檻 15），就是第 E.4.5 節預定的 15 個，一個不多。
- **既有判定的改動（五點）**：只有第 E.4.4 節表裡的兩列，逐案在下面「測試的輸入改動」列出；期待值一個都沒改。
- **既有突變的重跑**：find 落在本批改的地方（`Queue3d` 的分組、合批、實例與材質表；`ColorTarget`；`MaterialLoader` 的 `blend`；`mesh_render` 的 `Queue3dPasses`）的全部重跑，改寫的 find 列在下面。

## 卡片判（偏離宣告或宣告沒寫到的地方）

1. **DI 號碼**：宣告第 E.4.6 節寫 RD-18、RD-19，實作時兩號已被 B4（`StandardMaterial`）、B2（遊戲 shader 的檔）用掉；改記 **RD-25（效果的狀態在渲染 World）**、**RD-26（一個排序者）**，暫定號（同 C 段 RD-21～23 的作法）。宣告第 E.4.6 節加了一行註記。
2. **重力用等加速度的解析式**：`StepParticle` 的位置＝p＋v·dt＋½·g·dt²、速度＝v＋g·dt（阻尼另外照 Godot 的「速率減 damping·dt、不低於 0」）。Godot 是半隱式 Euler（`cpu_particles_3d.cpp` 的 `velocity += force * delta; xform.origin += velocity * delta`），結果隨幀長變；同一串 dt 切法不同時粒子位置不同。渲染側沒有權威，但測試要能用解析解檢查（P1「解析解」），所以取解析式。
3. **死在年齡「超過」壽命時**：`age > lifetime` 才死（嚴格大於），同 Godot（`cpu_particles_3d.cpp:1020`，`if (p.time > p.lifetime)`）。等於壽命的那一刻還活著，同一槽下一次重生剛好接上（`[fx-death-past]`）。
4. **`Velocity` 的 X 軸取 cross(相機位置 − 粒子位置, Y)**：宣告寫 cross(Y, 相機位置 − 粒子位置)，差一個正負號。驗算：相機在 −Z 看 +Z（toCamera＝(0, 0, −1)）、速度朝 +Y 時，cross(toCamera, Y)＝(1, 0, 0)＝相機的右手軸，Z＝cross(X, Y)＝(0, 0, 1)＝相機的前方——和 `Camera` 面向的三軸相同（宣告的寫法給 −X，quad 左右翻、uv 鏡像）。覆蓋的像素兩者相同（材質預設 cull `None`），所以只在 uv 上看得出來；寫在 `particle_velocity.vert.hlsl` 的註解（「the axes the Camera facing has」）。
5. **四邊形的索引 `{0, 3, 2, 0, 2, 1}`**：`ParticleQuadVertices` 從左上順時針排（uv (0, 0) 在左上），索引照它；cull 預設 `None`，繞向不影響畫面。
6. **`effect_render` 的 World 測試放 `tests/common/render/EffectRenderTests.cpp`**：宣告寫 `engine/modules/effect_render/tests/`。`mesh_render` 的 World 測試（`PipelineWorldTests.cpp`）也在 `tests/common/render`，同一支 `gyo_render_tests`、同一套 Product 組法；ctest 名照宣告 `effect_render.module`。
7. **來源 World 要 `world_asset`**：`ParticleEmitter` 的材質可以是材質檔（`MeshMaterial3d::file`），抽取時要 `AssetView`；同 `mesh_render`，寫在模組標頭。`config/modules.csv` 的 `effect_render` 列依賴 `render;render_world;camera_render;mesh_render;world_time`，預設 no。
8. **`mesh_render` 的 `kQueue3dPasses` 改成公開常數**：`QueueEffects` 以 `Mount::before` 指名它（第 E.4.2 節第 4 點「以 `Mount::before` 指名」）；原本是 `.cpp` 裡的字串。`Queued3dDraws` 由 `mesh_render` 登記（`Queue3dPasses` 讀它、交給 `Queue3d` 後清空）。
9. **World 測試的幀長 62.5 ms**：`world_time` 一幀最多 5 個固定步（15.625 ms × 5），更長的幀被丟掉（`StepLimit`）；測試用 62.5 ms 的手動幀，期待值照它算。
10. **`ParticleEmitter` 沒有 `operator==`**：`Math::Vec3` 沒有 `==`，預設的比較產生不出來；測試用 `SameValues()` 逐欄比。
11. **`ParticleEmitter` 由 `world_render` 登記**（來源 World 的元件，同 `Mesh3d`、光）；`HashValue` 空的（第 E.4.2 節第 5 點）。

## 做了什麼

- **`BlendMode::Add`**（`RenderCommands.hpp`）：`ToString` 回 `"Add"`；後端 `ColorTarget` 一處（顏色 `SRC_ALPHA, ONE, ADD`；alpha `ZERO, ONE, ADD`）；材質檔的 `"blend"` 多收 `"add"`（不升檔案版本），錯誤訊息改成 `"opaque", "alpha" or "add"`。
- **`render` 的效果**（新 `Effects.hpp`／`Effects.cpp`）：`ParticleEmitter`（Godot `CPUParticles3D` 的子集，名字與預設照 Godot、+Y 朝上）、`ParticleShape`（`Point`／`Sphere`／`Box`）、`ParticleFacing`；純函式 `OneShotDuration`、`SpawnPhase`、`StepParticle`、`SpawnParticle`、`AdvanceParticles`（槽模型）、`ParticleSeed`、`ParticleSize`、`ParticleColor`、`ParticleInstance`、`ParticleInstances`（包圍球）、`SortFarToNear`、`ParticleQuadVertices`／`ParticleQuadIndices`。
- **`Queue3d` 收 `Queued3dDraw`**（`Pipeline3d.hpp`／`.cpp`）：網格項目與 queued draw 是同一張排序表（分組、距離、實體、同實體網格先）；queued draw 自己開一個 batch、不收別人；實例照它給的順序；材質以 `AddMaterial` 併進 pass（有 queued draw 時網格項目的也走 `AddMaterial`，沒有時照舊 push）；`Queued3dDraws{byCamera}` 是 `mesh_render` 的 Resource。
- **粒子的 vertex 階段**（`render/shaders/`）：`ParticleFacing.hlsli`（相機三軸、`FaceCamera`）、`particle_billboard.vert.hlsl`、`particle_velocity.vert.hlsl`；ABI 寫在 `ShaderAbi.hpp` 的粒子一段（`kParticleBillboardVertexSource`、`kParticleVelocityVertexSource`）；`sdl_gpu` 嵌入兩支。
- **新 Module `effect_render`**（`engine/modules/effect_render/`，`GYO::EffectRender`）：`ExtractEffects`（extract schedule：發射器的值、world、layers、材質；材質沒有 vertex 階段時補上面向的 vertex；dt＝來源 `VirtualTime::delta`）、`SimulateParticles`（`ParticleStore`；來源替換時清空、沒抽到的實體丟掉）、`QueueEffects`（每個發射器一份實例；每台看得到的 3D 相機一個 `Queued3dDraw`，`Alpha` 逐台遠到近）、`EffectRenderStatus::ParticlesAlive`。

## 測試的輸入改動（第 E.4.4 節的五點，逐案）

全部只改輸入或呼叫，期待值不動：

- `MaterialFileTests.cpp` 的 `[mf-bad-blend]`：輸入從 `"blend": "add"` 改成 `"multiply"`（仍不認得），期待碼照舊 `BadMember`；新 `[mf-add]` 守「`"add"` 讀成 `Add`」（第 1 列）。
- `Pipeline3dTests.cpp`（15 處）、`LightingTests.cpp`（1）、`ShadowTests.cpp`（1）、`VisibilityTests.cpp`（2）：`Queue3d(...)` 多傳一個空的 `Queued3dDraw` 清單 `{}`（第 2 列）。

## 既有突變的 find（D184）

`Queue3d` 改寫後 stale 的 7 個，改寫 find／replace 的字、意思不變：

- `instancing_mutations.json`：`in-batch-off`（`firstOf` 存的是 order 的位置）、`in-own-joined`（條件改成只看 `e.queued`：自己幾何的項目進鍵、和別的合批）、`in-bin-far-first`（倒過來填的是實例的迴圈）。
- `material_mutations.json`：`mt-pass-material-extract-index`（材質照樣經 `itemMaterial` 放進 pass、draw 指 extract 的索引；第一次改寫成直接 `item.material`，連材質都不放進 pass，意思變了、`wrong_failure`（`[p3-pass-materials-once]` 先錯、之後讀越界 SIGSEGV），改回原意後 killed）、`mt-pass-materials-not-once`（`added` 一律 true）。
- 舊目錄 `docs/architecture/target/v2/scripts/render_mutations.json`：`p3-overlay-in-opaque`（`groupOf` 不看 depthTest）、`p3-own-offset-lost`（`geometry` 的 `vertexOffset` 給 0）。這個目錄 E0 之前就 stale 的 3 個（`p3-mesh-old-life-kept`、`mh-status-not-told`、`g3-cull-front-cw`）不在本批範圍、沒動。

## 驗證

- 本機（macOS arm64、Metal，preset `test`）：標籤 cpu／shader／gpu（network 以外）310/310 過，含 `render.*`、`camera.module`、`ui.*`、`object_fps_pvp.*`、`sdl_gpu.*`、新的 `effect_render.module`、`sdl_gpu.effects`。新案：`render.data` 的 `[fx-*]`、`render.pipeline3d` 的 `[q3-*]` 3 案（pipeline3d 共 31 案 197 個斷言）、`effect_render.module` 7 案 172 個斷言、`sdl_gpu.effects` 6 案 36 個斷言。既有的期待值沒改。
- P6 的 Metal 一次：`sdl_gpu.effects`、`sdl_gpu.material` 在本機 Metal 上過（不是 CI 的判定，同 B4 的 L8）。Linux（Lavapipe）與 Windows 交 L1。
- 突變（D184）：新 `effects_mutations.json` 15/15 killed（門檻 15）。第一輪 15 個都是 `wrong_failure`：我產生 JSON 時 `expect` 的 `-` 跳脫了兩次（`\\-`），比對不到標籤；測試其實都失敗了。改字後 15/15。
- 既有突變（D184）：`instancing_mutations.json` 15/15、`material_mutations.json` 20/20（整份：find 在 `Queue3d` 的材質表與 `mesh_render`），舊目錄 `render_mutations.json` 中 find 在 `Queue3d`、`ColorTarget` 的混合、`mesh_render` 的 13 個 13/13，`visibility` 的 `vs-queue-filter-off`、`phase` 的 `re-phase-mesh-post`、`hdr` 的 `p3-hdr-depth-ignored`、`lighting` 的 `lt-queue-no-camera`／`vx-skin-tangent`、`material_shader` 的 `ms-world-from-view-inverted` 各 killed。
- 時間：E1 的實作到驗證約 1 個工作日以內（牆鐘，跨 12-04 晚到 12-05 凌晨），估 30 h、停止條件 45 h 都沒碰到；沒有單一問題超過 2 小時。突變 15 個，沒超過門檻。

## L1（第一次 dispatch：run 47383513024，head `64c9b4e4a`）

linux-x64、windows-x64、macos-arm64 全 success，CI gate success。

## 審查（設計審查 Opus／high、純粹 Code Review Fable／high；範圍 `06aff6542..64c9b4e4a`）

主會話 2026-12-05：使用者說「合併 #418」時 head 已是 E1、E1 還沒審查，使用者選了「等 E1 審查完再問」（HANDOFF `v8-arch-gyo2-418-merge-after-e1-review`）。報告原文在主 checkout `build/evidence/v8-arch-gyo2-render-e1/`（`design-review-opus.md`、`pure-code-review-fable.md`）。設計審查記 F*，純粹審查記 H*／M*；重疊的合成一列。

**要修（本批修完）**：

| 項 | 問題 | 修法與判定 |
|---|---|---|
| H1 | `Queued3dDraws`、`ExtractedEmitters`、`ParticleStore` 沒有 `HashValue`；`World::Summary` 對「有值但沒有 hash」的 Resource 回 `HashMissing`（`World.cpp:1616`），有 `mesh_render` 的渲染 World 就不能 Summary。同層既有 Resource 都有空的 `HashValue` | 補三個空的 `HashValue`；`[er-render-world-sums]`（渲染 World 的 `Summary` 成功） |
| F1＝H2 | `ExtractEffects` 的 `MaterialReport` 建了就丟：材質被拒時粒子看不見、程式端不知道（AGENTS §1.9） | `EffectRenderStatus::Materials()`（同 `MeshRenderStatus` 的形狀）；`[er-material-told]` |
| F2＝H3 | 材質這一幀畫不了（還沒載入、被拒）時發射器整個不抽取，`SimulateParticles` 當成實體不見、清掉狀態：放完的 one-shot 會再放、循環的會重來 | `ExtractedEmitter::material` 改成 `optional`；有 `GlobalTransform` 就抽取並模擬，材質不成立只在 `QueueEffects` 跳過；`[er-undrawn-simulated]` |
| F3 | 新生粒子從出生那一刻起走（`end − at`）、一步大於壽命，都沒有判定 | `[fx-born-substep]`（一步 0.5 s 對四步 0.125 s）、`[fx-born-long-step]`（2.5 s 對二十步 0.125 s），步長取二進位精確的值 |
| F4 | 卡片判第 4 點（`Velocity` 的 X 的正負號）沒被鎖住：cull `None` 時鏡像的像素相同 | `[ge-velocity-front]`、`[ge-billboard-front]`：cull `Back` 的 draw 畫得一樣（quad 的正面朝相機） |
| F7 | `OneShotDuration` 的說明把上界寫成確切時刻 | 註解改「at most」（最後一顆在 lifetime × (1 − explosiveness) 之前生，`lifetimeRandomness` 讓壽命更短） |
| F5 | 角度方向和 Godot 相反（Godot `material.cpp:1297-1300` 是 (cos, −sin)、(sin, cos)：順時針） | **不改方向、寫進文件**：宣告「名字與預設照 Godot、座標照 gyo2」，角度的正向是座標慣例，照 `Math::MakeRotationZ` 繞相機前方的方向（畫面上逆時針）；`ParticleEmitter::angle` 的註解寫明「從 Godot 搬來的值會反轉」 |
| M4（一部分）、F8（一部分） | `QueueEffects` 的相機判斷少了 `camera.computed.valid`（`Queue3d`、`Shadows` 都有）；`MakeFrustum` 在發射器 × 相機的內層重算 | 每台相機先算一次能不能畫 3D、它的 frustum |
| 低（名字） | `Queue3dPasses` 把 Resource 叫 `others`、把它的格叫 `mine`，方向相反 | 改成 `handed`／`forCamera` |

**不修（理由）**：

| 項 | 理由 |
|---|---|
| F6＝M2（`itemMaterial` 兩條路、queued draw 以整份值當身分） | 沒有 queued draw 的 pass（既有的全部）走直接 push，免掉材質數平方的值比較；兩條路各有判定（`[p3-pass-materials-*]`、`[q3-material-*]`）。每個 draw 複製材質與 `AddMaterial` 的成本歸 RC-E1-8 |
| F8 其餘（quad 每個 draw 抄一份） | 4 個頂點、6 個索引；RC-E1-8 一起看 |
| F9＝M3 的一部分（`Queued3dDraw::mesh` 沒有產生者） | 宣告第 E.2 節第 3 點要的形狀（retained 網格的 draw），RC-E1-3（網格粒子）時補判定 |
| M3 其餘（`Queued3dDraws` 的交接是隱性的） | 同 `CameraPasses::byCamera` 的慣例（照相機順序的格、資料 Resource）；不另加 API |
| M1（`Queue3d` 用 `bool queued` 分兩種輸入） | 重構；兩種輸入的差別正是「可合批的一個實例」對「已組好的 draw」。出現第三種來源時再正規化成一種 phase item（後續候選） |
| M4 其餘（blend／深度／cull 的 data clump、`MaterialOf` 的 fallback） | 重構，跨 `render`／`mesh_render`／`effect_render`；後續候選 |
| M5（步長假設 source 一幀對 render 的 Update 一次） | `render_world` 每個渲染幀先 extract 一次再跑 Main：抽到的 `VirtualTime::delta` 正是這一幀的步長；`[er-one-shot]` 等以每幀的出生數驗了這個對應。`1e-9` 的換算留在原處（一處） |
| M6（facing 的對映寫三處、`Instance3D::world` 的編碼沒有型別） | 編碼是 `ShaderAbi.hpp` 的粒子一段寫的 ABI（作者自帶 vertex 時照它）；enum 值 0 是誤用，不加守衛 |
| M7（one-shot 的重放；`emitting` 關掉超過一個 lifetime 再開不會發射） | 宣告第 E.4.9 節「不做重放」（RC-E1-7）；這個死角記進 RC-E1-7 的觸發條件，交主會話 |
| 低的其餘（`Intersects(Frustum, Aabb)`、`operator==` 半套、`std::visit`、`seed == 0` 的記號、沒名字的數字、quad 的 vector、正交相機的 `Velocity`、排序旋鈕、`BlendMode` 的字串表、輸入範圍、測試的 helper 份數、Module 樣板） | 整潔與既有慣例；正交相機時 `Velocity` 用相機位置算方向是否偏（未確認，宣告只寫透視的例子），記成後續候選；排序旋鈕是 RC-E1-5 |

**修完後的驗證**（本機 macOS arm64，Metal）：

- 測試：標籤 cpu／shader／gpu（network 以外）310/310 過；新案 `effect_render.module` 8 案、`render.data` 的 `[fx-born-*]`、`sdl_gpu.effects` 的 `[ge-*-front]` 都過。既有的期待值沒改。
- 審查後加的 6 個判定，各注入一次它守的錯誤確認會失敗（scratchpad 的臨時目錄，不進 repo：`effects_mutations.json` 已到門檻 15，第 E.4.8 節「突變超過 15 個 → 停下」，所以不加進目錄）：拿掉 `Queued3dDraws` 的 `HashValue`、丟掉材質報告、畫不了就不抽取、新生粒子走整步、`Velocity` 的 cross 反過來、billboard 的右軸反過來，6/6 失敗在對應的標籤上。
- 突變：`effects_mutations.json` 15/15（`EffectRenderModule.cpp` 改了，整份重跑）；find 在 `mesh_render` 的 `re-alpha-writes-depth`、`mh-*` 4 個、`mt-material-state-ignored`、`re-phase-mesh-post` 全 killed。

## L1（第二次 dispatch：run 47399451195，head `0eb9cd615`，審查修完後）

linux-x64、windows-x64、macos-arm64 全 success，CI gate success。主會話核對過（PR head `0eb9cd615`、MERGEABLE），交使用者決定合不合併；這一段照主會話的同意，隨 E2 的 commit 記下（記在 #418 的 head 上會讓 head 變成沒跑過 L1 的 commit）。
