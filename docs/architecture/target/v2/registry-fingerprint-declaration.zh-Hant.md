<!-- batch: v2-registry-fingerprint -->
# 事前宣告：`RegistryFingerprint()` 移出 Engine（`v8-arch-gyo2-registry-fingerprint`）

更新：2026-12-01（修訂 3）。Owner：Kernel（GYO2 主會話開出的任務卡）。**狀態：動工前核准（使用者 2026-12-01，HANDOFF `v8-arch-gyo2-registry-fingerprint-approved`；修訂 5，head `682c3cc5`）。實作第 0～4 步完成（dev_log [2026_12_01_gyo2_registry_fingerprint.zh-Hant.md](../../../dev_logs/2026_12_01_gyo2_registry_fingerprint.zh-Hant.md)）；L1 三平台通過（run 46615930578，`ac8fc6ed`）。等合併前核准。**

經過：
- 修訂 0（bd527be3）：照卡片寫，Q1 列 A／B1／B2／C 四個選項。
- 修訂 1（6d3c8c2d）：反映使用者對 Q1 的決定（side chat 轉主會話，gyo2 HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`）。B1、C 改標「11-29 已排除」；依 A 改寫第 1、5、6、13 節；Q2、Q3 重看後標成已被涵蓋、附出處。
- 修訂 2（53df407d）：主會話補正（使用者另開維修通道研究卡，HANDOFF `v8-arch-gyo2-maintenance-channel-research`；研究結論可能改變 Q1／Q2 的前提）。撤回修訂 1「Q2、Q3 已被涵蓋」的判斷，改標「暫停，等研究卡」；side chat 提出的疑點寫進第 3.4 節當待研究的題目，不下結論；第 12、13.2 節裡「不加公開讀取」改成等研究卡。Q1＝A 不變。
- 修訂 3（bdd3cb33）：反映 #405 研究卡的結論，使用者選 A'（主會話轉來，HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`）。併進本批的：`FrozenRegistry` 補三個唯讀讀取（effect 的名單、具名元件集合的名單、配發器綁哪個 Resource）；owner 名單順序不補；Kernel 不算 hash（Q1＝A 照舊）。「維修通道 Module」另開一批，不在本批。改寫第 1、3.4、5、7、8、9、10、12、13 節；Q2、Q3 解除暫停，照 A' 標成已涵蓋。
- 修訂 4（未推送；內容併入修訂 5）：反映 #407（維修通道 Module 宣告）第 12.1 節的 Q5、Q6，使用者「3、5 照推薦」（主會話轉來，HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`）。Q5：`Plan::declaredEdges`、`DeclaredEdge`、`NonDataflowEdges*` 判為 Scheduler 的內部，從 Kernel 拿掉（第 5.5 節）。Q6：`FrozenRegistry` 再補 `Relationships()`（第 5.6 節；A' 原定三個讀取，多一個經使用者同意）。更正修訂 3 第 5.4 節的錯：`Effects()` 含 Kernel 的 `Diagnostics`（EffectId 0）。改第 1、5、7、8、9、10、12、13 節，估時改成約 5.5 小時；敵對式檢查（Opus／high，脈絡分離）的處理在第 15 節（修訂 5）。
- **修訂 5（這一份）**：反映敵對式檢查（Opus／high，脈絡分離；blocker 0、should 5、nit 13）。should 全部採用、nit 採用 12 條、1 條轉主會話；對照在第 15 節。

基準：`gyo2` 38ffcb20。本稿所有檔名與行號照這一版；掃描一律用 `git grep`（不用 BSD `grep -P`），每次掃描都先用已知會命中的檔案確認掃描有效。

根據：
- HANDOFF `v8-arch-gyo2-kernel-relationship-q2`（使用者 2026-11-29，side chat 轉主會話）。#387 Q2 選 B（`RegistryFingerprint()` 不收關係表），同列末留下待查：現有的 `RegistryFingerprint()` 要不要移出 Engine。
- 使用者原話（同列）：「我說說我的想法，這個東西是外部測試用的話，保存位置就應該和Engine 機制無關，如果什麼都要往Engine裡面塞，就會誕生一堆奇怪的只。如果是那種注入的測試點，其實加也可以，但是必須寫明，同時用Log帶出來，出口入口都是同樣的路徑，不要額外在Engine上開洞。」
- HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`（使用者 2026-12-01，side chat 轉主會話）。原話：先是「？？？？這個不是訂過嗎？」（side chat 查了 `-kernel-relationship-q2`，確認方向 11-29 已定，剩下只是做法 1 還是做法 2），接著「選 A」。決定：`RegistryFingerprint` 從 Engine 拿掉，由測試自己從 `FrozenRegistry` 的公開資訊計算（做法 1）。比過的只有 A 與 B2；B1、C 在 11-29 已被使用者的原則排除。
- HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`（使用者 2026-12-01，side chat 轉主會話；審 #405 研究文件 `maintenance-channel-research.zh-Hant.md` 第 7、8 節）。原話：side chat 呈 A／B／C 後問「我想再一個東西，是我能不能把這個「維修通道」做成module？」；side chat 給 A'／A''／A''' 後：「照建議。」決定 A'：(1) 照研究的 A——`FrozenRegistry` 補三個唯讀讀取，owner 名單順序不補，Kernel 不算 hash，併進 #402；(2) 另開一批「維修通道 Module」（作者選用、只讀公開讀取面、經 Log 等出口送出），不在本批。
- HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`（使用者 2026-12-01，主會話）。原話：「3、5 照推薦」。#407 宣告 `world-inspection-declaration.zh-Hant.md` 第 12.1 節六題照推薦；其中併進本批的兩題：Q5 `Plan::declaredEdges`、`NonDataflowEdges*` 判為 Scheduler 的內部、從 Kernel 拿掉；Q6 補 `Relationships()` 公開讀取（A' 原只定三個讀取，多一個經使用者點頭）。同列 Q3：本批的測試側指紋不改經 #407 的 Module 取資料（Kernel 的測試不依賴上層 Module）。
- HANDOFF `v8-arch-gyo2-net-relationship-qb`：關係的宣告收進 net 的協議雜湊（握手的結構校驗）。那是 net 的 `NetRegistry::Hash()`，和本卡無關（第 3.3 節確認沒有重用）。

使用者的核心（動手前寫一句，每一項都拿來對照）：**只給外部測試用的東西，不放在 Engine 的機制裡；真的要測試點，寫明、用 Log 帶出、出入口同一路徑，不在 Engine 另外開洞。**

---

## 1. 這一批做什麼（先用遊戲講）

一個遊戲啟動時，Kernel 把所有 Module 登記的元件、System、schedule 凍結成一份 Registry，再排出每張 schedule 的 Plan。現在 Kernel 還多做一件事：把整份 Registry 算成一個 SHA-256（`RegistryFingerprint()`），也把每張 Plan 各算一個（`Plan::fingerprint`），另外能印出一份 Plan 的文字報告（`ExportPlans()`）。

遊戲本身、權威、網路都不讀這三樣。兩端握手比的是權威 Module 的 consistency fingerprint 和 net 的協議雜湊，都是自己算的。讀這三樣的只有 Kernel 自己的測試：拿它當「整份 Registry 是不是一模一樣」的比對工具，檢查 id 不受連結順序影響、Plan 不受內部容器順序影響、三個平台算出同一個值。

方向 11-29 已經定了（`-kernel-relationship-q2`：只給外部測試用的東西不放在 Engine 機制裡），做法 12-01 定為 A（`-registry-fingerprint-q1`）：這個比對工具從 Kernel 的公開介面拿掉，搬到測試那一側，由測試自己從 Registry 公開的資訊算。12-01 維修通道研究卡的結論 A'（`-maintenance-channel-a-prime`）再加一件：測試自己算時有三樣 id 已經公開、卻沒有對照表（effect 的名字、具名元件集合的名單、配發器是哪個 Resource），這是 `FrozenRegistry` 的讀取面漏了，本批一起補上。同日 #407 的 Q5、Q6（`-world-inspection-q1-q6`）再加兩件：Plan 上只給已退場的遷移計畫量測用的 `declaredEdges` 與資料流分類拿掉；關係表也補一個讀取。本稿寫的是怎麼搬、補哪四個讀取、拿掉什麼、哪些判定跟著變。

## 2. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的決定 |
|---|---|---|---|
| P1 | Engine 只提供機制；只給外部測試用的東西不放進 Engine 機制 | 使用者（AGENTS §1-1；上面的原話） | 選項 A 的方向 |
| P2 | 注入的測試點可以加，但要寫明、用 Log 帶出、出入口同一路徑 | 使用者（原話） | 做法 2（B2）的形；12-01 未選 |
| P3 | Kernel 沒有 log 呼叫 | error-handling DI 2；error levels D1（使用者核准）；守衛 `tests/common/kernel/kernel_guard.py:52-54`（K6）、`:118-119` | 選項 B2 不可行（第 5.2 節） |
| P4 | Engine 的錯誤路徑不寫 stderr | error levels D1、D2；`tests/common/support/SilentProbe.cmake`；`tests/common/kernel/silent_cases.txt` | 選項 B2 會打破 `kernel.el-silent` |
| P5 | 不加防誤用的守衛，只守寫明的契約 | 使用者（AGENTS §3） | 本卡不把 `RegistryFingerprint` 加進 K9 的名單（第 9.2 節） |
| P6 | 兩端「是不是同一份模擬」的比對屬權威 Module（consistency fingerprint，DI-A 5）；型別結構的握手校驗屬 net（協議雜湊） | `v8-arch-gyo2-authority-rollback` 第 6 步（C 指紋搬走）；`-net-relationship-qb` | Registry 指紋原本的第二個用途（spec C.2 第 5 點「兩端比對」，H-4）已經不在它身上 |
| P7 | 決定性（R-1、D-1、DI-KS 3、4、26）是 Kernel 的契約，要繼續有判定守著 | spec `docs/architecture/plans/kernel/spec.zh-Hant.md:403`、`:512`；kernel 頁 DI-KS 3 | 搬出後同一批測試照樣守（第 7 節） |
| P8 | `FrozenRegistry` 是唯讀、帶版本的公開登記表 | kernel 頁 DI-KS 25 | 測試自己算時只讀它 |
| P9 | `FrozenRegistry` 的讀取面要完整：id 已公開的登記種類要有對照表；owner 名單順序不補；Kernel 不算 hash | 使用者 2026-12-01（A'，HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`） | 第 5.4 節的三個讀取；Q2 取 (b) |
| P10 | Plan 上的 `declaredEdges` 與資料流分類是 Scheduler 的內部；關係表也是登記表的內容，要有讀取 | 使用者 2026-12-01（#407 Q5、Q6，HANDOFF `v8-arch-gyo2-world-inspection-q1-q6`） | 第 5.5、5.6 節 |

