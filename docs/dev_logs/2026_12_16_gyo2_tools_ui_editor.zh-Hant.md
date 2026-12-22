<!-- batch: 2026_12_16_gyo2_tools_ui_editor -->
# 2026-12-16 工具移植 T4：ui_editor 與中間文件 `gyo.ui_source`（`v8-arch-gyo2-tools-ui`）

Owner：「任務卡」工具移植（主會話 2026-12-04 開）。分支 `claude/gyo2-tools-ui-editor`（開向 `gyo2`，draft PR #526）。主會話與實作者 Opus 5.5／high。宣告：[tools-port-declaration.zh-Hant.md](../architecture/target/v2/tools-port-declaration.zh-Hant.md) 第 7.8 節。

## 前提

1. 動工：使用者 12-16「照建議，都核准」（HANDOFF `v8-arch-gyo2-1216-approve-wave1`）。內容：Q-T4-1 不讀 catalog；`gyo.ui_source` v1、編輯模型、換檔提問照第 7.8 節；**Q-T4-2＝A**（AssetStore 能放入記憶體裡的值，照 Bevy `Assets::add`），不是卡片推薦的 B。估時 32～42 h，停止點 63 h。
2. 模型／檔位（主會話 12-16）：工具部分的實作、設計審查、純粹 Code Review 都是 Opus／high；Engine 那一段（`asset`、`world_asset`）的純粹 Code Review 是 Fable／high。
3. 本機負載：約 12 張卡同時在本機工作，`ninja -j4`、`ctest -j4`，突變一次一條。
4. 基底：`origin/gyo2` `46168d84b`。

## 做了什麼

依第 7.8.9 節的步驟：

- **第 1 步：先驗證畫得進 render target**（scratchpad 的 spike，沒有 commit）。world_ui＋ui_render 把作者持有的 `UiDocument` 經 `Camera2d` 畫進 render target，`ImGui::Image` 取樣得到，不必改 Engine。target 每幀有兩個 pass：相機的 clear，加 ui_render 的 overlay（2 個 draw，其中 1 個取樣字型 atlas）。
- **第 4 步：`AssetStore::Add`**（`ec5b502d2`，之後兩次改寫，見〈審查與修正〉）。最終的形：`Add<T>(key, value)`、`AssetRequests::Add<T>(key, value)`；id＝`"+" + key`；同一個 key 再放＝取代；壽命由 Handle 決定。
- **第 6 步：換檔前先問**（`35ed40272`）。`imgui_tool_window` 的 `CloseGuard` 加「換掉之前」的提問，答案照 Godot 三個：Save、Don't Save、Cancel。Save 只在工具負責存檔時出現，存檔成功才接著換。關窗的提問也補上 Save，共用同一個 modal。model_viewer、item_editor、audio_editor 的 New／Open 都接上；順手刪了 audio_editor 的過時註解。
- **第 2、3 步：核心、shell 操作表、CLI**（`6e4930619`，子代理實作）。
  - `gyo.ui_source` v1 的讀寫經 Engine 的 codec，寫出是不動點。
  - 直接編 `UiDocument`，復原存 256 份快照，一次拖曳算一步。
  - 壞引用照原文保留、跟著復原走。開遊戲的 `gyo.ui`＝匯入。
  - CLI 有 `info`、`validate`、`roundtrip`。
  - `config/tools.csv` 加一列。子代理原本設成 `release=false`，我照 12-04 的決定 A（四個工具都 release）改成 true，gui 變體也設成可打包。
- **第 7.8.2 節 (3)**：修兩處過時的註解（`a1649dfa8`）。
- **第 5 步：GUI 變體**（`f69d037ea`，子代理實作）。
  - 有階層、檢視器、畫布預覽、選檔列（標出壞引用與找不到的檔）。
  - 互動模式：用 picking 的 `Custom` 指標，送到預覽的 render target。
  - 預覽用的圖：讀 PNG，經 `AssetRequests::Add<ImageData>` 放進 store，只在預覽的副本裡換 `texture_asset`。
  - master 的 `TestGizmoAgreesWithUiEvaluator` 改寫成對照 world_ui 排出的版面。

