<!-- batch: old-architecture-target-v2 -->
# 事前宣告：命令層 `shell` Module 與兩個工具的操作表（`v8-arch-gyo2-shell`）

更新：2026-12-12（修訂 3：第 8 步兩種審查後的修正，見第 15 節；修訂 2：第 5～7 步，第 14 節）。Owner：架構（GYO2 重建主會話 local_cb825af5 開的任務卡，HANDOFF `v8-arch-gyo2-1211-open-shell-and-sync-diff-cards`）。**狀態：動工前已核准**（使用者「shell Q1 選 A，核准動工」，HANDOFF `v8-arch-gyo2-1211-shell-q1a-start`；第 11 節 12 條未被推翻）。第 1～4 步已推（`5b25a6cf2`）；#490 合併（`4ca33b1f6`）後接著做第 5～8 步。 屬上段（新 Module 的公開介面），所以先交宣告，核准後才寫程式。

上層：研究頁 [`research/tool-ops-mcp-research.zh-Hant.md`](research/tool-ops-mcp-research.zh-Hant.md)（#492，修訂 1、2）。已定的事（下面第 2 節）本頁不重開。研究頁寫 `operation` 的地方，本頁一律讀成 `shell`（使用者「叫 shell」）。

**用詞**：「卡片判」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻（第 11 節收齊）。「操作」＝在 `shell` 登記一次的一件事（名字＋參數描述＋處理函式）。「前端」＝呼叫操作的一方（鍵盤、CLI、測試，之後的 MCP）。

**使用者的核心**（動手前寫一句，每一項都拿來對照）：**每個操作登記一次；鍵盤、CLI、測試都經它呼叫，之後 MCP 只是再接上的一個前端。`shell` 只提供機制，不帶工具的職能。**

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `4358837f4`；PR #490 讀分支 `claude/gyo2-tools-voxel-map` 的 head `e65d82955`（寫 `#490:`）。#490 在 2026-12-11 讀時是 OPEN、非 draft，head 仍是 `tool_shell`（改名 `imgui_tool_window` 還沒推）。
  - `json` Module 只有**唯讀的 view**（`Json::Value`、`ObjectView`、`ArrayView` 都指向一個 `Document`，`engine/modules/json/include/engine/json/Document.hpp:38-158`）和**串流的 `Writer`**（`Writer.hpp:55-122`），沒有可以自己持有、拼裝的 JSON 值。研究頁第 5.3 節草案的 `std::optional<Json::Value> defaultValue`、`Reply{Json::Value data}` 照現在的 `json` 寫不出來，本頁改了形（第 4.2 節、第 4.7 節 D7）。
  - 錯誤型別：`Base::Error<Code>`、`Base::CauseDetail`、`Base::Describe`（`engine/core/base/include/engine/base/Error.hpp:33-101`）；N25 的字尾：E2（這次請求沒做成）用 `…Failure`（`rebuild-naming.zh-Hant.md` N25；先例 `HttpFailure`、`TextFailure`）。
  - 選用、不進 World 的 Module 的列：`json`、`world_inspection`、`http`（`config/modules.csv` 第 2、16、22 列，`library_only=yes`、`default=no`）。
  - audio_editor：`Editor` 的檔案與編輯方法都回 `void`，失敗只寫進 `Status()` 的字串（`tools/audio_editor/include/audio_editor/Editor.hpp:44-61`、`:83-87`、`:113`；`src/Editor.cpp:42-136`、`:221-246`）。CLI 是 `if` 分派（`src/Main.cpp:132-152`），`info`、`convert` 直接呼叫核心（`:71-130`）。
  - voxel_map_editor（#490）：核心 `EditSession`、`ApplyCells`、`ShapeCells`、`StrokeCells`、`SaveEditor` 與 ImGui 無關（`#490:tools/voxel_map_editor/include/voxel_map_editor/Editing.hpp:19-20`、`:51-114`、`:181-211`；`Tools.hpp:26-47`）；文件狀態放在 `EditorWindow` 的成員 `session_`、`files_`、`preview_`（`#490:tools/voxel_map_editor/src/gui/EditorWindow.cpp:163-166`、`:287`、`:337`、`:365`）；CLI 是 `if` 分派（`#490:tools/voxel_map_editor/src/Main.cpp:314-349`），結果直接 `std::cout`（同檔 13 處，例 `:121`、`:155`、`:167`）；鍵盤是 `Shortcut` 表 → `Action` 列舉（`#490:tools/voxel_map_editor/src/gui/Shortcuts.hpp:15-56`）。
  - 兩個工具的 CLI 測試只比結束碼與 stdout 的樣式（`tests/audio_editor/CliTests.cmake:16-36`；`#490:tests/voxel_map_editor/CliTests.cmake:12-30`），`--help` 只比結束碼 0。
- 參考：Bevy `6a911653f`（`crates/bevy_remote`），Godot `94fc09c`，Goxel `33be5c8e`；行號在第 3 節。
- **估時**（本卡自己的估計，沒寫程式）：宣告 3 h（本頁）；實作 **34 h**（研究頁 24～34 h；多出的是 audio `Editor` 改回傳 `Result`、voxel 的 CLI 子命令也登記成操作、審查與收尾，分步見第 9 節）。**停止條件**：實作超過 **51 h**（1.5 倍），或單一問題超過 2 h，停下回報主會話；其他停止條件在第 8 節。

## 1. 先用工具講

關卡設計小王用 voxel_map_editor 畫街道。

1. 小王按 `Ctrl+Z`：鍵盤表把鍵對到 `"voxel.undo"`，GUI 呼叫 `table.Call(document, "voxel.undo", {})`，處理函式呼叫 `EditSession::Undo()`。
2. CI 跑 `gyo_voxel_map_editor build-map grid.json maps/street`：`Main.cpp` 把子命令 `build-map` 對到 `"voxel.build_map"`，`shell` 把兩個位置參數轉成 `{"grid": "grid.json", "map_dir": "maps/street"}`，檢查過後交給處理函式；處理函式回 `Reply{text: "built maps/street: 2 regions, …"}`，`Main.cpp` 把 `text` 印到 stdout。印出的字與結束碼和今天一樣。
3. 測試寫 `table.Call(document, "voxel.fill_shape", {"from":[0,0,0],"to":[15,3,0],"shape":"cube","mode":"add","block":1,"orientation":0})`，比回覆的 `data`（`{"changed":64}`）和直接呼叫核心的結果。
4. 之後接 MCP（這一輪不做）：`tools/list` 用 `InputSchema(info)` 產生每個操作的 `inputSchema`；`tools/call` 就是第 3 步那一行。

