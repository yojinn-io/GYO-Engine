# GYO2 功能線總覽（2026-12-09 起）

使用者 2026-12-09：「你下次做東西可以先把整條線記下來，我看到你可以封存背包卡，我都還以為做完了呢。」「其他的功能也是一樣的。」

一條功能線分成多張卡時，整條線列在這裡：已合併、進行中、排隊（已定要做、未開卡或等前置）、更後面。單張卡做完能封存，不代表線做完；說「可以封存」時一併說這條線還剩什麼。合併後改狀態，不刪列。Engine 純機制在 `rebuild-batch-plan.zh-Hant.md` 的〈機制層總覽〉〈渲染管線線〉，這裡不重列。主會話維護。

- 初版基準：`origin/gyo2` `df9589974`。狀態以 git 的 merge commit 為準，PR 開關用 gh 查；日期是 merge commit 的日期。各線「依據」列 merge hash、PR 號與 HANDOFF 代號；文件與 git 不一致處標「衝突」，以 git 為準。

## 0. 背包線（統合 inventory-integration、I4 統合 inventory-i4-integration）

```text
背包線（統合 inventory-integration、I4 統合 inventory-i4-integration）
├─ 已合併
│  ├─ I1（含 W1）｜武器規則表、物品定義、物品實體、裝備欄、子彈是物品
│  ├─ I2｜地上的物品、撿起
│  ├─ 存檔批 #404｜進場的「身上」（存檔、上繳 wire）
│  ├─ 商人 #411｜商人給物品
│  ├─ I4-net #415｜N1 跟隨實體可藏、N2 每 tick 新實體上限
│  ├─ I4-data #432｜容器、背包穿戴格、「身上」是一棵樹
│  ├─ I4-move #450（2026-12-09）｜ItemRequest：搬、拆、丟、撿進容器
│  ├─ player bundle 單一出處＋CorpseMatch 改用 PlayedMatch #503（2026-12-16，`127f1c2d6`）｜玩家必備 component 收成一處；待開卡 4 條在〈後續小事〉（搜 #503）
│  └─ 安全屋 S4 倉庫頁 #448｜▲▼ 與按鈕，不是拖放（I4-ui 改成同一套拖放，`-1210-474-i4-ui-q2-a-stash-drag`）
├─ 進行中（2026-12-09 使用者「全部開」）
│  ├─ I4-death #476｜屍體、死亡與離場的場地規則、Depart 遞迴（local_78be620d，2026-12-10 動工前核准，宣告修訂 4 `f3e1aa54e`；**2026-12-11 合併** `5306448d2`〔`-1211-merge-476-495-491`〕；交出去的三件見批次表〈後續小事〉）
│  ├─ I4-search #475｜翻找、N2 上限、N 人翻找量測（local_513e0a4d，2026-12-10 動工前核准，宣告修訂 7 `1abc6c321`；**2026-12-11 合併** `58fa26f0a`；剩屍體一案：I4-death 已合併、本卡已封存，**2026-12-12 開卡**「任務卡」翻找認屍體〔`-1212-open-four-followup-cards`〕；**2026-12-17 #504 合併** `bc91d676c`〔`-1217-merge-504`〕；待開卡 T2 屍體焦點卡資訊行〔#504、#474 都合併後；先由使用者選死者名字或固定字「死体」〕、T3 焦點提示 System 用 SystemSet 排序〔下一次加新的焦點種類〕）
│  ├─ I4-ui #474｜**2026-12-17 已合併**（`447d71b86`，`-1217-merge-474`）｜背包畫面、拖放、hover tooltip〔自動大小＋上限，用卡 2 的機制〕（local_83d2c4ed，2026-12-10 動工前核准，宣告修訂 9 `0223fbe29`＋格名翻譯〔`-1210-approve-474-start`〕，PR 選 A 兩段同一個 PR；實作等 #450 重構卡、卡 1、卡 2、I4-search；第二段（拖放與「游標下是哪一格」）等 Kernel 傳播卡 → picking Module，Q1 `-1210-474-i4-ui-q1-picking-module`）
│  ├─ 卡 1 焦點卡 #473｜提示 line ID、item.json 加顯示欄位、每種物品 hash（local_47be3643；**2026-12-11 合併** `5c2293bbd`〔`-1211-merge-473-spirv-b`〕；整理候選見批次表〈後續小事〉「焦點卡（#473）的三件」）
│  └─ 卡 2 gyo.ui #472（2026-12-10 合併，`d9be46bd9`）｜文字換行、binding 決定顯示與位置、框依內容自動大小＋上限（`-1210-merge-472`）
├─ 排隊
│  ├─ #450 重構卡｜純淨 Code Review #1–8、#11（local_cc1f257c；宣告 PR #483 動工前核准、Q1 A／Q2 A（`-1210-approve-483-start`）；19 h；實作排在 I4-death、I4-search 合併之後；卡 1 不等它〔`-1210-card1-before-refactor`〕）
│  ├─ **#512 已合併（2026-12-17，`b40ebad0e`，`-1217-merge-512`）**：物品套用 executor 重構（`local_2235a479`）｜#483 合併前核准頁第 5 節（純淨 Code Review #2 撿起不走 plan→apply、#4 步內數量三份→以樹為唯一來源由一個 executor 一次套完、#5 同步撿起又丟下回 `OutOfReach`；併入小項 #7、#9、#10、#13、#14、#15；#8 不加 Assert、`HeldPlace` nit 只記錄）；觸發：**#506 合併後**（`MoveItems` 簽名一起整理），且 #483 已合併；#5 的前提＝研究卡 local_83da49c2 的結論，已由 #498（同步點照淨結果）在 12-13 合進 gyo2；`-1212-483-merge-approval-3-5`
│  └─ picking 研究卡 → picking Module（研究 #479 2026-12-11 合併 `c34eb5a8e`）｜指標交互（Pointer、backend、hover／pressed、事件與冒泡、拖放），2D／3D／UI 共用（含主選單等一般 gyo.ui、和 focus 的分工）；I4-ui 拖放的前置（`-1210-picking-module-research`，研究卡 local_450edea3，PR #479 已合併，修訂 1 `4bc459491`，Q2＝C 兩種都發〔`-1210-479-q2-c-and-kernel-propagation`〕、Q3＝A〔`-1210-479-q3-a-pressed`〕、Q4＝A hover 與焦點分開〔`-1210-479-q4-a-hover-focus-split`；補充題＝A canvas 的 `hover_moves_focus`，`-1210-479-q4-sup-a-hover-moves-focus`〕、Q5＝A 拖曳門檻＋預設值放在資料〔`-1210-479-q5-a-defaults-in-data`〕、Q6＝A 2D／3D backend 各自獨立單位、做完 P1～P6〔`-1210-479-q6-a-backend-units`〕、Q7＝A 預設放開時觸發〔`-1210-479-q7-a-activate-on-release`〕、Q1＝B（跟 #482）；估約 44 h〔修訂 9：P1 10、P2 11、P3 5、P4 12、P5／P6 各 3〕，不含 Kernel 傳播卡）
│     ├─ P1 picking 函式庫（型別、`StepPicking`，11 h）｜local_dbb1580b，PR #485 動工前核准、Q1 A（`-1210-approve-485-start-q1-a`）；**2026-12-11 合併**（`ad13ecc90`，DI PK-1～PK-6 與動工後偏離 D9～D12 隨合併核准）
│     ├─ Kernel 推送式事件沿 ChildOf 傳播（#481 **2026-12-11 合併** `fc46b3666`）｜picking P2 的前置（先後選 B：P1 與它並行，它合併後才開 P2，`-1210-479-order-b-kernel-first`）；在 I4-ui 第二段的關鍵路徑上；研究 #481 定 Q1 D（沿一種關係、可 StopPropagation，約 15 h）、Q2 不可改內容（逐層計算交給 System）、Q3 承諾順序〔`-1210-481-propagation-d-noedit-order`〕；宣告修訂 1 動工前核准（`-1210-approve-481-start`），local_1513837d 已封存（2026-12-11）
│     ├─ UI 節點模型（B：每個 UI 元素一個實體，約 60 h；`-1210-482-ui-node-model-b`）｜研究 #482 完成；local_f00dade8 實作宣告 PR #482 修訂 1（78 h）動工前核准（`-1210-approve-482-start`），local_f00dade8 實作中；picking Q1＝B，P3 等它與 P2 合併；拆兩個 PR：PR-1＝B1＋B2、PR-2＝B3～B5（`-1210-482-split-two-prs-b`）；**PR-1 2026-12-11 合併** `40893ee2b`，**PR-2 #491 2026-12-11 合併** `31b0bb85b`（`shown` 新意思接受）；P3 只等 P2
│     ├─ P2 World 端：`world_picking`、輸入對應、Message／Trigger 登記、`PickingInteraction`、設定資料檔｜前置 #481 已合併（2026-12-11）；**2026-12-12 合併**（PR #496，`c75c6827d`，`-1212-merge-496`；Q2～Q5＝B）；（local_7f1c9a06）P2 宣告要先查 `world_asset` 的載入時點——作者設定檔不一定在第一幀前讀完，決定「等讀完再開始」或「先用 Engine 預設值」（研究頁第 4.6、10 節）；事件型別已寫 `using PropagateAlong = Kernel::ChildOf;`，#481 若改名照改（P1 宣告第 4.6 節）
│     ├─ P3 UI 的 backend｜**2026-12-12 合併**（PR #507，`fac5da0e4`，`-1212-merge-507`；DI UI-1 補、UI-12、UI-13）；**前置到齊**（P2 #496 2026-12-12 合併；#482 PR-1 2026-12-11 合併 `40893ee2b`）；**2026-12-12 開卡**（使用者「P3 開卡」，「任務卡」picking P3 UI backend local_5073cf83，Opus／high，先寫宣告；上段，純淨 Code Review Fable／high）；**2026-12-12 動工前核准**（PR #507 宣告修訂 1，8 h、停 12 h，`gyo.ui` v5 加 `pickable`，`-1212-approve-507-start`）；合併後觸發 P4 開卡與 I4-ui 第二段
│     ├─ P4 一般 gyo.ui 的指標互動改走 picking（按鈕、滑桿、hover 外觀、UI-RC3 遮擋）｜**前置到齊**（P3 #507 2026-12-12 合併）；**2026-12-12 開卡**（使用者「P4 開卡」，「任務卡」picking P4 local_a7b8d2d2，Opus／high，先寫宣告；上段，純淨 Code Review Fable／high；`-1212-open-picking-p4`）；**2026-12-12 動工前核准**（宣告修訂 1，PR #509，第 0 步讀設定檔收斂放在 P4，估 16.5 h、停止線 25 h；`-1212-approve-509-start`）；brief 帶 P3 宣告第 6 節六列、`gyo.ui` v6、拆 `UiRootState`（〈後續小事〉#491 那列）、「讀設定檔第三份」那列（P4 開卡之前）、命中用哪一幀
│     └─ P5 2D sprite、P6 3D 物理的 backend｜**2026-12-16 開卡**（`local_b8ca9ff6`，先寫宣告）；**12-16 動工前核准**（#524，Q1＝A 兩個都做 13.5 h、Q3 射線＋共用 `PointerRays`，偏離研究 F0）；**#524 已合併（2026-12-17，`4a3767271`，`-1217-merge-524`）**；待開卡（觸發見 #524 宣告第 13 節）：mesh 射線 backend `mesh_picking`（6～8 h，第一個要點「畫出來的 mesh」而非 collider 的產品或工具，例 `model_viewer` 點 mesh／骨頭）、產品接上 picking（第一個用指標點 2D sprite 或 3D 物件的產品卡，例安全屋改滑鼠點物件）、2D `Shape2d`／2D mesh 點選（2～3 h，有 2D 產品點名要用時）；照研究 #479 定的先後；I4-ui 第二段（拖放）的 picking 前置（P1、#481、P2、#482、P3）已到齊（2026-12-12）；#474 本身仍等 #483 等前置；brief 帶 P3 宣告第 10 節的 Esc 注意事項
├─ 進行中（2026-12-22）
│  └─ 背包與裝備畫面改版（UI 01）｜`local_1d21ee17`，`v8-product-pvp-inventory-ui-layout`，**動工前核准** `-1222-inventory-ui-approved`；兩個 PR
└─ 更後面
   ├─ I5 格子、轉向、重量
   ├─ I6 護甲｜I7 戰利品點
   ├─ 物品的標籤與效果（#471 第 4.5 節方向；形狀和修正值批 S10、技能線一起定）
   └─ 背包完成後重新設計數值分布（`-stat-layout-redesign-after-inventory`）
```

