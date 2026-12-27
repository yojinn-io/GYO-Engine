<!-- batch: v8-arch-gyo2-sdl-log -->
# 宣告：SDL 的訊息進 Engine 的日誌（`v8-arch-gyo2-sdl-log`）

2026-12-25，任務卡，作者 Opus 5.6／high。上層：主會話。基底 master `49285792e`。**狀態：已核准動工，Q1 選 A**（使用者 2026-12-25「照建議」，經主會話；問的是「這三份都照建議核准動工嗎？」，這份的內容寫成「動工，重複的警告只寫第 1、10、100… 次」）。沒選的：B 全部照印、C 只印第一次。以下第 1～10 節是核准的內容，狀態以外沒有改。 這一版只讀程式與舊的 CI 紀錄，沒有建置、沒有執行。敵對式檢查已處理（第 10 節）。

種類：**機制**（`plugins/sdl*` 的 adapter）。段位：**上段**（Engine 的 adapter；改變所有帶 SDL 的產品的日誌輸出）。

核心：試玩的人打開「開発者モード」、重現畫面問題、把日誌檔傳回來，檔案裡要有 SDL 與 GPU 驗證說的話（使用者 2026-12-16 原話「並且記錄完整的日誌」；2026-12-25「三題都照建議」定 Q4-A，先做這張卡）。

證據標記：〔讀〕讀過程式；〔紀錄〕以前留下的輸出；〔推定〕沒有直接確認。SDL 的行號都是 3.4.22（`<任一建置>/_deps/sdl3-src/`）。

## 1. 現況〔讀〕

**SDL 的 log**

- `plugins/` 沒有任何 `SDL_SetLogOutputFunction`，SDL 用自己的預設輸出（`src/SDL_log.c:666`）：Linux 寫標準錯誤；Windows 寫主控台與 `OutputDebugString`（`:727`）；macOS 用 `NSLog`（`:761`）。`Base::Log` 完全看不到。
- 等級的門檻：沒設 `SDL_LOGGING` 時，GPU 等大多數類別只出 ERROR，ASSERT 類別出 WARN 以上（`:397-424`）。所以「沒裝驗證層」（WARN，`gpu/vulkan/SDL_gpu_vulkan.c:12052`、D3D12 的同一句）與驗證的警告都被濾掉。
- SDL 呼叫輸出函式時握著自己的鎖，同一時間只有一條執行緒在裡面（`:642-646`；`SDL_log.h` 對 `SDL_LogOutputFunction` 的說明）。訊息可以從任何執行緒來。

**SDL 的 assertion（設定頁宣告說「日誌沒有那一筆」，原因要更正）**

- 預設的處理器在跳視窗**之前**，先用 SDL 自己的 log 印一次全文（ASSERT 類別、WARN；`src/SDL_assert.c:62-68`、`:175`），之後才看 `SDL_ASSERT`、跳視窗。
- 所以缺的不是 assertion 的接口，只是 SDL 的 log 沒接過來。log 接好，那一筆就會先進日誌，assertion 的處理完全不用碰。

**`Base::Log`**（`engine/core/base/include/engine/base/Log.hpp`）

- 處理器是一個 atomic 的函式指標，契約寫明可以從任何執行緒同時呼叫、不能丟例外（`:42-43`）。預設處理器一次寫一整行。`logging` Module 裝上時也只在短鎖下把行推進佇列（`logging.zh-Hant.md` LG-6）。從 SDL 的執行緒呼叫沒有問題，除了第 3.6 節 (a)。

**CI 的判定**

- `build/ci/windows/d3d12_messages.py` 用 `search` 找 `D3D12 ERROR:`／`D3D12 WARNING: … [類別 等級 #編號]`、`D3D12 Adapter: …`、`Validation layers enabled`，不看行首。前面換成別的前綴不影響。
- 第 5 條比**行數**：`Adapter` 行數不能多於 `Validation layers enabled` 行數。這兩種行如果被「重複就省略」，會把沒開驗證層的 device 藏起來（第 3.4 節）。