`shell` 不知道「地圖」「方塊」「undo」：它只看名字、參數描述與 JSON 參數，處理函式拿到的 context 是工具自己的型別。

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 命令層叫 `shell`；放 Engine 的選用 Module `engine/modules/shell`（`library_only`、`default=no`），依賴只有 `base`、`json`；只提供機制 | 使用者（「叫 shell，放 Engine，可以共用函式庫」；HANDOFF `-1211-tool-shell-command-layer` (c)(d)） | 第 4.1 節 |
| 每個操作登記一次（名字＋參數描述＋處理函式）；鍵盤、CLI、測試都經它；MCP 之後是另一個前端 | 使用者（「做一個shell 可以對接 工具也可以對接MCP」）；HANDOFF 同列 (c) | 整份 |
| 參數描述能轉 JSON Schema，這一輪就做 | side chat 整理、使用者未異議（同列 (e)） | 第 4.4 節 `InputSchema` |
| MCP 這一輪不做，不建 `mcp` Module | 使用者（「MCP先不急」；同列 (e)） | 第 6 節 |
| 先接 voxel_map_editor 與 audio_editor 的操作表 | 使用者（開卡，`-1211-open-shell-and-sync-diff-cards`） | 第 5 節 |
| 宣告現在寫，實作等 #490（`imgui_tool_window` 改名）合併後開始 | 主會話（同上列，「比過的選項」） | 第 9 節；Q1 |
| 工具是各自獨立的 application，可以共用函式庫 | 使用者（同列 (a)） | `shell` 由工具連結，工具之間仍不互相依賴 |
| 錯誤只告訴外面發生了什麼，不替外面決定處理；E2 型別字尾 `…Failure` | 使用者（AGENTS §1.9；N25） | 第 4.3 節 |
| ECS 相關以 Bevy 為主參考，偏離寫衝突點與膠水量 | 使用者（批次表〈每批的設計審查〉第 5 項） | 第 4.7 節 |
| 預設值放在資料、Engine 帶預設資料檔 | 使用者（批次表〈每批的設計審查〉第 6 項） | `shell` 沒有規則值或外觀值，不帶資料檔（第 11 節第 9 點） |
| 誤用不加守衛；測試保護機制、不防寫壞的人 | 使用者（AGENTS §3；`tests-protect-mechanism-by-layer`） | 第 4.2 節（名字不檢查、重複登記照 Bevy 取代）；第 7 節 |

## 3. 別家對照

| 項目 | Bevy `bevy_remote`（主參考） | Godot | Goxel | 本批 |
|---|---|---|---|---|
| 登記 | `RemotePlugin::with_method(name, handler)`，build 時放進 `RemoteMethods`（`lib.rs:771-800`、`:1153-1160`） | 命令面板 `_add_command`（`editor/settings/editor_command_palette.cpp:236-251`） | `action_register`（`src/action.c:26-41`），`action_t` 欄位 `src/action.h:48-63` | `OperationTable::Add(info, handler)` |
| 同名再登記 | **取代**，回傳舊的（`RemoteMethods::insert`，`lib.rs:1388-1394`） | 拒絕並印錯（`ERR_FAIL_COND_MSG`，`editor_command_palette.cpp:237`） | 依 idx 覆寫 | 照 Bevy：取代、位置不變，回傳是否取代 |
| 參數描述 | 方法**沒有**；handler 收 `In<Option<Value>>` 自己解析（`lib.rs:694`、`:774`）。OpenRPC 的 `MethodObject` 有 `params: Vec<Parameter>`（name、description、schema），但 `From<&RemoteMethods>` 只填名字（`schemas/open_rpc.rs:71-90`、`:111-120`） | `MethodInfo{arguments: Vector<PropertyInfo>, default_arguments}`（`core/object/method_info.h:48-56`）；`PropertyInfo{type, hint, hint_string}`（`property_info.h:128-134`），hint 有 `PROPERTY_HINT_RANGE`、`PROPERTY_HINT_ENUM`（`:42-43`）；命令面板的命令不帶參數 | 沒有（`cfunc(void)`、`cfunc_data(void*)`，`action.h:58-62`） | 參數描述（形＋說明＋必填＋位置參數），檢查、JSON Schema、CLI 轉換都從它推（第 4.2、4.4 節） |
| 型別 → JSON Schema | 型別有（`registry.schema`；`SchemaType` 是 string／number／integer／object／array／boolean／null，`schemas/json_schema.rs:595-617`），方法沒有 | 沒有 JSON Schema 產生器 | — | 參數描述 → JSON Schema（object、properties、required、additionalProperties: false） |
| 錯誤 | `BrpError{code: i16, message, data}`，協議錯誤（-32601、-32602…）與應用錯誤（-23401…）共用一個碼空間（`lib.rs:1728-1736`、`:1811-1851`）；找不到方法回 `METHOD_NOT_FOUND`（`:1994-2000`） | `ERR_FAIL_*` 印錯 | 無 | 兩層：`shell` 自己的（找不到、參數不合）在外層，處理函式的錯誤原樣放內層（第 4.3 節） |
| 執行 | 每幀在 `RemoteLast` 由 exclusive system 清佇列、跑 handler（`lib.rs:1986-2011`） | 選單 id → `_menu_option` | `action_exec`：跑完、看 `ACTION_TOUCH_IMAGE` 推 undo 快照，reentry 計數防巢狀（`action.c:89-108`） | `Call` 在呼叫端的執行緒同步跑完；undo 不在 `shell`（第 4.6 節） |
| 傳輸 | HTTP 另一個 plugin（`RemoteHttpPlugin`），只往 channel 送 | JSON-RPC 三種各自分派（研究頁第 4.1 節） | — | `shell` 沒有傳輸；CLI 轉換是純函式，MCP 之後另做 |

取什麼（卡片判）：**表的形照 Bevy**（名字 → handler、同名取代、表和傳輸分開）；**參數描述照 Godot 的 `PropertyInfo` 補上**（型別＋範圍＋列舉），因為 Bevy 沒有方法的參數描述，而使用者要 JSON Schema；**undo 照 Goxel／Blender 留在資料那一側**（研究頁第 4.4 節第 3 點）。

## 4. 設計

### 4.1 Module 位置、名字、依賴

| 項目 | 內容 |
|---|---|
| 名字 | `shell`；`config/modules.csv` 一列：`shell,modules/shell,GYO::Shell,"…",yes,no,json,,,` |
| 位置 | `engine/modules/shell/`：`include/engine/shell/ShellFailure.hpp`、`ValueShape.hpp`、`Operation.hpp`（`Parameter`、`Effect`、`OperationInfo`、`Reply`、`Arguments`）、`OperationTable.hpp`（樣板）、`Schema.hpp`（`InputSchema`）、`CommandLine.hpp`（`ArgumentsFromCommandLine`、`Usage`）；`src/` 放非樣板的實作（檢查、Schema、CLI 轉換） |
| namespace | `GYO::Engine::Shell`；target `gyo_shell`／`GYO::Shell`（N13、N14、N17） |
| 種類 | `library_only=yes`、`default=no`（同 `json`、`http`、`world_inspection`）：不進任何 World，產品或工具不選就不連結 |
| 依賴 | `GYO::Base`；登記的 Module 依賴：`json`（公開：`Call` 收 `Json::Value`、`Arguments` 讀 `Json::ObjectView`）。不依賴 `core/os`、`io`、Kernel、任何 `world_*`、任何 Plugin |
| 測試 | `tests/common/shell/`：`gyo_shell_tests`（doctest，ctest 標籤 `cpu`）；`mutations.json`（前綴 `sh-`） |
| 文件 | 新 Module 頁 `docs/architecture/target/v2/shell.zh-Hant.md`（Design Invariants 定稿、作者看的契約）；`README.md` 一列；dev_log |

### 4.2 公開型別

