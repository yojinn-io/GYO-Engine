<!-- batch: v8-arch-gyo2-navigation -->
# 尋路（工具烘可走面＋navigation Module）：事前宣告

任務卡，2026-12-23。基底 master `1261d75b0`，行號都以它為準。**已獲動工前核准**（2026-12-23，核准的文字是 commit `af990fda0`；使用者對「尋路卡照 Q1-A、Q2-A 動工，並允許建置時從官方 GitHub 下載 Recast v1.6.0（約 3.8 MB）」回答「照建議」，由主會話轉達）。

主會話核准時補充：(a) 必過平台是 Windows 與 Linux，macOS 選配但要能建；CI 下載失敗時看得出是哪個網址。(b) 第 1 批的設計審查明確指定看「逐格用原始盒子剔除」。(c) 遊戲的測試檢查玩家的身體不大於 `human`。(d) 路徑近似的誤差、Python 估計與真正 Recast 的差寫進 PR。

**實作後和這份不同的地方**（以[規格](navigation.zh-Hant.md)為準）：索引的欄位叫 `schema`，不叫 `format`（同 `voxel_map`）；多邊形不存鄰居，由共用的邊推出，所以突變清單的「鄰居要互相指」改成 T6「同一條有方向的邊只屬於一片」；`verify-nav` 不重烘，因為 Recast 內用到 `qsort`。

**修訂 1（2026-12-23，主會話判；起因是檢證者在實作裡找到保證的洞）**：
- **實心盒沒有對齊格線時回錯**，不再往外取整（第 4.1 節的 `voxel` 列、第 8 節第 1 批的突變條款）。取整後的盒頂不是遊戲裡的盒頂，保證會不成立。現有七張圖約 72,000 個盒子全部對齊。
- **第 3 批的連接不套用這條**：連接的盒子是「擋住的範圍」（例：厚 0.1 m 的門板，z 3.95～4.05），往外取整只會多擋，是安全的方向。
- 切出的多邊形要核對等於保留的格子；Recast 慣用的分區不符合時整塊改用 monotone 重切，再不符合就回錯。改用時烘焙、資料與 `verify-nav` 都會說（規格第 4.3 節）。

- **使用者的核心**：作者畫好 voxel 地圖後，工具烘出「哪裡能站、怎麼走過去」，遊戲只要問「從 A 到 B 的路」。Engine 只提供機制，不知道怪物是什麼。
- **種類**：機制。
- **上段**：新的資料格式、新的公開介面、第一次引入 Recast。
- **這一回合只有這份文件**：沒有寫產品程式、沒有建置、沒有下載。

## 1. 用遊戲的例子說明

怪物站在練習圖的 (5, 0, 10)，聲音從 (15, 0, 10) 傳來。兩點的正中間有一根 2 m 見方的柱子。

```text
作者（畫地圖時）
└─ voxel_map_editor bake-nav ── 讀地圖的碰撞盒，算出「半徑 0.25 m、高 1.8 m 的身體能站的面」
                                 └─ 寫成一份資料：一片一片的凸多邊形，和它們怎麼相鄰

遊戲（執行時）
├─ 載入那份資料
├─ 問 navigation Module：從 (5, 0, 10) 到 (15, 0, 10)
│  ├─ 兩點各自落在哪一片（最近可走點）
│  ├─ 一片一片找最短的走法（多邊形 A*）
│  └─ 把走法拉直成轉角點（funnel）：起點 → 柱子的角 → 另一個角 → 終點
└─ 朝下一個轉角點走 ── 這一步是遊戲的移動程式，不是這個 Module
```

問不到路時不會騙人：終點在圍起來的房間裡，回答是「走得到的地方裡，離終點最近的那一點」，並且明白標示「沒有到」。

## 2. 前提表

### 2.1 這次的設計掛在哪些前提上

| # | 前提 | 誰定的／出處 | 掛在它上面的 | 現在是否成立 |
|---|---|---|---|---|
| P1 | 工具烘 navmesh（Recast 只在工具裡），Engine 新增 navigation Module 查詢（多邊形 A*＋funnel、最近可走點、可開關的連接） | 使用者 2026-12-02／03，U4-A；HANDOFF `v8-arch-gyo2-monster-ai-download-u2-u6` | 全部 | 成立 |
| P2 | Engine 只給機制；依賴單向；第三方型別只在 adapter；Tool 與 Game 只用資料交接；錯誤用 `Result` | AGENTS §1 的 1、3、4、7、9 | 第 3 節分層 | 成立 |
| P3 | Match 是權威，Client 不跑怪物的 AI | `monster-ai-research.zh-Hant.md` 第 1 節 P10 與例子第 6 點 | 只有 Match 查路；各端不必得到位元相同的路，這份資料也不進 Client 與 Match 的內容比對 | 成立 |
| P4 | 第一隻怪物的身體約 1×1×1.5 m（半徑約 0.5） | 使用者 `v8-research-art-gap-q1-q5` Q4-A | 身體大小要能有好幾種 | 成立；實際數字由怪物本體卡（M1）定 |
| P5 | 每種移動方式一個 System，走路的那個是現在的 `StepBody` | 使用者 U1′-A；HANDOFF `v8-arch-gyo2-monster-u1-a` | 「能跨多高」要由移動程式做到 | **部分成立**：`StepBody` 沒有跨台階，見 2.2 的 (d) 與 Q1 |

