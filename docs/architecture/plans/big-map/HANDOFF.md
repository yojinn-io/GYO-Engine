<!-- batch: old-architecture-plans-big-map -->
# 大地圖計畫：交接

## 代號對照

| 代號 | 白話 |
|---|---|
| `v8-arch-big-map-survey` | 本批：以來源與量測檢驗方案 v0.1 |
| `v8-arch-big-map-survey-measure` | 本批的三項量測（只量，不改程式）：(a) 只畫不重建、(b) Match 一 tick 線性掃碰撞盒、(c) 解析時間拆解 |
| `v8-arch-big-map-survey-adversary` | 本批的對抗檢查 |

## 現況

- 2026-11-06 開工。卡片由架構師會話開出。工作樹 `hopeful-wescoff-d692d8`，分支 `claude/v8-arch-big-map-survey`，基底 master `2cd57244`（PR #157 合併後）。
  主會話：開工時是 Fable 5.1，之後切成 Opus 5.5（計畫指定的調查者模型）；調查、量測、文件都在 Opus 5.5 下做。
- 讀過：proposal（架構師的 plan 檔，已逐字複製為 [proposal-v0.1](proposal-v0.1.zh-Hant.md)）、AGENTS.md、兩份 agents 規則、
  `docs/architecture/voxel-mesh.md`（DI 1～5、RC 1～4）、`engine/voxel_mesh/src/VoxelMesh.cpp` 的解析段、
  產品的 `Movement.cpp`、`ShotQuery.cpp`、`Arena.cpp`、`CharacterCollision.cpp`、
  voxel 線 HANDOFF（PR #158 分支 `claude/v8-tool-voxel-map-window` 上，用唯讀方式讀）與 explore-p1 的證據。
- 估時 8～12 h；超過 18 h、或單一問題累計 >2 h，停下回報。

## 量測的事前宣告（`v8-arch-big-map-survey-measure`，量之前寫）

**性質：探索與描述用，不是受け入れ判定。** 不設門檻、不判過與不過；數字只作為六個未決事項的證據。
所以不需要 AGENTS §14.1 的事前承認；但量測方法在看結果前寫在這裡，看結果後不改方法（要改就另記一次，兩次都留）。

- **機器**：本機 MacBook Pro（Intel Core i9-9980HK 2.4 GHz、16 執行緒、64 GB、macOS 26.7.1）。GPU 驅動由 SDL GPU 自選（Metal）。
- **程式來源**：PR #158 分支（`claude/v8-tool-voxel-map-window`，`690604f7`）工作樹 `v8-tool-voxel-map-plan` 的既有建置樹
  （`build/target/_build/test`，RelWithDebInfo、`-O2 -g`、`-ffp-contract=off`）裡已建好的靜態庫。不重建該樹、不改它的原始碼；
  量測程式在主 checkout 的 `build/evidence/big-map/survey/` 另行編譯連結。
- **合成圖**：和 explore-p1 相同（`prof.cpp`／`PreviewMeasure.cpp` 的 `SyntheticGrid`：64×16×64、填 30%、`minstd_rand(20261106)`、四種方塊、24 個方向）。
- (a) **只畫不重建**：合成圖只 build 一次、上傳一次；之後每幀只做 `Render`（1280×720）＋讀回＋上傳成 SDL 貼圖＋Present。
  600 幀，記每幀時間；另記一次性的 build、上傳時間。件數：要求幀數／成功幀數／失敗幀數。
- (b) **Match 一 tick 線性掃**：由合成圖的 Engine 展開取得碰撞盒（20,691 個），放進產品的 `Arena.walls`（不經 `Validate`，因為 1024 上限擋住）。
  量 `StepMovement`（一位玩家一個 tick）與 `QueryShot`（一槍，4 位玩家）的單次時間；各情境 2,000 次，記中位數與 p95。
  情境：玩家站在地面（`y = 0`，supported 提前返回）、玩家在空中（supported 掃全部）、水平一槍。
  另把盒子平移複製成 ×5、×25，確認時間與盒子數成線性（外推 10⁵～10⁶ 用）。件數：每情境要求次數／完成次數。
- (c) **解析時間拆解**：同一份 5.3 MB 文字，各 10 次：nlohmann 的 SAX 掃描（不建 DOM）、`json::parse`（建 DOM、無回呼）、
  `json::parse`＋與 Engine 相同的重複鍵回呼、Engine `ParseVoxelMesh` 全部、`ExpandVoxelMesh`。規則檢查≈全部−（DOM＋回呼）。
  件數：每項要求次數／完成次數；`ParseVoxelMesh` 每次都要成功。
- 2026-11-06 (c) 第一輪：`dom_parse` 149 ms，但 `dom_parse_dupkey_cb` 1,241 ms，`ParseVoxelMesh` 1,324 ms。差額幾乎全在回呼那一步。
  **追加量測（看到第一輪之後加的，第一輪保留）**：為了分開「nlohmann 的回呼機制本身」與「重複鍵檢查」，加兩項：
  `dom_parse_noop_cb`（回呼什麼都不做，只回 true）、`sax_dupkey`（SAX 掃描＋每個物件一個鍵集合，不建 DOM）。其他方法不變，各 10 次。