```cpp
namespace GYO::Engine::Shell {

// ---- ShellFailure.hpp
enum class ShellFailureCode : std::uint8_t {
    UnknownOperation = 1, // no operation has this name; detail: the name
    InvalidArguments,     // the arguments do not fit the parameters; detail: the JSON Pointer of the value and why
    WriteFailed,          // 修訂 1: JSON text could not be written (not UTF-8, no memory); detail: the json Module's cause
};
using ShellFailure = Base::Error<ShellFailureCode>;

// ---- ValueShape.hpp
// What one value may be. Made by the factories; the fields are read by the checks, the schema and the command line.
class ValueShape final {
public:
    enum class Kind : std::uint8_t { Boolean = 1, Integer, Number, String, Choice, Array };

    [[nodiscard]] static ValueShape Boolean();
    // 修訂 1: a number whose value is whole ("1", and as JSON Schema's integer also "1.0", "1e3") and fits int64,
    // within [minimum, maximum] when given.
    [[nodiscard]] static ValueShape Integer(std::optional<std::int64_t> minimum = {}, std::optional<std::int64_t> maximum = {});
    // Any number, within [minimum, maximum] when given.
    [[nodiscard]] static ValueShape Number(std::optional<double> minimum = {}, std::optional<double> maximum = {});
    [[nodiscard]] static ValueShape String();
    // A string that is one of choices.
    [[nodiscard]] static ValueShape Choice(std::vector<std::string> choices);
    // An array whose every item has the shape item, with minItems..maxItems items when given.
    [[nodiscard]] static ValueShape ArrayOf(ValueShape item, std::optional<std::size_t> minItems = {},
                                            std::optional<std::size_t> maxItems = {});

    [[nodiscard]] Kind GetKind() const noexcept;
    // ... read accessors for the bounds, the choices and the item
};

// ---- Operation.hpp
struct Parameter final {
    std::string name;        // a key of the arguments object; "_" is written "-" on the command line
    ValueShape shape;
    std::string description;
    bool required = true;
    bool positional = false; // on the command line: given by position, in the order of the parameters
};

// What a call may change, for a front end to tell its user (an MCP client's hints, later).
enum class Effect : std::uint8_t {
    ReadOnly = 1,  // changes nothing
    ChangesState,  // changes the context only (what an undo can take back)
    WritesOutside, // writes files or other things outside the context
};

struct OperationInfo final {
    std::string name; // "voxel.fill_shape"; not checked: the tool chooses its names
    std::string description;
    std::vector<Parameter> parameters;
    Effect effect = Effect::ReadOnly;
};

// What a handler answers: text for people (the command line prints it) and data for programs (a JSON object as text,
// written with Json::Writer; empty when there is none).
struct Reply final {
    std::string text;
    std::string data;
};

// The arguments of one call, after they were checked against the operation's parameters: every value has its
// parameter's shape. Reading a parameter the operation does not have, a missing one without Has, or as another kind
// is a Programmer Error. Valid while the Document the arguments came from lives.
class Arguments final {
public:
    [[nodiscard]] bool Has(std::string_view name) const;
    [[nodiscard]] bool Boolean(std::string_view name) const;
    [[nodiscard]] std::int64_t Integer(std::string_view name) const;
    [[nodiscard]] double Number(std::string_view name) const;
    [[nodiscard]] std::string_view String(std::string_view name) const; // String and Choice
    [[nodiscard]] Json::ArrayView Array(std::string_view name) const;
};

// ---- OperationTable.hpp
// Context is the tool's own state (voxel's VoxelDocument, audio's Editor); the table does not know what it is. E is
// the handler's own Runtime Error; the table passes it on untouched.
template <class Context, Base::CodedError E>
class OperationTable final {
public:
    using Handler = std::function<Base::Result<Reply, E>(Context&, const Arguments&)>;

    // Adds an operation. One with the same name is replaced, keeping its place; returns true then (Bevy's insert).
    bool Add(OperationInfo info, Handler handler);
    // In the order they were first added.
    [[nodiscard]] std::span<const OperationInfo> Infos() const noexcept;
    [[nodiscard]] const OperationInfo* Find(std::string_view name) const;
    // Outer failure: UnknownOperation or InvalidArguments, the handler not called. Otherwise the handler's own result.
    [[nodiscard]] Base::Result<Base::Result<Reply, E>, ShellFailure> Call(Context& context, std::string_view name,
                                                                           Json::Value arguments) const;
};

// ---- Schema.hpp
// The JSON Schema (draft 2020-12 keywords that draft-07 reads the same) of an operation's arguments, as one line of
// JSON: an object with properties, required, additionalProperties false.
// 修訂 1: WriteFailed when a name, a description or a choice is not UTF-8.
[[nodiscard]] Base::Result<std::string, ShellFailure> InputSchema(const OperationInfo& info);

// ---- CommandLine.hpp
// The words after the command (the subcommand already taken) as the arguments object's JSON text, for Json::Parse and
// Call. Positional parameters in order; others as --name value (an Array: the option once per item; a Boolean: --name
// alone is true). An item that is itself an array of scalars is written comma-separated ("0,0,0").
[[nodiscard]] Base::Result<std::string, ShellFailure> ArgumentsFromCommandLine(const OperationInfo& info,
                                                                                std::span<const std::string> words);
// "<grid> <map-dir> [--cell-size <number>] [--exclude-layer <string>]..." for a tool's help text.
[[nodiscard]] std::string Usage(const OperationInfo& info);

} // namespace GYO::Engine::Shell
```

### 4.3 `Call` 的契約

1. 用名字找操作；沒有 → 外層 `UnknownOperation`（detail＝名字），處理函式不跑。
2. 檢查參數（第 4.4 節）；不合 → 外層 `InvalidArguments`（detail＝第一個不合的值的 JSON Pointer 與原因，例 `/from/1: not a whole number`；參數本身不是 object 時寫 `(top)`，修訂 1），處理函式不跑。
3. 跑處理函式，**原樣**把它的 `Base::Result<Reply, E>` 放進外層的成功值。`shell` 不轉換、不包裝、不記日誌、不重試。
4. 同步：在呼叫端的執行緒跑完才回；`shell` 沒有執行緒、沒有全域狀態、不讀檔。表在 `Add` 與 `Call` 之間不加鎖（要跨執行緒的前端自己排隊，像 Bevy 的佇列；第 6 節）。

為什麼兩層（卡片判，第 11 節第 3 點）：外層是「這次呼叫的形不對」，內層是「工具做這件事時失敗了」。前端要分得開：CLI 外層 → 結束碼 2（usage），內層 → 工具自己的對照（今天 audio 的 3／4、voxel 的 1／3）；之後 MCP 外層 → JSON-RPC -32601／-32602，內層 → `isError: true`（MCP 規格把協議錯誤和工具執行錯誤分開，研究頁第 6.1 節）。

### 4.4 參數檢查、JSON Schema、CLI 轉換：同一份描述推三樣

| 參數描述 | 檢查（`Call` 的第 2 步） | JSON Schema（`InputSchema`） | CLI（`ArgumentsFromCommandLine`） |
|---|---|---|---|
| 參數表本身 | 參數必須是 object；有描述以外的鍵 → 不合 | `{"type":"object","properties":{…},"additionalProperties":false}` | 不認得的 `--選項` → 不合 |
| `required` | 缺 → 不合 | `"required":[…]`（照參數順序；沒有必填就不寫） | 不檢查：缺的交給 `Call` 擋（修訂 1；同一件事只在一處判） |
| `Boolean` | JSON `true`／`false` | `"type":"boolean"` | `--name` 不帶值＝`true`；位置參數寫 `true`／`false` |
| `Integer(min,max)` | 值是整數的數字（修訂 1：照 JSON Schema 的 integer，`1.0`、`1e3` 也收），在 int64 內，範圍含端點 | `"type":"integer"`、`"minimum"`、`"maximum"` | JSON 的整數字面（`Json::Parse`）；`1.5`、`1e3`、`+1`、`01` 不合；超出 int64 照寫、交 `Call` 擋 |
| `Number(min,max)` | 任何數字（`AsDouble`），範圍含端點 | `"type":"number"`、`"minimum"`、`"maximum"` | JSON 的數字文法（修訂 1，取代 `std::from_chars`）；`inf`、`nan`、`.5`、`1.` 不合；原字寫出 |
| `String` | JSON 字串 | `"type":"string"` | 原字 |
| `Choice(choices)` | 字串且在 choices 裡 | `"type":"string","enum":[…]` | 原字，同左檢查 |
| `ArrayOf(item,min,max)` | 陣列，個數在範圍內，每個 item 照 item 檢查（Pointer 帶索引） | `"type":"array","items":{…},"minItems","maxItems"` | 非位置參數：選項出現一次是一個 item；item 是純量陣列時寫成逗號分隔。更深的巢狀 → 不合（命令列寫不出，detail 寫明） |
| `description` | — | `"description"` | `Usage` 不用（工具的說明文字自己寫） |
| `positional` | — | — | 照參數順序取位置參數；多出的字 → 不合。位置參數是陣列＝Programmer Error |

