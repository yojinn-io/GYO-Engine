# GYO2 批次表（2026-11-17 重排）

Owner：架構（GYO2 主會話）。使用者 2026-11-17：「你把過時的任務先重做，然後排給我。」

這一頁**取代**[時間設計](rebuild-time-design.zh-Hant.md)第 11 節的批次表（那一張建立在「Kernel 管組裝、限制在 Kernel」的前提上，已過時）。新的前提是 2026-11-16～17 在邊界卡定的：Kernel 只做 ECS、另立編排層、時鐘與 tick 在時間的 Module、權威與回滾是作者可選的策略式 Module、每層一份職責清單（HANDOFF `v8-arch-gyo2-kernel-is-ecs-no-restrictions`、`-orchestration-layer-name`、`-clock-out-of-kernel`、`-rollback-module-strategy`、`-layer-duty-lists` 等）。舊卡回收了什麼、哪些不帶進來：[recovered-from-stale-cards.zh-Hant.md](recovered-from-stale-cards.zh-Hant.md)。

每一批開工前都有事前宣告、經使用者核准；實作批的停止條件與改判定的說明寫在該批的事前宣告。

---

## 每批的設計審查（2026-11-22 起，每批固定的一步）

使用者 2026-11-22（`v8-arch-gyo2-design-review-stage`）：「而是要有一個code review的階段。目的不是找bug，而是看這個設計是否合理。」底層刻意不替誤用、亂用加守衛和突變（守衛過多會把設計鎖回舊形狀，master 就是這樣），少掉的那層由這一步補上。

- **時機**：實作與測試都通過之後、交使用者合併前核准之前。
- **誰做**：審查者 Opus／high，唯讀（和實作者同模型；換模型的檢查由純淨 Code Review（Fable）負責，`v8-arch-gyo2-navigator-fable-decided`）。這一步第 5 項要讀宣告和 Bevy 的對照，本身不是純淨審查。
- **看什麼**（設計合不合理，不是找 bug）：
  1. **機制有沒有分散在各個實現裡**：同一件事只該有一個公開出口，各實現注入自己的那一份；呼叫的一方只用公開介面，不用知道背後是哪個實現。例：os 只有一個對外介面，Linux、Windows、macOS 各自實作；外面完全不必管 OS，只呼叫介面就能用 OS 的能力。
  2. 責任與依賴方向；有沒有用契約以外的 API、繞過連結去 include 別的單位（守衛不擋的部分在這裡看）。
  3. 有沒有更簡單的做法、有沒有堆屎山；能拿掉的是否拿掉。
  4. 會變的規則有沒有被釘死在 Engine 裡；守衛是在守設計的本質，還是在擋誤用。
  5. 和別家成熟設計的取捨是否合理。**主參考**（使用者 2026-11-23「照建議」，`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`；「主要我不想當縫合怪…衝突點太多。會導致膠水代碼爆炸。」）：ECS 相關的機制以 Bevy（含其生態：lightyear、bevy_replicon、avian、rapier）為主參考；偏離 Bevy 或改用別家做法時，宣告與審查要寫明碰到哪些衝突點、要寫多少膠水；GYO 自己的設計（編排層、權威策略、異常分級、Module／Plugin）寫清楚和 Bevy 的接合點；Unity、Godot、flecs 當對照與查證，不當混搭的來源。
  6. **預設值放在資料、Engine 帶預設資料檔**（使用者 2026-12-10「選 B」擴到所有 Module，`v8-arch-gyo2-1210-defaults-in-data-all-modules`；AGENTS §1-10「既定值便利、不束縛作者」的具體做法）：作者可能想換的規則值與外觀值（門檻、時間、顏色、尺寸等）寫在資料檔，Engine 附預設資料檔，建置時嵌入、作者用資產 id 換成自己的（先例：`world_performance_overlay` 的 `data/performance_overlay.ui.json`，`performance-overlay.zh-Hant.md` 第 11 行）；作者沒寫用預設、寫了覆蓋；程式碼不寫這些數字。演算法內部常數（例：數學上的 epsilon）不算。新 Module 一開始就照做；已合併的寫死值列在〈後續小事〉，下次動到該 Module 時一起搬。
- **產出**：審查報告放主 checkout 的 `build/evidence/<批次>/`；結論寫進合併前核准頁的一節；要使用者定的設計問題在核准時一起交。
- **先例**：第 4 批第 8 步的「整條線的審查」（找出 A3、A5）。

## 開卡 brief 的固定項（2026-12-10 起；主會話開任務卡、研究卡時照這份寫）

使用者 2026-12-10「brief 範本也寫進去」（HANDOFF `v8-arch-gyo2-1210-merge-steps-followups-and-card-notice`）。之前沒有成文的範本，固定項散在各次 brief 裡；這裡收成一份，每張卡的 brief 都帶上，卡片各自的範圍、決定、先後另寫。

- **身分與回報**：主會話是誰（session id）、回報給它；卡片全程正體中文；文件照原語言，commit／PR 用日語（標題 `type(scope): 說明（批次代號）`），commit 結尾 `Co-Authored-By`，PR 說明結尾 Claude Code 的署名。
- **合併與分支**：合併只在使用者明說「合併」時由主會話做；不 rebase、不 force push；跟上 gyo2 用 fetch＋merge。
- **先後**：先寫事前宣告、動工前核准後才寫程式（宣告卡）；時間盒子（超過估時 1.5 倍或單一問題 >2 h 停下回報）；模型／檔位照 navigator 與 gearbox 寫明。
- **驗證**：每批 dev_log 同一變更；突變照 D184（範圍 A，`linux-mutation-declaration.zh-Hant.md` 第 3 節），完整重跑在 Linux 主機（`docker --context gyo-linux`）；L1 只有三平台；改判定寫「改判定的檢證」五點。
- **工具**：cmake／ninja／gh 用絕對路徑；`gh run watch --interval 60`、同時只開一個；不 sleep 輪詢（背景任務結束會自動通知）；證據放主 checkout `build/evidence/<批次>/`。
- **最後回報**（新）：PR 合併、主會話通知後，先對 `origin/gyo2` 核對自己列過的殘留與後續（已處理的寫 commit、在〈後續小事〉的寫列、都沒有的列出來），再回報「這張卡做完了，這條線還剩…」；不憑記得的狀態回報。
- **測試包**（2026-12-11 起，`-1211-package-label`）：PR 貼 `package` label 時，`package-trial.yml` 在 opened／synchronize／reopened／labeled 自動出測試包（Actions artifacts，不建 tag／release、不是必過檢查，新推送取消同 PR 舊的那次）。每次推送都多跑一次打包、吃 API 額度，**只在真的要拿包測的 PR 貼**（工具線、遊戲包），不預設全貼；不貼時照舊 workflow_dispatch。

## 設計段（2026-11-17 完成）

| 批 | 做什麼 | 狀態 | 依賴 |
|---|---|---|---|
| 邊界的統合 `v8-arch-gyo2-kernel-app-boundary` | 分層、職責清單、跨份的關聯表 L1～L21 | **2026-11-17 使用者核准最終版**（c1be70eb，`v8-arch-gyo2-five-declarations-approved`） | — |
| 權威 Module 的宣告 `v8-arch-gyo2-authority-module` | 伺服器權威策略檢查什麼、策略 interface、代為登記、digest 比對與伺服器覆蓋、佔位策略 | **2026-11-17 使用者核准最終版**（7f9bbb85，`v8-arch-gyo2-five-declarations-approved`） | 統合 |
| 回滾 Module 的宣告 `v8-arch-gyo2-rollback-module` | `RollbackStrategy` interface、第一版的狀態觸發、要 Kernel 給的原語清單 | **2026-11-17 使用者核准最終版**（9418fcf1，`v8-arch-gyo2-five-declarations-approved`） | 統合 |
| 事件游標的宣告 `v8-arch-gyo2-event-cursor` | 讀者游標、上限與單位（不用 tick）、修剪、丟棄的記錄。2026-11-17 起範圍擴大成「事件」：保留式改名 `Message`，加推送式 `Event`＋`Observer` 一節（照統合第 15.1 節的判定；主會話排，同一張卡寫，因為兩種共用名字、觸發點與回滾的交界） | **2026-11-17 使用者核准最終版**（758f651f，`v8-arch-gyo2-five-declarations-approved`） | 統合 |
| 讀檔的宣告 `v8-arch-gyo2-restore-entry` | 讀檔一律在新的 World、編號兩種寫法、hook | **2026-11-17 使用者核准最終版**（ec31e863，`v8-arch-gyo2-five-declarations-approved`） | 回滾、權威 |

三份子宣告並行寫；寫完由統合那張卡一起送換模型檢查（`v8-arch-gyo2-boundary-split-integrator-first`）。

## 機制層總覽（2026-12-02 起；使用者「機制這邊，你先記下。要不然又忘了。」）

這一節只列 **Engine 機制**還要做的，遊戲功能不列（那邊見下面各列與 HANDOFF）。新查出的機制缺口加進來，合併後改狀態，不刪列。使用者 2026-12-02：「先把能排的機制層排上去，這些都是要做了。」（HANDOFF `v8-arch-gyo2-mechanism-cards-1202`）

```text
Engine 機制
├─ 渲染管線（A 地基、B 材質與光照已合併，B3 是 #403）
│  ├─ high｜C 陰影與環境（C1 CSM、C2 點光／聚光陰影、C3 天空盒＋IBL、C4 SSAO）··· 已核准（第 1 波 C1）；C3 #468 2026-12-10 合併（`1f73e3115`）；C2 #484 2026-12-11 合併（`1a5d3eca9`）——**C 線四批完成**，剩 RC-C2-1（部分）、RC-C2-3～6 與下面的結構整理
│  ├─ high｜D 後處理（D1 bloom／霧／調色、D2 MSAA／FXAA、D3 TAA〔等 C4〕）········· **已完成**：D1、D2 #420、D3 #480、RC-D1-2 #495（2026-12-11 `d20553520`）
│  ├─ high｜E 效果（E0 材質 shader 基盤、E1 粒子〔vertex shader 面向相機〕、E2 拖尾、E3 貼花〔等 C4〕）··· **已完成**：E0、E1 #418、E2 拖尾 #440、E2 效果材質 #446、E3 貼花 #478（2026-12-10）；剩的在〈後續小事〉與 RC-E0-4、RC-E1-7（未排）
│  ├─ high｜F 效能（F1 貼圖壓縮 KTX2、F2 LOD 漸變〔GPU 算等級、建在 E0 上〕）········ 已核准（第 1 波 F1）
│  └─ high｜G 景深＋動態模糊（排在 D3 之後；#416 Q7 A）··························· 未開卡
├─ net
│  ├─ high｜I4-net（N1 跟隨實體可藏〔#413 Q1 A〕、N2 每 tick 新實體上限）········· #415 已合併（`abdc2ec31`）
│  ├─ high｜同步差分（元件內差分：作者定義的操作記錄＋每 Peer 每元件確認游標＋超窗退回整份；照 replicon `Diffable`；第一個使用者候選 HitLog）··· 研究 #493（`v8-arch-gyo2-net-sync-diff`），等使用者定 Q1～Q2
│  └─ high｜World 世代的接收端閘門或過濾（Client 換 World 前不把新世代的值套到舊 World；參考 Unity InGame 閘門、replicon `Disabled`）··· 已定（`-1210-469-world-generation-a2`），未開卡；補完後換掉 #469 的 `legsPlayed`
├─ high｜過場動畫（以研究 #373 為底；Q1–Q9 已定）································ Engine 批 #416 已合併（`1b2dc93f9`）；產品批 #443 已合併（`420f91344`，S1 #441 先合）
├─ high｜loader 宣告引用（`v8-arch-gyo2-asset-loader-deps`；兩層：TimelineLoader 宣告「過場 → 片段素材」、場景／關卡的 loader 宣告「場景 → 過場 timeline」，讓「下一個場景」的 Ready 群組遞迴含它的過場素材；照 Bevy `LoadContext::load`＋`is_loaded_with_dependencies`；#416 7b A、`-cutscene-assets-follow-scene`）··· 未開卡：型別怎麼知道、關卡格式的形狀由該批與產品批宣告定
├─ 指標交互 picking Module（Pointer 抽象、多 backend〔UI／3D 射線／2D sprite〕、hover／pressed、事件冒泡、拖放、和焦點分工；主參考 bevy_picking）··· 研究卡 #479（2026-12-11 合併 `c34eb5a8e`；P1 #485 同日合併 `ad13ecc90`，P2～P6 見 feature-lines；Q2＝C 兩種都發〔`-1210-479-q2-c-and-kernel-propagation`〕、Q3＝A、Q4＝A、Q5＝A（預設值放在資料）、Q6＝A、Q7＝A、Q1＝B〔UI 節點模型 #482 選 B：每個 UI 元素一個實體，`-1210-482-ui-node-model-b`；實作宣告 local_f00dade8〕；`-1210-picking-module-research`，local_450edea3；含一般 gyo.ui 與 focus 分工）；I4-ui 拖放的前置
├─ high｜Kernel：推送式事件沿 `ChildOf` 傳播（照 Bevy `Traversal`＋`propagate`／`auto_propagate`，比 flecs 等；Kernel 公開介面、上段；picking 的 observer 那一路、受傷事件從部位到角色都會用）··· 已定（`-1210-479-q2-c-and-kernel-propagation`），研究 #481 定 Q1 D／Q2 不可（逐層計算交給 System）／Q3 承諾〔`-1210-481-propagation-d-noedit-order`〕，約 15 h；local_1513837d 寫事前宣告
├─ 尋路（navigation Module＋工具烘 navmesh〔Recast，只在工具〕；#412 U4 A）········ 未開卡：正式地圖那一期
├─ Match 換 World 的驗證（安全屋 S0；net 已有世代機制）··························· 未排：#414 D2 已定 A1（修訂 5），S0 → E2 在第二期
├─ 延遲補償（命中形狀回溯，PV3）··················································· 未排：歸屬未判，排在部位傷害 G6 之後
├─ 大地圖剩的：S5 km² 量測（11-26 擱著後同日恢復，#364 `50f7d85bd` 已合併，結果在宣告 5.2.2）、S7 代理網格（宣告寫延後）
├─ 地圖 mesh 轉化（無人深空式，voxel 地圖轉成 mesh 地面；使用者 12-02 列在「缺陷」）··· 未排：歸 Engine、工具還是遊戲未判
└─ 門（portal）：T0 渲染機制（斜裁切近平面、材質引用 render target、來源 World 的 HDR render target）＋ T1 新 Engine Module `portal`（研究 #429，draft、未合併）··· Q1～Q5 已定 A（`-portals-q1-q5`）；C1、E0 都已合併，T0 不再被擋；實作卡未開（使用者 12-04「單純研究卡，我還不確定如何用」，開不開、何時開等使用者說）
```

| 項目 | 卡／PR | 狀態 | 依據 |
|---|---|---|---|
| 渲染 C 陰影與環境 | `local_fb4dbf57`／#417 | Q-C3-1、Q-C4-1 已定 A（`-render-c-q`），已核准（`-approve-415-420`） | `render-pipeline-declaration.zh-Hant.md` 第 5 節 |
| 渲染 D 後處理 | `local_45d42bc5`／#420 | Q-D1-1、Q-D2-1、Q-D2-2、Q-D3-1 已定 A（`-render-d-q`），已核准（`-approve-415-420`） | 同上；D3 要 C4、D2 |
| 渲染 E 效果 | `local_cd56e4e7`／#418 | Q-E1-1 B、Q-E1-2 A 已定（`-render-e-q`），新增 E0；已核准（`-approve-415-420`） | 同上；E3 要 B4、C4 |
| 渲染 F 效能 | `local_d32cbafc`／#419 | Q-F1-1 A、Q-F1-2 A、Q-F2-1 B、Q-F2-2 A 已定（`-render-f-q`；VS-1 改寫），已核准（`-approve-415-420`） | 同上；F2 和大地圖 S7 的交界 |
| I4-net（N1、N2） | `local_e64fe334`／#415 | Q1–Q3 已定 A（`-i4-net-q1-q3`），已核准（`-approve-415-420`）；實作等 #404 合併 | #413 I4 統合、`-inventory-i4-q1-q3`；`Replication.cpp:445`、`:654-800` |
| 過場動畫 | `local_0dfdc6ae`／#416 | Q1–Q9 已定（`-cutscene-q1-q6-q7`；Q6 安全屋出發的過場），已核准（`-approve-415-420`）；產品批 #443 已合併（`420f91344`） | 研究 #373、`-skill-cutscene-research-held` |
| loader 宣告引用（`v8-arch-gyo2-asset-loader-deps`） | — | 未開卡；範圍兩層（過場 → 片段素材；場景／關卡 → 過場 timeline）；合併前由產品自己把過場素材列進下一個場景的 Ready 群組；原估約 8 個測試、6～8 條突變（只算第一層，第二層待該批估） | `-cutscene-7b-loader-deps`、`-cutscene-assets-follow-scene`；Bevy `bevy_asset/src/loader.rs:672`、`:735`、`bevy_asset/src/server/mod.rs:1160-1171` |
| 渲染 G 景深＋動態模糊 | — | 未開卡；排在 D3 之後 | `-cutscene-q1-q6-q7`（#416 Q7 A，推翻渲染總宣告第 8 節「不做／留給別條線」的這兩項） |
| 尋路 Module | — | 方向已定（U4 A），未開卡；排在正式地圖那一期 | `-monster-ai-download-u2-u6`、`-core-first-training-safehouse` |
| Match 換 World 驗證 | — | 未排（第二期：S0 → E2） | #414 安全屋研究 D2（修訂 5 定 A1：同一個 Match 程序換 World）、S0 |
| 延遲補償 | — | 未排；歸 Engine 還是遊戲層未判 | 本頁「PV3 延遲補償」那一列 |
| 大地圖 S5／S7 | — | S5 已量完（#364）；S7 延後（宣告） | `-s5-on-hold`、`-big-map-*` |
| 地圖 mesh 轉化 | — | 未排；歸屬未判（Engine 的 mesher、地圖工具、還是遊戲） | `-game-flow-spec-1202`（「無人深空式的把地圖轉成mesh地麵」） |

**渲染 C～F 的實作先後（主會話判，2026-12-02）**：第 1 波 C1（`RenderTextures`、`RenderCommands` 的基盤改動由 C 段先落）與 F1（`ImageData` 帶格式與 mip）；第 2 波開頭 E0（材質的 vertex shader 與 `MaterialShader`／`ShaderData` 的形狀，容得下 C4 prepass 與 F2 dither 的 variant 軸，vertex 階段預留相機軸與 LOD 的 range 表、相機位置；`-render-e-q`、`-render-f-q`），之後 C2、C4、D1、D2、E1、E2（D 卡內 D2 的 A4 基盤改動〔相機畫面一般化，Q-D2-1 A〕先於 D1）；第 3 波 C3（要 F1 的 KTX2 reader）、D3（要 C4、D2）、E3（要 C4）、F2（要和 C4 的 variant 表統合）。每張卡動工前先 fetch＋merge gyo2。渲染 C～F 四段可能碰同一批檔（`engine/modules/render`、`plugins/sdl_gpu`、`RenderCommands`）：各卡在宣告裡列要改的公開介面，改基盤介面的先後由主會話在核准時排（`split-large-task-integrator-first`）。技能與冷卻（研究 #374，使用者 11-28 擱著）大多判在遊戲層，不在這一節；使用者若認定其中有機制，再加列。

## 功能線總覽

整條功能線（已合併／進行中／排隊／更後面）在 [`feature-lines.zh-Hant.md`](feature-lines.zh-Hant.md)（2026-12-09 起；使用者「你下次做東西可以先把整條線記下來…」「其他的功能也是一樣的。」）。說某張卡「可以封存」時，一併說它那條線還剩什麼。

## 實作段（統合核准之後；現在）

用詞（2026-11-18）：整條線分「設計段／實作段」；每批的核准分「動工前核准／合併前核准」（舊紀錄寫的「第一段核准／第二段核准」即此）；一批之內的實作步驟叫「第 N 步」（宣告裡寫的「段 1～段 4」即此）。

2026-11-17 照統合修訂 16 第 8 節的提案重排（統合卡 13b640f4）：Kernel 減法拆成兩段。理由：一次拿掉全部的話，時鐘拿掉時事件還沒有游標（修剪靠時鐘），權威規則拿掉時權威 Module 還沒有（守衛空窗）。所以「拿掉某條限制」和「接手它的新家」放在同一條線，不需要新家的先做。這個先後要使用者核准統合時一起確認。