- 2026-11-06 量測完成（件數の突き合わせ：一致。每項要求次數＝完成次數，失敗 0）。結果與解讀寫在 [survey](survey.zh-Hant.md) 的「量測」節；證據在主 checkout `build/evidence/big-map/survey/`。
  - (a) 只畫不重建（600 幀，1280×720，497k 頂點）：每幀 p50 3.7 ms、p95 4.6 ms、p99 6.6 ms、max 13.8 ms；一次性 build＋Engine 讀回 2.77 s、上傳 26 ms。
    機器有兩顆 GPU（Intel UHD 630、AMD Radeon Pro 5500M），SDL GPU 自選，沒有記錄用的是哪一顆。
  - (b) 線性掃（每情境 2,000 次）：20,691 盒時一位玩家一步 地面 1.20 ms／空中 2.28 ms，一槍 0.29 ms；×5、×25 時每盒成本固定（約 60／112／15 ns），確認線性。
  - (c) 解析（各 10 次，中位數）：SAX 掃描 75 ms、建 DOM 149 ms、建 DOM＋重複鍵回呼 1,278 ms、空回呼 1,268 ms、SAX＋重複鍵 77 ms、`ParseVoxelMesh` 1,403 ms、展開 5 ms。
    慢的是 nlohmann 回呼式解析的機制，不是 JSON 也不是重複鍵檢查。
- 2026-11-06 使用者同意對抗檢查者用 Fable／xhigh（比主會話 Opus 5.5 強，照計畫先問）。
- 九項參照：開三個子 Agent（general-purpose、Opus 5.5 繼承、high 繼承）讀主要來源，只回事實與來源；判定由調查者（主會話）做。
  分工：R1 Minecraft／Luanti／Veloren；R2 Godot GridMap／UE5 World Partition／Jolt・Bullet broadphase；R3 塔科夫／標記層／greedy 與 LOD。
- 2026-11-06 三份子 Agent 報告收齊（存於 `build/evidence/big-map/survey/sources/`）。survey 本文寫完：九項參照表、proposal §3 的修正、六個未決事項、量測、RC 候選、範圍限界。
  重要修正：Jolt 明寫 broadphase 查詢非決定性（v0.1 的等價契約是 GYO 自己要立的）；塔科夫「伺服器全圖模擬 AI」未確認，社群資料顯示 bot 依距離睡眠；Veloren 玩家物理預設 Client 權威。
  下一步：對抗檢查（Fable／xhigh）。
- 2026-11-06 對抗檢查（Fable 5.1／xhigh）完成，證據在 `build/evidence/big-map/survey/adversary/`。主要指正：
  - (c) 的 1.1 s 是 nlohmann 回呼解析器對「同一陣列內物件數」的二次方（`json_sax.hpp:592` 起的 `end_object`、`:628` 的迴圈），不是每值成本；「4 MB/s」不是速率、22 s 外推無效。
    調查者讀了原始碼並重跑檢查者的 `nl_scaling`，可重現（2 萬物件 1,096 ms）。
  - (b) 「站地面」是最便宜的路徑；站在地形上一步 2.23 ms，4 人約 53 %。
  - 推論被寫成事實（UE 伺服器預設整張載入、塔科夫依距離睡眠）；隱藏的 Delta（工具 DI 3／4 守衛、`GYO::MapMarkers` 新 Subsystem、平行解析不能進 VoxelMesh）。
  - 全部採納，survey 已修正（第 7 節列出判定與處置）。
- 2026-11-06 04:40 JST **停下，交使用者決定六個未決事項**（survey 第 4 節）。用時約 1.2 h（子 Agent 平行），估時 8～12 h 之內。

## 決定（使用者，2026-11-06）

使用者原話：「照建議定案」。survey 第 4 節的六項全部採用建議。

