<!-- batch: v2-health-h-close -->
# 合併前核准：健檢 H 收尾（`v8-arch-gyo2-health-h-close`）

更新：2026-12-19。**狀態：完成。純淨 Code Review 已處理，Linux root 容器 killed，L1 三平台綠（`e5820e599`）。**

**要你定的事：沒有。** 卡片碰到的三個停止點，主會話已經判了（第 2 節）。

起因：健檢 H 的存活突變，經佇列卡分類（主 checkout `build/evidence/v8-arch-gyo2-mutation-queue/` 的 `gyo2-health-*-classification.md`），由主會話開卡收尾：契約要補 3 條、清單維護其餘各條。

範圍：測試、突變清單，以及隨清單一起改的條文與註解。不改 Engine 的程式（`Product.cpp` 只改註解）。

文件位置：照 `docs/architecture/target/v2/` 現行位置寫。搬 master 準備卡在 #539 合併後發了通知（PR 的 base 是 master，跟上主線用 `origin/master`），沒有改文件位置。

---

## 1. 每條突變的處理

| 突變 | 分類 | 處理 | 本機結果 |
|---|---|---|---|
| `nt-k3-peer-not-kept` | 契約要補 | 重寫 `[nt-k3-peer-kept]`：伺服器晚 8 幀起跑，先斷言前提 `[nt-k3-premise]`「有一次回滾，在 Peer 出生之後做、目標在出生之前」，再斷言 Peer 存活（第 3 節第 1 條）。原本的輸入（兩端同時起跑）在修訂 2 之後到不了前提：client 綁定前不對時，6 次回滾的目標都 ≥ 39，bornAt 是 38。伺服器晚起跑就到得了（晚 8 幀：從 47 回到 39，bornAt 46），**所以不改判** | killed |
| `nt-outbox-taken-per-peer` | 契約要補 | 新測試「Peers ready in neighbouring frames across a frame without a step」（第 3 節第 3 條） | killed |
| `lg-setlevel-unlocked` | 契約要補 → **退役**（主會話判 D） | 第 2 節第 1 條 | — |
| `nt-new-ledger-epoch-zero` | 退役 | 等價突變：修訂 2 之後，Peer 帳本的 epoch 在有人用之前，一定先被 client World 的 resync 蓋掉（`-1218-527-request-epoch-verified`，使用者「測試就不用了」）。`NetModule.cpp:106` 不動，登記〈後續小事〉 | — |
| `g8-bare-world-no-own-register` | 退役（主會話判，照草案） | 第 2 節第 2 條 | — |
| `ei-not-default` | 退役（卡片自判，主會話同意） | `net` 預設帶、而且依賴 `entity_ids`，登記檔寫不出「預設不帶 `entity_ids`」：每一種單列的改法都在 configure 被 `GyoUnitRegistry.cmake` 擋下。「預設帶的依賴不能不帶」由 `ur-default-needs-unlisted-allowed` 守，預設帶的機制由 `ur-default-ignored` 守。`entity-ids.zh-Hant.md` EI-1 的守衛清單一起改。`net` 哪天不再依賴它，再把這條加回來 | — |
| `nt-resync-ignored` | 移位置 | 移到 `Replication.cpp` 在 resync 時重置帳本的那行（`ledger.entities.clear()`）。殺手改用 B1「a replaced client World resyncs」：原本的「換伺服器 World」案例，新帳本本來就是空的，整段重置刪掉也殺不到 | killed |
| `wg-unbound-inputs-newest` | 照建議 | `NewestGeneration` 已經不存在，改用 `announcedGeneration` | killed |
| `nt-compare-version`、`nt-k1-compared` | 照建議 | 案例改名後，跟著改 cases／expect | killed |
| `or-gi-error-ignored`、`g8-beforeswap-failure-swaps` | 先拿實際輸出 | 實際輸出是 `GYO_ASSERT failed: mode == Detail::kModeRead`（`World.cpp:393`：被打斷的 World 只能讀；c361eb885 起寫 `WorldGeneration`、b69057fc5 起寫 `WorldSwap`），expect 照它寫 | killed |
| `g8s3-select-private-dep-unchecked` | 先拿實際輸出 | 先撞到的是 `follow_listed_without_dependency`，expect 照它寫 | killed |
| `ur-default-needs-unlisted-allowed` | 分支 expect | `(default_on_follow\|default_needs_listed)` | killed |
| `ur-follow-without-dependencies` | 先拿實際輸出 | 先撞到的是 `GyoUnitRegistry.cmake:273`「'logo' depends on 'draw', which the product does not carry」。這和 boot_logo 的 dev_log（`2026_11_28_gyo2_boot_logo.zh-Hant.md:47`）記的不同；該段程式從 ac1162f61 起沒有變，原因不追（主會話判） | killed |
| `tt2-role-backend-fixed` | 照建議 | 加 `platforms: darwin, win32`：Linux 的 `WakeSignal.cpp:62` 固定用 ConditionVariable，在 Linux 上是等價突變 | killed（darwin） |
| `ci-shader-target-without-hash` | 照建議 | file 改成 `build-and-validate.yml`，find 是 key 那一行的兩段 `hashFiles` | killed |
| `cp-phase-order-reversed` | 照建議 | 原本反轉的是 `Compose.hpp` 的 `operator[]`，讀和寫一起反轉，所以是等價突變；改到 `Compose.cpp` 的相位迴圈 | killed |
| `sdlp-every-plugin-added` | 照建議 | expect 接受 cmake 3.31 印成多行的 JSON（`\[\s*"sdl"`） | killed（Mac；Linux 的多行輸出沒有實跑） |
| `vt-loader-unread` | 照建議 | expect 照實際的拒絕訊息寫（`ShaderDataTests.cpp:60`） | killed |
| `io-within-trailing-kept` | 照建議 | 殺手測試改成不靠權限（第 3 節第 2 條） | killed（Mac，非 root）；**Linux root 分段容器 killed 1/1，VALID**（head `cf3b431d8`） |

