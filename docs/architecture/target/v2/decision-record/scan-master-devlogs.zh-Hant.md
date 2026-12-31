<!-- batch: old-architecture-target-v2-decision-record -->
> 決策紀錄的案例原稿（掃描 R4）。範圍：master 時代的 dev_logs 與事故紀錄（2026-09-01～11-13）。
> 2026-12-18 由 Opus／high 的唯讀掃描者寫成，統合見 [README](README.zh-Hant.md)。行號基準：`docs/dev_logs/` 與 `origin/master` 上的檔案。
> 原話照原文逐字；「推論」是掃描者的推論；本檔不寫規律。

# R4：master 時代（2026-09-01～2026-11-13）的事故、推翻鏈與補丁鏈 — 案例集

掃描者：R4（只讀）。只整理案例，不寫規律或建議。
repo：`/Users/karasu/Code/Source/GYO-Engine/.claude/worktrees/gyo2-harness-2ad0c4`（gyo2 分支的 worktree；master 文件用 `git show origin/master:<path>` 讀）。
引用格式：`dev_logs/<檔>:<行>` 指 `docs/dev_logs/`；`master:<path>:<行>` 指 origin/master 上的檔；commit 用短 hash。
「推論」＝本掃描者從原始紀錄推出、原文沒寫；「只見於記憶」＝只在使用者的 memory 檔找到。

## 0. 總覽

| 代號 | 主題（白話） | 推翻／改判次數 | 結局 |
|---|---|---|---|
| R4-01 | Gateway 從「無狀態邊緣」一路長出 Match 的狀態，最後拆回無狀態 | 狀態加入 4 次；方向推翻 1 次（回到原意） | 回到原意（PR #78） |
| R4-02 | 2026-10-10 事故：Gateway 悄悄丟命令，量測被截斷，調查在盲區跑了 8 h 39 m | 問題框架被使用者改判 3 次（12:23、18:31、19:35） | 修補到底＋後續 R4-01 回到原意；結案 10-21 |
| R4-03 | v7.1 規劃估到 359～398 h，整份作廢，改成「先檢測再評估」 | 計畫推翻 1 次；之後估時再改 5 次 | 重排（D90）；pv7-line 合併 |
| R4-04 | 輸入／射擊時序：A1 啟動對齊 → 守門 v1～v3 → 相位追蹤 → FireGate → 09a／09b → 射擊照命令步 | 主做法換 3 次（A1→相位追蹤→FireGate→A1 命令步） | 重建（FireGate、M0 退役） |
| R4-05 | 協議版本範圍：pv8 定稿後重開、HitPart 假設漏腿 → pv9、pv9 回歸 | pv8 範圍推翻 2 次；wire 為補腿多升 1 版 | 修補到底（pv9；⑤ 改 pv10） |
| R4-06 | hitbox 的做法一天內換 4 次：11 段膠囊 → B-flat → 查表 → 三部位 → Valorant | 4 次 | 重建（照成熟方案 Valorant） |
| R4-07 | windows-long-path：一處修補 → L4 → 先開 engine/os，同一天改 3 次 | 3 次（同日） | 回到原意（OS 層 adaptor） |
| R4-08 | framework 層：10-31 建立 → 11-01 整改（57～78 h）→ 11-11 整個退役 | 2 次（整改、退役） | 重建（退役、改 plugins） |
| R4-09 | Engine 不做 ECS／plugin（09-01 起）→ 產品內 ECS 佈局 → Engine 容器 → Kernel＝ECS 進 Engine | 3 次 | 重建（Kernel 進 Engine，後轉 GYO2） |
| R4-10 | Kernel「改造現有 GYO」→ 估時 415～850 → 632～1,299 h、規則越修越大 → 新分支 gyo2 重建 | 2 次（改造→凍結「中」→新分支重建，同日兩改） | 重建（gyo2） |
| R4-11 | SDL 放哪裡：產品不直接呼叫 → Engine platform-sdl（IP-3／4）→ SDL 只經 Engine → SDL 是 plugin | 2 次（範圍內）＋範圍外 1 次 | 仍未定（範圍內）；範圍外見記憶 |
| R4-12 | audio 測試偶發失敗：同一測試檔反覆修、第三次改測試方法 | 3 次修補、1 次改方法 | 修補到底（改測試方法） |

---

## R4-01　Gateway 從無狀態邊緣漂移成持有 Match 決策狀態，再拆回無狀態

**鏈（時間序）**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-09-24 | `bbc1832`（MVP）；`dev_logs/2026_09_24_object_fps_pvp.md`；`master:docs/object_fps_pvp/plans/v7.1/Incident/2026-10-15-gateway-state-drift.md:43` | Client → Go Gateway → Adapter → C++ Match；adapter「只驗證格式、版本、數值範圍」 | 原始設計（使用者後來說明的原意：對外多接口、對內一套抽象協議、Gateway 無狀態，同檔 :5-9） |
| 2026-09-26 | `391ca00`「v3移動同期の低遅延化と入力滞留からの復旧」；同檔 :44 | Gateway 加 `lastResolved` 副本，截短、合併輸入窗口（第一個 Match 決策狀態副本） | 輸入停滯的恢復（v3） |
| 2026-09-28 | `edb6de4`「権威射撃を実装し v4 の安定基準を確立」；同檔 :45 | 每位玩家的動作窗口：帳本、重送、30 Hz 節拍、以帳本副本驗證（A3） | 權威射擊（v4） |
| 2026-10-09 | `a954aa3`（v7 第 08b 批）；`dev_logs/2026_10_10_pvp_v7_batch08b.zh-Hant.md:8-10`；同檔 :47 | 結果改事件驅動轉送，Gateway 加結果退役狀態（`retiredSent`、`retirementAsked`） | 讓通道不閒置時也不空轉；降延遲（c 段 17.8→0.37 ms，`2026_10_10…batch08b:22`） |
| 2026-10-10 | v7 D49、D51（`master:docs/object_fps_pvp/plans/v7/HANDOFF.md:95,97`） | 事故後寫下原則「Gateway 可以執行丟棄，但丟棄的決定權和知情權留在 Match」（PEP／PDP） | 2026-10-10 事故（見 R4-02） |
| 2026-10-11 | `8a36855`（08c F1a）；`dev_logs/2026_10_11_pvp_v7_batch08c.zh-Hant.md:10`；drift 事故 :50 | 已解析命令照常轉送，**再加**拒絕線與已寫出去重 | 修事故（在 Gateway 再加一層狀態） |
| 2026-10-15 | v7.1 `pv7-design`；drift 事故 :51、:74 | pv7-line 重估約 111 h；使用者質疑 Gateway 的必要性 | 估時膨脹被注意到 |
| 2026-10-15～16 | v7.1 D93、D94（`master:docs/object_fps_pvp/plans/v7.1/HANDOFF.md:96-97`）；規劃紀錄 :262 | ultracode 比 (a) 無狀態邊緣 153 h／(b) UDP 直達 Match 171 h／(c) 維持 114 h；選 (a)。接受 pv7-line 170～179 h（README 原估 91 h 的 1.9 倍） | 使用者：「D-8 選 (a) 無狀態邊緣，順序守住 D90，接受 pv7-line 約 170～179 h。」 |
| 2026-10-17～20 | edge 系列；PR #78（`0fabb52`，2026-10-20） | 刪除 Gateway 的 8 種狀態機制；Design Invariants＋Go 白名單守衛（`state_whitelist_test.go`） | 回到原意 |
| 2026-10-21 | drift 事故 :21；:102-117（四層總表） | 結案。後日談列出補丁量 | 使用者要求寫「補丁有多少」 |

