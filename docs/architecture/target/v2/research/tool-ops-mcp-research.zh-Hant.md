<!-- batch: old-architecture-target-v2-research -->
# 工具的操作層、MCP 服務與 `tool_shell` 的形狀：研究（`v8-arch-gyo2-tool-ops-mcp`）

2026-12-11 新建；同日**修訂 1**、**修訂 2**（使用者對第 10 節的決定，見文末；第 0～11 節是研究原文，不改寫；修訂 1 只加更正註記）。Owner：研究卡（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-1211-490-hold-tool-ops-research`）。作者 Opus 5.5／high。**只研究、不改程式**；要使用者決定的問題在第 10 節。

查證等級分三種。**源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起；Godot `94fc09c`、Bevy `6a911653f`、Goxel `33be5c8e`。**GYO 源碼**：本 worktree，`gyo2` `4bcdcd48a`；PR #490 讀分支 `claude/gyo2-tools-voxel-map` 的 head `e65d82955`（寫 `#490:` 開頭）；master 寫 `M:`（`git show origin/master:<path>`）。**公開文件**：Blender、Unreal、MCP 規格與 SDK，附 URL 與查證日期，標「未讀源碼」。

偵察：兩個子 agent（都是 Opus／high、只讀）。一個讀 Godot、Goxel、Bevy 的源碼，一個查公開文件（沒有下載任何東西）。主筆抽查的行號標〔抽查〕。MCP 規格「2026-07-28 拿掉 handshake、要求 `server/discover`」另由一個 web-fetch agent（Opus／medium）重讀兩頁確認〔抽查〕。

**使用者原話**（2026-12-11，side chat 轉主會話，主會話核對過；HANDOFF `-1211-490-hold-tool-ops-research`），依序：

1.「我之前定工具，是把每一個工具都是一個獨立的application來看的，並沒有什麼共同的建置，你怎麼看這個狀況的。」
2.「這樣做一個ShellModule 如何不光是工具，後續也可以作為MCP服務來用？如何？」
3.「我選3」（先不合併 #490，研究完再決定 `tool_shell` 的形狀）。

**使用者的核心**（動手前寫一句，每一項都拿來對照）：**每個工具是獨立的 application；工具的操作要能讓 GUI 以外的前端（CLI、測試、之後的 MCP）呼叫，而且這一層不只給工具用。**

**用詞**：「**卡片判**」＝這張卡照命名規範、別家源碼、已定的原則自己判的，不是使用者的話，可推翻。〔知〕＝一般知識，這次沒有查證。

---

## 0. 結論先講

1. **「每個工具是獨立 application」和 P13 不衝突，衝突的是 P13 的用詞。** 獨立指的是：每個工具一個執行檔、一份 `project.json`、只經資料格式和遊戲交接、刪掉一個不影響別的（AGENTS §1.7、§1.8）。#490 的 `tool_shell` 是一個函式庫，工具之間沒有互相依賴，所以獨立性沒有被破壞。master 的四個工具其實都連結 `GYO::ToolFramework`（第 2.2 節），「沒有共同建置」只在設計意圖上成立，在 master 的程式上不成立。**真正變了的前提是「共用 plugin」這個詞**：P13 寫於 11-11，11-16 起 Plugin 改成「第三方官方維護」，`tool_shell` 是我們自己寫的，按現在的定義不是 Plugin。舊文件沒有對齊（`-pre-v2-target-docs-later`），所以 P13 一直照舊的詞義被引用。
2. **`tool_shell` 是 GUI 外殼，MCP 用不到。** 它的三件事（選擇窗記帳、關窗提示、工具視窗的 Product）都依賴 ImGui 與 `window`；cli 變體今天不連結它（`#490:tools/voxel_map_editor/CMakeLists.txt:32-48`）。MCP 要的是另一層：**操作層**——每個操作有名字、說明、參數描述與處理函式，GUI、CLI、測試、MCP 都呼叫同一張表。
3. **別家：真正共用的是底層函式，名字表只是其中一種轉接；undo 不由傳輸層管。** Godot、Goxel、Bevy 都有「名字 → 可呼叫物」的表，但它們的 CLI 或腳本都繞過表直接呼叫底層（第 4 節）。三家都沒有「方法的參數 schema」；MCP 的 `inputSchema` 要自己補這一層。有 MCP 的編輯器（Unreal 5.8、Blender Lab、JetBrains）的 tool 都是**手寫或加標記才開放**，沒有把整套命令自動全開的例子。
4. **操作層是機制，不是工具職能**：遊戲的除錯主控台、自動測試也用得上。使用者要「不光是工具」，這一層就不能放在 `tools/` 底下——AGENTS §1.7 規定 Tool 與 Game 只經資料格式交接，遊戲不能連結工具的程式。卡片判：放 Engine，做成選用的 Module（`library_only`、`default=no`，同 `world_inspection`）。
5. **MCP 先只做 stdio，自己實作。** MCP 沒有官方 C／C++ SDK；社群的七個實作依賴 Boost、libevent、nlohmann、cpp-httplib 之一，規格版本參差（第 6.1 節）。規格 2026-07-28 改成無狀態，最小的 stdio server 範圍不大，用 gyo2 的 `json` Module 就寫得出來。stdio 不需要新的 OS 機制；HTTP 要在 `engine/core/os` 加 TCP 的 listen（今天只有 client 的 `StreamSocket`）。
6. **建議 B**：把 `tool_shell` 改名 `tool_window`（內容不動），另做操作層 `operation` 與 MCP adapter `mcp` 兩塊（Engine 的選用 Module）。改 #490 只是機械式改名，約 2～3 h；T3～T5 照常用 `tool_window`，每個工具多寫一張操作表。使用者說的「ShellModule」對應的是後兩塊（「shell」當命令直譯器的意思），不是 #490 的視窗外殼——同一個詞指了兩件事，這是改名的理由。

---

## 1. 題目（先用例子講）

關卡設計小王開 voxel_map_editor 畫街道。三件事今天各走各的路：

- 小王按 `Ctrl+Z`：`Shortcuts.cpp` 的表把鍵對到 `Action::Undo`，`EditorWindow` 的 switch 呼叫 `EditSession::Undo()`（`#490:tools/voxel_map_editor/src/gui/EditorWindow.cpp:415`）。
- CI 跑 `gyo_voxel_map_editor build-map grid.json maps/street`：`Main.cpp` 用一串 `if (command == "...")` 分派（`#490:tools/voxel_map_editor/src/Main.cpp:322-355`），結果用 `std::cout` 印出來。
- 之後想讓 AI agent 經 MCP 說「在 (0,0,0) 到 (15,3,15) 填灰色方塊，存檔」：今天沒有路可走。

操作層要做到的是：「填方塊」「復原」「存檔」「烘地圖」各登記一次，**有名字、有參數描述**；鍵盤、命令列、MCP、測試都用名字呼叫同一個處理函式。MCP 的 tool 清單（`tools/list`）直接從參數描述產生，不另外手寫。

---

## 2. 前提表（題 1）

### 2.1 前提

