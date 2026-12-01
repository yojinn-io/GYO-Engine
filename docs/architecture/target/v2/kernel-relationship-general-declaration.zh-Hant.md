# 事前宣告：Kernel 的通用 Relationship（`v8-arch-gyo2-kernel-relationship-general`）

更新：2026-11-29（修訂 5）。Owner：Kernel（GYO2 主會話開出的任務卡）。**狀態：實作完成，等合併前核准。** 動工前核准：使用者 2026-11-29 在主會話「#387 核准，動工」（gyo2 HANDOFF `v8-arch-gyo2-kernel-relationship-general-approved`，修訂 3）。實作第 1～4 步：4371cb41、924a9cdc、cf20d2de、2541b7d1；第 5 步（審查後的修正）：78f805e5（程式）與本稿的文件 commit；dev_log [2026_11_29_gyo2_kernel_relationship_general.zh-Hant.md](../../../dev_logs/2026_11_29_gyo2_kernel_relationship_general.zh-Hant.md)。

經過：
- 修訂 0（7be8aa04）：照卡片寫。
- 敵對式檢查：**Opus／high，脈絡分離**（只給宣告與元的要求；使用者 2026-11-29「跑敵對式檢查，Opus／high」）。blocker 3、should 15、nit 11，全部採用（對照在第 16 節）。報告：主 checkout `build/evidence/gyo2-kernel-relationship-general/declaration-r0-adversarial-opus.md`。
- 修訂 1（7677bb0d）：最大的改動——(1) 一個實體有多種關係被刪時，改成照 Bevy 的先後：先展開「一起刪」、再「拆開」（B3，原稿寫反）；(2) 一對一被擠掉時「跑不跑 OnRemove」改用「這一格是不是本階段新增」判（B2）；(3) 作者的關係當 `InitialValue` 的 Target 會破兩邊一致，新增 Q4（B1）；(4) 入口的形改了 KR 定的 `RelationshipOptions`、多對多與欄位唯一不進 Kernel，從「本卡自己判」移到交使用者（Q5、Q6）；(5) 跟上 gyo2 22896d6b：U3 (a) 讓 I1 的核心 PvP 就有 `ItemIn`，U4 (a) 讓 Client 一定要收到它，而 net 現在連關係的來源側都複製不了——Q3 的建議改成「net 批排在本批與 I1 之間」；(6) 動作改名 `Detach`／`Despawn`（N5）。
- 修訂 2（ea949fdf）：反映使用者在 side chat 定的兩題（主會話轉來，gyo2 HANDOFF f8b63b6f 的 `v8-arch-gyo2-kernel-relationship-q1`／`-q2`）。Q1 選 (A) 新的取代舊的：拿掉 (B) 的寫法與 `TargetTaken`。Q2 選 (B) 不收（修訂 1 建議 (A)）：Registry 指紋格式維持 9，第 9.3 節的指紋判定變更、`krg-fingerprint-*` 突變、停止條件的「指紋新值」都拿掉，指紋 golden 改列「預期不變」。
- 修訂 3（f25fa2e3）：反映 Q3～Q6 與使用者的原則「GYO 的關係不定義內容，只提供機制」（主會話轉來，gyo2 HANDOFF 566eb113 的 `v8-arch-gyo2-kernel-relationship-q3`～`-q6`、`v8-arch-gyo2-relationship-mechanism-only`）。Q3 (B) net 批排在本批與 I1 之間（主會話已排進批次表）；Q4 (A) 編譯期拒；Q5 (A) 型別上宣告（覆蓋 KR 的 `RelationshipOptions`，使用者知情同意）；Q6 欄位唯一、多對多都交給遊戲。照原則：第 1 節寫明表裡的型別都是遊戲的例子、新增前提 P15、DI-KS 34 加「Kernel 不定義關係的內容」、RC 27 (b) 與 RC 30 拿掉「多對多」「holder＋slot 唯一」這兩個遊戲規則。
- 動工前核准（使用者 2026-11-29，主會話「#387 核准，動工」）。
- 修訂 4（2541b7d1）：補實作結果（第 1～3 步，證據在主 checkout `build/evidence/gyo2-kernel-relationship-general/`）。(1) 暫名對到實際字面（第 6.1 節末的表）；(2) 第 1、2 步的三點解讀寫進第 6.1、6.3、6.5 節（目標側型別由 `R` 推出；`Restore` 只有沒跑 hook 的取代留 `Displaced`；5b 一種關係處理完才換下一種）；第 6.4 節第 3 點補實作的讀法（`Despawn` 關係裡有自己 despawn 紀錄的來源照常連帶刪）；(3) 第 9.1 節加表外的 `[krg-author-despawn]` 與回滾整合案 `[krg-rollback-items]`；第 9.2 節加 `krg-author-despawn-as-detach`、註明 `krg-despawn-as-detach` 的 find 位置、既有突變的 find 改寫的實際數字；(4) 第 10 節「未確認」改成「走不到」，並記權威 A/B 的結果（完全相同）。條文的最終文字照實作字面寫在 kernel 頁（第 8 節是方向，字面以 kernel 頁為準）。
- 第 5 步：三份審查——設計審查（Opus／high；blocker 0、should 3、nit 9）、純粹 Code Review（Fable／high，只看程式碼；11 條）、§14.4 驗證者（Opus／high，實跑；1、2、4 成立，3 有漏洞）。主會話決定採用與記成後續的分法（對照在第 17 節）。
- **修訂 5（這一份）**：反映第 5 步的處理。程式：`Registrar::Relationship<R>()` 與 `RelationshipTarget<R>` 要求 `RelationshipSource<R>`（新標記 `GYO_KERNEL_REJECT_RELATIONSHIP_DECLARATION`，驗證者第 3 點）；登記一種關係時先檢查兩個 key 都能登記、再一起登記，Kernel 的 `ChildOf` 與作者的關係走同一個建列函式（Code Review 第 6 條）；`[krg-linked-own-despawn]` 與 `krg-linked-skips-own-despawn`（設計審查 should 1）。文件：第 6.4 節第 3 點寫明和修訂 3 核准字面的差（should 1）、被別的根或分支連帶刪的 `Detach` 來源的先後（should 3）；第 6.3 節解讀 3 改成「不承諾跨種的中間狀態」（should 2 的 (A)）；第 6.1 節補和 Bevy 的分歧；nit 的字面。標「合併前核准時請使用者確認」的兩件：第 6.4 節第 3 點、第 6.3 節解讀 3。

代號：`v8-arch-gyo2-kernel-relationship-general`（主會話 2026-11-29 已改批次表與 HANDOFF，`-kernel-relationship-general-rename`；`v8-arch-gyo2-kernel-relationship` 是 11-23 子批 KR 的代號）。

根據：
- HANDOFF `v8-arch-gyo2-inventory-u2-kernel-relationship`（使用者 2026-11-29）。原話：「我偏向（a）…理由如下：1）遊戲就是用來讓Engine承壓的，看看遊戲缺什麼，缺了就補充。2）背包屬於遊戲邏輯，Engine提供的機制，但這個機制不應該只為單一遊戲服務，這個機制應該是通用設計。3）可以等Kernel做完。」追問身上的空間後：「可以，先把 kernel Relationship 弄好」。同一條的「Kernel 宣告要求」：機制通用；六個場景驗證；Bevy 與 flecs 兩家都有的進 Kernel，只有一家有的寫理由；權威 A/B。
- 同日的 U3～U6（`v8-arch-gyo2-inventory-u3`、`-u4`、`-u4-search-budget`、`-u5`、`-u6`）。
- 子批 KR 的宣告（[kernel-relationship-declaration.zh-Hant.md](kernel-relationship-declaration.zh-Hant.md)，使用者 2026-11-23 核准 Q1～Q4）與它的 RC 27 (b)：「通用的關係入口開放時，關係的種類需要 Kernel 認得它的意思——停下來交使用者」。本批就是開放通用入口的那一批。
- #382 背包研究（`inventory-equipment-research.zh-Hant.md` 第 3.3 節、第 12 節）。

讀的版本：`origin/gyo2` 22896d6b（365fcae2 之後只有文件）；Bevy 本機 `6a911653f`（`bevy_ecs` 0.20.0-dev）；flecs `09790b5f7`；Unity Entities 本機鏡像 1.5.0（`4630ff5`）；lightyear 本機。行號都是這些版本的。

---

## 1. 這一批做什麼（先用遊戲講）

| 場景 | 寫法（本宣告的形） | 目標被刪時 | 每個目標幾個來源 |
|---|---|---|---|
| **物品→容器**（背包裡的子彈） | 物品上 `ItemIn{holder, slot}`；holder 上的 `HeldItems` 列出它裝的物品（名字與 `ItemIn` 的欄位是遊戲定的，清單的內容由 Kernel 維護） | 物品**不跟著刪**，`ItemIn` 被拆開（OnRemove 照跑，遊戲決定掉到地上或刪掉） | 多個 |
| **武器→持有者**（I1：射釘槍掛在玩家的主武器欄，U3 (a)） | 同上：`ItemIn{玩家, 主武器欄}`。不另做一種關係（第 5 節「一對一」的兩種讀法） | 同上 | 多個 |
| **玩家→隊伍**（要反查「隊伍裡有誰」） | 玩家上 `MemberOf{team}`；隊伍上 `Members` | 玩家留下、`MemberOf` 拆開 | 多個 |
| **鎖定目標**（目標死了自動解除；被鎖的一方知道「誰在鎖我」） | 鎖定方 `Targeting{target}`；目標上 `TargetedBy` | `Targeting` 拆開＝自動解除 | 多個 |
| **載具座位**（一個座位只坐一個人） | 乘客上 `SeatedIn{seat}`（座位是實體）；座位上 `Occupant` | 乘客留下、`SeatedIn` 拆開 | **一個**（Q1） |
| **既有的父子** | 不變：`ChildOf{parent}`／`Children` | **子跟著刪** | 多個 |

表裡的型別（`ItemIn`、`HeldItems`、`MemberOf`、`Targeting`、`SeatedIn`…）與「物品」「欄位」「座位」這些概念都是**遊戲（作者）定義的例子**，不是 Kernel 的型別。Kernel 只做三件事：記「A 指向 B」、維護 B 上的反向清單、B 被刪時照宣告處理 A（P15）。`ChildOf` 是 Kernel 內建的那一種；`ItemIn` 由遊戲用同一個入口自己宣告。

一句話：Kernel 現在只認得 `ChildOf`／`Children` 一對；本批讓作者用同一套機制宣告自己的關係，每種關係選「目標被刪時拆開還是一起刪」與「一個目標一個來源還是多個」，`ChildOf` 變成這套機制裡 Kernel 自己登記的那一種。

---

## 2. 前提表

| # | 前提 | 誰定的／出處 | 掛在上面的決定 |
|---|---|---|---|
| P1 | 實體之間的關係由 Kernel 提供，是通用機制、不只為背包 | 使用者 2026-11-29（U2 (a)，原話第 2 點） | 全部 |
| P2 | `ItemIn{holder, slot}`；每個物品一個實體；角色是 holder，裝備欄也用 `ItemIn`（遊戲的型別與概念，P15） | 使用者 2026-11-29（U1 (a)、U2 決定 (2)） | 第 5 節；Q6 |
| P3 | 兩家都有的選項進 Kernel；只有一家有的寫理由再定；ECS 以 Bevy 為主參考，偏離寫衝突點與膠水量 | 使用者 2026-11-29；`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`（11-23） | 第 4 節；Q1、Q4～Q6 |
| P4 | KR 已核准的機制：維護在套用步驟（5b：insert 之後、初始值之前）；目標側＝附掛先後 (A′)；本階段明寫的關係紀錄優先於連帶（Q3）；連帶刪除深度優先前序（Q4）；同值再插入不算拆開（R-1） | 使用者 2026-11-23 | 第 6.3、6.4 節：一般化，不改語意 |
| P5 | 來源側只能插入或拿掉、不可就地改；目標側只有 Kernel 寫（`RestoreSet` 放回除外）；編譯期擋 | DI-KS 29（KR） | 第 6.2 節 |
| P6 | 錯誤只告訴外面發生了什麼，不替外面決定處理；不合法的關係＝不成立＋診斷紀錄 | `v8-arch-gyo2-errors-inform-not-prescribe`（11-20）；DI-KS 31 | 不收 flecs 的 `Panic` |
| P7 | 底層不替誤用加守衛；守衛只守寫明的契約 | 使用者 2026-11-21／22 | 第 6.2 節：擋的是破 DI-KS 30 的入口 |
| P8 | 建機制這一輪，保守的選項會被上層蓋住；不用「之後可以放寬」當理由 | `v8-arch-gyo2-mechanism-not-conservative`（11-15） | Q1、Q6 |
| P9 | 核心 PvP 是回歸基準，用權威 digest 的 A/B 證明 | `v8-arch-gyo2-object-pvp-route-a` | 第 10 節 |
| P10 | 順序只取決於 id、Plan、登記序與宣告 | DI-KS 3 | 一對一的取代、多種關係的先後 |
| P11 | 刪一個實體：全部 OnRemove → 全部銷毀 → 移出存活集合，一個做完才下一個 | `v8-arch-gyo2-despawn-notify-all-then-destroy`、`-despawn-entity-by-entity`（11-16）；W-7 | 第 6.4 節的先後（B3） |
| P12 | 核心 PvP 的射釘槍也變成武器實體，掛 `ItemIn`（I1） | 使用者 2026-11-29（U3 (a)） | Q3 |
| P13 | 撿／丟／搬只在 Match 改，Client 照收到的寫；防複製：搬動＝改 `ItemIn` 一個值、無中間狀態、守恆測試 | 使用者 2026-11-29（U4 (a)＋附帶要求） | 第 5 節末、第 6.4 節、Q3 |
| P14 | `slot` 是 `ItemIn` 的資料，換格子不動 Kernel | 使用者 2026-11-29（U5） | 第 6.2 節（S2） |
| P15 | **GYO 的關係不定義內容，只提供機制**：Kernel 只負責「A 指向 B」、維護反向清單、B 被刪時照宣告處理 A；「物品」「欄位」這些概念、`ItemIn{holder, slot}` 型別、放置規則全部由遊戲定義；`ChildOf` 是 Kernel 內建的關係，`ItemIn` 由遊戲用同一個入口自己宣告。原話：先問「Bevy的關係其實是用於Engine自己的機制的，這個掛入，其實也是遊戲層的？」，之後「那就好，順便記一下，GYO的關係，不定義內容，只提供機制。」對照 Bevy `examples/ecs/relationships.rs:1-12`（內建 `ChildOf`／`Children`，作者用兩個元件定義自己的關係）、`crates/bevy_ecs/src/relationship/mod.rs:43-47`（derive 的形） | 使用者 2026-11-29（`v8-arch-gyo2-relationship-mechanism-only`） | 第 1 節；第 6.10 節；DI-KS 34；RC 27、30；Q6 |

