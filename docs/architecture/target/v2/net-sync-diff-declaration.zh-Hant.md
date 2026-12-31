<!-- batch: old-architecture-target-v2 -->
# 事前宣告：同步差分（作者定義的操作記錄）與第一個使用者 HitLog（`v8-arch-gyo2-sync-diff`）

更新：2026-12-17（4.7「`DiffReset` 時那個實體的 `confirmedStamp` 歸 0」由 `v8-arch-gyo2-diff-reset-whole` 修正：改由「Client 要求」本身讓那個 wire 成為候選，不再歸 0；使用者選 A2，HANDOFF `v8-arch-gyo2-1217-diff-reset-q1-a2`；本頁內文不改，見 `net.zh-Hant.md` DI-7、RC-NT27）；2026-12-16（修訂 3：codec 與 Client 的基準由 [E-b 宣告](net-sync-diff-eb-declaration.zh-Hant.md) 取代，見修訂紀錄）；2026-12-13（4.3 末段的限界由 `v8-arch-gyo2-diff-write-detection` 修正：Kernel 的寫入序號（W-11），入口與送出前的驗證改比序號；本頁內文不改，見 `net.zh-Hant.md` DI-6、RC-NT15）；2026-12-12（修訂 2：第 7 節拿掉「基準先更新」的順序，使用者核定等價 `v8-arch-gyo2-1212-499-baseline-order-mutation-equivalent`）；2026-12-12（動工前核准：Q1＝A、Q2＝A）；2026-12-11（修訂 1：敵對式檢查的意見）。Owner：net Module（GYO2 主會話開出的任務卡 local_2a57d7a5）。**狀態：動工前已核准（修訂 1 `e6c9b6bb5`），實作中；最終文字在合併前核准定稿**。作者 Opus 5.5／high（上段：net 的公開介面、複製協議的 wire、Kernel 的公開介面一處）。

- 開卡：使用者 2026-12-11「開 shell 和同步差分兩張卡」（HANDOFF `v8-arch-gyo2-1211-shell-sync-diff-cards-opened`）。
- 已定的決定（本份不重開）：HANDOFF `v8-arch-gyo2-1211-sync-diff-q1b-q2a`——Q1＝B 照 bevy_replicon `Diffable`；Q2＝A 第一個使用者 `HitRecord` → `HitLog`；合計約 38 h、停止門檻 57 h。研究頁 `research/net-sync-diff-research.zh-Hant.md`（#493，`1f5dad7ca`，含修訂 1）。
- 本份要定的（研究頁第 5.2 節風險 1、第 8 節末）：**寫入入口的形狀**與名字。另外查出兩件要使用者定的（第 10 節 Q1、Q2）。
- 讀的程式：`gyo2` `4358837f4`。下面的行號都是這個版本的。參考實作：bevy_replicon 本機 `d80c849`（0.45.5）、lightyear 本機 `736e1695`（0.31.0）。主筆自己讀了 replicon 的 `diff.rs`、`server.rs` 相關段落；lightyear 只讀了第 2 節引的兩處，其餘引研究頁的抽查。
- **不參考 master**（`gyo2-no-master-algorithms-data`）：本份沒有引用 master 的網路算法、常數、數據。
- **動工前核准**（2026-12-12，HANDOFF `v8-arch-gyo2-1212-approve-499-start`）：使用者「Q1 A，Q2 A，下一件」（side chat 轉主會話）。估時 44 h、停止門檻 57 h。使用者問過 Q2＝A 會不會違反「守機制，不防誤用」：不會——直接寫是已核准的正規路徑（第 4.3 節），`LastChanged()` 讓這條路徑算得對，是機制本身；「同一次呼叫裡，入口之後又直接寫」是 RC-NT15 已列的限界，不加防護。

**修訂紀錄**
- 初版：送出前自查改了兩處（Q2＝B 時入口拿不到戳記、歷史在 `T` 拿掉又加回時索引不能倒退）。
- 修訂 1（同日，送出前）：敵對式檢查（Opus／high 子代理，只給本宣告與 brief 的要求）。blocker 2、should 4、nit 4，全部採納：B1 入口回 false 會吞掉之前的直接寫 → 先比戳記再看結果（4.4）；B2 K3 只有一份基準，晚到的舊 tick 進不了 inbox（違反 MC-1）→ 可回滾的 wire 在 Client 留按索引的確認值歷史（4.7，照 lightyear `HistoryDiffReceiver`）；S1 DI-1 在亂序時寫錯 → 改寫；S2 刪除後晚到的值不是斷層 → 計 `MissingTarget`；S3 斷層會永久錯 → Client 送 `DiffReset` 請整份（4.7、4.6）；S4 結構裡的整份一律覆蓋、值裡的整份不建基準；nit：戳記行號改 `Executor.cpp:377`、X1 的事實更正並在 Q1 列出獨占 System、`c == index` 不送。估時 39 h → 44 h（停止門檻 57 h 不變）。主會話同日補充 brief 的三列〈後續小事〉寫在第 4.11a 節。
- 修訂 2（2026-12-12，實作中）：第 7 節 Client 的突變拿掉「基準先更新」的順序。實作時查出，這個順序在可到達的狀態裡沒有影響：伺服器對沒確認的改變每個 tick 重送，所以同一個實體較新的值一定先到，基準已經前進。推論與程式位置在 dev_log `2026_12_12_gyo2_sync_diff` 的 S4 節。使用者核定等價：「做不出還留著測試幹什麼？」（HANDOFF `v8-arch-gyo2-1212-499-baseline-order-mutation-equivalent`）。
- 修訂 3（2026-12-16，`v8-arch-gyo2-sync-diff` E-b）：codec 與 Client 的基準改照 [E-b 宣告](net-sync-diff-eb-declaration.zh-Hant.md)（使用者 2026-12-13 選 E-b、選 A，HANDOFF `v8-arch-gyo2-1213-499-eb-a`；動工前核准 `v8-arch-gyo2-1213-approve-499-eb`）。本頁內文不改，下面幾處以 E-b 宣告為準：
  - 4.1、5：`ReplicateDiff<T>(name, options)` 不收 codec，`T` 與 `T::Diff` 用 Engine 從欄位生成的 codec（`FieldCodec`）；`Diffable` 要 `FieldEncodable`。D-5（作者給 codec）只在差分路徑上推翻（E-b 3.1）。
  - 4.6：協議 hash 的 diff 型那一段改成 `c:name:gen=<T 的簽名>:v=<kNetVersion>:diff=<T::Diff 的簽名>;`（E-b 3.3）。
  - 4.7：Client 的基準與 K3 的確認值歷史存 `T` 本身，不存 bytes（X4 (b) 收回；E-b 3.4）。
  - 4.9 DI-1：比較的是「基準的 `T` 經生成的 codec 編出的 bytes」（E-b 第 8 節）。
  - 6：T20 的拒絕改在 `ApplyDiff` 注入；T23 新增（E-b 6.2）。

---

## 0. 用遊戲講（只是例子，不是理由）

玩家 A 這一命：第 100 tick 被 B 打頭、第 103 tick 被 C 打左臂、第 104 tick 又被 B 打胸。