| # | 前提 | 誰定的 | 掛在它上面的決定 | 現況 |
|---|---|---|---|---|
| P-a | 每個工具是獨立 application：自己的執行檔、`project.json`、只經資料格式交接、刪掉一個不影響別的 | 使用者 12-11 原話第 1 句；AGENTS §1.7、§1.8；記憶「Engine 不承擔工具職能」（工具自己持有知識＋對齊測試，可隨時更換）；頂層 `tools/<工具>/`（使用者 11-23，`-top-dirs-games-assets-tools`） | 每個工具一個執行檔（tools 宣告 L-10）；`config/tools.csv` 逐個登記 | **成立**。#490 沒有違反：`tool_shell` 是函式庫，工具之間沒有依賴 |
| P-b | 「兩個以上產品以同一方式組合者先成為共用 plugin」 | 使用者 11-11（framework 退役，`runtime-composition.zh-Hant.md:61`）。這句是把 master 時代的「先進 framework」改一個字 | tools 宣告 P13、第 4.2 節第 8 點 | **詞義已變**：見 P-d |
| P-c | 架構師保留：選擇窗記帳與關窗提示「必須真的進共用 plugin，否則是 framework 的老問題換名」 | 架構師（不是使用者） | 第 4.2 節第 8 點；T1 → T2 依序；排除 `tools/tool_common/`（L-3） | **目的仍成立**（別讓四份重複，別讓它長成 framework）。排除 `tools/tool_common/` 是照字面的「plugin」讀出來的（`tools-port-declaration.zh-Hant.md` L-3 只引 P13，沒有另外的理由） |
| P-d | Module＝我們自己維護、介面是我們的，在 Engine 裡；Plugin＝第三方官方維護、接進來用的，在 Engine 外 | 使用者 11-16（`v8-arch-gyo2-module-plugin-owner-definition`；`rebuild-vocabulary.zh-Hant.md:74-75`、`:126`、`:154`） | `plugins/` 今天只放第三方與它的 adapter：`sdl*`、`ink`、`imgui` 三列、`cvtt`（`config/plugins.csv`） | **和 P-b、P-c 的字面衝突**：`tool_shell` 是自己寫的、又不是哪個第三方的 adapter，按 P-d 不是 Plugin；它又依賴 ImGui、只給工具用，也不能進 Engine。現在的兩個詞**沒有一格放得下它** |
| P-e | v2 之前的 target 文件先不動，之後統一處理 | 使用者 11-16（`-pre-v2-target-docs-later`） | runtime-composition §4 沒有照 P-d 改 | P13 一直照 11-11 的詞義被引用，沒人對齊過 |
| P-f | Engine 不承擔工具職能；Engine 不 include `plugins/` | 使用者（AGENTS §1.7；記憶 `engine-not-tool-duties`）；runtime-composition §4 | `tool_shell` 不能進 Engine（它要 ImGui） | 成立 |
| P-g | 維修通道只經 Log；不在 Engine 開只給某個讀者的洞 | 使用者 12-01（`-maintenance-channel-a-prime`、`world-inspection` Q1＝A「只用 Log」）；11-29（`-kernel-relationship-q2`） | `world_inspection` 不開遠端查詢 | 成立。MCP 若放 Engine，要說明它不是「替外部讀者開的洞」（第 5.1 節、第 6.4 節） |
| P-h | 外部組件的型別與呼叫只在它的 adapter 裡；adapter 對外用使用者的詞 | 使用者（AGENTS §1.4） | MCP 的訊息格式只出現在 MCP adapter | 成立 |
| P-i | 移植 master 的 tools，K 取消 | 使用者 11-25（`-k-cancelled-port-master-tools`） | 整條工具線 | 成立 |
| P-j | **新需求**：工具的操作之後能當 MCP 服務；這一層不光給工具 | 使用者 12-11 原話第 2 句 | 本研究 | 寫 P13 時沒有這個需求 |

### 2.2 「沒有共同建置」和 master 的事實

master 的四個工具都連結 framework：

| 工具 | 出處 |
|---|---|
| audio_editor | `M:tools/audio_editor/CMakeLists.txt:36`（`GYO::ToolFramework GYO::ToolFrameworkJson`） |
| model_viewer | `M:tools/model_viewer/CMakeLists.txt:33-34` |
| ui_editor | `M:tools/ui_editor/CMakeLists.txt:39` |
| voxel_map_editor | `M:tools/voxel_map_editor/CMakeLists.txt:47`、`:51`（`ToolFrameworkPreview`、`ToolFrameworkImGui`） |

所以「沒有共同建置」不是 master 程式的樣子。卡片的讀法：使用者說的是**設計上**每個工具獨立（P-a），不是「不准有共用的函式庫」——每個 Qt 程式都連結 Qt，仍是獨立程式。framework 的問題不在「共用」，在「工具得照它的骨架長」（master 的 `ImGuiShell` 一個函式從 NewFrame 到 Present，runtime-composition §3b）。**這個讀法要使用者確認**（第 10 節 Q1 的說明裡）。

### 2.3 哪個前提變了

- **P-b 的「plugin」詞義變了**（P-d，11-16）。P-c 的目的還在，容器的名字跟著 P-b 失準。
- **新增 P-j**。P13 只處理「GUI 外殼不要重複」，沒有考慮「同一個操作要給多種前端」。

---

## 3. GYO 現況（讀程式）

### 3.1 #490 的 `tool_shell` 是什麼

| 部分 | 內容 | 出處 |
|---|---|---|
| 選擇窗記帳 | `DialogTags`（World 共用的 tag 計數）、`DialogBook<Purpose>`（只收最新一次請求的回答；`Failed` 後同一 tag 再收一次）、`DrawDialogWaiting`（ImGui 的「等待中／Stop waiting」） | `#490:plugins/tool_shell/include/plugins/tool_shell/Dialogs.hpp:21-79`、`DialogWidgets.hpp:13-21` |
| 關窗提示 | `CloseGuard`（Idle／Asking／Closing）＋ `ClosePrompt` System（ImGui modal） | `CloseGuard.hpp:20-58`、`ToolShellPlugin.hpp:14-17` |
| 工具視窗的 Product | `DescribeToolProduct`：文件 World（ImGui、`tool_shell`）＋渲染 World（Extract）；後端由呼叫端給，不給就是 headless | `ToolProduct.hpp:18-45` |
| UI 相機 | 第一幀從 allotter 生 2D 相機、寫進 `ImguiCamera` | `ToolShellPlugin.hpp:6-9` |

依賴：`imgui;world_imgui;window;camera;transform`（`#490:config/plugins.csv` 第 10 列）。**三件都是視窗的事；沒有一件是「操作」**。

### 3.2 兩個工具已經有和 ImGui 無關的核心

- voxel_map_editor：`EditSession`（格子編輯、筆劃＝一步 undo、`Modified`、`TakeChanges`）、`Pick`、`MapPreview`、`SaveEditor`（`#490:tools/voxel_map_editor/include/voxel_map_editor/Editing.hpp:49-114`、`:146-211`）；工具形狀 `BrushCells`、`ShapeCells`、`LaserCells`、`ApplyCells`（`Tools.hpp:26-47`）。標頭寫明「No ImGui and no World」（`Editing.hpp:19-20`）。
- audio_editor：`Editor` 類別的 `Open`、`SetTrim`、`SetGain`、`Export`、`Unsaved`（`#490:tools/audio_editor/include/audio_editor/Editor.hpp:40-113`）。

所以**操作層不用改寫核心**，只是在核心上面加一張「名字 → 參數描述 → 呼叫核心」的表。

### 3.3 今天的三種前端各自分派

| 前端 | 怎麼分派 | 出處 |
|---|---|---|
| GUI 快捷鍵 | `Shortcut{key, command, shift, action, repeats}` 表 → `Action` 列舉 → `EditorWindow` 的 switch | `#490:tools/voxel_map_editor/src/gui/Shortcuts.hpp:15-56`；`EditorWindow.cpp:393-424` |
| CLI | `if (command == "build-map" …)` 串；說明文字 `kHelp` 手寫；結果 `std::cout` 印出（13 處） | `#490:tools/voxel_map_editor/src/Main.cpp:27-70`、`:322-355` |
| 測試 | 直接呼叫核心函式；CLI 測試用 `CliTests.cmake` 跑執行檔 | `#490:tests/voxel_map_editor/` |

`Action` 列舉混了兩種東西：**文件操作**（`Undo`、`Redo`、`Save`）與**介面狀態**（選工具、筆刷大小、視角，`EditorWindow.cpp:393-413`）。前者是 MCP 與 CLI 會要的，後者只屬於 GUI。

### 3.4 Engine 已有、MCP 用得上的

| 需要 | gyo2 | 出處 |
|---|---|---|
| JSON 讀寫 | `json` Module（yyjson＋`Writer`） | `config/modules.csv` 第 2 列 |
| stdout 不被 Log 弄髒 | `Base::Log` 寫 `std::cerr`；Logging 的 `ConsoleSink` 預設 `stderr` | `engine/core/base/include/engine/base/Log.hpp:11`、`:53`；`engine/modules/logging/include/engine/logging/ConsoleSink.hpp:24` |
| 別的執行緒的請求交進 World | 編排層的交換函式 `ExchangeIn`／`ExchangeOut`（`RunFrame` 在一輪前後呼叫） | `engine/orchestration/include/engine/orchestration/Setup.hpp:83-90`、`:272-273` |
| 執行緒 | `engine/core/os` 的 `Thread` | `engine/core/os/include/engine/os/Thread.hpp` |
| **沒有的** | TCP listen（`StreamSocket` 只有 `Connect`，listener 只在測試函式庫 `gyo_test_loopback_listener`）；Kernel 沒有反射，參數描述得自己寫 | `engine/core/os/include/engine/os/StreamSocket.hpp:28-58`；`http.zh-Hant.md`「測試與突變」 |

---

## 4. 別家怎麼做（題 2）

### 4.1 讀源碼的三家

**Goxel**（體素編輯器，C；voxel_map_editor 的操作照它，記憶 `goxel-reference`）