---

## 3. 現況（讀程式與 git）

由來：`934f34d8`（KR 第 1、2 步）→ `1892b8c0`（設計審查與 code review）→ `694ecc7c`（R-1）→ #295 合併。之後 Kernel 的關係程式沒有再改。

| 項目 | 現況 | 位置 |
|---|---|---|
| 型別 | `ChildOf{parent}`、`Children`（固定寬度：指標＋兩個 32 位元計數，大小進 Registry 指紋） | `engine/ecs/kernel/include/engine/kernel/Relationship.hpp:38-43`、`:58-139` |
| 編譯期的擋 | `RelationshipTraits<T>` 只對兩個型別特化；`InitialValue` 只擋目標側（`kKeptByKernel<Target>`），`ChildOf` 當 Target 是靠「owner 是 Kernel → R-E4」 | `Relationship.hpp:142-162`；`Registry.hpp:362-363`；`Params.hpp:69`、`:546`、`:557`、`:606-608`、`:643`、`:677`、`:1020`、`:1084`、`:1108`、`:1125`、`:1138`；`World.hpp:208`、`:222`、`:237` |
| 登記 | Kernel 在 `Registry` 建立時登記，ComponentId 0、1 | `Registry.cpp:675-690`；`RegistryData.hpp:179-180` |
| 套用步驟的維護 | 寫死 `data_->childOf`／`children` | `World.cpp:812-1160`（第 2 步 `:855`、第 3 步 `:920`、第 5 步 `:1039`、第 5b 步 `:1108`） |
| 同父再插入 | 只打 changed stamp、不寫值（`ChildOf` 的值一定相同） | `World.cpp:1094-1099` |
| Host 路 | `HostInsertChildOf`、`HostRemoveChildOf`、`World::Despawn` 的展開 | `World.cpp:187-294` |
| 當場改 | `ExclusiveWorld` 插入 `ChildOf` 被拒回 false | `Executor.cpp:643-655` |
| `Restore` | `Relationships::RestoreGiven` 是**整個階段一個旗標**（`RestoreSet` 有沒有給 `Children`） | `detail/Context.hpp:75`、`:302`；`Params.hpp:925`、`:982`、`:1294`（`namesChildren_`）；`World.cpp:820` |
| `Restore` 刪父、子之後也要刪 | 留給子自己的 despawn | `World.cpp:904-908` |
| 開發版檢查 | `RelationshipProblem` 只查 `ChildOf`／`Children` | `World.cpp:1271-1302` |
| 測試 | `RelationshipTests.cpp` 43 案、負向樣本 `compile_fail/RelationshipSample.cpp`；突變 `kr-` 34 個 | `tests/common/kernel/`；`docs/architecture/plans/kernel/scripts/mutations.json` |
| 使用者 | transform（讀 `Children`、`Without<ChildOf>`）；physics_3d 的 `SpatialQuery`；PvP 的 `Walls`；PvP Client 的第一人稱模型掛在相機下（`K::ChildOf{kViewCamera}`）；回滾的整合案 | `engine/modules/transform/src/TransformModule.cpp:56-73`；`engine/modules/physics_3d/include/engine/physics_3d/SpatialQuery.hpp:58-64`；`games/object_fps_pvp/include/object_fps_pvp/world/Sight.hpp:21`；`games/object_fps_pvp/src/client/ClientWorld.cpp:970-988`；`tests/object_fps_pvp/client/ClientTests.cpp:1107`、`:1153`；`tests/common/rollback/StrategyTests.cpp:221-232` |
| net | 套用元件用 `ExclusiveWorld::Modify<T>` 就地寫——關係的來源側在那裡編譯期拒，**現在連 `ChildOf` 都複製不了** | `engine/modules/net/include/engine/net/Replication.hpp:57`、`:746`；`Params.hpp:1020-1021` |
| Registry 指紋的讀者 | 正式程式裡沒有（只有測試的 golden）；兩端握手比的是權威的 consistency fingerprint | `git grep "RegistryFingerprint()" -- engine games` 只命中 `Registry.hpp:697`、`Registry.cpp:656`；`engine/modules/net/src/NetModule.cpp:296`；`engine/modules/authority/src/ServerAuthorityStrategy.cpp:287` 起 |

---

## 4. 參考實作的對照

### 4.1 三家怎麼做

| 項目 | Bevy（主參考） | flecs | Unity Entities |
|---|---|---|---|
| 形 | 來源側元件存一個目標（`Relationship`）；目標側元件存來源的集合（`RelationshipTarget`），hook 維護（`relationship/mod.rs:28-34`、`:150-215`） | 關係是 pair `(R, target)` 加在來源上；**沒有目標側的元件**，反查經 pair 的索引查詢（`docs/Relationships.md:657`；背包例 `inventory_system/src/main.cpp:100-104` 的 `.with<ContainedBy>(container)`） | **沒有通用關係**。父子在 `Unity.Transforms`（`Parent.cs:19-27`、`:57-64`），`ParentSystem` 每次更新維護（`ParentSystem.cs:27`）；一起生成／刪除另用 `LinkedEntityGroup`（`Unity.Entities/IComponentData.cs:266-276`）。其他關係由遊戲自己存 `Entity` 欄位、自己維護 |
| 一個來源同一種關係只一個目標（Exclusive） | 天生如此（一個實體同一型別一個元件） | 要加 `Exclusive`：`inventory_system/src/main.cpp:279-281`；`docs/ComponentTraits.md:806-807`；`ChildOf` 也是（`src/bootstrap.c:919`） | — |
| 目標被刪時 | 目標側 `on_discard` 把每個來源的關係拿掉（`mod.rs:307-327`）；標 `linked_spawn` 時 `on_despawn` 把來源一起刪（`mod.rs:82-94`、`:278`、`:332-338`）；derive 預設不連帶（`:275-276`） | `(OnDeleteTarget, 動作)`：`Remove`（**預設**）、`Delete`、`Panic`（`ComponentTraits.md:221`、`:323-332`）；`ChildOf` 是 `Delete`（`bootstrap.c:808`）；保證不留懸空的參照（`:156`） | `Child` 是 cleanup buffer：父被刪時拿掉子的 `Parent`（`Parent.cs:47-55`） |
| 一個實體有多種關係被刪時的先後 | 先對全部元件跑 `on_despawn`（排「刪來源」），再跑 `on_discard`（排「拿掉來源的關係」），command 依序套用 → **先一起刪、再拆開**（`world/entity_access/world_mut.rs:1737-1784`） | 不規定先後（`ComponentTraits.md:575`「they do not enforce a strict cleanup order」） | — |
| 一個目標只能一個來源（一對一） | 目標側集合用單一 `Entity`：新的加入時舊的被拿掉（`mod.rs:66-79`、`:179-191`；`relationship_source_collection.rs:390-396`） | **沒有** | — |
| 關係帶資料 | 來源元件可多帶欄位（`entity/clone_entities.rs:2401-2408`；生態：lightyear `ControlledBy{owner, lifetime}`，`control.rs:50-60`） | 關係是元件時 pair 帶值（`docs/Relationships.md:877-879`） | — |
| 只改資料、不動目標的就地寫 | **沒有**（有 `relationship` 的元件一律 `Immutable`，KR 引的 `macro_logic/src/component.rs:310-312`） | 有（`set_pair` 改 pair 的值，目標在 pair id 裡不受影響；同節） | — |
| 多對多 | 沒有 | 有（不加 `Exclusive` 時一個實體可有多個 `(R, *)`） | — |
| 指向自己 | 預設拒，`allow_self_referential` 可開（`mod.rs:96-110`、`:127`、`:166-178`） | 未確認 | — |
| 順序 | 插入先後，可插在指定位置、可排序（`relationship_source_collection.rs:137-200`） | 預設不保證；父加 `OrderedChildren` 才保證（`include/flecs.h:1853`、`:4421`） | — |
| 自訂集合 | 可（`relationship_source_collection.rs:137`～`:603`） | — | — |
| 其他 | 連帶複製（`mod.rs:372-385`） | `Symmetric`（`ComponentTraits.md:2218`）、`Acyclic`（`:4`，「does not guarantee」）、`OneOf`（`:1065`）、`Traversable`、`Transitive` | — |

### 4.2 哪些兩家都有（進 Kernel）、哪些只有一家（寫理由）

| 選項 | Bevy | flecs | 本宣告 | 理由 |
|---|---|---|---|---|
| 來源側存目標、一個來源一種關係只一個目標 | ✓（天生） | ✓（`Exclusive`） | **進**（GYO 的儲存天生如此） | 兩家都有 |
| 反查 | ✓（存起來的目標側） | ✓（pair 索引） | **進**，用 Bevy 的形 | 兩家都有；用存的形是 KR 已核准（KR 第 5.3 節 (iv)：GYO 沒有 pair 索引，查詢只能掃全部來源；順序要有地方放） |
| 目標被刪時拆開 | ✓（預設） | ✓（`Remove`，預設） | **進，當預設**（名字 `Detach`） | 兩家都有、都是預設 |
| 目標被刪時一起刪 | ✓（`linked_spawn`） | ✓（`Delete`） | **進**（`Despawn`；`ChildOf` 就是它） | 兩家都有 |
| 關係帶資料 | ✓ | ✓ | **進**（`ItemIn.slot`） | 兩家都有 |
| 多種關係的先後 | 先一起刪、再拆開 | 不規定 | **照 Bevy**（第 6.4 節） | 主參考有、另一家不規定，不衝突 |
| 目標被刪時 `Panic` | — | ✓ | **不進** | 只有 flecs；違反 P6 |
| 一對一 | ✓ | — | **Q1** | 只有 Bevy；點名的場景有座位 |
| 只改資料的就地寫 | — | ✓ | **不進**（換資料＝再插入） | 只有 flecs；flecs 的目標在 pair id 裡、改值天生不動目標，GYO 的目標在元件的值裡，要開就得讓 Kernel 認得哪一欄是目標（RC 27 (b) 說的「認得意思」）。代價：每 tick 都改的關係資料（例：`Targeting{target, 鎖定進度}`）走延後的再插入；這種資料可以放在來源實體的另一個一般元件上 |
| 多對多 | — | ✓ | **Q6 (b)** | 只有 flecs；GYO 要做得改儲存 |
| 指向自己的開關 | ✓ | 未確認 | 不在本批（預設拒，和 `ChildOf` 一樣） | 六個場景都不需要；第一個點名的使用者是物理的 `ColliderOf`（KR 第 3 節）。之後加只是檢查多一個條件、不改其他行為，不是會被上層蓋住的保守（P8） |
| 自訂集合 | ✓ | — | **不進** | 目標側的大小要各平台相同（進指紋），雜湊集合的走訪順序也不確定；附掛先後的清單夠六個場景 |
| 重排 | ✓ | 只有 `OrderedChildren` | 不在本批（KR 的 RC 27 (a) 照舊） | 六個場景不需要 |
| `Symmetric`／`Acyclic`／`OneOf`／連帶複製 | — | ✓／✓／✓／— | **不進** | 只有一家、場景不需要；`Acyclic` 連 flecs 自己都不保證 |

