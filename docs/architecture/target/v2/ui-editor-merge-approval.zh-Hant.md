<!-- batch: old-architecture-target-v2 -->
# 合併前核准：ui_editor 與字型的統一方案（`v8-arch-gyo2-tools-ui`）

更新：2026-12-17。**狀態：已合併（2026-12-17，#526 `b903ad2cf`，`-1217-merge-526`；第 2 節三處差異與第 3 節使用者照建議核准）。**

- PR：[yojinn-io/GYO-Engine#526](https://github.com/yojinn-io/GYO-Engine/pull/526)（已合併，base `gyo2`）。
- 宣告：[tools-port-declaration.zh-Hant.md](tools-port-declaration.zh-Hant.md) 第 7.8 節（T4 子批宣告），以及第 7.8.12 節（字型的統一方案）。
- dev_log：[2026_12_16_gyo2_tools_ui_editor.zh-Hant.md](../../../dev_logs/2026_12_16_gyo2_tools_ui_editor.zh-Hant.md)。

要你看的有三件：

- 第 2 節：字型的統一方案和核准文字不同的三點。
- 第 3 節：審查提出、我建議不改的。
- 第 5 節：驗證的數字。

## 1. 做了什麼

### 1.1 ui_editor 本體

照第 7.8 節，12-16 動工前核准，HANDOFF `v8-arch-gyo2-1216-approve-wave1`。

- **中間文件**：讀寫 `gyo.ui_source` v1，不讀 catalog。打開 `gyo.ui` 的檔＝匯入。
- **操作與命令列**：shell 操作表；CLI 有 `validate`、`roundtrip`。
- **GUI**：階層、檢視器、預覽、gizmo、互動模式。
  - 預覽用 world_ui＋ui_render 畫進 render target。
- **未存提問**：`imgui_tool_window` 的「換掉之前」提問與 `ReplacePrompt`，四個工具都接上。
- **AssetStore 的放入值**（Q-T4-2＝A）：
  - 呼叫端給 key，同一個 key 再放＝取代（12-16 定案 B，`-1216-approve-512-526-500`）。
  - 放入值的部分重建：自己的表、store 的單調生命序號、`Add` 回 `Result`（12-17 定案 A，`-1217-approve-526-524-517`）。
  - Engine 那一段的純淨審查做了四輪（Fable／high），第四輪無 bug。

### 1.2 中日文亂碼與字型的統一方案

照第 7.8.12 節。使用者原話是「字型照建議」，HANDOFF `-1217-526-font-as-recommended`。

- **原因**：BIZ UDPGothic 缺 Big5 常用字 5,401 個裡的 396 個。
- **兩個新 Module**：
  - Engine Module `default_fonts`：嵌入 BIZ UDPGothic 與 Noto Sans CJK TC Regular。
  - `world_default_fonts`：建 World 時把清單加進 world_ui 的 UiText，當 fallback。
- **ImGui**：字型改從 `DefaultFonts::Fonts()` 取，以 MergeMode 合併。拿掉 `ToolFontBytes()` 與 `plugins/imgui/fonts/`。
- **接線**：ui_editor 的文件 World 和 Object_PvP 的 Frame World，都在名單裡列了 `world_default_fonts`。
- **下載與實測**：字型、授權檔的大小與 SHA-256 和宣告一致。實測合併後 Big5 常用字缺 0 個；stb_truetype 讀得了 CFF。數字在 dev_log。

## 2. 和核准文字不同之處（字型）

核准的文字有三處和實作後的狀態不一致，請過目。

1. **另立了 `world_default_fonts`**。
   - 核准寫「world_ui 建 World 時經 `UiText::AddFallbackFont` 加同一份清單」。實作改成另一個 Module `world_default_fonts`。
   - 理由：`config/modules.csv` 一列一個 target。這樣分，imgui 只連字型的位元組，不連 world_ui。分法照 `ui`／`world_ui`、`performance_overlay`／`world_performance_overlay`。
   - 代價：列了 Module 名單的 World 要自己列 `world_default_fonts`，和 boot_logo 的規則一樣。這批已列進 ui_editor 的文件 World（`tools/ui_editor/src/gui/EditorWindow.cpp`），以及 Object_PvP 的 Frame World（`games/object_fps_pvp/src/client/ClientWorld.cpp` 的 `ClientFrameWorld`）。
   - 其他會畫 UI、有列名單的 World 都已查過，沒有遺漏。PvP 的 Render／Game／Solo／Match 不畫 UI；object_connect 沒列名單，也不用 world_ui。
2. **頭頂的玩家名稱，這批仍會缺字**。
   - 它由 HUD 自己的 TextContext 畫（`ClientWorld.cpp` 的 HUD 文字），不經 UiText，所以拿不到 fallback。
   - 歸〈後續小事〉「遊戲改用 Engine 預設字型」那一列。那一列本來就寫了 HUD 要接 `Fonts()`。
3. **Q-F2 的理由只說對了一半**。
   - 宣告寫「遊戲自動得到 Engine 的 fallback」。實際上只涵蓋 gyo.ui 的畫面和 overlay，寫宣告時漏了 HUD（第 2 點）。

## 3. 審查提出、我建議不改的

T4 本體的四輪審查，留下的整理項在 dev_log〈後續〉第 1～12 項，這裡不重複。

字型那一段的純淨審查（Fable／high，範圍 `478dd53b2..4e3a3402f`）：

- **已修**：B1、B2、D1、D5、T3（`12587a276`）。
- **建議不改**的如下：

| 項 | 審查的說法 | 建議照舊的理由 |
|---|---|---|
| D2 | 每個 World 複製約 10 MB 並重新驗證字型 | 已改成每個帶這個 Module 的 World 讀一次（B1 的修法）。要完全不複製，得改 text 的公開介面（`FontData` 借用靜態位元組），宣告的停止條件寫了這批不改。列後續 |
| D3 | world_imgui 一定連進 Engine 的字型 | world_imgui 只給工具用，工具都要中日文。要讓 ImGui 不帶 Engine 字型時再拆 |
| D4 | 壞字型在 ImGui 那邊停在 assert，在 UiText 那邊是記錄後照常跑 | ImGui 那邊沿用既有的處理（作者給的不是字型＝程式的錯）。要統一，得改 world_imgui 的錯誤回報形，列後續 |
| D6 | `MergeFontFromBytes` 合併進的是「最後加的字型」 | 照 Dear ImGui MergeMode 的語意；現在只有 world_imgui 的一個迴圈在用。要加圖示字型時再改成指定對象 |
| T1、T2、T4～T6 | 失敗組裝有三份、`AddFont` 與 `AddFallbackFont` 重複、命名、測試的硬編碼 | 整理項，不改行為。列後續 |

這些你如果要改，我會加進〈後續小事〉，不在本 PR 改。

## 4. 後續（已交主會話記進〈後續小事〉）

- **遊戲改用 Engine 預設字型**：刪掉 `assets/object_*/fonts/` 的兩份 BIZ，HUD 接上 `Fonts()`。
  - 觸發：#526 合併，且 #474、#499、#510、#523 都已合併。
- **performance_overlay**：沒給字型時用 default_fonts，不再是啟動錯誤。
- **其他**：dev_log〈後續〉第 1～12 項；上表 D2、D4、T1、T2、T4～T6。

## 5. 驗證

只寫實際跑出來的結果。

- **本機 ctest**（`12587a276`，macOS）：ui 326/326、model 335/335。
- **Object_PvP client 測試**（本機 macOS，只建 object_fps_pvp）：`object_fps_pvp.client.*` 4/4 通過，含新加的 `[pvp-frame-default-fonts]`。突變 `pvp-frame-no-default-fonts`（名單拿掉那一項）killed。
- **Linux 突變重跑**（`478dd53b2`，changed-files）：VALID，131/131 killed。
- **字型那一段的突變**：每條單獨跑，只算預期失敗的才當 killed，結果全部 killed。
  - `fe6137fa0`：6 條。
  - `ef89a6cc0`／`4e3a3402f`：default_fonts 8 條、imgui 3 條、殺它的測試被改過而重跑的 4 條、預覽 1 條。
  - `12587a276`：18 條。
- **跟上 gyo2**：merge 兩次，沒有 rebase。
  - `ecc98e445`：取進 #520、#522、#523、#524 等。衝突在 AssetStore（和 #523「不帶型別的引用」的判法合在一起）、asset 突變目錄、`modules.csv`、asset 頁、PvP 突變目錄。
    - 本機：ui 331/331、model 340/340、PvP 348/348。
    - 改過 find 的兩條 asset 突變 `as-store-edge-type-unchecked`、`as-store-untyped-type-checked` 都 killed。
  - `aa5e0a24a`：取進 #474、#525。衝突在 PvP 的 client 測試（include）和突變目錄，兩邊都保留。
    - 本機：ui 334/334、model 343/343、PvP 351/351。
- **L1**（`9f1120fed`，run 49981660788）：linux-x64、windows-x64、macos-arm64 全部 success。`4e3a3402f`、`ecc98e445` 的 run 都因為 head 過時而取消。
- **merge-tree**：`9f1120fed` 對 `origin/gyo2` 乾淨。
