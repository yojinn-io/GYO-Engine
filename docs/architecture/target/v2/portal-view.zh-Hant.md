<!-- spec -->
# 從傳送門看到另一邊（`engine/modules/portal_view`）

更新：2026-12-27（新頁，`v8-arch-gyo2-portal-view`）。由來：[宣告](portal-declaration.zh-Hant.md)第 4.2、4.3 節（2026-12-26 動工前核准）。**Design Invariants 的文字：暫定，合併前要使用者核准。**

Owner：架構。程式：`engine/modules/portal_view/`（`GYO::Engine::PortalView`，target `GYO::PortalView`，登記單位 `PortalViewModule`，預設不帶）。行為測試：`tests/common/portal/PortalViewTests.cpp`；實際的畫面：`plugins/sdl_gpu/tests/PortalTests.cpp`。門通到哪裡、有沒有穿過，在 [portal.zh-Hant.md](portal.zh-Hant.md)。

## 一個例子

玩家站在箱子前 3 m，看著門洞。200 m 外的房間裡，有一台相機站在「如果玩家已經穿過門，會在的位置」，也就是房間的門後面 3 m，畫下房間。箱子的門洞裡有一個面，把這張圖貼在它在畫面上的位置，看起來就像直接看進房間。

```text
玩家的相機（PortalViewer）
└─ 每扇門
   ├─ 門相機（PortalCamera）   站在另一邊，比玩家的相機先畫，畫在自己的圖上
   │                            它和那邊門洞之間的東西切掉
   └─ 門面                      在這邊的門洞裡，照螢幕位置讀那張圖
```

門相機站在房間的門後面，中間隔著房間的牆，所以要切掉（`PerspectiveProjection::nearClipPlane`，[render.zh-Hant.md](render.zh-Hant.md) RD-36）。

## 1. 位置與依賴

```text
GYO::Portal、GYO::Camera、GYO::Transform、GYO::Render、GYO::WorldRender ◄── GYO::PortalView
```

在來源 World，只有 Client 用。渲染 World 把門相機當成一般的相機畫，不認得門。剔除用 `visibility`，由產品自己帶；沒帶也能用，只是整個 World 都送去畫。Bevy 沒有這個 Module，只有一面鏡子的範例（`examples/3d/mirror.rs`），做法相同。

## 2. 作者放什麼

在一台透視的 `Camera3d` 上放 `PortalViewer`：

- `layers`：另一邊要看到的層。不含只屬於玩家的東西，例如手上的槍。
- `surfaceLayer`：門面專用的一層。玩家的相機的 `RenderLayers` 要有它；別的相機和 `layers` 不能有，因為圖是照這位玩家的位置畫的。
- `surfaceDepth`：門面往門洞裡做多深，預設 0.2 m。要大於相機近平面的角落伸到的距離。

作者還要做到：

- 相機和它的父實體不縮放。
- 相機與門在 `PortalView::UpdateSet` 之前移動好。
- 每個門洞後面 0.2 m（`kOrdinaryWithin`）以內是空的。
- **門面後面放一片素色的板子。** 別的相機、門相機（看到另一扇門時）、門剛出現的那一幀，看到的都是它。

門相機帶 `PortalCamera`，作者可以認出它：對所有 `Camera3d` 做的設定（調色、天空、霧）要不要加在門相機上，由作者決定。Module 寫它的 `Camera`、`CameraTarget`、`Projection`、`Transform`、`RenderLayers`，並讓 `Msaa`、`ClearColorConfig`、`Letterbox` 跟著玩家的相機；其餘不碰。圖是 8 位元，玩家的相機的 tonemapping 與調色只作用一次。

## 3. 門面為什麼是淺盒

人離門 5 cm 時，相機的近平面已經伸過門洞；門面只是一片的話會被切掉，露出後面。所以門面是開口朝外的淺盒：背面與四個側面都照螢幕位置讀同一張圖，形狀看不出來。

