# 事前宣告：Kernel 的通用 Relationship（`v8-arch-gyo2-kernel-relationship-general`）

更新：2026-11-29（修訂 0）。Owner：Kernel（GYO2 主會話開出的任務卡）。**狀態：修訂 0，等敵對式檢查與使用者的動工前核准。核准前不動 `engine/`、`tests/`。**

**代號**：批次表把這一批寫成 `v8-arch-gyo2-kernel-relationship`，但這個代號已經是 11-23 那一批（子批 KR，`ChildOf`／`Children`，DI-KS 29～33 的出處）的代號，條文、突變、dev_log 都用它。為了不讓兩批混在一起，本批用 `v8-arch-gyo2-kernel-relationship-general`（#382 研究第 7 節把 I3 寫成 `v8-arch-gyo2-relationship-general`，加上 `kernel` 和批次表對齊）。批次表與 HANDOFF 的代號由主會話改。

根據：
- HANDOFF `v8-arch-gyo2-inventory-u2-kernel-relationship`（使用者 2026-11-29，side chat 轉交）。原話：「我偏向（a）…理由如下：1）遊戲就是用來讓Engine承壓的，看看遊戲缺什麼，缺了就補充。2）背包屬於遊戲邏輯，Engine提供的機制，但這個機制不應該只為單一遊戲服務，這個機制應該是通用設計。3）可以等Kernel做完。」追問身上的空間後：「可以，先把 kernel Relationship 弄好」。
- 同一條的「Kernel 宣告要求」：機制通用；用六個場景驗證選項；Bevy 與 flecs 兩家都有的選項進 Kernel，只有一家有的寫理由；權威 A/B。
- 子批 KR 的宣告（[kernel-relationship-declaration.zh-Hant.md](kernel-relationship-declaration.zh-Hant.md)，使用者 2026-11-23 核准 Q1～Q4）與它的 RC 27 (b)：「通用的關係入口開放時，關係的種類需要 Kernel 認得它的意思（一張表描述不了）——停下來交使用者」。本批就是開放通用入口的那一批。
- #382 背包研究（分支 `claude/gyo2-inventory-research-d29919`，`inventory-equipment-research.zh-Hant.md` 第 3.3 節、第 12 節）：`ItemIn{holder, slot}`，每個物品一個實體，角色就是 holder。

讀的版本：`origin/gyo2` 365fcae2；Bevy 本機 `6a911653f`（`bevy_ecs` 0.20.0-dev）；flecs `09790b5f7`；Unity Entities 本機鏡像 1.5.0（`4630ff5`）；lightyear 本機。行號都是這些版本的。

---

## 1. 這一批做什麼（先用遊戲講）

| 場景 | 寫法（本宣告的形） | 目標被刪時 | 每個目標幾個來源 |
|---|---|---|---|
| **物品→容器**（背包裡的子彈、玩家身上的步槍） | 物品上 `ItemIn{holder, slot}`；holder 上 Kernel 維護的 `HeldItems` 列出它裝的物品 | 物品**不跟著刪**，物品的 `ItemIn` 拿掉（OnRemove 照跑，遊戲決定掉到地上或刪掉） | 多個 |
| **武器→持有者**（I1：武器實體掛在玩家的裝備欄） | 同上：`ItemIn{玩家, 主武器欄}`。不另做一種關係 | 同上 | 多個（欄位唯一是遊戲規則，第 6.10 節） |
| **玩家→隊伍**（要反查「隊伍裡有誰」） | 玩家上 `MemberOf{team}`；隊伍上 `Members` | 玩家留下、`MemberOf` 拿掉 | 多個 |
| **鎖定目標**（目標死了，鎖定自動解除；被鎖的一方要知道「誰在鎖我」） | 鎖定的一方 `Targeting{target}`；目標上 `TargetedBy` | `Targeting` 拿掉＝自動解除 | 多個 |
| **載具座位**（一個座位只坐一個人） | 乘客上 `SeatedIn{seat}`（座位是實體）；座位上 `Occupant` | 乘客留下、`SeatedIn` 拿掉 | **一個**（Q1） |
| **既有的父子**（`ChildOf`） | 不變：`ChildOf{parent}`／`Children` | **子跟著刪**（連帶刪除） | 多個 |

一句話：Kernel 現在只認得 `ChildOf`／`Children` 一對；本批讓作者用同一套機制宣告自己的關係，每種關係選「目標被刪時拿掉還是一起刪」與「一個目標一個來源還是多個」，`ChildOf` 變成這套機制裡 Kernel 自己登記的那一種。

---

## 2. 前提表

| # | 前提 | 誰定的／出處 | 掛在上面的決定 |
|---|---|---|---|
| P1 | 背包等遊戲邏輯要的「實體之間的關係」由 Kernel 提供，而且是通用機制、不只為背包 | 使用者 2026-11-29（U2 (a)，原話第 2 點） | 全部 |
| P2 | `ItemIn{holder, slot}`；每個物品一個實體；角色是 holder，裝備欄也用 `ItemIn`，不另做 `Loadout` | 使用者 2026-11-29（U1 (a)、U2 決定 (2)） | 第 5 節的場景；第 6.10 節 |
| P3 | 兩家（Bevy、flecs）都有的選項進 Kernel；只有一家有的寫理由再定；ECS 以 Bevy 為主參考，偏離寫衝突點與膠水量 | 使用者 2026-11-29（同上）；`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`（11-23） | 第 4 節、Q1～Q3 |
| P4 | KR 已核准的機制不重議：維護在套用步驟（第 5b 步，insert 之後、初始值之前）；目標側順序＝附掛先後 (A′)；本階段明寫的關係紀錄優先於連帶；連帶刪除深度優先前序；同值再插入不算拆開（R-1） | 使用者 2026-11-23（KR Q1～Q4、R-1） | 第 6.3 節：一般化，不改語意 |
| P5 | 來源側只能插入或拿掉、不可就地改；目標側只有 Kernel 寫（`RestoreSet` 放回除外）；編譯期擋 | DI-KS 29（KR，使用者核准） | 第 6.2 節 |
| P6 | 錯誤只告訴外面發生了什麼，不替外面決定處理；不合法的關係＝不成立＋診斷紀錄，不是錯誤 | `v8-arch-gyo2-errors-inform-not-prescribe`（11-20）；DI-KS 31 | 第 6.6 節；不收 flecs 的 `Panic` |
| P7 | 底層不替誤用加守衛；守衛只守寫明的契約 | 使用者 2026-11-21／22 | 不擋「把 `ItemIn` 指到奇怪的實體」 |
| P8 | 建機制這一輪，保守的選項會被上層蓋住；不用「之後可以放寬」當理由 | `v8-arch-gyo2-mechanism-not-conservative`（11-15）；使用者 11-29 也引用 | Q1、第 6.10 節的取捨 |
| P9 | 核心 PvP 是回歸基準：結果逐位元一致，用權威 digest 的 A/B 證明 | `v8-arch-gyo2-object-pvp-route-a` | 第 10 節 |
| P10 | 順序只取決於 id、Plan、登記序與宣告 | DI-KS 3 | 一對一的取代先後、多種關係的連帶先後 |

