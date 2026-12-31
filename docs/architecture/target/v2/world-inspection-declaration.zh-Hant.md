<!-- batch: old-architecture-target-v2 -->
# 事前宣告：維修通道 Module `world_inspection`（`v8-arch-gyo2-maintenance-channel-module`）

更新：2026-12-01（修訂 1；同日動工前核准）。Owner：Kernel 線（GYO2 主會話開出的任務卡）。**狀態：動工前核准（使用者 2026-12-01「#407 核准」，HANDOFF `v8-arch-gyo2-world-inspection-approved`；核准的是修訂 1，head `0c1fd10a`）。Q1～Q6 已定（HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`）；Q5、Q6 的 Kernel 改動在 #402（修訂 4），本批沒有第 0 步。實作要等 #402 合併後 fetch＋merge `gyo2` 再開始（第 10 節）；不 rebase。**

經過：
- 修訂 0（eb35b44d）：照卡片寫，Q1～Q6 列 A／B／C 與推薦。
- **修訂 1（這一份）**：記下使用者的決定（六題照推薦；Q5、Q6 併進 #402）；拿掉第 0 步、估時改成 12.5～19 h；敵對式檢查（Opus／high，脈絡分離）的 blocker 修進來（第 14 節）。

基準：`gyo2` 1895b548。GYO 的檔名與行號照這一版。#402 宣告照 `origin/claude/gyo2-registry-fingerprint` bdd3cb33（修訂 3），#405 研究照 `origin/claude/gyo2-maintenance-channel-research` 583db4ca（修訂 1）。參考實作在 `~/Code/GitHome`：Bevy 6a911653f、flecs 09790b5f7。別家的行號沿用 #405 第 10 節（那一卡的偵察 agent 逐一打開確認，並抽查過）；本卡另外打開確認的，標「本卡確認」。

根據：
- HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`（使用者 2026-12-01）。原話：「我想再一個東西，是我能不能把這個「維修通道」做成module？」；看完 A'／A''／A''' 後：「照建議。」決定 A' 的第 (2) 點：另開一批「維修通道 Module」，先寫宣告；作者選用，只讀 Kernel 的公開讀取面，整理成資料經 Log 等出口送出；UI、報告判讀、hash 計算在 Engine 外，Module 只當通道、不承擔工具的職能。
- 同列「新批宣告要答的」三題：出口只用 Log 還是可遠端查詢；debug build 還是編譯期開關（參照 #403 Q-B3-2）；#402 的測試側指紋要不要改經這個 Module 取資料。
- HANDOFF `v8-arch-gyo2-kernel-relationship-q2`（使用者 2026-11-29）。原話：「我說說我的想法，這個東西是外部測試用的話，保存位置就應該和Engine 機制無關，如果什麼都要往Engine裡面塞，就會誕生一堆奇怪的只。如果是那種注入的測試點，其實加也可以，但是必須寫明，同時用Log帶出來，出口入口都是同樣的路徑，不要額外在Engine上開洞。」
- 批次表 `rebuild-batch-plan.zh-Hant.md:97`（本批）、`:98`（`Plan::declaredEdges` 與 `NonDataflowEdges*` 一起判）。
- #405 `maintenance-channel-research.zh-Hant.md` 第 7、8、8.1、10 節；#402 `registry-fingerprint-declaration.zh-Hant.md` 第 5.4 節（三個讀取的形狀）。
- HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`（使用者 2026-12-01，主會話；回主會話清單第 3 項）。原話：「3、5 照推薦」。決定：本宣告第 12.1 節六題照推薦——Q1 A、Q2 A、Q3 B、Q4 A、Q5 A、Q6 A；Q5、Q6 併進 #402（A' 原只定三個讀取，Q6 多一個經使用者點頭）。不是動工前核准。

使用者的核心（動手前寫一句，每一項都拿來對照）：**Module 只當通道——讀 Kernel 對所有人一樣的公開讀取面、整理成資料、經 Log 送出；不在 Engine 開只給某個讀者的洞，不替外面做判讀、hash 與 UI。**

---

## 0. 結論先講

