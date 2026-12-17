# Engine 的預設字型（`engine/modules/default_fonts`、`world_default_fonts`）

更新：2026-12-17（純粹審查後修正：位元組在 Product 建置時讀一次、World 替換不再讀選項的位元組；`UiText` 裡的 id 改成放入值形式；`WorldImguiOptions` 的字型改成一份有序清單 `fonts`；`v8-arch-gyo2-tools-ui`）；2026-12-17（新頁，`v8-arch-gyo2-tools-ui`）。由來：[工具搬移宣告](tools-port-declaration.zh-Hant.md)第 7.8.12 節（字型的統一方案；使用者 12-17「字體得做一個統一方案，tools也是直接調用engine的能力」，HANDOFF `v8-arch-gyo2-1217-unified-font`；核准「字型照建議」，`v8-arch-gyo2-1217-526-font-as-recommended`：Q-F1＝A、Q-F2＝A）。

Owner：架構。程式：`engine/modules/default_fonts/`（程式庫，`GYO::Engine::DefaultFonts`，target `GYO::DefaultFonts`）、`engine/modules/world_default_fonts/`（`GYO::Engine::WorldDefaultFonts`，target `GYO::WorldDefaultFonts`，登記單位 `WorldDefaultFontsModule`）。行為測試：`tests/common/default_fonts/`（ctest `default_fonts.module`）、`plugins/imgui_render/tests/ImguiTests.cpp`（`imgui_font:*`，ctest `imgui.product`）。

## 一個例子

ui_editor 的按鈕寫「確認ボタン」，接著寫「說明」：ImGui 的面板裡兩段都有字形——「確認ボタン」來自 BIZ UDPGothic，BIZ 沒有的「說」來自 Noto Sans CJK TC。遊戲的 gyo.ui 文件指的字型是作者的拉丁字型，World 帶了 `world_default_fonts` 時，標籤裡的「確認ボタン說啟內戶她」不是方框：每個字先找文件的字型，沒有就依序找 Engine 的兩個字型。不要 Engine 字型的作者在建置時 `DISABLE_MODULES world_default_fonts`、工具不連 `default_fonts`，執行檔就沒有這 10 MB。

## 1. 職責與位置

- `default_fonts`：Engine 的字型檔，建置時嵌進程式庫（照 `boot_logo` 的嵌入，`EmbedFont.cmake` 一次嵌一個檔，`CMakeLists.txt` 對每個字型跑一次）。只依賴 Base：不碰 `text`、不進 World。
- `world_default_fonts`：建 World 時，把 `DefaultFontsOptions::fallbacks` 依序經 `UiText::AddFallbackFont` 加進 `world_ui` 的 `UiText`。id＝`Asset::AddedAssetId("default_fonts." + 名字)`（放入值形式、`+` 開頭）：catalog 的 id 不會是這個形，文件的字型也就不會和它同名（同名時 `UiText` 留先加的，文件會靜默用到 Engine 的字型）。
- **分成兩個 target**：`config/modules.csv` 的一列是一個 target，而且只能是「程式庫」（`library_only=yes`）或「進 World 的單位」（`no`，帶 `unit`）其中之一。World 的部分要依賴 `world_ui`；ImGui 的工具只要位元組。合成一個 target 會讓 `world_imgui` 連到 `world_ui`、`ui`、`text`。分法照既有的 `ui`／`world_ui`、`performance_overlay`／`world_performance_overlay`。

```text
GYO::Base ◄── GYO::DefaultFonts ◄── GYO::WorldImgui（Plugin，WorldImguiOptions 的預設值）
                       ▲
GYO::Ui、GYO::WorldUi、GYO::Text ◄── GYO::WorldDefaultFonts（default=follow）
```

| 列 | `library_only` | `default` | `depends` | `private_depends` |
|---|---|---|---|---|
| `default_fonts` | yes | no | — | — |
| `world_default_fonts` | no | follow | `default_fonts;ui;world_ui` | `text;asset` |