| 代號 | 決定 |
|---|---|
| `v8-arch-big-map-sim-model` | Match 整張載入碰撞盒，沒有「已載入集合」；AI 先全部模擬。產品批量到 tick（玩家＋AI）超過預算時，才加「遠處睡眠」，睡眠狀態是權威元件（進 digest、依 EntityId 升冪）。 |
| `v8-arch-big-map-chunk-size` | 區塊 16³（cell 0.5 m 時 8 m）；region 8×8 區塊柱 × 全高（64 m）；`region_size` 寫進索引。 |
| `v8-arch-big-map-encoding` | 契約只有 JSON 文字一種編碼。engine-map 批把 Engine 內部解析換成不經回呼的嚴格解析（最小改法：SAX 查重複鍵＋不帶回呼的 `json::parse`，規則不動），並事前宣告載入時間的判定；二進位快取記為 Replacement Criterion；換第三方解析器另案（Engine 新依賴，要使用者決定）；region 平行解析由呼叫端做，不進 `GYO::VoxelMesh`。 |
| `v8-arch-big-map-markers-owner` | 標記層 owner＝Engine 新模組 `GYO::MapMarkers`（只依賴 Base、Math）：點、盒、路徑，1/16 格整數座標，`id`／`kind`／`tags` 名字不透明；產品提供 `marker_kinds.json` 並拒絕不認得的 kind；Engine 文件與範例不出現玩法名詞。新 Subsystem 的 Architecture Delta 由 engine-map 批寫 7 項。 |
| `v8-arch-big-map-greedy` | greedy 進工具的烘焙，掃描順序固定；碰撞盒改為區塊內合併。tool-chunked 批事前宣告量測（`pvp_corners` 與像建築的合成圖：四邊形數、盒子數、每區塊重烘時間、T-junction 目視）；工具 DI 3／DI 4 守衛的變更照 §14.4 取得使用者核准。 |
| `v8-arch-big-map-lod` | v0.1 不做 LOD；Client 以 region 做視錐與距離剔除。product-arena-v3 批量 Client 畫面時間（km² 大小、像建築的合成圖、最壞角度），超過宣告值時才由工具烘 region 代理（RC）。 |
| `v8-arch-big-map-product-order` | 2026-11-07。產品側的順序：`pa-broadphase`（撤 1024＋`StaticAabbGrid`，同一批；只撤上限留線性掃是 AGENTS §4 的 workaround）→ 產品線的 `pm-detect`、`pm-vertical`（角色移動的缺陷，**不在 big-map 下**，見 `docs/object_fps_pvp/plans/v8/movement-fix.md`）→ `scene v1`（原 arena v3）→ `pa-measure`（**km² 不縮**：使用者 2026-11-07 說明 biome 的 3～4 倍只是基礎格子，場景未算，仍按 big-map 尺度設計）。 |
| `v8-arch-big-map-scale` | 2026-11-07。角色以公尺為權威（1.8 m；速度、跳高、眼高都是公尺）；地圖的比例用匯入時的 `cell_size` 對齊，**參照＝門高 2 m＝4 格**，cell 維持 0.5 m；**角色半徑 0.25 → 0.3 m**（0.25＝半格是「一格縫剛好塞進」的退化點，見試玩回饋）。半徑改在 `pm-vertical`。 |
| `v8-arch-big-map-gravity` | 2026-11-07。「自然重力」的內容：去掉 y＝0 的隱藏地板（地板只來自地圖；掉出範圍的規則由產品定）、下落不被擦邊歸零、貼地吸附；**不做跨階**（維持「低於 r 的台階才能上」；風險：voxel 的 stair 半格 0.25 m 正好＝r，`pm-detect` 先量能不能上，不能就回來問）。實作在產品線 `pm-vertical`。 |
| `v8-arch-map-scene-split` | 2026-11-07。**地圖＝幾何、場景＝放在幾何上的東西**，兩者分開（使用者：MC 能混是因為遊戲本身就是編輯器；多數遊戲有地圖不一定要編輯場景）。推論：arena v3 改名 **scene v1**＝「用哪張地圖、放了什麼（markers 檔屬於場景，**不在地圖目錄**；proposal §11.1 的 `markers.json` 位置以此為準）、規則」；一張地圖可配多個場景；**場景編輯器是另一個工具**，voxel 編輯器只編幾何（window 批重做不做 markers 放置 UI）；tool-chunked 放進 voxel_map_editor 的 markers 讀寫核心與 `--marker-kinds` 記為「待搬到場景編輯器」。互動物件、物品、技能、寵物、pv10 只寫需求紀錄（`docs/architecture/plans/scene/README.md`、`docs/object_fps_pvp/plans/v8/pv10-requirements.md`），不開卡（使用者：「這些需求先紀錄，目前要做的是把地圖處理好」）。 |
| `v8-arch-big-map-density` | 2026-11-07。**規劃基準＝高建築密度**（使用者：覆蓋率要高不能低，設計出來遊戲跑不動比保險更貴）。ve-scale-measure 的 km2-building（格子文字 234 MB、區塊化地圖 242 MB、487 萬 quads、103 萬盒）是正確的參照。後果：格子 v2（工具）必要；二進位快取、LOD 回到候選。 |
| `v8-arch-big-map-measure-after-real-map` | 2026-11-07。Match／Client 側的規模量測（載入、broadphase、region 畫法）等第一張真的大地圖做出來、用產品的路徑量；不開合成圖的 probe。 |
| `v8-arch-frustum-in-math` | 2026-11-07。視錐剔除的數學進 Engine（使用者：「Engine 本身就應該具有這些能力」）：`Math::Frustum`、`MakeFrustum(clip)`、`Intersects(Frustum, Aabb)`（PR #170 已合併）；`Render::CameraViewProjection` 公開同一個矩陣。「哪些 region 要畫」的迴圈與距離剔除留在消費端（編輯器預覽、scene v1 的 Client）。 |
| `v8-arch-field-session-common` | 2026-11-08。實機場次的資料收集分兩層：**通用項（架構師，`docs/architecture/field-session.md` C1～C8）＋產品項（產品的宣告）**，一起宣告、一起讀；場次的目的是收集資料不是只驗單一 case（使用者 2026-11-08）。第一次適用 11/9 的 lag-l2＋K8。使用者同日補：**測試可獨立發版，但不影響線上產品的程式**——收集用的侵入式修改要和發行版分開（建置選項／變體，發行建置不編進去；執行期旗標不算分開），DI 3。 |
| `v8-arch-big-map-marker-kinds-format` | `marker_kinds.json` 的**形式**由 Engine 擁有（`gyo.marker_kinds` v1：`schema`、`version`、`kinds` 1～256 個、K5 字元、嚴格遞增、文字 ≤ 64 KiB），**內容**由產品擁有；解析 `ParseMarkerKinds` 與對照 `UnknownMarkerKinds` 放 `GYO::MapMarkers`，由 tool-chunked 的 `-markers` 小批實作，並在其宣告列為 Engine 公開介面的追加。依據：Layers 表（格式描述一個資產的詞彙、名字不透明 → Engine），兩個讀者（產品、編輯器）共用一個驗證者。使用者 2026-11-06 在 voxel 線核准「寫進 `map-markers.md` 的 Kinds 節」；proposal §11.3 的「產品格式」以本決定為準。`map-markers.md` DI 3 的字句隨之擴大（PR #160 請使用者確認）。 |

proposal v0.1 與 survey 不一致之處，以 survey 與本表為準（例如 §11.3 的範例名、§11.7 的 4 MB/s 外推、§6a 的「全圖模擬 AI」前提）。

## 拆批與撞期（`v8-arch-big-map-split-engine`）

| 代號 | 白話 |
|---|---|
| `v8-arch-big-map-engine-map` | 拆批前的一批：格式＋MapMarkers＋broadphase＋解析替換（宣告 [engine-map](engine-map.zh-Hant.md)） |
| `v8-arch-big-map-engine-grid` | 第一批（PR 1）：broadphase＋解析替換（宣告 [engine-grid](engine-grid.zh-Hant.md)） |
| `v8-arch-big-map-engine-format` | 第二批（PR 2）：格式＋MapMarkers＋v1 退役 |
| `v8-arch-collision-grid-build` | 架構師小批（2026-11-07）：`StaticAabbGrid::Build` 回 Result；給產品 pa-broadphase 用 |
| `v8-arch-big-map-split-engine` | 拆批的決定 |

時序（2026-11-06，JST，依各會話紀錄）：

