<!-- batch: old-architecture-target-v2 -->
# 事前宣告：picking P5、P6——2D sprite 與 3D collider 的 backend（`v8-arch-gyo2-picking-p5-p6`）

更新：2026-12-16（修訂 0，新頁）；2026-12-16（修訂 1：敵對式檢查的處置，第 15 節）；2026-12-16（修訂 2：動工前核准、實作與審查的處置，第 16 節）。

屬上段（主會話開卡時定）：新增兩個 Module（`sprite_picking`、`physics_picking`）、`world_picking` 的公開介面加指標射線 `PointerRays` 與 backend 的掛載 helper、`physics_3d` 的空間查詢加「射線穿過的全部 collider」、`render` 加 sprite 矩形的公開函式、`picking` 加 `kMousePointer`。另外 P5 的做法和研究定的不同（研究：`ViewportToWorld2d`；本頁：照 Bevy 用射線，第 4.3 節、F0，第 14 節 Q3）。研究 #479 第 8 節原本判 P5、P6 下段（「只是在已定的 backend 介面上加一個實作」）；本頁的設計會動上面四個 Module 的公開介面，所以照開卡的上段處理。先交宣告，動工前核准後才寫程式。

上層：
- picking 研究 #479 修訂 9（`research/picking-module-research.zh-Hant.md`）：第 4.1 節（第 182 行，`sprite_picking`、`physics_picking` 各自獨立）、第 4.3 節（第 261 行，射線「第二個射線類 backend 出現時再收成共用的 Resource」）、第 7 節遷移表最後一列（第 466 行）、第 8 節 P5、P6 列（第 480～481 行）與先後圖（第 495 行）、第 9 節 Q6（第 626～637 行）。
- picking P1（#485）～P4（#509）：`picking.zh-Hant.md`（PK-1～PK-10）、`ui.zh-Hant.md`（UI-12～UI-14）、P3 宣告第 10 節（交給 P6 的注意與 Esc）。
- 〈後續小事〉（`rebuild-batch-plan.zh-Hant.md`）指向本卡的列，第 12 節逐列判。

Q1～Q7、Q4-補已由使用者定，本頁不重開。開卡：使用者 2026-12-16「開計劃中的卡」，主會話開「任務卡」picking P5／P6。

**用詞**：「卡片判」＝本卡照命名規範、別家原始碼、已定的原則自己判的，可以推翻。「Bevy」＝`~/Code/GitHome/bevy` `6a911653f`；「avian」＝`~/Code/GitHome/avian` `e496f4a`；「bevy_rapier」＝`~/Code/GitHome/rapier` `475caa3` 的 `bindings/bevy_rapier`；「Godot」＝`~/Code/GitHome/godot`（研究頁第 3 節的版本）。

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `01d5cc51d`。
  - `picking`：`PointerHits{pointer, order, picks}`、`PickOrder{camera, layer, within}`、`HitData{camera, depth, position, normal}`；backend 不排序、不看 `Pickable`（`Hits.hpp`）；同一組內 depth 小的先、同深度照回報的先後（`picking.zh-Hant.md` 第 2.4 節第 2 點）。`PointerId{}` 的預設是 `{Mouse, 0}`（`Pointer.hpp:20`）。
  - `world_picking`：`PointerLocations`（指標在哪，邏輯像素＋`CameraTarget`），backend 掛在 `PickingBackendSet`（`WorldPickingModule.hpp`）；滑鼠的 id 是檔內私有的 `kMouse`（`WorldPickingModule.cpp:77`）；`PickingOptions` 的讀法在 `WorldPickingModule.cpp:352-354` 與 `world_ui` 的 `WorldUiModule.cpp:1157-1159` 各寫一次，`world_ui` 再自己組 `PickUiNodes` 的掛載（`:1186-1198`）。
  - `camera`：`Camera{order, active, viewport}`、`CameraTarget`（沒掛＝`kMainTarget`）、`Camera2d`／`Camera3d` 標記、`ComputedCamera{valid, scaleFactor, viewport（實體像素）}`、`ViewportToWorld`（近平面出發、方向指向遠平面、不正規化）、`ViewportToWorld2d`（`Camera.hpp:45-152`、`:219-225`）。`ComputedCamera` 與 `GlobalTransform` 在 PostUpdate 寫，picking 在 PreUpdate 讀到的是上一幀畫出來的那一份（同 P3 的 UI backend、同 Bevy 在 PreUpdate 讀 `GlobalTransform`）。
  - `render`：`Sprite{image, customSize, rect, anchor, flipX, flipY, …}`、`RenderLayers{mask}`（`Drawables.hpp:51-75`）；sprite 的矩形只寫在 `SpriteGeometry` 裡（`Pipeline2d.cpp:140-160`：大小＝`customSize`，否則 `rect` 的大小，否則圖的像素大小；`anchor` 定左下角）；圖用 `ResolveImage(image, filter, AssetView*)` 取（`Pipeline2d.hpp:163-169`），沒讀好時 `sprite_render` 跳過不畫（`SpriteRenderModule.cpp:56-57`）；2D 的畫法只在 `is2d` 的相機上、由後往前照 z，同 z 照實體 id 小的先畫（`Pipeline2d.cpp:188`、`:199-211`）。`Sprite` 由 `world_render` 登記。
  - `physics_3d`：`Collider{Shape}`；空間查詢只讀 `Transform`、Query 必帶 `Without<ChildOf>`、縮放不是 (1,1,1) 回 `UnsupportedScale`（CCR-12，`SpatialQuery.hpp:1-18`、`physics-3d-declaration.zh-Hant.md` 第 106 行）；`CastRay(colliders, ray, maxT)` 只回最近的一個（`SpatialQuery.hpp:107-122`）；純查詢 `CastRay(shape, pose, ray, maxT)` 的 `t` 以 `|direction|` 為單位（`Queries.hpp:32-38`、`:94`）。
- **現在誰會用**（第 2.1 節）：`games/object_fps_pvp` 的 `Sprite` 只用在 HUD（血量字、準星線、頭上名字，`ClientWorld.cpp:1289-1420`、`:1723-1727`），不被指標點；Frame World 沒有 `physics_3d`（`ClientWorld.cpp:4390`，collider 在 Sim World），遊玩時游標鎖住（`:719-723`）；互動（開門、撿東西）是 Match 端用視線射線（`world/Interaction.hpp:3-9`），不是指標。工具：`model_viewer` 有 `Mesh3d` 預覽但沒有點選（`ViewerWindow.cpp:838-849`）；`voxel_map_editor` 用 `ViewportToWorld` 打 voxel 格子（`EditorWindow.cpp:741`），格子不是實體。**兩個 backend 現在都沒有使用者。**
- **估時**：宣告約 3 h（本頁＋讀碼）；實作 **13.5 h**（研究估 P5 3 h＋P6 3 h；加 `PointerRays` 1.5 h、`RayHits` 1 h、`SpriteBounds` 0.5 h、掛載 helper 與 `kMousePointer` 1 h、兩個 Module 的測試 World 1 h、設計審查與純淨 Code Review 及處置 2 h、文件與 dev_log 0.5 h）。停止線 **20 h**（1.5 倍）。Q3＝B 時約 −1 h（不做 `PointerRays`）。

## 1. 先用遊戲講

**2D（P5）**：另一款 2D 卡牌遊戲（研究頁第 0 節的例子）。手牌是 `Sprite` 實體，相機是 `Camera2d`。

1. 上一幀畫面：牌 A（z 1）疊在牌 B（z 0）上面，兩張都在手牌區（父實體）底下。
2. 這一幀 PreUpdate：`world_picking` 記下滑鼠的位置，**`UpdatePointerRays`** 為「滑鼠 × 主視窗上的每台相機」算一條射線（上一幀的相機）。
3. **`PickSprites`**（`sprite_picking`，`PickingBackendSet`）：拿 2D 相機那條射線，逐張看它穿過 sprite 平面的那一點在不在畫出來的矩形裡（同一個 `SpriteBounds`）。A 與 B 都中：寫一份 `PointerHits{order=(相機 order, 0, 0)}`，A 的 depth 比 B 小。
4. `StepPicking`：A 沒寫 `Pickable`＝擋住，hover 的是 A；事件沿 `ChildOf` 傳到手牌區。拖 A 到桌面格（另一個 sprite）放開：桌面格收到 `Dropped{dropped = A}`。
5. 拖到一半按 Esc：picking 送 `DragEnded{cancelled}`（`cancel_drag_key`）。遊戲若自己也把 Esc 當「關選單」，要在同一幀看 `DragEnded{cancelled}` 決定吃不吃這個 Esc（`world_ui` 的做法，UI-14；第 4.6 節）。

