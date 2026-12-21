<!-- batch: v2-picking-p5-p6 -->
# picking P5、P6（2D sprite 與 3D collider 的 backend）合併前核准資料（PR #524，2026-12-16）

寫的人：picking P5／P6 任務卡（2026-12-16；主會話要求放進 repo）。PR https://github.com/yojinn-io/GYO-Engine/pull/524（base `gyo2`，ready）。批次代號 `v8-arch-gyo2-picking-p5-p6`。
- 宣告：[picking-p5-p6-declaration](picking-p5-p6-declaration.zh-Hant.md)，修訂 3（第 16 節＝核准、和宣告不同處、審查處置；第 4.7 節偏離表 F11、F12）。
- Module 頁：`picking.zh-Hant.md`（第 2.1、4、新第 5 節；PK-10 改、PK-11～PK-14 新）、`render.zh-Hant.md` 第 7.4 節（`SpriteBounds`）、`physics-3d.zh-Hant.md` 第 2 節（`RayHits`）、`README.md`、`config/modules.csv`（`world_picking` 加 `transform`；新 `sprite_picking`、`physics_picking`）。
- dev_log：[2026_12_16_gyo2_picking_p5_p6](../../../dev_logs/2026_12_16_gyo2_picking_p5_p6.zh-Hant.md)。
- commit：實作 `cb051f648`、審查處置與文件 `0bbc93a78`、L1 警告修正 `23cb52542`、dev_log 的 L1 結果 `1db4e610c`（只改文件）。

## 0. 一句話

`world_picking` 每幀算「指標 × 相機」的射線（`PointerRays`，照 Bevy `RayMap`；方向正規化＋到遠平面的長度，picking 不跑時是空的），兩個新 backend 用它：`sprite_picking`（`Camera2d` 的射線交 sprite 平面，矩形和 `render` 畫的同一個 `SpriteBounds`）、`physics_picking`（`Camera3d` 的射線經 `physics_3d` 新的 `RayHits` 報穿過的每個 collider）。backend 的掛法收成 `BackendMount`／`PickingOptionsOf`（`world_ui` 也改用），滑鼠指標收成 `picking` 的 `kMousePointer`。

## 1. 要核准的 DI 文字（`picking.zh-Hant.md` 第 6 節）

分類：比對動工前核准的宣告修訂 1（`d839de009` 第 9 節的 PK 草稿）與現在的文字。
- **照規則判**：和動工前核准的文字相同，合併前不必再問。
- **要使用者定**：實作時新加或改了意思的 DI 文字。（這一類的四條已核准，見下）

| DI | 和動工前核准的文字比 | 分類 |
|---|---|---|
| PK-10 依賴 | 核准時寫「PK-10 不變」；現在 `world_picking` 的依賴加 `transform`（相機的 `GlobalTransform`；設計審查 N8 補的直接依賴，程式本來就讀它，原本經 `camera` 間接連到） | **已核准**（2026-12-17） |
| PK-11 指標射線 | 兩處改：(a) 射線多帶「到遠平面的長度」、方向在 `Set` 正規化（F11）；(b)「picking 不跑時不重算」→「picking 不跑時是空的」（F12） | **已核准**（2026-12-17） |
| PK-12 sprite 的命中 | 「只用 `Camera2d`、正交投影的相機」→「`Camera2d`，不論投影」；「近、遠平面之間」→「近平面與射線的長度（遠平面）之間」（F11） | **已核准**（2026-12-17） |
| PK-13 collider 的命中 | 一字不差 | 照規則判 |
| PK-14 依賴 | `sprite_picking` 的依賴加 `image`（設計審查 N8，程式直接讀圖的大小） | **已核准**（2026-12-17） |

