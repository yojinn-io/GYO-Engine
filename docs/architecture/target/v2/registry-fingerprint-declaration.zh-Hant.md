# 事前宣告：`RegistryFingerprint()` 移出 Engine（`v8-arch-gyo2-registry-fingerprint`）

更新：2026-12-01（修訂 3）。Owner：Kernel（GYO2 主會話開出的任務卡）。**狀態：Q1 已定（A）；維修通道研究卡（#405）的結論 A' 併進本批（HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`）；Q2、Q3 照 A' 標成已涵蓋（第 13.1 節）。要使用者定的題目：無。等動工前核准，核准前不改程式。**

經過：
- 修訂 0（bd527be3）：照卡片寫，Q1 列 A／B1／B2／C 四個選項。
- 修訂 1（6d3c8c2d）：反映使用者對 Q1 的決定（side chat 轉主會話，gyo2 HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`）。B1、C 改標「11-29 已排除」；依 A 改寫第 1、5、6、13 節；Q2、Q3 重看後標成已被涵蓋、附出處。
- 修訂 2（53df407d）：主會話補正（使用者另開維修通道研究卡，HANDOFF `v8-arch-gyo2-maintenance-channel-research`；研究結論可能改變 Q1／Q2 的前提）。撤回修訂 1「Q2、Q3 已被涵蓋」的判斷，改標「暫停，等研究卡」；side chat 提出的疑點寫進第 3.4 節當待研究的題目，不下結論；第 12、13.2 節裡「不加公開讀取」改成等研究卡。Q1＝A 不變。
- **修訂 3（這一份）**：反映 #405 研究卡的結論，使用者選 A'（主會話轉來，HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`）。併進本批的：`FrozenRegistry` 補三個唯讀讀取（effect 的名單、具名元件集合的名單、配發器綁哪個 Resource）；owner 名單順序不補；Kernel 不算 hash（Q1＝A 照舊）。「維修通道 Module」另開一批，不在本批。改寫第 1、3.4、5、7、8、9、10、12、13 節；Q2、Q3 解除暫停，照 A' 標成已涵蓋。

基準：`gyo2` 38ffcb20。本稿所有檔名與行號照這一版；掃描一律用 `git grep`（不用 BSD `grep -P`），每次掃描都先用已知會命中的檔案確認掃描有效。

根據：
- HANDOFF `v8-arch-gyo2-kernel-relationship-q2`（使用者 2026-11-29，side chat 轉主會話）。#387 Q2 選 B（`RegistryFingerprint()` 不收關係表），同列末留下待查：現有的 `RegistryFingerprint()` 要不要移出 Engine。
- 使用者原話（同列）：「我說說我的想法，這個東西是外部測試用的話，保存位置就應該和Engine 機制無關，如果什麼都要往Engine裡面塞，就會誕生一堆奇怪的只。如果是那種注入的測試點，其實加也可以，但是必須寫明，同時用Log帶出來，出口入口都是同樣的路徑，不要額外在Engine上開洞。」
- HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`（使用者 2026-12-01，side chat 轉主會話）。原話：先是「？？？？這個不是訂過嗎？」（side chat 查了 `-kernel-relationship-q2`，確認方向 11-29 已定，剩下只是做法 1 還是做法 2），接著「選 A」。決定：`RegistryFingerprint` 從 Engine 拿掉，由測試自己從 `FrozenRegistry` 的公開資訊計算（做法 1）。比過的只有 A 與 B2；B1、C 在 11-29 已被使用者的原則排除。
- HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`（使用者 2026-12-01，side chat 轉主會話；審 #405 研究文件 `maintenance-channel-research.zh-Hant.md` 第 7、8 節）。原話：side chat 呈 A／B／C 後問「我想再一個東西，是我能不能把這個「維修通道」做成module？」；side chat 給 A'／A''／A''' 後：「照建議。」決定 A'：(1) 照研究的 A——`FrozenRegistry` 補三個唯讀讀取，owner 名單順序不補，Kernel 不算 hash，併進 #402；(2) 另開一批「維修通道 Module」（作者選用、只讀公開讀取面、經 Log 等出口送出），不在本批。
- HANDOFF `v8-arch-gyo2-net-relationship-qb`：關係的宣告收進 net 的協議雜湊（握手的結構校驗）。那是 net 的 `NetRegistry::Hash()`，和本卡無關（第 3.3 節確認沒有重用）。

