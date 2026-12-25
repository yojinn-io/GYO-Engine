[日本語](README.md) · [English](README.en.md)

# GYO-Engine

GYO 是 C++20 遊戲引擎。核心是 ECS（Kernel），時間、輸入、視窗、資產、渲染、UI、音訊、物理、網路等功能都是由產品選用的 Module。引擎程式庫靜態連結進遊戲與設計工具。遊戲擁有自己的規則與內容，引擎不依賴特定的遊戲或工具。

要做遊戲的人，請先讀[開發者手冊](docs/handbook/README.ja.md)（日文）。

## 目錄與責任

| 目錄 | 責任 |
|---|---|
| `engine/` | 引擎：`core/`（OS、數學、時間等底層）、`ecs/`（Kernel）、`orchestration/`（組裝 Product 與 World）、`modules/`（選用的功能） |
| `plugins/` | 連接第三方軟體（SDL、Dear ImGui 等）的 Plugin，產品選了才建置 |
| `config/` | 登記檔：`games.csv`、`tools.csv`、`modules.csv`、`plugins.csv` |
| `games/<game>/` | 遊戲程式碼與最小專案宣告；遊戲自己的 Go 服務也放這裡 |
| `assets/<game>/` | 遊戲的內容、catalog 與 `content.json` |
| `tools/<tool>/` | 設計工具（地圖、音訊、模型、資產、物品、UI）；部分輔助用的 Python 腳本也在這裡 |
| `examples/` | 示範產品怎麼使用引擎的例子程式（不是引擎、也不是測試；`GYO_BUILD_EXAMPLES`，預設跟著 `BUILD_TESTING`） |
| `tests/common`、`tests/<project>` | 引擎共通測試與專案專屬測試 |
| `build/cmake`、`build/ci` | 建置、整合、封裝的支援 |
| `build/acceptance/` | 從產品外部執行的共通與專案專屬驗收 |
| `build/target/` | Git 忽略的建置樹、可執行產品與日誌 |
| `docs/`、`third_party/` | 設計文件，以及固定版本的第三方套件 wrapper |

請勿刪除整個 `build/`，其中包含需要版本管理的開發支援程式。

## 建置遊戲

需要 CMake 3.30 以上、C++20 compiler、Ninja 與 Python 3。Windows 先初始化 x64 MSVC 開發環境。第三方原始碼下載到建置樹。shader compiler 由引擎管理，和 `sdl_gpu` Plugin（`plugins/sdl_gpu/shader_tool`）一起建置成 host 用的程式。

在 `config/games.csv` 啟用遊戲與目標 OS，再從儲存庫根目錄執行：

```sh
cmake --preset dev -DGYO_GAMES=object_connect -DGYO_TOOLS=
cmake --build --preset dev --target gyo_object_connect
```

建置樹是 `build/target/_build/dev`，可執行的遊戲在 `build/target/object_connect/bin`。遊戲只讀執行檔旁的 `assets/object_connect`，執行時不需要原始碼樹。

`dev` 關閉測試、封裝與設計工具。遊戲不依賴測試、CI 程式與設計工具。不需要視窗與 GPU 的引擎部分，這樣驗證：

```sh
cmake --preset core
cmake --build --preset core
ctest --preset core
```

`test` preset 建置所有啟用的遊戲、預設工具、全部 Plugin 與它們的測試。GPU 驗證需要合適的繪圖環境。

## 設計工具與資產

```sh
cmake --preset dev -DGYO_GAMES= -DGYO_TOOLS=ui_editor
cmake --build --preset dev --target gyo_ui_editor
```

工具組裝到 `build/target/toolchain/bin`。工具寫出資料，遊戲只讀那些資料；沒有工具，遊戲照樣能執行。

資產放在 `assets/<game>/`，並登記到 catalog。建置時照 catalog 組裝；需要處理的格式（shader、貼圖等）由產品選用的 Module 與 Plugin 的處理器轉換。本機與 CI 走同一條路。遊戲的 CMake 不寫資產規則。

怎麼建立新遊戲、怎麼複製遊戲，見[建立與複製遊戲](docs/creating_games.md)（英文）。

## 整合與發佈

遊戲由 `games.csv` 選擇，工具由 `tools.csv` 選擇，不從目錄推測。必過的平台是 windows-x64 與 linux-x64；macos-arm64 在合併到 master 之後由選用的 workflow 檢查。

`Prepare Release` 選一條發佈線（`tools` 或一個遊戲），固定 commit，建置並驗證，再準備 tag 與 Draft Release。發佈 Draft 是另外的操作。發佈檔只含執行檔、資產與執行時的依賴，不含引擎 SDK 與原始碼。步驟見[發佈流程](docs/releasing.zh-Hant.md)。

## 設計文件

- [開發者手冊](docs/handbook/README.ja.md)（日文）：用法、Module 目錄、example 的讀法
- [引擎架構文件的入口](docs/architecture/README.md)：Design Invariants、層與依賴、命名、現況
- [儲存庫結構與建置](docs/architecture.md)（英文）
- [各 Module 的契約](docs/architecture/target/v2/README.md)
- [錯誤處理的契約（Result／Error／Assert）](docs/architecture/error-handling.md)
- [跨部件規則登記](docs/cross-component-rules.md)
- [工具的登記與選擇](docs/tool_projects.md)
- [發佈流程](docs/releasing.zh-Hant.md)

現在啟用的遊戲是 2D 解謎 `object_connect` 與網路對戰 `object_fps_pvp`。兩者是獨立的專案，刪掉任何一個，引擎與其他產品仍然成立。
