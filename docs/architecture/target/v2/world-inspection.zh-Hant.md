# world_inspection（維修通道 Module、`engine/modules/world_inspection`）

Owner：架構。來源：事前宣告 [world-inspection-declaration.zh-Hant.md](world-inspection-declaration.zh-Hant.md)（修訂 1，使用者 2026-12-01 動工前核准「#407 核准」，HANDOFF `v8-arch-gyo2-world-inspection-approved`）。**本頁是草稿，最終文字在 `v8-arch-gyo2-maintenance-channel-module` 的合併前核准定稿。**

**核心**：Module 只當通道——讀 Kernel 對所有人一樣的公開讀取面、整理成資料、經 Log 送出；不在 Engine 開只給某個讀者的洞，不替外面做判讀、hash 與 UI（使用者 A'，HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`；11-29 原則，`v8-arch-gyo2-kernel-relationship-q2`）。

| 部分 | 內容 | 依賴（公開；私有） |
|---|---|---|
| `world_inspection`（`GYO::Engine::WorldInspection`，`engine/modules/world_inspection`） | `Inspect(WorldSetup&, InspectOptions)`：在 World 的 build 裡登記一個 prepare 函式與一個交換函式「出」；`kCategory`（`"world_inspection"`）、`kContract`（紀錄形狀的版本）、`InspectOptions{level}` | `GYO::Kernel`、`GYO::Orchestration`、`GYO::Logging` |

