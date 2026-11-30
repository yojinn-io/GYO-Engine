# 事前宣告：`RegistryFingerprint()` 移出 Engine（`v8-arch-gyo2-registry-fingerprint`）

更新：2026-12-01（修訂 2）。Owner：Kernel（GYO2 主會話開出的任務卡）。**狀態：Q1 已定（A）；Q2、Q3 暫停，等維修通道研究卡（HANDOFF `v8-arch-gyo2-maintenance-channel-research`）。實作也等研究卡回來；核准前不改程式。**

經過：
- 修訂 0（bd527be3）：照卡片寫，Q1 列 A／B1／B2／C 四個選項。
- 修訂 1（6d3c8c2d）：反映使用者對 Q1 的決定（side chat 轉主會話，gyo2 HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`）。B1、C 改標「11-29 已排除」；依 A 改寫第 1、5、6、13 節；Q2、Q3 重看後標成已被涵蓋、附出處。
- **修訂 2（這一份）**：主會話補正（使用者另開維修通道研究卡，HANDOFF `v8-arch-gyo2-maintenance-channel-research`；研究結論可能改變 Q1／Q2 的前提）。撤回修訂 1「Q2、Q3 已被涵蓋」的判斷，改標「暫停，等研究卡」；side chat 提出的疑點寫進第 3.4 節當待研究的題目，不下結論；第 12、13.2 節裡「不加公開讀取」改成等研究卡。Q1＝A 不變。

基準：`gyo2` 38ffcb20。本稿所有檔名與行號照這一版；掃描一律用 `git grep`（不用 BSD `grep -P`），每次掃描都先用已知會命中的檔案確認掃描有效。

根據：
- HANDOFF `v8-arch-gyo2-kernel-relationship-q2`（使用者 2026-11-29，side chat 轉主會話）。#387 Q2 選 B（`RegistryFingerprint()` 不收關係表），同列末留下待查：現有的 `RegistryFingerprint()` 要不要移出 Engine。
- 使用者原話（同列）：「我說說我的想法，這個東西是外部測試用的話，保存位置就應該和Engine 機制無關，如果什麼都要往Engine裡面塞，就會誕生一堆奇怪的只。如果是那種注入的測試點，其實加也可以，但是必須寫明，同時用Log帶出來，出口入口都是同樣的路徑，不要額外在Engine上開洞。」
- HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`（使用者 2026-12-01，side chat 轉主會話）。原話：先是「？？？？這個不是訂過嗎？」（side chat 查了 `-kernel-relationship-q2`，確認方向 11-29 已定，剩下只是做法 1 還是做法 2），接著「選 A」。決定：`RegistryFingerprint` 從 Engine 拿掉，由測試自己從 `FrozenRegistry` 的公開資訊計算（做法 1）。比過的只有 A 與 B2；B1、C 在 11-29 已被使用者的原則排除。
- HANDOFF `v8-arch-gyo2-net-relationship-qb`：關係的宣告收進 net 的協議雜湊（握手的結構校驗）。那是 net 的 `NetRegistry::Hash()`，和本卡無關（第 3.3 節確認沒有重用）。

使用者的核心（動手前寫一句，每一項都拿來對照）：**只給外部測試用的東西，不放在 Engine 的機制裡；真的要測試點，寫明、用 Log 帶出、出入口同一路徑，不在 Engine 另外開洞。**

---

## 1. 這一批做什麼（先用遊戲講）

一個遊戲啟動時，Kernel 把所有 Module 登記的元件、System、schedule 凍結成一份 Registry，再排出每張 schedule 的 Plan。現在 Kernel 還多做一件事：把整份 Registry 算成一個 SHA-256（`RegistryFingerprint()`），也把每張 Plan 各算一個（`Plan::fingerprint`），另外能印出一份 Plan 的文字報告（`ExportPlans()`）。