## 3. 現況（讀程式與 git）

### 3.1 Kernel 裡的定義

| 東西 | 位置 |
|---|---|
| `FrozenRegistry::RegistryFingerprint()` 宣告 | `engine/ecs/kernel/include/engine/kernel/Registry.hpp:726-728` |
| `FrozenRegistry::ExportPlans()` 宣告 | `Registry.hpp:730-731` |
| `Detail::RegistryFingerprintOf`、`Detail::PlanFingerprintOf` 宣告 | `engine/ecs/kernel/include/engine/kernel/detail/RegistryData.hpp:261-262` |
| `RegistryFingerprint()` 定義（轉呼叫） | `engine/ecs/kernel/src/Registry.cpp:706-708` |
| 每次 `BuildPlans` 成功後算 Plan 指紋 | `Registry.cpp:1313-1315` |
| `Plan::fingerprint` 欄位 | `engine/ecs/kernel/include/engine/kernel/Plan.hpp:72` |
| `struct Fingerprint`（版本＋SHA-256） | `Plan.hpp:24`（`World::Summary` 與權威也用，留下） |
| 三者的實作 | `engine/ecs/kernel/src/Fingerprint.cpp`（327 行）：格式常數 `:72`、`:87`；`PlanFingerprintOf` `:213-218`；`RegistryFingerprintOf` `:220-285`；`ExportPlans` `:289-325`（第 `:292` 行把 Registry 指紋印進報告）；只給報告用的 `Percent` `:204-209` |

### 3.2 誰呼叫（2026-12-01，`git grep` 在 38ffcb20）

掃描：`git grep -n RegistryFingerprint` 全 repo 64 行。正例：`engine/ecs/kernel/src/Registry.cpp` 命中 2 行（確認掃描有效）。

| 範圍 | `RegistryFingerprint` | `Plan::fingerprint` | `ExportPlans` |
|---|---|---|---|
| 正式程式（`engine/`，Kernel 自己除外；`games/`；`tools/`） | **0** | **0** | **0**（`tests/common/orchestration/orchestration_guard.py:37` 的 O3 還**禁止** `engine/orchestration/` 呼叫它，`orchestration_guard.py:9-11`） |
| CI（`.github/`） | 0 | 0 | 0 |
| Kernel 的測試 | 11 個檔，36 行 | 4 個檔 | 3 個檔 |
| 其他測試目錄 | 0 | 0 | 0 |
| 文件 | kernel 突變清單、HANDOFF、幾份宣告與報告（第 9.3 節列） | | |

「正式程式 0」的掃描：`git grep -n -i "RegistryFingerprint\|registry fingerprint\|ExportPlans" -- ':!docs' ':!engine' ':!tests'` → 沒有命中（rc=1，不是錯誤）；`engine/` 裡只有 Kernel 自己的四個檔。`git grep -n -E "PlanOf\([^)]*\)->fingerprint|plan\.fingerprint|\.fingerprint\.Text|ExportPlans" -- tests games engine/modules engine/orchestration tools ':!tests/common/kernel'` → 只有 orchestration 守衛那兩處（正例：`tests/common/kernel/SchedulerTests.cpp` 命中 4 行）。

#387 宣告第 3 節寫「只命中 `Registry.hpp:697`、`Registry.cpp:656`」；照 38ffcb20 已變成 `Registry.hpp:728`、`Registry.cpp:706`（#387 合併後行號位移），結論相同。

測試的使用點（24 處；R＝`RegistryFingerprint`，P＝`Plan::fingerprint`，E＝`ExportPlans`）：

| 檔案 | 案例（行） | 用到 | 守的是什麼 |
|---|---|---|---|
| `RegistryTests.cpp` | J-18 ids follow the plugin order（43）；swapping two plugins（68）；two Finishes give the same fingerprint（94） | R | R-1：id 由登記順序決定；跨平台 golden `kJ18RegistryGolden`；J-18 的案例在反序連結的執行檔也跑一次（`tests/common/kernel/CMakeLists.txt:52-55`、`:93` 的 `kernel.J-18_link_order`），比同一個 golden |
| `RegistryTests.cpp` | sees threadBound（123）；sees annotatedWrites（132） | R | 指紋本身涵蓋這兩個欄位 |
| `SchedulerTests.cpp` | J-20 built the same twice and with shuffled internal containers; golden fingerprints（154） | P、R | D-1：Plan 唯一（`SchedulerShuffleProbe` 打亂內部容器）；三份 golden（`:136-143`） |
| `SchedulerTests.cpp` | Plan export: 5 edges, 2 without dataflow, prints 40%（628） | E | 報告的文字與百分比 |
| `CoverageTests.cpp` | J-18 sees every field（253） | R | 指紋本身涵蓋改名、加 System、hook 的存取 |
| `CoverageTests.cpp` | Plan export: a deferred write and a With are not dataflow（296） | E | 報告的文字 |
| `HookFlushTests.cpp` | J-54 the limit is in the Plan fingerprints; versions（509）；fixed values（918） | P、R、E | `hookRoundLimit` 進 Plan 指紋；golden；報告裡上限那一行的位置 |
| `InitialValueTests.cpp` | a declaration changes the Registry fingerprint（583）；tells which component（635）；golden（650） | R | `InitialValue` 進指紋；(request, target) 排序的平手（635 的等號殺 `rs-iv-fb5-sort-tiebreak-dropped`，那一隻改的是 `Registry.cpp`） |
| `MessageCursorTests.cpp` | a message type's capacity changes the fingerprint（519） | R | 指紋本身涵蓋 capacity |
| `ObserverTests.cpp` | an observer changes the fingerprint（835）；event types and observer access（932） | R | 指紋本身涵蓋 observer 與事件型別 |
| `RegistrationRoundTests.cpp` | DI-KS 4（239）；DI-KS 26 nothing registered（283）；DI-KS 3 a second round（294） | P／R／P | 失敗的一輪不改 Plan；空的 `BuildPlans` 不改 Registry；第二輪不動別的 schedule 的 Plan |
| `SpawnRejectTests.cpp` | J-55 the fingerprint versions（805） | P、R | 兩個格式常數 |
| `ConditionValueTests.cpp` | `FingerprintOf`（52）＋ DI-KS 1 a condition's value is in the fingerprints（92） | R | 條件的值進 `ConditionRef::Identity()` |
| `FinishRecord.cpp` | `main()`（77） | R | BU-3 量測：10 次建 Plan 指紋不變、印出指紋 |

### 3.3 其他模組的指紋有沒有重用它

| 指紋 | 位置 | 重用 Kernel 的 Registry／Plan 指紋？ |
|---|---|---|
| 權威的 consistency fingerprint | `engine/modules/authority/src/ServerAuthorityStrategy.cpp:287` 起；`Consistency.cpp:123` | **否**。自己用名字（不用 Kernel id）把決策資料、System 的存取與掛載、Plan 的步驟、hook、observer、`InitialValue` 算進去（`:361-382` 自己走 `registry.Plans()` 的 `steps`，不讀 `plan.fingerprint`）。只共用 `Kernel::Fingerprint` 這個型別 |
| net 的協議雜湊 | `engine/modules/net/src/NetModule.cpp:34`（`link.registry->Hash()`）；比對在 `Handshake.cpp:33` | **否**。算的是 `NetRegistry` |
| net 帶的指紋 | `NetModule.cpp:296-298` | 帶的是權威的 consistency fingerprint，不是 Registry 指紋 |
| `World::Summary` | `engine/ecs/kernel/src/World.cpp:1607`、`:1655` | **否**。World 的值的摘要；只共用 `Fingerprint` 型別 |

### 3.4 `FrozenRegistry` 公開的讀取面夠不夠測試自己算

`RegistryFingerprintOf` 讀的東西（`Fingerprint.cpp:220-285`）對照公開的讀取（`Registry.hpp:703-724` 與各 `*Info`，`:519-641`）：