`library_only=yes`、`default=no`：產品要用才連結，連結了在 World 的 build 裡呼叫 `Inspect` 才送（Q2，HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`）。不登記任何 System 或 Resource。

**什麼時候送**：
- World 建好時（prepare）送一份快照。
- 之後每輪的「出」：`FrozenRegistry::Version()` 和上一次真的送出的版本不同時，再送一份。動態插入在呼叫當下建 Plan，新版本在下一次「出」送。
- 沒有裝 Logger（`Logging::Installed()` 為 false）或沒有輸出端收 `world_inspection` 的那個等級時，不讀也不寫，版本也不算送過：輸出端之後才打開，下一次「出」就補送目前這一版。
- `ReplaceWorld` 之後，新 World 的 build 再跑一次，送新的一份（新的登記表，`version` 可能和舊的相同）。同一個 `world` 以最後一份為準。
- 已經有輸出端在收時，之後才開始收的另一個輸出端只拿得到下一份（版本算送過了）。
- World 本身只送建構時就定、之後不變的宣告（`WorldOptions::dynamicInsert`），放在快照裡的 `world_options` 一筆。隨執行會變的（計數、`KernelSettings`）不送：送出的時刻（World 建好時、登記表換版時）和它們變的時刻對不上；之後加「定期送」的觸發點時再一起加（使用者 2026-12-01 Q7' 選 A，HANDOFF `v8-arch-gyo2-world-inspection-q7-prime`；原本的 Q7 B 前提錯誤，見宣告第 15.4 節）。

## Data Contract（紀錄的形狀，`contract` = 1）

每筆紀錄：category `world_inspection`，等級照 `InspectOptions::level`（預設 Debug），`world` 是 World 的名字，文字是 section 名。共同欄位：`contract`（本表的版本，改了就加一）、`version`（`FrozenRegistry::Version()`）、`n`（在這一份快照裡的序號，從 0 連續）。

**參照**：
- System 用 `seq`（登記序號）參照，不用名字：墓碑會把名字讓出來，名字可能同時對到墓碑和活著的 System。讀取面只給名字的地方（訊息的讀者與寫者、順序圖、平手），Module 用 Kernel 的 `FrozenRegistry::SystemNamed`（活著的優先）換成 `seq`；規則以 Kernel 為準，Module 不另訂。
- hook 用它在 `Hooks()` 的位置（`hook`）參照。hook 寫哪個訊息，看它的 `access`（`mode=write`、`kind=message`）；訊息的寫者清單只給 hook 的名字（不保證唯一），所以 `message_writer` 不列 hook。
- set、同步點的名字只在一張 schedule 內唯一：`set`、`set_order`、`set_condition`、`sync_point` 都帶 `schedule`。
- 元件、Resource、訊息、事件、effect、具名集合、observer 的名字在登記表裡唯一，照名字參照。定義 id 的那一筆另帶 `id`。

**平台相關的欄位**：`registered_at`（Kernel 給的登記位置 `file:line`，檔名是建置機器上的路徑，Windows 用反斜線）、`size` 與 `align`（含標準庫型別的元件隨平台變）。Module 照原樣送；比對的人自己正規化。

| section | 一筆是什麼 | 欄位 |
|---|---|---|
| `begin` | 一份快照的開頭 | （只有共同欄位） |
| `world_options` | World 建構時的宣告（`WorldOptions`），緊接在 `begin` 之後，一份快照一筆 | `dynamic_insert` |
| `component` | `Components()` 的一筆 | `id`、`name`、`size`、`align`、`trivial_relocate`、`owner` |
| `resource` | `Resources()` 的一筆 | `id`、`name`、`size`、`align`、`thread_bound`、`owner` |
| `message` | `Messages()` 的一筆 | `id`、`name`、`owner`、`capacity` |
| `message_reader` | 訊息的一個讀者 | `message`；`system`（`seq`）與 `schedule`，或 `observer`；`condition`（讀的是跑的條件時） |
| `message_writer` | 訊息的一個寫者（hook 不列，見參照） | `message`；`system`（`seq`）與 `schedule`，或 `observer` |
| `event` | `Events()` | `id`、`name`、`owner` |
| `effect` | `Effects()`（0 號是 Kernel 的 `Diagnostics`） | `id`、`name`、`owner` |
| `named_set` | `NamedSets()` | `id`、`name`、`owner` |
| `named_set_member` | `SetMembers()` 的一個成員 | `set`、`component` |
| `allotter` | `Allotter()`（沒有宣告時沒有這一筆） | `resource` |
| `relationship` | `Relationships()` | `source`、`target`、`on_target_despawn`（`detach`／`despawn`）、`sources`（`many`／`one`） |
| `schedule` | `Schedules()` | `name`、`owner`、`extract`、`executor`（`serial`／`parallel`）、`hook_round_limit`（宣告了才有） |
| `schedule_stage` | 一個 stage | `schedule`、`index`、`name` |
| `sync_point` | 一個具名同步點 | `schedule`、`name`、`stage` |
| `set` | `Sets()` | `schedule`、`name`、`owner` |
| `set_order` | set 的 before／after | `schedule`、`set`、`relation`（`before`／`after`）、`name`、`target_set`（目標是 set 的標籤） |
| `set_condition` | set 的跑的條件 | `schedule`、`set`、`identity` |
| `system` | `Systems()`（含墓碑） | `seq`、`name`、`owner`、`registered_at`、`removed`、存取集合的旗標（`change_filters`、`local`、`exclusive`、`diagnostics`、`despawn`、`spawn`、`untyped_commands`） |
| `system_effect` | System 宣告的 effect | `system`、`effect` |
| `mount` | 一個掛點 | `system`、`index`、`schedule`、`stage` |
| `mount_order` | 掛點的 before／after | `system`、`mount`、`relation`、`name`、`target_set`（目標是 set 的標籤） |
| `mount_set` | 掛點所屬的 set | `system`、`mount`、`set` |
| `mount_condition` | 掛點的跑的條件 | `system`、`mount`、`identity` |
| `access` | System、hook、observer 存取集合的一項 | `system`／`hook`／`observer`（其一）、`mode`（`read`、`write`、`membership`、`deferred_write`、`deferred_insert`、`set_read`、`extract_read`、`annotated_write`）、`kind`（`component`、`resource`、`message`、`named_set`）、`name`；`extract_read` 不帶 `name`，帶 `id` 與 `source_world`（抽取來源 World 的名字；id 屬於那個 World 的登記表，用它的快照查） |
| `hook` | `Hooks()` | `index`、`name`、`trigger`（`on_add`／`on_remove`）、`component`、`owner`、`registered_at`、存取集合的旗標 |
| `observer` | `Observers()` | `name`、`trigger`（`event`／`add`／`remove`）、`target`、`owner`、`registered_at`、存取集合的旗標 |
| `initial_value` | `InitialValues()` | `target`、`request`、`owner`、`registered_at` |
| `plan` | `Plans()` | `schedule`、`steps`、`hook_round_limit`（有才寫） |
| `plan_step` | Plan 的一步 | `schedule`、`index`、`kind`（`system`／`sync_point`）、`system`（System 的步）或 `name`（同步點的步） |
| `order_edge` | `OrderGraph(schedule)` 的一條邊 | `schedule`、`first`、`second`、`order_source`（`stage`、`declared`、`sync_point`、`tie_break`） |
| `tie_break` | `TieBreaks()` | `schedule`、`first`、`second` |
| `unresolved_order` | `UnresolvedOrders()`：目標不在 schedule 裡的先後或加入 set | `schedule`；`system`（`seq`）或 `set`（宣告它的是 set 時）；`relation`（`before`／`after`／`in`）、`name`、`target_set` |
| `end` | 一份快照的結尾 | `records`（這份快照的筆數，含頭尾） |

順序：section 照上表（`system_effect`、`mount*`、`access` 跟在全部 `system` 之後，逐個 System 排；`hook` 與 `observer` 各自後面跟它的 `access`）；同一 section 照讀取面給的順序。Module 不排序。

讀者用 `n` 是否連續、`records` 對不對判斷一份快照完不完整（`JsonLinesFileSink` 的佇列滿時會照設計丟行，LG-6）。

## Design Invariants（草稿）

突變清單 `tests/common/world_inspection/mutations.json`（前綴 `wi-`，`guards` 寫條號）。

<a id="wi-1"></a>
**WI-1 只讀公開面。** Module 只用 Kernel 與編排層的公開介面；讀取面缺的回 Kernel 補，不讀 private；讀取面已有的規則（例如名字對到哪個 System）用 Kernel 的，不另訂。守法：編譯器（`FrozenRegistry` 的資料是 private，Module 不是 friend）；連結只有 `GYO::Kernel`、`GYO::Orchestration`、`GYO::Logging`（`tests/common/world_inspection/CMakeLists.txt` 的 `gyo_expect_links`）；設計審查。不加掃描守衛。

<a id="wi-2"></a>
**WI-2 不改 World 與登記表。** 不登記任何東西，只在 Run 之外讀；用不用它，登記表的內容、Plan、`World::Summary` 都一樣。守法：`unchanged: WI-2: …`（同一組登記，用與不用，比版本、各表的大小、每張 Plan 每一步的名字與 System，以及跑三幀後的 `Summary`）。

<a id="wi-3"></a>
**WI-3 出口只有 Logging ④。** 寫紀錄走 `Logging::Write`（logging LG-1 的入口 ④：World 外的程式直接寫一筆），不新增日誌入口；沒有裝 Logger、或沒有輸出端收時，不讀、不寫。守法：`quiet: WI-3: …` 兩案；`world_inspection.silent`（`SilentProbe.cmake`：沒有 Logger 時 stderr 是空的）；突變 `wi-installed-not-asked`。

<a id="wi-4"></a>
**WI-4 決定性。** 同一組登記，在三個平台得到同樣的紀錄序列；不算 Logger 加的時間與上面「平台相關」的欄位（`registered_at` 只留檔名）。守法：`golden: WI-4: …`——測試把紀錄正規化成文字，和 `tests/common/world_inspection/golden_registry.txt` 比（差異直接可讀）；只比測試自己登記的東西：不含 Kernel 與編排層登記的紀錄，也不含會隨它們的數量變的 `id`、`n`、`records`，免得下層多登記一樣東西，這裡就跟著紅。

<a id="wi-5"></a>
**WI-5 完整性可判。** 每份快照從 `begin` 到 `end`，`n` 從 0 連續，`end` 的 `records` 等於筆數。守法：`contract: WI-5: …`；突變 `wi-records-undercount`。

<a id="wi-6"></a>
**WI-6 Data Contract。** 上表的 section、欄位與參照規則；有讀者之後改了就升 `contract`（`contract` 1 的形狀在本批合併前改過幾次——拿掉 `world` 快照與只剩一個值的 `kind`、改欄位名——那時還沒有讀者，所以不升）。`v8-arch-gyo2-typed-order-targets`（2026-12-05）只追加：`unresolved_order` 一個 section、`mount_order`／`set_order` 的 `target_set` 欄；Module 外沒有讀者（`git grep` 只找到本 Module 與它的測試），不升。守法：`contract: WI-6: …` 各案（每個 section 接到它的讀取、System 用 `seq` 參照、set 帶 schedule、extract 讀取帶來源、`world_options` 一筆只有 `dynamic_insert`）；突變 `wi-section-dropped`、`wi-owner-wrong-field`、`wi-system-referred-by-name`。

<a id="wi-7"></a>
**WI-7 送出的時機。** World 建好時送一份；之後只在 `FrozenRegistry::Version()` 和上一次真的送出的版本不同時再送；沒有送出（沒有 Logger、沒有輸出端收）不算送過。守法：`version: …` 兩案；突變 `wi-version-not-resent`、`wi-sent-when-not-sent`。

Module 只當通道：不排序、不判讀、不算 hash、沒有 UI。

**和 Bevy 的膠水**（設計審查 S2 補記；宣告第 4 節原寫「膠水 0」）：Module 裡有一層約 40 行的參照轉換（`Names`：六種 id 換成名字、System 名字經 `SystemNamed` 換成 `seq`），角色和 Bevy `ScheduleData::from_schedule` 的 key→index 轉換相同（`bevy_dev_tools/src/schedule_data/serde.rs:358-410`），方向相反。

## Replacement Criteria

- **RC-WI-1 要讀的東西不在公開讀取面上**：停，回 Kernel 補讀取（`FrozenRegistry`），不讀 private、不加 friend。
- **RC-WI-2 要 Log 以外的出口**（遠端查詢、行程內交出的資料值）：另開一批；Q1 定的是只用 Log（檔案、主控台由 Logging 的輸出端給）。
- **RC-WI-3 要改 Logging 的入口或紀錄的形**：停，那是 logging LG-1 的變更。