---


## 1. 安全屋線（研究 #414；第一期 #421 宣告、第二期 #463 宣告）

```text
安全屋線（研究 #414 第 7 節：第一期 T／E1／S1／S3／S4，第二期 S0／E2／S5／S2）
├─ 已合併
│  ├─ 研究 #414（2026-12-04）｜World 怎麼切、上繳與寫回時點、遠征資料、分兩期
│  ├─ E1 #421（2026-12-03）｜房間與單人房的「地圖」改成遠征，只跑第一段；含第一期宣告
│  ├─ T #431（2026-12-05）｜場地規則層 entry；訓練圖空手進場、不讀不寫存檔
│  ├─ S1 #441（2026-12-05）｜安全屋：不受傷、友傷欄、商人／倉庫箱／出發口、全員開門結束一段
│  ├─ S3 商人 #411（2026-12-05）｜按 E 交流頁 → 取引頁，全部放得下才給（宣告＋實作同一個 PR）
│  ├─ S4 倉庫頁 #448（2026-12-06）｜身上 ↔ 倉庫放進取出，每次搬動寫存檔（見背包線）
│  ├─ S0 #463（2026-12-09）｜PvP 的 Match 在同一程序換兩次 World 的測試（不出貨）；含第二期宣告
│  └─ E2 #469（2026-12-10，`9093e8aec`）｜同一個 Match 換到下一段 World、Client 跟著換、出貨 safehouse_team 改兩段（含過場 B4、B5；`legsPlayed` 暫行）
├─ 進行中
│  └─ （無）
├─ 排隊
│  └─ 換掉 `legsPlayed` ··· **已完成**（併在 #527 裡做，2026-12-19 合併 `2528e3ff5`）
└─ 更後面（正式地圖那一期，和怪物、AI、掉落、解謎一起）
   ├─ **2026-12-22 開卡**（S5、S2 同一張：`local_669329e6`，`v8-product-pvp-extraction-loop`，**動工前核准** `-1222-extraction-approved`；三個 PR：單人〔#591 已合併〕、生存〔進行中〕、合作）
   ├─ S5｜單人照同一份遠征走多段、單機存檔規則；生存撤離後的本機安全屋（D20 A 屬這批）
   ├─ S2｜撤離點、撤離後依模式（合作等候／生存回本機安全屋）、結算彈框、第二輪上繳；出貨第二段改 field
   ├─ 安全屋的 Goxel 圖（使用者做，S2 前給；換圖時重放 scene 三組、出生點、出發過場相機鍵）
   ├─ 任務白板（安全屋互動之一；2026-12-26 研究完成、五題已定，見遊戲流程線）
   └─ P2 安全屋音效 S21～S25（見音效線；未排）
```

依據：
- 研究分批：`research/safehouse-prep-phase-research.zh-Hant.md` 第 7.1、7.3 節。
- E1：#421 merge `49de83e55`，分支上的 commit `2c0480953`（E1 實作）；#421 PR 說明寫 T、S1、S4 當時還在等，後來各自開 PR。
- T：#431 merge `30ea0eb96`；HANDOFF `v8-arch-gyo2-safehouse-t-q1-q3`、`-1205-merge-431`。
- S1：#441 merge `3575639d1`；`-safehouse-s1-shipped-asserts`、`-1205-merge-440-441`。
- S3：#411 merge `52ac28627`（分支有 `5bcc33848` 實作）；`-1205-merge-411`。
- S4：#448 merge `2275e05b4`；`-1206-merge-448`。
- S0：#463 merge `4b23bb7d3`，分支 commit `af3c3df1f`（S0 測試 `LegSwitchTests.cpp`）；`-approve-463-safehouse-phase2`、`-1209-merge-463`。
- E2：#469 merge `9093e8aec`（2026-12-10）；PR 說明「前提：#463（S0）合併済み」。B4／B5 歸 E2：`safehouse-phase2-declaration.zh-Hant.md` 第 12 行（分支 `claude/gyo2-expedition-legs`）。
- GameFlow 3.2：`-approve-463-safehouse-phase2` 末段；已補（`8b508e6c8`）。
- S5／S2 排程：`-safehouse-phase2-render-c4-cards`（S5 要 D20、S2 要正式地圖）；`-core-first-training-safehouse`。
- Goxel 圖：`v8-research-art-gap-q1-q5` Q2 A。
- 任務白板：研究第 7.2 節末段；批次表〈遊戲流程規格帶出的功能〉「新功能、未開卡」。

