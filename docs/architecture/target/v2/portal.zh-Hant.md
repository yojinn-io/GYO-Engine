# 傳送門（`engine/modules/portal`）

更新：2026-12-26（新頁，`v8-arch-gyo2-portal-modules`）。由來：[宣告](portal-declaration.zh-Hant.md)第 4.1 節（2026-12-26 動工前核准）、[研究](research/portals-research.zh-Hant.md)。**Design Invariants 的文字是暫定，合併前要使用者核准。**

Owner：架構。程式：`engine/modules/portal/`（`GYO::Engine::Portal`，target `GYO::Portal`，登記單位 `PortalModule`，預設不帶）。行為測試：`tests/common/portal/`。從門裡看到另一邊的畫面是另一個 Module（`portal_view`），不在這一頁。

## 一個例子

試驗場上有一個小箱子，正面有門洞；200 m 外有一間大房間，也有一個同樣大小的門洞。作者在兩個門洞各放一個 `Portal`，`other` 互指。

```text
玩家這一步從 a 走到 b
└─ Crosses(箱子的門洞, a, b)
   ├─ nullopt        沒有穿過，照常
   └─ 有值           穿過了
      ├─ 位置        Passage::Emerge(b)      落在房間的門洞前面
      ├─ 速度        Passage::Vector(速度)   往裡走變成往外走，快慢不變
      └─ 面向        yaw + Passage::Yaw()
```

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
- 資料寫錯不會中止程式：`PassageFrom` 用 `Result` 說出原因，要不要停下由作者決定。

## 3. 換算

把點換成「相對於這扇門」，繞 +Y 轉半圈（往裡變成往外），再接到另一扇門上。兩扇門相距很遠時，先減掉原點再轉，不會因為座標大而失準。

- 半圈是精確的四元數 `(0, 1, 0, 0)`。點與方向的換算只有加減乘，不用三角函數。
- `Yaw()` 用到 `atan2`，不同平台的最後一位可能不同。把它存進會比對的狀態時，容許的誤差要由使用它的一方決定，做法和其他用三角函數的狀態相同。

## Design Invariants（暫定）

<a id="pt-1"></a>
**PT-1 職責。** 登記 `Portal`，並提供 `Portal.hpp` 的純函式；沒有 System，不改任何實體。只依賴 core、ecs、orchestration 與 `transform`。守衛：`portal.module`「a World's portal leads to its other…」、`gyo_expect_links(gyo_portal …)`。

<a id="pt-2"></a>
**PT-2 同一個換算。** 點、方向、旋轉、yaw 都是「解開這扇門的轉向 → 半圈 → 加上另一扇門的轉向」。去了再回來，回到原處（浮點誤差內）。`Emerge` 的結果一定在另一扇門的正面或平面上，所以剛出來的東西不會卡在門的背面。守衛：`portal.module` 換算、來回、`Emerge` 三案，突變 `pt-turn-*`、`pt-emerge-*`。

<a id="pt-3"></a>
**PT-3 穿過。** `Crosses` 只看這一段路和門洞的平面在哪裡相交：起點在正面或平面上、終點在背面、交點在門洞的邊界內（含邊）。所以走多快都不會漏；停在平面上不算穿過，下一步往裡走才算，只算一次；從背面進不來。射線用同一個判定（`NearestPortal`），距離是 World 的單位。守衛：`portal.module` 穿過、停在平面、射線三案，突變 `pt-cross-*`、`pt-ray-*`。

<a id="pt-4"></a>
**PT-4 寫錯的門。** 尺寸不是正的有限值、位置不是有限值、傾斜、縮放是 `InvalidPortal`；`other` 不是另一扇門是 `NoOther`；兩扇門大小不同是 `SizesDiffer`。都用 `Result` 回報，不用 Assert：值來自場地資料。守衛：`portal.module` 兩個拒絕的案例，突變 `pt-refuse-*`。

### Replacement Criteria

- **RC-PT1**：有產品要傾斜的門（地板上的洞）。`Yaw()` 與「身體只有 yaw」的前提都不再成立。
- **RC-PT2**：兩扇門要不同大小（穿過就變大或變小）。換算要帶縮放。
