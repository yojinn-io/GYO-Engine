<!-- batch: 2026_12_16_gyo2_picking_p5_p6 -->
# 2026-12-16 picking P5、P6：2D sprite 與 3D collider 的 backend（`v8-arch-gyo2-picking-p5-p6`）

Owner：「任務卡」picking P5／P6（GYO2 主會話開的卡）。分支 `claude/gyo2-picking-p5-p6-2f3376`（開向 `gyo2`，draft PR #524）。作者 Opus 5.5／high。宣告：[picking-p5-p6-declaration](../architecture/target/v2/picking-p5-p6-declaration.zh-Hant.md)（修訂 2）。

## 前提

- 上層：picking 研究 #479 修訂 9 的 P5、P6 列；P1（#485）、P2（#496）、P3（#507，UI backend）、P4（#509）。
- 上段（Engine 公開介面：`world_picking` 的指標射線與 backend 的掛載、兩個新 Module），先寫宣告、核准前不寫程式。

## 使用者的決定

- **動工前核准**（主會話轉，HANDOFF `v8-arch-gyo2-1216-approve-wave1`）：原話「照建議，都核准」。Q1＝A（P5、P6 都做，13.5 h、停止線 20 h）；Q3＝A（射線＋共用 `PointerRays`，偏離研究 F0，照 Bevy）；Q2 照告知不改。模型／檔位：實作、設計審查 Opus／high；純淨 Code Review Fable／high（Engine 機制級）。本機負載：`ninja -j4`、`ctest -j4`、突變一次一條。

## 實作

動工 19:15（merge `origin/gyo2` 後），第一個實作 commit `cb051f648`。照宣告第 9 節的三步：

1. **共用**：`picking` 的 `kMousePointer`（`world_picking` 與 `client_main.cpp:164` 改用）；`world_picking` 的 `PickingOptionsOf`、`BackendMount`（`world_ui` 的 `PickUiNodes` 改用）；`PointerRays`＋`UpdatePointerRays`（Bevy `RayMap`）。
2. **P5**：`render` 的 `SpriteBounds`（`SpriteGeometry` 的矩形抽出來，畫與點共用）；新 Module `sprite_picking`（`PickSprites`）。
3. **P6**：`physics_3d` 的 `RayHits`（avian `ray_hits`）；新 Module `physics_picking`（`PickColliders`）。

測試：`world_picking` 的射線與 helper（R1～R8、H1、H2，加 scale factor、左上緣）、`sprite_picking` 11 案、`physics_picking` 9 案、`SpriteBounds`、`RayHits`；backend 測試的共用部分在 `tests/common/world_picking/PickingBackendSupport.hpp`。和宣告不同的四點寫在宣告第 16 節。

### 寫測試時踩到的（測試的錯，不是實作的錯）

- configure 開始之後才改 `modules.csv`，第一次 configure 沒有新 Module：重新 configure。
- `World::Insert` 不套 InitialValue：測試直接插的相機沒有 `CameraTarget`，`camera` 的 `UpdateCameras` 不算它，`ComputedCamera` 一直無效、沒有射線。測試的 `AddCamera` 補插 `CameraTarget`。
- 測試寫的 `Move` 的 delta 是 0：picking 用 delta 判斷移動與拖曳門檻，拖放的案沒有 `DragStarted`。測試的 `Send` 改成從上一個位置算 delta（同 `world_picking` 的對應）。

## 審查與修正

範圍 `d839de009..cb051f648`。子 agent 不能寫檔，結論存入主 checkout `build/evidence/v8-arch-gyo2-picking-p5-p6/`（`design-review.zh-Hant.md`、`pure-code-review.md`）。兩份都只讀 commit 的內容（`git show`），因為工作樹當時正被突變改動。

- 設計審查：general-purpose，Opus／high。blocker 0、should 4、nit 9。
- 純淨 Code Review：`pure-code-reviewer`，Fable／high（Engine 機制級，開卡指定；Fable 5.2 執行）。高 1、中 4、低 10、測試 5。

處置全表在宣告第 16 節。主要的兩個改動：