---

## 2. 遊戲流程線（主菜單、模式與規則、訓練圖、PvPvE 路徑）

```text
遊戲流程線（流程框架卡 → 模式配置 → 地圖就是地圖 → 遠征）
├─ 已合併
│  ├─ #346（2026-11-26）｜主菜單 World 與場景切換
│  ├─ #347（2026-11-26）｜單人
│  ├─ #349（2026-11-26）｜多人接 Gateway（大廳 → 房間 → 遊戲）
│  ├─ #351（2026-11-26）｜讀取畫面、準備完了、開始前的相關性
│  ├─ #353（2026-11-26）｜設定頁
│  ├─ #355、#360（2026-11-26）｜房間準備的延遲修正、LAN 實機試玩 8 項修正
│  ├─ 模式配置 #367（2026-11-28）｜各系統由模式資料決定開不開（「核心 PvP」留成一個模式）
│  ├─ arena 規則拆出 #379（2026-11-28）｜arena 只留地圖類欄位，規則進模式表、身體進角色資料
│  ├─ 門與交互骨架 #375（2026-11-29）｜E 開關門、Map／Scene 分開
│  ├─ 地圖就是地圖 #422（2026-12-04）｜場景物件永遠照地圖生成；規則分共通・端・隊伍三層（兩軸組合）；宣告＋實作
│  ├─ 訓練圖撿槍 I2 #401（2026-12-01）｜地上擺槍與子彈、撿起（見背包線）
│  ├─ E1 #421、T #431｜房間選遠征；訓練圖不存檔（見安全屋線）
│  ├─ 壞靶修正 #451（2026-12-06）｜打壞掉的靶子不出命中標記
│  ├─ GameFlow 文件（commit adb177f54，2026-12-06）｜安全屋 → 進場 → 戰場 → 撤離 → 安全屋 的節點
│  └─ 滑鼠靈敏度 #521（**2026-12-16 合併** `6fca95ef9`，`-1216-merge-521`）｜設定頁「マウス感度」0.10～3.00，倍率乘 `MouseRadiansPerCount`；不截圖（`-1216-521-no-screenshot`）
├─ 進行中
│  └─ （無；E2 #469 2026-12-10 合併，見安全屋線）
├─ 排隊
│  └─ 已完成（2026-12-27 設定頁與開發者模式；12-28 效能顯示改用控制台命令 #676，只剩 Windows 實機的結果）：設定頁層級分類重整＋開發者模式（驗證層＋完整日誌）；一併收 #521 留下的暫停頁調整、靈敏度 X／Y 分開、反轉 Y、範圍外的值怎麼顯示、測試改用依 id 移焦點、設定頁改用排版容器（#521 核准頁第 4 節）｜前置都到齊（#539、#500）；排程：可隨時並行，等使用者說開（`-1222-features-round1`；原觸發 `-1216-settings-scope-b`）
└─ 更後面
   ├─ S5、S2｜單人多段；撤離與回程、結算彈框（見安全屋線）
   ├─ 合作模式出貨與等待分支（過場 B3；合作 together 現在只在測試）
   ├─ 正式地圖 PvPvE（怪物、Boss、寶箱〔I4 容器〕、任務）
   ├─ 任務白板與任務系統｜2026-12-26 研究完成、五題已定（`v8-product-pvp-quest-puzzle-q1-q5`，`local_b5ccd5c3`）；先後：QB1 → QB2 → PZ1 → PZ2 → QB3 → QB4
   │  ├─ QB1 `v8-product-pvp-quest-core`｜任務檔、存檔版本 3、接受／交付／獎勵的判定；沒有畫面｜**2026-12-26 動工前核准**（`v8-product-pvp-quest-core-approved`）
   │  ├─ QB2 `v8-product-pvp-quest-board`｜白板、任務頁、第一種任務物品｜等 QB1、物件互動第 3 批、任務頁的設計稿
   │  ├─ QB3 `v8-product-pvp-quest-kill`｜照種類累計擊殺、隊伍規則｜等 QB1、結算頁第 2 個 PR、怪物本體第 2 個 PR、撤離合作、正式地圖有怪物
   │  └─ QB4 `v8-product-pvp-quest-mark`｜「碰到目標」｜等 QB3、PZ1
   ├─ 黑洞天空 `v8-product-pvp-black-hole-sky`｜2026-12-28 第 1 個 PR 核准動工（`local_43af1eba`）；第 2 個 PR 是時間到時幾秒的演出，動工前再核准
   ├─ **後備計劃**：時間到了不馬上失敗（使用者 2026-12-28，原話「這個記載後備計劃中」）｜還可以撤離，但持續扣血或湧出怪物，最後更刺激。現在選的是「規則不變、演出幾秒再結算」；玩過覺得太平淡時再拿出來談。要先有：足夠的怪物（M2、M3）、撤離與合作等待的規則重談、平衡重調；演出沿用黑洞天空第 2 個 PR；要另寫宣告（`pvp-black-hole-sky-declaration.zh-Hant.md` 第 9 節 Q1 B）
   └─ 解謎｜同一份研究
      ├─ PZ1 `v8-product-pvp-puzzle-gate`｜開關的狀態、條件、門記住要求、第一個謎題｜等物件互動第 4 批（正式地圖有可用的房間，研究第 8 節）
      └─ PZ2 `v8-product-pvp-puzzle-key`｜要鑰匙的鎖與提示｜等 PZ1
```

依據：
- #346 `6515d5e6b`、#347 `94074984d`、#349 `7fb0c4378`、#351 `cd7ee16ba`、#353 `d5fa04739`、#355 `06d690703`、#360 `3516aebb3`（PR 標題由 gh 查；HANDOFF `v8-arch-gyo2-next-game-flow-not-harness`、批次表〈後續小事〉流程框架那一列）。
- #367 `99e20ae33`（`v8-arch-gyo2-mode-config`）；#379 `306169699`（`-arena-rules-split`）；#375 `0322c45b2`（`-interact-door-decisions`）。
- #422 `9b3b59275`，分支 commit `3bcf29bba`（三層規則、刪 modes）、`3a8b8d438`（scene 照地圖放）；HANDOFF `-map-is-map`。
- #401 `9b29dba74`；#451 `90af0fe3d`（`-target-hit-marker-fix`、`-1206-merge-451`）。
- GameFlow 文件：commit `adb177f54`（`games/object_fps_pvp/docs/game-flow.zh-Hant.md`）；HANDOFF `-game-flow-doc`、`-open-i4-move-and-game-flow-commit`。
- 合作分支：`cutscene-product-deploy-shot-declaration.zh-Hant.md` 第 732 行 B3。
- 滑鼠靈敏度、設定頁重整＋開發者模式：HANDOFF `-1216-settings-scope-b`、`-1216-500-validation-b`。
- 任務白板、解謎、Boss、寶箱：`-game-flow-spec-1202`、`-core-first-training-safehouse`；批次表〈遊戲流程規格帶出的功能〉。

---

## 3. 動畫線（研究 #363、#423、#460；動畫 Profile #462）

