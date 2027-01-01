# 命令層（shell）Module（`engine/modules/shell`）

更新：2026-12-12（`CallText`，宣告修訂 2 R10；`IntegerOf`、參數的工廠、`ObjectText` 與 DI 定稿案，修訂 3 R16、R19）。2026-12-11（`v8-arch-gyo2-shell`：新建；照 shell 的事前宣告（冷庫 `docs/architecture/target/v2/shell-declaration.zh-Hant.md`），使用者 2026-12-11 動工前核准修訂 0、Q1＝A〔HANDOFF `v8-arch-gyo2-1211-shell-q1a-start`〕；上層是研究 #492 `research/tool-ops-mcp-research.zh-Hant.md`）。**最終文字在合併前核准時定**。

## 一個例子

voxel_map_editor 把「填一個方塊範圍」登記成操作 `voxel.fill_shape`：名字、參數（兩個角、形狀、模式、方塊、朝向）、處理函式。之後誰要做這件事都用名字呼叫它：

- 測試：`table.Call(document, "voxel.fill_shape", {"from":[0,0,0],"to":[15,3,0],…})`，比回覆的 `data`。
- 命令列：`Main.cpp` 把子命令對到操作名，`ArgumentsFromCommandLine` 把字轉成同樣的 JSON，再 `Call`。
- 之後的 MCP：`tools/list` 用 `InputSchema` 產生每個操作的 `inputSchema`，`tools/call` 就是 `Call`。

```cpp
namespace Shell = GYO::Engine::Shell;
Shell::OperationTable<VoxelDocument, Error> table;
table.Add({.name = "voxel.undo", .description = "Undo the last step", .effect = Shell::Effect::ChangesState},
          [](VoxelDocument& document, const Shell::Arguments&) -> Result<Shell::Reply> { ... });

auto arguments = Json::Parse(R"({"cells": [[0, 0, 0]], "mode": "add", "block": 1, "orientation": 0})");
auto called = table.Call(document, "voxel.set_cells", arguments->Root());
if (!called) { /* ShellFailure：沒有這個操作，或參數不合；處理函式沒跑 */ }
else if (!*called) { /* 處理函式自己的 Error，原樣 */ }
else { print((*called)->text); }
```

`shell` 不知道「地圖」「方塊」「undo」：它只看名字、參數描述與 JSON 參數；context 是工具自己的型別。

## 1. 位置與依賴

- `engine/modules/shell/`，`GYO::Shell`，`library_only`、`default=no`（不在任何 World 裡；產品或工具不選就不連結）。
- 依賴：`GYO::Base`；登記的 Module 依賴 `json`（SH-6，連結由 `tests/common/shell/CMakeLists.txt` 的 `gyo_expect_links` 查）。
- 主參考：Bevy `bevy_remote`（`6a911653f`）的方法表；參數描述照 Godot 的 `PropertyInfo` 補上。偏離與理由在宣告第 4.7 節。

## 2. 型別與函式

| 標頭 | 內容 |
|---|---|
| `ShellFailure.hpp` | `ShellFailureCode`：`UnknownOperation`、`InvalidArguments`、`WriteFailed`；`ShellFailure`、`ShellResult<T>` |
| `ValueShape.hpp` | 一個值的形：`Boolean`、`Integer(min,max)`、`Number(min,max)`、`String`、`Choice(choices)`、`ArrayOf(item,minItems,maxItems)` |
| `Operation.hpp` | `Parameter`（名字、形、說明、`required`、`positional`）與工廠 `Required`、`Optional`、`Positional`；`Effect`（`ReadOnly`／`ChangesState`／`WritesOutside`）、`OperationInfo`、`Reply`（`text`、`data`）、`Arguments`（檢查過的參數的讀法）、`IntegerOf`（檢查過的整數，含陣列的 item） |
| `OperationTable.hpp` | `OperationTable<Context, E>`：`Add`、`Infos`、`Find`、`Call`、`CallText` |
| `Schema.hpp` | `InputSchema(info)`：參數的 JSON Schema（一行） |
| `ObjectText.hpp` | `ObjectText(write)`：一個 JSON object 的文字（呼叫的參數、回覆的 `data`）；寫不出 → `WriteFailed` |
| `CommandLine.hpp` | `ArgumentsFromCommandLine(info, words)`、`Usage(info)` |

## 3. 契約

### 3.1 表

- `Add` 加一個操作；同名的被取代、位置不變，回 `true`（照 Bevy 的 `RemoteMethods::insert`）。名字不檢查，由工具定（例：`voxel.fill_shape`）。
- `Infos()` 照第一次加入的順序。
- `Call(context, name, arguments)`：
  1. 找不到名字 → 外層 `UnknownOperation`（detail＝名字），處理函式不跑。
  2. 參數不合（第 3.2 節）→ 外層 `InvalidArguments`，處理函式不跑。
  3. 跑處理函式，它的 `Result<Reply, E>` **原樣**放進外層的成功值。
