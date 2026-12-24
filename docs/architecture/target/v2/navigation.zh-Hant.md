<!-- spec -->
# 尋路（`navigation` Module、`gyo.nav_mesh`、工具的烘焙、Recast Plugin）

Owner：Engine。由來：[事前宣告](navigation-declaration.zh-Hant.md)（`v8-arch-gyo2-navigation`，使用者 2026-12-23 動工前核准）。做法的比較（Godot、DOOM 3）與出處的行號在宣告第 6 節，這裡不重抄。
**狀態：第 1 批（一張圖一塊、一種身體、沒有連接）。** 第 2 批加分塊與高度，第 3 批加可開關的連接。

## 1. 它是什麼

怪物站在練習圖的 (5, 0, 10)，要去 (15, 0, 10)，中間有柱子：

```text
作者畫完地圖                                     遊戲執行時
voxel_map_editor bake-nav                        FindPath(mesh, search, {5,0,10}, {15,0,10}, {})
├─ 讀地圖的碰撞盒＋作者補的實心盒                  ├─ 起點、終點落在哪一片
├─ Recast 算出這種身體能站的面                     ├─ 一片一片找最短的走法（A*）
├─ 逐格再查一次「站在這裡會不會碰到東西」           └─ 拉直成轉角點：起點 → 柱子的角 → 另一個角 → 終點
└─ 寫成 gyo.nav_mesh                             朝下一個轉角點走，是遊戲的移動程式
```

| 層 | 位置 | 做什麼 |
|---|---|---|
| Recast Plugin | `plugins/recast` → `GYO::Recast` | 整數格的盒子＋身體 → 凸多邊形。只有工具連它 |
| 工具 | `tools/voxel_map_editor` 的 `NavBake.hpp` | 讀地圖與作者的設定、公尺換成格、逐格剔除、寫檔，寫完用 Module 讀回 |
| navigation Module | `engine/modules/navigation` → `GYO::Navigation` | 格式的唯一驗證者；最近可走點；找路 |
| 遊戲 | — | 什麼時候問、怎麼沿路走、用哪一種身體、資料和地圖是不是同一版 |

Module 是作者選用的（`library_only`），只連 Base、Math、Asset（loader 的介面）、Json。它不認得 voxel、World、怪物與玩家，所以地圖不是 voxel 的遊戲也能用，只要有工具寫出同樣的資料。

**保證**：身體（膠囊）沿著路徑平移時，除了不高於一個台階（`max_step`）的東西，不會碰到烘焙時的任何實心盒。剛好貼著（距離等於半徑）不算碰到。由工具做到，見第 4.2 節。

**不保證**：

- scene 物件（門、靶子）與其他身體；數學上最短的路；路徑中間的高度（是近似值，貼地由遊戲的物理負責）。
- **低天花板旁邊的台階**：保證裡的身體在中心越過台階邊時才抬高。真的膠囊要更早抬起來（還差一個半徑時就碰到台階邊），如果旁邊的天花板只夠低的那一階站直，它在台階邊可能沒有高度放得下。路徑有效，但遊戲的移動程式會不會卡住還沒有試過；M2（怪物的移動）開卡前要確認。

## 2. 格式

一張圖、一種身體一份。座標都是整數；世界座標＝整數×單位，空間與地圖相同（Y 向上）。

```text
<nav 目錄>/<身體>/
├── nav.json                              gyo.nav_mesh v1（≤ 1 MiB）
└── tiles/t_<x>_<z>_<雜湊前 16 字>.json    gyo.nav_tile v1（≤ 16 MiB）
```

錯誤的 message 以規則名開頭，detail 是出錯值的路徑（例 `polygons[2][0]`）。

**索引**（`ParseNavMesh`，錯誤 `InvalidNavMesh`）