---

## 3. 現況（讀程式與 git）

由來：`934f34d8`（KR 第 1、2 步，ChildOf／Children 與維護）→ `1892b8c0`（設計審查與 code review）→ `694ecc7c`（R-1）→ 合併進 gyo2（#295）。之後 Kernel 的關係程式沒有再改。

| 項目 | 現況 | 位置 |
|---|---|---|
| 型別 | `ChildOf{parent}`、`Children`（固定寬度：指標＋兩個 32 位元計數，因為大小進 Registry 指紋） | `engine/ecs/kernel/include/engine/kernel/Relationship.hpp:38-43`、`:58-139` |
| 編譯期的擋 | `RelationshipTraits<T>` 只對 `ChildOf`、`Children` 特化（`noInPlaceWrite`、`keptByKernel`），各入口 `static_assert` | `Relationship.hpp:142-162`；`Params.hpp:69`、`:546`、`:557`、`:606-608`、`:643`、`:677`、`:1020`、`:1084`、`:1108`、`:1125`、`:1138`；`World.hpp:208`、`:222`、`:237`；`Registry.hpp:362` |
| 登記 | Kernel 在 `Registry` 建立時登記，ComponentId 0、1 | `Registry.cpp:675-690`；`RegistryData.hpp:179-180` |
| 套用步驟的維護 | 寫死 `data_->childOf`／`children`：despawn 展開與 Q3 的 `rewired`、remove 的拆開、spawn 的 `attaches`、insert 前的檢查、5b 的附掛與淨差 | `World.cpp:812-1160`（第 2 步 `:855`、第 3 步 `:920`、第 5 步 `:1039`、第 5b 步 `:1108`） |
| Host 路 | `HostInsertChildOf`、`HostRemoveChildOf`、`World::Despawn` 的展開 | `World.cpp:187-294` |
| 當場改 | `ExclusiveWorld` 插入 `ChildOf` 被拒回 false | `Executor.cpp:643-655` |
| `Restore` | `Relationships::RestoreGiven` 是**整個階段一個旗標**（`RestoreSet` 有沒有給 `Children`） | `detail/Context.hpp:75`、`:302`；`World.cpp:820` |
| 開發版檢查 | `RelationshipProblem` 只查 `ChildOf`／`Children` | `World.cpp:1271-1302` |
| 測試 | `RelationshipTests.cpp` 43 案（1060 行）、負向樣本 `compile_fail/RelationshipSample.cpp`；突變 `kr-` 34 個 | `tests/common/kernel/`；`docs/architecture/plans/kernel/scripts/mutations.json` |
| 使用者 | transform（讀 `Children`、`Without<ChildOf>`）、physics_3d 的 `SpatialQuery`（`Without<ChildOf>`）、PvP 的 `Walls`、回滾的整合案 | `engine/modules/transform/src/TransformModule.cpp:56-73`；`engine/modules/physics_3d/include/engine/physics_3d/SpatialQuery.hpp:58-64`；`games/object_fps_pvp/include/object_fps_pvp/world/Sight.hpp:21`；`tests/common/rollback/StrategyTests.cpp:221-232` |

DI-KS 29 寫明「Kernel 內部目前寫死 `ChildOf` …「一張關係表」延到開放通用入口的那一批（RC 27 (b)）」。本批就是把寫死的部分換成一張表。

---

## 4. 參考實作的對照

### 4.1 三家怎麼做

| 項目 | Bevy（主參考） | flecs | Unity Entities |
|---|---|---|---|
| 形 | 來源側元件存一個目標（`Relationship`）；目標側元件存來源的集合（`RelationshipTarget`），hook 維護（`relationship/mod.rs:28-34`、`:150-215`） | 關係是一個 pair `(R, target)` 加在來源上；**沒有存起來的反向集合**，反查用查詢（`docs/Relationships.md:657`「Find all entities with a pair」；背包例 `examples/cpp/game_mechanics/inventory_system/src/main.cpp:100-104` 的 `.with<ContainedBy>(container)`） | **沒有通用關係**。父子在 `Unity.Transforms`（`Parent`／`Child`，`Unity.Transforms/Parent.cs:19-27`、`:57-64`），由 `ParentSystem` 每次更新維護（`ParentSystem.cs:27`）；一起生成／刪除另用 `LinkedEntityGroup`（`Unity.Entities/IComponentData.cs:266-276`）。其他關係由遊戲自己存 `Entity` 欄位、自己維護 |
| 一個來源同一種關係只指一個目標（Exclusive） | 天生如此：一個實體同一型別只有一個元件 | 要加 `Exclusive` trait（pair 可以有很多個）：`inventory_system/src/main.cpp:279-281`；`docs/ComponentTraits.md:806-807`（「When a second instance is added, it replaces the first instance」）；`ChildOf` 也是 Exclusive（`src/bootstrap.c:919`） | — |
| 目標被刪時 | 目標側 `on_discard` 把每個來源的關係拿掉（`mod.rs:307-327`）；標 `linked_spawn` 時 `on_despawn` 把來源一起刪（`mod.rs:82-94`、`:278`、`:332-338`）。derive 的預設是不連帶（`mod.rs:275-276`「This defaults to false when derived」） | cleanup trait `(OnDeleteTarget, 動作)`：`Remove`（**預設**）、`Delete`、`Panic`（`docs/ComponentTraits.md:221`、`:323-331`）；`ChildOf` 是 `(OnDeleteTarget, Delete)`（`src/bootstrap.c:808`）；保證不留懸空的參照（`:156`） | `Child` 是 cleanup buffer：父被刪時 `ParentSystem` 拿掉子的 `Parent`（`Parent.cs:47-55`）；要一起刪靠 `LinkedEntityGroup` |
| 一個目標只能一個來源（一對一） | 目標側的集合用單一 `Entity`：新的來源加入時舊的來源的關係被拿掉（`mod.rs:66-79`、`:179-191`；`relationship_source_collection.rs:390-396`） | **沒有**對應的 trait（`Exclusive` 是來源側的「一個來源一個目標」） | — |
| 關係帶資料 | 來源元件可以多帶欄位（`#[relationship]` 標目標欄；`entity/clone_entities.rs:2401-2408`；生態：lightyear `ControlledBy{owner, lifetime}`，`crates/replication/replication/src/control.rs:50-60`） | 關係是元件時 pair 帶值（`docs/Relationships.md:877`「Relationship components」） | — |
| 多對多（一個來源指多個目標） | 沒有（一個元件一個目標） | 有（不加 `Exclusive` 時一個實體可以有多個 `(R, *)`） | — |
| 指向自己 | 預設拒、可用 `allow_self_referential` 開（`mod.rs:96-110`、`:127`、`:166-178`） | 未查到每種關係的開關（未確認） | — |
| 順序 | 目標側集合的順序＝插入先後，可插在指定位置、可排序（`relationship_source_collection.rs:137-200`） | 預設不保證；只有父加 `OrderedChildren` 才保證（`include/flecs.h:1853`、`:4421`） | — |
| 自訂集合 | 可（`Vec`、`SmallVec`、`EntityHashSet`、`BTreeSet`、`IndexSet`、`VecDeque`、`Entity`，`relationship_source_collection.rs:137`～`:603`） | — | — |
| 其他 trait | — | `Symmetric`（`ComponentTraits.md:2218`）、`Acyclic`（`:4`，「does not guarantee」）、`OneOf`（`:1065`）、`Traversable`、`Transitive` | — |
| 連帶複製 | `linked_cloning`（`mod.rs:372-385`） | —（prefab 的 `IsA` 是另一回事） | — |

