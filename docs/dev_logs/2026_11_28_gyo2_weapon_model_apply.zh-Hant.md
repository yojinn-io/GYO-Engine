<!-- batch: 2026_11_28_gyo2_weapon_model_apply -->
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
  - `LoadViewmodel` 經 catalog 讀（`asset::ReadContent`；同一個 id 只讀一次）：武器定義、片段驅動的模型（`ViewmodelDefinition::models`：槍的，以及定義寫了 `arms_model_asset_id` 時手臂的）、五個 role 的片段檔（`Hide` 現在沒人播，也讀進來對骨，檔壞了讀檔就失敗）、事件、聲音；第三人稱的槍從 `presentation.json` 的 `weapon.character_asset_id` 找，不再用 `../world/` 的相對路徑。
  - `BindViewmodelNodes`（公開，給測試用）：`BindByName` 之後檢查每一根蒙皮骨都對上、對上的節點的父節點也對到來源的父節點；不合就讀檔失敗，錯誤寫片段檔、模型與節點名。
  - `PoseViewmodelModel`（公開）：rest，再把對上的節點換成取樣值，`ComputeModelSpace`。`PoseViewmodel` 取樣片段檔一次，每個模型各算一次；`ViewmodelPart` 記它是第幾個模型。循環與否是片段的屬性（`ViewmodelClip::wrap`，Idle 循環）。
  - 錨點從 Idle 片段檔自己的節點算（值和一體檔相同：宣告第 2.2 節），並檢查槍的模型有這個節點、而且對上了骨。
  - `AddViewmodel` 和 `AddCharacters` 一樣檢查 store 的那份模型有定義那份的節點數；兩邊「等它讀完，失敗就略過」共用 `Pending`。
  - E2：`MeshOf` 給每個網格「材質的貼圖（catalog 有的話）或底色」。有貼圖時顏色是白色：Blender 在貼圖接到 Base Color 時，FBX 仍寫那個插槽自己的值（槍是 0.8），畫的時候不用它；舊程式也是有貼圖就用白色。拿掉 `materialImages`、`heldImage`、`viewmodelImages`、`heldWeaponImage`。貼圖是模型的相依（`FbxLoader` 依路徑宣告），載入的進度照舊等 `dependenciesFinished`；進度條本身不另算這些圖（宣告第 4.3 節第 5 條說「算進去」，但圖的 Handle 要等模型讀完才知道，所以沒做）。
  - 第三人稱的槍：每個網格一個實體（舊程式只畫第 0 個網格）。身體與手上的槍各自在自己的模型讀完時生成、每個玩家各一次；槍讀不到時只有身體。
  - `RequestAssets`：viewmodel 的模型 id 從定義來，多要手臂的模型。
  - `CharacterRig.cpp` 只改一行註解（`textures = false` 的理由）。
- **文件**：
  - `docs/object_fps_pvp/assets.zh-Hant.md`：第 2 節的樹、第 3 節的「3D 模型」「片段」兩列，加第 3.1 節放置規則（研究第 14.4 節第 1～5 條、B1 的一句、E2 的貼圖引用）。第 6 節提到的守衛 `test_asset_catalog.py` 在 `gyo2` 上沒有，這張卡不整理那一段（研究第 14.3 節第 4 條把判斷交給這一批）。
  - `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md`：路徑照新位置；`Arms.fbx`、`Nailer_FPS.fbx` 的骨架、五個片段檔記「未確認／unrecorded」（使用者答「不確定」）。
  - `docs/architecture/target/v2/README.md` 加宣告的連結。

## 檢驗

- 既有測試不改期望值。改的是 API 換了（待機姿勢的測試從一體檔改成槍＋手臂，斷言不變）。
- 新測試：讀出槍、手臂與五個片段檔；每個片段多個時刻，槍與手臂共有的節點逐位元相同、每個對上的節點等於片段檔自己算出的位置（設計審查 S4）、片段播放時有節點在動；造出來的節點清單：少一根蒙皮骨、父節點不同、根掛到別的節點下都讀檔失敗；出貨模型的每個貼圖引用都是 catalog 的 image 列而且檔案存在；Frame World 裡槍與手臂各自的部件、姿勢與貼圖；對手的身體與手上的槍用材質的貼圖、顏色白色（設計審查 S3）。
- 本機（macOS x86_64，preset `test`）：`object_fps_pvp.*` 加 model／asset 相關，24 項全過。
- 身體用到的材質是 14 個，不是 15 個：`V08 skin_shadow` 沒有網格在用（交付的檔就是這樣）。它的 PNG 仍被模型檔引用，是模型的相依。