### 2.2 和研究寫的不同的地方

| | 研究或 brief 寫的 | 現在的 master | 這份宣告怎麼做 |
|---|---|---|---|
| (a) | 從 voxel 格子直接產（研究第 4.3 節） | 格子原稿只有 3 份進 repo（`games/object_fps_pvp/maps-src/`）；Kiriyu 三張只有烘好的地圖 | 輸入改用烘好的地圖的**碰撞盒**（`VoxelMap.hpp` 的 `VoxelBox`）。遊戲的牆也是同一批盒子建的（`PvpWorld.cpp` `LoadArena`），兩邊看到的是同一個世界 |
| (b) | 工具的產物有「可見性資料」 | 沒有。`tools/voxel_map_editor` 的 `Visibility.hpp` 只是編輯器畫面的剔除 | 不依賴它 |
| (c) | （沒寫） | 四張圖（pvp_arena、pvp_corners、safehouse_team、biome）的地面是遊戲檔 `maps/<id>.json` 的 `floor` 平面，**不在 voxel 資料裡**；只讀盒子會烘不出地面 | 烘焙設定可以加實心盒 `solids`（第 4.1 節） |
| (d) | 台階高由移動程式定 | 移動程式沒有台階高，遇到 0.5 m 的格子一定要跳（`PvpWorld.cpp:392-515`；Engine 的 `physics-3d.zh-Hant.md` 第 3 節也把台階留給作者） | 台階高寫在身體的資料裡，只有一份；數字是 Q1 |
| (e) | 門用 off-mesh link（兩點之間的一條線） | 門是 scene 物件（`scenes/pvp_arena.json` id 1；`Doors.hpp`），烘焙看不到，門洞在地圖上本來就是通的 | 對外仍叫「連接」，做法改成**門洞那塊可走面本身可以關**（第 5.3 節）。用一條線的話，門洞底下的面還在，關了線也擋不住 |
| (f) | N1 和怪物本體 M1 並行；整條排在正式地圖那一期 | 使用者 2026-12-23 改成現在開 | 照新的順序 |

另外要說明：現有的地圖裡**沒有一張有「門洞裡裝門」**。pvp_arena 唯一的門是空地上獨立的一扇，繞得過去。第 3 批用測試專用的小圖驗證。

### 2.3 台階高 0.5 m 是大圖能用的前提（這次量的）

用 Python 照 Recast 的規則算可站面與連通（格 0.125 m、身高 1.8 m）。只讀，沒有用到 Recast 本身，所以是估計。腳本與輸出在主 checkout `build/evidence/v8-arch-gyo2-navigation/`（`walkable*.py`、`walkable*.txt`）。

「最大一塊」＝最大的相連區域占全部可走面積的比例：

| 地圖 | 跨不過 0.5 m | 能跨 0.5 m | 四個出生點（能跨 0.5 m） |
|---|---|---|---|
| pvp_arena | 99% | 99% | 相通 |
| safehouse_team | 75～92% | 75～92%（台階是 1.0 m） | 相通 |
| biome | 42～46% | 82～84% | 相通 |
| kiriyu_town_graybox | 22～26% | 92～94% | 相通 |
| Kiriyu_Extraction_250m | 21～29%，碎成 327～629 塊 | 94～95%，26～34 塊 | 相通 |

範圍是半徑 0.25～0.625 m 的幾種算法；「跨不過」那一欄用 0.25 m 的格。另外三種算法下，Kiriyu 仍有 94～95%：套用 Recast 的懸崖過濾（`rcFilterLedgeSpans`）、每邊多退一格、剔除身體會碰到東西的格子（第 3 節；town 少 0.28～0.96%，Kiriyu 不到 0.02%）。所以：

- 能跨 0.5 m 時，跳躍、跳下這類連接可以留到以後。
- 跨不過時，必須先做跳躍連接，否則怪物在大圖上走不出一小塊。

## 3. 分層與契約

```text
地圖的碰撞盒＋烘焙設定＋身體表
        │
tools/voxel_map_editor ── bake-nav、verify-nav
        │   └─ plugins/recast（只有工具連；Recast 的型別只在 src/adapters/recast/）
        ▼
gyo.nav_mesh 資料（索引＋分塊）
        │
engine/modules/navigation ── 讀、驗證、最近可走點、找路
        ▼
遊戲 ── 什麼時候問、門開著沒、沿路走、用哪一種身體
```

| 層 | 做什麼 | 保證什麼 | 在哪裡驗證 |
|---|---|---|---|
| Recast Plugin | 盒子＋身體 → 凸多邊形、相鄰、高度 | 失敗回 `Result`，不丟出 Recast 的型別 | 自己的測試 |
| 工具 | 讀地圖與設定、分塊、算接縫、寫檔；寫完用 Module 讀回 | 寫出的檔一定通過 Module 的驗證；**沿著面走不會撞到地圖**（下面） | 工具測試；CTest |
| 資料契約 | 格式與規則 | 由 Module 定義，工具照它寫 | Module 的 parser，只有這一個驗證者（照 `voxel-map.zh-Hant.md` 的 VM-3） |
| navigation Module | 嚴格讀檔、查詢 | 同樣的輸入得到同樣的路；沒有路就說沒有 | `tests/common/navigation/` |
| 遊戲 | 問路、門的狀態、移動 | 用的身體不大於烘焙的身體；移動程式能跨烘焙時的台階高 | 載入時檢查（怪物尋路接線卡 M3） |