- `world_default_fonts` 的 `default=follow`：產品帶了 `world_ui` 就帶（同 `boot_logo` 跟著 `render_world`）。**它要進哪個 World，照該 World 的 `units`**：`units` 是空的就進；列了名單的要列 `world_default_fonts`（同 `boot_logo`）。
- `world_imgui`（`config/plugins.csv`）的 `depends` 多 `default_fonts`。`imgui` 不再帶字型。

## 2. 字型與來源

| 順序 | 名字（`EmbeddedFont::name`） | 檔 | 大小 | SHA-256 | 來源 | 授權 |
|---|---|---|---|---|---|---|
| [0] | `BIZUDPGothic-Regular` | `fonts/BIZUDPGothic-Regular.ttf`（TrueType） | 4,515,260 bytes | `22f41ce68f1ce62477ca4ec1e2c0c400cc545ddff31d713e8edf87808614aeb2` | BIZ UDPGothic 1.051（原本在 `plugins/imgui/fonts/`，`git mv` 過來；和 `assets/object_*/fonts/` 是同一份） | SIL OFL 1.1，`fonts/BIZUDPGothic-OFL.txt` |
| [1] | `NotoSansTC-Regular` | `fonts/NotoSansTC-Regular.otf`（OpenType CFF，開頭 `OTTO`） | 5,683,368 bytes | `5bab0cb3c1cf89dde07c4a95a4054b195afbcfe784d69d75c340780712237537` | Noto Sans CJK TC Regular 的 region subset：notofonts/noto-cjk `165c01b46ea533872e002e0785ff17e44f6d97d8` 的 `Sans/SubsetOTF/TC/NotoSansTC-Regular.otf`，未轉換 | SIL OFL 1.1，`fonts/NotoSansTC-OFL.txt`（noto-cjk `a99a4354` 的 `Sans/LICENSE`，SHA-256 `6a73f954…`） |

- 涵蓋：主會話讀 cmap 實測 Big5 常用字 5,401 個：BIZ UDPGothic 缺 396，Noto Sans TC 缺 0，合起來缺 0（宣告第 7.8.12 節）。韓文、泰文、阿拉伯文等兩個都沒有，仍是 `.notdef`。
- 授權：兩筆都用 `gyo_third_party_license` 登記在 `gyo_default_fonts`（[宣告](tools-port-declaration.zh-Hant.md)第 7.5 節的機制）：連到它的產品，打包的告示就有兩個字型的 OFL。`gyo_imgui` 的 BIZ 那一筆拿掉了。
- 大小：連到 `default_fonts` 的執行檔多約 10 MB（兩個檔合計 10,198,628 bytes）。`Text::FontData::FromBytes` 要 `std::vector`，所以每個字型複製一次（合計約 10 MB；`text` 的介面不改，宣告的停止條件）。複製發生在 World 第一次建起來時（Product 建置），每個帶這個 Module 的 World 一次；World 替換時沿用那時讀好的 `FontData`（共用、不可變），不再複製。

## 3. 介面