- 值是 `null` 一律不合（要表示「沒給」就不放這個鍵；JSON Schema 的 type 也不含 null）。
- 同一個純量選項出現兩次 → 不合（今天 audio `convert_option_twice` 的行為，`tests/audio_editor/CliTests.cmake:49`）；選項的值以 `--` 開頭當成缺值（今天 audio `Convert` 的行為，`tools/audio_editor/src/Main.cpp:99`）。負數 `-1` 不受影響。
- 參數名的 `_` 在命令列寫成 `-`（`exclude_layer` ↔ `--exclude-layer`），照今天兩個工具 CLI 的寫法。
- 檢查與 JSON Schema 要說同一件事：第 7 節第 13 條用同一張案例表跑兩邊（`Call` 的檢查在 CI；Schema 那邊用 Python `jsonschema` 的 Draft 2020-12 驗證器在本機跑一次，證據放 `build/evidence/v8-arch-gyo2-shell/`；CI 沒有那個套件，不進 CI）。

### 4.5 名字與 CLI 子命令

- 操作名由工具自己定，`shell` 不檢查（誤用不加守衛；MCP 的 tool 名字規則〔`A-Za-z0-9_-.`、1～128 字〕是之後 MCP adapter 的事）。兩個工具用 `<工具>.<動詞>`：`voxel.…`、`audio.…`（研究頁第 8.1 節）。
- CLI 子命令和操作名的對照寫在各工具的 `Main.cpp` 一張小表（例 `build-map` ↔ `voxel.build_map`），不從名字推（卡片判，第 11 節第 6 點）。`--help`、`edit`（開視窗）、無命令（開視窗）不是操作。

### 4.6 不在 `shell` 裡的

- **undo**：`Effect::ChangesState` 只是標記；一次呼叫是不是一步 undo，由處理函式用工具自己的機制決定（voxel 的 `ApplyCells` 在沒有開著的筆劃時自成一筆，`#490:tools/voxel_map_editor/include/voxel_map_editor/Tools.hpp:45-47`）。照 Goxel／Blender（第 3 節）。
- **逐幀的互動**：拖曳筆刷照舊由 GUI 直接呼叫核心；介面狀態（選工具、筆刷大小、視角、朝向）不登記（研究頁第 5.3 節末、第 8.1 節）。
- **傳輸、執行緒、日誌、檔案**：都不在 `shell`。

### 4.7 偏離 Bevy 與接合點（批次表〈每批的設計審查〉第 5 項）

| # | 偏離 | 衝突點 | 膠水 |
|---|---|---|---|
| D1 | 呼叫前照參數描述檢查；Bevy 的 handler 自己解析 `Option<Value>` | Bevy 沒有方法的參數描述（OpenRPC 的 `params` 是空的），使用者要 JSON Schema；不檢查的話 Schema 只是說明、和實際收的可能不一樣 | 無（Bevy 沒有對應物） |
| D2 | handler 收 `Context&`，不收 World；`shell` 不是 System | `shell` 是 `library_only`、headless 的 CLI 不建 World（今天兩個工具的 CLI 都不建）；Bevy 的 handler 是登記進 World 的 System | GUI 那一側：工具自己的 System 從 Resource 取 context 呼叫 `Call`，約 10 行 |
| D3 | 錯誤分兩層；Bevy 一個 `BrpError` 碼空間 | 一個碼空間要 `shell` 決定工具錯誤的碼（替外面決定），和 AGENTS §1.9 衝突 | 無：前端自己對照（CLI 已經在做） |
| D4 | `Infos()` 照加入順序；Bevy 是 `HashMap` | 說明文字、之後的 `tools/list` 要每次一樣（決定性） | 無 |
| D5 | 同名取代**照 Bevy**；Godot 是拒絕 | — | — |
| D6 | 沒有 `default` | Godot 有 `default_arguments`；`json` 沒有可持有的值（第 0 節），存 JSON 文字又要再檢查一次。沒給的參數不在 `Arguments` 裡，處理函式自己決定（Bevy 的 handler 也是自己處理缺的參數） | 無；處理函式用 `Has` |
| D7 | `Reply::data` 是 JSON 文字，不是 `Json::Value` | `json` 只有指向 `Document` 的 view（第 0 節） | 處理函式用 `Json::Writer` 寫；測試 `Json::Parse` 後比 |
| D8（修訂 3） | 工具的 GUI 也經表呼叫（選單、按鈕、對話框的回答）；Bevy 的 BRP 只給遠端，App 內的 UI 直接改 World | 研究頁 #492 的決定：同一個操作只有一個入口，測試、CLI、之後的 MCP 與 GUI 走同一條路 | GUI 的每個呼叫點寫參數的 JSON（`Shell::ObjectText`）；逐幀的拖曳與打字照舊直接呼叫核心（設計審查第 5 項指出宣告漏寫） |

### 4.8 Design Invariants（草稿；定稿在合併前核准時，寫進 `shell.zh-Hant.md`）

- **SH-1 不知道 context**：`shell` 不知道處理函式改的是什麼；context 型別是工具的。
- **SH-2 一份描述推三樣**：參數檢查、JSON Schema、CLI 轉換都只從 `OperationInfo` 推；檢查收的值與 Schema 描述的值相同。
- **SH-3 錯誤兩層、原樣傳**：`shell` 只報 `UnknownOperation`、`InvalidArguments`；處理函式的錯誤原樣放內層，不轉換、不記日誌。
- **SH-4 同步、無狀態的機制**：`Call` 在呼叫端執行緒跑完；`shell` 沒有執行緒、全域狀態、I/O、undo。
- **SH-5 決定性**：同樣的表與同樣的參數，`Infos()` 的順序、`InputSchema`、`Usage`、`ArgumentsFromCommandLine` 的輸出逐位元組相同。
- **SH-6 依賴**：只依賴 `Base` 與 `json`。

## 5. 兩個工具的操作表

### 5.1 voxel_map_editor（實作在 #490 合併後；名字以合併後的程式為準）

context：`VoxelDocument`（今天 `EditorWindow` 的 `session_`、`files_`、`preview_` 搬出來，GUI 改成從 Resource 讀它，研究頁第 8.1 節）。表：`tools/voxel_map_editor/include/voxel_map_editor/Operations.hpp` 的 `AddOperations(Shell::OperationTable<VoxelDocument, Error>&)`，放在 headless 的 core 函式庫（cli 變體也有）。