**推翻次數與觸發**：Gateway 加狀態 4 次（v3、v4、08b、08c），每次由「當批功能需求」觸發；方向推翻 1 次，由「估時膨脹」＋使用者質疑觸發（drift 事故 :74：「使用者質疑『還不如把 Godot 的網路部分抄過來』」；此句為紀錄中的轉述）。

**原決定的隱性前提／侷限**
- 原文（drift 事故 :55-62）：「外部（Client→Gateway）是有損的 UDP……內部（Gateway→Match）的協議被設計成乾淨、可靠的串流，每個命令恰好送一次……內部協議抽象得太乾淨，把可靠送達的責任放進了轉換這一步，Gateway 不可能保持無狀態。」
- 原文（:66）：「『Gateway 無狀態』只存在於設計者的想法裡，沒有寫進 `network-architecture.zh-Hant.md` 的『不可破壞的契約』，也沒有測試或檢查可以發現違反。」
- 原文（:67）：v3、v4 由 Codex 實作、08b、08c 由 Claude 實作；「每一次加狀態，在當時的 agent 看來都是局部合理的修正」。
- 原文（:68）：AGENTS.md 已把 Ownership 變更列為 Architecture Delta，但「要先知道 Gateway 原本該是無狀態的，才判斷得出來」。

**推翻前的訊號（第幾步出現）**
- 第 4 步之前（10-09）：D44「解釋不了的」epoch 重設；使用者懷疑「Gateway 的頻率也改了」，被當獨立問題排到第 16 批（drift 事故 :48、:76）。
- 第 5 步（10-10）：事故本身＝依副本丟命令。
- 第 6 步（10-11）：為修事故「在 Gateway 再加一層狀態」——同一元件第 4 次加狀態。
- 第 7 步（10-15）：估時膨脹到約 111 h；v7.1 成本中「丟棄回報約 16 h、Gateway 職責約 6 h……都是因為 Gateway 有狀態才需要」（:35）。
- 使用者表示「還不如抄 Godot」（別家沒有這種做法的訊號）。

**對照別家**：v3／v4 加狀態時的對照——未找到。偵測時比對了 Godot（drift 事故 :74：「伺服器單一程序，可靠通道在伺服器內，去重用自己的狀態」）。最後的 (a)「Match 用自己的狀態去重、Gateway 只留連線與 session 軟狀態」與該 Godot 描述同向（推論：更接近別家）。

**代價**：第 1 層 Gateway 狀態 4 次加入、8 種機制；第 2 層 33 個計數鍵、11 個過渡原因；第 3 層 3 組建在截斷資料上的常數（FireGate 與 M0、late 修正、相位估計器）；第 4 層待評估清單 9 項（:110-113、:117）。工時：丟棄回報約 16 h、Gateway 職責約 6 h；pv7-line 91 h → 111 h → 170～179 h（v7.1 HANDOFF :97）。

**結局**：回到原意。drift 事故 :117：「修掉『邊緣持有不屬於它的狀態』這個前提之後，第 1、2 層直接刪除，第 3、4 層除了一項等 WAN 數據以外，都已結案或取消。」

---

## R4-02　2026-10-10 事故：Gateway 依延遲副本悄悄丟掉已解析命令，Match 的遲到量測被截斷

主要原始紀錄：`master:docs/object_fps_pvp/plans/v7/Incident/2026-10-10-gateway-silent-drop.md`（下稱「事故紀錄」）。

**鏈**

| 日期時刻 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 09-26 17:28 | `391ca00`；事故紀錄 :105、:187 | Gateway 加過濾，註解「Resolved steps are obsolete」 | 當時 Match 不用已解析命令的到達時刻，前提成立 |
| 10-02 19:02 | `a4ccaa5`；事故紀錄 :106、:188 | Match 開始量「被替代之後才到」的命令遲到；同一 commit 改了過濾正下方兩行，過濾沒重看 | 以持續相位追蹤取代 A1（見 R4-04） |
| 10-02～10-09 | 事故紀錄 :14-15 | 相位追蹤常數、late 修正規則、backlog 餘裕、FireGate 推導都在截斷樣本上校準；v5 收尾、v6 全部、v7 驗收都在盲區 | （當時不知道） |
| 10-09 17:55 | 事故紀錄 :107；D44 | D44 偶發 epoch 重設，提高嚴重度，排到第 16 批回歸 | 視為獨立問題 |
| 10-09 19:53～10-10 01:01 | 事故紀錄 :109-112、P1 :209 | 三個 workflow 的四個 agent 讀到過濾，都沒標出 | 「過濾看起來和 Match 的那道檢查等價」 |
| 10-10 10:56 | D48；事故紀錄 :115 | D44 提前條件先用測試確認，分三步、第②③步事前宣告 | 使用者要求 |
| 10-10 12:12 | 事故紀錄 :122、:161-165 | 主對話回報停止；原因寫對，但給的選項全在原計畫內（改到 Gateway→Match 注入＝繞過丟棄點） | 讓 D48 繼續前進 |
| 10-10 12:23／13:07 | 事故紀錄 :123-125；D49、D50 | 使用者把過濾列入觀測缺口、寫 D49；「平常無害」「失去的只有時間訊號」照原文記入，修正排到第 10、11 批 | 「只記錄，不實作」 |
| 10-10 18:31 | 事故紀錄 :133、P10 :218 | 使用者自己補上第③步的範圍限制「結論只在現在的 Gateway 過濾下成立」 | 宣告沒帶入已知缺口 |
| 10-10 19:35～19:48 | 事故紀錄 :136-142 | 使用者重新定義問題（D51）：先修 PEP／PDP 資訊流；Claude 先稱盲區為「意外的保護」，兩次被糾正後全部撤回 | 使用者：「我們已經在一個錯誤的基準上做了大量的工作」「嚴格來說目前的資訊流就是不正常的」 |
| 10-10 20:02 | 事故紀錄 :150、P9 :217 | 使用者指出 ultracode 估 2～2.5 h 超過單一問題 2 h 上限，改三批 | 時間上限規則記下約 14 分鐘就被打破 |
| 10-11 | 08c；`dev_logs/2026_10_11_pvp_v7_batch08c.zh-Hant.md:8-13` | 轉送＋拒絕線＋已寫出去重＋丟棄計數 | 修資訊流（＝R4-01 第 6 步） |
| 10-14 | v7 D69（`master:…/v7/HANDOFF.md:115`） | v5、v6 不重新發佈，文件標「缺陷版」 | 使用者決定 |
| 10-21 | 事故紀錄 :9；`dev_logs/2026_10_21_pvp_v71_dead_letter_incident.zh-Hant.md:13` | 結案；D44 在修好的資訊流上 290 個 case-run＋長測 0 次 | — |