遊戲本身、權威、網路都不讀這三樣。兩端握手比的是權威 Module 的 consistency fingerprint 和 net 的協議雜湊，都是自己算的。讀這三樣的只有 Kernel 自己的測試：拿它當「整份 Registry 是不是一模一樣」的比對工具，檢查 id 不受連結順序影響、Plan 不受內部容器順序影響、三個平台算出同一個值。

方向 11-29 已經定了（`-kernel-relationship-q2`：只給外部測試用的東西不放在 Engine 機制裡），做法 12-01 定為 A（`-registry-fingerprint-q1`）：這個比對工具從 Kernel 的公開介面拿掉，搬到測試那一側，由測試自己從 Registry 公開的資訊算。本稿寫的是怎麼搬、範圍到哪、哪些判定跟著變。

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

所以照現在的讀取面，測試自己算時這四樣算不進去（第 7 節 J1 寫放寬面與誰另外守著）。

**待研究的題目（不下結論；交 HANDOFF `v8-arch-gyo2-maintenance-channel-research`）**：這四樣——owner 名單的順序、effect 的名字、全部具名集合的名單、配發器綁哪個 Resource——外部讀不到，是**本來就不該公開**，還是 **`FrozenRegistry` 的讀取面有漏**？
- 修訂 0 把「補公開讀取」當成「為外部測試在 Engine 開洞」；side chat 指出兩件事沒有分開討論：若作者寫除錯工具、編輯器時合理需要這四樣，補上是讓 `FrozenRegistry` 完整（DI-KS 25 的唯讀登記表），不是替測試開洞。
- 這一題的答案會改變第 7 節 J1 的放寬面（補上就沒有放寬面）、第 12 節的停止條件與第 13.2 節的自判；研究卡回來前三處都不定。
- 也和研究卡的主題「要不要留維修通道（ECS 的 hash／內省），別家怎麼做」相連：若結論是留，Q1、Q2 的前提要重看。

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
1. 測試那一側加一個只有標頭的檔案 `tests/common/kernel/RegistryFingerprint.hpp`，提供 `RegistryFingerprintOf(const FrozenRegistry&)`，只讀第 3.4 節的公開資訊，用 `Engine::Base::Sha256`（`GYO::Kernel` 已經 `PUBLIC` 連 `GYO::Base`，`engine/ecs/kernel/CMakeLists.txt:25`）。回傳 64 位十六進位字串，不帶格式版本（只在同一個 commit 裡和 golden 比，版本沒有讀者）。
2. Kernel 拿掉第 3.1 節的三樣（範圍見下面的 Q2）。`struct Fingerprint` 留下（`World::Summary`、權威用）。
3. 測試的呼叫點從 `x.registry->Frozen().RegistryFingerprint()` 改成 `RegistryFingerprintOf(x.registry->Frozen())`；案例名字不改，所以 ctest 的名字（`J-18:*`、`J-20:*` 等）不變。golden 重取一次（判定的變更見第 7 節）。

**Q2（範圍）：暫停，等維修通道研究卡（HANDOFF `v8-arch-gyo2-maintenance-channel-research`）。** 下面是修訂 0 的比較，保留當研究卡回來後的材料；修訂 1 寫的「已被 11-29 的判準涵蓋」撤回。

`Plan::fingerprint` 與 `ExportPlans()` 和 `RegistryFingerprint()` 是同一類：正式程式沒人讀（第 3.2 節），只有 Kernel 的測試讀；`ExportPlans` 甚至被 orchestration 守衛禁止產品呼叫。三者也綁在一起：Registry 指紋把每張 Plan 的指紋文字算進去（`Fingerprint.cpp:283`），報告把 Registry 指紋印進去（`:292`）。只搬一樣時，報告還要先改格式（7→8），之後再搬時把 J-54／J-55／J-20 再改一次。

| | (a) 只搬 `RegistryFingerprint()` | (b) 三樣一起搬（修訂 0 的推薦） |
|---|---|---|
| Kernel 公開介面 | 拿掉 1 個函式 | 拿掉 2 個函式＋`Plan::fingerprint` 欄位 |
| 測試 | 用到 R 的 20 處 | 24 處 |
| 突變 | 退 13、改 2 | 退 22、改 1 |