六題都已定，全照下表的推薦（HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`，原話「3、5 照推薦」）。Q5、Q6 由 #402 做。

| 題 | 已定 | 一句理由 |
|---|---|---|
| Q1 出口 | **A 只用 Log** | 合 11-29 原話「用Log帶出來，出口入口同一路徑」；Logging 的輸出端已經給了檔案（JSON lines）、主控台、記憶體三種去處；行程內的讀者直接讀 `FrozenRegistry`。不碰 net |
| Q2 哪種 build 有 | **A 連不連結就是編譯期的選擇，加執行期選項；不另設 CMake 開關** | 這個 Module 沒有第三方依賴、沒有執行緒；#403 選 CMake 開關的理由（發版會帶三份原生監看與執行緒）在這裡不成立 |
| Q3 #402 的測試側指紋改經 Module 取資料？ | **B 不改，照 #402 直接讀 `FrozenRegistry`** | Kernel 的測試不依賴上層的 Module（使用者 12-01：機制分層，每層只測自己的） |
| Q4 送什麼、什麼格式 | **A 一筆紀錄一件事（平的欄位），名字互相參照，`schema` 帶版本**（欄位名改叫 `contract`，第 5.3 節） | Logging 的紀錄只有平的欄位；不另發明字串編碼，也不讓 Module 依賴 JSON |
| Q5 `Plan::declaredEdges`、`NonDataflowEdges*` | **A 是 Scheduler 的內部加上已退場計畫的量測，從 Kernel 拿掉；併進 #402** | 出處是 master 遷移計畫的 G1 謂詞（gyo2 已刪那份計畫）；R0 帶入清單當時就列「不帶：dataflow 量測欄位」；Bevy 只公開未展開的 `dependency()` |
| Q6（本卡新發現）關係表沒有公開讀取 | **A 補 `FrozenRegistry::Relationships()`；併進 #402** | 和 #402 補的三樣同一型：兩個元件已公開，配對與 `RelationshipKind` 讀不到；Bevy 公開 `ComponentInfo::relationship_accessor()` |

11-29 原則的逐條對照在第 9 節。

## 1. 這一批做什麼（先用遊戲講）

作者在開發版的 Object_FPS_PVP 裡想知道：這個 World 到底登記了哪些元件、哪些 System 掛在哪張 schedule 的哪個 stage、誰排在誰前面、為什麼某個 System 多寫了一個 `RangeAllotter`。今天要知道這些，只能在程式裡自己寫一段讀 `World::Types()` 的程式，印出來。

本批做一個作者自己選用的 Module `world_inspection`：在 World 建好時，把整份登記表（之後每次登記表換版也再送一次）和 World 的幾個計數，一筆一筆寫成 Logging 的紀錄。作者接一個 JSON lines 的檔案輸出端，並讓它收 `world_inspection` 的 Debug（輸出端預設最低是 Info，`Logger.hpp:31`、`:42`，所以要加一條 `world_inspection` 前綴的等級），就得到一份機器讀得懂的登記表；工具（之後的編輯器、比對腳本、測試）讀這份資料，自己做排序、比對、hash、畫圖。Module 不判斷什麼是問題，也不算 hash。

不選用的產品不連結它、不呼叫它，什麼都不多。

## 2. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的判斷 |
|---|---|---|---|
| P1 | Engine 只提供機制；Kernel 的職責是 ECS | AGENTS §1-1、§1-2；kernel 頁 DI-KS 15 | Module 放在 `engine/modules`，Kernel 不多任何職責 |
| P2 | 只給外部測試用的東西不放進 Engine 機制；測試點要寫明、用 Log 帶出、出入口同一路徑，不另開洞 | 使用者 11-29（`-kernel-relationship-q2`） | Q1、Q3；第 9 節 |
| P3 | 維修通道＝作者選用的 Module，只讀公開讀取面，經 Log 等出口送出；UI、判讀、hash 在 Engine 外 | 使用者 12-01（`-maintenance-channel-a-prime`） | 本批的範圍；不列「Kernel 留 hash」「不做 Module」為選項 |
| P4 | Engine 不承擔工具的職能；Tool 與 Game 只用資料形式交接 | AGENTS §1-7；A' 原文「Module 只當通道、不承擔工具職能」 | 不排序、不判讀、不算 hash；紀錄的形式是 Data Contract（第 5.3 節） |
| P5 | Kernel 沒有 log 呼叫 | error-handling DI 2；守衛 K6（`tests/common/kernel/kernel_guard.py:52`、`:118-119`） | 讀了再寫 Log 的是 Kernel 外的 Module |
| P6 | 進日誌的路只有 ①②③④⑥，不新增入口 | logging 頁 LG-1（`logging.zh-Hant.md:34`）、RC-L8（`:85`） | Module 用 ④（`Logging::Write`，World 外的程式）；第 5.2 節 |
| P7 | Kernel 不算 hash；`FrozenRegistry` 補 `Effects()`、`NamedSets()`、`Allotter()`；owner 名單順序不補 | 使用者 12-01（A' 第 (1) 點）；#402 第 5.4 節 | Module 要讀的三樣在 #402 合併後才有；實作排在 #402 之後 |
| P8 | `FrozenRegistry` 唯讀、帶版本；交出的 span 在下一次 `BuildPlans` 成功後作廢 | kernel 頁 DI-KS 25；`Registry.hpp:676-684` | 讀的時機（第 5.4 節） |
| P9 | 不加防誤用的守衛，只守寫明的契約 | AGENTS §3；使用者 11-22（`-design-review-stage`） | 「只讀公開面」由編譯器與設計審查守，不加掃描守衛 |
| P10 | 測試保護機制；機制分 Engine／Module／遊戲層，每層只測自己的 | 使用者 12-01（`v8-arch-gyo2-i1-client-test-gaps`）原話：「但是機制也是要分層級喔，engine的機制還是module的機制，還是遊戲層自己的機制。」 | Q3 |
| P11 | ECS 相關機制以 Bevy 為主參考；偏離要寫衝突點與膠水量 | 使用者 11-23（`-hierarchy-bevy-and-primary-reference`）；批次表〈每批的設計審查〉第 5 項 | 第 4 節 |

前提「Engine 要解決，還是作者能處理」：作者今天就能自己寫（讀的全是公開面）。A' 選了由 Engine 提供一個可選的通道：通道是機制，不必等讀者出現（A' 理由「機制就是壓力」）。所以本批不重新問「要不要做」。

## 3. 現況（讀程式）

### 3.1 讀取面

- `FrozenRegistry`（`engine/ecs/kernel/include/engine/kernel/Registry.hpp:680-744`）：`Version()`、`Components()`、`Resources()`、`Messages()`（含讀者、寫者）、`Systems()`、`SystemNamed()`、`Plans()`、`PlanOf()`、`TieBreaks()`、`Hooks()`、`Events()`、`Observers()`、`InitialValues()`、`Schedules()`、`Sets()`、`OrderGraph(schedule)`、`SetMembers(SetId)`。#402 拿掉 `RegistryFingerprint()`、`ExportPlans()`、`Plan::fingerprint`，補 `Effects()`、`NamedSets()`、`Allotter()`。
- `World` 不靠型別就讀得到的（`World.hpp:165-171`、`:346-354`）：`Name()`、`State()`、`Options()`（`WorldOptions::dynamicInsert`，`:76-78`）、`HasRun()`、`Entities()`、`Stamp()`、`SyncEpoch()`、`DroppedMissingEntity()`、`RejectedSpawns()`、`RejectedRelationships()`；`KernelSettings` 是 Kernel 自己的 Resource（`Registry.hpp:464`），用 `Resource<KernelSettings>()` 讀。
- 元件與 Resource 的**值**要知道型別才讀得到（`Get<T>`、`Resource<T>`）；GYO 沒有反射登記。`World::Summary()`（`:373`）是 Kernel 給的摘要 hash，要逐型別雜湊所有的值。

### 3.2 寫 Log 的路

- Logging 的紀錄是平的：文字＋欄位，欄位的值只有整數、浮點、布林、字串（`engine/modules/logging/include/engine/logging/Record.hpp`）；同一筆紀錄的鍵不能重複。
- `Logging::Enabled(level, category)`（`Write.hpp:35`）：**裝了 Logger** 而沒有輸出端收時回 false，沒有輸出端收的紀錄不組（LG-7）。**沒有裝 Logger 時一律回 true**（`Write.hpp:33-34` 註解；`engine/modules/logging/src/Logger.cpp:327-330`），`Write` 把紀錄寫到 stderr、不看等級（`Logger.cpp:389-398` 的 `WriteWithoutLogger`）。有沒有裝 Logger 用 `Logging::Installed()` 問（`Logger.hpp:136`）。
- 輸出端：`JsonLinesFileSink`（檔案，每行一筆 JSON）、`ConsoleSink`、`MemorySink`（測試用）。
- 先例：`world_logging` 是 library_only 的 Module（`config/modules.csv:12`），作者在 World 的 build 裡呼叫 `ForwardKernelDiagnostics(setup)`，它登記一個交換函式「出」，在 World 外用 `Logging::Write` 寫（`engine/modules/world_logging/src/TakeKernelDiagnostics.cpp:53`、`:75`）。

### 3.3 什麼時候讀

- `WorldSetup::Prepare(fn)`（`engine/orchestration/include/engine/orchestration/Setup.hpp:268`）：World 建好之後、第一次 Run 之前，在 Ready 的 World 上呼叫一次。
- `WorldSetup::ExchangeOut(fn)`（`:273`）：每輪之後、在任何 Run 之外呼叫；函式是 `std::function`，可以帶自己的狀態（上一次送出的版本）。
- `WorldSetup::ExtractFrom()`（`:254`）：這個 World 從哪個 World 抽取；`AccessSet::extractReads` 的 id 屬於那個 World 的登記表。

### 3.4 選用的機制

`config/modules.csv` 的 `library_only=yes` 的 Module 不進 World 的登記，產品要用才連結（`build/cmake/GyoUnitRegistry.cmake:20-25`）。產品在自己的 CMake 決定連不連，可以照組態寫。

## 4. 別家怎麼做（Bevy 主參考；第 10 節的材料）

| 面向 | Bevy | flecs | 本批 | 和 Bevy 的衝突點／膠水 |
|---|---|---|---|---|
| 資料層 | `ScheduleData`／`AppData`、`WorldSummary`，公開的 serde struct（`bevy_dev_tools/src/schedule_data/serde.rs:21`、`:102`；`inspection/world_summary.rs:98`） | json addon 的公開函式（`src/addons/json/serialize_world.c:15-56`） | 沒有公開的 payload struct；Module 內部走讀取面、直接寫紀錄 | Bevy 需要中間 struct，是因為 schedule graph 的 `NodeId` 不穩定、要先換成名字；GYO 的讀取面本來就是穩定的名字與 id（DI-KS 3）。行程內的讀者直接讀 `FrozenRegistry`。膠水 0 |
| 格式 | serde → RON（檔案）、JSON（BRP），巢狀 | JSON（部分手寫） | Logging 的平欄位紀錄，一筆一件事（Q4） | 巢狀變成多筆、用名字互相參照；要重建巢狀的工具在 Engine 外。Engine 內膠水 0 |
| 出口 | 檔案（`SerializeSchedulesPlugin`，啟動跑一次，`plugin.rs:59` 起的 `build`）、`info!` log（`world_summary.rs:229-239`）、BRP（行程內 channel＋選配 HTTP，pull） | HTTP pull（rest）、`ecs_trace`（stats） | 只有 Log（Q1）；檔案由 `JsonLinesFileSink` 給 | 沒有 pull，不能即時問。檔案、log 兩個出口對得上 Bevy 的 dev_tools；BRP 那一層沒有對應 |
| 時機 | dev_tools：啟動一次；BRP：被問時；`ScheduleBuilt` observer 快取（`bevy_remote/src/lib.rs:2041-2057`） | 每幀（stats）、被問時（rest） | World 建好時一次；之後登記表換版才再送（Q4、第 5.4 節） | 和 BRP 的 `ScheduleBuilt` 快取同一個觸發點（建好就記） |
| 哪個 build 有 | 另一個 crate＋feature，不在 `default`（`bevy/Cargo.toml:413`、`:139`） | 預設編入，`ECS_IMPORT` 才啟用；`FLECS_NO_REST` | library_only Module：連結才有，呼叫才啟用（Q2） | 同一個意思（「有」和「開」分開），不另設 CMake 開關。膠水 0 |
| 讀公開還是 private | 只讀公開（BRP、dev_tools） | 大量讀 private（`rest.c:1614-1826` 等） | 只讀公開；缺的回 Kernel 補讀取（Q5、Q6），不讀 private | 和 Bevy 一致 |
| 排序與決定性 | 工具端排序：schedule 順序不保證決定性（`serde.rs:613-616`） | — | 不排序：GYO 的讀取面已經照登記順序、決定性（DI-KS 3） | 比 Bevy 少一步；比對的工作留給工具 |
| 寫入 | BRP 能改 World，沒有唯讀模式（`bevy_remote/src/client.rs:17-18`） | rest 有 readonly 模式 | 只讀，沒有入口 | — |

GYO 自己的設計和 Bevy 的接合點：Bevy 的 plugin 在 `App` 上加 system；GYO 的 Module 經編排層的 `WorldSetup`（`Prepare`、`ExchangeOut`）掛在 World 的 build 上，不登記任何 System，所以不改登記表本身（第 6 節 WI-2）。

## 5. 做法

### 5.1 Module 的形

- 目錄 `engine/modules/world_inspection`，target `gyo_world_inspection`／`GYO::WorldInspection`，namespace `GYO::Engine::WorldInspection`（N14、N17）。
- `config/modules.csv` 一列：`library_only=yes`、`default=no`、`depends=logging`；Kernel 與 Orchestration 在自己的 CMakeLists 寫（同 `world_logging`）。
- 公開介面（草稿，名字實作時照命名規範定）：

```cpp
namespace GYO::Engine::WorldInspection {

inline constexpr std::string_view kCategory = "world_inspection";

struct InspectOptions final {
    Logging::Level level = Logging::Level::Debug;
};

// In the World's build. Registers a prepare function (the first snapshot) and an
// exchange function "out" (a new snapshot when FrozenRegistry::Version() differs
// from the version last sent). Both always succeed.
// Nothing is registered in the Registry.
void Inspect(Orchestration::WorldSetup& setup, InspectOptions options = {});

} // namespace GYO::Engine::WorldInspection
```

- 開關兩層：要不要編進去＝產品連不連結（Q2）；要不要送＝作者呼不呼叫 `Inspect`，以及輸出端收不收 `world_inspection` 這個 category。沒有輸出端收、或沒有裝 Logger 時，Module 只比對版本，不走讀取面、不組紀錄（第 5.4 節）。

### 5.2 出口（Q1 已定 A）

只有 Logging 的入口 ④（`Logging::Write`）：`Prepare` 與「出」都在任何 Run 之外，屬「World 外的程式」；不是 System 裡的警告，所以不走 ①（LG-1）。不新增入口（RC-L8 不觸發）。紀錄的 `world` 欄帶 World 的名字（`Entry::world`）。

### 5.3 送什麼、什麼格式（Q4 已定 A）

**送什麼**：`FrozenRegistry` 的每一個公開讀取（含 #402 補的三樣、Q6 的 `Relationships()`），加上第 3.1 節列的 World 計數與 `KernelSettings`。不送：
- 元件與 Resource 的值、訊息的內容：要型別，Module 不認得型別；要看值是作者的事（他知道型別）。
- `World::Summary()`：它是要逐型別雜湊所有值的 hash，用途是權威與回滾的比對；Module 不算也不轉送 hash（A'）。
- Kernel 的診斷紀錄：一個 World 一個取走的人（LG-1），那是 `world_logging` 的；Module 只送計數。
- owner 名單的順序：A' 定了不補；每筆紀錄照樣帶 `owner` 字串。

**格式（Data Contract 草稿；最終文字合併前核准）**：一筆紀錄寫一件事，欄位都是平的。每筆的 category 是 `world_inspection`、文字是 section 名，共同欄位 `contract`（這份格式的版本，從 1 起；不叫 `schema`，避免和 JSON lines 外層的 `schema` 同名，`JsonLines.hpp:12-16`）、`version`（`FrozenRegistry::Version()`）、`n`（這一份快照裡的序號，從 0 連續）。定義 id 的那一筆另帶 `id`，給要對 id 的工具用。

參照的規則（敵對式檢查 S1）：名字只在它唯一的範圍內拿來參照。
- System 用 `seq`（`RegistrationSeq`）參照，不用名字：墓碑會把名字讓出來（`Registry.cpp:598-599`），名字可能同時對到墓碑和活著的 System。
- hook 用它在 `Hooks()` 裡的序號參照（hook 的名字沒有重複檢查）。
- set 與同步點的名字只在一張 schedule 內唯一（`Registry.cpp:582-585`）：`set`、`set_order`、`set_condition`、`sync_point` 都帶 `schedule`。
- 元件、Resource、訊息、事件、effect、具名集合、observer 的名字在登記表裡唯一，照名字參照。

| section | 一筆是什麼 | 欄位（草稿） |
|---|---|---|
| `begin` | 一份快照的開頭 | `kind`（`registry`／`world`） |
| `component` | `Components()` 的一筆 | `id`、`name`、`size`、`align`、`trivial_relocate`、`owner` |
| `resource` | `Resources()` 的一筆 | `id`、`name`、`size`、`align`、`thread_bound`、`owner` |
| `message`／`message_reader`／`message_writer` | `Messages()` 與它的讀者、寫者 | `id`、`name`、`owner`、`capacity`／`message`、`system`、`schedule`、`condition`、`observer`／`message`、`system`、`schedule`、`hook`、`observer` |
| `event` | `Events()` | `id`、`name`、`owner` |
| `effect` | `Effects()`（#402） | `id`、`name`、`owner` |
| `named_set`／`named_set_member` | `NamedSets()`（#402）與 `SetMembers()` | `id`、`name`、`owner`／`set`、`component` |
| `allotter` | `Allotter()`（#402） | `resource`（沒有宣告時不寫這一筆） |
| `relationship` | `Relationships()`（Q6） | `source`、`target`、`on_target_despawn`、`sources` |
| `schedule`／`schedule_stage`／`sync_point` | `Schedules()` | `name`、`owner`、`extract`、`executor`、`hook_round_limit`（沒宣告不寫）／`schedule`、`index`、`name`／`schedule` 加 `SyncPointOptions` 的欄位 |
| `set`／`set_order`／`set_condition` | `Sets()` | `schedule`、`name`、`owner`／`schedule`、`set`、`relation`（`before`／`after`）、`name`／`schedule`、`set`、`identity` |
| `system`／`system_effect` | `Systems()`（含墓碑） | `seq`、`name`、`owner`、`source`、`removed`、`AccessSet` 的旗標／`system`、`effect` |
| `access` | System、hook、observer 的 `AccessSet` 的每一項 | `holder_kind`（`system`／`hook`／`observer`）、`holder`、`mode`（`read`、`write`、`membership`、`deferred_write`、`deferred_insert`、`set_read`、`extract_read`、`annotated_write`）、`kind`、`name`；`extract_read` 帶 `id` 與 `source_world`（`ExtractFrom()`），名字由工具對那個 World 的快照查 |
| `mount`／`mount_order`／`mount_set`／`mount_condition` | `SystemInfo::mounts` | `system`、`index`、`schedule`、`stage`／`system`、`mount`、`relation`、`name`／`system`、`mount`、`set`／`system`、`mount`、`identity` |
| `hook`、`observer`、`initial_value` | `Hooks()`、`Observers()`、`InitialValues()` | `hook`：`index`、`name`、`trigger`、`component`、`owner`、`source`；`observer`：`name`、`trigger`、對象、`owner`、`source`；`initial_value`：`target`、`request`、`owner`、`source`（`InitialValueInfo` 沒有名字，`Registry.hpp:621-626`） |
| `plan`／`plan_step` | `Plans()` | `schedule`、`steps`、`hook_round_limit`／`schedule`、`index`、`kind`、`name` |
| `order_edge` | `OrderGraph(schedule)` | `schedule`、`first`、`second`、`source` |
| `tie_break` | `TieBreaks()` | `schedule`、`first`、`second` |
| `world` | World 的計數 | `state`、`has_run`、`dynamic_insert`、`entities`、`stamp`、`sync_epoch`、`dropped_missing_entity`、`rejected_spawns`、`rejected_relationships`、`access_verification`、`break_on_kernel_error`、`hook_round_limit`（這三個來自 `KernelSettings`；World 裡沒有這個 Resource 時寫 `kernel_settings=false`、三個欄位不寫） |
| `end` | 一份快照的結尾 | `kind`、`records`（這份快照的筆數，含頭尾） |

- 順序：section 照上表；同一 section 照讀取面給的順序（登記順序，DI-KS 3）。Module 不排序。
- `begin`／`end` 與 `n`：`JsonLinesFileSink` 的佇列滿時會照設計丟行（`JsonLinesFileSink.hpp:17-19`；LG-6），讀者用 `n` 是否連續、`records` 對不對，就知道這一份完整不完整。
- 會隨平台與建置機器變的欄位（敵對式檢查 B2）：`source` 是 Kernel 給的 `file:line`，檔名是建置機器上的路徑（`Registry.cpp:201-202`），Windows 用反斜線；`size`、`align` 對含標準庫型別的元件隨平台變。Module 照 Kernel 給的原樣送（不改寫、不判讀），比對時由讀者正規化。Data Contract 把這三個欄位標成「平台相關」。
- 欄位名是小寫加底線（logging 宣告 5.12）。

### 5.4 時機

- `Prepare`：送一份 `registry` 快照，接著一份 `world`。
- 「出」：`Types().Version()` 和「上一次真的送出的版本」不同時，再送一份 `registry`＋`world`。動態插入在呼叫當下就跑 `BuildPlans`（`engine/orchestration/src/Product.cpp:1139`），所以新版本在下一次「出」送出。
- 每次都在同一個呼叫裡讀完、寫完，不留 span 或指標（P8）。
- `ReplaceWorld` 之後，新 World 的 build 再跑一次，新的 `Prepare` 送新的一份。
- 送之前先問：`Logging::Installed()` 為 false（沒有裝 Logger）時不讀、不寫；`Logging::Enabled(level, kCategory)` 為 false 時不讀、不寫。理由：沒有 Logger 時 Logging 的規則是每筆寫 stderr、不看等級（第 3.2 節），整份登記表（上千筆 Debug）倒進 stderr 不是作者要的；要看就裝 Logger、接輸出端。
- 「上一次送的版本」只在真的送出之後更新（敵對式檢查 S2）。輸出端在執行中才打開（`SetLevel`，`Logger.hpp:122-123`），下一次「出」就補送目前這一版，不必等登記表再換版。

### 5.5 Q5：`Plan::declaredEdges` 與 `NonDataflowEdges*`（已定 A，併進 #402）

它們是什麼：Scheduler 在解析順序時，把 before／after 展開成 System 對（含跨 stage 的），並依「遷移計畫的定義」判斷每條邊是不是資料流邊（`Plan.hpp:46-75` 的註解；`Scheduler.cpp:255-269`）。

歷史（判斷前先翻過）：
- 出處是 master 的遷移計畫 §3.5、G1 謂詞 (ii)、RC 3（`docs/architecture/target/scheduler.zh-Hant.md:30`）。註解原文寫「whether to extend the definition is the plan's to decide」。那份遷移計畫在 gyo2 的 R0b 刪掉（`rebuild-declaration.zh-Hant.md:190`）。
- R0 帶入清單（使用者 2026-11-14 核准「1 到 9 照建議」）第 5.2 節列「不帶：…dataflow 量測欄位…」（`rebuild-r0-carry-list.zh-Hant.md:133`）；全局審計把 `DeclaredEdge.dataflow` 列為 P-範（`global-audit.zh-Hant.md:60`）。之後 Kernel 整段帶回時，這一欄沒有逐項再判（`git log -S dataflowExtended` 只有 11-13 的 `e2a9805d`、`30bf1ef5`）。
- 讀者：#402 拿掉 `ExportPlans()` 之後，只剩兩個測試（`tests/common/kernel/CoverageTests.cpp:306-308`、`SchedulerTests.cpp:639-640`）。

和讀取面重疊的部分：
- 宣告本身（未展開）已經公開：`SystemInfo::mounts` 的 `before`／`after`／`sets`、`SetInfo` 的 before／after。這對應 Bevy 公開的 `ScheduleGraph::dependency()`、`hierarchy()`（本卡確認：`bevy_ecs/src/schedule/schedule.rs:841`、`:849`）。
- 解析後的順序已經公開：`OrderGraph(schedule)`，同 stage 的宣告邊標 `OrderSource::Declared`。
- Bevy 的 `ScheduleGraph` 沒有交出展開後的依賴（`grep -n 'pub fn .*flatten' schedule.rs` 零命中，正例 `pub fn dependency` 命中 `:849`）；展開的工具是公開的（`DagGroups::flatten`，`bevy_ecs/src/schedule/graph/dag.rs:572`），由要的人自己展開。Bevy 沒有「資料流邊」的分類。

選項：
- **A. 不是讀取面：拿掉 `declaredEdges`、`DeclaredEdge`、`NonDataflowEdges()`、`NonDataflowEdgesExtended()`（推薦，已定）。** 展開後的 System 對是 Scheduler 建 Plan 的中間結果；資料流的分類是一份已退場計畫的判準（判讀，屬工具）。要這個比例的工具，從 mounts、`SetInfo`、`OrderGraph`、`AccessSet`（都在 Module 的輸出裡）自己算。Scheduler 少掉 `edges_`、`declaredPairs_` 與分類那段（約 20 行），`Plan.hpp` 少一個 struct 與兩個函式；兩個測試的那幾行刪掉。和 Bevy 一致。代價：之後真的要「跨 stage 的宣告對」，工具要自己照 mounts 與 set 展開（Bevy 也是讀者自己用 `flatten` 展開）。
- B. 留邊、拿掉分類：`declaredEdges` 只留 `from`／`to`，當讀取面；`dataflow` 兩個旗標與兩個函式拿掉。代價：和 `OrderGraph` 的 `Declared` 邊大半重疊，同一件事兩個入口；跨 stage 的那幾對不影響 Plan，讀者不明。
- C. 原樣留下，當讀取面，Module 照送。代價：Kernel 裡留著一份已退場計畫的判準（「是不是資料流邊」由 Kernel 定義），和 A'「判讀在 Engine 外」、R0 的「不帶」都不合。

落點：**已定併進 #402**（HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`；#402 宣告修訂 4 處理）。理由：同一條功能線、同一批檔（`Plan.hpp`、`Registry.cpp`、kernel 的突變清單）；#402 已經拿掉 `ExportPlans()`，就是它的另一個讀者。本批不動 Kernel。