1. 架構師會話開 `-engine-map` 卡給 engine-map 會話（工作樹 `bold-mahavira-68c717`）。engine-map 會話寫宣告（`8464d66f`），使用者核准（原話「照建議核准」：v1 退役 (a)、解析門檻 450 ms、broadphase 多兩個 `…All` 查詢、Delta A～D），之後照宣告實作：`447f9194`（解析替換＋格式）、`c2287961`（MapMarkers）、`49449a12`（broadphase）。
2. 同一時段，使用者在架構師會話決定拆批（原話「拆兩批（建議）：先 broadphase＋解析，再格式＋MapMarkers」），並另開 engine-grid 會話（工作樹 `funny-bouman-3d0818`）。
   該會話寫了自己的 engine-grid 宣告（`25026d7d`，未合併），使用者在該會話核准（原話「核准，用 Fable」）；程式寫了一部分，沒有建置、沒有測試。
3. 架構師把拆批轉達給 engine-map 會話時，engine-map 會話的兩批程式都已提交。兩個會話各有一份使用者核准的宣告，內容不同：

   | 項目 | engine-map 宣告（本 PR 採用） | engine-grid 會話的宣告（`25026d7d`，不採用） |
   |---|---|---|
   | 解析門檻 | J5：中位數 ≤ 450 ms | P-1：≤ 0.50 s；另有 P-2（同一陣列 1～8 萬盒，t(8 萬)÷t(1 萬) ≤ 12） |
   | 嚴格解析放哪 | `GYO::Base` 的 `StrictJson.hpp`（Delta） | `VoxelMesh.cpp` 內部，不抽 |
   | broadphase 的 API | 查詢內含保守候選範圍；多 `…All` 兩個查詢；格子數上限時格長加倍 | 公開 `CapsuleBounds`／`SweptBounds`／`RayBounds`＋`Overlapping`；格座標夾在 ±2³⁰＋大盒子清單 |

4. 使用者在 engine-map 會話選「當第一批基礎」，在架構師會話選「用現有分支，拆成兩個 PR」。處置：
   - PR 1＝engine-map 會話分支中的 broadphase（`49449a12` 的內容）＋`StrictJson.hpp`＋`ParseVoxelMesh` 改用它（從 `447f9194` 拆出，不含任何 v2 格式）；宣告由 engine-map 宣告拆出（[engine-grid](engine-grid.zh-Hant.md)），判定照 engine-map 的核准（450 ms）。
   - engine-grid 會話的宣告與程式不合併；它擔任 PR 1 的審查者（Opus，與實作者不同會話）。它指出的兩點已處理：重複鍵突變的改指向照 §14.4 寫在 dev_log；`IsCharacterSupported` 不能換成「取最近」，對照表用 `SweepVerticalCapsuleAll`＋原條件。
   - P-2 沒有在 engine-map 宣告裡事前宣告，所以不當判定；同樣的量測以「探索」記在 dev_log。
   - PR 2 從 PR 1 的分支分出，PR 1 合併後 rebase 再開；宣告用 [engine-format](engine-format.zh-Hant.md) 草稿（在 PR 2 的分支上）。

## 現況：engine-grid（`v8-arch-big-map-engine-grid`，PR 1）

- 分支 `claude/v8-arch-big-map-engine-grid`（從 master `d54b60ef`），工作樹 `bold-mahavira-68c717`。拆批前的整套實作留在本機分支 `claude/v8-arch-big-map-engine-map`（`7c0786f3`），PR 2 的材料。
- J5 解析時間（受理判定；**件數の突き合わせ：一致**——要求 5／完成 5／成功 5，展開後 quads 124,236、colliders 20,691）：
  拆批前的判定試行（engine-map 分支的程式碼）中位數 **382.2 ms** ≤ 450 ms，成立；替換前（master）1,579.7 ms；展開結果 SHA-256 兩者相同 `678a28c2…e299`。
  拆批後 PR 1 的程式碼再量一次（確認，不是判定）：中位數 364.0 ms，SHA-256 相同。
- J4 broadphase 等價（**件數の突き合わせ：一致**）：200 組隨機集合 70,000 次查詢，比對 70,000，不一致 0；邊界案例 4 種格長 × 172 次＋極小格長 1,400 次，不一致 0。
- 探索（未宣告、不判定）：同一陣列 1／2／4／8 萬個碰撞盒，替換前中位數 345／1,139／4,341／17,081 ms（每加倍約 4 倍），替換後 42.5／85.4／181.1／384.9 ms（每加倍約 2 倍）。
- 補強（對照 `25026d7d` 而加）：座標 ±1e6 的邊界案例 6,300 次查詢，不一致 0；突變 `grid-capsule-start-only`。
- J2 突變（PR 1 分支，最後一輪）：`engine_grid_mutations.json` 15/16 被殺，存活的 `grid-margin-zero` 記為等價突變（理由在 dev_log）；`voxel_mesh_mutations.json` 20/20 被殺（兩個重複鍵突變改指向，§14.4 的 1～5 在 dev_log）。
- J6：本機全量建置成功；`ctest -L "cpu|shader"` 130/130、`-L gpu` 4/4 通過。L1 待 PR。J7：兩個依賴守衛的突變都被殺。
- 證據：主 checkout `build/evidence/big-map/engine-map/`（J5、探索、拆批前的突變）與 `build/evidence/big-map/engine-grid/`（PR 1 的突變、建置、ctest）。