**「沿著面走不會撞到地圖」的意思**：身體（膠囊）沿著路徑的線段平移時，除了不高於一個台階的東西，不會碰到任何實心盒。

只靠 Recast 的「依半徑退開」做不到，有兩個缺口：

- **凸角**：格子近似在斜方向退得不夠。退 2 格時離角只有約 1.41 格，身體 0.25 m、格 0.125 m 時差約 0.07 m。
- **斜對角的兩級台階**：四格排成田字，高 4.0、4.5、4.5、5.0 時，上下左右都只差一級，Recast 視為相連、完全不退（`RecastArea.cpp:69-87`）；站在 4.0 的角落，斜對角的 5.0 已經在身體半徑內。town 就有這種地方。

所以工具在 Recast 退完之後加一步：**逐格用原始盒子檢查**「身體站在這格的任何位置，抬高一個台階後會不會碰到實心」，會就剔除。輪廓不做簡化（`maxSimplificationError` 設 0），面的邊界就是格子的邊界，不會往牆偏。片數若因此太多，由第 2 批的數字決定要不要放寬；放寬時同時多退相同的量。

不在保證裡的：scene 物件（門、靶子、撤離點）、其他身體。這些由遊戲處理。

**作者負責**：地面不在 voxel 裡時用 `solids` 補上；門洞框起來並取名；地圖改了要重烘（`verify-nav` 會指出過期）。

**Module 的形狀照最接近的 `voxel_map`**：`library_only`、嚴格的 parser、asset loader、純函式，只連 Base、Math、Asset、Json。不碰 World、不碰時鐘、不連 `voxel_map`（所以地圖不是 voxel 的遊戲也能用，只要有工具寫出同樣的資料）。

比過的其他位置：

- **遊戲啟動時才烘**（U4 的 C）：使用者已排除。
- **掛在資產處理（asset processing）上，像 cvtt**：它是「一項進、一項出、同類型換格式」（`asset.zh-Hant.md` 第 10 節）；這裡是地圖加設定加身體，產出新的類型，不合。

## 4. 資料

### 4.1 作者寫的

身體表 `games/object_fps_pvp/maps-src/nav_bodies.json`，一個遊戲一份：

```json
{ "version": 1, "bodies": [
  { "name": "human", "radius": 0.25, "height": 1.8, "max_step": 0.5 } ] }
```

每張圖的設定 `maps-src/<地圖>.nav.json`：

```json
{ "version": 1,
  "bodies": ["human"],
  "voxel": { "size": 0.125, "height": 0.0625 },
  "solids": [ { "min": [0, -1, 0], "max": [20, 0, 20] } ],
  "links": [
    { "name": "east_door.shut",  "min": [14, 0, 3.95], "max": [15, 2.1, 4.05], "open": true },
    { "name": "east_door.ajar",  "min": [13.95, 0, 3], "max": [14.05, 2.1, 4], "open": true } ] }
```

| 欄位 | 意思 |
|---|---|
| `max_step` | 一步能跨上、跨下的高度（公尺） |
| `voxel` | 烘焙的解析度。實心盒要對齊格線，沒有對齊就回錯（修訂 1） |
| `solids` | 地圖以外的實心盒（公尺，世界座標）。用途是遊戲自己畫的地面，也可以放不會動的 scene 物件 |
| `links` | 連接（第 3 批才有）。盒子寫**擋住時占的體積**，例如關著的門板；身體的半徑由工具加，作者不必算。不必對齊格線：往外取整，只會多擋（修訂 1） |

- **身體的大小會不會寫兩份？** 角色自己的大小在 `character.json`，這裡是烘焙用的等級，意思不同：一個等級給所有「不大於它」的角色用。照 DOOM 3：載入時檢查身體不大於尋路資料的盒子，不合就報錯（`doom3-files/neo/game/ai/AI.cpp:1276`、`:1303`）。
- **台階高只寫這一份**。移動程式從尋路資料拿，也是 DOOM 3 的做法（`AI.cpp:1306-1307` `SetMaxStepHeight`）。
- `solids` 和遊戲檔的 `floor`、`width`、`depth` 是兩份。工具不能讀遊戲的格式，所以由遊戲的測試比對（第 1 批）：有 `floor` 的地圖，設定裡要有頂面等高、範圍相同的盒子。

### 4.2 工具寫的：`gyo.nav_mesh`

一張圖、一種身體一份：索引 `nav.json`，加上每塊一檔 `tiles/t_<x>_<z>_<雜湊>.json`。

| 欄位 | 內容 |
|---|---|
| `format`、`version` | `gyo.nav_mesh`；版本不符就拒絕，訊息寫出兩個版本並提示重烘 |
| `map_sha256`、`settings_sha256` | 地圖索引 `map.json` 的雜湊（它列了每個 region 的雜湊，等於綁住整張圖）；設定與身體表的雜湊 |
| `build_version` | 工具的版本字串 |
| `body` | 名字、半徑、高、`max_step` |
| `unit` | 水平與垂直各幾公尺；所有座標都是整數，世界座標＝整數×單位 |
| `links` | 名字、預設開或關 |
| `tiles` | 位置、檔名、雜湊 |