**合併前核准（已核准）**：使用者 2026-12-17 原話「照建議，都核准」（主會話轉，HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`），接受下面四條的文字。核准的是：PK-10、PK-11、PK-12、PK-14 的文字（現在的全文在 `picking.zh-Hant.md` 第 6 節）。改意思的來源只有三件：F11（射線帶長度）、F12（停用時射線是空的）、N8（補直接依賴）。F11、F12 本身的做法，主會話判不必問使用者（見第 2 節）；這裡定的是寫進 DI 的文字。

**PK-12 偏離 Bevy**：Bevy 的 sprite backend 只收正交投影的相機（`bevy_sprite/src/picking_backend.rs:156` 的 `Projection::Orthographic` 樣式，射線長度由 `far - near` 算回，`:191`）；GYO 不論投影都點，射線長度由 `PointerRays` 帶（F11）。理由：GYO 的 `Queue2d` 在 2D 相機畫 sprite 不看投影，只收正交會「畫得到卻點不到」。PK-11 的「不跑時是空的」也偏離 Bevy（`bevy_picking/src/lib.rs:384-406` 留著舊射線，F12）。兩條都寫進宣告第 4.7 節的偏離表（修訂 3）。

## 2. 和宣告不同的地方（★ 要看的）

| # | 改了什麼 | 為什麼 | 動到使用者核准的文字嗎 |
|---|---|---|---|
| **★ F11**（主會話判：照 render 的實際行為補齊，不必問使用者） | `PointerRays::Entry` 加 `length`（到遠平面）；`sprite_picking` 不看投影，透視的 `Camera2d` 也點得到 | 設計 S2＋純淨 高-1：`render` 在 2D 相機畫 sprite 不看投影，宣告的「只收正交」讓「畫得到卻點不到」；射線丟掉遠平面讓 backend 各自補。Bevy 只收正交是因為它從正交投影算回長度（`bevy_sprite/src/picking_backend.rs:156,191`）。膠水：一個欄位 | 否（Q3 的「射線＋共用 `PointerRays`」不變；宣告修訂 2 寫明） |
| **★ F12**（主會話判：推翻的是卡片自判的第 15 節 #7，不必問使用者） | picking 不跑時 `PointerRays` 是空的（推翻宣告第 15 節 #7「照 Bevy 留著」） | 設計 S3＋純淨 中-1：GYO 的 `physics_picking` 會回錯（縮放的 collider），停用時拿舊射線查詢可能讓 World 中斷，而那時命中本來就被丟掉。Bevy 留著沒事是因為它的 backend 不回錯（`bevy_picking/src/lib.rs:384-406`） | 否（第 15 節 #7 是卡片判的，不是使用者的決定） |
| 1 | `RayHits` 測試放 `WorldTests.cpp`，不是 `QueryTests.cpp` | 它是 World 查詢 | 否 |
| 2 | backend 測試共用 `PickingBackendSupport.hpp` | 兩個 backend 測試同形 | 否 |
| 3 | `world_picking` 的測試 World 帶 `transform`、`camera` | `UpdatePointerRays` 讀相機元件 | 否 |
| 4 | 突變 `ray-hits-skips-scale` 併進既有 `p3-scale-not-checked`；`p2-anchor-ignored` 搬 `find`、加 `p2-bounds-rect-ignored` | 同 `find` 照目錄規則合併 | 否 |

## 3. 審查裡沒修的（建議列〈後續小事〉，不在本 PR）

| # | 意見 | 要改時 |
|---|---|---|
| 1 | 純淨 中-2：sprite 畫不畫、畫在哪層的規則在 `sprite_picking` 另寫一份（圖的大小、畫的 z、`LayersOf` 已是第五份） | `render` 提供純函式給 `sprite_render`、`camera_render`、`mesh_render`、`effect_render`、`sprite_picking` 共用；動四個既有 Module |
| 2 | 純淨 低-4：`PickOrder` 的 layer 0（世界）／1（UI）沒有具名常數 | 動 `picking` 的 `Hits.hpp`（本批停止條件 2 的檔） |
| 3 | `render_mutations.json` 4 條在 origin/gyo2 就失效的 `find`：`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept` | 不是本批造成；下一次動 render 突變目錄的批 |
| — | 純淨 中-3（`physics_picking` 寫死全部 `Camera3d`／collider）、中-4（錯誤讓 World 中斷）：不改，宣告第 4.4、4.7 節已定（F5、F6、PK-13） | — |

## 4. 驗證

- 本機 macOS x86_64，`test` preset，只建相關目標（`-j4`）：修正後相關 ctest **35/35**（`ctest-related-2.txt`）。
- 突變（D184 範圍 A，本機）：**58/58 killed**（world_picking 41、sprite 9、physics_picking 3、physics_3d 2、render 2、ui 1）。
- 審查：設計審查 Opus／high（blocker 0、should 4、nit 9）；純淨 Code Review Fable／high（高 1、中 4、低 10、測試 5）。處置全在宣告第 16 節。
- L1：第一次（run 49793551178，`0bbc93a78`）三平台建置與測試全過，linux-x64 的 warning gate 擋下 `PhysicsPickingTests.cpp:179` 的 `-Wmissing-field-initializers`（Apple clang 不開這個警告）；改成全欄初始化（`23cb52542`）。第二次（run 49808965167，`23cb52542`）：三平台＋CI gate **都通過**。
- **Linux 完整重跑 VALID**（head `a4796e809`，changed-files，base `46168d84b`）：134 條殺 131。沒殺的 3 條都是 origin/gyo2 就有的：`ei-not-default`（build_failed，P3、P4 同樣，已在〈後續小事〉）、`p2-filter-ignored`、`p2-new-life-kept`（stale，即第 3 節第 3 列）。證據主 checkout `build/evidence/pr524-a4796e809/`，主機已清。
- 沒跑：本機完整建置＋`ctest -L cpu` 全部（只建相關目標；L1 三平台跑了全部）。
- 用時：動工 12-16 19:15 → 23:42（L1 第二次通過），約 4.5 h（宣告估 13.5 h、停止線 20 h）。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-picking-p5-p6/`。