| 面向 | 做法 | 出處 |
|---|---|---|
| 登記 | `ACTION_REGISTER` 用 `__attribute__((constructor))` 在 main 之前登記；`action_t{id, help, flags, default_shortcut, shortcut[8], icon, data, cfunc}`；tool 與 filter 登記時也各產生一個 action | `src/action.h:48-63`〔抽查〕、`:85-90`；`src/tools.c:33-46`；`src/filters.c:40-52` |
| 參數 | **沒有參數**：函式型別只有 `void(void)`／`void(void*)`。曾有簽名欄位 `csig`，2020 年 `2e69eb34` 拿掉（`action.h:58` 的註解是殘留） | `src/action.h:58-62`〔抽查〕 |
| undo | `action_exec` 看到 `ACTION_TOUCH_IMAGE` 就在函式跑完後推一份整張圖的快照；reentry 計數保證巢狀呼叫只推一次 | `src/action.c:89-108`〔抽查〕；`src/image.c:238-263`、`:602-626` |
| 前端 | 選單、按鈕、快捷鍵都走 `action_exec`；**QuickJS 腳本與命令列 `--script`／`--export` 繞過 action**，直接呼叫底層 | `src/gui.cpp:1851-1859`、`:1167-1180`、`:520-548`、`:736`；`src/script.c:727-736`；`src/main.c:434-447`〔抽查〕 |
| 層 | 整個程式一層，沒有引擎／編輯器之分 | — |

**Godot**

| 面向 | 做法 | 出處 |
|---|---|---|
| 登記 | 命令面板 `HashMap<String, Command{callable, name, shortcut}>`；帶快捷鍵的命令（`ED_SHORTCUT_AND_COMMAND`）的 callable 只是推一個 `InputEventShortcut`，實作在 `_menu_option` 的 switch——名字到實作是間接的；外掛 `add_tool_menu_item(name, Callable)` | `editor/settings/editor_command_palette.h:46-50`〔抽查〕、`.cpp:236-251`、`:268-276`、`:358-366`；`editor/editor_node.cpp:2141`；`editor/plugins/editor_plugin.cpp:242` |
| 參數 | `ClassDB::bind_method` 的 `MethodInfo{arguments: Vector<PropertyInfo>, default_arguments}`、`PropertyInfo{type, hint, hint_string}`，可轉 Dictionary；匯出只有 `--dump-extension-api`（extension_api.json）。**沒有 JSON Schema 產生器**；命令面板的命令不帶參數（`callp(nullptr, 0)`） | `core/object/class_db.h:365`；`core/object/method_info.h:48-56`；`core/object/property_info.h:128-134`；`main/main.cpp:674`；`editor_command_palette.cpp:258-261` |
| undo | 共用管理器：核心 `UndoRedo`（do／undo 的 method、property、reference 三種操作，`create_action`／`commit_action` 可巢狀，800 ms 內同名可合併）；編輯器的 `EditorUndoRedoManager` 依物件把操作分到不同 history（遠端物件、各場景、全域） | `core/object/undo_redo.h:53-58`、`:70-76`；`undo_redo.cpp:95`、`:141`、`:311-316`；`editor/editor_undo_redo_manager.h:44-68`、`.cpp:63-98`〔抽查〕 |
| 前端 | GUI 走選單 id；腳本經 ClassDB 反射；**編輯器裡的 JSON-RPC 有三種分派**：LSP 查手寫的 `HashMap<String, Callable>`、DAP 用反射（命令名加 `req_` 再 `has_method`／`callv`）、遊戲端 debugger 用手寫表；命令列 `--export-release` 直接呼叫 `EditorNode::export_preset` | `modules/jsonrpc/jsonrpc.h:40`〔抽查〕；`modules/gdscript/language_server/gdscript_language_protocol.cpp:651-685`；`editor/debugger/debug_adapter/debug_adapter_protocol.cpp:866-872`〔抽查〕；`scene/debugger/scene_debugger.cpp:686-720`；`main/main.cpp:4660` |
| 層 | `UndoRedo` 在核心、遊戲也有；命令面板與 history 分流只在編輯器建置 | `core/register_core_types.cpp:267`〔抽查〕；`editor/register_editor_types.cpp:193`、`:199`；`SConstruct:1252-1253` |

**Bevy**（主參考）

| 面向 | 做法 | 出處 |
|---|---|---|
| 登記 | `RemotePlugin::with_method_main(name, handler)`；build 時把 handler `register_system` 進 World、放進 `RemoteMethods`（`Arc<RwLock<HashMap<String, RemoteMethod>>>`），執行中也能 `insert` | `crates/bevy_remote/src/lib.rs:771-800`、`:1153-1160`、`:1377-1394`〔抽查〕 |
| 參數 | handler 一律收 `In<Option<Value>>`，在函式裡用 serde 解析——**方法沒有參數型別描述**。`rpc.discover` 輸出 OpenRPC，但只填方法名、`params` 是空的；`registry.schema` 把反射的型別匯出成 JSON Schema（型別有 schema，方法沒有） | `lib.rs:1274-1278`；`schemas/open_rpc.rs:111-120`〔抽查〕；`builtin_methods.rs:1863-1889`；`schemas/json_schema.rs:52-60` |
| undo | 沒有（crates 裡搜 undo 只命中按鍵碼） | `crates/bevy_input/src/keyboard.rs:644` |
| 前端 | HTTP（`RemoteHttpPlugin`，預設 127.0.0.1:15702）只往 channel 送；每幀在 `RemoteLast`（排在 `Last` 之後）由 exclusive system 清空佇列、執行 handler。本機的 inspector 與 BRP 共用 `bevy_dev_tools` 的同一個函式 | `http.rs:53-61`、`:428`；`lib.rs:1167-1172`〔抽查〕、`:1986-2010`〔抽查〕；`inspection_methods.rs:102-114` |
| 層 | 選用的 crate，遊戲也能開（GYO 的維修通道研究已記錄，`../maintenance-channel-research.zh-Hant.md` 第 10.1 節） | `bevy/Cargo.toml:413` |

### 4.2 讀文件的兩家（未讀源碼）

| | Blender | Unreal Engine |
|---|---|---|
| 登記 | `bpy.types.Operator` 子類別，`bl_idname` 是名字；GUI 與 Python 都經 `bpy.ops.<名字>()` 呼叫同一個 operator；`poll()` 決定當下能不能用 | `UFUNCTION` 反射；Editor Scripting（Python、Editor Utility）呼叫同一批函式 |
| 參數 | operator 的 properties 由 RNA 描述（有型別、範圍、enum） | UFUNCTION 的參數由反射描述 |
| undo | `bl_options={'REGISTER','UNDO'}`：改資料的 operator 標 UNDO，由 undo 系統在執行後記一步；5.x 起腳本呼叫的 undo 參數預設 False | `FScopedTransaction`（進 scope 開始、離開結束，改物件前 `Modify()`）；Remote Control 的 `generateTransaction` 決定要不要記進 undo |
| 遠端／MCP | 社群 blender-mcp（GPL-3.0）與官方 Blender Lab MCP 都是「add-on 在 Blender 裡開 TCP、MCP server 以 stdio 接 client」；tool **手寫**（Blender Lab 26 個），主力是「執行任意 Python」，**沒有逐一開放 operator** | 5.8 官方實驗插件 Unreal MCP：編輯器行程內開 HTTP（127.0.0.1:8000/mcp），不支援 stdio；tool 要在 UFUNCTION 上加 `meta=(AICallable)` 或 Python 的 `@tool_call` 才開放。Remote Control API：HTTP 30010 `PUT /remote/object/call` |
| 出處 | https://docs.blender.org/api/5.1/bpy.types.Operator.html 、https://docs.blender.org/api/5.0/bpy.ops.html 、https://github.com/ahujasid/blender-mcp 、https://projects.blender.org/lab/blender_mcp （查證 2026-12-11；blender.org 擋自動抓取，Operator 頁的內容來自搜尋摘要） | https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor?application_version=5.8 、https://dev.epicgames.com/documentation/en-us/unreal-engine/remote-control-api-http-reference-for-unreal-engine 、https://dev.epicgames.com/documentation/unreal-engine/API/Editor/UnrealEd/FScopedTransaction （查證 2026-12-11） |

其他有內建 MCP 的應用（未讀源碼，查證 2026-12-11）：JetBrains IDE 2025.2 起內建，tool 是手寫清單、可逐一開關（https://www.jetbrains.com/help/idea/mcp-server.html ）；Figma 桌面版在 app 內開 `127.0.0.1:3845/mcp`；Hex-Rays 的 ida-mcp 有 stdio 與 Streamable HTTP，也能 headless 跑（https://github.com/HexRaysSA/ida-mcp ）。

### 4.3 總表

