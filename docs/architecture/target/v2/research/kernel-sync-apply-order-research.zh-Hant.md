<!-- batch: v2-kernel-sync-apply-order-research -->
# Kernel 同步點套用延遲指令的順序：研究（`v8-arch-gyo2-kernel-sync-apply-order`）

2026-12-11 新建。Owner：研究卡（GYO2 重建主會話開出；使用者 2026-12-11 在主會話說「現在開研究卡」）。作者 Opus 5.5／high；flecs、Unity Entities、Unreal Mass 的讀碼由一個子 agent（Opus／high，Explore 唯讀）做，結論由作者抽查。**只研究、不改程式**；要使用者決定的問題在第 7 節。

這是 Kernel 機制，屬上段（navigator：觸及 Design Invariants）。改不改 Kernel 由使用者看完這份研究後決定。

> **修訂 1（2026-12-11，使用者已決定）**：使用者看過這份研究，先改開決策卡（#494，決策頁 `research/kernel-sync-apply-order-decision.zh-Hant.md`）整合取捨，再決定 **Q1 C、Q2 A、Q3 B、Q4 A**（HANDOFF `v8-arch-gyo2-1211-kernel-sync-net-result`，gyo2 `fa313bfcd`）。對應本頁第 7 節：Q1＝C 採用；Q-C1 照建議（淨變化為零不跑 hook／observer、不補初始值）；**Q-C2 和本頁建議不同**——「先生成再刪除→活下來」這次一起改，實體層也照同一條淨結果規則；Q-C3＝`step.taken`→`OutOfReach` 留成遊戲規則。理由（使用者 11-30「一個 tick＝一次 commit，只送淨結果、不寫特例」，只改格層會留下兩條規則）與代價（估時改成約 2.5～4 天、停止條件多一條）以 HANDOFF 那一列與決策頁為準。下面第 0～7 節保留當時的研究原文；和決定不同的地方在原處加了「修訂 1」註記。

## 0. 結論先講

- **原設計的理由找得到**：spec F.8 取捨 1、entity-store DI 4——「照記錄順序套用，結果會依規則跑的先後而定」，所以改成「階段＋id」，讓結果不依 System **之間**的記錄先後。出處在第 2 節。
- **使用者 2026-11-14 已經決定過一次「維持」**（HANDOFF `v8-arch-gyo2-sync-order-keep`）：當時比過「照記錄先後（Bevy）」與「分階段＋依 id」，知道「先加上再移除→元件還在」這個反直覺結果，選維持；「同一個 System 裡照程式先後、System 之間分階段」那一種**沒分析過**。這份研究的建議 C 會推翻那個決定的一半（Remove／Insert 那一半；despawn／spawn 那一半不動），所以第 2.3 節逐條列當時的理由現在還成不成立，最後由使用者決定。
- **那次決定的前提有兩個後來變了**：(1) 兩天後的 2026-11-16，使用者決定 Kernel 不偵測歧義、沒有先後的衝突照登記順序平手（DI-KS 5：「Kernel 不保證結果對登記順序不敏感」）；Insert 對 Insert 本來就由 (planPos, recSeq) 決勝，也就是照 Plan 的先後，只有 Remove 對 Insert 例外。(2) 11-14 的紀錄寫「今天沒有新的事實推翻它」；現在有了：I4 的漏斗實際寫出了雙重狀態，靠遊戲層的疊加帳擋（第 1.2 節）。
- **現況連 GYO 自己的承諾都沒守住**：spec F.2 說「同一 System 內的多筆同鍵紀錄依該 System 的記錄序（recSeq，就是函式體的程式順序）」。I4 的撿起與丟下是**同一個 System、同一次呼叫**記下的（`GroundItems.cpp:408`～`:414`），結果卻不照程式順序。
- **別家**（第 3 節）：Bevy、flecs、Unity Entities 都讓同一 (實體, 元件) 的淨效果照記錄先後——「插入後移除」最後沒有。flecs 也為效率重排（逐實體批次），但特地保住同一格的先後。Unreal Mass 據樣本的 README 照種類分組（Add 先於 Remove，和 GYO 相反），外掛原始碼不在本機、未確認。
- **建議 C**：保留分階段（hook、初始值、關係、生成拒絕、Restore 都靠它），只把**同一 (實體, 元件) 的 Remove 與 Insert 照 (planPos, recSeq) 合成最後狀態**——一格的最後一筆是 Remove，就不寫入比它早的 Insert。決定性不變（鍵本來就唯一、全序）；Restore 不受影響（它對一格只記一筆）；Kernel 改第 3～5 步，連宣告、測試、文件約 1 個工作天；骨架測試有一案要改判定。理由在第 6 節。

## 1. 問題與現況

### 1.1 現況的套用順序