### 5.6 Q6（本卡新發現）：關係表沒有公開讀取（已定 A，併進 #402）

照 #405 第 10.6 節第 2 點，逐項對了 Module 要讀的東西和 `RegistryData`（`detail/RegistryData.hpp:158-200`）：
- 有讀取的：元件、Resource、訊息、事件、schedule、set、System、hook、observer、初始值、Plan、平手、順序圖、集合成員。
- #402 補的：effect、具名集合、配發器。
- 不補的（已定）：owner 名單。
- 內部、不是登記內容的：`types`（型別鍵）、`columnMakers` 等儲存工廠、`allotterDeclarationOps`、`schedulerShuffle`、各種旗標。
- `extractSource`：id 屬於另一個 World 的登記表；那個 World 選用 Module 時會送它自己的快照，工具照 `source_world` 對。不必補。
- **關係表 `relationships`（`RegistryData.hpp:190`，`RelationshipRecord{source, target, kind, ops}`，`:130-135`）：沒有公開讀取。** 它的兩個元件（`R` 與 `RelationshipTarget<R>`）在 `Components()` 裡看得到，但「哪兩個元件是一對」「目標被刪時做什麼（`OnTargetDespawn`）」「一個目標幾個來源（`SourcesPerTarget`）」讀不到（`Relationship.hpp:60-68`）。這三樣決定 despawn 與套用的行為（DI-KS 32、34），是登記表的內容。#402 和 #405 只對了指紋讀的欄位，指紋本來就不收關係表（使用者 11-29 #387 Q2 B），所以沒列到。