| | 登記 | 參數描述／schema | undo | 前端共用 | 層 |
|---|---|---|---|---|---|
| Goxel | 靜態表（id、說明、快捷鍵、flags） | 無（2020 年刪掉） | flag 驅動，最外層一次推整張快照 | GUI 走表；腳本、CLI 繞過 | 整個程式 |
| Godot | 命令面板表；外掛載入時加 | MethodInfo 完整，但沒接到命令面板；無 JSON Schema | 核心 `UndoRedo`＋編輯器分 history | GUI、腳本、三種 JSON-RPC 各自分派；CLI 直接呼叫 | `UndoRedo` 在核心；命令只在編輯器 |
| Bevy | plugin build 時 name → System | 方法無型別；型別有 JSON Schema | 無 | 遠端：JSON-RPC → 佇列 → 每幀 exclusive system | 選用 crate，遊戲可用 |
| Blender（文件） | Operator 類別 | RNA properties | operator 標 UNDO，系統記一步 | GUI、Python 走 `bpy.ops`；MCP 走任意 Python | 整個程式 |
| Unreal（文件） | UFUNCTION 反射 | 反射 | transaction；遠端呼叫可選 | Python、Remote Control；MCP 要加 `AICallable` | 編輯器 |

### 4.4 取什麼（卡片判）

1. **共用的是底層函式**。三家的表都不是唯一入口（Goxel 的 CLI、Godot 的 export、Bevy 的本機 inspector 都直接呼叫底層）。GYO 的兩個工具已經有和 ImGui 無關的核心（第 3.2 節），這就是共用點；操作表是加在上面的一層轉接，**不強迫所有互動都經過表**。
2. **參數描述要自己補**。三家都沒有「方法 → 參數 schema」。GYO 沒有反射（第 3.4 節），所以操作登記時直接寫參數描述（Blender RNA properties 的形），再由它產生 JSON Schema、命令列解析、說明文字。
3. **undo 在資料那一側，操作層只標記**。Blender 的 UNDO 旗標與 Goxel 的 `ACTION_TOUCH_IMAGE` 是同一個想法：操作說「我改了文件」，記哪一步由文件自己的機制決定；Goxel 的 reentry 計數提醒巢狀呼叫只能記一步——voxel 的 `ApplyCells` 已經是「沒有開著的筆劃時才自成一筆」（`#490:tools/voxel_map_editor/include/voxel_map_editor/Tools.hpp:45-47`）。不搬 Godot 的共用 `UndoRedo`：兩個工具各有自己的 undo（voxel 是格子差異、audio 是設定），改成 do／undo 方法對會重寫核心。
4. **開放給 MCP 要作者選**。Unreal 要 `AICallable`、JetBrains 可逐一開關，沒有人把整套命令自動全開。GYO：`mcp` 收一張作者給的表，不自己去找操作。
5. **傳輸和表分開**。Bevy 的 HTTP 只往 channel 送、表在 `RemoteMethods`；Godot 的三種 JSON-RPC 共用 `JSONRPC` 的分派。GYO：`operation`（表）與 `mcp`（傳輸）兩塊。

---

## 5. 操作層放哪（題 2 的後半）

### 5.1 前提：Engine 要解決，還是作者能處理

- **作者能處理**：一張「名字 → 參數描述 → 處理函式」的表不需要 Kernel 的內部，任何工具或遊戲都寫得出來。
- **為什麼仍值得做成共用機制**：(1) 參數描述 → JSON Schema、命令列參數解析、說明文字，每個前端、每個工具都要同一套，寫四份就是 P13 要避免的重複；(2) 使用者要「不光是工具」（P-j），遊戲的除錯主控台、自動化測試、之後的 MCP 都是同一個形狀；(3) 別家：Godot 把 `UndoRedo` 放核心、遊戲也能用（`core/register_core_types.cpp:267`）；Bevy 的方法表在選用 crate、遊戲也能開（第 4.1 節）。兩家都沒有把這類機制限定在編輯器。
- **不是「替外部讀者開洞」**（P-g）：操作層不讀 Engine 的任何內部；表裡只有作者登記的操作，作者決定開放什麼。

### 5.2 三個位置

| 位置 | 遊戲能用嗎 | 和既有規則 | 卡片的看法 |
|---|---|---|---|
| Engine 的選用 Module `engine/modules/operation` | 能 | 合 P-d（自己維護、介面是我們的）、P-f（是機制，不是工具職能）；同 `world_inspection` 的 `library_only=yes`、`default=no` | **推薦**。依賴只有 `base`、`json` |
| `plugins/operation` | 能 | 和 P-d 衝突（不是第三方） | 不推薦 |
| `tools/` 底下 | **不能**（AGENTS §1.7：遊戲不連結工具的程式） | 合 P-a | 只給工具時可以，但和使用者原話第 2 句「不光是工具」衝突 |

**名字**（卡片判）：`operation`（`GYO::Engine::Operation`，target `GYO::Operation`，照 `rebuild-naming.zh-Hant.md` N14、N17 從目錄名推）。不用 command：Kernel 已有 `Commands`（ECS 的延遲命令，`engine/ecs/kernel/include/engine/kernel/Params.hpp:554`），同詞異義。不用 action：`gyo.ui` 已有型別化動作。Blender 叫 operator，`Operation` 在 gyo2 的 `engine/`、`plugins/` 零命中。

### 5.3 操作層的形狀（草案，卡片判）

```cpp
namespace GYO::Engine::Operation {

enum class ParameterType : std::uint8_t { Boolean, Integer, Number, String, Path, Choice, IntegerVector3 };

struct Parameter final {
    std::string name;                  // [a-z0-9_]
    ParameterType type;
    std::string description;
    bool required = true;
    std::vector<std::string> choices;  // Choice only
    std::optional<Json::Value> defaultValue;
};

enum class Effect : std::uint8_t { ReadOnly, EditsDocument, WritesFiles };

struct OperationInfo final {
    std::string name;                  // "voxel.fill_box"
    std::string description;
    std::vector<Parameter> parameters;
    Effect effect;                     // MCP 的 readOnlyHint／destructiveHint 從這裡來
};

// Context 是工具自己的核心（voxel 的 EditSession…）；操作層不知道它是什麼。
template <class Context>
class OperationTable final {
public:
    Result<void, OperationError> Add(OperationInfo info, Handler<Context> handler);   // 名字重複、參數名不合 → 錯
    [[nodiscard]] std::span<const OperationInfo> Infos() const;
    Result<Reply, OperationError> Call(Context&, std::string_view name, const Json::Value& arguments);
};

std::string InputSchema(const OperationInfo&);                         // JSON Schema（object、properties、required）
Result<Json::Value, OperationError> ArgumentsFromCommandLine(const OperationInfo&, std::span<const std::string>);
std::string Help(std::span<const OperationInfo>);
}
```

- **錯誤只告訴外面發生了什麼**（AGENTS §1.9；記憶「errors inform, not prescribe」）：`UnknownOperation`、`InvalidArguments`（哪個參數、為什麼）、`Failed`（帶核心回的 `Error`）。要不要重試、怎麼顯示，是前端的事。
- **回覆是資料**：`Reply{Json::Value data; std::string text;}`。CLI 印 `text`，MCP 放進 `structuredContent` 與 `content`，測試比 `data`。核心不再自己 `std::cout`。
- **undo 不在操作層**（第 4.4 節第 3 點）：操作層只標 `Effect::EditsDocument`；一次呼叫是不是一步 undo，由處理函式用核心自己的機制決定（voxel 的 `BeginStroke`／`EndStroke`）。
- **不是所有 GUI 互動都是操作**：拖曳筆刷是逐幀的互動，照舊由 GUI 直接呼叫核心（Blender 的 modal operator 也是互動結束才記一步〔知〕）；介面狀態（選工具、視角）不登記。

---

## 6. MCP adapter（題 3）

### 6.1 規格現況與現成實作