- **現在**：`HitRecord` 只有「最後一次的 tick、這一命被打幾次、最後的攻擊者、最後的部位」（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:110-116`），整份送。第 103 tick 那份丟了，第 104 tick 那份把它蓋掉：Client 只知道「3 次、最後是 B 打胸」，C 的方向畫不出來（受擊方向只畫一個，`present/HitFeedback.cpp:115-149`）。
- **本份做完**：`HitLog` 是這一命的命中清單。Match 每次被打加一筆；net 每 tick 只送 Client 確認之後新加的那幾筆，丟了就從確認的那一筆之後補；太久沒確認（超過 64 筆）就送整份。Client 還原成和整份送一樣的清單，每一筆新的命中各畫一個方向。

改 net 的理由是機制（研究頁第 1 節前提表第 1 列：使用者「把底層機制建立起來」）；`HitLog` 只是第一個用到它、而且錯了看得出來的例子。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 照 replicon `Diffable`：作者定義操作、改值經入口記錄、不比新舊值；每 Peer 每（實體, diff 型 wire）一個游標；超窗或直接寫退整份、要計數 | 使用者（`-1211-sync-diff-q1b-q2a`） | 全部 |
| 第一個使用者是 `HitLog`；另做 Engine 測試型別 | 同上 | 第 5、6 節 |
| 一個 tick＝一次 commit，只送淨結果 | 使用者（`-net-tick-as-commit`） | 第 4.11 節 |
| Client 處理完一則值才確認；封包 ack 不推帳本 | net 宣告 D-5（`Replication.hpp:21-23`） | 不需要 replicon 的 `DiffBuffer`（第 2.3 節） |
| 兩端實體同號（P16／LIM-7） | net 宣告 Q1 | 差分裡的實體不必對映 |
| Kernel 不加網路專用的東西 | net 宣告 RC-NT3 | 第 4.3 節加的是通用的（Bevy 同名） |
| 單機不增複雜度 | 使用者（`gyo2-rebuild-branch`） | 第 4.2 節的取捨 |
| 誤用不加守衛（作者忘了經入口不擋，退整份＋計數讓它看得出來） | 使用者（`no-guards-against-misuse`） | 第 4.3、4.10 節 |
| 機制建這一輪不取保守的選項 | 使用者（`gyo2-mechanism-not-conservative`） | 第 10 節 Q2 的推薦 |

---

## 2. 參考實作

### 2.1 bevy_replicon（主參考）

| 項目 | replicon | 出處 |
|---|---|---|
| 作者的型別 | `trait Diffable { type Diff; const HISTORY_LEN = 64; fn apply_diff(&mut self, &Diff) -> Result<()> }` | `src/shared/replication/diff.rs:101-117` |
| 寫入入口 | `EntityWorldMut::apply_diff::<C>(diff)`（獨占存取）或 `EntityCommands::apply_diff`（延遲指令） | `diff.rs:123-160` |
| 歷史放哪 | `ReplicationStorage`（net 自己的、按實體存的側表），`get_or_default::<DiffHistory<C>>(entity)` | `diff.rs:141-143` |
| 直接寫的偵測（記錄時） | 套用前讀元件的 `last_changed()`，和歷史記的不同 → 清歷史、索引 +2、這一筆不記 | `diff.rs:137-143`、`:220-254` |
| 直接寫的偵測（送出時） | `diffs_after(cursor, last_changed)`：元件的 tick 和歷史記的不同 → 清歷史、索引 +1、送整份 | `diff.rs:262-300` |
| 超窗 | 游標到現在的距離大於保留的筆數 → 送整份 | `diff.rs:286-290` |
| wire | `ComponentDelta::Snapshot{index, component}`／`Diffs{index, diffs}`；索引是 u16 環繞 | `diff.rs:319-332`；`diff/diff_index.rs` |
| 整份才快取，差分每個 Client 各寫 | 「Cache only full component snapshots.」 | `src/server.rs:927-939` |
| 結構有變時 | 那一 tick 的值併進可靠訊息、確認點與游標一起前推（「keep entity updates atomic」） | `server.rs:990-1010` |
| Client | `DiffBuffer`：收到就 ack，所以要去重、等前一筆、照順序套 | `diff.rs:380-392`（說明）、`:394-` |

### 2.2 lightyear（第二家，已合流到 replicon）

- 0.31 刪掉自己的狀態式 delta，網路差分改用 replicon 的 `Diffable`（`crates/replication/replication/src/REPLICON_INTEGRATION.md:140`）。
- 它在 replicon 上加的：預測與回滾要「某個確認 tick 的完整值」，replicon 的 `DiffBuffer` 只有一個游標、會越過可能晚到的 tick，所以另寫 `HistoryDiffReceiver` 從確認的歷史值重建（`crates/replication/replication/src/diff_history.rs:43-48` 的註解）。**教訓：Client 不能拿 World 裡（可能是預測中）的值當差分的基準。**

### 2.3 和 replicon 的偏離（每一條附理由與膠水量）

| # | 偏離 | 理由 | 膠水 |
|---|---|---|---|
| X1 | 歷史放在實體上的元件 `DiffHistory<T>`，作者的 System 宣告它（不放 net 的側表） | GYO 的 System 存取要事先宣告（R-E4），沒有 replicon 那種「閉包式延遲指令」；獨占的 `ExclusiveWorld<>` 有（`Params.hpp:1010`），但作者的遊戲 System 改成獨占會讓排程串行（第 4.2 節 D）；放成元件，實體刪掉歷史就跟著沒了，不必另寫清理（第 4.2 節） | 作者 System 多一個參數 |
| X2 | Kernel 的 `Mut<T>` 加 `LastChanged()` | replicon 的記錄時偵測靠 Bevy 的 `last_changed()`（`diff.rs:137`）；GYO 的 `Mut<T>` 現在讀不到格子的變更戳記（`engine/ecs/kernel/include/engine/kernel/Params.hpp:117-137`）。Bevy 的同名 API：`DetectChanges::last_changed`（`bevy/crates/bevy_ecs/src/change_detection/traits.rs:80`） | 一個唯讀函式（第 10 節 Q2） |
| X3 | 不需要 `DiffBuffer` | GYO 的 Client 處理完才確認：伺服器的游標永遠不超過 Client 已套進基準的游標，所以收到的差分一定從基準或更早的地方開始，不會有「缺前一筆」（第 4.9 節 DI-4） | 減少 |
| X4 | Client 在 net 裡存「伺服器確認過的值」（按位元組），不拿 World 的值當基準 | lightyear 的教訓（2.2）；K3 的 Client 上 World 的值可能是預測或回滾中的 | 一張表 |
| X5 | 索引 u32、不環繞 | GYO 的 tick 在 wire 上也是 u32、不處理回繞（`net.zh-Hant.md` 第 8 節限界）；同一套說法 | 少一套環繞比較 |
| X6 | 歷史長度不進協議 hash | 歷史長度只決定伺服器什麼時候退整份，Client 讀法不變；照 net-relationship 6.5「伺服器怎麼送不進 hash」 | 無 |
| X7 | 送出時的驗證每幀一次、在所有 Peer 之前 | GYO 的 `ReplicateOut` 本來就每幀取一次快照、各 Peer 共用（`Replication.cpp:91-151`、`:717`）；replicon 在每個 Client 的序列化路徑裡做 | 無 |
| — | 不做：Resource 的差分（replicon `apply_resource_diff`，`diff.rs:162-205`） | 沒有點名的 Resource；列 RC-NT16 | — |

---

## 3. 現況：本份要接的點

| 點 | 現在 | 出處 |
|---|---|---|
| 登記 | `NetEntry::Replicate<T>(name, codec, options)` 做一個 `ComponentEntry`（型別抹除的 `visit`／`encode`／`apply`／`toInbox`…） | `Replication.hpp:82-120`、`:927-1038` |
| 協議 hash | `c:name:version` 加關係的宣告 | `Replication.cpp:23-47` |
| 每幀快照、整份 bytes 共用 | `Take` 取每格的變更戳記，`Snapshot::Encode` 第一次要時編碼 | `Replication.cpp:91-188` |
| 結構更新帶全部複製元件、確認點立刻設成現在 | `WriteEntityOp`＋`restructuredAs{mask, now, now}`，可靠送出成功才寫帳本 | `Replication.cpp:905-951` |
| 值：比確認點新的元件 | `changedMask`：格的戳記 > `confirmedStamp` | `Replication.cpp:1047-1066` |
| pending 與確認 | `pending[(tick<<16)|part] = {now, entities}`；`Confirm` 時每個實體 `confirmedStamp = max(...)`；超過 256 tick 的丟掉 | `Replication.cpp:1128`、`:276-291`、`:1132-1134`、`:83` |
| Client 收值 | 讀一則、K3 進 inbox（超過回滾深度丟）、舊的丟、實體不在就等、K1 先比再寫（CCR-8） | `Replication.cpp:1691-1825` |
| Client 確認 | 處理完一則就確認；**讀不完的那一則也確認**（`ApplyValues` 讀到一半回 `{}`，呼叫端照樣記確認） | `Replication.cpp:1765-1782`、`:1980-1986`、`:2052-2063` |
| Resync／新世代 | 伺服器清帳本整份重送；Client 新世代丟舊進度 | `Replication.cpp:235-251`；`:1829-` |
| 戳記的單位 | 每次 System 呼叫一個（`call.stamp = ++world.stamp_`） | `engine/ecs/kernel/src/Executor.cpp:377` |
| R-E4 | Query 用到未登記的型別是錯誤 | `engine/ecs/kernel/include/engine/kernel/Access.hpp:11` |
| `HitRecord` 的寫入 | Match 的 `JudgeShots` 每次命中改四欄；`RespawnPlayers` 新的一命設回 `HitRecord{}` | `games/object_fps_pvp/src/world/PvpWorld.cpp:764-768`、`:881` |
| `JudgeShots` 在哪些 World | **三種都登記**（Match、Client、單機 Local）；有 net 時加 `OnServer` | `PvpWorld.cpp:2261-2262`；`src/world/GameSystems.cpp:11-13` |
| `HitRecord` 的讀者 | 受擊回饋 `ClientWorld.cpp:1294-1295`、受擊音效 `:1496`、擊殺標記 `client/HitMarks.cpp:6-12`、動畫 `PvpWorld.cpp:2516-2519`、Match 的 log `src/match_main.cpp:99-103`；Client 的遠端內插複製它 `ClientWorld.cpp:3258-3264` | 同左 |

**研究頁第 3.6 節「結構更新帶全部複製元件」查了**：是 net 頁第 8 節寫明的規則（`net.zh-Hant.md:243`），而且是現在的帳本要的：結構有變的實體，確認點直接設成「現在」（`Replication.cpp:923`、`:946-947`）；如果只帶這一 tick 變了的元件，之前變了、還沒確認的元件會被當成已確認而漏送。replicon 帶的是「這個實體確認點之後變了的」（`server.rs:893-899` 用 `entity_ticks.system_tick` 比），同樣正確、bytes 少。所以：有意的，可以安全收窄成 replicon 的做法，但不是本份的範圍；**本份不改**，結果補進〈後續小事〉那一列（第 4.11 節）。對本份的影響：diff 型元件在結構更新裡一律送整份（Snapshot）。

---

## 4. 設計

### 4.1 作者介面

```cpp
// 作者的型別（概念 Net::Diffable<T>）
struct HitLog final {
    std::vector<Hit> hits;
    struct Diff final { enum class Op : std::uint8_t { Add, Clear } op; Hit hit; };
    // false：這個操作套不上這個值（值不動）
    static bool ApplyDiff(HitLog& log, const Diff& diff);
    // 可選；預設 64，1～65535
    static constexpr std::uint16_t kHistoryLength = 64;
};