| 規則 | 內容 |
|---|---|
| N1 | 是 JSON，欄位恰為 `schema`、`version`、`map_sha256`、`settings_sha256`、`build_version`、`body`、`unit`、`tiles` |
| N2 | `schema` 是 `gyo.nav_mesh`、`version` 是 1。版本不符時訊息寫出兩個版本並提示重烘 |
| N3 | 兩個雜湊是 64 個小寫十六進位；`build_version` 1～64 個可印 ASCII |
| N4 | `body`：`name`（`a-z 0-9 _`）、`radius` 與 `height` 大於 0、不超過 1024；`max_step` 0 以上且小於 `height` |
| N5 | `unit.horizontal`、`unit.vertical` 在 1/1024～1024 |
| N6 | `tiles`：這一版恰好一塊；`file` 是索引所在目錄底下的相對路徑；`sha256`；`method` 是工具怎麼切這一塊（1～64 個可印 ASCII），Module 不解讀 |
| N7 | 文字的大小上限（索引與塊都是），解析前就檢查 |

**塊**（`ParseNavTile`，錯誤 `InvalidNavTile`）

| 規則 | 內容 |
|---|---|
| T1、T2 | 欄位恰為 `schema`、`version`、`at`、`vertices`、`polygons`；schema 與版本 |
| T3 | 座標是 ±2²⁰ 內的整數 |
| T4 | 至少一片；每片 3～16 個不同的頂點，索引在範圍內 |
| T5 | 從上面看是凸的、逆時針、面積大於 0（三點共線可以） |
| T6 | 同一條有方向的邊只屬於一片 |

- **鄰居不寫在檔裡**：兩片共用一條邊（方向相反）就是鄰居，`NavMesh::Build` 由 T6 直接推出。寫進檔的話，同一件事有兩份，還要另外驗證兩邊互指。
- `NavMesh::Build(索引, 塊)` 檢查塊的位置與文字的雜湊是索引寫的那一塊。
- **只收最新版**：資料隨時可以重烘，不做舊版相容。
- 位元組要原樣保存（雜湊綁住）：在 git 裡設 `-text`，否則 Windows 會轉換行。作者的設定與身體表也被雜湊，同樣要設。
- 當 asset：`NavMeshLoader`（type `nav_mesh`，輸出索引與塊的 `AssetRef`）、`NavTileLoader`（type `nav_tile`），形狀同 `voxel_map` 的兩個 loader，都不收 settings。

## 3. 查詢

```cpp
Navigation::PathSearch search;   // 每個執行緒一個，重複使用
const auto path = Navigation::FindPath(mesh, search, feet, goal, {.reach = {0.5F, 1.0F}});
```

| 情形 | 回什麼 |
|---|---|
| 走得到 | `end = Goal` |
| 走不到 | `end = NearestReachable`，走到「走得到的範圍裡離終點最近的點」。這是正常的答案，不是錯誤 |
| 看過的片數到了 `maxPolygons` | `end = SearchLimit`，走到目前最接近的點 |
| `reach` 內沒有可走面 | 錯誤 `StartNotWalkable`、`GoalNotWalkable` |
| 座標或範圍不是有限值、範圍是負的 | 錯誤 `InvalidQuery` |

- `reach`（水平、垂直各幾公尺）由呼叫的人給，Module 不猜；預設 0，也就是點要剛好在面上，捨入後幾乎都不是，所以實際使用都要給：多大見下面〈使用方的義務〉。`NearestPoint` 單獨問同一件事，範圍內沒有就回空值。
- `points` 第一個是面上的起點，之後是每個轉角與終點；終點和起點相同時只有一個點。
- A* 進入下一片的點取「共用的邊上離上一個點最近的點」，所以路不保證最短。差多少由工具的測試量（第 4.4 節）。
- `NavMesh` 不可變，幾個執行緒同時問都可以。平手時依多邊形編號；走不到終點時，離終點一樣近的取先查到的，不為了同樣近的另一點繞路。

**使用方的義務**（遊戲的移動、怪物的大腦）：

- **垂直範圍給 1 m 以上，不要只給 `max_step`。** 跨過台階的多邊形，面的高度是頂點之間的內插，會離開腳下的地面。照盒子抽樣能站的點（2026-12-23），面在 0.5 m 內的：biome 97.6%、town 88.9%；1 m 內：100%、98.1%；1.5 m 內：100%、99.9%，最遠 1.67 m。不要超過身高：上下兩層最近只差一個身高，範圍越大越可能選到另一層。第 2 批有真正的高度後改寫這一條。
- **`StartNotWalkable` 要當成會發生的事處理**，不是程式錯誤：站在箱邊、被推到格外、上面說的高度差都會遇到。
- **先看 `end` 再走**；路徑中間的高度只當參考，貼地由移動程式負責。
- 走路的身體不大於烘焙的 `body`，台階也跨得過 `max_step`；`MapSha256()` 要和正在用的地圖相同。