| 批 | 做什麼（新前提下的範圍） | 取代 | 依賴 |
|---|---|---|---|
| 1. Kernel 減法・結構段 | **2026-11-18 完成**（PR #242 併入 `gyo2`，0f1f2d21）。不需要新家的部分：`Product` 改名 `WorldExecutor`；登記與建 Plan 兩步、可重複；唯讀帶版本號的登記表；`ExclusiveWorld` 全讀寫、`Writes<…>` 選填；`KernelSettings` 每次最外層 `Run` 重讀、拿掉 D-E18；拿掉執行期攔截（L3）；拿掉歧義的偵測與 `RequireExplicitOrder`（#228）；拿掉執行緒的啟動檢查（改成 Resource 斷言）。守這些限制的守衛與突變一起處理（K0 剛加的部分也在內。2026-11-17 更正：`we-j3-spawn-immediate` **不退役**——它改的是一般 System 的 `Spawn`，一般 System 仍只經同步點；結構段卡偵察後判定，主會話先前寫「隨 `ExclusiveWorld` 可當場改成員退役」是讀錯） | 新的一批 | 統合 |
| 2. 編排層的骨架 | **2026-11-19 完成**（PR #244 併入 `gyo2`，f48af791；dev_log 收尾 PR #245，440d2f01）。合併前核准：使用者「核准，開 PR」，全部核准。D2（`-broken-world-ends-product`）在本批實作（宣告修訂 8、新 DI O-11）。以下是動工前的範圍（`v8-arch-gyo2-orchestration-skeleton-declaration-approved`；卡片分支 `claude/gyo2-orchestration-skeleton-67744c`）。帶上第 1 批的遺留（G-6 已補，f9f74684）：結構段 dev_log（`docs/dev_logs/2026_11_18_gyo2_kernel_subtract_structure.zh-Hant.md`）「驗證與經過」補 G-6 成立（PR #242 的 L1 三平台 linux-x64 5m12s、macos-arm64 4m33s、windows-x64 5m52s 通過，CI gate 通過，run 44243311890；Windows／Linux 第一次跑這批），開頭改成已合併（PR #242，0f1f2d21，2026-11-18）——使用者在結構段卡定「交給主會話，讓他加到下一批裡」。`engine/orchestration`：`Product`、runner、build → 建 Plan → finish → 策略檢查、遊戲初始化清單、Module／Plugin 登記檔的讀取與依賴檢查、每個 World 准不准動態插入。**同一批拿掉 Kernel 的開局排程**，J-58 改寫後搬到編排層。讀檔卡的要求（修訂 10）：建 World 後、第一次 Run 前給作者一個時機（讀檔要：設配發器範圍的下界、放暫存的存檔資料與 Resource 的預設值；實體由生成世界裡的 System 放回；統合修訂 33 已收，形狀在本批宣告定；Kernel 那一半屬 DI-KS 15 第 (7) 項「生成」）；判定要有讀檔的案例。另兩條（讀檔卡修訂 11）：執行中丟掉現在的 World、建新的（遊戲中讀檔靠它）；遊戲初始化跑在第一個 World，丟掉第一個 World 後那些內容怎麼處理，以及 `new-world-default` 原話的「經開局」對新 World 是什麼意思 | 舊 T2、T5 的一部分 | 1（兩步的 API） |
| 3. 時間 Module＋事件（同一條線） | **2026-11-20 完成**（PR #253 併入 `gyo2`，59fd4da9；合併前核准 `v8-arch-gyo2-time-events-merge-approved`）。以下是動工前的範圍：**2026-11-19 事前宣告動工前核准**（`v8-arch-gyo2-time-events-declaration-approved`；宣告 `time-events-declaration.zh-Hant.md`，卡片分支 `claude/gyo2-time-events-8fe1bf`；遊戲時間全部在 `engine/world_time`，`-game-time-in-world-time`）。舊 T1 的型別與累加器、時鐘與 tick 移入、時間的 System、驅動固定步的獨占 System（讀檔卡的要求：時間的 Resource 能被讀檔放回；「重跑中」的 Resource 由時間 Module 收，不收時退回回滾 Module）；事件照 `v8-arch-gyo2-events-two-kinds-like-bevy` 分兩種：保留式改名 `Message` 並照游標的宣告修剪，推送式 `Event`＋`Observer`（含生命週期觸發）照統合第 15.1 節；不另做 EventBus，Engine 機制（時間 tick、狀態機切換、World 壞掉、存讀檔完成等）經 Kernel 的 Event／Observer 發，宣告逐個對照 Bevy、flecs 定送法（`v8-arch-gyo2-no-separate-eventbus`）；**同一條線拿掉 Kernel 的時鐘、`Domain` 與 `EventTrim`**；**改第 2 批已合併的編排層：預設的 schedule 骨架**（每幀 `Main`、固定步 `FixedUpdate`，預設帶、作者可換或關；時間 Module 只往上掛，`v8-arch-gyo2-orchestration-gives-schedule-skeleton`） | 舊 T1、T3、T4 | 2；事件游標的宣告。純型別的部分可以先做 |
| 4. 權威 Module＋回滾 Module（同一條線） | **2026-11-22 完成**（PR #259 併入 `gyo2`，bb5d010d；`v8-arch-gyo2-authority-rollback-merged`）。以下是進行中的紀錄：**2026-11-20 開始；2026-11-21 使用者說開始實作（`v8-arch-gyo2-authority-rollback-start`），更新到 `gyo2` f25837b0（卡片誤用 rebase＋強推，事故 `v8-arch-gyo2-authority-rollback-force-push-incident`）；第 1 步完成、draft PR #259（L1 綠）；A11 照建議（`-a11`），進行第 2 步**（批次代號 `v8-arch-gyo2-authority-rollback`；宣告 `authority-rollback-declaration.zh-Hant.md`，卡片分支 `claude/gyo2-authority-rollback-*`）。照各自的宣告；**另收 `World::Summary` 改成逐型別的雜湊函式**（和 digest 方向一致；解決原始位元組雜湊的 padding、指標／heap 漏算、+0／-0 三種毛病；在那之前 restore case 5 與其他比摘要的測試標「未完全解決」，`v8-arch-gyo2-summary-padding-a-then-c`）；**同一條線拿掉 Kernel 的權威規則**（寫者數量、digest、區規則與 Z5、回滾的宣告與 Rewind／Replay）。守它們的突變一起處理：Z5、寫者數量、區規則相關的 `we-*`、`td-*` 裡的 W-1 期待、`rs-j17-zone-b-listed`（測試舊帳卡交接） | — | 各自的宣告、2、3 |
| 5. 生成世界（重做） | **2026-11-22 完成**（PR #272 併入 `gyo2`，879350d4；`v8-arch-gyo2-world-gen-merged`）。**2026-11-22 宣告動工前核准、同日實作開始**（`v8-arch-gyo2-world-gen-declaration-approved`、`-world-gen-start`）；**2026-11-22 開宣告卡**（`v8-arch-gyo2-batch5-start`，`local_df401d25`）。每個 World 各自、可以多次、可以分批；放編排層；Kernel 不認得階段（`-two-layers-like-bevy`）。另收**預設的實體配發器**（`v8-arch-gyo2-default-allotter-module`，主會話照 L17 判）：由一個預設帶、產品可關或替換的 Module 在每個 World 登記範圍配發器並放好預設範圍，作者不宣告也能 `Spawn`；配發策略照舊是產品可換的 Resource，Kernel 不內建預設策略、職責清單不變；不和 Base 的 `IdIssuer` 共用。新卡從回收清單第 2 節起。讀檔卡的要求：讀檔 System 掛在生成世界的方式，判定要有讀檔的案例 | 已歸檔的「重新評估 Loading」 | 2 |
| 5. 多個 World、交換點 | **2026-11-22 完成**（PR #270 併入 `gyo2`，eacab4d7；`v8-arch-gyo2-exchange-merged`）。**2026-11-22 宣告動工前核准、同日實作開始**（`v8-arch-gyo2-exchange-declaration-approved`、`-exchange-impl-start`；PR #270）；**2026-11-22 開宣告卡**（`v8-arch-gyo2-batch5-start`，`local_7876c9c8`；連同 Product 層 Resource、第 5 批開頭的兩條守衛）。照統合 | — | 2 |
| 5. 狀態機（重做成修訂 8） | **2026-11-23 完成**（PR #281 併入 `gyo2`，1df88fe7）；**2026-11-23 合併前核准**（PR #281，`v8-arch-gyo2-state-machine-merge-approved`；合併等「合併」）；**2026-11-22 修訂 8 動工前核准、實作開始**（`v8-arch-gyo2-state-machine-r8-approved`）；**2026-11-22 開卡**（`v8-arch-gyo2-next-batches-start`，`local_6b397224`；先重做宣告）。只改建立在舊前提上的地方：`RequestSilent` 還要不要、(c) 區改走權威策略、插進遊戲初始化清單、套用 System 的插法、以 D-E2／R-E2 為守衛的 DI；遊戲看得到的行為照舊（回收清單第 1 節）。(b) 區的部分照統合 | 已歸檔的狀態機卡 | 權威 Module 的宣告；實作依賴 2、3（(c) 區依賴 4） |
| 5. 讀檔的實作 | **2026-11-23 完成**（PR #276 併入 `gyo2`，eb08ffce；含存檔版本純程式庫 `save_version`）；**2026-11-22 合併前核准**（PR #276，`v8-arch-gyo2-restore-impl-merge-approved`；合併等「合併」）；**2026-11-22 修訂 12（含存檔版本）動工前核准**（`v8-arch-gyo2-restore-impl-r12-approved`）；**2026-11-22 開卡**（`v8-arch-gyo2-next-batches-start`，`local_24fe0b56`；先對照宣告與現況）。照它的宣告 | — | 讀檔的宣告、2 |
| 5. 存檔版本 Module | **2026-11-22 改成純程式庫 `save_version`**（`v8-arch-gyo2-save-version-library`；併入讀檔的實作，PR #276）；**2026-11-22 併入「讀檔的實作」**（`v8-arch-gyo2-save-version-into-restore`；同一份宣告一節、同一個 PR）。2026-11-18 使用者：「需要提供version module，默認不啟用，啟用之後過時檔會直接拒絕。這個補充不放在編排裡，但是得放計劃中。Engine需要支持。」（`v8-arch-gyo2-save-version-module`）。Engine 提供的 Module，**預設不啟用**（使用者明說的例外，不同於「Module 預設全帶」）；啟用後比對存檔帶的版本標記與作者宣告的最低支援版本，過時就拒絕。主會話的讀法（開宣告時確認）：只比對版本標記、不讀存檔內容（和「Engine 不認得存檔格式」不衝突）；拒絕走讀檔失敗的路（`Result` 回錯誤碼，預設先建新的時舊 World 照跑）。排在讀檔的實作同一條線或緊接其後（主會話照 L17 排） | — | 讀檔的實作、2 |
| 6. JSON Module（最先） | **2026-11-20 完成**（PR #252 併入 `gyo2`，8ec005f2；合併前核准 `v8-arch-gyo2-json-module-merge-approved`）。動工前核准（`v8-arch-gyo2-json-module-declaration-approved`；卡片分支 `claude/gyo2-json-module-9cb753`）。封裝的實作，早於日誌與 trace（`v8-arch-gyo2-json-early`）；走 yyjson＋自己的介面，只依賴 Base，可以和第 3 批並行 | master 用 nlohmann（不帶） | Base |
| 6. 網路 Module | **2026-11-23 PR-2 已合併**（PR #290 併入 `gyo2`，04dec9a8；第 4、5 步：K3、相關性、頻寬判定）；**2026-11-23 PR-1 已合併**（PR #275 併入 `gyo2`，494f1d95；使用者「你把需要合併的，按順序合併掉。」）；**2026-11-23 PR-1 合併前核准**（PR #275，`v8-arch-gyo2-net-pr1-merge-approved`；使用者選先等 os 逾時調查卡 #289 的結論再合，`-net-pr1-merge-wait-os-timeout`）；**2026-11-22 宣告動工前核准**（`v8-arch-gyo2-net-module-declaration-approved`，9e3f1cb4）；**同日實作開始**（`v8-arch-gyo2-net-module-start`，Q4 維持）；**2026-11-22 開卡**（`v8-arch-gyo2-next-batches-start`，`local_a19de0ec`；先寫事前宣告）。網路是機制、在搬產品之前做（`v8-arch-gyo2-net-is-mechanism-first`）。照點名的功能逐一推 wire 需求、對照 lightyear、bevy_replicon、Unity Netcode；Gateway 原意（外部多種 Client、內部一套抽象協議、無狀態）；斷線偵測與重連只在 UDP 上 | master 的 `engine/net`、`services/gyo_gateway`（參考） | 3、4；多個 World 與交換點 |
| 6. Kernel：Resource 的變更偵測（`Res::Changed()`） | **2026-11-23 完成**（PR #284 併入 `gyo2`，7cf0861e）；**2026-11-23 合併前核准**（PR #284，`v8-arch-gyo2-kernel-res-changed-merge-approved`；合併等「合併」）；**2026-11-23 宣告核准、實作開始**（`v8-arch-gyo2-kernel-res-changed-approved`；3.1 (a)、CCR-8）；**2026-11-22 開卡**（`v8-arch-gyo2-kernel-res-changed-start`，`local_12fc6672`）。`Res<T>`／`ResMut<T>::IsChanged()`，判定照元件 `Changed<T>`；run 條件不做；先寫小宣告 | — | 網路的 Resource 複製（Q8 (b)）等它 |
| 6. 日誌機制 | **2026-11-21 完成**（日誌 PR #256 併入 `gyo2`，d3371355；`v8-arch-gyo2-logging-merged`）。trace 另成 Module、另寫宣告與 PR（`v8-arch-gyo2-logging-trace-two-modules`、`-trace-direction`），使用者「合併完先等等。」後，2026-11-21「通知日誌卡，可以繼續。」，從 bb2497b0 寫 trace 宣告；同日動工前核准（`v8-arch-gyo2-trace-declaration-approved`）；同日合併 PR #258（f25837b0，`v8-arch-gyo2-trace-merged`），**第 6 組完成**。 | master 的 `engine/trace`（參考） | 2、3 |
| 6. 異常分級 | **2026-11-21 完成**（PR #254 併入 `gyo2`，e0806f1f；`v8-arch-gyo2-error-levels-merged`）。範圍收窄到 D1、D2、P12、P15、退出流程與條文草稿（`v8-arch-gyo2-error-levels-shrink`、`-exit-flow`）。 | `docs/architecture/error-handling.md`（R0–R6 的契約，起點） | 2、3 |
| 6. Engine 分層 | **2026-11-21 完成**（PR #257 併入 `gyo2`，bb2497b0；`v8-arch-gyo2-engine-layers-merged`）。後續：core、ecs、orchestration 不登記成 Module（PR #261，2acf9cee；`v8-arch-gyo2-core-not-registered`）。`engine/` 分成 `core/`、`ecs/`、`orchestration/`、`modules/`，登記檔加 `dir` 欄並搬到頂層 `config/`；主會話親自做 | — | 已合併的各批 |
| 6. SDL（第一個 Plugin 批） | **2026-11-23 宣告整份動工前核准**（修訂 21，26e37273，`v8-arch-gyo2-sdl-declaration-approved`；14 個子批 R1a、R1b、KR、X1、X2、I、P、W、A、T、R2a、K、R2b、U，各子批另寫事前宣告；KR 已合併 #295 d02e60f4、X1 已合併 #298 077ae2af、T 已合併 #297 ecbb0bda、R1a 已合併 #299、P 已合併 #300；I 已合併 #301 743d7fd2、X2 已合併 #303 eff6408b、W 已合併 #308 6df0937b、A 已合併 #306 426add81、R2a 已合併 #315 906b1c5e、R2b 已合併 #319 83a5ebb0（2D）＋#320 3dc2d5df（3D）、U 已合併 #322 2a28d9b6＋#326 bec63ca5、R1b 已合併 #334 d9555e62；K 取消，改為移植 master 的 tools（`v8-arch-gyo2-k-cancelled-port-master-tools`））；**2026-11-23 開宣告卡**（`v8-arch-gyo2-sdl-declaration-start`，`local_2cc7e494`）。`engine/platform` 不回來，功能拆進各 Module，怎麼拆在這批分析（`v8-arch-gyo2-platform-obsolete-split-into-modules`）；plugins 目錄的建置；input、render、text、ui 依序回來；碰外部組件的程式一律放各 Module 的 `src/adapters/<組件>/`（SDL 放 `src/adapters/sdl/`）（`engine/core/os` 不搬：core 用 `src/<平台>/`，`src/adapters/<組件>/` 是 Module 的結構，`v8-arch-gyo2-os-in-core-platform-dirs`；SDL 帶的視窗、輸入、聲音裝置不進 core/os）；**render 回來時一起做 11-11 的 K.3-6**：模擬的 World 與渲染的 World 分開，渲染的有自己的 Registry，只經 Extract 唯讀拿資料（Kernel 減法時 Extract 已拿掉，gyo2 上沒有；2026-11-21 補列，`v8-arch-gyo2-plan-gaps-2026-11-21`） | master 的 platform、input、render、text、ui（參考） | 2、3；多個 World、交換點 |
| 物理（2D、3D 兩個 Module） | **3D 已合併**（2026-11-24：#309 起步、#311 角色控制器、#312 接縫修正，`v8-arch-gyo2-physics-3d-merged`）；2D 跟 Object_Connect（盤點沒列物理缺口）。2026-11-23 使用者定 2D、3D 分成兩個 Module（`v8-arch-gyo2-2d-and-3d`）；master 的 collision 只有 3D | — | 各自跟點名的產品回來：3D 跟 PvP、2D 跟使用者要移植的 2D 遊戲 |
| 6. core/os 等待原語＋core/time 改呼叫 os | **2026-11-21 開卡；同日合併前核准（`v8-arch-gyo2-os-wait-merge-approved`，PR #262）**（`v8-arch-gyo2-os-wait-unfreeze`；卡片 `local_16721d66`）。os 是底層兼容層、只對外提供介面；`core/time/src/Waiter.cpp` 不再直接碰 OS API。先查 10-28 W3 不通過的原因並寫事前宣告（Windows 實機計時門檻），核准後做 core/os（`src/<平台>/`）、再讓 time 呼叫 os、刪准許清單 | 10-28 撤回的 os-wait-backend（`4041cf42`、`756073aa`） | — |
| 6. namespace 根的改名（機械式） | **2026-11-22 完成**（PR #266 併入 `gyo2`，45f13757；`v8-arch-gyo2-namespace-root-merged`）；**開卡**（`v8-arch-gyo2-namespace-root-start`，卡片 `local_36acb56b`；改名＋立守衛）。11-14 命名規範第 6 節已定（`v8-arch-gyo2-naming-1-to-4`）：帶過來的 base、math、os、time、threads、io、audio、entity_store 的根從 `Engine::<X>` 統一成 N17 的 `GYO::Engine::<Module>`（含 `Engine::IO` 的大小寫），只改名字、不改行為，以全部測試通過為準；層名不進 namespace（N17 的例子 `engine/ecs/kernel`↔`GYO::Kernel`）。原定「System 契約確認之後、移植任何產品之前」，之前沒排進批次表（2026-11-21 補列，`v8-arch-gyo2-namespace-rename-placement`）。位置：第 4 批合併之後、threads／io／audio 重審之前，單獨一個 PR（先改名，重審時不必邊改名邊改介面） | — | 4 |
| 6. threads、io 重審 | **2026-11-23 完成**（PR #277 併入 `gyo2`，0f3be2cc；`v8-arch-gyo2-threads-io-review-merged`）；**2026-11-22 修訂 1 動工前核准、實作開始**（`v8-arch-gyo2-threads-io-review-approved`；Q1 `WorkerPool`、Q2 拿掉 Vfs 一族）；**2026-11-22 開卡**（`v8-arch-gyo2-threads-io-audio-review-start`，`local_a184932c`）。R0（`v8-arch-rebuild-r0-approved`）和 audio 一起帶過來、標「帶過去並重審」，之後沒排進批次表（2026-11-21 補列，`v8-arch-gyo2-plan-gaps-2026-11-21`）。重審點照 R0 清單附錄：threads 的 `RoleThread` 系譜是 PvP 的 sim 角色（TT-1），②③是 runner 的執行緒、要和編排層的 runner 與交換點對齊；io 的系譜是舊引擎＋os 線的 io-contracts，工具存讀檔、遊戲資料、存檔都用，要和讀檔、存檔版本 Module、asset 的需求對齊。和 audio 重審排在一起 | master 的 `engine/threads`、`engine/io`（參考） | 2；多個 World、交換點；讀檔 |
| 6. core/os 使用者資料目錄 | **2026-11-23 完成**（PR #280 併入 `gyo2`，d83d0057）；**2026-11-22 宣告動工前核准、實作開始**（`v8-arch-gyo2-os-user-data-approved`；做成 `OS::Files::UserDataDirectory(organization, application)`，和 `FontDirectories` 同處；`OS::Paths` 原是舉例）。2026-11-22 使用者定補在 os 層、另開小批（`v8-arch-gyo2-threads-io-review-approved` Q3）。給「這個使用者的資料目錄」：macOS Application Support、Windows `%APPDATA%`、Linux `$XDG_DATA_HOME`；一個公開介面、三個平台在 `src/sys/<平台>` 注入。Feature：玩家存檔（讀檔卡 19.6 指路過來）。對照 Godot `user://`、Unity `persistentDataPath`、Unreal `ProjectSavedDir`、SDL `SDL_GetPrefPath` | — | 和網路的 Q5（`core/os` 收 UDP socket）都改 os.md，後合併的一方 merge 跟上 |
| 6. audio 重審 | **2026-11-23 完成**（PR #279 併入 `gyo2`，3497d708）；**2026-11-23 合併前核准**（PR #279，`v8-arch-gyo2-audio-review-merge-approved`；合併等「合併」）；**2026-11-22 宣告修訂 2 動工前核准**（`v8-arch-gyo2-audio-review-approved`；實作等「開始」）；**2026-11-22 開卡**（`v8-arch-gyo2-threads-io-audio-review-start`，`local_2e536b3b`）。R0（`v8-arch-rebuild-r0-approved`）帶過來時標「帶過去並重審」，之後一直沒排進批次表（2026-11-21 主會話回報整體進度時漏列，使用者問「還有audio呢？」才補上）。已知的重審點：(1) `PlayRequest::at` 用 Engine 的真實時間（`Mixer.hpp`），World 的暫停、慢動作會碰到——rebuild-concept 第 2 節判「不相合，要處理」；(2) 提交介面歸第一個呼叫它的執行緒所有（Submitter 的執行緒契約），要和交換點模型比過（R0 清單附錄）；(3) Engine 只提供機制、會被替換的規則外移的方向（11-13）是否適用；(4) SDL 的輸出後端 `GYO::AudioBackendSDL` 沒有帶過來，歸 SDL 那批。現況：`engine/modules/audio`（Mixer、ClipBank、VoiceMixer）與測試照 master 帶過來，只隨 #257 搬過目錄。 | master 的 `engine/audio`（參考） | 3（`world_time`）；多個 World、交換點 |
| 6. audio 那一側的小批（clip 型別與音效 loader） | **2026-11-23 完成**（PR #288 併入 `gyo2`，da01276b；使用者「你把需要合併的，按順序合併掉。」）；實作完成、PR #288（合併前核准四件已過，`v8-arch-gyo2-audio-clip-loader-merge-approved`）；**2026-11-23 開卡**（`v8-arch-gyo2-audio-clip-and-kernel-summary-start`，`local_94ab993d`）。**2026-11-22 取代原 world_audio 一批**（`v8-arch-gyo2-world-audio-withdrawn`）。範圍：(3) clip 的來源——`ClipBank` 該不該存在、共用或複製（audio 重審宣告第 5 節 A～D；(D) 借 asset 記憶體記成 RC）；(7) 音效 loader 與 clip 的 Data Contract（型別名 `"sound"`、格式與 Version、驗證沿用 `ClipValidation`；工具 audio_editor 與遊戲共用；`GYO::Audio` 連 asset 會改 DI 2，或另開小函式庫，在那批定）。不設 World 層的 Module：World 接混音器的寫法是作者的，寫在 `audio.zh-Hant.md`（#279）。另順手：audio 頁 §5.2 引用 O-2 新補的半句（`v8-arch-gyo2-audio-o2-cite-deferred`）。預設起播時刻是作者的（說明頁）；輸入事件的到達時刻歸 SDL 那批 | — | asset 實作；排在 asset 實作合併後，或併進 SDL 那批（那時才有真的 `Render` 可驗） |
| 6. asset | **2026-11-23 完成**（PR #283 併入 `gyo2`，1d4a8d7a）；**2026-11-23 合併前核准**（PR #283，`v8-arch-gyo2-asset-merge-approved`；合併等「合併」；adapter 放 world_asset，`v8-arch-gyo2-asset-adapter-world-asset`）；**2026-11-22 實作開始**（使用者「asset宣告任務卡開做」，`v8-arch-gyo2-next-batches-start`；宣告卡 `local_d37017a1` 接著做）。**2026-11-21 開宣告卡；同日使用者定：資產管理放在 World 外、World 只持 id（推翻 11-11 方向 2，`v8-arch-gyo2-asset-outside-world`）、作者只用 id（`-author-uses-id`，catalog owner 未決項解消）、大地圖照 Bevy 日後用 Module 加；第 4 題到了就可見＋就緒查詢、第 2 題原始位元組雜湊當能力、依賴由 Engine 推出（修訂 3，fd109e1a）**（`v8-arch-gyo2-asset-three-decisions`；卡片 `local_d37017a1`，分支 `claude/gyo2-asset-*`；只寫宣告）。歸 Engine 的 Module（`engine/modules/asset`）；核心不認得格式，loader 歸擁有型別的 Module（第三方放該 Module 的 `src/adapters/`）；圖片解碼用 stb_image、不走 SDL；DI 照新前提重寫（舊 `target/assets.zh-Hant.md` 的 DI 2、3 用 (c) 區與 Ingress stage）；起步執行期讀原始檔、loader 介面接得上日後工具事先轉檔的路（AGENTS §8）。資源目錄、載入、生命週期 | master 的 `engine/asset`（參考）；`target/assets.zh-Hant.md`（11-11 方向、11-13 DI） | 宣告：現在；實作：2、JSON、**多個 World、交換點**（舊 DI 2 的 IO 執行緒＋交換點；2026-11-21 更正，原寫「2；JSON」） |
| 6. 之後的小事（JSON Module 卡交來） | Kernel 指紋報告手寫 JSON 改用 JSON Module（要動 Kernel 的依賴，另議）；master 七份資料契約的驗證規則收緊，在各契約回到 `gyo2` 的批寫明；打包時附第三方授權告示（yyjson、fast_float 起） | JSON Module 宣告第 15 節 | JSON |