| 操作 | 參數 | Effect | 呼叫的核心 | 前端 |
|---|---|---|---|---|
| `voxel.open` | `grid`、`map_dir`（String） | ChangesState | `OpenEditor`、`MapPreview::Create` | GUI 開檔；測試 |
| `voxel.inspect` | — | ReadOnly | 文件統計（形、方塊、chunk、格數；`data` 同欄） | 測試 |
| `voxel.set_cells` | `cells`（ArrayOf(ArrayOf(Integer,3,3))）、`mode`（Choice add／sub／paint）、`block`（Integer 0..65535）、`orientation`（Integer 0..23） | ChangesState | `ApplyCells`（一次呼叫一筆） | 測試 |
| `voxel.fill_shape` | `from`、`to`（ArrayOf(Integer,3,3)）、`shape`（Choice cube／sphere／cylinder）、`mode`、`block`、`orientation` | ChangesState | `ShapeCells`＋`ApplyCells` | 測試 |
| `voxel.brush_stroke` | `points`（ArrayOf(ArrayOf(Integer,3,3),1)）、`size`（Integer 1..16）、`shape`、`mode`、`block`、`orientation` | ChangesState | 相鄰兩點 `StrokeCells`，整條在一個 `BeginStroke`／`EndStroke` 裡 | 測試 |
| `voxel.undo`／`voxel.redo` | — | ChangesState | `EditSession::Undo`／`Redo` | 鍵盤；測試 |
| `voxel.save` | `overwrite`（Boolean，選填） | WritesOutside | `SaveEditor`（`Checked`／`Overwrite`） | 鍵盤、選單；測試 |
| `voxel.import_gox` | `file`（String）、`exclude_layer`、`block`（ArrayOf(String)）、`cell_size`（Number） | ChangesState | `ImportGox`＋`EditSession::Replace` | GUI 匯入；測試 |
| `voxel.build_map`、`voxel.verify_map` | `grid`、`map_dir`（位置） | WritesOutside／ReadOnly | `BakeMap`、`WriteMap`、`SaveMap` | CLI `build-map`、`verify-map` |
| `voxel.inspect_grid`、`voxel.inspect_map` | `grid`／`map_dir`（位置） | ReadOnly | `ParseGrid`、voxel_map Module 的讀 | CLI `inspect`、`inspect-map` |
| ~~`voxel.catalog`~~ | — | — | 2026-12-13 拿掉：地圖的 catalog 條目改由 AssetBuilder 的 `import` 連同 region 一起登記（工具交互模式 A；[`asset-builder-case-voxel-declaration.zh-Hant.md`](asset-builder-case-voxel-declaration.zh-Hant.md) 第 3.3 節） | — |
| `voxel.import_boxes` | `json`、`pointer`、`grid`（位置） | WritesOutside | `ImportBoxes` | CLI `import-boxes` |
| `voxel.import_gox_file` | `file`、`grid`（位置）＋同 `voxel.import_gox` 的三個選項 | WritesOutside | `ImportGox`＋`WriteGrid` | CLI `import-gox` |
| `voxel.synthesize` | `kind`（Choice building／km2-ground／km2-building，位置）、`map_dir`（位置）、`size`（Integer）、`grid`（String） | WritesOutside | `SyntheticByName`、bake | CLI `synthesize` |

- CLI 的子命令、位置參數、選項、結束碼（0／1／2／3／4）、stdout 的字**都不變**：`CliTests.cmake` 不改。`verify-map` 找到不同時，處理函式回成功、`data` 寫 `{"same":false}`，`Main.cpp` 照它回 4（「不同」是結果，不是錯誤）。
- 鍵盤：`Action::Undo`、`Redo`、`Save` 改成呼叫表；其他 `Action`（工具、模式、朝向、視角、取消）是介面狀態，照舊（`#490:tools/voxel_map_editor/src/gui/Shortcuts.hpp:15-40`）。存檔遇到「檔案被改過」時 GUI 照舊問，答「覆蓋」再呼叫 `voxel.save{"overwrite":true}`。
- 核心（`Editing`、`Tools`、`MapBuild`、`GoxImport`）不改；`Main.cpp` 的 `std::cout` 移進處理函式的 `Reply::text`。

### 5.2 audio_editor

context：`Editor`（headless 時用 `PreviewPlayer({}, nullptr)` 建，`tools/audio_editor/include/audio_editor/PreviewPlayer.hpp:25-27` 允許）。表：`tools/audio_editor/include/audio_editor/Operations.hpp`，放在 core 函式庫。

**要改核心一處**：`Editor` 的 `Open`、`OpenSource`、`OpenProject`、`SaveProjectTo`、`Export`、`SetContentRoot`、`SetTrim`、`SetGain` 改回 `Result<void>`（今天回 `void`、失敗只寫 `Status()`，處理函式分不出成敗）。`Status()` 照舊寫，GUI 的行為不變。

| 操作 | 參數 | Effect | 呼叫的核心 | 前端 |
|---|---|---|---|---|
| `audio.info` | `source`（位置） | ReadOnly | `DecodeWav`、`Peak` | CLI `info` |
| `audio.convert` | `source`（位置）、`content`、`id`、`path`、`catalog`（選填） | WritesOutside | `ExportSound` | CLI `convert` |
| `audio.open` | `path` | ChangesState | `Editor::Open` | GUI 開檔；測試 |
| `audio.save_project` | `path` | WritesOutside | `Editor::SaveProjectTo` | GUI；測試 |
| `audio.export` | — | WritesOutside | `Editor::Export` | GUI；測試 |
| `audio.set_content_root` | `path` | ChangesState | `Editor::SetContentRoot` | GUI；測試 |
| `audio.set_catalog` | `catalog`（選填；沒給＝第一個） | ChangesState | `Editor::SetCatalog` | GUI；測試 |
| `audio.set_id`、`audio.set_path` | `id`／`path` | ChangesState | `Editor::SetId`／`SetPath` | GUI；測試 |
| `audio.set_trim` | `start`、`end`（Integer ≥ 0） | ChangesState | `Editor::SetTrim` | GUI；測試 |
| `audio.set_gain` | `gain_db`（Number） | ChangesState | `Editor::SetGain` | GUI；測試 |
| `audio.inspect` | — | ReadOnly | 專案、來源、修剪、增益、未存（`data` 同欄） | 測試 |

- CLI 的形、結束碼、stdout 不變：`CliTests.cmake` 不改。
- 試聽（播放、停止、音量）不登記：它是介面上的預覽，結果是聲音，不是文件的狀態（第 11 節第 8 點）。
- GUI 的「GUI；測試」那幾項：選單與欄位改成呼叫表。audio 沒有文件操作的快捷鍵（`tools/audio_editor/src/gui/EditorWindow.cpp:115` 的空白鍵是試聽），所以鍵盤這一路在 audio 只有試聽，照舊。

## 6. 不在這一批（理由）

| 不做 | 在哪 |
|---|---|
| MCP adapter（stdio、`server/discover`、`tools/list`、`tools/call`） | 之後（使用者「MCP先不急」）；研究頁第 6 節是參考 |
| 跨執行緒的請求佇列（有視窗時 MCP 從另一條執行緒來） | 之後跟 MCP 一起（研究頁第 6.3 節，用編排層的交換點） |
| 遊戲的除錯主控台 | 沒有點名的需求；`shell` 已經能用 |
| 參數的 `default` | 第 4.7 節 D6 |
| 回覆的 `outputSchema` | MCP 選填；之後要時再加 |
| model_viewer、ui_editor、場景編輯器的表 | 各工具開工時寫（T3 起） |
| CLI 的一次多個操作（腳本模式） | 沒有需求；文件類操作經測試、之後經 MCP |

## 7. 測試清單

`tests/common/shell/`（doctest，標記 `[sh-…]`；ctest `shell.*`，標籤 `cpu`）。測試自己寫一個小 context 與錯誤型別。