選項：
- **A. 補 `FrozenRegistry::Relationships()`（推薦，已定）。** 形狀照 #402 第 5.4 節的寫法：`struct RelationshipInfo { ComponentId source; ComponentId target; OnTargetDespawn onTargetDespawn; SourcesPerTarget sources; }`，照關係表的順序（DI-KS 34 的套用順序），Kernel 的 `ChildOf` 是第一筆；`std::span<const RelationshipInfo> Relationships() const noexcept`；`BuildPlans` 成功時和其他 `*Info` 一起重建。owner 不另放（兩個元件的 `ColumnInfo::owner` 已有）。約 15 行＋一案（`DI-KS 25: …relationships…`）＋1～2 隻突變。別家：Bevy 公開 `ComponentInfo::relationship_accessor()`（本卡確認：`bevy_ecs/src/component/info.rs:147`）。對 11-29 原則：和 #402 補的三樣同一型，對所有讀者一樣，不是替測試開洞。
- B. 不補；Module 只把兩個元件當一般元件送。代價：讀取面在這裡不完整，工具看不出哪些元件是關係、刪目標時會連帶刪什麼；這正是 #405 第 5 節講的技術債起點。
- C. Module 從名字推（`RelationshipKind` 的 `source`／`target` 名字就是兩個元件的名字）。代價：推得出配對，推不出 `onTargetDespawn` 與 `sources`；靠命名的慣例去猜登記表的內容，等於讓 Module 依賴一個沒寫成契約的形。