### 4.2 哪些兩家都有（進 Kernel）、哪些只有一家（寫理由）

| 選項 | Bevy | flecs | 本宣告 | 理由 |
|---|---|---|---|---|
| 來源側存目標、一個來源一種關係只一個目標 | ✓（天生） | ✓（`Exclusive`） | **進**（GYO 的元件儲存天生如此，不需要 trait） | 兩家都有 |
| 反查（目標知道誰指著它） | ✓（存起來的目標側元件） | ✓（查詢） | **進**，用 Bevy 的形（存起來、Kernel 維護） | 兩家都有；用存的形是 KR 已核准（KR 第 5.3 節 (iv)：GYO 沒有 pair 索引，查詢只能掃全部來源；且順序要有地方放） |
| 目標被刪時：拿掉來源的關係 | ✓（非 linked 的預設） | ✓（`Remove`，預設） | **進，當預設** | 兩家都有、兩家的預設 |
| 目標被刪時：來源一起刪 | ✓（`linked_spawn`） | ✓（`Delete`） | **進** | 兩家都有；`ChildOf` 就是它 |
| 關係帶資料 | ✓ | ✓ | **進**（`ItemIn.slot`） | 兩家都有 |
| 目標被刪時 `Panic` | — | ✓ | **不進** | 只有 flecs；違反 P6（Engine 替外面決定「這是致命的」） |
| 一對一 | ✓ | — | **Q1 交使用者**（建議進） | 只有 Bevy；點名的場景有座位 |
| 多對多 | — | ✓ | **不進** | 只有 flecs；GYO 一個實體一型別一個元件，要做得改儲存（pair id）——推翻 Kernel 的儲存，代價和收益不成比例；六個場景都不需要；要時用中介實體或多種關係型別（第 6.10 節） |
| 指向自己的開關 | ✓ | 未確認 | **不在本批**（預設拒，和現在的 `ChildOf` 一樣） | 只有 Bevy 有開關；六個場景都不需要；第一個點名的使用者是物理的 `ColliderOf`（avian，KR 第 3 節）。之後加只是在檢查裡多一個條件、不改其他行為，不是會被上層蓋住的那種保守（P8） |
| 自訂集合 | ✓ | — | **不進** | 只有 Bevy；目標側的大小要各平台相同（進 Registry 指紋，KR 第 5.1 節），雜湊集合的走訪順序也不確定；附掛先後的清單夠六個場景用 |
| 重排 | ✓ | 只有 `OrderedChildren` | 不在本批（KR 的 RC 27 (a) 照舊） | 六個場景不需要；T／U 要時開 |
| `Symmetric`／`Acyclic`／`OneOf`／連帶複製 | — | ✓／✓／✓／— | **不進** | 只有一家；場景不需要；`Acyclic` 連 flecs 自己都不保證查得到 |

Unity：沒有通用關係，父子只保證「每次更新之後一致」，其他靠遊戲自己維護（每個遊戲各寫一份反向表、各自處理目標被刪）。這正是 P1 要避免的，所以只當對照。

---

## 5. 場景 × 選項的驗證

「✓」＝這個場景用得上而且行為對；「—」＝不需要；「✗」＝這樣做這個場景不對。

| 場景 | 拿掉（預設） | 一起刪 | 一對一 | 帶資料 | 反查 | 備註 |
|---|---|---|---|---|---|---|
| 物品→容器 | ✓（容器刪了、物品留下；遊戲看 `Remove<ItemIn>` 決定掉地上） | ✗（屍體掉落、搜屍做不到；#382 研究第 3.3 節第 1 點） | ✗（一個背包裝很多東西） | ✓（`slot`） | ✓（「背包裡有什麼」、可見性往上走時用 `ItemIn` 本身） | 欄位唯一是遊戲規則 |
| 武器→持有者 | ✓（玩家實體一般不刪；刪的話武器留在原地當地上物品由遊戲處理） | 可選（遊戲若要「玩家刪了武器也刪」可另一種關係，不建議用在 `ItemIn`） | — | ✓ | ✓（「玩家身上有哪些武器」） | 「目前拿哪把」是 `ActiveItem{slot, since}`，不是關係（#382 第 3.3 節） |
| 玩家→隊伍 | ✓（隊伍解散，玩家留下） | ✗ | ✗ | 可（例：加入的 tick） | ✓（`Members`） | |
| 鎖定目標 | ✓（＝自動解除） | ✗（目標死了不該刪掉鎖定的人） | — | 可（鎖定開始的 tick） | ✓（`TargetedBy`：飛彈警告） | 來源側自己被刪時，目標的 `TargetedBy` 少一個（兩邊一致，現有機制） |
| 載具座位 | ✓（座位或載具刪了，乘客留下） | 可選（「載具爆炸乘客一起刪」不是常見規則） | ✓（Q1） | — | ✓（`Occupant`） | 座位不做成實體時，可寫成 `SeatedIn{vehicle, seat}`，和 `ItemIn` 同形、座位唯一是遊戲規則 |
| `ChildOf` | ✗ | ✓ | ✗ | — | ✓（`Children`，順序進 transform、T、U） | 行為完全不變（第 6.7 節） |

結論：「拿掉」「一起刪」「帶資料」「反查」四項，六個場景各自用得到其中幾項，而且沒有一項在任何場景會出錯——是機制，不是背包專用。「一對一」只有座位用得上（Q1）。

---

## 6. 設計（Contract）

### 6.1 關係的宣告與登記

**前提**：Engine 的事（P1）。