| # | 案例 |
|---|---|
| 1 | `Add` 的順序；同名取代：位置不變、回傳 true、舊的 handler 不再被呼叫 |
| 2 | 找不到名字 → 外層 `UnknownOperation`（detail＝名字），handler 沒跑 |
| 3 | 參數不是 object → `InvalidArguments`（detail 寫 `(top)`，修訂 1） |
| 4 | 缺必填 → `InvalidArguments`，Pointer `/name`；選填缺了 → 成功、`Has` 為 false |
| 5 | 多一個鍵 → `InvalidArguments` |
| 6 | 每一種形的錯型別（6 種 × 典型的錯）；`Integer` 收 `1.0`、`1e0`（修訂 1，照 JSON Schema）、`1.5` 與超出 int64 不合；`Number` 收整數字面 |
| 7 | 範圍含端點：min、max 剛好成功；差一不合（Integer 與 Number 各一） |
| 8 | `Choice` 不在列表 |
| 9 | 陣列個數的上下限；巢狀錯誤的 Pointer `/cells/2/1` |
| 10 | `null` 不合 |
| 11 | handler 拿到的 `Arguments`：各讀法的值；`Reply` 的 `text`、`data` 原樣回 |
| 12 | handler 的錯誤原樣在內層（code、message、detail 不變） |
| 13 | **檢查與 Schema 一致**：同一張約 30 個參數案例的表，`Call` 的接受／拒絕和期待相同；`InputSchema` 的文字和期待逐字相同，並能被 `Json::Parse` 讀回（本機另用 Python `jsonschema` 跑同一張表，第 4.4 節） |
| 14 | `InputSchema`：沒有參數時是 `{"type":"object","properties":{},"additionalProperties":false}`；說明裡的引號、換行、UTF-8 被正確跳脫 |
| 15 | CLI：位置參數的順序；缺位置參數、多一個字 → 不合 |
| 16 | CLI：`--name value`、`_` ↔ `-`；不認得的選項；同一個純量選項兩次 → 不合；值以 `--` 開頭＝缺值；`-1` 是值 |
| 17 | CLI：陣列選項重複出現；逗號分隔的向量；更深的巢狀 → 不合；`Boolean` 選項不帶值＝true |
| 18 | CLI：整數 `1.5`、`1e3`、超出 int64 → 不合；`Number` 讀 `0.5`、`-2` |
| 19 | CLI 的輸出經 `Json::Parse`＋`Call` 跑通（兩個工具的實際用法） |
| 20 | `Usage` 的文字 |
| 21 | 決定性：同一張表做兩次，`Infos`、`InputSchema`、`Usage`、CLI 輸出逐位元組相同 |

工具（`tests/voxel_map_editor/`、`tests/audio_editor/`，標籤 `cpu`）：

| # | 案例 |
|---|---|
| T1 | 每個文件類操作：經表呼叫與直接呼叫核心的結果相同（voxel：格子內容與 `TakeChanges`；audio：`Project()` 與 `Status()`） |
| T2 | voxel：`fill_shape`、`brush_stroke` 各是一步 undo；`voxel.undo` 經表撤回的就是那一步 |
| T3 | voxel：`save` 遇到檔案被改過 → 內層 `FileChanged`；`overwrite:true` 寫入 |
| T4 | audio：`Editor` 各方法的失敗回 `Result` 的錯誤（新），`Status()` 的字照舊（既有判定不變） |
| T5 | 兩個工具的 `CliTests.cmake` 不改、照樣通過（gui 與 cli 兩個變體） |
| T6 | 兩個工具的表：每個操作的 `InputSchema` 經 `Json::Parse` 讀得回 |
| T7 | voxel GUI：`Ctrl+Z`、`Ctrl+S` 經表（既有的 GUI 測試照樣通過；依 #490 合併後的測試再定細節） |

## 8. 突變、改判定的檢證、停止條件

- **突變**（D184 範圍 A）：`tests/common/shell/mutations.json`（前綴 `sh-`；新 Module 全部是新突變、全跑）約 20～24 條，例：同名改成追加、`Infos` 不照順序、缺必填不擋、多的鍵不擋、`Integer` 收小數字面、範圍改成不含端點、`Choice` 不比、陣列個數不比、`null` 當成沒給、handler 錯誤被改寫、Schema 漏 `additionalProperties`、漏 `required`、CLI `_`／`-` 不轉、純量選項兩次不擋、`--` 開頭的值不當缺值、逗號不拆。工具的表各加約 4～6 條（例：`undo` 對到 `redo`、`overwrite` 被忽略、`verify-map` 不同時回 0）。每條只在預期的測試失敗時算 killed（`portable-verification`）。完整重跑（範圍 A：PR diff 的 `file` 上的既有突變，加本線新加或改過的）在 Linux 主機上，只經 `docker --context gyo-linux`。
- **改判定的檢證**：計畫是**不改任何既有測試的判定**——兩個工具的 `CliTests.cmake` 不改；audio 既有的 `EditorTests` 只在呼叫處接住新的回傳值（`[[nodiscard]]`），期待值不動。若實作中發現要改既有判定（例：#490 合併後 voxel GUI 測試直接讀 `EditorWindow` 的成員），停下照五點寫給主會話。
- **停止條件**：實作超過 51 h；單一問題超過 2 h；發現要改 `json` 或 Kernel 的公開介面（例：要 `json` 加可持有的值）；#490 合併後的程式和第 5.1 節的假設差很多（例：`EditSession` 的形變了，voxel 表要重想）；CLI 的形或結束碼保不住、`CliTests.cmake` 非改不可。都停下回報主會話。

## 9. 分批、模型／檔位、估時

```text
shell（上段：新 Module 的公開介面）
├─ 第 1 步  high｜骨架：modules.csv、CMake、標頭的型別、空的 Call、測試骨架                     1.5 h
├─ 第 2 步  high｜ValueShape、參數檢查與 Pointer、OperationTable、Arguments（測試 1-12）          4.5 h
├─ 第 3 步  high｜InputSchema、CLI 轉換、Usage、決定性（測試 13-21）、本機 jsonschema 對照         4.0 h
├─ 第 4 步  medium｜Module 頁、README、dev_log；shell 的突變（約 22 條）全跑                       2.0 h   ← 到這裡不碰工具的檔
│  ═══ #490 合併後（fetch＋merge gyo2）═══
├─ 第 5 步  high｜audio：Editor 改回 Result、Operations.hpp 約 12 個操作、Main.cpp、GUI 改呼叫表（T1、T4-T6） 6.0 h
├─ 第 6 步  high｜voxel：VoxelDocument 搬出、Operations.hpp 約 17 個操作、Main.cpp、鍵盤（T1-T3、T5-T7）  10.0 h
├─ 第 7 步  medium｜工具的突變、L1 三平台、Linux 完整重跑（範圍 A）                               2.0 h
└─ 第 8 步  high｜設計審查、純淨 Code Review、修正、合併前核准頁                                   4.0 h
                                                                                     合計 34.0 h
```

（研究頁的估計：shell 12～16 h、voxel 8～12 h、audio 4～6 h。本卡多算的：audio 核心改回傳 1 h、voxel 的 CLI 子命令也登記 2 h、第 7、8 步 6 h。）

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high | 上段（公開介面），navigator：上段不用小模型；沒有時序或決定性的難點，不需要 xhigh |
| 設計審查（批次表〈每批的設計審查〉） | Opus／high | 讀宣告與 Bevy 對照；和實作者同模型（規則如此） |
| 純淨 Code Review | Fable／high | 機制級（新的 Engine Module，`pure-review-fable-only-for-mechanism` 的試行）；Fable 用不了時 Opus，報告寫明 |
| 突變的執行 | Opus／medium | 執行與記錄（gearbox medium） |
| 檢證者 | 不需要 | 計畫不改判定；要改時照第 8 節停下 |

PR：本 draft PR（base `gyo2`）同一條線，核准後實作接著推（`fewer-prs`）。L1 三平台（linux-x64、windows-x64、macos-arm64）。

## 10. 審查與完成條件

- **完成條件**：第 7 節的案例通過；突變全跑、存活的逐條分類（契約要補／不補）；本機 `ctest -L cpu` 通過；L1 三平台綠；設計審查與純淨 Code Review 的結論寫進合併前核准頁；Module 頁的 DI 定稿；dev_log 與實作同一變更。
- 證據放主 checkout 的 `build/evidence/v8-arch-gyo2-shell/`。

## 11. 卡片自己判的（隨動工前核准，可推翻）