- 2026-11-06 PR #161 開出（head `f7374738`）。架構師的文件審查：沒有 blocker，兩個 nit（collision.md 的產品詞彙、Status 的寫法）已在本機提交 `f113f96e`，未推送。
- **2026-11-06 停下（AGENTS §14 冒頭與 §14.1）：J2 不成立。** 審查者（engine-grid 會話）對 `f7374738` 的結論是 blocker 1、should-fix 2、nit 4、交使用者決定 4。
  審查草稿在主 checkout `build/evidence/big-map/engine-grid/review_pr161/review_ja.md`，尚未送 GitHub。
  - B1：`grid-margin-zero` 不是等價突變。精確掃掠接受終點外 1e-12 × |δ| 內的根，所以邊際歸零會漏掉盒子。反例和 probe 在同一目錄。
    宣告 J2 的「若存活就記錄為等價突變並說明理由」，理由被推翻，所以 J2 未達成。照 §14.1 先報告使用者、再修；架構師會話寫報告。
  - 用時：從開工到停下約 4 h（估時 8～12 h 之內）。
  - 分到的事實：我的隨機集合與邊界案例都沒碰到精確查詢的根接受窗口。原本的論證漏掉窗口，沒有讀窄相位的程式碼。
  - 下一次會改變的判斷：「等價突變」不只靠推理，要讀窄相位的每個容許與窗口，或請不同的人找反例。
- **工作樹裡已準備、未提交、未推送的修法**（等使用者決定）：
  - B1：反例加成 J4 的邊界案例（「a sweep that ends just short of a face on a cell line」）。原程式碼通過；`grid-margin-zero` 單獨重跑後被殺。
    dev_log、catalog、宣告與 collision.md 改寫為「原推定錯誤，反例已加成測試」，判定本身不動。
  - S1：建構時以 64 位元累加登記總數，`GYO_ASSERT` 小於 2³²；前提寫進標頭與 collision.md。
  - S2：`docs/architecture.md` 的 `GYO::Base` 列與 `engine/base/CMakeLists.txt` 的說明補上 StrictJson。
  - N1：宣告 2.2 的簽名改成實作的 `std::optional<Json>`＋`std::string& failure`。
  - N2：已在 `f113f96e`。
  - N3（極小半徑時邊際是否足夠）、N4（離群盒子讓格長加倍）、U1～U4（交使用者決定的四項）：還沒處理，等決定。
- 給使用者的選項（報告由架構師會話整理）：
  1. 照上面的修法：反例加成測試、`grid-margin-zero` 被殺後重跑整個 J2，判定不改。
  2. 回頭看計畫的前提：例如把精確查詢的根接受窗口寫進 Collision 的契約，或另開一批處理窄相位，也就是改變範圍。

- 2026-11-06 CI：L1 windows-x64 編譯失敗（`StaticAabbGrid.cpp` 用 `std::back_inserter` 卻沒 include `<iterator>`，MSVC 的 C2039）。使用者指示修好並推送：`dc3f9dd0` 只補 include，連同 nit 的 `f113f96e` 推送。
- **2026-11-06 使用者對 J2 不成立的決定**（原話「照修法重跑 J2」）：選項 1。判定不改；反例留成測試；推送工作樹的修法（B1、S1、S2、N1），重跑整個 J2 與 L1。

- 2026-11-06 J2 重跑（修法提交 `ecee00c2` 之上，本機 Intel Mac）：**成立**。`engine_grid_mutations.json` 16/16 被殺（`grid-margin-zero` 由反例測試殺掉）、`voxel_mesh_mutations.json` 20/20 被殺。
  J4 重跑（**件數の突き合わせ：一致**）：隨機 70,000、邊界 688＋1,400、遠座標 6,300 次，不一致 0；反例案例通過。J6：全量建置成功，`cpu|shader` 130/130、`gpu` 4/4。
  證據：主 checkout `build/evidence/big-map/engine-grid/rerun_after_review/`。拆批前一輪的 J2 失敗（`grid-margin-zero` 存活）保留在 `mutations_engine_grid_final.txt`，不被這次的成功覆蓋（AGENTS §14.1）。

- 2026-11-06 L1（head `7e7ea5db`，run 42147144545）：linux-x64、macos-arm64、windows-x64 全部通過，CI gate 通過。J6 成立。

- 2026-11-06 審查者複核 `7e7ea5db`：B1、S1 關閉，沒有剩下的 blocker 或 should-fix。使用者指示合併，PR #161 合併進 master（merge `c70e8fdc`，分支已刪）。engine-grid 批完成。

## 現況：pa-broadphase（`v8-arch-big-map-product-arena-v3` 第一批，產品線）

2026-11-07，產品會話。[事前宣告](../../../object_fps_pvp/plans/v8/v8-product-pa-broadphase-declaration.md)核准；實作與 B1～B6 完成（[dev_log](../../../dev_logs/2026_11_07_pvp_v8_pa_broadphase.zh-Hant.md)）。Movement、Client 預測、出生點驗證、ShotQuery 改用 `StaticAabbGrid`（與線性掃 bit 一致），collider 上限 2^20，biome（v1 單檔，1,260 盒）進產品的 `arenas.json`。登記數的檢查暫用保守上界，#166（`StaticAabbGrid::Build`）合併後換掉。審查（engine-grid 會話）與驗證（Fable）進行中。

## 現況：collision-grid-build（`v8-arch-collision-grid-build`，2026-11-07，架構師小批）

- 起因：產品線的 `pa-broadphase` 事前宣告 §1「上限」（使用者核准做法 (b)）：`StaticAabbGrid` 的前提條件只有 assert，壞地圖會讓 Match 當機；
  產品自己重算分格規則會重複 Engine 的知識。11/9 場次前要合併。
- 使用者決定（2026-11-07）：**Result 形式＋改 DI 3**。`static Base::Result<StaticAabbGrid, CollisionError> Build(boxes, cellLength)`，
  錯誤碼 `InvalidCellLength`／`TooManyBoxes`／`InvalidBox`（detail＝索引）／`TooManyRegistrations`（detail＝數）；建構子保留（斷言版）；
  `GYO::Base` 連結 PRIVATE → PUBLIC；`collision.md` DI 3 字句隨之改。Architecture Delta（Engine 公開介面追加、DI 節變更），7 項在 dev_log。