**產品與資產的頂層目錄**（2026-11-23 使用者定，`v8-arch-gyo2-top-dirs-games-assets-tools`）：`games/<遊戲>/`、`assets/<產品>/`、`tools/<工具>/`；Object_Connect 的 `games/object_connect/`、`assets/object_connect/` 與頂層 `tools/` 已用 `.gitkeep` 先建（`v8-arch-gyo2-object-connect-dirs-now`）。

先後：1 → 2 → 3 → 4 → 5（5 的各批可以並行）→ 6 的基礎模組（JSON 最先、可以現在就和 3 並行；網路 Module 在 4 之後即可和 5 並行；日誌與 trace 在 JSON 之後）→ 搬產品（`v8-arch-gyo2-infrastructure-before-products`）。2026-11-18 使用者定：第 2 批的宣告卡等第 1 批收尾、併進 `gyo2` 才開，不並行（`v8-arch-gyo2-batch2-after-batch1-merged`：「這個底層設計，還是穩一點好。而且有些決策還不穩，之前的很多批都是這樣廢掉的。」）。（舊版寫「事件游標依賴減法」，後來改成「游標排在減法之前」，現在照統合併進第 3 條線。）

## 遊戲流程規格帶出的功能（2026-12-02 使用者貼的規格，HANDOFF `v8-arch-gyo2-game-flow-spec-1202`）

- 路徑：訓練圖（不存檔、靶子、地上槍彈、無限重生，不經安全屋）；對戰地圖 PvPvE（房間 → 準備 → 安全屋 → 正式地圖〔刪檔〕→ 撤離 → 回安全屋〔結算、寫檔〕）。
- 模式（生存、合作）用同一張地圖，差別只有能否傷害隊友、出生是否在同一個安全屋。
- 安全屋：不受傷、商人、任務白板、地圖進入點、倉庫；全員開門才一起進正式地圖。研究 #414 照規格改寫中（D9「共用安全屋延後」被推翻）。
- **先後**（`v8-arch-gyo2-core-first-training-safehouse`）：(1) 訓練圖（測基本功能）→ (2) 安全屋（測互動：商人、倉庫、任務白板、門；先做成能單獨進去的一段）→ (3) 正式地圖往後放，和怪物、AI、掉落（#412）、解謎一起做；換 World、撤離與回程、遠征多段鏈跟著 (3)。
- **地圖就是地圖**（`v8-arch-gyo2-map-is-map`，2026-12-03）：場景檔放的東西（門、靶子、拾取物）永遠照地圖生成；模式只放規則（重生、存不存檔、傷害），不改地圖現狀；推翻 #367 第 185、266 行的「模式開組決定地圖物件」。單人只有生存模式、不可選，地圖不限（使用者同日更正）；訓練圖「不存檔、無限重生」由誰帶未定、交卡片宣告。一局的規則＝「單人／多人」×「生存／合作（聯機）」兩軸組合（單人只有生存），取代現行一張模式清單。任務卡「地圖與模式分開」執行，先宣告；排在 (1) 訓練圖的最前面。
- **音效補齊**（`v8-research-asset-inventory-q1-q5`，2026-12-03）：P1 的拔收槍、空扣、玩家死亡、撿起先由卡片程序合成佔位（照 `door_sounds.py`、固定 seed），使用者之後換檔；P2 的商人交流、交易、UI 按鈕、倉庫跟安全屋那一期做。空扣要先有「彈匣空時扣扳機」的遊戲行為。音量分組在遊戲層、背景音樂先 WAV 整段 loop，都不改 Engine。代號開卡時定，還沒開卡。
- **移動屬性分兩邊**（`v8-arch-gyo2-movement-split`，2026-12-04）：「走多快、跳多高」這一類屬性（使用者 12-04 補充：是一類、不是特指這兩個——`movement` 裡的每一個值、以及之後同類的都要逐一判歸哪邊）拆成角色能力（例：走速、跳躍力，放角色資料）與世界規則（例：重力、阻力，留共通規則）；兩邊怎麼合起來算由這批參照別家提案（Unreal 的 `MaxWalkSpeed` 在 CharacterMovementComponent、重力在 WorldSettings，憑記憶、本機無源碼）。#422 照現狀先合，這批排在 #422 之後。
- **持握類型**（`v8-arch-gyo2-hold-type`，2026-12-04）：具名的持握（`rifle`／`pistol`…），每種配一套第三人稱動作；武器寫 `"hold": "…"`，個別再覆寫；把組攤平成 role 描述表（#410 純淨 Code Review 的結構建議）。#410 照現狀先合，這批排在「加第三把武器」之前（那一批還沒排）。改已核准的 #410 宣告 3.1、3.2 的形狀。**2026-12-08 改**：不另開，由動畫 Profile 線（#460 研究）的 M4 吸收，具名持握＝Profile 狀態維度 equipment 的值（`-animation-profile-q1-q5` Q4）。
- 新功能、未開卡：任務白板與任務系統、Boss、寶箱（I4 容器）、解謎。
- 缺陷：UI 優化；地圖 mesh 轉化（見〈機制層總覽〉，歸屬未判）。

## 後續小事（卡片交來、還沒排）

2026-11-21 補列（`v8-arch-gyo2-plan-gaps-2026-11-21`）。原本只在 HANDOFF 或主會話手上。