規格（公開文件，查證 2026-12-11，未讀源碼）：
- 現行版本 **2026-07-28**，上一版 2025-11-25（https://modelcontextprotocol.io/specification/versioning 〔抽查〕）。2026-07-28 **改成無狀態**：拿掉 `initialize`／`notifications/initialized` 握手與 session id，每個請求在 `_meta` 帶協議版本與 client 能力；server **必須**實作 `server/discover`；版本不合回 `UnsupportedProtocolVersionError`（https://modelcontextprotocol.io/specification/2026-07-28/changelog.md 〔抽查〕）。
- transport 只剩 stdio 與 Streamable HTTP；舊的 HTTP+SSE 已棄用。stdio：client 把 server 當子行程啟動、一行一則 JSON-RPC、stdout 只寫 MCP 訊息、log 寫 stderr、stdin EOF 時結束（https://modelcontextprotocol.io/specification/2026-07-28/basic/transports/stdio.md ；子 agent 讀，主筆沒有重讀）。授權（OAuth 2.1）只對 HTTP 且是選用；stdio 不走 OAuth。
- tool：`name`（1～128 字元，`A-Za-z0-9_-.`）、`description`、`inputSchema`（JSON Schema，沒寫 `$schema` 時是 2020-12）、`outputSchema`＋`structuredContent`、`annotations`（`readOnlyHint`、`destructiveHint`、`idempotentHint`、`openWorldHint`）。工具執行錯誤回 `isError: true`，協議錯誤用 JSON-RPC 的錯誤碼（https://modelcontextprotocol.io/specification/2026-07-28/server/tools.md ）。所以 `voxel.fill_box` 這種含 `.` 的名字合法；`Effect` 對到 annotations（`ReadOnly` → `readOnlyHint`，`WritesFiles` → `destructiveHint`）。

C／C++ 實作（https://modelcontextprotocol.io/docs/sdk ：官方 SDK 有 TS、Python、C#、Go、Rust、Ruby、Java、Swift、PHP、Kotlin，**沒有 C++ 與 C**）：

| repo | 授權 | 最後更新 | 規格 | transport | 依賴 |
|---|---|---|---|---|---|
| https://github.com/hkr04/cpp-mcp | MIT | 2026-10-21 | 2025-03-26 | stdio、HTTP+SSE（已棄用） | 選用 OpenSSL |
| https://github.com/GopherSecurity/gopher-mcp | Apache-2.0 | 2026-12-07 | 2025-06-18～2026-07-28 | stdio、SSE、Streamable HTTP、WS、TCP | libevent；Windows 要 Cygwin／MinGW |
| https://github.com/0xeb/fastmcpp | Apache-2.0 | 2026-11-30 | 2025-11-25（預設）、2026-07-28 | stdio、SSE、Streamable HTTP | nlohmann/json、cpp-httplib |
| https://github.com/itcv-GmbH/cpp-mcp-sdk | MIT | 2026-12-05 | 2026-07-28 | stdio、Streamable HTTP | Boost.Asio／Beast、jsoncons、Conan 2 |
| https://github.com/yurirocha15/mcp-cpp-sdk | Apache-2.0 | 未取得 | 2026-07-28 | stdio、WS、Streamable HTTP | Boost、nlohmann、OpenSSL |
| https://github.com/Qihoo360/TinyMCP | MIT | 未取得 | 2024-11-05 | stdio、SSE | jsoncpp、cpp-httplib |
| https://github.com/IBM/tsar-mcp | MIT | 未取得 | 2025-11-25（2026-07-28 要開旗標） | stdio | 無 |

（star 數與日期取自 GitHub 頁面，api.github.com 回 403；查證 2026-12-11。）

**判斷（卡片判）：自己實作 stdio 的最小 server，不用 SDK。**
- 每個 SDK 都帶 gyo2 沒有的 JSON 函式庫（nlohmann、jsoncons、jsoncpp）或網路函式庫（Boost、libevent、httplib）。gyo2 的 JSON 只經 `json` Module（runtime-composition §4「一個 Engine 的 JSON 模組是唯一連 JSON 函式庫的地方」），用 SDK 等於多一個 JSON 函式庫、或寫一層轉接。
- 規格一年改兩次形（2025-11-25 有狀態 → 2026-07-28 無狀態），SDK 跟不跟得上各家不一（表中三個還停在舊版）。
- stdio 的最小範圍：一行一則 JSON-RPC 2.0；`server/discover`；每個請求檢查 `_meta` 的版本；`tools/list`；`tools/call`（`content`、`structuredContent`、`isError`）；-32601／-32602；`notifications/cancelled`；EOF 結束。另外接受 2025-11-25 的 `initialize`／`initialized`／`ping`，給還沒升級的 client（推論，Claude Code 目前用哪一版未確認）。
- 驗證：MCP Inspector 的 `--cli` 模式能啟動 stdio server（https://github.com/modelcontextprotocol/inspector ）；官方 conformance 套件（https://github.com/modelcontextprotocol/conformance ）的說明只寫 HTTP 的用法，stdio 能不能直接接**未確認**。CI 的測試用自己的腳本餵 stdin、比 stdout（同今天的 `CliTests.cmake`）。

### 6.2 transport：stdio 還是 HTTP

| | stdio | Streamable HTTP |
|---|---|---|
| 誰啟動工具 | MCP client（Claude Code、Claude Desktop）把工具當子行程啟動，經 stdin／stdout 交換 | 工具先跑著，client 連上來 |
| GYO 要加的機制 | 無：讀 stdin 用標準函式庫，Log 已經走 stderr（第 3.4 節） | `engine/core/os` 加 TCP listen（新的 OS 機制，AGENTS §1.5）；Origin 檢查、只綁 127.0.0.1 |
| 能不能讓人看著視窗、AI 同時改 | 能：client 啟動的那個行程也可以開視窗 | 能，而且能連上**人已經開著的**那個視窗 |
| 和 P-a（獨立 application） | 一個工具＝一個行程＝一個 MCP server | 同 |

**卡片判：先只做 stdio**。它涵蓋「AI 改地圖」「人看著視窗、AI 同時改」兩種用法；只有「接上人已經開著的視窗」要 HTTP。別家兩種都有：Blender、Godot 社群、Unreal 社群是「stdio server＋編輯器裡開 localhost socket」，Unreal 5.8 官方、Figma 是編輯器裡直接開 loopback HTTP（第 4.2 節）；沒有人做 OAuth，都只綁 localhost。要不要加 HTTP 交使用者（第 10 節 Q3）。

### 6.3 和工具的行程、文件 World 怎麼接

兩種跑法，同一張操作表：

1. **headless**（`gyo_voxel_map_editor mcp <grid> <map-dir>`，cli 變體也能跑）：不建 World。主執行緒逐行讀 stdin、解析 JSON-RPC、`OperationTable::Call(context, …)`、把回覆寫 stdout。context 是核心物件本身（`EditSession`＋檔案＋`MapPreview`）。和今天 CLI 的跑法一樣（`Main.cpp` 也不建 World）。
2. **有視窗**（`gyo_voxel_map_editor mcp --window …`）：讀 stdin 的是另一條執行緒（`engine/core/os` 的 `Thread`）。請求放進 Product 層的佇列，`ExchangeIn` 在一輪開始前把它交進文件 World；一個 System 在 ImGui 的 widget System 之前取出、對同一個核心物件 `Call`；回覆經 `ExchangeOut` 交回寫 stdout 的執行緒。這是編排層既有的交換點（`Setup.hpp:83-90`），不必開新的 Engine 機制。GUI 每幀照舊用 `TakeChanges` 重烘預覽，所以 AI 改的格子當幀就看得到（`EditorWindow.cpp:337`）。
   - 未確認：主視窗的 runner 閒置時會不會阻塞等事件（`plugins/sdl_window/src/SDLWindowPlugin.cpp:336-343` 是借出執行緒那一路的閒置等待）。若會，請求到了要喚醒它（`engine/core/os` 的 `WakeSignal`）。

### 6.4 放哪一層、叫什麼

- MCP 是外部的協議。**自己實作**時沒有第三方函式庫，按 P-d 是我們自己維護的 Module——先例是 `http` Module（HTTP/1.1 是外部協議，Engine 自己實作，`http.zh-Hant.md`「為什麼在 Engine」）。**用第三方 SDK** 時，SDK 是第三方，它的 adapter 是 Plugin（`plugins/mcp`）。
- 卡片判：照第 6.1 節自己實作，所以是 **Engine 的選用 Module `engine/modules/mcp`**（`library_only=yes`、`default=no`），依賴 `operation`、`json`、`core/os`（`Thread`）。之後若改用 SDK，就改成 `plugins/mcp`（SDK 的 adapter），對外介面不變。
- 名字：`mcp`（`GYO::Engine::Mcp`，target `GYO::Mcp`）。對外的介面用使用者的詞（P-h）：輸入是一張 `OperationTable`，MCP 的訊息格式只出現在 adapter 裡。
- 和 P-g（不在 Engine 開洞）：`mcp` 不讀 Kernel、不列 World 的內容；它只轉送作者登記的操作。`library_only`、`default=no`，產品不選就不連結。

---

## 7. `tool_shell` 之後的形狀（題 4）

三個選項都假設：操作層與 MCP 要做（P-j）。差別在 #490 怎麼處理、三種職責怎麼分。