## 4. 工具

### 4.1 作者寫的

身體表，一個遊戲一份：`{"version": 1, "bodies": [{"name", "radius", "height", "max_step"}]}`。每張圖的設定：

| 欄位 | 內容 |
|---|---|
| `version` | 1 |
| `bodies` | 身體表裡的名字；這一版恰好一個 |
| `voxel` | 格的水平大小 `size` 與垂直大小 `height`（公尺） |
| `solids` | 地圖以外的實心盒 `{"min", "max"}`（公尺，世界座標），例如遊戲自己畫的地面 |

**每個實心盒的六個面都要對齊格線**（地圖的和 `solids` 都是）。沒有對齊時烘焙回錯，寫出是哪個盒子；作者移動盒子，或換 `voxel` 的大小。不幫作者取整，因為取整後的盒頂不是遊戲裡的盒頂：可能放行比 `max_step` 高的台階，或把盒子只蓋到一部分的格當成整格盒頂。

```text
voxel_map_editor bake-nav   <地圖目錄> <設定> <身體表> <nav 目錄>
voxel_map_editor verify-nav <地圖目錄> <設定> <身體表> <nav 目錄>    過期時結束碼 4，列出原因；讀不懂的格式（舊版）是錯誤，結束碼 1
```

`verify-nav` 比對地圖、設定與身體表的雜湊和工具的版本，再把資料讀回一次；它**不重烘**，因為 Recast 內用到 `qsort`，不同平台的輸出不保證位元相同。改了烘焙的程式而結果會變時，`kNavBuildVersion` 要加一。

`bake-nav` 寫完新的塊與索引後，刪掉只有舊索引列出的塊並印出。只刪檔名是 `tiles/t_<x>_<z>_<16 位十六進位>.json` 的；舊索引是讀不懂的舊版時也一樣。

地圖超過一個 region、水平超過 4096 格或垂直超過 8190 格時回錯。身體的高加台階超過 255 格、一塊的地面超過 2^24 格、同一格上下超過 63 層時也回錯：這些是 Recast 欄位的上限，它自己不檢查，或只寫進 log。

很多條平行的細長面也可能回錯：扣掉身體之後寬 2 格、長 100 格以上的條紋連著 100 條時（0.125 m 的格子是 0.25 m × 12.5 m），兩種切法都可能過不了核對。長 20 格的切得過，4 條的也切得過。

### 4.2 逐格剔除

Recast 依半徑退開的做法有兩個缺口：凸角的斜方向退得不夠；斜對角的兩級台階，上下左右都只差一級，完全不退。所以 Recast 退完之後，工具逐格用原始的盒子再查一次（`NavBake.cpp` 的 `Clearance`）：身體站在這格的**任何位置**，從腳上一個台階到頭頂這一段會碰到實心，就剔除。

- 身體的半徑與高往上取整，台階往下取整：可走面只會少，不會多。
- 輪廓不簡化：面的邊界就是格子的邊界。
- 剔除之後，面少掉的只在離實心或邊緣一格左右的地方（測試逐格比對）。

### 4.3 Recast Plugin

`BuildWalkableSurface`：整數格的實心盒、身體（格數）、`keeps`（每格問一次要不要留）→ 頂點與凸多邊形。多邊形絕不蓋到沒留下的格子。留下的格子也都蓋住，例外是單獨一格：旁邊沒有相連的格，或（很少）Recast 沒有把它併進任何一個 region。

