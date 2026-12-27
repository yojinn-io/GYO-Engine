<!-- spec -->
# 從傳送門看到另一邊（`engine/modules/portal_view`）

更新：2026-12-27（新頁，`v8-arch-gyo2-portal-view`）。由來：[宣告](portal-declaration.zh-Hant.md)第 4.2、4.3 節（2026-12-26 動工前核准）。**Design Invariants 的文字：使用者 2026-12-27 合併前核准**（原話「照建議」，經主會話轉達；決定代號 `v8-arch-gyo2-portal-rd-36-pv-1-4-approved`）。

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

- `layers`：另一邊要看到的層。不含只屬於玩家的東西，例如手上的槍。自己的門面層寫了也不畫；別台 `PortalViewer` 的門面層不能寫。
- `surfaceLayer`：門面專用的一層。玩家的相機的 `RenderLayers` 要有它，別的相機不能有，因為圖是照這位玩家的位置畫的。
- `surfaceDepth`：門面往門洞裡做多深，預設 0.2 m。要大於相機近平面的角落伸到的距離；比近平面還近的東西深度都一樣，門面背後的板子就可能蓋過門面。

作者還要做到：

- 相機和它的父實體不縮放；`PortalViewer` 不放在 `PortalCamera` 上。
- 相機與門在 `PortalView::UpdateSet` 之前移動好。
- 每個門洞後面是空的，深度取 `kOrdinaryWithin`（0.2 m）與 `surfaceDepth` 較大的那個。地面和門框可以從門洞延伸進去，門面會蓋住它們。
- **門面後面放一片素色的板子。** 別的相機、門相機（看到另一扇門時）、門面剛做好的那一幀（門出現、玩家的相機換了目標），看到的都是它。
- 讀場地資料時，自己用 `Portal::PassageFrom` 檢查每扇門。寫錯的門在這裡只是不亮，不會說出原因。
- 別的相機畫的圖（監視器、小地圖）要從門裡看得到時，那台相機的 `order` 要比玩家的相機小 2 以上，因為門相機是玩家的相機減 1。
- **會回滾的 World**：替每個 `PortalCamera` 和它的 `surface` 加上 `Rollback::KeepThroughRollback`。沒加的話，回滾到它們做好之前會把它們刪掉；Module 會收乾淨、重做一套，但那一幀會看到板子。

門相機帶 `PortalCamera`，作者可以認出它。Module 寫它的 `Camera`、`CameraTarget`、`Projection`、`Transform`、`RenderLayers`，並讓 `Msaa`、`Letterbox`、`ClearColorConfig` 跟著玩家的相機；其餘不碰：

- 玩家的相機設成不清除（`Mode::None`）時，門相機用 World 的 `ClearColor`。它的圖上沒有別的相機先畫過，不清就會留著前幾幀的內容。
- **有燈光時**，門相機的 `Exposure`、`Tonemapping`、`ColorGrading` 要由作者放。門相機的圖是 8 位元，有光的材質在畫這張圖時就把光變成顏色，門面只是照貼：玩家的相機不是 `Hdr` 時，不會再補上它自己的調色；是 `Hdr` 時，會再作用一次。
- 天空、霧要不要加，也由作者決定。

## 3. 門面為什麼是淺盒

人穿過門的前一刻，眼睛正好在門洞的平面上。門面只是一片的話，從它自己的平面看是一條線，會露出後面。所以門面是開口朝外的淺盒：背面與四個側面都照螢幕位置讀同一張圖，形狀看不出來。

盒子的背面每邊往內縮 5%，只有前緣貼著門洞。不縮的話，盒底和延伸進來的地面在同一個平面，誰蓋住誰會不穩定。

眼睛離門洞不到 0.2 m 時，切掉用的平面離眼睛太近，深度會不準，所以改用一般的近平面。這時門相機和那邊的門洞之間不能有東西，這就是上面「門洞後面是空的」的由來。算的是到門洞的距離，不是到它那個平面的距離：站在門洞旁邊時，中間隔著那邊的牆，還是要切。

## 4. 花多少

門相機把另一邊畫一次。量法不開視窗、不看時鐘，每次結果相同：`portal_view.module` 的「the regions and vertices a portal's camera draws」用 64 個區塊、每塊 6,144 個頂點的地面，從 3 m 外看進門，印出門相機送去畫的區塊與頂點，並和「只算門洞輪廓以內」比較。

