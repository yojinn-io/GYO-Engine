<!-- batch: v8-arch-gyo2-milestone-1 -->
# 里程碑 milestone-1 報告（2026-12-23）

範圍：`59df6e32c`（#539）之後到 #600。快照與全量突變的對象：`a9fc8e5f7`（#594）。下一個里程碑從這個 commit 起算，全量執行期間合併的 #595、#597、#598 算進下一輪。
量法、原始資料與較長的草稿在主 checkout `build/evidence/milestone-1/`（不進 git）。

## 1. 結論

1. **全量突變沒有存活**：6427 條，執行 6318、殺 6317、存活 0、wrong_failure 1（`fc-pickup-info-without-action`，測試寫法問題）。耗時 13.6 h。
2. **109 條沒有跑到**：只能在 Windows（66）、macOS（42）或這兩個平台（1）執行，而全量只在 Linux 跑。
3. **漏抓率 0／0，只答得出一半**：查得到選取檔的 8 個 PR，被上限切掉的清單突變現存 583 條，在全量裡全部被殺。自動突變不在全量裡；唯一的實測是 #594 補跑的 69 條，8 條是真缺口（11.6%），照上限有跑的 Python 自動突變是 7.6%（9／118）。樣本小；上限係數維持 7。
4. **PR 變快了，但不能全算成流程改善**：調整後 26 個改程式的 PR 有 19 個是 harness，同類（產品／Engine）只有 7 個。
5. **〈後續小事〉373 列**：已完成 139、不做 62、改期 172（其中 8 列併成 6 列放〈觀察中〉、10 列移到功能線總覽）。至少 26 列的觸發早就到過卻沒人對到，因為 `leftovers` 讀不懂 301 個觸發；這次改寫後剩 17 個（〈觀察中〉6、功能線總覽 11）。
6. **機制台帳**：11 列留 8、改條件 3，沒有提退役；補 2 列（合併步驟的工具、擋下的紀錄）。

## 2. 數字

| 改程式的 PR，中位數 | 調整前（#506～#538，23 個） | 調整後（26 個） | 其中產品／Engine（7 個） |
|---|---|---|---|
| 第一個 commit 到合併 | 18.1 h | 5.7 h | 5.2 h |
| L1 次數／分鐘 | 4／251 | 2／42 | 2／33 |
| L1 失敗 | 22／90（24%） | 10／63（16%） | 2／14 |
| 輸出 token | 0.42M | 0.21M | — |
| 審查 ÷ 其餘輸出 | 0.27 | 0.39 | 0.24 |

- 最慢的環節（調整後）：跟上 master 30%、突變 28%、等合併 18%。
- 本機檢查：(1) L1 失敗 10 次，本機檢查該抓的是 3 次：有通過紀錄卻失敗 1（#558，CI 是淺 checkout）、沒紀錄就 push 2（#586）。其餘 7 次不算：只在 Windows 失敗 5（#594、#576 兩次、#559、#545）、檢查上線前 1（#540）、故意推的重現 1（#561）；(2) push 關卡會擋 71 次，其中誤擋 6，另有 11 次認不出 ref（現在只提示）；(3) 降級 1（#597，排隊）。
- 時間盒：8 件、超時 0（樣本不足 10）。
- 降級記「突變未跑」：只有 #585（只改文件與提示字串），不需要補跑。
- 拿不到：審查 ÷ 純實作（主線分不出實作與文件）；壓縮後漏讀、`leftovers` 每次列出的條數、合併時未分類的件數（都沒有人記）；#591 的選取檔；#542、#547、#553 的 token。

## 3. 使用者的回答與判定（2026-12-23）

**這一輪哪裡最慢、最煩**（card-flow 第 9 節固定要問）。使用者原話：

> 如果我在任務卡里直接回決策，任務卡有時候不會反給主會話。本來我也想吧主會話當核心路由，但是沒有詳細的信息，我無法確認決定所以我才到任務卡直接看。

另外，主會話同時問的其中一題，使用者回「這個沒有上下文，我不知道你說的是哪一次」。

對應的改動：
- **題目寫到只看那一題就能決定**：card-flow 第 2 節〈交題的寫法〉，主會話轉達時也照這個寫（第 5.1 節）。
- **使用者直接在卡片上下的決定，卡片當下轉給主會話**：#600 已寫進 card-flow 第 2 節。使用者說的「有時候不會」沒有說是 #600 之前或之後。〈觀察中〉「要不要加 hook 提醒」那一列保留，下個里程碑看有沒有再漏。
- **看畫面由測試卡安排，一次一個案例**：card-flow 第 4.8 節。同一天試玩合併版把三個功能放在一起，使用者說「不用，以後需要有這種需求，我想是開一張測試卡來做，寫明測試方式。多個需求混在一起，我不知道，那個client是處理哪些對應的case的。」

**使用者同意改三條流程規則**（原話「這個沒問題。但是擋下的情況需要記錄，這個給我們後續調整有參考。」）：
- 每個里程碑抽跑被上限切掉的自動突變（card-flow 第 9 節）。從下一個里程碑起；這一輪沒有抽跑，那 411 條登記在〈後續小事〉。
- 〈後續小事〉的觸發只寫 `leftovers` 認得的形式（第 6 節），開卡前改搜整列（第 2 節）。
- 被檢查、hook 或權限擋下時先停下回報，並記一行（第 7 節）。

**擋下的次數**：push 關卡 71 次（只提示，沒有真的擋），誤擋 6；突變清單的 `find` 檢查擋 2、誤擋 0；本機檢查的 Linux 段擋 2、文件段擋 1，都是真問題。權限與其他 hook 這一輪沒有紀錄，次數不知道；下一輪起看 `build/evidence/blocked.tsv`。要調整的一條：push 關卡改成真的擋之前，先修誤擋（同一個命令先跑檢查再 push 4 次、heredoc 裡的文字被當成 push 2 次）與認不出的寫法（11 次）；已在〈後續小事〉「Mac 的 ccache base_dir」那一列等。

**主會話判**：下段的卡維持兩道核准頁，「合併前核准時改了東西」記在 HANDOFF 的合併列；其他平台的 109 條先開小卡，確認能不能在 Windows CI 與 Mac 上跑；〈後續小事〉的「不做」同意。

## 4. 〈後續小事〉逐列判定

舊行號是 `71edc865c` 版 `rebuild-batch-plan.zh-Hant.md` 的行號。「原觸發」只列還留著的。Opus／high 的子 Agent 獨立複查了抽樣 20 列：改正 2 列（291 已完成、164 要修），追加重查又改正 1 列（292 已完成）。合併前的敵對式檢查又抽查一批（一部分對照程式與 commit，其餘只比對原列與理由），改正 498、197、200 三列的判定、去處或理由。其餘「改期」列沒有全部重讀程式行為，可能還有少數已完成。
判定之後另加 1 列（這一輪沒有抽跑的自動突變，收在突變工具小卡），下面兩張表不含它；所以那張小卡實際收 29 列。

| 觸發（合併後） | 開哪張卡、由誰收 | 列數 |
|---|---|---|
| `v8-product-pvp-extraction-coop` | Module 審核卡帶入 | 46 |
| `v8-arch-gyo2-milestone-1` | 開突變工具小卡 | 28 |
| `v8-product-pvp-extraction-coop` | object_fps_pvp 的純淨 Code Review 帶入 | 15 |
| `v8-product-pvp-extraction-coop` | 開 net 協議小卡 | 9 |
| `v8-arch-gyo2-milestone-1` | 交圖書管理員 | 7 |
| `v8-product-pvp-monster-body` | 核對這張卡做了沒有，沒做的另開 | 7 |
| `v8-product-pvp-extraction-coop` | 開工具共用骨架卡 | 5 |
| `v8-product-pvp-extraction-coop` | 開建置小卡（警告旗標） | 4 |
| `v8-arch-gyo2-navigation` | 核對還在不在，剩的併工具共用骨架卡 | 3 |
| `v8-product-pvp-extraction-coop` | 併進 Windows 實機清單 | 3 |
| `v8-arch-gyo2-milestone-1` | 交風紀委員 | 2 |
| `v8-product-pvp-loot-tables` | 核對還在不在，剩的併 object_fps_pvp 的純淨 Code Review | 3 |
| `v8-arch-gyo2-milestone-1` | 開其他平台突變的可行性小卡 | 3 |
| `v8-product-pvp-extraction-loop` | 核對這張卡補了沒有，沒補的另開 | 2 |
| `v8-product-pvp-extraction-coop` | 交測試卡 | 2 |
| `v8-product-pvp-inventory-ui-layout` | 核對還在不在，剩的另開背包小卡 | 2 |
| `v8-arch-gyo2-milestone-1` | 開測試小修卡 | 1 |
| `v8-product-pvp-extraction-coop` | 核對撤離卡第 3 個 PR 做了沒有 | 1 |
| `v8-product-pvp-extraction-coop` | 併進 Mac 實機清單 | 1 |
| `v8-product-pvp-extraction-coop` | 問使用者要不要做 | 1 |
| `v8-product-pvp-extraction-coop` | 核對撤離卡做了沒有 | 1 |
| #518 | #518 | 1 |
| `v8-product-pvp-extraction-coop` | 開屍體焦點卡資訊行卡（開卡前先請使用者選死者名字或固定字「死体」） | 1 |
| `v8-product-pvp-extraction-coop` | 開遊戲改用 Engine 預設字型卡 | 1 |
| `v8-product-pvp-settings-page` | 核對還在不在，剩的由 Module 審核卡帶入 | 1 |
| `v8-product-pvp-extraction-coop` | 開過場小卡（和功能線總覽的「過場的產品接上景深」一起） | 1 |
| `v8-product-pvp-extraction-coop` | 開 macOS VSync 卡 | 1 |
| `v8-product-pvp-extraction-coop` | Module 審核卡 | 1 |
| `v8-product-pvp-extraction-coop` | 開本機檢查小卡（ccache base_dir 與 push 關卡改擋） | 1 |