`World::ApplySync`（`engine/ecs/kernel/src/World.cpp:822` 起）把一個同步窗的紀錄分兩次套用（第 0 步：上一窗 hook 的紀錄；第 1～7 步：這一窗的紀錄），每次照階段：

| 步 | 做什麼 | 排序鍵 | 出處 |
|---|---|---|---|
| 2 | despawn | EntityId 升冪、去重、只對活著的 | `World.cpp:908`～`:998` |
| 3 | remove | (EntityId, ComponentId) 升冪、去重 | `World.cpp:1000`～`:1016` |
| 4 | spawn | (EntityId, planPos, recSeq) | `World.cpp:1020`～`:1118` |
| 5 | insert | (EntityId, ComponentId, planPos, recSeq)，同一格取最大的 (planPos, recSeq) | `World.cpp:1120`～`:1185` |
| 5b | 關係 | 每種關係照 (planPos, recSeq) | `World.cpp:1191`～`:1257` |
| 5a | 初始值 | (EntityId, ComponentId)，一輪一輪 | `World.cpp:1259`～`:1285` |
| 6 | OnAdd | (EntityId, ComponentId) | `World.cpp:1287`～`:1292` |
| 7 | resource | (ResourceId, planPos, recSeq) | `World.cpp:1294`～`:1313` |
| 最後 | `Commands::Trigger` 的 observer | 記錄先後 | `World.cpp:1321`～`:1329` |

第 3 步的 remove **不看 (planPos, recSeq)**（`World.cpp:1001`～`:1004` 只收 `(r.entity, r.id)`），第 5 步也不看有沒有比它晚的 remove。所以同一格：

| 記錄先後 | 現況的結果 | 照記錄順序的結果 |
|---|---|---|
| Remove → Insert | 格子在（先 OnRemove 再 OnAdd） | 格子在（相同） |
| Insert → Remove | **格子在**（Remove 對還沒寫入的格子無作用，或拿掉舊格後被 Insert 寫回） | 格子不在 |
| Insert(a) → Remove → Insert(b) | b | b（相同） |

只有「Insert 之後有 Remove」這一種和記錄順序不同。紀錄本身其實帶著 planPos 與 recSeq（`detail/Context.hpp:105`～`:112`；spec F.1 的資料模型 `removes : vector<{EntityId, ComponentId}>` 沒有這兩欄，實作的 `Record` 是統一的一種，每筆都有）。

### 1.2 I4 碰到的後果

`games/object_fps_pvp/src/world/GroundItems.cpp:408`～`:418`：同一步撿起（Remove `OnGround`＋Insert `ItemIn`）再 `Drop`（Remove `ItemIn`＋Insert `OnGround`），最後 `ItemIn` 與 `OnGround` 都在。遊戲層的處理：漏斗用 `step.taken` 記下這一步才撿起的件，`Drop` 回 `OutOfReach`（`GroundItems.cpp:410`～`:412` 的註解直接寫了原因）；合併前核准頁第 3 節第 4 列（`inventory-i4-search-merge-approval.zh-Hant.md:36`）記為「I4-move 起就有的缺陷，漏斗端修，Kernel 不動」。

這不是 I4 才有的：任何 System 在一次呼叫裡「加上又拿掉」同一格，或排在後面的 System 拿掉前面的 System 剛加的格，都會這樣。作者要自己維護一份「這一步已經改了什麼」的疊加帳（I4 的 `step.taken`、`step.removed`、`step.made`），才能寫出照程式順序的邏輯。

## 2. 為什麼 GYO 這樣設計（核實推測）

推測是「決定性：平行 System 的指令不依賴執行緒時序」。核實的結果：**部分對**。原理由不是執行緒時序，而是「結果不依 System 之間的記錄先後（＝規則跑的先後、plugin 的登記順序）」。

### 2.1 出處

| 出處 | 內容（摘要） |
|---|---|
| spec F.8 取捨 1（`docs/architecture/plans/kernel/spec.zh-Hant.md:756`） | 「套用順序『階段＋id』（採提案 1）對『Plan 位置＋FIFO』（提案 2、3）。提案 2、3 的理由是 id 在套用時才配；本稿的 id 在記錄時已配好，所以能延伸 entity-store DI 4 到 insert 與 remove，結果與 System 之間的記錄順序無關（System 內部依 recSeq）。若使用者選 generation 模型，改回提案 2 的順序。」 |
| spec E.7、F.7 的 Bevy 對照（`spec.zh-Hant.md:642`、`:746`） | Bevy「套用依拓撲序 index、佇列內 FIFO」→ GYO「階段＋id」，理由「結果不依記錄順序（entity-store DI 4、E-12）；換 plugin 順序不會靜默改結果」 |
| spec F.2 開頭（`spec.zh-Hant.md:675`） | 「結果不依**各 System 之間**記錄的先後；同一 System 內的多筆同鍵紀錄依該 System 的記錄序（recSeq，就是函式體的程式順序，Serial 下決定）」；階段順序在修訂 S4 改成 despawn、remove 先於 spawn、insert，讓「刪 X 再以同 id 生成 X」成立 |
| entity-store DI 4（`docs/architecture/entity-store.md:144`～`:149`） | 「Reason: … applying changes in recording order would make the result depend on the order rules ran.」 |
| Kernel DI-KS 9（`docs/architecture/target/kernel.zh-Hant.md:47`） | 現行條文：「依 hook 佇列 → despawn → remove → spawn → insert → … 套用，每階段依 id，同鍵依 (planPos, recSeq)，鍵唯一……結果不依 System 之間的記錄順序。」守衛 J-3、J-31～J-34 |
| spec 第 472 行（歧義分析） | 「兩筆對同一 (實體, 元件) 的 insert 以 (planPos, recSeq) 決勝；remove 對 insert 同欄也依階段序而定」——當時「延後寫對延後寫、同一 ComponentId」算歧義配對，要求寫明先後 |