**重複有多嚴重**〔紀錄，都是 Windows 的 WARP；在主 checkout 的 `build/evidence/`〕

- 逐行看得到全文的最新一份（`v8-arch-gyo2-depart-shot-flaky/l1-after-fix/…/ci-windows/logs/gpu-tests.xml`，12-16）：一個測試最多 291 行 D3D12 警告、約 70 KB（`sdl_gpu.shadow`），不同的全文只有 2 種（`#820`、`#821`），同一則最多重複 236 次。這一份的產品 device 沒開驗證層。
- 31 個 device 全開驗證層的一份（`v8-arch-gyo2-gpu-validation/l1-3/windows-verdict.txt`，12-16）只有編號與次數：5 個遊戲與範例只有 `#821`，最多 59 次（`object_fps_pvp.main_connect`）。`sdl_gpu.pass3d` 另有 13 種 `LIVE_*`（物件還活著的報告，共 164 行），編號對照 `d3d12sdklayers.h:2494-2610`、`:3213`；收 device 時 SDL 會要一次這份報告（`gpu/d3d12/SDL_gpu_d3d12.c:1725`）。它們的全文沒有留下來，可能每筆都帶不同的物件位址〔推定〕。數量跟著物件數走，不是每幀一次。
- `#821` 是清深度時的警告。上面的 `main_connect` 跑 30 幀（`tests/object_fps_pvp/CMakeLists.txt` 的 `--frames 30`）有 59 次，所以遊戲現在**每幀約 2 筆**。照 60 fps、每行約 240 bytes 算，10 分鐘是約 72000 行、17 MB〔由紀錄推算；進了對戰、有陰影時可能更多〕。

## 2. 別家怎麼做〔讀，`~/Code/GitHome`〕

| 實作 | 怎麼接 | 等級 | 重複或太吵的 |
|---|---|---|---|
| wgpu（`7b99c0f`；Bevy 用它） | 自己登記 Vulkan 的 debug messenger，轉給 Rust 的 `log`（`wgpu-hal/src/vulkan/instance.rs:18`、`:102-125`）；D3D12 攔 `OutputDebugString`（`wgpu-hal/src/auxil/dxgi/exception.rs:36-92`） | 一對一對應；INFO 刻意降成 debug | 照訊息編號整條丟掉。D3D12 的 `#820`、`#821` 就在其中，註解寫「useless spammy warnings」（`exception.rs:80-84`） |
| Bevy（`6a911653f`） | 用 `log`／`tracing` 收 wgpu 的訊息 | 預設只留 wgpu 的 error（`bevy_log/src/lib.rs:278-279`） | 自己的訊息用 `once!` 家族，同一個呼叫點只印一次（`bevy_utils/src/once.rs:28-37`、`bevy_log/src/once.rs`） |
| Godot（`94fc09c`） | Vulkan 的 messenger、D3D12 的 `RegisterMessageCallback`，都轉給引擎的 `WARN_PRINT`／`ERR_PRINT`（`drivers/vulkan/rendering_context_driver_vulkan.cpp:557`、`:657-660`；`drivers/d3d12/rendering_device_driver_d3d12.cpp:480-535`、`:6291`） | 一對一對應 | 照文字丟掉幾種已知的誤報（`rendering_context_driver_vulkan.cpp:558-583`），沒有次數限制 |

取用的：訊息轉給引擎唯一的日誌入口、等級一對一（三家都這樣）；「同一件事不重複印」（Bevy 的 `once!`）。
不照的：照編號丟掉。`#821` 是 CI 確認「驗證層有在動」的對照，丟掉就判不了；brief 也要求第一次出現的不能吞。

## 3. 設計

### 3.1 形狀

```
SDL 任何執行緒
 └─ SDL_log（SDL 自己的等級門檻、自己的鎖）
     └─ gyo_sdl_log 的回呼（adapter，唯一碰 SDL 的地方）
         ├─ 換成我們的詞：等級、category
         ├─ Warning 以上：RepeatedMessages 決定這次印不印
         └─ Base::Log ─→ 產品裝的處理器（日誌檔、主控台），沒裝就是標準錯誤
```