## A/B 與 `CharacterDigest`

- `ab.py`（從 #379 複製，主 checkout `build/evidence/gyo2-weapon-model-apply/`），base＝`origin/gyo2` 的 `6ad34284`（這條線最後合進來的 `gyo2`，含 #370），head＝這張卡的建置：**權威 digest 1257 行逐位元組相同；report 沒有差異**。
- 設計審查 S1 指出：每一幀的 digest 與 `report` 行都不含 `characterDigest`（`MatchInfo` 的 `HashValue` 是空的），宣告第 6 節原本的描述不對（已更正）。另寫 probe（`digest_probe/`：借用 core script 的編譯與連結命令，在兩棵建置樹各編一次）印 `LoadGameContent` 的 `characterDigest`：base 與 head 都是 `2fac5911fb58b17b`，重算的值也相同。

## 設計審查與純粹的 Code Review

- 設計審查（Opus／high，唯讀）：沒有 blocker，4 個 should、9 個 nit。
  - 採用：S1（`CharacterDigest` 另外直接比，見上一節；宣告第 6 節更正）、S2（`Hide` 讀進來並對骨）、S3（第三人稱的貼圖測試＋「等手上的槍」的突變）、S4（和片段檔自己的姿勢比）、N3（素材標準第 3.1 節第 6 條補「有貼圖時不用 FBX 的底色」，測試也確認顏色是白色）、N4（`AddViewmodel` 的節點數檢查）、N5（錨點要在槍的模型裡對上骨）。
  - 不採：N6（catalog 種類的檢查：store 本來就會拒絕，這裡不加守衛）。
  - 記下：N7（貼圖對不到 catalog 時畫成白色，Client 沒有輸出 `AssetReadiness::failures`；出貨內容由測試守住）、N8（對骨只檢查蒙皮骨：Patchwood AK 是剛體階層、沒有 skin，進遊戲時要另外想）、N9（讀 catalog 有兩套：`CharacterRig` 的 `ReadCatalog` 與這裡的 `ContentFiles`；anim_events 有多個項目符合時取最後一個）。N1、N2 判定合理。
- 純粹的 Code Review（Fable／high，只給範圍）：13 項。
  - 採用：第 2 項（槍與手臂改成「片段驅動的模型」清單，`if (arms)` 的分支拿掉，沒有手臂檔＝清單少一個；`ViewmodelPart::mesh` 沒人讀，拿掉）、第 7 項（循環與否放進 `ViewmodelClip::wrap`）、第 8 項（`ContentFiles::Text` 改名 `TextOf`）、第 11 項（`Pending`）、第 1 項的一部分（`AddViewmodel` 的節點數檢查）、第 6 項的一部分（事件檔版本的具名常數）、第 13 項（`reloadSound` 用區域變數、`emplace` 先取 key）。
  - 不採，記成後續：
    - 第 1 項的其他部分：`ContentFiles` 提到共用的位置、`CharacterRig` 改用它，會動 `CharacterRig`，不在這張卡。
    - 第 3 項：第三人稱的槍歸誰，是 W1 `weapon.json` 的事。
    - 第 4 項：嚴格的對骨、套用對骨移進 Engine 的 model 層，改 Engine。
    - 第 5 項：「有貼圖時底色怎麼辦」在 loader 正規化，改 Engine。
    - 第 6 項的事件通用化：事件現在只有 `magazine_in` 一個。
    - 第 10 項：每幀的配置，沒有量到問題。
  - 不採：第 12 項的逐位元比較是宣告要的（「逐位元相同」）；內容掃描的測試留在 client 測試（它檢查的是 Client 畫的那條路）。

## 突變

D184：新的、find 在改動範圍的、殺它的測試被改到的。