（(a) 的細節：Kernel 只拿掉 `:73-87`、`:220-285` 與報告的 `registry` 那一行，報告格式 7→8；測試只改用到 R 的 20 處；突變退 13 隻、改 2 隻。）

同類、本批不做的：`Plan::declaredEdges` 與 `NonDataflowEdges()`／`NonDataflowEdgesExtended()`（`Plan.hpp:68`、`:74-75`），讀者也只有測試與報告。它們由 Scheduler 在解析順序時算出（`Scheduler.cpp:466`），搬走要動排序的程式，和本批「只搬指紋」的大小不同。要不要動也看研究卡的結論；本卡不碰。

### 5.2 B2（做法 2）：比過、未選

照原話字面，Kernel 在 `BuildPlans` 成功時用 `Base::Log` 印指紋，測試裝 `SetLogHandler` 讀。出口（Log）與入口（測試讀 Log 的方式）就是所有 Engine 日誌的同一條路。未選的理由（記錄用）：
- 要推翻已核准的決定：Kernel 沒有 log 呼叫是 error-handling DI 2，守衛 K6（`kernel_guard.py:52-54`、`:118-119`）連 `engine/base/Log.hpp` 的 include 都擋。
- 會打破 `kernel.el-silent`：預設的 handler 不分級別、每一行都寫 stderr（`engine/core/base/include/engine/base/Log.hpp` 的 `DefaultLogHandler`），而 `silent_cases.txt` 的案例都會建 Plan。
- 每一次 `BuildPlans`（含動態插入的之後一輪）都多算一次 SHA-256 並寫一行，只為了測試；A 不必付這些就做得到。

### 5.3 改多少（A(b)；Q2 暫停，數字照 (b) 列）

| | A(b) |
|---|---|
| Kernel 程式 | −約 330 行（`Fingerprint.cpp` 只剩 `Fingerprint::Text()` 約 5 行，可併進 `Registry.cpp` 後刪檔，實作時判；`Registry.hpp`、`RegistryData.hpp`、`Registry.cpp`、`Plan.hpp` 各幾行） |
| 測試程式 | ＋1 個標頭（約 120 行）；24 處改：R 換成測試側的指紋；P 改用測試側的 Plan 指紋或直接讀 `Plan` 的公開欄位（`steps`、`hookRoundLimit`）；E 只留讀公開欄位的那幾行（`declaredEdges`、`NonDataflowEdges()` 已經是公開的，`CoverageTests.cpp:306-308`、`SchedulerTests.cpp:639-640`） |
| golden | Registry 3＋1＋1＋1 份、Plan 3＋1 份重取 |
| 突變 | 退 22、改 1（第 8.2 節） |
| 守衛 | orchestration O3 拿掉 `ExportPlans(` 與它的樣本（`orchestration_guard.py:11`、`:37`；`test_orchestration_guard.py:85`） |
| 推翻既有決定 | 否 |

## 6. 為什麼 A 做得到（記錄用；Q1 已定）

1. 三樣的讀者只有測試（第 3.2 節，正式程式 0），而測試從公開資訊就算得出來（第 3.4 節），不需要任何 Engine 的洞或 seam。
2. 別家（第 4 節）：ECS 核心都沒有整份 Registry 的 hash；Bevy 驗順序是測試自己讀公開結果比。GYO 的握手 hash 已經在權威與 net。
3. spec C.2 第 5 點原本的兩個用途，「兩端比對」已搬到權威（P6），只剩「診斷」與 golden；診斷要的話，工具或測試從公開資訊印即可。

## 7. 判定（改判定的檢證）

A 會改 golden 的值、刪掉一些案例或檢查。逐項寫：守的性質、放寬面、收緊面、是否另有判定守著、證據。

