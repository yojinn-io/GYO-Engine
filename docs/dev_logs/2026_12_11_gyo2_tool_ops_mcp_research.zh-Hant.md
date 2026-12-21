<!-- batch: 2026_12_11_gyo2_tool_ops_mcp_research -->
# 2026-12-11 工具的操作層、MCP 服務與 `tool_shell` 的形狀：研究（`v8-arch-gyo2-tool-ops-mcp`）

Owner：研究卡「工具的操作層與 MCP」（GYO2 重建主會話開出，HANDOFF `v8-arch-gyo2-1211-490-hold-tool-ops-research`）。分支 `claude/gyo2-tool-ops-mcp`（開向 `gyo2`）。作者 Opus 5.5／high。研究頁：[tool-ops-mcp-research.zh-Hant.md](../architecture/target/v2/research/tool-ops-mcp-research.zh-Hant.md)。

## 前提

1. 使用者在 side chat 說「我之前定工具，是把每一個工具都是一個獨立的application來看的，並沒有什麼共同的建置」「這樣做一個ShellModule 如何不光是工具，後續也可以作為MCP服務來用？」，選「先不合併 #490，研究完再決定 `tool_shell` 的形狀」。
2. 開工時 `gyo2` 是 `4bcdcd48a`；#490 讀 `claude/gyo2-tools-voxel-map` 的 `e65d82955`。只研究，不改程式。

## 做了什麼

- 讀 #490 的 `tool_shell`、voxel_map_editor 與 audio_editor 的核心、GUI 與 CLI 的分派；讀 Engine 的 `core/os`（Console、StreamSocket）、Log 的輸出端、編排層的交換函式；查 master 四個工具的 CMake。
- 對 P13 與架構師保留的出處：runtime-composition §4、tools 宣告 P13／L-3、HANDOFF `-module-plugin-owner-definition`、`-pre-v2-target-docs-later`、維修通道的決定。
- 子 agent 兩個（Opus／high、只讀）：Godot `94fc09c`、Goxel `33be5c8e`、Bevy `6a911653f` 讀源碼；MCP 規格、C／C++ SDK、Blender、Unreal、其他內建 MCP 的應用讀公開文件（沒有下載）。主筆抽查本機源碼 10 處；另開一個 web-fetch agent（Opus／medium）重讀 MCP 的版本頁與 2026-07-28 changelog。

## 發現

- 「每個工具獨立」和 P13 不衝突；變的是「plugin」的詞義：11-16 起 Plugin＝第三方，`tool_shell` 自己寫、又依賴 ImGui，Module（在 Engine 裡）和 Plugin 都放不下它。
- master 的四個工具其實都連結 `GYO::ToolFramework`；「沒有共同建置」是設計意圖，不是 master 程式的樣子。
- `tool_shell` 的三件事都屬於視窗；cli 變體今天不連結它。MCP 要的是操作層。
- 三家的名字表都不是唯一入口（CLI、腳本會繞過）；三家都沒有方法的參數 schema；有 MCP 的編輯器 tool 都是手寫或加標記才開放。
- MCP 現行 2026-07-28，改成無狀態（拿掉 `initialize`，要求 `server/discover`）；沒有官方 C／C++ SDK，社群七個實作都帶 gyo2 沒有的 JSON 或網路函式庫。
- Engine 沒有 TCP listen：MCP 的 HTTP transport 要新的 OS 機制；stdio 不用（Log 已經走 stderr）。

## 結論（交使用者）

推薦 B：`tool_shell` 改名 `tool_window`（內容不動，約 2～3 h）＋Engine 的選用 Module `operation`（操作層）＋`mcp`（自己實作的 stdio adapter）。四題 Q1～Q4 在研究頁第 10 節。

## 時間

約 3 h（估 4～6 h）。

## 修訂 1（2026-12-11）

**前提**：主會話轉來使用者對研究頁第 10 節的決定（HANDOFF `v8-arch-gyo2-1211-tool-shell-command-layer`，`gyo2` `6bb3d4d16`）。原話：「MCP先不急，我想的是做一個shell 可以對接 工具也可以對接MCP」→「叫 shell，放 Engine，可以共用函式庫」。

**做了什麼**：在研究頁文末加「修訂 1」，第 0～11 節原文不改寫，只在開頭加一句指向修訂。修訂裡把「使用者說的」和「side chat 整理、使用者沒有異議的」分開寫。查了 `shell` 在 `gyo2` 的 `engine/`、`plugins/`、`tools/` 有沒有撞名。

**發現**：只有 Windows 系統函式庫（`shell32`、`<shellapi.h>`）和 audio_editor 一行註解裡的「the shell」（指視窗外殼）；沒有同名的型別或目錄。#490 改名 `tool_window` 後，「shell」在 gyo2 只指命令層。

**結論**：
- 共用函式庫可以。
- Q1＝B 的變形：`tool_shell` 改名 `tool_window`，命令層叫 `shell`。
- Q2＝A：放 `engine/modules/shell`。
- Q3＝C：MCP 先不做，參數描述要能轉 JSON Schema。
- Q4 待定。
- 這一輪的新程式估計從 38～54 h 降到 23～33 h（沒寫程式，未驗證）。
- `shell` 是公開介面，要另開卡寫事前宣告；使用者還沒說要開卡。

## 修訂 2（2026-12-11）

**前提**：主會話轉來 Q4 的決定，並更正改名目標（HANDOFF `v8-arch-gyo2-1211-imgui-tool-window`，`gyo2` `f23bcc425`）。原話：「直接把tool放到ImGui下面如何？tool正常就一定會用到。」→「照這個轉給主會話，下一件」。

**做了什麼**：修訂 1 已推送並回報過，所以另起「修訂 2」，不改寫修訂 1，只在修訂 1 開頭加一行更正註記。對照 `config/plugins.csv` 的 imgui 家族三列（`:7`～`:9`）。

**發現**：`world_imgui`、`imgui_render` 本來就是「自己寫、建在 `imgui` 上、用它開頭」，新規則是把既有的形寫成通用規則，不是為 `tool_shell` 開例外。研究第 2.3 節說的詞義缺口因此不用改 Plugin 的定義。

**結論**：
- `tool_shell` 改名 `imgui_tool_window`，放 `plugins/imgui_tool_window/`，獨立 target，不併進 `imgui`、`world_imgui`。
- 用詞表補通用規則，由工具卡在同一 PR 做。
- 改名不必再等；工時估計不變（未驗證）。
- 還沒定的只剩 `shell` 的開卡。
