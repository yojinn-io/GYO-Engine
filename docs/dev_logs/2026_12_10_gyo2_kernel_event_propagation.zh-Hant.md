# 2026-12-10 GYO2：Kernel 推送式事件沿關係傳播（實作）

批次代號 `v8-arch-gyo2-kernel-event-propagation`；事前宣告 `docs/architecture/target/v2/kernel-event-propagation-declaration.zh-Hant.md` 修訂 1（`6b1a7be55`），使用者 2026-12-10 動工前核准（HANDOFF `v8-arch-gyo2-1210-approve-481-start`）。研究與宣告的經過在 `2026_12_10_gyo2_kernel_event_propagation_research.zh-Hant.md`。

## 前提

- 分支先 fetch＋merge `origin/gyo2`（`cb9023ae4`，含 #469、#468、#472），不 rebase。A/B 的 base 是這個 commit。
- 實作 Opus／high（本卡）。

## 第 0 步：基準

- `kernel.*` 57 項全過（第一次少建兩個 probe target，`J-6_thread_bound_destroy` Not Run、`el-silent` 找不到正控制；補建後 57/57）。
- 相關的既有突變（find 落在 `RunTriggered`、同步點 `deliver` 附近）7 個：`obs-trigger-runs-nothing`、`obs-trigger-no-own-stamp`、`obs-commands-trigger-target-dropped`、`obs-trigger-reverse-order`、`obs-trigger-before-structural`、`obs-round-triggers-not-delivered`、`obs-trigger-err-swallowed`——7/7 killed。
- J-18（`RegistryTests.cpp`）、J-20（`SchedulerTests.cpp`）、`InitialValueTests.cpp` 的 golden 登記裡沒有事件（`git grep -c 'Event<'` 三檔都 0），測試側指紋逐筆加欄不改 golden。

## 第 1～3 步：程式與測試

- 登記：`Registrar::Event<E>` 讀 `E::PropagateAlong`（`Detail::PropagationOf<E>`），不是關係的來源 → `GYO_KERNEL_REJECT_EVENT_PROPAGATE_ALONG`。`RegistryData::eventPropagation`（事件 id 的位置：宣告的型別鍵、每輪解析出的關係列）；`ResolveEvents` 在每輪的 `ResolveStage` 解析，沒登記 → R-E4（R-6），`EventInfo::propagateAlong` 填關係來源元件的名字。
- `On<E>::OriginalTarget()`（只給事件型別）、`On<E>::StopPropagation()`（沒宣告傳播 → `GYO_KERNEL_REJECT_STOP_PROPAGATION`，依賴型別的 `static_assert`）。`SystemContext` 多 `eventOriginalTarget`、`eventStop`。
- `TriggerOptions{bool propagate = true}`（`Declarations.hpp`）：`Commands::Trigger`（延後紀錄帶 `Record::propagate`）、`ExclusiveWorld::Trigger`、`WorldExecutor::Trigger`；內部 `TriggerNow`／`TriggerFrom`／`TriggerFromHost`／`RunTriggered` 傳 `bool propagate`。
- 送達：`World::DeliverEvent` 包 `RunObservers`——目標先送，之後每跳 `RelationshipOps::targetOf` 找下一個；停止旗標整跳共用（停的一方贏、這一跳其餘照跑）；走過的實體記在一個 vector，下一跳是走過的就停並記 `PropagationCycle`（事件名、原本的目標、走回的實體、記錄者、schedule、步、syncEpoch），回 Ok；Err 停在那一跳、包一層「propagation of event … along … at entity N, triggered on entity M」。沒傳播的觸發只送一次、錯誤不多包（現行訊息不變）。同步點 `deliver` 與 `RunTriggered` 都改叫它；`Add<T>`／`Remove<T>` 照舊直接叫 `RunObservers`。`DiagnosticsWriter<PropagationCycle>` 編譯期拒（同 `RejectedRelationship`）。
- 權威一致性指紋：observer 看事件型別時，事件名之後收 `propagateAlong`（`ServerAuthorityStrategy.cpp`）；`ConsistencyTests.cpp` 的逐項涵蓋案加 `[au-fp-c-observer-propagation]`。
- 測試側 Registry 指紋（`RegistryFingerprint.hpp`）逐筆收 `propagateAlong`。
- 案例：`ObserverTests.cpp` 的 `propagation:` 17 案（宣告 7.1 的 1～17；2 與 5 各合成一案，三條路各一個標記）＋權威的第 18 案。負向編譯樣本兩個加在 `SystemContractSample.cpp`（對照組也登記傳播事件、停止的 observer、帶 `TriggerOptions` 的觸發）。

## 突變

- 新增 `prop-` 18 個（`docs/architecture/plans/kernel/scripts/mutations.json`，宣告 7.2 全部）：18/18 killed，各自以預期的標記失敗。環的兩個（`prop-no-cycle-check`、`prop-cycle-checks-origin-only`）靠第 13 案的 observer 數呼叫次數、超過 8 次以 `[prop-cycle-unbounded]` 回 Err，不靠逾時。
- 改寫 find 的既有突變：`obs-trigger-runs-nothing`、`obs-trigger-no-own-stamp`（`RunTriggered` 改叫 `DeliverEvent`）；連同基準的另外 5 個 `obs-`，7/7 killed，和基準相同。
- 權威（`authority_mutations.json`）：新增 `au-fp-propagate-dropped`；`au-fp-observer-target-dropped` 的 find 改寫（事件那一支改成 `if` 兩行）——2/2 killed。
- 所有突變目錄裡 file 落在本批改動檔的突變，find 都仍唯一（沒有 stale）。

## 第 4 步：文件

- `kernel.zh-Hant.md`：DI-KS 10 加「傳播」一段（含「逐層改數值交給 System」）與守衛欄；DI-KS 9 補一句；RC 21 限定「同一個觸發點內」；RC 31～33 新增；更新紀錄一條。
- `authority.zh-Hant.md`：DI-A 5 的 observer 看的對象加 `propagateAlong`；更新紀錄。
- `system-contract-page.zh-Hant.md`：新第 21 節（宣告、送給誰、先後、停止、某一則不傳、途中變更、環、錯誤、逐層改數值交給 System 的例子、當場寫的值、同一個 observer 被叫好幾次）；第 5 節訊息那一條連過去。

## 沒做的

- HANDOFF 由主會話記（本卡不改 `HANDOFF.md`）。