使用者的核心（動手前寫一句，每一項都拿來對照）：**只給外部測試用的東西，不放在 Engine 的機制裡；真的要測試點，寫明、用 Log 帶出、出入口同一路徑，不在 Engine 另外開洞。**

---

## 1. 這一批做什麼（先用遊戲講）

一個遊戲啟動時，Kernel 把所有 Module 登記的元件、System、schedule 凍結成一份 Registry，再排出每張 schedule 的 Plan。現在 Kernel 還多做一件事：把整份 Registry 算成一個 SHA-256（`RegistryFingerprint()`），也把每張 Plan 各算一個（`Plan::fingerprint`），另外能印出一份 Plan 的文字報告（`ExportPlans()`）。

遊戲本身、權威、網路都不讀這三樣。兩端握手比的是權威 Module 的 consistency fingerprint 和 net 的協議雜湊，都是自己算的。讀這三樣的只有 Kernel 自己的測試：拿它當「整份 Registry 是不是一模一樣」的比對工具，檢查 id 不受連結順序影響、Plan 不受內部容器順序影響、三個平台算出同一個值。

方向 11-29 已經定了（`-kernel-relationship-q2`：只給外部測試用的東西不放在 Engine 機制裡），做法 12-01 定為 A（`-registry-fingerprint-q1`）：這個比對工具從 Kernel 的公開介面拿掉，搬到測試那一側，由測試自己從 Registry 公開的資訊算。12-01 維修通道研究卡的結論 A'（`-maintenance-channel-a-prime`）再加一件：測試自己算時有三樣 id 已經公開、卻沒有對照表（effect 的名字、具名元件集合的名單、配發器是哪個 Resource），這是 `FrozenRegistry` 的讀取面漏了，本批一起補上。本稿寫的是怎麼搬、補哪三個讀取、範圍到哪、哪些判定跟著變。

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
| 正式程式（`engine/`，Kernel 自己除外；`games/`；`tools/`） | **0** | **0** | **0**（`tests/common/orchestration/orchestration_guard.py:37` 的 O3 還**禁止**產品呼叫它） |
| CI（`.github/`） | 0 | 0 | 0 |
| Kernel 的測試 | 13 個檔，36 行 | 5 個檔 | 3 個檔 |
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

**Q2（範圍）：已被 A' 涵蓋，取 (b) 三樣一起搬。** 出處：HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime` 第 (1) 點「Kernel 不算 hash」；#405 `maintenance-channel-research.zh-Hant.md` 第 8 節 A 的第 1、4 點（「Kernel 不算 hash、不出報告」「hash、報告、dump 一律在 Engine 外」）與同節「對 #402：…Q2（三樣一起搬）不受影響」。`Plan::fingerprint` 是 hash、`ExportPlans()` 是報告，兩樣都在 A' 劃到 Engine 外的範圍內，不再交使用者選。三者也綁在一起：Registry 指紋把每張 Plan 的指紋文字算進去（`Fingerprint.cpp:283`），報告把 Registry 指紋印進去（`:292`）。

同類、本批不做的：`Plan::declaredEdges` 與 `NonDataflowEdges()`／`NonDataflowEdgesExtended()`（`Plan.hpp:68`、`:74-75`），讀者也只有測試。它們不是 hash 也不是報告，是 Scheduler 在解析順序時算出、存在 Plan 上的量測（`Scheduler.cpp:466`），A' 沒有涵蓋；搬走要動排序的程式。本卡不碰，交主會話（第 13.2 節）。

