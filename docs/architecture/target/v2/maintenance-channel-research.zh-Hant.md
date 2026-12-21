<!-- batch: v2-maintenance-channel-research -->
# 研究：Engine 要不要留「維修通道」（`v8-arch-gyo2-maintenance-channel-research`）

更新：2026-12-01（修訂 1）。Owner：Kernel（GYO2 主會話開出的研究卡）。**狀態：使用者已定 A'（第 8.1 節，HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`）；第 10 節是「維修通道 Module」新批宣告的材料。本卡不改程式。**

經過：
- 修訂 0（52722b06）：研究結論，列 A／B／C，推薦 A。
- **修訂 1（這一份）**：記下使用者的決定 A'（第 8.1 節）；新增第 10 節，對照 bevy_remote、bevy_dev_tools、flecs rest／stats 的通道形狀。

基準：`gyo2` 9ec65159。GYO 的檔名與行號照這一版。參考實作在 `~/Code/GitHome`：Bevy 6a911653f（0.20.0-dev）、flecs 09790b5f7、Unity Entities（`com.unity.entities` 鏡像）、Godot 94fc09c。參考實作的行號由四個偵察 agent（Opus／high）逐一打開確認，本卡再抽查每家 3～5 處；「沒有」的結論都附了搜尋式，並用已知會命中的地方確認搜尋有效。