Unity：沒有通用關係，其他關係靠每個遊戲各寫一份反向表、各自處理目標被刪。這正是 P1 要避免的，所以只當對照。

---

## 5. 場景 × 選項的驗證

「✓」＝用得上而且行為對；「—」＝不需要；「✗」＝這樣做這個場景不對。

| 場景 | 拆開（預設） | 一起刪 | 一對一 | 帶資料 | 反查 | 備註 |
|---|---|---|---|---|---|---|
| 物品→容器 | ✓（容器刪了、物品留下） | ✗（屍體掉落、搜屍做不到；#382 第 3.3 節第 1 點） | ✗（一個背包裝很多） | ✓（`slot`） | ✓（「背包裡有什麼」） | 欄位唯一：Q6 (a) |
| 武器→持有者 | ✓ | 可選（另一種關係；不建議用在 `ItemIn`） | 見下 | ✓ | ✓（「玩家身上有哪些武器」） | 「目前拿哪把」是 `ActiveItem{slot, since}`，不是關係 |
| 玩家→隊伍 | ✓（隊伍解散、玩家留下） | ✗ | ✗ | 可（加入的 tick） | ✓（`Members`） | |
| 鎖定目標 | ✓（＝自動解除） | ✗ | — | 可（開始的 tick；每 tick 變的進度放另一個元件，第 4.2 節） | ✓（`TargetedBy`：飛彈警告） | 鎖定方自己被刪時，`TargetedBy` 少一個（現有機制） |
| 載具座位 | ✓（座位或載具刪了，乘客留下） | 可選 | ✓（Q1） | — | ✓（`Occupant`） | 座位不做成實體時寫成 `SeatedIn{vehicle, seat}`，和 `ItemIn` 同形 |
| `ChildOf` | ✗ | ✓ | ✗ | — | ✓（`Children`） | 行為不變（第 6.7 節） |

**「武器→持有者（一對一）」的兩種讀法**（元的要求寫「一對一」，本宣告沒有照字面用 Q1 的一對一，理由如下）：
1. **一把武器只有一個持有者**：來源側 Exclusive，GYO 天生滿足（一個實體一個 `ItemIn`）。
2. **一個欄位只放一把武器**：是「holder＋slot」的組合唯一，不是「holder 只能有一個來源」——玩家身上同時有主武器、副武器、護甲。Q1 的一對一（目標側最多一個）會讓玩家只能持有一件東西，所以不適用；這一條交給遊戲（Q6 (a)）。

**防複製（P13）與「拆開」**：容器被刪時物品的 `ItemIn` 被拆開，遊戲在 OnRemove 或 observer 裡記「放到地上」要到下一個同步點才套用，中間有一個同步點物品不在任何地方。照 U4 的要求 3（無中間狀態），遊戲的寫法是**在同一個 System 裡先把東西搬出、再刪容器**：KR 的 Q3（本階段明寫的關係紀錄優先，第 6.4 節）保證兩件在同一個階段套用、物品從 `ItemIn{容器}` 直接變成 `ItemIn{新位置}`。Kernel 的「拆開」是不留懸空參照的底線，不是遊戲搬東西的路。I4 的守恆測試照這個寫法驗。若之後有兩個以上的產品要「目標被刪時改指目標的目標」，是 RC 30 的候選（第 8.2 節）。

結論：「拆開」「一起刪」「帶資料」「反查」四項，六個場景各用得到其中幾項，沒有一項在任何場景出錯——是機制，不是背包專用。「一對一」只有座位用得上（Q1）。

---

## 6. 設計（Contract）

### 6.1 關係的宣告與登記（入口的形：Q5）

**前提**：Engine 的事（P1）。

- **型別上宣告**（Q5 (A)，使用者 2026-11-29 定；照 Bevy 的 derive：`linked_spawn`、`ALLOW_SELF_REFERENTIAL` 是型別上的常數，`mod.rs:127`、`:278`）。來源型別宣告：目標欄（一個 `EntityId` 欄位）、目標側型別、目標被刪時的動作（`Detach`／`Despawn`）、每個目標的來源數（`Many`／`One`）、兩個元件的名字（名字進 `RejectedRelationship.relationship`；兩個元件照一般元件登記，名字、大小、對齊照現在進 Registry 指紋，關係表本身不進——Q2 (B)；`ChildOf`／`Children` 照舊）。字面在實作第 1 步定（候選：`Kernel::RelationshipOf<R>` 特化，或 `R` 的 `static constexpr` 規格＋取目標欄的函式），條件是**編譯期可知**——第 6.2 節的擋要在型別層判斷。KR 定的是「`Registrar::Relationship<R>(RelationshipOptions)`，選項 `linkedDespawn`、`allowSelf`」（KR 第 5.1 節，只定形）；改形使用者知情並同意（Q5）。
- **目標側型別**：Kernel 提供一個樣板（暫名 `Kernel::RelationshipTarget<R>`，名字照 Bevy 的 trait 名），表示和現在的 `Children` 相同（固定寬度、只讀走訪）。作者用別名取名字（遊戲寫的例：`using HeldItems = Kernel::RelationshipTarget<ItemIn>;`）。`Children` 照舊。
- **登記**：`Registrar::Relationship<R>()` 一次登記來源與目標兩個元件，owner 是登記的人；再登記是 R-E2。宣告了關係的型別只用 `Component<R>()` 登記是編譯期拒（訊息指向 `Relationship<R>()`）。
- **之後一輪登記**（DI-KS 26）：新的關係（兩個元件都是新的）照新元件准；World 接上新版本時，關係表照登記順序往後加，既有的列不變。實作第 1 步確認 DI-KS 26「對既有元件加 hook 或 `InitialValue`」的限制不擋這件。
- **Kernel 內部**：一張關係表（每列：來源與目標的 ComponentId、名字、動作、來源數、型別抹除的取目標／建目標側／附掛／拿掉）。`ChildOf` 是 Kernel 在 `Registry` 建立時登記的第 0 列（ComponentId 0、1 不變）。套用步驟裡所有 `data_->childOf` 的分支改成查表（ComponentId → 列）。**多種關係的先後一律照表的順序**（＝登記順序＝來源 ComponentId 升冪）。

**實作的字面**（修訂 4；第 1 步定，`engine/ecs/kernel/include/engine/kernel/Relationship.hpp`、`Registry.hpp`、`detail/RegistryData.hpp`、`detail/RelationshipOps.hpp`）：

| 本宣告的寫法 | 實作 |
|---|---|
| 來源型別的宣告（候選 `RelationshipOf<R>` 特化或 `static constexpr` 規格） | `R` 的 `static constexpr Kernel::RelationshipKind kRelationship{.source, .target, .onTargetDespawn, .sources}` 與 `static EntityId TargetOf(const R&)`；概念 `Kernel::RelationshipSource<R>` |
| 目標被刪時的動作 `Detach`／`Despawn` | `Kernel::OnTargetDespawn::Detach`（預設）／`Despawn` |
| 來源數 `Many`／`One` | `Kernel::SourcesPerTarget::Many`（預設）／`One` |
| 目標側（暫名 `Kernel::RelationshipTarget<R>`） | `Kernel::RelationshipTarget<R>`（同名）；`Children` 是 `RelationshipTarget<ChildOf>` 的別名 |
| 登記 | `Registrar::Relationship<R>()`（不帶選項） |
| 關係表 | `RegistryData::relationships`（`Detail::RelationshipRecord` 的清單） |
| 新原因 `Displaced` | `RelationshipRejectReason::Displaced` |
| 負向樣本 | `compile_fail/RelationshipSample.cpp` 的 `REL_*_ITEM_IN`／`REL_*_HELD_ITEMS`、`REL_COMPONENT_ITEM_IN`／`REL_COMPONENT_HELD_ITEMS`、`REL_INITIAL_VALUE_CHILDOF`／`REL_INITIAL_VALUE_ITEM_IN`（KR 原有 19＋新增 24＝43 個變體）；第 5 步加 `REL_NOT_SOURCE_RELATIONSHIP`、`REL_NOT_SOURCE_TARGET`（不是 `RelationshipSource<R>` 的型別交給 `Relationship<R>()`、`RelationshipTarget<R>`），共 45 個 |

**解讀 1（第 1 步）：目標側型別由 `R` 推出。** 第 6.1 節第 1 點把「目標側型別」列在來源型別的宣告裡；實作固定為 `RelationshipTarget<R>`，宣告只寫目標側的名字（`.target`）。作者不能另指一個目標側型別，只能用別名取名字（`using HeldItems = RelationshipTarget<ItemIn>;`）。理由：目標側的形是 Kernel 的（固定寬度、只讀，第 4.2 節不收自訂集合），讓兩個型別一對一對上，`RestoreSet::Column<RelationshipTarget<R>>` 也能從型別判斷是哪一種。

**和 Bevy 的分歧（第 5 步依設計審查補）**：Bevy 把連帶刪除（`LINKED_SPAWN`）與一對一放在目標側（`relationship/mod.rs:275-278`、`:66-79`：目標側的集合型別是單一 `Entity` 就是一對一）；GYO 的目標側是 Kernel 的樣板 `RelationshipTarget<R>`、作者不能另寫，所以這兩項宣告搬到來源的 `kRelationship`（`.onTargetDespawn`、`.sources`）。

### 6.2 誰能寫（DI-KS 29 一般化）

KR 第 5.2 節的表，「`ChildOf`」換成「每種關係的來源側」、「`Children`」換成「每種關係的目標側」，**例外一列**：

- **`Registrar::InitialValue<來源側, …>` 的目標**：KR 拒 `InitialValue<ChildOf>` 靠的是 owner 是 Kernel（R-E4，`kernel-relationship-declaration.zh-Hant.md:123`），作者的關係 owner 是作者，照搬會變成「准」。第 5a 步在 5b 之後，5a 放進的來源格不會被檢查、不會附掛，DI-KS 30 被破。Q4 選 (A)：每一種關係的來源側（含 `ChildOf`）當 `InitialValue` 的 Target 時編譯期拒。
- `RelationshipTraits` 從特化兩個型別改成依第 6.1 節的宣告判斷（來源側：`noInPlaceWrite`；目標側：`keptByKernel`）。
- **換目標或改資料欄＝再插入**。同一個目標再插入：**寫入新值**並打 stamp（`Changed<ItemIn>` 是 true），目標側不動、順序不動。現在的程式只打 stamp、不寫值（`World.cpp:1094-1099`），對 `ChildOf` 沒差（值一定相同），一般化時要改成寫值——U5「換格子不動 Kernel」靠這一條（S2）。
- 不開「只改資料欄」的就地寫（第 4.2 節）。

### 6.3 維護（DI-KS 30 一般化）

KR 的機制照舊，**每一種關係各自**套用，多種關係照表的順序：

| 時點 | 做什麼 |
|---|---|
| despawn、remove 階段：一格來源被銷毀之後 | 當場從目標側拿掉；空了等 5b |
| spawn 階段 | 照常寫進格；目標還不檢查 |
| insert 階段 | 寫之前檢查目標；合法的覆寫當場從舊目標拿掉；同目標再插入寫值（第 6.2 節） |
| 第 5b 步 | 檢查 spawn 寫進的；依 (planPos, recSeq) 附掛；一對一（第 6.5 節）；淨差 |
| despawn 階段：目標被刪 | 第 6.4 節 |

- **所有套用路都一樣**：同步點的每個階段、hook 佇列的第 0 步、清空輪的每一輪、當場改（含當場 despawn 一個容器）、`Restore`、Host。
- **`Restore`**：`Relationships::RestoreGiven` 從整個階段一個旗標改成**每一種關係一個**（`namesChildren_` 改成按目標側型別記）：給了那種關係的目標側就照給的放回、不維護；沒給就維護。
- **Host 路**：`World::Insert`／`Remove` 依表分派到每一種關係；`World::Despawn` 的展開含第 6.4 節的兩種動作。
- **當場改**：`ExclusiveWorld` 插入任何一種關係被拒都回 false。
- **開發版檢查**：`RelationshipProblem` 對每一列查兩邊一致；一對一另查「目標側最多一個」。
- **解讀 3（第 2 步；第 5 步改寫）：5b 不承諾跨種的中間狀態。** 實作在 5b 照表的順序一種一種做（一種關係的附掛、一對一的取代、淨差都做完，才換下一種），但條文不把這個先後當成承諾：5b 裡的 hook（淨差的 OnRemove、一對一取代的 OnRemove）與 observer 看到的其他種關係不保證已附掛（DI-KS 30）。修訂 4 原本把「一種處理完才換下一種」寫進 DI-KS 30 當規則，設計審查（should 2）指出它成了沒有守衛的新規則。比過的兩個做法：(A) 改成「不保證」← 採用（不多一條規則，也不鎖住之後 5b 的做法）；(B) 讓 hook 看到的跨種狀態成為承諾：5b 分兩趟（先把每一種的附掛做完，再跑淨差與取代的通知），加跨種的案例守住。**合併前核准時請使用者確認選 (A)。**