```text
動畫線
├─ 已合併
│  ├─ model Module #313、#317（2026-11-24）｜骨架、片段、取樣姿勢的 Engine 函式庫
│  ├─ PvP 移植 #327（2026-11-25）｜角色、骨骼動畫、viewmodel、骨頭 hitbox
│  ├─ 研究 #363（2026-11-27）｜三層、IK、姿勢組；W 線 E1／E2／G1～G6 的分批
│  ├─ E1＋E2 #377（2026-11-28）｜逐骨權重混合、additive、CrossedEvents、two-bone IK（Engine）
│  ├─ UAL2 #395（2026-11-30）｜加 Universal Animation Library 2 素材
│  ├─ 研究 #409（2026-12-02）＋第三人稱持握 #410（2026-12-04）＋#430 測試修正｜依手上的東西換第三人稱姿勢
│  ├─ 研究 #423（2026-12-04）｜骨骼動畫需求盤點（Q1～Q5：8 方向、依部位受擊、多段死亡、商人、怪物用方塊）
│  ├─ 研究 #460（2026-12-08）｜動畫統一資源管理與資料驅動組合（Q1～Q5、F1）
│  ├─ Linux 突變工具 #466（2026-12-10，`1b93a5d7e`）｜Linux 容器跑突變完整重跑
│  └─ 動畫 Profile #462（2026-12-10，`b297a034d`）｜Engine `animation`＋`animation_model`、PvP 改用 Profile 與骨遮罩、具名持握（M4）、淡入淡出
├─ 進行中
│  └─ （無）
├─ 排隊
│  └─ #462 的後續：步槍走路／換彈／舉鏡走路片段（等素材）、淡入值（使用者在場看畫面調）、review 候補（批次表〈後續小事〉）
└─ 更後面
   ├─ 使用者的移動動畫包（跑、跳、8 方向；UAL 骨架）｜到了才開卡
   ├─ 動畫 4 件一張卡｜G3 左手 IK、G4 事件 → 聲音改 CrossedEvents、衝刺接線、拳頭沒有 Draw／Hide 時不出警告（等移動動畫包）
   ├─ 8 方向移動混合（#423 Q1 A，素材使用者準備）
   ├─ 依部位受擊片段（#423 Q2 A，DOOM 3 式）｜未排
   ├─ 多段死亡片段（#423 Q3 A，素材使用者找）｜未排
   └─ 怪物動畫（先用方塊；第一隻 Hooded spirits，使用者之後給模型與動畫）→ 怪物線的「有模型的怪物」（批次表〈後續小事〉；使用者 12-26：先用方塊，之後他用工具處理模型，所以和工具第 3 步一起做）
```

依據：
- #313 `b61967263`、#317 `e2d6e93ab`、#327 `8df69ee13`、#363 `afa5d10a9`、#377 `feaf7ff22`、#395 `9848bc452`、#409 `e728f69ac`、#410 `51a04c14c`、#430 `5e164c87f`、#423 `034246184`、#460 `26117f3f0`。
- HANDOFF：`v8-arch-gyo2-skeletal-animation-layers`、`v8-research-anim-inventory-q1-q5`、`-animation-profile-q1-q5`、`-1208-merge-460`、`-approve-462`、`-1209-462-s6-s7-s13-keep`、`-1209-462-full-mutation`（改 B：等 Linux）、`-1209-approve-466-linux-mutation`（範圍 1130 → 551）。
- #462 OPEN、draft（gh）；PR 說明列 M0～M5 與 L1 run 48187692410。
- #466 OPEN、draft（gh）。
- 移動動畫包與 4 件：`-anim-locomotion-set-from-user`、`-anim-wait-and-i4-move`（7-1 A）；拳頭 Draw／Hide 是使用者 2026-12-06 定的（同一筆 7-1）。
- 依部位受擊、多段死亡：只有 #423 的決定，HANDOFF 與批次表沒有排程（所以寫「未排」）。

---

## 4. 武器與戰鬥線（W 線；研究 #363、#365、#380）

```text
武器與戰鬥線
├─ 已合併
│  ├─ 研究 #380（2026-11-28）＋套用 #381（2026-11-29）｜武器模型拆檔與資料夾結構
│  ├─ E1＋E2 #377（2026-11-28）｜混合、IK（Engine，見動畫線）
│  ├─ 研究 #365（2026-11-27）｜肢體傷害規則與判定、PV3 時機
│  ├─ 頭上名字與血條 #372（2026-11-29）、名字遠距離與撃殺命中標記 #400（2026-12-01）
│  ├─ I1 #390（2026-12-01）｜含 W1 武器規則表 weapons.json、武器實體掛裝備欄（見背包線）
│  ├─ 換槍 #384（2026-12-03）｜Patchwood AK（第二把）與換槍
│  ├─ 空手揮拳 #397（2026-12-05）｜沒拿槍開火就揮拳、長按 F 收槍、開槍聲掛在武器上
│  ├─ 揮拳修訂 20 #437、審查處置 #447（2026-12-05）｜空手撿起照一般換槍、開槍聲與換彈聲同一對齊模型
│  └─ 壞靶修正 #451（2026-12-06）
├─ 進行中
│  └─ 具名持握（hold type）｜由 #462 的 M4 吸收，不另開（見動畫線）
├─ 排隊
│  └─ （無已定未開的卡）
└─ 更後面
   ├─ G3 左手 IK、G4 CrossedEvents｜等移動動畫包（見動畫線）；G3 開批時判 `SolveTwoBoneIK` 要不要回傳「到達／夾住／沒做事」（E2 #377 純淨 Code Review 的候選，構不到握點時會用到）
   ├─ G6 部位傷害｜部位資料化（跟種類走，`-monster-u1-a`）、欄位模型：**已合併**（#587，merge `c4dc79f3a`，2026-12-22）；同日開卡（`local_a8b74339`，`v8-product-pvp-limb-damage-data`，**動工前核准** `-1222-limb-data-approved`）；手臂形狀留到 G3 之後
   ├─ G5 手臂量測｜調膠囊半徑與倍率（G6 已於 #587 合併，可排）
   ├─ 加手臂｜四個膠囊、部位 `arm` 加在表的最後、Match 端跑 IK，另有狀態效果 (Z4)；**開卡前先定**：玩家只有一份部位表，加了以後核心 PvP 也會判到手臂——核心 PvP 另用一份玩家種類（要 M1 的種類表），或加模式覆寫（`limb-damage-data-declaration.zh-Hant.md` 第 8.2 節）｜觸發：G3 左手 IK 做完
   ├─ 對玩家開部位血池的模式｜開卡前先處理：斷掉的部位再挨打時傷害怎麼轉移 (Z2)、沒有總血量的角色、模式規則 `health`（同一份宣告第 9 節 Q1-A、Q2-A）；`PartHealth` 會複製給所有人，但 Client 還沒有程式讀它，也沒在出貨資料上試玩過（#587）｜觸發：第一個對玩家開部位血池的模式開卡前
   ├─ PV3 延遲補償（hitbox 回溯）｜**2026-12-28 使用者決定做，寫宣告中（`v8-product-pvp-lag-compensation`）**；原定：G6 之後、第一個用手臂判定的模式試玩之前；回溯開關與上限由模式資料帶（預設參考 250～500 ms，實值 LAN 量），核心 PvP 關、S5 基準不動（`v8-arch-gyo2-limb-damage-decisions` L2）；歸 Engine 還是遊戲未判 →〈機制層總覽〉
   ├─ 加第三把武器｜未排（排在持握類型之後；持握已併入 #462 M4）
   └─ 小事：「是不是武器」兩處規則（加武器修正值時）、遠端開槍聲晚到要不要跳過、Shootable／ShotRecord（第二種可射擊物時）
```

依據：
- #380 `19a3caade`、#381 `ba02aa578`、#365 `6a0e2beaf`、#372 `242c2b190`、#400 `e709368a3`、#390 `6edddf264`、#384 `cdd3402ee`、#397 `efeb9dd2a`、#437 `60007b475`、#447 `8c2054a2c`、#451 `90af0fe3d`。
- HANDOFF：`-weapon-switch-approved`、`-weapon-data-merge-into-i1`、`-unarmed-punch-approved`、`-1205-merge-397`、`-1205-merge-437`、`-unarmed-punch-review-a`、`-limb-damage`、`-limb-damage-decisions`。
- 持握併入 M4：`-animation-profile-q1-q5` Q4 A；批次表〈遊戲流程規格帶出的功能〉「持握類型」2026-12-08 改。
- G 系列內容與前後：`animation-layers-ik-stance-research.zh-Hant.md` 第 8 節；肢體傷害 (3) 與 PV3 原本在批次表〈後續小事〉，2026-12-23 移到上面。
- 第三把武器：HANDOFF 第 745 行附近（`-tp-holding-dev-log-q3`）「排在『加第三把武器』之前」；批次表寫「那一批還沒排」。
- 小事：批次表〈後續小事〉#447 兩列、#451 一列（`target==0`）；Client 端 `Shootable` 判不做（Client 沒有讀它）。