```bash
gyo_portal_tests "--test-case=portal_view: the regions*" -s
```

2026-12-27 的數字：門相機 28 塊、172,032 個頂點；門洞輪廓以內 8 塊、49,152 個頂點。

另外兩項成本：

- 每扇門不管看不看得到，都一直佔一張和玩家的目標一樣大的圖。
- 有投影的方向光時，門相機和別的相機一樣，多畫自己的一組陰影。

## Design Invariants

<a id="pv-1"></a>
**PV-1 職責。** 每個 `PortalViewer` 和每扇門，剛好有一台門相機、一張圖、一個門面。`PortalViewer` 或門不在了，就一起收掉；目標換成別的大小，或三樣裡有一樣被別人拿掉，就整套收掉重做，不留下剩的，也不刪別人的實體。只依賴 `portal`、`camera`、`transform`、`render`、`world_render`，不連渲染 World 的單位。守衛：`portal_view.module`「a portal or a viewer that goes…」「what someone else takes away…」「a World put in the place…」、`gyo_expect_links(gyo_portal_view …)`，突變 `pv-keep-*`。

<a id="pv-2"></a>
**PV-2 看到的是另一邊。** 門相機的位置，是帶 `PortalViewer` 的相機這一幀的位置經過 `Passage` 換算的結果，鏡頭、viewport、letterbox 相同，所以另一邊的每一點，都出現在「直接接在門洞後面」時會出現的地方。它在那台相機之前畫。它和那邊門洞之間的東西不出現；眼睛離門洞不到 `kOrdinaryWithin` 時不切，由作者保持空的。守衛：`portal_view.module` 位置、切掉、父實體三案，`sdl_gpu.portal`，突變 `pv-place-*`、`pv-cut-*`。

<a id="pv-3"></a>
**PV-3 看不到就不畫。** 帶 `PortalViewer` 的相機在門的背面、門面不在它的視錐裡、它不畫門面那一層、它關著（`Camera::active`）或不是透視，或門寫錯（`PassageFrom` 回報錯誤）時，門相機和門面一起關掉，那一幀的 pass 和沒有門時相同。門在畫面裡時，只多這一扇門的一台相機。守衛：`portal_view.module` 看不到、不畫那一層兩案，突變 `pv-off-*`。

<a id="pv-4"></a>
**PV-4 門面不露出後面。** 門面蓋滿門洞，並往裡做 `surfaceDepth` 深，開口朝外，只有前緣貼著門洞，不投影；從門洞的正面到它的平面上，看到的都是另一邊，不是地面、門框或後面的板子。只畫一層：門相機不畫門面，所以從門裡看到的另一扇門是素色的板子。守衛：`portal_view.module` 門面一案，`sdl_gpu.portal`，突變 `pv-surface-*`。

### 已知限制

- **門相機不縮到門洞的大小**（使用者 2026-12-27 決定這一輪不做，Q2-A；原因寫在 [portal.zh-Hant.md](portal.zh-Hant.md) 的〈已知限制〉）。差多少用第 4 節的量法量。
- **`farClip` 以外不畫**：門相機有切掉用的平面，所以比 `farClip` 遠的部分會切掉；一般的相機會把它夾在遠平面上照樣畫（RD-36）。
- **門面剛做好的那一幀看到的是板子**：門相機在這一幀的末尾才建好，下一幀才有圖。
- **`Letterbox` 加上或拿掉的那一幀**，門裡的畫面還是照舊的邊框，會錯開一幀。只改數值時沒有這個問題。
- **玩家的相機畫在圖上、又用 `TargetUpdate` 停止更新時**，門相機照樣每幀畫。要停就把玩家的相機關掉。
- **用 `CarryOver` 把 `RenderTargets` 帶到新的 World 時**，舊的門相機的圖會跟著過去，由作者先釋放。
- **用 `ScreenTextureMaterial` 抖動淡出（`lod_fade`）的兩個 shader 變體只驗過編譯與連結**，沒有比過畫面。門面不使用淡出。

### Replacement Criteria

- **RC-PV1**：門要看到門（走廊裡兩扇相對的門）。要多層的圖，或改用 stencil 在同一張圖上畫。
- **RC-PV2**：門相機的像素成本超過預算（宣告第 9 節）。圖要能比玩家的目標小，或只畫門洞那一塊。