落點：同 Q5，**已定併進 #402**（同一個 `Registry.hpp` 的讀取面、同一批 `[rf-…]` 案例的寫法；形狀與名字由 #402 修訂 4 定，上面的形狀是本卡的建議）。A' 定的是「三個讀取」，多一個經使用者點頭（HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`）。

### 5.7 Q3：#402 的測試側指紋要不要經這個 Module（已定 B）

- A. 經 Module：測試裝 `MemorySink`、呼叫 `Inspect`、從紀錄重建再算指紋。少寫一份走讀取面的程式。代價：Kernel 的測試（`tests/common/kernel`）依賴上層的 Module 與 Logging，方向反了；Module 的格式一改，Kernel 的 golden 跟著動；Module 的錯會變成 Kernel 測試的錯。
- **B. 不經 Module，照 #402 第 5.1 節直接讀 `FrozenRegistry`（推薦，已定）。** Kernel 的決定性（R-1、D-1）由 Kernel 層的測試守；Module 只測自己的（第 7 節）。符合使用者 12-01 的分層原則（P10）。Bevy 的對照：`bevy_ecs` 自己的測試不用 `bevy_dev_tools`。
- C. 中間抽一層共用的資料層，指紋與 Module 都讀它。代價：多一個單位，Kernel 測試仍然依賴它；兩個讀者的需要不同（指紋要全部欄位的位元組，Module 要名字與平欄位）。

### 5.8 Q1、Q2 的選項（已定：Q1 A、Q2 A）

**Q1 出口**
- **A. 只用 Log（推薦，已定）。** 去處由輸出端決定：檔案（`JsonLinesFileSink`，機器讀得懂，相當於 Bevy 的 `app_data.ron`）、主控台、`MemorySink`。行程內要結構化資料的讀者（作者自寫的除錯面板、測試）本來就能直接讀 `FrozenRegistry`，不必經 Module。不碰 net。代價：不能在遊戲跑著時從外面即時問；登記表只在換版時送。
- B. Log＋公開的資料值（Bevy `ScheduleData::from_schedule` 的形）：Module 另外交出一個 struct。代價：多一個出口；它交出的東西和 `FrozenRegistry` 是同一份資料的第二個入口。
- C. Log＋遠端查詢（BRP 的形）：開一個 socket 收請求、回資料。代價：碰 net 與 OS 的 socket；多一個從外面進到跑著的 World 的入口，要定執行緒與時機（Bevy 在 `RemoteLast` 拿 World 的獨佔存取，`bevy_remote/src/lib.rs:1984-2010`）、安全（Bevy 只綁 127.0.0.1、沒有認證；flecs 預設 0.0.0.0）；GYO 現在沒有會連進來的工具。Bevy 自己也把 HTTP 放在另一個 plugin（`RemoteHttpPlugin`，`bevy_remote/src/http.rs:240-241`），要做的話是另一個 Module、另一批。

**Q2 哪種 build 有**
- **A. 連結就是編譯期的選擇，加執行期選項；不另設 CMake 開關（推薦，已定）。** `library_only` 的 Module 不連結就不在執行檔裡（第 3.4 節）；產品要只在開發組態用，在自己的 CMake 照組態連結、照命令列呼叫 `Inspect`。和 flecs「編入≠啟用」、Bevy「另一個 crate」同一個意思。和 #403 Q-B3-2 的差別：那裡選 CMake 開關，理由是「發版會帶三份原生監看程式與它們的執行緒」（HANDOFF `-render-b3-q2`）；本 Module 只有走讀取面、寫紀錄的程式，沒有依賴、沒有執行緒，不連結就是零。代價：沒有一個全域的「發版一定沒有它」的開關，靠產品自己的連結清單（審查看）；產品照組態決定連不連結時，呼叫 `Inspect` 的那段程式也要由產品自己隔開（自己的巨集或只在開發組態編的檔），否則不連結的組態會連結失敗——B 由 Engine 的替身承擔的這件事，在 A 移到產品端。
- B. CMake 開關（例 `GYO_WORLD_INSPECTION`，同 `GYO_FILE_WATCH` 的形）＋執行期選項。代價：開關關著時 `Inspect` 要有回報做不到的替身；多一組關著的建置要測；換來的「全域關掉」在 A 用連結清單就做得到。
- C. 只在 debug build 有（看 `NDEBUG` 或組態）。代價：替作者決定（AGENTS §1-10）；#403 Q-B3-2 同樣的 C 被排除。

## 6. Design Invariants 草稿（Module 頁 `world-inspection.zh-Hant.md`；最終文字合併前核准）

| 條 | 內容 | 守法 |
|---|---|---|
| WI-1 只讀公開面 | Module 只用 Kernel 與編排層的公開介面；缺的回 Kernel 補讀取，不讀 private | 編譯器（`FrozenRegistry::data_` 是 private，Module 不是 friend）；設計審查。不加掃描守衛（P9） |
| WI-2 不改 World 與登記表 | 不登記任何東西，只在 Run 之外讀；用不用它，登記表的內容、Plan、`World::Summary` 都一樣 | 測試：同一組登記，用與不用，比 `Systems()`／`Plans()` 等的內容與跑 N 幀後的 `Summary`（只比 Kernel 的讀取面，不拉權威 Module 進來，P10） |
| WI-3 出口只有 Logging ④ | 不新增日誌入口；沒有裝 Logger、或沒有輸出端收時，不讀登記表、不寫 | 測試：有收／不收的輸出端；沒有裝 Logger 時 stderr 沒有 `world_inspection` 的行（照 `SilentProbe` 的形抓 stderr）；不讀的部分由審查看 |
| WI-4 決定性 | 同一組登記，在三個平台得到同樣的紀錄序列；不算 Logger 加的時間與第 5.3 節標成「平台相關」的欄位（`source` 只留檔名的最後一段與行號，`size`、`align` 不算） | L1 三平台的 golden（測試用固定寬度的型別登記，把紀錄正規化後算 SHA-256，hash 在測試裡） |
| WI-5 完整性可判 | 每份快照有 `begin`／`end`，`n` 連續，`records` 等於筆數 | 測試 |
| WI-6 Data Contract | 第 5.3 節的 section、欄位與參照規則；改了就升 `contract` | 測試逐 section 對讀取面；審查 |

Module 只當通道：不排序、不判讀、不算 hash、沒有 UI（P3、P4）。

## 7. 測試與突變

- 目錄 `tests/common/world_inspection/`，ctest 標籤 `cpu`（L1 跑）。
- 案例（名字以條號開頭）：
  - WI-6：一個登記了每種東西（含 effect、具名集合、配發器、關係、extract 讀取）的 World，每個 section 的筆數等於對應讀取的大小，名字與 owner 對得上。
  - 版本：動態插入之後的下一次「出」再送一份、`version` 加一；版本沒變的輪不送。
  - 執行中才打開：輸出端先關（`SetLevel`）、期間版本變了，打開後的下一次「出」補送目前這一版（S2）。
  - 參照：墓碑與同名的新 System、兩張 schedule 同名的 set，紀錄各自對得到（S1）。
  - WI-5：頭尾、`n`、`records`。
  - WI-2：用與不用的比較。
  - WI-3：輸出端不收 `world_inspection` 時沒有紀錄；收別的 category 不受影響；沒有裝 Logger 時 stderr 沒有本 Module 的行。
  - WI-4：golden。
- 突變（前綴 `wi-`，清單 `tests/common/world_inspection/mutations.json`）：拿掉一個 section、owner 寫錯欄、版本變了不再送、`records` 少算、沒送出也更新「上次送的版本」、System 改用名字參照、不問 `Installed()`。實作時照程式定 `find`，每隻要被上面的案例殺。
- Q5、Q6 的 Kernel 改動與它們的判定、突變、改判定的檢證都在 #402（修訂 4），本批不做。

## 8. DI／RC 與文件