| 指紋讀的 | 公開能讀到？ |
|---|---|
| 元件（name、size、align）、Resource（再加 threadBound）、訊息（name、capacity） | 能：`Components()`、`Resources()`、`Messages()` |
| schedule 的選項、set（名字、before／after、條件的 identity） | 能：`Schedules()`、`Sets()` |
| System（名字、effects 的 id、掛載的每個欄位、存取集合）；墓碑不算 | 能：`Systems()`（含 `removed`） |
| hook、事件型別、observer（含 owner）、`InitialValue` | 能：`Hooks()`、`Events()`、`Observers()`、`InitialValues()` |
| Plan（步驟、上限、名字） | 能：`Plans()` |
| owner 名單（照第一次 `Register` 的順序） | **不能**直接讀名單；但每個 `*Info` 都帶 `owner` 字串 |
| effect 的名字 | **不能**（`SystemInfo::effects` 只有 id） |
| 具名的元件集合（名字、成員） | 部分：`SetMembers(SetId)` 能讀成員，沒有列出全部集合的入口；被讀到的集合可以從存取集合的 `setReads` 找到 |
| 配發器（哪一個 Resource） | **不能** |

照現在的讀取面，測試自己算時這四樣算不進去。

**結論（HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`；依據 #405 `maintenance-channel-research.zh-Hant.md` 第 6.2、7、8 節）**：
- **effect 的名字、具名元件集合的名單、配發器是哪個 Resource：讀取面漏了，本批補上（第 5.4 節）。** 三樣都是 GYO 自己的登記種類，id 已經出現在公開讀取面（`SystemInfo::effects`、`AccessSet::setReads` 與 `SetMembers(SetId)`、`access.writes` 裡的配發器 Resource），只是沒有對照表。補上是讓 `FrozenRegistry`（DI-KS 25 的唯讀登記表）完整，讀者是任何拿到 `FrozenRegistry` 的人——遊戲、Module、之後的工具、測試走同一個入口——不是只給測試的口。
- **owner 名單的順序：不補。** 它是編排層交給 Kernel 的輸入（誰照什麼順序呼叫 `Register`，呼叫的人本來就知道），每筆 `*Info` 已經帶 `owner` 字串；Bevy 的 ECS 層也不公開 plugin 名單（研究第 6.1 節）。
- 修訂 0 寫的「本卡不為了測試去加這四個公開讀取：加了就是『為外部測試在 Engine 開洞』」**改寫**：把兩件事混在一起了。「洞」是只給某個讀者、繞過機制的路，現在唯一的洞正是住在 Kernel 裡讀 private `RegistryData` 的 `RegistryFingerprint`（研究第 5、7 節：和 Unity `InternalsVisibleTo` 同型的特權讀取）；補齊對所有人一樣的讀取面不是開洞。
- 補上之後，測試側的指紋只剩 owner 名單的順序算不進（第 7 節 J1）。

## 4. 參考實作的對照（`~/Code/GitHome`）

| 家 | 有沒有「整份 Registry／Schedule 的 hash」 | 證據 |
|---|---|---|
| Bevy（`bevy_ecs`） | 沒有。測試直接跑 schedule、讀結果比對順序 | `git grep`／`grep -rln -i fingerprint bevy/crates/bevy_ecs/src` 沒有命中（正例：`fn hash` 命中 `intern.rs:84`、`name.rs:214`）；順序測試 `bevy/crates/bevy_ecs/src/schedule/mod.rs:199-235`（`order_systems`：跑完讀 `SystemOrder` 比 `vec![1, u32::MAX, 0]`）；公開的內省 `schedule.rs:677`（`graph()`）、`:732`（`systems()`）、`world/mod.rs:259`（`components()`） |
| flecs | 沒有 | `grep -rn -i fingerprint flecs/src flecs/include` 沒有命中；`flecs_hash`（`src/private_api.h:163`）只用在名字的雜湊表（`src/entity_name.c:472`） |
| Unity Entities | 只有每個型別的 `StableTypeHash`，給序列化用 | `com.unity.entities/Unity.Entities/Types/TypeManager.cs:92`、`:101`；讀存檔時用它找回型別：`Serialization/DotsSerialization.cs:292`、`:1014` |
| bevy_replicon | 網路層握手的 `ProtocolHash` | `bevy_replicon/src/shared/protocol.rs:162`；client 送 `src/client.rs:246`，server 比 `src/server.rs:270-273` |
| Unity Netcode | 網路層的元件集合 hash | `com.unity.netcode/Runtime/Snapshot/GhostCollectionSystem.cs:139`（`CalculateComponentCollectionHash`）；不合時斷線 `:720`（`BadProtocolVersion`） |

結論：ECS 核心（Bevy、flecs、Unity Entities）都**不**提供整份 Registry 的 hash；有這類 hash 的都在網路層的握手，GYO 對應的是權威的 consistency fingerprint 與 net 的協議雜湊（已經在各自的 Module）。Bevy 驗決定性的方法是測試自己從公開 API 讀結果比對，這正是選項 A。

## 5. 做法

### 5.0 Q1 已定：A（做法 1）

使用者 2026-12-01 選 A（HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`；原話見開頭「根據」）。依據是 11-29 的原話「外部測試用的話，保存位置就應該和Engine 機制無關…不要額外在Engine上開洞」（`-kernel-relationship-q2`）。比過的只有 A（做法 1）與 B2（做法 2，第 5.2 節）。

修訂 0 另列的兩個不再是選項：
- **B1**（留在 Kernel、改成寫明的 test seam、不經 Log）：11-29 已排除。原話要的是「不在 Engine 上開洞」，測試點要「用 Log 帶出」；B1 兩樣都不合。出處：`-kernel-relationship-q2`、`-registry-fingerprint-q1`（比過的欄）。
- **C**（維持現狀）：11-29 已排除。方向在那天就定了（「保存位置就應該和Engine 機制無關」）。出處同上。

### 5.1 A：測試自己算，Engine 拿掉（已定）

做法：
1. 測試那一側加一個只有標頭的檔案 `tests/common/kernel/RegistryFingerprint.hpp`，提供 `RegistryFingerprintOf(const FrozenRegistry&)`，只讀 `FrozenRegistry` 的公開資訊（含第 5.4 節補的三個讀取），用 `Engine::Base::Sha256`（`GYO::Kernel` 已經 `PUBLIC` 連 `GYO::Base`，`engine/ecs/kernel/CMakeLists.txt:25`）。回傳 64 位十六進位字串，不帶格式版本（只在同一個 commit 裡和 golden 比，版本沒有讀者）。
2. Kernel 拿掉第 3.1 節的三樣（範圍見下面的 Q2）。`struct Fingerprint` 留下（`World::Summary`、權威用）。
3. 測試的呼叫點從 `x.registry->Frozen().RegistryFingerprint()` 改成 `RegistryFingerprintOf(x.registry->Frozen())`；案例名字不改，所以 ctest 的名字（`J-18:*`、`J-20:*` 等）不變。golden 重取一次（判定的變更見第 7 節）。

**Q2（範圍）：已被 A' 涵蓋，取 (b) 三樣一起搬。** 出處：HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime` 第 (1) 點「Kernel 不算 hash」；#405 `maintenance-channel-research.zh-Hant.md` 第 8 節 A 的第 1、4 點（「Kernel 不算 hash、不出報告」「hash、報告、dump 一律在 Engine 外」）與同節「對 #402：…Q2（三樣一起搬）不受影響」。`Plan::fingerprint` 是 hash，直接落在 A' 第 (1) 點「Kernel 不算 hash」。`ExportPlans()` 是報告：HANDOFF 三列只寫了「不算 hash」，「報告也在 Engine 外」的依據是 #405 研究第 8 節 A 第 4 點，不在使用者的決定列裡；報告也可以只拿掉指紋那兩行、其他留下。所以本稿取 (b)，但把「`ExportPlans()` 整個拿掉（連同 O3 那一項、J5、4 隻報告突變）」列成動工前核准的**明確一項**（第 13.1 節），讓核准涵蓋它，不只靠「已涵蓋」。三者也綁在一起：Registry 指紋把每張 Plan 的指紋文字算進去（`Fingerprint.cpp:283`），報告把 Registry 指紋印進去（`:292`）。

`Plan::declaredEdges` 與資料流分類：#407 Q5 定為併進本批、從 Kernel 拿掉（第 5.5 節）。

### 5.2 B2（做法 2）：比過、未選

照原話字面，Kernel 在 `BuildPlans` 成功時用 `Base::Log` 印指紋，測試裝 `SetLogHandler` 讀。出口（Log）與入口（測試讀 Log 的方式）就是所有 Engine 日誌的同一條路。未選的理由（記錄用）：
- 要推翻已核准的決定：Kernel 沒有 log 呼叫是 error-handling DI 2，守衛 K6（`kernel_guard.py:52-54`、`:118-119`）連 `engine/base/Log.hpp` 的 include 都擋。
- 會打破 `kernel.el-silent`：預設的 handler 不分級別、每一行都寫 stderr（`engine/core/base/include/engine/base/Log.hpp` 的 `DefaultLogHandler`），而 `silent_cases.txt` 的案例都會建 Plan。
- 每一次 `BuildPlans`（含動態插入的之後一輪）都多算一次 SHA-256 並寫一行，只為了測試；A 不必付這些就做得到。

### 5.3 改多少（A(b)＋A' 的三個讀取＋#407 Q5、Q6）