- `DefaultFonts::Fonts() noexcept`：`std::span<const EmbeddedFont>`，順序如上表。`EmbeddedFont{std::string_view name; std::span<const std::byte> bytes;}`，位元組活得和程式一樣久。
- `WorldDefaultFonts::DefaultFontsOptions`（`WorldDescription::options`）：`fallbacks`，預設＝`Fonts()` 全部。World 第一次建起來時（Product 建置）讀一次、複製成 `FontData`，放在 Product 的 buffer（以 World 名為鍵）；之後同一個 World 被替換（`Product::ReplaceWorld`）時 `Build` 再跑，也只拿這份，不再讀選項的位元組。所以作者給的位元組只要活到 `Product::Build` 回來（`EmbeddedFont` 只借用、不擁有）。
- `WorldDefaultFonts::DefaultFontsState`（Resource）：加不進去的字型，依清單順序，每個一個 `Ui::UiFailure`（`FontUnusable`，訊息帶字型名，`detail` 是 `text` 的失敗）。空＝全加進去了。加不進去的字型跳過，其他照加，World 照常（同 `world_ui` 把文件的字型加不進去寫進 `UiRootState`；AGENTS §1.9：只說發生了什麼，怎麼處理是作者的）。
- `world_imgui`：`WorldImguiOptions::fonts`（一份有序清單，每個是一個字型檔的位元組）預設＝`Fonts()` 全部的位元組，照順序。第一個是主字型（`Imgui::AddFontFromBytes`），其餘依序 merge 進去（`fe6137fa0` 的 `Imgui::MergeFontFromBytes`）；空＝Dear ImGui 自己的字型（只有拉丁字母）。和 `DefaultFontsOptions::fallbacks` 一樣是一份清單，不再分主字型與 fallback 兩欄。
- 不改的：`gyo.ui` 的資料契約（文件指的字型仍是主字型）、`UiText::AddFallbackFont`（`fe6137fa0`）、`text` 的公開介面。

## 4. 作者怎麼換（AGENTS §1.10）

| 想要 | 做法 |
|---|---|
| 不要 Engine 的字型 | 建置時 `DISABLE_MODULES world_default_fonts`，或 World 的 `units` 不列它；工具給 `WorldImguiOptions::fonts` 自己的清單（空＝Dear ImGui 自己的字型）。都不連 `default_fonts` 時執行檔不帶這些位元組（照 Bevy 關掉 `default_font` feature） |
| 換清單、換順序 | `DefaultFontsOptions::fallbacks`；空＝不加 |
| 再加自己的 | `UiText::AddFallbackFont`（作者的 prepare 在單位的之後，加在 Engine 的後面） |
| 換 ImGui 的主字型或 fallback | `WorldImguiOptions::fonts`（第一個是主字型，其餘依序 merge） |
| 文件的主字型 | 照舊在 gyo.ui 的 `fonts` 指定 |

## 5. 別家怎麼做（本機原始碼 `~/Code/GitHome`；出處抄自宣告第 7.8.12 節）

- **Godot（遊戲執行時）**：Engine 帶一個預設字型，建置時嵌進 library（`scene/theme/SCsub:13-15` 的 `OpenSans_SemiBold.woff2`），選它在 `scene/theme/default_theme.cpp:1416-1433`；作者在 `gui/theme/custom_font` 換掉（`scene/theme/theme_db.cpp:58`、`:79-84`）；它是 ThemeDB 的 `fallback_font`（`default_theme.cpp:1458`、`theme_db.h:85`）。
- **Godot（編輯器）**：嵌進的字型都來自 `thirdparty/fonts/`（`editor/themes/SCsub:9-17`），主字型 Inter（`editor/themes/editor_fonts.cpp:158`），依序串成 fallbacks（`:199-218`）後 `default_font->set_fallbacks(fallbacks)`（`:224`）；作者在 `interface/editor/fonts/main_font` 換主字型（`:271`）。CJK fallback 只在編輯器，不進匯出的遊戲。
- **Bevy**：feature `default_font`（預設開，`Cargo.toml:644`）把 `FiraMono-subset.ttf` 編進 `bevy_text`（`crates/bevy_text/src/lib.rs:85-86`），以 `assets.insert(AssetId::default(), …)` 放進 asset 表（`lib.rs:146-152`）；作者在同一個預設 handle 放自己的字型就換掉（`text.rs:284-292`）。缺字用 `FontSource::List`（`text.rs:300`）或 parley／fontique 挑系統字型（`text.rs:274-286`、`parley_context.rs:67-90`）。
- **取法**：Engine 帶字型、做成可以不連結的 Module（Bevy 的 feature、Godot 的嵌入）；主字型＋有序 fallback（Godot 編輯器）；作者能換（兩家的設定）。**不同處**：不挑作業系統字型（結果依機器而變，違反 `text` 的 TX-8，也等於 Engine 替作者選字型）；主字型不用只有拉丁字母的小字型（GYO 的工具與遊戲都要日文）；CJK fallback 也給遊戲的 world_ui（Godot 只給編輯器），因為遊戲的玩家名稱接受任意 Unicode。