- **在型別上宣告**（照 Bevy 的 derive：`linked_spawn`、`ALLOW_SELF_REFERENTIAL` 都是型別上的常數，`mod.rs:127`、`:278`）。來源型別宣告：目標欄（一個 `EntityId` 欄位）、目標側型別、目標被刪時的動作（`Remove`／`Despawn`）、每個目標的來源數（`Many`／`One`，Q1）。字面在實作第 1 步定（候選：`Kernel::RelationshipOf<R>` 特化，或 `R` 的 `static constexpr` 規格＋取目標欄的函式），條件是**編譯期可知**——第 6.2 節的擋要在型別層判斷。
- **目標側型別**：Kernel 提供一個樣板（暫名 `Kernel::RelationshipTarget<R>`，名字照 Bevy 的 trait 名），表示和現在的 `Children` 相同（固定寬度、只讀走訪：`begin`／`end`、`size`、`operator[]`、`Contains`）。作者用別名取自己的名字（`using HeldItems = Kernel::RelationshipTarget<ItemIn>;`）。`Children` 照舊是那個名字與那些成員。
- **登記**：`Registrar::Relationship<R>()` 一次登記來源與目標兩個元件，owner 是登記的人；之後的規則同一般元件（再登記是 R-E2）。只登記來源、沒登記關係，是編譯期拒（來源型別宣告了關係，`Component<R>()` 就拒，訊息指向 `Relationship<R>()`）。
- **Kernel 內部**：一張關係表（每列：來源 ComponentId、目標 ComponentId、名字、動作、來源數、型別抹除的「取目標」「建目標側」「附掛」「拿掉」）。`ChildOf` 是 Kernel 在 `Registry` 建立時登記的第 0 列（ComponentId 0、1 不變）。套用步驟裡所有 `data_->childOf` 的分支改成查表（ComponentId → 列，陣列索引）。

### 6.2 誰能寫（DI-KS 29 一般化）

KR 第 5.2 節的表一字不改，只把「`ChildOf`」換成「每種關係的來源側」、「`Children`」換成「每種關係的目標側」。`RelationshipTraits` 從特化兩個型別改成依第 6.1 節的宣告判斷（來源側：`noInPlaceWrite`；目標側：`keptByKernel`）。

- 換目標或改資料欄（例：同一個背包裡換格子）＝再插入一次。同一個目標再插入：只寫來源（`Changed<ItemIn>` 是 true），目標側不動、順序不動（KR C15、R-1 的一般化）。
- 和 Bevy 一樣，來源側整個元件不可就地改（Bevy 對有 `relationship` 的元件一律 `Immutable`，KR 引的 `macro_logic/src/component.rs:310-312`）。不另開「只改資料欄」的就地寫：那要 Kernel 認得哪個欄位是目標、哪些不是，而且兩家都沒有。

### 6.3 維護（DI-KS 30 一般化）

KR 的機制照舊，**每一種關係各自**套用：

| 時點 | 做什麼（每一列關係各自） |
|---|---|
| despawn、remove 階段：一格來源被銷毀之後 | 當場從目標的目標側拿掉；空了等 5b |
| spawn 階段 | 照常寫進格；目標還不檢查 |
| insert 階段 | 寫之前檢查目標；合法的覆寫當場從舊目標拿掉 |
| 第 5b 步 | 檢查 spawn 寫進的；依 (planPos, recSeq) 附掛；一對一的取代（第 6.5 節）；淨差 |
| despawn 階段：目標被刪 | 第 6.4 節 |

- **多種關係在同一階段**：5b 依關係的來源 ComponentId 升冪逐列處理；一列裡依 (planPos, recSeq)。不同關係互不影響（各自的目標側）。
- **`Restore`**：`Relationships::RestoreGiven` 從「整個階段一個旗標」改成**每一種關係一個**：`RestoreSet` 給了那種關係的目標側，就照給的放回、不維護；沒給就維護（DI-KS 12 補句的一般化）。
- **Host 路**：`HostInsertChildOf`／`HostRemoveChildOf` 改成對任何一種關係（`World::Insert`／`Remove` 依表分派），`World::Despawn` 的展開含第 6.4 節的兩種動作。
- **當場改**：`ExclusiveWorld` 插入任何一種關係被拒都回 false。
- **開發版檢查**：`RelationshipProblem` 對每一列查兩邊一致；一對一另查「目標側最多一個」。

### 6.4 目標被刪時（DI-KS 32 一般化；新的「拿掉」）

**前提**：Engine 的事——只有套用時知道目標什麼時候不在；作者在 Kernel 外做，要在每個刪除的地方自己掃全部來源（Unity 的做法）。

despawn 階段處理一個實體 E 時（E 的全部 OnRemove → 全部銷毀 → 移出存活集合，P8 不變），接著依關係的目標 ComponentId 升冪，對 E 身上每一種關係的目標側：

- **`Despawn`**（`ChildOf` 的動作）：來源照 KR 的規則接在後面一起刪（深度優先前序、不經 hook 輪、不受上限）。
- **`Remove`**（新，預設）：每個來源依目標側的順序：那一格來源的 OnRemove（它讀得到自己的值，目標已不在——和 KR「連帶刪除中的子」、Bevy 的時點相同），然後拿掉那一格。不經 hook 輪。
- 兩種都照 KR Q3：本階段有那一格來源的拿掉或覆寫紀錄的，不由動作處理，由那筆紀錄決定；同一個目標再插入不算（R-1）。
- E 身上有多種關係時：先處理全部 `Remove` 的列，再展開 `Despawn` 的列（展開下去的實體各自重複這一套）。理由：被刪的子跑 OnRemove 時，同一個 E 的其他關係已經處理完，看得到的狀態不依子的先後而變。**Bevy 的跨關係先後未逐行確認**；本卡照 P10 自己定，列在第 12.2 節。
- `Restore` 不展開 `Despawn`（KR 照舊）；`Restore` 刪掉的目標留下的來源，關係在同一步拿掉——不論動作（KR 對 `ChildOf` 已是如此，DI-KS 12 補句 (a) 一般化）。
- 不加 flecs 的 `Panic`（P6）。

### 6.5 一個目標一個來源（Q1）

**前提**：Engine 的事——「同一個同步點兩個人坐同一個座位」只有套用時才看得到；作者在 System 裡先查「座位空不空」只看得到上一個同步點的狀態。

建議 **(A) 照 Bevy：新的取代舊的**。5b 依 (planPos, recSeq) 附掛；附掛到已經有來源的目標時，原來的來源被取代：
- 原來的那一格是階段開始前就有的（被通知過）→ 那一格的 OnRemove 照跑、拿掉（遊戲看 `Remove<SeatedIn>` 知道被擠下來）。
- 原來的那一格是這個階段才附掛的（還沒被通知）→ 不跑 hook、拿掉，留一筆 `RejectedRelationship`（新原因 `Displaced`），讓外面知道這一筆沒成立。
- 和 GYO 既有的「同一格多筆 insert，(planPos, recSeq) 最大的勝」同一種先後（P10）。

### 6.6 不合法的目標（DI-KS 31 一般化）

不變，只是對每一種關係：目標不活著、指向自己 → 不成立、留 `RejectedRelationship`（`relationship` 欄是那種關係的來源元件名）。原因多 `Displaced`（Q1 選 (A) 時）或 `TargetTaken`（選 (B) 時）。

### 6.7 既有 `ChildOf` 的使用者