每塊：

| 欄位 | 內容 |
|---|---|
| `vertices` | 整數座標（Y 向上，和地圖同一個世界座標） |
| `polygons` | 凸多邊形：頂點、每條邊的鄰居、屬於哪些連接（可以沒有，也可以不只一個） |
| `heights` | 每個多邊形裡面的高度三角形；有自己的、較細的整數單位 |
| `seams` | 和隔壁塊相接的邊：對方的塊、多邊形、重疊的那一段 |

- **為什麼多邊形之外還要高度三角形**：Recast 簡化輪廓時不看高度，一片多邊形可以蓋過好幾級台階，光靠頂點內插，高度會差很多。Recast 為此另外產一份細的三角形（`rcBuildPolyMeshDetail`）。Godot 直接拿細三角形當尋路的多邊形（`nav_mesh_generator_3d.cpp:526-558`），片數較多；這裡分開存，尋路用大片、高度用細片。
- **高度三角形要整理過才寫檔**：Recast 給的點不在格線上（邊上是任意小數，`RecastMeshDetail.cpp:702-709`；內部刻意抖動，`:843-845`），高度還多加了一格（`:1314`）。工具扣掉那一格、取整到水平格的 1/16，丟掉面積變成 0 的三角形。Module 驗證面積大於 0、點不超出多邊形一個單位；查高度時落在縫裡就取最近的三角形。
- **分塊**：跟著地圖的 region（8×8 個 chunk；Kiriyu 是 64 m 見方）。理由有兩個：Recast 一次處理的頂點不到 65,534 個（`RecastMesh.cpp:1014`）；以後改一小塊地圖只要重烘那一塊和旁邊。
- **接縫由工具算好寫明**，Module 只驗證兩邊對得上。Godot 是執行時用距離容差去湊（`nav_map_builder_3d.cpp:190-253`，預設 0.25 m），湊錯了不會有人知道。
- **多種身體**：每種各一份。大的可以代替小的，代價是窄的地方過不去。

**格式分三次長成**：第 1 批 v1（單塊，沒有 `heights`、`seams`、`links`），第 2 批 v2 加 `heights` 與 `seams`，第 3 批 v3 加 `links`。每次只收最新版。這份資料隨時可以重烘，所以不做舊版相容。

**這三批不把遊戲用的尋路資料放進 repo**，只放設定。工具的測試在跑的時候現烘。等遊戲真的載入（M3）才決定放進 repo 還是建置時烘；biome 一張圖的地圖資料就有一萬多行。

唯一的例外是一份測試用的 pvp_arena 資料（幾十片），放在 `tests/object_fps_pvp/world/fixtures/nav/`。這樣遊戲的測試不必依賴工具，沒選工具時照樣能跑。過期由兩邊看住：遊戲的測試比對地圖的雜湊；工具的測試對它跑 `verify-nav`（雜湊、設定、工具版本）。

### 4.3 檔案放哪

- Module：`engine/modules/navigation/`、測試 `tests/common/navigation/`、規格 `docs/architecture/target/v2/navigation.zh-Hant.md`。
- Plugin：`plugins/recast/`，`config/plugins.csv` 一列（`library_only`、預設不選）。沒選到就不下載、不建。
- 建置層：現在工具沒有辦法要求一個 `library_only` 的 Plugin（`GyoUnitRegistry.cmake:222-223` 會直接報錯；沒人要求的 Plugin 不會加進建置，`GyoBuild.cmake`）。第 1 批加一個小函式，讓工具登記它要的 Plugin。
- 工具：`tools/voxel_map_editor/src/NavBake.cpp`，操作表加 `bake-nav`、`verify-nav`。

## 5. 公開介面草案

```cpp
namespace GYO::Engine::Navigation {

enum class NavigationErrorCode : std::uint8_t {
    InvalidNavMesh,    // the index breaks its contract (an unsupported version included)
    InvalidNavTile,    // a tile breaks its contract
    InvalidQuery,      // a coordinate or an option is not a finite, allowed value
    StartNotWalkable,  // no walkable point within reach of the start
    GoalNotWalkable,   // the same for the goal
};

// A mesh ready to be asked; immutable, so any number of threads may ask it.
class NavMesh final {
public:
    [[nodiscard]] static NavigationResult<NavMesh> Build(const NavMeshDocument&, std::span<const NavTileDocument* const>);
    [[nodiscard]] const NavBody& Body() const;             // radius, height, maxStep
    [[nodiscard]] std::string_view MapSha256() const;
    [[nodiscard]] std::optional<LinkId> FindLink(std::string_view name) const;
};

// How far a given point may be from the walkable surface; metres. The default asks for a point on the surface.
struct SearchReach final { float horizontal = 0.0F; float vertical = 0.0F; };

// extraCost: metres, >= 0. A link listed twice, or one of another mesh, is InvalidQuery.
struct LinkState final { LinkId link; bool open; float extraCost; };

struct PathOptions final {
    SearchReach reach;
    std::span<const LinkState> links;   // links not listed keep the data's default
    std::uint32_t maxPolygons = 0;      // 0: no limit
};

enum class PathEnd : std::uint8_t { Goal, NearestReachable, SearchLimit };

// The path enters link on its way to points[point].
struct LinkCrossing final { LinkId link; std::uint32_t point; };

struct Path final {
    std::vector<Math::Vec3> points;       // start first
    std::vector<LinkCrossing> crossings;  // in the order of the path
    float length = 0.0F;
    PathEnd end = PathEnd::Goal;
};

// Working memory of a search, reused between calls; one per thread.
class PathSearch;

[[nodiscard]] NavigationResult<std::optional<Math::Vec3>> NearestPoint(const NavMesh&, Math::Vec3, SearchReach,
                                                                       std::span<const LinkState> = {});
[[nodiscard]] NavigationResult<Path> FindPath(const NavMesh&, PathSearch&, Math::Vec3 start, Math::Vec3 goal,
                                              const PathOptions&);
}
```