| 項目 | 來源 | 什麼時候做 |
|---|---|---|
| **焦點卡（#473）的三件整理候選**：(1) `ItemLine` 與 `MerchantLine` 合成一個型別（要改商人檔的讀法）；(2) 焦點卡的註冊與 `WriteCard` 搬成自己的單元（現在放在門的 view）；(3) lines 的 `{{ }}` 跳脫是否和 gyo.ui 的 Compose 對齊 | 卡 1 焦點卡合併前回報（2026-12-11） | (1) 下次動商人檔的卡；(2)(3) #483 重構卡或 I4-ui 動到焦點卡／文字組字時 |
| **`client: departure cutscene: multiplayer: seen late` 偶發失敗**：超載下按 E 沒被 Match 收下（推測輸入晚於 Match 的步而被丟，未確認；放寬到 600 幀仍 5／24 失敗，不是窗口問題）。過場卡 dev_log `2026_12_03_gyo2_cutscene` 第 280～284 行記過、沒登記；2026-12-11 I4-search #475 的 L1 linux-x64 又出現一次（`ClientTests.cpp:7588`，120 幀內過場沒出現） | I4-search 卡回報（2026-12-11）；主會話對照過場卡 dev_log 補登 | 再出現一次就開卡查輸入在 Match 端被丟的路徑（延遲 8 的案例）；屬網路／輸入時序，查時加逾時 |
| **I4-search 純淨 Code Review 的結構項**：held tree 獨立成最下層、player bundle 的單一出處、`Revealed` 具名 struct、`Carry` 拆開（和 I4-move 純淨 Code Review 第 1、4～6、8、11 點同一類） | I4-search #475 核准頁第 5 節（2026-12-11） | #483 物品漏斗重構卡（I4-death、I4-search 合併後開工） |
| **突變 `pvp-character-not-shown` 在 gyo2 上基準就超過 runner 的 300 秒**（`cases` 是 `client:*`）；這次不在範圍 A 內沒碰到，之後改到 `ClientWorld.cpp` 的線會卡住 | I4-search #475 核准頁第 5 節（2026-12-11）；I4-death #476 核准頁第 5 節同一件 | 下一條改 `ClientWorld.cpp` 的線開工時先縮 `cases` |
| **I4-death #476 之後的整理**（純淨 Code Review 沒採用的，宣告修訂 8 (7)）：Client 畫面交換拆檔、`PoseCharacters` 改成產出一份「要畫的身體」、`CorpseMatch` 改用 `PlayedMatch` | I4-death #476 核准頁第 5 節（2026-12-11） | #483 物品漏斗重構卡或下次動 Client 畫面交換的卡 |
| **I4-death 交出去的三件**：(1) 翻找認屍體（搜的對象認 `Corpse`、屍體的 `Interactable` 與碰撞盒〔規則 `interaction.reach`〕、「調べている」提示、測試；`ShowPlayers` 已照 I4-search 規則寫）——I4-search 卡已封存，**待開卡**；(2) I4-ui：屍體的格清單照 `Corpse::character`；(3) 怪物線 M1 改角色表時一起改「照 `character` 取格清單」、M4 生成怪物屍體用 `LeaveOnCorpse`，「空的也留」由 M4 定 | I4-death #476 核准頁第 5 節（2026-12-11） | (1) 主會話排（I4 線）；(2) I4-ui #474；(3) 怪物線開卡時帶進 brief |
| **render.zh-Hant.md 的 13 處「暫定號」**（RD-21～RD-29 等，含 D 線的 RD-22、RD-23、RD-24，以及 D3 新增的 RD-31、RD-32）：各卡的宣告號碼撞號後改號，標著暫定號還沒正式定 | 渲染 D 卡（#495 合併前回報，2026-12-11） | 圖書管理員或下次動 `render.zh-Hant.md` 的卡一起定號 |
| **UI 元素實體 PR-2 #491 帶到後續**：(1) 拆 `UiRootState`（要動 `ui_render`）；(2) `UiNodeReads` 改成 variant，連同五處型別 switch；(3) `UiFrame::skipped`（第 8.2 節 (a) 的測試在讀它）；記為之後的：不合法的文件每幀驗證兩次、抓住的滑桿寬度 ≤ 0 時整個根失敗（舊程式搬來的行為）、測試命名的殘留、`UiLayout.hpp` 的 include（`Kernel::EntityId` 只在 Kernel 的 detail 標頭）；純淨 Code Review 帶到後續的另外三件（dev_log B5 處置表）：H3 `InteractUiNodes` 改寫成 reducer（這次只修了一部分）、M7 的讀值平行陣列與多餘的 `drawOrder`、L1 nit `UiNode::element` 是否非空各處假設不一致；另：同一個 stage 時編輯晚一幀才畫（要 Kernel 在 stage 內有同步點，已有一列） | #491 核准頁第 4 節（2026-12-11）；純淨 Code Review 三件由 UI 卡最後回報補（2026-12-11） | 下次動 `ui`／`ui_render` 的卡；**P4 開卡時**：命中用哪一幀由 P4 自己定（#491 B3 偏離 Bevy `ui_picking`，宣告第 10 節） |
| **I4-search 的測試缺口**：Client 層看「自己放進去的件」、A 拿走之後照 I4-move 可見性，目前由 Match 層判定與 I4-move 的測試守 | I4-search #475 核准頁第 5 節（2026-12-11） | I4-ui 或 I4-net 動到 Client 可見性時補 |
| **工具 T1b 兩件**：(1) ProggyClean 的 MIT 全文不在上游樹裡（告示只收了上游的三行）；(2) 啟動報告的格式化在 Engine 側重複（純淨 Code Review 15） | 工具 T1b #487 dev_log〈沒做／之後〉（2026-12-11） | (1) 下次動授權告示；(2) 下次動啟動報告 |
| **Kernel 同步點的套用順序**：先套全部 Remove 再套全部 Insert（照 (EntityId, ComponentId) 排序，`engine/ecs/kernel/src/World.cpp:1047`、`:1167`（#481 合併後的行號；原記 :1000／:1120）），不照下指令的順序；Bevy 照下指令的順序（`bevy_ecs/src/world/command_queue.rs:181`）。I4-search 同一步撿起又丟下的件同時在手上和地上，遊戲層用 `OutOfReach` 擋 | I4-search #475 核准頁第 3 節第 4 列；使用者 2026-12-11「現在開研究卡」 | 研究卡 local_83da49c2 已交 #489（推薦 C）；決策卡 local_70f1297c 已交 #494（推薦 C＋Q2～Q4 皆 A；Fable／high 子 agent 撰寫），等使用者定 |
| **Engine 的同步差分機制（集合複製）**：使用者核心「把底層機制建立起來」，不為單一 case；現在 Component 的同步方式、ack／基準 tick 由研究核實 | 使用者 2026-12-11（I4-ui Q4 續，`-1211-i4ui-q4-revealed-not-sent` 補充） | 研究卡 local_84702ba8 已交 #493（推薦 Q1＝B 操作記錄、Q2＝A HitLog，約 38 h），等使用者定；不參考 master 網路算法與數據 |
| **net 結構更新帶全部複製元件**：結構有變的實體會帶全部複製元件，replicon 只帶有變的；是否有意未查 | 同步差分研究 #493 第 3.6 節（2026-12-11） | 下次動 net 複製的卡先查是否有意 |
| **渲染 D3 #480 完整重跑留下的（和 D3 無關）**：(1) `cp-phase-order-reversed` 等價突變（`Compose.hpp` 的 `operator[]` 讀寫同一個，反轉兩邊一起換；要守相位順序得把突變改到 `ComposePasses` 的相位迴圈）；(2) `vt-loader-unread` wrong_failure＝E3 後續 (1)（實際失敗在 `ShaderDataTests.cpp:60` 的 `REQUIRE(loaded.has_value())`）；(3) `render_mutations.json` 的 4 個 stale：`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`（gyo2 上本來就找不到） | 渲染 D 卡 D184 補充（2026-12-11），#480 合併時登記 | 下次動 render 突變目錄的卡一起整理 |
| **Kernel 事件傳播 #481 完整重跑的 5 條 wrong_failure（基點就有）**：`td-adv-onremove-hooks-of-one-component-reversed`、`td-adv-onremove-only-first-hook-of-a-component`（測試從 KR 批 `934f34d83` 起印 `1/4`，expect 還是舊值）；`obs-unregistered-silent`（`if (false)` 進 else 取空指標 `entry->id`，SIGSEGV）；`we-j12-fetch-side-effect`、`ks-diks15-code-without-text`（macOS clang killed、Linux gcc 14 wrong_failure）。證據主 checkout `build/evidence/gyo2-kernel-event-propagation-full*/` | Kernel 事件傳播卡（2026-12-11），#481 合併時登記 | 下次動 kernel 突變目錄的卡（例：同步點順序若選 C 的實作卡） |
| **Kernel 事件傳播卡建議的兩件**：(1) 三種 Kernel 診斷紀錄重複帶「從哪裡發出」的同一組欄位；(2) observer 查找每一跳都掃全部 observer | #481 合併前核准頁（2026-12-11） | (1) 下次動 Kernel 診斷；(2) 量到傳播成本時 |
| **picking 沒有拿掉指標的方法**（P1 宣告 D8）：觸控加進 `input` 時要補一個動作或清除函式，估約 1 h | picking P1 卡最後回報（2026-12-11） | 觸控輸入加進 `input` 的那張卡 |
| **picking D5 只是讀碼推論**（Bevy `hover.rs:231-244`、`events.rs:1294-1311`）：本機沒有 Rust 工具鏈，沒跑 Bevy 最小程式確認；可做可不做 | picking P1 卡最後回報（2026-12-11） | 有 Rust 工具鏈時順手；P2 若行為和推論不符再升級 |
| **Kernel 沒有 SystemParam 打包**：產品 System 會碰到 16 個參數的上限（`client_main` 的 `WatchFrame` 已碰到）。Bevy 用 `#[derive(SystemParam)]` 把多個參數包成一個結構（`bevy_ecs/macros`） | UI 節點 B 卡 PR-1 審查（2026-12-11） | 開 Kernel 研究卡時（和「stage 內同步點」那列一起看）；在那之前產品 System 自己拆 |
| **render 突變目錄的三條基點問題**：`sm-linear-tonemapped`（lighting，基點就 stale，find 在 `standard_linear.frag.hlsl`）；~~`tm-colour-space-encoded`（hdr，基點就 stale，C3 已列）~~（D3 #480 已解）；`rv-array-plane-bound` 在 Metal 是 wrong_failure（驗證層先 abort），要不要加 `platforms` 屬改判定 | 渲染 C2 #484 合併前核准頁（2026-12-11） | 和「突變 runner 收斂」列同一次做，或下次動 render 突變目錄的卡；`platforms` 那條要附改判定的檢證 |
| **素材授權不進包**：`assets/<遊戲>/LICENSES/`（字型以外的美術、音效素材授權）不在 T1b 的授權告示機制內，遊戲包裡沒有素材的授權告示 | 工具移植卡 T1b 宣告第 7.5 節第 5 點（2026-12-11） | 遊戲第一次做 release 包時；可沿用 T1b 的告示格式，由 asset 登記帶授權檔 |
| **`voxel_map_editor` 的突變 expect 只指到測試案例名，沒指到守那個決定的斷言** | 工具移植卡 T1a 設計審查（只在 T1a dev_log）；2026-12-11 卡片殘留核對轉來 | 下次動 `voxel_map_editor` 測試或其突變表的卡 |
| **「同一個檔案」的判定要 `core/os` 提供檔案身分比對**（現在工具用路徑比） | 工具移植卡 T1a（只在 T1a dev_log）；2026-12-11 卡片殘留核對轉來 | 工具 T2 抽共用 plugin 時，或別的 Module 也要判同一檔時；OS 層機制 |
| **Kernel 在 stage 內沒有同步點**：延遲的 spawn 要到 stage 結束才出現；UI 節點 B1 改用 `ExclusiveWorld` 即時 spawn（`SyncUiNodes`／`SyncUiNodesForLayout`）。Bevy 預設在有先後關係的 System 之間自動插 `ApplyDeferred`（`bevy_ecs/src/schedule/auto_insert_apply_deferred.rs`、`schedule.rs:1913,1956`） | UI 節點 B 卡 B1（2026-12-11） | 再有第二個 Module 需要「同 stage 內看見延遲指令」時，開 Kernel 研究：要不要照 Bevy 自動插同步點；UI 的兩個 exclusive System 屆時改回延遲指令 |
| **5 個 `TestMain.cpp` 收成共用的 main**（Fable 純淨 Code Review 提的） | SDL 界線掃描卡 #461 最後回報〈留作後續〉（2026-12-08）；2026-12-11 稽核補登 | 下次動測試 main 或 `tests/common` 結構的卡 |
| **守衛類批次的審查方式要另訂**（設計審查與純淨 Code Review 對「只加守衛」的批次怎麼看） | #461 卡；HANDOFF `-1209-merge-461-464`「交風紀委員（未排）」；2026-12-11 稽核補登 | 風紀委員（規則會話）；未排 |
| **GTX 1060 實機重驗 SDL patch 的轉送** | WARP CI 卡 #457 合併前核准頁；HANDOFF `-1209-merge-457`「下次碰 Windows 時」；2026-12-11 稽核補登 | 下次在 Windows 實機驗的場次 |
| **Linux L1 工具鏈準備從約 80 秒變成 2123 秒，原因沒查** | #457 合併前核准頁（只記錄）；2026-12-11 稽核補登 | 下次動 `cross-platform.yml` 的 Linux job 或 L1 時間明顯變長時；先量再判 |
| **gyo.ui 純淨 Code Review 的七條結構建議**：量測做成快取式、量與畫共用同一個文字請求、`EvaluateLayout` 只收窄的量測介面、`position` 改用 variant、版本門檻集中成表、截斷收成一個或下沉到 text、Shape／Layout 兩層快取（第 5 條照宣告 3.7 不採） | 卡 2 #472 合併前核准頁；HANDOFF `-1210-merge-472`；2026-12-11 稽核補登 | 做縱向容器時（目前沒有排批）；UI 節點 B #482 改寫繪製與文字框時先看哪些順手做 |
| **CAPTURE 同類寫法不只 `FileWatchTests.cpp`**：file_watch 其他案、`world_asset`、`image` 的測試也是 `CAPTURE(ToString(...))` 回 `const char*` | gateway 卡 #470 最後回報；2026-12-11 稽核補登（接 `FileWatchTests.cpp` 那一列） | 和 `FileWatchTests.cpp` 那一列一起做 |
| **渲染 C4 的結構整理**（C4 純淨 Code Review 第 3、5、6、8、9 項，2026-12-11 C 卡補明細，都還在）：(3) 一個 pass 一個 target 裝不下多輸出（`TargetOf(PassCompute)` 只回第一個 output、`PassWrites` 混合、prepass normals 放在 `others`）；(5) `PassDepth` 已不只畫深度但仍叫 depth-only，`RecordMeshes` 約 230 行／18 參數／三種模式；(6) 「依 need 保留／建立／釋放」寫了三、四次（`SyncPrepassTargets`、`SyncBloomTargets`、`SyncCameraPictures`，旁邊已有 `RenderTargetCache::Take`），`ExtractCameraSettings` 一個 system 管太多；(8) SSAO 常數 C++ 與 HLSL 各一份（可走 `LightingLimits.h` 式共用 header）、`SsaoParameters` 靠位置、無名常數；(9) 整潔類（繼承放資料再切片、哨兵 `kEngineVertex`、三個相鄰 bool 等）。原文：主 checkout `build/evidence/v8-arch-gyo2-render-c4/pure-code-review-a24fef14d-full.md`；逐項現況：共享筆記 `render-c-line-final-check.zh-Hant.md` 第 1 節。重疊：第 6 項的 `ExtractedCamera` 和下一列第 2 條同一件；第 5 項和「渲染 F2 純淨 Code Review 的結構項目」相鄰 | #465 合併前核准頁；2026-12-11 稽核補登 | C 線（C2 #484）合併時 |
| **C 段宣告第 4.8 節的三件小整理**（原定 C 線結束後和 C4 結構整理一起）：(1) 三個處理器（cvtt、sdl_gpu 的 shader、render.ibl）的命令列外殼抽成共用一份（C3 純淨 5）；(2) `ExtractedCamera` 定義在 `Pipeline2d.hpp`、3D 欄位由多個 Module 回填 → 改成 mesh_render 自己的 resource（Bevy 各 plugin 抽自己的 view component），一起拿掉公開的排序標籤（C3 純淨 4，和上一列第 6 項同一件）；(3) 命名與小整理：`Image::LevelBytes` 對 `ImageData::Level()`、`Sampled` 的兩個 bool、`pipelinesSkybox` 借 `PipelineFullscreen`、半設定的 `EnvironmentMapLight` 沒計數、`HdrDecodeCode` 只有一值、測試的 change-detector 與重複 helper（C3 純淨 7、9、11、12、13） | C 卡最後回報（2026-12-11，共享筆記 `render-c-line-final-check.zh-Hant.md` 第 2 節） | 和上一列同一批做（渲染結構整理批，未排） |
| **C 段的 RC 不在 `render.zh-Hant.md` 的 RC 表**：RC-C1-1～4、RC-C1-8、RC-C2-1～6、RC-C4-1～4 只在 C 段小宣告第 2.6、3.6、3.8、5.6 節；RC 表只有 RC-C3-1～4、RC-C4-5。搬進 RC 表，與其他段一致 | C 卡最後回報（2026-12-11）；主會話 `-1211-merge-484-485` 誤寫成「在 render RC 表」 | 主會話下次動 `render.zh-Hant.md` 時搬（文件整理，不必開卡） |
| 突變 runner 自身的突變要不要從 5 條加到 8 條（多的 3 條對應 #459 純淨 Code Review 點出的三個決定；測試已守住，卡片看法是不必加）。資料：主會話共享筆記 `gyo2-mutation-crlf.zh-Hant.md` | 換行卡 #459 合併前核准資料（合併時未定；2026-12-10 卡片轉交，使用者原話「剩餘事項轉主會話」） | 和第 153 列「突變 runner 收斂」同一次做；屆時判斷要不要加 |
| **`FileWatchTests.cpp` 的 `CAPTURE(OS::ToString(backend))` 在失敗 log 印成「1」**（第 153、176、209、225、266、297 行；`ToString` 回 `const char*`，`FileWatch.hpp:43`）：看不出是 Native 還是 Polling。原因未確認（推測 doctest 把 `const char*` 當指標或 bool 字串化，沒查 doctest 源碼、沒重現）；只影響診斷訊息、不影響判定；修法只動測試，先重現再改。證據：主 checkout `build/evidence/v8-arch-gyo2-gw-mut-filewatch/` | gw-mut-filewatch 卡（PR #470 合併後轉交，2026-12-10） | 下一次動 `tests/common/os` 的卡順手做 |
| **已合併、預設值寫在程式裡的 Module 搬進資料檔**（`-1210-defaults-in-data-all-modules`）：已知一處——`ui.zh-Hant.md` UI-RC4：游標寬、組字底線粗、選取的透明度、文字框內縮、slider 幾何寫在 `UiRuntime.cpp`（照 master 的值）；同時改 UI-RC4 的文字（「有作者要換時才做成樣式」不再成立）。其他 Module 主會話沒有逐一掃，動到時由該卡查 | 使用者 2026-12-10 side chat（「選 B」） | 下次動到該 Module 時（UI 的話：UI 節點模型 B 的實作卡，或之後動 `UiRuntime.cpp` 的卡）。**UI 這一處 2026-12-11 做完**（`v8-arch-gyo2-ui-node-entities` PR-2 的 B4：`world_ui/data/ui_appearance.defaults.json`、`ui.zh-Hant.md` 第 4.8 節與 UI-RC4；PR-2 合併後生效）；其他 Module 照舊 |
| **`PassSkybox::viewFromClip` 與 `ViewLighting::viewFromClip` 重複**：兩處各算一次 view-from-clip，合成一處 | C3 卡（PR #468 合併前核准頁，2026-12-10） | 下一次動 render 的 view 資料（C2 或之後） |
| **E2 的後續**：換段時等全員、沒有期限；`match_main` 主迴圈的可測性；一段結束時 `SettleRounds` 對還活著、沒撤離的人也送 `EndRound`、等於帶走身上的東西（`PvpWorld.cpp:1382-1384`，side chat 查到、是否為 E2 設計未確認） | E2 卡（PR #469 合併前核准頁）、side chat 2026-12-10 | 使用者決定要不要查 `EndRound`；其餘下一次動遠征換段時 |
| 突變 runner 不正規化換行：Windows 上 git autocrlf 把檔案轉成 CRLF，多行 `find` 對不到（sdl_mutations.json 8 條在 Windows stale，改成 CRLF 後各命中 1 處、沒有漂移） | D3D12 卡 #455（Windows，2026-12-08） | 使用者決定要不要開卡 **已處理**：#459 合併（gyo2 `d040409af`，2026-12-08，`-1208-merge-459`）。 |
| Windows CI 用 WARP＋D3D12 驗證層跑 gpu 測試（現在 Windows L1 不跑 gpu，#660 因此沒被 CI 抓到）；SDL 沒有選 WARP 的開關、驗證層要另裝 Graphics Tools | D3D12 卡 #455（Windows 卡的 CI 評估，2026-12-08） | **已處理**：#457 合併（gyo2 `a7bbb3237`，`-1209-merge-457`） |
| Windows 本機 MSVC 14.51 建置 `tests/common/state_machine/CombinationTests.cpp:358` 時 ICE（和 #455 無關）；先看 CI 的 Windows L1 有沒有同樣的問題，CI 沒事就只是本機工具鏈 | D3D12 卡 #455（2026-12-08） | 2026-12-08 使用者選 A：只記錄（CI 用 14.52、從沒用 14.51 編過；使用者的 Windows 機器只建單一 target 就碰不到）；後續再說。研究 #458、`-msvc-ice-a` |
| 產品端不能開 D3D12／Vulkan 驗證層：`SDLGPUPlugin.cpp:178` 建 device 一律 `debug=false`，遊戲與範例程式（以及 `sdl_gpu.frames`、`sdl_gpu.budget`）在 CI 的 WARP 上只能當冒煙測試、驗不到遊戲 shader 的 linkage；要不要讓產品能開驗證層牽涉 sdl_gpu 的介面 | WARP CI 卡 #457（2026-12-08，`-457-sdl-forward-f1` 決定 2） | 使用者決定要不要開卡 |
| 突變 runner 收斂：`tests/common/authority_scan/run_mutations.py` 要不要併進主 runner（兩支已共用 `find_replace.py`，差在清 `__pycache__`）；`plugin_removal.py` 的 `git()` 失敗時不帶 stderr（#459 第一次 L1 的 `git worktree add` 回 128 看不到原因） | 突變換行卡 #459（2026-12-08） | 下次動突變 runner 或 build.ci 時 |
| `os.file_watch` 偶發失敗：「closing a watch ends its thread」數整個程序的執行緒（`/proc/self/task`），別的執行緒在測試期間結束就誤判（gyo2 run 48144220737 第 1 次，Polling：`CHECK(1 == 2)`）；改成只量自己開的那條執行緒，照「重現 → 失敗的測試 → 修」 | gyo2 L1（#461 合併後，`-1209-merge-461-464`） | 使用者決定合一張小卡現在開（`-1209-gateway-mutations-file-watch-card`，與 gateway 3 條突變缺口同卡；提案卡待啟動） |
| `object_fps_pvp.client.4` 在 macos-arm64 偶發逾時（300 s）：2026-12-09 出現兩次——C3 的 WARP 探測 run 與 gyo2 run 48277958686 第 1 次（#467 後，該 PR 不碰 object_fps_pvp）；重跑都過；原因未查（hosted runner 負載或測試本身等待）。照「重現 → 失敗的測試 → 修」。動畫 Profile 卡量到：#462 的 L1 上 macos-arm64 通過時 293.84 s，同期 gyo2 約 285 s，逾時那次 300.05 s——平常就貼近 300 s 上限，比較像測試本身就接近上限，不只是 runner 負載 | gyo2 L1（`-1209-approve-467-merge`） | 再出現時開卡，或併入下一個碰 object_fps_pvp client 測試的批 |
| 渲染 F2 純淨 Code Review 的結構項目（沒改）：`GPUDevice` 判斷用哪個 stage 的邏輯散在四處；shader 處理器無條件多編 dither variant；visibility range 表在每個 pass 各傳一次（`docs/dev_logs/2026_12_09_gyo2_render_f2_lod_fade.zh-Hant.md`〈後續〉） | #467（`-1209-approve-467-merge`） | 下一個碰 sdl_gpu 後端或 shader 處理器的批 |
| **SPIRV-Cross 上游回報**：D3D12 的 DXIL 經 HLSL→SPIR-V→SPIRV-Cross→HLSL→DXC（`ShaderTool.cpp:855-864`）；SPIRV-Cross 單獨載入 ByteAddressBuffer 裡的向量陣列成員時，`read_access_chain_array` 多一層迴圈、float4 截成 x（C3 環境光在 GTX 1060 與 WARP 讀錯面）。釘住的 `1a6169566` 與上游 main `41c2648c7` 那段程式相同，看來未修，但沒用上游版實跑。開 issue 是公開發布，動手前先問使用者。證據：主 checkout `build/evidence/v8-arch-gyo2-render-c3/dxil-analysis/` | C3 卡（PR #468；使用者原話「兩個都記進〈後續小事〉」，卡片 transcript `8e3acc80` 11:41 核對） | 使用者決定要不要回報（公開發布要先問） |
| **shader 工具把 DXC 的「implicit truncation of vector type」警告當失敗**：DXC 編 SPIRV-Cross 產生的 HLSL 時出這個警告就讓處理失敗，同類錯誤在建置時擋下；C3 修正後 Engine 的 37 個 shader 都沒有這個警告 | C3 卡（同上） | 下一個碰 `plugins/sdl_gpu` shader 工具的批 |
| I4-move 合併前完整突變的三條既有缺口（gateway 與大廳）：`pvp-lobby-ui-not-drawn` stale（`29b557b09` 折行，改 find）、`pvp-gw-kick-same-endpoint-respawns` wrong_failure（expect 加 `players`）、`pvp-gw-kick-old-removes-player` survived（測試要確認接管後玩家沒被放進空座，或跑過保留期） | #450 卡片報告（基點 `99ef8dca5` 重跑結果相同） | 使用者決定合一張小卡現在開（`-1209-gateway-mutations-file-watch-card`，與 `os.file_watch` 同卡；提案卡待啟動） **已處理**：#470 合併（gyo2 `8ff01d8f4`，2026-12-10）——`pvp-gw-kick-same-endpoint-respawns` 的 expect 補上、`pvp-gw-kick-old-removes-player` 補判定；`pvp-lobby-ui-not-drawn` 的 find 已在 #459（`e9256b762`）改好、#470 在 Linux 重跑 5／5 killed（dev_log `2026_12_09_gyo2_gw_mut_filewatch.zh-Hant.md` 第 27、33 行）。 |
| 安全屋的 Goxel 圖（使用者做）：S2 之前給；換圖時一次重放 scene 三組（`merchants`、`stash`、`deploy`）、出生點、出發過場的相機鍵；E2 先照初稿做完 | 美術缺口研究 #464 Q2 A（`v8-research-art-gap-q1-q5`） | S2 開工前提醒使用者 |
| 正式地圖的天空（C3 的 `sky.hdr`）：Q5 A 已定——正式地圖那一期下載一張 Poly Haven 的 CC0 HDRI（2026-12-10 比過後選定 `kloofendal_28d_misty_puresky`，4k 已下載到主 checkout `build/art-source/object_fps_pvp/sky/`），照 C3 處理器烘；**EV1 那一批的範圍**（`-1210-sky-hdr-into-assets-at-ev1`）：產品相機掛 `Skybox`＋`EnvironmentMapLight`；開發時先讀 `build/art-source/object_fps_pvp/sky/` 的兩張 4k（kloofendal 與 misty_pines），使用者在遊戲裡切換確認後，只把選定的一張放進 `assets/object_fps_pvp/`（例 `sky/sky.hdr`）＋三份 `ibl` recipe（`{"source","map":sky|diffuse|specular,"size"}`，登記 `asset_catalog.json`）＋`LICENSES/SOURCES.zh-Hant.md` 一列（作者、CC0、SHA-256 在同資料夾 README）；不放進 assets 的那張不進 git（歷史刪不掉）。C3 #468 已於 2026-12-10 合併，處理器 `render.ibl` 已在 gyo2 | 美術缺口研究 #464 Q5 A（`v8-research-art-gap-q5-a`）、`-1210-sky-hdr-into-assets-at-ev1` | 正式地圖那一期 |
| **換掉 `legsPlayed`**：#469（E2）在遊戲層 `MatchInfo.legsPlayed`（`Components.hpp:376`）自加換段計數，代替 Engine 缺的「World 世代」接收端閘門。Engine 的 net 上段卡補完閘門或過濾後，開小卡讓 Client 改用 Engine 的世代訊號（`ServerWorldReplaced`）並拿掉 `legsPlayed`（codec `PvpWorld.cpp:337/343`、三處 `++legsPlayed`、`ClientWorld.cpp:1809-1812`） | 主會話（`v8-arch-gyo2-1210-469-world-generation-a2`，使用者原話「這個照建議就好。」） | net 世代閘門卡合併後 |
| **翻找的硬核選項 D「移動就停」**：I4-search Q2 定 A（只有打斷才停，轉頭、開關背包照翻）；試玩後若要 Tarkov 式硬核感，在 search 規則表加 D（速度不為 0 就停，不用射線、不加請求），只改資料、不改形狀 | 主會話（`v8-arch-gyo2-1210-475-i4-search-q2-a`，使用者原話「選 A，把 Minecraft 對照和 D 一起轉過去」） | I4-search 合併後試玩時，使用者決定 |
| **E3（#478）的 7 個後續**：(1) `view_texture_mutations.json` 的 `vt-loader-unread` expect 和實際拒絕訊息不同（wrong_failure，推測 E0 之後沒跟上，未在 HEAD 確認）；~~(2) `hdr_mutations.json` 的 `tm-colour-space-encoded` find 在 HEAD 上對不到~~（D3 #480 改了它的 find，D184 重跑 killed，2026-12-11 解決）；(3) sdl_gpu 的 view 貼圖綁定改成表驅動（等 #468 合併）；(4) 深度複製改成「有 material 讀第 5 格才複製」；(5) `ViewLighting` 的名字與內容、`ExtractedCamera` 改持有 `PrepassPictures`、`Inverse(clipFromView)` 算一次且不可逆時各效果處理一致；(6) sdl_gpu 測試共用的 `Device()`／`Picture` 抽到共用 header；(7) decal 沒有 dither 變體，設了可見距離淡入淡出的 decal 不交叉淡化 | E3 卡 dev_log `2026_12_09_gyo2_render_e3_forward_decal.zh-Hant.md` 第 109～118 行（#478 合併 `6a85374f8`） | (3) 等 #468；其他另排 |
| **動畫 Profile（#462）的後續**：步槍的走路、換彈、舉鏡走路片段（等素材；到時要改 `assets/object_fps_pvp/characters/player/animation_profile.json:84-101` 的 5 條 `rifle` 規則的 clip〔現在指向 `Pistol_*`〕，並做宣告第 9 節場景 1～3 的遊戲實景驗收）；淡入值（使用者在場看畫面調）；基點就有的 3 條突變：`pvp-gw-kick-old-removes-player`、`pvp-gw-kick-same-endpoint-respawns` **已由 #470 處理**（gyo2 `8ff01d8f4`，Linux 5／5 killed），剩 `ei-not-default`〔stale：在 gyo2 上就是 build_failed，`2026_12_03_gyo2_cutscene` dev_log 第 325 行；擋在 configure 還是 build 未確認〕；review 提的整理候補逐項：S4 剩餘、S5（拆 `LoadCharacterRig`）、N1、review-1 的 S5、S8、S10（明細在 #462 合併前核准頁與 dev_log） | #462 卡的合併前核准頁（#462 合併 `b297a034d`） | 素材、淡入：素材到位／使用者在場時；`ei-not-default`：和「突變 runner 收斂」列同一次做（或下次動 `entity_ids` 的卡）；整理候補：下次動 `ClientWorld` 的角色 rig 那段的卡 |
| 突變完整重跑變慢：#443 這次 480 條約 25 小時 22 分（每條約 3 分），上一次 439 條約 6 小時；原因沒查；完整重跑前要先估時 | #443（dev_log，2026-12-08） | 下次完整重跑前 |
| 4 條既有突變的 `cases` 含逗號，可能一個案例都沒跑到；`pvp-lobby-ui-not-drawn`、`pvp-settings-not-saved` 的 find 在 gyo2 上對不到程式（#445 留下） | #443、#453（dev_log，2026-12-08） | 下一個動 mutations.json 的批 **已處理**：#459 合併（gyo2 `d040409af`，2026-12-08，`-1208-merge-459`）。 |
| Client 開始時的朝向有時序競爭：Client 第一次看到自己的玩家之前送出的視角 0 可能已被 Match 套用（`812fb3ed7` 的 `ReadControls` 對齊） | #443（dev_log，2026-12-08） | 出生朝向相關的批 |
| 角色屬性的欄位表收成一處：讀取、白名單、雜湊等五處各列一次同一組欄位，漏一處沒有訊號；頂層成員拼錯被靜默當成預設；`BodySize` 一起處理 | #425 移動屬性分兩邊（dev_log，2026-12-04） | 下一個動角色資料的批 |
| `GameRules` 裡的角色複本（`body`、`movementAbility`、`stats`、`slots`）改成每實體（遊戲層，不是 Engine 機制） | #425（dev_log） | 多角色那批 |
| 移動屬性宣告 3.2 補一列「快節奏模式」怎麼做 | #425（dev_log） | 有快節奏模式需求時 |
| 9 個本來就壞的突變退役或重寫（`ks-k6-calls-off`、`ks-k6-every-file-exempt`、`ks-k8-skips-executor-files` 找的 `executor_file` 已在 #254 拿掉；`os-g8-link`、`os-g13`、`os-g14`、`ti-x1`、`ti-x2`、`th-x1` 的 find 在基準就已過時） | Engine 分層（#257）的 dev_log | **已完成**：Kernel 3 個由 #265 處理（2 退役、`ks-k6-calls-off` 改寫）、os 6 個由 #260 改寫；機械清理卡（`v8-arch-gyo2-mech-cleanup`）實跑確認 |
| 日誌測試把 `logging-test-files/` 寫進工作目錄，改寫到建置目錄 | Engine 分層時誤 commit 98 MB | **已完成**：trace 批 db83c6ef（`GYO_LOGGING_TEST_BINARY_DIR`）；機械清理卡（`v8-arch-gyo2-mech-cleanup`）從 repo 根跑測試後確認根目錄沒有殘留 |
| Windows 上非 Install 的執行緒走到 `std::terminate` 時沒有致命紀錄（日誌 S1） | 日誌批合併前核准頁 | 另開 |
| Parallel 下 trace 段的父子、段在別的執行緒結束（RC-T1） | trace 批合併前核准頁 | Kernel 解除 LIM-2 時重看 |
| `bs-` 開頭的突變搬到 Base 的清單 | 突變清點卡（#247） | 下一次動 Base 的批 |
| `object_fps_pvp.client` 測試越來越慢：gyo2 本身 macOS 117.6 s、Windows 105 s（Linux 38 s），#364 把時限 120 s 放寬到 300 s；根本做法是把 client 測試拆成幾個 ctest 項目平行跑，不再一直調時限 | 大地圖 #364（2026-11-26） | 下一次動 object_fps_pvp 測試的批 |
| 模式配置（`v8-arch-gyo2-mode-config`，原稱「模式資料開關」）：各系統（武器、背包、怪物 AI…）由 arena／模式資料決定開不開，現行規則留成「核心 PvP」模式；先查 Lyra 的 Experience／GameFeature 與 Bevy 的 Plugin 組合方式 | 路線 (A)（`v8-arch-gyo2-object-pvp-route-a`，2026-11-27） | 在 W1、門、手臂 hitbox 等新系統之前 |
| arena 規則欄位拆出（`v8-arch-gyo2-arena-rules-split`）：照使用者原則「遊戲規則不綁定地圖，地圖適應規則」，把 `ArenaContent` 的規則類欄位（移動速度、跳高、重力、墜落傷害）搬進模式規則表、身體尺寸搬進角色資料，arena 只留地圖類（尺寸、map、spawns、floor、killHeight）；同一批加 arena 的 `scene` 欄（一張 arena＝一個 map＋一個 scene，門卡 #375 宣告第 6 節，`v8-arch-gyo2-interact-door-decisions`）；改資料格式＝上段；核心 PvP 結果要逐位元一致 | `v8-arch-gyo2-mode-config-u3`（2026-11-27） | #367 合併後、W1 之前；2026-11-28 另開任務卡 `local_62be7992`（`v8-arch-gyo2-arena-rules-split-start`） |
| W1（G1）武器資料化＋素材資料夾結構（**2026-11-29 更新**：資料夾那一半——搬 FBX、catalog `path`、`ClientWorld` 路徑與寫死檔名、`assets.zh-Hant.md` 第 2、3、3.1 節——已由 #381 做完；W1 只剩武器數值資料化，宣告 #390 `v8-arch-gyo2-weapon-data`，下面原文保留當時的範圍）：`CombatRules` 的武器欄位搬進武器定義（模式配置 `rules` 加 `weapons`）；**同一批**照使用者 2026-11-28 定的資料夾結構（研究 #380 第 14 節）只搬既有 3 個 FBX 到 `models/`（`Player_V20.fbx`、`Nailer1_FPS.fbx`、`Nailer2_TPS.fbx`，不建空資料夾），catalog 只改 `path`（`asset_catalog.json:75`、`:81`、`:87`，AssetId 不改），`ClientWorld.cpp:2027` 的路徑與 `LoadViewmodel` 寫死的檔名一起改，`docs/object_fps_pvp/assets.zh-Hant.md` 第 2、3 節同批改，資料夾擴充四條（`v8-arch-gyo2-weapon-model-u1-folders`）一起寫進去，第 2 節的樹在 `characters/player/arms/` 下加 `animations/`（空手片段，有才建），放置規則加拔槍 `Draw`／收槍 `Hide` 跟武器、換槍＝舊 `Hide`＋新 `Draw`、空手片段放手臂資料夾（`v8-arch-gyo2-weapon-model-draw-hide-emptyhand`，研究第 14.4 節第 5 條）（它提的守衛 `test_asset_catalog.py` 在 gyo2 上沒有）；檔案內容不變。W2（G7）另把第一人稱片段改成 `viewmodel/animations/` 的獨立檔，用 `BindByName` 對骨（照 `CharacterRig.cpp:172-184`），照 U1 (a)：武器檔帶骨架與片段、手臂檔照骨名複製姿勢，Engine 不改 | `v8-arch-gyo2-weapon-system-split`、`-asset-folder-structure`、`-weapon-model-draw-hide-emptyhand`（2026-11-28） | arena 規則拆出（#379）之後；2026-11-29 先定 F1（單獨一批、和 #387 並行），同日被 `v8-arch-gyo2-weapon-data-merge-into-i1` 推翻：**併進 I1 當第一步**，#390 宣告沿用為 I1 宣告的一部分；武器規則表＝`weapons/weapons.json`（`-weapon-data-b`） |
| Kernel 通用 Relationship（`v8-arch-gyo2-kernel-relationship-general`；`-kernel-relationship` 已是 11-23 KR 批的代號，#387 改名避免撞名；宣告 #387）：把現有只有 ChildOf／Children 的 `Registrar::Relationship<R>` 做成通用機制；用多場景驗證選項（物品→容器 Exclusive、武器→持有者、玩家→隊伍反查、鎖定目標自動解除、載具座位、既有 ChildOf linked despawn），Bevy 與 flecs 兩家都有的進 Kernel；上段，先事前宣告、使用者核准；權威 A/B。之後依序：關係的網路同步 net 批（#387 Q3 (B)，`v8-arch-gyo2-kernel-relationship-q3`；代號開卡時定）→ I1 武器實體掛玩家裝備欄（動工前先立統合宣告，寫各系統邊界與關聯表，`v8-arch-gyo2-inventory-integration`，W1 卡在 #390 寫；第一步＝W1 武器規則表 `weapons/weapons.json`，`-weapon-data-merge-into-i1`；只有訓練圖在地上擺武器讓玩家撿；`ItemIn{holder, slot}`，角色＝holder；宣告照 `v8-arch-gyo2-save-loadout-rules` 定裝備來源：Client 存檔的「身上」，模式設定不放起始裝備；「只拿 Nailer」場次的設定方式由 I1 宣告重寫，`-weapon-switch-review-5`）→ I2 訓練圖撿槍（`v8-arch-gyo2-inventory-i1-b` 的 B1「三批接著合、中間不插別批」12-01 解除，`-i1-b-lifted`；I2 只等 I1）→ 存檔批（`v8-arch-gyo2-save-loadout`，照 `-save-loadout-rules` 與 `-inventory-settlement`〔結算內容由遊戲定義；這局結果寫不寫回由地圖或模式決定〕：拿掉 Gateway D7 的存檔服務與 Match 讀寫存檔〔`PlayerSave.hpp`、`SaveSync.hpp`、`MatchSaves`〕、Client 存檔分「身上」與「倉庫」、聯機上繳與結算寫回；商人另開一批、排在存檔批之後（`-merchant-placement`）；`-weapon-switch-review-7` 選 C，排 I1 之後，和換槍的先後未另指定）→ 商人批（`v8-arch-gyo2-merchant`，代號開卡時定；核心 PvP 第一把槍的來源，存檔批選 D2 後空窗期到這批結束）；換槍批（`v8-arch-gyo2-weapon-switch`，切 `ActiveItem`）只等 I1，可和 I2、存檔批並行、先合；斷線保留座位（`v8-arch-gyo2-disconnect-keep-seat`，#406 先寫宣告）只等 I1，和存檔批的先後由它的宣告列的牽動定→ 背包／容器／搜屍（I4 起；玩家丟棄物品排在這段，和死亡掉落、撤離時的物品處理一起設計，`v8-arch-gyo2-inventory-i2-q4`）→ 數值分布重設計（`v8-arch-gyo2-stat-layout-redesign-after-inventory`：哪些值屬於武器、角色、裝備、模式，修正值怎麼疊加；背包完成後） | `v8-arch-gyo2-inventory-u2-kernel-relationship`（2026-11-29） | 現在；換槍批之前 |
| `SolveTwoBoneIK` 回傳「到達／夾住／沒做事」的結果（E2 #377 的純粹 Code Review 提的候選；現在只回姿勢）：G3 左手 IK 構不到握點時要怎麼處理會用到 | E1＋E2 卡 `local_080686b2` 2026-11-28 | G3 開批時判要不要 |
| `ModelFrame` 與 Retarget 的 `Frame` 重複（同上候選）：整理成一個 | 同上 | 下一次動 model 的批 |
| 本機跑 `ctest` 時，`sdl.unattended_assertion` 故意讓程序因 SDL 斷言結束，macOS 每次跳「gyo_sdl_tests quit unexpectedly」視窗（測試只保證 SDL 自己不跳對話框） | 使用者 2026-11-30（`v8-arch-gyo2-ctest-unattended-assertion-dialog`） | 下一次動 SDL 的批 |
| asset 處理（`v8-arch-gyo2-asset-processing`）：catalog 的路徑改指來源檔、部署的是處理過的檔（改 AS-12 的意思；Bevy asset processor、Godot import）；組裝 `assemble_runtime.py` 會轉檔；遊戲的 shader 放 `assets/<遊戲>/`、catalog 一個一個登記；B2 的 shader 是第一個使用者，之後貼圖壓縮、模型轉檔用同一套；上段（資料形式、asset 契約） | 使用者 2026-11-30（`v8-arch-gyo2-render-b2-q2-shader-as-asset`、`-asset-processing-card`） | 現在；**渲染 B2 實作之前**（B2 等它合併） |
| Steam Deck 當實機測試裝置：低階硬體的效能基準（同一張圖在 Radeon 680M 與 Deck 各跑多少幀）、800p 螢幕與手把輸入、Linux 版原生、Win 版經 Proton（或雙開機原生 Windows）在一般玩家機器上直接跑（只丟打包好的版本；Proton 不等於真 Windows）；不當算力用；SSH 與系統設定由使用者做 | 使用者 2026-11-30（`v8-arch-gyo2-steam-deck-test-device`） | 要實機試玩或量低階效能時（B4 打光、大地圖） |
| 維修通道 Module（`v8-arch-gyo2-maintenance-channel-module`，代號開卡時定）：作者選用的 Module，只讀 Kernel 的公開讀取面（#402 補齊的 `FrozenRegistry`），整理成資料經 Log 等出口送出；UI、報告判讀、hash 計算在 Engine 外；先寫宣告，要答：出口只用 Log 或可遠端查詢（碰 net）、debug build 或編譯期開關（參照 #403 Q-B3-2）、#402 測試側指紋要不要改經它取資料；材料＝#405 補的 bevy_remote／bevy_dev_tools／flecs rest、stats 一節；上段（公開介面） | 使用者 2026-12-01（`v8-arch-gyo2-maintenance-channel-a-prime`） | #405 補完那一節後開卡寫宣告；實作在 #402 合併後（要用補齊的讀取面） |
| ~~`Plan::declaredEdges` 與 `NonDataflowEdges*` 留在 Kernel 的 Plan 上~~ **已定**：#407 Q5 判為 Scheduler 的內部（master 遷移計畫 G1 量測的遺留，排序不讀它們），從 Kernel 拿掉、併進 #402（`v8-arch-gyo2-world-inspection-q1-q6`） | #402 卡 2026-12-01 | #402 實作 |
| `SchedulerShuffleProbe`：只給測試、卻住在 Engine 裡的 seam，和 11-29 原則（「不要額外在Engine上開洞」，`v8-arch-gyo2-kernel-relationship-q2`）同一型 | #402 卡敵對式檢查 nit 2026-12-01 | 下一次動 Scheduler 的批，或維修通道 Module 實作時一起看 |
| #402 審查轉來的後續（皆不在 #402 範圍）：`Fingerprint` 型別搬標頭；「指紋看得到某欄位」的案例改成直接讀公開資訊斷言（改判定，要走改判定的檢證）；golden 改成可逐行比對的文字取代不透明 hash；`NamedSetInfo` 要不要帶成員、`Sets()`／`NamedSets()` 名字易混；測試側指紋改用 Kernel 的 `Hasher`；`FillSystemInfos` 改名 | #402 卡 2026-12-01（設計審查＋純粹 Code Review） | 下一次動 Kernel 讀取面的批，或 #407 實作時一起看 |
| 互動提示的顯示名稱與文字資料化：門與撿起的提示都寫在程式裡（撿起顯示物品 id，例「[E] 拾う nail_ammo ×60」）；物品顯示名稱與提示文字放資料檔 | 使用者 2026-12-01（`v8-arch-gyo2-i2-prompt-text-later`） | UI 的批 |
| #407 維修通道 Module 轉來的後續：`ObserverInfo::id` 要看 `trigger` 才知道是事件 id 還是元件 id（Kernel 讀取面沒有分類）；逐個輸出端補送快照（要 Logging 先交出「誰在收」）；給工具引用的 Data Contract 常數（等第一個工具出現再定）；`world` 快照的計數等「定期送」觸發點一起加（`-world-inspection-q7`） | #407 卡 2026-12-01 | 下一次動 Kernel 讀取面／Logging，或第一個讀維修通道的工具出現時 |
| CI 的「Provision the pinned toolchain and compiler cache」下載 sccache（`Invoke-WebRequest`，v0.18.0）偶發失敗，測試還沒開始就紅：12-01 一天 4 次（#390 L1 macOS 兩次、gyo2 全量 CI 46572705600 windows、另見 46556561910），每次 `gh run rerun --failed` 就過；同日 gyo2 全量 CI 46632360158 的 macOS 在 configure 下載 libunibreak 8.0.1（GitHub release asset，HTTP 618）也失敗一次——下載 GitHub release 的步驟都有這個風險；可考慮在 `native-setup` 與 FetchContent 的下載加重試或改用快取 | 主會話 2026-12-01 | 下一次動 CI 的批（不是測試失敗，不擋合併） |
| unit 組成 (C)（`v8-arch-gyo2-unit-composition`）：照研究 #371 第 7.2 節四步——1 「用」的 CMake 宣告（對所有 Plugin／Module 同一動作，先解 Ink U6）→ 2 產生物拆成「登記檔全部列」與「預設 Module 群組」→ 3 各產品改成程式碼組成（`Add<…>()`）→ 4 拿掉 `gyo_product_units`；上段（建置與編排層介面） | `v8-arch-gyo2-unit-composition-decisions`（2026-11-27） | 第 1 步可單獨先做；開卡時機待使用者 |
| 肢體傷害 (3)：部位資料化 (1c)（`hitbox.json` 標籤＋模式規則表，交換內容傳表索引、模式表進內容比對）、欄位模型 (H3)、擋／不擋欄位 (d)、後果先做 (Z1)～(Z3)；`LimbHealth` 登記固定、掛不掛由模式定；Match 端跑 IK。前置是 E2（model 的 two-bone IK）與模式配置；L4（第一個模式的設定、(Z4) 何時做）開這批時定 | `v8-arch-gyo2-limb-damage`、`-limb-damage-decisions`（2026-11-27） | E2 與模式配置之後、W3 前後（交換內容在同一段一起改） |
| PV3 延遲補償：G6 之後、第一個用手臂判定的模式實機試玩之前；回溯開關與上限由模式資料帶（預設參考 250～500 ms，實值 LAN 量），核心 PvP 關、S5 基準不動 | `v8-arch-gyo2-limb-damage-decisions` L2（2026-11-27） | 肢體傷害（G6）之後 |
| 突變數量的增長判準交風紀委員 | 突變清點卡（#247） | 風紀委員待辦 |
| 每步除了相關突變，再跑一次只數 find 次數的靜態掃描（第 4 批漏 8 個 stale） | 第 4 批後續卡（#265） | 風紀委員待辦 |
| 第 5 批開頭的守衛：Kernel「拿掉的名字不回來」、權威 Module 的 `gyo_expect_links`（不必再加 DEFER 突變） | 第 4 批宣告 9.5、#265 | 第 5 批開頭 |
| entity_store、trace、logging 三個 include 守衛的 `..` 路徑：照 O4 先例補 | #265 設計審查 | 2026-11-22 開卡（`v8-arch-gyo2-stale-cleanup-start`） |
| kernel_guard K6 的標頭分支（守的是寫法）值不值得留 | #265 設計審查 | 下一次設計審查一起看 |
| world_logging 給一個接 `WorldSetup` 的登記函式（登記呼叫 `TakeKernelDiagnostics` 的交換函式「出」），加走真的 `TakeKernelDiagnostics` 的測試；**同時把 O-3 與 O-12 對診斷紀錄的例子改成一致**（Design Invariant 條文，改前給使用者看） | 交換點實作 PR #270 的設計審查；2026-11-23 代碼審計後使用者選 (a) 留交換函式、接上（`v8-arch-gyo2-forwarding-audit-exchange-keep`） | **2026-11-23 完成**（任務卡，`v8-arch-gyo2-kernel-diagnostics-exchange`：`WorldLogging::ForwardKernelDiagnostics`、兩個測試、O-3／O-11／O-12／LG-1；[宣告](kernel-diagnostics-exchange-declaration.zh-Hant.md)、dev_log `2026_11_23_gyo2_kernel_diagnostics_exchange`） |
| `LogWorldLabel<D>`：System 拿不到 World 名，每個描述器各抄一份 Resource（`LogWorldLabel.hpp:10-21`、`Forward.hpp:147-155`）；Bevy 的 `WorldId` 是 SystemParam（`bevy_ecs/src/world/identifier.rs:65`）。只有 Kernel 能補 | 2026-11-23 代碼審計（Fable 檢查 N2） | 另開小批，不併進 KR（KR 卡建議、主會話判，2026-11-23） |
| 「原始碼在哪些頂層目錄」手寫在 6 處（`GyoBuild.cmake` 的 `add_subdirectory`、`GyoCodePage.cmake:27`、`os_boundary_guard.py:31-32`、`tests/common/os/CMakeLists.txt:158`、`naming_guard.py:63`、`test_workflow_gates.py:1162`），AGENTS §9「同一事實一處」；收成一處時要保留「各守衛把清單釘死」 | apps→games 宣告 §6 第 1 項 | **已完成**（`v8-arch-gyo2-build-cleanup`，PR #368）：清單收在 `build/cmake/GyoSourceRoots.txt`（多了 `examples`），code page、它的獨立檢查、建置定義檢查、os 守衛、naming 守衛都讀它；釘死收成一處（`ProcessCodePageTests.cmake` 比對清單內容），設計審查後使用者定（`v8-arch-gyo2-build-cleanup-b1-b2`）：B1 `ProcessCodePageCheck` 回報 repo 內、不在任何根（也不在 `third_party/`、建置目錄）的目錄，B2 不留「守衛的根＝清單」的自測；`GyoBuild.cmake` 的 `add_subdirectory` 是組裝、不是清單，註解指向清單；`test_workflow_gates.py` 的是 owner 目錄（另一件事），改讀 `plugin_removal.PRODUCT_KINDS`、拿掉不存在的 `services` |
| `plugins/` 不在 code page 的根（`GyoCodePage.cmake:27`），也不在 os 守衛的根 | apps→games 宣告 §6 第 2 項 | 已轉 SDL 宣告卡：第一個 Plugin 進來前補 |
| `examples/` 有執行檔，卻不在 DI 11（`ProcessCodePageCheck`）的 manifest 根裡（現存缺口） | apps→games 宣告修訂 1 | **已完成**（`v8-arch-gyo2-build-cleanup`，PR #368）：清單加 `examples`，`cmake.ProcessCodePage` 的合成樹加 `examples/sample`（套用、未記錄被拒、建置定義被拒） |
| asset 在建置側的鏡像（`content_contract.py`）和 C++ 契約不一致（例：`shader_bundles` 一邊必填、一邊可省） | apps→games 宣告修訂 1 | owner asset；搬產品、打包回來前對齊 |
| os.md :318-319 寫「每個存在的根至少要有一個原始碼」，`os_boundary_guard` 對空的產品根是跳過，兩者不一致 | apps→games 宣告修訂 2 | **已完成**：SDL-P（c2185934）已把 os.md 改成「engine、tests 至少一個原始碼，其他根沒有就略過並回報」，和守衛一致；（`v8-arch-gyo2-build-cleanup`，PR #368）核對後只改狀態 |
| `examples/orchestration/product_main.cpp` 不示範取壞掉 World 的診斷紀錄；world_logging 做成登記單位 | 診斷紀錄接線卡 #292 | 有產品需要時 |
| O-13 的字面沒有涵蓋同一條執行緒上的第二個 World（例：同執行緒的兩個 World 都要輸入） | SDL 宣告修訂 19 第 16 節第 3 件 | SDL 子批 W 的宣告一起提條文 |
| `CaseTiming.cpp` 的 listener 與沒有呼叫者的 `Note()`：照 #289 自己寫的條件拿掉 | os 退避卡 PR #293 | 下一次動 os 測試的批 |
| 「loses no signal」的掃描：遺失只落在 `round % 64` 的頭 0～3 格，縮小掃描範圍檢出力可能提高好幾倍（宣告 Q3） | os 退避卡 PR #293 | 要研究時另開一批（使用者未定） |
| os Invariant 8 寫「cleared under its mutex」，但把後備實作的 `pending = false` 移到鎖外任何案例都抓不到（只剩 data race） | os 退避卡的驗證者 | 交設計審查，不加突變（`no-guards-against-misuse`） |
| os.md DI 2 字面仍寫「the host shader tool」豁免，gyo2 的程式已拿掉（`test_os_boundary_guard.py` 的 `test_render_shader_tool_is_runtime_code_for_r4`） | SDL 宣告修訂 20 第 14 節 | **R2a #315 一起改**（主會話 2026-11-24 判：shader 工具在 `plugins/sdl_gpu` 照 R4，例外已無對象） |
| 建置層內「遊戲目錄」的規則手寫 4 處；KIND 集合有 3 個讀者；4 個只寫不讀的值 | apps→games #294 設計審查 | **已完成**（`v8-arch-gyo2-build-cleanup`，PR #368）：`games/<名>` 收成 `gyo_game_directory`（`GyoGameRegistry.cmake`，回傳相對路徑）；`assemble_runtime.py` 的 `--kind` 只檢查不用、拿掉，KIND 剩寫的一方（`GyoRuntimeDeployment.cmake`）與讀 manifest 的一方（`package_contract.py`）；只寫不讀的四個值拿掉（`GyoBuild.cmake` 第二個迴圈的 `GYO_GAME_SOURCE_DIR`／`GYO_GAME_BINARY_DIR` 也是） |
| `MirrorTests` 的瘦身；`ProjectComposition` 測試對產生器敏感；測試資料仍叫 `sample_app` | apps→games #294 | **已完成**（`v8-arch-gyo2-build-cleanup`，PR #368）：`MirrorTests` 只留 Red 回歸與「不帶產品登記、產品、tests、CI」，突變 `gdir-mirror-drops-build-cmake` 退役；`ProjectComposition` 的兩個 `#error` 建置改 `--clean-first`（預設產生器重現 4/8 失敗→修後 8/8 通過）；`sample_app`／`other_app` 改 `sample_game`／`other_game` |
| README 三語版、`docs/architecture.md`、`docs/creating_games.md`（#294 由 `creating_apps.md` 改名）大多是 master 的舊內容 | apps→games #294 | 圖書管理員 |
| `RejectedSpawn` 的當場回傳值把 hook 輪也算進去（既有；KR 已把 `ChildOf` 的當場回傳值改成只看這一筆） | KR #295 dev_log「審查之後」 | 下一次動 Kernel 的批 |
| Kernel 的 `Detail::Relationships` 和 `Derive` 的旗標重疊 | KR #295 dev_log「審查之後」 | 下一次動 Kernel 的批 |
| HarfBuzz 單檔彙整 `harfbuzz.cc` 本機編譯 172.6 s（T 的停止門檻 180 s，只差 4%；FreeType 35.4 s，合計 208 s／門檻 300 s）：單一編譯單位不能並行、可能成為建置的關鍵路徑；起因是 SDL 總宣告第 9.1 節「third_party 無條件加入、每個組態（含 Match）都建」。改法候選：改編上游個別 `hb-*.cc` 讓它並行／HarfBuzz 精簡組態／third_party 跟著有人用才建（建置圖的 Architecture Delta） | T #297（主 checkout `build/evidence/gyo2-sdl-text/build-time/measurements.md`、design-review 第 3 條） | 下一個加 third_party 的批之前看；或 L1 時間明顯變長時 |
| hitbox 回溯（lag compensation）：master 沒有（判定用當 tick 姿勢），GYO2 要做是全新設計；命中形狀的姿勢要等 model＋骨骼動畫（Match 端也要） | PvP 移植準備（共享筆記 `gyo2-pvp-prep-physics-needs.md`） | PvP 移植時，和網路、權威一起設計 |
| **已定（2026-11-23，`v8-arch-gyo2-model-now`：現在就開，選 (B)；2026-11-26 動畫研究 #363 指出此列未更新）：model Module 的時機**——前提：model 放 Engine，做成 `engine/modules/model` 函式庫（`library_only=yes`、`default=no`、無 `ModelModule`；節點、材質、蒙皮網格、動畫片段、取樣 Pose＋ufbx adapter）。(A) 照 11-19 跟著產品（PvP、model_viewer）回來／(B) 現在當基礎做，排在 SDL 之後或併進畫面子批 | 主會話 2026-11-23 提（原文只在對話，11-23 晚補進本表） | PvP 移植準備的盤點出來後交使用者 |
| **已定（2026-11-23，`v8-arch-gyo2-skeletal-animation-layers`：第 1 層含混合放 model、第 2 層播放器先不做由遊戲照 tick 推導；2026-11-26 #363 再比較後推薦維持）：骨骼動畫的三層**——1 資料與取樣（骨架、片段、時刻 t 的姿勢純函式）→ model 函式庫；2 播放（每個實體播哪個片段、播到哪裡，照 World 時間前進取樣 Pose）→ 登記單位 `animation`／`AnimationModule`，PvP 進模擬所以要能進回滾、取樣照 tick，碰時間／回滾／權威，是基盤；3 蒙皮顯示 → render，經 Extract 拿 Pose。hitbox、切片段、混合規則是遊戲規則 | 主會話 2026-11-23 提（同上） | 同上 |
| **已定：留著**（`v8-arch-gyo2-decisions-2026-11-24-morning`）：`tests/common/model/contract/skinned_bar.fbx`（#313 合進 gyo2）帶著本機絕對路徑（含使用者名稱，Blender 寫進貼圖的路徑）；#317 已改成從 `/tmp/gyo_model_contract/` 匯出、重產的檔沒有，但舊內容仍在 gyo2 的 git 歷史（b6196726 之前）。不 rebase、不強推的前提下只能留著 | model #317 | 不處理 |
| 動畫事件（PvP 盤點 4.6 放在第 1 層，model #313 範圍沒做）：model 的純函式「區間內穿過了哪些時刻（含跨 loop）」＋它的資料；PvP 的事件在 `viewmodel.anim_events.json`（例：`Armature|Reload` 1.887 s 的 `magazine_in`），JSON 的讀法與事件→聲音是遊戲的 | model #313（`model.zh-Hant.md` 第 5 節、dev_log 後續；使用者「沒做的，可以轉給主會話。」） | PvP 移植接 viewmodel 動畫時 |
| **K 已取消、改移植 master 的 tools**（`v8-arch-gyo2-k-cancelled-port-master-tools`；以下兩點移到 tools 移植）：ImGui 預設 16 位元索引，`RenderCommands` 用 32 位元，K 要定 `ImDrawIdx` 怎麼接；R2a 沒排 extract schedule，第一個讀來源 World 的子批（K 或 R2b）排 | R2a #315 | 子批 K 已取消；`ImDrawIdx` 由工具移植 #428 的 L-1 處理（宣告修訂 1）；extract schedule 已由 R2b 排（#319） |
| R2b 讀 `ImageData` 照 `image.zh-Hant.md` 第 2 節：RGBA8、straight alpha、第 0 列在最上面、不翻轉、rowPitch＝寬×4、色彩空間是標籤；上下方向在 R2b 的 UV 轉換單一邊界處理（master 坑 17）。另：X1 定的 2D 排序是 z 大在前 | I #301、X1 #298 | 子批 R2b（開卡時寫進 brief） |
| 角色控制器（#311，照 avian MoveAndSlide）的已知缺陷 S1：`BoxSet` 相鄰同高方塊的接縫，`CapsuleY(0.5,0.5)` 走過最大抬高 8.8 mm、水平速度慢約 10%（相鄰頂邊給 11° 的接觸平面）；PvP 體素地圖接縫多。主會話判（卡片建議）：修在 Engine，照 parry 複合形狀 `FIX_INTERNAL_EDGES`（`src/shape/compound.rs:30-40`），`BoxSet` 加作者可選的旗標。比過：(a) 工具烘焙時合併共面方塊／(b) Engine 旗標←選／(c) 作者在 onHit 忽略近地面平面 | 3D 物理卡 #311（owner 頁第 3 節、dev_log `2026_11_23_gyo2_physics_3d_move_and_slide`） | 3D 物理卡第三個 PR（疊在 #311 上） |
| `BoxSet` 的 `FixInternalEdges` 預設改 ON（主會話判，2026-11-23）：照 parry／avian 的 Voxels 形狀（無開關、永遠用鄰居分類避開內部邊，parry `src/shape/voxels/voxels.rs:14-28`），`BoxSet` 用途就是體素地圖，Compound 預設 OFF 的理由大多不成立；§1-10「既定値は便利に」；OFF 時 PvP 忘了開 S1 會靜靜回來。比過：OFF（照 Compound）／ON←選。代價：建立時一次 O(n log n)＋每方塊每面一格記憶體。§12 的「照 parry 定」是卡片自己寫的，改預設不是放寬判定 | 3D 物理 #312 | — |
| 互相重疊（非剛好相接）的方塊 `BoxSet` 不當延續（#312 限制）；要不要由體素工具／voxel 契約保證 colliders 不重疊 | 3D 物理 #312 | PvP 的地圖／體素那一批回來時在契約裡定 |
| W（#308）CI 沒驗到、留實機的：執行中改「能不能改大小」、`ResizeWindow`、游標（warp、相對移動、進出）在真視窗上的行為 | W #308 | Object_Connect 第一次在實機跑時 |
| 角色控制器不放站地、坡度、台階、貼地、重力（rapier 綁在控制器裡；§1-1 作者的規則） | #311 卡片判斷 | 只記錄 |
| Bevy `TransformHelper`（從 `Transform`＋`ChildOf` 當場算全域姿態）：目前沒有判定讀姿態，沒加 | X2 #303 | 有 System 在傳播之前要讀全域姿態時 |
| 3D 物理卡（#309）照新 AGENTS 自判的四件（使用者可在合併前推翻）：(1) `BoxSet` 的加速結構不改結果（等於依索引線性掃描，最近者＋平手規則答案唯一；BVH 而非均勻格）；(2) 內部 double、結果 float（大地圖精度，Jolt DOUBLE_PRECISION、parry f64）；(3) 不另立物理姿態元件，`Transform` 就是判定值（CCR-12），有剛體時重看（RC-P3-3）；(4) World 查詢遇不支援的組合整個回 `Unsupported`（P3-4、§1-9） | 3D 物理 #309（宣告 4.2、4.4、第 5 節；owner 頁 `physics-3d.zh-Hant.md`） | 只記錄；角色控制器在同一張卡另開 PR |
| I 卡照 L17 自判的六件 I-1～I-6（只有 RGBA8；settings 只收 colorSpace；image 是 library_only、產品自己 `Register<PngLoader>`；型別名 `ImageData`；長寬上限各 16384；stb 只抓單一檔＋SHA-256）在 `image.zh-Hant.md` 第 5 節。照新 AGENTS §2.6 不必逐條核准；使用者想推翻時再開 | I #301 | 只記錄 |
| **Object_Connect 移植實作**（**2026-11-24 四段全部合併**：#314 1d591cd1、#316 a083d2a4、#318 a3757a5f、#321 2376bac7，`v8-arch-gyo2-object-connect-port-merging`；2026-11-24 開卡 `local_f0c55417`；使用者「我只看到你宣告做完了，實作移植呢？」）：移植準備（#302、#304）只搬了遊戲邏輯與 World 側，沒有主程式、畫面、輸入、聲音、文字。分段：主程式＋W 的輸入＋T 的文字（現在）→ A 合併後接聲音 → R2a 合併後用 2D pass 畫出來、實機可玩 → R2b 合併後補動態頂點與固定解析度縮放 | 主會話 | 進行中 |
| Object_Connect 盤點的 Engine 缺口（`games/object_connect/docs/porting-inventory.zh-Hant.md`，#302）：G3 游標 warp、G4 滑鼠相對移動量、G5 游標進出視窗、G6 視窗不可改大小 | Object_Connect 移植準備 #302 | 子批 W（開卡時寫進 brief） |
| Object_Connect 盤點的 Engine 缺口：G1 播放中改音量、G2 循環播放 | Object_Connect 移植準備 #302 | audio 小批（Object_Connect 要聲音前） |
| examples 只有一個 `examples/CMakeLists.txt`：第一個帶 `sdl*` 的 example 要能被 `plugin_removal.py` 拿掉（例：每個 example 一個目錄、照目錄加入），否則 CI 的 core 步驟報「still names the removed Plugin」；Plugin 自己的測試可用 `gyo_product_units(... PLUGINS <自己>)` | P #300 | 子批 W |
| master 留下的 SDL「component」機制是死碼、沒接上 `plugins/sdl`：`GyoComponents.cmake` 的 `SDL_*`、`GYO_ENABLE_SDL3`（無人讀）、`GyoRuntimeDeployment.cmake` 的 `TARGET SDL3-shared`（在 Plugin 加入前查，永遠 false）、core preset 的 `GYO_BUILD_SDL_*`；寫在 `sdl.zh-Hant.md` 範囲の限界 | P #300 | 重審產品登記機制那批（Object_Connect 移植時） |
| ~~SDL 升到 3.4.20~~ 由移動卡頓卡升到 3.4.22 取代（HANDOFF `v8-arch-gyo2-1211-move-stutter-sdl-upgrade`） | P #300 | 移動卡頓卡 |
| SDL-1 的原始碼掃描與「SDL 只被 `sdl*` PRIVATE 連結」的設定時檢查（總宣告 9.1） | P #300 | K 之後 |
| SDL 目前靜態建置（master 是動態）；改回動態要和 K 的打包一起，並處理上一列的順序問題 | P #300（卡片判斷，可推翻） | K 的打包 |
| CI 在「另一棵原始碼樹」上建置時，Windows（sccache＋MSVC）疑似把 checkout 的 object 給副本用（`std::source_location` 是原路徑，`authority.authority_sources` 失敗；本機無 MSVC 未證實）：之後這類建置不該和 checkout 共用編譯快取；工作流程政策規定 launcher 只由 native-setup 設 | P #300 第三輪 CI | 下一次動 CI 的批 |
| `AssetLoaderRegistry`、`AssetStoreDiagnostics`（共用處的兩個視圖）在正式程式裡沒有讀者，只有測試讀；「asset 不依賴 threads」（`asset.zh-Hant.md:129`）讓 `WorkerPoolExecutor` 只轉手，判保留（測試的完成順序接點） | 2026-11-23 代碼審計 | 產品第一個用到 asset 時再看 |
| 守衛的讀法再收斂：entity_store_guard、os_boundary_guard 各自還有一份 `strip_comments_and_strings`；「切段找 `..`」的同一段寫法有 5 份 | #269 | 下一次碰守衛的批 |
| naming_guard 的 `SCAN_ROOTS` 沒涵蓋 `build/acceptance` | #269 | **已完成**（`v8-arch-gyo2-build-cleanup`，PR #368）：`SCAN_ROOTS` 改讀共用清單 |
| 三份突變清單的路徑還指向 master（big-map engine_format 67 個、audio 12 個、time-threads-trace 6 個）；authority_scan 的路徑寫法待確認。2026-11-22 交換點卡的靜態掃描：所有清單裡 find 指向 gyo2 已刪檔案的共 103 條（master 時代舊計畫的清單） | #269、#270 | **已完成**（`v8-arch-gyo2-mech-cleanup`）：engine_format 整份刪除（68 退役）、time-threads-trace 的 `tt2-*` 6 退役（`TraceSink` 不在 gyo2；傳輸決定搬到 logging LG-6，逐條比對後 `tt2-flush-no-wait` 改寫成 logging 清單的 `lg-file-flush-no-wait`，另 2 條列下一列）；audio 已被 audio 重審、#288 跟上；authority_scan 的 `file` 以清單所在目錄為基準，18/18 killed。掃描後全部清單的 `find` 都恰好命中一次 |
| logging LG-6 的兩個決定沒有突變守：「推進空佇列才喚醒寫者」（`JsonLinesFileSink.cpp` 的 `if (wake) writer->Notify();`；現有案例都 Hold 住 output，突變只會 timeout）、「Close 寫完停止後取到的那一批、再寫結尾行」（沒有決定性的案例）。都要先動測試再加突變 | 機械清理卡（`v8-arch-gyo2-mech-cleanup`）退役 `tt2-no-wake`、`tt2-final-batch-unwritten` 時的比對 | 下一次動 logging 的批 |
| 實樹陽性對照重疊：`wt-guard-real` 與 `nm-real-acronym` | #269 | 下一次碰 naming 的批 |
| 作者寫 `WorldGeneration` 就能結束或重新進入生成，`Product::Regenerate` 不必做 | 生成世界 PR #272 的設計審查 | 有產品需要重新生成時再看 |
| 預設都帶 `entity_ids` 與回滾時，配發器沒有登記成可回滾 | 同上 | 回滾與 entity_ids 一起動的批 |
| 網路複製的外來編號也要先動配發器的範圍 | 同上 | 網路複製那批 |
| 「條件擋住的讀者拉住保留」是事件游標契約的問題 | 同上 | 狀態機那一批提 |
| 私有常數 `kSkeletonOwner` 的名字已過時 | 同上 | 下一次動 orchestration 的批 |
| 權威突變 `au-z6-skipped-counted` 存活（find 在 `ServerAuthorityStrategy.cpp` 的 `RunsWhileResimulating` 那行，replace 換成 `MountedIn`）：突變過時（fadaeb55 之後兩者可能等價），或測試在 #269 之後失去檢出力；不是第 5 批造成 | 交換點卡的合併前完整突變（0bca189d；證據 主 checkout `build/evidence/gyo2-exchange/full-mutation-0bca189d/authority_mutations.log`） | 2026-11-22 開卡查，PR #273（原因：61d6f72c 起測試失去檢出力；修正：expect 改指既有 CHECK `[au-z6-mount-added-after-skip]`，不放寬判定）|
| 入口寫 **Component** 的決策輸入時沒有輸入歷史，預測的 World 重跑時讀到最新值；61d6f72c 只替 Resource 解掉（代為登記 `rollback.Input<T>()`），Component 那邊還在。機制層問題（`v8-arch-gyo2-component-input-history-gap`） | au-z6 卡（PR #273）| 已含在網路宣告第 3 步（已核准），網路卡做 |
| N13 條文補兩條判斷、兩個例外：2026-11-22 使用者「照建議補」，PR #274 已合併（8e894776，`v8-arch-gyo2-n13-rule-text`）。剩 tests/、examples/ 的 493 處全名（89 檔）與 `GYO::Test` 裡的寫法；過時註解 `BufferedStream.cpp:10`、`MountPoint.hpp:7` | N13 短名卡（#271） | 493 處：下一次碰測試命名的批 |
| 生成世界的文件遺留：dev_log 開頭改已合併（PR #272，879350d4）、CI 補 run 45019227814；核准頁第 5 節補 16a3b0d9 的 L1；README 索引兩行改已合併；宣告「三家讀檔都重新配號」改正（flecs 是混合型，`deserialize.c:129-168`；讀檔卡 2026-11-22 指出） | 生成世界卡（#272 合併後） | 下一批一起改（第 1 批先例） |
| 已合併批次的 dev_log 開頭補「已合併」：threads／io（PR #277，0f3be2cc）、狀態機（PR #281，1df88fe7；L1 run 45042604998） | threads／io 卡、狀態機卡 | **已完成**（`v8-arch-gyo2-mech-cleanup`） |
| loader 失敗訊息裡的 id 由每個 loader 各拼一次、store 又加一次（設計審查 S-2） | audio 小批 #288 | owner asset；第三個 loader 出現前定 |
| `Mixer.cpp` 裡兩份手寫的 SPSC 環（設計審查 S-3） | audio 小批 #288 | SDL 後端接上 `Render` 之前整理 |
| 突變 `au-ctl-stress-reassign-every-block` 在 gyo2 上兩次存活（時序偶發，未改的程式上也存活） | audio 重審、audio 小批 | 下一次動 audio 時重看這條突變 |
| 建置層仍寫死 master 的 `apps/`（`build/cmake/GyoAppRegistry.cmake:261`、`GyoApps.cmake:38`、`GyoBuild.cmake:68-91`、`tests/common/ci` 的 app 測試）；頂層已定為 `games/`（`v8-arch-gyo2-top-dirs-games-assets-tools`） | 主會話 2026-11-23 | **2026-11-23 完成**（PR #294 併入 `gyo2`，92d398b5；使用者「ci 綠了就合併」）（`v8-arch-gyo2-build-games-dir`，任務卡；方案 B：目錄與用詞 app→game、四個守衛的掃描根、複製整合的 mirror；dev_log `2026_11_23_gyo2_build_games_dir`；LIM-9） |
| gyo2 上狀態機的測試有一個編譯警告（網路卡的實作者跟上 gyo2 時看到；Windows 若把警告當錯誤會擋住） | 網路卡 2026-11-23 | 看 #275 的 L1（run 45056638255）；擋住就交網路卡在同一 PR 修，否則下一次動狀態機的批 |
| **Kernel 的 `Message` 與 `Summary`**：`Summary` 雜湊每個訊息緩衝的序號與游標，依完成時序或外部事件發訊息的 Module（網路、輸入）會讓摘要依時序變；asset 用 Resource 繞開。要不要給訊息型別「不進摘要」的選項 | asset 宣告第 15 節第 8 項 | 2026-11-23 開卡（`local_b3d28b59`）；宣告修訂 1（分支 `claude/gyo2-kernel-summary-messages-decl`）建議 (b) 回到摘要版本 1（只收每種訊息的筆數與內容，拿掉序號與游標表）；權威 digest 本來不收訊息、受影響的是用 `World::Summary` 判相同的測試；使用者選 (b)（`v8-arch-gyo2-kernel-summary-messages`）；實作完成 PR #287，合併前核准（`v8-arch-gyo2-kernel-summary-messages-merge-approved`）；2026-11-23 使用者「合併 #287」，已合併（72b664fb） |
| **Kernel 負向編譯樣本可能空過**：`tests/common/kernel/CMakeLists.txt:231` 只在輸出裡找標記，同一行有無關硬錯誤時編譯器印出原始碼行、標記就在裡面，樣本永遠通過；asset 改用「靜態斷言失敗＋標記同一行」 | asset 宣告第 15 節第 12 項 | 2026-11-23 開卡（`local_b3d28b59`）；PR #286：重現空過、判法收成共用函式 `tests/common/support/ExpectStaticAssert.cmake`（Kernel、world_logging、world_asset 三處）、27/27；§14.4 已核准，**PR #286 已合併**（94ca1517，`v8-arch-gyo2-compile-fail-judgement-merged`） |
| 負向編譯樣本在判法以外的骨架（對照組、迴圈、MSVC 旗標）三處各有一份（Kernel、world_logging、world_asset） | #286 設計審查 should 4 | 下一次碰負向編譯樣本的批收成一份 |
| 游標的鍵含 System 的索引、跟登記順序走，和 D-9／J-44「對登記順序不敏感」相衝（讀程式推得、未實測）；摘要選 (b) 時離開摘要 | Kernel 卡 | 摘要定案後看還在不在 |
| asset 丟棄件數（E3）沒有出口：登記單位原本沒有 Product 結束回呼 | asset 宣告第 15 節第 9 項 | 交換點批已加 O-15 `OnDestroy`，待確認是否已解 |
| 批次表 asset 列的依賴（生成世界、JSON）與單位兩個；SDL 那批範圍記「image Module（stb adapter）」 | asset 宣告第 15 節第 1 項 | 已轉 SDL 宣告卡 |
| v2 之前的 target 文件（`runtime-composition` §3a 與 DI 3、`target/README.md` K.3 表 A3、A4）建立在已拿掉的前提上；舊頁 `assets.zh-Hant.md` 與 `rebuild-1111-decisions-status` 對 11-11 方向 2 已推翻的狀態要更新 | asset 宣告第 15 節第 2、7 項 | 主會話的文件整理（併「v2 之前的 target 文件」那件） |
| 打包時附第三方授權告示加 stb_image | asset 宣告第 15 節第 3 項 | 併「打包時附第三方授權告示」 |
| catalog 工具（audio_editor、model_viewer 寫——model_viewer 也寫事件檔登記，舊寫法「只讀」不準；ui_editor 讀）搬回時照新的契約（格式歸 asset；#428 Q4＝A 只插入那一行、新增或更新） | asset 宣告第 15 節第 5 項 | 搬產品時 |
| io 裡還有沒人用、但不在重審宣告清單裡的介面：`IOFwd.hpp`、`IFileSystem::Name()`、`FileInfo` 的 ctime／atime／permissions、`NormalizeOptions` 的旗標；`OS::Files::DefaultCaseSensitivePaths` 留不留未定（threads／io dev_log「後續」） | threads／io 卡（#277） | 下一次動 io 的批照同一判準（該不該存在）處理 |
| `gyo_os_tests`／`os.wake_fallback` 在本機負載下偶爾逾時：**原因已切分**（os 逾時卡 PR #289，`v8-arch-gyo2-os-test-timeout-cause`）——屬「測試」：`WakeSignalTests.cpp`「loses no signal」的 signaller 自旋 4096 次後 yield，負載下每次讓出 CPU 最多約 10 ms，案例時間≈進 Block 的回合數×反應延遲（16363×1.695 ms≈27.7 s，實測 27.9 s）；觸發條件屬「環境」（機器的 CPU 負載）；「實作」沒有證據（WakeSignal 喚醒延遲負載下約 10 µs）。60 秒本身沒重現；負載下這個案例的檢出力變弱（進 Block 的回合 2.5～19% → 26～88%）。**範圍の限界**：網路卡那一次 `os.wake_fallback` 失敗的輸出沒存到，分不出失敗或逾時 | os 逾時卡 | #289 只加觀測（使用者選 (d)），2026-11-23 已合併（3dd3c272；使用者「你把需要合併的，按順序合併掉。」）；改退避的 (e) 另開卡（`local_3ef794a9`，PR #293）：**2026-11-23 使用者撤回退避的修改，只拿掉 Note**，PR #293 已合併（558d41bf；使用者「L1 過了就合併」）（`v8-arch-gyo2-os-wake-test-backoff-withdrawn`；CI 與 Linux 上沒有這個問題，只在 Intel Mac 本機滿載時出現） |
| `target/v2/README.md` 的 dev_log 清單：每合一個 PR，其他開著的 PR 就在這裡撞一次 | 2026-11-23 合併順序 | 待使用者決定要不要改寫法 |
| `orchestration_mutations.json` 約第 3521～3532 行留著 `or-exch-round-after-failed-in` 的舊副本（find 是 C19 之前的寫法，少了收尾 `},` 而和 `wg-held-not-cleared` 黏成一個物件，鍵重複被後面那組蓋掉）。同 id 的現行版（find 對 `RunRound`）在後面另一個物件，已執行並 killed（`build/evidence/gyo2-exchange/c19-mutants.log`）。刪掉舊副本後解析結果完全相同（282 條、無重複鍵、find 各命中一次），不必重跑。threads／io 卡發現（它判成「從沒執行過」，實際只是殘留文字） | 7b4cf2e9（交換點補回突變時）；threads／io 卡 2026-11-22 | **已完成**：讀檔實作 d7c0dd74 時已正規化（`2026_11_22_gyo2_restore_impl` dev_log）；機械清理卡確認 288 條、無重複鍵與 id |
| 游標宣告第 3.2 節引的 lightyear 行號漂移（現在 `receive.rs:54、:105-110、:153-160、:447-456`） | 狀態機卡交叉比對 | 圖書管理員 |
| 「送進 World 外服務的時刻都是時間基準」要不要成跨 Component 規則（對照 `docs/cross-component-rules.md`） | audio 重審宣告 DI 3 | 圖書管理員 |
| asset 宣告第 140、994 行仍寫 SDL adapter／ufbx「未定」，已由 `v8-arch-gyo2-sdl-q1-b-prime`、`-sdl-q2-ufbx-stb-module` 定 | SDL 宣告卡 | 圖書管理員 |
| 回滾頁 R-2 前提 1 要不要明寫「`Changed<T>`／`Res::Changed()` 讀的是 stamp，不在前提內」 | Kernel IsChanged 卡 | 下一次動回滾 Module 的批 |
| time-events 宣告 5.1 第 3 項「VirtualTime 用 `Changed<…>` 抓暫停」不成立（每幀被 AdvanceTime 寫）；宣告不改，Kernel 說明頁列出 Engine 每幀寫的 Resource | Kernel IsChanged 卡 | 由 Kernel 卡的說明頁收掉；宣告是當時紀錄不改 |
| 事件游標重評（停跑的讀者拉住保留、恢復時補讀；Kernel 的事件游標契約） | 狀態機修訂 8 交叉比對，使用者選 (A＋)（`v8-arch-gyo2-state-machine-r8-crosscheck`） | 2026-11-22 開卡；同日使用者定 (A)＋說明頁、不改 Kernel（`v8-arch-gyo2-event-cursor-reeval-author-side`）；**PR #278 合併**（6ee8d8b1） |
| Engine 公開標頭與共通測試裡的產品名（`v8-arch-gyo2-oc-separation-review` 1、2）：window／input 標頭的 Object_Connect G 編號只留 Bevy 對應；sdl_gpu、audio、image、text 測試的產品名與「Object_Connect-sized」預算改成 Engine 自己的目標（判定不動） | 架構師 2026-11-24 | **已處理**：#319 的獨立 commit 29d27487 |
| **已定 (a)（暫定，`v8-arch-gyo2-oc-fast-float-a`）**：Object_Connect 直接連 `gyo_fast_float`（`v8-arch-gyo2-oc-separation-review` 3）——產品自己宣告依賴；使用者「後面我想想如何改」 | 架構師 2026-11-24 | **註解已合併**（#328 034ab13f）；之後使用者可能改 |
| `sdl_gpu.frames` 允許全部幀被跳過（swapchain 拿不到畫面時 0 幀也算通過）；Object_Connect #318 在 Linux Xvfb 的隱藏視窗 63 幀全跳過，是遊戲測試的「至少顯示一幀」抓到、sdl_gpu 自己的測試沒抓到 | Object_Connect 卡 2026-11-24 | **已處理**：#320 c862aed1（2D／3D 幀測試改用顯示的視窗、要求至少一幀送到視窗） |
| `engine/modules/render/include/engine/render/RenderCommands.hpp:5-9` 開頭註解過時：還寫「R2a 只有 2D pass、3D 跟 R2b 來」與「view 拉滿整個目標」；R2b（#319、#320）之後是 `Pass2D::viewport` 與 `Pass3D` | Object_Connect #321 設計審查 2026-11-24 | 下一個動 render 的批順手改（K 已取消） |
| Object_Connect 拖線時不切 `CursorGrab::Locked`：視窗貼螢幕邊時推不過那個邊；要把 `PointerWrap` 改成相對量追蹤（產品內的改動） | Object_Connect 卡 2026-11-24（#318、#321 的已知限制） | **使用者實機試過**（2026-11-24「這個我已經試過了。沒多大問題。」）；**已合併**：#329 f332b234（Engine 選項）＋#328 034ab13f（鎖游標＋fast_float 註解）；Windows 實機速度未量 |
| JSON Module 加排版輸出（pretty print）：`gyo.ui` 經 JSON Module 寫出變成一行，Editor 回來前要有排版輸出，否則檔案 diff 沒法看（`v8-arch-gyo2-sdl-u-three-judgments` 2） | U #322 | **已開卡**（`v8-arch-gyo2-big-map-and-json-pretty-start`） |
| `TextComposition.cursor` 改成位元組、由 `sdl_window` 的 adapter 換算（同 winit；`v8-arch-gyo2-sdl-u-three-judgments` 3） | U #322 設計審查 S2 | **已處理**：#326 bec63ca5 |
| `MeshGeometry` 累積 view 狀態、`worldFromView` 反兩次（#418 E0 審查 B6＝F2；要改 camera，E0 不碰）；另 A2「深度 pass 不用材質的 vertex」（宣告 E.3.9、RC-E0-3）交 C4 留意 | 渲染 E 卡 2026-12-05（設計審查＋純粹 Code Review，報告在主 checkout `build/evidence/v8-arch-gyo2-render-e0/`） | B6：下一次動 camera／`MeshGeometry` 的批（候選 D 卡的相機畫面一般化之後）；A2：C4 實作時 |
| RC-D1-2 霧的散射照陰影衰減（D1 沒做；條件是 C1 方向光陰影，已隨 #417 合併） | 渲染 D 卡 2026-12-05（D1 回報） | 主會話排：D 卡在 D3 之後做（同一條 D 線、同一批檔）；2026-12-10 小宣告核准、unlit 也衰減（`-1210-rc-d1-2-approve-a`）；2026-12-10 實作已 commit `fe09a684f`（分支 `claude/gyo2-render-d1-2`），PR 等 #480 合併後 merge gyo2 再開；**2026-12-11 已實作**：分支 `claude/gyo2-render-d1-2`（`fe09a684f`，從 D3 `4ea469dbb` 開，Mac 驗證過），等 #480 合併後 merge gyo2 再開 PR；**2026-12-11 合併** `d20553520`（PR #495，`-1211-merge-476-495-491`），D 線做完 |
| #418 E1 審查轉來的後續：(1) M7 的死角——`emitting` 關掉超過一個 lifetime 再打開，one-shot 不會發射，記進 RC-E1-7 的觸發條件；(2) 重構候選 M1（`bool queued` 分兩種輸入）、M4 其餘（blend／深度／cull 的 data clump）；(3) 未確認：正交相機下 `Velocity` 的方向（宣告只寫了透視相機）；(4) H1 補的三個空 `HashValue`（`Queued3dDraws`、`ExtractedEmitters`、`ParticleStore`）在 #433 C2 落地後改成「不進摘要」的型別宣告（`-433-c1-c2-shape`），後合併的一方改 | 渲染 E 卡 2026-12-05（E1 設計審查＋純粹 Code Review，報告在主 checkout `build/evidence/v8-arch-gyo2-render-e1/`） | (1)(3) RC-E1-7 動工時；(2) 下一次動 effect_render 的批；(4) #418／#433 誰後合併 |
| #439（#433 C1）審查轉來的後續：(1) 標籤當登記的唯一來源（`r.Set<L>()`、System 名字從標籤來，去掉 60 處 `std::string(X::kName)`；登記形狀的改動）；(2) 標籤帶值，讓執行期組名的 System（`Timeline:<name>`、`RollbackRecord:<name>`、`Log<name>`）能當排序目標 | #433 卡 2026-12-05（`-433-c1-review-q`） | (1) 下一次動 Kernel 登記形狀的批；(2) 第一個指向它們的排序出現時 |
| **已定：移植做完再開**（`v8-arch-gyo2-big-map-after-ports`）**大地圖線**（`v8-arch-gyo2-pvp-playtest-2026-11-24` 3）：master big-map（1 km²、cell 0.5 m、`gyo.voxel_map`＋`gyo.voxel_region`）做到格式、分塊工具、broadphase，scene v1 與 pa-measure 沒做；gyo2 只有單檔 v1、無剔除、無地圖編輯器；約 200 m 見方內現狀可行（未量）。開線要照 gyo2 重對層的歸屬（工具與遊戲只用資料形式交接） | PvP 卡 2026-11-24 | 兩個移植做完後 |
| **已合併 (B) 准許換來源**（`v8-arch-gyo2-sdl-r1b-merged`，#334 d9555e62；宣告 `sdl-extract-replace-declaration.zh-Hant.md` 修訂 1，分支 `claude/gyo2-sdl-r1b-extract-replace-8886f8` 6ff83c7b）。更正總宣告 6.1-4：只有 (B) 要改 Kernel 條文（DI-KS 13、26、37、D-E14；新增 DI-KS 38、RC 29），(A) 只改編排層 O-8、O-12 | R1b 卡 2026-11-25 | 已合併 |
| PvP：連線目標、userId、token 在 `NetProductOptions`（建 Product 時定）、前台 World 一準備好就握手；要「每次換前台時才給目標、大廳不連線」要由遊戲或 net 定（R1b 的用法：前台 World＋渲染 World，runner `ReplaceWorld("front", {extra})`） | R1b 卡 2026-11-25 | **主會話判 (1)**（`v8-arch-gyo2-net-connect-target-per-world`）：PvP 卡另開 net PR；PvP 改成換前台 World 要等 R1b 與它都合 |
| gyo2 上原本就 stale 的 15 個突變（find 對不上現在的程式），R1b #334 的 dev_log 列了清單 | R1b 卡 2026-11-25 | **已開小卡**（和 net 重連順序同一張） |
| 給使用者知悉、目前不採：由 Kernel 給 World 唯一 id（像 Bevy 的 `WorldId`），讓 Extract 參數自己偵測來源換了（R1b 實作審查提的替代做法；Kernel 要加新概念） | R1b #334 實作審查 | 不排；要用時再議 |
| **Gateway 的移植與其後的服務**（`v8-arch-gyo2-game-flow-and-gateway`）：Match 以外所有事情的入口（大廳房間列表、建房與加入、準備與鎖房、配對與分配 Match、存檔讀寫、身分與連線憑證），有狀態的在它後面的服務；master 的 `services/gyo_gateway`（Go）未移；交給 Client 的是 `NetConnectTarget`，token 由 Match 的 admission 驗；建置已有 `gyo_game_add_go_service` | 使用者 2026-11-25（PvP 卡轉） | **算在 PvP 移植裡**（`v8-arch-gyo2-gateway-in-pvp-port`）；待開卡 |
| 房間 World（商人交易、接任務）與合作／生存兩種模式的規則與結算（`v8-arch-gyo2-game-flow-and-gateway`）：master PvP 沒有，是新功能。**已定的掉線規則**（`v8-arch-gyo2-disconnect-rules`）：結算時還掉線的算死亡；掉線者的位子保留、不讓出；新玩家不能中途加入 | 使用者 2026-11-25（PvP 卡轉） | 待排（移植之後） |
| **遊戲流程框架（主菜單）卡**（`v8-arch-gyo2-next-game-flow-not-harness`；使用者 2026-11-25「照建議，第 4 段完成再開流程框架卡」）：主菜單 World → 單人（房間 World → 遊戲 World，不帶連線目標）／多人（Gateway 大廳 → 房間 → 遊戲 World 開始時帶 `NetConnectTarget`）／設置（使用者資料目錄）／退出；換場景用 R1b 換前台 World（不關窗）＋#332；多人一支等 Gateway 的 #337、#339、#340 合併後接（原「大廳不關窗」與 Gateway 宣告 D9／第 5 段「Client 的流程」一併歸這張卡；Gateway 卡 2026-11-25 確認不做第 5 段，交接說明 `games/object_fps_pvp/docs/gateway-client-handoff.zh-Hant.md`（在 #340）：外部協議 v1 的端點與錯誤碼、connect 的拿法與 token 壽命、可用的部件、Match 端行為、本機怎麼跑、還沒做的；Client 講 HTTP 用 #339 的 `StreamSocket`＋`http`）；商人、任務、合作／生存只留位置與資料流；**設置**（`v8-arch-gyo2-settings-resolution-fullscreen`）：解析度固定四個 1280×720／1600×900／1920×1080／2560×1440（送 `ResizeWindow`，比例交 `KeepAspect`）、全屏（無邊框）／窗口兩個選項與 VSync 開關（等 Engine 的視窗模式與 present mode）、設定存使用者資料目錄、啟動時讀回套用；**加：loading 進度條**（使用者 2026-11-25「另外還要有loading進度條」；「加載資源、讀檔」那一步要顯示；主會話查：`world_asset` 的 `AssetView::State(handle)` 已給每個 Handle 的 `AssetState`（Queued／Loading／Loaded／Failed），遊戲數自己要載的 Handle 就能算進度，同 Bevy 的 `LoadState`＋生態的 iyes_progress；沒有「連同依賴」的整體狀態與位元組級進度，要不要補由卡判，補 Engine 先寫前提）；**loading 要擋住畫面**（使用者 2026-11-25「我是說加載、預熱階段，沒有loading擋住就什麼都看到了。例如黑底，加載順序，其他玩家的位置什麼的。」）：加載與預熱期間 loading 畫面蓋住遊戲 World，直到「就緒」才露出——就緒至少含資產載完、pipeline／shader 預熱（第一次用到時編譯造成的卡頓）、網路的初始狀態到齊（其他玩家位置確定）、第一幀畫完；主會話補一點：「其他玩家的位置」若只靠畫面擋，Client 仍收到了資料，公平性要靠 Match 在開始前不複製別人的位置（net 的相關性）——**使用者「嗯，這個需要」：要做**，納入流程框架卡 | 使用者 2026-11-25 | **已合併**（#346、#347、#349、#351、#353，2026-11-26 `v8-arch-gyo2-flow-bigmap-merged`）；剩使用者實機驗收兩個 Client 經 Gateway 對戰 |
| 遊戲優化＝大地圖（bigMap）＋渲染管線（光照、shader、粒子等）（`v8-arch-gyo2-game-optimization-scope`） | 使用者 2026-11-25 | 待開卡（主會話提案：兩條線各先寫宣告） |
| **渲染管線線：全部要做**（`v8-arch-gyo2-render-pipeline-scope`）：清單原樣見下面〈渲染管線線〉一節 | 使用者 2026-11-25 | 已記；開卡時機待使用者定 |
| **移植 master 的 tools**（`v8-arch-gyo2-k-cancelled-port-master-tools`；使用者 2026-11-25「先記著排在後面」）：`tools/audio_editor`、`model_viewer`、`ui_editor`、`voxel_map_editor`；ImGui 照 SDL 宣告 Q3＝(b) 接在 Engine 的 `input`／`window`／`render`（不帶 master 的 `ToolFrameworkImGui`＋`RenderBackendSDL`），`ImDrawIdx` 16／32 位元在這裡定；主會話提案的段落：ImGui 接法 → `voxel_map_editor` → 其他三個。大地圖線的地圖來源已定 (d1)＋(c)＋(d2)（`v8-arch-gyo2-big-map-source`），不依賴這條；(d1) 先移植的烘焙命令 build-map、import-boxes，在搬整個編輯器時直接沿用 | 使用者 2026-11-25 | 已開卡：工具移植 `local_b805c545`／#428（12-04 使用者「現在需要用工具」）；Q1～Q4 已定 A，敵對式檢查後修訂 1，等動工前核准 |
| **要做**：同一 userId 帶有效 token 重連時頂掉舊連線（`v8-arch-gyo2-direct-connect-and-kick-old`；現在 Match 的 admission「這個 userId 沒有連線中」要等舊連線 `timeoutAfter` 10 秒） | 使用者 2026-11-25 | Gateway 卡做在 #340（第 4 段）；先查 net 的 `ServerHost`／lightyear netcode 再判要不要動 net |
| 資安（Client↔Gateway 加 TLS、網路宣告 Q7 加密與認證、PV19 rate limit 與防偽造）：使用者「現在不用考慮資安」 | 使用者 2026-11-25 | 上線前再議 |
| Gateway 的 UDP 中繼（master 的結構）：使用者「先直連」，部署時要藏 Match 位址、在入口擋攻擊時再加（Q2 留了路） | 使用者 2026-11-25 | 之後再議 |
| `DatagramAddress` 改名（約 25 個檔；TCP 的 `StreamSocket` 也流用它，名字只說了 datagram；會碰 net 的 `NetService`）——Gateway #339 設計審查 S5 交主會話，改名要排前面、同時立規則 | Gateway #339 | **已開卡**（使用者 2026-11-25「DatagramAddress 改名的卡先開」；`local_344c0611`，Opus／medium） |
| **已定（2026-11-26，(a)；`v8-arch-gyo2-decisions-2026-11-26-night` (3)「改規則：有 release 工具時才要求每個平台都有」，#354 合併時 `voxel_map_editor` 已登記進 CI，`v8-arch-gyo2-flow-bigmap-merged`）**：`voxel_map_editor`（CLI：build-map、verify-map、inspect、inspect-map、import-boxes、import-gox、synthesize，#342 632437a6）要不要登記進 `config/tools.csv`——`build/cmake/GyoToolRegistry.cmake:242-245` 要求有登記工具時每個平台都選到一個 release 工具（`tests/common/cmake/ToolRegistryTests.cmake:111-113` 的 no_release 鎖住），gyo2 現在沒有 release 工具，登記就讓 CI 失敗。(a) 改規則：只有登記了 release 工具時才要求每個平台都有（卡建議）／(b) 把 voxel_map_editor 設成 release 可打包／(c) 先不登記、工具不進 CI | 大地圖卡 2026-11-25 | 已定、已做（#354） |
| clip-from-world 在三處各自計算（大地圖 #342 S1／S2 設計審查 S-4）：收斂要改 camera 推導值的條文 | 大地圖 #342 | 下一個動 camera／render 的批（渲染管線線可一起看） |
| `Mesh3d` 只吃 `Handle<ModelData>`，遊戲不能交「一個 region 一個網格」（大地圖審查 S-6）：照 `ImageRef` 的先例讓 `Mesh3d` 也接作者持有的網格，估 +3～5 h | 大地圖 #342 | 大地圖 S4 |
| net 的觀察（Gateway #340 審查 N9）：`ServerHost::Respond` 先結束同一 endpoint 的舊連線再問 admission，帶過期 token 從同一 endpoint 重連會先斷掉自己還活著的連線 | Gateway #340 | **已開小卡**（`v8-arch-gyo2-big-map-s4-parallel`） |
| `Sha256` 改成從位元組版 `Sha256Digest` 出 hex 後，net 的 `Handshake.cpp:95` 與 authority 的 `Registrations.cpp:79` 仍自己轉 hex（#339 沒動） | Gateway #339 | 下一個碰 net／authority 的批 |
| **Engine：視窗模式的請求（窗口／全屏）**（`v8-arch-gyo2-settings-resolution-fullscreen`）：`window` 加請求、`sdl_window` 套用；全屏＝無邊框全屏（`v8-arch-gyo2-window-mode-vsync-start`）；VSync 要（`sdl_gpu` 的 present mode，補回 master 的）；不做螢幕／解析度查詢（使用者選固定尺寸） | 使用者 2026-11-25 | **已開卡**（#344）；**實機**：Mac 使用者已看過（2026-11-25「#344我已經在Mac上看過但是，windows還沒有」），Windows 未看 |
| **AGENTS §1-5 的字面改清楚**（意思不變）：使用者同意的方向是「OS 的服務只放在 OS 層；圖形或音訊這類 Platform API，放在接它的 adapter 裡」。條文的具體寫法還沒給使用者看；動 §1 要先把文字拿給使用者看（AGENTS §2.6）。 | side chat 2026-12-05（`v8-arch-gyo2-client-flicker-fix-in-adapter`） | 風紀委員（規則守門人）下次整理規則時；文字先給使用者看 |
| **Client：UI 框關掉後游標自動交回**（`v8-arch-gyo2-cursor-return-after-ui`）：遊戲記住「想鎖」，每幀推導實際狀態——有 UI 框時游標歸框，沒有框而且想鎖時就鎖回去。背包、暫停、商人共用這個寫法，「続ける」的特別處理拿掉。遊戲層的規則，不動 Engine。未確認：macOS 有焦點但沒點擊時能否直接重鎖。 | side chat 2026-12-05（使用者選 A） | 下一個碰 Client 游標的批次（背包 I4-data 或另開） |
| **效能 HUD：曲線的層級**（PO-3）：#445 的曲線是 camera `Overlay` phase 的 pass，永遠在最上面；作者把 UI 根放在 `kOverlayOrder` 之上時字會被蓋、曲線不會。Bevy 的曲線是 UI node，`FPS_OVERLAY_ZINDEX = i32::MAX - 32` 讓作者疊得過整個 overlay（`bevy_dev_tools/src/fps_overlay.rs:34-37`） | 主會話 2026-12-05（`v8-arch-gyo2-performance-overlay-approve-final`） | 有作者需要疊過 HUD 時 |
| **效能 HUD 與 `boot_logo` 的共用抽取**：`SystemOptions` 掛 schedule 的建構、`Pass2D` 加 quad 兩處重複；抽成共用函式會動到 `Orchestration` 與 `render` 的介面 | #445 純粹 Code Review 第 6 條（HUD 卡轉交） | 下一個碰 `Orchestration`／`render` 介面的批 |
| **`render_mutations.json` 有 5 個 find 對不上 gyo2 的程式**：`gp-world-no-forget`、`p2-new-life-kept`、`p3-mesh-old-life-kept`、`g3-cull-front-cw`、`mh-status-not-told`（這 5 個突變等於沒在檢查）；不是 #419 的 merge 造成的 | 渲染 F 卡 2026-12-05（#419 merge gyo2 時發現） | 下一個碰 render 的批 |
| **`tests/common/authority_scan/mutations.json` 引用的檔案路徑已不存在**（這組突變等於沒在檢查）；gyo2 既有，不是 #420 的 merge 造成的 | 渲染 D 卡 2026-12-05（#420 merge gyo2 時發現） | 下一個碰 authority 的批 |
| **效果材質與網格材質的解析收成一份**：`EffectMaterial3d` 與其解析規則等於複製了 `MeshMaterial3d`／`MaterialOf`，`Effects.hpp` 因此多依賴 `Drawables.hpp`；收成共用型別＋單一解析函式要動 render 的 `MaterialOf`。順帶：effect_render 從 E1 起沒有測試走材質檔（`file`）那條路；同實體發射器＋拖尾時被拒材質記兩次 | #446 純粹 Code Review 第 2、3 點（2026-12-05，`-render-e2-review-1`） | 下一個碰 render 材質的批 |
| **`PlaySounds` 抽成純函式**：把「這一幀送哪些 play」抽成回傳清單的純函式，Client 測試就不必依賴 `SoundHandle` 的編碼去掃播放頭；約 150 行的重構 | #437 純粹 Code Review（2026-12-05，`-unarmed-punch-review-a`） | 下一個碰 Client 聲音的批 |
| **`games/object_fps_pvp/docs/mutations.json` 有 2 個 find 對不上 gyo2 的程式**：`pvp-lobby-ui-not-drawn`、`pvp-settings-not-saved`（#445 改了程式沒更新 find，`origin/gyo2` 上 0 處命中；這 2 個突變等於沒在檢查，完整重跑時會報錯） | I4 卡 2026-12-05（#432 merge gyo2 時發現） | 下一個碰 object_fps_pvp 大廳／設定的批 **已處理**：#459 合併（gyo2 `d040409af`，2026-12-08，`-1208-merge-459`）。 |
| **遠端開槍聲晚到時要不要跳過已過去的部分**（#447 純粹 Code Review should 5）：換彈聲已改成「起播時刻已過就跳過、在下一 step 內就預排從頭播」；遠端開槍聲仍是看到就從對齊點起播。改它是新的行為決定（開槍聲短、開頭的瞬態是主要資訊，跳過可能整聲消失） | 空手揮拳卡 2026-12-05（#447） | 和 `PlaySounds` 抽純函式同一批，交使用者決定 |
| **「是不是武器」兩處用不同規則**：撿槍用 `BaseWeaponRules`、選槍用 `FinalWeaponRules`（#447 審查 should 1b）；gyo2 既有，目前等價，加武器修正值後會分歧 | 空手揮拳卡 2026-12-05（#447） | 第一個加武器修正值的批 |
| **`sfx.json` 整段沒寫 `groups` 時，同一件事在 log 出現多次**：`LeftOut` 印一行「groups 沒寫」，`LoadViewmodel`（`ClientWorld.cpp` 的 `eventSound`）又對每把武器的每個帶群組的聲音各印一條 Warning（目前 4 條）。要不要只留 `LeftOut` 那一行（或把被略過的聲音併進那一行）；`-sound-groups-absent` A 寫的是「跳過那個聲音、記一次」 | 音效補齊卡 2026-12-05（#435，交主會話未記，12-05 補記） | 和 `PlaySounds` 抽純函式同一批 |
| **寫死必填審查的 (c) 類 15 處與 G10 還沒處理**：(c)＝「該不該必填」不確定、要等資訊；G10＝第三人稱片段不是純呈現（Match 用它擺 hitbox、算進 content digest），不能直接遺棄，要作者定回退規則。(a)、(b) 已由 #397、#433、#435、#436、#439 和 I4 處理；三題 E2、E3、M4 已定（`-approve-433-rev2-420-d3`）。清單在審查報告（主 checkout `build/evidence/gyo2-required-assets-review/report-2026-12-04.zh-Hant.md`） | 審查卡 2026-12-04（`-hardcoded-required-review-result`、`-required-review-routing`）；12-05 封存時補記 | 對應功能有新資訊時逐項判；G10 在下一個碰第三人稱片段／hitbox 的批 |
| **3 個 render 突變在 macOS 本機是 wrong_failure**：`ga-pipeline-key-no-samples`（D2）、`rv-array-plane-bound`、`rv-array-as-plane-texture`（C 段）——Metal 的 API 驗證層先 abort，輸出沒有 expect 要的 Lavapipe 標籤；在 Linux（Lavapipe）上應照常。要嘛 expect 同時接受兩種平台的失敗訊息，要嘛標明只在 Lavapipe 跑。未在 gyo2 上單獨重跑確認 | 渲染 F 卡 2026-12-06（#419 D184，log 在主 checkout `build/evidence/render-f1-d184-f87c82cb6/`） | 下一個碰 render 突變清單的批（D3 或 C 段後續） |
| **2 個 gateway kick 突變在 gyo2 上沒被正確殺掉**：`pvp-gw-kick-old-removes-player`（測試沒抓到）、`pvp-gw-kick-same-endpoint-respawns`（失敗在不對的地方，wrong_failure）；在純 `origin/gyo2`（`d389fd504`）上單獨跑結果一樣，不是 #432 造成的。另 `pvp-loading-ignores-waiting` 在高負載的完整重跑中沒被殺、單獨重跑兩次都被殺，判斷是結果不穩定（未查原因） | I4 卡 2026-12-06（#432 D184，log 在主 checkout `build/evidence/gyo2-inventory-i4-data/mutations/`） | 下一個碰 object_fps_pvp gateway／kick 或載入等待的批 |
| **render 的 DI 編號撞號**：C 段預留的 RD-22、RD-23 和已合併 D 段的 RD-22（MSAA）、RD-23（bloom）同號；F1 的「壓縮與 mip 的貼圖」因 RD-24 被 D1（霧）用掉改為 RD-27（主會話 12-06 認可）。C 段落地時改用下一個空號 | 渲染 F 卡 2026-12-06（#419） | C 段下一批落地時 |
| **拳頭沒有 Draw／Hide 片段時，log 出警告**：切到或收起拳頭時找不到 `Draw`／`Hide` 片段就出警告。改成沒有片段就直接切換、不出警告 | 使用者 2026-12-06（`v8-arch-gyo2-anim-wait-and-i4-move` 7-1） | 使用者的移動動畫包到了之後，和動畫 4 件同一張卡 |
| **Client 端的 `Shootable` 一直是場景給的值**：#451 起權威端的 `Shootable` 跟著靶子壞掉／恢復增減，Client 端沒有複製它，意思不同。Client 目前沒有程式讀它，所以不出錯；以後 Client 要讀「現在能不能被射中」時，要改讀複製的狀態（`TargetState`）或讓 `Shootable` 跟著複製 | #451 純淨審查第 1 項（2026-12-06，卡片交主會話） | Client 第一次需要讀 `Shootable` 的批 |
| **`ShotRecord::target == 0` 多了一種意思**：「被暫時不能被射中的東西擋下」（#451 的壞掉靶子）。出現第二種可射擊的東西（怪物、可破壞的箱子）時，決定「能不能被射中跟著狀態走」要不要抽成共用機制，而不是每種各自增減 `Shootable` | #451 純淨審查第 2 項（2026-12-06） | 怪物線 M 系列或第二種可射擊物的批 |