## 審查與修正

- **Engine 那一段的純粹 Code Review 第一輪**（Fable／high，對 `ec5b502d2`）。
  - 指出：放入值用 index 的最高位元和 id 字首 `+`，塞進原本只認 catalog 的結構。
  - 改成（`720b10a08`）：用 `EntryKey` 以型別區分兩張表；公開判別式；`RequestAdded` 不經過 Judge 和 Job；關閉後的 `Add` 回 `StoreClosed`；計數改成等式。順手修好兩條在 `ec5b502d2` 就已經對不到原始碼的突變。
- **設計審查**（Opus／high）：無 blocker。
  - S1：匯入的 id 被當成壞引用擋存檔，和第 7.8.3 節第 6 點不符 → 照宣告改回。
  - S2：換檔提問的接線在四個工具各寫一份 → 收成 helper。
  - S3：`CloseGuard` 改名會動到 voxel_map_editor → 併進待開卡。
  - S4：`focusable` 和 Engine 的 `Ui::IsInteractive` 重複 → 刪掉。
- **工具部分的純粹 Code Review**（Opus／high）。修正在 `bb14d9592`：
  - `ReplacePrompt` helper，四個工具改用它。
  - 匯入的 id 與新文件的佔位照宣告不擋存檔。
  - 元素帶 `fitContent`、尺寸上下限、`positionSources` 時不畫 gizmo，並告知原因。
  - 加 `ui.set_rect`；`Unsaved` 與檔案系統的查詢用 revision 快取。
  - 元素種類表瘦身；抽出 `LoadDocument`；`EditorWindow.cpp` 拆成 6 個檔。
  - 讀不成的圖在預覽畫棋盤格。
- **Engine 那一段的第二輪**（Fable／high，對 `720b10a08`）。
  - 指出：放入值的 id 是 store 內部的 (slot, life)，會隨 Pump 的時機與共用 store 的別的 World 的放入次序而變；Handle 的雜湊只看 id，會進 World 的 Summary；兩個 store 也會發同樣的 id。
  - 同一個元件修了兩輪仍有洞，卡片停下，交使用者。使用者定案 **B：呼叫端給 key**（HANDOFF `v8-arch-gyo2-1216-approve-512-526-500`），宣告第 7.8 節照實寫了修訂。
  - 實作在 `bfea9b3b6`：`Add(key, value)`，同一個 key 再放＝取代（Bevy `Assets::insert`）；`HandleBody` 改成 variant；id 的解析只在 `ResolveId` 一處；`Add` 也檢查 type name 的所有權（新的 `TypeNameTaken`）；Summary 不受放入先後影響，有測試。