新增一個小函式庫 `gyo_sdl_log`，放在 `plugins/sdl/`：

- `include/plugins/sdl/Log.hpp`：一個函式 `void ForwardSDLLog() noexcept`，不含 SDL 的型別。
- `src/RepeatedMessages.hpp`：重複的判斷，純 C++，不含 SDL。
- `src/adapters/sdl/Log.cpp`：回呼與 `SDL_SetLogOutputFunction`。

三個 adapter（`WindowBackend::Create`、`AudioDevice::Open`、`GPUDevice::Create`）在自己第一次呼叫 SDL 之前各呼叫一次 `ForwardSDLLog()`。誰先都一樣，重複呼叫沒有作用。

為什麼另開一個函式庫：SDL-1 規定 `GYO::SDL` 本身不連 SDL（`SDLLinkCheck.cmake` 的 `library` 檢查），而三個 Plugin 要共用同一份回呼。`gyo_sdl_log` 在 `plugins/sdl` 底下、PRIVATE 連 SDL，`SDL3/` 只在 `src/adapters/sdl/`，不改 SDL-1 的任何一條；測試用的 `gyo_sdl_unattended_assertions` 已經是同樣的形狀。三個 Plugin 以 PRIVATE 連它。

沒選的做法：
- 只裝在 `sdl_window`：只帶 `sdl_audio` 的產品沒有，音訊先開時也漏掉前面的訊息。
- 三個 adapter 各寫一份回呼：同一件事三份，重複的計數也會分開。

### 3.2 只換掉 SDL 的預設輸出

`ForwardSDLLog()` 先看目前的輸出函式；是 SDL 的預設（`SDL_GetDefaultLogOutputFunction`）才換。已經有人裝了自己的，就不動。

不還原：回呼沒有綁任何物件的壽命，`Base::Log` 在整個行程都能呼叫。計數表也刻意不解構，行程結束途中來的訊息仍然安全。

### 3.3 等級與 category

| SDL 的等級 | `LogLevel` |
|---|---|
| TRACE、VERBOSE、DEBUG | Debug |
| INFO | Info |
| WARN | Warning |
| ERROR、CRITICAL | Error |
| ASSERT 類別的任何等級 | **Error**（SDL 用 WARN 印，但那是程式的錯誤） |

category 是 `sdl.` 加 SDL 的類別名：`sdl.app`、`sdl.error`、`sdl.assert`、`sdl.system`、`sdl.audio`、`sdl.video`、`sdl.render`、`sdl.input`、`sdl.test`、`sdl.gpu`；其他的是 `sdl`。產品可以用前綴 `sdl.` 或 `sdl.gpu` 篩選（LG-7）。

內文照 SDL 給的，一個字不改；只去掉頭尾的換行（assertion 的全文前後各有兩個空行，不去掉的話標頭和內文會分在不同行）。

### 3.4 重複的訊息（要使用者選，Q1；以下是建議的 A）

- 只管 **Warning 以上**、ASSERT 以外。Info 每一筆都印：它們只在建 device 時出現，而且 CI 判定第 5 條靠它們的行數。assertion 每一筆都印：全文帶「第幾次」，本來就都不同。
- 「同一則」＝類別、等級、全文都相同。同一則的第 1、10、100、1000… 次才印。第 1 次一字不改；之後的在行尾加 ` (logged 10 times so far)`。第 1 節的 72000 行（同一則）會變成 5 行，看得到數量級。
- 計數表最多 1024 種。滿了就清空重來：記憶體有上限，代價是清空後同一則會再從第 1 次印起。寧可多印，不吞第一次。
- 記憶體不足時照原文印，不計數。
- 限界一：最後的確切次數不會寫出來，只知道「至少 N 次」。
- 限界二：**兩種訊息擋不住**，會每筆都印，最後由日誌檔的大小上限擋（設定頁卡）：
  - 全文每次都不同的（例如帶物件位址）。要擋就得把不同的文字當成同一則，會吞掉某個物件第一次出現的訊息，所以不做。看得到的紀錄裡，每幀重複的都是同一則全文；可能每筆不同的 `LIVE_*` 只在收 device 時出現。
  - 設了 `SDL_ASSERT=ignore` 時每幀都失敗的 assertion。沒設的話每一筆都要人按視窗，多不起來。