### 5.2 B2（做法 2）：比過、未選

照原話字面，Kernel 在 `BuildPlans` 成功時用 `Base::Log` 印指紋，測試裝 `SetLogHandler` 讀。出口（Log）與入口（測試讀 Log 的方式）就是所有 Engine 日誌的同一條路。未選的理由（記錄用）：
- 要推翻已核准的決定：Kernel 沒有 log 呼叫是 error-handling DI 2，守衛 K6（`kernel_guard.py:52-54`、`:118-119`）連 `engine/base/Log.hpp` 的 include 都擋。
- 會打破 `kernel.el-silent`：預設的 handler 不分級別、每一行都寫 stderr（`engine/core/base/include/engine/base/Log.hpp` 的 `DefaultLogHandler`），而 `silent_cases.txt` 的案例都會建 Plan。
- 每一次 `BuildPlans`（含動態插入的之後一輪）都多算一次 SHA-256 並寫一行，只為了測試；A 不必付這些就做得到。

### 5.3 改多少（A'：A(b)＋三個讀取）

| | A(b) |
|---|---|
| Kernel 程式 | −約 330 行（`Fingerprint.cpp` 只剩 `Fingerprint::Text()` 約 5 行，可併進 `Registry.cpp` 後刪檔，實作時判；`Registry.hpp`、`RegistryData.hpp`、`Registry.cpp`、`Plan.hpp` 各幾行）；＋約 30 行（第 5.4 節的三個讀取與兩個 `*Info`） |
| 測試程式 | ＋1 個標頭（約 120 行）；24 處改：R 換成測試側的指紋；P 改用測試側的 Plan 指紋或直接讀 `Plan` 的公開欄位（`steps`、`hookRoundLimit`）；E 只留讀公開欄位的那幾行（`declaredEdges`、`NonDataflowEdges()` 已經是公開的，`CoverageTests.cpp:306-308`、`SchedulerTests.cpp:639-640`） |
| golden | Registry 3＋1＋1＋1 份、Plan 3＋1 份重取 |
| 突變 | 退 22、改 1、新加 5（第 8.2 節） |
| 守衛 | orchestration O3 拿掉 `ExportPlans(` 與它的樣本（`orchestration_guard.py:11`、`:37`；`test_orchestration_guard.py:85`） |
| 推翻既有決定 | 否 |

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
| `Effects()` | `RegistryData::effects`（`EffectRecord{name, owner}`，`detail/RegistryData.hpp:42-45`） | `[rf-effects]`：兩個 owner 各登記 effect，`Effects()[id]` 的名字與 owner 對得上 `SystemInfo::effects` 的 id；之後一輪加的 effect 接在後面。突變 `rf-effect-owner-swapped`、`rf-effect-infos-not-rebuilt` |
| `NamedSets()` | `RegistryData::namedSets`（`NamedSetRecord`，`:47-54`） | `[rf-named-sets]`：`NamedSets()[id]` 的名字與 owner 對得上 `AccessSet::setReads` 的 id；成員仍由 `SetMembers` 讀；之後一輪加的集合接在後面。突變 `rf-named-set-name-wrong`、`rf-named-set-infos-not-rebuilt` |
| `Allotter()` | `RegistryData::allotter`（`std::optional<ResourceId>`，`:185`） | `[rf-allotter]`：沒宣告時 `nullopt`；宣告後等於 `ResourceIdOf<T>()`。突變 `rf-allotter-always-none` |

本卡自己判的形狀（有異議再改）：
- `NamedSetInfo` 不帶成員：成員已經有 `SetMembers(SetId)`，再放一份是同一資料兩個入口。
- 不另開 owner 名單的讀取（A' 第 (1) 點）。
- `Effects()` 不含 Kernel 的 `Diagnostics`：它不是 `Registrar::Effect` 登記的（`Registry.hpp:163-164`），在存取集合裡是 `diagnostics` 旗標。


## 6. 為什麼 A 做得到（記錄用；Q1 已定）

