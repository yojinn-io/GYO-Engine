<!-- batch: 2026_12_01_gyo2_world_inspection -->
# 2026-12-01 維修通道 Module `world_inspection`（`v8-arch-gyo2-maintenance-channel-module`）

Owner：Kernel 線（GYO2 主會話開的任務卡）。分支 `claude/gyo2-maintenance-channel-module`（開向 `gyo2`，PR #407）。模型／檔位：宣告與實作 Opus／high（實際是 Opus 5.5）；宣告的敵對式檢查 Opus／high、脈絡分離；設計審查 Opus／high；純粹 Code Review Fable／high。

## 為什麼

維修通道研究（#405）之後，使用者選 A'（HANDOFF `v8-arch-gyo2-maintenance-channel-a-prime`）：Kernel 補齊讀取面（#402 做），另做一個作者選用的「維修通道 Module」——只讀公開讀取面，整理成資料經 Log 送出；UI、判讀、hash 都在 Engine 外。原話：「我想再一個東西，是我能不能把這個「維修通道」做成module？」→「照建議。」宣告六題照推薦（「3、5 照推薦」，`-world-inspection-q1-q6`）；動工前核准「#407 核准」（`-world-inspection-approved`，修訂 1，head `0c1fd10a`）。實作等 #402 合併（`1631b8a8`）後 `merge origin/gyo2`（`33380a6e`）才開始。

## 經過

宣告：[world-inspection-declaration.zh-Hant.md](../architecture/target/v2/world-inspection-declaration.zh-Hant.md)。修訂 0、1 與決定在開頭「經過」與第 12、14 節；實作和宣告不同的地方與審查的處理在第 15 節。Module 頁：[world-inspection.zh-Hant.md](../architecture/target/v2/world-inspection.zh-Hant.md)。

## 做了什麼

- **Module**：`engine/modules/world_inspection`（`GYO::WorldInspection`，`library_only=yes`、`default=no`、`depends=logging`）。`Inspect(WorldSetup&, InspectOptions)` 登記一個 prepare 函式與一個交換函式「出」；`Channel::Send` 在版本和上一次真的送出的不同、裝了 Logger、有輸出端收時，寫一份 `registry` 快照與一份 `world` 快照。`Snapshot.cpp` 走 `FrozenRegistry` 的每個公開讀取（含 #402 補的 `Effects()`、`NamedSets()`、`Allotter()`、`Relationships()`），一筆一件事寫 `Logging::Write`；System 名字經 `SystemNamed` 換成 `seq`；`extract_read` 帶 `WorldSetup::ExtractFrom()`。不登記任何東西。
- **測試**：`tests/common/world_inspection`，ctest `world_inspection.{contract,version,quiet,unchanged,golden}`（標籤 cpu）與 `world_inspection.silent`（`SilentProbe.cmake`：沒有 Logger 時 stderr 是空的）；連結檢查只准 Kernel、Orchestration、Logging。golden 是可讀的文字檔 `golden_registry.txt`，只比測試自己登記的紀錄。
- **突變**：`tests/common/world_inspection/mutations.json`，前綴 `wi-` 共 7 條（`wi-section-dropped`、`wi-owner-wrong-field`、`wi-version-not-resent`、`wi-records-undercount`、`wi-sent-when-not-sent`、`wi-system-referred-by-name`、`wi-installed-not-asked`），各守一個決定（WI-3、WI-5、WI-6、WI-7）。數量 7 ≤ 新條文 7 × 5（mutation README 第 8 點）。實作中退役 1 條（`wi-system-name-takes-tombstone`：規則改用 Kernel 的 `SystemNamed` 後，它守的是 Kernel 的規則，換成守接線的 `wi-system-referred-by-name`）。
- **文件**：Module 頁（Data Contract `contract` 1、WI-1～WI-7、RC，草稿）；logging 頁 LG-1 加 ④ 的例子一句（草稿）；`docs/architecture/target/v2/README.md` 兩列；`config/modules.csv` 一列。

## 驗證

