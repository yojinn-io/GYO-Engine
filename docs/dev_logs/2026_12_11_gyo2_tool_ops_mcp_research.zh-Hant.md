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
