<!-- batch: old-architecture-plans-math-foundation -->
# Math 基礎統一：分批計畫與進度

更新：2026-10-04。Owner：Engine（新增模組 `GYO::Math`）。
**全部批次完成並合併（2026-10-04，最後為 #27 `fdc72e9`）。後續的純量 Min／Max／Clamp 統一也已合併（#28 `574ae32`）。**

GYO 的向量、矩陣、四元數和常用運算在 Render、Model、Collision、Ui 與 `object_fps_pvp` 各自定義，
兩份 `Matrix4` 的儲存順序與預設值也不同。本計畫新增最底層模組 `GYO::Math`，
把型別、運算與座標慣例收斂成單一實作。

先讀 [核准版計畫](PLAN.md)（契約、逐項處置、批次與驗收）和 [交接](HANDOFF.md)。

## 已定案方針（2026-10-03）

1. 舊名稱完全移除，不留別名；engine 與 active 程式碼只使用 `Engine::Math::*`。
2. 每個運算只保留一種實作；接受浮點結果改變，但每處改變都要量測並記錄。
3. Math 定位為完整基礎庫，Architecture Delta 逐項說明收錄理由。
4. `object_fps_pvp` 中 29 個從未編譯的 `.cpp` 一起遷移，以逐檔 syntax-only 檢查驗證。
5. 追加：依使用者的樹狀圖補齊常用結構：Linear Algebra（`Vec2/3/4`、`Matrix3/4`、`Quaternion`）、
   Geometry（`Ray`、`Plane`、`Sphere`、`Aabb`、`Capsule`、`Segment`、`Triangle`）、Scalar／Utility（見 PLAN 1.1、1.2、1.5）。
6. 向量命名為 `Vec2/Vec3/Vec4`，純量用後綴（`Vec3d`、`Vec2i/Vec3i`）。
7. 分界：Math 為基礎數學型別加純幾何運算；Collision 為碰撞判定、接觸、穿透、掃掠的領域演算法（見 PLAN 1.6）。

範圍不含未啟用產品（`object_fps`、`object_fps_v2`、`tools/object_fps_preview`），這些不做任何修改；
舊名稱移除後它們重新啟用時需要先遷移，見 [未啟用產品的遷移清單](inactive_products.md)（B7）。

## 進度

| 批次 | 建議檔位 | 狀態 | 交付邊界 |
|---|---|---|---|
| B0 基線 | medium | 完成，2026-10-03，PR [#17](https://github.com/yojinn-io/GYO-Engine/pull/17) 已合併 | core／test 基線、依賴圖、29 檔 syntax-only 基線、本文件與 HANDOFF |
| B1 `GYO::Math` | high（慣例與數值 xhigh） | 完成，PR [#18](https://github.com/yojinn-io/GYO-Engine/pull/18) 已合併 | 新模組（依樹狀圖的完整型別）、`gyo_math_tests`、characterization、`docs/architecture/math.md` 初稿 |
| B1b 浮點收縮統一 | medium | 完成，併入 #18 合併 | 全專案 `-ffp-contract=off`，文件與量測方式更新 |
| B2 Collision | high（double 路徑 xhigh） | 完成，PR [#19](https://github.com/yojinn-io/GYO-Engine/pull/19) 已合併 | `Collision::Float3/Aabb/Capsule` 移除；raycast 接收 `Math::Ray`、sweep 接收 `Math::Segment`；`VerticalCapsule` 保留 |
| B3 Model | high（矩陣與四元數 xhigh） | 完成，PR [#20](https://github.com/yojinn-io/GYO-Engine/pull/20) 已合併 | `Model::Vec2/Vec3/Quaternion/Matrix4`、`Multiply`、`TransformPoint` 移除；`Transform`、`ToMatrix` 保留 |
| B4a Render 型別 | high | 完成，PR [#21](https://github.com/yojinn-io/GYO-Engine/pull/21) 已合併 | `Render::Float2/Float3/Rect` 移除；PrimitiveMesh、ColorTransform、RenderQueue 改用 Math；漂移已記錄 |
| B4b Render 矩陣 | xhigh | 完成，PR [#22](https://github.com/yojinn-io/GYO-Engine/pull/22) 已合併 | `Renderer.cpp` 改用 Math 慣例與 `ToShaderMatrix`；memcmp 逐位元相同，漂移 0 |
| B5 Ui／ui_editor | high | 完成，PR [#23](https://github.com/yojinn-io/GYO-Engine/pull/23) 已合併 | `UiFloat2/UiRect` 移除；sRGB、`IntersectRect`、`ConvertRect` 統一；gyo.ui golden 與精確 layout 鎖定；`ClipSprite` 非有限值一律報錯 |
| B6a pvp 模擬層 | xhigh | 完成，PR [#24](https://github.com/yojinn-io/GYO-Engine/pull/24) 已合併 | `fps::Float3` 移除，`fps::Float2` 改名 `GroundPoint`；`match_domain` helper 改用 Math；全模擬 digest 與 characterization 測試 |
| B6b pvp 表現層 | high | 完成，PR [#25](https://github.com/yojinn-io/GYO-Engine/pull/25) 已合併 | `app_support` 與 `SnapshotTimeline` 改用 Math；muzzle 與第三人稱武器位置改用 `Math::ComposeEulerXYZ`（renderer 的提交契約）；acceptance 的量測維持獨立 |
| B6c pvp 未編譯檔 | high | 完成，PR [#26](https://github.com/yojinn-io/GYO-Engine/pull/26) 已合併 | 29 檔遷移與 syntax-only 驗證 |
| B7 收尾 | medium | 完成，PR [#27](https://github.com/yojinn-io/GYO-Engine/pull/27) 已合併 | 文件定稿、grep 稽核、未啟用產品破損清單、Architecture Report |
| 後續：純量 Min／Max／Clamp 統一 | high | 完成，PR [#28](https://github.com/yojinn-io/GYO-Engine/pull/28) 已合併 | min／max／clamp 統一使用 GYO 自己的 `Math::Min／Max／Clamp`（所有算術型別，bool 除外）；`GYO::Engine` 連結 Math；測試與 acceptance 維持 std 作為 oracle |

```text
B0 -> B1 -> B1b -> B2 -> B3 -> B4a -> B4b -> B5 -> B6a -> B6b -> B6c -> B7 -> 後續（純量 Min／Max／Clamp）
```

## 執行規則

- 每次只執行使用者指定的批次；一批一個 PR，commit 與 PR 用日語。例外：2026-10-04 使用者暫離時指示連續完成 B6b–B7，PR 疊在前一批上，合併由使用者決定（見 HANDOFF 決策紀錄）。
- 每批開始、里程碑、停止時更新本表、HANDOFF 與 dev_log，然後停止，不自動開始下一批。
- 主對話檔位由使用者決定；表中檔位是建議值。
- 使用者決定本計畫全程使用 ultracode（2026-10-03，B4b 起明定）：每批的盤點、實作、驗證與審查都以多 agent workflow 進行。
- 出現非預期回歸、範圍擴大，或 PvP authority 漂移超出 reconciliation 能吸收的程度時，停下回報並重新規劃。