詞彙只有路徑、可走點、連接、身體；沒有 Recast、怪物、玩家。

### 5.1 各種情形怎麼回

| 情形 | 回什麼 |
|---|---|
| 走得到 | `end = Goal` |
| 走不到（被隔開、連接關著） | `end = NearestReachable`，路徑走到「走得到的範圍裡離終點最近的點」 |
| 找到上限就停 | `end = SearchLimit`，路徑走到目前最接近的點 |
| 起點或終點附近沒有可走面 | 錯誤 `StartNotWalkable`／`GoalNotWalkable` |
| 座標是 NaN、範圍是負的、連接重複或不屬於這份資料 | 錯誤 `InvalidQuery` |
| 起點或終點在關著的連接裡（門關上時正好站在門邊） | 改用範圍內最近的、開著的可走點；門板在正中間，所以會落在自己這一側。範圍內沒有才是錯誤 |
| 資料版本不符、格式錯 | 讀檔時錯誤 `InvalidNavMesh`／`InvalidNavTile` |
| 資料和地圖不是同一版 | Module 不知道地圖，只給 `MapSha256()`；工具的 `verify-nav` 與遊戲載入時比對 |

- **走不到不是錯誤**：它是正常的答案，遊戲可能要讓怪物走到門前等。Godot 也改走到最近點，但查詢的結果沒有說（`nav_mesh_queries_3d.cpp:401-412`；要另外問 `NavigationAgent3D::is_target_reachable`）；DOOM 3 只回失敗，沒有替代的點（`AI.cpp:1392-1417`）。這裡兩樣都給。
- 起點不在可走面用錯誤，是因為連「從哪裡開始」都答不出來；`reach` 由呼叫的人給，Module 不猜。

### 5.2 找路的做法

- 多邊形 A*：進入下一片的點取「邊上離上一個點最近的點」（同 Godot，`nav_mesh_queries_3d.cpp:293`），估計值用直線距離。這是業界通用的近似，路徑不保證是數學上最短。測試量它和基準（第 8 節的停止條件）的差，寫進 PR。
- 拉直：標準的 funnel。
- 決定性：平手時依多邊形編號；`double` 計算，只用加減乘除、開根號與比較（同 `physics_3d` 的規則）。
- 最近可走點：只看 `reach` 碰到的塊，塊內逐片找。Godot 是整張圖逐片找（`:237-277`）。塊內要不要再加索引由第 2 批的數字決定。
- 路徑的高度是近似值；貼地由遊戲的物理負責。

### 5.3 連接（門）

烘焙時，身體會碰到連接的盒子的那些格子，標成那個連接，切成獨立的多邊形（和第 3 節剔除格子用同一個檢查，只是改成做記號）。所以身體大的，切出來的範圍自然比較大。

- 會轉開的門有兩個盒子：關著時的門板、打開後的門板，各一個連接。遊戲給相反的狀態：門關著時 `shut` 不能走、`ajar` 可以走；門打開時反過來。
- 兩個盒子靠近鉸鏈的地方會重疊，所以一片可以屬於不只一個連接；全部都開著才走得過去，代價相加。
- Recast 一塊最多分得出 63 種區域，一塊裡連接的組合超過時工具回錯。

查詢時：

- 關著 → 那幾片不能走，也不會被當成最近可走點。
- 開著、或「能開門但要花時間」 → 用 `extraCost` 表示，A* 自己比較繞路划不划算。

狀態**每次查詢帶進來**，不存在 `NavMesh` 裡。會開門的和不會開門的可以同時問同一份資料；關門不必改資料。DOOM 3 用每隻怪物自己的 `travelFlags`（`AI.cpp:286`、`:1413-1415`），也是查詢時帶入。Godot 的連接開關要重建整張圖的連接（`nav_link_3d.cpp:55-60`）。

### 5.4 遊戲怎麼用（示意，屬於 M3）

門的狀態在 Match 的 `DoorState`；遊戲把它換成 `LinkState` 清單，每隻怪物隔一段時間問一次。多久問一次、一個 tick 問幾隻、要不要放到 worker，都是遊戲決定。Module 是純函式，兩種都可以。

## 6. 參考的實作

