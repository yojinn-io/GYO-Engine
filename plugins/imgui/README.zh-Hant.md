# Dear ImGui 的三列（`imgui`、`world_imgui`、`imgui_render`）

工具用的 Dear ImGui。設計與取捨在 `docs/architecture/target/v2/tools-port-declaration.zh-Hant.md` 第 4 節；這裡只寫怎麼用。

| 列 | 放在哪 | 做什麼 |
|---|---|---|
| `imgui` | 函式庫（不進 World） | 釘住版本的 Dear ImGui（1.92.5）、嵌進函式庫的 CJK 字型（BIZ UDPGothic，OFL）、32 位元索引、兩半之間交接的資料 `ImguiFrame` |
| `world_imgui` | 文件 World（工具的資料所在） | 這個 World 的 context；把 `input`、`window` 的資料餵給 Dear ImGui；畫組字中的字；幀尾把 draw data 與貼圖的要求抄進 `ImguiFrame`；寫 `TextInputRequest`、`WindowRequest::cursorIcon`、`CopyToClipboard` |
| `imgui_render` | 渲染 World（`extractFrom` 文件 World） | 讀抽出的 `ImguiFrame`：貼圖的要求變成 `RenderTextures` 的操作，畫面變成一個相機 Overlay 的 `Pass2D`。不碰 Dear ImGui 的 context |

## 組一個工具的 `Product`

兩個 World。文件 World 的 units：`entity_ids`、`world_time`、`transform`、`camera`、`input`、`window`、`window_camera`、`world_render`、`world_imgui`，再加後端 `sdl_window`。渲染 World 的 units：`entity_ids`、`render_world`、`camera_render`、`imgui_render`，再加後端 `sdl_gpu`，`extractFrom` 設成文件 World。

- 文件 World 放一個 2D 相機在主目標上（`Camera`、`Camera2d`、`CameraTarget{}`、`Projection`）。UI 畫在這個相機上。
- 工具的 widget 是文件 World 的 System，掛在 `Update`（`ImguiBegin` 在 `PreUpdate`、`input` 的集合之後；`ImguiEnd` 在 `PostUpdate`）。System 裡直接呼叫 `ImGui::…`：那一刻這個 World 的 context 是 current 的，`ImguiEnd` 之後還給執行緒原來的 context。
- 設定：文件 World 的 `options` 放 `WorldImguiOptions`（字的大小、`imgui.ini` 的位置、`ImguiBegin`／`ImguiEnd` 掛在哪）。`imgui.ini` 寫在 `settingsDirectory`，沒給時寫在 `UserDataDirectory(settingsOrganization, settingsApplication)`；兩者都沒有就不存。

## 相機

預設畫在主目標上 `(order, entity)` 最大的那個 active 相機上（照 `world_ui` 的預設相機，Bevy 的 `DefaultUiCamera`）。要指定就寫 `ImguiCamera{camera}`。沒有合格的相機時，Dear ImGui 照跑，但什麼都不畫，也不回錯。座標是那個相機 viewport 的邏輯像素。

## 預覽（把另一個相機的畫面放進 ImGui 視窗）

1. 文件 World 用 `RenderTargets::Create(SourceTargetDesc{TargetSize{w, h}})` 拿一個目標 `t`。
2. 放一個預覽相機，`CameraTarget` 設成 `t`，order 比 UI 的相機小。
3. widget 裡寫 `ImGui::Image(ImTextureRef(static_cast<ImTextureID>(Imgui::ImguiTargetTexture(t))), size)`。

`imgui_render` 把它解成渲染 World 為 `t` 做的貼圖（`TargetTextures::Find`）；預覽相機的 pass 排在 UI 的前面。`t` 放掉之後，那一格是空的，不回錯。

## 檔案對話框

寫 `window` 的 `Message` `ShowFileDialog{tag, kind, filters, defaultLocation}`；之後某一幀讀 `FileDialogResult`（同一個 `tag`：`Chosen` 帶路徑、`Cancelled`、`Failed`）。`Failed` 之後同一個 `tag` 可能再來一次。

## 要知道的事

- Dear ImGui 的斷言（`IM_ASSERT`）接到 `GYO_ASSERT`：每種建置都檢查，例如 `Begin` 沒有配 `End`。
- macOS 上 Dear ImGui 預設把 Ctrl 與 Cmd 對調（`io.ConfigMacOSXBehaviors`，Dear ImGui 自己的預設）；不要的話在 widget 裡關掉。
- 測試在 `plugins/imgui_render/tests/`（兩半一起測），突變在同一處的 `imgui_mutations.json`；對話框的在 `plugins/sdl_window/tests/adapters/sdl/`。