| | A：照 #490 現狀合併，操作層另做 | B：拆成三塊（推薦） | C：一個 ShellModule（使用者原話第 2 句的字面） |
|---|---|---|---|
| GUI 外殼 | `plugins/tool_shell`（不動） | 改名 `plugins/tool_window`（內容不動） | `plugins/tool_shell`，三種職責在一起 |
| 操作層 | 另做，位置另定（第 10 節 Q2） | `engine/modules/operation`（選用 Module） | 併進 `tool_shell` |
| MCP adapter | 另做，位置另定 | `engine/modules/mcp`（選用 Module） | 併進 `tool_shell` |
| 依賴方向 | 工具 → `tool_shell` → imgui、window…；之後工具 → 操作層 | 工具 → `tool_window` → imgui、window…；工具 → `mcp` → `operation` → `json`；`tool_window` 與 `operation` 互不依賴 | 工具 → `tool_shell` → imgui、window、json、os…；cli 變體與遊戲要用操作層也得連 ImGui |
| 遊戲能用操作層嗎 | 看 Q2 | 能（Engine Module） | 不能實際用：要連 ImGui 與工具的視窗骨架 |
| 改 #490 的工 | 0 | 約 2～3 h：目錄、namespace `GYO::Plugins::ToolWindow`、target `GYO::ToolWindow`、`config/plugins.csv` 一列、兩個工具與測試的 include、`ToolProductUnits.cmake`、突變 id、宣告與 dev_log 的引用；本機 build＋ctest、L1 重跑 | 約 4～6 h 的重組＋新程式；cli 變體的 CMake 要改成連 `tool_shell`（`#490:tools/voxel_map_editor/CMakeLists.txt:32-48` 今天只有 gui 變體連） |
| 新程式（三個選項相同） | `operation` 約 12～16 h；`mcp`（stdio）約 14～20 h；voxel 的操作表約 8～12 h；audio 的操作表約 4～6 h | 同左 | 同左 |
| 對 T3～T5 | T3 起照常用 `tool_shell`；操作層好了再補表 | T3 起用 `tool_window`；`operation` 合併後，每個工具開工就寫表（model_viewer 的 CLI `models`、`info`、`roundtrip` 直接登記成操作） | 每個工具都連一個大元件；T4 ui_editor 的 CLI `--validate` 也得連 ImGui |
| 缺點 | 「shell」一個詞指兩件事（#490 的視窗外殼 vs 使用者說的命令層），之後讀者會混；`plugins/` 收自己寫的東西沒有寫明（P-d 的缺口） | 多一次改名；`plugins/` 的缺口仍要定（第 10 節 Q4） | 三種職責混在一起（使用者擔心的 framework 形）；違反 P-a 以外的依賴方向（headless 連 GUI） |

`tool_shell` 的**內容**在 A、B 都不用改：它的三件事本來就只屬於視窗（第 3.1 節）。B 和 A 的差別只是名字，以及操作層、MCP 的位置在這一輪就定下來。

**和 T5「工具控制器」的關係**：tools 宣告第 7.6 節把「抽出與 ImGui 無關的工具控制器（拖曳語意在 CPU 上測）」記成 T5 第一步。工具控制器管**逐幀的互動**（滑鼠拖一筆），操作層管**一次完成的文件操作**（填一個方塊、存檔）。兩者互補，不重疊；MCP 用的是後者（第 8.3 節的 `voxel.brush_stroke` 一次收整條路徑）。

---

## 8. 實例：voxel_map_editor 套上操作層（題 5）

### 8.1 操作表（草案）

context 是一個工具自己的結構，把今天 `EditorWindow` 裡的 `session_`、`files_`、`preview_`（`#490:tools/voxel_map_editor/src/gui/EditorWindow.cpp:163-166`、`:286-288`）搬出來：

```cpp
namespace voxel_map_editor {
struct VoxelDocument final {               // 今天 EditorWindow 的三個成員
    std::optional<EditSession> session;
    EditorFiles files;
    std::optional<MapPreview> preview;
};
Result<void, GYO::Engine::Operation::OperationError> AddOperations(GYO::Engine::Operation::OperationTable<VoxelDocument>&);
}
```

| 名字 | 參數 | Effect | 呼叫的核心 | 今天在哪 |
|---|---|---|---|---|
| `voxel.open` | `grid`（Path）、`map_dir`（Path） | ReadOnly | `OpenEditor`、`MapPreview::Create` | GUI 開檔（`EditorWindow.cpp:286-294`）；CLI `edit` |
| `voxel.inspect` | — | ReadOnly | 文件統計 | CLI `inspect`（`Main.cpp:338`） |
| `voxel.set_cells` | `cells`（IntegerVector3 的陣列）、`mode`（Choice：add／sub／paint）、`block`、`orientation` | EditsDocument | `ApplyCells`（一次呼叫一筆＝一步 undo） | GUI 拖曳結束 |
| `voxel.fill_shape` | `from`、`to`（IntegerVector3）、`shape`（Choice：cube／sphere／cylinder）、`mode`、`block`、`orientation` | EditsDocument | `ShapeCells`＋`ApplyCells` | GUI 方塊工具 `S`（`EditorWindow.cpp:821-823`） |
| `voxel.brush_stroke` | `points`（IntegerVector3 的陣列）、`size`、`shape`、`mode`、`block`、`orientation` | EditsDocument | 相鄰兩點 `StrokeCells`，整條在一個 `BeginStroke`／`EndStroke` 裡 | GUI 筆刷 `B`（`:785-808`） |
| `voxel.undo`／`voxel.redo` | — | EditsDocument | `EditSession::Undo`／`Redo` | `Action::Undo`／`Redo`（`:415-422`） |
| `voxel.save` | `overwrite`（Boolean，預設 false） | WritesFiles | `SaveEditor`（`SaveMode::Checked`／`Overwrite`） | `Action::Save`（`:423`） |
| `voxel.import_gox` | `file`（Path）、`exclude_layers`、`blocks`、`cell_size` | EditsDocument | `ImportGox`＋`EditSession::Replace` | GUI 匯入（`:310`）；CLI `import-gox` |
| `voxel.build_map`／`voxel.verify_map` | `grid`、`map_dir` | WritesFiles／ReadOnly | `BakeMap`、`WriteMap` | CLI（`Main.cpp:334`） |

不登記的：選工具、筆刷大小、朝向、視角（`Action::ToolBrush`…`ViewFrame`，`EditorWindow.cpp:393-413`）——介面狀態，只屬於 GUI。

### 8.2 四種前端怎麼呼叫同一張表

```text
            ┌──────────── OperationTable<VoxelDocument> ────────────┐
            │ voxel.open / fill_shape / brush_stroke / undo / save … │
            └──▲──────────────▲──────────────▲──────────────▲───────┘
               │              │              │              │
  GUI 快捷鍵與選單      CLI 子命令       MCP（stdio）        測試
  Action::Undo →     build-map g m →  tools/call        Call(doc,
  Call("voxel.undo") Call("voxel.     {"name":          "voxel.fill_shape",
                     build_map", …)   "voxel.fill_shape"…} args) 比 Reply.data
```

- **GUI**：`Shortcuts` 表的文件操作那幾列改成存操作名（`Action::Undo` → `"voxel.undo"`），switch 只留介面狀態。拖曳照舊直接呼叫核心（逐幀互動），結束時是一筆 undo（今天就是）。
- **CLI**：既有子命令的形（位置參數、結束碼 0／1／2／3／4、`CliTests.cmake` 的期望）**不變**：每個子命令對到一個操作，位置參數照順序填進參數；`kHelp` 改由 `Help(table.Infos())` 產生加上子命令的形。核心不再 `std::cout`（今天 13 處），改回 `Reply`，由 CLI 印 `text`。
- **MCP**：`gyo_voxel_map_editor mcp [<grid> <map-dir>]`。`tools/list` 由 `Infos()` 加 `InputSchema()` 產生；`tools/call` → `Call`；`Reply.data` → `structuredContent`，`Reply.text` → `content`；`OperationError::Failed` → `isError: true`，`UnknownOperation`／`InvalidArguments` → -32601／-32602。開放哪些操作由工具決定（例：不開 `voxel.build_map` 的覆寫）。
- **測試**：今天直接測核心的測試不動；新增「同一組參數經表呼叫與直接呼叫核心結果相同」與參數錯誤的案例，MCP 另測 stdin／stdout 的逐行交換。

### 8.3 例：AI 經 MCP 畫一面牆

```json
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"voxel.fill_shape","arguments":{"from":[0,0,0],"to":[15,3,0],"shape":"cube","mode":"add","block":1,"orientation":0},"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28"}}}
```