1. 三樣的讀者只有測試（第 3.2 節，正式程式 0），而測試從公開資訊就算得出來（第 3.4 節），不需要任何 Engine 的洞或 seam。
2. 別家（第 4 節）：ECS 核心都沒有整份 Registry 的 hash；Bevy 驗順序是測試自己讀公開結果比。GYO 的握手 hash 已經在權威與 net。
3. spec C.2 第 5 點原本的兩個用途，「兩端比對」已搬到權威（P6），只剩「診斷」與 golden；診斷要的話，工具或測試從公開資訊印即可。

## 7. 判定（改判定的檢證）

A 會改 golden 的值、刪掉一些案例或檢查。逐項寫：守的性質、放寬面、收緊面、是否另有判定守著、證據。

| # | 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著？ | 證據 |
|---|---|---|---|---|---|---|
| J1 | J-18 跨平台與反序連結的 golden（`RegistryTests.cpp:43`）、J-20 三份 golden（`SchedulerTests.cpp:154`）、`InitialValueTests.cpp:650`、`HookFlushTests.cpp:918` 的值 | R-1、D-1：同樣的登記在三個平台、兩種連結順序得到同一份 Registry 與 Plan | 只剩 owner 名單的順序算不進（A' 不補，第 3.4 節）。effect 名字、具名集合名單、配發器經第 5.4 節的讀取照樣算進 | 每個 `*Info`（含新的 `EffectInfo`、`NamedSetInfo`）的 `owner` 字串逐筆算進（現在只算一次名單） | owner 順序：每筆的 owner 都在指紋裡，owner 名單只是它們第一次出現的順序；owner 順序決定的是 id，id 已經在指紋裡（R-1 的 J-18 檢查 id 本身，`RegistryTests.cpp:43-62`） | 實作第 2 步在三個平台的 L1 各跑一次，值相同、且 J-18 在反序執行檔也通過，才寫進 golden |
| J2 | 指紋本身的涵蓋（`CoverageTests.cpp:253`、`RegistryTests.cpp:123`、`:132`、`MessageCursorTests.cpp:519`、`ObserverTests.cpp:835`、`:932`、`InitialValueTests.cpp:583`、`:635`、`ConditionValueTests.cpp:92`、`HookFlushTests.cpp:509`） | 「Registry 指紋看得到每個欄位」：原本是為了兩端比對時，欄位不同會被發現（H-4） | 這些案例改成檢查測試側的指紋；它變成測試工具的自我檢查，不再是 Engine 的契約 | 無 | 兩端比對搬到權威後，涵蓋由權威守：`tests/common/authority/ConsistencyTests.cpp:229`（each item of the fingerprint's content is in it）、`:365`（條件的值）、`:475`（上限、Runs、寫入、hook 順序、observer 存取、`InitialValue`）；`authority_mutations.json` 有 29 隻打在 `ServerAuthorityStrategy.cpp` 的指紋內容（`au-fp-*`） | 案例保留、改呼叫（讓測試側的指紋本身有人驗）；`ConditionValueTests` 的性質（值進 `Identity()`）另由權威 `:365` 守 |
| J3 | J-55 的格式版本（`SpawnRejectTests.cpp:805`）、J-54 的 `version == 9U`、`RegistryTests.cpp:65`、`InitialValueTests.cpp:610`、`HookFlushTests.cpp:541` | 格式改了就換版本，舊值不會被當成新內容 | 拿掉：測試側的指紋只在同一個 commit 裡和 golden 比，沒有跨版本的讀者 | 無 | 不需要：版本的讀者（兩端比對）不存在 | J-55 案例刪除（只剩版本檢查）；其餘案例只拿掉版本那一行 |
| J4 | 不變性的等式：J-20 打亂容器（`SchedulerTests.cpp:170`）、`RegistryTests.cpp:94`、DI-KS 4／26／3（`RegistrationRoundTests.cpp:239`、`:283`、`:294`）、`InitialValueTests.cpp:647`、BU-3（`FinishRecord.cpp:92`） | D-1、DI-KS 3、4、26 | 和 J1 同樣四樣算不進 | 同 J1 | 同 J1 | 等式本身不改，只換成測試側的指紋；`rs-iv-fb5-sort-tiebreak-dropped`（改 `Registry.cpp`）照樣要被 `:647` 殺 |
| J5 | Plan 報告的文字（`SchedulerTests.cpp:628`、`CoverageTests.cpp:296`、`HookFlushTests.cpp:509`、`:918` 的報告部分） | 報告的格式（版本行、上限那一行的位置、百分比的四捨五入） | 拿掉：報告不存在了 | 無 | 不需要：沒有讀者。報告背後的數字（`declaredEdges`、`NonDataflowEdges()`、`hookRoundLimit`）案例裡已經直接讀公開欄位，留下 | 只刪讀報告文字的檢查 |