## 渲染管線線（全部要做，待開卡）

使用者 2026-11-25：「渲染管線 先記下來。這些都是要做的。」並指定「我說的是上面這個」（`v8-arch-gyo2-render-pipeline-scope`）。下面是使用者指定的清單原樣：

```text
渲染管線
│
├─ 光照與陰影
│  ├─ 光源：方向光（太陽）、點光、聚光；環境光／天空光
│  ├─ 材質模型：Lambert／Blinn-Phong（簡單）或 PBR（Bevy 的 StandardMaterial）
│  ├─ 陰影：方向光的 cascaded shadow map、點光的 cube shadow
│  └─ 環境：skybox、IBL（環境貼圖反射）、AO（SSAO）
│
├─ shader 與材質系統
│  ├─ 遊戲自己的 shader（P22：走共通內容管線）
│  └─ 材質資料：哪些參數、怎麼對應 shader、熱重載
│
├─ 後處理（畫完整張畫面再加工）
│  ├─ tonemapping＋exposure／gamma（PvP 盤點本來就列了 exposure／gamma）
│  ├─ bloom、霧、色調調整（color grading）
│  └─ 抗鋸齒：MSAA 或 FXAA／TAA
│
├─ 效果
│  ├─ 粒子（CPU 或 GPU；Bevy 生態有 bevy_hanabi）
│  ├─ 貼花（decal：彈孔、血跡）
│  └─ 軌跡／拖尾（子彈軌跡）
│
├─ 效能（大地圖一定會碰到）
│  ├─ 視錐剔除（frustum culling）：只畫看得到的
│  ├─ instancing：同一個網格畫很多份只送一次
│  ├─ LOD：遠的東西用簡化網格
│  └─ mipmap、貼圖壓縮
│
└─ 基礎設施
   ├─ render target：畫到貼圖上（小地圖、鏡子、編輯器預覽、後處理都靠它）
   ├─ 多 pass／render graph：pass 之間的順序與相依（Bevy 的 render graph）
   └─ GPU 計時與除錯（每個 pass 花多少時間）
```