1. **型別名用 `Operation…`**（`OperationInfo`、`OperationTable`），不用 `Command`：Kernel 已有 `Commands`（ECS 的延遲命令），同詞異義（N1）；研究頁第 5.2 節同理。`Shell` 只當 namespace，不當類別名（同名類別會遮住 namespace，N13 的例外）。
2. **`OperationTable` 是樣板（`Context`、`E`）**：比過「handler 自己捕捉 context」（不用樣板）——GUI 的 context 在 Resource 裡，捕捉指標會在 Resource 換位置時失效；Bevy 也是呼叫時才把 World 給 handler。
3. **錯誤兩層、`Call` 回 `Result<Result<Reply, E>, ShellFailure>`**：比過 (a) 一個 `ShellFailure::Failed` 把 handler 的錯誤壓成 `CauseDetail` 字串——前端拿不到工具的錯誤碼，audio 的結束碼 3／4 就分不出來；(b) 自訂一個 variant 型別——多一個型別，內容和巢狀 `Result` 一樣。
4. **同名再登記照 Bevy 取代**（Godot 拒絕）：誤用不加守衛；工具也可以用它換掉預設的操作。
5. **不檢查名字的字元**：MCP 的名字規則是 MCP 的事，之後在 adapter 裡管。
6. **CLI 子命令 ↔ 操作名用工具裡的小表**，不從名字推（`build-map` 和 `voxel.build_map` 差前綴與 `-`／`_`；推的規則一變兩邊都得改）。
7. **CLI 只開檔案類操作**；文件類操作（`set_cells` 等）沒有 CLI 子命令：CLI 一個行程一個命令，開檔、改、存分三次沒有用；這些經測試、之後經 MCP。
8. **audio 的試聽不登記**；voxel 的介面狀態不登記（研究頁第 8.1 節）。
9. **`shell` 不帶預設資料檔**：它沒有門檻、時間、外觀之類的值（批次表第 6 項不適用）。工具 CLI 的預設（`--cell-size` 0.5、`--size` 2000）留在工具裡，工具不是 Engine Module。
10. **沒有 `default`、`Reply::data` 是 JSON 文字**：第 4.7 節 D6、D7（`json` 沒有可持有的值）。
11. **`Effect` 三值**：`ReadOnly`／`ChangesState`／`WritesOutside`。名字中立（不寫「文件」「undo」），遊戲的除錯命令也套得上；之後 MCP 的 `readOnlyHint` 對 `ReadOnly`、`destructiveHint` 對 `WritesOutside`。比過「這一輪不放、等 MCP」：之後每張表都得再改一次。
12. **`ValueShape` 用工廠函式建**：表寫起來像 `{"from", ValueShape::ArrayOf(ValueShape::Integer(), 3, 3), "One corner cell"}`；遞迴的 item 怎麼存是實作細節。向量用 `ArrayOf(Integer, 3, 3)`，不加 `IntegerVector3` 這種形（研究頁第 5.3 節草案有）：少一種形，JSON Schema 照樣寫得出。

## 12. 要使用者定的

### Q1　`shell` Module 本身（第 1～4 步）可不可以在 #490 合併前先做

開卡時的決定是「宣告現在寫，實作等 #490 合併後開始」，理由是「免得兩邊同時改工具的檔案」（HANDOFF `-1211-open-shell-and-sync-diff-cards`）。

- **A（推薦）**：第 1～4 步（`engine/modules/shell`、`tests/common/shell`、`config/modules.csv` 一列、文件）核准後就做；碰工具的第 5～8 步等 #490 合併。理由：第 1～4 步不碰 `tools/` 與 `plugins/`，和 #490 沒有共同的檔（`config/modules.csv` #490 沒改：它改的是 `config/plugins.csv`），原本的理由不適用；#490 合併時 `shell` 已有測試與突變，工具的表可以馬上接。
- **B**：照開卡時的決定，全部等 #490 合併。

### 第 11 節的卡片判

若有要推翻的，請在核准時一起說；沒有的話照第 11 節做。

## 13. 修訂 1：第 1～4 步實作與宣告的差異

都是卡片判（可推翻）；公開介面的形、第 2 節的前提、第 11 節 12 條都沒動。

| # | 宣告（修訂 0） | 實作 | 為什麼 |
|---|---|---|---|
| R1 | `Integer` 只收整數字面（`1.0`、`1e0` 不合） | 收值是整數的任何數字、在 int64 內（`src/WholeNumber.cpp`） | JSON Schema 的 `integer` 收 `1.0`；只收字面的話檢查和 Schema 說的不一樣，違反 SH-2。CLI 那邊照舊只寫整數字面（人打的字） |
| R2 | `ShellFailureCode` 兩個值 | 加 `WriteFailed` | `Json::Writer` 碰到非 UTF-8 的字或沒記憶體會失敗；不能吞掉，也不是 `InvalidArguments`（參數的形沒錯）。CLI 的字非 UTF-8 時算 `InvalidArguments`（`a word: not UTF-8`，那是使用者給的字） |
| R3 | `InputSchema` 回 `std::string` | 回 `Base::Result<std::string, ShellFailure>` | 同 R2：操作的名字、說明、choice 是工具給的文字，可能不是 UTF-8 |
| R4 | 參數不是 object 時 Pointer 是空字串 | detail 寫 `(top)` | 空字串在 `pointer: why` 的 detail 裡讀不出來 |
| R5 | CLI 的 `Number` 用 `std::from_chars` | 用 `Json::Parse` 讀、`Json::WriteValue` 原字寫出 | 一份文法：CLI 收的數字和 `Call` 讀的 JSON 數字是同一套規則，不另寫一個解析器 |
| R6 | CLI 檢查缺位置參數、必填選項 | CLI 不檢查，`Call` 擋（`Usage` 照樣標必填） | 同一件事只在一處判；CLI 的結果一定接著 `Call`（第 1 節第 2 步） |
| R7 | 突變約 22 條 | 28 條（`tests/common/shell/mutations.json`） | 多的是 R1 的整數界線（`sh-integer-truncates`、`sh-integer-limit`）、Pointer 跳脫、CLI 數字 |
| R8 | 第 7 節第 13 條本機另跑 Python `jsonschema` | **還沒跑**：本機沒有 `jsonschema`，安裝要使用者同意（下載）。案例表 `tests/common/shell/schema_cases.json`（40 案）與腳本 `check_schema_cases.py` 已備好；CI 那邊 `Call` 跑同一張表 | 修訂 3：使用者選 B（HANDOFF `v8-arch-gyo2-1212-497-r8-jsonschema-docker`），在 Linux 主機的 Docker 裡跑；draft 2020-12、draft-07 各 40 案一致（核准頁第 5 節） |

## 14. 修訂 2：第 5～7 步實作與宣告的差異

基底：`origin/gyo2` 的 #490 合併（`4ca33b1f6`，merge 進本分支 `771ea73bc`）。第 5.1 節的假設（`EditSession`、`SaveEditor`、`OpenEditor`、`MapPreview` 的形）和合併後的程式相同，第 8 節的停止條件沒碰到。