| | 本批 |
|---|---|
| Kernel 程式 | −約 330 行（`Fingerprint.cpp` 只剩 `Fingerprint::Text()` 約 5 行，可併進 `Registry.cpp` 後刪檔，實作時判；`Registry.hpp`、`RegistryData.hpp`、`Registry.cpp`、`Plan.hpp` 各幾行）；−約 45 行（第 5.5 節：`Scheduler.cpp` 的分類與兩個輔助函式、`Plan.hpp` 的 `DeclaredEdge` 與兩個函式、`Registry.cpp:165-173`）；＋約 45 行（第 5.4、5.6 節的四個讀取與三個 `*Info`） |
| 測試程式 | ＋1 個標頭（約 120 行）；22 處改：R 換成測試側的指紋；P 改用測試側的 Plan 指紋或直接讀 `Plan` 的公開欄位（`steps`、`hookRoundLimit`）；E 的兩個案例（`CoverageTests.cpp:296`、`SchedulerTests.cpp:628`）整案刪掉（第 5.5 節）；J-54 的兩案只刪讀報告的那幾行；新增 `[rf-…]` 四案 |
| golden | Registry 3＋1＋1＋1 份、Plan 3＋1 份重取 |
| 突變 | 退 25、改 1、新加 7（第 8.2 節） |
| 守衛 | orchestration O3 拿掉 `ExportPlans(` 與它的樣本（`orchestration_guard.py:11`、`:37`；`test_orchestration_guard.py:85`） |
| 推翻既有決定 | 不推翻，但有一個舊決定的機制隨本批退場：`v8-arch-gyo2-hook-flush-not-in-plan-bump-versions`——Executor 那些不是 Plan 步驟的規則（hook 輪、修剪）改了就升 Plan 指紋的版本，讓「規則變了」從指紋看得出來（`Fingerprint.cpp:30-34`、`:58-72`；`Plan.hpp:15-16`、`:70`）。Plan 指紋拿掉，這個機制就沒有載體。它原本的讀者是兩端比對，已搬到權威（P6）；權威的 consistency fingerprint 自帶 `Version()`（`ServerAuthorityStrategy.cpp:287-291`）。列在第 13.1 節交使用者核准時一起看 |

### 5.4 `FrozenRegistry` 補的三個讀取（公開介面；A'）

名字照 `Registrar` 上對應的登記入口（`Registrar::Effect`、`Registrar::NamedSet`、`Registrar::Allotter<T>()`），形狀照現有的 `*Info` 寫法（`owner` 是字串，`Registry.hpp:519-641`）；表在每次 `BuildPlans` 成功時和 `setInfos` 一起重建（`Registry.cpp:1197-1201` 同型），span 只在當前版本有效（DI-KS 25）。

```cpp
// One effect (Registrar::Effect), indexed by EffectId.
struct EffectInfo {
    std::string name;
    std::string owner;
};

// One named component set (Registrar::NamedSet; spec S13), indexed by SetId.
// Its members: SetMembers(SetId), as before.
struct NamedSetInfo {
    std::string name;
    std::string owner;
};

class FrozenRegistry {
    ...
    [[nodiscard]] std::span<const EffectInfo> Effects() const noexcept;
    [[nodiscard]] std::span<const NamedSetInfo> NamedSets() const noexcept;
    // The resource declared with Registrar::Allotter<T>(); none when no owner declared one.
    [[nodiscard]] std::optional<ResourceId> Allotter() const noexcept;
};
```

| 讀取 | 資料從哪來 | 守它的判定（第 8 節） |
|---|---|---|
| `Effects()` | `RegistryData::effects`（`EffectRecord{name, owner}`，`detail/RegistryData.hpp:42-45`） | `[rf-effects]`：`Effects()[0]` 是 Kernel 的 `Diagnostics`、owner 字面 `"kernel"`（`RegistryData.hpp:22` 的 `kKernelOwnerName`）；兩個 owner 各登記 effect，`Effects()[id]` 的名字與 owner 對得上 `SystemInfo::effects` 的 id；之後一輪加的 effect 接在後面。突變 `rf-effect-owner-swapped`、`rf-effect-infos-not-rebuilt` |
| `NamedSets()` | `RegistryData::namedSets`（`NamedSetRecord`，`:47-54`） | `[rf-named-sets]`：`NamedSets()[id]` 的名字與 owner 對得上 `AccessSet::setReads` 的 id；成員仍由 `SetMembers` 讀；之後一輪加的集合接在後面。突變 `rf-named-set-name-wrong`、`rf-named-set-infos-not-rebuilt` |
| `Allotter()` | `RegistryData::allotter`（`std::optional<ResourceId>`，`:185`） | `[rf-allotter]`：沒宣告時 `nullopt`；宣告後等於 `ResourceIdOf<T>()`。突變 `rf-allotter-always-none` |

本卡自己判的形狀（有異議再改）：
- `NamedSetInfo` 不帶成員：成員已經有 `SetMembers(SetId)`，再放一份是同一資料兩個入口。
- 不另開 owner 名單的讀取（A' 第 (1) 點）。
- `Effects()` 照 EffectId 排，第 0 筆是 Kernel 自己的 `Diagnostics`（owner 是 Kernel；`Registry.cpp:725`）。它不會出現在 `SystemInfo::effects`（手寫是 D-E7，`Registry.cpp:1022-1026`；`DiagnosticsWriter<T>` 走存取集合的 `diagnostics` 旗標），但留在表裡，索引才等於 EffectId。（修訂 3 寫「不含」是錯的，修訂 4 更正。）


### 5.5 拿掉 `Plan::declaredEdges` 與資料流分類（#407 Q5）

決定：HANDOFF `v8-arch-gyo2-world-inspection-q1-q6` Q5——Scheduler 的內部，從 Kernel 拿掉、併進本批。依據（#407 宣告第 5.5 節；本卡照源碼重查）：出處是 master 遷移計畫 §3.5、G1 謂詞 (ii)、RC 3（`docs/architecture/target/scheduler.zh-Hant.md:30`），那份計畫在 gyo2 已刪；R0 帶入清單列「不帶：…dataflow 量測欄位」（`rebuild-r0-carry-list.zh-Hant.md:133`）；Bevy 只公開未展開的 `ScheduleGraph::dependency()`（`bevy_ecs/src/schedule/schedule.rs:849`），沒有資料流分類。

**拿掉什麼**（38ffcb20）：

| 東西 | 位置 |
|---|---|
| `struct DeclaredEdge`（`from`、`to`、`dataflow`、`dataflowExtended`）與上面的註解 | `engine/ecs/kernel/include/engine/kernel/Plan.hpp:46-63` |
| `Plan::declaredEdges`、`Plan::NonDataflowEdges()`、`Plan::NonDataflowEdgesExtended()` | `Plan.hpp:68`、`:74-75` |
| 兩個函式的定義 | `engine/ecs/kernel/src/Registry.cpp:165-173` |
| `Order()` 裡記錄與分類的那段（`IsSystem(from) && IsSystem(to)` 的整個區塊） | `engine/ecs/kernel/src/Scheduler.cpp:253-271` |
| 只給那段用的輔助函式 `Written`、`ReadOrMembership` | `Scheduler.cpp:91-97`、`:99-105`（`git grep` 只命中定義與 `:264-268`；同檔 `ConflictBetween` 用的是 `Intersects`，`:123-131`，留下） |
| 成員 `declaredPairs_`、`edges_` 與交給 Plan 的那一行 | `Scheduler.cpp:529-530`、`:466` |
| `ExportPlans` 裡印邊與比例的那幾行、只給它用的 `Percent` | `Fingerprint.cpp:308-319`、`:204-209`。**第 0 步就刪**（不然 `declaredEdges` 拿掉後編譯不過，`Percent` 也會 `-Wunused-function`）；報告格式版本不升，第 2 步整個 `ExportPlans` 拿掉 |

**誰用到它**：正式程式沒有（`git grep -n "declaredEdges\|DeclaredEdge\|NonDataflow" -- engine games tools` 只命中上表的 Kernel 檔；正例：`Plan.hpp` 命中）。測試只有兩案：`CoverageTests.cpp:296`（B5：延後寫入與 With 依計畫的定義不算資料流）、`SchedulerTests.cpp:628`（5 條邊、2 條非資料流、印 40%）。突變 3 隻（第 8.2 節）。

**拿掉後 Scheduler 怎麼排序（照源碼）**：排序不讀這些欄位。`Build()`（`Scheduler.cpp:141-160`）的順序是 `MakeNodes` → `StageEdges` → `DeclaredEdges`（解析 before／after，名字不變，留下）→ 打亂探針 → `TopologicalOrder` → `Closure` → `Conflicts` → `MakePlan`。宣告的順序在 `Order()` 的最後一行 `if (sf == st) AddEdge(from, to, OrderSource::Declared);`（`:272`）進圖；`AddEdge`（`:200-205`）用 `direct_` 自己去重。被拿掉的區塊只往 `edges_` 推一筆記錄、用 `declaredPairs_` 給記錄去重，兩者都不回到 `succ_`、`direct_` 或 `edgeSource_`，所以 `TopologicalOrder`、`OrderGraph`（`OrderSource::Declared` 的邊）、平手與衝突都不變。D-E5、D-E6 的檢查在那段之前（`:241-252`），也不變。

**對讀取面的影響**：未展開的宣告仍在 `SystemInfo::mounts` 的 before／after／sets 與 `SetInfo`；解析後同 stage 的宣告邊仍在 `OrderGraph(schedule)`（`OrderSource::Declared`）。跨 stage 的宣告對不影響 Plan（stage 順序已經排好），拿掉後只有工具自己展開 set 才看得到（#407 第 5.5 節寫的代價）。

### 5.6 `FrozenRegistry::Relationships()`（#407 Q6）