**推翻次數與觸發**：問題框架被改判 3 次，全部由使用者觸發（12:23 列為缺口、18:31 補範圍限制、19:35 重新定義）。偵測「最後是靠使用者把問題重新框定，不是靠任何自動化的訊號」（事故紀錄 :230）。

**原決定的隱性前提**
- 原文（:187）：v3 加過濾時「Match 還沒有 :104-112 的遲到量測，不使用已解析命令的到達時刻，所以這個前提成立」。
- 原文（:196）：「前提沒有寫成契約或測試……沒有測試斷言『晚到的命令會送到 Match』……只刪掉過濾的突變跑完所有 Go 測試都存活。」
- 原文（:192）：「這是整合缺陷，不是取捨：沒有任何決定是『為了某個好處接受 Match 看不到遲到』。」

**推翻前的訊號**
- 第 4 步（10-09）D44「解釋不了」——事後判為最早徵兆（:232）。
- 第 5 步：4 個 agent 讀到但沒認出（P1）。
- 第 7 步：試跑 5 次 late 修正 0 次＝「量不到」。
- 第 7 步：選項只有「繞過」，沒有「基準不成立、要重新規劃」（:165）。
- 第 8 步：「平常無害」的框架沒被質疑——「事實的核對做得很細，**框架的核對沒有做**」（:170）。
- 注入工具本身也在丟資料（:200），讓症狀更像系統性質。

**對照別家**：不適用（整合缺陷）。

**代價**：D48 第①步到重新定義 8 h 39 m（:53）；本 session 內第一次有 agent 讀到過濾 → D51 為 23 h 42 m（:58）。受影響工作的盤點：保留 K1～K13、重做 R1～R12、判斷不了 U1～U7（:67-71）。

**結局**：修補到底（08c、drop-report、edge 系列），並引出 R4-01 的回到原意。

---

## R4-03　v7.1 規劃估到 359～398 h，草稿作廢，改成「先檢測、再評估」

**鏈**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-10-14 | v7 D73（`master:…/v7/HANDOFF.md:119`） | pv7 與相關任務從 v7 拔出，併入 v7.1 | 使用者：「否則pv7會經歷2次架構調整沒有必要。」 |
| 2026-10-15 | v7.1 規劃紀錄（`master:…/v7.1/HANDOFF.md:253`） | 第一次分批規劃：兩份草稿估 359～398 h（43～65 批）；停止、不採用 | 使用者：「400 小時是一個很恐怖的工作量」 |
| 同上 | 同檔 :254-255 | 原因檢討 | 主對話：「把『盤點清單全部結案』當成目標；把『不留坑』解讀成每一項都必做；把 v8 的契約支持做成內容讀取端；又拿 v7 的規模當錨點。」使用者：「沒有檢測數據的死循環。在量不到的問題上直接排修正，每一項都得自帶量測與宣告。」 |
| 2026-10-15 | D90（同檔 :93） | v7.1＝hotfix：先檢測、再評估；順序由使用者排（版本升級→心跳對時、時間回聲→丟棄回報→Gateway 職責…）；A1 採用、M0 取消 | 使用者：「沒有正確的檢測數據，就沒法評估事故和故障。評估不了，事故再如何計算都解決不了」「這種情況下，升契約版本沒有意義」 |
| 2026-10-15 | D91（同檔 :257） | pv7-line 約 91 h、after-pv7 52～60 h、after-re-evaluate 95～105 h | 沿用草稿各批估計 |
| 2026-10-15 | pv7-design（R4-01） | pv7-line 重估約 111 h | — |
| 2026-10-16 | D94、D96（同檔 :97、:99） | Gateway 回無狀態：170～179 h → 定稿 177～191 h → 178～193 h | 設計前提改變（R4-01） |
| 2026-10-16 起 | 規劃紀錄 :270、:304、:351 | 各批實際遠低於估計（例：proto-rename 實際約 1 h／估 3 h；version-errors 約 1.3 h／估 12 h；heartbeat-sync 約 3.1 h／估 9 h） | — |
| 2026-10-21 | `dev_logs/2026_10_21_pvp_v71_re_evaluate.zh-Hant.md:14` | re-evaluate 第 1 版「方向錯」 | 使用者：「re-evaluate 就是評估，這些case還是否需要繼續的，而不是評估要如何做的」 |

**推翻次數與觸發**：整份計畫推翻 1 次（使用者，估時）；之後估時改 5 次（91→111→153／170～179→177～191→178～193）；觸發依序是使用者排序、設計前提改變（R4-01）、xhigh 檢查加 7～12 h（:266）。

**原決定的隱性前提**：主對話的檢討原文見上（「盤點清單全部結案」當目標、拿 v7 規模當錨點）。另一前提（推論）：盤點裡的每一項都是可獨立修正的問題；實際上多數是 R4-01 的同一個根因（drift 事故第 4 層 9 項）。

**推翻前的訊號**：中途程序結束與用量上限（:253）；43～65 批的批數；估時是「原估的數倍」（推論：與 v7 的規模相比）。

**對照別家**：未找到。

**代價**：一次規劃 session 的草稿作廢（時數未記錄）。

**結局**：重排（D90 的檢測先行），v7.1 於 10-21 升格穩定基線。記憶 `detection-before-evaluation.md` 是事後的教訓（線索），原始紀錄見上。

---

## R4-04　輸入／射擊時序：A1 啟動相位對齊 → 守門 v1～v3 → 持續相位追蹤 → FireGate → 09a／09b → 射擊照命令步（FireGate 退役）

注意：「A1」在 v5 指「啟動相位對齊」，在 v7.1 指「射擊照命令步判定」，是兩個不同的東西。