- **F11 射線帶長度**（設計 S2、純淨 高-1）：`PointerRays::Entry` 加 `length`（`ViewportToWorld` 近→遠的長度），`Set` 內正規化；`sprite_picking` 不再看投影，透視的 `Camera2d`（`render` 照樣畫 sprite）也點得到。Bevy 只存正規化的射線，sprite backend 從正交投影算回長度（`bevy_sprite/src/picking_backend.rs:156,191`），所以只收正交。
- **F12 停用時沒有射線**（設計 S3、純淨 中-1）：Bevy 留著最後一次的（`bevy_picking/src/lib.rs:384-406`，`repopulate` 有 run condition、backend 沒有），但 GYO 的 `physics_picking` 會回錯，停用時拿舊射線查詢可能讓 World 中斷，而那時的命中本來就被丟掉。推翻宣告第 15 節 #7。
- 其餘：測試組法改成不觸發 DE5（設計 S1）、補 scale factor 與左上緣的案（S4、N1）、拿掉走不到的 `kMainTarget` 退回、補直接依賴（`world_picking`→`transform`、`sprite_picking`→`image`）、拿掉 `World.hpp`、`PointerRays::Of`、多餘的早退；文件補四處邊角。

## 驗證

- 本機 macOS x86_64，`test` preset，只建相關目標（`-j4`）。
- 第一次（`cb051f648`）：相關 ctest 35/35（`ctest-related-1.txt`；`ui.contract` 先是 Not Run，補建後通過）。
- 突變（D184 範圍 A：新增的、`find` 在改動處的、殺它的測試被改的；`world_picking` 的測試骨架改了，整個目錄重跑）：
  - 第一輪（`cb051f648`）：sprite 9/9、physics 3/3、physics_3d 2/2（`p3-ray-hits-first-only`、併進 RayHits 案的 `p3-scale-not-checked`）、render 2/2（`p2-anchor-ignored` 搬 `find`、`p2-bounds-rect-ignored`）、ui 1/1（`ui-pick-same-order-entity`，`find` 在改動處）。world_picking 這輪中途停下（審查的修正要改它）。
  - 第二輪（審查修正後）：sprite 9/9（拿掉 `spk-perspective-camera`、加 `spk-length-ignored`）、world_picking 41/41（新 13 條＋既有 28 條）。
  - 合計 58 條全殺（`mutations-*-1.log`、`mutations-*-2.log`）。
- 修正後相關 ctest **35/35**（`ctest-related-2.txt`：`world_picking`、`sprite_picking`、`physics_picking`、`picking`、`physics_3d.*`、`ui.*`、`render.*`、`orchestration.units`／`guard`／`guard_selftest`、`object_fps_pvp.client.1～4`）。`modules.csv` 改了之後重新 configure 過，`gyo_expect_links`（PK-10、PK-14）在 configure 時通過。
- L1 第一次（run 49793551178，`0bbc93a78`）：三個平台的建置與測試都通過，但 linux-x64 的 warning gate 擋下一個新警告：`PhysicsPickingTests.cpp:179` 的 `-Wmissing-field-initializers`（`HitData` 只給了 `camera`）。本機的 Apple clang 不開這個警告（P4 也踩過同一種）。改成全欄初始化（`23cb52542`），同既有測試的寫法。
- L1 第二次（run 49808965167，`23cb52542`）：linux-x64、windows-x64、macos-arm64、CI gate **都通過**。
- **Linux 完整重跑**（D184，主會話排隊；`container_run.py`，主機 16 CPU：seed 4 CPU／8 GiB、4 個 job，2 段各 2 CPU／4 GiB、`--network none`；head `a4796e809`，scope changed-files，base `46168d84b`）：134 條、15 個目錄，**VALID**，殺 131。seed 約 45 分（建置 41 分）。沒殺的 3 條都是 origin/gyo2 就有的，不是本批造成：
  - `ei-not-default`：build_failed，P3、P4 的完整重跑同樣，已在〈後續小事〉。
  - `p2-filter-ignored`、`p2-new-life-kept`：stale（`find` 在 origin/gyo2 已找不到），即本頁「後續」第 3 條的其中兩條（另兩條 `gp-world-no-forget`、`p3-mesh-old-life-kept` 沒被選到）。
  - 證據：主 checkout `build/evidence/pr524-a4796e809/`（`summary.txt`）。跑完已 `clean`（容器、volume；映像留著）。
- 沒跑：本機完整建置與 `ctest -L cpu` 全部（只建相關目標；L1 三平台跑了全部）。

## 後續（轉主會話的〈後續小事〉）

- `render` 提供純函式（圖的大小、畫的 z、`RenderLayers` 的遮罩），`sprite_render`、`camera_render`、`mesh_render`、`effect_render`、`sprite_picking` 共用（純淨 中-2；`LayersOf` 已是第五份）。
- `PickOrder` 的 layer 0（世界）、1（UI）沒有具名常數（純淨 低-4；要動 `picking` 的 `Hits.hpp`）。
- `render_mutations.json` 有 4 條在 origin/gyo2 就已失效的 `find`（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`），不是本批造成。