| 舊行號 | 短名 | 判定 | 證據或理由 | 原觸發 | 現在在哪 |
|---|---|---|---|---|---|
| 143 | gyo_embed_text 收成一份 | 已完成（原列已標） | #509；engine/modules/world_picking/CMakeLists.txt |  | 刪除 |
| 144 | 工具 T2 審查的 5 件 | 改期 | RebakeChunks、FillBox 都還在；尋路分支正在改 tools/voxel_map_editor | (1)(2) 下一次動 voxel_map_editor 重新烘焙的批；(3)～(5) T5 的工具控制器那一批（研究頁 `tool-ops-mcp-research.zh-Hant.md` 第 329 行已寫工具控制器與 T5 的關係） | `v8-arch-gyo2-navigation` 合併後：核對還在不在，剩的併工具共用骨架卡 |
| 145 | 子實體跟著關係目標消失 | 已完成（這次查到） | #505 975db3cc0 |  | 刪除 |
| 146 | #498 F-1～F-5 | 已完成（這次查到） | F-1 84925596f；F-2～F-5 和 165 列重複，只留 165 |  | 刪除 |
| 147 | Kernel 淨結果留的兩件 | 部分完成，其餘改期 | (2) 沒有產品這樣寫，不做；(1) 請求格初始值還在 | (1) 下一次動 Kernel 請求格／初始值的批；(2) 有產品寫出這種順序時 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 148 | 焦點卡三件整理 | 改期 | ItemLine（ItemDefinition.hpp:47）與 MerchantLine（Merchants.hpp:35）仍是兩型 | (1) 下次動商人檔的卡；(2)(3) I4-ui 動到焦點卡／文字組字時（#483 B0 判不做：不碰焦點卡與組字，2026-12-11） | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 149 | 過場 seen late 偶發 | 改期（觀察中） | 本輪 63 次 L1 沒再現 | 再出現一次就開卡查輸入在 Match 端被丟的路徑（延遲 8 的案例）；屬網路／輸入時序，查時加逾時 | 〈觀察中〉 |
| 150 | I4-search 結構項 | 已完成（這次查到） | #483、#503 1e5b29dbc；Search.hpp:56 已有具名 Revealed |  | 刪除 |
| 151 | pvp-character-not-shown 縮 cases | 已完成（原列已標） | cases 已是 client: it connects*；全量 killed |  | 刪除 |
| 152 | I4-death 的整理 | 部分完成，其餘改期 | 畫面交換拆檔（#591 GameEnd.cpp）、PlayedMatch（#503 02757ee7a）已做；剩 PoseCharacters | #483 B0 判三件都不做（2026-12-11）：畫面交換拆檔、`PoseCharacters` 交下次動 `games/object_fps_pvp/src/client/ClientWorld.cpp` 畫面交換的卡（#503 判不做：不改這個檔；**畫面交換拆檔已做**：撤離與回程第 1 個 PR 搬到 `GameEnd.cpp`，`v8-product-pvp-extraction-loop`；`PoseCharacters` 未做）；`CorpseMatch`→`PlayedMatch` 和第 160 列 player bundle 同一張卡（**2026-12-12 開卡**，提案卡 task_55251031，`-1212-open-four-followup-cards`）；`CorpseMatch`→`PlayedMatch` **#503 B2 做了**（`02757ee7a`，連同 `LoneMatch`、`InventoryTests` 的 `ItemMatch`），合併後處理完 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 153 | I4-death 交出去的三件 | 部分完成，其餘改期 | (1) #504、(2) #474 已做；剩 (3) 怪物的格清單與屍體 | (1) 主會話排（I4 線）；(2) I4-ui #474；(3) 怪物線開卡時帶進 brief | `v8-product-pvp-monster-body` 合併後：核對這張卡做了沒有，沒做的另開 |
| 154 | render 的 13 處暫定號 | 改期 | render.zh-Hant.md 仍有 13 行「暫定」 | 圖書管理員或下次動 `render.zh-Hant.md` 的卡一起定號 | `v8-arch-gyo2-milestone-1` 合併後：交圖書管理員 |
| 155 | 分段突變包 xvfb-run | 已完成（原列已標） | #514 7086d3950 |  | 刪除 |
| 156 | UI PR-2 帶到後續 | 改期 | P4／P5 動過 world_ui 但其餘各件沒做 | **下一次動 `ui_render` 的 `ExtractUi`，或動遊戲 insert／remove `UiRootState` 的卡**（2026-12-12 P4 動工前核准時改，`-1212-approve-509-start`）。P4 宣告第 12 節判定：P4 做 `UiRootState` 的一部分（拿掉 `pointer`、`captured`，`pressed`→`activated`，加 `focusVisible`）、滑桿寬 ≤ 0 不再讓根失敗、命中用上一次畫的版面（回應 B3）；整個拆（H1，切線在繪製與版面）與其餘各件不做 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 157 | 同一步換同型槍（防作弊） | 改期（觀察中） | 使用者 12-12 定不修；和 381、382 併成一列 | 開「Match 不信任 Client 輸入（防作弊）」的卡時（搜關鍵字「防作弊」） | 〈觀察中〉 |
| 158 | shell 待開卡 5 項 | 部分完成，其餘改期 | (4)(5) 要有需求才做，不做；(3) 進 AUD；(1)(2) 工具側 | (1) 併進 `feature-lines.zh-Hant.md` 工具線的「工具共用骨架」一起做，下一次動 `tools/*/src/Main.cpp` 的批（2026-12-22 查：`Command()` 現在有 6 份）；(2) 下一次動 `tools/voxel_map_editor/src/gui/` 的批；(3) 下一次動 `engine/modules/shell/` 的批；(4) 有工具的命令需要這些寫法時（改 `engine/modules/shell/src/CommandLine.cpp`）；(5) MCP 開卡時（研究 #492 的 MCP 段） | `v8-product-pvp-extraction-coop` 合併後：開工具共用骨架卡 |
| 159 | shell 審查 6 件 | 改期 | ApplyAsOneStep 仍把各組格數相加（Operations.cpp:243）；(1)(2)(6) 尋路正在改同一檔 | (1)(2)(6) 下一次動 `tools/voxel_map_editor/src/` 的批；(3)(4) 下一次動 `tools/audio_editor/src/` 的批；(5) 下一次動 `engine/modules/shell/` 的批（和 #497 待開卡 (3) 同批） | `v8-arch-gyo2-navigation` 合併後：核對還在不在，剩的併工具共用骨架卡 |
| 160 | ParamSet 不能同讀寫一種訊息 | 不做 | 假想需求；限制已寫在 #506 宣告與編譯錯誤 |  | 刪除 |
| 161 | 工具換檔不先問未存 | 已完成（這次查到） | 35ed40272（audio_editor、item_editor、model_viewer 用 CloseGuard，ui_editor 同）；voxel_map_editor 有未存時停用 Open／New（EditorWindow.cpp:500-502） |  | 刪除 |
| 162 | 突變清單兩處過時 | 已完成（這次查到） | (a) #581 0dbdf394a、(b) #576 1bf83d244 |  | 刪除 |
| 163 | fc-pickup-info-without-action | 改期 | 全量唯一的 wrong_failure；寫法照舊（GroundView.cpp 的 find 沒改） | T2（屍體焦點卡資訊行）卡，或下一張動 pvp 焦點卡突變的批：照上面改法改寫並跑五點檢證 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 164 | ui.appearance Windows 偶發 | 改期 | AppearanceTests.cpp:168-177 改檔時沒推進修改時間，同大小的改寫會被 AssetStore.cpp:940-947 當成沒變；照 ReloadTests.cpp:22-31 修，幾行 | 再出現一次，或下一張動 UI 外觀／asset 重新載入的卡：先保留失敗 run 的完整輸出，在 Windows 上重複跑這個案找重現 | `v8-arch-gyo2-milestone-1` 合併後：開測試小修卡 |
| 165 | #498 F-2～F-5 | 改期 | #505 動過 Executor.cpp、World.cpp，四項沒做；建議只留 F-3（量同步點成本），F-4 併進 LIM-10，F-2、F-5 有測試守著、不做 | 各列在該頁第 5 節（F-2 改 `ApplyImmediateRecords`；F-3 第一次量同步點成本或改 `NetOf`；F-4 LIM-10 解除；F-5 改 `Restore` 發出紀錄處） | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 166 | #509 picking P4 留的 7 件 | 部分完成，其餘改期 | (5) 健檢 H、(6) kMousePointer cb051f648、(7) PickingOptionsOf 一份讀法 已做；(2)(3)(4) 是假想需求不做；剩 (1) UpdateUi 拆兩段 | (1) 觸發條件「#506 合併」已在 12-13 到了；主會話判定不另外開卡，併進下一張動 `world_ui` 的卡（工作量小，和物品 executor 重構的檔案不重疊）；(2) 第四份「作者可覆蓋的資料」出現；(3)(4) 要嚴守「沒有 picking 只有鍵盤」或支援跨 stage 時；(5) 下一次動 sdl 突變目錄或 `GyoBuild.cmake`；(6)(7) P5 開卡 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 167 | #506 待開卡四項 | 部分完成，其餘改期 | (3) 等使用者或作者回報，不做；剩 (1)(2)(4) | (1) 下一次改 `SystemTraits.hpp` 的 `CheckParams`／`ValidParamFacts`；(2) 下一次在 `Access.hpp` 加有讀寫的存取種類；(3) 使用者決定細分，或第一個作者回報看不懂 `GYO_KERNEL_REJECT_PARAMETER`；(4) 下一次改 `ResolveParams` 或 `Registry.cpp` 的 R-E4 訊息 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 168 | #508 AssetBuilder 沒改的 | 部分完成，其餘改期 | N11：AB-items #522 已合併；P2-A、P9、P1 是假想需求不做；剩 P8 工具共用骨架 | P2-A：RC-AB4；P9：有工具需要照原文寫數字時；P8：使用者定了工具交互模式（#511）之後照新模式改工具的那一批；P1：AB-bake；N11：AB-items 的子宣告 | `v8-product-pvp-extraction-coop` 合併後：開工具共用骨架卡 |
| 169 | 離場過場偶發 | 已完成（原列已標） | #517 c56e14d18 |  | 刪除 |
| 170 | EditorWindow 註解過時 | 已完成（這次查到） | 35ed40272 起 tools/audio_editor 已無 imgui_stdlib 字樣 |  | 刪除 |
| 171 | 匯入帶進來的引用沒清理 | 改期 | 觸發（AB-items #522）12-17 已到；Build.cpp 有產出紀錄，Import.cpp 沒有匯入紀錄 | AB-items 做產生紀錄機制時一起做（同一種機制：記下某次匯入或產生了哪些條目）；在那之前，如果有作者回報 catalog 累積了舊的 region 條目，就提前做 | `v8-product-pvp-extraction-coop` 合併後：開工具共用骨架卡 |
| 172 | #511 順手查到的四件 | 部分完成，其餘改期 | (1) #513 已做；FileAccess 現在每個工具仍各一份 | 使用者定了工具交互模式之後：(1)(3) 併入照新模式改工具的那一批；(2)(4) 下一次動內容根或 `ContentPath` 的批 | `v8-product-pvp-extraction-coop` 合併後：開工具共用骨架卡 |
| 173 | container_run start 資源上限 | 已完成（原列已標） | #514 |  | 刪除 |
| 174 | GPU 環境設定兩處 | 改期 | container_run.py 與 build-and-validate.yml:241-254 仍各一份（列裡寫的 l1.yml 已不準）；#594、#598 等 7 批動過檔沒收 | 下一次動 `container_run.py` 的 GPU 段或 CI 的 Lavapipe 設定時，收成一份 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 175 | GPU 環境只給 gpu 測試 | 已完成（原列已標） | #516 422b44420 |  | 刪除 |
| 176 | container_run #516 三件 | 改期 | 仍沒用 --list-test-cases；六批動過沒對到 | 里程碑 `milestone-1` 結案後，由主會話開一張突變工具小卡，和同樣寫這個觸發的列一起做（#594、#598 動過這裡卻沒對到這列，12-23 改寫） | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 177 | SDL 3.4.22 三件 | 部分完成，其餘改期 | (3) 只記錄、(2) 可做可不做，不做；剩 (1) 實機 D3D12 全螢幕 vsync 關 | (1) 下一次 Windows 實機量測，或 Windows 回報卡頓（12-14 LAN 測試包是第一個機會）；(2) 下一次改 `GPUDevice.cpp` 的 D3D12 上傳；(3) 下一次升 SDL，或改 Metal 相關程式 | `v8-product-pvp-extraction-coop` 合併後：併進 Windows 實機清單 |
| 178 | orbit 預覽相機共用 | 不做 | 觸發「ui_editor 也要 orbit」已判：#526 的 ui_editor 沒有 orbit；仍只有兩份 |  | 刪除 |
| 179 | Process::Run 拒絕 .bat | 不做 | 沒有呼叫端；行為已回 Unsupported，不是靜默錯 |  | 刪除 |
| 180 | 分段容器以 root 跑 | 不做 | 全量存活 0，io-within-trailing-kept 已改殺手測試並 killed |  | 刪除 |
| 181 | picking P3 四件 | 部分完成，其餘改期 | (2) 已收成 PickingOptionsOf；(1)(★) 要有場景才做；剩 (3)(4) | (1) 出現只要 HUD、不要指標的 World，或量到 picking 每幀成本時；(2)(3) P5（2D sprite backend）開卡時；(4) 下一次 `tests/common/ui/` 的測試 World 要加依賴時；★2 P4 之後有點名「子孫再打開」需求時；★A 加新的 `scale_mode` 時 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 182 | picking P2 兩件 | 部分完成，其餘改期 | (2) 沒量過、沒有症狀，不做；剩 (1) KeyCode 與鍵名表 | (1) 下一次改 `engine/modules/input` 公開標頭的 `KeyCode`／`KeyCodeName.hpp` 的批；(2) 第一次量 picking 每幀成本，或 P3／P4 的指標數、節點數明顯變大時 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 183 | I4-search 測試結構 | 改期 | WorldTestSupport.hpp:638 Session 照舊；登記後 7 批動過沒對到 | 下一次動 `tests/object_fps_pvp/world/WorldTestSupport.hpp` 的 `Session` 或 `tests/object_fps_pvp/SearchBudget.cpp` 的批（#503 待開卡清單 (2)） | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 184 | Required Components／整包 Spawn | 改期 | M1 正在做，brief 有沒有帶要核對 | 怪物線 M1 開卡時帶進 brief | `v8-product-pvp-monster-body` 合併後：核對這張卡做了沒有，沒做的另開 |
| 185 | I4-search 測試缺口 | 改期 | Search.hpp 之後被 #512 等動過，沒補測試 | I4-ui 或 I4-net 動到 Client 可見性時補（**2026-12-17**：I4-ui #474 已動到〔Q4，Client 不再收 `Revealed`〕但沒補這個測試；觸發改為：I4-net，或下一次動 Client 可見性〔`Revealed`／`ShowPlayers`〕的批） | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 186 | 工具 T1b 兩件 | 不做 | (1) T4 已判不做；(2) 沒有症狀。(1) 併進 197 的發布前清單 |  | 刪除 |
| 187 | 同步點套用順序研究 | 已完成（這次查到） | #489、#494，實作 #498 |  | 刪除 |
| 188 | Engine 同步差分 | 已完成（這次查到） | #493、#499＋#510 8862974ee |  | 刪除 |
| 189 | net 結構更新帶全部元件 | 改期 | 觸發已到五次（#541 等動過 Replication.cpp），沒查是否有意 | 下次動 net 複製的卡先查是否有意 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 190 | D3 完整重跑留的三條 | 已完成（這次查到） | (1)(2) 健檢 H、(3) #581；全量 killed |  | 刪除 |
| 191 | Kernel 5 條 wrong_failure | 已完成（這次查到） | 全量（Linux）五條都 killed |  | 刪除 |
| 192 | Kernel 事件傳播兩件 | 部分完成，其餘改期 | (2) 沒量到成本，不做；剩 (1) 診斷欄位重複 | (1) 下次動 Kernel 診斷；(2) 量到傳播成本時 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 193 | picking 沒有清除指標 | 不做 | 沒有觸控輸入；picking P1 宣告 D8 已寫 |  | 刪除 |
| 194 | picking D5 是讀碼推論 | 不做 | 可做可不做，沒有症狀 |  | 刪除 |
| 195 | Kernel SystemParam 打包 | 已完成（這次查到） | #506、F-1 #512 5624c05d7；WatchFrame 沒有加參數的需求 |  | 刪除 |
| 196 | render 三條基點問題 | 部分完成，其餘改期 | sm-linear-tonemapped、tm- 全量 killed；剩 rv-array-plane-bound 的 Metal 平台標註（併 403） | 和「突變 runner 收斂」列同一次做，或下次動 render 突變目錄的卡；`platforms` 那條要附改判定的檢證 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 197 | 素材授權不進包 | 改期（觀察中） | gyo_third_party_license 只管程式；第一次發遊戲包前要有 | 遊戲第一次做 release 包時；可沿用 T1b 的告示格式，由 asset 登記帶授權檔 | 〈觀察中〉 |
| 198 | voxel_map_editor 突變 expect | 改期 | 只指到案例名；尋路正在改同一工具 | 下次動 `voxel_map_editor` 測試或其突變表的卡 | `v8-arch-gyo2-navigation` 合併後：核對還在不在，剩的併工具共用骨架卡 |
| 199 | 同一個檔案的判定 | 不做 | 沒有第二個使用者、沒有症狀 |  | 刪除 |
| 200 | stage 內沒有同步點 | 不做 | 唯一的實例是第 156 列的「同 stage 編輯晚一幀才畫」，由那一列帶 |  | 刪除 |
| 201 | TestMain.cpp 收成一份 | 不做 | 五份各 10 行，共用的邏輯已在 UnattendedAssertions.hpp，再收沒有好處 |  | 刪除 |
| 202 | 守衛類批次的審查方式 | 改期 | 仍未訂；AGENTS §3 已寫「不加守衛」，多半可結掉 | 風紀委員（規則會話）；未排 | `v8-arch-gyo2-milestone-1` 合併後：交風紀委員 |
| 203 | GTX 1060 重驗 SDL patch | 改期 | 沒有實機紀錄 | 下次在 Windows 實機驗的場次 | `v8-product-pvp-extraction-coop` 合併後：併進 Windows 實機清單 |
| 204 | Linux 工具鏈準備 2123 s | 已完成（這次查到） | run 51261013215 該步 49 s；之後 L1 沒有再出現 |  | 刪除 |
| 205 | gyo.ui 七條結構建議 | 改期 | UI B 與 T4 動過 ui／text，沒逐條對 | 做縱向容器時（目前沒有排批）；UI 節點 B #482 改寫繪製與文字框時先看哪些順手做 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 206 | CAPTURE(ToString) 同類 | 改期 | 還有 8 處；和 211 併一列 | 和 `FileWatchTests.cpp` 那一列一起做 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 207 | C4 結構整理 | 改期 | RecordMeshes、Sync* 照舊；render G 兩批動過沒做 | 下一次動 `plugins/`、`engine/` 裡 mesh 渲染 pass（`PassCompute`、`RecordMeshes`、`SyncCameraPictures`）的批（原觸發是 C 線做完，當時沒做；主會話 2026-12-22 改期） | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 208 | C 段三件小整理 | 改期 | 併 207 | 和上一列同一批做（渲染結構整理批，未排） | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 209 | C 段 RC 不在 RC 表 | 已完成（這次查到） | render.zh-Hant.md:337 起已有 RC-C1／C2／C4（443ed9f79） |  | 刪除 |
| 210 | runner 突變要不要加到 8 條 | 不做 | 卡片判不必加；runner 之後已改寫並有自己的清單 |  | 刪除 |
| 211 | FileWatchTests CAPTURE 印成 1 | 改期 | 仍有 6 處 | 下一次動 `tests/common/os` 的卡順手做 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 212 | 預設值搬進資料檔 | 部分完成，其餘改期 | UI 已做；其他 Module 由審核逐個查 | 下次動到該 Module 時（UI 的話：UI 節點模型 B 的實作卡，或之後動 `UiRuntime.cpp` 的卡）。**UI 這一處 2026-12-11 做完**（`v8-arch-gyo2-ui-node-entities` PR-2 的 B4：`world_ui/data/ui_appearance.defaults.json`、`ui.zh-Hant.md` 第 4.8 節與 UI-RC4；PR-2 合併後生效）；其他 Module 照舊 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 213 | viewFromClip 兩處 | 改期 | RenderCommands.hpp:504、:523 仍兩份；C2、G 動過 render | 下一次動 render 的 view 資料（C2 或之後） | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 214 | E2 的後續 | 部分完成，其餘改期 | 清算期限與失敗已做（#591）；剩換段等全員、主迴圈可測性 | **2026-12-11 使用者已定**（`-1211-e2-not-extracted-fails`）：沒撤離、到了地圖清算時間＝失敗（像 PUBG 毒圈），不該帶走身上的東西；「地圖清算時間」（每段的期限）現在還沒有。下一次動遠征換段的卡：加清算期限，並把 `SettleRounds` 對沒撤離者的結算改成失敗；其餘兩件同時看。**清算期限與「沒撤離＝失敗」已做**：撤離與回程第 1 個 PR（`v8-product-pvp-extraction-loop`，2026-12-22）；「換段時等全員、沒有期限」與主迴圈的可測性留給該卡第 3 個 PR | `v8-product-pvp-extraction-coop` 合併後：核對撤離卡第 3 個 PR 做了沒有 |
| 215 | runner 換行 | 已完成（原列已標） | #459 |  | 刪除 |
| 216 | Windows WARP | 已完成（原列已標） | #457 |  | 刪除 |
| 217 | MSVC 14.51 ICE | 不做 | 使用者 12-08 選只記錄 |  | 刪除 |
| 218 | 產品端驗證層 | 已完成（這次查到） | #500 75914eccb |  | 刪除 |
| 219 | authority_scan runner、plugin_removal 的 git() | 改期 | git() 失敗仍不帶 stderr（plugin_removal.py:85-87）；原因查不到已兩次 | `authority_scan` 的突變要進台帳、或被 `container_run` 跑時；或改 `plugin_removal.py` 時 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 220 | os.file_watch 偶發 | 已完成（原列已標） | #470 |  | 刪除 |
| 221 | client.4 逾時 | 改期 | 仍貼近上限：Windows 221.9／300 s（run 51261013215），撤離第 2 個 PR 還要加測試 | 再出現時開卡，或併入下一個碰 object_fps_pvp client 測試的批 | `v8-product-pvp-extraction-loop` 合併後：核對這張卡補了沒有，沒補的另開 |
| 222 | F2 結構項目 | 改期 | 之後 6 批動過 sdl_gpu 沒對到 | 下一個碰 sdl_gpu 後端或 shader 處理器的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 223 | SPIRV-Cross 上游回報 | 不做 | 使用者 12-11 選 B 不回報 |  | 刪除 |
| 224 | DXC 截斷警告當失敗 | 不做 | 現在沒有 shader 有這個警告；寧可擋下 |  | 刪除 |
| 225 | gateway 三條突變缺口 | 已完成（原列已標） | #470；全量 killed |  | 刪除 |
| 226 | 安全屋的 Goxel 圖 | 改期 | safehouse 圖已在，正式圖待使用者；feature-lines:403 已提 | S2 開工前提醒使用者 | 功能線總覽 |
| 227 | 正式地圖的天空 | 改期 | feature-lines:392 已有同一項；本表刪掉，那行加「觸發：」 | 正式地圖那一期 | 功能線總覽 |
| 228 | 換掉 legsPlayed | 已完成（原列已標） | #527；已無此字 |  | 刪除 |
| 229 | HUD 文案搬進資料檔 | 改期 | DeadText、「残り」仍在 C++ | 下一個動 HUD 文字或版面的批，或要做多語言時 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 230 | 結束與載入的 11 個測試缺口 | 改期 | 撤離第 2 個 PR 正在改 GameEnd.cpp | 下一次動 `GameEnd.cpp` 的上繳、離開或重連的批（預定是撤離與回程第 2 個 PR，會動 `WriteOutcome` 與離開）開工時逐條判補不補 | `v8-product-pvp-extraction-loop` 合併後：核對這張卡補了沒有，沒補的另開 |
| 231 | 翻找「移動就停」 | 改期 | 等試玩時使用者決定 | I4-search 合併後試玩時，使用者決定 | `v8-product-pvp-extraction-coop` 合併後：交測試卡 |
| 232 | E3 的 7 個後續 | 改期 | (1)(2) 已做；(3) 的觸發 #468 12-10 已到沒做；其餘照舊 | (3) 等 #468；其他另排 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 233 | 動畫 Profile 後續 | 部分完成，其餘改期 | 突變已結；素材與淡入等使用者素材，剩 rig 整理候補 | 素材、淡入：素材到位／使用者在場時；`ei-not-default`：和「突變 runner 收斂」列同一次做（或下次動 `entity_ids` 的卡）；整理候補：下次動 `ClientWorld` 的角色 rig 那段的卡 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 234 | 完整重跑前要估時 | 已完成（這次查到） | container_run plan 會估時、可分段（#556、#598）；這次 6427 條一晚跑完 |  | 刪除 |
| 235 | cases 含逗號等 | 已完成（原列已標） | #459 |  | 刪除 |
| 236 | 開始時的朝向競爭 | 已完成（這次查到） | #595 706c9f718（v8-product-pvp-respawn-yaw） |  | 刪除 |
| 237 | 角色欄位表收一處 | 部分完成，其餘改期 | health 與部位已做（#587）；剩 body、movement、頂層 | 下一個動角色資料的批 | `v8-product-pvp-monster-body` 合併後：核對這張卡做了沒有，沒做的另開 |
| 238 | GameRules 的角色複本 | 改期 | M1 正在做種類表 | M1（怪物的種類表）；部位那一塊已由 `KindOf` 收成一個出口（`v8-product-pvp-limb-damage-data`）；屍體仍走另一個入口 `CharacterOf`（`ItemTree.hpp`），M1 一起收成一個 | `v8-product-pvp-monster-body` 合併後：核對這張卡做了沒有，沒做的另開 |
| 239 | 快節奏模式的宣告 | 不做 | 沒有需求 |  | 刪除 |
| 240 | 9 個壞掉的突變 | 已完成（原列已標） | #265、#260 |  | 刪除 |
| 241 | 日誌測試寫進工作目錄 | 已完成（原列已標） | db83c6ef |  | 刪除 |
| 242 | Windows 其他執行緒 terminate 沒有紀錄 | 改期 | Logger.cpp:256 只在 Install 的執行緒設；Windows 是主戰場，是真缺口 | 另開 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 243 | Parallel 下 trace 父子段 | 不做 | LIM-2 沒有解除計畫；RC-T1 已寫 |  | 刪除 |
| 244 | bs- 突變搬到 Base | 已完成（這次查到） | 5bf2262bd（11-19 就做了） |  | 刪除 |
| 245 | client 測試拆項 | 已完成（這次查到） | 797471c16 拆成 4 項；逾時另見 221 |  | 刪除 |
| 246 | 模式配置 | 已完成（這次查到） | v8-arch-gyo2-mode-config 已合併，後由 map-is-map 改寫 |  | 刪除 |
| 247 | arena 規則拆出 | 已完成（這次查到） | #379（306169699） |  | 刪除 |
| 248 | 武器資料化與素材資料夾 | 已完成（這次查到） | #381、I1（weapons/） |  | 刪除 |
| 249 | Kernel 通用 Relationship 起的序列 | 已完成（這次查到） | 各批都合併；剩數值分布重設計，feature-lines:46 已列 |  | 刪除 |
| 250 | SolveTwoBoneIK 回傳結果 | 改期 | G3 開批時才判；移到武器線的 G3 那一行 | G3 開批時判要不要 | 功能線總覽 |
| 251 | ModelFrame 重複 | 改期 | Animation.cpp:75 仍在；之後 4 批動過 model | 下一次動 model 的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 252 | unattended_assertion 跳視窗 | 改期 | 測試還在（plugins/sdl/tests），之後 6 批動過 SDL 沒對到；在不在跳要實機看 | 下一次動 SDL 的批 | `v8-product-pvp-extraction-coop` 合併後：併進 Mac 實機清單 |
| 253 | asset 處理 | 已完成（這次查到） | #399 6fa5257e2 |  | 刪除 |
| 254 | Steam Deck 當測試裝置 | 改期（觀察中） | 要使用者的機器；功能線總覽沒有寫，所以留著 | 要實機試玩或量低階效能時（B4 打光、大地圖） | 〈觀察中〉 |
| 255 | 維修通道 Module | 已完成（原列已標） | #407 8fccecab1 |  | 刪除 |
| 256 | declaredEdges | 已完成（原列已標） | #402 |  | 刪除 |
| 257 | SchedulerShuffleProbe | 改期 | Registry.hpp:488 仍在，Scheduler 後來動過 5 批 | 下一次動 Scheduler 的批，或維修通道 Module 實作時一起看 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 258 | #402 審查後續 | 改期 | Fingerprint、NamedSetInfo 照舊 | 下一次動 Kernel 讀取面的批，或 #407 實作時一起看 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 259 | 互動提示資料化 | 已完成（原列已標） | #473 |  | 刪除 |
| 260 | #407 後續 | 不做 | 沒有讀維修通道的工具；有了再定 |  | 刪除 |
| 261 | CI 下載重試 | 已完成（這次查到） | e8420aac0（download_retry.py） |  | 刪除 |
| 262 | unit 組成 (C) | 改期 | gyo_product_units 還在用；要不要做等使用者 | 第 1 步可單獨先做；開卡時機待使用者 | `v8-product-pvp-extraction-coop` 合併後：問使用者要不要做 |
| 263 | 肢體傷害：加手臂 | 改期 | 資料化已做（#587）；feature-lines 肢體傷害那行 | G3 左手 IK 合併後 | 功能線總覽 |
| 264 | 加手臂後核心 PvP 也判到手臂 | 改期 | 同一批的前置決定 | 加手臂形狀的批開卡前先定 | 功能線總覽 |
| 265 | 部位傷害延後三件 | 改期 | 同上 | 第一個對玩家開部位血池的模式開卡前 | 功能線總覽 |
| 266 | 部位血池沒真正用過 | 改期 | 同上 | 第一個對玩家開部位血池的模式開卡前 | 功能線總覽 |
| 267 | 部位傷害畫面沒人看過 | 改期 | 併進下一次請使用者看畫面的清單 | 下一次請使用者看對戰畫面時一起看（撤離第 1 個 PR 或之後） | `v8-product-pvp-extraction-coop` 合併後：交測試卡 |
| 268 | 部位判定兩項整理 | 改期 | M1 把怪物加進候選目標 | (a) M1 把怪物加進射擊的候選目標時；(b) 要加第四種形狀，或 PV3 要存形狀的歷史時 | `v8-product-pvp-monster-body` 合併後：核對這張卡做了沒有，沒做的另開 |
| 269 | PV3 延遲補償 | 改期 | feature-lines／批次表 Engine 機制清單已有同一項 | 肢體傷害（G6）之後 | 功能線總覽 |
| 270 | 突變數量的增長判準 | 已完成（這次查到） | #576 起每個 PR 有上限與選取，數量不再直接決定時間 |  | 刪除 |
| 271 | 數 find 次數的掃描 | 已完成（原列已標） | #581 |  | 刪除 |
| 272 | 第 5 批開頭的守衛 | 不做 | gyo_expect_links 已有（tests/common/authority/CMakeLists.txt:42）；其餘是防誤用的守衛，AGENTS §3 不加 |  | 刪除 |
| 273 | 三個守衛的 .. 路徑 | 已完成（這次查到） | 5b880da4b |  | 刪除 |
| 274 | kernel_guard K6 標頭分支 | 不做 | 守寫法的守衛；沒有症狀，要拿掉時在 AUD 一起看 |  | 刪除 |
| 275 | world_logging 登記函式 | 已完成（原列已標） | kernel-diagnostics-exchange |  | 刪除 |
| 276 | LogWorldLabel 各抄一份 | 改期 | 仍在；使用者 11-23 定另開小批、一直沒開 | 另開小批，不併進 KR（KR 卡建議、主會話判，2026-11-23） | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 277 | 頂層目錄清單 | 已完成（原列已標） | #368 |  | 刪除 |
| 278 | plugins 不在 code page 根 | 已完成（這次查到） | #368 起讀 GyoSourceRoots.txt |  | 刪除 |
| 279 | examples 的 DI 11 | 已完成（原列已標） | #368 |  | 刪除 |
| 280 | asset 建置側鏡像 | 已完成（原列已標） | 12-12 核對 |  | 刪除 |
| 281 | os.md 根的寫法 | 已完成（原列已標） | c2185934 |  | 刪除 |
| 282 | orchestration example 不示範診斷 | 不做 | 沒有需要的產品 |  | 刪除 |
| 283 | O-13 補同執行緒兩個 World | 已完成（這次查到） | orchestration.zh-Hant.md:60 已由 exchange 與 port-lend 補寫 |  | 刪除 |
| 284 | CaseTiming 的 Note() | 改期 | 仍沒有呼叫者（CaseTiming.cpp:234） | 下一次動 os 測試的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 285 | loses no signal 掃描 | 不做 | 研究性質，使用者沒定；沒有症狀 |  | 刪除 |
| 286 | os Invariant 8 沒有測試守 | 不做 | AGENTS §3 不加防誤用守衛 |  | 刪除 |
| 287 | os.md 的 host shader tool 豁免 | 改期 | 沒有照判決改：os.md:218、:486、:493 仍寫；#315 已合併 | **R2a #315 一起改**（主會話 2026-11-24 判：shader 工具在 `plugins/sdl_gpu` 照 R4，例外已無對象） | `v8-arch-gyo2-milestone-1` 合併後：交圖書管理員 |
| 288 | 遊戲目錄規則 | 已完成（原列已標） | #368 |  | 刪除 |
| 289 | MirrorTests 瘦身 | 已完成（原列已標） | #368 |  | 刪除 |
| 290 | README、creating_games 是舊內容 | 改期 | README.md、creating_games.md 最後一次改是 11-23 | 圖書管理員 | `v8-arch-gyo2-milestone-1` 合併後：交圖書管理員 |
| 291 | RejectedSpawn 回傳值含 hook 輪 | 已完成（這次查到） | 43ef230b6（#498）；Executor.cpp:809-821 在 hook 輪之前取值 |  | 刪除 |
| 292 | Relationships 與 Derive 旗標重疊 | 已完成（這次查到） | fb0849dcb（#505）合成一個 Detail::Application |  | 刪除 |
| 293 | HarfBuzz 單檔編譯慢 | 不做 | 兩次加 third_party 都沒成為瓶頸；L1 Linux 建置步驟約 1 分（有快取） |  | 刪除 |
| 294 | hitbox 回溯 | 改期 | 和 269 同一件，併過去 | PvP 移植時，和網路、權威一起設計 | 功能線總覽 |
| 295 | model Module 時機 | 已完成（原列已標） | #313 |  | 刪除 |
| 296 | 骨骼動畫三層 | 已完成（原列已標） | 已定 |  | 刪除 |
| 297 | fbx 帶本機路徑 | 不做 | 已定不處理 |  | 刪除 |
| 298 | 動畫事件 | 已完成（這次查到） | 遊戲已讀 animation_events（model_viewer #501 寫） |  | 刪除 |
| 299 | K 取消、改移植工具 | 已完成（原列已標） | #428 起 |  | 刪除 |
| 300 | R2b 讀 ImageData | 已完成（這次查到） | #319 |  | 刪除 |
| 301 | 角色控制器接縫 | 已完成（這次查到） | physics_3d Shapes.hpp:71 FixInternalEdges |  | 刪除 |
| 302 | FixInternalEdges 預設 ON | 已完成（原列已標） | #312 |  | 刪除 |
| 303 | 重疊方塊由誰保證 | 不做 | navmesh 與 voxel_map 之後沒有出問題；限制已寫在 #312 |  | 刪除 |
| 304 | W 的實機行為 | 已完成（這次查到） | Object_Connect 使用者 11-24 已實機玩過 |  | 刪除 |
| 305 | 角色控制器不放規則 | 不做 | 只記錄 |  | 刪除 |
| 306 | TransformHelper | 不做 | 沒有判定讀姿態 |  | 刪除 |
| 307 | 3D 物理自判四件 | 不做 | 只記錄 |  | 刪除 |
| 308 | I 卡自判六件 | 不做 | 只記錄 |  | 刪除 |
| 309 | Object_Connect 移植 | 已完成（這次查到） | #314、#316、#318、#321 |  | 刪除 |
| 310 | OC 缺口 G3～G6 | 已完成（這次查到） | #308 |  | 刪除 |
| 311 | OC 缺口 G1、G2 | 已完成（這次查到） | Mixer.hpp:54 loop；Object_Connect 音效已接（#318） |  | 刪除 |
| 312 | examples 一例一目錄 | 已完成（這次查到） | examples/CMakeLists.txt 用 GLOB 加目錄 |  | 刪除 |
| 313 | SDL component 死碼 | 改期 | GyoComponents.cmake、CMakePresets.json:50-51 仍在；#561 剛動過 GyoRuntimeDeployment | 重審產品登記機制那批（Object_Connect 移植時） | `v8-product-pvp-extraction-coop` 合併後：開建置小卡（警告旗標） |
| 314 | SDL 3.4.20 | 已完成（原列已標） | 3.4.22（#488） |  | 刪除 |
| 315 | SDL-1 掃描與連結檢查 | 已完成（這次查到） | #461（d91d43c2c） |  | 刪除 |
| 316 | SDL 改回動態 | 不做 | K 已取消；靜態沒有症狀 |  | 刪除 |
| 317 | 副本共用編譯快取 | 已完成（這次查到） | 36498205e |  | 刪除 |
| 318 | AssetLoaderRegistry 沒有讀者 | 已完成（這次查到） | 兩個遊戲與工具都在用（ClientWorld.cpp、GameSound.cpp） |  | 刪除 |
| 319 | 守衛讀法再收斂 | 不做 | 已有 support/source_text.py；剩兩份是守衛自己的，AGENTS §3 不再投入 |  | 刪除 |
| 320 | naming_guard SCAN_ROOTS | 已完成（原列已標） | #368 |  | 刪除 |
| 321 | 三份清單指向 master | 已完成（原列已標） | mech-cleanup |  | 刪除 |
| 322 | LG-6 兩個決定沒有測試 | 改期 | JsonLinesFileSink.cpp:199 照舊 | 下一次動 logging 的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 323 | 實樹陽性對照重疊 | 不做 | 只是重複，沒有害處 |  | 刪除 |
| 324 | 作者寫 WorldGeneration | 不做 | 沒有產品需要 |  | 刪除 |
| 325 | entity_ids 配發器沒登記回滾 | 改期 | EntityIdsModule.hpp:11-12 寫明「由作者」；要確認 PvP 的重跑沒受影響 | 回滾與 entity_ids 一起動的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 326 | 外來編號動配發器範圍 | 已完成（這次查到） | net 握手比對兩邊的 range（Handshake.hpp:55） |  | 刪除 |
| 327 | 條件擋住的讀者拉住保留 | 已完成（這次查到） | #278 6ee8d8b1 |  | 刪除 |
| 328 | kSkeletonOwner 名字過時 | 改期 | Product.cpp:50 仍在；之後 7 批動過 orchestration | 下一次動 orchestration 的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 329 | au-z6-skipped-counted | 已完成（原列已標） | #273；全量 killed |  | 刪除 |
| 330 | Component 決策輸入沒有歷史 | 已完成（這次查到） | 3da22b672（RecordComponentInput） |  | 刪除 |
| 331 | tests／examples 的全名 | 不做 | 1497 處，純寫法；碰到再改即可 |  | 刪除 |
| 332 | 生成世界文件遺留 | 不做 | dev_log 已停寫、進冷庫（#585） |  | 刪除 |
| 333 | 已合併批次的 dev_log 開頭 | 已完成（原列已標） | mech-cleanup |  | 刪除 |
| 334 | loader 失敗訊息的 id 重複 | 改期 | 第三個 loader 早已出現（model、voxel、ui…） | owner asset；第三個 loader 出現前定 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 335 | Mixer 兩份 SPSC 環 | 已完成（這次查到） | 393d0507f（SPSCRing.hpp） |  | 刪除 |
| 336 | au-ctl-stress-reassign 兩次存活 | 改期（觀察中） | 全量 killed | 下一次動 audio 時重看這條突變 | 〈觀察中〉 |
| 337 | 建置層寫死 apps | 已完成（原列已標） | #294 |  | 刪除 |
| 338 | 狀態機測試警告 | 已完成（這次查到） | 警告閘在 L1 是必過，現在全綠 |  | 刪除 |
| 339 | Message 與 Summary | 已完成（原列已標） | #287 |  | 刪除 |
| 340 | 負向編譯樣本空過 | 已完成（原列已標） | #286 |  | 刪除 |
| 341 | 負向編譯骨架三份 | 已完成（這次查到） | 0742a6aac（CompileFailSample.cmake） |  | 刪除 |
| 342 | 游標鍵跟登記順序走 | 不做 | 摘要已不收游標（#287 選 b），影響消失 |  | 刪除 |
| 343 | asset 丟棄件數沒出口 | 已完成（這次查到） | 6ab6d72e6（OnDestroy，WorldAssetModule.cpp:114） |  | 刪除 |
| 344 | 批次表 asset 列 | 已完成（這次查到） | SDL 線已完成 |  | 刪除 |
| 345 | v2 之前的 target 文件 | 改期 | target/README.md:66-69、runtime-composition、assets 仍是舊前提 | 主會話的文件整理（併「v2 之前的 target 文件」那件） | `v8-arch-gyo2-milestone-1` 合併後：交圖書管理員 |
| 346 | 授權告示加 stb | 已完成（這次查到） | T1b #487（GyoLicenses.cmake） |  | 刪除 |
| 347 | catalog 工具照新契約 | 已完成（這次查到） | audio_editor 已不寫 catalog（dff97b785，#508）；AssetBuilder 已在 |  | 刪除 |
| 348 | io 沒人用的介面 | 改期 | IOFwd.hpp、Name()、ctime／atime 都還在；model_viewer 那批動過 io | 下一次動 io 的批照同一判準（該不該存在）處理 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 349 | wake_fallback 逾時 | 已完成（原列已標） | #289、#293 |  | 刪除 |
| 350 | README 的 dev_log 清單 | 改期 | 撞車問題已消失（#585）；但那 60 個連結指向已搬走的 docs/dev_logs/ | 待使用者決定要不要改寫法 | `v8-arch-gyo2-milestone-1` 合併後：交圖書管理員 |
| 351 | or-exch 殘留文字 | 已完成（原列已標） | d7c0dd74 |  | 刪除 |
| 352 | 游標宣告行號漂移 | 不做 | 已進冷庫的當時紀錄，不改 |  | 刪除 |
| 353 | 送時刻是不是跨 Component 規則 | 不做 | 只有混音器一處收這種時刻，規則已在 audio.zh-Hant.md:47、:170 |  | 刪除 |
| 354 | asset 宣告仍寫未定 | 不做 | 已核准的宣告是當時紀錄；現況在 model、image 的架構頁 |  | 刪除 |
| 355 | R-2 前提補 Changed 的說明 | 不做 | R-2 已寫「stamp 除外」 |  | 刪除 |
| 356 | VirtualTime 用 Changed | 已完成（原列已標） | Kernel 說明頁 |  | 刪除 |
| 357 | 事件游標重評 | 已完成（原列已標） | #278 |  | 刪除 |
| 358 | 公開標頭的產品名 | 已完成（原列已標） | 29d27487 |  | 刪除 |
| 359 | OC 直接連 fast_float | 已完成（這次查到） | #328；使用者之後要改再說 |  | 刪除 |
| 360 | frames 允許全部跳過 | 已完成（原列已標） | #320 |  | 刪除 |
| 361 | RenderCommands 註解 | 已完成（原列已標） | 已改 |  | 刪除 |
| 362 | 拖線不鎖游標 | 已完成（原列已標） | #328、#329；使用者試過 |  | 刪除 |
| 363 | JSON 排版輸出 | 已完成（這次查到） | 240c1bddb |  | 刪除 |
| 364 | TextComposition.cursor | 已完成（原列已標） | #326 |  | 刪除 |
| 365 | MeshGeometry 反兩次 | 改期 | camera／render 之後 5 批動過；A2 的 C4 已合併沒回頭看 | B6：下一次動 camera／`MeshGeometry` 的批（候選 D 卡的相機畫面一般化之後）；A2：C4 實作時 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 366 | 霧照陰影衰減 | 已完成（原列已標） | #495 |  | 刪除 |
| 367 | #418 後續 | 部分完成，其餘改期 | (4) 已改（effect_render 已無 HashValue）；(1)(3) 記在 RC-E1-7；剩 (2) | (1)(3) RC-E1-7 動工時；(2) 下一次動 effect_render 的批；(4) #418／#433 誰後合併 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 368 | #439 後續 | 部分完成，其餘改期 | (2) 假想需求不做；(1) kName 仍手寫、Kernel 之後動過 6 批 | (1) 下一次動 Kernel 登記形狀的批；(2) 第一個指向它們的排序出現時 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 369 | 大地圖線 | 不做 | #364 已做到 S5；剩的在批次表 Engine 機制清單 |  | 刪除 |
| 370 | Extract 換來源 | 已完成（原列已標） | #334 |  | 刪除 |
| 371 | 換前台才給連線目標 | 已完成（這次查到） | #332 c83ec4518 |  | 刪除 |
| 372 | 15 個 stale 突變 | 已完成（這次查到） | 全量 stale 0 |  | 刪除 |
| 373 | World 唯一 id | 不做 | 目前不採；要用再議 |  | 刪除 |
| 374 | Gateway 與服務 | 已完成（這次查到） | games/object_fps_pvp/services 已在（#336～#340） |  | 刪除 |
| 375 | 房間 World 與合作／生存 | 改期 | 撤離的第 2、3 個 PR 就是它 | 待排（移植之後） | `v8-product-pvp-extraction-coop` 合併後：核對撤離卡做了沒有 |
| 376 | 遊戲流程框架 | 已完成（原列已標） | #346～#353 |  | 刪除 |
| 377 | 大地圖＋渲染管線 | 已完成（這次查到） | 兩條線都做完（剩項在 Engine 機制清單） |  | 刪除 |
| 378 | 渲染管線全部要做 | 已完成（這次查到） | A～G 已合併 |  | 刪除 |
| 379 | 移植 master 的 tools | 已完成（這次查到） | config/tools.csv 六個工具都登記 |  | 刪除 |
| 380 | 同 userId 頂掉舊連線 | 已完成（這次查到） | #340；pvp-gw-kick-* 全量 killed |  | 刪除 |
| 381 | 資安 | 改期（觀察中） | 使用者：現在不用考慮，上線前再議 | 上線前再議 | 〈觀察中〉 |
| 382 | Gateway UDP 中繼 | 改期（觀察中） | 使用者：先直連；併進資安那一列 | 之後再議 | 〈觀察中〉 |
| 383 | DatagramAddress 改名 | 已完成（這次查到） | f59de50d7 |  | 刪除 |
| 384 | voxel_map_editor 登記 | 已完成（原列已標） | #354 |  | 刪除 |
| 385 | clip-from-world 三處 | 已完成（這次查到） | ac2f7a575 |  | 刪除 |
| 386 | Mesh3d 接作者持有的網格 | 已完成（這次查到） | bfa8e6f83 |  | 刪除 |
| 387 | Respond 先斷舊連線 | 已完成（這次查到） | 54c34fffc |  | 刪除 |
| 388 | Sha256 自己轉 hex | 部分完成，其餘改期 | net 已改；剩 authority Registrations.cpp:79-82 | 下一個碰 net／authority 的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 389 | 視窗模式的 Windows 實機 | 改期 | 程式 fee03b5a3 已做，Windows 沒看過 | **已開卡**（#344）；**實機**：Mac 使用者已看過（2026-11-25「#344我已經在Mac上看過但是，windows還沒有」），Windows 未看 | `v8-product-pvp-extraction-coop` 合併後：併進 Windows 實機清單 |
| 390 | AGENTS §1-5 字面 | 改期 | AGENTS.md:20 仍是舊句 | 風紀委員（規則守門人）下次整理規則時；文字先給使用者看 | `v8-arch-gyo2-milestone-1` 合併後：交風紀委員 |
| 391 | UI 關掉後游標自動交回 | 改期 | ClientWorld.cpp:675-684 仍以 Captured 前後比；I4-ui 等 4 批動過沒對到 | 下一個碰 Client 游標的批次（背包 I4-data 或另開） | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 392 | 效能 HUD 曲線層級 | 不做 | 沒有作者需要 |  | 刪除 |
| 393 | HUD 與 boot_logo 共用 | 改期 | 兩處仍重複 | 下一個碰 `Orchestration`／`render` 介面的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 394 | render 5 個 stale | 已完成（原列已標） | #581 |  | 刪除 |
| 395 | authority_scan 路徑 | 已完成（原列已標） | #581 |  | 刪除 |
| 396 | 效果材質解析收一份 | 改期 | EffectMaterial3d 仍各自解析；render 之後 5 批動過 | 下一個碰 render 材質的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 397 | PlaySounds 抽純函式 | 改期 | ClientWorld.cpp:1430 照舊 | 下一個碰 Client 聲音的批 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 398 | pvp 兩條 stale | 已完成（原列已標） | #459；全量 killed |  | 刪除 |
| 399 | 遠端開槍聲晚到 | 改期 | 和 397 同一批；要使用者決定 | 和 `PlaySounds` 抽純函式同一批，交使用者決定 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 400 | 是不是武器兩種規則 | 改期 | Carried.cpp:24 仍用 Base；沒有修正值所以等價 | 第一個加武器修正值的批 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 401 | sfx 沒寫 groups 印多次 | 改期 | ClientWorld.cpp:3334 註解寫「said once」，但每個事件各印一條，要看實際 | 和 `PlaySounds` 抽純函式同一批 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 402 | 必填審查 (c) 15 處與 G10 | 改期 | G10 在 M1 判；(c) 逐項 | 對應功能有新資訊時逐項判；G10 在 M1（片段集由種類宣告） | `v8-product-pvp-monster-body` 合併後：核對這張卡做了沒有，沒做的另開 |
| 403 | 三個 render 突變 Metal wrong_failure | 改期 | Linux 全量 killed（證實列裡的推測）；剩 Mac 的標註 | 下一個碰 render 突變清單的批（D3 或 C 段後續） | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 404 | 2 個 gateway kick 突變 | 已完成（這次查到） | #470；全量 killed，pvp-loading-ignores-waiting 也 killed |  | 刪除 |
| 405 | render DI 撞號 | 已完成（這次查到） | render.zh-Hant.md 已改號；暫定號見 154 |  | 刪除 |
| 406 | 拳頭沒有 Draw／Hide 片段 | 改期 | 等使用者的動畫包 | 使用者的移動動畫包到了之後，和動畫 4 件同一張卡 | 功能線總覽 |
| 407 | Client 端 Shootable | 不做 | Client 沒有讀它 |  | 刪除 |
| 408 | target==0 多一種意思 | 改期 | 怪物是第二種可射擊的東西 | 怪物線 M 系列或第二種可射擊物的批 | `v8-product-pvp-monster-body` 合併後：核對這張卡做了沒有，沒做的另開 |
| 409 | IsDragPair 和 Bevy 不同 | 已完成（這次查到） | picking-p5-p6-declaration 第 297 行已判「不改」（Bevy 自己前後不一；使用者 Q1＝A），#524 |  | 刪除 |
| 410 | CanvasPoint 由遊戲重算 | 改期 | InventoryView.cpp:176 仍在 | 下一次動 `world_ui` 座標或 picking UI backend 的批 | `v8-product-pvp-inventory-ui-layout` 合併後：核對還在不在，剩的另開背包小卡 |
| 411 | Esc 取消拖曳 | 已完成（這次查到） | #524 讀碼：cancel_drag_key 的設計行為 |  | 刪除 |
| 412 | CarriedIn 與 ItemTree 重複 | 改期 | Carried.hpp:152 仍在；#591 動過 | 下一次動 `CarriedOf` 的批 | `v8-product-pvp-loot-tables` 合併後：核對還在不在，剩的併 object_fps_pvp 的純淨 Code Review |
| 413 | Query 型別兩個名字 | 改期 | ItemTree.hpp:48 仍兩名 | 下一次動 `Wielding.hpp` 的批，統一成一個名字 | `v8-product-pvp-loot-tables` 合併後：核對還在不在，剩的併 object_fps_pvp 的純淨 Code Review |
| 414 | 放棄後 Match 才起好 | 不做 | 最多空跑 60 s，不影響正確性 |  | 刪除 |
| 415 | bake 收 --config | 不做 | 沒有多設定產生器的需求 |  | 刪除 |
| 416 | report 的 result 與 cached | 不做 | 格式已核准，重疊無害 |  | 刪除 |
| 417 | errno 對應重複 | 改期 | DatagramSocket.cpp、PollingFileWatch.cpp 等仍各寫 | 下一次動 `engine/modules/os/` 的 POSIX adapter 錯誤對應的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 418 | PlayedMatch 改 options struct | 改期 | WorldTestSupport.hpp:536、:939 照舊；5 批動過同檔 | 下一次動 `tests/object_fps_pvp/world/WorldTestSupport.hpp` 的 `PlayedMatch` 建構子或 `BuildMatch` 的批 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 419 | Combat 複本 | 已完成（原列已標） | limb-damage-data |  | 刪除 |
| 420 | present::ClientView 沒有呼叫者 | 改期 | HitFeedback.hpp:168 仍在；ClientWorld.cpp 動過 7 批 | 下一次動 `games/object_fps_pvp/src/present/HitFeedback.cpp` 或 `ClientWorld.cpp` 的 `PlaceCamera` 的批，或下次 object_fps_pvp 的純淨 Code Review | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 422 | E-b 審查三件（DefaultCodec 寬度） | 改期 | (2) FieldCodec.hpp:612 仍收所有算術型別，直接複製 long 時 Windows 與 Linux 寬度不同；現在有沒有產品這樣用沒查；#527 沒併 | (2) 下一張動 `DefaultCodec` 或 net 協議版本的卡（net 通道卡、#527 都升 `kNetProtocolVersion`，動工時判要不要併）——**#527 升到版本 8 時沒併**（#527 沒動 `DefaultCodec`、核准頁沒提，2026-12-19 主會話查），下一次是協議版本 9，和 #530 (6) L5 一起看；(1)(3) 下一次動 net Client 端 diff 套用的卡 | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 423 | 4 條 render stale | 已完成（原列已標） | #581 |  | 刪除 |
| 424 | #505 Kernel 結構後續 | 改期 | 登記後 Kernel 沒動過 | 下一張動 `ApplySync`／Kernel 關係套用的卡；(2) 也可在下一次加 Relationship 測試時做 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 425 | D3D12 逐 device 配對 | 不做 | 沒有觀測過 |  | 刪除 |
| 426 | Linux Vulkan 驗證層 | 不做 | Windows 已有 D3D12 驗證層；要時再做 |  | 刪除 |
| 427 | #520 留下五件 | 改期 | 登記後沒動過；撤離合作會碰開房流程 | (1)(3) 下一次動開房／loading 頁流程的批；(2) 下一次動 rooms 服務的停止；(4)(5) 下一次寫用到 `FakeGateway` 或讀房間重試的測試；`GatewayErrorText` 那行：下一次動大廳錯誤文字 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 428 | render 純函式共用 | 改期 | LayersOf 等照舊 | 下一次改這些規則，或出現第六份 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 429 | PickOrder layer 具名 | 改期 | 照舊 | 下一次動 `picking` 的 `Hits.hpp` | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 430 | I4-ui 色塊與 tooltip 字色 | 改期 | 等 #518（leftovers 已認得） | 「gyo.ui 執行期顏色」卡 #518 合併後（#518 已延到搬 master 之後） | 「gyo.ui 執行期顏色」卡 #518 合併後（#518 已延到搬 master 之後） |
| 431 | ContentPath 內容路徑的一段 | 改期 | 照舊 | 第二個工具也要這種路徑換算時，或 AB-adopt 開卡時 | `v8-product-pvp-extraction-coop` 合併後：開工具共用骨架卡 |
| 432 | 轉換器表由組裝端注入 | 不做 | 三個以上轉換器才需要；沒有症狀 |  | 刪除 |
| 433 | T2 屍體焦點卡資訊行 | 改期 | 開卡前請使用者選名字或固定字 | 功能第 1 輪之後：撤離的第 3 個 PR（`v8-product-pvp-extraction-coop`）合併後（主會話 2026-12-22；PR 開了再補號碼）；開卡前先請使用者選死者名字或固定字「死体」 | `v8-product-pvp-extraction-coop` 合併後：開屍體焦點卡資訊行卡（開卡前先請使用者選死者名字或固定字「死体」） |
| 434 | 焦點提示用 SystemSet | 改期 | 沒有 FocusSet | 下一次加新的焦點種類時 | `v8-product-pvp-extraction-coop` 合併後：object_fps_pvp 的純淨 Code Review 帶入 |
| 435 | 遊戲用 Engine 預設字型 | 改期 | catalog 仍指 fonts/BIZUDPGothic | 撤離的第 3 個 PR（`v8-product-pvp-extraction-coop`）合併後（兩張都改 `ClientWorld.cpp`；主會話 2026-12-22 改期。原本等的五個 PR 12-17 起都已合併，當時漏列） | `v8-product-pvp-extraction-coop` 合併後：開遊戲改用 Engine 預設字型卡 |
| 436 | overlay 沒字型＝啟動錯誤 | 改期 | 照舊；設定頁卡碰同一塊 | #526 合併後，下一次動 `engine/modules/world_performance_overlay` 的批 | `v8-product-pvp-settings-page` 合併後：核對還在不在，剩的由 Module 審核卡帶入 |
| 437 | StartCutscene 等依賴就緒 | 改期 | DepartureView.cpp:89-93 只看 Get(timeline)，沒等依賴；載入段 :217 已等，實際會不會晚到沒看過 | 下一次動 `DepartureView.cpp` 過場開始／播放段的批；或實際看到過場開頭的素材（音效、model）比 timeline 晚到、開頭缺聲或缺畫面 | `v8-product-pvp-extraction-coop` 合併後：開過場小卡（和功能線總覽的「過場的產品接上景深」一起） |
| 438 | AssetView 加 State(AssetRef) | 改期 | FollowState 仍在（TimelineModelModule.cpp:31） | 下一次動 `timeline_model` 或 `AssetView` 的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 439 | 渲染 G 六項 | 改期 | 照舊 | (1)(2)(3) 下一個加後處理效果或 prepass 的批；(4)(5) 下一次動 `world_timeline` 種類的批；(6) 下一次大改 `sdl_gpu` 測試的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 440 | commit 標題寫成中文 | 不做 | 只記錄 |  | 刪除 |
| 441 | I4-ui 七項 | 改期 | #592 正在改背包頁；inv_search 等仍在 | (1)(4) 下一次動背包頁或倉庫頁的批；(2) 下一次動 gyo.ui 的 tooltip 或 picking UI backend 的批；(3) 下一次動背包畫面，或量測顯示 Client 每幀成本有問題時；(5) 下一次動倉庫頁或存檔讀寫的批；(6) 下一次動暫停或指標的批；(7) 下一次動背包拖放或請求回饋的批 | `v8-product-pvp-inventory-ui-layout` 合併後：核對還在不在，剩的另開背包小卡 |
| 442 | #526 T4 後續 | 部分完成，其餘改期 | (7) 不處理；(4)(5)(10) 工具、其餘 Engine | (1)(2)(3) 下一次動 world_ui／Engine ui 的批；(4)(5) 工具共用骨架待開卡（功能線第 7 節）；(6)(8)(9) 下一次動 AssetStore 的批；(10) 下一次動工具測試入口的批；(12) 下一次動 text 公開介面的批；(7) 不處理 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 443 | #526 字型段不改的 | 部分完成，其餘改期 | D3、D6 假想需求不做；剩 D4 與整理 | D3 有作者要 ImGui 不帶 Engine 字型時；D4 下一次動 world_imgui 錯誤回報的批；D6 加圖示字型時；其餘下一次動 default_fonts／text 的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 444 | #517 留下六件 | 部分完成，其餘改期 | (1) #595 已修；(3)(4) 要有場景；剩 (2)(5)(6) | (1) 已開卡：批次 `v8-product-pvp-respawn-yaw`（使用者 2026-12-22）；(2) 下一次動 net clock sync 的批，或第一位要調參數的作者；(3) 第一個「World 不走 step 時也要顯示對手」的場景；(4) 第一個要在 net Client 上 pause 的產品；(5) 下一次動這一案；(6) 下一次動 pvp 突變目錄的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 445 | 重生比延遲短吃到舊輸入 | 改期 | 要動 wire；和下一次協議版本一起 | 第一個 `respawn.seconds` 小於 1 秒的產品規則 | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 446 | 高延遲看不到自己和別人 | 改期 | RTT 約 283 ms 以上永遠看不到，不報錯；區網外試玩前必修 | 第一次區網以外的試玩之前 | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 447 | #530 net 通道後續 | 改期 | #527、#541 兩批動過都沒做 | (1)(2) 下一次動 resync、confirm 佇列容量或 epoch 保留的批；(3)(4)(7)(8)(9) 下一次動 net 通道或登記 API 的批；(5) 伺服器不再是受信任端時；(6) 下一次要升協議版本時一起做——**#527 升到版本 8 時沒做（`739d7311f`），下一次是版本 9**。2026-12-19 #527 卡回報：(1) 已被 #527 觸發（`SendJoin` 送不出時也走「下一幀 `ApplyReplication` 再要」）但沒補測試，條件仍是下一次動 resync 的批；(2) #527 動過 `heldUntilAsked` 與 epoch，是否碰到這條路徑未查證 | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 448 | macOS VSync 關仍 56 FPS | 改期 | 使用者定搬 master 後 | 功能第 1 輪之後：撤離的第 3 個 PR（`v8-product-pvp-extraction-coop`）合併後（主會話 2026-12-22；PR 開了再補號碼）（使用者 12-17：「效能先不用了。等搬完master再處理。」；搬 master 是 #539，已合併） | `v8-product-pvp-extraction-coop` 合併後：開 macOS VSync 卡 |
| 449 | #531 DiffReset 五件 | 改期 | 照舊（confirmedStamp、askedWhole 14 處） | F-1 下一次改 `Replication.hpp` 的 `LedgerEntity` 或 `DiffCursor`；F-2 下一次改 `ReadClient` 的參數或 `DiffReset` 的 wire 格式；F-3 下一次在 `DiffReplicationTests.cpp` 加 `DiffReset` 相關案例；F-4 第一個帶多個複製元件、其中一個是 Diffable 的點名產品；F-5 下一次改名或整理 `Replication.cpp` | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 450 | Module 級審核 | 改期 | 本輪結構列都匯到這裡 | 功能第 1 輪之後：撤離的第 3 個 PR（`v8-product-pvp-extraction-coop`）合併後（主會話 2026-12-22；PR 開了再補號碼）。原觸發：搬 master 之後，#539 已合併（使用者：「搬到master後，做一個模塊級別的機制和設計審核」）；開不開卡、誰審由主會話排。**試審**（`world_time`、`ui`＋`world_ui`、`net`）已在搬 master 準備卡先做（使用者 12-18 在該卡：「先出一版，我會去看的。而且我們會圍繞這些設計進行套路。可以的話，給出一個整體架構圖（日文）。」）；總結與架構圖 `engine-module-map.ja.svg` 已隨 PR #534 合併。**試審第一版的所有項目（U1～U7、S4、標準校正 S1～S13、可直接排修的 7 項含機制級 MA-net-1、整潔級 18 項）也排在搬 master 之後**（使用者 12-18：「這些東西先記住排在搬到master後面」，`-1218-module-audit-pilot-after-move`）；起點＝`module-audit-pilot.zh-Hant.md`。全量審核加跨 Module 匯總（使用者 12-18：「全量審核時加上跨 Module 匯總那一步」，`-1218-module-audit-cross-summary`；做法在標準第 3 節：每組一次、最後總的一次，Opus／high、和各 Module 審核者分開，代號 `MA-cross-<n>`）。全量開卡時帶上搬 master 準備卡 12-18 的回報：試審樣本只有 3 個、由卡片挑，32 項不能推算全量；發現都是讀碼推論，修之前先寫重現的失敗測試（例 MA-net-1）；D 類 0 項要等改成追來歷（S10）後再看 | 開 Module 審核卡。功能第 1 輪之後：撤離的第 3 個 PR（`v8-product-pvp-extraction-coop`）合併後（主會話 2026-12-22；PR 開了再補號碼）。原觸發：搬 master 之後，#539 已合併（使用者：「搬到master後，做一個模塊級別的機制和設計審核」）；開不開卡、誰審由主會話排。**試審**（`world_time`、`ui`＋`world_ui`、`net`）已在搬 master 準備卡先做（使用者 12-18 在該卡：「先出一版，我會去看的。而且我們會圍繞這些設計進行套路。可以的話，給出一個整體架構圖（日文）。」）；總結與架構圖 `engine-module-map.ja.svg` 已隨 PR #534 合併。**試審第一版的所有項目（U1～U7、S4、標準校正 S1～S13、可直接排修的 7 項含機制級 MA-net-1、整潔級 18 項）也排在搬 master 之後**（使用者 12-18：「這些東西先記住排在搬到master後面」，`-1218-module-audit-pilot-after-move`）；起點＝`module-audit-pilot.zh-Hant.md`。全量審核加跨 Module 匯總（使用者 12-18：「全量審核時加上跨 Module 匯總那一步」，`-1218-module-audit-cross-summary`；做法在標準第 3 節：每組一次、最後總的一次，Opus／high、和各 Module 審核者分開，代號 `MA-cross-<n>`）。全量開卡時帶上搬 master 準備卡 12-18 的回報：試審樣本只有 3 個、由卡片挑，32 項不能推算全量；發現都是讀碼推論，修之前先寫重現的失敗測試（例 MA-net-1）；D 類 0 項要等改成追來歷（S10）後再看 |
| 451 | od-win-connreset-on | 改期 | 原觸發不成立：全量只在 Linux 跑，win32 的 66 條沒有地方跑 | 下一次動 `mutations.json` 或 net 的 Windows socket 的批；改成 `"win32"` 後在 Windows 跑一次確認 killed；**平台值已改**（#576 `1bf83d244`）；剩「在 Windows 跑一次確認 killed」：下一次里程碑的全量執行 | `v8-arch-gyo2-milestone-1` 合併後：開其他平台突變的可行性小卡 |
| 452 | #527 世代閘門後續 | 部分完成，其餘改期 | (6) 已做；其餘 5 項照舊 | (1) 下一次動 Object_PvP 的 legs／Client 測試的批；(2) 下一次動 net 測試工具的批；(3)(4)(5) 下一次動 net 加入閘或 `Replication`／`ServerHost` 結構的批（搬 master 之後；本週不加新功能）；(6) 已處理（使用者 2026-12-19「MatchInfo 的重複欄位現在處理了吧，反正突變還在跑」） | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 453 | 警告旗標 132 檔 | 改期 | 現在 133 檔 | ~~搬 master 後，和 #528 的警告對齊同一批~~ → 功能第 1 輪之後：撤離的第 3 個 PR（`v8-product-pvp-extraction-coop`）合併後（主會話 2026-12-22；PR 開了再補號碼）；原觸發 #545，已合併（主會話 12-20：`harness-hooks` 的 Mac 段用 cache 變數加 `-Wshadow`，不動這 132 個檔） | `v8-product-pvp-extraction-coop` 合併後：開建置小卡（警告旗標） |
| 454 | 機制台帳清點流程 | 已完成（這次查到） | (1)(3) card-flow 第 9 節；(2) 本報告第 2 步已人工核對 |  | 刪除 |
| 455 | Python 突變自動產生 | 已完成（原列已標） | #579 |  | 刪除 |
| 456 | 漏抓率看不到被切的 | 改期 | 本次分母 0 就是這件事，見第 4 步 | 下次動 `ledger.py`（`v8-arch-gyo2-harness-mutation-tool-fixes` 動了 `ledger.py`，沒做這一項：要把各 PR 被切的清單存進台帳，是新功能） | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 457 | 改 README 會多選 | 不做 | 方向安全、沒有超過 30 條的實例 |  | 刪除 |
| 458 | PathUtils 兩條漏測 | 改期 | PathUtils.cpp 登記後沒動過 | 下次動 `engine/core/io/src/path/` | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 459 | find 剛好一次 | 已完成（原列已標） | #581 |  | 刪除 |
| 460 | platform 由 BuildModel 帶 | 改期 | #594 動過 selection.py 沒做 | 下次動 `selection.py` 的平台判定，或容器以外也要用平台選取時 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 461 | mutation-select 七項重構 | 部分完成，其餘改期 | (a)(b)(f)(g) 已無；剩 (c)(d)(e) | 下次動 `catalogs.py`；(a)(b)(f)(g) 程式裡已經沒有（`v8-arch-gyo2-harness-mutation-tool-fixes` 核對），剩 (c)(d)(e)，是重構，沒有錯誤的結果 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 462 | C++ 測試側不對稱 | 不做 | 結構；第三個語言才有意義，併 477 |  | 刪除 |
| 463 | catalog 不算 fixture 的前提 | 不做 | 只是前提說明，寫在程式註解即可 |  | 刪除 |
| 464 | 兩個測試模組的假漏測 | 已完成（原列已標） | #594 |  | 刪除 |
| 465 | 常數降權範圍 | 改期 | 原觸發（全量）給不出答案：全量不含自動突變，見第 4 步 | 下一次里程碑全量 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 466 | 上限不分語言 | 不做 | 還沒有某語言全被切的 PR |  | 刪除 |
| 467 | 9 條漏測 | 部分完成，其餘改期 | selection.py:768 已補（#594）；剩 #545 的 8 條 | 下次動各自的檔；`selection.py:768` 那條**已補**（`v8-arch-gyo2-harness-mutation-tool-fixes`），剩 #545 的 8 條 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 468 | base 只動文件也重跑 L1 | 不做 | 設計取捨；主會話已有不插隊的做法 |  | 刪除 |
| 469 | find 剛好一次有三份 | 改期 | #594 判過沒併 | 其中一份的判定要改時（`v8-arch-gyo2-harness-mutation-tool-fixes` 核對：修掉 `ledger.find_span` 對結尾換行多算一行之後，三份的行範圍一致，剩 CRLF 處理的差別；合併要動 `find_replace.py` 與檢查的訊息） | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 470 | 拿掉不是 UTF-8 的機制 | 改期 | #594 動過 catalogs.py 沒做 | 下次動 `catalogs.py`（和 :452 (c) 同一次） | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 471 | catalogs.py 檔頭匯入者 | 改期 | #594 動過沒補 | 下次動 `catalogs.py` | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 472 | 清單樣式兩份 | 改期 | #590、#594、#597 動過沒收 | 下次動 `merge_step.py` 或 `catalogs.py` | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 473 | 批次標記程式兩份 | 改期 | 照舊 | 下一次動 `tools/cold_store.py` | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 474 | 兩條 DI 寫 L1 三平台 | 改期 | json J-3、text TX-8 仍在；改條文要使用者核准 | 下次動這兩份規格 | `v8-arch-gyo2-milestone-1` 合併後：交圖書管理員 |
| 475 | selection.py 空格路徑 | 已完成（原列已標） | #594 |  | 刪除 |
| 476 | 巨集 include 看不到 | 改期 | 照舊 | 改這兩個設定標頭的 PR，或下次動 `selection.py` 的 include 解析 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 477 | 突變工具結構整理 | 改期 | 照舊；單獨一批，不塞進小卡 | 加第三個語言物件，或 `selection.py` 再有一批要改超過 200 行時 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 478 | 分類鍵不含平台 | 改期 | 現在只在 Linux 跑突變；開始在別的平台跑就會碰到 | 台帳第一次出現同一個 commit 上兩個平台都存活、但原因不同的突變 | `v8-arch-gyo2-milestone-1` 合併後：開其他平台突變的可行性小卡 |
| 479 | 沒有案例的測試檔不重選 | 改期 | 照舊 | 下次改突變選取時，或這種檔的改動造成一次漏檢 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 480 | 配錯執行檔 | 改期 | 照舊 | 自動突變的存活裡，第一次出現因為配錯執行檔的 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 481 | 自動突變的平台 | 改期 | 同上 | 第一次在 Windows 上跑突變，或自動突變的存活裡出現這個平台沒編譯的檔 | `v8-arch-gyo2-milestone-1` 合併後：開其他平台突變的可行性小卡 |
| 482 | 四個小缺口 | 改期 | 照舊 | 下次動 `selection.py`、`ledger.py` 或 `run_mutations.py` | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 483 | mutation.ledger Windows 慢 | 不做 | run 51261013215：33.5 s，門檻 60 s |  | 刪除 |
| 484 | selection.py 9 個測試缺口 | 改期 | 照舊；第 4 步的抽樣依據 | 下次動 `selection.py` | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 485 | selection.py 5 個測試缺口 | 已完成（原列已標） | #594 |  | 刪除 |
| 486 | harness 審核後續 | 已完成（原列已標） | #597 |  | 刪除 |
| 487 | lldb | 已完成（原列已標） | card-flow 第 11 節 |  | 刪除 |
| 488 | classify 不檢查 id | 改期 | 照舊 | 下一次動 `tests/common/mutation/ledger.py` 的批 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 489 | Mac 起不了程式時沒有替代 | 改期 | 照舊 | 下一次動 `build/ci/local/local_check.py` 或 `tests/common/mutation/container_run.py` 的批，或 Mac 再次停擺時 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 490 | 卡片轉告使用者的話 | 已完成（原列已標） | #600 |  | 刪除 |
| 491 | 要不要加 hook 提醒 | 改期（觀察中） | 再漏一次就做（主會話對使用者的承諾） | 文字規則寫進 card-flow 之後，再發生一次卡片沒轉告的時候 | 〈觀察中〉 |
| 492 | SplitMix64 四份 | 改期 | 寶箱卡剛加第四份 | 出現第五份，或下一次動 Engine 那三份之一的批 | `v8-product-pvp-loot-tables` 合併後：核對還在不在，剩的併 object_fps_pvp 的純淨 Code Review |
| 493 | 分段留著的幾點 | 改期 | (a) 估時對不到自動突變，這次全量沒有自動突變所以沒受影響 | 里程碑 `milestone-1` 結案後，由主會話開一張突變工具小卡，和同樣寫這個觸發的列一起做（#594、#598 動過這裡卻沒對到這列，12-23 改寫） | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 494 | #558、#579 沒分類 | 已完成（原列已標） | #598 |  | 刪除 |
| 495 | 只宣告 macOS 的 service | 不做 | 沒有這種產品 |  | 刪除 |
| 496 | releasing 寫有兩項實機證據 | 改期 | docs/releasing.zh-Hant.md:146、:307、:321 與實際不符，照做會失敗 | 下次改 `docs/releasing.*`，或下次發 `object_fps_pvp` 之前 | `v8-arch-gyo2-milestone-1` 合併後：交圖書管理員 |
| 497 | 冷庫漏搬 | 已完成（原列已標） | #590 |  | 刪除 |
| 498 | 擋下就停要不要寫進規則 | 已完成（這次做） | 使用者 12-23 同意，寫進 card-flow 第 7 節 |  | 刪除 |
| 499 | mutation.selection 超時 | 已完成（原列已標） | #588 |  | 刪除 |
| 500 | image tag 收一份 | 改期 | 觸發（#556）已到沒做：local_check.py:453、container_run.py:593 | `harness-mutation-cost` 動工時 | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 501 | object_connect macOS 冷建置 | 已完成（原列已標） | 不做 |  | 刪除 |
| 502 | SetLevel 原子性沒測試 | 不做 | 沒有確定化工具 |  | 刪除 |
| 503 | Product.cpp 自己的 Register | 改期 | 照舊 | 下次動 orchestration 的批 | `v8-product-pvp-extraction-coop` 合併後：Module 審核卡帶入 |
| 504 | 新 Peer 帳本的 epoch | 改期 | NetModule.cpp:108 仍在；#541 同批動過 | 下次動 net 的批 | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 505 | ready 兩份紀錄 | 改期 | 照舊 | 下次動 net 的 ready／`PeerReady` 的批 | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 506 | 訊息 epoch 兩個來源 | 改期 | 照舊 | 同上 | `v8-product-pvp-extraction-coop` 合併後：開 net 協議小卡 |
| 507 | 沒有實際 rollback 的觀測點 | 不做 | 只有一個測試需要 |  | 刪除 |
| 508 | 文件引用舊 AGENTS | 已完成（原列已標） | #547 |  | 刪除 |
| 509 | CI 讀不到 case 數 | 不做 | 沒有人需要；改判定的檢證改用 CTest 數 |  | 刪除 |
| 510 | Mac ccache base_dir 與改擋 | 改期 | 使用者定功能之後；本機檢查 Mac 段 53／53 通過 | 這一輪新功能之後，或下一張動 `local_check.py` 的卡 | `v8-product-pvp-extraction-coop` 合併後：開本機檢查小卡（ccache base_dir 與 push 關卡改擋） |
| 511 | 突變目錄的文字 | 改期 | 仍有 19 處「10.x」；#598 動過沒改 | 里程碑 `milestone-1` 結案後，由主會話開一張突變工具小卡，和同樣寫這個觸發的列一起做（#594、#598 動過這裡卻沒對到這列，12-23 改寫） | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 512 | merge_step 小問題 | 改期 | #594、#597 動過沒全收 | 下一次動 `tools/merge_step.py` 的批；(1)(5) 要同時動 `ledger.py` | `v8-arch-gyo2-milestone-1` 合併後：開突變工具小卡 |
| 513 | 逐條核對選到的都跑了 | 不做 | 還沒發生過 |  | 刪除 |
| 514 | 不可發布工具 --runtime | 改期 | GyoTools.cmake:117-124 照舊；現在六個工具都可發布，沒有觸發過 | 下一次動 `GyoTools.cmake` 或 `gyo_copy_runtime_dlls` 的批 | `v8-product-pvp-extraction-coop` 合併後：開建置小卡（警告旗標） |
| 515 | game 非主執行檔 | 改期 | 照舊 | 下一次動 `GyoGameProject.cmake` 或 `gyo_copy_runtime_dlls` 的批 | `v8-product-pvp-extraction-coop` 合併後：開建置小卡（警告旗標） |
| 516 | 漢字標號 | 已完成（原列已標） | #570 |  | 刪除 |