- `CallText(context, name, text)`：參數是 JSON 文字（命令列、GUI、測試都是這樣給的）。先找名字（找不到 → `UnknownOperation`），再讀 JSON（不是 JSON → `InvalidArguments`，message `the arguments are not JSON`，detail＝`json` 的原因），之後同 `Call`。
- 同步、無狀態：在呼叫端的執行緒跑完；表不加鎖（要跨執行緒的前端自己排隊）。

### 3.2 參數的檢查

- 參數是 JSON object；描述以外的鍵、缺必填、`null` 都不合。成員照文件順序檢查，之後照參數順序找缺的；報第一個不合的。
- detail 是 `<JSON Pointer>: <原因>`（參數本身寫 `(top)`），例 `/cells/2/1: above the maximum 9`。
- 各形：`Boolean`＝true／false；`Integer`＝值是整數的數字（照 JSON Schema 的 integer，`1.0`、`1e3` 也是）且在 int64 內、在範圍內（含端點）；`Number`＝任何數字、在範圍內；`String`＝字串；`Choice`＝字串且在列表裡；`ArrayOf`＝陣列、個數在範圍內、每個 item 照 item 的形。
- `Arguments` 只在檢查過後由 `Call` 交給處理函式；讀沒有描述的名字、讀成別的形、讀不在的參數（先用 `Has`）是 Programmer Error。
- 陣列的 item 由處理函式自己走；`Integer` 的 item 用 `IntegerOf` 讀，和檢查同一套讀法（`1.0` 讀成 1）。用 `json` 的 `AsInt64` 讀會在 `1.0` 失敗。

### 3.3 JSON Schema

`InputSchema(info)` 寫 `{"type":"object","properties":{…},"required":[…],"additionalProperties":false}`；沒有必填就不寫 `required`。每個參數：`type` 先寫，再寫形的界限（`minimum`／`maximum`、`enum`、`items`／`minItems`／`maxItems`），最後 `description`。只用 draft 2020-12 與 draft-07 讀法相同的關鍵字，不寫 `$schema`。Schema 收的值與 `Call` 收的相同，只有超出 int64 的整數例外（Schema 沒有寫這個上下限，`Call` 不收）。名字、說明、選項不是 UTF-8 時 `WriteFailed`。

### 3.4 命令列

- `words` 是子命令之後的字。位置參數照參數順序取不以 `--` 開頭的字，多一個字不合。
- 其他參數寫 `--name value`，名字的 `_` 寫成 `-`。值以 `--` 開頭＝缺值（`-1` 是值）。`Boolean` 只寫 `--name`（＝true）。`ArrayOf` 每出現一次是一個 item；item 是純量陣列時寫成逗號分隔（`0,0,0`）；更深的 item 寫不出來（不合）。純量選項出現兩次不合。
- 字照參數的形變成 JSON：`Integer`＝JSON 文法的十進位整數，`Number`＝JSON 文法的數字（沒有 `+1`、`.5`、`inf`，不看 locale），位置的 `Boolean`＝`true`／`false`，`String`、`Choice`＝字本身。範圍、選項、必填交給之後的 `Call` 檢查。
- 位置參數是 `ArrayOf`＝Programmer Error。
- `Usage(info)`：`<file> <grid> [--exclude-layer <string>]... [--cell-size <number>]` 這種一行，給工具的說明文字用。

## 4. Design Invariants（定稿案，待合併前核准）

- **SH-1 不知道 context**：`shell` 不知道處理函式改的是什麼；context 型別是工具的。
- **SH-2 一份描述推四樣**：參數檢查、JSON Schema、命令列轉換，以及處理函式讀檢查過的值（`Arguments` 與 `IntegerOf`），都只從 `OperationInfo` 推、照同一套規則。檢查收的值與 Schema 描述的值相同，只有超出 int64 的整數例外（Schema 不寫這個上下限，檢查不收）。`tests/common/shell/schema_cases.json` 是兩邊共用的案例表。
- **SH-3 錯誤兩層、原樣傳**：`shell` 只報自己的三種：`UnknownOperation`、`InvalidArguments`（含 `CallText` 的「不是 JSON」）、`WriteFailed`。處理函式的 `Result<Reply, E>` 原樣放在外層的成功值裡，不轉換、不包裝、不記日誌。
- **SH-4 同步、不留呼叫之間的狀態**：`Call`、`CallText` 在呼叫端的執行緒跑完；`shell` 沒有執行緒、全域狀態、I/O、undo；表只存登記的操作。
- **SH-5 決定性**：同樣的表與同樣的參數，`Infos()` 的順序、`InputSchema`、`Usage`、`ArgumentsFromCommandLine` 的輸出逐位元組相同。
- **SH-6 依賴**：只依賴 `Base` 與 `json`。

SH-2 的另一半：Python `jsonschema` 用同一張案例表跑（`tests/common/shell/check_schema_cases.py`，CI 沒有 `jsonschema`，要手動在容器裡跑）。2026-12-12 在 Linux 主機的 Docker 跑過，draft 2020-12、draft-07 各 40 案都和 `Call` 一致（宣告 R8）。

## 5. 不在這裡

MCP adapter、跨執行緒的請求佇列、參數的 `default`、回覆的 `outputSchema`：見宣告第 6 節。