離門不到 0.2 m 時，切掉用的平面離眼睛太近，深度會不準，所以改用一般的近平面。這時門相機和那邊的門洞之間不能有東西，這就是上面那條「門洞後面是空的」的由來。

## 4. 花多少

門相機把另一邊畫一次。量法不開視窗、不看時鐘，每次結果相同：`portal_view.module` 的「the regions and vertices a portal's camera draws」用 64 個區塊、每塊 6,144 個頂點的地面，從 3 m 外看進門，印出門相機送去畫的區塊與頂點，並和「只算門洞輪廓以內」比較。

```bash
gyo_portal_tests "--test-case=portal_view: the regions*" -s
```

2026-12-27 的數字：門相機 28 塊、172,032 個頂點；門洞輪廓以內 8 塊、49,152 個頂點。

## Design Invariants

<a id="pv-1"></a>
**PV-1 職責。** 每個 `PortalViewer` 和每扇門，剛好有一台門相機、一張圖、一個門面。玩家的相機或門不在了，就一起收掉；玩家的相機換了大小不同的目標，就重做。只依賴 `portal`、`camera`、`transform`、`render`、`world_render`，不連渲染 World 的單位。守衛：`portal_view.module`「a portal or a viewer that goes…」、`gyo_expect_links(gyo_portal_view …)`，突變 `pv-keep-*`。

<a id="pv-2"></a>
**PV-2 看到的是另一邊。** 門相機的位置是這一幀的玩家相機經過 `Passage` 換算的位置，鏡頭、viewport、letterbox 相同，所以另一邊的每一點，都出現在「直接接在門洞後面」時會出現的地方。它在玩家的相機之前畫。它和那邊門洞之間的東西不出現；離門不到 `kOrdinaryWithin` 時不切，由作者保持空的。守衛：`portal_view.module` 位置、切掉、父實體三案，`sdl_gpu.portal`，突變 `pv-place-*`、`pv-cut-*`。

<a id="pv-3"></a>
**PV-3 看不到就不畫。** 玩家的相機在門的背面、門面不在它的視錐裡、它不畫門面那一層、它自己不畫，或門寫錯（`PassageFrom` 回報錯誤）時，門相機和門面一起關掉，那一幀的 pass 和沒有門時相同。門在畫面裡時，只多這一扇門的一台相機。守衛：`portal_view.module` 看不到、不畫那一層兩案，突變 `pv-off-*`。

<a id="pv-4"></a>
**PV-4 門面不露出後面。** 門面蓋滿門洞，並往裡做 `surfaceDepth` 深，開口朝外，不投影；相機貼到門洞平面上，看到的仍是另一邊。只畫一層：門相機不畫門面，所以從門裡看到的另一扇門是素色的板子。守衛：`portal_view.module` 門面一案，`sdl_gpu.portal`，突變 `pv-surface-*`。

### 已知限制

- **門相機不縮到門洞的大小**（使用者 2026-12-27 決定這一輪不做，Q2-A；原因寫在 [portal.zh-Hant.md](portal.zh-Hant.md) 的〈已知限制〉）。差多少用第 4 節的量法量。
- **`farClip` 以外不畫**：門相機有切掉用的平面，所以比 `farClip` 遠的部分會切掉；一般的相機會把它夾在遠平面上照樣畫（RD-36）。
- **門出現的第一幀看到的是板子**：門相機在這一幀的末尾才建好，下一幀才有圖。
- **用 `ScreenTextureMaterial` 抖動淡出（`lod_fade`）的兩個 shader 變體只驗過編譯與連結**，沒有比過畫面。門面不使用淡出。

### Replacement Criteria

- **RC-PV1**：門要看到門（走廊裡兩扇相對的門）。要多層的圖，或改用 stencil 在同一張圖上畫。
- **RC-PV2**：門相機的像素成本超過預算（宣告第 9 節）。圖要能比玩家的目標小，或只畫門洞那一塊。