**3D（P6）**：工具的 3D 預覽、或一款用滑鼠點場景物件的遊戲（安全屋裡點箱子打開；物件掛了 `Collider`）。

1. `UpdatePointerRays` 給 `Camera3d` 一條射線（起點在近平面、方向正規化、不設長度）。
2. **`PickColliders`**（`physics_picking`）：射線穿過的**每一個** collider 報一筆（箱子 t=2.1、後面的牆 t=5.0），不排序、不看 `Pickable`。
3. `StepPicking`：箱子最上面、擋住，hover 箱子；箱子寫了 `Pickable{blocksLower=false}` 的話，牆也 hover（這就是報全部的理由，第 3 節）。
4. 畫面上有收輸入的 `gyo.ui` 畫布（`acceptsInput`）時，它的元素在 layer 1、排在同一台相機的 3D 命中之上，預設擋住（P3 第 10 節）；要穿過的元素寫 `pickable: false`。HUD 是 `acceptsInput=false`，不報、不擋。

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 2D、3D backend 各自一個獨立 Module（`sprite_picking`、`physics_picking`），這條線做完 P1～P6；C（只做 UI）沒選，理由是 2D、3D 是「介面真的共用」的證據 | 使用者（Q6＝A，`-1210-479-q6-a-backend-units`） | 整份；第 2.1 節 |
| backend 只報命中、不排序、不看 `Pickable`；擋住只在 `StepPicking` | P1 契約（`Hits.hpp`，PK-3） | 第 3 節 P6 選「報全部」 |
| `PickOrder{camera, layer, within}`：世界 layer 0、UI layer 1 | P1 D2、研究第 4.3 節 | 第 4.3、4.4 節 |
| P6 用 `ViewportToWorld`＋`physics_3d` 的空間查詢 | 研究第 8 節 P6 列（研究收尾使用者核准） | 第 3 節 P6 的取捨（mesh 射線比過、沒選） |
| 第二個射線類 backend 出現時，射線收成共用的 Resource；當時「現在只有 physics 一個」 | 研究第 4.3 節第 261 行（研究卡判，研究收尾核准） | 第 4.1 節 `PointerRays`：**只在 P5 也改成射線式時才成立**（F0、Q3） |
| P5＝`Sprite` 的矩形＋`ViewportToWorld2d` | 研究第 8 節 P5 列（第 480 行，研究收尾核准） | 本頁偏離成射線式（F0），交使用者定（Q3） |
| collider 的姿態只讀 `Transform`、只在沒有父的實體上、縮放 1 | `physics_3d`（CCR-12、P3-2） | 第 4.4 節：P6 的限制照它，不另寫一套 |
| backend 讀上一幀畫出來的東西（相機、sprite 的位置） | 研究第 5 節第 5 點（照 Bevy） | 第 4.1、4.3 節 |
| ECS 機制以 Bevy 為主參考，偏離寫衝突點與膠水 | 使用者（`bevy-primary-reference`） | 第 3、4.7 節 |
| 預設值放資料、程式不寫調校數字 | 使用者（研究修訂 6） | 本批沒有調校值（第 4.7 節 F5：不做 alpha 門檻與 `require_markers`） |
| 不加防誤用的守衛 | AGENTS §3 | 第 8 節突變只守契約 |

**Engine 還是作者**：「射線穿過哪些 collider」「指標在不在 sprite 畫出來的矩形裡」只有 `physics_3d`、`render` 知道（姿態的規則、sprite 的大小與錨點），作者自己做要把這些規則再寫一次；四家都在引擎側提供（Bevy `bevy_sprite` 的 backend 與 `MeshPickingPlugin`、avian／bevy_rapier 的 picking、Godot `_process_picking`、uGUI 的 `PhysicsRaycaster`／`Physics2DRaycaster`）。所以放 Engine。點到之後做什麼是遊戲的。

### 2.1 現在誰會用、要不要現在做

第 0 節：兩個都沒有使用者。判斷：

- **兩個都做（推薦）**。理由：(1) 使用者在 Q6 選了 A「這條線做完 P1～P6」，C（等有點名的產品再做）是比過、沒選的選項，理由「2D、3D 是介面真的共用的唯一證據」現在仍成立——P1～P4 只有 UI 一個 backend，`PickOrder` 的 layer 0、`HitData` 的 `position`／`normal`、depth 的「沿射線距離」都還沒有實作用過；(2) P5 照 Bevy 改成射線式的話（F0、Q3），P5、P6 是兩個射線類 backend，觸發研究第 4.3 節說的共用射線（`PointerRays`）；照研究的 `ViewportToWorld2d` 則 P6 自己算射線、`PointerRays` 不做（Q3 的 B）；(3) 本週方針「收完計畫內已定的卡」，P5、P6 在計畫內。沒有使用者的部分用測試 World 證明契約（第 7 節），不碰產品。
- **只做 P6**：3D 較可能先有使用者（工具的 3D 預覽點選、安全屋）。省約 4.5 h；P6 自己算射線，`PointerRays` 不做（只剩一個射線類 backend，研究第 4.3 節的觸發不成立）。
- **只做 P5**：2D 目前沒有任何 2D 產品，不推薦。
- **都不做**：改成第 13 節的待開卡（觸發＝第一個點名的產品）。等於回到 Q6 的 C，要使用者推翻 Q6＝A。

要使用者定（第 14 節 Q1）。

## 3. 別家對照

### 3.1 2D（P5）

| 點 | Bevy `bevy_sprite/src/picking_backend.rs`（主參考） | avian 2D／bevy_rapier 2D | Godot 2D | 本份 |
|---|---|---|---|---|
| 哪些相機 | `RayMap` 的每條射線，相機要是正交投影、`is_active`（`:151-167`） | avian：active 相機（`src/picking/mod.rs:174`）；bevy_rapier：`RayMap` 的相機 | Viewport 自己的 | `PointerRays` 裡掛 `Camera2d` 的相機（F1） |
| 測什麼 | sprite 的矩形：射線轉到 sprite 的本地空間、交 z=0 平面、要在近遠平面之間（`:214-238`），再看在不在圖的範圍（`compute_pixel_space_point`，`:240-247`） | collider（不是 sprite）：avian 射線交設定的 z 平面後做點查詢（`src/picking/mod.rs:180-215`）；bevy_rapier 在射線起點的 xy 做點查詢（`picking_backend/mod.rs:141-153`） | `CollisionObject2D` 的點查詢，最多 64 個（`viewport.cpp:936`） | 同 Bevy，矩形用 `render` 的 `SpriteBounds`（和畫的同一個函式，F2） |
| 透明的地方 | 預設 alpha 門檻 0.1，逐 sprite 可改成矩形（`:39-79`、`:252-286`） | — | — | 只做矩形（研究第 8 節 P5 列；GYO 的圖要讀 CPU 端像素，壓縮格式讀不了；F5） |
| 層 | `RenderLayers` 相交（`:203-212`） | — | — | 同 Bevy |
| 看不到的 | `ViewVisibility` 假就跳過（`:124`）；圖沒讀好時當 1×1 照算（`bevy_sprite/src/sprite.rs:92-95`），alpha 那一路沒有圖也算中（`:258-262`） | — | — | **偏離**：圖沒讀好（`sprite_render` 不畫的）跳過（F7）；GYO 2D 沒有 visibility 元件 |
| 擋住 | backend 在第一個擋住的就停（`:199-201`、`:288`），所以要讀 `Pickable` | — | — | **偏離**：報全部，`StepPicking` 擋（P1 契約；同 P3 的 E1） |
| depth | 近平面到命中點的距離（`:291-299`） | avian：射線參數；bevy_rapier：0 | — | 同 Bevy：沿射線離近平面的距離（世界單位） |
| 同深度 | 照 z 由大到小（radsort 穩定排序，`:141-144`） | — | — | 回報順序照畫的先後由上往下：z 大的先，同 z 實體 id 大的先（`Queue2d` 同 z 照 id 小的先畫，F3）；不依 depth 排序（`Hits.hpp`：backend 不排序），`StepPicking` 只用回報順序分同深度 |
| `position`／`normal` | 世界座標的命中點、`GlobalTransform::back()`（`:11-12`、`:290-307`） | 世界點、無 normal | — | 同 Bevy |
| order | 相機 order（`:314`） | 相機 order | 先 GUI 再物理 | `PickOrder{camera.order, 0, 0}` |
| 標記 | `require_markers`＋`SpritePickingCamera`（`:31-37`、`:55-70`） | `PhysicsPickable` | `input_pickable` | 不做（F5） |