git 歷史：「階段＋id」與修訂 S4 在 spec 草稿 v0.1 一起進來（`2975e7c0f`，2026-11-11，`v8-arch-kernel-spec`，ultracode 規格的三份提案擇一）；實作從 `882486d05`（2026-11-14，`v8-arch-kernel-world-exec`）起，`2cfe42b24` 搬進 gyo2，`f82a8e366`（2026-11-21）只搬路徑。找不到「Remove 對 Insert 不看記錄先後」單獨被討論過的紀錄：spec 只論證了 insert 對 insert（F.6、B1 修訂），remove 的資料模型連 planPos/recSeq 都沒有。

### 2.2 前提的變化（判斷前先翻歷史）

| 前提 | 當時 | 現在 | 出處 |
|---|---|---|---|
| 沒有先後的兩個 System 的結果不依登記順序 | 歧義偵測 D-E8 強制寫明先後，所以 planPos 的大小就是宣告的先後 | **拿掉**。Kernel 照登記順序平手、不報錯；「Kernel 不保證結果對登記順序不敏感」 | DI-KS 5（`kernel.zh-Hant.md:34`）；HANDOFF `v8-arch-gyo2-no-ambiguity-detection`（2026-11-16，使用者：「偵測歧義其實是很麻煩的。我個人覺得沒必要」）；RC 3 拿掉 |
| 並行 | 含 (c) 的 schedule 可在守衛下開 Parallel | 一個 World 只有 Serial，任何 `Parallel` 是啟動錯誤 | LIM-2（`docs/architecture/target/limits.zh-Hant.md:12`） |
| id 的模型 | 不帶 generation；取捨 1 寫「選 generation 模型就改回提案 2」 | 鍵格式帶 index＋generation，但 id 仍在**記錄時**配（配發器是 Resource）。取捨 1 的字面條件成立，實質條件（套用時才配 id）沒成立 | spec 第 214 行（使用者 2026-11-11） |
| 兩端一致怎麼保證 | Kernel 的歧義規則 | 伺服器權威策略連線時比一致性指紋（含 System 的先後），不同就拒絕 | 同上 HANDOFF；`engine/modules/authority/src/ServerAuthorityStrategy.cpp:255` |

所以「階段＋id」原本要擋的「登記順序改變結果」，現在 Kernel 已經對所有其他情況接受了（insert 對 insert 由 planPos 決勝，而 planPos 在沒寫先後時就是登記順序）。Remove 對 Insert 是唯一還不照 Plan 先後的。決定性本身從來不靠「階段」：(planPos, recSeq) 在一窗內唯一（spec F.1），Serial 下 Plan 的位置是固定的，照它排一樣是全序、三平台相同。

### 2.3 使用者 2026-11-14 的「維持」決定，理由逐條對照

HANDOFF `v8-arch-gyo2-sync-order-keep`（`docs/architecture/target/v2/HANDOFF.md:47`；對照表 `rebuild-1111-decisions-status.zh-Hant.md` 第 7 節第 2 件）。當時的經過：使用者聽完兩種做法後說「我記得這個討論過的，當時在說 Entity ID 的問題，你先去查一下。」側邊會話查到 2026-11-11 的原始對話、建議維持並把兩個反直覺結果寫進說明頁，使用者回「轉回去。」11-11 的原始討論集中在 **despawn**：使用者問「這個 Despawn 的順序是固定的嗎？」「為何不能在最後呢？」，用「一個 tick 裡玩家 10 中彈死亡，同時玩家 10 退出，那擊中玩家 10 的那名玩家算不算擊殺？」驗過，得到「擊殺在 tick 內就寫下了，和刪除排第幾無關；刪除排在生成前面是為了同一個同步點裡同 id 的重新加入」後說「原來如此，更底層的機制。那麼這個採規格就可以。」