## 6. 測試與突變

| 判定 | 測試 |
|---|---|
| `Fonts()` 兩個、順序（以檔案大小認）、兩個都是 `text` 收的字型、[1] 是未轉換的 CFF | `default_fonts: two fonts, …`（`[df-fonts-order]`、`[df-fonts-valid]`） |
| 真的登記檔讓 `world_default_fonts` 跟著 `world_ui` | `default_fonts: the register carries …`（`[df-follow]`） |
| 主字型是 `GyoTextTestLatin`（只有 ASCII），排「確認ボタン說啟內戶她」：沒帶 Module 十個都是 `.notdef`；帶了一個都不是；「確」來自 BIZ、「說」來自 Noto | `default_fonts: a World with world_default_fonts …`（`[df-world-fallback]`、`[df-world-order]`、`[df-world-state]`） |
| 選項的清單：只給 Noto 就只有 Noto；空清單不加 | `default_fonts: DefaultFontsOptions gives the list`（`[df-world-options]`） |
| 清單裡不是字型的那個寫進 `DefaultFontsState`，後面的照加 | `default_fonts: a font of the list that cannot be added …`（`[df-world-failure]`、`[df-world-failure-goes-on]`） |
| 作者的位元組在 Product 建好後被覆寫，World 替換後 fallback 仍在、沒有失敗 | `default_fonts: the author's bytes are read when the Product is built, …`（`[df-world-replace]`） |
| 文件的字型 id 剛好是清單裡字型的名字（`NotoSansTC-Regular`）：那個 id 是文件的字型，Engine 的仍是 fallback | `default_fonts: a document's font under a fallback's name is the document's`（`[df-world-id]`） |
| ImGui 用預設選項：十個字都有字形（`FindGlyphNoFallback`）；「確」的 `SourceIdx` 0（BIZ）、「說」1（Noto，CFF 由 Dear ImGui 1.92.5 的 stb_truetype 讀） | `imgui_font: by default the engine's fonts, …`（`[imgui-font-default]`、`[imgui-font-default-source]`） |

突變：`tests/common/default_fonts/default_fonts_mutations.json` 10 條（`df-*`；審查後加 `df-world-replace-reads-again`、`df-world-id-bare-name`），`plugins/imgui_render/tests/imgui_mutations.json` 的 `tools-imgui-font-*`（審查後照 `fonts` 清單改寫）。不加的：嵌入本身（沒有它就連結失敗）；`FontData::FromBytes` 收了之後 `AddFallbackFont` 才失敗（只有記憶體會失敗，測試到不了）。

## 7. 範圍的界限

- **列了 `units` 的 World 要自己列 `world_default_fonts`**。12-17 現況：ui_editor 的文件 World（`tools/ui_editor/src/gui/EditorWindow.cpp` 的 `documentUnits`）與 Object_PvP 的 client World（`games/object_fps_pvp/src/client/ClientWorld.cpp`）都列了名單、沒有列它，所以產品帶著這個 Module（連結了位元組），那兩個 World 卻沒有 fallback。這一批不改工具的預覽與遊戲（Q-F2＝A）；怎麼接交主會話。
- 遊戲直接開 `TextContext` 的 HUD 不經 `UiText`，要用就自己拿 `Fonts()` 的位元組加 fallback（另開卡）。
- performance overlay「沒給字型就是啟動錯誤」不改（改成用 Engine 預設要改 overlay 的公開選項），列〈後續小事〉。
- 遊戲內容裡的兩份 BIZ（`assets/object_*/fonts/`）照舊；改用 Engine 的預設另開卡（Q-F2＝A）。
