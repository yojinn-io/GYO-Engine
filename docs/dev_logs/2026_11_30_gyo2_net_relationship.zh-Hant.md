<!-- batch: 2026_11_30_gyo2_net_relationship -->
# 2026-11-30 關係的網路同步（`v8-arch-gyo2-net-relationship`，nr）

Owner：net Module（GYO2 主會話開的任務卡）。分支 `claude/gyo2-net-relationship`（開向 `gyo2`，PR #393）。模型／檔位：實作第 1～3 步 Opus／high（實際 Opus 5.5）；局部與整批的純粹 Code Review Fable／high（`pure-code-reviewer`，報告自述 Fable 5.2）；設計審查 Opus／high（脈絡分離、唯讀）；宣告的敵對式檢查 Opus／high。

## 為什麼

#387 讓遊戲能宣告自己的關係（`ItemIn{holder, slot}` 這類），但 net Module 只會複製一般元件：關係的來源跨端要對得上、目標側要由 Client 的 Kernel 自己維護、物品看不看得到要能跟著持有者。#387 Q3 (B) 把這一題另開一批，排在 #387 與 I1（背包）之間。使用者對這一題的方向：「這個核心問題不是AK應該如何，而是敵人應該如何，AK只是身上的物件，我看不到敵人，同樣我也看不到AK。」（`v8-arch-gyo2-net-relevance-not-line-of-sight`）；實作第 1 步查到同號刪＋生後：「這個就是一次提交，類似 db的一次commit （crud）放在一起也是一個結果。」（`v8-arch-gyo2-net-tick-as-commit`）。

## 經過

宣告：[net-relationship-declaration.zh-Hant.md](../architecture/target/v2/net-relationship-declaration.zh-Hant.md)（修訂 0～8 的經過在宣告開頭；實作紀錄在第 15 節）。

| 步 | commit | 內容 |
|---|---|---|
| 修訂 6 | 82660bf9 | 動工前核准：Q-A A、Q-A1 (i)、Q-A2 (a″) |
| 第 1 步前提查證 | 2bc5a9b9（修訂 7） | 查到 `Placed` 的路徑會在同一則送同號的刪＋生，停；使用者定方向：一則＝一次 commit |
| 修訂 8 | f14581a0 | 使用者核准 Q-E A（net 自己整則套用 C1～C5，替換 op 5，`kNetProtocolVersion` 5） |
| 第 1～2 步 | cc040470 | 實作 |
| 局部純粹 Code Review | cbd7236c | blocker 1、should 8 的處理；`nr-` 突變 |
| 突變與設計審查 | 32e50d64 | 突變存活的處理、設計審查 S1～S3 |
| 整批純粹 Code Review | 本 commit | S1、S2 先寫失敗案例再修；文件、本紀錄 |

## 做了什麼

- **登記**：`Replicate<R>` 對 `kRelationshipSource<R>` 記下關係的宣告（`ComponentEntry::Source`：種類、跟隨、扣下、讀目標、反向清單）；`Replicate<RelationshipTarget<R>>` 編譯期拒（`GYO_NET_REJECT_REPLICATE_RELATIONSHIP_TARGET`，負向樣本 `net.relationship_compile_fail`）。`ReplicateOptions` 加 `visibility`（`Own`／`FollowTarget`）與 `whenTargetAbsent`（`WithholdEntity`／`WithholdComponent`）。
- **協議**：關係的那一段進協議雜湊（`c:名字:版本:rel=<目標側>,<detach|despawn>,<many|one>;`，前綴 `/3` 不變）；`StructureOp::Replace` 5、`kNetProtocolVersion` 5；`ReplicaDrop::RelationshipRejected`（`kReplicaDropCount` 8）。
- **伺服器**：來源的改值走結構（`LedgerEntity::relationshipStamp`）；有效可見性與扣下用 `PeerView` 求最大不動點；跟隨的環用 `FindFollowCycles`（Tarjan）；每個編號一個 tick 一個淨結果，`Placed` 變成一般實體時送替換。
- **Client**：整則先解析（讀不了就整則丟）；C1 保護、C2 生成、C3 刪除與替換、C4 關係、C5 其他。K3 不回滾的來源在 `waitingRelationships` 等到來源與目標都在、目標沒有未決定的生成；會回滾的進入口。
- **整批純粹 Code Review 的兩件**（第 15.1 節偏離 12、13）：藏起的 `Placed` 帶 `ChildOf`、父離開視線時被 Kernel 連帶刪（`[nr-placed-hidden-child]`，修之前同一 tick 那種失敗：門被刪、`MissingTarget` 1）；私人的跟隨關係沒對 Peer 顯示時看不到的實體被送（`[nr-follow-private-source]`，修之前失敗）。
- **文件**：net 頁第 15 節「關係的複製」、NT-1／8／9 補充、NT-11、RC-NT10～13；權威、回滾頁各一行；#387 宣告第 6.9 節補記；宣告第 15 節；README。
- 沒改：Kernel（RC-NT3）、`games/`、I1 的資料、回滾 Module。