| 當時的理由／比較 | 現在還成立嗎 | 和選項的關係 |
|---|---|---|
| 照記錄先後，「兩個 System 之間看誰先執行，沒寫先後時換登記順序會靜默改結果（例：A 刪 E、B 對 E 加上有 OnAdd 副作用的元件）」 | 例子是 **despawn 對 insert**。C 不碰 despawn，這個例子在 C 下結果不變（insert 照樣被丟、計入 `DroppedMissingEntity`）。至於「換登記順序會改結果」本身：11-16 的 DI-KS 5 之後，Kernel 對 insert 對 insert 已經接受這件事 | C 保留；B 會改 |
| 分階段＝「兩個 System 之間結果固定」 | 對 Remove 對 Insert 仍成立（Insert 永遠贏）。但「固定」的內容是「後面的 System 拿不掉前面的 System 剛加的格」，不是作者寫得出來的意圖；insert 對 insert 已經是照 Plan 先後 | C 改成照 Plan 先後；D1 保留 |
| 兩種反直覺結果（先生成再刪除→活下來；先加上再移除→元件還在）寫進說明頁、接受 | 前者 C 不動（Q-C2）。後者 I4 實際踩到，遊戲層要寫疊加帳（`step.taken`、`step.removed`、`step.made`）才避得開 | C 修後者 |
| 刪除排在生成前面，讓同一個同步點裡同 id 能重新加入 | 成立，C 不動 | — |
| 「今天沒有新的事實推翻它」 | 有了：DI-KS 5（11-16）、I4 的缺陷（12-11 合併的 #475） | — |
| 第三種（同一個 System 裡照程式先後、System 之間分階段）沒分析過 | 本研究補上：第 4 節 D1 | D1 |

判斷：11-11 與 11-14 決定的核心是 **despawn 的位置**，那部分的理由全部仍成立，C 不碰。Remove／Insert 那一半當時只被當成「接受的反直覺結果」帶過，沒有單獨權衡過，而它的前提（System 之間不依登記順序）兩天後被 DI-KS 5 拿掉了。照「以現在正確的做法判斷」，這一半值得重新問一次；推翻與否由使用者決定（AGENTS §2.6）。

## 3. 別家怎麼做

### 3.1 Bevy（主參考，`~/Code/GitHome/bevy`，`6a911653f`）

- **順序**：每個 System 一份 `CommandQueue`；同步點（`ApplyDeferred`）照 System 在 schedule 裡的 index 升冪套用各自的佇列（`crates/bevy_ecs/src/schedule/executor/single_threaded.rs:199`、`multi_threaded.rs:773` 的 `unapplied_systems.ones()`），佇列內照記錄先後執行（`world/command_queue.rs:181` `CommandQueue::apply` → `CommandQueueRunner`）。index 是拓撲排序的結果（`schedule/schedule.rs:1586`）。
- **決定性**：不靠執行緒完成的先後——平行跑完之後才照 index 套用。沒有先後的 System 的相對位置來自拓撲排序的平手，也就是加入的順序；歧義偵測預設關（`schedule.rs:1954` `ambiguity_detection: LogLevel::Ignore`）。這和 GYO 現在的 DI-KS 5 相同。
- **同一格**：每個指令當場套用（`system/commands/entity_command.rs:146` `insert`、`:224` `remove`），所以「Insert → Remove」最後沒有、「Remove → Insert」最後有；hook 照實際發生的觸發（insert 時 on_add／on_insert，remove 時 on_remove）。對已不存在的實體下指令是錯誤，交給錯誤處理器（`entity_command.rs:103`）。

### 3.2 flecs（`~/Code/GitHome/flecs`，`09790b5f7`）

- **順序**：每個 stage 一條佇列，照記錄先後附加（`src/commands.c:25`～`:36`）；flush 照索引從頭走（`:1335`～`:1340`、`:1394`～`:1529`），**不照種類分組**。例外是逐實體的批次：Add、Remove、Set、Clear、Delete 等把同一實體的指令串成一條鏈（`:38`～`:111`），走到鏈頭時 `flecs_cmd_batch_for_entity` 照記錄先後走完整條鏈、算出最後的 table、一次 commit（`:968`～`:1157`、`:1352`～`:1364`）。所以同一實體的變更被提前到它第一筆指令的位置，跨實體的交錯不保留，但**同一實體、同一元件的淨效果照記錄先後**。
- **決定性**：多執行緒時每個 stage 一條佇列，照 stage 編號依序合併（`src/stage.c:42`～`:47`、`:314`～`:327`）；一個 stage 內 System 照 pipeline 順序跑（`src/addons/pipeline/pipeline.c:596`～`:607`）；行切給哪個 stage 是固定算術（`src/iter.c:1049`～`:1072`）。沒有排序鍵，靠固定分割＋固定合併順序。
- **同一格**：Add → Remove ＝**不在**（批次裡先走到有 C 的 table、再走到沒有的，只 commit 最後的，`commands.c:1075`～`:1081`、`:1096`～`:1100`、`:1157`；Set 後 Remove 的值被丟掉，`:1194`～`:1197`）。Remove → Add ＝**在**，而且刻意保留順序：diff 裡已有移除、又要加回 start_table 有的 id 時切開批次（`:1058`～`:1063`、`:1295`～`:1297`），先 commit 移除（OnRemove）、再加（OnAdd）。測試：`test/core/src/Commands.c:5785`～`:5818`、`SingleThreadStaging.c:811`～`:850`。加上又拿掉的那一格會不會觸發 OnAdd observer：未確認。