| # | 宣告（修訂 1） | 實作 | 為什麼 |
|---|---|---|---|
| R9 | audio：`SetTrim`、`SetGain` 改回 `Result<void>`；`Export` 回 `Result<void>`；「選單與欄位改成呼叫表」 | `SetTrim`、`SetGain` 照舊 `void`；`Export` 回 `Result<ExportReport>`。GUI：選單、按鈕（Save Project、Whole source、0 dB、Export）與啟動時開的檔呼叫表；拖曳、逐字輸入、對話框的回答（`Editor::Chose`）照舊直接呼叫 `Editor` | `SetTrim`、`SetGain` 把值夾進範圍、不會失敗，回 `Result` 只會多一個永遠成功的分支；範圍外的值由表擋（`audio.set_trim` 沒有來源 → `InvalidSettings`，`audio.set_gain` 的 `gain_db` 是 `Number(kMinGainDb, kMaxGainDb)`）。`Export` 的報告是 `audio.export` 的 `data`。前端的分法照研究頁第 250、377 行：每格都在變的拖曳與打字不是一次操作 |
| R10 | `OperationTable` 只有 `Call(context, name, Json::Value)` | 加 `CallText(context, name, jsonText)`：先找名字，再 `Json::Parse`；不是 JSON → 外層 `InvalidArguments`（`the arguments are not JSON`，detail＝`json` 的原因） | `Json::Value` 是 `Json::Document` 的視圖（第 4.7 節 D7），前端得自己持有文件；兩個工具的 CLI、GUI、測試都是「一段 JSON 文字 → 呼叫」，不加的話每個前端各寫一次。先找名字：名字錯時報 `UnknownOperation`，不被參數的錯蓋過。測試 `[sh-call-text]`、突變 `sh-call-text-parse-first` |
| R11 | 錯誤碼照舊 | audio 加 `UnknownFileKind`（副檔名既不是專案也不是 WAV）；voxel 加 `InvalidOption`（選項的值不合：`--block`、`catalog` 的名字、`--size`、太大的盒子）、`NotOpen`（文件類操作時沒有開著的格子） | 這些原本只寫 `Status()` 或 `std::cerr`，處理函式要回錯誤才分得出成敗。`InvalidOption` 在 voxel CLI 對結束碼 2（和原本一樣是用法錯），`CliTests.cmake` 不改、照樣通過 |
| R12 | `voxel.open` 的參數 `grid`、`map_dir` | 加選填 `fresh`（Boolean） | GUI 的「New」是同一件事（不管檔案內容、從空格子開始），不加的話 New 得繞過表 |
| R13 | context 是「搬出來的 `session_`、`files_`、`preview_`」 | `VoxelDocument`（`include/voxel_map_editor/Document.hpp`，core 函式庫）：`Open`、`Save`、`ImportGoxFile`、`SyncPreview`、`Generation()`；GUI 的 Resource `EditorState` 用 `unique_ptr<VoxelDocument>` 持有，`EditorWindow` 拿它的參照 | `Generation()`（預覽跟上文件的次數）是 GUI 的草稿與縮放範圍要的，跟著預覽走；`unique_ptr` 讓 Resource 被搬動時位址不變（第 11 節第 2 點的理由） |
| R14 | `verify-map` 不同時回成功、`data` 寫 `{"same":false}` | 同宣告；文字照舊印到 stderr | 原本「不同」的報告就在 stderr；`CliTests.cmake` 不改 |
| R15 | 工具的突變各約 4～6 條 | audio 新 6 條、voxel 新 7 條；既有 3 條改 `find`（`tools-audio-open-project-rewrites`、`vme-cli-verify-different`、`vme-cli-exclude-layer`：程式搬進 `Operations.cpp`／`Editor.cpp` 改寫，期待值與判定不變） | 每條對一個獨立的錯判（undo 對到 redo、一筆畫變成多步、`overwrite` 被忽略、存檔沒先跟上預覽等） |

- **改判定**：沒有。兩個工具的 `CliTests.cmake`、GUI 測試、`EditingTests` 不改；audio `EditorTests.cpp` 只在 20 處呼叫加 `static_cast<void>(…)` 接住 `[[nodiscard]]`，期待值不動（第 8 節）。
- 處理函式放在 `Operations.cpp` 的 `namespace handlers`：`Open`、`Save`、`Export` 等和核心函式同名，取位址時多載解析不出來。

## 15. 修訂 3：第 8 步兩種審查後的修正

審查：設計審查（Opus／high）、純淨 Code Review（Fable／high），範圍 `85cad7a21..6b7d00437`。報告在主 checkout `build/evidence/v8-arch-gyo2-shell/design-review-step8.md`、`pure-code-review-step8.md`。兩份都指出第 1 項；其餘是各自的。

| # | 修訂 2 | 修正後 | 出處與理由 |
|---|---|---|---|
| R16 | 處理函式用 `Json` 的 `AsInt64` 讀陣列裡的整數 | `shell` 公開 `IntegerOf(Json::Value)`，和檢查同一套讀法；voxel 的格子、方塊顏色都用它 | 兩份審查第 1 項：`{"cells":[[1.0,0,0]]}` 通過檢查、在處理函式裡碰到 assert 中止（先寫 `[voxel-ops-whole-number]` 重現：SIGABRT，修後通過）。根因是檢查與讀值不在同一出口，違反 SH-2；SH-2 定稿改成「推四樣」 |
| R17 | R9：GUI 的對話框回答、catalog 下拉直接呼叫 `Editor`；voxel 方塊表沒有操作 | audio：`Editor::Chose` 拿掉，改成 `OperationForDialog(purpose)`，對話框的回答、catalog 下拉經表；voxel：加 `voxel.add_block`、`update_block`、`remove_block`（方塊號碼和 `set_cells` 的 `block` 一樣從 1 起），方塊表的按鈕經表。不經表的只剩逐幀的拖曳、逐字輸入、介面狀態 | 設計審查第 1、2 項，純淨審查第 3、6 項：研究頁只排除逐幀互動與介面狀態（研究頁第 250、377 行），R9 把例外放寬到沒寫的地方 |
| R18 | R9：`SetTrim` 留 `void`，處理函式自己判「沒有來源」 | `Editor::SetTrim` 回 `Result<void>`（沒有來源 → `InvalidSettings`），處理函式不再判 | 設計審查第 3 項：同一條規則兩處、核心把失敗吞掉。`SetGain` 只夾範圍，照舊 `void` |
| R19 | 兩個工具各寫參數工廠、`Answer`、GUI 的 JSON 組法（寫不出時退回 `{}`） | `shell` 公開 `Required`、`Optional`、`Positional`（`Operation.hpp`）與 `ObjectText`（`ObjectText.hpp`，寫不出 → `WriteFailed`）；工具的 `Answer` 是 `ObjectText` 上的薄層（錯誤碼換成工具的 `WriteFailed`） | 兩份審查：同一份膠水兩份；退回 `{}` 讓錯誤變成「缺參數」，誤導 |
| R20 | voxel CLI 對每個命令都看 `same:false` | 只對 `voxel.verify_map` 看 | 設計審查第 3 項 |
| R21 | voxel 視窗把 `shell` 的拒絕換成工具的 `InvalidOption` | 原樣報告 `ShellFailure`（記日誌、顯示），不借工具的錯誤碼 | 設計審查有疑慮第 10 點 |
| R22 | 小處 | `CallText` 只找一次名字；`mode`、`shape` 的選項與讀法出自同一張表；`synthesize` 的 `size` 範圍寫進形（`16..kMaxSyntheticCells`，超出由 `shell` 擋，結束碼同為 2）；`orientation`、`block` 的上限用常數；audio `[audio-ops-info]` 的 peak 改成和 `Peak` 比（原本拿自己比自己）；個數檢查拿掉；`mutations.json` 回到原本的縮排 | 兩份審查的小項 |

- **改判定**：沒有。audio `EditorTests.cpp` 的對話框案例原本呼叫 `editor.Chose(...)`，改成照視窗的做法經表（`OperationForDialog`），期待值不動；`SetTrim` 的三處呼叫加 `static_cast<void>`。
- 留到之後、或要使用者定的：見合併前核准頁。

## 修訂紀錄

- 2026-12-11：新頁（修訂 0）。
- 2026-12-11：修訂 1。動工前核准（Q1＝A）；第 1～4 步實作與宣告的差異（第 13 節），第 4.2、4.3、4.4、7 節就地改、標「修訂 1」。
- 2026-12-12：修訂 2。#490 合併後第 5～7 步（audio、voxel 的操作表、工具的突變）實作與宣告的差異（第 14 節）。第 4、5 節不就地改，以第 14 節為準。
- 2026-12-12：修訂 3。第 8 步兩種審查後的修正（第 15 節，R16～R22）。