- 公開介面不變：`Kernel::ChildOf{parent}`、`Kernel::Children` 的名字與成員、ComponentId 0、1、`HashValue`、`RejectedRelationship` 的欄位與 `relationship == "ChildOf"`。transform、physics_3d、PvP、回滾的整合案**不改程式**。
- 行為不變：KR 的 43 案與 `kr-` 34 個突變照舊要過（突變的 find 會因程式從寫死改成查表而要改寫，`expect` 不放寬；第 9.3 節）。
- 改的只有：`RelationshipTraits` 的特化拿掉、改成依宣告判斷（`Relationship.hpp` 內部）；Registry 指紋多關係表（第 6.8 節）。

### 6.8 回滾、權威、決定性

| 項目 | 怎麼做 | 進不進 snapshot／digest |
|---|---|---|
| World 摘要（DI-KS 27） | 兩側都是一般的欄，照常進摘要；目標側的 `HashValue` 由 Kernel 提供（個數＋依序每個編號，和 `Children` 同一個函式）；來源側的 `HashValue` 是作者寫（含目標欄與資料欄） | **進**（關係的變更＝兩個欄的變更） |
| 回滾 | 作者要回滾一種關係時，來源與目標側都登記（R-2 前提 8 的一般化：「`ChildOf` 與 `Children`」改成「每種關係的兩側」）；`Restore` 照第 6.3 節 | 登記了就進 snapshot。#382 U4 (a) 的推薦是 `ItemIn` 不回滾（撿、丟 Client 不預測），那時就不登記——作者的選擇 |
| 權威 digest | 要當判定資料時 `authority.Mark<ItemIn>()`；值裡有目標的編號，兩端編號要相同（和 `ChildOf`、其他存編號的元件同一個限制） | 作者 Mark 了就進 |
| Registry 指紋 | **多一張關係表**（每列：來源與目標的 ComponentId、動作、來源數），格式 9 → 10 | 兩端的動作不同時指紋不同；理由：動作改變套用的結果（同一組紀錄，`Remove` 和 `Despawn` 留下不同的 World），指紋要涵蓋 |
| 決定性 | 先後只取決於 (planPos, recSeq)、EntityId、ComponentId（P10）；沒有新的平手 | — |
| 診斷紀錄 `RejectedRelationship` | 和現在一樣不進摘要（診斷不是 World 狀態） | 不進 |

### 6.9 網路複製（KR 的 K8）——Q3

Kernel 這一側：目標還沒到 → 那一筆不成立、留紀錄（第 6.6 節，現有行為）。父比子晚到時的等待（lightyear `PendingChildOf`，`crates/replication/replication/src/hierarchy.rs:44-56`、`:358-376`）是網路的事，KR 已排給網路複製那批。現在 `engine/modules/net` 不知道關係（`Replication.hpp` 只按元件複製）。

`ItemIn` 是第一個可能要複製的作者關係（I1：Client 要不要知道「哪一把武器在哪一欄」）。所以時機要定，見 Q3。

### 6.10 範圍的限界（本批不做）

- **欄位唯一**（一個背包的第 7 格只放一件、主武器欄只放一把）：兩家都沒有；是「holder＋slot」的組合唯一，Kernel 只認得目標。遊戲的放置 System 在 Match 上判（它是權威、同一個 System 依序放，決定性由它自己保證）。不是保守的選項：Kernel 加「依某個鍵唯一」要認得資料欄的意思，正是 RC 27 (b) 說的「Kernel 要認得關係的意思」，兩家都不這樣做。
- 多對多、自訂集合、指向自己的開關、重排、`Symmetric`／`Acyclic`、連帶複製：第 4.2 節。
- 走訪的輔助（祖先、最外層 holder）：可見性要「沿 `ItemIn` 走到最外層」（#382 第 4.1 節），寫在遊戲；有兩個以上的 Module 各寫一份時再看（KR 第 5.14 節照舊）。
- 換目標的通知（Bevy 的 `Insert`／`Discard`）：RC 26 照舊。
- 效能預算：本批沒有點名的預算；#382 U1 的附帶建議（一千個物品實體時每 tick 時間與頻寬）在 I1／I4 量。RC 27 (c) 照舊。

---

## 7. 每個選項的四件事

| 選項 | 和 Kernel 職責（ECS）的邊界 | 回滾、權威、決定性 | 對既有 `ChildOf` 的影響 | 測試與突變 |
|---|---|---|---|---|
| 關係表＋型別上宣告（6.1） | Kernel 的職責清單 (14)「關係」已有；從一種擴成作者可宣告的多種，不多新職責 | Registry 指紋格式 10；摘要格式不變 | 程式從寫死改查表；公開介面與行為不變 | `[krg-register]`、負向樣本每個入口對作者的關係各一；`krg-table-*` |
| 誰能寫（6.2） | 同 DI-KS 29 | — | 不變 | 負向樣本；`[krg-same-target-reinsert]` |
| 維護一般化（6.3） | 同 DI-KS 30 | 兩側照常進摘要 | 不變 | `[krg-two-kinds-one-phase]`、`[krg-restore-per-kind]`、`[krg-host]`；`krg-restore-flag-shared` 等 |
| 拿掉（6.4，新） | 「兩邊一致」的一部分（不留懸空的來源，flecs `ComponentTraits.md:156` 的保證） | 拿掉是一般的元件變更，進摘要；`Restore` 照 6.4 末 | `ChildOf` 是 `Despawn`，不受影響 | `[krg-remove-on-target-despawn]`、`[krg-remove-q3]`、`[krg-mixed-actions]`；`krg-remove-kept`、`krg-remove-no-onremove` 等 |
| 一對一（6.5，Q1） | 同「兩邊一致」；只有 Kernel 看得到同一個同步點的兩筆附掛 | 取代依 (planPos, recSeq)；`Restore` 依 EntityId | 不影響（`ChildOf` 是 `Many`） | `[krg-one-replace]`、`[krg-one-same-phase]`；`krg-one-keeps-both` 等 |
| 網路複製（6.9，Q3） | 不在 Kernel | 見 Q3 | — | 不在本批（選 (B) 時另列） |

---

## 8. Design Invariants 與相關文件的改動（草稿；最終文字在合併前核准時定）

條號：DI-KS 34（KR 保留給關係的那一號）；RC 30。合併時以當時的 gyo2 再確認沒被別批用掉。

### 8.1 改寫（交你同意，Architecture Delta）

- **DI-KS 29 關係的形**：「Kernel 自帶 `ChildOf`／`Children`」之外，作者用 `Registrar::Relationship<R>()` 登記自己的關係（型別上宣告目標欄、目標側型別、動作、來源數）；「Kernel 內部目前寫死 `ChildOf` …延到開放通用入口的那一批」一句拿掉，改成「Kernel 內部一張關係表，`ChildOf` 是 Kernel 登記的一列」。「通用的關係登記入口…只定形」改成只剩「指向自己、自訂集合、重排只定形」。
- **DI-KS 30、31、33**：「`ChildOf`」「`Children`」改成「來源側」「目標側」，`ChildOf`／`Children` 當例子；DI-KS 31 的原因加 `Displaced`（Q1 (A)）。
- **DI-KS 32 連帶刪除**：改名「目標被刪時」，加「拿掉」的那一段（第 6.4 節），連帶刪除成為「一起刪」那種動作的規則。
- **DI-KS 12**：補句的「`Children`」「`ChildOf`」改成每一種關係的兩側；「`RestoreSet` 沒給目標側」改成「沒給那一種關係的目標側」。
- **DI-KS 15**：職責清單 (14) 改成「關係——兩側的形、兩邊一致的維護、目標被刪時的兩種動作、一對一、`ChildOf`／`Children`、`RejectedRelationship`」。
- **RC 27**：(b) 的條件已觸發、由本批回答，改寫成「(b) 作者的關係需要 Kernel 認得資料欄的意思（依某個鍵唯一、依欄位排序），或要多對多——停下交使用者」。