### 6.4 目標被刪時（DI-KS 32 一般化；新的「拆開」）

**前提**：Engine 的事——只有套用時知道目標什麼時候不在；作者在 Kernel 外做，要在每個刪除的地方自己掃全部來源（Unity 的做法）。

despawn 階段處理一個實體 E 時（E 的全部 OnRemove → 全部銷毀 → 移出存活集合，P11 不變）：

1. **先展開 `Despawn`**（照 Bevy：`on_despawn` 先於 `on_discard`，`world_mut.rs:1737-1784`）：依表的順序，E 身上每一種 `Despawn` 關係的目標側，來源照 KR 的規則接在後面一起刪（深度優先前序、不經 hook 輪、不受上限）。每個被連帶刪的實體自己也照這一套（它的子樹、它的 `Detach`）處理完，才輪到下一個。
2. **再處理 `Detach`**（新，預設）：E 的子樹處理完之後，依表的順序，E 身上每一種 `Detach` 關係的目標側，每個來源依目標側的順序：那一格來源的 OnRemove（讀得到自己的值；目標已不在），然後拿掉那一格。不經 hook 輪。
3. **不由動作處理的來源**（兩種動作都是）：
   - 已不活著的（例：第 1 步已被連帶刪掉——它被刪時的 OnRemove 讀得到完整的實體，B3）；
   - 本階段有那一格來源的拿掉或覆寫紀錄的（KR Q3；同一個目標再插入不算，R-1）；
   - **本階段有自己的 despawn 紀錄的**：留給它自己的 despawn（KR 在 `Restore` 的分支已是如此，`World.cpp:904-908`）。不這樣做，同一件事會依 EntityId 大小分成兩種通知（S1）。在它自己被刪之前，它的來源格指著已刪的實體（DI-KS 30 的新例外，第 8.1 節）。
   - （修訂 4 補、修訂 5 改寫）**和修訂 3 核准字面的差**：修訂 3 的這一點寫「兩種動作都是」，也就是兩種動作都跳過本階段有自己 despawn 紀錄的來源；實作只對 `Detach` 跳過，`Despawn` 關係裡這種來源照 KR 在連帶展開時一起刪（深度優先前序，在它在目標的子樹裡的位置）。理由：照字面在 `Despawn` 也跳過，會改 `ChildOf` 的刪除順序——例：父 10、子依附掛先後 [30, 20]、只有 30 本階段自己有 despawn 紀錄，KR 的 OnRemove 先後是 rm:10 rm:30 rm:20，照字面會變成 rm:10 rm:20 rm:30——和第 6.7 節「行為不變」、P4 衝突；而連帶刪時它讀得到完整的實體、通知和它自己 despawn 時相同，不會產生 S1 要避免的「依 EntityId 分成兩種通知」。守衛：`[krg-linked-own-despawn]`（上面那個例子）與突變 `krg-linked-skips-own-despawn`（在 `Despawn` 的分支加「有自己的 despawn 紀錄就跳過」），第 5 步加；`[krg-source-own-despawn]` 守 `Detach` 的兩份。`Restore` 不展開 `Despawn`，兩種動作都照這一點跳過（同 KR）。**合併前核准時請使用者確認。**
   - （修訂 5，設計審查 should 3）這個跳過只涵蓋**它自己的** despawn 紀錄。一個 `Detach` 關係的來源 S 若被別的根、或同一個根的別的分支的 `Despawn` 關係連帶刪（例：P 有子 X、Y；S 是 Y 的子，同時以 `Detach` 關係指向 X；刪 P），S 是先收到那個 `Detach` 的 OnRemove、還是先被連帶刪（之後就不由 `Detach` 處理），取決於 EntityId 與樹的先後（明寫的 despawn 依 EntityId 升冪、子樹依附掛先後）。決定性不變；Bevy 的 command 也一樣依先後。
4. `Restore` 不展開 `Despawn`（KR 照舊）；`Restore` 刪掉的目標留下的來源，關係在同一步拿掉——不論動作（DI-KS 12 補句 (a) 一般化）。
5. 不加 flecs 的 `Panic`（P6）。

### 6.5 一個目標一個來源（Q1）

**前提**：Engine 的事——同一個同步點兩筆附掛到同一個座位，只有套用時看得到；作者在 System 裡先查「座位空不空」只看得到上一個同步點。

Q1 選 (A)（使用者 2026-11-29：照 Bevy，新的取代舊的）。5b 依 (planPos, recSeq) 附掛；附掛到已有來源的目標時，原來的來源被取代：
- **判準是「那一格是不是本階段新增的」**（在 `added` 裡），不是「是不是本階段附掛的」（B2：本階段從 S0 換到 S 的既有格也會被附掛，但它早就收過 OnAdd）。
- 不是本階段新增的（含本階段換了目標的既有格）→ OnRemove 照跑，然後拿掉。OnRemove 跑的時候目標側仍列著它、新的還沒加上（同 Bevy：先排拿掉舊的、再排加新的，`mod.rs:179-206`），所以不是 DI-KS 30 的例外。
- 本階段新增的（沒被通知過）→ 不跑 hook、拿掉，留一筆 `RejectedRelationship`（新原因 `Displaced`）。
- 和 GYO 既有的「同一格多筆 insert，(planPos, recSeq) 最大的勝」同一種先後（P10）。
- **Host 路**：一次一格，取代舊的；Host 路不跑 hook，舊的那一格直接拿掉並留 `Displaced`（路＝Host）。
- **`Restore`**：給了目標側就照給的放回（給的和來源矛盾時，開發版檢查報出，同 KR）；沒給就維護——依 EntityId 附掛（DI-KS 12 的紀錄順序），所以 EntityId 大的留下；被取代的照上面的判準（`Restore` 的通知照跑），留 `Displaced`（路＝`Restore`）。（修訂 5）「EntityId 大的留下」只在本次 `Restore` 放回的來源之間比；目標側裡原本就有、這次沒放回的來源，照上面的判準被取代。
- **解讀 2（第 2 步）：`Restore` 路只有沒跑 hook 的取代才留 `Displaced`。** 上一點「留 `Displaced`」照字面是每一個被取代的都留；實作照本節第 1 點的判準：被取代的是本次 `Restore` 新增、沒通知過的格 → 不跑 hook、留 `Displaced`；不是新增的 → OnRemove 照跑、不留紀錄（和同步點同一條路、同一個判準）。`Displaced` 的意思是「被取代、而沒有 hook 告訴它」（`RelationshipRejectReason::Displaced` 的註解），Host 路不跑 hook，所以 Host 一律留。`[krg-one-restore]` 照這個讀法判。


### 6.6 不合法的目標（DI-KS 31 一般化）

不變，只是對每一種關係：目標不活著、指向自己 → 不成立、留 `RejectedRelationship`（`relationship` 欄是那種關係的來源元件名）。原因多 `Displaced`（Q1 (A)）。

### 6.7 既有 `ChildOf` 的使用者

- 公開介面不變：`Kernel::ChildOf{parent}`、`Kernel::Children` 的名字與成員、ComponentId 0、1、`HashValue`、`RejectedRelationship` 的欄位與 `relationship == "ChildOf"`。transform、physics_3d、PvP（含 Client 的第一人稱模型）、回滾的整合案**不改程式**。
- 行為不變：KR 的 43 案照舊要過；Q4 (A) 讓 `[kr-kernel-owned]`（R-E4）改成負向編譯樣本（第 9.3 節）。
- `kr-` 34 個與另外 6 個非 `kr-` 突變的 find 會因寫死改查表而要改寫，`expect` 不放寬（第 9.2 節）。
- Registry 指紋不變（Q2 (B)：格式維持 9，既有 golden 不改）。

### 6.8 回滾、權威、決定性、存檔

| 項目 | 怎麼做 | 進不進 snapshot／digest |
|---|---|---|
| World 摘要（DI-KS 27） | 兩側都是一般的欄；目標側的 `HashValue` 由 Kernel 提供（個數＋依序每個編號，同 `Children`）；來源側的 `HashValue` 作者寫（含目標欄與資料欄） | **進**（關係的變更＝兩個欄的變更） |
| 回滾 | 作者要回滾一種關係時，來源與目標側都登記（R-2 前提 8 一般化）；`Restore` 照第 6.3 節 | 登記了就進 snapshot。U4 (a)：`ItemIn` 不回滾，就不登記 |
| 權威 digest | 要當判定資料時 `authority.Mark<ItemIn>()`；值裡有目標的編號，兩端要相同（同 `ChildOf`） | 作者 Mark 了就進。U3 (a) 之後 I1 怎麼 Mark 由 I1 定 |
| 兩端的一致檢查 | 權威的 consistency fingerprint 按名字雜湊判定型別與 System 的存取，**不含關係的動作**；兩端把 `ItemIn` 宣告成不同動作時偵測不到（S8）。不在本批：關係要不要進握手的 hash，等 Q3 定了再看（使用者 2026-11-29，Q2 的理由） | — |
| Registry 指紋 | 不收關係表（Q2 (B)）；兩側照一般元件登記 | 測試的 golden，不改 |
| 存檔與讀檔 | 存來源側；目標側由讀檔時的附掛先後重現（DI-KS 33 一般化）；Host 直接放時先放目標、再放來源（KR 第 5.7 節一般化） | — |
| 決定性 | 先後只取決於 (planPos, recSeq)、EntityId、表的順序（P10）；沒有新的平手 | — |
| `RejectedRelationship` | 和現在一樣不進摘要（診斷不是 World 狀態） | 不進 |

### 6.9 網路複製（KR 的 K8）——Q3

**Q3 選 (B)**：另開 net 批，排在本批與 I1 之間（主會話已排進批次表）。本批只做 Kernel 這一側。

- **現在 net 複製不了任何關係的來源側**：`Replication.hpp:746` 用 `ExclusiveWorld::Modify<T>` 寫收到的值，來源側在那裡編譯期拒（`Params.hpp:1020-1021`）。所以 net 要支援關係，至少要：來源側改走插入（再插入＝換目標或改資料），以及目標還沒到時等（lightyear `PendingChildOf`，`crates/replication/replication/src/hierarchy.rs:44-56`、`:358-376`）。
- **I1 就需要它**：U3 (a) 讓核心 PvP 的射釘槍在 I1 變成 `ItemIn{玩家, 主武器欄}` 的武器實體；Client 要預測開槍（回滾 `Magazine`、`ActiveItem`），得知道哪一把在哪一欄；U4 (a) 定了 Client 照收到的寫、不自己生成。所以 Client 在 I1 就要收到 `ItemIn`。
- Kernel 這一側：目標不在＝不成立＋紀錄（第 6.6 節），本批不改。
- 〔2026-11-30 補記〕net 這一側由 `v8-arch-gyo2-net-relationship` 做（[事前宣告](net-relationship-declaration.zh-Hant.md)、網路頁第 15 節）。

### 6.10 範圍的限界（本批不做）

- 欄位唯一（一格放幾把、能不能雙持）與多對多（同時鎖定多個目標）：遊戲規則，交給遊戲（Q6，P15）。多個鎖定用一個「鎖定」中介實體一個 `Targeting` 做得出來。
- 每個實例不同的處理（lightyear 的 `ControlledBy.lifetime` 把「控制者斷線時怎麼辦」放在每個實例的資料裡，`control.rs:58-59`）：本宣告的動作是每種型別一個；每個實例不同的處理由遊戲在 OnRemove 或 observer 做。
- 指向自己的開關、自訂集合、重排、`Symmetric`／`Acyclic`、連帶複製、只改資料的就地寫：第 4.2 節。
- 走訪的輔助（最外層 holder）：寫在遊戲；兩個以上的 Module 各寫一份時再看。
- 換目標的通知：RC 26 照舊。
- 效能預算：本批沒有點名的預算；#382 U1 的附帶建議（一千個物品實體）與 U4 追加的「N 人同時翻找時每 tick 流量與檢查時間」在 I1／I4 量。RC 27 (c) 照舊。

---

## 7. 每個選項的四件事