決定：HANDOFF `v8-arch-gyo2-world-inspection-q1-q6` Q6——補這個讀取、併進本批（A' 原定三個，多一個經使用者同意）。依據：關係表 `RegistryData::relationships`（`detail/RegistryData.hpp:190`；`RelationshipRecord{source, target, kind, ops}`，`:130-135`）決定 despawn 與套用的行為（DI-KS 32、34），是登記表的內容；兩個元件在 `Components()` 看得到，但「哪兩個是一對」「目標被刪時做什麼」「一個目標幾個來源」讀不到。和第 5.4 節的三樣同一型。Bevy 公開 `ComponentInfo::relationship_accessor()`（`bevy_ecs/src/component/info.rs:147`，#407 確認）。

```cpp
// One relationship (Registrar::Relationship<R> and the kernel's ChildOf; DI-KS 29, 34), in the order of the
// relationship table (the order the sync point applies them in).
struct RelationshipInfo {
    ComponentId source;
    ComponentId target;
    OnTargetDespawn onTargetDespawn;
    SourcesPerTarget sources;
};

class FrozenRegistry {
    ...
    [[nodiscard]] std::span<const RelationshipInfo> Relationships() const noexcept;
};
```

- 形狀照 #407 第 5.6 節：不放 owner（兩個元件的 `ColumnInfo::owner` 已有）；不放名字（`RelationshipKind` 的 `source`／`target` 名字就是兩個元件的 `ColumnInfo::name`）；不放 `ops`（儲存的操作，不是登記內容）。`OnTargetDespawn`、`SourcesPerTarget` 是 `Relationship.hpp:46`、`:54` 已公開的列舉。
- 順序：關係表的順序，Kernel 的 `ChildOf` 是第一筆（`Registry.cpp:727-734` 在任何 owner 之前登記）。表在每次 `BuildPlans` 成功時和其他 `*Info` 一起重建；span 只在當前版本有效（DI-KS 25）。
- 指紋：關係表照舊不進測試側的指紋（使用者 11-29 #387 Q2 B 的結論不變；第 7 節 J1 不因此多放寬面——舊的 Kernel 指紋本來就不收）。

| 讀取 | 守它的判定（第 8 節） |
|---|---|
| `Relationships()` | `[rf-relationships]`：第一筆是 `ChildOf`（`source`＝`ComponentIdOf<ChildOf>()`、`target`＝`ComponentIdOf<Children>()`、`Despawn`、`Many`）；作者登記一種 `One`＋`Detach` 的關係，第二筆的四個欄位對得上；之後一輪再登記一種，接在後面。突變 `rf-relationship-infos-not-rebuilt`、`rf-relationship-despawn-dropped` |

## 6. 為什麼 A 做得到（記錄用；Q1 已定）

1. 三樣的讀者只有測試（第 3.2 節，正式程式 0），而測試從公開資訊就算得出來（第 3.4 節），不需要任何 Engine 的洞或 seam。
2. 別家（第 4 節）：ECS 核心都沒有整份 Registry 的 hash；Bevy 驗順序是測試自己讀公開結果比。GYO 的握手 hash 已經在權威與 net。
3. spec C.2 第 5 點原本的兩個用途，「兩端比對」已搬到權威（P6），只剩「診斷」與 golden；診斷要的話，工具或測試從公開資訊印即可。

## 7. 判定（改判定的檢證）

本批會改 golden 的值、刪掉一些案例或檢查。逐項寫：守的性質、放寬面、收緊面、是否另有判定守著、證據。

| # | 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著？ | 證據 |
|---|---|---|---|---|---|---|
| J1 | J-18 跨平台與反序連結的 golden（`RegistryTests.cpp:43`）、J-20 三份 golden（`SchedulerTests.cpp:154`）、`InitialValueTests.cpp:650`、`HookFlushTests.cpp:918` 的值 | R-1、D-1：同樣的登記在三個平台、兩種連結順序得到同一份 Registry 與 Plan | 只剩 owner 名單的順序算不進（A' 不補，第 3.4 節）；沒有任何登記內容的 owner 也看不到（驗證者實測：多一個空 owner 時指紋相同；Kernel 裡 owner 索引只用在名字與相等比較，不影響 id、Plan 或行為）。effect 名字、具名集合名單、配發器經第 5.4 節的讀取照樣算進 | 每個 `*Info`（含新的 `EffectInfo`、`NamedSetInfo`）的 `owner` 字串逐筆算進（現在只算一次名單）；schedule 的 `hookRoundLimit`、`AccessSet::deferredInserts` 也算進（舊的 Kernel 指紋不收） | owner 順序：每筆的 owner 都在指紋裡，owner 名單只是它們第一次出現的順序；owner 順序決定的是 id，id 已經在指紋裡（R-1 的 J-18 檢查 id 本身，`RegistryTests.cpp:43-62`） | 實作第 2 步在三個平台的 L1 各跑一次，值相同、且 J-18 在反序執行檔也通過，才寫進 golden |
| J2 | 指紋本身的涵蓋（`CoverageTests.cpp:253`、`RegistryTests.cpp:123`、`:132`、`MessageCursorTests.cpp:519`、`ObserverTests.cpp:835`、`:932`、`InitialValueTests.cpp:583`、`:635`、`ConditionValueTests.cpp:92`、`HookFlushTests.cpp:509`） | 「Registry 指紋看得到每個欄位」：原本是為了兩端比對時，欄位不同會被發現（H-4） | 這些案例改成檢查測試側的指紋；它變成測試工具的自我檢查，不再是 Engine 的契約 | 無 | **只有一部分另有判定守著。** H-4 的用途在 `v8-arch-gyo2-authority-rollback` 第 6 步搬到權威，範圍改成權威自己定的決策資料：權威的 consistency fingerprint 只走 `collected.systems`／`collected.hooks`／`collected.observers` 與決策元件的 `InitialValue`（`ServerAuthorityStrategy.cpp:287-427`）。權威守的：條件的值（`ConsistencyTests.cpp:365`）、上限、Runs、寫入、hook 順序、observer 存取、`InitialValue`（`:475`）、逐項涵蓋（`:229`）；`authority_mutations.json` 的 `au-fp-*` 37 隻。**不再有兩端比對的欄位**（這是 authority-rollback 第 6 步留下的放寬，本批不改變）：Resource 的 threadBound、一般訊息的 capacity、事件型別名單、元件的 size／align、非決策 schedule 的選項、set 的 before／after（`git grep -n -i threadBound -- engine/modules/authority/src` 沒有命中）。這不是完整清單：決策 schedule 的 stage 列表與 sync point 名字、不寫決策資料的 System／hook／`InitialValue`、effects、named sets、配發器、關係也都不比（驗證者逐項讀 `ServerAuthorityStrategy.cpp:287-427`），同屬 authority-rollback 第 6 步留下的範圍 | 案例保留、改呼叫（讓測試側的指紋本身有人驗）；`ConditionValueTests` 的性質（值進 `Identity()`）另由權威 `:365` 守 |
| J3 | J-55 的格式版本（`SpawnRejectTests.cpp:805`）、J-54 的 `version == 9U`、`RegistryTests.cpp:65`、`InitialValueTests.cpp:610`、`HookFlushTests.cpp:541` | 格式改了就換版本，舊值不會被當成新內容 | 拿掉：測試側的指紋只在同一個 commit 裡和 golden 比，沒有跨版本的讀者 | 無 | 不需要：版本的讀者（兩端比對）不存在。`-hook-flush-not-in-plan-bump-versions` 的「規則變了就升 Plan 版本」隨之退場（第 5.3 節） | J-55 一案刪除（只剩版本檢查；J-55 還有其他案例，`GYO_KERNEL_J_ENTRIES` 不受影響）；其餘案例只拿掉版本那一行 |
| J4 | 不變性的等式：J-20 打亂容器（`SchedulerTests.cpp:170`）、`RegistryTests.cpp:94`、DI-KS 4／26／3（`RegistrationRoundTests.cpp:239`、`:283`、`:294`）、`InitialValueTests.cpp:647`、BU-3（`FinishRecord.cpp:92`） | D-1、DI-KS 3、4、26 | 同 J1（只剩 owner 名單的順序算不進） | 同 J1 | 同 J1 | 等式本身不改，只換成測試側的指紋；`rs-iv-fb5-sort-tiebreak-dropped`（改 `Registry.cpp`）照樣要被 `:647` 殺 |
| J5 | Plan 報告的文字（`HookFlushTests.cpp:509`、`:918` 的報告部分；兩個報告案例見 J6） | 報告的格式（版本行、上限那一行的位置） | 拿掉：報告不存在了 | 無 | 不需要：沒有讀者。上限本身由 `Plan::hookRoundLimit` 直接讀 | 只刪讀報告文字的檢查 |
| J6 | 資料流分類（`CoverageTests.cpp:296` 整案、`SchedulerTests.cpp:628` 整案；突變 `rs-adv-declared-edge-not-deduped`、`rs-b5-literal-counts-membership`、`rs-b5-extended-is-literal`） | 已退場的遷移計畫 G1 量測：每條宣告的 System 對是不是資料流邊、比例、記錄去重；`SchedulerTests.cpp:628` 附帶檢查報告的 schedule 行與版本 | 拿掉：欄位與計算都不在了（#407 Q5） | 無 | 排序本身另有判定：J-20 的三份 golden 與打亂探針（`SchedulerTests.cpp:154`）、`OrderGraph` 的案例；第 5.5 節照源碼確認被拿掉的區塊不寫 `succ_`／`direct_`／`edgeSource_`。報告的 schedule 行與版本隨 J5 | 兩案刪除；第 0 步拿掉後 J-20 的 Plan golden 不變；第 2 步的驗證者用 `git grep` 確認刪掉的兩案沒有別的檢查 |