**鏈**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-09-25 | `dev_logs/2026_09_25_pvp_command_timing_v3.zh-Hant.md:100-114` | v3：積欠耗盡時額外重設 epoch；「舊的連續 missing 提案已被取代」 | 命令序號差造成持續延遲 |
| 2026-10-01 | `dev_logs/2026_10_01_pvp_v5_start_phase.zh-Hant.md:20-27` | v5 A1：Snapshot 加 `epoch_start_wait_us`，Client 一次性調相位 | 「可見延遲守門（P50≤50ms）受啟動相位抽籤影響」；「不改wire的A2……RTT40或非對稱網路會誤判」 |
| 2026-10-01～02 | `dev_logs/2026_10_02_pvp_v5_start_phase_guard.zh-Hant.md:15-24` | A1 在 30 FPS 造成 Held 10–14%；加低幀率守門，三版 v1→v2→v3；再發現 macOS 啟動卡頓的 stall reseed 取消對齊 | 使用者決定「低於60 FPS時不對齊」（:17） |
| 2026-10-02 | `dev_logs/2026_10_02_pvp_v5_phase_tracking.zh-Hant.md:13-15,41` | 持續相位追蹤取代 A1 與低幀率守門（`a4ccaa5`，PR #11） | 使用者指出「『量一次就用到底』的開環設計在CS式15分鐘對局中誤差只會變大」（:13-14，紀錄轉述） |
| 2026-10-02 | 同檔 :23 | 加「連續2個負值樣本立即修正」 | 卡頓風暴中 Client 卡在「剛好遲到」 |
| 2026-10-07 | `dev_logs/2026_10_07_pvp_v6_batch12.zh-Hant.md:10,29` | v6 第 12 批：本機射擊冷卻閘 FireGate（兩道閘合一） | 射擊送達有兩段 30 Hz 節拍（Client 動作期限、Gateway 動作批次），12 Tick 點擊對 10 Tick 冷卻只有 2 Tick 餘裕 |
| 2026-10-10～14 | `dev_logs/2026_10_14_pvp_v7_batch09.zh-Hant.md:8-11` | 重推 FireGate 兩常數；三份方案獨立發現「輸入送出被釘住」→ 另開 09a；相位追蹤既有缺陷 → 09b | v7 改了時序 |
| 2026-10-10 | 事故紀錄 :15；drift 事故 :112、:129 | 發現相位追蹤常數（負樣本連續 2 次、±2 Tick、240 樣本 P90）與 FireGate 推導都在截斷資料上決定 | R4-02 |
| 2026-10-14 | v7 D75（`master:…/v7/HANDOFF.md:121`） | M0 移到 v7.1，第 09 批縮成 S4-lite＋C2 | 使用者：「如果我先做跑完整的M0，在v7.1會完全推翻，pv7還要廢棄這個常數。」 |
| 2026-10-14 | `dev_logs/2026_10_14_pvp_v7_batch09b.zh-Hant.md:21` | 09a 讓撤回後約 4 秒相位誤差超過 FireGate 的 2 ms guard | xhigh 審查發現 |
| 2026-10-15 | v7.1 D90 | 採 A1（射擊併入命令步），M0 取消 | 使用者排序 |
| 2026-10-19～20 | `dev_logs/2026_10_20_pvp_v71_a1_merge.zh-Hant.md:1,10-12,24` | 射擊照命令步判定；`ShotGate` 取代 `LocalFireGate`；`FireGate.*` 與它的 10 個突變退役 | L3 使用者評語：「比之前好了好多，沒有那種黏滯感了。而且連點都比較平均」 |
| 2026-10-21 | `dev_logs/2026_10_21_pvp_v71_re_evaluate.zh-Hant.md:18-19` | B8 取消、B7 取消、A5 取消、B6 交 v8 重規劃 | 使用者擔心「沿用 09b 的方案達不到最好的效果」 |

**推翻次數與觸發**：主做法換 3 次——A1→相位追蹤（使用者指出開環）、相位追蹤＋FireGate 的常數失效（事故 R4-02）、FireGate→命令步判定（使用者在 v7.1 排序採用）。其間補丁：守門 3 版、負值樣本立即修正、token bucket、09a、09b。

**原決定的隱性前提**
- v5 A1：相位量一次就夠（使用者指出的「開環」）；驗收機器的幀率與啟動卡頓不會打斷對齊（`…start_phase_guard:15,24`）。
- FireGate：Gateway 動作批次的 30 Hz 節拍存在（`…v6_batch12:10`）——這正是 R4-01 要刪的 Gateway 狀態（推論）。
- 相位追蹤常數：樣本完整（事實上被截斷，R4-02）。

**推翻前的訊號**
- 第 3 步：一個對齊功能需要三版守門（同一元件反覆修補）。
- 第 3 步：「驗收器在macOS無法正確量測與判讀」（`…start_phase_guard:51`）。
- 第 7 步：重推常數時三份方案都只在「命令沒有被釘住、沒有主機停頓、領先＝2」成立（`…batch09:9`）——需要特例條件。
- 第 9 步：使用者預判「在v7.1會完全推翻」。

**對照別家**：v5 A1／相位追蹤／FireGate 的設計紀錄裡對照別家——未找到（`a1-shot-step.md`、`fix/08` 中也未找到）。開環的指正以「CS式15分鐘對局」為情境，不是實作對照。

**代價**：v5 第 03 批 10-01～10-02（PR #2、#3、#11）；v6 第 12 批（PR #60）；v7 第 09／09a／09b 批與 M0 probe（「審查途中因 D75 中止」，`…batch09:20`）；v7.1 A1 L2 238 項、L3。PR 數與總時數：未彙總。

**結局**：重建（射擊照命令步，FireGate、M0 退役；相位追蹤常數 B8 取消、相位估計器常數保留到有 WAN 數據）。

---

## R4-05　協議版本範圍：pv8 定稿後重開、HitPart 假設漏了腿 → pv9；pv9 引出逐出回歸

**鏈**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-10-15 | v7.1 D87（`master:…/v7.1/HANDOFF.md:90`） | v7.1 穩定架構與契約，v8 只做功能；pv7 只做 hitbox 的契約支持 | 使用者：「否則 v8 有要做功能又要改契約，驗收難度大」「v8 契約目前可見的就是 hitbox，其他還都沒影子呢」 |
| 2026-10-18 | `dev_logs/2026_10_18_pvp_v71_cause_hitbox.zh-Hant.md:12` | pv7 加 `HitPart`（Body；Head 值）等欄位 | hitbox 契約支持 |
| 2026-10-29 | v8 HANDOFF `pv8-design-air-calibration-draft` → `-air-calibration` → `v8-product-ads-cancel` → `-crouch-jump-blocked`（`master:…/v8/HANDOFF.md:76-80`） | 蹲跳規則同日改 3 次；ADS 取消 | 使用者逐次修正 |
| 2026-10-30 | 同檔 :82 `pv8-design-final-approve` | protocol-v8 定稿（蹲下、衝刺） | — |
| 2026-10-30 | 同檔 :83 `pv8-scope-reopen`；`dev_logs/2026_10_30_pvp_v8_pv8_design.zh-Hant.md:13-14` | 重開 pv8：流水號、多通道、action 分離、撿物品、背包、Boss、技能、任務、房間規則一起評估；取代「塔科夫方向的協議升級不在 v8」 | 使用者：「流水號、多通道、action分離、檢物品、背包、boss血量廣播、技能釋放、這些都是壓力點，請放到pv8裡面一起評」 |
| 2026-10-30 | `…pv8_design:14`；HANDOFF :100 `pv8-round2-picks` | A 層隨 pv8 上 wire；B 層在 ⑤ 時升 pv9；C 層只留形狀 | ultracode 第 2 輪 |
| 2026-10-30 | protocol-v8「不在 pv8」第 6 項（`dev_logs/2026_10_31_pvp_v8_pv9_hitbox_declare.zh-Hant.md:9` 轉引） | 假設 pv7 的 `HitPart`（BODY／HEAD）就夠，在 hitbox 批核對 | 延後核對 |
| 2026-10-30 21:17＋1.5 h | HANDOFF :111 `v8-product-hit-rules-limb-wire` | 部位倍率參考 v2 發現要加四肢，pv8 合併後要改 wire | 使用者：「改，我說過會有hitbox的。」 |
| 2026-10-31 | HANDOFF :125 `pv9-scope-hitbox-and-rewind`；`…pv9_hitbox_declare:3,9` | 升 pv9，hitbox-line 與 rewind-line 的 wire 需求一次推完；原 ⑤ 改 pv10 | 「一次推完」；估時 5～8 h → 7～11 h |
| 2026-10-31 | `dev_logs/2026_10_31_pvp_v8_hit_rules_leg_wire.zh-Hant.md`；`…pv9_rename` | `HIT_PART_LEG = 3`；proto 改名 v9 | — |
| 2026-11-01 | `dev_logs/2026_11_01_pvp_v8_entity_contract.zh-Hant.md:21,30`；HANDOFF :219 | 發現 pv9 回歸：逐出玩家時 snapshot 的 animation 沒刪，Gateway `runtimeFailed`，整個房間斷線（A2 `4cdb5bad` 加 animation，逐出路徑沒跟上） | entity-line 的偵察 |
| 2026-11-03 | `dev_logs/2026_11_03_pvp_v8_evict_animation_orphan.zh-Hant.md`；HANDOFF :187 | 修正並重生 golden 一行 | 實際約 3.5 h |