### 8.2 新條文

- **DI-KS 34 關係的種類。** 每一種關係在型別上宣告目標被刪時的動作——`Remove`（預設：來源的關係在同一步拿掉，OnRemove 照跑）或 `Despawn`（來源一起刪，DI-KS 32）——與每個目標的來源數（`Many`；`One`：Q1）。同一個實體身上有多種關係時，先處理全部 `Remove`，再展開 `Despawn`，各依目標側 ComponentId 升冪。動作與來源數進 Registry 指紋。守衛：`krg-` 的案例與突變。
- **RC 30 關係的種類不夠**：兩個以上的產品或 Module 為了同一件事在 Kernel 外補關係的維護（例：自己掃來源做「目標被刪時改指別處」、自己做多對多的反向表），或點名的 Feature 需要 `Panic` 式的拒刪——停下交使用者「加一種動作／來源數」或「修還是重建」。

### 8.3 其他文件

| 文件 | 改什麼 |
|---|---|
| ★ `rollback.zh-Hant.md` R-2 前提 8 | 「`ChildOf` 與 `Children`」改成「每一種關係的來源與目標側」 |
| ★ `restore-entry-declaration.zh-Hant.md` C-10 | 直接放的「維護 `Children`、連帶刪除、拒絕不合法的 `ChildOf`」改成每一種關係（含「拿掉」） |
| `system-contract-page.zh-Hant.md` | 「父子與關係」一節加作者關係的寫法（`ItemIn` 的例子、兩種動作、一對一、同目標再插入改資料欄） |
| `kernel-app-boundary-declaration.zh-Hant.md` | Kernel 職責清單的「關係」照 DI-KS 15 |

---

## 9. 測試、突變、判定的變更

### 9.1 案例（`tests/common/kernel/RelationshipTests.cpp` 追加，標記 `[krg-…]`；KR 的 `[kr-…]` 43 案不改）

測試用的關係照第 1 節的場景取名（`ItemIn`／`HeldItems`、`MemberOf`／`Members`、`Targeting`／`TargetedBy`、`SeatedIn`／`Occupant`），只在測試裡、不進 Engine。

| 標記 | 案例 | 判定 |
|---|---|---|
| `[krg-register]` | 登記兩種作者的關係＋`ChildOf` | ComponentId 依登記順序；Registry 指紋含關係表；兩個動作不同的 Registry 指紋不同 |
| `[krg-item-in-container]` | 生成三件 `ItemIn{背包, slot}` | `HeldItems` 依附掛先後；換格子（同一個 holder 再插入）`Changed<ItemIn>` true、`HeldItems` 不動 |
| `[krg-move-container]` | 物品從背包 A 搬到背包 B | A 少、B 多（排最後）；A 空了沒有那一格 |
| `[krg-remove-on-target-despawn]` | 刪背包（`Remove`） | 物品活著、沒有 `ItemIn`；每件物品的 OnRemove 各一次、讀得到自己的值；`Remove<ItemIn>` observer 各一次 |
| `[krg-lock-released]` | `Targeting{T}` 後刪 T | 鎖定方活著、沒有 `Targeting` |
| `[krg-source-despawn]` | 刪鎖定的一方 | T 的 `TargetedBy` 少一個；空了拿掉 |
| `[krg-team-reverse]` | 三個玩家 `MemberOf{team}`、一個離隊、隊伍解散 | `Members` 依附掛先後；解散後三人都沒有 `MemberOf` |
| `[krg-remove-q3]` | 同一個 System：把物品搬到 B、刪 A | 物品在 B（本階段明寫的紀錄優先） |
| `[krg-remove-same-target]` | 同一個 System：對物品再插入 `ItemIn{A, 新 slot}`、刪 A | 物品沒有 `ItemIn`（同目標再插入不算拆開，R-1 的一般化） |
| `[krg-mixed-actions]` | E 同時是 `ChildOf` 的父與 `ItemIn` 的 holder；刪 E | 子被刪；物品留下、沒有 `ItemIn`；OnRemove 先後：E 的全部 → 物品的 `ItemIn` → 子（第 6.4 節） |
| `[krg-two-kinds-one-phase]` | 同一階段兩種關係各附掛、各拆開 | 各自一致；先後依來源 ComponentId |
| `[krg-dead-target]`、`[krg-self]` | 作者的關係指向已刪的實體、指向自己 | 不成立；`RejectedRelationship.relationship` 是那種關係的名字 |
| `[krg-one-replace]` | 座位 S 有乘客 P1；P2 插入 `SeatedIn{S}` | 〔Q1 (A)〕P1 沒有 `SeatedIn`、OnRemove 一次；`Occupant`＝{P2} |
| `[krg-one-same-phase]` | 同一階段 P1、P2 先後插入 `SeatedIn{S}` | 〔Q1 (A)〕P2 坐下；P1 沒有 `SeatedIn`、沒有 OnAdd／OnRemove、一筆 `Displaced` |
| `[krg-restore-per-kind]` | `RestoreSet` 給 `Children`、不給 `HeldItems` | `Children` 照給的；`HeldItems` 照維護 |
| `[krg-restore-target-gone]` | `Restore` 刪了背包 | 物品沒有 `ItemIn`（不論動作） |
| `[krg-host]` | Host 的 `Insert<ItemIn>`、`Despawn(背包)` | 一致；物品留下；不跑 hook |
| `[krg-immediate]` | `ExclusiveWorld` 當場插入作者的關係（合法、被拒） | 一致；被拒回 false |
| `[krg-summary]` | 同一組操作兩個 World | 摘要相同 |
| `[krg-structure-check]` | 存取驗證打開，`Restore` 給了矛盾的 `ItemIn`／`HeldItems`；一對一的目標側給兩個 | `StructureProblem` 報出 |

負向編譯樣本：KR 的清單逐條對作者的一種關係（`ItemIn`／`HeldItems`）各加一個；另加「只用 `Component<ItemIn>()` 登記」。

回滾 Module 的整合案（`tests/common/rollback/`）：預測期間搬物品、刪背包後回滾，兩側都登記時 R-2 等價。

### 9.2 突變（`mutations.json`，前綴 `krg-`；D184：只跑相關的與新加的）