| # | 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著？ | 證據 |
|---|---|---|---|---|---|---|
| J1 | J-18 跨平台與反序連結的 golden（`RegistryTests.cpp:43`）、J-20 三份 golden（`SchedulerTests.cpp:154`）、`InitialValueTests.cpp:650`、`HookFlushTests.cpp:918` 的值 | R-1、D-1：同樣的登記在三個平台、兩種連結順序得到同一份 Registry 與 Plan | 測試側的指紋算不進 owner 名單的順序、effect 名字、具名集合的完整名單、配發器（第 3.4 節） | 每個 `*Info` 的 `owner` 字串逐筆算進（現在只算一次名單） | effect：id 在每個 System 的 `effects` 裡照樣算進；`RegistrationRoundTests.cpp:294`（DI-KS 3）檢查第二輪不動既有 effects。具名集合：被讀到的用 `setReads`＋`SetMembers` 算進（成員順序照樣在指紋裡）；沒被任何 System 讀到的集合沒有行為；`CoverageTests.cpp:127-129` 另查成員數。配發器：`.Allotter<` 的案例在 9 個測試檔（Executor、InitialValue、RegistrationRound、Relationship、Scheduler、Signature、Skeleton、SpawnReject 與 `WorldTestSupport.hpp`）。owner 順序：每筆的 owner 都在指紋裡，owner 名單只是它們第一次出現的順序 | 實作第 2 步在三個平台的 L1 各跑一次，值相同、且 J-18 在反序執行檔也通過，才寫進 golden |
| J2 | 指紋本身的涵蓋（`CoverageTests.cpp:253`、`RegistryTests.cpp:123`、`:132`、`MessageCursorTests.cpp:519`、`ObserverTests.cpp:835`、`:932`、`InitialValueTests.cpp:583`、`:635`、`ConditionValueTests.cpp:92`、`HookFlushTests.cpp:509`） | 「Registry 指紋看得到每個欄位」：原本是為了兩端比對時，欄位不同會被發現（H-4） | 這些案例改成檢查測試側的指紋；它變成測試工具的自我檢查，不再是 Engine 的契約 | 無 | 兩端比對搬到權威後，涵蓋由權威守：`tests/common/authority/ConsistencyTests.cpp:229`（each item of the fingerprint's content is in it）、`:365`（條件的值）、`:475`（上限、Runs、寫入、hook 順序、observer 存取、`InitialValue`）；`authority_mutations.json` 有 29 隻打在 `ServerAuthorityStrategy.cpp` 的指紋內容（`au-fp-*`） | 案例保留、改呼叫（讓測試側的指紋本身有人驗）；`ConditionValueTests` 的性質（值進 `Identity()`）另由權威 `:365` 守 |
| J3 | J-55 的格式版本（`SpawnRejectTests.cpp:805`）、J-54 的 `version == 9U`、`RegistryTests.cpp:65`、`InitialValueTests.cpp:610`、`HookFlushTests.cpp:541` | 格式改了就換版本，舊值不會被當成新內容 | 拿掉：測試側的指紋只在同一個 commit 裡和 golden 比，沒有跨版本的讀者 | 無 | 不需要：版本的讀者（兩端比對）不存在 | J-55 案例刪除（只剩版本檢查）；其餘案例只拿掉版本那一行 |
| J4 | 不變性的等式：J-20 打亂容器（`SchedulerTests.cpp:170`）、`RegistryTests.cpp:94`、DI-KS 4／26／3（`RegistrationRoundTests.cpp:239`、`:283`、`:294`）、`InitialValueTests.cpp:647`、BU-3（`FinishRecord.cpp:92`） | D-1、DI-KS 3、4、26 | 和 J1 同樣四樣算不進 | 同 J1 | 同 J1 | 等式本身不改，只換成測試側的指紋；`rs-iv-fb5-sort-tiebreak-dropped`（改 `Registry.cpp`）照樣要被 `:647` 殺 |
| J5 | Plan 報告的文字（`SchedulerTests.cpp:628`、`CoverageTests.cpp:296`、`HookFlushTests.cpp:509`、`:918` 的報告部分） | 報告的格式（版本行、上限那一行的位置、百分比的四捨五入） | 拿掉：報告不存在了 | 無 | 不需要：沒有讀者。報告背後的數字（`declaredEdges`、`NonDataflowEdges()`、`hookRoundLimit`）案例裡已經直接讀公開欄位，留下 | 只刪讀報告文字的檢查 |