**推翻次數與觸發**：pv8 範圍推翻 2 次（定稿→重開＝使用者；HitPart 假設→加腿＝參考 v2 實作時自己發現＋使用者確認）；wire 多升 1 版（pv9）；pv10 的編號因此順延。

**原決定的隱性前提**：原文（`…pv9_hitbox_declare:9`）：「pv8 設計時假設 pv7 的 `HitPart`（BODY、HEAD）夠用，把核對延到 hitbox 批」。D87 的前提「v8 契約目前可見的就是 hitbox」在 10-30 被使用者自己的「壓力點」清單推翻。

**推翻前的訊號**：pv8 定稿前蹲跳規則同日改 3 次；「不在 pv8」清單裡寫「假設…在 hitbox 批核對」（把推導延到合併後）。

**對照別家**：pv8 第 2 輪做了協議壓力調研與多通道評估（`…pv8_design:13`）；HitPart 的部位需求對照的是自家 object_fps_v2 的 `hurt_regions`，而且是在 pv8 合併之後才對照。

**代價**：pv9 改名（約 40 分鐘）、leg-wire（約 1.5 h）、pv9-hitbox-declare（7～11 h 估）、逐出回歸修正約 3.5 h。

**結局**：修補到底（pv9；⑤ 改 pv10）。記憶 `protocol-design-covers-named-features.md` 是事後教訓。

---

## R4-06　hitbox 的做法在 2026-10-31 一天內換 4 次，最後照成熟方案（Valorant）重寫

主要出處：`master:docs/object_fps_pvp/plans/v8/HANDOFF.md`（下稱 v8 HANDOFF）。

**鏈**

| 時間 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-09-22 | `dev_logs/2026_09_22_v2_skeletal_enemies.md` | object_fps_v2 的骨骼敵人與 `hurt_regions`（先例） | — |
| 2026-10-30 | v8 HANDOFF :110 `v8-product-hit-rules-v2-values` | 部位倍率照 v2：頭 2.0、軀幹骨盆 1.0、四肢 8 段 0.75；11 段沿骨骼膠囊 | 使用者：「部位倍率的數值，參考object_fps_v2裡面有完整的實現。」 |
| 2026-10-31 | :113、:174 | ultracode 規劃：基底 B-flat（固定姿勢的 11 段骨骼膠囊，Match 不讀模型）；總估 68～105 h（超過原估 1.5 倍） | 評分：最小契約 25、決定性 23、還原 v2 14；起因「Match 沒有模型與動畫，誰來算骨骼姿勢是架構問題」 |
| 2026-10-31 | :115 | 核准 13 項，`v8-product-hitbox-model` (a) B-flat | 「照建議核准」 |
| 2026-10-31 | :116；`dev_logs/2026_10_31_pvp_v8_hitbox_survey.zh-Hant.md:5,22` | 量測前宣告的 Replacement Criteria；survey 第 1 輪：門檻 (1) 成立（58 個 clip×段，跑步左小腿偏差 0.929 m 對門檻 0.205 m） | 停下交使用者 |
| 2026-10-31 | :117 `-revisit-premise` | 主會話提 (c)「只用權威狀態決定的形狀表」 | 使用者：「重新檢視前提」 |
| 2026-10-31 | :118 `-three-parts` | 只要頭、軀幹、腿三部位；手臂不設判定 | 使用者：「我想了一下，首先，從需求出發，我們沒有塔科夫那種級別的肢體傷害，現在核心是頭部，軀幹，腿部，3個點」 |
| 2026-10-31 | :119-120、:176 | 三部位門檻與量法；survey 第 2 輪：頭漂移門檻成立 | — |
| 2026-10-31 | :119 | 主會話提的軀幹門檻「是在第一次 survey 已顯示……之後才提的，照現有數字已成立，違反『看結果之前宣告』」 | 交使用者決定 |
| 2026-10-31 | :121、:177 | 查表量法；survey 第 3 輪：頭殘差只剩起跳 0.247 m 超過 | — |
| 2026-10-31 | :122、:178 | 改照「先抄成熟方案」：以 Valorant 為基底，取代 B-flat；hitbox-plan 第 2 版，估 66～102 h | 使用者：「不要自己先想方案，先抄，看看別人如何做的……參考成熟解決方案，然後在根據我們自己的需求進行改裝，碰到瓶頸在測量」；「以 Valorant 為基底」 |
| 2026-10-31 | :123 | 核准第 2 版，但先查證轉來的參考資料 | 使用者：「照建議核准，但是你先去調查一下，我轉給你的那些方案。否則信息會出誤差。」 |

**推翻次數與觸發**：4 次（v2 11 段→B-flat：規劃 workflow；B-flat→(c) 查表：量測門檻＋使用者；→三部位：使用者從需求出發；→Valorant：使用者指出方法跑偏）。

**原決定的隱性前提**
- B-flat：固定姿勢夠代表動作中的四肢（survey 證偽：`…hitbox_survey:22-33`）。
- 規劃時的偵察「中途停下，加入使用者轉來的『其他遊戲怎麼處理 hitbox』參考後重跑」（:173），但最後的基底仍是自己設計的 B-flat（推論：參考資料進了偵察，沒進基底選擇）。
- 11 段的需求本身沒有從產品需求推過（使用者後來「從需求出發」只要 3 部位）。

**推翻前的訊號**：連跑三輪量測、每輪都在量自己設計的缺陷（:175-177）；門檻在看到結果後才提（:119）；估時超過原估 1.5 倍（:174）。記憶 `copy-mature-solutions-first.md` 記使用者當時的說法「跳來跳去、沒頭」（只見於記憶）。

**對照別家**：原決定時使用者已轉來 CS、Valorant、Overwatch 等參考（:123、:173），但基底選了自家設計；最後換成 Valorant 基底——更接近別家。

**代價**：survey 三輪（第 1 輪約 2 h，`…hitbox_survey:3`）；hitbox-plan 寫兩版；估時 68～105 h → 66～102 h。

**結局**：重建（照成熟方案）。相關的同型事件：工具線 voxel 地圖「Claude 自己寫的 voxel 與 assets 提案……撤下」（`dev_logs/2026_10_30_tool_v8_plan.zh-Hant.md:26`），11-05 改成「先盤點，不先提案」並讀 Goxel、MagicaVoxel（`dev_logs/2026_11_05_tool_v8_voxel_map_plan.zh-Hant.md:17-24`）。

---

## R4-07　windows-long-path：一處修補 → L4（engine/io 原生實作）→ 先開 engine/os，同一天改 3 次