### 3.3 Unity Entities（`~/Code/GitHome/com.unity.entities`）

- **順序**：一個 `EntityCommandBuffer` 有主執行緒一條鏈＋每個 worker 一條（`Unity.Entities/EntityCommandBuffer.cs:525`～`:555`）；每筆帶 sortKey（主執行緒固定 `Int32.MaxValue`，`:2032`）。同一條鏈裡 sortKey 變小就切新鏈，所以每條鏈內 sortKey 不遞減（`:1583`～`:1592`）。playback 用最小堆把各鏈照 sortKey 做 k 路合併，一筆一筆當場套用（`:3872`～`:4006`、`ECBChainPriorityQueue` `:332`～`:423`），**不照種類分組**（`:4243`～`:4363`）。一個 `EntityCommandBufferSystem` 裡的多個 ECB 照建立順序整個依序 playback（`EntityCommandBufferSystem.cs:195`～`:237`）。
- **決定性**：靠作者給的 sortKey（文件要求每組指令一個跨 job 唯一的索引，例如 chunk index，`EntityCommandBuffer.cs:5414`～`:5417`）。不同執行緒的同 sortKey 平手由堆的位置決定、堆不穩定（`:398`～`:422`），所以不決定（從程式推的，沒有測試）。同執行緒同 key 照記錄先後。
- **同一格**：逐筆套用，沒有合併。Add → Remove ＝**不在**；Remove → Add ＝**在**（`:4256`～`:4265`、`:4324`～`:4338`）。

### 3.4 Unreal Mass（`~/Code/GitHome/MassSample`）

- **MassEntity 外掛的原始碼不在本機**（資料夾裡沒有 `MassCommandBuffer.*`、`FMassCommandBuffer`、`EMassCommandOperationType` 的定義；只有用法，例如 `MSSubsystem.cpp:89`～`:96`）。下面只來自樣本的 README，**原始碼未確認**。
- README（`README.md:718`～`:730`）：延後指令照 `EMassCommandOperationType` 分組，flush 時依序 Create → Add → Remove → ChangeComposition → Set → None；理由是「先生成實體，才改它的 fragment」（`:720`）。
- 如果 README 屬實，Mass 是四家裡唯一照種類分組的，而且**Add 在 Remove 之前**（和 GYO 相反）：同一格不論「Add → Remove」或「Remove → Add」最後都**不在**。同組內是否 FIFO、平行 processor 之間的先後、決定性：未確認。

### 3.5 對照表

| | 套用的順序 | 決定性怎麼守 | 同一格 Insert → Remove | 同一格 Remove → Insert |
|---|---|---|---|---|
| **GYO（現況）** | 分階段：despawn → remove → spawn → insert，每階段依 id | (planPos, recSeq) 唯一＋Serial | **在**（Remove 被忽略） | 在 |
| **Bevy** | System 的拓撲序串接各佇列，佇列內 FIFO，逐筆套用 | 照 System index 套用、不看完成先後；沒寫先後時照加入順序平手 | 不在 | 在 |
| **flecs** | 每 stage FIFO；同實體的結構變更批次合成、提前到第一筆的位置 | stage 編號順序合併、固定分割 | 不在 | 在（刻意切批次保留順序） |
| **Unity Entities** | 照 sortKey k 路合併，逐筆套用 | 作者給唯一的 sortKey；同 key 跨執行緒不決定 | 不在 | 在 |
| **Unreal Mass** | 照種類分組：Create → Add → Remove → …（README，原始碼未確認） | 未確認 | 不在（推論） | **不在**（推論） |

結論：有原始碼可讀的三家（Bevy、flecs、Unity）都讓同一格的淨效果照記錄先後；flecs 和 GYO 一樣會為了效率重排，但它特地保住了同一 (實體, 元件) 的先後。只有 Mass（據 README）照種類分組，而它的組序和 GYO 相反，同一格的結果也和 GYO 不同。

## 4. 選項

共同的前提：Serial（LIM-2），(planPos, recSeq) 在一窗內唯一。

### A. 維持現狀，作者自己避開