---

## 5. 怪物與 AI 線（研究 #412）

```text
怪物與 AI 線（整條排在正式地圖那一期）
├─ 已合併
│  └─ 研究 #412（2026-12-04）｜怪物是什麼、AI、感知與尋路、網路、掉落；U1～U6 已定
├─ 進行中
│  └─ （無）
├─ 排隊
│  └─ （無已開的卡）
└─ 更後面
   ├─ M1｜角色表、怪物實體、生成點、被打與死亡（還不會動）；G6 的部位資料已於 #587 合併；**2026-12-23 開卡**（`local_f6654239`，`v8-product-pvp-monster-body`，寫宣告中）
   ├─ N1 尋路｜工具烘 navmesh（Recast，只在工具）＋navigation Module；和 M1 並行；**2026-12-23 開卡**（`local_ceb23b8d`，`v8-arch-gyo2-navigation`，**動工前核准** `-1223-navigation-approved`，三批；第 1、2 批已合併〔#604、#618、#620、#623〕，第 3 批〔門〕延後，`v8-arch-gyo2-navigation-3-deferred`） →〈機制層總覽〉
   ├─ M2｜資料化階層狀態機＋效用選擇、感知、直線移動與近戰｜**2026-12-26 動工前核准**（`v8-product-pvp-monster-brain-approved`，`local_045bd72a`），三個 PR，等怪物本體第 2、3 個 PR
   ├─ M3｜接尋路（門當成牆，`-navigation-3-deferred`）、睡著／錯開、相關性；Linux 量 N 隻。**撤離圖放怪物之前**：「剛好 1 m 寬、對面高 0.5 m」的溝會讓怪物停住（退得回來），撤離圖 12 處、`kiriyu_town_graybox` 40 處、`biome` 2 處，由路徑繞開或解決（怪物大腦卡 2026-12-28 用 3D 模型掃過，不是遊戲程式；清單在主 checkout `build/evidence/v8-product-pvp-monster-brain/map-scan/scansim.out`）
   ├─ M4 掉落｜屍體容器、掉落表、局種子擲骰；**2026-12-26 開卡**（`local_3ad5fcf6`，`v8-product-pvp-monster-loot`，寫宣告中），程式等怪物本體第 2、3 個 PR 與 #628
   ├─ M5｜拿武器的怪物、進 PV3 歷史
   └─ Boss｜旅館的主人；研究完成、五題 2026-12-26 已定（`v8-research-boss-q1-q5`；`local_b6051849`），宣告 `b6101945e`，動工未核准；排在怪物大腦（M2）之後、和平滑地面並行
```

依據：
- #412 `6c8954cbc`；`research/monster-ai-research.zh-Hant.md` 第 9.1、9.2 節。
- HANDOFF：`v8-arch-gyo2-monster-u1-a`、`-monster-ai-download-u2-u6`（U2 A、U3 A、U4 A、U5 C、U6）、`v8-research-anim-inventory-q1-q5` Q5（方塊佔位、功能照做）。
- 第一隻怪物：`v8-research-art-gap-q1-q5` Q4 A（Hooded spirits，方塊約 1×1×1.5 m）。
- 時程：`-core-first-training-safehouse`。
- 掉落與 I7：背包線「更後面」I7；研究第 6.1 節。

---

## 6. 過場動畫線（產品側；Engine 批見〈機制層總覽〉）

```text
過場動畫線（研究 #373 → Engine 批 #416 → 產品批）
├─ 已合併
│  ├─ 研究 #373（2026-11-30）
│  ├─ Engine 批 #416（2026-12-04）｜timeline 機制 →〈機制層總覽〉
│  ├─ 產品批 A #443（2026-12-08）｜安全屋出發的過場；「好了」＝loading 完成且過場播完或跳過，權威端只在同步點等
│  └─ loader 宣告引用（Engine，**2026-12-16 開卡** `local_29920dd3`，**12-16 動工前核准**，**12-17 已合併** #523 `ec8c32503`，`-1217-merge-523`）→〈機制層總覽〉
├─ 進行中
│  └─ （無；B4、B5 併在 E2 #469，2026-12-10 合併）
├─ 排隊
│  ├─ 待開卡｜產品場景檔改經 asset store 載入｜觸發：下一次改 `LoadGameContent` 的場景讀取段，或產品要在執行中載入新場景（#523 宣告）。**2026-12-26 使用者同意觸發順延到工具設計第 8 步〔新地圖〕**（`v8-arch-gyo2-tools-level-objects-approved`；G2 改到場景讀取段時不做這件）
│  └─ 待開卡｜過場的產品接上景深（硬切時設相機旗標）｜前置都到齊（#525、#539）｜觸發：功能第 1 輪之後：撤離的第 3 個 PR（`v8-product-pvp-extraction-coop`）合併後（主會話 2026-12-22；PR 開了再補號碼）
└─ 更後面
   ├─ B1｜撤離口接過場｜觸發：要做第一支撤離過場時（`v8-product-pvp-extraction-loop` 宣告第 4.4 節判不做）
   ├─ B2｜上繳存檔的時機改到按 E（撤離側按 E 就結算由 `v8-product-pvp-extraction-loop` 做）｜觸發：進場的 loading 期間斷線造成問題，或動出發流程時
   ├─ B3｜合作的等待分支（合作模式那一批）
   ├─ 渲染 G 景深＋動態模糊（Engine，排在 D3 之後）→〈機制層總覽〉
   └─ CG 2D 圖（loading 背景、主選單、結算插圖；#464 Q1）
```

依據：
- #373 `a965a1d2a`、#416 `1b2dc93f9`、#443 `420f91344`（分支 commit `3c9e1ee0e` 等，含實作與測試）。
- HANDOFF：`-cutscene-product-u1-u4`、`-cutscene-product-approve-r2`、`-cutscene-r1-b`、`-cutscene-loading-principle`、`-cutscene-rev3-approve`（範圍 A，B1～B5 另開批）、`-1208-merge-443-455`。
- B1～B5：`cutscene-product-deploy-shot-declaration.zh-Hant.md` 第 730～737 行；B4／B5 歸 E2 見安全屋線的依據。
- **衝突**：批次表〈機制層總覽〉第 52 行、表格第 69 行寫「產品批等 S1」；S1 #441 已在 2026-12-05 合併，產品批 #443 已在 2026-12-08 合併（git）。

---

## 7. 工具線（#428 宣告、T0～T5）