## 8. 測試與突變

### 8.1 測試

- 新增：`tests/common/kernel/RegistryFingerprint.hpp`（測試側的 Registry 指紋與 Plan 指紋；只讀公開資訊）。它沒有獨立的案例：J2 那些案例就是它的檢查。
- 新增案例（`RegistryTests.cpp`，標記 `[rf-…]`）：`[rf-effects]`、`[rf-named-sets]`、`[rf-allotter]`（第 5.4 節）。案例名以 `DI-KS 25:` 開頭，照既有 DI-KS 25 案例的命名。
- 改：第 3.2 節表裡的 24 處。案例名字不變。
- 刪：J-55 一案（只剩版本檢查）；報告文字的檢查（J5）。
- `FinishRecord.cpp`（BU-3）：改用測試側的指紋，量測的數字不受影響（計時是 `FinishRecord.cpp:82-85`，指紋在計時之後的 `:92`）。
- 驗收：L1 三平台（linux-x64、windows-x64、macos-arm64）全綠；`gyo_kernel_tests` 與 `gyo_kernel_tests_reversed`（`kernel.J-18_link_order`）都通過同一個 golden；`kernel.el-silent` 照樣通過；`kernel_guard.py`、`kernel_symbols.py`、`orchestration_guard.py` 照樣通過。

### 8.2 突變（`docs/architecture/plans/kernel/scripts/mutations.json`；D184：只跑相關的）

38ffcb20 有 744 隻，碰到這三樣的 23 隻：

| 處理 | 隻數 | id |
|---|---|---|
| 退役：`find` 在 `Fingerprint.cpp` 的 Registry 指紋內容，程式拿掉後不存在 | 13 | `rs-adv-fp-hook-access-dropped`、`rs-iv-ff1-registry-section-dropped`、`rs-iv-ff2-registry-request-not-hashed`、`rs-iv-fb7-registry-target-not-hashed`、`rs-iv-registry-version-1`、`hf-registry-schedule-field`、`hf-registry-fp-schedule-field-when-declared`、`ks-s11-thread-bound-not-hashed`、`ks-s11-annotated-writes-not-hashed`、`msg-capacity-not-in-registry-fp`、`obs-fingerprint-no-observers`、`obs-registry-fp-no-events`、`obs-registry-fp-no-access` |
| 退役（Q2 (b)）：Plan 指紋 | 5 | `hf-plan-fp-no-limit`、`hf-plan-fp-presence-only`、`hf-plan-fp-unset-as-default`、`hf-plan-fp-value-shifted`、`sr-plan-version-not-bumped` |
| 退役（Q2 (b)）：報告 | 4 | `hf-export-no-limit`、`hf-export-version-kept`、`hf-export-limit-line-moved`、`ks-s11-export-runner-back` |
| 留下、改 expect | 1 | `rs-iv-fb5-sort-tiebreak-dropped`（改的是 `Registry.cpp` 的排序平手；expect 的 `RegistryFingerprint\(\)` 改成新的呼叫字面） |