- 第 1 輪（`806dfcee`）：新增 7 個＋改寫 find 的 `pvp-character-not-shown`，**8/8 killed**。
- 審查處置後：
  - `pvp-viewmodel-arms-share-pose`、`pvp-viewmodel-arms-not-drawn`、`pvp-character-not-shown` 的 find 跟著程式改；新增 `pvp-viewmodel-idle-clamped`。
  - 新增過 `pvp-held-not-waited`（身體等手上的槍）：**survived**。測試裡對手出現時槍早就讀完，「等」觀察不到。判斷這個等待本身不該存在（身體與槍綁在一起，槍晚到就永遠不畫），改成兩者各自生成，突變換成 `pvp-held-not-drawn`。
  - `pvp-held-not-drawn` 第一次也 survived：`cases` 寫成測試全名的前段，裡面有逗號，doctest 的 `-tc` 在逗號切開，結果一個測試都沒跑。改成 `client: it connects*` 後 killed。
  - 最後一輪：**10/10 killed**（log：主 checkout `build/evidence/gyo2-weapon-model-apply/mutations-run3.log` 與之後單跑的一個）。
- 最後的程式上 A/B 再跑一次（`ab-final/`）：權威 digest 1257 行逐位元組相同、report 沒有差異。

## 第二次交付：Armature 縮放改成 1（2026-11-29）

- 經 side chat 轉來：使用者在 Blender 修正 Armature 縮放，新的壓縮檔 `gyo_object_pvp-20261128T160240Z-1-001.zip`（SHA-256 `010ce5f8…`），要求重跑手臂的包圍盒確認。詳細在主 checkout `build/evidence/gyo2-weapon-model-apply/rescale_probe/README.md`。
- 和 repo 不同的只有 `Arms.fbx` 與 Nailer 的 6 個 FPS 檔；AK 是五個帶手臂的片段。
- 結果：
  - 手臂：Nailer 五個片段下和原來相同（0.37 × 0.23 × 0.48 m）；AK 片段下約 0.92 × 0.27 × 0.50 m（原本約 34 m），手臂的 100 倍問題解決。
  - Nailer 新舊（9 個時刻，同一個頂點）：槍最大 7.8 µm、手臂最大 15 µm、錨點 0.24 µm。**不是逐位元相同**（骨頭矩陣的縮放從 0.01 變 1）。
  - AK 的槍（新問題）：五個帶手臂的片段裡根節點 `Patchwood AK` 縮放是 1，模型檔與 `Charge` 是 100，槍縮到幾乎看不見。
- 使用者的決定（這張卡問的）：7 個檔「換進 #381」；AK 的槍「我在 Blender 再修」。AK 這次的檔放 art-source 的 `version02/`（含 `authoring/`），不進 repo。
- 換檔後：`object_fps_pvp.*` 加 model／asset 相關 24 項全過；突變與 A/B 見下。
- 宣告第 2.2 節「逐位元相同」說的是第一次交付；第二次交付的 Nailer 畫面只到浮點誤差等級。權威（每一幀的 digest、`characterDigest`）不經過 viewmodel，`Player_V20.fbx` 也沒有變。
- 換檔後的突變（相關 10 個）：**10/10 killed**（`mutations-run4.log`）。A/B（`ab-rescale/`）：權威 digest 1257 行逐位元組相同、report 沒有差異。

## 第三次交付：統一成「單位公尺、根物件縮放 1」（2026-11-29）

- 讀了所有 FBX 的原始值（主 checkout `rescale_probe/fbx_raw_scales.py`、`raw_scales.txt`）：匯出設定分成兩組，`UnitScaleFactor` 100（公尺，根物件 1）14 個，`UnitScaleFactor` 1（公分，根物件 ×100）4 個（`Nailer_TPS`、AK 的 FPS／TPS 模型、`Charge`）。AK 的槍出錯，是同一個物件的模型與片段落在不同組。**更正**：我第一次回報時把兩組的「公分／公尺」寫反了（`UnitScaleFactor` 是「1 單位等於幾公分」）。
- 使用者確認「改成 `UnitScaleFactor` 100、縮放 1」後重新匯出那 4 個（`drive-download-20261128T163954Z-1-001.zip`，SHA-256 `e3be4524…`）。
- 結果：
  - 4 個檔都是單位 100、根物件縮放 1。repo 的 12 個 FBX 全部是單位 100、Armature／根物件縮放 1。
  - `Nailer_TPS.fbx`：和原來的檔逐頂點最大差 0.06 µm，貼圖路徑不變；換進 repo。
  - AK：槍在 `Charge` 與五個片段下約 1.01 × 0.33 × 0.11 m（和 version01 相同）；模型的靜止姿勢只有一個零件的頂點順序不同（點集相差 1.5e-8 m）。放 art-source `version03/`，不進 repo（A2）。
