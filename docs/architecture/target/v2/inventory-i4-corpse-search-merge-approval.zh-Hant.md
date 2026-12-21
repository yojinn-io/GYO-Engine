<!-- batch: v2-inventory-i4-corpse-search -->
# 合併前核准：翻找認屍體（`v8-arch-gyo2-inventory-i4-corpse-search`）

日期：2026-12-16。分支 `claude/intelligent-bun-6820e6`（draft PR #504，base `gyo2`，已 merge 跟上 `46168d84b`，含 #503、#506）。事前宣告：[inventory-i4-corpse-search-declaration.zh-Hant.md](inventory-i4-corpse-search-declaration.zh-Hant.md)（修訂 2 已核准，修訂 3 記核准；Q1＝A）。經過與證據：[dev_log](../../../dev_logs/2026_12_16_gyo2_inventory_i4_corpse_search.zh-Hant.md)。

**主會話照常設授權核對，無待使用者決定的項**（HANDOFF `-1216-merge-when-done`）：第 2 節沒改判定；第 3 節第 6 列是停止條件第 3 條，原因已查清、結果比預期嚴，其他列照規則判；第 4 節是待開卡，T2 用哪種字開卡時再問。

## 1. 判定的結果

| 項目 | 結果 | 證據 |
|---|---|---|
| 本機 pvp 測試（macOS x86_64，`test` preset，-j4） | 審查修改後：全建置通過；`ctest -R object_fps_pvp -L "cpu\|shader"` 11/11 | dev_log「相關突變（審查修改後）」；主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-corpse-search/b3-ctest.log` |
| 核心 PvP 改前改後（宣告第 6 節） | before `acf9c795d`、after `d727d0f54`，三個 arena：一般輸出與 `--report` **整場逐位元相同**（含 digest、協議 hash、登記）。keep 對 before 從第一次死亡那一步起不同，表示腳本確實留下屍體。和預期不同，見第 3 節第 6 列 | 同上 `ab/README.zh-Hant.md` |
| 相關突變（D184，本機，一次一條） | B0：`pvp-character-not-shown` 縮小 `cases` 後 killed。B3 審查修改後：`find` 落在改動行上的 13 條 **13/13 killed** | 同上 `b0-mutation-character-not-shown.log`、`b3-mutations.log` |
| 完整突變重跑（範圍 A，Linux 主機 `docker --context gyo-linux`） | `i4cs-full`（`46168d84b..8e8e083d8`，288 條，seed 4 CPU、2 段各 2 CPU），**VALID：287 killed、0 survived、0 stale、1 `wrong_failure`**。那 1 條是 `fc-pickup-info-without-action`（焦點卡的突變，不是本卡加的；#483 的完整重跑在 head 與 gyo2 基點都已是 `wrong_failure`，〈後續小事〉第 191 行）。照該列的觸發，這次保留了完整輸出：Linux 上測試 **SIGSEGV**（突變拿掉 `if (!action)` 後解參考空的 `std::optional`），doctest 只印 CRASHED，沒有 `[pvp-focus-card-no-lines]`；Mac 讀到空字串而走到 CHECK。是突變寫法的問題，改法交主會話（第 5 節）。跑完已 `clean`（容器、volume 都是 0） | 主 checkout `build/evidence/i4cs-full/`（`summary.txt`、`fc_pickup_linux_probe.log`、`clean.log`） |
| L1 三平台 | `8e8e083d8`（run 49787034010，手動 dispatch）：linux-x64、windows-x64、macos-arm64 與 CI gate 全部通過 | GitHub Actions |
| merge gyo2 `f7bacef22` 之後（#505、#521 等） | 衝突只在 `mutations.json`（兩邊都在尾端加突變，兩邊都留）。本機 -j4 建置通過；pvp、kernel、world_inspection 74/74 通過。D184 受影響的突變 22 條（`find` 落在兩邊都改的 `ClientWorld.cpp` 改動行上 1 條；殺它的測試在 `ClientTests.cpp` 被改過的 7 個 TEST_CASE 裡 21 條）**22/22 killed**。完整重跑不再上 Linux（主會話指示） | 主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-corpse-search/`（`b4-build.log`、`b4-ctest.log`、`b4-mutations.log`、`b4-mutation-ids.txt`） |
| 設計審查（Opus／high，子 Agent，只給 diff 與宣告） | 沒有 blocker；認為沒有加守衛、沒有繞過機制，屍體的分支沒有散開。should 2 條（重複的 own player、盒子沒有測試守）照改 | dev_log「B3：審查」 |
| 純淨 Code Review（Opus／high，`pure-code-reviewer`，只給 git 範圍） | 沒有 blocker；should 5 條照改，nit 裡 1 條轉待開卡（T3）、2 條不改（理由在 dev_log）。用 Opus 不用 Fable：遊戲層功能，不是機制級別 | 同上 |

## 2. 既有測試的判定

沒有改既有測試的判定（宣告第 6 節第 1 條）。改到既有測試檔的地方：

- `ItemTestSupport.hpp`：`LookAt` 拆出 `LookAtPoint`、`Use` 拆出 `UseLooking`，`LookAtPoint` 改用新的 `LookFrom`。行為不變（重構），用到它們的既有測試都通過。
- 既有突變 4 條的 `find` 跟著程式的形狀改（`pu-taken-set-dropped`、`pvp-i4m-ground-gone`、`pvp-i4s-no-death-stop`、`pvp-i4s-e-picks`），改的是要改哪段程式，意思不變，殺它們的測試沒動；13/13 裡都 killed。