### 3.5 要求了 GPU 驗證，就讓 GPU 的警告與 info 出來

`GPUDevice::Create` 的 `validation` 是 true 時，在 `SDL_CreateGPUDevice` 之前，把 GPU 類別的門檻放寬到 INFO。

- 只放寬、不收緊：已經是 INFO 或更寬（例：`SDL_LOGGING=gpu=debug`）就不動。
- `false` 時完全不碰，維持現狀。選項與 `GYO_GPU_VALIDATION` 都先由既有的 `ValidationWith` 變成這個 bool，不另外讀。
- 門檻是行程全域的，放寬後不還原：同一個行程之後再建不要求驗證的 device，它的 info 也會印。產品只建一個 device，不受影響。
- `SDL_LOGGING=gpu=quiet` 又要求驗證時，會被放寬。兩者矛盾，取「要求驗證就看得到」。

開了之後，日誌會有這幾種，分得出驗證有沒有生效：`Validation layers enabled…`、`Validation layers not found…`、D3D12 另有 `partially enabled…`。

### 3.6 執行緒與壽命

- (a) **日誌要活得比 SDL 久**：`logging` 卸下時，不能還有別的執行緒在寫（LG-8）。接上之後，SDL 的執行緒（音訊、D3D12 的回呼）也是「別的執行緒」。`Logger.hpp` 本來就要求最後一個 Product 結束後才卸下，那時三個 adapter 都已經收掉 device、關掉子系統。照契約做就沒事；這一點寫進 `sdl.zh-Hant.md`，也轉告設定頁卡。
- (b) **處理器裡不能呼叫 SDL**：SDL 握著自己的鎖呼叫我們；處理器若再觸發 SDL 的 log 會遞迴。Engine 內建的輸出端都不碰 SDL。寫進 `Log.hpp` 的註解。
- (c) 計數表不另外上鎖：SDL 保證同一時間只有一條執行緒在輸出函式裡（`SDL_log.h:473-475`、`SDL_log.c:642-646`），表只在那裡面用。理由寫進程式的註解。

### 3.7 SDL 的 assertion

不裝 assertion 的處理器，跳視窗、`SDL_ASSERT`、結束的行為一行都不改。3.1 接好之後，全文在跳視窗之前就以 `sdl.assert`／Error 進日誌。

限界：檔案輸出端是另一條執行緒在寫。跳出視窗等人按的時候早就寫完；但設了 `SDL_ASSERT=abort`，或 D3D12 在最嚴重的一級直接中斷時（`gpu/d3d12/SDL_gpu_d3d12.c:8845-8848`），行程可能比寫檔早結束，那一筆**不保證**在檔案裡（標準錯誤那邊是同步寫的，會有）。要保證就得在 `Base::Log` 加「寫完才回來」的介面，不在這張卡做。

### 3.8 Vulkan 與 Metal 的驗證層：進不了，寫明限制

以下適用任何平台上用 Vulkan 的時候：Linux 都是；Windows 在 D3D12 起不來、或設了 `SDL_GPU_DRIVER=vulkan` 時也是。