- **Engine 那一段的第三輪**（Fable／high，對 `bfea9b3b6`）。
  - 指出：放入值的生命序號記在表內的位置上，位置會給別的 key 重用。放入 a、移除、放入 b、再放入 a，新的 a 的 `(id, life, revision)` 和第一次相同，render 的貼圖快取（`Pipeline2d.cpp`）會畫出舊圖。
  - 根因是放入值沿用 catalog 的 Entry、位置、世代（第一輪留下的）。同一個元件第三輪，卡片停下交使用者決定修還是重建。使用者定案 **A：重建放入值這一部分**（HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`），宣告第 7.8 節寫了 12-17 修訂。
  - 實作在 `cb4f17369`：放入值成為自己的小類別 `AddedValues`，key→值用 map（Bevy `assets.rs:289-290`）；生命序號由 store 層級的單調計數器發；`Add` 回 `Result<Handle<T>, AssetAddFailure>`；依賴邊指到放入值用專用的 `ReferenceToAddedValue`；`HandleBody` 移到私有 header。
- **Engine 那一段的第四輪**（Fable／high，對 `cb4f17369`）：沒有 bug，剩下的是設計整理項。依「blocker 為 0、方向已定就停，不因為 should 再循環修訂」只做三個小項：
  - 空 key 的 assert 移到 `Add` 一開始，在計數、type name 登記、版本有任何變動之前；補 store 層的測試與突變 `as-store-add-empty-key-late`。
  - 放入值的表從 `unordered_map` 加 snapshot 時排序，改成 `std::map`：key 的順序就是 id 的順序。原本的排序沒有測試守著，補了測試與突變 `as-store-add-snapshot-order`。
  - `asset.zh-Hant.md` 照著改。
  - 其餘列後續（見下）。
- **L1**：
  - 第一輪（run 49803318683）在 windows-x64 只因 MSVC 的 C4456（`DragGizmo` 裡的 `scale` 遮住外層的 `scale`）失敗，修在 `8e1a945c9`。
  - 第三輪（run 49831404203，`bfea9b3b6`）linux-x64、windows-x64 通過；macos-arm64 兩次都因 GitHub 的 runner 容量不足沒有被接手而取消，不是測試失敗。

## 12-17 中日文亂碼與字型的統一方案

- **回報**：使用者說，ui_editor 加一個按鈕、按鈕上打漢字或日文，就出現亂碼。
- **查到的原因**：
  - ImGui 的輸入、Json 寫出、SDL 到 ImGui 的 UTF-8 都正常，用壞字型的假設也被測試推翻了。
  - 真正的原因是字型缺字：工具與遊戲用的 BIZ UDPGothic 是日文字型，Big5 常用字 5,401 個缺 396 個（例：說、啟、內、戶、她）。缺的字 ImGui 畫成方框，Engine text 畫成 `.notdef`。
- **使用者的兩次決定**：
  - 先是「直接加字體」：`fe6137fa0` 加了 `UiText::AddFallbackFont` 與 ImGui 的 MergeMode。
  - 再改成「字體得做一個統一方案，tools也是直接調用engine的能力」（HANDOFF `v8-arch-gyo2-1217-unified-font`）。宣告寫成第 7.8.12 節，使用者「字型照建議」核准（`-1217-526-font-as-recommended`）。
- **做了什麼**：
  - 新 Engine Module `default_fonts`：只有位元組，依賴 Base；嵌入 BIZ UDPGothic 與 Noto Sans CJK TC Regular。
  - `world_default_fonts`：建 World 時，經 `UiText::AddFallbackFont` 把清單加進 world_ui。
  - ImGui 的預設字型改從 `DefaultFonts::Fonts()` 取。拿掉 `Imgui::ToolFontBytes()` 與 `plugins/imgui/fonts/`。
  - ui_editor 的文件 World 名單加上 `world_default_fonts`。
- **下載與核對**：
  - 字型取自 notofonts/noto-cjk `165c01b46ea5` 的 `Sans/SubsetOTF/TC/NotoSansTC-Regular.otf`：5,683,368 bytes，開頭 `OTTO`，SHA-256 `5bab0cb3…37537`。
  - 授權取自 `a99a4354c689` 的 `Sans/LICENSE`：4,301 bytes。
  - 兩者都和宣告寫的大小一致。
- **Big5 覆蓋的實測**：用讀 cmap 的腳本（主 checkout `build/evidence/526-tools-ui/big5_cover.py`）量常用字 5,401 個：BIZ UDPGothic 缺 396，Noto Sans TC 缺 0，合併後缺 0。
- **stb_truetype 讀 CFF 的實測**：可以讀。
  - 環境：Dear ImGui 1.92.5，用 world_imgui 的預設選項跑一個 frame。
  - 「確認ボタン說啟內戶她」十個字的 `FindGlyphNoFallback` 都找得到字形。
  - `SourceIdx` 依序是 `0 0 0 0 0 1 1 1 1 1`：前五個來自 BIZ，後五個來自 Noto（CFF）。
- **預覽**：
  - 實作時發現，宣告的「world_ui 在就自動有 fallback」只對沒有列 Module 名單的 World 成立。ui_editor 的文件 World 有列名單（`EditorWindow.cpp` 的 `documentUnits`），所以照 boot_logo 的規則把 `world_default_fonts` 加進名單。
  - 測試「A character the document's font lacks is drawn in the preview…」：文件字型用缺「確認ト」與五個繁體字的子集，十個字都不是 `.notdef`。
  - 突變 `tools-ui-preview-no-default-fonts`（把名單裡那一項拿掉）killed。
- **和宣告不同的地方**：
  - World 的部分另立一個 Module `world_default_fonts`。照 `ui`／`world_ui` 的分法：`modules.csv` 一列一個 target，imgui 只連位元組那份、不連 world_ui。
  - `DefaultFontsOptions` 放在 `WorldDefaultFonts` 這個 namespace。
  - 字型加不進去時記在 Resource `DefaultFontsState`，World 照常跑。
- **大小**：嵌入的兩個字型合計 10,198,628 bytes。每建一個 World，`FontData::FromBytes` 會各複製一次（宣告的停止條件寫的「先照做、記數字」）。
- **突變**：`default_fonts` 8 條、imgui 3 條新加，加上殺它的測試被改過的 4 條重跑，再加預覽 1 條，全部 killed。
- **純粹審查（Fable／high）後修正**：
  - B1（use-after-free）：`world_default_fonts` 在 World 第一次建起來時把清單讀成 `FontData`、放進 Product 的 buffer（以 World 名為鍵）；World 替換時 `Build` 再跑也只拿這份，不再讀選項借用的位元組。審查寫的是 prepare 的 lambda 重讀，實際上替換時 `Build` 本身也重跑、重讀選項，所以只把讀取搬進 `Build` 修不好，改放 Product 的 buffer。測試 `the author's bytes are read when the Product is built, …`（`[df-world-replace]`），突變 `df-world-replace-reads-again`。
  - B2（id 撞名）：加進 `UiText` 的 id 改成 `Asset::AddedAssetId("default_fonts." + 名字)`，`modules.csv` 的 `private_depends` 加 `asset`。測試 `a document's font under a fallback's name is the document's`（`[df-world-id]`），突變 `df-world-id-bare-name`。
  - D1：`WorldImguiOptions` 的 `font`＋`fallbackFonts` 合成一份有序清單 `fonts`（預設＝`Fonts()` 全部的位元組），拿掉 `EngineFallbackFonts()`；imgui 的字型突變照新形改寫，`tools-imgui-font-default-first-again` 改成 `tools-imgui-font-first-merged-again`（merge 從第一個開始）。
  - D5：`UiText` 快取鍵的 `fallbackCount` 改成單調遞增的 `fallbackRevision_`（清單真的變動時才加一）；突變加 `ui-text-fallback-revision-unchanged`（`[ui-text-fallback-cache-kept]`）。
  - T3：`DefaultFontsOptions::fallbacks` 的預設改成明確的 `std::vector(begin, end)`，拿掉多餘的預設建構子。