- 現況（主會話用關鍵字查 render、各 `*_render`、`sdl_gpu`，未逐檔讀）：3D 是 unlit、只有 Plugin 內建 shader，上列幾乎都沒有。
- **排在大地圖線之後**（使用者 2026-11-25「渲染管線線…排在大地圖的後面」，`v8-arch-gyo2-render-after-big-map`）。視錐剔除、instancing、LOD 隨大地圖線先做。
- 線內主會話建議的順序（未定）：地基（render target、多 pass）→ 光照、tonemapping／exposure、遊戲 shader → 陰影、粒子、後處理、decal。

## 不擋路的小事

2026-11-17 照使用者的話重篩（「什麼都要我來定，乾脆代碼我也自己寫好了。名字你有命名規範。例子你有源碼。」，HANDOFF 經過同日）：能照命名規範、別家原始碼、職責清單自己判的，主會話自己判並標出；只留會推翻使用者之前的決定、別家分歧且真有取捨、職責清單要多一項、或破壞性的操作給使用者。批次先後、各宣告由誰寫，是主會話排的（統合卡判）。

**交使用者的**
- **五個試做的工作樹**要不要刪（刪除是破壞性操作）。2026-11-18 使用者：「如果沒有影響你的記憶，工作樹在最後統一處理。」——GYO2 線收尾時一起處理，到時再問刪除。
- **SDL 的 adapter、ufbx 歸哪一類**：牽涉 AGENTS §6 的判準和 11-16 新定義的對齊（收斂定義留下的未確認），會動規則文字，不自己判。