- SDL 只打開 `VK_LAYER_KHRONOS_validation`（`gpu/vulkan/SDL_gpu_vulkan.c:11944`、`:12047-12056`），整個 `src/gpu` 沒有登記 `VkDebugUtilsMessenger` 或 debug report 的回呼〔讀〕。驗證層的訊息由它自己輸出，預設是標準輸出〔推定，驗證層的原始碼不在本機〕，**不經過 SDL，所以進不了日誌檔**。
- 進得了的：「驗證層有沒有裝」那一句、SDL 自己的 Vulkan 錯誤、SDL 前端的檢查（assertion）。
- 要接的話得自己登記 messenger，但 SDL 不給 `VkInstance`（`SDL_gpu.h` 沒有這個 property），要補丁 SDL 或繞過它。不在這張卡做；真的要查 Linux 的驗證訊息時，從終端機開遊戲就看得到。
- macOS 的 Metal API 驗證也不經 SDL 的 log，而且產品上本來就開不起來（`sdl.zh-Hant.md`〈驗證層〉的 macOS 限制）。SDL 自己的前端檢查照樣進得了日誌。

## 4. 公開介面與看得到的變化

- **C++ 的公開介面**：Engine 的 Module 沒有變。`SDLGPUOptions`、`SDLGPUStatus` 沒有新欄位。多一個 `plugins/sdl/Log.hpp` 的 `ForwardSDLLog()`，只給 `sdl*` 的 adapter 用，產品不用呼叫。
- **所有帶 `sdl*` 的產品與工具**：
  - SDL 的訊息從 `ERROR: 內文` 變成 `[sdl.gpu] error: 內文`，走 `Base::Log`。沒裝處理器時仍在標準錯誤，只印一次。
  - Windows 的偵錯器輸出視窗（`OutputDebugString`）不再有 SDL 的訊息。D3D12 驗證層自己寫到偵錯器的不受影響，`scripts/sdl_gpu_d3d12_capture.py` 讀的是那一份。
  - macOS 不再經 `NSLog`，所以系統的「主控台」App 看不到，終端機看得到。
- category 的名字 `sdl.*` 從此是產品篩選日誌時會寫的名字，改名要當成改介面。

要不要開 GPU 驗證仍由產品選。轉送本身沒有開關：等於把 SDL 接到和 Engine 其他訊息同一個入口，不想看的用 category 篩掉。

## 5. 範圍

做：第 3 節；`sdl.zh-Hant.md` 的 SDL 全域狀態與「驗證層」兩段、`範囲の限界`；`plugins/sdl/CMakeLists.txt` 的說明。

不做：
- 設定頁、日誌檔、檔案大小上限（設定頁卡）。
- `build/ci/`、`.github/`、`tests/common/ci/`：不改，所以這個 PR 不是規則類。`l1.yml` 的 `SDL_LOGGING: gpu=info` 留著，直接呼叫 SDL 建 device 的測試還靠它。
- Vulkan 驗證層的訊息（3.8）、寫檔的保證（3.7）。
- `render_f1_d3d12_check.py`、`sdl_gpu_d3d12_capture.py` 檔頭「SDL 不轉送」的舊說明（以前的紀錄用腳本，和行為無關）。

〈後續小事〉：用 `SDL_LOG`、`SDL 的 log`、`GPU` 搜過，沒有等這張卡的列。

## 6. 判定

新的測試（`cpu` 除非另寫；放在 `plugins/sdl/tests/`、`plugins/sdl_gpu/tests/`）：