出處：`master:docs/object_fps_pvp/plans/v7.1/HANDOFF.md` D193～D199；`dev_logs/2026_10_25_pvp_v71_windows_long_path.zh-Hant.md`。

**鏈（全部 2026-10-25）**

| 決定 | 內容 | 理由／原話 |
|---|---|---|
| D193 | 採 w2：只改 `NativeFileAssetSource` 向 OS 開檔的那一處，加 `\\?\` 前綴 | 使用者在分叉會話確認 |
| D194 | 使用者希望把所有系統差異收攏到 Engine 的統一子系統；另開任務卡；D193 暫停 | 使用者：「這樣，你這個任務交給架構掃描會話，讓她開一個任務開來做。」 |
| D195 | 採 L4：`engine/io` 的 `IFileSystem` 寫唯讀原生實作；**v7.1 不開 `engine/os`**；估 6～9 h | 使用者經 OS 子系統會話轉達 |
| D196 | 先開 `engine/os`，原生實作放那裡、路徑改 UTF-8、現在就修 `ParseUri` | 使用者：「你要先開engine/os，然後把io下嗎相關系統的實作移動過去。」「你的目標不是修路徑，你的目標是整理OS的子系統。」 |
| D197 | 分工更正：OS 子系統任務只做架構，修正與驗收由 v7.1 做 | 使用者：「你來做！！！，那邊只修架構，你等那邊修好了，就做。產品任務和架構分開。」 |
| D198～D199 | OS 子系統 PLAN 核准；A1～A3＋P1～P5 一個 PR | — |

之後：P1～P5 完成，Red（402 位元組路徑 `win32=3`）→ Green（`dev_logs/…windows_long_path:20-21`）；10-25～10-29 engine_os 系列 15 份 dev_log（`2026_10_25_engine_os_*`～`2026_10_29_engine_os_land_master`）。

**推翻次數與觸發**：3 次（D193→D195→D196），外加分工更正 1 次（D197），全部由使用者觸發。

**原決定的隱性前提**：D193／D195 把任務當成「修一條路徑」（使用者的更正：「你的目標不是修路徑，你的目標是整理OS的子系統」）。記憶 `os-layer-original-intent.md`：OS 子系統原意＝adaptor（只見於記憶的 MEMORY 索引摘要）。

**推翻前的訊號**：未找到明確的事前訊號；推論：同一類 Windows 問題（長路徑、ANSI code page，P4 有 7 處）散在多個模組。

**對照別家**：未找到。

**代價**：D195 估 6～9 h；engine/os 整條線的總時數未彙總。

**結局**：回到原意（OS 差異收在 OS 層）。

---

## R4-08　framework 層：10-31 建立 → 11-01 整改 → 11-11 整個退役

**鏈**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-09-01 | `b63d15322`；`docs/architecture.md`（`git show 318b4e66:docs/architecture.md` 第 129 行附近） | 「No umbrella framework, scene hierarchy, ECS, plugin ABI or service locator is introduced by this organization.」 | Engine 組織原則 |
| 2026-10-31 | `dev_logs/2026_10_31_tool_v8_framework_shell.zh-Hant.md:3,11-13`；PR #123（`97b0461d`） | 建 framework 層（`tools/framework/` → 頂層 `framework/`）：`GYO::ToolFramework`、`GYO::ToolFrameworkGui`；依賴方向「遊戲或工具 → framework → Engine」 | 工具共用；估 3～5 h，實際約 35 分鐘 |
| 2026-11-01 | `master:docs/architecture/plans/framework-rework/README.md:8,21-28`；`dev_logs/2026_11_01_framework_rework_plan.zh-Hant.md:5,17` | 架構健檢後整改：7（＋1）批，估 57～78 h；framework＝產品外殼（controller），綁定模組可替換 | 使用者原則：「tool相當於UI，而framework相當於controller」「framework在GYO中就是一個通用建置……不是直接嵌入，而是抽象出來」 |
| 2026-11-02 | `dev_logs/2026_11_02_framework_rework_invariants.zh-Hant.md:3,9-12`；PR #127、#133、#134 | 刪舊件、拿掉例外清單、DI 4 定稿；實際約 5 h（該批） | 整改收尾 |
| 2026-11-10 | `master:docs/architecture/plans/kernel/HANDOFF.md:5` | 「framework 強而 Engine 弱的味道＝framework 在代替不存在的 Kernel」 | Kernel 願景討論 |
| 2026-11-11 | `439c797b3`（audit §3.1）；kernel HANDOFF 決定行 `v8-arch-framework-retire` | framework 退役，組合與第三方對接改由 plugin 承擔；新頂層 `plugins/`；framework DI 整節廢止 | 審查原提案是「改 framework DI 2／6」；使用者決定不改 DI、概念退役。audit 轉述使用者原則：「新架構若沿用舊架構的思路與原則，架構變更就失去意義——思想不變，修改就是在破船上打補丁。」 |
| 2026-11-12 | `dev_logs/2026_11_12_arch_kernel_spec_v03.zh-Hant.md:17`；`dev_logs/2026_11_12_arch_legacy_impact_scan.zh-Hant.md:14` | framework 三份文件標廢止；守衛中「framework 退役的影響檔 4 組」 | — |

**推翻次數與觸發**：2 次（建立→整改：架構健檢；整改→退役：Kernel 設計＋使用者）。建立本身與 09-01 的「No umbrella framework」原則有張力，當時用「framework 不是 umbrella」的條文處理（`318b4e66:docs/architecture.md:129`）。

**原決定的隱性前提**：沒有 Kernel 時，需要一層把 Engine 能力組起來（推論，依 kernel HANDOFF :5 的事後讀法）。

**推翻前的訊號**：建立後隔天就要整改；整改計畫 7 批 57～78 h 比建立（35 分鐘）大兩個數量級；kernel audit 量到「framework 在中間補」（kernel HANDOFF :18）。

**對照別家**：framework 建立與整改時——未找到。退役後的 plugin 機制往 Bevy 靠（kernel HANDOFF :56「往 Bevy 靠——plugin 是組成單位」）。

**代價**：PR #123、#127、#131、#133、#134；整改估 57～78 h。

**結局**：重建（退役，改 plugins；之後在 GYO2 線再改名 Module／Plugin，範圍外）。

---

## R4-09　Engine 不做 ECS（09-01）→ 產品內「ECS 資料佈局」→ Engine 只收容器 → Kernel（ECS）進 Engine

**鏈**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-09-01 | `b63d15322`；`docs/architecture.md:129`（`318b4e66` 版） | 不引入 ECS、plugin ABI、service locator | 組織原則 |
| 2026-11-01 | `master:docs/object_fps_pvp/entity-model.zh-Hant.md:15-16`；`dev_logs/2026_11_01_pvp_v8_entity_contract.zh-Hant.md` | 「採『ECS 的資料佈局，不採通用 ECS 執行期』……不以 EnTT／flecs 當核心」；「實體儲存留在產品……Engine 不加 ECS」 | 對照 EnTT／flecs（同檔 §1）；「能用約四成、要改裝約六成」 |
| 2026-11-05 | `dev_logs/2026_11_05_arch_v8_entity_store_survey.zh-Hant.md:11-17`；`…entity_store_delta` | Engine 只收容器（index＋generation、SoA、id 序、Commands 延後）；新建 `GYO::EntityStore`；`DeferredChanges` 排 3b | 對照 Bevy v0.20.1 與 EnTT v3.16.0；survey 指出「Bevy 本身沒有『只收容器』的先例……先例只有 EnTT」 |
| 2026-11-06 | `dev_logs/2026_11_06_arch_v8_entity_store_impl_3a.zh-Hant.md` | 3a 實作完成（欄的部分），PR #156 | — |
| 2026-11-10～11 | kernel HANDOFF :5-8、:25 | Kernel（World／System Contract／Scheduler／Executor）進 Engine；「要的是 Bevy 的抽象能力帶入現有 GYO」 | 使用者願景稿；三個子代理讀 bevy_ecs、replicon、lightyear |
| 2026-11-12 | entity-model :17（11-12 註）；`dev_logs/2026_11_12_arch_kernel_spec_v03.zh-Hant.md:17` | 「Engine 不加 ECS」由 spec K.3 第 7 項取代；`entity-store DI 4／DeferredChanges` 撤回；`architecture.md` 禁止條文改寫 | 已核准的 Architecture Delta |

**推翻次數與觸發**：3 次（不做 ECS→產品內 ECS 佈局：實體需求；→Engine 容器：架構師的暫定立場＋survey；→Kernel 進 Engine：使用者願景）。

**原決定的隱性前提**：09-01 的原則是在只有 Object_FPS 時寫的（推論）。11-05 survey 的原文：「架構師的暫定立場……以**假說**寫入並檢驗，不當結論」；「『容器不配 id、鍵由外部給』沒有參照先例……根據只有已核准的 E-2」（`…entity_store_survey:10,15`）。

**推翻前的訊號**：survey 已指出「Bevy 本身沒有『只收容器』的先例」（別家沒有這種做法）；survey 六次引用 `architecture.md:129` 當根據、而同一句也禁 ECS（`…entity_store_survey:34`，選擇性引用的風險）。

**對照別家**：11-01 對照 EnTT／flecs；11-05 對照 Bevy、EnTT；最後的 Kernel 以 Bevy 為主參考——更接近別家。

**代價**：entity-contract 約 3.5 h、survey 約 2.5 h、delta 約 1.5 h、impl-3a 約 4 h；`DeferredChanges`（3b）未做即撤回。

**結局**：重建（Kernel 進 Engine；隨後 R4-10 轉 GYO2）。

---

## R4-10　Kernel 改造現有 GYO → 估時 415～850／632～1,299 h、規則越修越大 → 新分支 gyo2 重建

**鏈**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-11-10 | kernel HANDOFF :24 `v8-arch-kernel-foundation-first` | 基盤協定不等壓力、先設計 | 使用者 |
| 2026-11-11 | kernel HANDOFF :8、:25 `v8-arch-kernel-bring-into-gyo` | 「要的是 Bevy 的抽象能力……帶入現有 GYO，不是 GYO2」；改造完成前功能線停 | 架構師曾默認改造、又誤當「決定了 GYO2」，使用者澄清並說「先不定案」 |
| 2026-11-11 | kernel HANDOFF :16 | 使用者觀測：「雖然工作量爆炸，但是我卻沒有之前 GYO 那種改不動的感覺。第一次改不動是 10/10 的事故，第二次還沒碰到，但是我感覺到架構組織其實有壞味道，我沒有辦法使用統一的邏輯來執行工作。」 | — |
| 2026-11-11 | `dev_logs/2026_11_11_arch_kernel_audit.zh-Hant.md`（結論） | 工時形狀約 415～850 h（不含 Kernel 本體），重寫集中在組織層 | 44 模組、645 命中的審查 |
| 2026-11-12 | `dev_logs/2026_11_12_arch_kernel_spec_v03.zh-Hant.md`（五輪表） | spec v0.3：五輪對抗 blocker 9→4→2→0→1 | — |
| 2026-11-12 | `dev_logs/2026_11_12_arch_legacy_impact_scan.zh-Hant.md` | 舊文件對新架構：DI 198 條中衝突 2、被取代 19 | 「現有程式受 legacy 約束、新程式受 target 約束」的規則 |
| 2026-11-13 | `dev_logs/2026_11_13_arch_kernel_migration_plan.zh-Hant.md` | 遷移計畫 34 批＋條件批，合計 632～1,299 h、關鍵路徑 331～692 h | 三輪對抗 4→1→0 blocker |
| 2026-11-13 | `dev_logs/2026_11_13_arch_adapter_plugins_plan.zh-Hant.md:9` | 34→36 批；681～1,400 h | adapter 改 plugin |
| 2026-11-13 | kernel HANDOFF :201 | 使用者：「這個規範其實是給 Engine 套上了鐐銬。……很多規範是單純的只是規範。這樣和我新架構的設計反而有些背道而馳了。」 | 計畫越修越大、例外越來越多 |
| 2026-11-13 | kernel HANDOFF :56 `v8-arch-adapter-plugins-review` | 根因：「三原則」被綁到「能力歸屬」；選項 C 改窄；audio core 留 Engine（同日由「做成 plugin」改回） | 使用者：「我抱怨的是越修越大但是壞味道不減反增」 |
| 2026-11-14 | `2b119d7e2`；kernel HANDOFF 決定行 `v8-arch-rederive-medium` | 停點「中」：凍結 World 資料模型、檢測先行；PR #218 不合併 | 使用者：「實際上現在就是全停的情況，但是架構上我不知道現在混亂程度有多少。現在新舊框架混在一起，而且我怕你自己也區分不開。」 |
| 2026-11-14（同日） | `2b119d7e2`；`rebuild-declaration.zh-Hant.md`（該 commit） | 改走新分支 `gyo2` 重建，取代「中」；master 凍結 | 使用者：「如果是人類的做法，現在最好的方式就是開一個新分支，在那個新分支里移除掉所有的舊實現重新搭建新的架構。完成之後再把產品一直過去。」 |

**推翻次數與觸發**：2 次——「改造現有 GYO，不是 GYO2」（11-11）→「凍結＋檢測先行」（11-14）→同日「新分支重建」；觸發是估時（415～850→632～1,299→681～1,400 h）與使用者對壞味道的觀測。

**原決定的隱性前提**：中間層可以逐模組「包或重寫」（kernel HANDOFF :8）。事後的全局審計（11-14，範圍邊緣）原文：「全局審計找到的偏差機制，是舊模組、舊守衛、舊 golden 把設計拉回舊形狀。新分支上沒有這些舊實現，這股拉力就機械地消失」（`rebuild-declaration`，`2b119d7e2` 版第 1 節）。

**推翻前的訊號**：估時三次上調；批數 34→36；例外與條件越來越多（「條件批、過渡登記表、只減不增的白名單」，kernel HANDOFF :201）；spec 要五輪對抗；使用者兩次說「壞味道」。

**對照別家**：Kernel 本身對照 Bevy、replicon、lightyear（kernel HANDOFF :6）；「改造 vs 重建」的選擇——未找到對照別家；使用者用「如果是人類的做法」為理由。

**代價**：kernel 研究線 11-10～11-14 的 spec（1319 行起）、audit、migration plan（1050 行）、adapter-plugins plan、registry-schedule 實作（PR #213）、PR #218 未合併；封存卡 01～06、08。

**結局**：重建（gyo2，2026-11-14 從 master 08566260 切出）。

---

## R4-11　SDL 放哪裡（範圍內 2 次改判；範圍外再 1 次）

**鏈**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-10-15 | v7.1 D87（`master:…/v7.1/HANDOFF.md:90`） | 「SDL 隔離不是移除 SDL，是讓產品不直接呼叫 SDL」 | 使用者 |
| 2026-10-21 | `dev_logs/2026_10_21_pvp_v71_probe_sdl_plan.zh-Hant.md:15,23`；D160 | sdl-isolation：Engine 側 IP-3／IP-4（`platform-sdl.md`、`input.md`）；估 56～73 h，原估 26～34 h 的約 2 倍 | 照時間盒停下，使用者接受新估時 |
| 2026-11-01 | framework-rework README :20、:37 | 「SDL 只經 Engine」；ImGui 綁定可連 `GYO::*Native` | 使用者原則：「SDL的問題你可以直接用Engine的能力」 |
| 2026-11-13 | kernel HANDOFF :61、:56（RC (ii)） | 外部組件是可升級、可替換的後端；「整個 repo 的 SDL 呼叫只在 sdl plugin」；plugin 兩類，SDL 屬「Engine 必備」 | 使用者：「我做這個隔離的基礎是外部組件也會有升級。……現在 plugin 有 2 種狀態，1 是 Engine 必備的（SDL），2 是第三方能力提昇（ImGUI、網絡部分）。」 |
| 2026-11-18／19（範圍外） | 記憶 `sdl-adapter-under-module-idea.md`（MEMORY 索引摘要） | 「不再有 platform」成為決定，拆法仍是想法 | 只見於記憶 |

**推翻次數與觸發**：範圍內 2 次（Engine platform 層 → 經 Engine → SDL 是 plugin），觸發是 framework 整改與 Kernel／plugin 設計。

**原決定的隱性前提**：SDL 是 Engine 平台層的一部分（推論）。

**推翻前的訊號**：IP-3／IP-4 估時為原估約 2 倍（`…probe_sdl_plan:23`）。

**對照別家**：11-13 的立場「刻意與 Bevy 不同」（kernel HANDOFF :61，原文截斷處有說明）；其餘未找到。

**代價**：sdl-isolation PR #85（估 56～73 h）。

**結局**：仍未定（範圍內）；之後在 GYO2 線處理。

---

## R4-12　audio 測試偶發失敗：同一測試檔反覆修，第三次改測試方法

**鏈**

| 日期 | 出處 | 決定了什麼 | 當時的理由 |
|---|---|---|---|
| 2026-10-30 | `dev_logs/2026_10_30_engine_audio_disk_flake.zh-Hant.md:7,11-20` | `SdlAudioOutputTests.cpp` 的 `anchorsDropped == 0` 偶發失敗；把 disk 驅動 timescale 0→0.1 | 「測試條件的缺陷，不是混音器或後端的缺陷」 |
| 2026-11-04 | `dev_logs/2026_11_04_engine_audio_disk_stop_window.zh-Hant.md:7-15` | 同檔 `:292` 停止 frame 偶發失敗；標記加放寬（判定變更經核准） | 「兩條路徑，都是測試的前提錯」；使用者：「在這裡切分」→「照選項 1 修」→「標記加放寬」 |
| 2026-11-13 | `dev_logs/2026_11_13_arch_audio_playhead_test_fix.zh-Hant.md:11-22` | 播放頭輪詢測試：先修排程 → 第 13 輪出現鏡像排程（第 1 次停）→ 使用者改判 → 重訂後 TSan 4/5（第 2 次停）→ 調查發現「舊測試 TSan 下 5 s」前提錯 → 每輪守衛 60 s → Fable 檢查改變設計前提（第 3 次停） | 使用者：「這個是測試方法的問題。得改測試而不是單純的修。」 |

**推翻次數與觸發**：修補 3 次（兩個 disk 測試、一個 playhead 測試），其中 playhead 一批內停 3 次；改方法 1 次（使用者）。

**原決定的隱性前提**：原文（`…playhead_test_fix:19`）：「『舊測試 TSan 下 5 s』的前提是錯的：原樣複製量測為 8.0～8.6 s」。disk 測試：主執行緒不會被排程停住（`…disk_flake:13`）。

**推翻前的訊號**：同一測試檔第二次偶發失敗（11-04）；playhead 第一次修正後出現鏡像失敗。

**對照別家**：不適用。

**代價**：未彙總。

**結局**：修補到底（playhead 改測試方法；disk 測試以放寬＋標記處理）。

---

## 附：沒有收成案例、但值得統合者知道的線索

- **v3～v5 的「OS 拖窗整機停頓」**：`2026_09_28_pvp_v4_batch04.zh-Hant.md:164`、`…v4_full_acceptance:75`、`…v5_batch01:64` 都寫「根因仍未證實／仍未知」，跨三版沒有結論。屬於長期量不到的問題，不是推翻鏈。
- **事故後立的流程規則被過度套用、再收窄**：stable-version-first（2026-10-11「被過度套用到普通問題」加適用範圍）、時間上限（10-10 記下 14 分鐘後被打破，事故紀錄 P9 :217）。前者只見於記憶 `stable-version-first.md`；後者有原始紀錄。
- **re-evaluate 第 1 版方向錯**（評估寫成修法，`2026_10_21_pvp_v71_re_evaluate.zh-Hant.md:14`）：單次修正，已列在 R4-03 的鏈尾。
- **判定（L2 宣告）在結果後改寫的紀錄**：`v8-product-hitbox-three-part-thresholds`（R4-06）、migration plan 的 A9（`2026_11_13_arch_kernel_migration_plan.zh-Hant.md`「A9 的文字在看到第二輪結果後……改為」）。屬於同一類訊號，未單獨成案。
- **記憶中提到、但不在本範圍的案例**：異常分級方向偏了（11-20）、os-src-platform 估時（11-21）、Module 登記（11-21）、#499 P1／P2（12-13）——都在 2026-11-14 之後，屬 GYO2 線。

## 讀過與沒讀完的範圍

- 讀過全文或主要段落：上面各案例引用的 dev_log；`master` 上的兩份事故紀錄、v7／v7.1／v8 HANDOFF 的相關決定列、kernel HANDOFF、framework-rework README、rebuild-declaration（`2b119d7e2`）。
- 只用關鍵詞 grep 掃過（未逐檔讀）：2026-09-01～11-13 的 304 份 dev_log 中其餘大部分，特別是 engine_math（10-03～04）、engine_result（10-04）、engine_ff／ip／tt（10-05～10-22）、engine_os（10-25～10-29）、engine_audio（10-30～10-31）、tool_v8_ui_editor 系列、voxel 系列（11-05～11-08）、big_map 與 collision grid（11-06～11-07）、kernel scaffold／registry_schedule／h7／j17 scanner（11-12～11-13）、pvp_kernel_prep（11-12）、determinism_levels（11-10）的細節。這些範圍可能還有小型補丁鏈未收。
- v4、v5、v6 的 HANDOFF 與 fix/ 目錄、v7.1 INVENTORY、gateway-direction 全文：未逐檔讀。