- 新增 Module 頁 `docs/architecture/target/v2/world-inspection.zh-Hant.md`（WI-1～WI-6、Data Contract 全表）。
- kernel 頁 DI-KS 25：Q6 A 補「關係表（`Relationships()`）」；Q5 A 不必改（DI-KS 25 沒有列 `declaredEdges`）；`scheduler.zh-Hant.md:30`、`:33` 兩列是舊 target 頁，照慣例不改寫。這些都由 #402 改（Q5、Q6 已定併進 #402）。
- logging 頁 LG-1：**動工前核准的一項**（敵對式檢查 S3）——本卡判本 Module 走 ④、不是新入口：它不是 Message（①）、不取 Kernel 的診斷紀錄（②），是 World 外的程式（`Prepare`、「出」都在任何 Run 之外）直接寫一筆。可能的反讀法：它是「Engine 的 Module 讀健康的 World 再從交換函式寫」，和 ② 同型，可以讀成「World 健康時」的第三條路（RC-L8，`logging.zh-Hant.md:85`）。核准時請確認：照本卡判（④，LG-1 條文不改；合併前在 ④ 的例子補一句）；若判為新入口，就是 LG-1 的變更，本批先停。
- `config/modules.csv` 一列；dev_log 和實作同一個變更；HANDOFF 由主會話記。
- RC：不改。

## 9. 對照使用者 11-29 的原則（以已定的組合為準）

| 原話 | 本批怎麼對 |
|---|---|
| 「外部測試用的話，保存位置就應該和Engine 機制無關」 | Module 不是給測試的：讀者是作者與工具。測試也不經它（Q3 B），#402 的指紋照樣在測試側。Kernel 不多任何計算 |
| 「如果什麼都要往Engine裡面塞，就會誕生一堆奇怪的只」 | Kernel 這邊只有減和補齊：Q5 拿掉一份已退場計畫的判準；Q6 補一個和 #402 同型的讀取。Module 是 library_only、可整個刪掉（AGENTS §1-8），不連結就不存在 |
| 「注入的測試點，其實加也可以，但是必須寫明，同時用Log帶出來」 | Module 的出口就是 Log（Q1 A），格式寫成 Data Contract（WI-6）。Kernel 沒有加任何測試點 |
| 「出口入口都是同樣的路徑」 | 入口：所有人都讀同一個 `FrozenRegistry`（遊戲、Module、工具、測試）。出口：走 Logging 既有的入口 ④，和其他 World 外的紀錄同一條，讀者用同一套輸出端。沒有只給 Module 的入口 |
| 「不要額外在Engine上開洞」 | 沒有 friend、沒有 private 讀取、沒有遠端入口（Q1 A）；缺的讀取補在公開面（Q6 A），對所有人一樣 |

## 10. 依賴與協調

- **實作要等 #402 合併**：Module 讀 `Effects()`、`NamedSets()`、`Allotter()`（#402 第 5.4 節）與 `Relationships()`（Q6，#402 修訂 4），合併前它們不存在。
- #402（local_0b2c512e）：Q5、Q6 已定併進 #402，由 #402 卡在宣告修訂 4 處理。本批讀 #402 補的四個讀取（`Effects()`、`NamedSets()`、`Allotter()`、`Relationships()`）；名字與形狀以 #402 合併的版本為準，Data Contract 的欄位照它調。
- #403（B3）：只借 Q-B3-2 的比較，不碰同一批檔。
- #394：動 `config/modules.csv`，本批也加一列；動工時先 `git fetch`＋`merge` 跟上 `gyo2`，再看一次。
- `world_logging`、logging：不改程式。
- net：Q1 已定 A，不碰。

## 11. 子批、模型與檔位

上段（新增 Module 的公開介面與 Data Contract）。Kernel 的改動（Q5、Q6）在 #402，本批不動 Kernel。

```
v8-arch-gyo2-maintenance-channel-module
├─ 1  high｜Module 骨架、登記表各 section、Data Contract 草稿
├─ 2  high｜時機：Prepare／「出」、版本比對、world section、Enabled 先問
├─ 3  high｜測試與突變；L1 三平台 golden
├─ 4  medium｜Module 頁 DI、modules.csv、dev_log
└─ 5  high｜設計審查＋純粹 Code Review
```

| 步 | 內容 | 實作者 | 審查／驗證 | 估時 |
|---|---|---|---|---|
| 1 | 第 5.1、5.3 節 | 本卡（Opus／high） | — | 5～8 h |
| 2 | 第 5.4 節 | 本卡（Opus／high） | — | 2～3 h |
| 3 | 第 7 節；突變實跑要 killed；重活放 Linux 主機 | 本卡（Opus／high） | — | 4～6 h |
| 4 | 第 8 節 | 本卡（Opus／medium） | — | 1.5～2 h |
| 5 | 審查 | — | 設計審查 Opus／high（照批次表〈每批的設計審查〉五項，含第 4 節的 Bevy 對照）；純粹 Code Review Fable／high（只給 git 範圍） | — |

合計：12.5～19 h。

## 12. 要使用者定的，與本卡自己判的

### 12.1 使用者定的（已定）

全部照推薦（HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`，使用者 2026-12-01，原話「3、5 照推薦」）。剩動工前核准。

| 題 | 選項 | 已定 | 證據 |
|---|---|---|---|
| Q1 出口 | A 只用 Log／B 加公開資料值／C 加遠端查詢（碰 net） | **A** | 第 5.8 節；#405 第 10.1、10.6 節第 4 點 |
| Q2 哪種 build 有 | A 連結即選擇＋執行期選項／B CMake 開關＋執行期選項／C 只在 debug | **A** | 第 3.4、5.8 節；HANDOFF `-render-b3-q2` |
| Q3 #402 指紋經 Module | A 經 Module／B 直接讀 `FrozenRegistry`／C 抽共用資料層 | **B** | 第 5.7 節；HANDOFF `-i1-client-test-gaps` |
| Q4 格式 | A 一筆一件事的平欄位＋名字參照＋`schema`／B 一筆一個項目、清單寫成分隔字串／C 一筆一個項目、欄位裡放 JSON 文件（Module 依賴 json，JSON lines 再轉義一次） | **A** | 第 3.2、5.3 節 |
| Q5 `declaredEdges`、`NonDataflowEdges*` | A 拿掉／B 留邊拿掉分類／C 原樣留下當讀取面；落點 #402 或本批 | **A，併進 #402** | 第 5.5 節；`rebuild-r0-carry-list.zh-Hant.md:133`；`scheduler.zh-Hant.md:30` |
| Q6 關係表的讀取（本卡新發現；A' 只定了三個讀取） | A 補 `Relationships()`／B 不補／C Module 從名字推 | **A，併進 #402** | 第 5.6 節；`RegistryData.hpp:190`；Bevy `component/info.rs:147` |

### 12.2 本卡自己判的（有異議再改）

- Module 名 `world_inspection`（照 `world_logging`、`world_time` 的「World 的那一端」命名；Bevy dev_tools 也叫 `inspection`）；函式名 `Inspect`、選項 `InspectOptions`。
- library_only、不登記任何東西（不是 in-World unit）：它不需要 System 或 Resource。
- 沒有 `enabled` 旗標：不呼叫就是關；執行期的開關是輸出端的 category（同 `Forward` 沒有旗標）。
- 預設等級 Debug；category 固定 `world_inspection`。
- 沒有裝 Logger 時不讀、不寫（第 5.4 節；敵對式檢查 B1）。這和 Logging「沒有 Logger 就寫 stderr」的通則不同，是本 Module 對自己送不送的判斷。
- World 的那一筆帶 `KernelSettings`（Kernel 自己的 Resource，屬 World 的公開讀取）；不做週期性送出（修訂 0 的 `worldEveryRounds` 拿掉）。
- 共同的版本欄位叫 `contract`（Q4 的「`schema` 帶版本」，改名只為了不和 JSON lines 外層同名）。
- 不送值、不送 `World::Summary`、不取 Kernel 的診斷紀錄（第 5.3 節）。
- `extractSource` 不補讀取；用 `source_world` 讓工具對另一個 World 的快照。
- 這一批不替任何產品接上它（要不要在 Object_FPS_PVP 的開發版接，是產品的事）。
- 「只讀公開面」不加掃描守衛，靠編譯器與審查。

## 13. 停止條件

- 實作時發現 Module 要讀的東西不在公開讀取面上（第 5.6 節以外的）→ 停，回報；不讀 private、不加 friend。
- 去掉「平台相關」欄位（第 5.3 節）之後，紀錄序列在三個平台仍不同 → 停，回報（表示讀取面有不決定性，是 Kernel 的缺陷，另開）。
- 要改 Logging 的入口、`Record` 的形，或在 Kernel 加 Log → 停（LG-1、P5）。
- 要碰 net 或 socket → 停（Q1 A 的範圍外）。
- `wi-` 突變實跑沒被殺 → 停。
- 估時超過上限的 1.5 倍（28.5 h），或單一問題卡超過 2 小時 → 停，回報。

## 14. 檢查與核准

- 修訂 0：照卡片寫。沒有跑敵對式檢查（卡片沒要求；要跑照 navigator：Opus／high，脈絡分離，只給本稿與原要求）。
- 本卡沒有跑任何建置或測試，只讀原始碼與文件。Bevy 的 `dependency()`、flattened、`relationship_accessor()` 三處本卡打開確認；其餘別家行號沿用 #405 第 10 節。
- 規則對照：Q6 是照 #405 第 10.6 節第 2 點「逐項列出 Module 要讀什麼」找到的；#402 與 #405 只對了指紋讀的欄位，指紋本來不收關係表，所以沒看到。該抓到的＝#405 第 10.6 節第 2 點本身（宣告時逐項對讀取面）；實際抓到的＝本卡照該點對 `RegistryData`。
- 修訂 1：Q1～Q6 已定（HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`），拿掉第 0 步。敵對式檢查：Opus／high，脈絡分離（只給本稿與 HANDOFF `-maintenance-channel-a-prime`、`-world-inspection-q1-q6` 兩列；可讀程式碼核對引用）。結果 blocker 2／should 5／nit 8，引用抽查 30 處以上，只有 nit 列的幾處 Bevy 行號錯。處置：
  - B1（沒有 Logger 時 `Enabled` 回 true、整份登記表會寫進 stderr）：修。第 3.2 節照實寫；第 5.4 節加 `Installed()` 先問，沒有 Logger 不讀不寫；WI-3 與測試跟著改。
  - B2（`source` 是建置機器的路徑、`size`／`align` 隨平台變，三平台 golden 必失敗、停止條件會錯判）：修。第 5.3 節標「平台相關」欄位、Module 照原樣送；WI-4 的正規化與第 13 節排除它們。
  - S1（名字參照的歧義）：修，第 5.3 節加參照規則。
  - S2（執行中才打開的輸出端拿不到登記表）：修，只在真的送出後更新版本。
  - S3（④ 的解讀）：改成動工前核准的一項（第 8 節）。
  - S4（`worldEveryRounds` 是範圍外）：拿掉。`KernelSettings` 留著（World 的公開讀取），列進第 12.2 節。
  - S5（Q2 A 的代價）：補在第 5.8 節。
  - nit：輸出端預設等級（第 1 節）、佇列的主體、`initial_value` 沒有名字、`schema` 改名 `contract`、WI-2 不拉權威、Bevy 行號與 `flatten`、動態插入的時機、修訂 0 的舊句、2 小時的時間盒，都照改。