- 本機（macOS x86_64，`core` preset）：`world_inspection.*` 6 個 ctest（doctest 12 案）與 `naming.guard`、`naming.guard_selftest` 通過。中途一次 `naming.guard` 失敗：純粹審查建議在 `Inspect.hpp` 前置宣告 `Orchestration::WorldSetup`，守衛 N1 不准在別的單位目錄打開那個 namespace，改回 include。
- Linux 主機（gcc-14，`ci-linux` preset，`~/Workspace/world-inspection`）：全部建置，`ctest -L "cpu|shader"` 283／283（head `ee1f34dc`）；新檔無警告（第一次建置時 gcc 有兩個 `-Wmissing-field-initializers`，`e032a0dc` 修掉）。
- 突變（Linux）：7／7 killed（`ee1f34dc`）。第一次跑（`e032a0dc`）`wi-installed-not-asked` 是 wrong_failure：expect 寫了整行，CMake 把 `message(FATAL_ERROR)` 的長訊息折行，對不上；縮短後 killed。
- L1：dispatch run 46638816511（head `ee1f34dc`）：linux-x64、windows-x64 success；macos-arm64 第一次在「Provision the pinned toolchain」下載時網路錯誤（「The request message was already sent」，還沒到建置），重跑失敗的 job 後 success；CI gate success。三平台的 golden（文字）一致，gcc-14 由 linux-x64 與 Linux 主機驗、MSVC 由 windows-x64 驗。
- 證據在主 checkout `build/evidence/gyo2-maintenance-channel-module/`（`mutations.log`、`mutations2.log`、`full-L_cpu+shader.junit.xml`、`linux-ctest-tail.log`、三份審查的 transcript）。

## 審查

- 宣告的敵對式檢查（修訂 1 前）：blocker 2／should 5／nit 8，處理在宣告第 14 節。
- 設計審查：blocker 0／should 6／nit 5。純粹 Code Review：blocker 0／should 11／nit 10。處理對照在宣告第 15.3 節；採用的已改，`world` 快照留不留計數交使用者（宣告第 15.2 節 Q7）。
- 轉主會話記的待辦：`ObserverInfo::id` 依 `trigger` 解讀（事件 id 或元件 id）是 Kernel 讀取面沒分類的地方；Logging 若交出「誰在收」，才能逐輸出端補送；給工具引用的 Data Contract 常數等第一個工具出現時定。

## Q7 之後（使用者 2026-12-01「這個同意」→ B，`v8-arch-gyo2-world-inspection-q7`）

- `world` 快照只留 `dynamic_insert` 與 `KernelSettings` 三項；拿掉 `state`、`has_run`、`entities`、`stamp`、`sync_epoch`、`dropped_missing_entity`、`rejected_spawns`、`rejected_relationships`，以及只給它用的 `ToText(WorldState)`。測試改成檢查設定在、計數不在。golden 只比 registry 快照，不受影響。
- 規則對照：本卡推薦的 A（照現狀、寫明是取樣）該被 `no-shit-mountain` 抓到；實際是兩份審查抓到的。

## Q7' 之後（使用者 2026-12-01「Q7'  A，拿掉有什麼影響嗎？」，`v8-arch-gyo2-world-inspection-q7-prime`）

- Q7 B 實作後的兩份差分審查指出本卡給 B 的前提錯了：`KernelSettings` 隨時可寫（`Registry.hpp:455-461`），Module 的 prepare 也排在作者的 prepare 之前；剩下的 `world` 快照只有一筆。交回重判，使用者選 A。
- `world` 快照與 `WriteWorldSnapshot` 拿掉；`dynamic_insert` 成為 `registry` 快照裡緊接 `begin` 的 `world` 一筆；golden 多這一行。測試：一份快照；`world` 一筆的欄位全集是 `contract`、`version`、`n`、`dynamic_insert`，用 `dynamicInsert = false` 的 World 驗。`kContract` 留在 1（合併前還沒有讀者），理由寫進頁面與標頭。`config/modules.csv` 的描述拿掉「counters」。
- 規則對照：Q7 B 的前提，該在給選項前先查 Kernel 契約（`check-history-before-judging`、`verify-before-premise` 同類）就抓到；實際是兩份審查抓到的。
- `050b4504` 的兩份差分審查（設計 0／3／5、純粹 0／3／5）處理在宣告第 15.5 節：拿掉只剩一個值的 `kind`、`world` 改名 `world_options` 並用 structured binding、測試與文字的整理、新增突變 `wi-world-option-constant`（共 8 條）。
- 驗證（`397e59bd`）：Linux `cpu|shader` 283／283、新檔無警告；突變 8／8 killed（`mutations5.log`）；L1 dispatch run 46675457265 三平台 success、CI gate success。windows-x64 前兩次在下載 libunibreak、sccache 時失敗（GitHub release 回 618、「The request message was already sent」，都還沒到建置），重跑兩次後 success。`050b4504` 那一輪 L1（run 46673626448）被新的 dispatch 取消。本機 macOS x86_64：`world_inspection.*` 6 個 ctest 與命名守衛通過。