| 編號 | 測什麼 |
|---|---|
| J1 | 每個 SDL 等級、每個類別各送一筆：`Base::Log` 收到的等級、category、內文和 3.3 的表相同，每筆恰好一次；頭尾換行去掉、中間的留著 |
| J2 | 已經有人裝了自己的輸出函式時，`ForwardSDLLog()` 不換掉它；連呼叫兩次仍只印一次 |
| J3 | 同一則警告送 1000 次，收到 4 行（第 1、10、100、1000 次），第 1 行和原文逐字相同；兩則交錯各算各的；Info 送 20 次收到 20 行；超過 1024 種之後，沒見過的仍然印；同樣的文字換了等級或類別，算新的一則 |
| J4 | 兩條執行緒經 SDL 各送 500 次同一則：合計仍是 4 行（固定我們依賴的「SDL 會排隊」） |
| J5 | SDL 預設的 assertion 處理器加 `SDL_ASSERT=ignore`：`Base::Log` 先收到一筆 `sdl.assert`／Error，帶條件式的文字；程式照 SDL 的回答繼續，處理器仍是原本那一個。測試執行檔在 main 之前都裝了「一失敗就中止」的處理器（`UnattendedAssertions.cpp`），所以這一案先還原成 SDL 的預設、設好 hint 再觸發，自己一個 CTest 行程，不會跳視窗 |
| J6 | 三個 adapter 各一個 CTest 行程，行程裡只開那一個：window、audio 用 dummy 驅動；gpu 用 `Create(nullptr, …)`，label `gpu`。開了之後 SDL 的 log 進得了 `Base::Log`。同一個行程先開別的 adapter 會遮住漏裝，所以要分開 |
| J7（`gpu`） | `Create(…, true)` 之後收得到 `sdl.gpu` 的 Info（device 或驗證層那一句）；另一個行程 `Create(…, false)` 不改門檻；再一個行程先把門檻設成 DEBUG，`Create(…, true)` 之後仍是 DEBUG |
| J8 | **CI 的判定照舊有效**：一個小程式經 SDL 的 log 送出 D3D12 格式的訊息（含重複 100 次的 `#821`），輸出包成 JUnit，交給真的 `d3d12_messages.py`：乾淨的 PASS；多一則 `D3D12 ERROR` 就 FAIL；`Adapter` 12 行、`Validation layers enabled` 11 行就 FAIL |

J8 不改 `tests/common/ci/test_d3d12_messages.py`，它現有的案例是 SDL 原本的格式，也要繼續通過（直接呼叫 SDL 的測試還會印那種）。

**L1 的證據**：Windows 的 WARP 步驟 `verdict: PASS`；`#821` 看得到；開著驗證層的 device 數等於全部的 device 數；行首是 `[sdl.gpu]`。Linux 的 gpu 步驟沒設 `SDL_LOGGING`，J7 在那裡才驗得到「要求驗證就放寬」。

**改判定的檢證**：沒有既有的判定被改。有一處實際效果變了：`gpu-messages.log` 的「WARNING by id」次數會變少（重複的省略了）。它只是印出來看，不參與通過與否；通過與否要的是「`#821` 至少一次」與「ERROR 0 行」，第一次出現的一定會印，所以兩者不受影響（J8 固定）。

**實機**：不需要。真實 GPU 的訊息種類由設定頁第 3 個 PR 合併前的 Windows 場次一起看到。

## 7. 突變

登記在 `docs/architecture/target/v2/scripts/sdl_mutations.json`，都帶 `guards`：

| id | 改壞什麼 | 誰抓 |
|---|---|---|
| `sdll-not-installed-gpu`、`-window`、`-audio` | 某個 adapter 不呼叫 `ForwardSDLLog()` | J6（`-gpu` 要在有 GPU 測試的平台跑） |
| `sdll-replaces-custom` | 不看現在是誰就換掉輸出函式 | J2 |
| `sdll-warn-as-info` | WARN 對成 Info | J1 |
| `sdll-assert-level` | ASSERT 類別照原等級 | J1、J5 |
| `sdll-first-swallowed` | 第 1 次不印 | J3 |
| `sdll-every-repeat` | 每次都印 | J3 |
| `sdll-info-counted` | Info 也省略重複 | J3、J8 |
| `sdll-full-table-swallows` | 表滿了就不印新的 | J3 |
| `sdll-validation-not-shown` | 要求驗證時不放寬門檻 | J7（Linux） |
| `sdll-validation-tightens` | 無條件設成 INFO，把 DEBUG 收緊 | J7 |
| `sdll-same-text-other-level` | 比對只看全文 | J3 |
| `sdll-always-shown` | 沒要求也放寬 | J7 |

## 8. 估計、停止條件、分工