| id | 改什麼 | 預期失敗 | 守的 |
|---|---|---|---|
| `krg-remove-kept` | 目標被刪時 `Remove` 的來源不拿掉 | `[krg-remove-on-target-despawn]` | DI-KS 34 |
| `krg-remove-as-despawn` | `Remove` 當成 `Despawn` | `[krg-remove-on-target-despawn]`、`[krg-lock-released]` | DI-KS 34 |
| `krg-despawn-as-remove` | `Despawn` 當成 `Remove` | `[kr-linked]` | DI-KS 32、34 |
| `krg-remove-no-onremove` | 拿掉時不跑 OnRemove | `[krg-remove-on-target-despawn]` | DI-KS 34 |
| `krg-remove-ignores-q3` | `Remove` 展開不看本階段的紀錄 | `[krg-remove-q3]` | DI-KS 32、34 |
| `krg-mixed-order` | 先展開 `Despawn` 再處理 `Remove` | `[krg-mixed-actions]` | DI-KS 34 |
| `krg-table-first-only` | 套用步驟只處理表的第 0 列 | `[krg-item-in-container]` | DI-KS 30 |
| `krg-restore-flag-shared` | `RestoreGiven` 回到整個階段一個旗標 | `[krg-restore-per-kind]` | DI-KS 12、33 |
| `krg-restore-keeps-dangling` | `Restore` 不拿掉指向被刪目標的作者關係 | `[krg-restore-target-gone]` | DI-KS 12 |
| `krg-host-childof-only` | Host 路只處理 `ChildOf` | `[krg-host]` | DI-KS 30 |
| `krg-one-keeps-both` | 一對一不取代 | `[krg-one-replace]` | DI-KS 34〔Q1〕 |
| `krg-one-first-wins` | 同一階段先附掛的勝 | `[krg-one-same-phase]` | DI-KS 34〔Q1 (A)〕 |
| `krg-one-displaced-silent` | 取代還沒通知的那一格時不留紀錄 | `[krg-one-same-phase]` | DI-KS 31 |
| `krg-fingerprint-no-action` | 指紋不收動作 | `[krg-register]` | DI-KS 34 |
| `krg-structure-childof-only` | `RelationshipProblem` 只查 `ChildOf` | `[krg-structure-check]` | DI-KS 30 |

既有的 `kr-` 34 個：程式從寫死改查表後，find 文字會變。逐個改寫 find、**`expect` 不改**，在第 0 步記基準、改寫後全部重跑，killed 數不少於基準（D184：find 在改動範圍）。

### 9.3 判定的變更（AGENTS §14.4；要你同意）

| 判定 | 位置 | 為什麼 |
|---|---|---|
| J-18 Registry 指紋 golden 與版本、J-20 三組指紋 | `RegistryTests.cpp:41`、`:64`、`:65`；`SchedulerTests.cpp:138`、`:140`、`:142`、`:175` | 格式 9 → 10，多關係表（第 6.8 節） |
| J-54 的 Registry 指紋與版本 | `HookFlushTests.cpp:541`、`:935` | 同上 |
| 初始值的指紋寫死值與版本 | `InitialValueTests.cpp:610`、`:656` | 同上 |
| J-55 的版本 | `SpawnRejectTests.cpp:812` | 同上 |

（清單用 `git grep '"9:[0-9a-f]\{8\}\|version == 9U'` 在 365fcae2 上列出；第 0 步再列一次，多出來的停下回報，照 KR 第 12.5 節「補列」的做法。）

1. **守的性質**：Registry 指紋只取決於登記與宣告、三平台相同。
2. **緩的面**：沒有（新值一樣是一個固定值）。
3. **締的面**：動作與來源數不同時指紋不同（多守一件）。
4. 由同一批判定繼續守。
5. 根據：第 0 步在三平台 L1 取得新值；§14.4 的驗證者（Opus／high，另一個 Agent）用實際輸出確認 1～5。

**預期不變**（變了就停下回報）：J-32 World 摘要 golden（`WorldTests.cpp:519`；兩側的大小與雜湊都不變）、ComponentId 0、1、`[kr-…]` 全部的期待值。

### 9.4 受け入れ判定

- `kernel.*` 全過；新案例全過；上表突變全部 killed；`kr-` 改寫後 killed 數不少於基準；負向樣本各以自己的標記失敗。
- transform、physics_3d、rollback、`object_fps_pvp.*` 不改程式、全過。
- L1 三平台通過（draft PR 手動 dispatch）。
- 權威 A/B（第 10 節）。
- 判定不看計時。

---

## 10. 權威 A/B

照 arena 規則拆出（#379）第 6.1 節的方法：主 checkout `build/evidence/gyo2-mode-config/ab.py`（`gyo_object_fps_pvp_core_script --report --check`）。

| 項目 | 方法 | 判定 |
|---|---|---|
| 權威 digest | base＝`origin/gyo2`（實作開始時的那個 commit，寫進 dev_log），head＝本批；同一台 macOS 建兩次、跑同一支腳本，逐位元組比 | **完全相同**（核心 PvP 不登記作者的關係；`ChildOf` 的行為不變） |
| report（net 的協議雜湊與登記） | 同一支程式的 `report` 行（`tests/object_fps_pvp/script/CorePvpScript.cpp:503-516`；是 net 的登記，不是 Kernel 的 Registry 指紋） | **完全相同** |
| Linux | 同上，在 Linux 主機 | 完全相同。建議做（上段）；使用者說主機可用時跑，沒跑寫未跑 |

證據放主 checkout `build/evidence/gyo2-kernel-relationship-general/`。

---

## 11. 子批、模型與檔位

上段（`agents/navigator.md`）：Kernel 的公開介面、Design Invariants、Registry 指紋（資料形式）。

```text
krg  kernel-relationship-general
├─ 第 0 步  跟上 gyo2、基準建置與測試、kr- 突變基準、指紋新值的預備              ｜Opus／medium
├─ 第 1 步  型別上的宣告、RelationshipTarget<R>、Relationship<R>() 登記、
│           關係表（ChildOf＝第 0 列）、編譯期擋一般化、指紋格式 10、負向樣本   ｜Opus／high
├─ 第 2 步  套用步驟查表、Remove 動作、一對一（Q1）、Restore 每種一個旗標、
│           Host、當場改、RelationshipProblem；kr- find 改寫                    ｜Opus／high
├─ 第 3 步  krg- 案例與突變、回滾整合案、條文與文件、權威 A/B、dev_log         ｜Opus／medium
└─ 第 4 步  設計審查＋純粹 Code Review → 合併前核准頁                          ｜Opus／high、Fable／high
```

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 宣告的敵對式檢查（核准前） | Opus／high，脈絡分離（只給本宣告與元的要求） | 上段；navigator「敵對的な検査」 |
| 實作者 | Opus／high | 上段不用小模型；決定性的邏輯照使用者 11-19 用 high，碰到停止條件停下 |
| 審查者（code review） | Opus／high | navigator |
| 純粹 Code Review | Fable／high（不夠用時 Opus，報告寫明） | navigator |
| §14.4 驗證者 | Opus／high | 第 9.3 節 |

