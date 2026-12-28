<!-- spec -->
# 傳送門（`engine/modules/portal`）

更新：2026-12-27（新頁，`v8-arch-gyo2-portal-modules`）。由來：[宣告](portal-declaration.zh-Hant.md)第 4.1 節（2026-12-26 動工前核准）、[研究](research/portals-research.zh-Hant.md)。**Design Invariants 的文字：使用者 2026-12-27 合併前核准**（原話「轉給主會話，四組都照建議」，其中的 Q3-A；經主會話轉達）。

Owner：架構。程式：`engine/modules/portal/`（`GYO::Engine::Portal`，target `GYO::Portal`，登記單位 `PortalModule`，預設不帶）。行為測試：`tests/common/portal/`。從門裡看到另一邊的畫面是另一個 Module：[portal-view.zh-Hant.md](portal-view.zh-Hant.md)。

## 一個例子

試驗場上有一個小箱子，正面有門洞；200 m 外有一間大房間，也有一個同樣大小的門洞。作者在兩個門洞各放一個 `Portal`，`other` 互指。

```text
玩家的身體中心這一步從 a 走到 b
└─ Crosses(箱子的門洞, a, b)
   ├─ nullopt        沒有穿過，照常
   └─ 有值           穿過了
      ├─ 位置        Passage::Emerge(腳)     落在房間的門洞前面
      ├─ 速度        Passage::Vector(速度)   往裡走變成往外走，快慢不變
      └─ 面向        yaw + Passage::Yaw()
```

- **用中心問，再換腳的位置**：門洞底邊也是邊界，腳正好踩在上面，差 0.1 mm 就可能判成沒穿過。在門的哪一側和高度無關，所以中心穿過了，腳用同一個換算就對。
- **`Emerge` 與 `Point`**：真的穿過去的東西（身體、子彈的下一段起點）用 `Emerge`；只是從門洞看過去或感覺到的位置（相機、受傷的方向）用 `Point`。`Emerge` 會把還沒穿過的點也推到門前，所以先問 `Crosses`。

Module 只回答「有沒有穿過」和「出來在哪裡」。什麼時候問、穿過之後改身體的哪些欄位，是遊戲決定。

## 1. 位置與依賴

```text
GYO::Transform ◄── GYO::Portal     Match 與 Client 都用
```

沒有相機、沒有渲染、沒有 System，所以不畫圖的 World 也能帶。Bevy 沒有這個 Module，門的算式寫在各個遊戲裡；GYO 的走路、子彈、畫面三件事要用同一個換算，所以放在 Engine（宣告第 2 節 (c)）。

## 2. 作者放什麼

- `Portal{ other, width, height }`，放在有 `Transform` 的實體上。原點是門洞底邊的中點，+Z 朝外，也就是人走進來的那一側。
- 門洞要直立（只繞 +Y 轉）、不縮放、沒有父實體。`Transform` 就是它在 World 裡的位置，判定不讀 `GlobalTransform`。
- 兩扇門要一樣大。通常互指，但不強制：可以做成只能單向通過。
- 資料寫錯不會中止程式：`PassageFrom` 用 `Result` 說出原因和是哪一個實體，要不要停下由作者決定。
- **兩端要得到同一個位置時，兩扇門的 `Transform` 在兩端要逐位相同。** 場地檔如果寫角度，由各端自己用 sin／cos 算成四元數，最後一位可能不同（[math.md](../../math.md)），穿過後的位置就跟著不同。這是作者的義務，Module 看不到另一端。

## 3. 換算

把點換成「相對於這扇門」，繞 +Y 轉半圈（往裡變成往外），再接到另一扇門上。兩扇門相距很遠時，先減掉原點再轉，不會因為座標大而失準。

- 半圈是精確的四元數 `(0, 1, 0, 0)`。給定同樣的兩個 `Opening`，點與方向的換算不用任何平台的數學函式，每台機器結果逐位相同。
- `Yaw()` 用到 `atan2`，不同平台的最後一位可能不同；半圈時可能是 π，也可能是 −π（兩扇門同向就是半圈）。所以比對兩端的角度時，先把差值繞回一圈內，再看容許的誤差。
- `Rotation` 不會重新變成單位長。長期保存旋轉、又反覆穿過的東西，由它自己處理。

## Design Invariants

<a id="pt-1"></a>
**PT-1 職責。** 登記 `Portal`，並提供 `Portal.hpp` 的純函式；沒有 System，不改任何實體（這一句靠審查）。只依賴 core、ecs、orchestration 與 `transform`。守衛：`portal.module`「a World's portal leads to its other…」、`gyo_expect_links(gyo_portal …)`。

<a id="pt-2"></a>
**PT-2 同一個換算。** 點、方向、旋轉、yaw 都是「解開這扇門的轉向 → 半圈 → 加上另一扇門的轉向」。去了再回來，回到原處（浮點誤差內）。`Emerge` 的結果一定在另一扇門的正面或平面上，所以剛出來的東西不會卡在門的背面。守衛：`portal.module` 換算、來回、`Emerge` 三案，突變 `pt-turn-*`、`pt-emerge-*`。

<a id="pt-3"></a>
**PT-3 穿過。** `Crosses` 只看這一段路和門洞的平面在哪裡相交：起點在正面或平面上、終點在背面、交點在門洞的邊界內（含邊，浮點誤差內）。所以走多快都不會漏；停在平面上不算穿過，下一步往裡走才算，只算一次；從背面進不來。射線用同一套條件（`NearestPortal`），距離是 World 的單位，射程可以是無限大。守衛：`portal.module` 穿過、停在平面、連續走路、射線四案，突變 `pt-cross-*`、`pt-ray-*`。

<a id="pt-4"></a>
**PT-4 寫錯的門。** 尺寸不是正的有限值、位置不是有限值、傾斜、縮放、有父實體是 `InvalidPortal`；`other` 不是另一扇沒有父實體的門是 `NoOther`；兩扇門大小不同是 `SizesDiffer`。`PassageFrom` 的錯誤在 `detail` 寫出是哪一個實體。都用 `Result` 回報，不用 Assert：值來自場地資料。守衛：`portal.module` 兩個拒絕的案例，突變 `pt-refuse-*`。

### 已知限制

- **另一邊的剔除不縮到門洞的大小**（使用者 2026-12-27 決定這一輪不做，同一次核准的 Q2-A）。這是看門的相機（`portal_view`）的限制，不影響這個 Module 的換算與判定。門只佔畫面一角時，還是會把那台相機看得到的地形區塊全部送去畫；畫面正確，只是多花頂點。原因：`visibility` 只用相機自己的矩陣做視錐，要縮就得多一個公開介面。等有區塊很多的大地圖時再設計。

### Replacement Criteria

- **RC-PT1**：有產品要傾斜的門（地板上的洞）。`Yaw()` 與「身體只有 yaw」的前提都不再成立。
- **RC-PT2**：兩扇門要不同大小（穿過就變大或變小）。換算要帶縮放。