## 驗證（本機 macOS x86_64，`test` preset，RelWithDebInfo）

- 建置：全部目標 rc 0；編譯警告 0（ld 對 merge 帶進來的第三方 dxc 有 4 則重複函式庫的警告，不是本批的程式）。
- `gyo_net_tests`：146 案全過（`net.relationship` 34 案）。`ctest -LE gpu`（合併 `origin/gyo2` 67fec4f4 後）：277／277。network 標籤的測試只在本機跑（4 個，全過）。
- 突變（D184）：
  - 第一輪（cbd7236c）：find 落在改動範圍的 `nt-` 78 條＋`nr-` 29 條，100／107。存活 7 條的原因與處理見主 checkout `build/evidence/gyo2-net-relationship/step5-mutation-survivors.md`：K3 的 `cases` 有逗號（doctest 切成兩個 filter、0 個案例跑）、跟隨的判定窗從沒開過（正確的程式也是空判定）、`ChildOf` 的連帶刪蓋掉差異、`One` 的先拿掉觀測上不必要（程式拿掉）。
  - 修正後 `nr-` 27 條：25／27；`nr-k3-wait-whole-entity` 是同幀等價（刪）；`nr-k3-wait-alive-only` 這時存活（三種丟包的探測都做不出結果差；之後查證補案例後被殺，見下）。
- L1：第一次（run 46312126262，head 1b42f1b5）linux-x64 被警告計數擋下：測試全過，但 GCC 的 `-Wmissing-field-initializers` 在 `RelationshipReplicationTests.cpp` 對測試用的 `Options{.item = …}` 報了 `child`／`seat` 沒有初始值（指定初始化少寫的成員沒有預設值；本機只用 AppleClang 建置，沒有這個警告）。改成給 `Options` 的成員加 `= {}`（同一個 struct 的 `k3 = false` 的寫法），在 Linux 主機用 `ci-linux`（gcc-14）建置確認。
- J-4：沒有關係 +5.5%（bytes 相同），有關係 1.37 倍；`build/evidence/gyo2-net-relationship/j4/summary.md`。

### 最終重跑

- 突變：最終 `nr-` 28 條 27／28 killed（`mutations-nr-final.log`）；存活的 `nr-k3-wait-alive-only` 照使用者的追問查證後補案例，3／3 killed（`mutations-k3-survivor.log`），所以是 28／28。查證：原本的案例丟整個 datagram，tick 41 的結構跟著丟，危險的順序（結構 41 已套用、confirmed 停在 40）沒發生；改成只讓 41 的值不算後，突變下物品的關係被回滾拆掉、永遠不在。路徑要作者自己裁剪（現在的 Object_PvP 開打後全部都送），而且來源一直在（`WithholdComponent`，或那一 tick 才換到 A）。替換的路徑（`[nr-k3-replaced-target]`）不受影響：同一 tick 的退出與進來一起決定。宣告第 15.2 節。整批純粹 Code Review 的修正加了 `nr-follow-private-source`、`nr-commit-no-protect-hidden`，`nr-follow-ignored`、`nr-follow-own-wins` 的 find 跟著改；目錄 154 條，find 全部唯一。`nt-` 78 條第一輪全殺，之後的改動不碰它們的 find（逐條對照改動的行）。
- J-3（權威 A/B，`ab.py`）：base fb052422 vs 本分支最終程式（head 端重連了最新的 net），`gyo_object_fps_pvp_core_script --report --check`：digest 6305 行、`report` 93 行，兩邊逐位元組相同（sha256 `7a6455a4a356a316…`，`cmp` 相同）。證明的範圍：核心 PvP 不複製任何關係，所以是「沒改到的路沒退步」；協議雜湊在沒有關係的登記上不變。證據：`build/evidence/gyo2-net-relationship/ab-final/`。

## 和宣告的偏離

宣告第 15.1 節（13 項）。替換的範圍使用者定 A（`v8-arch-gyo2-393-replace-scope`，原話：「先刪後加的問題？不是訂過了嗎？」「轉過去。」）：從一個 tick＝一次 commit 推出，替換只用在身分換了（先刪再生、換了一份），`Placed` 同號拿掉又放回是延續；宣告修訂 9 照這兩點改寫，程式本來就這樣做，沒改。

## 後續

- `ApplyStructure`、`ReplicateOut` 拆開；K1／K3 兩種寫入改 Strategy；`ComponentEntry` 改型別抹除的類別；`WriteSource` 回傳結果（整批純粹 Code Review S3～S6）。
- 環與扣下的紀錄移出 `PeerLedger`、Resync 的語意；固定點改 worklist（S7、S8）。
- 負向編譯樣本的 CMake 驅動抽到 `tests/common/support/`（設計審查 S4，Kernel 那份是 #387 的檔）。
- 宣告第 6.8 節：K3 上舊目標被刪、同一 tick 換到新目標時物品不在任何地方的幀數，沒量。
- 世代切換不清 `waitingDirect`（之前那批的程式，整批純粹 Code Review N6）。