根據：
- HANDOFF `v8-arch-gyo2-maintenance-channel-research`（使用者 2026-12-01）。原話：「這個問題開張研究卡來處理。我在想是否要留"維修通道"（就是這些hash），別家是如何做的。」
- HANDOFF `v8-arch-gyo2-kernel-relationship-q2`（使用者 2026-11-29）。原話：「我說說我的想法，這個東西是外部測試用的話，保存位置就應該和Engine 機制無關，如果什麼都要往Engine裡面塞，就會誕生一堆奇怪的只。如果是那種注入的測試點，其實加也可以，但是必須寫明，同時用Log帶出來，出口入口都是同樣的路徑，不要額外在Engine上開洞。」
- HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`（使用者 2026-12-01）：#402 Q1 選 A，`RegistryFingerprint` 從 Engine 拿掉，測試自己從 `FrozenRegistry` 的公開資訊計算。
- HANDOFF `v8-arch-gyo2-read-only-registry-view`（使用者 2026-11-17）：Kernel 交出唯讀、帶版本的登記表，修改只走 `Registrar`。比過「不交」，不交的缺點是「作者自寫的策略與工具看不到」。
- #402 宣告 `registry-fingerprint-declaration.zh-Hant.md`（`origin/claude/gyo2-registry-fingerprint`）第 3.4 節（四樣算不了）、第 7 節（放寬面）。

使用者的核心（動手前寫一句，每一項都拿來對照）：**只給外部測試用的東西，不放在 Engine 的機制裡；真的要測試點，寫明、用 Log 帶出、出入口同一路徑，不在 Engine 另外開洞。**

---

## 0. 結論先講

1. **四家的 runtime 核心都沒有「整份登記表的 hash」，也不出計畫報告。** 有整體 hash 或 dump 的地方都在 debug／tools build、Editor，或命令列工具裡（Godot `get_api_hash` 只在 `DEBUG_ENABLED` 下有值；Unity 的彙總 hash 在 Editor）。讀的人是 CI、快取、binding 產生器，不是 runtime API。
2. **四家都有的是「公開讀取面」，hash 和報告由工具自己算。** GYO 在 11-17 已經選了這個形（`-read-only-registry-view`，DI-KS 25）。所以「維修通道」不必另外做：通道就是 `FrozenRegistry`，hash 不屬於通道。#402 Q1 A 的前提不變。
3. **讀取面做得不完整，就會長出技術債，而且四家都有例子**：Unity 的 Editor 靠 `InternalsVisibleTo` 讀 internal；flecs 的 addon 讀 private 的 record；Bevy 的 hook 沒有 getter。GYO 現在的 `RegistryFingerprint` 也是同一型：它放在 Kernel 裡，讀的是 private 的 `RegistryData`。
4. **四樣裡有三樣是讀取面漏了，一樣不是**：
   - effect 的名字、具名元件集合的名單、配發器是哪個 Resource：這三樣的 id 已經出現在公開讀取面上（`SystemInfo::effects`、`AccessSet::setReads`、spawn 的 System 的 `access.writes`），可是沒有公開的對照表，讀得到 id 卻查不出它指的是什麼。補上公開讀取，是讓 `FrozenRegistry` 完整，不算替測試開洞。
   - owner 名單的順序：這份名單是編排層交給 Kernel 的輸入（spec C.2 第 1 點「有序清單，是資料」），每筆 `*Info` 也已經帶 owner 字串。Kernel 不必再交一次。
5. **推薦 A**（第 8 節）：通道＝讀取面；Kernel 不算 hash、不出報告（#402 照 Q1 A）；補三個唯讀讀取，owner 名單順序不補。

## 1. 題目（先用遊戲講）

一個遊戲啟動時，各 Module 把元件、System、schedule 登記進 Kernel，Kernel 凍結成一份登記表（`FrozenRegistry`）再排出 Plan。「維修通道」指的是：Engine 外面的人（測試、除錯工具、編輯器、作者自寫的檢查）要怎麼看到這份登記表的內容，又怎麼確認兩次啟動得到的是同一份。

有兩種形：
- **形 1：公開讀取面，讓工具自己算。** Engine 交出唯讀的資料，hash、報告、比對都由工具做。
- **形 2：Engine 直接提供 hash 或報告。** Engine 自己決定要算哪些欄位、用什麼格式，再交出結果。

GYO 現在兩種都有：DI-KS 25 的讀取面屬形 1，`RegistryFingerprint()`、`Plan::fingerprint`、`ExportPlans()` 屬形 2（後三樣 #402 Q1 已定拿掉）。

## 2. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的判斷 |
|---|---|---|---|
| P1 | Engine 只提供機制；只給外部測試用的東西不放進 Engine 機制 | 使用者（AGENTS §1-1；11-29 原話） | 形 2 不留在 Kernel |
| P2 | 測試點可以加，但要寫明、用 Log 帶出、出入口同一路徑 | 使用者（11-29 原話） | 第 7 節的對照 |
| P3 | Kernel 交出唯讀、帶版本的登記表，修改只走 `Registrar` | 使用者 11-17（`-read-only-registry-view`）；kernel 頁 DI-KS 25 | 「通道＝讀取面」已經定了，本卡不重新列為選項 |
| P4 | #402 Q1 選 A：hash 從 Engine 拿掉，測試自己從公開資訊算 | 使用者 12-01（`-registry-fingerprint-q1`） | 本卡不重新列「Kernel 留 hash」（B1、C 已在 11-29 排除） |
| P5 | Kernel 沒有 log 呼叫 | error-handling DI 2；守衛 K6（`tests/common/kernel/kernel_guard.py:52`、`:118-119`） | 要帶到 Log 時，由 Engine 外的 Module 讀了再寫，Kernel 不寫 |
| P6 | Engine 不承擔工具的職能 | 使用者（記憶 `engine-not-tool-duties`；AGENTS §1-7） | 報告、dump 屬工具，不屬 Engine |
| P7 | 不加防誤用的守衛，只守寫明的契約 | AGENTS §3 | 補讀取不配守衛 |

## 3. GYO 現況（讀程式）

### 3.1 讀取面（形 1）已經在

`FrozenRegistry`（`engine/ecs/kernel/include/engine/kernel/Registry.hpp:680` 起）公開：`Components()`、`Resources()`、`Messages()`（含讀者與寫者名單）、`Systems()`、`SystemNamed()`、`Plans()`、`PlanOf()`、`TieBreaks()`、`Hooks()`、`Events()`、`Observers()`、`InitialValues()`、`Schedules()`、`Sets()`、`OrderGraph()`、`SetMembers()`、`Version()`。World 用 `World::Types()`（`World.hpp:167`）交出同一份。每一種 `*Info` 都帶 `name` 與 `owner`（`Registry.hpp:519-641`）。

已經在讀它的正式程式：權威 Module 的 consistency fingerprint 全部用名字算，只讀公開讀取面（`engine/modules/authority/src/ServerAuthorityStrategy.cpp:259-284` 的 `AccessByName`、`:313-382`）。這就是「工具自己算」的形，GYO 自己已經有一個實例。

### 3.2 「用 Log 帶出」的路徑也已經在

Kernel 自己的診斷紀錄（`DroppedMessages`、`RejectedSpawn`）由 World 保管；Kernel 外的 `world_logging` Module 用 `TakeKernelDiagnostics` 取走，寫成 Logging 的紀錄（`engine/modules/world_logging/include/engine/world_logging/TakeKernelDiagnostics.hpp:8-12`）。Kernel 不呼叫 Log（P5），出口只有一條。登記表要帶到 Log 時，也可以走同樣的形：Engine 外的 Module 讀 `FrozenRegistry`，自己寫 Log。

### 3.3 形 2：Kernel 裡的 hash 與報告

`RegistryFingerprint()`、`Plan::fingerprint`、`ExportPlans()`。#402 宣告第 3.2 節的掃描結果：正式程式 0 個讀者，只有 Kernel 的測試讀。實作讀的是 private 的 `RegistryData`（`engine/ecs/kernel/src/Fingerprint.cpp:220-285`），這也是它「算得到、外部算不到」的原因。

### 3.4 四樣外部讀不到的東西

| 項目 | 存在哪裡 | 公開讀取面上看得到什麼 | 缺的是什麼 |
|---|---|---|---|
| owner 名單的順序 | `RegistryData::owners`（`detail/RegistryData.hpp:161`），照第一次 `Register` 的順序 | 每筆 `*Info` 的 `owner` 字串 | 名單本身與順序。名單是編排層給的（`Registry.hpp:186-189` 的註解：「the orchestration layer gives it」） |
| effect 的名字 | `RegistryData::effects`（`RegistryData.hpp:167`），`Registrar::Effect` 登記（`Registry.hpp:289`） | `SystemInfo::effects`，只有 id（`Registry.hpp:603`）；id 就是 `effects` 的位置（`engine/ecs/kernel/src/Registry.cpp:1030-1031`） | id 對名字的表。Kernel 自己的錯誤訊息都用名字（`Registry.cpp:500`、`:1036`），名字才是使用者認得的身分 |
| 具名元件集合的名單 | `RegistryData::namedSets`（`RegistryData.hpp:168`），`Registrar::NamedSet` 登記（`Registry.hpp:294`） | `AccessSet::setReads` 的 SetId（`Registry.hpp:502`）；`SetMembers(SetId)` 的成員（`:724`） | 一共有幾個集合、各叫什麼、誰登記的。拿到 SetId 能查成員，查不到名字 |
| 配發器是哪個 Resource | `RegistryData::allotter`（`RegistryData.hpp:185`），`Registrar::Allotter<T>` 宣告（`Registry.hpp:312`） | 會 spawn 的 System，`access.writes` 裡多一筆配發器的 Resource（`Registry.cpp:986-989`）；沒有 System spawn 時完全看不到 | 「這個 World 用的是哪個配發器」。配發器是作者選的規則（`entity_ids` Module 是預設，作者可以換；`engine/modules/entity_ids/include/engine/entity_ids/RangeAllotter.hpp:6-7`） |

## 4. 別家怎麼做

### 4.1 Bevy（主參考）

- **core 只有讀取面**：
  - `World::components()`（`bevy_ecs/src/world/mod.rs:259`）、`Components::iter_registered()`（`component/info.rs:689`）。
  - `Schedule::graph()`（`schedule/schedule.rs:677`）、`systems_with_access()`（`:754`），ScheduleGraph 的 `hierarchy()`、`dependency()`、`conflicting_systems()`（`:841`、`:849`、`:857`）。
  - `Schedules` 本身是 Resource（`:51`）；`AppTypeRegistry` 是 Resource（`bevy_ecs/src/reflect/mod.rs:36`）。
- **core 會產生的文字只有錯誤與 warning**：`ScheduleBuildSettings` 的 `LogLevel`（`schedule.rs:1880-1887`），warning 經 `log::warn!` 輸出（`:1717-1722`），error 回傳 `Result`，或在 `run` 時 panic（`:601-605`）。另有 `ScheduleBuilt` event 帶 build metadata（`:1982`）。bevy_ecs 直接依賴 `log`（`bevy_ecs/Cargo.toml:125`）。
- **報告、序列化、決定性都在 core 外**：
  - `bevy_dev_tools` 的 `ScheduleData::from_schedule` 只讀上面的公開 API（`bevy_dev_tools/src/schedule_data/serde.rs:358-520`）。
  - 為了比對，排序在工具端做：`sort_app_data`（`serde.rs:613-616`）的註解說，schedule 順序本來就不保證決定性，所以不在擷取時排序。
  - `SerializeSchedulesPlugin` 把 schedule 寫成 `app_data.ron`（`bevy_dev_tools/src/schedule_data/plugin.rs:121-131`）。
- **遠端與 UI 是可選的 crate／feature**：bevy_remote（BRP）是 feature，不在 default（`Cargo.toml:413`、`:139`），方法有 `world.list_components`、`registry.schema`、`schedule.graph` 等（`bevy_remote/src/builtin_methods.rs:47-119`）；bevy_inspector 是 UI（`bevy_inspector/src/lib.rs:1-8`）。
- **沒有整份 registry／schedule 的 hash**：在 `bevy_ecs`、`bevy_app`、`bevy_remote`、`bevy_dev_tools` 搜 `fingerprint|sha256|checksum|schedule_hash|registry_hash`，零命中。正例：`bevy_reflect/src/utility.rs:301`（單一值的 hasher）。
- **讀取面的缺口，Bevy 自己也承認是債**：hook 沒有 getter（`bevy_ecs/src/lifecycle.rs:153-158` 的欄位是 `pub(crate)`）；`ambiguous_with` 是私有（`schedule.rs:799-810`）；TODO 在 `bevy_remote/src/builtin_methods.rs:2082-2083`、`bevy_dev_tools/src/schedule_data/serde.rs:145`、`:555-557`。

### 4.2 flecs

- **core 的讀取面就是 world 本身**：component、system、module 都是 entity（`include/flecs.h:1613-1616`、`:1714-1720`、`:1856`），用 query 和名字、路徑 API 讀（`:3653`、`:3843`）。`ecs_get_world_info` 只有計數與時間（`:1527-1584`）。
- **其他都是可以編掉的 addon**（`FLECS_NO_<addon>`，`include/flecs.h:205-208`）：meta、json（`ecs_world_to_json` 建一條公開 query 再序列化，`src/addons/json/serialize_world.c:15-56`）、rest（HTTP＋JSON，`include/flecs/addons/rest.h:1-6`）、stats（`include/flecs/addons/stats.h:5-12`）、journal（預設關，`src/addons/journal.h:5-10`）。
- **沒有整個 world schema 的 hash**：`grep -rni "fingerprint|checksum|sha256|schema_hash|world_hash" include src` 零命中（本卡也重跑確認）。正例：`flecs_hash(` 命中 `src/private_api.h:163`，只用在名字索引。
- **addon 不只讀公開面**：REST 的 `components` 端點走 private 的 `FLECS_EACH_COMPONENT_RECORD`（`src/addons/rest.c:1826`）；`ecs_pipeline_stats_get` 讀 private 的 `pq->ops`（`src/addons/stats/stats.c:528`）。pipeline 的 ops 沒有公開讀取，只能經 stats addon 或 debug log 拿到。代價是：第三方工具做不到 addon 做得到的事。

### 4.3 Unity Entities

- **runtime 公開的讀取**：`World.All`（`Unity.Entities/World.cs:123`）、`TypeManager.AllTypes`／`GetAllTypes`（`Types/TypeManager.cs:758`、`:806`）、`TypeManager.GetSystemAttributes`（`Types/TypeManagerSystems.cs:1177`）、`ComponentSystemGroup.GetAllSystems`（`ComponentSystemGroup.cs:123-131`）、`EntityManager.Debug`（`EntityManager.cs:262`）。Journaling 也是公開的唯讀 API，只在 `UNITY_EDITOR || DEVELOPMENT_BUILD` 編入（`Journaling/EntitiesJournaling.cs:1`）。
- **Editor 靠特權**：`InternalsVisibleTo("Unity.Entities.Editor")`（`AssemblyInfo.cs:10`）。Systems window 讀 internal 的讀寫集合 `m_JobDependencyFor{Reading,Writing}Systems`（`SystemState.cs:82-83`）和 `m_MasterUpdateList`（`ComponentSystemGroup.cs:90`）。後者其實有公開的 `GetAllSystems()`，Editor 沒用。第三方只能借保留名 `Unity.Entities.RuntimeTools`～`RuntimeTools5` 進來（`AssemblyInfo.cs:42-48`，還要 `UNITY_ENTITIES_RUNTIME_TOOLING`）。
- **沒有整個 registry／world 的 hash**：只有每型別的 `StableTypeHash`（`TypeManager.cs:925-936`），給序列化（`Serialization/SerializeUtility.cs:1776`）與 profiler 用。最接近彙總 hash 的是 Editor 的 `"DOTSAllSystemsVersion"`（`Unity.Scenes.Editor/TypeDependencyCache.cs:282`），用途是讓 asset 重新匯入。全型別清單的文字報告也在 Editor 的 build 端（`Unity.Scenes.Editor/EntitySceneBuildUtility.cs:351-376`，寫到 `Logs/ExportedTypes.log`）。

### 4.4 Godot（非 ECS；ClassDB 當作它的登記表）

- **runtime 公開的讀取**：script 用的 `ClassDB` singleton，有 `get_class_list`、`class_get_method_list`、`class_get_property_list`、`class_get_api_type` 等（`core/core_bind.cpp:1871-1922`），回傳 Variant／Dictionary。Performance monitors 也是公開讀取（`main/performance.cpp:68-74`）。
- **整體 hash 只在 debug build**：`ClassDB::get_api_hash` 整個包在 `#ifdef DEBUG_ENABLED` 裡，不是 debug build 時回傳 0（`core/object/class_db.cpp:375-376`、`:478-481`）。沒有綁給 script。讀者是 `print_verbose`（`main/main.cpp:3955-3956`）、editor 的 doc cache 鍵（`editor/doc/editor_help.cpp:3029`），以及 mono 產生的 C# 常數。
- **API dump 只在 tools build＋命令列**：`extension_api_dump.cpp` 整檔包在 `TOOLS_ENABLED` 裡（`core/extension/extension_api_dump.cpp:42`），由 `--dump-extension-api` 寫出 JSON 後結束（`main/main.cpp:4335-4348`）。讀者是 godot-cpp 的 binding 產生器與 CI（`misc/scripts/validate_extension_api.sh:71-74`）。
- **runtime 長期留下的 hash 是逐 method 的查表鍵**，不是報告：`MethodBind::get_hash`（`core/object/method_bind.cpp:35-45`），GDExtension 載入時用 hash 找 bind（`core/extension/gdextension_interface.cpp:1633-1655`）。
- **debugger 協議是原始資料串流**：engine 送攤平的場景樹（`scene/debugger/scene_debugger.cpp:947-958`），editor 解析；整套只在 `DEBUG_ENABLED` 下啟動（`main/main.cpp:2291-2292`）。

## 5. 兩種形各是哪家；取的是能力還是技術債

| | 形 1：公開讀取面，工具自己算 | 形 2：Engine 給 hash／報告 |
|---|---|---|
| Bevy | core（components、schedule graph、access、`Schedules`、`AppTypeRegistry`） | core 沒有。報告在 `bevy_dev_tools`（工具 crate，只讀公開 API） |
| flecs | core（一切是 entity＋query） | core 沒有。stats、json、rest 是可以編掉的 addon，部分讀 private |
| Unity Entities | runtime 公開一部分；Editor 讀 internal | runtime 沒有。彙總 hash 與型別報告在 Editor／build |
| Godot | runtime（ClassDB singleton、Performance） | `get_api_hash` 只在 debug build；API dump 只在 tools build＋命令列 |
| GYO（現在） | DI-KS 25 的 `FrozenRegistry` | Kernel 裡的 `RegistryFingerprint`、`Plan::fingerprint`、`ExportPlans`（#402 Q1 A 拿掉） |

**能力**：
- 讀取面放在 core，報告與 hash 放在工具層，四家一致。這是能力：core 不必決定報告的格式與欄位，工具可以換、可以編掉，不用的 build 不付錢（Bevy 的 `dev` feature 註明不該在發佈版開，`Cargo.toml:158`；flecs FAQ 講「小 core＋按需 addon」，`docs/FAQ.md:117`、`:122`）。
- 有整體 hash 的地方（Godot 的 api hash、Unity 的 `DOTSAllSystemsVersion`），用途都是快取或 binding 的版本鍵，而且不在 release 的 runtime 裡。

**技術債**：
- 第一方工具需要的資料，讀取面沒交出來，工具就只好拿特權：Unity Editor 的 `InternalsVisibleTo`（17 個檔案）；flecs 的 addon 讀 private record；Bevy 的 hook 讀不到，只能經 archetype flag 間接看（`bevy_ecs/src/archetype.rs:677`）。
- 共同的後果：第三方做不到第一方做得到的事。
- GYO 的 `RegistryFingerprint` 是同一型的債：它要算進讀取面上沒有的東西，只能住在 Kernel 裡讀 private 的 `RegistryData`。Q1 A 把它搬出去以後，如果讀取面不補，同樣的債會以「測試算不進這四樣」的形式留下（#402 第 7 節 J1 的放寬面）。

## 6. 四樣：別家讀不讀得到；該不該公開

### 6.1 別家對照

| GYO 的項目 | Bevy | flecs | Unity Entities | Godot |
|---|---|---|---|---|
| owner 名單與順序 | 不公開。`plugin_registry`、`plugin_names` 是 `pub(crate)`（`bevy_app/src/sub_app.rs:70`、`:73`），只能依型別查（`is_plugin_added<T>`，`:409`）。bevy_ecs 不依賴 bevy_app，ECS 層不知道 plugin | 公開。module 是帶 `EcsModule` 的 entity，可以 query（`src/addons/module.c:190-226`）；順序只能從 entity id 推，不保證 | 沒有 owner 概念。要靠 C# reflection 從 `TypeInfo.Type`（`TypeManager.cs:1064`）查 assembly | 只公開 api 類別（`core/core_bind.cpp:1637`）；順序讀不到（`classes` 是 HashMap，`core/object/class_db.h:185`） |
| effect（不透明副作用類別）的名字 | 沒有這個概念。access 可以讀（`schedule/node.rs:62`），名字由工具經 `Components::get_name` 換算 | 沒有這個概念。system 的 query terms 與 `inout` 可以讀，term 是有名字的 entity（`include/flecs.h:849`、`:859-871`） | 沒有這個概念。排序屬性公開（`TypeManagerSystems.cs:1177`）；讀寫集合是 internal（`SystemState.cs:82-83`，Unity 的債） | 沒有這個概念。method flags 是整數，名字要對照全域常數 |
| 全部具名集合的名單 | 沒有具名集合。`Bundles::iter()` 可以列舉，但沒有名字（`bundle/info.rs:62-73`、`:420`） | 沒有專門概念；module、scope、prefab 都能用 query 列舉 | 沒有具名集合的登記（`ComponentTypeSet` 只是值型別，`Types/ComponentTypeSet.cs:29`） | 節點群組不能列舉（`group_map` 是 private，`scene/main/scene_tree.h:150`） |
| 配發器是誰 | 公開。`World::entity_allocator()`（`world/mod.rs:223`）、`entities()`（`:217`） | 部分公開。目前的 range 讀得到（`include/flecs/addons/entity_ranges.h:99`），全部 range 是 private | 不公開（`EntityComponentStore` 是 internal） | 只有一個全域配發者，只讀得到數量 |

### 6.2 判斷：本來就不該公開，還是讀取面漏了

判準：**這個概念在 GYO 是不是登記表的一種內容，而且它的 id 是否已經出現在公開讀取面上。** 是的話，只交 id 不交對照表，就是讀取面不完整。別家沒有這個概念，不構成「不該公開」的理由；要看的是別家對自己有的概念怎麼處理。

1. **effect 的名字：讀取面漏了。**
   - effect 是 GYO 自己的登記種類（spec C.1；`Registrar::Effect`，`Registry.hpp:287-289`）。其他登記種類都有一個列出名字與 owner 的入口（`Components()`、`Resources()`、`Events()`……），只有 effect 沒有。
   - `SystemInfo::effects` 已經公開了 id，可是沒有表能把 id 換成名字。除錯工具只能顯示「A 和 B 都宣告了 effect #3」，說不出 #3 是 `IO:file`。
   - 別家對照：自己有的、會影響排程的宣告，別家都讀得到名字（Bevy 的 access 加名字換算、flecs 的 term）；讀不到的地方，Unity 自己是靠 internal 補的。
2. **具名元件集合的名單：讀取面漏了。**
   - 同樣是 GYO 的登記種類（spec S13）。SetId 已經出現在 `AccessSet::setReads`，`SetMembers(SetId)` 也公開了，就是沒有「一共有哪些集合、各叫什麼、誰登記」。
   - 現況是查得到成員、查不到名字，比 effect 多公開一層，但仍然不完整。
3. **配發器是哪個 Resource：讀取面漏了。**
   - 配發器在 GYO 是作者選的規則（Engine 只給 `EntityAllotter` 這個機制，`entity_ids` Module 只是預設）。作者選了哪一條規則，屬於登記表的內容。
   - 現在只能從「會 spawn 的 System 多寫一個 Resource」間接推。沒有 System spawn 時完全看不到；除錯工具看到 `access.writes` 多一筆 `RangeAllotter`，也看不出原因。
   - 別家對照：Bevy 把配發器當 World 的內建欄位公開；flecs 公開目前的 range。
4. **owner 名單的順序：不是漏，不必補。**
   - 這份名單是編排層交給 Kernel 的輸入（spec C.2 第 1 點；`RegistrationOwner` 的註解，`Registry.hpp:186-189`）。誰在什麼順序呼叫 `Register`，呼叫的人本來就知道。
   - Kernel 只是存下來，用來印名字，以及當作 hash 的一個欄位。每筆 `*Info` 的 `owner` 字串都已經公開。
   - 別家對照：Bevy 的 ECS 層根本不知道 plugin，plugin 名單也不公開。這個方向和 Bevy 一致。
   - 測試要的話，用自己傳進去的 owner 順序就好。

**用處，照實寫**：三樣補上以後，GYO 的正式程式**現在沒有**讀者。權威 Module 的 consistency fingerprint 不需要（effect 與配發器對排程的影響已經反映在 Plan 與 `access` 裡，`ServerAuthorityStrategy.cpp:313-382`）。現在的讀者只有 #402 的測試側指紋（第 7 節的 J1 放寬面會縮小）。「除錯工具、編輯器會需要」是照別家第一方工具讀什麼推出來的，也和 11-17 選讀取面時寫的理由一致（「不交：作者自寫的策略與工具看不到」）；但 GYO 目前沒有這樣的工具。

## 7. 對照使用者 11-29 的原則（以推薦的 A 為準）

| 原則的一句 | A 怎麼對 |
|---|---|
| 「外部測試用的話，保存位置就應該和Engine 機制無關」 | hash 與報告搬到測試側（#402 Q1 A 照舊），Kernel 不留任何只給測試的計算或格式。補的三個讀取不是「給測試用」：它們是登記表的內容，資料本來就存在 `RegistryData`（第 3.4 節），讀者是任何拿到 `FrozenRegistry` 的人，測試只是其中之一 |
| 「如果什麼都要往Engine裡面塞，就會誕生一堆奇怪的只」 | 不塞計算、格式、版本號。Kernel 少掉約 330 行（#402 第 5.3 節），多出三個唯讀函式與兩個 `*Info`（估約 30 行，未實作） |
| 「注入的測試點，其實加也可以，但是必須寫明，同時用Log帶出來」 | A 不需要任何測試點。真的要把登記表帶到 Log，路徑已經在：Engine 外的 Module 讀 `FrozenRegistry`、自己寫 Log（第 3.2 節的 `world_logging` 同型），Kernel 不寫 Log（P5、K6 不動） |
| 「出口入口都是同樣的路徑」 | 讀取只有一個入口：`FrozenRegistry`（`World::Types()` 或 `Registry::Frozen()`）。遊戲、Module、工具、測試走同一條，沒有只給測試的入口 |
| 「不要額外在Engine上開洞」 | 「洞」指只給某個讀者、繞過機制的路。A 把現在唯一的洞拿掉：`RegistryFingerprint` 住在 Kernel 裡讀 private 資料，是 Unity `InternalsVisibleTo` 同型的特權讀取。補的讀取對所有人一樣，是補齊既有的契約（DI-KS 25 已寫「System（含 `effects`…）」），不是另開一條路 |

## 8. 選項（交使用者定）

已定、不再列為選項的：「Kernel 留 hash」（B1、C，11-29 排除；12-01 Q1 選 A）；「不交讀取面」（11-17 已選交出）。

### A. 通道＝讀取面，補三個讀取（推薦）

- Kernel 不算 hash、不出報告（#402 Q1 A 照舊）。
- `FrozenRegistry` 補三個唯讀讀取：effect 的名單（名字、owner）、具名元件集合的名單（名字、owner、成員）、配發器的 ResourceId（`std::optional`）。名字與形狀在實作時照現有的 `*Info` 寫法定。owner 名單順序不補（第 6.2 節第 4 點）。
- DI-KS 25 的清單補這三樣（草稿在實作卡寫，最終文字合併前核准）。
- hash、報告、dump 一律在 Engine 外：測試自己算（#402）；之後有除錯工具或編輯器時，由工具讀 `FrozenRegistry`。
- **好處**：讀取面完整，不再有「只交 id、不交對照表」的地方，和別家對自己有的概念的處理一致。#402 J1 的放寬面縮成只剩 owner 名單順序（每筆的 owner 字串照樣算進）。工具將來不需要特權。
- **代價**：Kernel 多三個公開函式，每一個都要有判定守著（DI-KS 25 類的案例，加少量突變）。現在沒有正式程式讀它們（第 6.2 節「用處」）。
- **對 #402**：Q1 的前提不變；Q2（三樣一起搬）不受影響。#402 宣告第 3.4 節末那句「本卡不為了測試去加這四個公開讀取：加了就是『為外部測試在 Engine 開洞』」要改寫，第 7 節 J1 的放寬面也要跟著改。主會話可以把補讀取併進 #402（同一條功能線，同一批檔案；記憶 `fewer-prs`），或另開一批放在 #402 之前。

### B. 只拿掉 hash，讀取面不補

- #402 照現在的宣告做，四樣維持不公開，放寬面照 #402 第 7 節由其他判定守。等真的有工具需要，再補讀取。
- **好處**：改動最小，Kernel 不多任何公開函式，#402 宣告不必改。
- **代價**：effect id、SetId、配發器的 ResourceId 繼續出現在公開讀取面上卻沒有對照表，讀取面持續不完整。這是 Unity Editor 走向 `InternalsVisibleTo` 的起點：第一個需要這些資料的工具來的時候，讀取面還是會補，或者會有人想在 Kernel 裡再開一個特權入口。記憶 `gyo2-mechanism-not-conservative` 提醒過：建機制這一輪留下的保守選項，之後常被上層蓋住，沒人回頭改。

### C. A，再加一個 Engine 外的「登記表報告」工具

- 在 A 之外，現在就做一個只讀 `FrozenRegistry` 的報告工具（像 `bevy_dev_tools` 的 `ScheduleData`、flecs 的 json addon、Godot 的 `--dump-extension-api`），把登記表寫成資料（例如 JSON）或經 Logging 寫 Log。#402 的測試側指紋也可以改用它。
- **好處**：「看登記表」有一個現成的去處，除錯不必每次自己寫。
- **代價**：現在沒有人讀這份報告。依 P6，它屬於工具，不能放進 Engine；要定位置（`tools/`，或編排層的 Module）和資料格式，等於多開一張卡。別家的這類工具，都是先有 inspector 或 BRP 這些使用者，才長出來的。

**推薦 A**：
- 方向 11-17 就定了（交出讀取面），本卡的發現是它還有三個漏。
- 補齊是照既有契約做完，Kernel 不多任何計算，對 11-29 原則逐條都合（第 7 節）。
- B 留下的不完整，正是別家技術債的起點。C 的報告工具現在沒有讀者，等有工具的需求再開。

### 8.1 使用者的決定：A'（2026-12-01）

出處：HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`（使用者在 side chat 審本文件第 7、8 節，轉主會話記錄）。

**原話**：side chat 列出 A／B／C 之後，使用者問「我想再一個東西，是我能不能把這個「維修通道」做成module？」。side chat 回答可以，給了 A'／A''／A''' 三個選項，使用者回「照建議。」

**決定 A'**：
1. 先照 A：`FrozenRegistry` 補三個唯讀讀取（effect 的名字、具名集合的名單、配發器綁哪個 Resource），owner 名單的順序不補，Kernel 不算 hash。這部分併進 #402（#402 的 Q2、Q3 解除暫停，照這個決定重看）。
2. 另開一批「維修通道 Module」，先寫宣告。它是作者自己選用的 Module，只讀 Kernel 的公開讀取面，把資料整理好後經 Log 等出口送出。UI、報告判讀、hash 計算都在 Engine 外：Module 只當通道，不承擔工具的職能。
3. 本文件補一節（第 10 節），當作新批宣告的材料。

**比過的**（HANDOFF 同列）：
- A'：採用（side chat 的推薦）。
- A''：只做 A，Module 記成待辦，等第一個讀者出現。
- A'''：A 和 Module 一起併進 #402。
- 原本的 B、C 被 A 系列取代。

**新批宣告要答的**（HANDOFF 同列）：
- 出口只用 Log，還是像 BRP 一樣可以遠端查詢（後者會碰到 net）。
- 只在 debug build 才有，還是用編譯期開關（參照 #403 Q-B3-2）。
- #402 的測試側指紋要不要改成經這個 Module 取資料。

## 9. 未確認與限制

- bevy-inspector-egui（生態套件）不在 `~/Code/GitHome`，沒讀；Bevy 部分以 repo 內的 `bevy_inspector`、`bevy_dev_tools`、`bevy_remote` 代替。`bevy_mod_debugdump`（schedule 的 dot 輸出）也不在 repo 內。
- Unity Entities 的 Editor 為什麼讀 internal，原始碼與文件裡都沒有寫理由。第 5 節「技術債」是從程式推的：有公開的替代品卻沒用（`GetAllSystems()`），第三方要借保留名才進得來。
- 補三個讀取的程式量（約 30 行）是估的，沒有實作。名字與形狀（例如具名元件集合和 `Sets()` 的 System 集合要怎麼分名字）留給實作卡，照命名規範自己判。
- 本卡沒有跑任何建置或測試，只讀原始碼。

## 10. 新批「維修通道 Module」的材料：別家的通道形狀

用途：給新批宣告當材料（第 8.1 節第 2、3 點）。這一節只整理別家的做法，不替新批做決定。

來源：兩個偵察 agent（Opus／high）讀了 Bevy 6a911653f 的 `crates/bevy_remote`、`crates/bevy_dev_tools`，以及 flecs 09790b5f7 的 `src/addons/rest.c`、`src/addons/http`、`src/addons/stats`。本卡對每一家抽查了 5～6 處行號。Bevy 的路徑相對於 `bevy/crates/`，flecs 的路徑相對於 flecs 的根目錄。

### 10.1 bevy_remote（BRP）

| 面向 | 內容 |
|---|---|
| 送出什麼 | 每個方法回傳一個 serde struct，序列化成 JSON。`schedule.graph` 回傳 dev_tools 的 `ScheduleData`（`bevy_remote/src/builtin_methods.rs:663`，序列化在 `:2094`）；`registry.schema` 回傳 JSON Schema（`BrpJsonSchemaResponse`，`:515-521`；`JsonSchemaBevyType`，`bevy_remote/src/schemas/json_schema.rs:361-397`）；`world.list_components` 回傳排序過的 `Vec<String>`（`builtin_methods.rs:583`、`:1600-1602`）；`world.summarize` 回傳 dev_tools 的 `WorldSummary`（`bevy_remote/src/inspection_methods.rs:195-198`）；`diagnostics.get` 回傳 `Vec<BrpDiagnostic>`（`builtin_methods.rs:627-646`）。外層是 JSON-RPC 2.0（`BrpRequest`，`bevy_remote/src/lib.rs:1464`；`BrpResponse`，`:1585`） |
| 出口 | 核心是行程內的 channel：`BrpSender`、`BrpReceiver` 是公開的 Resource（`lib.rs:1965`、`:1972`），容量 16（`:744`）。pull 模型：`process_remote_requests` 每幀在 `RemoteLast`（排在 `Last` 之後）清空信箱並執行（`:1986-2010`）。HTTP 是另一個 plugin（`RemoteHttpPlugin`），只是往同一個 channel 送（`bevy_remote/src/http.rs:240-241`），預設綁 127.0.0.1:15702（`:53`、`:61`）。`+watch` 方法每幀重跑，有變化才推（`lib.rs:2015-2025`），經 HTTP 時是 `text/event-stream`（`http.rs:382-386`） |
| 哪個 build 有 | 獨立的 crate。頂層 feature `bevy_remote`（`bevy/Cargo.toml:413`），不在 `default`（`:139`），也不在 `dev`（`:158-163`）。沒有 `cfg(debug_assertions)`，release 也能開。會強制開 `bevy_utils` 的 `debug` feature，讓名字是真名（`bevy_remote/Cargo.toml:56-57`） |
| 讀公開還是 private | 只讀公開 API：沒有 `unsafe`，沒用 bevy_ecs 的 `#[doc(hidden)]` 項目。但讀 graph 要 `&mut World`：schedule 有變動時先 `initialize`（`builtin_methods.rs:2044`、`:2061-2075`），正在執行的 schedule 讀不到（`:2054`） |
| 擴充 | 方法集合和傳輸分開。方法可以用 `RemotePlugin::with_method_*` 加入（`lib.rs:771-816`），執行期也能用 `RemoteMethods::insert` 加（`:1377-1394`）。handler 就是一個 system，簽章是 `In<Option<Value>> -> BrpResult` |
| 安全 | 只有一層：預設綁 127.0.0.1。沒有唯讀模式，也沒有認證（`bevy_remote/src/client.rs:17-18`）。client 可以改 ECS 裡的任何東西，所以處理請求時拿 World 的獨佔存取（`lib.rs:1984-1985`） |

### 10.2 bevy_dev_tools（`SerializeSchedulesPlugin`、`ScheduleData`、inspection）

| 面向 | 內容 |
|---|---|
| 送出什麼 | `AppData { schedules: Vec<ScheduleData> }`（`bevy_dev_tools/src/schedule_data/serde.rs:21`）。`ScheduleData`（`:102`）有 `name`、`systems`、`system_sets`、`hierarchy`、`dependency`、`components`、`conflicts`；`SystemData`（`:134`）有名字、exclusive、deferred、access。全部 derive serde（`:16-20`）。inspection 的 `WorldSummary` 有 entity、archetype、resource 的計數與每個 archetype 的摘要（`bevy_dev_tools/src/inspection/world_summary.rs:37-61`、`:98-110`） |
| 出口 | `SerializeSchedulesPlugin` 啟動時跑一次（`run_once`），寫成 RON 檔 `app_data.ron`（`bevy_dev_tools/src/schedule_data/plugin.rs:41-47`、`:83-87`），換行固定為 `\n`，讓各平台輸出相同（`:129-130`）。inspection 用回傳值（`world_summary.rs:153-155`），或用 `info!` 寫 log（`:229-239`）。沒有網路出口：要遠端時，由 BRP 拿同一個 struct 送出 |
| 哪個 build 有 | `schedule_data` 是 crate feature（`bevy_dev_tools/Cargo.toml:23`），不在 `dev` 裡。頂層的 `bevy_dev_tools` 在 `dev` 集合（`bevy/Cargo.toml:158-163`），`dev` 註明不該在發佈版開（`:158`） |
| 讀公開還是 private | 只讀公開 API（`schedule_data/serde.rs:358-520`）。名字正規化與排序在工具端做（`:587`、`:613-616`）。收集前要先 `initialize`（`plugin.rs:101-108`） |
| 擴充 | 可以直接呼叫 `AppData::from_schedules`／`ScheduleData::from_schedule`，自己決定出口（`plugin.rs:33-35`）；檔案路徑由一個 Resource 決定 |

### 10.3 flecs 的 http／json／rest

| 面向 | 內容 |
|---|---|
| 送出什麼 | JSON。大多數端點呼叫 json addon 的公開函式：`/entity` 用 `ecs_entity_to_json_buf`（`src/addons/rest.c:191-193`），`/query` 用 `ecs_iter_to_json_buf`（`:1092-1108`），`/world` 用 `ecs_world_to_json_buf`（`:242-244`），內部是「公開 query → iter → json」（`src/addons/json/serialize_world.c:15-56`）。`/stats/*`、`/components`、`/tables`、`/queries`、`/commands/*` 是 rest 自己手寫的 JSON（`rest.c:1294-1347`、`:1440-1504`、`:1817-1832`、`:2091-2100`） |
| 出口 | HTTP，pull 模型。對 `EcsWorld` set `EcsRest{port, ipaddr, readonly}` 時建立 server（`rest.c:2622-2651`），預設 port 27750。http 開兩條執行緒收送，請求只排進佇列（`include/flecs/addons/http.h:10-15`；`src/addons/http/http.c:1304-1309`）；實際處理在 `DequeueRest` system，跑在 `EcsPostFrame` 的主執行緒（`rest.c:2725-2731`）。另有行程內、不開 socket 的請求：`ecs_http_server_request`／`ecs_http_server_http_request`（`http.h:196-216`；`http.c:1399-1446`），wasm 版 explorer 走這一條（`src/addons/app.c:58-78`） |
| 哪個 build 有 | `FLECS_HTTP`、`FLECS_REST` 預設編入（`include/flecs.h:235`、`:246`），可以用 `FLECS_NO_REST` 排除（`include/flecs/private/addon_defines.h:105`）。**編入不等於啟用**：要 `ECS_IMPORT(world, FlecsRest)` 再 set `EcsRest`（`docs/FlecsRemoteApi.md:28-30`、`:40-44`）。沒有綁 debug build；http 的檔頭寫「intended to be used in a development environment」（`include/flecs/addons/http.h:17`） |
| 讀公開還是 private | 大量讀 private（`#include "../private_api.h"`）：component record（`rest.c:1614-1826`）、`world->store.tables`（`:2099`）、pipeline 的 ops（`:1480-1485`）、`world->on_commands`（`:2334-2335`）。只用公開 API 做不到的有兩項：命令流擷取（公開檔頭沒有 `on_commands`），以及 pipeline ops（`EcsPipeline` 的結構只在 private 的 `src/addons/pipeline/pipeline.h:22-40`） |
| 擴充 | 傳輸和格式分得乾淨：http 只認 `ecs_http_reply_action_t` callback，不知道 JSON 和 ECS（`include/flecs/addons/http.h:114-141`）。rest 的路由寫死在 `flecs_rest_reply`（`rest.c:2582-2583`），使用者不能加端點；要加就自己開一個 http server，或把資料放成帶 meta 反射的 component，讓通用的 `/entity`、`/query` 讀到 |
| 安全 | 有 readonly 模式：拒絕非 GET 與 `call/`，回 403（`rest.c:2443-2453`）。預設綁 0.0.0.0（`include/flecs/addons/rest.h:62`），CORS 全開（`http.c:710-714`），沒有認證。port 被占用時自動加一，最多十次（`http.c:1058-1064`） |

### 10.4 flecs 的 stats

| 面向 | 內容 |
|---|---|
| 送出什麼 | struct：`ecs_world_stats_t`、`ecs_pipeline_stats_t`、`ecs_system_stats_t`，每個指標保留 60 格的時間窗（`include/flecs/addons/stats.h:41-53`）；另有 `EcsWorldSummary`（計數加 build info，`:466-507`），用 meta 註冊反射（`src/addons/stats/world_summary.c:95-100`） |
| 出口 | 兩個出口：(1) 放成 `EcsWorld` 上的 component（`EcsWorldStats`、`EcsPipelineStats` 等，`stats.h:443-463`），等別人來讀（rest 的 `/stats/*` 就是讀這些）；(2) `ecs_world_stats_log` 逐項寫 `ecs_trace`（`src/addons/stats/stats.c:65-70`、`:698-710`），要使用者自己呼叫。收集是週期性的：`Monitor1s/1m/1h/1d/1w` 五個 system 跑在 `EcsPreFrame`（`src/addons/stats/monitor.c:211-256`），1s 每幀取樣，往上逐級 reduce |
| 哪個 build 有 | `FLECS_STATS` 預設編入（`include/flecs.h:256`），要 `ECS_IMPORT(world, FlecsStats)` 才啟用；沒有綁 debug build |
| 讀公開還是 private | 公開與 private 混用：`ecs_count_id` 是公開的（`stats.c:276-280`）；`world->event_id`、`world->type_info`、pipeline 的 `pq->ops`、全域計數是 private（`:250`、`:267-273`、`:528`、`:299-323`）。內部的 `ecs_stats_api_t` 不公開，不能擴充（`src/addons/stats/stats.h:32`） |
| 擴充 | 作者自訂的指標走另一個 addon：metrics（`ecs_metric_init`，值寫進 `EcsMetricValue` component，`include/flecs/addons/metrics.h:45-68`、`:148`） |

### 10.5 總表

| 通道 | 送出什麼 | 格式 | 出口 | 哪個 build 有 | 讀公開／private |
|---|---|---|---|---|---|
| bevy_remote（BRP） | 每個方法的 serde struct（schedule、registry schema、world 摘要、diagnostics） | JSON-RPC 2.0 | 行程內 channel，選配 HTTP；pull，`+watch` 逐幀推 | 可選 crate＋feature，不在 default／dev | 公開；讀 graph 要 `&mut World` |
| bevy_dev_tools | `AppData`／`ScheduleData`、`WorldSummary` | RON、Rust 值、文字 | 檔案（啟動一次）、回傳值、`info!` log | `dev` 集合；`schedule_data` 另開 feature | 公開 |
| flecs http＋json＋rest | entity、query、world、stats、tables、commands | JSON（一部分手寫） | HTTP pull，主執行緒處理；另有行程內請求 | 預設編入，要 import 才啟用；`FLECS_NO_REST` | 大量 private |
| flecs stats | world、pipeline、system 的統計 | struct／component；`ecs_trace` 文字 | component（pull）；log 手動呼叫 | 預設編入，要 import；`FLECS_NO_STATS` | 公開與 private 混用 |

### 10.6 給新批宣告的觀察（不是決定）

1. **共通的分層**：送出的資料（payload struct）、格式（serde／json addon）、出口（channel、HTTP、檔案、log）三件事各自分開。
   - Bevy 的 `ScheduleData` 同時給檔案出口和 BRP 用。
   - flecs 的 http 完全不知道 JSON 和 ECS。
   - 對 GYO 的意思：通道 Module 只負責「讀 `FrozenRegistry` → 整理成資料」，出口可以先只接 Log。之後要換出口或加出口，資料那一層不用動。
2. **只讀公開面做得到，Bevy 是證據**。flecs 的 rest／stats 讀 private，是本文件第 5 節講的技術債；因為 rest 讀了 private，一般使用者就沒辦法自己加端點，只能整個重開一個 server。
   - 對 GYO 的意思：#402 補的三個讀取（第 8.1 節第 1 點）是這個 Module 只讀公開面的前提。宣告時應逐項列出 Module 要讀什麼，確認每一項都在讀取面上；查到漏的，回到讀取面補，不要讓 Module 讀 private。
3. **讀的時機**：Bevy 讀 graph 前要先寫 World（`initialize`）；GYO 的 `FrozenRegistry` 本來就是唯讀的，不必寫。但它交出的 span 在下一次 `BuildPlans` 成功後就作廢（DI-KS 25）。通道 Module 要決定什麼時候讀、版本變了要不要再送一次，可以參照 `Version()`。Bevy 的做法是 observer 收 `ScheduleBuilt` 後快取（`bevy_remote/src/lib.rs:2041-2057`）。
4. **出口只用 Log，還是可以遠端查詢**（HANDOFF 列的第一題）：
   - 兩家的遠端出口（BRP 的 HTTP、flecs 的 rest）都是另一層，和資料層分開。BRP 沒有 HTTP 也能在行程內用，flecs 有行程內、不開 socket 的請求。
   - 兩家的遠端出口安全性都很薄：Bevy 只有綁 127.0.0.1；flecs 預設綁 0.0.0.0，沒有認證，只有 readonly 模式。
   - 對 GYO：遠端查詢會碰 net，也會碰「能不能改 World」。只用 Log 的話，可以照 GYO 已有的路走：Engine 外的 Module 讀、經 Logging 寫，和 `world_logging` 同型（第 3.2 節）。
5. **在哪個 build 才有**（HANDOFF 列的第二題）：
   - 兩家都不綁 debug build：Bevy 用 cargo feature，flecs 用編入加 import。
   - 兩家都是「編入不等於啟用」，作者要明確選用（Bevy 加 plugin；flecs import module）。GYO 的 Module 本來就是作者選用的，這一點天然相符。
   - 編譯期開關可以參照 #403 Q-B3-2 已定的「CMake 開關＋執行時選項」。
6. **#402 的測試側指紋要不要改經這個 Module 取資料**（HANDOFF 列的第三題）：Bevy 的前例是讀者共用同一個 payload struct（檔案出口與 BRP 都用 `ScheduleData`），測試在工具端排序後比對（`bevy_dev_tools/src/schedule_data/serde.rs:613-616`）。這一題的取捨（測試多依賴一個 Module，換來少寫一份讀取）留給新批宣告。