| | Godot（`94fc09c62`） | DOOM 3 | 這裡 |
|---|---|---|---|
| 烘焙 | Recast（`nav_mesh_generator_3d.cpp:410-526`） | 自己的 AAS，本體不在本機 | Recast，只在工具 |
| 查詢 | 自己寫 A*＋funnel（`nav_mesh_queries_3d.cpp:319`、`:735`），沒有用 Detour | 呼叫 AAS | 自己寫，形狀照 Godot |
| 身體大小 | 烘焙參數，執行時不檢查 | 載入時檢查，台階高交給移動 | 照 DOOM 3 |
| 接縫 | 執行時用容差湊 | — | 工具寫明 |
| 走不到 | 走到最近點，不說 | 回失敗 | 走到最近點，並標示 |

只讀了本機有的原始碼。Unreal、Unity 的尋路本體與 Detour 不在本機，沒有讀，不引用。DOOM 3 是 GPL，只看做法、不抄程式。

## 7. 不做的，和以後要加時介面會不會破

| 不做 | 以後加的話 |
|---|---|
| 飛行的三維尋路 | 另一種資料與另一組函式；現有的不動 |
| 群體避讓 | 屬於移動，吃 `Path` 的輸出；介面不動 |
| 執行期重烘（可破壞的地形） | 要把 Recast 帶進執行期，違反 P1，得先問使用者；資料分塊，換一塊的路留著 |
| 跳躍、跳下、梯子 | 也是「連接」：資料多一種，`Path.crossings` 已經會告訴遊戲走到哪個連接。格式版本加一，函式不變 |
| 不同地面不同代價（水、草） | 多邊形加一個類別欄位，`PathOptions` 加一個清單；都是追加 |
| 編輯器裡顯示可走面、存檔時自動重烘 | 第 11 節的待開卡 |

## 8. 分批

每批一個 PR，各自能合併、能驗。模型／檔位：實作 Opus／high（上段）；設計審查 Opus／high；純淨 Code Review Fable／high（Engine 的機構）；改判定的檢證 Opus／high。

### 第 1 批：在練習圖上從頭走到尾

- **做**：Recast Plugin，與讓工具要求它的建置函式；`gyo.nav_mesh` v1；Module 的讀檔、最近可走點、找路；`bake-nav`、`verify-nav`；pvp_arena 的設定；規格文件。只有單塊、一種身體 `human`、沒有連接；一張圖超過一塊時，工具明白回錯。
- **驗證**：
  - Module：讀檔規則逐條的拒絕表；手寫的小資料（L 形、有洞、兩個島）上的路徑、最近點、三種 `end`、每個錯誤碼。
  - 工具：烘出的面不超出「照盒子直接算的可站面」，少掉的只在離實心或邊緣一格以內；設定或地圖改一個字，`verify-nav` 就說過期。
  - 建置：只選這個工具、不給 `GYO_PLUGINS` 時，configure 找得到 Recast；都不選時不下載。
  - **掃掠**：固定種子抽 1,000 對起點終點，用 `physics_3d` 沿路徑檢查身體沒有碰到盒子。除了 pvp_arena，另加兩張小圖：凸角、斜對角兩級台階。
  - **走完**：遊戲的測試開真的 Match World，用現在的玩家，依路徑送輸入，從 (5, 0, 10) 繞過柱子走到 (15, 0, 10)。讀的是第 4.2 節那份測試資料，不依賴工具。
  - `solids` 和遊戲檔的 `floor`、`width`、`depth` 相符。
- **行數**：約 2,600（Plugin 250、Module 750、工具 400、測試 800、突變表 150、建置與規格 250）。超過 2,000，**不拆**：拆成「先 Plugin」或「先 Module」，前半都沒有能從頭走到尾的驗證。

### 第 2 批：大圖

**2026-12-24 起以第 2 批的宣告（冷庫 `docs/architecture/target/v2/navigation-2-declaration.zh-Hant.md`）為準**（還沒核准；和下面不同的地方列在它的第 3 節）。

- **做**：分塊與接縫、高度三角形（v2）；多種身體；biome、town、Kiriyu 250 m 的設定；`VoxelMapDocument` 加 `textSha256`（region 已經有，讓遊戲比對地圖版本）；量測；相連的格是否都有共用的邊，改成逐邊檢查，並量現在會繞遠多少（規格第 4.3 節；同一個 region 裡面斷開也一起查）；〈後續小事〉shell #497 的 (1)(2)(6)（第 11 節）。
- **驗證**：town 照正常分 4 塊，和測試裡整張當一塊烘的相比（塊的大小只在烘焙函式的參數，不開放給作者）：走不走得到的答案相同，長度的差寫進 PR；接縫兩邊對稱；biome 與 town 掃掠；路徑的高度和腳下實際的面相差不超過一個台階；Kiriyu 四個出生點互通；最大一塊的比例和第 2.3 節的估計相差不超過 3 個百分點，超過就查原因。
- **驗收數字**（第 1 批量到的，2026-12-23；1,000 對起訖點，種子 23，垂直範圍 0.5 m）：
  - 走得到的對數不低於 biome 699、town 870。高度三角形應該讓它們變多。
  - pvp_arena 的路徑：最長是基準的 1.12 倍，超過 1.1 倍的不多於 0.7%。
  - 新量一項：改用 monotone 的那一塊，路徑變長多少（第 1 批整張 town 改用時，兩種都走得到的 416 對有 33% 長了 10% 以上）。