| 選項 | 和 Kernel 職責（ECS）的邊界 | 回滾、權威、決定性 | 對既有 `ChildOf` 的影響 | 測試與突變 |
|---|---|---|---|---|
| 關係表＋入口（6.1，Q5） | 職責清單 (14)「關係」已有；從一種擴成作者可宣告的多種 | 摘要格式不變；指紋格式不變（Q2 (B)） | 程式從寫死改查表；公開介面與行為不變 | `[krg-register]`、`[krg-later-round]`、負向樣本 |
| 誰能寫（6.2，Q4） | 同 DI-KS 29 | 同目標再插入寫值，進摘要 | Q4 (A)：`[kr-kernel-owned]` 改負向樣本 | `[krg-same-target-new-data]`、`krg-same-target-keeps-old-data`；Q4 (A) 的負向樣本 |
| 維護一般化（6.3） | 同 DI-KS 30 | 兩側照常進摘要；`Restore` 每種一個旗標 | 不變 | `[krg-two-kinds-one-phase]`、`[krg-restore-per-kind]`、`[krg-hook-queue-phase]`、`[krg-hook-round]`、`[krg-host]`、`[krg-immediate]` |
| 拆開與先後（6.4） | 「兩邊一致」的一部分（不留懸空的來源，flecs `ComponentTraits.md:156` 的保證） | 拆開是一般的元件變更，進摘要；先後依表的順序與 Bevy 的先後 | `ChildOf` 是 `Despawn`；只有一種關係時不變 | `[krg-detach-on-target-despawn]`、`[krg-detach-q3]`、`[krg-mixed-actions]`、`[krg-source-in-two-kinds]`、`[krg-source-own-despawn]` |
| 一對一（6.5，Q1） | 只有 Kernel 看得到同一個同步點的兩筆附掛 | 取代依 (planPos, recSeq)；`Restore` 依 EntityId | 不影響（`ChildOf` 是 `Many`） | `[krg-one-*]` 五案 |
| 網路複製（6.9，Q3） | 不在 Kernel | Q3 (B)：另開 net 批 | net 也才能複製 `ChildOf` | 不在本批 |

---

## 8. Design Invariants 與相關文件的改動（草稿；最終文字在合併前核准時定）

條號：DI-KS 34（KR 保留給關係的那一號）；RC 30（SDL 宣告第 7 節把「DI-KS 41、RC 30 起」留給主會話的 Kernel 卡 `gyo2-kernel-summary-msg`，那一批用了 RC 25、沒用 RC 30；`sdl-declaration.zh-Hant.md:510`）。合併時以當時的 gyo2 再確認。

### 8.1 改寫（交你同意，Architecture Delta）

- **DI-KS 9**：KR 補的「第 5b 步：關係」與「despawn 展開連帶刪除」改成每一種關係；despawn 階段加「`Detach` 的拆開（在 E 的子樹之後）」；5b 加「一對一的取代」。
- **DI-KS 12**：補句的「`Children`」「`ChildOf`」改成每一種關係的兩側；「`RestoreSet` 沒給目標側」改成「沒給那一種關係的目標側」。
- **DI-KS 15**：職責清單 (14) 改成「關係——兩側的形、兩邊一致的維護、目標被刪時的兩種動作、一對一、`ChildOf`／`Children`、`RejectedRelationship`」。
- **DI-KS 29**：作者用 `Registrar::Relationship<R>()` 登記自己的關係（Q5）；「Kernel 內部目前寫死 `ChildOf` …延到開放通用入口的那一批」改成「Kernel 內部一張關係表，`ChildOf` 是 Kernel 登記的一列」；「只定形」只剩指向自己、自訂集合、重排；每一種關係的來源側（含 `ChildOf`）不能當 `InitialValue` 的 Target，編譯期拒（Q4 (A)，取代 R-E4 對 `ChildOf` 的執行期拒）。
- **DI-KS 30**：名詞一般化；OnRemove 的例外加兩種：(5) `Detach` 動作中的來源（目標已不在）；(6) 本階段有自己的 despawn 紀錄、目標先被刪的來源，在它自己被刪之前指著已刪的實體。同目標再插入寫值、目標側不動。
- **DI-KS 31**：名詞一般化；原因加 `Displaced`。
- **DI-KS 32**：改名「目標被刪時」：先展開 `Despawn`、再 `Detach`；三種不由動作處理的來源（第 6.4 節）。
- **DI-KS 33**：名詞一般化（存來源側、目標側的順序由附掛先後重現）。
- **RC 27**：(b) 由本批回答，改寫成「(b) 作者的關係需要 Kernel 認得資料欄的意思（依某個鍵唯一、依欄位排序、只改資料的就地寫）——停下交使用者」。Kernel 不定義關係的內容（P15）；欄位唯一與多對多是遊戲規則（Q6），不是 Kernel 的停止條件。

### 8.2 新條文

- **DI-KS 34 關係的種類。** 每一種關係在型別上宣告目標被刪時的動作——`Detach`（預設：來源的關係在同一步拿掉，OnRemove 照跑）或 `Despawn`（來源一起刪，DI-KS 32）——與每個目標的來源數（`Many`；`One`：Q1）。同一個實體身上有多種關係時，先展開全部 `Despawn`、再處理 `Detach`，各照關係表的順序（照 Bevy）。Kernel 只提供機制、不定義關係的內容：哪些實體之間有關係、資料欄的意思、放置規則由作者定；`ChildOf` 是 Kernel 內建的一種，作者的關係用同一個入口宣告（P15）。守衛：`krg-` 的案例與突變。
- **RC 30 關係的種類不夠**：兩個以上的產品或 Module 為了同一件事在 Kernel 外補關係的維護（例：自己掃來源做「目標被刪時改指目標的目標」；欄位唯一、多對多這類遊戲規則不算，Q6），或點名的 Feature 需要 `Panic` 式的拒刪——停下交使用者「加一種動作／來源數」或「修還是重建」。

### 8.3 其他文件

| 文件 | 改什麼 |
|---|---|
| ★ `rollback.zh-Hant.md` R-2 前提 8 | 「`ChildOf` 與 `Children`」改成「每一種關係的來源與目標側」 |
| ★ `restore-entry-declaration.zh-Hant.md` C-10 | 直接放的「維護 `Children`、連帶刪除、拒絕不合法的 `ChildOf`」改成每一種關係（含拆開、一對一） |
| `system-contract-page.zh-Hant.md` | 「父子與關係」一節加作者關係的寫法（`ItemIn` 的例子、兩種動作與先後、一對一、同目標再插入改資料、「先搬再刪容器」的寫法） |
| `kernel-app-boundary-declaration.zh-Hant.md` | Kernel 職責清單的「關係」照 DI-KS 15 |

---

## 9. 測試、突變、判定的變更

### 9.1 案例（`tests/common/kernel/RelationshipTests.cpp` 追加，標記 `[krg-…]`；KR 的 `[kr-…]` 不改，Q4 (A) 的那一案除外）

測試用的關係照第 1 節的場景取名，只在測試裡。

| 標記 | 案例 | 判定 |
|---|---|---|
| `[krg-register]` | 登記兩種作者的關係＋`ChildOf` | ComponentId 依登記順序；關係表依登記順序（`ChildOf` 第 0 列） |
| `[krg-later-round]` | 之後一輪登記一種新關係，World 接上 | 新關係照常維護；既有關係不受影響 |
| `[krg-item-in-container]` | 生成三件 `ItemIn{背包, slot}` | `HeldItems` 依附掛先後 |
| `[krg-same-target-new-data]` | `ItemIn{A, 3}` 再插入 `ItemIn{A, 7}` | `slot` 是 7；`Changed<ItemIn>` true；`HeldItems` 不動、順序不動、stamp 不動 |
| `[krg-move-container]` | 物品從 A 搬到 B | A 少、B 多（排最後）；A 空了沒有那一格 |
| `[krg-detach-on-target-despawn]` | 刪背包 | 物品活著、沒有 `ItemIn`；每件的 OnRemove 各一次、讀得到自己的值；`Remove<ItemIn>` observer 各一次 |
| `[krg-lock-released]` | `Targeting{T}` 後刪 T | 鎖定方活著、沒有 `Targeting` |
| `[krg-source-despawn]` | 刪鎖定方 | T 的 `TargetedBy` 少一個；空了拿掉 |
| `[krg-team-reverse]` | 三人入隊、一人離隊、隊伍解散 | `Members` 依附掛先後；解散後三人都沒有 `MemberOf` |
| `[krg-detach-q3]` | 同一個 System：把物品搬到 B、刪 A | 物品在 B；**`ItemIn` 沒有 OnRemove、沒有 OnAdd**（不是先拆再裝） |
| `[krg-mixed-actions]` | E 同時是 `ChildOf` 的父與 `ItemIn` 的 holder；刪 E | 子被刪；物品留下、沒有 `ItemIn`；OnRemove 先後：E 的全部 → 子（含子樹） → 物品的 `ItemIn`（Bevy 的先後） |
| `[krg-source-in-two-kinds]` | X 是 E 的 `ChildOf` 子、同時 `ItemIn{E}`；刪 E | X 被刪；X 被刪時的 OnRemove 讀得到 `ItemIn`；之後沒有 X 的 `ItemIn` 單獨的 OnRemove |
| `[krg-source-own-despawn]` | 同一階段刪背包 A 與物品 X（X 的 EntityId 比 A 小、比 A 大各一份） | 兩份的通知相同：X 只有自己 despawn 的那一組 OnRemove、讀得到 `ItemIn` |
| `[krg-two-kinds-one-phase]` | 同一階段兩種關係各附掛、各拆開 | 各自一致；先後依表的順序 |
| `[krg-dead-target]`、`[krg-self]` | 作者的關係指向已刪的實體、指向自己 | 不成立；`RejectedRelationship.relationship` 是那種關係的名字 |
| `[krg-hook-queue-phase]`、`[krg-hook-round]` | hook 記的 `ItemIn` 在下一個同步點的第 0 步、在清空輪套用 | 那一階段（輪）之後一致 |
| `[krg-immediate]` | `ExclusiveWorld` 當場插入（合法、被拒）；當場 despawn 一個容器 | 一致；被拒回 false；容器裡的物品照第 6.4 節 |
| `[krg-host]` | Host 的 `Insert<ItemIn>`、`Despawn(背包)` | 一致；物品留下；不跑 hook |
| `[krg-restore-per-kind]` | `RestoreSet` 給 `Children`、不給 `HeldItems` | `Children` 照給的；`HeldItems` 照維護 |
| `[krg-restore-target-gone]` | `Restore` 刪了背包 | 物品沒有 `ItemIn`（不論動作） |
| `[krg-load]` | 照存檔的來源先後放回（Host 先放 holder 再放物品；同一階段生成） | `HeldItems` 的內容與順序和存檔前相同 |
| `[krg-one-replace]` | 座位 S 有乘客 P1；P2 插入 `SeatedIn{S}` | 〔Q1 (A)〕P1 的 OnRemove 一次、那時 `Occupant`＝{P1}；之後 P1 沒有 `SeatedIn`、`Occupant`＝{P2} |
| `[krg-one-same-phase]` | 同一階段兩個新乘客先後插入 `SeatedIn{S}` | 〔Q1 (A)〕後者坐下；前者沒有 `SeatedIn`、沒有 OnAdd／OnRemove、一筆 `Displaced` |
| `[krg-one-repointed-displaced]` | P1 原本坐 S0，本階段換到 S；同階段 P2 也插 S、序較大 | 〔Q1 (A)〕P1 的 OnRemove 一次、沒有 `SeatedIn`；S0 的 `Occupant` 拿掉 |
| `[krg-one-host]`、`[krg-one-restore]` | Host 路取代；`Restore` 沒給 `Occupant`、兩筆指同一個座位 | Host：舊的拿掉、`Displaced`（路 Host）；`Restore`：EntityId 大的留下、`Displaced`（路 `Restore`） |
| `[krg-summary]` | 同一組操作兩個 World | 摘要相同 |
| `[krg-structure-check]` | 存取驗證打開，`Restore` 給了矛盾的 `ItemIn`／`HeldItems`；一對一的目標側給兩個 | `StructureProblem` 報出 |

負向編譯樣本：KR 的清單逐條對 `ItemIn`／`HeldItems` 各加一個；「只用 `Component<ItemIn>()` 登記」；Q4 (A)：`InitialValue<ItemIn, …>` 與 `InitialValue<ChildOf, …>`。

回滾 Module 的整合案（`tests/common/rollback/`）：預測期間搬物品、刪背包後回滾，兩側都登記時 R-2 等價。

**實作結果（修訂 4，第 3 步）**：

| 標記 | 案例 | 判定 | 為什麼加 |
|---|---|---|---|
| `[krg-author-despawn]`（表外） | 作者宣告 `OnTargetDespawn::Despawn` 的關係（測試用 `MountedOn`／`Mounts`）；刪目標 | 來源一起刪 | 第 3 步第一輪 `krg-despawn-as-detach` 的 find 原本放在 `Registrar::RegisterRelationship`（作者的登記路）而存活：上表沒有「作者自己宣告 `Despawn`」的案例。主會話決定留：守 DI-KS 34 寫明的契約（作者能宣告 `Despawn`），不是防誤用 |
| `[krg-rollback-items]` | `tests/common/rollback/StrategyTests.cpp`：`ItemIn`／`HeldItems` 兩側都登記回滾；預測期間搬物品、刪背包，回滾重跑 | 摘要＝直跑（R-2 等價） | 上一段的整合案。第一版不登記 `ItemIn`／`HeldItems` 也會過，改寫到登記與否分得出（敏感度探測：證據 `step3-rollback-probe.txt`） |
| `[krg-linked-own-despawn]`（修訂 5） | 父 10、子依附掛先後 [30, 20]、只有 30 本階段自己有 despawn 紀錄；刪 10 | OnRemove 先後 rm:10 rm:30 rm:20（KR 的深度優先前序） | 設計審查 should 1：第 6.4 節第 3 點只對 `Detach` 跳過，`Despawn` 側沒有案例 |