### 3.2 3D（P6）：collider 還是 mesh

| 點 | Bevy `MeshPickingPlugin`（`bevy_picking/src/mesh_picking/mod.rs`） | avian 3D（`src/picking/mod.rs`） | bevy_rapier 3D（`picking_backend/mod.rs`） | Godot 3D | 本份 |
|---|---|---|---|---|---|
| 測什麼 | mesh 的三角形，只有留在 main world 的 mesh（`:3`） | collider | collider | `CollisionObject3D`（`input_ray_pickable`） | **collider**（`physics_3d`） |
| 報幾個 | 到第一個 `should_block_lower` 的為止（`early_exit_test`，`:112-116`） | **只報最近的一個**（`:15`、`:217-255`），`Pickable::IGNORE` 的先濾掉（`:232`） | 射線穿過的**全部**（`intersect_ray`，`:154-170`） | 最近的一個（`intersect_ray`，`viewport.cpp:1047-1049`） | 全部（同 bevy_rapier；P1 契約 backend 不看 `Pickable`） |
| 射線長度 | 無限 | `f32::MAX` | `f32::MAX` | 相機的 far | 無限（同 avian、bevy_rapier；修訂 1 拿掉原 F4） |
| 哪些相機 | 所有 active 相機（`RayMap`），可選標記 | active 相機（`:174`） | `RayMap` 的相機（只含 active 的），可選標記（`:95`） | 開了 `physics_object_picking` 的 Viewport | `PointerRays` 裡掛 `Camera3d` 的相機（F1） |
| 層與可見 | `RenderLayers`、可見（`:48-53`、`:104-106`） | 物理的 `LayerMask`（`PhysicsPickingFilter`，`:106-147`） | `RenderLayers`、可見（`:107-128`） | collision layer | 都不看（F6） |
| depth、`position`、`normal` | 距離、世界點、面的法線（`:121-128`） | 距離、世界點、法線（`:240-247`） | toi、世界點、法線（`:159-168`） | — | 距離（世界單位）、世界點、`RayHit::normal` |

**取捨（collider vs mesh）**：

- **collider（選）**：研究第 8 節已定 P6 用 `physics_3d` 的查詢；四家裡三家（avian、bevy_rapier、Godot）與 uGUI 的 `PhysicsRaycaster` 都是打 collider。`physics_3d` 已有射線對 Ball／Capsule／Cuboid／BoxSet 的純查詢，只缺「全部」的版本（第 4.4 節，約 1 h）。點選用的形狀通常比畫出來的 mesh 簡單（命中框），也是物件互動在 GYO 的既有慣例（Match 的 `Interactable` 打 collider）。代價：(a) 繼承 `physics_3d` 這一批的限制——子實體上的 collider、縮放的 collider 不支援（後者回 `UnsupportedScale`），要等 `physics_3d` 第 7 節的後續批；(b) 作者要為可點的東西掛 `Collider`；(c) 姿態讀這一幀的 `Transform`（CCR-12），不是上一幀畫出來的 `GlobalTransform`；會動的物件，命中和畫面差一幀（靜態物件相同）；(d) collider 沒有 `ChildOf`，3D 的事件實際上沒有冒泡（點箱蓋傳不到箱子），要等 `physics_3d` 支援子實體上的 collider；(e) 錯誤會中斷整個 World（第 4.4 節）。
- **mesh（比過，沒選）**：Bevy 的預設 3D backend。好處：畫出來的就點得到，子實體、縮放都沒問題（讀 `GlobalTransform`）。代價：(a) GYO 的 `Mesh3d` 頂點不一定在 CPU——`HandedModel` 上傳後就拿掉（`Drawables.hpp:445-448`；地圖的區塊是這種），蒙皮 mesh 的頂點由 `mesh_render` 在 CPU 擺姿勢，picking 要再擺一次或打 bind pose（Bevy 不處理：`mesh_picking/ray_cast/` 沒有 skin、morph 的處理，打的是 bind pose）；(b) 要寫射線對三角形與 `Aabb` 粗篩（Bevy `ray_cast/intersections.rs`），估 6～8 h，約是 collider 的兩倍；(c) 和 `mesh_render` 的資料生命週期綁在一起。有點名需求（例：`model_viewer` 點骨頭、點 mesh）時再做，列第 13 節。

## 4. 設計

### 4.1 `world_picking`：指標射線 `PointerRays`（Bevy `RayMap`）

- **Resource** `PointerRays`（`world_picking`，`kInSummary = false`）：每個 `(pointer, camera)` 一條世界座標的 `Math::Ray`：起點在近平面（`ViewportToWorld` 的起點），方向**正規化**（同 Bevy `RayMap` 的 `Ray3d`，`backend.rs:288`）。遠平面由各 backend 自己從相機的投影算（Bevy sprite backend `:191-192`）。作者 `Set` 的射線也照這個契約。介面：`All()`（依 `(pointer, camera)` 排序的 span）、`Of(pointer, camera)`、`Set(pointer, camera, ray)`、`Clear()`。名字卡片判（GYO 的 `PointerLocations` 同一族；Bevy `RayMap`）。
- **System** `UpdatePointerRays`（`PickingPostInputSet`，在 `UpdatePointerLocations` 之後）：先清空，再為每台相機 × 每個有位置的指標算一條：相機 `Camera::active`、`ComputedCamera::valid`、相機的 `CameraTarget`（沒掛＝`kMainTarget`）等於指標的 `location.target`、指標在相機的邏輯視區裡（`ComputedCamera::viewport ÷ scaleFactor`，半開區間，同 UI 的 E7；Bevy `Rect::contains` 含右緣、下緣，F10），`ViewportToWorld` 成功（失敗就沒有這一條，同 Bevy `make_ray` 的 `.ok()`，`backend.rs:330-344`）。不分 2D、3D：backend 自己挑相機（第 4.3、4.4 節）。
- **作者加射線**：在 `UpdatePointerRays` 之後、`PickingBackendSet` 之前 `Set`（Bevy `RayMap` 的註解「Add your rays here to support picking through indirections, e.g. rendered-to-texture cameras」，`backend.rs:285-287`）。例：遊戲裡的監視器螢幕、工具的預覽面板，作者把面板上的點換成那台相機的射線。
- **picking 不跑時**：不重算，射線停在最後一次算的（同 Bevy：`RayMap::repopulate` 在 `ProcessInput`，那個 set 掛 `input_should_run`，`lib.rs:383-386`、`:404`）；backend 照跑（Bevy 的 `Backend` set 沒有 run condition，`:405`），`StepPickingEvents` 讀掉不處理。
- 依賴不變：`world_picking` 已依賴 `camera`（含 `transform`）。

### 4.2 `world_picking`：backend 的掛載 helper，`picking`：`kMousePointer`

- `world_picking` 加：

```cpp
// The PickingOptions the World was given, or the defaults (Main / PreUpdate) when none.
[[nodiscard]] const PickingOptions& PickingOptionsOf(const Orchestration::WorldSetup& setup);
// Where a backend System runs: PickingOptions' schedule and stage, in PickingBackendSet (Bevy's
// .in_set(PickingSystems::Backend)). The caller may add before / after.
[[nodiscard]] Kernel::Mount BackendMount(const Orchestration::WorldSetup& setup);
```

  `world_picking` 自己、`world_ui` 的 `PickUiNodes` 與 `CollectUiPointer` 的判斷、P5、P6 都改用它（〈後續小事〉P3 (2)、P4 (7)，第 12 節）。名字卡片判。
- `picking` 的 `Pointer.hpp` 加 `inline constexpr PointerId kMousePointer{PointerId::Kind::Mouse, 0};`（Bevy `PointerId::Mouse`），`world_picking` 的私有 `kMouse` 與 `client_main.cpp:164` 改用它（〈後續小事〉P4 (6)）。#474 也動 `client_main.cpp`，但在第 22、727 行附近，第 164 行一行不會文字衝突（修訂 1 查過）。