- **行數**：約 1,800。

### 第 3 批：連接

**2026-12-26 起以[第 3 批的宣告](navigation-3-declaration.zh-Hant.md)為準：延後**（使用者，`v8-arch-gyo2-navigation-3-deferred`）。

- **做**：設定與資料的 `links`（v3）；查詢時的開關與額外代價；遊戲的測試檢查「scene 的門若落在可走面上，設定裡要有對應的連接」。
- **驗證**：測試專用的兩房一門小圖，半徑 0.25 與 0.4 各一次：開著走門而且避開打開的門板、關著繞路、沒有別的路時停在門前並標示、代價大到繞路划算時改繞路、門關上時站在門邊的起點。
- **行數**：約 1,000。
- 現在沒有地圖用得到（第 2.2 節）。仍排進來，因為「可開關的連接」是 U4-A 的一部分，而且 M3 要接門。主會話可以把它排到 M3 開卡前。

### 突變

每批把下面的條款寫進清單，另加改動行自動產生的，照 `card-flow.zh-Hant.md` 第 4.3 節。

| 批 | 條款 |
|---|---|
| 1 | 版本不符要拒絕；多邊形要凸；鄰居要互相指；走不到要標 `NearestReachable`；到上限要標 `SearchLimit`；起點超出 `reach` 要回錯；身體會碰到實心的格子要剔除；台階高有用到；沒有對齊格線的盒子要拒絕（修訂 1） |
| 2 | 接縫兩邊要對稱；接縫高差不超過台階；高度取自細三角形；雜湊對不上要拒絕 |
| 3 | 關著的連接不能走、也不能當最近點；屬於兩個連接時要都開著；沒列出的連接用預設；額外代價有加上 |

### 停止條件（碰到就停下回報）

- 剔除會碰到的格子之後，掃掠測試仍有碰撞。
- pvp_arena 或 biome 上，路徑比基準長 10% 以上的，超過抽樣的 5%。基準是細格子上的最短路，再把看得到的點之間拉直。
- Recast 在三個平台之一建不起來，或警告關不掉而要改它的原始碼。
- 任一批的行數超過估計的 1.5 倍。
- 需要讓 Module 連到 World、`voxel_map` 或 Recast 才做得下去。
- 需要改 `StepBody`、`Doors` 或 scene 的格式（那是 M2／M3 的事）。

## 9. 效能：先量什麼

不先訂目標。第 2 批在 `Kiriyu_Extraction_250m`、兩種身體上量，數字與指令寫進 PR，供 M3 決定每 tick 問幾隻。

| 量什麼 | 怎麼量 |
|---|---|
| 烘焙時間、檔案大小 | 工具跑完印出，分每塊與總計 |
| 載入時間、常駐記憶體、多邊形數 | 量測程式；讀檔與 `Build` 分開 |
| 找路 | 固定種子抽 10,000 對，依直線距離分 0～20、20～80、80 m 以上三組，各記 p50、p95、最大；同時記看過幾片多邊形、路徑長度 |
| 走不到的查詢 | 另外一組：會把走得到的範圍找完，是最壞情形 |
| 最近可走點 | 同樣的分布 |
| 每 tick 能問幾次 | 用上面的 p95 換算（一個 tick 是 1/64 秒） |

- 先在 Mac 的 release 建置量，Linux 由主會話排程。單執行緒、不用 GPU、幾分鐘內，不影響使用電腦。
- 走不到的查詢若太慢，現成的手段是 `maxPolygons`；要不要另存「相連區域編號」讓它立刻回答，看數字。

## 10. 要使用者決定的

### Q1 在地面走的怪物，一步能跨多高？

前提：**作者能處理**，是遊戲的規則；Engine 只收一個數字。要先定，因為它決定大圖烘出來有沒有用，以及要不要先做跳躍連接。

- **A　怪物 0.5 m（一格），玩家不變。建議。** Kiriyu 有 94～95% 相通。做法是走路的程式 `StepBody` 多收一個台階高：怪物從尋路資料拿 0.5 m，玩家是 0，仍是同一個程式（合 U1′-A），在怪物的大腦卡 M2 做。代價：同一級台階，怪物走上去、玩家要跳。
- **B　跨不過，用跳的。** 和玩家一致。代價：Kiriyu 碎成約 330～630 塊，要先做跳躍連接，怪物也要會跳，第一隻會動的怪物往後延。
- **C　改地圖，台階改成半格。** 地圖格式放得下半格。代價：Kiriyu 三張要大改，而且仍要能跨 0.25 m。
- **D　玩家和怪物都能跨 0.5 m。** 規則一致，走樓梯不用跳。代價：改變玩家的手感，矮牆不再擋人，玩過的地圖要重看；還要處理預測、回滾與畫面的平滑。

A 和 D 烘出來的資料一樣，所以先選 A，以後要改成 D 不必重做尋路。

### Q2 可以在建置時下載 Recast 嗎？

前提：P1 已選 Recast，這裡只問取得方式。

