<!-- batch: 2026_12_10_gyo2_kernel_event_propagation -->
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

## 權威 A/B（第 4 步）

- 主 checkout `build/evidence/gyo2-mode-config/ab.py`，base＝`cb9023ae4`（實作開始時的 `origin/gyo2`），head＝`f2700498b`，同一台 macOS（arm64）：`gyo_object_fps_pvp_core_script --report --check` 的輸出 base 與 head **逐位元組相同**（1,555,621 bytes，digest 26885 行，report 沒有差異）。證據在主 checkout `build/evidence/gyo2-kernel-event-propagation/ab/`。審查後的修改（`c7b3afe16`）再跑一次，結果見下。
- Linux 主機沒跑。

## 第 5 步：審查

- 設計審查（Opus／high，唯讀）：沒有 blocker；它另外跑了全量建置與 `ctest -L cpu` 311/311（含依賴 Kernel 的 transform、physics_3d、rollback、authority、ui、`object_fps_pvp.*`，宣告 7.3 那一項），在 `f2700498b`。採納：偏離表補「錯誤」一列（Bevy 交給 error handler、傳播照送；GYO 停在那一跳）；System 契約頁第 21 節的計算例改成每種元件各一個 Query（原本一個 Query 要求同時有全部的項，照抄走不上去）；R-E4 訊息帶關係名與「登記成別的種類」；補突變 `prop-stop-ignored`。不採：`prop-untargeted-propagates` 改成只在找下一跳時用 0——要在正式程式寫 `value_or` 才能一處 find 做到，不值得，現在的突變也殺得掉。
- 純淨 Code Review（Fable／high，`pure-code-reviewer`，只給 git 範圍）：沒有 bug，意見是設計整潔度。採納：內部也傳 `TriggerOptions`（拿掉相鄰的兩個 bool）、`DeliverEvent` 不傳播時在迴圈前返回、`StopPropagation` 非 const 且空指標用 `GYO_ASSERT`、`EventInfo` 指名初始化、`ResolveEvents` 的變數改名。不採：寫入時擋環（DI-KS 31 允許環，宣告 5.7 已比過；Brent 會讓環上的實體被送不只一次）；`EmitSite` 共用結構（要動既有的 `RejectedSpawn`／`RejectedRelationship`，超出本批）；任意 `Traversal`（選項 A，使用者選 D，有 RC 31）；「事件 id → observer 清單」的快取（不是本批改的程式；量到熱點時屬 RC 32）。
- 修改在 `c7b3afe16`。之後重跑：`kernel.*`＋`authority.*` 63/63；負向樣本兩個仍以自己的標記失敗；突變 `prop-` 19 個（含新的 `prop-stop-ignored`）＋相關的 `obs-trigger-runs-nothing`、`obs-trigger-no-own-stamp`（這兩個 find 跟著改）、`obs-commands-trigger-target-dropped`——22/22 killed；權威 `au-fp-propagate-dropped`、`au-fp-observer-target-dropped` 2/2 killed；A/B（head＝`c7b3afe16`）仍逐位元組相同（`build/evidence/gyo2-kernel-event-propagation/ab2/`）。

## L1

- `c7b3afe16`，run 48578618619（手動 dispatch）：三平台綠（attempt 3）。attempt 1、2 的 macos-arm64 是 GitHub 沒分到 runner（annotation「The job was not acquired by Runner of type hosted even after multiple attempts」），一步都沒跑就取消，只重跑失敗的 job。`f2700498b` 的 run 48570460333 被新的 dispatch 取代、取消。
- 同一 commit 在本機 macOS arm64：全量建置＋`ctest -L 'cpu|shader'` 312/312。

## 合併前完整重跑（D184，主會話要求）

- 方式：Linux 主機只經 `docker --context gyo-linux`，`container_run.py plan --scope changed-files`（範圍 A，`linux-mutation-declaration.zh-Hant.md` §3），base＝merge-base `cb9023ae4`、head＝`622a23393`；排在 i4-death 的容器之後才開跑（6 段，開跑 04:52，跑完 07:57）。
- 結果（VALID）：714 條（kernel 618、authority 70、orchestration 14、rollback 1、trace 11）——killed 709、survived 0、stale 0、wrong_failure 5。
- 5 條 wrong_failure 用 `classify` 分類，全部是**基點就有的**（整批、head 單跑、base 單跑三次都是 wrong_failure，同一映像）：
  - `td-adv-onremove-hooks-of-one-component-reversed`、`td-adv-onremove-only-first-hook-of-a-component`：測試從 KR 批（`934f34d83`，2026-11-23）起印 `tag-removed:1/4 …`，突變的 expect 還是 `1/2 … 1/3 … 1/7`（本機手動套用看到的輸出）。
  - `obs-unregistered-silent`：replace 是 `if (false)`，進 else 對空指標取 `entry->id`，測試 SIGSEGV，標記印不出來（本機手動套用）。
  - `we-j12-fetch-side-effect`、`ks-diks15-code-without-text`：本機 macOS（clang）killed，Linux（gcc 14）wrong_failure，基點同樣。
- 證據：主 checkout `build/evidence/gyo2-kernel-event-propagation-full/`（`summary.txt`）、`-full-alone/`、`-full-base/`；容器與 volume 已 `clean`。

## 時間

實作從 22:37（跟上 gyo2）到審查修改提交約 1 h 40 m（估 16 h）。

## 沒做的

- HANDOFF 由主會話記（本卡不改 `HANDOFF.md`）。