```text
工具線（移植 master 的 tools）
├─ 已合併
│  ├─ voxel_map_editor CLI（大地圖 #342 S3、#354 登記）｜烘焙、.gox 匯入、合成圖
│  ├─ 宣告 #428（2026-12-08）｜T0～T5 的拆批與順序、Q1～Q4
│  ├─ T0 #434（2026-12-08）｜Dear ImGui 三列、相機綁定、預覽、檔案對話框、嵌入字型
│  ├─ 三個原始碼掃描 #461（2026-12-09）｜T0 合併觸發的 SDL 與層界掃描
│  ├─ T1a audio_editor CLI #477（2026-12-10，`84d6d2667`）｜info、convert
│  ├─ T1b audio_editor GUI＋第一個 release 工具的打包 #487（2026-12-11，`6b677411f`）
│  ├─ shell 命令層 Module #497（2026-12-12，`36e28a207`）｜研究 #492「同一個操作只有一個入口」：命令表、CLI 解析、JSON Schema；audio_editor、voxel_map_editor 改走它；待開卡 5 項在〈後續小事〉（搜 #497）
│  ├─ T2 voxel_map_editor 最小可用版｜照 Goxel 操作；抽出共用 plugin（選擇窗記帳、關窗提示）（工具卡 local_b805c545，2026-12-11「開始 T2」）；PR #490 L1 已過，**2026-12-11 使用者選先不合併**，等「研究卡」工具的操作層與 MCP 定形狀（`-1211-490-hold-tool-ops-research`）；形狀已定（`-1211-imgui-tool-window`），共用 plugin 改名 `imgui_tool_window`（`plugins/imgui_tool_window/`，`8a640b043`），改名後 L1 run 48743975953 三平台綠；**2026-12-12 合併** `4ca33b1f6`（`-1212-merge-490`）；工具卡 12-12 最後回報 T2 完成，審查留下 5 件已搬進批次表〈後續小事〉
│  ├─ 物品資料庫的編輯器 #502（2026-12-16，`5c8065478`）｜中間文件 `gyo.item_db` v1；核准頁第 2 節 9 項照建議不改（`-1216-502-section2-as-recommended`）
│  └─ AssetBuilder AB-bake #515（2026-12-16，`f65644b00`）｜`bake` 指令；Engine OS 層 `Process::Run`、`Files::ListDirectory`
├─ 進行中
│  └─ T3 model_viewer｜預覽、播放、事件與事件聲音（工具卡 local_b805c545，2026-12-12「開始 T3」〔`-1212-tools-t3-start`〕）；**2026-12-12 修訂 2 動工前核准**（輸出中間文件 `gyo.model_events` v1，18～25 h，`-1212-approve-t3-start`）；**2026-12-14 合併** #501 `4de50fd4b`（`-1214-merge-501-488-516`；後續 T3-2 orbit 共用、T3-3 見〈後續小事〉）
├─ 排隊（已核准，依序）
│  ├─ T4 ui_editor｜**2026-12-17 已合併**（#526 `b903ad2cf`，`-1217-merge-526`；含統一字型 `default_fonts`／`world_default_fonts`）；**2026-12-16 開始子批宣告**（工具卡 local_b805c545）；**12-16 動工前核准**（#526 宣告第 7.8 節：Q-T4-1 不讀 catalog；中間文件 `gyo.ui_source` v1；編 `UiDocument`、不動 json；Q-T4-2＝A AssetStore 放入記憶體裡的值（Bevy `Assets::add`），32～42 h；換檔提問 Save／Don't Save／Cancel 接四個工具）
│  ├─ T5 地圖編輯器之後的｜線、擠出、選取、移動、對稱、自由相機
│  └─ T0 的 Windows 輸入法補驗（合併後補，留在 Windows 檢查單）
├─ 待開卡（#526 T4 宣告第 7.8.11 節）
│  ├─ 工具共用骨架｜shell #497 待開卡 (1) `Command()` 合一＋#508 P8＋研究 #511 (3) 五份 `FileAccess`，ui_editor 那份一起收｜不另開卡：舊工具併進 `gyo_editor` 時各自改用它的 `foundation`（主會話 2026-12-26，`v8-arch-gyo2-tools-level-objects` 宣告第 12 節）｜觸發：`v8-arch-gyo2-tools-level-objects` 合併後（和〈後續小事〉的列對齊）
│  ├─ AssetBuilder 的 `gyo.ui_source` 轉換器（brief 帶 #526 第 7.8.3、7.8.4 節）｜觸發：`v8-product-pvp-extraction-coop` 合併後（原觸發 T4＝#526 在 12-17 已到）
│  └─ voxel_map_editor 換檔提問統一｜觸發：下一次動它的 gui
├─ 待開卡（#502 合併前核准頁第 3 節）
│  ├─ F-8｜AB-items 開工時把 #502 宣告第 16.2～16.4 節抄進子宣告；讀 `weapon` 用 `ResolveReferencePath`（AssetBuilder 在內容根內；`ResolveNativeReference` 是物品編輯器的，12-16 更正）｜觸發：AB-items 子宣告（AssetBuilder 卡 local_cc050cc5）
│  ├─ F-5｜跟上 `item.json` 新欄位（重量、價值、標籤、效果、稀有度、圖示）｜觸發：讓 `item.json` 升版的卡合併後
│  ├─ F-7｜刪除紀錄前列出引用它的檔（Godot `DependencyRemoveDialog`）｜觸發：場景編輯器開卡時和 F-3 一起判，或使用者提出
│  ├─ F-2｜武器編輯（`weapon.json` v2）｜觸發：使用者提出（#502 已合併）
│  └─ F-3｜通用的 schema 驅動資料編輯器｜觸發：場景編輯器開卡時
└─ 更後面
   ├─ AssetBuilder｜**2026-12-12 開卡**（使用者「AssetBuilder：現在開卡（A）」，「任務卡」AssetBuilder local_cc050cc5，Opus／high，先寫宣告；上段，純淨 Code Review Fable／high；`-1212-open-asset-builder`）；**2026-12-12 AB-core 動工前核准**（PR #508，Q-AB-1 A、Q-AB-2 A、Q-AB-3 D，26～34 h，`-1212-approve-508-ab-core-start`）；**2026-12-13 AB-core 合併**（#508，`-1213-merge-508`；卡片對 gyo2 核對無殘留，卡不封存：AB-items 起留在同卡；**2026-12-17 AB-items 合併後封存**（使用者「可以封存」），剩下的 AB-adopt 要另開卡，brief 帶總宣告第 5 節與子宣告第 0 節補「已合併」列）；**2026-12-16 AB-bake 合併**（#515 `f65644b00`）；**2026-12-17 AB-items 已合併**（#522 `417439b37`，M-IT-1～4＝A，`-1217-merge-522`）；**2026-12-16 AB-items 動工前核准**（PR #522，Q-IT-1＝A，17.5～23 h，`-1216-approve-521-522`）；之後 AB-adopt（前置 #501、#502 已合併，排在 AB-items 合併之後）；資產的導入、二進制化 build、catalog 登記；解析各工具的中間文件、轉成遊戲用的資料（id 化、遊戲格式；`-1212-t3-model-viewer-intermediate-doc`）；**開卡 brief 帶**：#501 T3 宣告第 7.7.3 節（`gyo.model_events` 到 v2 的對應表）與第 7.7.4 節右欄（留給 AssetBuilder 的檢查）、#502 物品編輯器宣告第 16.3 節（`gyo.item_db` 到 `items.json`／`item.json` v4 的對應）與第 16.4 節（遊戲規則檢查）、#502 F-6（開卡時判）；中間文件放哪個資料夾（#502 F-9，和 T3 一起定）；接手 audio_editor 的寫 catalog（搬過去或拿掉）。工具中唯一碰 catalog 的（`-1212-t3-tools-no-catalog-d1`，使用者 2026-12-12）；觸發：`v8-arch-gyo2-asset-processing`（批次表〈後續小事〉asset 處理那一列）開卡時一起看，或使用者說開
   └─ 場景編輯器｜使用者 2026-12-11「工具上再加一個場景編輯器。」；範圍、和 voxel_map_editor／ui_editor 的分界、排在哪裡都未定（`-1211-scene-editor-added`）；**2026-12-26 開卡**（`local_48c725ad`，`v8-arch-gyo2-scene-editor`，宣告 `c2cf0fb8c`；F-3、F-7 在這張卡一起判），**暫停**，等 `v8-arch-gyo2-tools-design`
```

依據：
- #342 `7d691f87a`（分支 commit `632437a68`：烘焙 CLI、.gox 匯入）、#354 `fb8a5f586`（`5969a1b41`：登記 voxel_map_editor）。
- #428：gh 顯示 MERGED（2026-12-08T12:44Z），但 gyo2 上沒有「Merge pull request #428」的 commit；它的 head `97593cd4d` 是 `origin/gyo2` 的祖先，是跟著 #434 的 merge `1c9a7bba2` 進來的（`git merge-base --is-ancestor` 確認）。
- #434 `1c9a7bba2`；HANDOFF `-tools-t0-ime-c`（C：合併後補驗 Windows 輸入法）、`-1208-merge-434`。
- #461 `29f179dec`；`-1208-merge-434`「T0 合併後開『三個原始碼掃描』小卡」、`-approve-461`。
- T1～T5：`tools-port-declaration.zh-Hant.md` 第 6 節；順序 `-tools-port-q1-audio-first`、`-1204-approve-428-416`。
- T1a、T1b 都由工具卡 local_b805c545 做（使用者 12-09 在該卡說「開始 T1」）；T2 起等使用者說「開始 T2」。
- 物品編輯器：HANDOFF `v8-arch-gyo2-1210-473-item-names-and-item-editor`（使用者原話「後續我會加一個物品編輯器來改（要等物品資訊資料化完成）」）。