上表 28 個 TEST_CASE（標記 31 個）全部寫成；`RelationshipTests.cpp` 共追加 29 個 TEST_CASE。`gyo_kernel_tests` 492 案／3598 斷言全過；`gyo_rollback_tests` 69 案／1028 斷言全過。

### 9.2 突變（`mutations.json`，前綴 `krg-`；D184：只跑相關的與新加的）

| id | 改什麼 | 預期失敗 | 守的 |
|---|---|---|---|
| `krg-detach-kept` | 目標被刪時 `Detach` 的來源不拿掉 | `[krg-detach-on-target-despawn]` | DI-KS 34 |
| `krg-detach-as-despawn` | `Detach` 當成 `Despawn` | `[krg-detach-on-target-despawn]`、`[krg-lock-released]` | DI-KS 34 |
| `krg-despawn-as-detach` | `Despawn` 當成 `Detach` | `[kr-linked]` | DI-KS 32、34 |
| `krg-detach-no-onremove` | 拆開時不跑 OnRemove | `[krg-detach-on-target-despawn]` | DI-KS 34 |
| `krg-detach-ignores-q3` | 拆開不看本階段的紀錄 | `[krg-detach-q3]`（多一次 OnRemove／OnAdd） | DI-KS 32 |
| `krg-detach-before-linked` | 先 `Detach` 再展開 `Despawn` | `[krg-mixed-actions]`、`[krg-source-in-two-kinds]` | DI-KS 34 |
| `krg-own-despawn-ignored` | 拆開不跳過本階段自己有 despawn 紀錄的來源 | `[krg-source-own-despawn]`（X 比 A 大的那一份） | DI-KS 32 |
| `krg-table-first-only` | 套用步驟只處理表的第 0 列 | `[krg-item-in-container]` | DI-KS 30 |
| `krg-same-target-keeps-old-data` | 同目標再插入不寫值 | `[krg-same-target-new-data]` | DI-KS 30 |
| `krg-restore-flag-shared` | `RestoreGiven` 回到整個階段一個旗標 | `[krg-restore-per-kind]` | DI-KS 12、33 |
| `krg-restore-keeps-dangling` | `Restore` 不拿掉指向被刪目標的作者關係 | `[krg-restore-target-gone]` | DI-KS 12 |
| `krg-host-childof-only` | Host 路只處理 `ChildOf` | `[krg-host]` | DI-KS 30 |
| `krg-hook-path-childof-only` | hook 佇列的階段只處理 `ChildOf` | `[krg-hook-queue-phase]` | DI-KS 30 |
| `krg-one-keeps-both` | 一對一不取代 | `[krg-one-replace]` | DI-KS 34 |
| `krg-one-first-wins` | 同一階段先附掛的勝 | `[krg-one-same-phase]` | DI-KS 34〔Q1 (A)〕 |
| `krg-one-displaced-silent` | 取代本階段新增的格時不留紀錄 | `[krg-one-same-phase]` | DI-KS 31 |
| `krg-one-repointed-silent` | 判準用「本階段附掛」 | `[krg-one-repointed-displaced]` | DI-KS 30〔B2〕 |
| `krg-structure-childof-only` | `RelationshipProblem` 只查 `ChildOf` | `[krg-structure-check]` | DI-KS 30 |
| `krg-author-despawn-as-detach`（修訂 4 加） | 作者宣告的 `Despawn` 當成 `Detach`（find 在 `Registrar::RegisterRelationship`） | `[krg-author-despawn]` | DI-KS 34 |
| `krg-linked-skips-own-despawn`（修訂 5 加） | `Despawn` 的連帶展開跳過本階段有自己 despawn 紀錄的來源 | `[krg-linked-own-despawn]` | DI-KS 32 |

（修訂 4）`krg-despawn-as-detach` 的 find 落在 Kernel 登記 `ChildOf` 的那一列（`Registry.cpp` 的 `AddKernelRegistrations`，`data.relationships.push_back(RelationshipRecord{childOf, children, ChildOf::kRelationship, …})`）：`ChildOf` 不經作者的登記路，第一輪放在 `Registrar::RegisterRelationship` 時存活，改到這裡後 killed（`[kr-linked]` 等）。原來的位置改由 `krg-author-despawn-as-detach` 守。結果：19 條 19／19 killed（證據 `step3-mutants-krg.log`）。（修訂 5）第 5 步把兩處建列合成一個函式 `AddRelationship`（`Registry.cpp`）：`krg-despawn-as-detach` 的 find 改到 `AddKernelRegistrations` 呼叫它時傳的 `ChildOf::kRelationship`，`krg-author-despawn-as-detach` 改到 `Registrar::RegisterRelationship` 呼叫它的那一行；`expect` 不變。第 5 步之後 `krg-` 20 條 20／20 killed（含 `krg-linked-skips-own-despawn`），第 2 步那 64 條重跑 64／64（kernel 62、orchestration 1、rollback 1；它們的 find 第 5 步都沒有改到）。

不立的：`[krg-remove-same-target]`（修訂 0）拿掉——照 R-1 與「同目標當換目標」兩條路的最終狀態相同（沒有 `ItemIn`、一次 OnRemove、一筆紀錄），只差 OnRemove 的時點，案例分不出來（S3）。

既有突變的 find 改寫（`expect` 不改；第 0 步記基準，改寫後重跑，killed 數不少於基準）：`kr-` 34 個；`td-adv-despawn-all-entities-onremove-before-any-destroy`、`td-adv-despawn-onremove-component-major-across-entities`、`we-j32-spawn-before-despawn`（despawn 迴圈與 `rewired`）；`ks-restore-new-stamp`、`ks-restore-record-by-record`、`ks-restore-derives-initial-values`（`namesChildren_`／`RestoreGiven`）。清單是 365fcae2 上掃 find 的結果（檢查報告 S5），第 0 步再掃一次。

（修訂 4，實作結果）第 0 步再掃（find 落在關係程式的區段、或含關係的字）多出 24 條，含 rollback 清單的 `rb-restore-derives-initial-values`、orchestration 清單的 `re-spawn-cells-no-onadd`（證據 `step0-baseline.md` 第 3 節、`find-scan.json`）。合計 64 條（kernel 62、orchestration 1、rollback 1）；基準 64／64 killed。第 2 步改寫 find（必要時 replace）37 條（kernel 36、rollback 1），其餘 27 條不用改；`expect` 0 條改動。改寫後 64／64 killed，第 3 步之後重跑仍 64／64。

### 9.3 判定的變更（AGENTS §14.4；要你同意）

| 判定 | 位置 | 為什麼 |
|---|---|---|
| `[kr-kernel-owned]`（R-E4） | `RelationshipTests.cpp:1052-1060` | Q4 (A)：改成負向編譯樣本 |

Q2 選 (B)，修訂 1 列的指紋判定（J-18、J-20、J-54、初始值的指紋寫死值、J-55 的版本、突變 `rs-iv-registry-version-1`）都不改，移到下面的「預期不變」。

1. **守的性質**：`ChildOf` 不能當初始值的目標（Q4 (A)）。
2. **緩的面**：沒有（R-E4 的執行期拒絕變成編譯期拒絕，拒得更早）。
3. **締的面**：作者的關係也不能當初始值的目標。
4. 由同一批判定繼續守。
5. 根據：負向編譯樣本在三平台 L1 以自己的標記失敗；§14.4 的驗證者（Opus／high，另一個 Agent）用實際輸出確認 1～5。

**預期不變**（變了就停下回報）：J-32 World 摘要 golden（`WorldTests.cpp:519`）；Registry 指紋 golden 與格式 9（`RegistryTests.cpp:41`、`:64`、`:65`；`SchedulerTests.cpp:138`、`:140`、`:142`、`:175`；`HookFlushTests.cpp:541`、`:935`；`InitialValueTests.cpp:610`、`:656`；`SpawnRejectTests.cpp:812`；突變 `rs-iv-registry-version-1`，`mutations.json:1539`）；ComponentId 0、1；`[kr-…]` 其餘全部的期待值。

### 9.4 受け入れ判定

- `kernel.*` 全過；新案例全過；上表突變全部 killed；改寫 find 的既有突變 killed 數不少於基準；負向樣本各以自己的標記失敗。
- transform、physics_3d、rollback、`object_fps_pvp.*` 不改程式、全過。
- L1 三平台通過（draft PR 手動 dispatch）。
- 權威 A/B（第 10 節）。
- 判定不看計時。

---

## 10. 權威 A/B

照 arena 規則拆出（#379）第 6.1 節的方法：主 checkout `build/evidence/gyo2-mode-config/ab.py`（`gyo_object_fps_pvp_core_script --report --check`）。

| 項目 | 方法 | 判定 |
|---|---|---|
| 權威 digest | base＝`origin/gyo2`（實作開始時的那個 commit，寫進 dev_log），head＝本批；同一台 macOS 建兩次、跑同一支腳本，逐位元組比 | **完全相同** |
| report（net 的協議雜湊與登記） | 同一支程式的 `report` 行（`tests/object_fps_pvp/script/CorePvpScript.cpp:503-516`；是 net 的登記，不含 Kernel 的 Registry 指紋） | **完全相同** |
| Linux | 同上，在 Linux 主機 | 完全相同。建議做（上段）；使用者說主機可用時跑，沒跑寫未跑 |

**證明的範圍**：核心 PvP 的 Match 不生成 `ChildOf`（只有 `Walls` 用 `Without<ChildOf>` 篩），也不登記作者的關係，所以 A/B 證明的是「沒改到的路沒退步」，不是新程式的對錯；新程式由第 9 節的案例與突變證明。PvP Client 的第一人稱模型用 `ChildOf`（`ClientWorld.cpp:970-988`），由 `ClientTests.cpp:1107`、`:1153` 守；核心腳本**走不到**那一段（第 0 步，靜態確定）：`gyo_object_fps_pvp_core_script` 只連 world 函式庫（`tests/object_fps_pvp/CMakeLists.txt:67-69`），`AddViewmodel` 在 client 函式庫的 `src/client/ClientWorld.cpp`。U3 (a) 讓 digest 組成改變的是 I1，不是本批。

證據放主 checkout `build/evidence/gyo2-kernel-relationship-general/`。

**結果（修訂 4，第 4 步）**：base＝`7abf3a47`（實作開始時的 `origin/gyo2` 合併點）、head＝`cf20d2de`（第 3 步，程式的最後一個 commit；第 4 步只改文件），同一台 macOS x86_64、同一支 `gyo_object_fps_pvp_core_script --report --check`。digest（非 `report` 行 6305 行）SHA-256 兩邊都是 `ec15d00e…a330d`，report（82 行）兩邊都是 `10de2ab4…2569`，全部輸出（6387 行）兩邊都是 `722a7497…3d9b`：**逐位元組相同**。兩邊各自重跑一次也相同。Linux：未跑。

**結果（修訂 5，第 5 步）**：head＝`78f805e5`（第 5 步的程式 commit），同一個方法和 base `7abf3a47` 比：全部輸出（6387 行）、digest（6305 行）、report（82 行）三個檔逐位元組相同（SHA-256 和 base 相同），head 自己重跑一次也相同（證據 `ab-head-78f805e5*.txt`、`step5-fix-report.md`）。Linux：未跑。

**結果（合併 origin/gyo2 34e954e8 之後）**：這次合併帶進核心 PvP 的程式變更（`PvpWorld.cpp` 等，不碰關係），所以 base 改成 `34e954e8`、head＝`63be76d1`（本分支的合併點），用 `build/evidence/gyo2-mode-config/ab.py` 在同一台 macOS 建兩邊、跑同一支腳本：digest 6305 行相同、report 沒有差（`DIGESTS IDENTICAL`），全部輸出（6398 行）`cmp` 逐位元組相同，SHA-256 兩邊都是 `7a6455a4…c043`（證據 `ab2-34e954e8-vs-63be76d1/`）。執行加了逾時（Python 包裝器，逾時殺掉整個行程群組），跑完確認沒有殘留的行程。Linux：未跑。

---

## 11. 子批、模型與檔位

上段（`agents/navigator.md`）：Kernel 的公開介面、Design Invariants。