- **決定性**：不變。
- **權威／回滾**：不變。
- **要改的**：只改文件——DI-KS 9 與 spec F.2 寫明「Remove 與 Insert 分階段、不照記錄先後，**同一 System 內也一樣**；同一步要『加上又拿掉』同一格，作者自己記帳」。spec F.2 開頭「同一 System 內的多筆同鍵紀錄依記錄序」要改成只對 Insert 對 Insert 成立。
- **測試與突變**：不動。
- **工時**：文件約 1 h。
- **代價**：每個會在同一步加上又拿掉同一格的作者，都要寫 I4 那種疊加帳（`step.taken` 等）；漏寫就是靜默的雙重狀態，沒有錯誤、沒有診斷。和 Bevy 的直覺相反，從 Bevy 系的程式移過來的人會踩到。

### B. 照記錄順序套用（像 Bevy）

每個 System 的紀錄照 (planPos, recSeq) 串接、一筆一筆套用。

- **決定性**：照 (planPos, recSeq) 一樣是全序，三平台相同；不依執行緒（只有 Serial）。登記順序會影響結果的範圍擴大到 despawn、spawn、remove（今天它們依 id），這和 DI-KS 5 一致，但每個 System 的 despawn 先後、hook 的觸發先後都會變。
- **權威／回滾**：Restore 的紀錄是依「despawn → spawn → 每欄的差異」排好的（`include/engine/kernel/Params.hpp:1266` 起），最後狀態不變；但「OnAdd 等全部格子放回後才跑」（同處註解）要另外保留成批次，否則 hook 會看到放回一半的實體。摘要（`World::Summary`）的格式不變，結果只在現在會出雙重狀態的情況不同。
- **要改的**：`ApplySync` 整個重寫。現在靠階段的機制都要重新定義：despawn 先 OnRemove 全部格再銷毀（W-7）、Z5 複核、生成的拒絕規則（同一 id 兩個記錄者全部丟掉，F-13）、刪掉 X 又以同 id 生成、5b 關係（Q1～Q4 的決定）、5a 初始值的輪、OnAdd 的批次與先後、observer 與 hook 的先後（DI-KS 9 後半）。hook 每筆就跑，還是保留批次，是新的設計題。
- **測試與突變**：J-32 的 hook 記錄順序（`WorldTests.cpp:499` 起，例如「despawn 依 EntityId 升冪：3、4、9，雖然記錄是 4、9、3」）、J-34、J-54、關係的 `kr-`／`krg-` 各案、初始值各案多半要改判定；落在 `ApplySync` 的突變至少 24 個（`docs/architecture/plans/kernel/scripts/mutations.json` 的 `we-j32-*`、`td-adv-*`、`hf-*`、`sr-*`、`ks-s8-*`、`kr-*`、`krg-*`，`orchestration_mutations.json` 的 `re-insert-before-spawn`）要重新對照，其中 `we-j32-despawn-record-order` 這類突變的「錯」會變成新的「對」。
- **工時**：宣告＋敵對式檢查＋實作＋改判定的檢證，粗估 4～6 個工作天；屬上段、改 Design Invariants（DI-KS 9、entity-store DI 4），要動工前核准。
- **代價**：拿掉的是 GYO 已經建立在階段上的幾個使用者決定（關係的 Q1～Q4、despawn 先通知全部再銷毀、生成的拒絕規則），要逐一重問。

### C. 保留分階段，同一格的 Remove／Insert 照記錄先後合成最後狀態（建議）

規則：同一 (實體, 元件) 在一次套用（第 0 步或第 1～7 步）裡的 Remove 與 Insert，照 (planPos, recSeq) 取最後一筆決定這格的結果。

- 最後一筆是 Remove：比它早的 Insert 不寫入（不算 `DroppedMissingEntity`，是被蓋掉）。這格在窗開始時存在，照今天的第 3 步 OnRemove 後拿掉；不存在，就什麼都不發生（不跑 OnAdd 也不跑 OnRemove）。
- 最後一筆是 Insert：和今天相同（Remove 照第 3 步先拿掉，Insert 在第 5 步寫回並 OnAdd；只有 Insert 就是覆寫或新增）。
- spawn 的 bundle 也算這格的一筆 Insert（鍵＝那筆 spawn 的 (planPos, recSeq)）：同一窗生成後又 Remove 其中一個元件，那格不寫。
- despawn、spawn 與 despawn 的關係不動（今天的「生成勝出」等規則照舊；要不要一起改是 Q-C2）。**修訂 1**：使用者在 Q-C2 選一起改，實體層也照淨結果規則（同一窗先生成再刪除→不存在），工時跟著變大，以決策頁與 HANDOFF `v8-arch-gyo2-1211-kernel-sync-net-result` 為準；下面「要改的」「工時」只算元件格那一部分。