## 和宣告不同的地方

- **Q-T4-2 的 id**：從「store 配」改成「呼叫端給 key」，是使用者的定案，宣告第 7.8 節已寫修訂。
- **壽命和 Bevy 不同**：Bevy 用 `insert` 放的 `Uuid` 資產不計 Handle、要明確 `remove`；這裡維持 store 的做法，最後一個 Handle 放掉、維護時移除，不加 `Remove`。
- **突變**：比宣告多了 `tools-window-save-not-offered`；asset 那段的突變名依兩次改寫更新（第 7.8.9 節的突變段）。
- **檢視器**：沒有做 master 那樣每種元素逐欄的 widget。rect 用數值欄位，其他欄位用 gyo.ui 的 JSON 文字經 `ui.set_*` 套用。
- **不做 RenameReferences**：第 7.8 節沒有要求。改名後留下的斷引用，存檔時由 codec 擋下。

## 停止條件

- 第 1 步不必改 Engine，沒停。
- 停下交使用者兩次：Q-T4-2 的身分設計（定案 B），以及第三輪審查後放入值部分修還是重建（定案 A，重建）。
- 牆鐘時間從核准（12-16 19:15）到重建 commit（`cb4f17369`）約 8 h，多個子代理並行。這不是工時；照子代理的時間合計也遠在 63 h 內。