- 官方 v1.6.0，建置時從 GitHub 下載，釘 commit 與 SHA-256；沒有選到時不下載。Recast 的型別只在 `src/adapters/recast/`。
- 它沒有 World 的單位，產品選不到（`library_only`）。連它的工具在自己的 CMake 用 `gyo_request_plugins(recast)` 要求它。
- **不交出錯的面**：切完後，每個 region 的多邊形面積要等於它的格數，相連的格子在面上也要走得到（兩個 region 的角高度差太多時，Recast 不給它們共用的邊；繞得過去就放行，所以路可能繞遠，但不會碰到東西。只見於半徑 0 或高度不到台階 3 倍的身體：半徑含 0 的隨機世界 184/6,000，1 格以上 7/26,000，`human` 0/5,000）；可走的格都要屬於某個 region（整塊都窄時 watershed 一個也不建，卻回成功）；Recast 記了錯誤就算失敗，不管它回什麼，多邊形階段的 warning 也是。所以依序：
  1. 先用 Recast 慣用的 watershed 分區。它的 region 會圍住洞，而 Recast 算洞的面積時把一格的洞捨成 0，那一格就被補回面上（`RecastContour.cpp:462`、`:1022`）。
  2. 核對不過，整塊改用 monotone 重切：它的 region 圍不出洞。代價是片又長又窄，路徑可能較長，內插的高度也離地面較遠，所以不當第一選擇。
  3. 還是不過就回錯。region 多到 Recast 編不下時也回錯：它的 monotone 分區不檢查自己的上限（每列的段數、總數 16 位元），超過會讀寫陣列外面。
  - 一個 region 的外框超過 1,000 個角時，不等 Recast 切完，直接改用第二種：它合併多邊形的時間約是角數的三次方（數字見 `kMostOutlineCorners`）。所以柱子很多的塊路徑可能較長。這個上限擋不住所有慢的形狀，烘焙仍可能要好幾分鐘：第二種不一定較快（2,004 個角的長梳子形 31 秒，第一種 27 秒）；上限逐 region 算，時間會相加（6 個 1,000 角的 region 共 33 秒）；角數會少算（數到 790、實際 2,077 的一例 14～19 秒）。
- **改用第二種時要說**：`bake-nav` 印出哪一塊、哪個位置、為什麼、作者怎麼避免；索引的 `method` 記下 `watershed` 或 `monotone`；`verify-nav` 看到不是 `watershed` 也會說。錯誤與提示的位置來自 `RecastError::where`，工具換成公尺。
- 相鄰的 region 要給不同的 area（`DistinguishNeighbours`）：Recast 只在 area 不同的邊保留完整的邊界，同 area 的 region 之間會拉直線，切過不能走的格子。

### 4.4 測試看什麼

`tests/voxel_map_editor/NavBakeTests.cpp` 不用 Recast 也不用格子，由盒子重算「哪裡能站」逐格比對；固定種子抽 1,000 對，用 `physics_3d` 沿路徑移動膠囊；和細格最短路比長度。反向的測試確認掃掠看得到「面多出一格」。

`plugins/recast/tests/WalkableSurfaceTests.cpp` 另有細到一格的隨機世界，並檢查這些世界真的含有單格洞、斜對角、低天花板與一格寬的通道。

## 5. Design Invariants

改下面任何一條都是 Architecture Delta，要使用者同意。

- **NV-1 中立**：Module 只認得面、路徑、可走點與身體；連結恰為 Base、Math、Asset、Json。守衛：`tests/common/navigation/CMakeLists.txt` 的連結檢查。
- **NV-2 沿路不撞**：第 1 節的保證。寧可少一格，不可多一格；工具寫出的資料一定做到。守衛：逐格比對與掃掠的測試。
- **NV-3 一個驗證者**：資料合不合法只由 Module 決定；工具寫完用它讀回。守衛：規則測試與工具的讀回。
- **NV-4 明白回答**：走不到、被上限截斷都標示在結果裡，不當成走到。守衛：三種 `end` 的測試。
- **NV-5 Recast 只在工具**：執行期不帶 Recast。守衛：NV-1 的連結檢查；審查。

## 6. Replacement Criteria

停止修補、交使用者決定，當：

- **RC-NV1** 要在執行期重烘（可破壞的地形）：違反 NV-5。
- **RC-NV2** 路徑比基準長 10% 以上的超過抽樣的 5%：A* 取點的近似不夠用。
- **RC-NV3** 不簡化輪廓讓片數多到查詢太慢：放寬簡化時要同時多退相同的量（NV-2）。