---

## 12. 要使用者定的，與本卡自己判的

### 12.1 要使用者定的

**Q1 一個目標只能一個來源（一對一）——只有 Bevy 有。**

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| **(A) 進 Kernel，新的取代舊的（建議）** | 5b 依 (planPos, recSeq) 附掛，附掛到有人的目標時舊的被拿掉（被通知過的跑 OnRemove；同階段的留 `Displaced`） | 照 Bevy；和 GYO「同一格多筆 insert 最大的勝」同一種先後。座位的「搶位」由遊戲先查空不空，同一個同步點的競爭由 Kernel 保證只剩一個。代價：5b 多一種處理、約 3 案 3 突變 | Bevy `mod.rs:66-79`、`:179-191`；`relationship_source_collection.rs:390-396`；第 6.5 節 |
| (B) 進 Kernel，有人時拒絕新的 | 附掛到有人的目標 → 新的不成立、留 `RejectedRelationship`（`TargetTaken`），和 DI-KS 31 同一條路 | 「座位有人就坐不下」比較直覺；但偏離 Bevy，同階段的兩筆是「先附掛的勝」，和 insert 的「後寫的勝」相反 | DI-KS 31；第 6.6 節 |
| (C) 不進，遊戲自己保證 | 座位寫成 `SeatedIn{vehicle, seat}`（和 `ItemIn` 同形），座位唯一由遊戲的 System 判 | 本批小一點；六個場景裡只有「座位是實體」才需要。但遊戲在 Kernel 外只看得到上一個同步點，同一個同步點兩筆附掛時要自己在一個 System 裡排隊 | 第 5 節「載具座位」；第 6.10 節「欄位唯一」 |

**Q2 Registry 指紋收不收關係表（格式 9 → 10，§14.4 的判定變更）。**

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| **(A) 收（建議）** | 每列：來源與目標的 ComponentId、動作、來源數 | 兩端（或兩次建置）把同一型別宣告成不同動作時指紋看得出來；代價：J-18、J-20 的 golden 改一次（第 9.3 節） | 第 6.8 節；`Fingerprint.cpp:13-27`（指紋收「改變行為的宣告」，例：初始值宣告在格式 2 加入） |
| (B) 不收 | 動作在型別上，同一份程式碼就相同 | golden 不改；但「同一型別、兩次建置動作不同」看不出來 | — |

**Q3 網路複製關係（K8：目標晚到時等）什麼時候做。**

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| **(A) 另開 net 批，在 I1 宣告裡判要不要排在 I1 之前（建議）** | 本批只定 Kernel 這一側（目標不在＝不成立＋紀錄）；I1 定 Client 要不要收到 `ItemIn`，要的話 net 批排在 I1 前 | 本批只改 Kernel，範圍清楚；I1 宣告多一個要判的事 | KR 第 5.13 節；#382 第 12.3 節（卡片的看法：K8 在 Client 第一次要收到 `ItemIn` 時就需要） |
| (B) 併進本批 | 本批同時改 `engine/modules/net`（等目標到才套用） | 一次到位；但跨 Kernel 與 net 兩個部件、wire 也可能動，上段的範圍變大 | `engine/modules/net/include/engine/net/Replication.hpp:85-98`（現在按元件複製，不知道關係） |
| (C) 現在就排在 I1 之前（不等 I1 宣告） | 本批之後先做 net 批，再 I1 | 不必在 I1 判；但 I1 若決定 Client 不收 `ItemIn`（只收 `ActiveItem`），這一批就白排在前面 | 同上 |

**核准時一起同意的**：第 8.1 節的條文改寫（DI-KS 12、15、29～33、RC 27）與新條文（DI-KS 34、RC 30）；★ R-2 前提 8 與 C-10；第 9.3 節的判定變更（Q2 選 (A) 時）。

### 12.2 本卡照 Bevy 原始碼、命名規範、職責清單自己判的（有異議再改）

1. 兩家都有的四項進 Kernel：Exclusive（天生）、反查（存起來的目標側，KR 已定的形）、目標被刪時拿掉／一起刪、帶資料（第 4.2 節）。
2. 「拿掉」是預設（兩家的預設）。
3. 不進：`Panic`（P6）、多對多、自訂集合、`Symmetric`／`Acyclic`／`OneOf`、連帶複製（第 4.2 節的理由）。
4. 指向自己的開關不在本批（預設拒，物理批要時加；第 4.2 節）。
5. 關係在型別上宣告（Bevy 的 derive），不是登記時的執行期選項；字面在第 1 步定。
6. 目標側用 Kernel 的樣板 `RelationshipTarget<R>`，作者用別名取名字；`Children` 照舊。
7. 只登記來源、沒登記關係是編譯期拒。
8. 換資料欄＝再插入；不開「只改資料欄」的就地寫（Bevy 的 `Immutable`）。
9. 一個實體有多種關係時：先 `Remove`、再 `Despawn`，各依 ComponentId 升冪（Bevy 的跨關係先後未逐行確認，第 6.4 節）。
10. 欄位唯一（holder＋slot）是遊戲規則，不進 Kernel（第 6.10 節）。
11. 代號用 `v8-arch-gyo2-kernel-relationship-general`（文首）。

---

## 13. 協調

| 對象 | 什麼 | 處理 |
|---|---|---|
| 背包研究卡（`local_916ef0e3`，#382） | `ItemIn{holder, slot}`、holder 被刪時物品留下（本宣告的 `Remove`）、U4 的回滾範圍（`ItemIn` 不回滾時不登記） | 本宣告的場景照 #382 第 3.3 節；U3～U6 不影響 Kernel 這一側。核准後經主會話告知 |
| 武器套用卡（`local_d5bff39d`，換槍宣告） | 換槍＝切 `ActiveItem`，不碰關係；排在本批與 I1 之後 | 不衝突；換槍宣告引用本批的代號時用 `-general` |
| 主會話 | 批次表與 HANDOFF 的代號改 `-general`；Q3 的結果排 net 批 | 回報 |

---

## 14. 停止條件（AGENTS §14 冒頭）

- `[kr-…]` 任何一案的期待值要改、或 J-32 摘要 golden 變了 → 停下回報（`ChildOf` 的行為或表示變了）。
- 維護需要改 DI-KS 11 或 18（hook 的種類、清空輪）→ 停下（RC 26）。
- 要改回滾 Module、權威、net、編排層的程式 → 停下（範圍超出；Q3 選 (B) 時 net 除外）。
- 權威 A/B 不相同 → 停下。
- 指紋新值三平台不一致 → 停下。

---

## 15. 檢查與核准

- 修訂 0（本稿）→ 敵對式檢查（Opus／high，脈絡分離；要不要現在跑，經主會話問使用者）→ 修訂 1 → 主會話轉使用者做動工前核准（Q1～Q3 與第 12.1 節末「一起同意的」）。
- 核准前不動 `engine/`、`tests/`。