`Call` 檢查參數（`from`／`to` 是三個整數、`mode` 在 choices 裡）→ `ShapeCells` 得到 64 格 → `ApplyCells` 一筆 → 回 `{"changed":64}`。有視窗時，這一幀的 `TakeChanges` 重烘這些 chunk，人在視窗上當幀看到；按 `Ctrl+Z` 撤回的就是這一筆。

### 8.4 要改的地方與量

| 改什麼 | 量 |
|---|---|
| `VoxelDocument` 從 `EditorWindow` 搬出（GUI 改成讀 Resource 裡的它） | 中：`EditorWindow.cpp` 1282 行裡用到三個成員的地方 |
| `AddOperations`：約 11 個操作的參數描述與處理函式 | 每個 10～30 行 |
| `Main.cpp`：子命令 → 操作的對照、`std::cout` → `Reply` | 370 行裡的分派與輸出 |
| 測試：表與核心一致、參數錯誤、MCP 逐行 | 新檔 |

合計約 8～12 h（第 7 節）。核心（`Editing`、`Tools`、`MapBuild`）不改。

---

## 9. 建議（題 6）

**建議 B，搭配 Q2＝A、Q3＝A、Q4＝A**（第 10 節）。理由：

1. **對上使用者的核心**：工具仍是各自獨立的 application（P-a）；操作層放 Engine 的選用 Module，遊戲與工具都能用，合「不光是工具」（P-j）；放 `tools/` 會被 AGENTS §1.7 擋住。
2. **三種職責的依賴方向不同**：視窗外殼要 ImGui，操作層只要 JSON，MCP 要執行緒與 stdio。併成一塊（C）會讓 cli 變體、headless 的 MCP、遊戲都連上 ImGui。
3. **#490 幾乎不用改**：`tool_shell` 的內容本來就只屬於視窗；改名只是把「shell」這個詞讓給使用者說的命令層，免得之後一詞兩義（`rebuild-vocabulary.zh-Hant.md` 是為了收斂同詞異義而建的）。工作約 2～3 h。
4. **別家的形**：表與傳輸分開（Bevy、Godot）；undo 留在資料（Blender、Goxel）；開放給 MCP 由作者選（Unreal、JetBrains）；stdio 是本機編輯器的主流之一（Blender、Godot、Unreal 社群）。
5. **不加新的 OS 機制**：stdio 只用標準輸入輸出與既有的 `Thread`、交換函式；HTTP 等真的要「接上已開的視窗」時再定。

先後（卡片判）：#490 改名後合併 → `operation`（含 voxel、audio 的表）→ `mcp`。T3 可以在 #490 合併後就開工，`operation` 合併後補表。`operation` 與 `mcp` 都是公開介面，各要一份事前宣告與動工前核准（上段：Opus／high；純粹 Code Review 用 Fable，機制級，記憶 12-09 的試行）。

---

## 10. 要使用者決定的問題

**Q1　`tool_shell` 的形狀**（第 7 節）
- **A** 照 #490 現狀合併，操作層與 MCP 另做、位置另定。
- **B（推薦）** 三塊：`tool_shell` 改名 `tool_window`（內容不動）＋操作層 `operation`＋MCP adapter `mcp`。
- **C** 一個 ShellModule：三種職責併進 `tool_shell`。

附帶確認（第 2.2 節）：卡片把「每個工具是獨立 application」讀成「各自的執行檔、只經資料交接、刪一個不影響別的；可以共用函式庫」。若您的意思是「連共用的函式庫都不要」，B 也不成立，要另外討論（會推翻架構師保留 P-c）。

**Q2　操作層與 MCP 放哪**（第 5.2 節、第 6.4 節）
- **A（推薦）** Engine 的選用 Module：`engine/modules/operation`、`engine/modules/mcp`（`library_only`、`default=no`，同 `world_inspection`）。遊戲與工具都能用。
- **B** `plugins/operation`、`plugins/mcp`。要改 Plugin 的定義（P-d：今天 Plugin＝第三方）。
- **C** 只給工具：放 `tools/` 側。遊戲不能用（AGENTS §1.7），和「不光是工具」衝突。

**Q3　MCP 的 transport 與先後**（第 6.2 節）
- **A（推薦）** 先只做 stdio：client 啟動工具；可以 headless，也可以開著視窗讓人看著。
- **B** stdio＋Streamable HTTP：還能接上人已經開著的視窗。要在 `engine/core/os` 加 TCP listen（新的 OS 機制），另寫 Origin 檢查。
- **C** 這一輪只做操作層，MCP 之後再說。

**Q4　視窗外殼（`tool_window`）放哪、Plugin 的詞怎麼補**（第 2.1 節 P-d）
- **A（推薦）** 留在 `plugins/`，用詞表補一句：「`plugins/` 也收自己維護、建在 Plugin 上、只供產品與工具組合的共用件；登記檔標明類別」。理由：它依賴 ImGui，不能進 Engine；放 `plugins/` 是主會話 12-11 已同意的位置。
- **B** 放 `tools/` 側（例：`tools/tool_window/`，函式庫條目）。要 `GyoTools` 支援非執行檔的條目，並推翻 L-3 排除 `tools/tool_common/` 的那條（那條只是照「plugin」的字面）。
- **C** 不共用：每個工具自己一份（約 400 行 ×4），推翻架構師保留 P-c。

---

## 11. 未確認與限制

- Blender 的 Operator 頁（blender.org 擋自動抓取）內容來自搜尋摘要；Blender Lab MCP 的發布日只來自二手資料。
- MCP stdio 頁的「stdout 只寫 MCP 訊息」由偵察 agent 讀，主筆沒有重讀；抽查的是版本頁與 changelog。
- Claude Code／Claude Desktop 目前用哪一版 MCP 協議，未確認；所以第 6.1 節建議同時接受 2025-11-25 的握手。
- 官方 conformance 套件能不能直接測 stdio server，未確認。
- 主視窗的 runner 閒置時會不會阻塞（影響「有視窗」模式的請求要不要喚醒），未確認（第 6.3 節）。
- 工時是估計：沒有寫任何程式，沒有建置或跑測試。
- 遊戲端目前沒有除錯主控台；「遊戲也用得上」是依別家（Godot `UndoRedo`、Bevy BRP）推的需求，不是 gyo2 已有的 Feature。

---

## 修訂 1（2026-12-11，使用者的決定）

> **更正（修訂 2）**：改名目標是 **`imgui_tool_window`**，不是下文寫的 `tool_window`；Q4 也已定。見修訂 2。下文保留原樣。

**出處**：使用者本人，side chat「逐項決策」轉主會話，主會話讀 side chat transcript 核對原話；HANDOFF `v8-arch-gyo2-1211-tool-shell-command-layer`（`gyo2` `6bb3d4d16`）。

**原話**（依序）：「MCP先不急，我想的是做一個shell 可以對接 工具也可以對接MCP」→（side chat 整理：#490 的 `tool_shell` 改名 `tool_window`、命令層這一輪做、MCP 之後；問了名字、Q2、「工具之間可否共用函式庫」）→「叫 shell，放 Engine，可以共用函式庫」。

使用者說的只有這兩句。下表把「使用者說的」和「side chat 整理、使用者接著回答時沒有異議的」分開寫（照 HANDOFF 該列的規則對照）。

### 修訂 1.1 決定

| 題 | 決定 | 來源 | 和第 9、10 節的差別 |
|---|---|---|---|
| 附帶確認（第 2.2 節） | 卡片的讀法成立：**工具之間可以共用函式庫**；P-c 保留，#490 的共用外殼成立 | 使用者說的（「可以共用函式庫」） | 無 |
| Q1 | **B 的變形**：#490 的 `tool_shell` 改名 `tool_window`（內容不動）＋命令層；MCP adapter 不在這一輪 | 改名是 side chat 的整理，使用者以它為前提選了名字，沒有異議 | B 原本是三塊，這一輪只做兩塊 |
| 命令層的名字 | **`shell`**，不用卡片的 `operation` | 使用者說的（「叫 shell」） | 第 5.2 節的名字作廢 |
| Q2 | **A**：Engine 的選用 Module **`engine/modules/shell`**（`library_only`、`default=no`，依賴 `base`、`json`） | 使用者說的（「放 Engine」）；路徑與屬性照第 5.2 節 | 位置同推薦，目錄名改 `shell` |
| Q3 | **C**：MCP 先不做；命令層的參數描述做成**能轉 JSON Schema** 的形，之後接 MCP 只加 adapter | 「MCP先不急」是使用者說的；「參數描述要能轉 JSON Schema」是 side chat 的整理，沒有異議 | 推薦是 A（先做 stdio），改成 C |
| Q4 | **待定**：`tool_window` 放哪、Plugin 的詞怎麼補，使用者未答（side chat 在問） | — | 第 10 節 Q4 的三個選項照舊 |

