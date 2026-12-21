<!-- batch: 2026_12_01_gyo2_registry_fingerprint -->
# 2026-12-01 Registry 指紋移出 Engine（`v8-arch-gyo2-registry-fingerprint`）

Owner：Kernel（GYO2 主會話開的任務卡）。分支 `claude/gyo2-registry-fingerprint`（開向 `gyo2`，PR #402）。模型／檔位：宣告與實作第 0～2 步 Opus／high，第 3 步（條文、本紀錄）Opus／medium（實際都是 Opus 5.5）；宣告的敵對式檢查 Opus／high、脈絡分離；第 4 步審查見下。

## 為什麼

#387 Q2（使用者 2026-11-29）留下的待查：`RegistryFingerprint()` 正式程式沒人讀，只有 Kernel 的測試讀。使用者原話：「這個東西是外部測試用的話，保存位置就應該和Engine 機制無關…不要額外在Engine上開洞。」12-01 Q1 定 A（測試自己從 `FrozenRegistry` 的公開資訊算，HANDOFF `v8-arch-gyo2-registry-fingerprint-q1`）；維修通道研究（#405）的 A' 補三個讀取（`-maintenance-channel-a-prime`）；#407 的 Q5、Q6 再併進拿掉 `declaredEdges` 與補 `Relationships()`（`-world-inspection-q1-q6`）。動工前核准：使用者 2026-12-01「核准，但是Linux的任務推後。」（`-registry-fingerprint-approved`，修訂 5，head `682c3cc5`）。

## 經過

宣告：[registry-fingerprint-declaration.zh-Hant.md](../architecture/target/v2/registry-fingerprint-declaration.zh-Hant.md)。修訂 0～5 的內容與決定在宣告開頭「經過」與第 13.1、15 節。

## 做了什麼

- **第 0 步**：`FrozenRegistry` 補 `Effects()`、`NamedSets()`、`Allotter()`、`Relationships()` 與 `EffectInfo`、`NamedSetInfo`、`RelationshipInfo`（`Registry.hpp`；表在 `FillSystemInfos` 和其他 `*Info` 一起重建，`Registry.cpp`）。拿掉 `Plan::declaredEdges`、`DeclaredEdge`、`NonDataflowEdges*`、`Scheduler.cpp` 裡記錄與分類的區塊和只給它用的 `Written`、`ReadOrMembership`、`ExportPlans` 印邊與比例的行和 `Percent`。測試：`RegistrationRoundTests.cpp` 加 `DI-KS 25:` 四案（`[rf-effects]`、`[rf-named-sets]`、`[rf-allotter]`、`[rf-relationships]`）；刪資料流分類兩案（`CoverageTests.cpp`、`SchedulerTests.cpp`）與只給它們用的四個測試 System。突變：加 `rf-` 7 條，退役 4 條。
- **第 1 步**：測試側的指紋 `tests/common/kernel/RegistryFingerprint.hpp`（`RegistryFingerprintOf`、`PlanFingerprintOf`；只讀公開資訊，不帶格式版本）。先只換等式／不等式的呼叫點（Kernel 的指紋還在、golden 照舊比 Kernel 的值），kernel 的 57 個 ctest 全過：新舊兩邊的判定結果相同。
- **第 2 步**：拿掉 `FrozenRegistry::RegistryFingerprint()`、`ExportPlans()`、`Plan::fingerprint`、`Detail::RegistryFingerprintOf`／`PlanFingerprintOf`；`Fingerprint.cpp` 刪掉，`Fingerprint::Text()` 移到 `World.cpp`（`World::Summary` 是 Kernel 裡剩下的產生者）。golden 重取（Registry 6、Plan 4），兩個執行檔（正序、反序連結）印出的值相同；刪 J-55 版本一案與各處的版本檢查、報告文字的檢查；J-54 的上限改直接讀 `Plan::hookRoundLimit`。突變退役 21 條（Registry 指紋內容 13、Plan 指紋 5、報告 3），`rs-iv-fb5-sort-tiebreak-dropped` 的 expect 改成新的呼叫字面。守衛 O3 拿掉已不存在的 `ExportPlans(`。
- **第 3 步**：kernel 頁 DI-KS 1、3、14 附近、15 (9)、25、26、29 的字面（標「草稿，合併前核准定稿」）；scheduler 頁拿掉 `declaredEdges`、`ExportPlans` 兩列、改 `Fingerprint` 一列；Kernel 標頭的註解。
- 沒改：權威的 consistency fingerprint、net 的協議雜湊、`World::Summary`、`SchedulerShuffleProbe`（轉主會話記待辦）。