## 後續（這批不做）

1. IME：world_ui 給的 `TextInputRequest` 位置是 render target 的座標，沒有加上預覽面板在視窗裡的位移，候選窗推定會放錯位置。沒有實機確認，要改 world_ui。
2. 拖曳時 world_ui 只要 `UiRoot` 的 document 指標變了，就整棵重建（`engine/modules/world_ui/src/WorldUiModule.cpp:818-935`）。
3. Engine ui 要補的三項：片段的讀寫 API（ui_editor 的 `Fragments` 現在要包一層外殼文件、逐版本試）、`UiDocument` 的 `operator==`（現在用序列化比較）、單一 rect 的版面計算與反解（gizmo 才能處理 v4 的成員）。
4. 工具共用的程式庫：FileAccess 已經有 6 份，References、BrokenFields、snapshot 的 History 也和 model_viewer 重複；`PathField` 改用 variant 也一起做。
5. `CloseGuard`／`CloseAnswer` 改名（現在也管換檔）：併進「voxel_map_editor 換檔提問」的待開卡。
6. store 關閉後各入口的回應不一致：`Add` 回 `StoreClosed`、放入值的 id 的 `Request` 回 `UnknownId`、catalog id 的 `Request` 留下永遠 `Queued` 的 Handle（第三輪審查第 3 項）。
7. `Add` 實際上是「有就取代」（Bevy 叫 `insert`）；名字照使用者 B 的定案不改（第三輪審查第 6 項）。
8. 兩個 store 用同一個 key 時，`(id, life, revision)` 可能相同（生命序號的計數器每個 store 各一個）。catalog 的 id 在兩個 store 之間本來也是這樣；只有同一個使用端混用兩個 store 時才會碰到。
9. 第四輪純粹審查的整理項：
    - 放入值的種類寫在 id 文字的首字元，`StoreState` 有 6 處各自解析；可以在建立 Handle 本體時定一次種類。
    - 生命序號、本體的弱參照、「待略過」這組欄位，catalog 和放入值各寫一份判定，可以收成一個小型別。
    - key 和 id 之間來回轉換，key 沒有長度上限。
    - `AddedValues` 讓 `StoreState` 直接改它的欄位，`revision` 的起始值 1 寫死在兩處。
    - 命名：「added」「hold」一詞多義；`AssetAddFailureCode` 放在 `AssetLoadFailure.hpp`；`kNoLife` 放在 `AssetId.hpp`。
    - 計數器與 `Probe` 的不對稱：catalog 和放入值的生命序號編號方式不同；取代時救回的那一次沒有計數。
    - 測試：`SummaryTests` 用子字串比對 catalog 檔；用錯誤訊息的文字相等證明兩處是同一條規則。
10. 測試的入口：純粹審查提議改成 Message，但 Message 一樣不是選單那條路，不採用；真正走選單要能注入 ImGui 的輸入。
11. 列了 Module 名單的 World 不會自動帶 `world_default_fonts`（boot_logo 的規則也一樣）。Object_PvP 的 client World 有列名單：執行檔連進了字型的位元組，但 UiText 沒有 fallback。這一項併進〈後續小事〉「遊戲改用 Engine 預設字型」。
12. `FontData` 不能不複製地包住嵌入的位元組，每建一個 World 會多複製約 10 MB。要改就得改 text 的公開介面。