## 8. 測試與突變

### 8.1 測試

- 新增：`tests/common/kernel/RegistryFingerprint.hpp`（測試側的 Registry 指紋與 Plan 指紋；只讀公開資訊）。它沒有獨立的案例：J2 那些案例就是它的檢查。
- 新增案例（`RegistrationRoundTests.cpp`，和既有的 `DI-KS 25:` 案例同檔（`:228`、`:861`、`:878`、`:920`），「之後一輪」用那邊的 round helper；標記 `[rf-…]`）：`[rf-effects]`、`[rf-named-sets]`、`[rf-allotter]`（第 5.4 節）、`[rf-relationships]`（第 5.6 節）。案例名以 `DI-KS 25:` 開頭。
- 改：第 3.2 節表裡的 24 處扣掉整案刪的三案（J6 兩案、J-55 一案），共 21 處。案例名字不變。
- 刪：J-55 一案（只剩版本檢查）；報告文字的檢查（J5）；資料流分類的兩案（J6）。
- `FinishRecord.cpp`（BU-3）：改用測試側的指紋（在計時之後的 `:92`）。Plan 指紋本來在 `BuildPlans` 裡算（`Registry.cpp:1313-1315`），落在計時範圍內（`FinishRecord.cpp:82-85`），拿掉後 BU-3 量到的時間會稍微變小；預算判定（50 ms）只會更寬鬆。
- 驗收：L1 三平台（linux-x64、windows-x64、macos-arm64）全綠；`gyo_kernel_tests` 與 `gyo_kernel_tests_reversed`（`kernel.J-18_link_order`）都通過同一個 golden；`kernel.el-silent` 照樣通過；`kernel_guard.py`、`kernel_symbols.py`、`orchestration_guard.py` 照樣通過。

### 8.2 突變（`docs/architecture/plans/kernel/scripts/mutations.json`；D184：只跑相關的）

38ffcb20 有 744 隻，碰到本批拿掉的東西的 26 隻：

| 處理 | 隻數 | id |
|---|---|---|
| 退役：`find` 在 `Fingerprint.cpp` 的 Registry 指紋內容，程式拿掉後不存在 | 13 | `rs-adv-fp-hook-access-dropped`、`rs-iv-ff1-registry-section-dropped`、`rs-iv-ff2-registry-request-not-hashed`、`rs-iv-fb7-registry-target-not-hashed`、`rs-iv-registry-version-1`、`hf-registry-schedule-field`、`hf-registry-fp-schedule-field-when-declared`、`ks-s11-thread-bound-not-hashed`、`ks-s11-annotated-writes-not-hashed`、`msg-capacity-not-in-registry-fp`、`obs-fingerprint-no-observers`、`obs-registry-fp-no-events`、`obs-registry-fp-no-access` |
| 退役（Q2 (b)）：Plan 指紋 | 5 | `hf-plan-fp-no-limit`、`hf-plan-fp-presence-only`、`hf-plan-fp-unset-as-default`、`hf-plan-fp-value-shifted`、`sr-plan-version-not-bumped` |
| 退役（Q2 (b)）：報告（`ks-s11-export-runner-back` 的唯一殺手在 `SchedulerTests.cpp:628` 那案，第 0 步就退役；其他 3 隻第 2 步） | 4 | `hf-export-no-limit`、`hf-export-version-kept`、`hf-export-limit-line-moved`、`ks-s11-export-runner-back` |
| 退役（#407 Q5）：資料流分類 | 3 | `rs-adv-declared-edge-not-deduped`、`rs-b5-literal-counts-membership`、`rs-b5-extended-is-literal`（`find` 在 `Scheduler.cpp:255-268`） |
| 留下、改 expect | 1 | `rs-iv-fb5-sort-tiebreak-dropped`（改的是 `Registry.cpp` 的排序平手；expect 的 `RegistryFingerprint\(\)` 改成新的呼叫字面） |

退役的 25 隻驗的是「指紋函式本身涵蓋某欄位」「報告的格式」或「資料流分類」，對應的判定見第 7 節 J2、J5、J6。`rs-fix-b2-stop-after-declared-edges`（`find` 是 `DeclaredEdges();`，`Scheduler.cpp:149`）打的是解析 before／after 的那一步，名字不變、留下，不改。突變執行器只改 Engine 的原始碼，不改測試；測試側的指紋不再有突變。這是放寬面，第 7 節 J2 寫了另由權威守。

新加（前綴 `rf-`，打在 `Registry.cpp` 的四個讀取與表的重建）：`rf-effect-owner-swapped`、`rf-effect-infos-not-rebuilt`、`rf-named-set-name-wrong`、`rf-named-set-infos-not-rebuilt`、`rf-allotter-always-none`、`rf-relationship-infos-not-rebuilt`、`rf-relationship-despawn-dropped`，共 7 隻，各自要被第 5.4、5.6 節表裡的案例殺。名字與 `find` 實作時照程式定。

跑法：實作完跑新加的 7 隻、`rs-iv-fb5-sort-tiebreak-dropped`，以及**殺手案例被改的既有突變** 5 隻：`cv-identity-no-value`、`cv-identity-always-value`（`ConditionValueTests.cpp:92`）、`ks-s2-failed-round-kept`（`RegistrationRoundTests.cpp:239`）、`ks-s2-plans-not-cleared`、`ks-s2-ties-not-cleared`（`:294`）（都要 killed）。另外 `Plan.hpp:19-21` 是 `ks-real-product-name`、`ks-real-log-call`、`ks-real-k9-moved-out-name` 的 `find`（`namespace GYO::Kernel {` 後面接 `// A SHA-256`）：改 `Plan.hpp` 的 `Fingerprint` 註解時，這 3 隻的 `find` 跟著改、照樣跑；加上 `find` 落在改動範圍內的既有突變（實作時用 `git grep` 對照 `Registry.cpp`、`Registry.hpp`、`Plan.hpp`、`RegistryData.hpp` 的改動行列出）。重活放在 Linux 主機（`~/Workspace/registry-fingerprint`）。

## 9. DI／RC

### 9.1 kernel 頁（`docs/architecture/target/kernel.zh-Hant.md`）要改的（草稿；最終文字合併前核准時定）

| 條文 | 現在的字面（摘） | 改成 |
|---|---|---|
| DI-KS 3（`:26-27`） | 守衛列「J-18『Registry 指紋看得到 threadBound』『看得到 annotatedWrites』與 Plan 匯出整行 schedule 的檢查」；衍生欄位「（存取集合、effects、平手、Plan、順序圖、指紋）」 | 守衛改成「J-18、J-20 用測試側的指紋（`tests/common/kernel/RegistryFingerprint.hpp`，只讀 `FrozenRegistry` 的公開資訊）比對」；衍生欄位拿掉「指紋」 |
| DI-KS 15（`:73`）職責清單 (9) | 「唯讀的登記表、Registry 與 Plan 指紋」 | 「唯讀的登記表」（`World::Summary` 留在第 (1) 項）。不是清單多一項，是少半項；加一句「整份 Registry 的指紋是測試的工具，不在 Kernel（`v8-arch-gyo2-registry-fingerprint`）」 |
| DI-KS 25（`:109`） | `FrozenRegistry` 交出的列表末尾「Plan、平手、指紋」；列表裡沒有 effect、具名集合的名單、配發器 | 拿掉「指紋」；補「effect（名字、owner）、具名元件集合（名字、owner；成員經 `SetMembers`）、配發器是哪個 Resource（`Allotter()`）、關係（兩個元件、目標被刪時的動作、每個目標的來源數；`Relationships()`）」；Plan 不再帶「宣告的邊與資料流分類」；守衛補 `[rf-…]` 四案與 `rf-` 突變（`v8-arch-gyo2-maintenance-channel-a-prime`、`-world-inspection-q1-q6`） |
| DI-KS 26（`:112`） | 「指紋跟著重算，不保證兩端一致」 | 拿掉這一句（Kernel 沒有 Registry／Plan 指紋了；A' 的「Kernel 不算 hash」指的就是這兩樣。`World::Summary` 與 `ConditionRef::Identity()` 的值雜湊照舊） |
| DI-KS 29（`:122`） | 「兩個元件照一般元件進 Registry 指紋，關係表本身不進（使用者 Q2 (B)）」 | 「關係表不在 Kernel 的任何指紋裡（Kernel 沒有 Registry 指紋，`v8-arch-gyo2-registry-fingerprint`；Q2 (B) 的結論不變）」 |
| DI-KS 1（`:19`）、DI-KS 14 附近（`:54`）、`:70` | 提到「指紋」的守衛描述 | 實作時逐條看：講的是權威的 consistency fingerprint 的不動；講 Kernel 指紋的改成測試側 |

### 9.2 本卡自己判的

- **K9 不加 `RegistryFingerprint`。** K9（`kernel_guard.py:149`）列的是搬到別層的**概念**（區、權威、回滾、C 指紋），防的是那些概念回到 Kernel。測試的比對工具不是上層的概念；照 P5 不加防誤用的守衛，回來了由審查抓。
- **orchestration O3 拿掉 `ExportPlans(`。** 名字不存在了，留著是死規則；同時拿掉 `test_orchestration_guard.py:85` 的樣本。O3 守的契約（`engine/orchestration/` 不讀 Plan 步驟、不排 System，`orchestration_guard.py:9-11`）不變，`Plans(`、`PlanOf(` 等照舊。
- 測試側的檔名用 `RegistryFingerprint.hpp`、函式名 `RegistryFingerprintOf`：案例名字裡已經叫「Registry fingerprint」，不改名就不動 ctest 名字。

