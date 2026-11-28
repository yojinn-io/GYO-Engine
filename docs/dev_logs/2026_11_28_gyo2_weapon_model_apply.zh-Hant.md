# 2026-11-28 武器模型分檔的套用（`v8-arch-gyo2-weapon-model-apply`）

Owner：「任務卡」武器模型分檔的套用。分支 `claude/gyo2-weapon-model-apply-4230d1`（PR #381，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[weapon-model-apply-declaration.zh-Hant.md](../architecture/target/v2/weapon-model-apply-declaration.zh-Hant.md)。

## 前提（使用者的決定，經主會話轉達）

1. 使用者 2026-11-28 依武器模型研究（PR #380）的結構重新匯出整批模型（`~/Documents/3DModel/gyo_object_pvp-20261128T094842Z-1-001.zip`，SHA-256 `ff0a7da6…`，壓縮包裡沒有 JSON）。
2. 「#381 武器套用 核准。」：宣告的推薦全部採用（A2、B1、C1、D1、E2）。HANDOFF `v8-arch-gyo2-weapon-model-apply-approved`。
3. 第 3.6 節的來源（使用者 2026-11-29 在這張卡回答）：`Arms.fbx` 與五個片段檔的骨架與動畫「不確定」；Patchwood AK「全部自己做的」。

## 做了什麼

- **搬檔與新增**（宣告第 4.1 節）：
  - 搬（內容換成新版）：`Player_V20.fbx` → `characters/player/models/`；`Nailer1_FPS.fbx` → `viewmodel/models/Nailer_FPS.fbx`；`Nailer2_TPS.fbx` → `world/models/Nailer_TPS.fbx`。
  - 搬（內容不變）：三張 `LowPoly_*.png` → `characters/player/arms/textures/`。
  - 新增：`characters/player/arms/models/Arms.fbx`、`viewmodel/animations/Nailer_FPS_{Idle,Shoot,Reload,Draw,Hide}.fbx`、`characters/player/textures/V08_*.png`（15 張）。
  - 不動：`UAL1_Standard.fbx`、`Nailer1_D.png`、`Nailer2_D.png`（和交付的逐位元組相同）。
  - Patchwood AK（A2）：38 個檔逐檔複製到主 checkout 的 `build/art-source/object_fps_pvp/weapons/patchwood_ak/version01/export/`（SHA-256 前後相同），交付日期、不進 repo 的原因、已知問題與來源記在該處的 `README.md`。
- **catalog**（第 4.2 節）：
  - 模型列拿掉 `"textures": false`（E2）；動畫庫與片段檔照舊 `{"meshes": false, "textures": false}`。
  - 改名：`texture.nailer_v2.{skin,glove,skin_shadow}` → `texture.player.arms.*`（卡片判的，理由在宣告第 4.2 節）。
  - 新增：`model.player.arms`、`texture.player.v08_*` × 15、`model.animation.nailer_v2.viewmodel.{idle,shoot,reload,draw,hide}`。其他 id 只改 `path`。
- **JSON**：
  - `nailer_v2_viewmodel.json`：加 `arms_model_asset_id`，拿掉 `materials`、`sampler`。
  - `viewmodel.animset.json`：每個 role 指自己的片段檔（格式不變）。
  - `viewmodel.anim_events.json`：version 2，`clips` 是 `{model_asset_id, clip, events}` 的陣列（C1）。
  - `world/character.json`：拿掉 `material_overrides`。
- **程式**（只改 `games/object_fps_pvp/src/client/ClientWorld.cpp` 與它的標頭；Engine 不改）：
  - `LoadViewmodel` 經 catalog 讀（`asset::ReadContent`；同一個 id 只讀一次）：武器定義、槍與手臂的模型、四個 role 的片段檔、事件、聲音；第三人稱的槍從 `presentation.json` 的 `weapon.character_asset_id` 找，不再用 `../world/` 的相對路徑。
  - `BindViewmodelNodes`（公開，給測試用）：`BindByName` 之後檢查每一根蒙皮骨都對上、對上的節點的父節點也對到來源的父節點；不合就讀檔失敗，錯誤寫片段檔、模型與節點名。
  - `PoseViewmodelModel`（公開）：rest，再把對上的節點換成取樣值，`ComputeModelSpace`。`PoseViewmodel` 取樣片段檔一次，分別算槍與手臂；`ViewmodelPart` 記它屬於哪一邊。
  - 錨點改從 Idle 片段檔自己的節點算（值和一體檔相同：宣告第 2.2 節）。
  - E2：`MeshOf` 給每個網格「材質的貼圖（catalog 有的話）或底色」。有貼圖時顏色是白色：Blender 在貼圖接到 Base Color 時，FBX 仍寫那個插槽自己的值（槍是 0.8），畫的時候不用它；舊程式也是有貼圖就用白色。拿掉 `materialImages`、`heldImage`、`viewmodelImages`、`heldWeaponImage`。貼圖是模型的相依（`FbxLoader` 依路徑宣告），載入的進度照舊等 `dependenciesFinished`；進度條本身不另算這些圖（宣告第 4.3 節第 5 條說「算進去」，但圖的 Handle 要等模型讀完才知道，所以沒做）。
  - 第三人稱的槍：每個網格一個實體（舊程式只畫第 0 個網格）；槍讀不到時照舊顯示身體（`Failed` 時不等它）。
  - `RequestAssets`：viewmodel 的模型 id 從定義來，多要手臂的模型。
  - `CharacterRig.cpp` 只改一行註解（`textures = false` 的理由）。
- **文件**：
  - `docs/object_fps_pvp/assets.zh-Hant.md`：第 2 節的樹、第 3 節的「3D 模型」「片段」兩列，加第 3.1 節放置規則（研究第 14.4 節第 1～5 條、B1 的一句、E2 的貼圖引用）。第 6 節提到的守衛 `test_asset_catalog.py` 在 `gyo2` 上沒有，這張卡不整理那一段（研究第 14.3 節第 4 條把判斷交給這一批）。
  - `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md`：路徑照新位置；`Arms.fbx`、`Nailer_FPS.fbx` 的骨架、五個片段檔記「未確認／unrecorded」（使用者答「不確定」）。
  - `docs/architecture/target/v2/README.md` 加宣告的連結。

## 檢驗

（A/B、突變、審查的結果在下面幾節補上。）