退役的 22 隻驗的都是「指紋函式本身涵蓋某欄位」或「報告的格式」，對應的 Engine 性質見第 7 節 J2、J5。突變執行器只改 Engine 的原始碼，不改測試；測試側的指紋不再有突變。這是放寬面，第 7 節 J2 寫了另由權威守。

新加（前綴 `rf-`，打在 `Registry.cpp` 的三個讀取與表的重建）：`rf-effect-owner-swapped`、`rf-effect-infos-not-rebuilt`、`rf-named-set-name-wrong`、`rf-named-set-infos-not-rebuilt`、`rf-allotter-always-none`，各自要被第 5.4 節表裡的案例殺。名字與 `find` 實作時照程式定。

跑法：實作完跑新加的 5 隻與 `rs-iv-fb5-sort-tiebreak-dropped`（都要 killed），加上 `find` 落在改動範圍內的既有突變（實作時用 `git grep` 對照 `Registry.cpp`、`Registry.hpp`、`Plan.hpp`、`RegistryData.hpp` 的改動行列出）。重活放在 Linux 主機（`~/Workspace/registry-fingerprint`）。

## 9. DI／RC

### 9.1 kernel 頁（`docs/architecture/target/kernel.zh-Hant.md`）要改的（草稿；最終文字合併前核准時定）

| 條文 | 現在的字面（摘） | 改成 |
|---|---|---|
| DI-KS 3（`:26-27`） | 守衛列「J-18『Registry 指紋看得到 threadBound』『看得到 annotatedWrites』與 Plan 匯出整行 schedule 的檢查」；衍生欄位「（存取集合、effects、平手、Plan、順序圖、指紋）」 | 守衛改成「J-18、J-20 用測試側的指紋（`tests/common/kernel/RegistryFingerprint.hpp`，只讀 `FrozenRegistry` 的公開資訊）比對」；衍生欄位拿掉「指紋」 |
| DI-KS 15（`:73`）職責清單 (9) | 「唯讀的登記表、Registry 與 Plan 指紋」 | 「唯讀的登記表」。不是清單多一項，是少半項；加一句「整份 Registry 的指紋是測試的工具，不在 Kernel（`v8-arch-gyo2-registry-fingerprint`）」 |
| DI-KS 25（`:109`） | `FrozenRegistry` 交出的列表末尾「Plan、平手、指紋」；列表裡沒有 effect、具名集合的名單、配發器 | 拿掉「指紋」；補「effect（名字、owner）、具名元件集合（名字、owner；成員經 `SetMembers`）、配發器是哪個 Resource（`Allotter()`）」；守衛補 `[rf-…]` 三案與 `rf-` 突變（`v8-arch-gyo2-maintenance-channel-a-prime`） |
| DI-KS 26（`:112`） | 「指紋跟著重算，不保證兩端一致」 | 拿掉這一句（Kernel 沒有指紋了） |
| DI-KS 29（`:122`） | 「兩個元件照一般元件進 Registry 指紋，關係表本身不進（使用者 Q2 (B)）」 | 「關係表不在 Kernel 的任何指紋裡（Kernel 沒有 Registry 指紋，`v8-arch-gyo2-registry-fingerprint`；Q2 (B) 的結論不變）」 |
| DI-KS 1（`:19`）、DI-KS 14 附近（`:54`）、`:70` | 提到「指紋」的守衛描述 | 實作時逐條看：講的是權威的 consistency fingerprint 的不動；講 Kernel 指紋的改成測試側 |

### 9.2 本卡自己判的

- **K9 不加 `RegistryFingerprint`。** K9（`kernel_guard.py:149`）列的是搬到別層的**概念**（區、權威、回滾、C 指紋），防的是那些概念回到 Kernel。測試的比對工具不是上層的概念；照 P5 不加防誤用的守衛，回來了由審查抓。
- **orchestration O3 拿掉 `ExportPlans(`。** 名字不存在了，留著是死規則；同時拿掉 `test_orchestration_guard.py:85` 的樣本。O3 守的契約（產品不排 System）不變，`Plans(`、`PlanOf(` 等照舊。
- 測試側的檔名用 `RegistryFingerprint.hpp`、函式名 `RegistryFingerprintOf`：案例名字裡已經叫「Registry fingerprint」，不改名就不動 ctest 名字。