- **A　從官方取得，釘住版本。建議。** `github.com/recastnavigation/recastnavigation`，v1.6.0（commit `6dc1667f580357e8a2154c28b7867bea7e8ad3a7`，2023-05-21，目前最新的正式版，和 Godot 用的同一個）。授權 Zlib，可商用。整包原始碼約 3.8 MB，只編其中的 `Recast/`（約 0.3 MB）。釘住 SHA-256，和 cvtt 相同的做法。代價：CI 每次都會多一個下載點（CI 選全部的 Plugin），和 cvtt 相同；玩家的產品不會帶到它。
- **B　把 `Recast/` 的原始檔（11 個 `.cpp`、3 個標頭）放進 repo。** 不必連網，CI 少一個會失敗的下載點。代價：和現有的第三方程式庫取得方式不同（cvtt、mikktspace 都是建置時下載並釘住），升版要自己搬檔。

### 自己判的

| 題 | 判法 | 理由 |
|---|---|---|
| 走不到時回什麼 | 最近點＋標示 | 契約：結果不能讓呼叫的人誤會 |
| 門的做法 | 可以關的面，狀態由查詢帶入 | 第 2.2 節 (e)、第 5.3 節 |
| 地面平面怎麼給工具 | 設定的 `solids` | 工具不能讀遊戲的格式（AGENTS §1 的 7）；把地板畫進地圖會改到遊戲的牆與內容比對 |
| 身體烘幾種 | 資料決定，不用改程式；第 2 批先用半徑 0.25 與 0.5 量 | 真正要哪幾種由 M1 定 |
| 放新 Module 還是併進 `voxel_map` | 新的 | `voxel_map` 的契約是讀圖與驗證；尋路不該綁 voxel（第 3 節） |

## 11. 後續小事與待開卡

〈後續小事〉（`rebuild-batch-plan.zh-Hant.md`）裡，觸發條件碰到這張卡的：

| 列 | 判定 |
|---|---|
| shell #497 的 (1) `cells` 多算、(2) `sub` 模式的必填、(6) `kind` 寫兩份（「下一次動 `tools/voxel_map_editor/src/`」） | 第 2 批做，獨立的 commit；(1) 先寫會失敗的測試。第 1 批保持小，不做 |
| `voxel_map_editor` 突變的 `expect` 只指到案例名 | 新加的條目指到斷言；舊的不改，留在那一列（會改到帶 `guards` 的條目，另批處理較清楚） |
| 工具 T2 #490 的 (1)(2)（重新烘焙） | 不做：不動 `RebakeChunks` |
| shell #497 待開卡 (1)（`Main.cpp`） | 不做：新命令只加在操作表 |

待開卡：

| 項目 | 觸發條件 |
|---|---|
| 怪物的移動能跨一個台階（Q1 選 A 時） | 併入怪物的大腦卡 M2，開卡時 |
| 遊戲接尋路：載入、身體檢查、地圖版本比對、門的狀態、資料放 repo 還是建置時烘 | M3；第 2、3 批合併後 |
| 編輯器顯示可走面、存檔時重烘改到的塊 | 本卡第 2 批合併後 |
| 跳躍、跳下的連接 | 第 3 批合併後，且有地圖或怪物需要時（Q1 選 B 則提前到第 2 批之後） |

## 12. 敵對式檢查

Opus／high 一人，只給這份宣告與原始要求，2026-12-23。blocker 1、should 6、nit 5；全部查證後採納。

| # | 等級 | 發現 | 處置 |
|---|---|---|---|
| 1 | blocker | 斜對角兩級台階時 Recast 完全不退，「不會撞到地圖」不成立，多退幾格也補不起來 | 第 3 節改成逐格用原始盒子檢查並剔除；第 1 批就加這種小圖；停止條件跟著改。重量連通率：仍是 94～95%（`walkable4.txt`） |
| 2 | should | 連接的盒子沒算身體半徑，也沒處理打開後的門板；站在門邊時門關上沒寫 | 第 4.1、5.1、5.3 節：盒子寫擋住時的體積，半徑由工具加；會轉開的門用兩個連接；一片可以屬於多個連接 |
| 3 | should | 工具無法要求 `library_only` 的 Plugin | 第 4.3 節與第 1 批加建置函式與 configure 檢查 |
| 4 | should | Q2-A 寫「只有建工具時才下載」不實 | 改寫，B 的好處也補上 |
| 5 | should | 遊戲的測試會依賴工具與 Recast | 第 4.2 節：放一份測試用的小資料，兩邊各看住一種過期 |
| 6 | should | 高度三角形不在格線上，直接取整會被自己的驗證拒絕 | 第 4.2 節：較細的單位、扣掉多加的一格、丟掉退化的三角形，並寫明驗證規則 |
| 7 | should | Q1 漏了「玩家也能跨」 | 加 D；A 補上 `StepBody` 的做法與代價 |
| 8 | nit | `solids` 的比對沒排進任何一批 | 第 1 批 |
| 9 | nit | 沒寫輪廓簡化的誤差 | 設 0（第 3 節） |
| 10 | nit | 路徑長度的基準沒定 | 拉直後的格子最短路 |
| 11 | nit | biome 只有一塊，切不出多塊 | 改用 town |
| 12 | nit | 介面的預設值、重複的連接、出處、Godot 的補充 | 都補上 |