### 修訂 1.2 對研究原文的影響（卡片判，照決定推，可推翻）

- **使用者的核心**（開頭那句）不變。使用者的「shell」＝命令直譯器：每個操作登記一次（名字＋參數描述＋處理函式），鍵盤、CLI、測試都經它，MCP 之後只是再接一個前端。這正是第 5 節的「操作層」，第 1 節例子裡的「ShellModule」也指它，不是 #490 的視窗外殼。
- **名字**：第 5.2、5.3、8 節的 `operation` 一律讀成 `shell`：目錄 `engine/modules/shell`、namespace `GYO::Engine::Shell`、target `GYO::Shell`（照 `rebuild-naming.zh-Hant.md` N14、N17 從目錄名推）。撞名查過：`gyo2` `6bb3d4d16` 的 `engine/`、`plugins/`、`tools/` 裡，「shell」只出現在 Windows 的系統函式庫（`engine/core/os/CMakeLists.txt:32` 的 `shell32`、`src/sys/windows/Console.cpp:20` 的 `<shellapi.h>`、`Platform.cpp:41` 的註解），以及 `tools/audio_editor/src/gui/EditorWindow.cpp:2` 註解裡的「the shell」（指 `window` 的視窗外殼）。沒有型別或目錄同名。#490 改名後，「shell」在 gyo2 只指命令層；那行註解在 #490 改名時一併改。
- **第 5.3 節的草案**：形狀不變，namespace 換成 `GYO::Engine::Shell`。`InputSchema`（參數描述 → JSON Schema 2020-12）**這一輪要做**，是 Q3＝C 的條件，不是 MCP 的一部分；`Parameter` 的欄位（型別、必填、choices、預設值）已經夠轉 JSON Schema，第 6.1 節列的 MCP tool 欄位（`name`、`inputSchema`、`annotations`）可以從 `OperationInfo`（型別名在事前宣告時定）一對一推出，`Effect` 對 `annotations` 的 `readOnlyHint`／`destructiveHint`。
- **第 6 節（MCP）**：保留為之後接 adapter 時的參考，這一輪不做。第 6.4 節的 `engine/modules/mcp` 不建。第 11 節裡三條 MCP 的未確認事項（client 的協議版本、conformance 套件、stdio 頁的 stdout 規則）留到那時再查。
- **第 7 節的選項表**：B 欄的「MCP adapter」那一列移到之後。
- **第 8 節（voxel 示範）**：操作表照舊（名字前綴 `voxel.` 不變），前端這一輪是 GUI、CLI、測試三個；第 8.3 節「AI 經 MCP 畫一面牆」是之後的樣子。第 8.4 節「測試：…MCP 逐行」那項拿掉。
- **工時**（第 9 節的估計，沒寫程式，未驗證）：

| 項目 | 研究原文 | 修訂 1 |
|---|---|---|
| #490 改名 `tool_window` | 2～3 h | 2～3 h（等 Q4 定了一起做） |
| `shell` Module（原 `operation`，含 JSON Schema 轉換） | 12～16 h | 12～16 h |
| `mcp` Module | 14～20 h | 這一輪不做 |
| voxel_map_editor 的命令表 | 8～12 h | 7～11 h（少 MCP 的測試） |
| audio_editor 的命令表 | 4～6 h | 4～6 h |
| 合計（新程式） | 38～54 h | 23～33 h |

- **先後**（卡片判）：#490 改名（等 Q4）→ `shell` 的事前宣告與動工前核准（公開介面，上段；要另開卡，使用者還沒說開卡）→ voxel、audio 的命令表 → MCP 之後。T3 在 #490 合併後就可以開工，`shell` 合併後再補表。

### 修訂 1.3 還沒定的

- **Q4**：`tool_window` 放哪（第 10 節 A／B／C）。
- **`shell` Module 的開卡**：誰寫事前宣告、何時開，使用者還沒說。

---

## 修訂 2（2026-12-11，Q4 與改名目標的更正）

**出處**：使用者本人，side chat「逐項決策」轉主會話，主會話讀 transcript 核對原話與 side chat 前一則的提案；HANDOFF `v8-arch-gyo2-1211-imgui-tool-window`（`gyo2` `f23bcc425`）。這一列補 `-1211-tool-shell-command-layer` 的 Q4，並更正它 (b) 的改名目標。

**原話**（依序）：「A，tool_window」（被打斷）→「我先問一下ImGui放哪？」→「直接把tool放到ImGui下面如何？tool正常就一定會用到。」→「照這個轉給主會話，下一件」。「照這個」指 side chat 前一則的提案：名字 `imgui_tool_window`、獨立 target。

### 修訂 2.1 決定

| 題 | 決定 | 來源 | 和第 10 節、修訂 1 的差別 |
|---|---|---|---|
| 改名目標 | #490 的 `tool_shell` 改名 **`imgui_tool_window`**（取代修訂 1 的 `tool_window`）；target `GYO::ImguiToolWindow`，namespace `GYO::Plugins::ImguiToolWindow`（細節照命名規範） | 方向「放到 ImGui 下面」是使用者提的；名字與獨立 target 是 side chat 的提案，使用者說「照這個」 | 修訂 1 的 `tool_window` 作廢 |
| Q4 位置 | **`plugins/imgui_tool_window/`**，和 `imgui`、`world_imgui`、`imgui_render` 並排（平面目錄，`config/plugins.csv` 多一列） | 同上 | 第 10 節 A／B／C 都沒採；採使用者提的第四個 |
| 要不要併進 `imgui` 或 `world_imgui` | **不併**，獨立 target | side chat 的提案，使用者「照這個」 | — |
| 用詞表 | 補一條通用規則：「**建在某個 Plugin 上的共用件，和那個 Plugin 放在一起、用它的名字開頭**」（不是為它開例外）；由工具卡在改名的同一 PR 補 | 主會話記錄的決定（HANDOFF 該列） | 取代 Q4 A 的「`plugins/` 也收自己維護的共用件」 |

比過的選項：Q4 的 A（留 `plugins/`，用詞表補「自己維護的共用件」，卡片推薦）／B（`tools/` 側，推翻 L-3）／C（不共用；修訂 1 已定可以共用，不適用）。

### 修訂 2.2 對研究原文與修訂 1 的影響（卡片判，可推翻）

- **第 2.3 節「詞義的缺口」怎麼補**：研究原文說 `tool_shell` 自己維護、又依賴 ImGui，Module（在 Engine 裡）和 Plugin（第三方）兩個詞都放不下它。修訂 2 的規則把它歸成「ImGui 這個 Plugin 的家族」：位置和名字都說明它依賴誰。和 A 比，不用改 Plugin 的定義，也不另開一類「自己維護的共用件」。已有前例：`world_imgui`、`imgui_render` 也是自己寫、建在 `imgui` 上、用 `imgui` 開頭（`config/plugins.csv:8`、`:9`；`gyo2` `f23bcc425`）。
- **為什麼不併進 `imgui`、`world_imgui`**：這兩個是 Dear ImGui 的 adapter，遊戲的除錯畫面也可能選；`imgui_tool_window` 的三件事（選擇窗的記帳、關窗提示、工具視窗的 Product，第 3.1 節）只有工具要。分開後，選了 ImGui 的遊戲不必連上工具視窗。這和第 9 節第 2 點「依賴方向不同就拆開」是同一個理由。
- **CLI 變體**：照舊不連它（第 3.1 節；#490 `tools/voxel_map_editor/CMakeLists.txt:32-48` 只有 gui 變體連結）。使用者說的「一定會用到」指 GUI 變體。
- **修訂 1 裡的 `tool_window`**：一律讀成 `imgui_tool_window`。命令層 `shell` 的部分（名字、`engine/modules/shell`、Q3＝C、JSON Schema）不受影響。
- **撞名**：修訂 1.2 說的 `tools/audio_editor/src/gui/EditorWindow.cpp:2` 註解，改名時一併改（主會話已交辦工具卡）。
- **工時**：改名加搬目錄仍約 2～3 h；多出 `config/plugins.csv` 一列和用詞表一句，量很小。修訂 1 的合計 23～33 h 不變（沒寫程式，未驗證）。
- **先後**：Q4 定了，#490 的改名不必再等，修訂 1.2 的先後裡「等 Q4」那一步可以直接做。T3～T5 用 `imgui_tool_window`。

### 修訂 2.3 還沒定的

- **`shell` Module 的開卡**：誰寫事前宣告、何時開，使用者還沒說（同修訂 1.3）。