### 4.3 P5 `sprite_picking`（`engine/modules/sprite_picking`）

- `GYO::SpritePicking`，`default=no`；依賴 `picking`、`world_picking`、`render`、`world_render`（登記 `Sprite`、`RenderLayers`）、`camera`、`transform`、`world_asset`（`AssetView`）。不依賴 `sprite_render`、`render_world`（不碰 render World）、`ui`、`physics_3d`。
- **`render` 的公開函式**（`Pipeline2d.hpp`）：

```cpp
// The rectangle a sprite is drawn on, in its entity's local units (GlobalTransform places it): its size is customSize,
// else the size of rect, else pictureSize; anchor puts the entity's position in it. SpriteGeometry draws this one.
[[nodiscard]] Math::Rect SpriteBounds(const Sprite& sprite, Math::Vec2 pictureSize) noexcept;
```

  `SpriteGeometry` 改用它（畫的與點的同一個矩形；行為不變，既有 render 的測試判定不動）。名字卡片判（Bevy `Sprite::compute_pixel_space_point` 是同一件事的另一面）。
- **System** `PickSprites`（`BackendMount`）：每條 `PointerRays` 的射線，相機要掛 `Camera2d`、投影是正交（F1）；射線的段長＝`|farClip − nearClip|`（Bevy `:191-192`）：
  1. 逐個 `Sprite`（有 `GlobalTransform`）：`RenderLayers` 和相機的相交（沒掛＝layer 0，同 `sprite_render`）；`ResolveImage(sprite.image, …, AssetView)` 拿圖，`ImageRef` 不是「沒有圖」而圖沒讀好（`data` 為空）就跳過（`sprite_render` 不畫的就不點，F7）；沒有圖時圖的大小是 1×1（`Drawables.hpp:56-58`）。
  2. 射線換到 sprite 的本地空間（`GlobalTransform` 的反矩陣；沒有反矩陣就跳過），交本地 z=0 平面；平行或交點不在近、遠平面之間（段上的參數不在 [0, 1]）就沒中（Bevy `:214-238`）。
  3. 交點的 (x, y) 在 `SpriteBounds` 裡（左、下含，右、上不含，F2）→ 命中。
  4. `HitData{camera, depth = 交點離近平面的距離（沿正規化射線的長度）, position = 世界座標的交點, normal = sprite 的 +z 轉到世界（Bevy `back()`，朝相機）}`。
  5. 每個指標、每台相機一份 `PointerHits{pointer, order = {camera.order, 0, 0}, picks}`；`picks` 的回報順序照畫的先後由上往下（F3：z 大的先、同 z 實體 id 大的先；不依 depth 排序，`StepPicking` 只用它分同深度）。沒有命中的不寫（同 Bevy mesh／rapier 的 `if !picks.is_empty()`）。
- `Shape2d` 不點（F8）。

### 4.4 P6 `physics_picking`（`engine/modules/physics_picking`）

- `GYO::PhysicsPicking`，`default=no`；依賴 `picking`、`world_picking`、`physics_3d`、`camera`、`transform`。不依賴 `render`、`ui`、`sprite_*`。
- **`physics_3d` 的公開函式**（`SpatialQuery.hpp`，avian `SpatialQuery::ray_hits`，`spatial_query/system_param.rs:301`）：

```cpp
// Every collider the ray meets with t in [0, maxT], one hit each (its nearest; on a BoxSet the nearest box), by
// ascending EntityId (the visiting order; not sorted by t). The same Query rules and errors as CastRay.
template <class... Terms, class Filter = AcceptAll>
[[nodiscard]] Base::Result<std::vector<EntityRayHit>, Physics3dError> RayHits(
    const Kernel::Query<Terms...>& colliders, const Math::Ray& ray, float maxT, Filter filter = {});
```

  用既有的 `Detail::ForEachCollider`，和 `CastRay` 同一套姿態規則（`Transform`、`Without<ChildOf>`、縮放 1）。名字照 avian。
- **System** `PickColliders`（`BackendMount`）：每條 `PointerRays` 的射線，相機要掛 `Camera3d`（F1）：`maxT` 無限（同 avian、bevy_rapier），`RayHits`；每個命中 `HitData{camera, depth = t（世界單位）, position = origin + dir × t, normal = RayHit::normal}`；寫一份 `PointerHits{pointer, order = {camera.order, 0, 0}, picks}`（沒有命中不寫）。
- **錯誤**：`RayHits` 回 `UnsupportedScale`（某個 collider 縮放不是 1）時，System 回 `KernelError{SystemFailed}`、訊息帶原錯誤（同遊戲的 `Interaction.cpp:56-58`）。**後果照實寫**：System 回 Err 會讓整個 World 進入 Interrupted、要重建（`WorldExecutor.hpp:27-32`）；而且縮放是在射線測試之前、對每個 collider 查的（`SpatialQuery.hpp:91-95`），所以 World 裡只要有一個縮放的 collider、只要有一條射線，World 就中斷，和射線打不打得到它無關。這和作者自己呼叫 `CastRay` 的後果相同（`physics_3d` 這一批把縮放的 collider 當成不支援的資料，不默默忽略）。卡片判：照 `physics_3d` 的規則，不在 picking 另開一個「略過縮放」的例外（那是改 `physics_3d` 的契約，屬於它的後續批）；縮放的 collider 本來就讓同一個 World 的其他空間查詢失敗。`Unsupported` 不會出現（純查詢 `CastRay` 四種形狀都支援，`Queries.hpp:12`、`:94`）。
- **相機在 collider 裡面**：射線起點在形狀內時，純查詢回 t=0、法線為零（`Queries.hpp:32-34`）。第一人稱的相機在玩家自己的 capsule 裡：那個 collider 每條射線都中、depth 0、預設擋住，所有 3D 命中都被它擋。avian、bevy_rapier（`intersect_ray` 的 `solid=true`）相同；Bevy 的 mesh picking 預設剔除背面所以不會。卡片判：照 avian／bevy_rapier 報（backend 不看 `Pickable`、不替作者判斷誰該被點），作者給自己的身體掛 `Pickable{false, false}`；寫進 `picking.zh-Hant.md` 的作者注意、測試 P6-8。
- **限制**（照 `physics_3d`，不另寫一套）：子實體上的 collider 不在 Query 裡（點不到；`physics_3d` 第 7 節的後續批會改）——這是 Query 的契約（`Without<ChildOf>`），不是查詢的錯誤，所以默默不在；縮放則是查詢的錯誤，回 Err。兩者的不對稱來自 `physics_3d`；姿態讀這一幀的 `Transform`。

### 4.5 和 UI 的上下（P3 第 10 節）

`gyo.ui` 收輸入的根的元素在 `PickOrder{camera.order, 1, root.order}`，同一台相機的 sprite／collider 在 `{camera.order, 0, 0}`：UI 永遠在上、預設擋住（照 Bevy 的「相機 order＋0.5」）。全畫面的 `container` 也擋；要讓指標穿過畫布打到世界，那個元素寫 `pickable: false`。`acceptsInput=false` 的根（HUD）不報、不擋。本批不改這條，只寫進文件與測試（第 7 節 T-ui）。

### 4.6 Esc（P3 第 10 節、〈後續小事〉「按 Esc 的那一幀 picking 會自己取消拖曳」）

- 機制：`world_picking` 的 `MapPointerInput` 把 `cancel_drag_key`（Engine 那份 `"Escape"`，`data/picking_settings.defaults.json`）的按下寫成 `CancelDrag`（`WorldPickingModule.cpp:220-224`），P2 Q2～Q5＝B 定的。所以「Esc 那一幀 picking 取消拖」是設計的行為，不是 bug（讀碼確認，沒有跑重現）。
- `gyo.ui`：P4 讓拖被取消的那一幀不算畫布的 `cancel_action`（UI-14）；剩 picking 與 UI 不同 stage 時那一幀兩者都發（〈後續小事〉P4 (4)）。
- **P5、P6 帶來的**：拖 sprite 或 3D 物件的遊戲，Esc 也會取消拖。遊戲自己也用 Esc（關選單、暫停）時，和 `world_ui` 一樣在同一幀看 `DragEnded{cancelled}`；或把 `cancel_drag_key` 設成別的鍵、`null`。picking 不知道遊戲的鍵，不替它決定（錯誤與事件只告訴外面發生了什麼）。寫進 `picking.zh-Hant.md` 第 4 節的作者注意。