## 8. 測試與突變

### 8.1 測試

- 新增：`tests/common/kernel/RegistryFingerprint.hpp`（測試側的 Registry 指紋與 Plan 指紋；只讀公開資訊）。它沒有獨立的案例：J2 那些案例就是它的檢查。
- 改：第 3.2 節表裡的 24 處（Q2 (a) 時是其中用到 R 的 20 處）。案例名字不變。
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

新加：不加。本批沒有新的 Engine 行為。

跑法：實作完只跑 `rs-iv-fb5-sort-tiebreak-dropped`（要 killed），加上 `find` 落在改動範圍內的既有突變（實作時用 `git grep` 對照 `Registry.cpp`、`Registry.hpp`、`Plan.hpp`、`RegistryData.hpp` 的改動行列出）。重活放在 Linux 主機（`~/Workspace/registry-fingerprint`）。

## 9. DI／RC

### 9.1 kernel 頁（`docs/architecture/target/kernel.zh-Hant.md`）要改的（草稿；最終文字合併前核准時定）

| 條文 | 現在的字面（摘） | 改成 |
|---|---|---|
| DI-KS 3（`:26-27`） | 守衛列「J-18『Registry 指紋看得到 threadBound』『看得到 annotatedWrites』與 Plan 匯出整行 schedule 的檢查」；衍生欄位「（存取集合、effects、平手、Plan、順序圖、指紋）」 | 守衛改成「J-18、J-20 用測試側的指紋（`tests/common/kernel/RegistryFingerprint.hpp`，只讀 `FrozenRegistry` 的公開資訊）比對」；衍生欄位拿掉「指紋」 |
| DI-KS 15（`:73`）職責清單 (9) | 「唯讀的登記表、Registry 與 Plan 指紋」 | 「唯讀的登記表」。不是清單多一項，是少半項；加一句「整份 Registry 的指紋是測試的工具，不在 Kernel（`v8-arch-gyo2-registry-fingerprint`）」 |
| DI-KS 25（`:109`） | `FrozenRegistry` 交出的列表末尾「Plan、平手、指紋」 | 拿掉「指紋」 |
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
├─ 1  high｜加測試側指紋＋改 24 處呼叫，Kernel 先不動（兩邊並存，值對照）
├─ 2  high｜Kernel 拿掉三樣、重取 golden、改突變清單與 O3
├─ 3  medium｜kernel 頁 DI-KS、dev_log
└─ 4  high｜審查：設計審查＋純粹 Code Review
```

| 步 | 內容 | 實作者 | 審查／驗證 |
|---|---|---|---|
| 1 | 測試側的指紋與呼叫點；暫時兩邊並存，在本機與 Linux 主機各跑一次，確認新舊都穩定（新值在正序與反序執行檔相同） | 本卡（Opus／high） | — |
| 2 | 拿掉 Kernel 的三樣；golden 用 L1 三平台的實際值；突變照第 8.2 節；`rs-iv-fb5-sort-tiebreak-dropped` 實跑要 killed | 本卡（Opus／high） | 改判定的檢證：驗證者 Opus／high（照實際資料確認第 7 節 J1～J5，特別是 J1 的放寬面是否另有判定守著） |
| 3 | kernel 頁、dev_log | 本卡（Opus／medium） | — |
| 4 | 審查 | — | 設計審查 Opus／high；純粹 Code Review Fable／high（只給 git 範圍） |

## 11. 協調

- 和實作中的 I1 #390、B2 #394、#400 不碰同一批檔：`gh pr diff --name-only` 三個 PR 都沒有 `engine/ecs/kernel`、`tests/common/kernel`、`docs/architecture/plans/kernel/scripts/mutations.json`（#394 動 `tests/common/render/*_mutations.json`，#400 動 `games/object_fps_pvp/docs/mutations.json`，都是別的清單）。其他開著、base 是 `gyo2` 的 PR（#384、#397）也沒有 Kernel 的檔。
- 可能撞的：之後任何動 Kernel 測試或 kernel 突變清單的批。動工時先 `git fetch`＋`merge` 跟上 `gyo2`，再看一次。
- net 批（`-net-relationship-qb`）的協議雜湊與權威的 consistency fingerprint 不受影響（第 3.3 節）。

## 12. 停止條件

- 第 1 步發現測試側的指紋在兩個執行檔或三個平台算出不同的值 → 停，回報（表示有 Kernel 的公開資訊不決定性，那是 Kernel 的缺陷，另開）。
- 第 1 步發現第 7 節 J1 的放寬面沒有判定另外守著（四樣之中有一樣影響行為、又沒有別的案例） → 停，交使用者定「補案例」還是「接受」；不自己加公開讀取。
- 任何一步需要在 Kernel 加 test seam 或 Log → 停（違反 Q1＝A）。要不要加公開讀取照研究卡的結論（第 3.4 節），結論以外的加法 → 停。
- `rs-iv-fb5-sort-tiebreak-dropped` 實跑沒被殺 → 停。
- 估時：第 1、2 步合計約 3 小時；超過 1.5 倍（4.5 小時）停下回報。

## 13. 要使用者定的，與本卡自己判的

### 13.1 要使用者定的

| 題 | 狀態 | 出處 |
|---|---|---|
| Q1 選哪個做法 | **已定：A**（使用者 2026-12-01） | HANDOFF `v8-arch-gyo2-registry-fingerprint-q1` |
| Q2 範圍：(a) 只搬 `RegistryFingerprint()`／(b) 連 `Plan::fingerprint`、`ExportPlans()` | **暫停**，等維修通道研究卡 | HANDOFF `v8-arch-gyo2-maintenance-channel-research` |
| Q3 刪 J-55 一案與版本檢查（J3）、刪報告文字的檢查（J5） | **暫停**，等維修通道研究卡（隨 Q2 變） | HANDOFF `v8-arch-gyo2-maintenance-channel-research` |
| 第 3.4 節的疑點（四樣讀不到是不該公開還是讀取面有漏） | **待研究**，不下結論 | HANDOFF `v8-arch-gyo2-maintenance-channel-research` |

實作等研究卡回來、Q2／Q3 定了、使用者動工前核准後才開始。

### 13.2 本卡自己判的（有異議再改）

- （撤回，改等研究卡）修訂 0 自判「不為測試加 `FrozenRegistry` 的公開讀取」；這一點現在是第 3.4 節的待研究題目。
- K9 不加名字；O3 拿掉 `ExportPlans(`。
- 測試側的檔名與函式名沿用「Registry fingerprint」。
- `Plan::declaredEdges` 與 `NonDataflowEdges*`：不在本批（搬走要動 Scheduler 的排序程式）；要不要動看研究卡的結論。

## 14. 檢查與核准

- 修訂 0：照卡片寫。沒有跑敵對式檢查（卡片沒有要求；要跑的話照 navigator：Opus／high，脈絡分離，只給本稿與原要求）。
- 修訂 1：Q1 已定（A），Q2、Q3 標成被涵蓋（第 13.1 節）。
- 修訂 2：Q2、Q3 改成暫停、等研究卡；第 3.4 節加待研究的題目。
- 規則對照（HANDOFF `-registry-fingerprint-q1` 已記）：修訂 0 把 11-29 已排除的 B1、C 重新列成選項。該抓到的＝`check-history-before-judging`（判斷前先翻 HANDOFF 決定表）；實際抓到的＝使用者。
- 動工前核准：等使用者在主會話核准。核准前不改程式。