- 換檔後：24 項測試全過；A/B（`ab-tps/`）權威 digest 1257 行相同、report 沒有差異；相關突變（第三人稱的槍、貼圖）2/2 killed。

## 統一的 FBX 標準與讀檔檢查（2026-11-29）

- 使用者的決定：「b，第7條和讀檔檢查都加」（第 7 條＝`docs/object_fps_pvp/assets.zh-Hant.md` 第 3.1 節「FBX 的匯出標準」：`UnitScaleFactor` 100、Armature 與根物件縮放 1；讀檔檢查＝同名節點的 rest 縮放相同）。比過的另一個做法是「所有節點縮放都是 1」：要重出 `Player_V20`，`characterDigest` 會變，不採。
- `BindViewmodelNodes` 加第三條檢查：對上骨的節點，rest 縮放和片段檔的相同（相對誤差 `kRestScaleTolerance` 1e-4 以內，匯出的捨入如 0.999999 不算）。這兩次 AK 的錯誤（`Arms.fbx` 的 Armature 0.01 對片段的 1；槍的根節點 100 對 1）都屬於這一種。
- 測試：造出來的節點清單，根節點縮放 100 對 1 讀檔失敗、錯誤有節點名；0.9999995 的捨入照樣讀得進來。突變 `pvp-viewmodel-bind-scale`、`pvp-viewmodel-bind-scale-exact` 加上同一個函式裡的三個，5/5 killed（`mutations-run5.log`）。24 項測試全過；A/B（`ab-scalecheck/`）權威 digest 相同、report 沒有差異。
- 接下來（使用者選 (b)：留在這張卡，#381 合併後開新的 PR）：換槍另寫宣告（`v8-arch-gyo2-weapon-switch`，暫定）：遊戲中按鍵換槍（同步給別人：輸入與網路協議、權威資料都會變）、AK 進 repo（照交付放兩份）、換彈聲 1.727 秒（Nailer 的比例）、擺放由卡片算初值、使用者看畫面調。
- 畫面確認（使用者，2026-11-29，macOS，`584b19f0` 的 Client）：「視窗有出現，手臂和槍看起來正常」。第三人稱（對手的身體與手上的槍）這次沒有看。

## 合流 gyo2（`ca9434bf`：#383 開機 logo、#375 門與交互骨架；2026-11-29）

- 主會話轉達使用者「按順序合併」：fetch＋merge（不 rebase），合併 commit `9d2c2760`。
- 衝突 3 個檔，都是 #375 把 Scene 改名成 Screen，和這條線改的同幾行重疊：
  - `ClientWorld.cpp` 的 `RequestAssets`、`PoseViewmodel`、`AddViewmodel`：取這條線的寫法（模型清單、每個模型一個 handle），`ClientScene scene` 換成 `ClientScreen screen`；gyo2 在這幾段只有改名（逐段對過）。
  - `ClientWorld.hpp` 的 `LoadPresentation` 說明：兩邊的內容都留（`ui/doors.json` 與經 catalog 的一人稱武器）。
  - `mutations.json`：兩邊在末尾加的突變都留（376 項，id 不重複，每個 find 在檔內剛好 1 處）。
- 驗證（macOS 本機）：
  - 相關 CTest 29/29 通過（`object_fps_pvp|asset.|model.`）。
  - A/B 以 `ca9434bf` 為 base（`build/evidence/gyo2-weapon-model-apply/ab-merge-ca9434bf/`）：權威 digest 6305 行相同，report 沒有差異。行數比之前的 1257 多，是因為 #375 加了模式與場景。
  - 突變 16/16 killed（`mutations-merge-ca9434bf.log`）：這條線的 12 項，加上 gyo2 落在 `ClientWorld.cpp` 的 4 項（`pvp-screen-end-stays`、`pvp-interact-key-not-read`、`pvp-interact-press-repeats`、`pvp-placed-cues-unplayed`）。