---

## 8. 遊戲內資訊顯示線（提示、焦點卡、tooltip；研究 #471）

```text
遊戲內資訊顯示線
├─ 已合併
│  ├─ 顯示名稱 #376（2026-11-28）
│  ├─ 頭上名字與血條 #372（2026-11-29）、名字遠距離與撃殺命中標記 #400（2026-12-01）
│  ├─ 文字過長省略號 #454（2026-12-08）｜gyo.ui 的 text_overflow（Engine）
│  └─ 研究 #471（2026-12-10，`0ca7d14ac`）｜提示、地上物品資訊、背包 tooltip 怎麼判定、放哪、哪一層（Q1～Q5 已定）
├─ 進行中
│  ├─ 卡 1 焦點卡 #473｜提示 line ID、item.json 加顯示欄位、每種物品 hash、焦點卡（local_47be3643；**2026-12-11 合併** `5c2293bbd`）
│  ├─ 卡 2 gyo.ui #472（2026-12-10 合併，`d9be46bd9`）｜文字換行、binding 決定顯示與位置、框依內容自動大小＋上限（pointer 那一半交 picking 研究）
│  └─ I4-ui 的 hover tooltip（見背包線）
├─ 排隊
│  └─ （無）
└─ 更後面
   ├─ 物品的標籤與效果（#471 第 4.5 節方向；形狀和修正值批、技能線一起定）
   ├─ 物品 hash 對不上時交換明細的訊息（Q3-2「之後做」）
   └─ 字串表（第二語言時；#361 Q4）
```

依據：
- #376 `1bfb527bd`、#372 `242c2b190`、#400 `e709368a3`、#454 `7a4e7a8cf`（`-1206-decisions` (1)、`-1208-merge-454-453`）。
- #471 OPEN、draft；#472 OPEN、draft（gh）。HANDOFF `v8-research-ingame-info-q1-q5`。
- 卡 1：批次表背包線第 99 行（`local_47be3643`）；PR #473（draft，宣告 commit `42344f8ac`）。
- 卡 2：批次表背包線第 100 行只寫「寫宣告」；PR #472 已開（draft），批次表沒寫 PR 號。
- 「互動提示的顯示名稱與文字資料化」（`-i2-prompt-text-later`）已由焦點卡 #473 做完（`5c2293bbd`）。

---

## 9. 音效線（素材盤點 #424 Q1）

```text
音效線
├─ 已合併
│  ├─ 素材盤點 #424（2026-12-04）｜Q1 排音效補齊、Q3 音量分組在遊戲層、Q5 背景音樂先 WAV loop
│  ├─ 音效補齊 #427（2026-12-04）｜P1 五個佔位音、音量分組、空扣、撿起
│  ├─ 寫死必填修正 #433、#436（2026-12-05）｜Engine 側不再寫死必填素材
│  ├─ 音效設定與 loader 的寫死必填 #435（2026-12-05）｜sfx 的 cue 可缺、WavLoader
│  └─ 開槍聲掛武器、對齊模型（#397、#437、#447，見武器線）
├─ 進行中
│  └─ 環境音 `v8-product-pvp-bgm`（2027-01-01 核准動工）｜每張地圖與主選單各選一段循環的聲音，在編輯器選
├─ 排隊
│  └─ （無）
└─ 更後面
   ├─ P2 S21～S25｜商人交流、交易成功／失敗、UI 按鈕、倉庫（研究定「跟安全屋那一期做」；未排）
   ├─ 配樂（Q5 A：WAV 整段 loop；Boss 房，等 Boss 那一條線）
   ├─ 使用者換正式音檔（佔位音只改資料）
   ├─ G4 事件 → 聲音改 CrossedEvents（見動畫線）
   └─ 小事：sfx.json 沒寫 groups 時 log 重複、遠端開槍聲晚到要不要跳過
```

依據：
- #424 `913345473`、#427 `8e58257ad`、#433 `4455fbe0c`、#436 `a2068db15`、#435 `7927650a1`。
- HANDOFF：`v8-research-asset-inventory-q1-q5`、`-1204-merge-427-416`、`-approve-433`、`-approve-435`、`-1205-merge-418-435`、`-1205-merge-447-433-436`。
- P2：`sound-fill-declaration.zh-Hant.md` 第 36、308 行（本批不做）。
- **未確認**：P2 的狀態。安全屋第一期（S1 #441、S3 #411、S4 #448）已合併，三個 merge 的 diff 裡沒有音效或 sfx 檔的變更；HANDOFF 也沒有 P2 的開卡或改排程紀錄。所以寫「未排」，但沒找到明確說延後的決定。
- 小事：批次表〈後續小事〉`sfx.json` groups、#447 開槍聲兩列。

---

## 10. 美術與地圖素材線（缺口研究 #464）

```text
美術與地圖素材線
├─ 已合併
│  ├─ 素材盤點 #424（2026-12-04）
│  └─ 美術缺口研究 #464（2026-12-09）｜CG 的意思、安全屋 Goxel 圖、場景物件做法、第一隻怪物、正式地圖天空
├─ 進行中
│  └─ 正式地圖的天空｜`v8-product-pvp-map-sky`，2026-12-26 開卡（`local_ca0fc791`），內容見下面「正式地圖的天空 HDRI」
├─ 排隊
│  └─ 安全屋的 Goxel 圖（使用者做；S2 開工前提醒）
└─ 更後面
   ├─ 正式地圖的天空（Poly Haven CC0）｜第 1 個 PR `-sky`：三張 `kiriyu_*` 抬頭看得到 `kloofendal_28d_misty_puresky`（2k，`v8-product-pvp-map-sky-asset-2k`）；使用者在遊戲裡看過，通過（#644）。第 2 個 PR `-light`：天空的環境光照亮這三張圖，AK 的鐵有金屬感；宣告 `pvp-map-sky-declaration.zh-Hant.md`
   ├─ 撤離圖的天空隨剩餘時間變成黑洞（`v8-product-pvp-black-hole-sky`；宣告 `pvp-black-hole-sky-declaration.zh-Hant.md`）｜第 1 個 PR：天空、環境光、反射、霧照時限的比例連續變，其他地圖不變；第 2 個 PR `claude/pvp-black-hole-sky-timeout`：時間到先演 4 秒黑洞吞掉天空再到結算
   ├─ 場景物件：Goxel 方塊模型 → Blender 轉 FBX（Q3 B）
   ├─ 角色與怪物：Blender 低多邊形、要骨架（Q3 B）；第一隻怪物 Hooded spirits（Q4 A）
   ├─ CG：2D 圖＋即時過場（Q1 A＋B）
   ├─ 物品圖示（#424 Q2 A：正式地圖時再看）
   └─ 地圖材質貼圖（#424 Q4 C：等地圖 mesh 轉化定了再一起決定；12-26 已定高度圖，在外觀試作時一起看）
```

依據：
- #424 `913345473`、#464 `4fb2eb3c8`。
- HANDOFF：`v8-research-art-gap-q1-q5`、`v8-research-art-gap-q5-a`、`-1209-merge-461-464`、`v8-research-asset-inventory-q1-q5`。
- 安全屋 Goxel 圖、正式地圖天空原本在批次表〈後續小事〉，2026-12-23 移到上面與安全屋線。
- 「排隊」放 Goxel 圖的理由：使用者已定在 S2 之前給，但它是使用者的工作，不是卡。

---

## 11. 門（portal）線（研究 #429；TARDIS 式）