### 9.3 其他文件

- `docs/architecture/plans/kernel/spec.zh-Hant.md:396`（C.2 第 5 點）、`:403`（R-1）、`:512`（D-1）、`:1088`（J-18）：是凍結的舊規格，不改寫；kernel 頁的 DI-KS 3 寫明現在的守法。
- `kernel-mutation-subsumption-report.zh-Hant.md:262`、`:281`：當時的紀錄，不改。
- 當時的宣告（`kernel-nested-schedule-declaration`、`kernel-relationship-general-declaration`、`mode-config-declaration`）與 dev_log：不改寫。
- dev_log：實作完成時寫一份（和實作同一個變更）。
- HANDOFF：主會話記。

### 9.4 RC（`docs/cross-component-rules.md`）

不改。`git grep -n -i "fingerprint\|指紋" -- docs/cross-component-rules.md` 沒有命中（正例：同檔 `CCR-1` 命中 8 行，掃描有效）。

## 10. 子批、模型與檔位

上段（動 Kernel 的公開介面）。

```
v8-arch-gyo2-registry-fingerprint
├─ 0  high｜FrozenRegistry 補三個讀取＋[rf-…] 三案＋rf- 突變 5 隻
├─ 1  high｜加測試側指紋＋改 24 處呼叫，Kernel 的指紋先不動（兩邊並存，值對照）
├─ 2  high｜Kernel 拿掉三樣、重取 golden、改突變清單與 O3
├─ 3  medium｜kernel 頁 DI-KS、dev_log
└─ 4  high｜審查：設計審查＋純粹 Code Review
```

| 步 | 內容 | 實作者 | 審查／驗證 |
|---|---|---|---|
| 0 | 第 5.4 節的三個讀取、兩個 `*Info`；`[rf-…]` 三案；`rf-` 突變實跑要 killed | 本卡（Opus／high） | — |
| 1 | 測試側的指紋（讀第 0 步的三個讀取）與呼叫點；暫時兩邊並存，在本機與 Linux 主機各跑一次，確認新舊都穩定（新值在正序與反序執行檔相同） | 本卡（Opus／high） | — |
| 2 | 拿掉 Kernel 的三樣；golden 用 L1 三平台的實際值；突變照第 8.2 節；`rs-iv-fb5-sort-tiebreak-dropped` 實跑要 killed | 本卡（Opus／high） | 改判定的檢證：驗證者 Opus／high（照實際資料確認第 7 節 J1～J5，特別是 J1 的放寬面是否另有判定守著） |
| 3 | kernel 頁、dev_log | 本卡（Opus／medium） | — |
| 4 | 審查 | — | 設計審查 Opus／high；純粹 Code Review Fable／high（只給 git 範圍） |

## 11. 協調

- 和實作中的 I1 #390、B2 #394、#400 不碰同一批檔：`gh pr diff --name-only` 三個 PR 都沒有 `engine/ecs/kernel`、`tests/common/kernel`、`docs/architecture/plans/kernel/scripts/mutations.json`（#394 動 `tests/common/render/*_mutations.json`，#400 動 `games/object_fps_pvp/docs/mutations.json`，都是別的清單）。其他開著、base 是 `gyo2` 的 PR（#384、#397）也沒有 Kernel 的檔。
- 可能撞的：之後任何動 Kernel 測試或 kernel 突變清單的批。動工時先 `git fetch`＋`merge` 跟上 `gyo2`，再看一次。
- #405（維修通道研究卡）只動 `docs/architecture/target/v2/maintenance-channel-research.zh-Hant.md`，不碰本批的檔。之後的「維修通道 Module」批會讀第 5.4 節的三個讀取；A' 列的「#402 的測試側指紋要不要改經這個 Module 取資料」由那一批答，本批照第 5.1 節直接讀 `FrozenRegistry`。
- net 批（`-net-relationship-qb`）的協議雜湊與權威的 consistency fingerprint 不受影響（第 3.3 節）。