## 3. 和宣告不同的地方

| # | 宣告 | 實際 | 出處 |
|---|---|---|---|
| 1 | 第 4.3 節、11.2 第 2 條：盒子用身體資料放倒（長＝身高、寬厚＝2×半徑），中心看動畫決定要不要偏 | 大小與中心都取「死亡動畫最後姿勢的命中形狀的外框」（`character::FinalDeathPose`）。讀動畫後發現身體往後倒，外框中心偏到倒下方向約 0.5 m；以 `at` 為中心會偏半公尺。偏移量不寫死，換動畫跟著變。沒有角色時才用站姿放倒（從腳往後倒）。新測試守：屍體朝 0.7 rad 時，每個命中形狀都在盒子裡 | dev_log B1 第 4 點、B3 審查 |
| 2 | 第 4.1 節：`SearchedSlots` 回 `{own, depth}` | `SearchedTreeOf` 直接回樹（兩個呼叫端都拿去建樹） | dev_log B1 第 2 點 |
| 3 | 第 4.1 節：沿用 `EStartsSearch`（回 bool） | `InteractKindOf(searchable, lying, …) → InteractKind{PickUp, Search, Nothing}`：屍體搜中按 E 是第三種結果「不做事」。名字照 world 層的 `Interact` 用語（純淨 Code Review） | dev_log B1、B3 審查 |
| 4 | 第 7.1 節：A 把翻出的件拿到自己身上後，「照 I4-move 的可見性只到 A」 | I4-move 的實際規則（`ShowPlayers`）是：直接在玩家格上的件所有 Client 都看得到（例如手上的槍），只有數量私有。測試照實際規則守；實作不改 | dev_log B2 第 5 點 |
| 5 | 第 7.2 節突變 `pvp-i4cs-corpse-picked`：「搜中按 E 對屍體走撿起」 | 屍體沒有 `Item`，照字面改會讓程式崩潰（不算預期失敗）。改成「搜中按 E 讓屍體重新開始搜」，測試在第一件還在計時時按 E，確認計時不變 | dev_log B2 第 6 點 |
| 6 | 第 6 節：digest 從第一次留下屍體那一步起不同；`--report` 多 `PoseCorpses` | 完全不變。權威 dataset 只收權威登記的 component 和寫它們的系統；`PoseCorpses` 放的 `Transform`、`Collider`、`Sensor`、`Interactable` 不在裡面（`PoseGroundItems` 也一樣）。宣告的前提錯了，結果比預期嚴格。這是停止條件第 3 條；原因已查清，記在這裡 | `ab/README.zh-Hant.md` |
| 7 | 第 7.1 節：「不擋身體與子彈」 | B1 只測了走過去；B2 補「隔著屍體開槍打得到」（先確認射線真的穿過盒子） | dev_log B2 第 6 點 |
| 8 | 新增：`CharacterOf(rules, corpse)` | 「角色編號 → 格清單與 rig」只在一處，`CorpseSlots` 與盒子共用（純淨 Code Review） | dev_log B3 審查 |

## 4. 待開卡清單

| # | 要開的卡 | 觸發條件 | 範圍與出處 |
|---|---|---|---|
| T2 | 屍體的焦點卡資訊行（死者的名字或固定字「死体」，先由使用者選） | **#504 與 #474 都合併後**；或在那之前，下一次動 `assets/object_fps_pvp/ui/lines.json` 或 `src/client/CorpseView.cpp` 的批 | `PromptCorpses` 的資訊行、`ui/lines.json` 一行。宣告第 4.5 節、第 11.4 節 |
| T3 | 焦點卡的提示 System 用 SystemSet 排順序（例：`FocusPromptSet`，`ShowFocusCard` 排在整組之後），取代 `ShowFocusCard` 的手寫 after 清單 | 下一次加新的焦點種類（新的 `Prompt*` System）的批 | `ClientWorld.cpp` 的 `ShowFocusCard` 註冊、各 `Prompt*` 的 mount。純淨 Code Review 第 7 條；#473 留下的模式，不在本卡範圍 |

## 5. 沒做、交出去的事

- **#474（I4-ui）**：還沒合併。照核准的做法兩邊各自做，最後合的一方解衝突。本卡定義了 `CorpseSlots`（現在經 `CharacterOf`），#474 後合時直接用。本卡加了 `UiLine::Searching`，它加的 line 照同一張表接上。
- **〈後續小事〉第 191 行（`fc-pickup-info-without-action` 在 Linux 是 wrong_failure）的查明結果**，交主會話更新那一列：原因是突變本身讓程式崩潰（第 1 節）。建議改法：不刪 `if (!action)` 整段，改成「沒有動作行時仍寫資訊行」，例如把 `WriteCard(card, {}, {});` 換成 `WriteCard(card, {}, {present::ItemLabel(lines->lines, item->name, 0, item->count.value_or(0))});`，正好是它 `what` 說的「沒有動作行卡片仍寫物品」，不會崩潰。改突變的寫法要照「改判定的檢證」，不在本卡範圍，本卡沒改。
- **已知、接受**：盒子在 Client 端的浮點計算和權威端可能在交互距離的邊界上差一點，影響只有提示（設計審查）；誰碰得到、什麼時候停都由權威端決定。