```text
門（portal）線
├─ 已合併
│  └─ 研究與 T0、T1 的宣告 #429（2026-12-26）
├─ 進行中
│  └─ T0 渲染機制（`v8-arch-gyo2-portal-render`：斜裁切近平面、材質引用相機畫的圖；Engine）
├─ 排隊
│  └─ T1 最小可行版：`v8-arch-gyo2-portal-modules` → `v8-product-pvp-portal-walk` → `v8-product-pvp-portal-view`（固定外殼、看得到兩側、走得過、子彈過得去；放在另開的試驗場）
└─ 更後面（觸發見批次表〈後續小事〉）
   ├─ T2 外殼瞬移
   ├─ T3 分身與 clip plane（補穿門缺半身）
   ├─ T4 怪物穿門（放進正式地圖前必做）
   └─ 門的外觀、燈光接門
```

依據：
- `portal-declaration.zh-Hant.md`、`research/portals-research.zh-Hant.md`（#429）；HANDOFF `v8-arch-gyo2-portal-approved`、`-portals-q1-q5`。

---

## 12. 大地圖線（宣告在 #342）

```text
大地圖線（S0～S7）
├─ 已合併
│  ├─ #342（2026-11-26）｜宣告＋S0 量現狀、S1 voxel_map Module、S2 可見性、S3 烘焙 CLI 與 .gox 匯入、S4-B 分塊地圖逐 region 畫
│  ├─ Mesh3d 收作者網格 #348（2026-11-26）
│  ├─ #354（2026-11-26）｜250 m 地圖三張進 arena、工具規則、voxel_map_editor 登記
│  ├─ S6 instancing #356（2026-11-26）
│  ├─ S4-C #358（2026-11-26）｜生成世界時讀圖、牆在 worker 建一次
│  └─ S5 #364（2026-11-27）｜km² 量測結果、上傳後釋放頂點、平行讀圖
├─ 進行中
│  └─ （無）
├─ 排隊
│  └─ （無）
└─ 更後面
   ├─ S7 LOD 代理網格（S5 判定延後；和渲染 F2 LOD 漸變的交界）→〈機制層總覽〉
   ├─ 地圖 mesh 轉化（無人深空式的平滑地面）｜高度圖，第 2 輪之後、第 3 輪之前；光合併後先試作外觀（`v8-research-genre-feature-gap-q1-q3`）
   ├─ 地圖編輯器 GUI（工具 T2、T5）
   └─ 互相重疊方塊的 BoxSet 契約（地圖／體素那一批）
```

依據：
- #342 `7d691f87a`（分支 commit `859481b04` S0、`510ecb192` S1／S2、`632437a68` S3、`6e7b02897` S4-B）、#348 `22da034d8`、#354 `fb8a5f586`、#356 `80924ddef`、#358 `3113407d2`、#364 `50f7d85bd`。
- `big-map-declaration.zh-Hant.md` 第 8 節分段、第 5.2.2 節 S5 結果（使用者「S7 往後排，記憶體要處理」）。
- HANDOFF：`-big-map-after-ports`、`-s5-on-hold`、`-flow-bigmap-merged`。
- **衝突**：批次表〈機制層總覽〉第 57 行與表格第 75 行寫「S5 km² 量測（使用者 11-26 擱著）」「S5 擱著」；`-s5-on-hold` 是 11-26 暫停，但同日使用者說「linux啟動了，s5可以開始了」，宣告 5.2.2 記錄了 S5 的量測與門檻，#364 在 11-27 合併。S5 應算已完成。
- **未確認**：S7 的「狀態未確認」在批次表照舊；宣告第 309 行寫「延後（S5 的判定）」，所以這裡寫延後。

---

## 13. 數值分布與角色屬性線

```text
數值分布與角色屬性線
├─ 已合併
│  ├─ 模式配置 #367（2026-11-28）、arena 規則拆出 #379（2026-11-28）
│  ├─ I1 #390（2026-12-01）｜基礎值＋修正值的形狀、FinalWeaponRules／FinalCharacterStats（統合 S10）
│  └─ 移動屬性分兩邊 #425（2026-12-04）｜走速、跳躍力歸角色能力，重力、阻力歸世界規則；宣告＋實作
├─ 進行中
│  └─ （無）
├─ 排隊
│  └─ （無）
└─ 更後面
   ├─ 修正值批｜修正值的 component 與疊加（I1 宣告寫「另排」）；物品效果的形狀一起定
   ├─ 背包完成後重新設計數值分布（哪些值屬武器、角色、裝備、模式）
   ├─ 技能線（研究 #374 已合併、擱著：等展示方式與 HUD；12-28 使用者說技能只裝一種，HUD 定稿時問要不要開卡，`v8-product-pvp-hud-status-skill`）
   ├─ 角色屬性欄位表收成一處（下一個動角色資料的批）
   ├─ GameRules 的角色複本改成每實體（多角色那批）
   └─ I5 重量、I6 護甲（見背包線）
```

依據：
- #367 `99e20ae33`、#379 `306169699`、#390 `6edddf264`、#425 `fe9299fce`（29 個檔，含實作）、#374 `b0048728c`。
- HANDOFF：`-stat-layout-redesign-after-inventory`、`-movement-split`、`-skill-cutscene-research-held`、`-research-373-374-merge`。
- 修正值批：`inventory-i1-declaration.zh-Hant.md` 第 39 行（「修正值的 component 與疊加（修正值批，另排）」）；#471 Q 方向「效果形狀留給修正值批（S10）與技能線」。
- 小事：批次表〈後續小事〉#425 兩列。

---

## 14. NPC 交互與台本線（研究 #361、Ink spike #366）

```text
NPC 交互與台本線
├─ 已合併
│  ├─ 研究 #361（2026-11-27）｜Q1 多人只送「按了」、Q3 Ink＋inkcpp、Q4 line ID 約定、Q5 台本做成 Plugin
│  ├─ Ink spike #366（2026-11-27）｜ink 的 Plugin 與單機試做
│  ├─ 門與交互骨架 #375（2026-11-29）
│  └─ 商人交流頁 #411（2026-12-05）｜固定一頁，不接 Ink
├─ 進行中
│  └─ 卡 1 焦點卡的提示 line ID（見遊戲內資訊顯示線）
├─ 排隊
│  └─ （無）
└─ 更後面
   ├─ Ink 後續（使用者 11-27 暫停：「我後續再看看如何處理 ink」）
   ├─ 任務白板與任務系統（見遊戲流程線）
   └─ Engine 四個缺口（#361 Q6：等點名再排）
```

依據：
- #361 `a37a07e78`、#366 `85d490f55`、#375 `0322c45b2`、#411 `52ac28627`。
- HANDOFF：`-interaction-dialogue-decisions`、`-ink-paused`、`-dialogue-not-shop`；#411 PR 說明（交流頁不接 Ink）。

---

## 15. 效能 HUD 線

```text
效能 HUD 線
├─ 已合併
│  ├─ #445（2026-12-05）｜效能 HUD 的 Module 與 Client 切換
│  └─ #449（2026-12-06）｜改用 gyo.ui 文件、照 Metal HUD 排版；GPU 名稱與驅動分兩行
├─ 進行中／排隊
│  └─ （無）
└─ 更後面
   └─ PO-3 曲線的層級（作者把 UI 疊過 HUD 時；照 Bevy 的 UI node＋z-index）
```

依據：
- #445 `12d918d6a`、#449 `0db6333aa`。
- HANDOFF：`-performance-overlay-approve-final`、`-1205-merge-445`、`-performance-overlay-restyle-approve`、`-perf-hud-restyle-q3-q5`、`-hud-gpu-line-split`、`-1206-merge-449`。
- 備註：這條線的 Module 屬 Engine，〈機制層總覽〉沒有列；放這裡或放機制層由主會話定。

---

## 沒有另立成線的

- 連線與 Gateway（#325～#362 的 PvP 移植、#404 斷線保留座位）：大多已合併，#470（gateway 3 條突變缺口＋`os.file_watch` 偶發）2026-12-10 已合併（`8ff01d8f4`）。是事後修補，不是排隊的功能，所以沒有另立成線。要立的話，素材是：#335、#337、#339、#340、#349、#404（commit `9216aff8d` 斷線保留座位 3b）、#470（gh OPEN）。
- Client 缺陷修正（#438、#442、#444、#453）：單張卡修完，不是一條線。
- 渲染管線線、I4-net 等 Engine 機制：已在〈機制層總覽〉〈渲染管線線〉。