## 12. 停止條件

- 第 1 步發現測試側的指紋在兩個執行檔或三個平台算出不同的值 → 停，回報（表示有 Kernel 的公開資訊不決定性，那是 Kernel 的缺陷，另開）。
- 第 1 步發現 owner 名單的順序影響了 id 以外的行為、又沒有判定守著 → 停，回報。
- 任何一步需要在 Kernel 加 test seam、Log、hash，或第 5.4 節三個以外的公開讀取 → 停（違反 Q1＝A 或超出 A'）。
- `rs-iv-fb5-sort-tiebreak-dropped` 實跑沒被殺 → 停。
- 估時：第 0 步約 1.5 小時，第 1、2 步約 3 小時，合計約 4.5 小時；超過 1.5 倍（約 6.75 小時）停下回報。

## 13. 要使用者定的，與本卡自己判的

### 13.1 要使用者定的

| 題 | 狀態 | 出處 |
|---|---|---|
| Q1 選哪個做法 | **已定：A**（使用者 2026-12-01） | HANDOFF `v8-arch-gyo2-registry-fingerprint-q1` |
| Q2 範圍：(a) 只搬 `RegistryFingerprint()`／(b) 連 `Plan::fingerprint`、`ExportPlans()` | **已涵蓋：(b)**。A' 的「Kernel 不算 hash」與研究 A 的「hash、報告、dump 一律在 Engine 外」（第 5.1 節） | HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`；#405 研究第 8 節 A |
| Q3 刪 J-55 一案與版本檢查（J3）、刪報告文字的檢查（J5） | **已涵蓋**：被刪的檢查驗的是 Q1、Q2 拿掉的東西本身（Engine 指紋的格式版本、`ExportPlans` 的文字），東西不在了檢查就沒有對象。照改判定的檢證，由第 2 步的驗證者（Opus／high）用實際資料核對第 7 節 J1～J5 | Q1、Q2 的決定；第 7 節 |
| 第 3.4 節的疑點（四樣讀不到是不該公開還是讀取面有漏） | **已定**：三樣是漏、補上；owner 名單順序不補 | HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime` |

**要使用者定的題目：無。只剩動工前核准。**

### 13.2 本卡自己判的（有異議再改）

- 第 5.4 節三個讀取的名字與形狀（`NamedSetInfo` 不帶成員、`Effects()` 不含 `Diagnostics`）。
- K9 不加名字；O3 拿掉 `ExportPlans(`。
- 測試側的檔名與函式名沿用「Registry fingerprint」。
- `Plan::declaredEdges` 與 `NonDataflowEdges*`：不在本批（不是 hash 也不是報告，A' 沒涵蓋；搬走要動 Scheduler 的排序程式）；交主會話另排。

## 14. 檢查與核准

- 修訂 0：照卡片寫。沒有跑敵對式檢查（卡片沒有要求；要跑的話照 navigator：Opus／high，脈絡分離，只給本稿與原要求）。
- 修訂 1：Q1 已定（A），Q2、Q3 標成被涵蓋（第 13.1 節）。
- 修訂 2：Q2、Q3 改成暫停、等研究卡；第 3.4 節加待研究的題目。
- 修訂 3：反映 A'——補三個讀取（第 5.4 節）、J1 放寬面縮成 owner 名單順序、Q2／Q3 標成已涵蓋、估時 4.5 小時。
- 規則對照（HANDOFF `-registry-fingerprint-q1` 已記）：修訂 0 把 11-29 已排除的 B1、C 重新列成選項。該抓到的＝`check-history-before-judging`（判斷前先翻 HANDOFF 決定表）；實際抓到的＝使用者。
- 動工前核准：等使用者在主會話核准。核准前不改程式。