各清單的 `description` 都補了退役與移動的理由。

## 2. 主會話判的三件（2026-12-19）

1. **`lg-setlevel-unlocked` → D，退役並登記缺口。** 鎖守的是 LG-7 的原子性契約：store 與 `RecomputeFloor` 對另一個 `SetLevel` 來說是一步。`floor`／`levels` 都是 `std::atomic`（`LoggerState.hpp:44`），拿掉鎖不是 data race，TSan 不會報（`-1219-health-h-tsan-done`；交叉對比在主 checkout `build/evidence/v8-arch-gyo2-mutation-queue/audio-sanitizer/tsan-cross-check.md`）。要每次都殺得到，只能在 Engine 的兩步之間開 seam（A），或讓測試讀私有狀態（B）；兩者都是為一條突變改設計，所以不做。測試「logger: SetLevel from two threads」照舊。〈後續小事〉登記：「有人需要並發的確定化工具時（例：導入 loom 類的排程器）再處理」。這推翻了主會話先前「改判為契約要補」的判定，由主會話負責。
2. **`g8-bare-world-no-own-register` → 退役，照草案改三處文字。** 讀程式的結果：沒有登記單位也沒有 `build` 時，產品自己那次 `Register`（`Product.cpp:396`）只會在 Kernel 的 owners 裡多一個沒人讀的名字（owners 沒有公開的讀取）；World 的凍結由編排層一開始的那次登記保證（`Product.cpp:374`，`WorldGeneration`／`WorldSwap`，和骨架開關無關）。
   - `orchestration.zh-Hant.md` O-2：拿掉「而且一定經過一次 `Register`」，改寫成「沒有登記單位、也沒有 `build` 的 World 一樣會凍結」，並注明日期與理由。`system-contract-page.zh-Hant.md` 有同一句，一起改。
   - `CoverageTests.cpp` 與 `Product.cpp` 的註解跟著改；程式不動。
   - 〈後續小事〉登記「那次 `Register` 要不要存在」，觸發：下次動 orchestration 的批。
3. **nt-outbox 的發現，不在本卡處理。** 第二個 Peer 就緒前寫進 outbox 的伺服器訊息，下一個 tick 仍會送給它。現行程式是在送出時判 ready；`net.zh-Hant.md:295` 照寫入時點讀，結果不一致。主會話判：新測試只斷言「不漏」（`>=`），照現在的寫法交出；`net.zh-Hant.md:295` 不改；要不要改 Engine，由主會話問使用者。

## 3. 判定的變更（改判定的檢證）