## 驗證（本機 macOS arm64，`core` preset；Linux 主機延後，gcc-14 交 L1 的 linux-x64）

- 建置：全部目標 rc 0；新增的警告 0（只有既有的第三方 `ld: warning: ignoring duplicate libraries`）。
- CTest（`core` preset 全部）：265／265 通過（cpu 254、gpu 11、build 14）。kernel 的 57 個 ctest 第 0、1、2 步各跑一次都通過。
- 守衛：`kernel_guard.py`、`orchestration_guard.py` clean；`tests/common/kernel` 的 Python 測試 120 個 OK；`test_orchestration_guard.py` 13 個 OK。
- 突變（D184，宣告第 8.2 節）：107 條——新加 `rf-` 7、`find` 落在改動範圍 7、殺它的案例被改 93——107／107 killed。第一次跑 `rf-effect-owner-name` 是 wrong_failure（`OwnerName(0)` 是第一個登記的 owner「base」，不是 Kernel，殺它的是別條檢查）；replace 改成 `OwnerName(kKernelOwner)` 後重跑 killed。紀錄在主 checkout `build/evidence/gyo2-registry-fingerprint/`（`mutations-d184.log`、`mutations-rerun.log`）。選取腳本只找 TEST_CASE 內的改動，漏了宣告第 8.2 節點名的 `cv-identity-no-value`、`cv-identity-always-value`（殺手的輔助函式在案例外）；設計審查指出後補跑，連同第 4 步修正碰到的 `ks-real-*` 3 條，5／5 killed（`mutations-s4.log`）。
- L1：見下面「L1」。

## 審查（第 4 步，使用者「繼續」後）

- 設計審查（Opus／high；給宣告與 git 範圍）：程式 blocker 0；流程 blocker 1（`cv-identity-*` 沒跑）、should 2、nit 6。
- 純粹 Code Review（Fable／high；只給 git 範圍）：blocker 0、should 6、nit 5。
- 處理對照在宣告第 16 節。採用：`Fingerprint::Text()` 改成 `Plan.hpp` 的 inline（`World.cpp` 的定義拿掉）、`Plan.hpp` 的 `<cstddef>`、`Registry.hpp` 的連續空行、`SchedulerTests.cpp` 檔頭、`Relationship.hpp` 與 `Conditions.hpp` 的註解、J-54 golden 案沒用的 `none`／`t8`。轉主會話記後續：`Fingerprint` 型別搬家、「指紋看得到 X」改直接斷言、golden 改成可 diff 的文字、`NamedSetInfo` 的成員與 `Sets`／`NamedSets` 同詞、測試側改用 `Kernel::Hasher`、`FillSystemInfos` 改名、`SchedulerShuffleProbe`。不採用：`Relationships()` 沒有消費者（使用者 #407 Q6 決定，消費者是 `world_inspection`）。
- 偏離宣告的一處：第 5.1 節寫「案例名字不改」，J-54 兩案改了標題（`J-54: the schedule's limit is in its Plan and in the Registry fingerprint (test side)`、`J-54: a declared limit's fingerprints are fixed values`）；ctest 名稱是 `J-54:*` 前綴，突變清單沒有引用舊標題。
- 修正後：建置 rc 0；`kernel.`／`authority.`／`net.`／`rollback.` 的 ctest 86／86。
- 改判定的檢證（驗證者 Opus／high，實際試驗）：J1～J6 全部成立。試驗：排序依賴容器順序 → J-20 打亂探針失敗；id 依連結順序 → 反序執行檔的 J-18 與兩邊的 J-20 golden 失敗；拿掉測試側指紋的 threadBound／capacity → 對應案例與 golden 失敗；拿掉宣告邊 → J-20 golden、步驟順序、order graph 案例失敗。補充兩點寫進宣告第 7 節（沒有登記內容的 owner 看不到；J2 不再比對的欄位不是完整清單）。試驗 log 在主 checkout `build/evidence/gyo2-registry-fingerprint/verifier/`。

## L1

- dispatch run 46615930578（head `ac8fc6ed`）：linux-x64、windows-x64、macos-arm64 都 success，CI gate success。golden（Registry 6、Plan 4）在三個平台與反序連結的執行檔都通過，gcc-14 由 linux-x64 驗。
- 先前在 `10e052e1` dispatch 的 run 46610302758：linux-x64 success；windows-x64、macos-arm64 被上面那一輪的 dispatch 取消（同一個 concurrency group）。