- **動工前核准：使用者 2026-12-01，原話「#407 核准」（主會話轉來；HANDOFF `v8-arch-gyo2-world-inspection-approved`）。** 範圍：修訂 1 全文（head `0c1fd10a`），含第 12.2 節本卡自己判的各點，以及第 8 節「寫 Log 走既有入口 ④、LG-1 條文不改」（主會話同意本卡的判斷，使用者沒有另提意見）。本節這一行是核准後補記，宣告內容沒有改。
- 實作：等 #402 合併；主會話通知後 `git fetch`＋`merge origin/gyo2`（不 rebase）再動工。

## 15. 實作紀錄：和本宣告不同的地方、審查的處理（合併前核准用）

實作在 #402 合併（`1631b8a8`）後，`git merge origin/gyo2`（`33380a6e`）再開始。本節是實作後補記，第 0～14 節不改寫。

### 15.1 和本宣告不同的地方（合併前核准時請一起看）

| # | 本宣告寫的 | 實作 | 理由 |
|---|---|---|---|
| D1 | 第 5.3 節表：`message_writer` 列 hook | 不列 hook；hook 寫的訊息看它的 `access`（`hook` 序號、`mode=write`、`kind=message`） | 讀取面的寫者清單只給 hook 的名字，名字不保證唯一；同一件事在 `access` 已有唯一的參照（設計審查 S4） |
| D2 | 欄位 `source`（登記位置）；`order_edge` 的 `source` | 改名 `registered_at`；`order_source` | `source` 一詞三義（登記位置、relationship 的來源元件、順序的來源），正規化要靠欄位名分辨（純粹審查 S5）。`relationship` 的 `source`／`target` 照舊 |
| D3 | WI-4：`source` 只留「檔名最後一段與行號」；golden 是 SHA-256 | 只留檔名；golden 改成可讀的文字檔 `tests/common/world_inspection/golden_registry.txt`，只比測試自己登記的紀錄（不含 Kernel 與編排層的，也不含 `id`、`n`、`records`） | 行號隨測試檔每次修改而動；雜湊失敗時看不出差在哪；Kernel 多登記一樣東西不該讓這個 Module 紅（兩份審查 S3／S6） |
| D4 | 名字換 `seq` 由 Module 自己的表決定（墓碑不算） | 用 Kernel 的 `FrozenRegistry::SystemNamed` | 同一條規則不該有兩份（兩份審查 S1／S10）；突變 `wi-system-name-takes-tombstone` 退役，改成守接線的 `wi-system-referred-by-name` |
| D5 | WI-1 的守法：編譯器＋設計審查 | 另加連結檢查 `gyo_expect_links`（只連 Kernel、Orchestration、Logging） | 守依賴方向（AGENTS §1-3），和 `world_logging` 同型（設計審查 N5） |
| D6 | 送出的時機只在第 5.4 節 | Module 頁加 WI-7，兩條突變的 `guards` 指向它 | 宣告之後是歷史文件，規則要在頁面上（設計審查 N3） |
| D7 | 第 4 節「膠水 0」 | Module 頁補記約 40 行的參照轉換，對應 Bevy 的 key→index | 設計審查 S2 |

### 15.2 使用者判的一題：Q7（已定 B）

**已定：B**（使用者 2026-12-01，主會話轉來，原話「這個同意」，同意的是 B；HANDOFF `v8-arch-gyo2-world-inspection-q7`）。`world` 快照只留不會變的設定（`dynamic_insert`、`KernelSettings` 三項），計數與 `state`、`has_run` 拿掉；之後加「定期送」的觸發點時，計數連同觸發點一起加回。程式、測試（`contract: WI-6: the world snapshot carries the World's settings, not its counters`）、Module 頁已照改。規則對照（HANDOFF 同列）：本卡推薦的 A 該被 `no-shit-mountain`（「該不該存在」）抓到，實際是兩份審查抓到的。

下面是當時交出的題目，留作紀錄。

**Q7 `world` 快照留不留計數**（兩份審查都指出：設計審查 S5、純粹審查 S1）。`world` 快照只在 World 建好時與登記表換版時送，那兩個時刻 `stamp`、`sync_epoch`、`rejected_*`、`entities` 幾乎都是 0；最需要計數的時候（跑了一段、出現 rejected）不會送。第 12.2 節是本卡自己判的「帶計數、不做週期送出」。
- **A. 照現狀，寫明是取樣（推薦）。** Module 頁已寫「那一刻的取樣，不是即時值」。資料仍是 World 的公開讀取，讀者知道時刻（`version`、Logger 的時間）。要即時的計數另開一批定觸發點。
- B. `world` 快照只留不會變的設定（`dynamic_insert`、`KernelSettings` 三項），計數拿掉。代價：Data Contract 少一塊，之後要計數再加回、升 `contract`。
- C. 現在就加觸發點（週期或作者呼叫）。代價：超出 A' 與 Q1～Q6 的範圍，修訂 0 的 `worldEveryRounds` 就是因此拿掉的。

### 15.3 兩份審查的處理

- 設計審查（Opus／high；給宣告與 git 範圍 `33380a6e..e032a0dc`）：blocker 0／should 6／nit 5。
- 純粹 Code Review（Fable／high；只給程式檔）：blocker 0／should 11／nit 10。