- 實作：建構子本體移成 `Initialize()`，建構子斷言、`Build` 回 Err，一份實作；登記數在配置前以 64 bit 由 cell range 加總（原本是數完 counts 才 assert）。
- 本機（Intel Mac，test preset）：`gyo_collision_tests` 30/30（751 assertions）；新突變 3 條＋`grid-links-voxel-mesh` 4/4 被殺；
  `engine_grid_mutations.json` 全目錄重跑結果見 dev_log。第一輪兩條新突變的定義有誤（cell length 0 變無限迴圈只會 timeout；登記數不查會 SIGSEGV 而非 doctest 失敗），
  改成「去掉 isfinite」與「expect 接受 test case CRASHED」後被殺——寫在 dev_log。
- 證據：主 checkout `build/evidence/big-map/collision-build/`。

## 現況：engine-format（`v8-arch-big-map-engine-format`，PR 2）

- 2026-11-06 開工。原工作樹 `bold-mahavira-68c717` 已刪除，改用工作樹 `.claude/worktrees/engine-format`。分支 `claude/v8-arch-big-map-engine-format` 的實作提交已 rebase 到 `c70e8fdc`，沒有衝突。
- 架構師轉達：先把宣告草稿改成正式事前宣告，開 PR 2 時先給使用者核准宣告，再推實作的審查；審查者仍是 engine-grid 會話。
- 宣告 [engine-format](engine-format.zh-Hant.md) 已寫成正式版。第 7 節列出要使用者決定的事：v1 退役的時點、`collision.md` 的 RC 4／5（PR #161 的 N4、U1）、`AnimationEvents` 另案（U4）、突變存活的處理規則、模型。
- 2026-11-06 PR #162 以 draft 開出（draft 不跑 L1），停在核准關卡。
- **2026-11-06 使用者核准 engine-format 宣告**（原話「照建議核准」：第 7 節 1～5 全部照建議）。開始補測試、寫 RC、跑 F1～F5。
  - `mm-two-shapes-accepted` 照突變存活的規則補測試：K4 檢查訊息「exactly one of point, box and path」。
  - `collision.md` 加 RC 4（登記數或建構時間超過宣告值）、RC 5（離群盒子讓格長加倍）。
- 2026-11-06 架構師會話轉達使用者在那邊對第 7 節的定案：1～5 與本會話的核准相同；第 6 項不同，改為「DI 1 改成中性說法」（`v8-arch-big-map-neutral-wording`）。
  - `voxel-mesh.md` DI 1 的「spawn points」改成「placement data」，守的性質不變。
  - 名詞守衛擴到 `GYO::VoxelMesh` 的程式、測試與契約，加突變 `vm-guard-gameplay-word`。
  - §14.4：守衛只加嚴，沒有緩的面，1～5 寫在 dev_log。
- 2026-11-06 F1～F5（本機 Intel Mac，head `eb516ffc`；**件數の突き合わせ：一致**）：
  - 突變：`engine_format_mutations.json` 55/55、`voxel_mesh_mutations.json` 20/20、`engine_grid_mutations.json` 16/16 被殺。
  - 全量建置成功；`cpu|shader` 132/132、`gpu` 4/4。
  - 證據在主 checkout `build/evidence/big-map/engine-format/`。dev_log 已寫。PR #162 改成 ready，等 L1 與審查者。

- 2026-11-06 PR #162 的審查（engine-grid 會話，對 `7886e7c4`）：B1、S1、N1～N4；使用者決定全部在本 PR 修（經架構師轉達）。修正提交 `757ba5df`（未推送），宣告加「審查後變更」節。之後追加 N5（守衛移到共用位置），尚未做。
- **2026-11-06 停下（宣告第 4 節「突變存活的處理」與 AGENTS §14）：F2 不成立。** `757ba5df` 上重跑：
  - **件數の突き合わせ：一致**（要求 98、結果 98：被殺 96、存活 2、過期 0）。
  - 結果：engine-format 60/62、v1 20/20、engine-grid 16/16；全量建置成功，`cpu|shader` 132/132、`gpu` 4/4。
  - 證據在主 checkout `build/evidence/big-map/engine-format/after_review/`。
  - 存活的兩個，都是審查修正讓舊檢查變成多餘（推論，未經使用者認定）：
    - `vmap-region-file-dot-segments`：N1 的「段名結尾不能是 `.`」已經涵蓋 `.` 與 `..`。
    - `mm-tags-unbounded`：S1 的預掃描先拒絕鍵超過 32 個的物件，K6 那一行不會再被執行到。
  - 給使用者的選項：
    - (1) 建議：刪掉兩處多餘的檢查，退役這兩個突變，由新突變守同一性質。
    - (2) 保留兩處檢查，記為等價突變（要使用者接受）。
    - (3) 回頭看前提：把預掃描的上限提高到 64，讓兩處各管一段。
  - 用時：審查修正約 1.5 h。
  - 下次會改變的判斷：加新規則時，要先查舊的檢查會不會被新規則蓋過。
- **2026-11-06 使用者決定**（原話「刪多餘檢查（建議）」）：選項 (1)。
  - 刪掉 `ValidRegionFile` 裡「`.`、`..`」的比較，以及 `ParseTags` 裡「tags 超過 32」的檢查。
  - 退役 `vmap-region-file-dot-segments`、`mm-tags-unbounded`，engine-format 的 catalog 從 62 個減為 60 個。
  - 同一性質由 `vmap-region-file-trailing-dot`、`mm-object-key-cap-removed` 守。之後做 N5，再完整重跑。
- 2026-11-06 N5：名詞守衛移到 `tests/common/scripts/neutral_names_guard.py`，範圍由呼叫端給。
  `gyo_voxel_mesh.neutral_names` 與 `gyo_map_markers.neutral_names` 各自登記；守衛突變改成透過各自的 ctest 執行。提交 `e566fd1a`。