- 估計約 350 行：實作約 130、測試約 200、規格文件與 CMake 約 20（不含這份宣告與突變清單）。比 brief 的 200～300 多，差在 J8 與分開的測試行程。一個 PR。
- **停止條件**，碰到任何一條就停下回報：
  1. 實作加測試超過 500 行。
  2. 要改 SDL-1、`Base::Log` 的契約、`logging` 的 Design Invariants，或 `build/ci/`、`.github/`、`tests/common/ci/`。
  3. L1 的 D3D12 判定變成 FAIL，而原因不是這張卡的程式寫錯。
  4. 要裝 assertion 的處理器才過得了 J5（表示第 1 節的更正是錯的）。
  5. 既有的測試因為 SDL 的訊息換了格式而失敗，而且要放寬它才會過。
- 時間盒：不適用（實作）。
- 分工（模型／檔位）：實作 Opus 5.6／high；設計審查 Opus／high；純淨 Code Review 用 Opus／high，不用 Fable，因為這是小的 adapter，不是機構級的機制；突變的分類由實作者做。
- 規則對照：AGENTS §1.4（SDL 只在 adapter）、§1.1 與 §1.10（要不要驗證由產品選）、SDL-1、SDL-2、LG-7、LG-8。

## 9. 要使用者決定的題

**Q1　同一則 SDL 警告一直重複時，日誌怎麼寫**

(a) 時間點：這張 Engine 小卡動工前。它做完，設定頁的第 3 個 PR（開發者模式寫日誌檔）才能開始。
(b) 現在：SDL 的警告根本進不了日誌。接上之後，GPU 驗證對同一個小問題每一幀都會說（現在的遊戲每幀約 2 次）。
(c) 為什麼要決定：什麼都不做，10 分鐘就多約 72000 行、17 MB（CI 上遊戲跑 30 幀有 59 則同樣的警告，照 60 fps 推算），要找的那一則會被淹沒，試玩的人也難傳檔。省略的話，檔案裡就不是每一次都有。這會影響所有用 SDL 的遊戲與工具，不只開發者模式。
(d) 選項：
- **A**：同一則只在第 1、10、100、1000… 次印，行尾寫目前的次數。72000 行變 5 行。代價：看不到確切的總次數，也看不到中間每一次的時刻；內容每次都不同的訊息（例如帶物件位址）省略不了，仍靠檔案大小上限擋（看得到的紀錄裡沒有每幀這樣的）。
- **B**：全部照印，靠設定頁卡做的檔案大小上限擋。最完整。代價：檔案很快到上限，最早的（往往最有用的）或之後的訊息會被擠掉；主控台也一直捲。
- **C**：同一則只印第 1 次。最短。代價：分不出「發生過一次」和「每幀都在發生」，而這正是查畫面問題時要知道的。

(e) 建議 A：第一次一定在、內文一字不改，又看得出是偶發還是每幀都有。
(f) 細節在第 3.4 節，數字的來源在第 1 節〈重複有多嚴重〉。

## 10. 敵對式檢查（2026-12-25，Opus／high，對象 `63ebd6ce7`）

blocker 0、should 4、minor 4，全部接受。

| # | 發現 | 處置 |
|---|---|---|
| 1 should | 「重複有多嚴重」引用過時的紀錄，漏了 `LIVE_*` | 第 1 節改用 12-16 的兩份紀錄，數字重量過 |
| 2 should | 內容每次不同的訊息、`SDL_ASSERT=ignore` 沒有上限，Q1 沒說 | 不加機制（會吞第一次）；第 3.4 節寫明限界與理由，加進 Q1-A 的代價 |
| 3 should | J6 在同一個行程會互相遮住漏裝 | 改成三個行程 |
| 4 should | 「只放寬、不收緊」沒有判定 | J7 加一案，加突變 `sdll-validation-tightens` |
| 5 minor | 計數表的 mutex 多餘 | 拿掉，靠 SDL 的保證 |
| 6 minor | 比對只看全文，換等級會被吞 | 比對加上類別與等級，加突變 |
| 7 minor | Vulkan 的限制不只 Linux，Metal 沒提 | 第 3.8 節改寫 |
| 8 minor | J5 會被測試共用的處理器中止 | 寫明還原成預設、獨立行程 |