```text
krg  kernel-relationship-general
├─ 第 0 步  跟上 gyo2、基準建置與測試、既有突變基準（kr- 與六個）、
│           指紋 golden 不變的確認、核心腳本有沒有走到 Client 的 ChildOf       ｜Opus／medium
├─ 第 1 步  型別上的宣告（Q5）、RelationshipTarget<R>、Relationship<R>() 登記、
│           關係表（ChildOf＝第 0 列）、之後一輪登記、編譯期擋一般化（Q4）、
│           負向樣本                                                           ｜Opus／high
├─ 第 2 步  套用步驟查表（各套用路）、同目標再插入寫值、Detach 與先後、
│           一對一（Q1）、Restore 每種一個旗標、Host、當場改、
│           RelationshipProblem；既有突變的 find 改寫                         ｜Opus／high
├─ 第 3 步  krg- 案例與突變（逐條確認案例殺得掉它的突變）、回滾整合案        ｜Opus／high
├─ 第 4 步  條文與文件、權威 A/B、dev_log                                     ｜Opus／medium
└─ 第 5 步  設計審查＋純粹 Code Review → 合併前核准頁                          ｜Opus／high、Fable／high
```

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 宣告的敵對式檢查 | Opus／high，脈絡分離（已做，修訂 0） | 使用者 2026-11-29 |
| 實作者 | Opus／high | 上段不用小模型；決定性的邏輯照使用者 11-19 用 high，碰到停止條件停下 |
| 審查者（code review） | Opus／high | navigator |
| 純粹 Code Review | Fable／high（不夠用時 Opus，報告寫明） | navigator |
| §14.4 驗證者 | Opus／high | 第 9.3 節 |

第 3 步從修訂 0 的 medium 改 high：檢查指出這些案例要精準設計才殺得掉突變（N9、S3、S4）。

---

## 12. 要使用者定的，與本卡自己判的

### 12.1 要使用者定的

**Q1 一個目標只能一個來源（一對一）——只有 Bevy 有。** **已定：(A)**（使用者 2026-11-29，side chat：「嗯，照建議」；理由：照宣告的建議，和 insert「後寫的勝」同一種先後。gyo2 HANDOFF `v8-arch-gyo2-kernel-relationship-q1`）

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| **(A) 進 Kernel，新的取代舊的（建議；已選）** | 5b 依 (planPos, recSeq) 附掛；舊的不是本階段新增的跑 OnRemove，是本階段新增的留 `Displaced`；Host、`Restore` 同一條規則 | 照 Bevy；和 GYO「同一格多筆 insert 最大的勝」同一種先後。座位的搶位由遊戲先查空不空，同一個同步點的競爭由 Kernel 保證只剩一個。代價：5b 多一種處理、7 案 4 突變 | Bevy `mod.rs:66-79`、`:179-206`；`relationship_source_collection.rs:390-396`；第 6.5 節 |
| (B) 進 Kernel，有人時拒絕新的 | 附掛到有人的目標 → 新的不成立、`TargetTaken`；換目標的既有格當成拿掉 | 「座位有人就坐不下」直覺；但偏離 Bevy，同階段是「先附掛的勝」，和 insert 的「後寫的勝」相反 | DI-KS 31（修訂 2 拿掉了 (B) 的細節） |
| (C) 不進，遊戲自己保證 | 座位寫成 `SeatedIn{vehicle, seat}`，座位唯一由遊戲判（同 Q6 (a)） | 本批小一點；遊戲在 Kernel 外只看得到上一個同步點，同一個同步點兩筆時要自己在一個 System 裡排隊 | 第 5 節「載具座位」 |

**Q2 Registry 指紋收不收關係表。** **已定：(B) 不收**（使用者 2026-11-29，side chat；修訂 1 建議 (A)。gyo2 HANDOFF `v8-arch-gyo2-kernel-relationship-q2`）

使用者的原話：「我說說我的想法，這個東西是外部測試用的話，保存位置就應該和Engine 機制無關，如果什麼都要往Engine裡面塞，就會誕生一堆奇怪的只。如果是那種注入的測試點，其實加也可以，但是必須寫明，同時用Log帶出來，出口入口都是同樣的路徑，不要額外在Engine上開洞。」

理由（主會話轉來）：`RegistryFingerprint()` 在正式程式裡沒有人讀，只有測試的 golden 讀（第 3 節）。Bevy 的 bevy_ecs 和 flecs 都沒有整個 Registry 的 hash；Unity Entities 只有每個型別的 StableTypeHash（讀存檔用）。這類 hash 在網路層的握手——bevy_replicon 的 ProtocolHash（`client.rs:246`、`server.rs:270`）、Unity Netcode `GhostCollectionSystem.cs:139-147`——相當於 GYO 權威 Module 的 consistency fingerprint。照使用者的判準，只給外部測試用的東西不放進 Engine 機制。關係要不要進握手的 hash，等 Q3 定了再看。

不在本批（主會話另排）：現有的 `RegistryFingerprint()` 要不要移出 Engine（測試自己從 Registry 的公開資訊算，或做成寫明的測試點、用 Log 帶出、出入口同一路徑）。

比過的選項（修訂 1 的表）：

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| (A) 收 | 每列：來源與目標的 ComponentId、動作、來源數 | 照「Registry 指紋收改變行為的宣告」的先例（初始值宣告在格式 2 加入、hook、observer 都在內）。代價：第 9.3 節的 golden 改一次。**注意**：正式程式裡沒有人讀這個指紋，兩端的一致檢查不靠它（第 6.8 節） | `Fingerprint.cpp:13-27`、`:73-74`；第 3 節「Registry 指紋的讀者」 |
| **(B) 不收（已選）** | 動作在型別上，同一份程式碼就相同 | golden 不改；「同一型別、兩次建置動作不同」在測試裡也看不出來 | — |
| (C) (A)，並另開權威批把動作收進 consistency fingerprint | (A)＋兩端握手時比得出來 | 兩端宣告不同時偵測得到；是權威 Module 的範圍，不在本批（另開卡） | `ServerAuthorityStrategy.cpp:287` 起；`NetModule.cpp:296` |

**Q3 網路複製關係（K8）什麼時候做。** **已定：(B)**（使用者 2026-11-29，side chat：「這個照推薦。」；理由：U3 定了釘槍也是武器實體，U4 讓 Client 在 I1 就要收到 `ItemIn`，先把關係同步獨立成一批，I1 就不用夾帶 net 的改動。gyo2 HANDOFF 566eb113 `v8-arch-gyo2-kernel-relationship-q3`）

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| (A) 另開 net 批，I1 宣告時判前後 | 本批只定 Kernel 這一側 | 本批範圍清楚；但 U3 (a)＋U4 (a) 已經定了 Client 在 I1 就要收到 `ItemIn`，「I1 可能不需要」的前提不成立了 | 第 6.9 節 |
| **(B) 另開 net 批，排在本批與 I1 之間（建議；已選）** | net：來源側改走插入、目標晚到時等（照 lightyear `PendingChildOf`）；可以和本批的第 3～5 步並行寫宣告 | Kernel 與 net 各一批、各自上段審查；I1 晚一批開工 | `Replication.hpp:746`、`Params.hpp:1020-1021`；lightyear `hierarchy.rs:44-56`、`:358-376` |
| (C) 併進本批 | 本批同時改 `engine/modules/net` | 一次到位；但跨 Kernel 與 net 兩個部件、wire 可能動，上段的範圍與審查變大 | 同上 |

**Q4 作者的關係（與 `ChildOf`）能不能當 `InitialValue` 的目標。** **已定：(A)**（使用者 2026-11-29，side chat：先問「別家如何做的？」，對照後「照推薦。」。gyo2 HANDOFF 566eb113 `v8-arch-gyo2-kernel-relationship-q4`）

對照（主會話轉來）：「生成時自動帶一個有意義的目標」三家都沒有。Bevy 的 required components 自動帶上的關係只能是 `Default`／`FromWorld` 的值，`ChildOf` 的 `FromWorld` 是 `Entity::PLACEHOLDER`（`crates/bevy_ecs/src/hierarchy.rs:121-125`）；flecs 的 `With` trait 只沿用既有關係的目標，不憑空帶一個目標；Unity Entities 沒有對應的功能。持有者要到 spawn 當下才知道；選 (B) 會讓同步點變成迴圈。

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| **(A) 編譯期拒（建議；已選）** | 來源側當 `InitialValue<Target, …>` 的 Target 時 `static_assert`；`ChildOf` 也一樣（原本是執行期的 R-E4） | 守 DI-KS 30（契約，不是防誤用）；一條規則管全部關係。代價：`[kr-kernel-owned]` 改成負向編譯樣本（第 9.3 節） | `Registry.hpp:362-363`；`World.cpp:1108`（5b）在 `:1150`（5a）之前；KR 第 5.2 節 |
| (B) 准，5a 之後再對 5a 放進的來源格跑一次 5b | 改 DI-KS 9 的步驟順序：5a 的每一輪之後補附掛 | 接近 Bevy（required components 的插入照跑關係的 hook）；但 5a 與 5b 互相觸發（從目標側推的初始值），步驟要變成迴圈，DI-KS 9 改動大 | DI-KS 9；KR 第 5.3 節「為什麼 5b 在 5a 之前」 |
| (C) 作者的關係執行期拒（R-E4 一般化） | 登記時查「Target 是關係的來源」→ R-E4 | `[kr-kernel-owned]` 不改；但同一件事在型別層能判卻放到執行期，和第 6.2 節其他入口的擋不一致 | `RelationshipTests.cpp:1052-1060` |

**Q5 入口的形：改 KR 定的 `RelationshipOptions`。** **已定：(A)**（使用者 2026-11-29，side chat：「照推薦。」；覆蓋 KR（11-23 核准）的 `RelationshipOptions` 執行期形，使用者知情並同意。理由：Q4 的編譯期拒要在型別層就知道這是關係的來源側；選 (B) 型別上還得另加標記，兩邊都要寫。gyo2 HANDOFF 566eb113 `v8-arch-gyo2-kernel-relationship-q5`）

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| **(A) 型別上宣告（建議；已選）** | 動作、來源數、目標欄、名字都在型別上；`Registrar::Relationship<R>()` 不帶選項 | 照 Bevy 的 derive；第 6.2 節的編譯期擋要在型別層知道「這是來源側」，選項放執行期就判斷不了；同一型別不會在兩份 Registry 有兩種意思 | Bevy `mod.rs:127`、`:278`；第 6.1 節 |
| (B) 照 KR：`Relationship<R>(RelationshipOptions)` 帶執行期選項，型別上只標「是來源側／目標側」 | 動作與來源數在登記時給 | 和 KR 定的形相同；同一型別可在不同 Registry 選不同動作（Q2 選 (B)，指紋看不出）；型別上仍要一個標記才擋得住 | `kernel-relationship-declaration.zh-Hant.md:108` |

**Q6 不進 Kernel 的兩件（只有一家有、或兩家都沒有）。** **已定：(a)、(b) 都交給遊戲，不進 Kernel**（使用者 2026-11-29，side chat：「等等，這2個東西不都是應該交給遊戲層也就是作者來做的呀。主武器只能防一把或者雙持，都是遊戲裡的邏輯。多個鎖定也是，和引擎沒有關係吧。」；理由：一格放幾把、能不能雙持是遊戲規則；鎖定多個目標，作者用中介實體就做得出來。gyo2 HANDOFF 566eb113 `v8-arch-gyo2-kernel-relationship-q6`）

| | 機制 | 取捨 | 證據 |
|---|---|---|---|
| **(a) 欄位唯一（holder＋slot 只放一件）交給遊戲（建議：交給遊戲；已選）** | 遊戲的放置 System 在 Match 上判（它是權威，同一個 System 依序放） | 兩家都沒有；Kernel 要做就得認得資料欄的意思（RC 27 (b)）。膠水：遊戲一個放置規則 System（I2／I4 本來就要寫「放得下嗎」） | 第 5 節「兩種讀法」；#382 第 3.4 節、U5 |
| **(b) 多對多不進（建議：不進；已選）** | 一個實體一種關係只指一個目標 | 只有 flecs；GYO 一個實體一型別一個元件，要做得改儲存成 pair id（推翻 Kernel 的儲存）。膠水：同時鎖定多個目標＝一個「鎖定」中介實體一個 `Targeting`；同時在隊伍與小隊＝兩種關係型別。之後要開＝改儲存，代價大 | flecs `ComponentTraits.md:806-807`（不加 `Exclusive` 就可多個） |


**動工前核准時一起同意的**（使用者本人在主會話確認）：第 8.1 節的條文改寫（DI-KS 9、12、15、29～33、RC 27）與新條文（DI-KS 34、RC 30）；★ R-2 前提 8 與 C-10；第 9.3 節的判定變更（Q2 (B) 之後只剩 Q4 (A) 的 `[kr-kernel-owned]` 改成負向編譯樣本）。

### 12.2 本卡照 Bevy 原始碼、命名規範、職責清單自己判的（有異議再改）