### 9.3 其他文件

- `docs/architecture/plans/kernel/spec.zh-Hant.md:396`（C.2 第 5 點）、`:403`（R-1）、`:512`（D-1）、`:1088`（J-18）：是凍結的舊規格，不改寫；kernel 頁的 DI-KS 3 寫明現在的守法。
- `kernel-mutation-subsumption-report.zh-Hant.md:262`、`:281`：當時的紀錄，不改。
- 當時的宣告（`kernel-nested-schedule-declaration`、`kernel-relationship-general-declaration`、`mode-config-declaration`）與 dev_log：不改寫。
- `docs/architecture/target/scheduler.zh-Hant.md:30`、`:32`、`:33`（`Plan::declaredEdges`、`Fingerprint`、`ExportPlans` 三列）：照現在的 Kernel 改寫或拿掉（第 3 步）。
- `docs/architecture/target/v2/rebuild-batch-plan.zh-Hant.md:98`（「`declaredEdges` 留在 Kernel…維修通道 Module 開宣告時一起判」）：已由 #407 Q5 判了；主會話的檔，由主會話更新。
- 程式註解跟著改（實作時用 `git grep` 再掃一次）：`Plan.hpp:15-16`、`:21`、`:70`；`Registry.hpp:30`、`:508`、`:726-727`、`:777`；`detail/RegistryData.hpp:3-6`、`:260`；`Relationship.hpp:85`；`Kernel.hpp:6`；`tests/common/kernel/CMakeLists.txt:53`、`:88`；`KernelTestSupport.hpp:5`、`:41`。
- dev_log：實作完成時寫一份（和實作同一個變更）。
- HANDOFF：主會話記。

### 9.4 RC（`docs/cross-component-rules.md`）

不改。`git grep -n -i "fingerprint\|指紋" -- docs/cross-component-rules.md` 沒有命中（正例：同檔 `CCR-1` 命中 8 行，掃描有效）。

## 10. 子批、模型與檔位

上段（動 Kernel 的公開介面）。

```
v8-arch-gyo2-registry-fingerprint
├─ 0  high｜FrozenRegistry 補四個讀取＋[rf-…] 四案＋rf- 突變 7 隻；拿掉 declaredEdges 與資料流分類
├─ 1  high｜加測試側指紋＋改 24 處呼叫，Kernel 的指紋先不動（兩邊並存，值對照）
├─ 2  high｜Kernel 拿掉三樣、重取 golden、改突變清單與 O3
├─ 3  medium｜kernel 頁 DI-KS、scheduler 頁、dev_log
└─ 4  high｜審查：設計審查＋純粹 Code Review
```

| 步 | 內容 | 實作者 | 審查／驗證 |
|---|---|---|---|
| 0 | 第 5.4、5.6 節的四個讀取、三個 `*Info`；`[rf-…]` 四案；`rf-` 突變 7 隻實跑要 killed；第 5.5 節的拿掉（含 `Fingerprint.cpp:308-319` 與 `Percent`）、J6 的兩案刪掉、Scheduler 的 3 隻與 `ks-s11-export-runner-back` 退役；J-20 的 Plan golden 不變（排序沒變的證據） | 本卡（Opus／high） | — |
| 1 | 測試側的指紋（讀第 0 步的讀取）與剩下 21 處呼叫點；暫時兩邊並存，在本機與 Linux 主機各跑一次。新舊編碼不同、值本來不會相等，所以對照的是：每個 J2、J4 案例在新舊兩邊的判定結果相同（同一組比較，新舊都是「相等」或都是「不相等」），且新值在正序與反序執行檔相同 | 本卡（Opus／high） | — |
| 2 | 拿掉 Kernel 的三樣；golden 用 L1 三平台的實際值；突變照第 8.2 節；`rs-iv-fb5-sort-tiebreak-dropped` 實跑要 killed | 本卡（Opus／high） | 改判定的檢證：驗證者 Opus／high（照實際資料確認第 7 節 J1～J6，特別是 J1 的放寬面是否另有判定守著） |
| 3 | kernel 頁、scheduler 頁、dev_log | 本卡（Opus／medium） | — |
| 4 | 審查 | — | 設計審查 Opus／high；純粹 Code Review Fable／high（只給 git 範圍） |

## 11. 協調

- 和開著、base 是 `gyo2` 的 PR 不碰同一批檔（2026-12-01 `gh pr diff --name-only` 查 #384、#390、#394、#397、#401、#403、#404、#405、#406、#407：都沒有 `engine/ecs/kernel`、`tests/common/kernel`、kernel 的 `mutations.json`、`kernel.zh-Hant.md`、`scheduler.zh-Hant.md`）。#400 已合併。
- 可能撞的：之後任何動 Kernel 測試或 kernel 突變清單的批。動工時先 `git fetch`＋`merge` 跟上 `gyo2`，再看一次。
- #407（維修通道 Module 宣告）只動 `world-inspection-declaration.zh-Hant.md`；它的實作等本批合併（`-world-inspection-q1-q6`）。
- #405（維修通道研究卡）只動 `docs/architecture/target/v2/maintenance-channel-research.zh-Hant.md`，不碰本批的檔。之後的「維修通道 Module」批會讀第 5.4 節的三個讀取；A' 列的「#402 的測試側指紋要不要改經這個 Module 取資料」由那一批答，本批照第 5.1 節直接讀 `FrozenRegistry`。
- net 批（`-net-relationship-qb`）的協議雜湊與權威的 consistency fingerprint 不受影響（第 3.3 節）。

## 12. 停止條件

- 第 1 步發現測試側的指紋在兩個執行檔或三個平台算出不同的值 → 停，回報（表示有 Kernel 的公開資訊不決定性，那是 Kernel 的缺陷，另開）。
- 第 1 步對照時，若某個 J2／J4 案例只在舊的 Kernel 指紋下成立（新舊判定結果不同），先查差在哪個欄位；差在 owner 名單的順序、且它影響了 id 以外的行為 → 停，回報。
- 任何一步需要在 Kernel 加 test seam、Log、hash，或第 5.4、5.6 節四個以外的公開讀取 → 停（違反 Q1＝A 或超出 A'＋Q6）。
- 第 0 步拿掉第 5.5 節的區塊後，J-20 的三份 Plan golden（第 0 步時 Plan 指紋還在）或任何排序案例變了 → 停（表示排序其實讀了被拿掉的東西，第 5.5 節的判斷錯了）。
- `rs-iv-fb5-sort-tiebreak-dropped` 實跑沒被殺 → 停。
- 估時：第 0 步約 2.5 小時（四個讀取約 1.5、Q5 的拿掉約 1），第 1、2 步約 3 小時，合計約 5.5 小時；第 3 步約 1 小時、第 4 步的審查另計（等審查者）。第 0～3 步合計約 6.5 小時，超過 1.5 倍（約 9.75 小時）停下回報。

## 13. 要使用者定的，與本卡自己判的

### 13.1 要使用者定的