### 4.7 偏離 Bevy 與接合點

| # | 偏離 | 理由 | 膠水 |
|---|---|---|---|
| F0 | P5 照 Bevy 用射線交 sprite 平面（研究第 8 節 P5 列寫的是 `ViewportToWorld2d`） | 偏離研究、照 Bevy（`picking_backend.rs:214-238`）。射線式對 3D 旋轉的 sprite（翻牌）、透視的 2D 相機也對；`ViewportToWorld2d` 只在 sprite 平行於畫面時對。射線式讓 P5 成為第二個射線類 backend，`PointerRays` 才成立。交使用者定（Q3） | 0（B 的話 P6 自己算射線） |
| F1 | sprite 只用 `Camera2d`、collider 只用 `Camera3d` 的射線（Bevy：sprite 用正交投影的相機，mesh／avian 用全部 active 相機，可選標記） | GYO 的 2D 管線只在 `is2d` 的相機畫 sprite（`Queue2d`）、3D 管線只在 3D 相機畫 mesh：點的是那台相機畫的東西。不用標記元件；一台 HUD 的 2D 相機不會把射線打進 3D 世界 | 0 |
| F2 | 矩形抽成 `render` 的 `SpriteBounds`，邊界左下含、右上不含 | 畫的與點的同一個函式（Bevy 有 `compute_pixel_space_point` 給 picking，畫的另寫）；半開同 UI 的 E7 | `SpriteGeometry` 改呼叫它 |
| F3 | 同深度照畫的先後報（z 大、id 大的先） | Bevy 只照 z（radsort 穩定，同 z 照 Query 的順序）；GYO 的 `Queue2d` 同 z 照 id 小的先畫，後畫的在上，點的要是上面那個 | 0 |
| F5 | 不做 alpha 門檻、`require_markers`、`SpritePickingMode` | 研究第 8 節；alpha 要 CPU 端像素（壓縮格式讀不了，Bevy 也只能警告），沒有點名需求；標記用 F1 與 `Pickable` 代替 | 0 |
| F6 | collider 不看 `RenderLayers`、可見 | collider 不畫，沒有層；avian 也不看；要分可點與不可點的 collider 由 `Pickable` 與 `StepPicking` 處理 | 0 |
| F7 | 圖沒讀好的 sprite 不點（Bevy 當 1×1 照算，`sprite.rs:92-95`；帶 `custom_size` 的照樣點得到） | 沒畫出來的不收指標（同 UI 的 E5b）；GYO 的 `sprite_render` 圖沒讀好就不畫 | 0 |
| F8 | `Shape2d` 不點 | Bevy 的 `Mesh2d` 由 mesh picking 處理；GYO 沒有 2D mesh picking，沒有點名需求 | 0 |
| F9 | P5、P6 報全部，不在第一個擋住的停 | P1 契約（同 P3 的 E1） | 0 |
| F10 | 指標在不在相機視區用半開區間（Bevy `Rect::contains` 含右緣、下緣，`bevy_math/src/rects/rect.rs:249-253`） | 同 UI 的 E7，GYO 的命中一律半開 | 0 |
| F11 | sprite 不論投影都點（透視的 `Camera2d` 也點）；`PointerRays` 的射線帶到遠平面的長度（修訂 2，第 16 節） | 偏離 Bevy：它只收正交投影的相機（`bevy_sprite/src/picking_backend.rs:156` 的 `Projection::Orthographic` 樣式），射線長度由正交投影的 `far - near` 算回（同檔 `:191`），因為它的 `RayMap` 只存正規化的射線。GYO 的 `Queue2d` 在 2D 相機畫 sprite 不看投影，只收正交會「畫得到卻點不到」（F1、F2）。PK-11、PK-12，使用者 2026-12-17 核准（HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`） | 一個欄位（`PointerRays::Entry::length`） |
| F12 | picking 不跑時 `PointerRays` 是空的（修訂 2，推翻第 15 節 #7） | 偏離 Bevy：它停用時留著最後一次的射線（`bevy_picking/src/lib.rs:384-406`，重算有 run condition、backend 沒有）。GYO 的 `physics_picking` 會回錯，拿舊射線查詢可能讓 World 中斷，而那時的命中本來就被丟掉。PK-11，使用者 2026-12-17 核准（同上） | 0 |

## 5. Design Invariants（草稿；定稿在合併前核准時，寫進 `picking.zh-Hant.md`）

- **PK-11 指標射線**：`PointerRays` 由 `world_picking` 在 `PickingPostInputSet`、`UpdatePointerLocations` 之後每幀重算：每個有位置的指標 × 每台 `active`、`valid`、`CameraTarget` 等於指標的 target、指標在它邏輯視區裡（半開）的相機，一條起點在近平面、方向正規化的射線（`ViewportToWorld`）；轉換失敗的沒有；picking 不跑時不重算。作者在它之後、`PickingBackendSet` 之前加的射線，backend 一樣用。
- **PK-12 sprite 的命中**（`sprite_picking`）：只用掛 `Camera2d`、正交投影的相機的射線；命中＝射線在近、遠平面之間交 sprite 平面，交點在 `SpriteBounds` 裡（左下含、右上不含），`RenderLayers` 相交，圖可畫；depth＝交點離近平面的距離；回報順序照畫的先後由上往下（z 大、id 大的先）；`PickOrder{camera.order, 0, 0}`。
- **PK-13 collider 的命中**（`physics_picking`）：只用掛 `Camera3d` 的相機的射線；從近平面出發穿過的每個 collider 各一筆（`RayHits`，姿態規則與錯誤照 `physics_3d`；起點在形狀內的 depth 0）；depth＝離近平面的距離；`PickOrder{camera.order, 0, 0}`；錯誤回給 System（World 中斷），不略過。
- **PK-14 依賴**：`sprite_picking` 只依賴 `picking`、`world_picking`、`render`、`world_render`、`camera`、`transform`、`world_asset`；`physics_picking` 只依賴 `picking`、`world_picking`、`physics_3d`、`camera`、`transform`；`world_picking` 不依賴任何 backend（PK-10 不變）；`physics_3d` 不依賴 picking。
- `physics-3d.zh-Hant.md` 的查詢清單加 `RayHits`；`render.zh-Hant.md` 第 7 節加 `SpriteBounds`。

## 6. 不在這一批（理由）

| 項目 | 給誰 | 理由 |
|---|---|---|
| mesh 射線的 3D backend（Bevy `MeshPickingPlugin`） | 待開卡（第 13 節） | 第 3.2 節；沒有點名需求，collider 已涵蓋研究定的 P6 |
| sprite 的 alpha 門檻、`require_markers` | 不排 | F5 |
| `Shape2d`、2D mesh 的點選 | 待開卡（第 13 節） | F8 |
| 子實體上的、縮放的 collider 的點選 | `physics_3d` 的後續批 | 第 4.4 節的限制來自 `physics_3d`，不在 picking 另寫一套 |
| 產品接上 `sprite_picking`／`physics_picking` | 第一個用到的產品卡 | 現在沒有使用者（第 2.1 節） |
| 觸控指標、拿掉指標的方法（P1 D8） | 觸控那張卡 | 〈後續小事〉已有列，觸發不在本批 |

## 7. 測試清單

`cpu` 標籤，跟著各 Module 的測試目錄（`tests/common/sprite_picking/`、`tests/common/physics_picking/`；`world_picking`、`physics_3d`、`render` 的加在既有檔）。小 World 帶 `world_picking`（`PickingOptions::defaultInputMapping` 關，測試寫 `PointerInput`）＋要測的 backend；相機的目標大小由測試寫進 `CameraTargetSizes`。

- **`PointerRays`**（`WorldPickingTests.cpp`）：R1 主視窗上的 2D 與 3D 相機各一條，射線和直接呼叫 `ViewportToWorld` 相同；R2 指標在視區外（含右緣、下緣）沒有；R3 相機 `active=false`、`valid=false`、target 不同的沒有；R4 `Leave` 之後沒有；R5 作者在 `UpdatePointerRays` 之後 `Set` 的射線，backend 收到（用一個測試 backend 讀）；R6 讀到的是上一幀的相機（這一幀 PreUpdate 前改了相機 `Transform`，射線照上一幀的 `GlobalTransform`）；R7 方向是正規化的；R8 `PickingSwitch` 關掉時不重算。
- **helper**：H1 `PickingOptionsOf` 沒給時是預設、給了是給的；H2 `BackendMount` 照 options 的 schedule、stage 掛進 `PickingBackendSet`（另一個 stage 也成立）；`world_ui` 既有的 `[ui-*]` 判定不動。
- **`SpriteBounds`**（render）：S0 `customSize`、`rect`、圖的大小三種、`anchor` 四角；`SpriteGeometry` 的頂點和它的四角相同（既有測試不改判定）。
- **P5**（`SpritePickingTests.cpp`；Q3＝B 時 P5-6 的 3D 旋轉改成只測 z 軸旋轉）：P5-1 點中、點不中（矩形外、右緣上緣）；P5-2 兩張重疊，hover 上面那張、`blocksLower=false` 時兩張都 hover；P5-3 同 z 兩張，hover id 大的（畫在上面的）；P5-4 `RenderLayers` 不相交的不中；P5-5 圖沒讀好的不中、讀好後下一幀中；沒有圖的（1×1×`customSize`）中；P5-6 旋轉、縮放的 sprite（`GlobalTransform`）；P5-7 3D 相機的射線不點 sprite；P5-8 `HitData` 的 `position`、`normal`、depth；P5-9 拖一張到另一張放開，收到 `Dropped`（端到端經 `StepPicking`，證明 2D 走同一套事件）；P5-10 父子：事件沿 `ChildOf` 傳到父 sprite。
- **P6**（`PhysicsPickingTests.cpp`；`physics_3d` 的 `QueryTests.cpp` 加 `RayHits`）：Q1 `RayHits` 回穿過的全部、每個一筆、EntityId 遞增、`maxT` 外的沒有、`filter` 擋掉的沒有、縮放不是 1 回錯誤；P6-1 前後兩個 collider，hover 前面的、`blocksLower=false` 時兩個都 hover；P6-2 射線後方（起點之後的反方向）的不中；P6-3 2D 相機的射線不點 collider；P6-4 `HitData` 的 depth、`position`、`normal`；P6-5 縮放的 collider 讓 System 回錯誤；P6-6 有 `ChildOf` 的 collider 不中；P6-7 BoxSet 的 collider 一筆；P6-8 相機在 collider 裡：那個 collider depth 0、擋住，掛 `Pickable{false,false}` 後後面的 collider hover；P6-9 遠的 collider（超過相機 far）也中（射線無限）。
- **T-ui**（`PhysicsPickingTests.cpp`）：同一台相機上測試寫一份 layer 1 的 `PointerHits`（代表 UI），collider 被擋；那份寫成 `Pickable{false,false}` 的實體時穿過（第 4.5 節；UI 那側的 `acceptsInput`／`pickable` 已由 P3 的測試保護，這裡只證排序）。
- **依賴守衛**：`gyo_expect_links(gyo_sprite_picking …)`、`gyo_expect_links(gyo_physics_picking …)`（PK-14，同 PK-10 的做法）。
- **時間盒子內不做**：GPU、Client 的實機（沒有產品用）。

## 8. 突變、改判定的檢證、停止條件

- **突變**（D184 範圍 A：新增的，`mutations.json` 跟著各測試目錄）：
  - `rays-outside-viewport`（不查視區）、`rays-closed-right`（視區右緣算在內）、`rays-wrong-target`（不比 target）、`rays-inactive-camera`、`rays-before-locations`（`UpdatePointerRays` 排在 `UpdatePointerLocations` 之前）、`rays-not-cleared`（不清上一幀的）、`rays-unnormalized`、`rays-while-off`（停用時照算）。
  - `backend-mount-ignores-options`（固定 Main／PreUpdate）。
  - `sprite-bounds-ignores-anchor`、`sprite-pick-closed-right`、`sprite-pick-ignores-layers`、`sprite-pick-unloaded-picked`、`sprite-pick-tie-by-small-id`、`sprite-pick-any-camera`（不看 `Camera2d`）、`sprite-pick-depth-from-origin-z`（depth 用 z 不用射線距離，旋轉的相機下錯）、`sprite-pick-no-near-far`（不查段上參數範圍）、`sprite-pick-perspective-camera`（不查正交）。
  - `ray-hits-first-only`（只回最近一個）、`ray-hits-skips-scale`（縮放不回錯）、`physics-pick-any-camera`、`physics-pick-error-swallowed`、`physics-pick-depth-from-origin`（depth 從相機位置算、不從近平面）。
  - 既有突變：`world_ui` 的掛載改用 helper，`find` 落在 `WorldUiModule.cpp:1157-1198` 的突變照搬 `find`（只跑 find 受影響的）；`SpriteGeometry` 搬到 `SpriteBounds` 的突變（若有）照搬。
- **改判定**：沒有。既有測試的判定都不改；只有 `find` 搬家。若實作中發現要改既有判定，照「改判定的檢證」五點寫，並停下回報。
- **停止條件**：超過 20 h；單一問題 > 2 h；要改 `picking` 的 `StepPicking`、事件、`Hits.hpp` 的契約；要改 Kernel；要改 #474 動到的檔；`physics_3d` 要放寬姿態規則（子實體、縮放）才做得下去。

## 9. 分批、模型／檔位、估時

上段（主會話開卡時定；Engine 公開介面）。一個 PR（研究第 8 節「P5＋P6 一個 PR」）。

```text
P5P6｜上段，一個 PR，13.5 h（停 20 h）
├─ 第 1 步 high｜共用：kMousePointer（含 client_main 一行）、PickingOptionsOf／BackendMount（world_picking 與 world_ui 改用）、PointerRays＋UpdatePointerRays（Q3＝A 時）、測試 R、H｜3 h
├─ 第 2 步 high｜P5：SpriteBounds（render）、sprite_picking、測試 S0、P5｜3.5 h
├─ 第 3 步 high｜P6：RayHits（physics_3d）、physics_picking、測試 Q1、P6、T-ui｜3.5 h
├─ 第 4 步 high｜設計審查（Opus）→ 純淨 Code Review（Fable）→ 處置｜2 h
└─ 第 5 步 medium｜文件（picking／physics-3d／render 頁、modules.csv 說明）、dev_log、突變（範圍 A，本機）｜1.5 h
```

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high（本卡） | 上段不用小模型；既有設計下的多檔實作是 high |
| 設計審查 | Opus／high（子 agent） | 開卡指定 |
| 純淨 Code Review | Fable／high（`pure-code-reviewer`） | Engine 機制級（射線、backend 的契約），開卡指定 |
| 驗證者 | Opus／high | 沒有改判定；跟實作者 |

- 合併前完整重跑：Linux 主機（`docker --context gyo-linux`；開 seed 前確認 `--filter name=seed` 沒有別的、CPU 合計 ≤ 16）。L1 三平台。
- 本機忙：第 1～3 步只建置與跑相關的測試目標，不跑完整建置。

## 10. 和其他卡的關係

- **#474（I4-ui，用 picking 拖放，開著）**：`git diff origin/gyo2...origin/claude/gyo2-inventory-i4-ui-c8c61e` 沒有碰 `engine/`；它動了 `games/object_fps_pvp/src/client_main.cpp`。本批的引擎改動只加介面（`kMousePointer`、helper、`PointerRays`），不改 P1～P4 已有的型別與行為；`client_main.cpp` 只改第 164 行，#474 改的是第 22、727 行附近：不衝突。它讀 `event.pointer.kind != Mouse`，不受影響。
- **`world_ui` 的下一張卡**（〈後續小事〉#509 (1)「`CollectUiPointer` 收回 `UpdateUi`」）：本批只改 `WorldUiModule.cpp` 的掛載那幾行（改用 helper），先合的一方不擋後合的。
- **`physics_3d` 的後續批**（子實體、縮放）：那一批改了姿態規則後，`RayHits` 跟著變，P6 自動得到；P6 的 P6-5、P6-6 的判定那時要照「改判定的檢證」改。
- **物品 executor 重構、其他開著的 PR**：不碰 picking、`world_picking`、`physics_3d`、`render` 的 `Pipeline2d`（`gh pr list --base gyo2`，2026-12-16）。

## 11. 卡片自己判的（隨動工前核准，可推翻）

1. P6 打 collider，不打 mesh（第 3.2 節）。
2. `PointerRays` 現在做（研究第 4.3 節的觸發條件到了），放在 `world_picking`；名字 `PointerRays`、`UpdatePointerRays`。
3. F1：用 `Camera2d`／`Camera3d` 標記挑相機，不用 `require_markers`。
4. F3：同深度照畫的先後。
5. P6 的射線無限、相機在 collider 裡照報（第 4.4 節）；縮放的 collider 讓 World 中斷，照 `physics_3d` 不開例外。
6. `RayHits` 照 avian 的名字，回 EntityId 遞增、不依 t 排序。
7. `SpriteBounds`、`PickingOptionsOf`、`BackendMount`、`PickSprites`、`PickColliders`、`kMousePointer` 的名字。
8. `client_main.cpp:164` 在本批改（一行）。
9. P5、P6 沒有設定資料檔（沒有調校值），不觸發〈後續小事〉#509 (2)。

## 12. 〈後續小事〉裡等這張卡的列（`rebuild-batch-plan.zh-Hant.md`，gyo2 `01d5cc51d`）

| 列 | 判 | 理由與證據 |
|---|---|---|
| 「讀設定檔」整段複製到第三份（第 171 行；`PickingSettings.cpp` 兩個平行 variant、`{ready, failure}` 改明確狀態列舉） | **已做完，不在本批**；請主會話刪列 | P4 #509 的第 0 步做了：`gyo_embed_text`（`build/cmake/GyoEmbedText.cmake`）、`world_asset` 的模板（`AuthorOverlay.hpp`，`AuthorOverlayStatus` 列舉 `:26-45`）、`PickingSettingsState = AuthorOverlayState<PickingSettings>`（`WorldPickingModule.hpp`）、一張欄位表（`PickingSettings.cpp:36-48`，`aa0a62ce2`） |
| #509 P4 留下的 (1) `CollectUiPointer` 收回 `UpdateUi` | 不做 | 主會話已定併進下一張動 `world_ui` 的卡；本批只動 `world_ui` 的掛載幾行 |
| #509 (2) 三個 Patch 型別表驅動 | 不做 | 觸發是第四份作者可覆蓋的資料；本批沒有設定檔（第 11 節第 9 項） |
| #509 (3)(4)(5) | 不做 | 觸發條件與本批無關（鍵盤-only、跨 stage、sdl 突變目錄） |
| #509 (6) `kMousePointer` | **這次做**（第 4.2 節） | 觸發「P5 開卡」；`client_main.cpp` 那一處留著（第 10 節） |
| #509 (7)＝P3 (2)(3) | 見下兩列 | |
| P3 #507 (1) `world_ui` 硬性依賴 `world_picking`、拆 `ui_picking` | 不做 | 觸發是「只要 HUD 不要指標的 World」或量到成本；本批不改 `world_ui` 的依賴 |
| P3 (2) `PickingOptions` 讀法 backend 各抄一份 | **這次做**（第 4.2 節） | P5、P6 會是第二、三份 |
| P3 (3) picking 關掉時 backend 照跑，「Bevy 在 backend 的 set 掛 run condition」 | **不做**；請主會話改列 | 前提和 Bevy 原始碼不符：Bevy 只在 `ProcessInput`、`Hover` 掛 run condition，`Backend` 沒有（`bevy_picking/src/lib.rs:401-410`），backend 照跑、hover 不處理——和 GYO 現在一樣（`StepPickingEvents` 讀掉）。`PointerRays` 也照算（第 4.1 節） |
| P3 (4) 測試 World 的 units builder | 不做 | 觸發是 `tests/common/ui/` 加依賴；本批的測試在自己的目錄 |
| `IsDragPair` 和 Bevy 不同（第 430 行，#474 轉交） | **不改**；交使用者知道（第 14 節 Q2） | 讀了 Bevy：拖開始那一幀（`events.rs:1197-1205`）與 `DragOver`（`:1236-1242`）排除被拖的本身，但 hover 那一段（`:951-972`）不排除，所以**下一幀起**本身會收 `DragEnter`、放開時收 `DragDrop`（`:1128-1140`）。Bevy 自己前後不一；P1 宣告 D6 已寫過這件事，使用者定 Q1＝A（本身從不收拖的事件，`-1210-approve-485-start-q1-a`）。對齊 Bevy＝推翻 Q1＝A，而且要選 Bevy 哪一半 |
| #496 P2 留下的 (2) 每幀深拷貝、`UpdatePickingInteraction` 的 O(N×P)（第 210 行） | 不做；請主會話把 P5、P6 加進那列的範圍 | 觸發是「第一次量 picking 每幀成本，或指標數、節點數明顯變大」。P5、P6 每幀是「射線數 × sprite 數」「射線數 × collider 數」的線性掃描（沒有寬相位，同 Bevy sprite backend 與 `physics_3d` 的查詢），沒量過；沒有產品用，量級現在是 0 |
| picking D5 只是讀碼推論（第 222 行） | 不做 | 本機仍沒有 Rust 工具鏈；P5、P6 不改 hover 的規則 |
| `CanvasPoint` 由遊戲自己重算（第 431 行） | 不做 | 觸發是動 `world_ui` 座標或 UI backend；本批不動 |
| 按 Esc 的那一幀 picking 自己取消拖曳（第 432 行） | 不改；**原因已查到**，請主會話改列 | 第 4.6 節：`cancel_drag_key` 預設 `"Escape"` → `CancelDrag`（`WorldPickingModule.cpp:220-224`），P2 定的行為。讀碼確認，沒有跑重現 |

## 13. 待開卡清單（〈後續的觸發與開卡〉第 1 項）

| 項目 | 觸發條件 | 估時 |
|---|---|---|
| mesh 射線的 3D backend（`mesh_picking`，Bevy `MeshPickingPlugin`；要處理 `HandedModel` 沒有 CPU 頂點、蒙皮） | 第一個要點「畫出來的 mesh」而不是 collider 的產品或工具（例：`model_viewer` 點選 mesh／骨頭） | 6～8 h |
| 產品接上 `sprite_picking`／`physics_picking`（Frame World 要有 collider 或 sprite 的點選目標） | 第一個用指標點 2D sprite 或 3D 物件的產品卡（例：安全屋改成滑鼠點物件） | 依產品 |
| 2D 的 `Shape2d`／2D mesh 點選 | 有 2D 產品點名 | 2～3 h |
| 共用射線 `PointerRays`（只在 Q3＝B 時） | 第二個射線類 backend（mesh picking、或 P5 改射線式） | 1.5 h |

## 14. 要使用者定的

- **Q1 做哪幾個**（第 2.1 節）：A 兩個都做（推薦，13.5 h）；B 只做 P6（約 9 h）；C 只做 P5；D 都不做、改待開卡（等於推翻 Q6＝A）。
- **Q3 P5 用射線還是 `ViewportToWorld2d`**（F0）：A 照 Bevy 用射線（推薦：3D 旋轉的 sprite、透視相機也對；和 P6 共用 `PointerRays`）；B 照研究第 8 節用 `ViewportToWorld2d`（sprite 平行於畫面時才對；`PointerRays` 不做、P6 自己算射線，約省 1 h）。研究收尾時使用者核准的是 B 的寫法，所以 A 是推翻研究的一列，要使用者定。
- **Q2 `IsDragPair`**（第 12 節）：照舊 Q1＝A（推薦：Bevy 本身前後不一，A 是一致的那一種）；或改成 Bevy 的某一半（要另開一張改 P1 的卡，會改 `StepPicking` 的判定）。本卡不改，這題只是讓使用者知道讀 Bevy 的結果。

## 15. 敵對式檢查與處置（修訂 1）

Opus／high，只給本頁與開卡 brief。11 項：

| # | 等級 | 指摘 | 處置 |
|---|---|---|---|
| 1 | blocker | P5 改成射線式沒寫成偏離，`PointerRays` 的觸發前提是自己造的（研究 `:480` 寫 `ViewportToWorld2d`、`:261`「只有 physics 一個」） | 接受。加 F0、前提表兩列、Q3；`PointerRays` 改成依 Q3 |
| 2 | should | 錯誤的後果：World Interrupted、縮放在射線前就查；`Unsupported` 不會發生；`KernelError` 要轉 | 接受。第 4.4 節照實寫，仍照 `physics_3d` 不開例外（卡片判第 5 項） |
| 3 | should | F7 寫「同 Bevy」錯了，Bevy 當 1×1 | 接受。改成偏離 |
| 4 | should | `PointerRays` 不正規化的契約沒寫、和 Bevy 不同；半開視區沒列偏離 | 接受。改成正規化（同 Bevy），遠平面由 backend 算；P6 改無限射線（拿掉 F4）；加 F10 |
| 5 | should | 〈後續小事〉第 210、222 行漏判 | 接受。第 12 節加兩列 |
| 6 | should | 相機在 collider 裡、3D 沒有冒泡、`ChildOf` 與縮放的不對稱 | 接受。第 4.4 節、第 3.2 節 (d)(e)、測試 P6-8 |
| 7 | nit | Bevy 停用時不重算射線 | 接受。改成不重算、測試 R8 |
| 8 | nit | 別家對照：bevy_rapier 2D、avian 查 active、Bevy 蒙皮 | 接受。改表；蒙皮已查（打 bind pose） |
| 9 | nit | backend 不排序 | 接受。P5 只定回報順序 |
| 10 | nit | `client_main.cpp:164` 不會文字衝突 | 接受。本批改這一行，拿掉待開卡列 |
| 11 | nit | 突變 `physics-pick-unnormalized-depth` 和設計不合 | 接受。改成 `physics-pick-depth-from-origin` |

## 16. 動工前核准、實作與審查的處置（修訂 2）

**動工前核准**（主會話轉，HANDOFF `v8-arch-gyo2-1216-approve-wave1`）：使用者 2026-12-16 原話「照建議，都核准」。Q1＝A（P5、P6 都做，13.5 h、停止線 20 h）；Q3＝A（射線＋共用 `PointerRays`，偏離研究 F0，照 Bevy）；Q2 照告知不改。動工 19:15（merge `origin/gyo2` 後），第一個實作 commit `cb051f648`。

**和本頁不同的地方**（卡片判）：

1. Q1 的 `RayHits` 測試放在 `tests/common/physics_3d/WorldTests.cpp`（World 查詢的既有檔），不是第 7 節寫的 `QueryTests.cpp`（純查詢）。
2. backend 測試的共用部分（小 World、指標、作者的射線、記錄命中與事件）收成 `tests/common/world_picking/PickingBackendSupport.hpp`，`sprite_picking`、`physics_picking` 的測試共用。
3. `world_picking` 的測試 World 要帶 `transform`、`camera`：`UpdatePointerRays` 讀相機的元件，型別沒登記時 World 建不起來。
4. 突變 `ray-hits-skips-scale` 和既有的 `p3-scale-not-checked` 同一個 `find`，照目錄的規則併進後者（cases 加 `world: RayHits*`，expect 兩個標籤都要）；`sprite-bounds-ignores-anchor` 是既有的 `p2-anchor-ignored` 搬 `find`，另加 `p2-bounds-rect-ignored`。

**審查**（範圍 `d839de009..cb051f648`；子 agent 不能寫檔，結論存入主 checkout `build/evidence/v8-arch-gyo2-picking-p5-p6/`）：設計審查 general-purpose Opus／high（blocker 0、should 4、nit 9）；純淨 Code Review `pure-code-reviewer` Fable／high（高 1、中 4、低 10、測試 5）。

| 指摘 | 處置 |
|---|---|
| 設計 S2、純淨 高-1：透視的 `Camera2d` 畫 sprite 卻點不到（F1、F2「畫＝點」與 PK-12 矛盾）；`PointerRays` 丟掉遠平面，backend 各自補 | 改。**F11**：`PointerRays::Entry` 加 `length`（`ViewportToWorld` 近→遠的長度），`Set` 內正規化；`sprite_picking` 用它、不看投影，透視的 `Camera2d` 也點得到。Bevy 的 `RayMap` 只存正規化的射線，sprite backend 從正交投影算回長度（`picking_backend.rs:156,191`），所以只收正交；GYO 的 `Queue2d` 不看投影，照 F2 收。膠水：一個欄位。相機有縮放時的遠平面也因此和畫的一致（純淨 高-1、設計 N6）。`physics_picking` 不用 `length`（第 4.4 節：無限，同 avian、bevy_rapier） |
| 設計 S3、純淨 中-1：picking 停用時 backend 拿舊射線照算，`physics_picking` 可能因縮放讓 World 中斷 | 改，推翻第 15 節 #7（照 Bevy 不重算）。**F12**：picking 不跑時 `PointerRays` 是空的。Bevy 照跑沒事是因為它的 backend 不回錯；GYO 多了錯誤路徑，而那時的命中本來就被丟掉。測試 R8 改成「停用時沒有射線」 |
| 設計 S1：`wpk-backend-mount-ignores-options`、`wpk-options-of-ignores-given` 會因 stage 順序（DE5）建不起來，記成 failed | 改測試的組法：測試自己的 System 照 `PickingOptionsOf` 給的 stage 掛，`BackendMount` 的回傳值在 build 裡記下直接比（schedule、stage、sets） |
| 設計 S4、N1：scale factor 的換算、左上緣含沒測 | 加案（`[wpk-rays-logical-pixels]`、`[wpk-rays-open-left]`）與突變 |
| 設計 N1 後半、純淨 低-3 後半：沒掛 `CameraTarget` 退回 `kMainTarget` | 拿掉退回：`camera` 的 `UpdateCameras` 只算有 `CameraTarget` 的相機，沒掛的不會 `valid`，退回走不到。Query 直接讀 `CameraTarget` |
| 設計 N8 | 補直接依賴：`world_picking` → `transform`（PK-10 加一項，合併前核准列出）、`sprite_picking` → `image`（PK-14） |
| 設計 N9、純淨 低-1、低-6 | 拿掉多餘的 `World.hpp`、沒有呼叫者的 `PointerRays::Of`、`PickSprites` 多餘的早退 |
| 設計 N2、N3、N4、N5 | 文件補述（picking 頁第 4、5 節）：斜放 sprite 跨近遠平面時畫與點不同、`sprite_render` 不建貼圖的圖仍點得到、作者的射線蓋過同一個 `(pointer, camera)`、2D 與 3D 相機不要同 `order` |
| 純淨 中-2：sprite 畫不畫、畫在哪層的規則在 `sprite_picking` 另寫一份（圖的大小、`values[14]`、`LayersOf` 第五份） | 不在本批改，列〈後續小事〉：`render` 提供純函式（圖的大小、畫的 z、`RenderLayers` 的遮罩）給 `sprite_render`、`camera_render`、`mesh_render`、`effect_render`、`sprite_picking` 共用；要動四個既有 Module |
| 純淨 中-3：`physics_picking` 寫死（全部 `Camera3d`、全部 collider、無限、不傳 filter） | 不改：第 4.7 節 F5、F6 已定（沒有點名需求；avian 的 `require_markers` 等產品要時再加）。預設就是全部 |
| 純淨 中-4：錯誤讓 World 中斷、取決於滑鼠位置 | 不改：第 4.4 節與 PK-13 已寫明的後果（照 `physics_3d` 把縮放的 collider 當不支援的資料）；F12 後停用時不會發生 |
| 純淨 低-2、低-4、低-5、低-7～低-10、測試 1～5 | 不改。低-4（`PickOrder` 的 layer 0／1 沒有具名常數）要動 `Hits.hpp`（停止條件 2 的檔），列〈後續小事〉；低-7 零法線照 avian；其餘是寫法的取捨，不影響契約 |

**停止條件**：都沒碰到。既有測試的判定沒改；`picking` 的契約、Kernel、#474 的檔（`client_main.cpp:164` 一行除外）都沒動。

## 修訂紀錄

- 2026-12-16 修訂 0：新頁。
- 2026-12-16 修訂 1：敵對式檢查的處置（第 15 節）：P5 射線式寫成偏離 F0 並加 Q3；`PointerRays` 正規化、停用時不重算；P6 射線無限、錯誤與相機在 collider 裡的後果；F7 改偏離、加 F10；〈後續小事〉加兩列；`client_main.cpp:164` 本批改。
- 2026-12-16 修訂 2：動工前核准與實作（第 16 節）：和本頁不同的四點；設計審查與純淨 Code Review 的處置，加 F11（`PointerRays` 帶長度、`sprite_picking` 不看投影）、F12（停用時射線是空的，推翻第 15 節 #7）；PK-10 加 `transform`、PK-14 加 `image`。
- 2026-12-17 修訂 3：合併前核准（使用者原話「照建議，都核准」，HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`，PK-10、PK-11、PK-12、PK-14）；第 4.7 節偏離表加 F11、F12（偏離 Bevy 的出處）。