// 登記（兩端同樣寫；T 由作者登記）
Net::NetEntry(setup).ReplicateDiff<HitLog>("HitLog", HitLogCodec(), HitLogDiffCodec(), options);
// 沒有 net 的 World（單機）：作者的 System 用到 DiffHistory<T>，所以要登記這個型別（R-E4）
Net::RegisterDiffHistory<HitLog>(setup.Registrar());

// 寫入（Match 的 JudgeShots）
K::Query<K::Write<Net::DiffHistory<HitLog>>> histories;   // System 多這一個參數
Net::ApplyDiff(players.GetMut<HitLog>(target), histories.GetMut<Net::DiffHistory<HitLog>>(target),
               HitLog::Diff{HitLog::Diff::Op::Add, hit});
```

- **名字**照 replicon 對應：`Diffable`、`Diff`、`ApplyDiff`、`kHistoryLength`（`HISTORY_LEN`）、`DiffHistory`、`ReplicateDiff`（`replicate_diff`）。`Net::ApplyDiff` 和 `T::ApplyDiff` 同名：前者是入口（套用＋記錄），後者是作者的套用；replicon 也是 `EntityWorldMut::apply_diff` 包 `Diffable::apply_diff`。
- **`ApplyDiff` 回 `bool`**（replicon 回 `Result<()>`）：net 裡作者給的函式都用 `bool` 表示「這些位元組／操作不成立」（`Codec::decode`，`Codec.hpp:108-110`），同一個寫法。
- **`diffCodec`** 是 `Codec<T::Diff>`，照 `Codec<T>` 的形（C++ 沒有 serde）；它的 `version` 進協議 hash（4.6）。
- **`options`** 是 `ReplicateOptions`（`privateComponent`；關係來源不能是 diff 型，登記時 `static_assert`）。
- `ReplicateDiff<T>` 在它被呼叫的每個 World 登記 `DiffHistory<T>`（兩端）；單機 World 由作者呼叫 `RegisterDiffHistory<T>`。

### 4.2 寫入入口的形狀（研究頁第 5.2 節風險 1；第 10 節 Q1）

問題：歷史要在 Server 改值的那一刻記下來；GYO 的 System 只能碰它宣告過的型別（R-E4），而 `JudgeShots` 在單機 World 也登記（第 3 節）。

| | A 元件 `DiffHistory<T>`〔推薦〕 | B net 的 Resource `DiffHistories<T>`（按實體的表） | C 延遲：作者送訊息，net 的 System 套用並記錄 |
|---|---|---|---|
| 作者 System 多什麼 | `Query<Write<DiffHistory<T>>>` | `ResMut<DiffHistories<T>>` | `MessageWriter<DiffOf<T>>`，不再直接寫 `T` |
| 單機 World | 登記型別，沒有任何實體帶它（0 個格子）；入口拿到空的 `Mut` → 只套用 | 登記並放一個空的 Resource；入口查不到 → 只套用 | 要登記訊息與套用的 System；單機也多一個 System 跑 |
| 實體刪掉時 | 歷史跟著沒了（ECS 本身） | net 要另寫清理（replicon 的 `ReplicationStorage` 也要清） | 同 B |
| 衝突邊 | 和 `Write<T>` 同粒度（每型別） | 同 A | 套用時點移到同步點之後，同一 tick 讀 `T` 的 System 看到舊值 |
| 和 replicon | 偏離 X1（放的地方不同，記錄規則相同） | 最接近（側表） | 對應 `EntityCommands::apply_diff`（延遲那一條） |
| 工時差 | 基準 | +1 h（清理、表） | +3 h，而且改變遊戲邏輯的時序 |

另兩個看過、不採的：**D** 入口要 `ExclusiveWorld<>`（replicon `EntityWorldMut` 的形）——作者的 `JudgeShots` 得改成獨占 System，排程串行；**E** net 提供一個把 `Write<T>` 與 `Write<DiffHistory<T>>` 綁成一個參數的型別，可以免掉「兩個 `Mut` 拿到不同實體」——要 Module 能自訂 System 參數（`ParamTraits`），`SystemTraits.hpp:294` 看起來只收 Kernel 的 handle，**未確認**；確認可行也要動 Kernel，不在本批。

**推薦 A**：生命週期交給 ECS、不寫清理；和 B 一樣要多一個參數、要登記；C 改了「值什麼時候變」，不是同一個機制。

**誰把 `DiffHistory<T>` 放到實體上**：伺服器的 `ReplicateOut` 在每幀驗證時（4.4 步驟 1）替有 `T`、沒有歷史的實體補上（`ExclusiveWorld` 的 `Insert`），在送給任何 Peer 之前。在那之前的改值沒有歷史可記，只套用；那時還沒有 Peer 收過這個實體的 `T`，正確性不受影響。不用 Kernel 的 `Add<T>` observer：少一個依賴同步點順序的地方（4.11）。

**歷史跟著實體活，不跟著 `T`**：`T` 被拿掉時歷史留著，再加回 `T` 時接著原來的索引走（驗證把它當直接寫，索引 +1）。理由：同一 tick 拿掉又加回時，結構更新看到的遮罩沒變、不送結構（淨結果，`-net-tick-as-commit`），Peer 的游標還指著舊索引；如果歷史重來、索引從 0 起，Client 會把新的值當成「比基準舊」丟掉，永遠收不到（第 4.9 節 DI-3）。

### 4.3 直接寫的偵測（第 10 節 Q2）

作者可以不經入口直接寫 `T`（`*players.GetMut<HitLog>(e) = ...`）。照決定：這時退回送整份並計數。要偵測兩種情況：

1. **兩次送出之間只有直接寫**：送出時元件的戳記和歷史記的不同 → 送整份。Kernel 不必改：`ReplicateOut` 本來就有每格的戳記（`Replication.cpp:161`）。
2. **直接寫之後、同一段時間裡又經入口改**：送出時戳記和歷史記的相同（最後一次是入口寫的），1 抓不到。Client 會拿「直接寫之前的值」套後面的操作——**值錯了，而且一直錯到下一次整份**。replicon 在記錄時比 `last_changed()` 抓它（`diff.rs:137`、`:226-237`）。

GYO 的 `Mut<T>` 現在讀不到格子的戳記，所以 2 要 Kernel 加一個唯讀的 `Mut<T>::LastChanged()`（偏離 X2，Bevy 同名）。

- **A〔推薦〕**：加 `LastChanged()`。入口記錄前讀它，和歷史記的不同就清歷史、索引 +2、這一筆不記（照 replicon `record`）；寫完再讀一次記進歷史，送出時拿它和格子的戳記比（1）。約 1 h（含 Kernel 測試、kernel 頁一句）。Kernel 公開介面加一個函式，和 Kernel 淨結果卡（#494 之後，改 `ApplySync`）不碰同一處。
- **B**：不改 Kernel。入口拿不到戳記，所以 1 也要換寫法：每幀驗證時記下「這次看到的 `T` 戳記與索引」，下一次「戳記變了、索引沒動」才算直接寫。2 寫成限界（RC-NT20），由測試記下「會錯到下一次整份」。

剩下的限界（A、B 都有，replicon 也有）：**同一次 System 呼叫裡，入口之後的直接寫偵測不到**——戳記每次呼叫一個（`engine/ecs/kernel/src/Executor.cpp:377`），兩次寫的戳記相同。列 RC-NT15。

### 4.4 伺服器：歷史、驗證、選形式

`DiffHistory<T>`（伺服器上掛在實體，`kInSummary = false`，不登記給 authority、不回滾、不進 digest）：

```text
index      u32   最新一筆操作的索引（Snapshot 的索引也是它）
base       u32   最後一次清歷史時的索引（分辨退整份的原因）
lastStamp  optional<ChangeStamp>   最後一次經入口寫、或驗證時看到的 T 的戳記
ring       最多 kHistoryLength 筆 Diff（最舊的先丟）
directWrites u64 偵測到直接寫的次數
```

**入口 `Net::ApplyDiff(Mut<T> value, Mut<DiffHistory<T>> history, diff)`**（Q2＝A 的寫法；B 見 4.3）：

1. `history` 是空的（單機、Client、還沒補上）→ 只呼叫 `T::ApplyDiff`。
2. 否則：`before = value.LastChanged()`；`ok = T::ApplyDiff(value.Get(), diff)`；`after = value.LastChanged()`（＝這次呼叫的戳記）。
3. `lastStamp` ≠ `before` → 之前有直接寫：清 `ring`、`index += 2`、`base = index`、`directWrites += 1`，這一筆不記（沒有 Client 有它的基準）；`lastStamp = after`；回 `ok`。**先比再看結果**：回 false 時也要比，否則之前的直接寫會被吞掉（修訂 1，B1）。
4. `ok` 是 false（照約定值不動）→ `lastStamp = after`（`Get()` 打上了戳記，值沒變，歷史仍對）；回 false，不記。
5. 否則 `index += 1`、`ring` 加這一筆（超過長度丟最舊）；`lastStamp = after`；回 true。

**每幀驗證**（`ReplicateOut` 取快照之後、各 Peer 之前，每個 diff 型 wire 每個有 `T` 的實體一次）：

1. 沒有 `DiffHistory<T>` → 補上：`index = 0`、`base = 0`、`lastStamp = T 的戳記`（還沒有 Peer 收過，從這裡起算）。
2. `lastStamp` ≠ `T` 的戳記 → 直接寫（含拿掉又加回 `T`）：清 `ring`、`index += 1`、`base = index`、`lastStamp = T 的戳記`、`directWrites += 1`。
3. 這一幀的整份 bytes（`[0][index][T]`）照舊每格編一次、各 Peer 共用。

**選形式**（某 Peer、某實體、某 diff 型 wire，在 `changedMask` 裡時）：

- 游標 `c` 有值，且 `c < index`、`index − c ≤ ring.size()` → `Diffs`：`ring` 最後 `index − c` 筆。
- `c == index`（只在入口回 false 時出現：戳記變了、值沒變）→ 這個 wire 不送（Client 的值已經是它）。
- 否則 → `Snapshot{index}`；原因：沒有游標／`c < base`（直接寫之後）／超窗。各自計數（4.10）。
- `changedMask` 的判定不變（戳記 > `confirmedStamp`）：一個 diff 型 wire 只在 `T` 確認點之後有變時才送。

**結構更新**（生成、附上、替換、加減元件、關係來源變了、再看到、resync 之後）：diff 型 wire 一律 `Snapshot{index}`，可靠送出成功就把游標設成 `index`（和 `confirmedStamp = now` 同一處，`Replication.cpp:946-947`）。

### 4.5 帳本與確認

- `LedgerEntity` 加 `cursors`：這個實體每個 diff 型 wire 的游標（`(wire u16, index u32)` 的小陣列；沒有 diff 型 wire 的實體是空的，W-8 照舊）。
- `PendingPart` 加 `diffs`：這一則帶的 `(entity, wire, index)`（`Diffs` 的 `to` 或 `Snapshot` 的 `index`）。
- `Confirm(tick, part)`：和 `confirmedStamp` 同一處（`Replication.cpp:279-284`），每一筆 `cursor = max(cursor, index)`（實體還在帳本、那個 wire 還在遮罩裡才寫）。**沒有游標時，只有整份的確認會建立游標；操作的確認不建**（實作時補，2026-12-12）：`DiffReset` 之後，在途的 `Diffs` 在 Client 因「沒有基準」被丟掉、那則照常確認；若讓它建游標，伺服器以為 Client 有那個索引，之後一直送 Client 套不上的操作。
- 實體從帳本拿掉（刪除、藏起、看不到）→ 游標一起沒了；那個 wire 從帳本的遮罩拿掉（元件被拿掉）→ 那個游標拿掉；resync → 整個帳本清空（`:237-248`）。
- pending 超過 256 tick 丟掉（`kPendingTicks`）和歷史長度無關：丟掉的 pending 只是「那則的確認不再算」，游標停在舊的地方，下次照 4.4 選形式。

### 4.6 wire 與協議 hash

diff 型元件在 `Components`（`Replication.cpp:190-207`）的那一段 bytes（本來就有 u32 長度前綴）改成：

```text
u8  form          0 = Snapshot，1 = Diffs，其他 = Malformed
Snapshot: u32 index, 然後 T 的 codec bytes（到這一段結束）
Diffs:    u32 to, u16 count（≥ 1）, 然後 count 個 Diff 的 codec bytes（依序；from = to − count）
```

- 非 diff 型元件的 bytes 不變。
- 協議 hash：diff 型那一段寫 `c:name:version:diff=<diffCodec.version>;`。沒有 diff 型元件的登記，hash 和現在逐位元相同（加測試釘住）。兩端一端 `Replicate`、一端 `ReplicateDiff` → hash 不同 → `ProtocolMismatch`。
- **新的訊息種類 `Kind::DiffReset = 8`**（Client → 伺服器，可靠通道，和 `Confirm` 同一條）：`u32 count`＋count 個 `(EntityId, u16 wire)`。只有登記了 diff 型元件的兩端才會送收；登記了 diff 型元件，hash 就和沒有這個功能的一端不同、連不上，所以舊的一端不會收到它。
- `kNetProtocolVersion`（`Handshake.hpp:34`，6）不變：既有訊息的框架沒變，新的種類只在 hash 相同（兩端都有這個功能）時出現。

### 4.7 Client：確認過的值、套用、K1／K3

`NetReplicaState` 加 `diffBases`：每個（實體, diff 型 wire）一份 `{index, T 的 codec bytes}`。**這是伺服器確認過的值，不是 World 的值**（偏離 X4）。

收到 diff 型元件的一段時，**先更新基準，再走既有的路**：

| 收到 | 條件 | 做什麼 |
|---|---|---|
| 結構更新裡的 `Snapshot{i, bytes}` | 一律 | 基準 ＝ `{i, bytes}`（結構可靠、有序，不會比已處理的值舊；作者換了會重用編號的配發器時也對，修訂 1 S4） |
| 值裡的 `Snapshot{i, bytes}` | 沒有基準 | 丟，計 `MissingTarget`（實體或元件已經不在：刪除、藏起、拿掉之後晚到的；基準只由結構建立，修訂 1 S2、S4）。例外：Client 送過 `DiffReset`、還沒收到整份的那個（實體, wire）→ 基準 ＝ `{i, bytes}`（實作時補，2026-12-12；不然 `DiffReset` 之後的整份也會被丟，修不好） |
| | `i ≤ 基準.index` | 舊值：K1 丟（`StaleValue`）；K3 照舊送進 inbox（那一 tick 的完整值，MC-1） |
| | 其他 | 基準 ＝ `{i, bytes}` |
| `Diffs{to, n, ops}` | 沒有基準 | 丟，計 `MissingTarget`（同上） |
| | `to ≤ 基準.index` | 舊值：K1 丟（`StaleValue`）；K3 從「確認值歷史」重建索引 `to` 的值送進 inbox（下面） |
| | `to − n > 基準.index` | 斷層：丟，計 `diffGaps`，清基準與確認值歷史、送 `DiffReset`（下面；照設計不會出現） |
| | 其他 | 解碼基準的 `T`，略過前 `基準.index − (to − n)` 筆，依序 `T::ApplyDiff` 其餘，編碼回 bytes；基準 ＝ `{to, 新 bytes}`。有一筆回 false → 丟、計 `Malformed`、清基準與確認值歷史、送 `DiffReset`（那則讀得完，照常確認） |

之後拿「基準的完整 `T` bytes」走現在每個元件的路：K3 可回滾 → `toInbox`（完整的 `T`，`Replication.hpp:1024-1032`）；K1／不回滾 → `apply`（CCR-8 先比再寫）；實體還沒在 → 等（`waitingDirect`）；比寫過的舊、超過回滾深度 → 照舊丟。

- **為什麼基準先更新**：既有的丟棄（超過回滾深度、`written` 比較新、實體還在等）是「World 這次不寫」，不是「沒收到」；這一則還是會被確認，伺服器的游標會前推。基準不跟上的話，下一則就從基準後面開始（斷層）。
- **K3 的確認值歷史**（修訂 1 B2）：可回滾的 diff 型 wire，Client 除了基準，還按索引留最近的確認值 `{index, tick, bytes}`，保留到「比 `latestConfirmed` 舊超過回滾深度」為止（回滾深度＝`NetWorldLink::rollbackDepth`，`Replication.hpp:519`；0 時保留到下一個確認點）。晚到的舊 tick：`Snapshot` 直接用它的值；`Diffs{to, n}` 找歷史裡索引在 `[to − n, to]` 之間最大的那份、套剩下的操作，得到索引 `to` 的值，用那則的 tick 送進 inbox（MC-1：「C 或之前的最後一個值」，`engine/modules/rollback/include/engine/rollback/Inbox.hpp:21-23`）。找不到（已修剪）→ 計 `BeyondDepth`，照現在超過回滾深度的規則。
  - **一定找得到（在保留期內）**：伺服器的 `from` 是當時的游標＝Client 確認過的 `to` 的最大值 M。處理 M 那則時，要嘛套進了基準（歷史有 M），要嘛它是舊值——那時基準已到某個 `to′ ≥ M`，而那則 `to′` 也被確認了，由 M 的最大性 `to′ = M`，歷史有 M。
  - 這是 lightyear 的做法（`crates/replication/replication/src/diff_history.rs:43-48`：單一的 live 基準不能越過還可能晚到的舊 tick）；K1 不需要（舊值照舊丟）。
- **斷層的恢復 `DiffReset`**（修訂 1 S3）：Client 遇到斷層、或自己套操作失敗時，清掉那個（實體, wire）的基準與確認值歷史，用 `DiffReset` 告訴伺服器。伺服器收到：那個游標拿掉、那個實體的 `confirmedStamp` 歸 0（下一個 tick 整個實體的值重送，diff 型 wire 送整份，原因「Client 要求」）。那則照常確認（不確認的話其他實體與 K3 的確認點都會卡住）。之後到的、比整份早送出的 `Diffs` 因「沒有基準」計 `MissingTarget` 丟掉。一次來回就自己修好；不送的話，伺服器的游標會一直跟著確認前進、永遠不超窗，這個實體這一生都錯。
- **一則讀不完就不確認**（新規則，對所有值的 part）：現在讀到一半回 `{}`、照樣確認（第 3 節）。有 diff 之後，確認了而沒套進基準＝游標前推、基準沒動。改成：整則先讀完（各段的長度、wire 合法），讀不完的整則丟、計 `Malformed`、**不確認**，伺服器照確認點重送。這也修掉現在非 diff 元件的同一個洞（確認了、值卻沒寫，要等它下次變才會再送）。只在 bytes 壞掉時出現（兩端登記不同已被 hash 擋掉）。
- **基準的清除**：實體刪除、替換、藏起（`Placed` 的 Hide）、元件拿掉 → 清那些（實體, wire）；新世代 → 全清；resync 是新的 Client World，本來就從空開始。附上、再看到、生成一定帶結構裡的 `Snapshot`，重新建立。
- Client 不記操作歷史，也不讀 `DiffHistory<T>`。Client 自己的 System 改 `T`（預測）不影響基準。

### 4.8 單機與 Client 的代價

- 沒有 net 的 World：多登記一個型別、0 個格子；入口是一次空檢查後直接 `T::ApplyDiff`。
- Client World：`DiffHistory<T>` 登記但沒有格子（伺服器才補）；`JudgeShots` 在 Client 本來就因 `OnServer` 不跑。
- 沒有 diff 型登記的 World：`ReplicateOut` 與 `ApplyValues` 多一個「這個 wire 是不是 diff 型」的判斷，其他不變；hash 不變。

### 4.9 不變式（實作與測試照這幾條寫）

- **DI-1**（還原）：Client 每次更新基準後，基準的 bytes＝伺服器在「那則訊息的 tick」的 `T` 的 codec bytes；K3 送進 inbox 的每個 `(tick, 值)`＝伺服器在那個 tick 的 `T`——前提是作者的操作都經入口、或直接寫被偵測到（RC-NT15 以外）。（修訂 1 S1：亂序時基準可能比「剛確認的那個 tick」新，所以比的是基準最後一次更新的那則。）
- **DI-2**（有變就有新索引）：`T` 的值只會因「入口」（`index += 1` 或 `+= 2`）或「直接寫」（下一次驗證 `index += 1`）而變；入口回 false 時戳記變、值與索引不變（4.4 送整份）。所以送 `Diffs` 時游標之後的操作就是「確認的值」到「現在的值」的全部變化。
- **DI-3**（索引只往前、對得上值）：同一個（實體, wire）的索引在伺服器 World 的一生裡只增不減（歷史跟著實體活，4.2）；任何 Client 拿到的 `{i, 值}`，都等於伺服器在「`index` 等於 i 的那一刻」的 `T`。所以 Client 用「索引不比基準新就丟」判舊值是對的。新世代是新的 World，Client 那時清掉全部基準（4.7）。
- **DI-4**（游標不超過基準）：伺服器的游標只在 Client 確認的 part 上前推；Client 確認一個 part 前，那個 part 裡有基準的 diff 段都已進基準（4.7 的「基準先更新」與「讀不完不確認」）。所以伺服器選 `Diffs` 時的 `from = c ≤ 基準.index`，`diffGaps` 照設計是 0；萬一出現（程式的錯），`DiffReset` 一次來回修好。基準被清掉的（實體刪除、藏起、元件拿掉）不算斷層，計 `MissingTarget`。
- **DI-5**（同一 tick 一次 commit）：一則訊息裡同一個（實體, wire）只有一段；Client 把整段套完才寫一次 World（一次 `Modify` 或一次 inbox 的值），不露出中間狀態。

### 4.10 計數

| 在哪 | 欄位 | 說明 |
|---|---|---|
| `PeerLedger` | `diffSnapshots[原因]`：結構、沒有游標、直接寫之後、超窗、Client 要求（`DiffReset`） | 每次送整份一筆 |
| | `diffResetsReceived` | 收到的 `DiffReset` 筆數（照設計是 0） |
| | `diffMessages`、`diffOps` | 送 `Diffs` 的次數與操作數；機制沒被用到時是 0 |
| `DiffHistory<T>` | `directWrites` | 伺服器偵測到的直接寫 |
| `NetReplicaState` | `diffSnapshotsApplied`、`diffMessagesApplied`、`diffOpsApplied`、`diffGaps`、`diffResetsSent`、`diffHistoryRebuilt` | `diffGaps`、`diffResetsSent` 照設計是 0，測試每個情境都檢查（測 `DiffReset` 的那一條除外）；`diffHistoryRebuilt`＝K3 從確認值歷史重建的次數 |

舊的丟棄（`StaleValue`、`Malformed`）照舊用 `ReplicaDrop`，不加新的列舉值。

### 4.11 和既有決定的關係

- **一個 tick＝一次 commit**（`-net-tick-as-commit`）：commit 的內容是「那一 tick 每個實體的淨結果」。diff 型元件的淨結果就是 `T` 在那一 tick 的值；`Diffs` 是把「從確認點到這一 tick」的值變化編碼成操作，Client 整段套完才寫一次（DI-5）。同一 tick 裡「加一筆再清空」照操作送，套完的值和整份送相同。不壓縮操作（replicon 也不），`Diffs` 比整份大時照樣送 `Diffs`（RC-NT17）。
- **Kernel 同步點的套用順序**（#494 之後的實作卡會改 `ApplySync`）：**本份不依賴**。伺服器的記錄在入口當下（`Mut<T>` 立即寫，不經延遲指令）；歷史由 `ReplicateOut` 補（不用 `Add<T>` observer）；Client 由 net 自己寫 World。延遲指令或同步點怎麼排，只會影響「`T` 什麼時候出現」，缺歷史就退整份。
- **K3**：Inbox 收完整的 `T`，回滾的比較照舊用 `operator==`／`HashValue`；`RollbackInbox` 的「部分元件」`NotImplemented`（`engine/modules/rollback/include/engine/rollback/Inbox.hpp:26-28`）不碰。
- **〈後續小事〉「net 結構更新帶全部複製元件」**：查證結果（第 3 節末）補進那一列：「有意（帳本每實體一個確認點），可安全收窄成 replicon 的『確認點之後變了的』」。本份不改。

### 4.11a 批次表〈後續小事〉裡觸發條件指到本批的列（主會話 2026-12-11 補充 brief）

| 列（`rebuild-batch-plan.zh-Hant.md`） | 判斷 | 理由與證據 |
|---|---|---|
| 第 171 列：net 結構更新帶全部複製元件 | **不做**；查證結果寫回那一列 | 查了：有意、而且現在的帳本需要（第 3 節末：確認點每實體一個，`Replication.cpp:923`、`:946-947`）；可安全收窄成 replicon「確認點之後變了的」（`server.rs:893-899`、`:990-1010`），但那是省 bytes 的改動，不是同步差分的一部分，收窄時要改帳本的前推規則與結構那條路的測試，混進本批會讓「差分錯了」與「收窄錯了」分不開。本批照現規則，diff 型在結構裡送整份。觸發條件改成「量到結構更新的大小成了問題，或下一次改結構路徑的批」 |
| 第 301 列：網路複製的外來編號也要先動配發器的範圍 | **不做**；已由 net Module 處理，那一列可標完成 | net 宣告第 81 行明寫「本頁在 D-4 處理」；D-4：握手時比對兩端配發器範圍，重疊就拒絕（`net-module-declaration.zh-Hant.md:246`；程式 `engine/modules/net/src/Handshake.cpp:41-43`、`IdRangeOverlap`；`NetModule.cpp:48`、`:224`、`:284-297`）；怎麼分開由產品決定（LIM-7）。本批不產生新的編號、不碰配發器 |
| 第 363 列：`Handshake.cpp:95` 與 authority `Registrations.cpp:79` 自己把 `Sha256` 的 hex 轉回數字 | **不做** | 本批不碰這兩處：握手的挑戰值（`Handshake.cpp:88-96`）與 authority 的 digest（`Registrations.cpp:74-84`）都和差分無關；本批的協議 hash 照舊走 `NetRegistry::Hash` 的 FNV-1a（`Replication.cpp:23-47`），不用 SHA-256。觸發條件不變 |

### 4.12 限界（加進 `net.zh-Hant.md` 的 RC 表）

- **RC-NT15**：同一次 System 呼叫裡，入口之後的直接寫偵測不到（戳記每次呼叫一個；replicon 同）。值會錯到下一次整份。有點名的產品需要時再看要不要每次寫一個戳記。
- **RC-NT16**：只有元件的差分；Resource 的差分（replicon `apply_resource_diff`）等有點名的 Resource。
- **RC-NT17**：不壓縮操作；`Diffs` 比整份大也送 `Diffs`（replicon 同）。有點名的情境量到再看。
- **RC-NT18**：索引 u32、不回繞（同 tick 的限界）。一個實體一個 World 裡 2^32 次操作不在範圍內。
- **RC-NT19**：斷層（DI-4 說它不會出現）靠 `DiffReset` 一次來回修好；在那之前 Client 的 World 保留斷層前的值。
- （Q2＝B 時加）**RC-NT20**：直接寫之後、下一次送出之前又經入口改，值會錯到下一次整份。

---

## 5. 第一個使用者：`HitRecord` → `HitLog`

```cpp
struct Hit final {
    std::uint64_t tick = 0;
    K::EntityId attacker = 0;
    sim::HitPart part = sim::HitPart::None;
};
// 這一命被打的每一次（只在 Match 寫）
struct HitLog final {
    std::vector<Hit> hits;
    struct Diff final { enum class Op : std::uint8_t { Add, Clear } op = Op::Add; Hit hit; };
    static bool ApplyDiff(HitLog& log, const Diff& diff);  // Clear 永遠成立；Add 永遠成立
    [[nodiscard]] std::uint32_t Count() const;
    [[nodiscard]] const Hit* Last() const;  // nullptr：這一命沒被打過
};
```

| 地方 | 改法 |
|---|---|
| 登記 | `authority.Component<HitLog>("HitLog")`（取代 `HitRecord`，位置不動、照舊預設回滾）；有 net：`ReplicateDiff<HitLog>`；單機：`RegisterDiffHistory<HitLog>` |
| `JudgeShots` | 命中時 `Net::ApplyDiff(..., Add{now, shooter, part})`；多一個 `Query<Write<DiffHistory<HitLog>>>` |
| `RespawnPlayers` | 新的一命 `Net::ApplyDiff(..., Clear)`（不直接寫） |
| 生成 | `HitLog{}`（結構帶整份） |
| 動畫 `AnimationInputOf` | 讀 `Last()` 的 tick 與部位（和現在讀「最後一次」相同） |
| 擊殺標記 `KilledBy` | 讀 `Last()` |
| Match log | `Count()` |
| 受擊回饋 | `LifeHitRecord` 改帶「這一命的清單」；`Observe` 把上次看到之後新加的**每一筆**各記一個方向（各自的開始時間），`Sample` 回方向的清單；`HitDirection` 在同一個 `Shape2d` 裡畫每一個（`ClientWorld.cpp:531-545` 本來就是點的集合）。閃光、HP 高亮、晃動、新一命不重播、死了不播：**不變**（一次 Observe 一次） |
| 受擊音效（`:1496`） | 不變（讀 `Count()`，一次 Observe 一次音效）。要「每一筆一次音效」是遊戲的呈現選擇，本份不改，列在回報 |
| Client 遠端內插 | 型別換掉，照舊複製 |
| codec | `HitLogCodec`（count u32＋每筆 tick u64、attacker u64、part）、`HitLogDiffCodec`（op u8＋hit），version 1 |

清單長度：一命的命中數由血量與傷害決定（遊戲規則），Engine 不設上限；超過 64 筆而有 Peer 落後時退整份（計數看得到）。

---

## 6. 測試

### 6.1 Engine（`tests/common/net/DiffReplicationTests.cpp`，新檔；MemoryLink 的丟包、重複、延遲〔`MemoryLink.hpp:24-32`〕）

測試型別 `Trail{std::vector<std::int32_t>}`，操作 `Push`、`PopFront(n)`、`Set(i, v)`、`Clear`（追加、刪前段、原地改、清空都有；`PopFront` 超過長度回 false）。

| # | 情境 | 判定 |
|---|---|---|
| T1 | 無損、每 tick 數個操作 | 每個確認 tick DI-1；`diffMessages > 0`；整份只有結構那一次 |
| T2 | 丟包 30%（固定種子） | DI-1；`diffGaps == 0` |
| T3 | 重複＋延遲（亂序） | DI-1（比基準最後一次更新的那則 tick）；`StaleValue` > 0；`diffGaps == 0` |
| T4 | Client 不確認超過 64 筆後恢復 | 原因「超窗」的整份 ≥ 1；DI-1 |
| T5 | 兩次送出之間只有直接寫 | 原因「直接寫之後」；`directWrites == 1`；DI-1 |
| T6 | 直接寫之後同一段又經入口改 | Q2＝A：記錄時偵測、DI-1；Q2＝B：寫成限界測試（值錯到下一次整份） |
| T7 | 兩個 Peer，一個丟包一個不丟 | 各自 DI-1；共用一份歷史 |
| T8 | Client World 換掉（resync）、斷線重連 | 基準重建；DI-1 |
| T9 | `PeerVisibility` 藏起再看到；`Placed` 的 Hide／Attach；都加延遲 | 再看到時結構帶整份；藏起後晚到的值計 `MissingTarget`、不計 `diffGaps`；DI-1 |
| T10 | 伺服器換 World（新世代） | 索引從新歷史開始；Client 不用舊基準；DI-1 |
| T11 | K3（Client 有回滾策略），含「後一 tick 先到、前一 tick 晚到」（敵對式檢查 B2 的反例） | inbox 收到的每個 `(tick, 值)`＝伺服器那 tick 的 `T`（晚到的 `Diffs` 由確認值歷史重建，`diffHistoryRebuilt > 0`）；不因 diff 多出回滾 |
| T12 | 值預算延後這個實體 | 游標不動；之後的 `Diffs` 從原游標起 |
| T13 | 協議 hash | 沒有 diff 型的登記 hash 等於固定值（釘住）；一端 diff 一端整份 → `ProtocolMismatch` |
| T14 | 沒有 net 的 World | 入口只套用；結果等於直接呼叫 `T::ApplyDiff` |
| T15 | A/B：同一劇本 `Replicate<Trail>` 與 `ReplicateDiff<Trail>` | Client 每個確認 tick 的 `Trail` 相同；累積型劇本裡 diff 送的 bytes 較少（數值寫進 dev_log） |
| T16 | 一則值 part 的 bytes 壞掉 | 不確認、計 `Malformed`；之後 DI-1 |
| T17 | `T::ApplyDiff` 回 false | 入口回 false、不記；伺服器、Client 都不動 |
| T18 | `Mut<T>::LastChanged()`（Q2＝A，Kernel 測試） | 讀不改戳記；寫後等於那次呼叫的戳記 |
| T19 | 同一 tick 拿掉 `T` 又加回（遮罩不變、不送結構）；另一 tick 拿掉、下一 tick 加回 | 兩種都：Client 收到新的值（不被當成舊值丟）；DI-1 |
| T20 | 斷層：測試型別的 `ApplyDiff` 在 Client 端被測試開關拒絕一次 | `diffResetsSent == 1`、伺服器原因「Client 要求」的整份 1 次；之後 DI-1 |
| T21 | 直接寫之後同一段裡入口回 false（敵對式檢查 B1 的反例） | 記錄時偵測到直接寫；DI-1 |

DI-1 的比法：每個確認的 tick，Client 的基準 bytes 和伺服器那 tick 的 `T` 的 codec bytes 逐位元組相同（伺服器每 tick 記一份當對照，只在測試裡）。

### 6.2 遊戲（`tests/object_fps_pvp/`）

- `HitLog`：`JudgeShots` 每次命中加一筆、`RespawnPlayers` 清空、單機 World 照樣運作。
- 兩個攻擊者在同一個 RTT 內各打一次，Client 的 `HitLog` 兩筆都在、受擊回饋出兩個方向（第 0 節的缺口）。
- 既有測試照第 8 節改。

network 標籤的測試只在本機跑（CI 跑 cpu｜shader）。

---

## 7. 突變（D184 範圍 A）

新加到 `docs/architecture/target/v2/scripts/net_mutations.json`（約 14 條）與遊戲的突變表（約 4 條），每條附 expect：

- 伺服器：記錄時的直接寫比較（Q2＝A）、驗證時的直接寫比較、拿掉 `T` 時歷史留著、超窗的邊界（`≤` → `<`）、`c < base` 的原因分類、`Confirm` 的 `max`、結構送出設游標、`Diffs` 取最後 `index − c` 筆。
- Client：`i ≤ 基準.index` 的舊值判定、略過前段的算式、結構的整份一律覆蓋、值的整份沒有基準不建、Hide／刪除時清基準、新世代清基準、讀不完不確認、確認值歷史的修剪與重建、斷層送 `DiffReset`、伺服器收到後歸 0。
- 入口：回 false 時仍先比戳記（B1）。
- hash：`:diff=` 那一段。
- 遊戲：`Add` 不加、`Clear` 不清、受擊回饋只取最後一筆方向。

（修訂 2：Client 那一行原本還有「基準先更新」的順序；使用者核定等價、不做成突變，`v8-arch-gyo2-1212-499-baseline-order-mutation-equivalent`。）

每批只跑相關突變；合併前在 Linux 主機（`docker --context gyo-linux`）跑範圍 A 的完整重跑。

---

## 8. 改判定的檢證

| 項目 | 批 | 改了什麼 | 守的性質與誰接著守 |
|---|---|---|---|
| `tests/object_fps_pvp/client/HitMarkTests.cpp:28-52`（`HitBy` 造 `HitRecord`） | S5 | 改造 `HitLog`（一筆） | 判定不變（擊殺標記看最後一筆的 tick 與攻擊者） |
| `tests/object_fps_pvp/HitFeedbackTests.cpp`（`LifeHitRecord{lives, count}`、單一方向） | S5 | 輸入改成清單；方向從一個變成清單 | 守的：新的命中開始一次效果、新一命不重播、死了不播、重複或晚到的狀態不重播（照舊斷言）。緊的面：每一筆新的命中各有一個方向（新斷言）。緩的面：無 |
| `tests/object_fps_pvp/client/ClientTests.cpp:1055`、`:2805`、`:2839`（Match 改 `HitRecord`、Client `hits == 1`） | S5 | 改經入口加一筆、Client `Count() == 1` | 守的性質不變（Match 的命中到得了 Client） |
| net 既有測試裡「讀不完的 part 也確認」的斷言（若有；S3 第 1 步查） | S3 | 改成不確認 | 守的：壞掉的 bytes 不寫進 World（照舊）。緊的面：不再確認沒處理完的則。查不到就不適用，寫進 dev_log |
| 協議 hash 的既有測試 | S2 | 不改；另加「沒有 diff 型時 hash 不變」 | — |

每項的守的性質、緩的面、緊的面、其他判定是否繼續守、證據位置，寫進該批 dev_log；檢證者 Opus／high 照實際資料確認。

---

## 9. 分批、模型與檔位、估時、停止

全部屬**上段**（net 的公開介面與 wire、Kernel 的公開介面、回滾路徑）。一個 PR（本宣告的 draft PR 接著放實作），每批一個或數個 commit，dev_log 同一變更。

| 批 | 內容 | 實作者 | 估時 |
|---|---|---|---|
| S1 | Kernel `Mut<T>::LastChanged()`＋T18＋kernel 頁一句（Q2＝A 時；B 時跳過） | Opus／high | 1 h |
| S2 | net 送的一側：概念、`ReplicateDiff`、`RegisterDiffHistory`、`DiffHistory`、入口、每幀驗證、帳本游標、選形式、wire、hash、伺服器計數 | Opus／high | 12 h |
| S3 | net 收的一側：基準、套用、K1／K3、K3 的確認值歷史、`DiffReset`（兩端）、清除點、讀不完不確認、Client 計數 | Opus／high | 13 h |
| S4 | Engine 測試型別＋T1～T17、T19～T21＋net 突變 | Opus／high | 8 h |
| S5 | `HitLog`、受擊回饋、遊戲測試、遊戲突變 | Opus／high | 8 h |
| S6 | `net.zh-Hant.md` 第 8 節加〈元件內差分〉小節與 RC-NT15～19（20）、批次表那一列、〈後續小事〉第 171、301 列照第 4.11a 節改寫、dev_log 收尾 | Opus／high | 2 h |

- 合計約 44 h（研究頁 38 h＋S1 的 1 h＋修訂 1 加的 K3 確認值歷史 3 h、`DiffReset` 2 h）；**停止門檻 57 h**（brief，不變；約 44 h 的 1.3 倍）。單一問題超過 2 h 停下回報。
- **審查**：純淨 Code Review 用 Fable／high（機制級；navigator「純淨的 Code Review」）；範圍只給 git 範圍。改判定的檢證者 Opus／high。
- **宣告的敵對式檢查**：已做（修訂 1，結果與處理在開頭的修訂紀錄）。
- **驗證**：L1 三平台綠；network 測試本機；突變照第 7 節；證據放主 checkout `build/evidence/v8-arch-gyo2-sync-diff/`。

---

## 10. 要使用者決定的事

**Q1 寫入入口的形狀**（第 4.2 節）
- **A** 元件 `DiffHistory<T>`，作者 System 多一個 `Query<Write<DiffHistory<T>>>`。**推薦。**
- **B** net 的 Resource 按實體的表（最像 replicon 的側表；要另寫清理）。
- **C** 延遲：作者送訊息、net 的 System 套用（值的變化時點移到同步點之後）。

**Q2 直接寫之後又經入口改的偵測**（第 4.3 節）
- **A** Kernel 的 `Mut<T>` 加唯讀的 `LastChanged()`（Bevy `DetectChanges::last_changed` 同名），記錄時偵測（照 replicon）。約 1 h。**推薦。**
- **B** 不改 Kernel，只在送出時偵測；「直接寫之後同一段又經入口改」寫成限界（值錯到下一次整份）。

**本卡自己判、列給使用者看的**（不必回答，有意見再說）：
1. 歷史長度不進協議 hash（偏離 X6）。
2. 索引 u32、不環繞（偏離 X5）。
3. 「一則讀不完就不確認」對所有值的 part（第 4.7 節）：順手修掉非 diff 元件同樣的洞，一條規則、不寫 diff 特例。
4. 受擊回饋：方向每一筆一個；閃光、晃動、音效照舊一次 Observe 一次（第 5 節）。
5. 研究頁第 3.6 節：查了，有意，可安全收窄，本份不改（第 3 節末、第 4.11 節）。
6. 〈後續小事〉第 171、301、363 列都不在本批做：171 寫回查證、301 已由 net D-4 處理可標完成、363 本批不碰（第 4.11a 節）。

---

## 11. 未查、未確認

- net 既有測試有沒有斷言「讀不完的 part 也確認」：S3 第 1 步查（第 8 節）。
- 受擊回饋多個方向同時出現時畫面是否好讀：只能實機看；測試只判「每一筆有一個方向」。
- `Mut<T>::LastChanged()` 對 Kernel 的 Layer 2 驗證（`TakeSnapshots`／`CompareAfter`）沒有影響：唯讀、不碰戳記，S1 跑 Kernel 全部測試確認。
