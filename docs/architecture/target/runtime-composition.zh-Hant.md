# Runtime 的組合

> Status: target, not implemented

更新：2026-11-13。Owner：架構（架構師會話）。規格來源：`docs/architecture/plans/kernel/spec.zh-Hant.md` §H（多 World 與 schedule 的組合）、§0 用語。
本文件只寫**使用者已裁決**的部分；規格中仍標「待使用者」的條目不在這裡。

## 1. 名詞（spec §0）

- **Runtime**＝一個 World、它的 Registry、它的 schedule 集合，加每個 schedule 的 Executor 策略與執行緒綁定。型別名 `App`（`GYO::Kernel::App`；kernel HANDOFF `v8-arch-kernel-app-name`）。
- **Host**＝建立一或多個 Runtime、擁有執行緒、時鐘、外部服務與交換點的那一層：**提供 runner 的 plugin**（行程入口、pump、交換點、多時鐘協調）加產品的 `main`（plugin 清單加 Run）；framework 已退役（§4）。
- 一個 World 一條擁有執行緒；兩個時鐘在不同執行緒就是兩個 World，經 Host 的交換點交換（spec H-2）。

## 2. Client：Frame World 與 Render World 分開（使用者 2026-11-11 決定，spec K.3 第 6 項）

- Client 有三個 Runtime：`ClientSim`（World S，FixedUpdate，runner＝`gyo-client-sim`）、`ClientFrame`（World F，FrameUpdate，runner＝Main）、`ClientRender`（World R，`Extract` → `RenderSubmit`，與 F 同在主執行緒）。
- **Render World 自己的 Registry**（各自凍結；render plugin 只登記到渲染 Registry，主 Registry 不因渲染而變 fingerprint）。
- **渲染只經 Extract 以 const 方式讀來源 World，無反饋**：extract System 的參數 `Extract<Read<T>>`／`ExtractRes<R>` 只讀來源；`Extract<Write<…>>` 不存在（編譯期擋下）；來源 World 在 extract 期間任何經 World API 的寫入都由存取驗證（可關）記為違規、以 Err 回傳（2026-11-12 改寫，原文「debug 下…斷言」）；渲染 Runtime 不得以任何參數寫回來源，含 boundary Resource；來源 Registry 必須先凍結（spec H-6、J-43；DI-KS 13）。
- 代價：多一個 World 與每幀一次 extract。使用者的理由：合起來看著簡單，代價很高——合併後「渲染不改模擬」只能靠 RenderSubmit 唯讀的存取宣告守，而宣告的真實性在 C++ 攔不到（LIM-3）；分開則由機制守。
- 交換點：意圖 F → S、呈現 S → F 經 Host 擁有的 Mailbox，只在 schedule 之間存取；Link 經 Host 與網路執行緒在 S 的 schedule 前後交換。
  - 〔2026-11-22 加註，`v8-arch-gyo2-exchange`〕這一句出自規格 H.4.2，不是使用者 11-11 另外定的（K.3 第 6 項是「模擬與渲染的 World 分開、只經 Extract」）；Host 已由用詞表 v3 換成「組裝」與「runner」。畫面與模擬之間的資料用套用點還是交換函式，PvP 移植時定（[交換點的宣告](v2/exchange-declaration.zh-Hant.md)第 18 節、[O-12](v2/orchestration.zh-Hant.md#o-12)）。

## 3. Match：Join／Leave 在 tick 內（使用者 2026-11-11 決定，spec K.3 第 10 項）

- Match 的 FixedUpdate：`Ingress`（zone=B，Z3）的 `StageMembershipRequests` 把 Link 收到的加入／離開請求寫進 `MembershipRequests`（以請求序號為鍵、帶 ingestedAt），`StageInputs` 把 ack、動作、輸入、到達時刻寫進 `InputRing[tick]`，**不生成、不刪除實體**；`Simulate`（zone=C）的 `ApplyMembership` 依游標讀 `MembershipRequests`（spec H.2b 第 4 點），以 `SpawnWithId<Bundle<…>>`（id 由 Gateway 配，E-2）生成、以 `Despawn` 刪除（它是 (c)，Z5 允許）。
- 不為 Host 開 Z2／Z5 的例外：Host 在 World Ready 時只寫 boundary 與 external Resource，不直接生成或刪除帶 (c) 欄的實體。
- 後果記為限制 LIM-5（`limits.zh-Hant.md`）：加入與離開晚最多一個 tick；golden 可能差一 tick、要重設基準；產品線在遷移批確認。entity-model §5.2「Join／Leave 在 Tick 外」改寫，排進改造的第一個文件批。

## 3a. Loading schedule：世界內容的載入階段（使用者 2026-11-11 決定，spec H.2b）

> 〔2026-12-23 加註〕**已被取代**（`v8-arch-gyo2-world-gen`，使用者 2026-11-22 核准）：有沒有 Loading 階段由作者決定，不是 Engine 的機制（`v8-arch-gyo2-build-world-phase-is-mechanism`）。現行的契約是編排層的 [O-14](v2/orchestration.zh-Hant.md)（`WorldGeneration`、`Hold()`）；資產的載入與可見看 [asset](v2/asset.zh-Hant.md)。Player 與 Peer 分開不在取代的範圍；現行是 [net](v2/net.zh-Hant.md) 的 `Peer` 實體與產品自己的 Player。以下保留作紀錄。

- Startup 只放 Runtime 建構時就確定、不依內容的東西；**世界內容全部經 `Loading` schedule 進來**，初始成員不走 Startup。
- Loading 的 stage 固定序：**Ingress** → **資產** → 地圖 → 場景 → 可互動物件 → 敵人 → 玩家；可分批（Loading 可跑多次，每次一批，由 Host 迴圈驅動）。Ingress 是 Z3 的 ingress stage，Loading 掛兩個 (b) System（`StageMembershipRequests`、`StageAssets`；第三個 `StageInputs` 只在 FixedUpdate），各消費自己那份 external 收件 Resource（`LinkMembershipInbound`、`AssetInbox`），寫進 role=Input 的 (c) 暫存（`MembershipRequests`、`AssetStaging`，都以請求序號為鍵）；`資產` stage 的 `ApplyStagedAssets`（(c)，`AssetCursor` 唯一寫者）依序號的連續前綴套用進 `Assets<T>`，之後各 stage 的 (c) System 從 `Assets<T>` 建內容，每個 stage 等前一個 stage 的完成旗標 `LoadingStageDone<Stage>`（每 stage 一個 Resource，唯一寫者是該 stage 的 `Finish<Stage>` System；`資產` 的完成條件＝`AssetCursor` 到 `AssetRequestList` 長度；spec H.2b 第 3 點）（assets §1；spec H.2b、N-2／N-8 修訂）。資產載入本身是 IO 服務，只到 `AssetInbox` 為止。
- 玩家在「玩家」stage 由 `ApplyMembership` 以 `SpawnWithId` 生成，與中途加入是同一個 System；Z2 無例外。
- 對局時鐘在 Loading 宣告 ready 後才開始：FixedUpdate 的 domain tick 計數在 ready 時為 0、第一個模擬 tick 是 1（spec H.2b 第 5 點）；Loading 的計數不是遊戲 tick。ready 是 (c) 的判定（`Finish<玩家>` 在所有 stage 旗標齊時寫 `LoadingState = Ready`），Host 在交換點讀它。Client 的 `ClientSim` 也有 Loading schedule：請求清單來自 Match 的 manifest、序號同源，成員與 `tick[Fixed]` 在 Client 自己 ready 且收到 Match 的 ready 後經第一個權威快照的 `Restore` 進來，之後才跑 FixedUpdate（spec H.2b 第 8 點、H.4.2）。Client 收到 Match 的 ready（wire 事件；pv10-requirements）前停在 loading 狀態。
- 決定性：載入的內容身分是 (c)，載入順序是 Plan 的函數，ready 時兩端 (c) 狀態可比對。
- Feature：loading 頁面與分批載入。使用者理由：現在物件少就算 Startup，將來東西多就撐不住，先把契約訂好。
- **Peer 與 Player 分開**：Player 實體（玩家段 id；Body／Life／InputCursor／Connection 診斷）；Peer 實體（每收件者的 Ledger、Visibility）獨立，為觀戰者等留位置；Link 是 external Resource 不是實體（networking §3b）。

## 3b. Editor：文件 World 加渲染 World，資料只往前流（使用者 2026-11-11 決定，audit §3.2）

- Editor 的組合與 Client **同形**：文件 World（兼 Frame）加渲染 World，Extract 單向、唯讀。
- 文件 World 產出場景（幾何、相機）與 **UI 繪製資料**（ImGui draw list，CPU 端頂點與指令，(b) 資料）；兩者經 Extract 進渲染 World。合成在渲染 World：先畫場景到 render target，再畫 UI draw list；預覽視窗是 draw list 裡引用該 render target 的貼圖 id，由渲染 World 解析。**沒有影像回到文件 World；H-6 原樣、不開例外、沒有晚一幀。**
- 選取與編輯用 CPU 射線打文件 World 的幾何，不依賴影像。
- **預覽的每一幀各自成立**（`v8-arch-a6-revision`；取代 legacy `docs/framework/preview.md` Design Invariant 4 的寫法，`v8-arch-legacy-impact-dispositions` 衝突 2）：每一幀的 render target 在渲染 World 合成，UI draw list 以貼圖 id 引用它；一幀的預覽內容只取決於那一幀 Extract 進來的資料。沒有讀回影像（readback）、沒有把影像上傳回視窗 renderer 的步驟、不沿用上一幀的影像。preview.md 的 DI 1～3、5 守的性質（預覽屬於使用它的工具、中性、由 Engine 繪製、建在有 Engine target 的地方）由 offscreen-preview plugin 承接，條文寫在 plugins 層的 owner 文件（`docs/plugins/`，`v8-arch-plugins-foundation` 建）；那些條文裡以 readback 為詞的句子屆時改寫，`PreviewTests` 的 PV2～PV5 與 `pv-*` 突變在 `v8-arch-plugins-editor` 重寫，不搬（其中 PV2、PV5 的讀回判定退役；遷移計畫 §5.2 第 10 列）。
- ImGui 是 plugin，拆兩半：輸入與 widget 邏輯是文件 World 的 System；draw list 的 GPU 繪製是渲染 World 的 System。今天 `OffscreenPreview` 的 readback 與 `ImGuiShell` 的「一個函式從 NewFrame 到 Present」消失。參考：Bevy 的 bevy_egui。
- 使用者原則：不要用舊思路處理新架構——「readback 放哪」三個選項（晚一幀、H-6 例外、文件與渲染合一）全部不採。

## 4. framework 退役；組合與第三方對接由 plugins 層承擔（使用者 2026-11-11 決定，audit §3.1）

- **三層改為**：Engine（Kernel＋能力）／**plugins**（`plugins/`：組合與第三方對接，每個 plugin 可選可刪）／產品與工具（plugin 清單＋Run）。層與目錄叫 plugins，單個才叫 plugin（使用者 2026-11-11）。framework 是舊架構的產物，其兩個核心職責（組合 Engine 能力、對接第三方）在 plugin 機制下都由 plugin 承擔，概念淘汰（第三方對接：Engine 的能力用到外部組件時，它的 adapter 在 Engine 裡，見下方「能力放哪與怎麼碰外部組件是兩件事」）；`docs/framework/` 的 Design Invariants 整節廢止（第一個文件批）。
- **一個東西屬於哪一層，先看它的名字指的是誰的概念**：名字是概念的 tag，Engine 的名字只指 Engine 的概念——條文在 [rebuild-naming](v2/rebuild-naming.zh-Hant.md) 的 N5、N6（原文在冷庫 `docs/architecture/target/naming.zh-Hant.md` Design Invariant 4），分層的判斷引用那一條，不在這裡另寫一份。
- **runner plugin**：Editor host 的骨架（行程入口、pump、交換點）是一個在 finish 安裝 runner 的 plugin（照 Bevy `WinitPlugin::set_runner`）；一個 Runtime 只能有一個 runner（spec R-E6）；沒有 plugin 安裝時由 Host 程式自己跑。
- **標準 Editor stage 序**＝plugin 群在 build 插入 stage（spec C.2 第 2 點）；ImGui、SDL 的相容在各自的 plugin 內實現（ImGui 官方的 SDL 後端放在 `sdl` plugin 內，見下方「SDL 家族」），全域 context 明列例外。
- **`plugins/` 是新的 top-level**（舊 AGENTS §10 Delta，已同意）：每個 plugin 一個 target（`sdl` plugin 內含多個後端 target，見下方「SDL 家族」）、自己的依賴正向清單；Engine 永不 include 它。
- **plugin 的選擇是資料，不是程式**（使用者 2026-11-12 決定，`v8-arch-plugin-selection-data`；取代上一版「產品與工具只在 main 列它」）：產品與工具在 `project.json` 加 `plugins` 欄列要用的 plugin（使用者 2026-11-13 決定：今天的 components 與 plugins 併成同一個選擇欄，見下方「同一個選擇欄」；`v8-arch-external-components-as-adapters` 細節 (a)）；共通 CMake 讀它連結對應的 plugin target，並**由建置產生登記的編譯單元**（與今天 `components` → `GyoComponents.cmake` 同一條路）；`main` 保持薄，只呼叫 runner plugin 或 Host 自跑。同一事實只在 `project.json` 一處（舊 AGENTS §9）；加一個產品仍是「內容＋登記資料」就完結（舊 §7、§12 Add／Clone）。代價：plugin 的初始化順序由資料或 plugin 自己宣告的依賴決定，不靠 main 的呼叫順序；缺 plugin 或依賴衝突是 Contract 的明確錯誤（§9）。System 本身的登記仍是程式（plugin 的 build 函式向 Registry 登記），不從資料讀。
- **plugins 受 OS 邊界守衛掃描**（`v8-arch-a6-revision`；`v8-arch-guards-inventory-dispositions` Q1）：`plugins/` 與 `engine/` 一樣在 OS 邊界守衛的掃描根之內——plugin 不直接含 OS 標頭、不直接呼叫 OS API，要 OS 能力就經 `engine/core/os`。plugin 對它所包的第三方（SDL、ImGui）是第三方邊界，不是 OS 邊界：原則 (3) 是對 Engine 說的——adapter plugin 可以對依賴它的產品與 plugin 露出它所包的第三方型別；adapter 實作 Engine 定的介面的那部分只用 Engine 的詞；Engine 的標頭不露第三方型別（使用者 2026-11-13，#212 未決 10 (iii)；取代 Q2 的「只有該第三方的 adapter plugin 可以在公開標頭露出它的型別」）。規則寫在那個 plugin 的 owner 文件。守衛掃描根的變更由 `v8-arch-plugins-foundation` 的事前宣告提（DI 守衛的變更，使用者核准）。
- **一個模組留 Engine 還是成為 plugin，照這個先後判**（使用者 2026-11-13 決定，`v8-arch-engine-or-plugin-criteria`）：第一問——沒有這個模組，Engine 是否成立？不成立→一定留 Engine（Kernel、時間、執行緒、OS、錯誤處理、Base 這一類）。第一問的可檢查形式：只用 Engine＋不選任何 plugin 的最小組成，能否 build、跑 Engine 的測試；拿掉它會不會壞。**中性介面算 Engine 的能力**（渲染的中性介面在 Engine、後端在 plugin）。Engine 沒有它也成立時，再看兩條：(a) 有沒有對外的介面——面向 Engine 以外的系統（第三方組件、OS 裝置、網路、外部行程）的介面，Engine 自己定給 plugin 實作或給產品呼叫的中性 C++ 介面不算；(b) 它是固化的基礎（換掉它，上面的底層邏輯全部跟著變），還是會變、會被替換的規則——「會被替換的規則」指**產品會在多個實作之間選的規則**。沒有對外介面、而且是固化的基礎→仍留 Engine；有對外介面，或是會變、會被替換的規則→plugin（第一問的形式、(a)(b) 的讀法：使用者 2026-11-13，`v8-arch-adapter-plugins-review`）。已定：collision、math、model 的取樣規則、audio core、ui（目前；各遷移批確認）、JSON 解析留 Engine；網路（含 `engine/net` 的 GYOP 編解碼）是 plugin，網路 plugin 的 owner 也是 `services/gyo_gateway` 的 owner（同一份 GYOP 的 C++ 與 Go 兩個實作）。
- **外部組件是可升級、可替換的後端，不是選定的基礎**（使用者 2026-11-13 決定，`v8-arch-external-components-as-adapters`；刻意與 Bevy 不同）：三條原則——(1) 外部組件的型別與呼叫只出現在它的 adapter 裡；(2) 一個外部組件只有一個 adapter；(3) adapter 對外的介面由 Engine 定、用 Engine 的詞、不跟外部組件的版本變。判斷用的一句：**升級或換掉一個外部組件，只改對接它的那一塊**。這句只對 Engine 承諾：產品用了 plugin 露出的第三方型別，升級時產品自己負責（`v8-arch-adapter-plugins-review`）。範囲の限界：「升級」靠型別隔離今天就成立；「替換成另一個組件」要到第二個實作出現才算驗證過，在那之前只是預留。
- **能力放哪與怎麼碰外部組件是兩件事**（使用者 2026-11-13，`v8-arch-adapter-plugins-review`；改窄 `v8-arch-external-components-as-adapters` 的「adapter 都是 plugin」）：能力放哪只由上面的判斷順序決定；三條原則在哪一層都適用、不決定歸屬——**Engine 的能力用到外部組件時，它唯一的 adapter 在 Engine 裡**（例：JSON 解析——一個 Engine 的 JSON 模組是唯一連 JSON 函式庫（yyjson）的地方，介面是 GYO 自己的、用 Engine 的詞，數字由 adapter 交出原文、以 fast_float 轉（三平台同一份實作；fast_float 也只在這個 JSON 模組的 adapter 裡）；使用者 2026-11-13）；**歸 plugin 的能力，它的 adapter 在那個 plugin**。
- **產品獨有的能力屬於產品**（同一決定行）：目錄、owner、測試都在產品；包成產品目錄下的 plugin 是產品內部的選擇，觀測到 Pressure 再做。唯一的硬規則：**產品連外部組件時經對接它的 plugin**，沒有就在產品目錄下做。跨語言、跨行程的可替換性由 wire 契約負責（例：Gateway 不需包成 plugin）。
- **plugin 是組成形式，owner 是責任歸屬**（同一決定行）：「Engine 自有 plugin」（Engine 維護、隨 Engine 改版；Engine 模組改為 Engine 自有 plugin、由 App 組裝，另開規劃批）與「`plugins/` 的擴展」（外部維護，例：網路）是兩種 owner；plugin 在 Engine 外面還是裡面，不由「它是 plugin」決定。
- **plugin 分兩類，共用一份層規則**（同一決定行，細節 (c)(d)(e)(f)）：第 1 類＝Engine 必備的後端（沒有它，對應的能力跑不起來：SDL 的視窗、輸入、GPU、音訊輸出等；SDL_image、SDL_ttf、ufbx）；第 2 類＝第三方能力提昇（加上去才多一種能力：ImGui、網路）。兩類共用層規則，第 1 類多一條：**實作 Engine 定的後端介面，不新增能力**（與 `sdl` plugin 內 ImGui 後端 target 的關係見下方「SDL 家族」）；沒選必備的後端在 build 時就發現。目錄不分，類別寫在各 plugin 的登記資料。
- **同一個選擇欄**（同一決定行，細節 (a)(b)）：兩類 plugin 用 `project.json` 的同一個選擇欄（今天的 components 與 plugins 併成一種選擇；欄名與形狀由 `v8-arch-plugins-foundation` 定）。「必備」不另開欄：Engine 的能力宣告「我需要一個後端」；產品用到某能力卻沒選它的後端、或選了兩個，是明確錯誤，在建置的 configure 階段報出是哪個能力缺後端。「必備」相對於產品用到的能力：headless 的 Match 不用視窗與 GPU，就不需要、也不連它們的後端。能力名不進 Kernel（kernel DI-KS 15）。
- **SDL 家族各自一個 plugin**（同一決定行，細節 (e)）：SDL、SDL_image、SDL_ttf 各自一個 plugin；SDL_image 與 SDL_ttf 都宣告依賴 SDL 那個 plugin——plugin 之間的依賴是宣告。SDL 本身是一個 `sdl` plugin、內含多個後端 target（使用者 2026-11-13）；shader 編譯工具與挑 shader 格式的那段在它的 GPU 部分，Engine 留 HLSL 原始碼與 shader ABI（同日）；shader 的編譯步驟留在共通的內容管線，共通管線從已選 plugin 的登記資料找到編譯器（宣告式，不含產品名、不以名字推斷；使用者 2026-11-13）；ImGui 官方的 SDL3 平台與 SDL_GPU 繪製後端放在 `sdl` plugin 內的獨立 target，只有選了 ImGui 的產品連它——整個 repo 的 SDL 呼叫只在 `sdl` plugin（`v8-arch-adapter-plugins-review`）。選了一個 plugin 就帶上它依賴的 plugin（同一決定行）。
- 「兩個以上產品以同一方式組合者先進 framework」→「先成為共用 plugin」。架構師保留：四個工具重複的選擇窗記帳與關窗提示必須真的進共用 plugin，否則是 framework 的老問題換名。
- 組合格式（catalog plan、event sounds）是資料契約，owner 是提供該 plugin 的人；純函式（EventSounds、CatalogPlan、PreviewCamera、UiTextInput、json binding）是函式庫，與層無關。

## Design Invariants

正式：使用者 2026-11-13 核准（kernel HANDOFF `v8-arch-target-di-approved`）。本節的變更是 Architecture Delta（舊 AGENTS §3；現行 AGENTS §2-6：覆蓋使用者的決定前先問），要使用者同意。

條號不變。標「受 kernel DI-KS n 約束」的條，全文只在 kernel 頁的那一條；其餘是本部件特有的條文。

1. **渲染只經 Extract 以 const 方式讀來源 World，無反饋；渲染 World 有自己的 Registry**——受 kernel [DI-KS 13](kernel.zh-Hant.md#di-ks-13) 約束：**全文與守衛見該條，改動前必讀**。
2. **一個 Runtime 只有一個 runner，由 plugin 在 finish 安裝或 Host 自跑**；Engine 不 include 任何 plugin；**產品與工具的 plugin 選擇只寫在 `project.json`（資料），登記由建置產生，`main` 不手寫 plugin 清單**。守衛：spec R-E6；依賴方向掃描（`engine/` 不 include `plugins/`）；守衛掃 `main` 與產品程式不直接引用 plugin 的 build 函式（名稱由 plugins 規劃批定）。
3. 〔2026-12-23 加註：**已被取代**（`v8-arch-gyo2-world-gen`，使用者 2026-11-22 核准），現行條文是編排層的 [O-14](v2/orchestration.zh-Hant.md)；依據見第 3a 節的加註。「Player 與 Peer 是不同實體」不在取代的範圍。原文保留〕**世界內容只經 Loading schedule 進來（且只經它的 Ingress stage 進 (c)）；對局 tick 計數在 ready 時為 0、第一個模擬 tick 是 1，Loading 期間 `tick[Fixed]` 不推進；`tick[Loading]` 是批次計數，(c) System 可讀它（S-4）但等價測試不比它；Player 與 Peer 是不同實體**。守衛：啟動檢查（Startup 的 System 不得寫世界內容欄；Loading 非 Ingress stage 的 System 不得讀 external Resource）；等價測試（分批數不同、資產完成順序打亂：ready 時 (c) 欄與 Resource 逐位元相同，排除 role=Input 的暫存（`AssetStaging`、`MembershipRequests`、`InputRing`，修剪時機隨批數而異）與 `tick[Loading]`；spec J-51）；掃描（Peer 元件不掛在 Player 實體）。
4. **一個 World 一條執行緒**——受 kernel [DI-KS 14](kernel.zh-Hant.md#di-ks-14) 約束：**全文與守衛見該條，改動前必讀**。

### Replacement Criteria

正式：使用者 2026-11-13 核准（kernel HANDOFF `v8-arch-target-di-approved`）。

- LIM-5：Join／Leave 在 tick 內，加入與離開晚最多一 tick；不解除（詳細在 `limits.zh-Hant.md`）。
- 渲染需要寫回模擬 World（例如渲染驅動的 LOD 狀態要進判定）→ 不是放寬 DI 1，而是把那份狀態搬到來源 World 由模擬側的 System 寫，渲染仍只讀。
- **Host 又長回來**——受 kernel [RC 7](kernel.zh-Hant.md#rc-7) 約束，改動前必讀該條。