| 指摘 | 處理 |
|---|---|
| 設計 S1、純粹 S10（名字→`seq` 的規則重複） | 採用（D4）。查不到時仍是 `GYO_ASSERT`：讀取面給的 System 名對不到活著的 System 是 Kernel 的不一致，屬程式錯誤（AGENTS §1-9） |
| 設計 S2（膠水不是 0） | 採用（D7） |
| 設計 S3、純粹 S6（golden 的耦合與不透明） | 採用（D3） |
| 設計 S4、純粹 S4 一部分（`hook_name`） | 採用（D1）。純粹 S4 其餘：observer 用名字（observer 的名字唯一）、`extract_read` 用來源的 id（另一個 World 的快照給名字）照宣告；順序圖與平手只給名字是讀取面的形，Module 換成 `seq` 已解 |
| 設計 S5、純粹 S1（`world` 快照的時機） | 交使用者，Q7 選 B：只留設定，計數拿掉（15.2） |
| 設計 S6（dev_log、LG-1 例句） | 採用：logging 頁 LG-1 加一句（草稿）；dev_log 隨本批 |
| 純粹 S2（多個輸出端時只有一個「送過」旗標） | 不改程式；Module 頁與標頭寫明：已有輸出端在收時，之後才收的另一個只拿得到下一份。要做到逐輸出端補送，得由 Logging 交出「誰在收」的資訊，超出本批 |
| 純粹 S3（快照身分；重建後同版本再出現） | 不改程式；Module 頁寫明「同一個 `world` 與 `kind` 以最後一份為準」 |
| 純粹 S5（欄位名一詞多義） | 部分採用（D2）。`kind` 在不同 section 各有一義、`name` 有時是參照對象，照宣告 Q4 的表，不改 |
| 純粹 S7（沒有 Logger 的案例沒有斷言） | 不改：判定在 `world_inspection.silent`（`SilentProbe.cmake` 抓 stderr），和 Kernel、編排層的 `el-silent` 同型；突變 `wi-installed-not-asked` 由它殺 |
| 純粹 S8（`Begin`／`Write` 靠呼叫順序） | 採用：改成 `Record(section, fill)` 與 `WriteSnapshot(…, body)` |
| 純粹 S9、設計 N4（`Holder` 用字串分派） | 採用：改成 `Logging::Field` |
| 純粹 S11（契約字彙沒有常數） | 不採用（本批）：Data Contract 寫在 Module 頁；要給工具引用的常數，等第一個工具出現時一起定 |
| 純粹 N1（`"unknown"` 與假值） | 採用：`GYO_UNREACHABLE()` |
| 純粹 N2（`WriteAccess` 重複） | 採用：收成一個 `emit` |
| 純粹 N3（測試讀欄位不查型別） | 採用 |
| 純粹 N4（版本寫死 +1） | 採用 |
| 純粹 N5（沒用的 include；前置宣告 `WorldSetup`） | include 採用；前置宣告不採用——命名守衛 N1 不准在別的單位目錄打開 `GYO::Engine::Orchestration` |
| 設計 N1（WI-2 只比大小） | 採用：比每張 Plan 每一步的名字與 System |
| 設計 N2、N5 | 列在 15.1（D3、D5） |
| 純粹 N6～N10 | 不採用（本批）：`kContract` 的名字、`Installed()` 的補償由 Logging 提供、`ObserverInfo::id` 的意思由 Kernel 分類、檔案拆分、案例名的代號。`ObserverInfo::id` 一題轉主會話記待辦（讀取面） |

### 15.4 Q7 B 實作後的審查：前提錯了，交回重判（Q7' 已定 A）

**已定：A**（使用者 2026-12-01，主會話轉來，原話「Q7'  A，拿掉有什麼影響嗎？」；HANDOFF `v8-arch-gyo2-world-inspection-q7-prime`；`-q7` 那一列已標「前提錯誤，重判」）。`world` 這種快照拿掉；`dynamic_insert` 併進 `registry` 快照，緊接在 `begin` 之後當 `world` 一筆；`KernelSettings` 與計數等「定期送」的觸發點一起加。四個順手修正一起做了：`Inspect.hpp` 頂端的說明、「設定在」的測試改用 `dynamicInsert = false`、欄位改成全集比對、`kContract` 留在 1 的理由寫進頁面與標頭。拿掉的影響：本卡在程式裡找讀者，除了 Module 自己的測試只有 `config/modules.csv` 的描述寫著「counters」（已改）；gyo2 沒有別的讀者，#402 的測試側指紋直接讀 `FrozenRegistry`，Kernel 不動。

下面是當時交出的題目，留作紀錄。

Q7 B 實作（`7f61c63a`）後的兩份差分審查（設計審查 Opus／high：blocker 1／should 3／nit 3；純粹 Code Review Fable／high：blocker 0／should 5／nit 3）同一個指摘：

- **本卡給 B 的說明寫錯了。** 15.2 寫「`KernelSettings` 不會變」，但 Kernel 的契約是 Host、System（`ResMut`）、hook、run condition、`ExclusiveWorld` 都可以隨時讀寫它（`engine/ecs/kernel/include/engine/kernel/Registry.hpp:455-461`）；它和計數一樣，是送出那一刻的取樣。只有 `dynamic_insert`（建構時的 `WorldOptions`，只有 const 讀取，`World.hpp:169`）真的不變。
- **時機也不對。** `Inspect` 登記的 prepare 是登記單位的 prepare，排在作者的 `WorldDescription::prepare` 之前（`engine/orchestration/src/Product.cpp:500-505`）；作者照常在自己的 prepare 設 `KernelSettings`，建好時那份快照讀不到。
- **剩下的 `world` 快照只有一筆記錄**，觸發與版本都和 `registry` 快照相同，獨立的一種 `kind` 換不到東西。

使用者選 B 的前提（「只留不會變的設定」）不成立，本卡不自己改，交使用者重判（**Q7'**）：
- **A. 只留 `dynamic_insert`，併進 `registry` 快照當一個 section；`world` 這種快照拿掉；`KernelSettings` 和計數一樣，等定期送的觸發點一起加（推薦）。** 理由：照使用者的判準只有它合格；少一種 `kind`、一個函式與一份框架（`no-shit-mountain`）。
- B. 保留 `KernelSettings`，給它自己的變更偵測（記上次送的值，「出」時比對，不同就重送）。代價：多一套觸發機制，超出 A' 與 Q1～Q6 的範圍。
- C. `world` 快照整個拿掉，`dynamic_insert` 也等觸發點一起處理。

不論選哪個，同時處理的（不必另問）：`Inspect.hpp` 頂端還寫著「its counters」；「設定在」的測試要用非預設值（`dynamicInsert = false` 等）而不是預設值比預設值；「計數不在」改成欄位全集的比對，不用舊名字清單；`kContract` 留在 1 的理由（這份形狀還沒離開本分支）寫進頁面。

驗證（`7f61c63a`）：Linux `cpu|shader` 283／283、突變 7／7 killed；L1 dispatch run 46658797370 三平台 success、CI gate success。

### 15.5 Q7' A 實作後的審查與處理

`050b4504` 的兩份差分審查：設計審查（Opus／high）blocker 0／should 3／nit 5；純粹 Code Review（Fable／high）blocker 0／should 3／nit 5。驗證（`050b4504`）：Linux `cpu|shader` 283／283、突變 7／7 killed。

處理（本卡自己判，合併前核准時一起看）：
- **拿掉 `begin`／`end` 的 `kind`**（設計 S3、純粹 N3）：只剩 `registry` 一個值，帶不出資訊（`no-shit-mountain`，Q7' A 拿掉 `world` 快照的同一個理由）。還沒有讀者，`contract` 照樣留 1。`WriteRegistrySnapshot` 與只有一個呼叫者的 `WriteSnapshot` 併成一個 `WriteSnapshot`，名字不再說「registry」（純粹 S1：裡面也有 World 的宣告）。
- **`world` 一筆改名 `world_options`**（純粹 N2：和 `Entry::world`、World 的名字同字），抽成 `WriteWorldOptions`，用 structured binding 綁 `WorldOptions` 的每個成員（純粹 N1：多一個成員就編譯不過，不會漏寫）。
- Module 頁：`world_options` 列移到 `begin` 正下方（設計 S1：「section 照上表」是契約）；「一組」改「一份」（設計 S2，含 WI-7）。
- 測試：`Scenario` 不加第三個 bool，那一案自己改 `dynamicInsert`（設計 N1、純粹 S2）；案名照實際斷言改；欄位全集用 `multiset`；拿掉 `records[1]` 的位置檢查（順序由 golden 釘）。
- 突變：新增 `wi-world-option-constant`（設計 N4：golden 用預設值，只有 `dynamicInsert = false` 的案殺得死它，證明改用非預設值有效）；`wi-records-undercount` 因殺它的案改了而重跑（D184）。
- 文字：`Inspect.cpp` 的代名詞、`config/modules.csv` 的描述（「registry and options」）。
- 不採用：純粹 S3（`kContract` 何時升）——規則已寫在頁面 WI-6 與標頭；設計 N5（本節的驗證紀錄）照做在下面。

本節的修正沒有再送審查（都是審查自己提的修正）。驗證見 dev_log。