1. 兩家都有的四項進 Kernel：Exclusive（天生）、反查（存起來的目標側，KR 已定的形）、目標被刪時拆開／一起刪、帶資料（第 4.2 節）。
2. 「拆開」是預設（兩家的預設）；名字 `Detach`／`Despawn`（避開和 `Commands::Remove`、`Remove<T>` observer 同名）。
3. 多種關係被刪時：先展開 `Despawn`、再 `Detach`（照 Bevy，flecs 不規定）；本階段自己有 despawn 紀錄的來源留給自己的 despawn（照 KR 在 `Restore` 的先例）。
4. 一對一被取代時「跑不跑 OnRemove」看那一格是不是本階段新增的（同 DI-KS 31 的覆寫）。
5. 不進：`Panic`（P6）、自訂集合、`Symmetric`／`Acyclic`／`OneOf`、連帶複製、只改資料的就地寫（第 4.2 節）。
6. 指向自己的開關不在本批（物理批要時加）。
7. 目標側用 Kernel 的樣板 `RelationshipTarget<R>`，作者用別名取名字；`Children` 照舊。
8. 同目標再插入寫入新值（U5 靠它）。
9. 「先搬再刪容器」是防複製的寫法，寫進說明頁；Kernel 不加「改指目標的目標」（RC 30 的候選）。

---

## 13. 協調

| 對象 | 什麼 | 處理 |
|---|---|---|
| 背包研究卡（#382，已完成） | U3～U6 已定；本宣告第 5 節的「先搬再刪」、`Detach`、欄位唯一交給遊戲，是 I4 防複製要求 3 的落點 | 核准後經主會話記進 I4 的宣告要求 |
| 武器套用卡（換槍宣告） | 換槍＝切 `ActiveItem`，不碰關係；排在本批、net 批（Q3 (B)）、I1 之後 | 經主會話 |
| 主會話 | net 批（Q3 (B)，已排進批次表）；關係要不要進握手的 hash（在 net 批一起看）；`RegistryFingerprint()` 要不要移出 Engine（Q2 帶出的待查） | 回報 |

---

## 14. 停止條件（AGENTS §14 冒頭）

- `[kr-…]` 任何一案的期待值要改（Q4 (A) 的那一案除外）、或 J-32 摘要 golden 變了 → 停下回報。
- 維護需要改 DI-KS 11 或 18（hook 的種類、清空輪）→ 停下（RC 26）。
- 要改回滾 Module、權威、net、編排層的程式 → 停下（net 在 Q3 (B) 的 net 批做）。
- DI-KS 26 的限制擋住之後一輪登記關係 → 停下。
- 權威 A/B 不相同 → 停下。
- Registry 指紋 golden 變了 → 停下（Q2 (B)）。

---

## 15. 檢查與核准

- 修訂 0（7be8aa04）→ 敵對式檢查（Opus／high，脈絡分離）→ 修訂 1（7677bb0d）→ 使用者定 Q1 (A)、Q2 (B) → 修訂 2（ea949fdf）→ 使用者定 Q3 (B)、Q4 (A)、Q5 (A)、Q6 交給遊戲＋原則 P15 → 修訂 3（f25fa2e3）→ 使用者本人在主會話動工前核准（「#387 核准，動工」）→ 實作第 1～4 步 → 修訂 4（補實作結果）→ 第 5 步（設計審查＋純粹 Code Review＋§14.4 驗證者）→ 修訂 5（本稿，第 5 步的修正）→ 合併前核准。

---

## 16. 修訂 0 的檢查怎麼處理

| 條 | 處理 | 改在 |
|---|---|---|
| B1 作者的關係可當 `InitialValue` 的 Target | 採用：新 Q4（建議編譯期拒）；§14.4 列 `[kr-kernel-owned]` | 6.2、9.3、Q4 |
| B2 一對一的分類 | 採用：判準改「本階段新增」；`[krg-one-repointed-displaced]`、`krg-one-repointed-silent`；Q1 (B) 也寫 | 6.5、9 |
| B3 跨關係先後和 Bevy 相反 | 採用：改成先 `Despawn` 再 `Detach`（Bevy `world_mut.rs:1737-1784`）；`[krg-source-in-two-kinds]` | 4.1、6.4、8.2、9 |
| S1 自己有 despawn 紀錄的來源 | 採用：留給自己的 despawn；DI-KS 30 新例外；案例兩份、突變 | 6.4、8.1、9 |
| S2 同目標再插入要寫值 | 採用 | 3、6.2、9 |
| S3 突變殺不掉、等價案例 | 採用：`[krg-detach-q3]` 加「沒有 OnRemove／OnAdd」；`[krg-remove-same-target]` 拿掉、寫理由 | 9 |
| S4 指紋案例要同名 | 採用；加 `krg-fingerprint-no-count`（修訂 2：Q2 選 (B)，指紋的案例與突變拿掉） | 9 |
| S5 清單不完整 | 採用：`rs-iv-registry-version-1`；六個非 `kr-` 突變 | 9.2、9.3 |
| S6 一對一的 Host、`Restore`、OnRemove 看到什麼、DI-KS 30 例外 | 採用 | 6.5、8.1、9 |
| S7 DI-KS 9 漏列 | 採用 | 8.1 |
| S8 Q2 (A) 的好處沒有機制 | 採用：取捨改寫；加 Q2 (C)（修訂 2：使用者選 (B)） | 3、6.8、Q2 |
| S9 net 複製不了來源側；U4 | 採用：寫明；Q3 建議改 (B) | 3、6.9、Q3 |
| S10 入口的形改了 KR 定的 | 採用：新 Q5 | 6.1、Q5 |
| S11 武器→持有者的一對一 | 採用：兩種讀法；欄位唯一交使用者 | 5、Q6 (a) |
| S12 多對多自己判 | 採用：交使用者，附膠水 | Q6 (b) |
| S13 flecs 有只改資料的就地寫 | 採用：改分類、寫不做的理由與代價 | 4.1、4.2 |
| S14 拆開讓物品不在任何地方 | 採用：寫「先搬再刪」的寫法與 Q3 規則的保證；RC 30 候選 | 5、8.2 |
| S15 漏掉的套用路與案例 | 採用：hook 佇列、清空輪、當場 despawn、`InitialValue`（Q4）、之後一輪登記、存檔讀檔 | 6.1、6.8、9 |
| N1 先後的鍵不統一 | 採用：一律「表的順序」 | 6.1、6.3、8.2 |
| N2 P8 引錯 | 採用：P11 | 2、6.4 |
| N3 使用者表漏列 | 採用 | 3 |
| N4 RC 30 的出處 | 採用 | 8 |
| N5 `Remove` 同名 | 採用：改 `Detach` | 全文 |
| N6 `Restore` 的一對一 | 採用（同 S6） | 6.5 |
| N7 flecs 的反查 | 採用：「經 pair 索引」 | 4.1 |
| N8 A/B 的範圍 | 採用 | 10 |
| N9 第 3 步的檔位 | 採用：high | 11 |
| N10 每個實例不同的處理 | 採用 | 6.10 |
| N11 名字從哪裡來 | 採用：型別上宣告 | 6.1 |

---

## 17. 第 5 步審查怎麼處理

三份審查（摘要：主 checkout `build/evidence/gyo2-kernel-relationship-general/step5-reviews-summary.md`）。採用與記成後續的分法是主會話定的；「記成後續」的不在本批改，理由寫在表裡。

| 審查 | 條 | 處理 | 理由／改在 |
|---|---|---|---|
| §14.4 驗證者 | 3：`TargetOf` 回傳 `const EntityId&` 的型別能用 `Relationship<R>()` 登記並運作，但不是 `RelationshipSource<R>`，所以 `InitialValue`、`Write`、`GetMut`、`Component<R>()` 都不擋 | 採用 | `Relationship<R>()` 與 `RelationshipTarget<R>` 要求 `RelationshipSource<R>`（`GYO_KERNEL_REJECT_RELATIONSHIP_DECLARATION`）；負向樣本 `REL_NOT_SOURCE_RELATIONSHIP`、`REL_NOT_SOURCE_TARGET`；驗證者的探測程式現在編不過（第 6.1 節、DI-KS 29） |
| §14.4 驗證者 | 5：三平台 | 等 L1 | 本機成立 |
| 設計審查 | should 1：第 6.4 節第 3 點改了修訂 3 核准的字面；`Despawn` 側沒有案例 | 採用 | 第 6.4 節第 3 點、DI-KS 32 寫明差與理由；`[krg-linked-own-despawn]`、`krg-linked-skips-own-despawn`；合併前核准時請使用者確認 |
| 設計審查 | should 2：解讀 3 成了沒有守衛的新規則 | 採用 (A) | 第 6.3 節解讀 3、DI-KS 30 改成「不保證、不承諾跨種的中間狀態」；(B)（兩趟＋跨種案例）記為比過的做法；合併前核准時請使用者確認 |
| 設計審查 | should 3：被別的根連帶刪的 `Detach` 來源，通知依 EntityId 分兩種 | 採用（寫進條文） | 第 6.4 節第 3 點、DI-KS 32：跳過只涵蓋自己的紀錄；先後取決於 EntityId 與樹；決定性不變、Bevy 同 |
| 設計審查 | nit 1：DI-KS 9 的「一種處理完才換下一種」範圍 | 採用 | 只限 5b，跨種不承諾（DI-KS 9） |
| 設計審查 | nit 2：「EntityId 大的留下」的範圍 | 採用 | 「本次 `Restore` 放回的來源之間」（DI-KS 12、34；第 6.5 節） |
| 設計審查 | nit 3：和 Bevy 的分歧（宣告側） | 採用 | 第 6.1 節、DI-KS 29 |
| 設計審查 | nit 4：Host／同步點兩份走訪 | 記成後續 | 和純粹 Code Review 第 2 條同一件 |
| 設計審查 | nit 5：`Mode::Restore` 與 `Derive::Nothing` 重複 | 記成後續 | 結構整理，不改行為 |
| 設計審查 | nit 6：kernel 頁守衛欄漏列 | 採用 | `krg-detach-no-onremove`（DI-KS 34）、`krg-detach-ignores-q3`（DI-KS 32） |
| 設計審查 | nit 7：第 9.2 節表格斷行 | 採用 | 第 9.2 節 |
| 設計審查 | nit 8：回滾頁 R-2 前提 8 帶了產品的決定 | 採用 | 改成一般寫法（`rollback.zh-Hant.md`） |
| 設計審查 | nit 9：structure-check 的案例構造錯誤資料的方式；`Restore` 取代既有格沒有走 `Restore` 路的案例 | 記成後續 | 記錄 |
| 純粹 Code Review | 1：連帶 despawn 邊算邊套用，被別的分支或根連帶刪的 `Detach` 來源的通知取決於走訪順序與 EntityId；建議 mark-and-sweep | 寫進條文，不改走訪 | 同設計審查 should 3（主會話定的處理）：決定性不變，Bevy 的 command 也依先後 |
| 純粹 Code Review | 2：關係的轉移在 Host 與同步點各一份；同步點的 phase lambda 約 470 行；One 的擠掉兩份 | 記成後續 | 結構整理，不改行為；本批不做清單外的重構 |
| 純粹 Code Review | 3：`SourcesPerTarget::One` 是執行期旗標、儲存仍是清單 | 記成後續 | 改成儲存型別表達要動目標側的形（RC 27） |
| 純粹 Code Review | 4：`Displaced` 借用 `RejectedRelationship`；`Executor.cpp` 用計數差判被拒 | 記成後續 | 分開兩種紀錄、Executor 依紀錄回傳結果；現在的結果是對的 |
| 純粹 Code Review | 5：沒有 component→關係的索引，線性掃關係表 | 記成後續 | 量到壓力再做 |
| 純粹 Code Review | 6：`RegisterRelationship` 用元件數判成功，來源成功、目標失敗時留下沒有列的來源；`AddKernelRegistrations` 另一個建列點；名字沒驗證；`Relationship<R>()`、`RelationshipTarget<R>` 不約束 `RelationshipSource<R>` | 採用 | 兩個 key 先檢查再一起登記，任一失敗時兩個元件都不登記、沒有列（R-E2、R-E5 照舊報）；建列只剩 `AddRelationship` 一處（`Registry.cpp`）；名字：一般元件的登記（`Registrar::RegisterComponent` → `ClaimType`）只查 TypeKey、不拒空名字，關係照同一條規則、不加；約束同驗證者第 3 點 |
| 純粹 Code Review | 7：`ChildOf` 無條件登記 | 保留 | Kernel 內建 `ChildOf` 是使用者的原則（P15） |
| 純粹 Code Review | 8：命名（`Kind` 撞名、source 三義、`targetOf`／`At`／`In`） | 記成後續 | 改名另排 |
| 純粹 Code Review | 9：`RelationshipTraits` 殘留；`targetAt`／`listAt` 可省 | 記成後續 | 結構整理 |
| 純粹 Code Review | 10：`RelationshipTarget<R>` 公開繼承 `Detail::SourceList` | 記成後續 | 結構整理 |
| 純粹 Code Review | 11：測試整潔度（檔案 2003 行、fixture 與 log hook 重複）；缺案例：連帶刪的來源、One＋Despawn、無名字 | 記成後續 | 整潔度另排；連帶刪的來源寫進條文（should 3），無名字照第 6 條不加 |