| # | 測試（標籤） | 修改前 | 修改後 | 守的性質 | 緩的面 | 緊的面 | 緩的性質由誰繼續守 |
|---|---|---|---|---|---|---|---|
| 1 | `RollbackClientTests`「k3: the client's own Peer entity outlives the rollbacks…」（`[nt-k3-peer-kept]`） | 兩端同時起跑；前提只用 `REQUIRE(inboxConfirmed)`（有值被確認，也就是有回滾跑過）；bornAt 取 Peer 出現那一幀**之後**的 tick | 伺服器晚 8 幀起跑（在官方策略的深度 20 步之內）；包一層把官方策略原樣轉交的策略，記下每次回滾；`REQUIRE [nt-k3-premise]`「至少一次回滾在 bornAt 之後做、目標 < bornAt」；bornAt 取那一幀**之前**最後一步加 1（Peer 出現後記錄的第一步）；之後才斷言 Peer 存活 | 回滾到 Peer 出生以前，不會拿掉 client 自己的 Peer | 拿掉 `inboxConfirmed` 的 REQUIRE | 原本的 REQUIRE 只證明「有回滾」，現在證明「有回滾越過出生點」；修訂 2 之後原輸入到不了這一點，舊測試等於在不成立的前提上通過 | 「有回滾」被新的前提蓋住（越過出生點的回滾一定是回滾） |
| 2 | `UserFilesTests`「IsNativePathWithin reads a trailing separator the same way when the OS cannot resolve the root」 | 把目錄權限改成 none，讓 `ResolvedPath` 失敗 | 建一個指向自己的目錄 symlink，路徑走進它就失敗（POSIX 的 ELOOP、Windows 的 ERROR_CANT_RESOLVE_FILENAME 都不算缺少的元件），兩邊照字面比較。先 `REQUIRE` 前提「`ResolvedPath` 對 `loop/root` 失敗」；加反例 `loop/rootx` 不在裡面。只有 Windows 建不出 symlink 時印訊息並結束，其他平台建不出就失敗（純淨審查 M3） | OS 解析不了 root 時，結尾的分隔符照樣讀成它指的目錄 | 建不出 symlink 的環境（沒有 Developer Mode 的 Windows），這一案什麼都不檢查。舊寫法在 Windows 上權限擋不住、路徑解析得了，比的是解析後的路徑 | root 底下也走得到「解析不了」那條路（舊寫法在 root 下權限擋不住，`io-within-trailing-kept` 在 Linux root 容器存活，批次表〈後續小事〉container_run 那列） | 能解析的路徑上，結尾分隔符的讀法由「IsNativePathWithin reads a root that ends in a separator as the directory it names」（同檔 `:486`）守。CI 的 Windows runner 建得出 symlink（第 5 節） |
| 3 | `ScenarioTests`「scenario: Peers ready in neighbouring frames across a frame without a step…」（新，`[nt-r1-neighbours]`、`[nt-r1-neighbours-premise]`） | — | 兩個 client，第二個晚 0～4 幀建、伺服器半步一幀；每個 Peer 被送的伺服器訊息數 ≥ 它就緒之後寫的訊息數（`[nt-r1-neighbours]`），≤ join 的總數（`[nt-r1-neighbours-once]`：這組設定只有 join 產生伺服器訊息，所以不會重送），client 收到的數＝Peer 被送的數（`[nt-r1-neighbours-received]`）；至少一輪出現「沒有步的幀寫了 join、前一個 Peer 就緒、後一個 Peer 還沒」的前提 | R1：訊息不漏、不重送，outbox 留下的訊息送給每個已就緒的 Peer | — | 新的判定 | — |

`CoverageTests.cpp` 只改註解，判定不變。

## 4. 突變