- **決定性**：只多用一個本來就唯一的鍵；排序與去重的方式不變。
- **權威／回滾**：Restore 對一格只記一筆 Insert 或 Remove（`Params.hpp` 的 `RestoreSet::Column`，每個實體一格），不受影響；當場改（`ApplyImmediate`）一次一筆，不受影響。最後狀態只在「Insert 之後有 Remove」時和今天不同——也就是今天會出雙重狀態的情況。兩端跑不同版本的 Kernel 會分歧，所以照 F-12 的前例升一致性指紋的版本號（`ServerAuthorityStrategy.cpp:255` `kConsistencyVersion`），讓新舊版本連不上、錯得早。
- **要改的**：`World.cpp` 第 3、4、5 步（收 Remove 時帶鍵；第 5 步與 spawn 的 bundle 跳過比同格最後一筆 Remove 早的寫入）；DI-KS 9 補一句、spec F.2 第 3、5 步與 F-2、entity-store DI 4 的字面（相容的字面更新）；遊戲層的 `step.taken` 擋法可以拿掉（另開遊戲的小事，是否保留「這一步才撿起的不能丟」當遊戲規則由遊戲決定）。
- **測試與突變**：先寫會失敗的測試——同一 System「Insert → Remove」（格子原本不在、原本在）、兩個 System（前插後拿）、spawn 後 Remove、Remove → Insert 照舊、hook 的觸發次數。**現有測試有一個要改判定**：`tests/common/kernel/SkeletonTests.cpp:318` `RecordsBothOrders`／`:330` 的案例「one sync point applies despawn and remove before spawn and insert, whatever the recorded order」（`ce156f23d`，2026-11-14，就是 11-14 決定的「驗證」那一案）斷言「Inserted, then removed in the same call: … the insert stays」（`:345`～`:346`）；C 之下 Shield 不在。同一案的「生成後刪除→活下來」那半不變。這是改判定，要寫「改判定的檢證」五點。其他案例沒有「Insert 之後 Remove 同一格」的組合（掃過 `tests/` 的 System 函式體；`WorldTests.cpp:559` `OverwriteAndRemove` 是兩個不同實體；`compile_fail/RelationshipSample.cpp` 只編譯不執行）。新增突變 2～3 個（忽略 Remove 的鍵、比較用 ≤ 對 <、spawn 的 bundle 不看）；既有 24 個突變的 find 字串可能因改行而要更新，照 D184 只跑相關的。
- **工時**：事前宣告約 1 h，Kernel 實作與測試 3～4 h，文件 1 h，審查、突變與改判定的檢證 2 h；合計約 1 個工作天。

### D. 其他找到的

- **D1. 只修同一 System 內**（跨 System 照舊分階段；11-14 紀錄裡「沒分析過」的第三種）：同一個 planPos 的 Remove／Insert 照 recSeq 合成，不同 planPos 之間照舊 Insert 贏。好處：守住 spec F.2 對同一 System 的承諾，也保留 11-14 的「兩個 System 之間結果固定」。代價：把撿起和丟下拆成兩個 System 的作者（例如撿取 System 在前、丟棄 System 在後），照樣出雙重狀態；規則變成「同一個 System 照程式順序、不同 System 不照」，作者要知道自己的程式是不是在同一個 System 裡。改的地方和工時同 C（多一個 planPos 是否相同的分岔），`SkeletonTests.cpp` 那一案同樣要改判定。和 Bevy 比，同 System 相同、跨 System 不同。
- **D2. 偵測、不改結果**：同一窗同一格同時有 Insert 與 Remove（Insert 在後的除外）時，記一筆 Kernel 診斷（像 `RejectedSpawn`）。等於 A＋告訴作者。比 C 便宜一點，但作者仍要自己記帳；只在決定不改語意時才有意義。

## 5. 選項表

| | 決定性 | 權威／回滾 | 改哪裡 | 測試／突變 | 工時 | 和 Bevy／flecs／Unity 的最後狀態 |
|---|---|---|---|---|---|---|
| A 維持 | 不變 | 不變 | 文件 | 不動 | ~1 h | 「Insert → Remove」不同 |
| B 記錄順序 | 全序（鍵不變），登記順序影響的範圍變大 | Restore 要保留 OnAdd 批次；指紋版本升 | `ApplySync` 重寫＋多條 DI | 大量改判定、≥24 突變重對 | 4～6 天 | 相同（hook 先後也接近） |
| C 同格合成 | 不變 | 不受影響；指紋版本升 | 第 3～5 步＋文件 | 新增測試；骨架測試一案改判定（`SkeletonTests.cpp:345`） | ~1 天 | 相同（hook 的中間過程不同，見 Q-C1） |
| D1 只同 System | 不變 | 同 C | 同 C 再加分岔 | 同 C | ~1 天 | 跨 System 仍不同 |
| D2 偵測 | 不變 | 不變 | 診斷一種 | 新增 | ~0.5 天 | 不同（但看得到） |