- 2026-11-06 完整重跑（`e566fd1a`；**件數の突き合わせ：一致**——要求 96、結果 96：被殺 96、存活 0、過期 0）：**F2 成立**。
  - 突變：engine-format 60/60、v1 20/20、engine-grid 16/16。
  - 全量建置成功；`cpu|shader` 133/133、`gpu` 4/4。
  - 證據在 `build/evidence/big-map/engine-format/after_review_2/`。上一輪的失敗（60/62）保留在 `after_review/`。
- 2026-11-06 推送 `e756e7d9`。L1 三平台（windows-x64、linux-x64、macos-arm64）全部通過，已通知架構師。
- **2026-11-06 停下（架構師依 AGENTS §14）：審查者複核 `e756e7d9`，發現 S1 帶進回歸 B2。**
  - B2：S1 的預掃描每層存完整路徑，記憶體隨巢狀深度平方成長（深度 32,000 約 1.6 GB），`bad_alloc` 會從 `ParseMapMarkers` 漏出。
  - 其餘七項（B1、S1、N1～N5）與兩個退役突變都確認了。
- **2026-11-06 使用者決定**（經架構師轉達）：先修 B2 再合併，用審查者的 (a)。
  - 判定 G1～G4 先寫進宣告 4b 節的 B2，再看結果。
  - G2：新測試 `gyo_map_markers_alloc_tests` 在 `e756e7d9` 失敗（比值 3.91／3.71），修正後通過（2.00／2.00）。
  - G3：`mm-*` 18/18 被殺（**件數の突き合わせ：一致**），含新突變 `mm-key-scan-full-path`。
  - G4：`gyo_map_markers_tests` 11/11、`gyo_voxel_mesh_tests` 39/39、兩條名詞守衛通過；全量建置成功，`cpu|shader` 134/134、`gpu` 4/4。L1 待新 head。
  - 順手改了守衛 docstring（審查者的參考項）。
  - 證據在 `build/evidence/big-map/engine-format/b2/`。
- 2026-11-06 推送 `5a6eead1`。審查者複核：B2 解決、無阻擋項、既有七項與 B1／S1 不退步（深度 200 萬仍線性；峰值的註記見「之後」）。
  L1 三平台通過（linux-x64 7m55s、macos-arm64 10m3s、windows-x64 15m7s）。
- **2026-11-06 架構師合併 PR #162**（merge `915ddc62`，分支已刪）。engine-format 完成；Engine 的兩批到此結束。

## 之後（另案，不開卡）

- 場景線（互動物件、物品、場景編輯器）與 pv10 的七項功能：需求紀錄在 `docs/architecture/plans/scene/README.md` 與 `docs/object_fps_pvp/plans/v8/pv10-requirements.md`；開工時先 survey（範圍寫在 scene/README）。
- `MapMarkers.cpp` 的 `ParseDocument`：把 `KeyCountScan` 包進自己的區塊，掃描結束就釋放（審查者的建議，約 2 行）；深度 100 萬時峰值 221 MB → 141 MB（審查者的 `exp_scoped_scan/`）。做不做由 product-arena-v3 或下一次碰 MapMarkers 時決定。
- 「解析的記憶體與文字長度成線性」若要成為約束，應寫成 Engine 資料契約模組（`StrictJson.hpp` 的使用者：`VoxelMesh`、`MapMarkers`、之後的 `AnimationEvents`）共用的約束，而不只升 `MapMarkers` 的 DI（審查者對 5a6eead1 的意見）。架構師的候選 Architecture Delta，定期掃描時提。
- `GYO::Model` 的 `AnimationEvents.cpp:40` 改用 `StrictJson.hpp`。它的回呼有同樣的二次方（PR #161 的 U4）。
- PR #161 審查者的 N3（極小半徑時候選邊際是否足夠）：Collision 的事，待使用者決定。

## 觀測：產品的碰撞盒上限 1024（2026-11-06，voxel 線轉達使用者的要求）

- `apps/object_fps_pvp/src/Pvp/Arena.cpp:44`：`walls.size() > 1024` 拒收；錯誤訊息只說 spawns，看不出真因。
- 地圖：使用者給的 MagicaVoxel `biome.vox`（126×126×32，39,717 voxel，21 色），一次性腳本轉成 `gyo.voxel_grid`（cell 0.5 m，約 63 m 見方）。
  區塊化產出 64 區塊、8,300 quads、1,518 colliders（區塊內合併）；v1 單檔 38,214 quads、1,260 colliders → 超過 1024，標準 Match 拒收。
- 實驗（使用者同意，未提交，原始碼已還原）：上限暫改 2^20 後，Match 載入 biome、1～2 個 client 60 fps、最長幀 18～20 ms；Match 仍線性掃，tick 成本沒量。
- 含意：63 m 見方就超過上限；1 km² 目標是它的上百倍。區塊內合併讓盒子多 20%，查詢成本要由 `StaticAabbGrid` 承擔（Engine 已有、產品尚無消費端）。
  **撤上限不能單獨做**：只撤上限、留線性掃是 AGENTS §4 說的「變更量少的 workaround」；撤上限要和 broadphase 同一批。
- 證據：主 checkout `build/evidence/tool-v8-voxel-map/window-1/biome/`（`vox_to_grid.py`、`biome.voxel_grid.json`、`map/`、`game/`、`logs-*`）。

## 觀測：試玩回饋（2026-11-07，使用者用 biome 試玩後的七個問題）

分類與根因候選的全文在架構師的 plan 檔第 12 節（會話的 scratchpad，未保存）；這裡只記結論。證據：主 checkout `build/evidence/tool-v8-voxel-map/window-1/biome/`。