- **重跑範圍**（12-17 原則）：只跑改過或新加的、殺手測試被改過的。全部在本機 Mac 跑：net 6、orchestration 5、`tt2`、`ci-shader`、`cp-phase`、`sdlp`、`vt-loader`、`io-within-trailing-kept` 各 1，**全部 killed**。`nt-resync-ignored` 第一版存活，改位置後 killed（第 1 節）。
- 退役 4 條：`nt-new-ledger-epoch-zero`、`ei-not-default`、`lg-setlevel-unlocked`、`g8-bare-world-no-own-register`。
- **審查修正後的重跑**（殺手測試被改過的：`Sample` 改成參數物件會碰到 `RollbackClientTests` 的每一案，R1 兩案換成共用的 `JoinMatch`，io 那一案多了前提與反例）：net 25/25、rollback 1/1（`rb-entry-rollbacks-not-counted`）、`io-within-trailing-kept` 1/1，**全部 killed**。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-health-h-close/`（`review-fix-*-run.log` 是審查修正後的重跑；`*-run.log`、`net-resync-rerun.log`、`io-run.log`、`capture/` 是舊清單的實際輸出）。

## 5. 驗證

- **本機測試**（沒有突變的程式，Mac Intel，`test` preset）：`gyo_net_tests` 309/309、`gyo_io_tests` 62/62、`gyo_orchestration_tests` 全過（1028 assertions）；審查修正後 net、io 再跑一次全過。
- **L1 三平台**：
  - `cf3b431d8`（run 50485352236）：windows-x64、macos-arm64 綠；linux-x64 的建置與測試全部通過，但警告閘失敗：GCC 14 的 `-Wmissing-field-initializers` 對 `{.valueBudget = …, .reshape = …}` 這種 designated initializer 抓到省略了 `SampleOptions::serverLink`。這個成員沒有預設的 member initializer；同一個初始化裡也省略了 `clientStrategy`，但它有預設值，就沒有被警告。Mac 的 clang 不會發這個警告。
  - 修法：`serverLink` 加上 `= {}`。值和原本一樣，沒有改任何斷言或執行行為，所以不重跑突變。
  - `3488ad2a9`（run 50491260014）：合併 master 時被取消（主會話合併了 #542、#543，HANDOFF 與批次表〈後續小事〉兩處衝突，都是兩邊在表格末尾加列，兩邊都保留）。
  - **`e5820e599`（merge origin/master，run 50492293367）：linux-x64、windows-x64、macos-arm64 全綠，CI gate success。**
  - Windows 的 symlink：`l1-diagnostics-windows-x64` 的 `tests.xml` 裡，`gyo_io_tests` 62/62 通過，輸出有別的 MESSAGE，但沒有「symbolic links unavailable」，所以 CI 的 Windows runner 建得出 symlink，第 3 節第 2 條在 Windows 上有實際檢查。
- **純淨 Code Review**（`pure-code-reviewer`，Fable 5.2／high；範圍 `59df6e32c..fc88e011d` 的三個測試檔、`CoverageTests.cpp`、`Product.cpp`）：High 1、Medium 4、Low 5，全部在測試程式碼，沒有看到 bug。報告在主 checkout `build/evidence/v8-arch-gyo2-health-h-close/review-pure.md`（審查 agent 唯讀，由卡片照它的回覆存檔）。

| 指摘 | 處理 |
|---|---|
| H1 新 R1 測試只有下界 `>=`，擋不住重送，也沒看 client 收到 | **修**：加上界 `≤ join 總數`（`[nt-r1-neighbours-once]`）與 client 端 `ClientLog::messages`＝Peer 被送的數（`[nt-r1-neighbours-received]`）。「就緒前寫的是否送」仍不判（第 2 節第 3 條），所以下界照舊是 `>=` |
| M1 `RunNeighbourJoins` 複製 `RunJoins` | **修**：抽成共用的 `JoinMatch`（建伺服器、`AddClient`、`Frame(afterServer)`、`Count`），兩個測試只留各自的時機與探測 |
| M2 `NotedRollbacks` 手寫轉發 8 個 virtual | **修**：改成繼承 `StateRollbackStrategy`、只 override `Restore`（同 `RollbackBudget.cpp` 的 `TimedStrategy`） |
| M3 io 測試沒斷言前提、一律跳過、沒有反例 | **修**：三點都照建議（第 3 節第 2 條）。「建 link 失敗就跳過」收成共用函式沒做：本檔另外兩處是既有寫法，不在本批 |
| M4 `Sample` 建構子 6 個位置參數 | **修**：改成 `SampleOptions`（designated initializer），4 個呼叫處一起改 |
| L1 `kServerLate` 與 depth 沒有綁在一起、用 frame 反推 server 步數 | **修**：測試明寫 `depth = 20`，`static_assert(kServerLate < kDepth)`；改數 server 跑過的幀（`serverFrames > 33`，和原條件等價） |
| L2 數字看不出依據 | **部分修**：半步取名 `kHalfStepNs`；`delay < 5` 註明是掃描（前提由 `[nt-r1-neighbours-premise]` 兜住）。seed 與 `frame < 160` 照舊 |
| L3 三元運算當 lvalue、變數名不符 | **修**：改成 `if`，拆出 `peerSpawned`。前提偵測讀 `lastSentTick` 照舊（失準時前提斷言會失敗） |
| L4 找 Peer entity 的寫法有三種 | **部分修**：本檔加 `PeerEntities`；`GameTestSupport.hpp` 與 `RollbackClientTests` 的既有寫法不動 |
| L5 rollback Module 對實際執行的 rollback 沒有觀測點 | **不改**：Engine 面的觀察，超出本卡（要改 Engine 就停）；記在這裡 |

修正後重跑「殺手測試被改過的」突變：見第 4 節。
- **Linux root 容器**（佇列卡，2026-12-19）：`io-within-trailing-kept` 在 head `cf3b431d8` 上 **killed 1/1，VALID**，沒有突變的基準線也通過。分段容器裡 `id` 是 uid=0(root)（`Config.User` 空）；image `gyo-linux-toolchain:df-78d82e7e3e43`，g++-14 14.2.0，cmake 3.31.6。證據：主 checkout `build/evidence/v8-arch-gyo2-mutation-queue/h540-io/README.md`、`build/evidence/h540-io/summary.txt`。改用自我迴圈 symlink 之後，root 底下也走得到「解析不了」那條路。

## 6. 〈後續小事〉

- 標成已完成：#509 (5)（`sdlp`）、渲染 D3 (1)(2)（`cp-phase`、`vt-loader`）、E3 (1)（`vt-loader`）、動畫 Profile 的 `ei-not-default`。container_run 以 root 跑的那列保留，補一句 `io-within-trailing-kept` 已改成不靠權限。
- 新登記 3 列：logging `SetLevel` 的原子性、`Product.cpp:396` 那次 `Register`、`NetModule.cpp:106` 新帳本的 epoch。