**主會話自己判的（照 L17）**
- **時間 Module 的宣告由主會話寫**：統合核准後，把舊 T1（`time-types-declaration.zh-Hant.md` 修訂 2）的型別與累加器、時鐘與 tick 移入、時間的 System 合成一份；T1 待使用者的四件在那時重篩——頻率的型別照 Bevy `Time<Fixed>`／Unity 的做法判，主會話的四處調整照新前提重寫；只有會推翻使用者決定的才進確認清單。
- **K0 入口檢查的先後**：Kernel 減法・結構段的事前宣告裡定，照現有程式與 Bevy 的檢查順序。
- **Module 的預設**：預設全帶、產品可以關（Bevy `DefaultPlugins`、Unity 內建模組都是預設帶、可關；O3DE 要列 `enabled_gems`，是少數）。照 `engine-not-rigid` 的「預設方便、不禁止別的做法」。在編排層骨架的宣告寫明。
- **「誰實際寫的」除錯工具**：權威策略不數寫者之後，沒有和它重疊的檢查；不另開一批，等有產品需要時再看（AGENTS §1）。
- **v2 之前的 target 文件**（runtime-composition §4、架構 README 的兩行）：統合核准後由主會話一次改；**LIM-7** 隨區規則移出，在權威＋回滾那條線的宣告裡重看。