- 試玩設定：arena v2 `biome.json`（`width 63、depth 63、cell_size 1`，角色 `body_height 1.8、radius 0.25、eye_height 1.6`，幾何用 v1 單檔 1,260 盒、上限暫改的副本）；地圖 cell 0.5 m、64 m 見方、高 8 m。
- **缺陷（產品移動，先檢測再修 → `movement-fix.md`）**：#1 跳到兩塊之間卡在空中不能跳；#6 空氣牆；#7 沒有自然重力。
  從程式碼可證明的機制：y＝0 是三重保證的隱藏地板（`Movement.cpp:87-90`、`MoveCharacterBody:145`、`IsCharacterSupported:71`，x/z 無限延伸）；沒有跨階（高度 ≥ r 的台階＝硬牆）；
  產品穿透解除只處理 depth＞1e-5 而 Engine 掃描對 depth＞1e-7 的任何位移回 fraction 0 → (1e-7, 1e-5] 全方向凍結；r 0.25＝半格，一格縫＝2r 兩側同時接觸來回彈；
  解出的 y 與 desiredY 差＞1e-4 就把垂直速度歸零、懸空又不算支撐 → 永久懸空。arena 的 `width/depth` **不**限制移動（只畫棋盤地板與驗出生點），空氣牆不是邊界。
  哪一個是現場的，要先有檢測（位置、接觸法線、depth 的紀錄＋重放）。
- **可解釋**：#2「build 後更大」比的是 v1 單檔（1.4 MB，無 greedy，38k quads）對原始格子 140 KB；區塊化 404 KB（38% 縮排，單行約 252 KB）。烘焙產物本來就比格子大；JSON 是契約（`v8-arch-big-map-encoding`）。→ voxel 線 TODO：build 寫單行。
  #4 目標地圖是 biome 的 3～4 倍且多層，但使用者說明那只是基礎格子 → 仍按 km² 設計。
- **方向（已決定）**：#3 方塊外觀先接受現狀（TODO：光照／AO，render 線）；#5 比例 → `v8-arch-big-map-scale`；#7 的定義 → `v8-arch-big-map-gravity`。

## product-arena-v3（核准版，2026-11-07；取代 2026-11-07 的草案）

owner 是產品會話；上段（Match 判定、Collision 語意、資料契約）。順序見 `v8-arch-big-map-product-order`。驗證者 Fable／xhigh 比主會話強，使用者 2026-11-07 核准計畫時同意。

```text
v8-arch-big-map-product-arena-v3
├── pa-broadphase   實作 Opus／high（查詢等價局部 xhigh）；審查 Opus（engine-grid 會話）；驗證 Fable／xhigh｜估 6～10 h｜現在開
│                   Movement（supported、place、sweep）、ShotQuery、spawn 驗證改用 StaticAabbGrid（Match 與 Client 預測同一份）；
│                   1024 → 宣告的預算（候選 2^20 個 colliders；Engine 的 2^22 cells、2^32 登記在內），錯誤訊息說出真因；
│                   判定（先宣告）：與線性掃 bit-identical（既有 golden＋隨機 cross）、biome 1,518 盒與合成 10^5 盒的 tick 成本閾值。
│                   單獨就能讓 biome 經 v1 進標準 Match。
├── （產品線 movement-fix：pm-detect → pm-vertical，見 docs/object_fps_pvp/plans/v8/movement-fix.md；與 pa-broadphase 共用 Movement.cpp，排在它之後）
├── scene v1        實作 Opus／high；審查 Opus；驗證 Fable／xhigh（契約）｜估 16～24 h
│                   原 arena v3：`map`（地圖目錄）取代 `geometry`；場景檔帶 markers（spawns 搬進 markers；產品 `marker_kinds.json`＋UnknownMarkerKinds；
│                   不認得的 kind＝載入錯誤）與規則；刪 arena 的 width／depth／cell_size（事實只在地圖，§9）；權威 digest＝場景 id＋index 文字 sha（index 已綁 region sha）；
│                   Client 每 region 一個 GPU mesh＋視錐／距離剔除；pvp_arena、pvp_corners、biome 以 build-map 遷移；v1 單檔（`ParseVoxelMesh` grep＝0）與 arena v2 退役，§7 清理。
│                   Delta 7 項、DI（含「地圖不知道場景的存在」）／RC；wire 不變。
└── pa-measure      Opus／medium｜估 4～6 h
                    宣告後量：Match 載入時間與記憶體（biome、合成 km²）、Client 畫面 p95（`v8-arch-big-map-lod` 要的 km² 合成圖、最壞角度）、
                    區塊內合併的盒子增量對 broadphase 的影響。結果交使用者決定 LOD／背景串流 RC。
```

- 不做：活動範圍載入、遠處 AI 降頻、背景串流、LOD（各有 RC；量到才做）；互動物件、物品、pv10（需求紀錄）。
- 停止條件照 AGENTS §14；每批 dev_log 在產品線；HANDOFF 由產品會話續記。

## 下一步

產品線（使用者 2026-11-07 在產品規劃會話決定，同日兩次更正）：`pa-broadphase`（已合併，#167）→ **`pm-detect-diag`**（移動診斷，只記錄）→ 11/9 場次（biome、開著診斷；pm-detect-diag 週日晚未合併就用 `8b8eaa19` 的 kit，再不行退回 pvp_corners）→ `v8-product-hitbox-rewind` → `pm-detect`（用場次的 log）→ `pm-vertical` → `scene v1` → `pa-measure`。更正的理由：使用者要在場次用 biome，Match 的 1024 上限擋住它。
voxel 線：window 批重做（不做 markers 放置 UI）；它的 TODO 見 [todo](todo.zh-Hant.md)。
場景、互動物件、pv10：只有需求紀錄（`docs/architecture/plans/scene/README.md`、`docs/object_fps_pvp/plans/v8/pv10-requirements.md`），使用者說開工才開 survey。