## 6. 建議：C

C 推翻 2026-11-14 決定的 Remove／Insert 那一半（第 2.3 節）；那次決定的核心（despawn 的位置、刪除排在生成前面）不動。理由：

1. **修的是 GYO 自己的承諾**。spec F.2 承諾同一 System 內依程式順序，I4 的情況是同一個 System；C 讓 Remove 也照這個承諾，跨 System 也照 Plan 先後（和 insert 對 insert 已有的規則一致）。
2. **別家多數這樣做，就不頭鐵**。有原始碼可讀的三家（Bevy、flecs、Unity）同一格都照記錄先後（第 3.5 節）。最接近 C 的是 flecs：它也為效率重排、合併，但特地保住同一 (實體, 元件) 的先後（`commands.c:1058`～`:1063`）——這正是 C 的形狀。GYO 的「階段＋id」原本有自己的理由（第 2 節），但那個理由在 DI-KS 5 之後只剩 Remove 這一處還在擋，擋的結果是作者要寫疊加帳。
3. **引擎不把規則釘死**。A 等於把「同一步不能加上又拿掉同一格」釘成作者必須知道的規則，違反時沒有錯誤；C 讓作者照直覺寫，要不要「這一步才撿起的不能丟」由遊戲自己決定（I4 的 `OutOfReach` 可以留成遊戲規則，但不再是唯一的避法）。
4. **不選 B**：B 和 Bevy 最像，但 GYO 有幾個使用者決定建立在階段上（despawn 先通知全部再銷毀、生成的拒絕規則、關係的 Q1～Q4、Restore 的 OnAdd 批次），B 要全部重問、重寫，成本是 C 的 5 倍，多換到的只有 hook 的中間過程和 Bevy 一樣。這一層的差異作者幾乎看不到，等真的有需要時再談。
5. **決定性與回滾不受影響**：C 只多用 (planPos, recSeq)，它本來就唯一；Restore 不會對同一格同時記 Insert 與 Remove。

## 7. 要使用者決定的問題

**修訂 1：四題都已決定**（2026-12-11，HANDOFF `v8-arch-gyo2-1211-kernel-sync-net-result`；決策頁的題號 Q1～Q4 依序對應本節的 Q1、Q-C1、Q-C2、Q-C3）：

| 本頁 | 決策頁 | 決定 | 和本頁建議 |
|---|---|---|---|
| Q1 | Q1 | C | 相同 |
| Q-C1 | Q2 | A：淨變化為零不跑 hook／observer、不補初始值 | 相同 |
| Q-C2 | Q3 | B：「先生成再刪除」也照淨結果規則一起改 | **不同**（本頁建議這次不改） |
| Q-C3 | Q4 | A：`step.taken`→`OutOfReach` 留成遊戲規則 | 本頁建議交 I4 的卡判，結果由使用者直接定 |

以下是當時的原文。

- **Q1（主問題）**：選 **A**（維持，作者避開）、**B**（照記錄順序重寫）、**C**（保留階段、同格照記錄先後合成；建議）、或 D1／D2？注意：A 以外的選項都推翻 2026-11-14 的 `v8-arch-gyo2-sync-order-keep`（C、D1 只推翻 Remove／Insert 那一半，despawn 的位置與「刪除排在生成前面」不動；B 全部推翻）。第 2.3 節列了當時的理由現在還成不成立。
- **Q-C1（選 C 時）**：同一窗裡「這格原本不在，Insert 後又 Remove」——C 的做法是什麼 hook 都不跑（淨變化為零，和關係第 5b 步「這一階段加上又被取代的格不通知」同一個原則）；Bevy、Unity 是逐筆套用，會先 OnAdd 再 OnRemove；flecs 是批次合成，會不會觸發未確認。這是 C 和別家在 hook 上唯一不同的地方。建議照 GYO 的淨變化原則，不跑：hook 在 GYO 是同步點的通知（看得到的是淨結果），沒有一個時刻這格真的存在過。
- **Q-C2（選 C 時）**：spawn 與 despawn 同一窗的「生成勝出」（spec F.2 結果段：生成 Y 又 despawn Y，Y 存活）要不要一起改成照記錄先後？Bevy 是 Y 不在。建議**這次不改**：它是 spec 明寫的定義、11-11 與 11-14 使用者都看過，而且要和 despawn 依 id 的整套（Z5、W-7、關係的連帶刪除）一起看；C 的範圍只到元件格。有實際需要時另開研究。
- **Q-C3（選 C 時）**：I4 漏斗的 `step.taken`／`OutOfReach`——Kernel 改好後拿掉（同一步撿起又丟下就照順序成立），還是留成遊戲規則？這是遊戲的決定，建議交 I4 的卡判。