| 題 | 狀態 | 出處 |
|---|---|---|
| Q1 選哪個做法 | **已定：A**（使用者 2026-12-01） | HANDOFF `v8-arch-gyo2-registry-fingerprint-q1` |
| Q2 範圍：(a) 只搬 `RegistryFingerprint()`／(b) 連 `Plan::fingerprint`、`ExportPlans()` | **已涵蓋：(b)**。A' 的「Kernel 不算 hash」與研究 A 的「hash、報告、dump 一律在 Engine 外」（第 5.1 節） | HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`；#405 研究第 8 節 A |
| Q3 刪 J-55 一案與版本檢查（J3）、刪報告文字的檢查（J5） | **已涵蓋**：被刪的檢查驗的是 Q1、Q2 拿掉的東西本身（Engine 指紋的格式版本、`ExportPlans` 的文字），東西不在了檢查就沒有對象。照改判定的檢證，由第 2 步的驗證者（Opus／high）用實際資料核對第 7 節 J1～J5 | Q1、Q2 的決定；第 7 節 |
| 第 3.4 節的疑點（四樣讀不到是不該公開還是讀取面有漏） | **已定**：三樣是漏、補上；owner 名單順序不補 | HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime` |
| `Plan::declaredEdges` 與資料流分類 | **已定**：Scheduler 的內部，拿掉（#407 Q5；第 5.5 節） | HANDOFF `v8-arch-gyo2-world-inspection-q1-q6` |
| 關係表的讀取 | **已定**：補 `Relationships()`（#407 Q6；第 5.6 節） | HANDOFF `v8-arch-gyo2-world-inspection-q1-q6` |
| J6 的改判定（刪資料流分類的兩案與 3 隻突變） | **已涵蓋**：被刪的檢查驗的是 Q5 拿掉的東西本身；照改判定的檢證由第 2 步的驗證者核對 | Q5 的決定；第 7 節 J6 |

**要使用者定的題目：無。只剩動工前核准。** 核准時請一併看這兩項（敵對式檢查 should 3、4）：
1. `ExportPlans()` 整個拿掉（連同 O3 那一項、J5、4 隻報告突變）。依據是 #405 研究第 8 節 A，不在 HANDOFF 的決定列裡（第 5.1 節）。
2. `v8-arch-gyo2-hook-flush-not-in-plan-bump-versions` 的「規則變了就升 Plan 版本」隨 Plan 指紋退場（第 5.3 節）。

### 13.2 本卡自己判的（有異議再改）

- 第 5.4 節三個讀取的名字與形狀（`NamedSetInfo` 不帶成員、`Effects()` 照 EffectId 排、含 Kernel 的 `Diagnostics`）。
- K9 不加名字；O3 拿掉 `ExportPlans(`。
- 測試側的檔名與函式名沿用「Registry fingerprint」。
- 第 5.6 節 `RelationshipInfo` 的形狀（不放 owner、名字、`ops`）。
- 轉主會話（範圍外，不在本批）：`SchedulerShuffleProbe`（`Registry.hpp:451`、`RegistryData.hpp:192-193`）也是只給測試、住在 Engine 的 seam，和使用者原則同一型；J-20 依賴它。建議記成待辦。
- 第 5.5 節保留 `ScheduleBuilder::DeclaredEdges()` 這個名字（它解析 before／after，名字仍然對）。

## 14. 檢查與核准

- 修訂 0：照卡片寫。沒有跑敵對式檢查（卡片沒有要求；要跑的話照 navigator：Opus／high，脈絡分離，只給本稿與原要求）。
- 修訂 1：Q1 已定（A），Q2、Q3 標成被涵蓋（第 13.1 節）。
- 修訂 2：Q2、Q3 改成暫停、等研究卡；第 3.4 節加待研究的題目。
- 修訂 3：反映 A'——補三個讀取（第 5.4 節）、J1 放寬面縮成 owner 名單順序、Q2／Q3 標成已涵蓋、估時 4.5 小時。
- 修訂 4：反映 #407 Q5、Q6（第 5.5、5.6 節）、J6、估時 5.5 小時；更正 `Effects()` 含 `Diagnostics`。
- 敵對式檢查：Opus／high，脈絡分離（只給修訂 4 與 HANDOFF `-registry-fingerprint-q1`、`-maintenance-channel-a-prime`、`-world-inspection-q1-q6` 三列；可讀程式碼查證）。blocker 0、should 5、nit 13。
- 修訂 5：處理敵對式檢查（第 15 節）。
- 規則對照（HANDOFF `-registry-fingerprint-q1` 已記）：修訂 0 把 11-29 已排除的 B1、C 重新列成選項。該抓到的＝`check-history-before-judging`（判斷前先翻 HANDOFF 決定表）；實際抓到的＝使用者。
- 動工前核准：使用者 2026-12-01 在主會話。原話：引用主會話的「#402 #404 核准」回「核准，但是Linux的任務推後。」核准修訂 5 全文（head `682c3cc5`），連同第 13.1 節請一併看的兩項（`ExportPlans()` 整個拿掉；`-hook-flush-not-in-plan-bump-versions` 的機制隨 Plan 指紋退場）。HANDOFF `v8-arch-gyo2-registry-fingerprint-approved`。
- Linux 主機延後：使用者在外、主機用不了。建置、測試、突變都在 Mac 上跑（加逾時、確認程序結束）；gcc-14 只靠 L1 的 linux-x64 驗。第 10 節第 1 步「在本機與 Linux 主機各跑一次」改成只在 Mac 跑，Linux 由 L1 代替；第 8.2 節「重活放在 Linux 主機」改成 Mac。

## 15. 敵對式檢查怎麼處理（修訂 5）

| # | 級 | 指出 | 處理 |
|---|---|---|---|
| S1 | should | J2「涵蓋由權威守」說過頭：權威只收決策資料，threadBound、一般訊息 capacity 等不再有兩端比對；au-fp 數量不對 | 採用。J2 改寫成「只有一部分另有判定守著」，列出不再比對的欄位與出處（authority-rollback 第 6 步留下的放寬，本批不改變）；數量改 37 |
| S2 | should | D184 跑法漏了「殺手案例被改」的 5 隻 | 採用。第 8.2 節跑法補上 |
| S3 | should | `ExportPlans` 整個拿掉的依據不在 HANDOFF 決定列裡 | 採用。第 5.1 節寫明依據，第 13.1 節列成核准的明確一項 |
| S4 | should | `-hook-flush-not-in-plan-bump-versions` 的機制隨 Plan 指紋退場，宣告沒提 | 採用。第 5.3 節、J3、第 13.1 節 |
| S5 | should | 第 0 步拿掉 `declaredEdges` 時 `ExportPlans` 還在，會編譯不過；`Percent` 會 unused；`ks-s11-export-runner-back` 在第 0 步就失去殺手 | 採用。第 5.5 節表、第 8.2 節、第 10 節第 0 步 |
| N1 | nit | 測試檔數 13→11、Plan 指紋 5→4 | 採用（第 3.2 節） |
| N2 | nit | 改的處數應是 21（J-55 一案也整案刪）；第 1 步的處數 | 採用（第 8.1、10 節） |
| N3 | nit | Plan 指紋在計時範圍內，BU-3 時間會變小 | 採用（第 8.1 節） |
| N4 | nit | `Conflicts` 應為 `ConflictBetween` | 採用（第 5.5 節） |
| N5 | nit | O3 守的是 `engine/orchestration/`，不是產品 | 採用（第 3.2、5.1、9.2 節） |
| N6 | nit | Kernel 的 owner 字面 `"kernel"`；J1 的「逐筆 owner」不含 `Allotter()`、`Relationships()` | 採用前半（第 5.4 節）；後半本來就只說 `*Info`，兩個讀取沒有 owner，不改 |
| N7 | nit | `DI-KS 25:` 案例在 `RegistrationRoundTests.cpp`，round helper 也在那 | 採用（第 8.1 節：新案例放那裡） |
| N8 | nit | `ks-real-*` 3 隻的 `find` 在 `Plan.hpp:19-21` | 採用（第 8.2 節） |
| N9 | nit | 沒列要同步的程式註解 | 採用（第 9.3 節） |
| N10 | nit | DI-KS 26「Kernel 沒有指紋了」不精確 | 採用（第 9.1 節） |
| N11 | nit | #400 已合併；#401、#403、#404、#406 沒列 | 採用（第 11 節重查全部開著的 PR） |
| N12 | nit | 估時沒含第 3、4 步；owner 順序怎麼發現；「值對照」不成立 | 採用（第 10、12 節） |
| N13 | nit | `SchedulerShuffleProbe` 同型（範圍外） | 轉主會話（第 13.2 節），本批不做 |

## 16. 第 4 步審查怎麼處理

設計審查（Opus／high，給宣告與 git 範圍）：程式 blocker 0；流程 blocker 1、should 2、nit 6。純粹 Code Review（Fable／high，只給 git 範圍）：blocker 0、should 6、nit 5。

| 來源 | 指出 | 處理 |
|---|---|---|
| 設計 blocker（流程） | 第 8.2 節列的 `cv-identity-no-value`、`cv-identity-always-value` 沒跑（選取腳本只找 TEST_CASE 內的改動，漏了案例外的輔助函式 `FingerprintOf`） | 補跑，2／2 killed（`mutations-s4.log`） |
| 設計 should | 第 2 步的改判定的檢證（驗證者 Opus／high）沒有紀錄 | 補跑，結果在 dev_log |
| 設計 should／純粹 S4 | `Fingerprint` 宣告在 `Plan.hpp`、`Text()` 定義在 `World.cpp` | 採用最小修法：`Text()` 改成 `Plan.hpp` 的 inline。把型別搬到 `Hash.hpp` 或獨立標頭（連同 authority 的 include、`ks-real-*` 3 隻的 `find`）轉主會話記後續 |
| 設計 nit | `SchedulerTests.cpp` 檔頭還寫 Plan 匯出；`Relationship.hpp:85` 的理由寫到測試；`Plan.hpp` 的 `<cstddef>`；J-54 兩案改了標題；`Conditions.hpp` 換行寬度 | 採用（標題的偏離記進 dev_log；ctest 名稱是 `J-54:*` 前綴，不受影響） |
| 純粹 N2 | J-54 golden 案留著沒用的 `none`、`t8` | 採用（刪掉，改成 `KERNEL_REQUIRE_OK(t5)`） |
| 純粹 N3 | `<cstddef>` 與 `Registry.hpp` 連續空行 | 採用 |
| 純粹 S1 | 「指紋看得到 X」的案例現在驗的是測試工具，單一欄位應直接讀公開讀取 | 不在本批：宣告第 7 節 J2 核准的是「案例保留、改呼叫」；改成直接斷言會改判定。轉主會話記後續 |
| 純粹 S2 | golden 是不透明的 SHA-256，建議改成可 diff 的文字 dump（Golden Master） | 不在本批，轉主會話記後續（測試工具的設計） |
| 純粹 S3 | `Relationships()` 沒有消費者，指紋也不收 | 不採用：使用者 12-01 #407 Q6 決定補這個讀取（消費者是 #407 的 `world_inspection` Module）；指紋不收關係表是使用者 11-29 #387 Q2 (B) |
| 純粹 S5 | `NamedSetInfo` 不帶成員、`Sets()`／`NamedSets()` 同詞異義 | 不在本批：形狀是第 5.4 節本卡自判、已隨核准；改名碰既有公開名，轉主會話記後續 |
| 純粹 S6 | 測試側 `Bytes` 是第三套編碼器，可改用 `Kernel::Hasher` | 不在本批：`Hasher` 對 `size_t` 的跨平台行為要另查，改了 golden 也要再重取；轉主會話記後續 |
| 純粹 N1／設計 nit | `FillSystemInfos` 名不符實 | 不改（既有的名字，本批只多填三張表）；記後續 |
| 純粹 N4、N5 | 指紋逐欄手寫、`"sees every field"` 言過其實；Kernel 自有條目靠字串辨認 | 不改（既有的案名與既有的 Kernel 常數），記後續 |

