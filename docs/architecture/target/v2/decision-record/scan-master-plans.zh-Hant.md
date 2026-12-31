<!-- batch: old-architecture-target-v2-decision-record -->
> 決策紀錄的案例原稿（掃描 R3）。範圍：master 時代的 plans、target、健檢，與 GYO2 重建的起因。
> 2026-12-18 由 Opus／high 的唯讀掃描者寫成，統合見 [README](README.zh-Hant.md)。行號基準：本分支的檔案行號；`origin/master:` 前綴指 master。
> 原話照原文逐字；「推論」是掃描者的推論；本檔不寫規律。

# R3：master 時代（2026-09～11-14）與 GYO2 重建起因的決策案例

掃描者：R3（只讀）。日期：2026-12-18。
範圍：`docs/architecture/plans/*`、`docs/architecture/target/*`（v2 以外）、`target/v2/rebuild-declaration.zh-Hant.md` 與 `target/v2/global-audit.zh-Hant.md`、`docs/checkup/architecture/`、`docs/checkup/documentation/`、`origin/master` 的 git 歷史。
Gateway／10-10 事故屬產品文件（`docs/object_fps_pvp/`），因為它是 kernel HANDOFF 裡使用者說的「第一次改不動」，又是本範圍多份文件的上游，所以收進來（R3-02）；產品線本身的細節可能與其他掃描者重疊。

引用約定：
- 不帶前綴的路徑＝本 worktree（`gyo2-harness-2ad0c4`）的檔案與行號；`origin/master:` 前綴＝master 上的檔案。
- 「推論」＝原文沒寫、由我從出處推出的；「未找到」＝找過但沒有出處。
- 原話一律逐字，附位置。

---

## R3-01　GYO2：從「把 Bevy 的抽象帶入現有 GYO」到「新分支刪舊重建」

**鏈**
1. 2026-11-10｜`docs/architecture/plans/kernel/HANDOFF.md:5-7`｜使用者提出願景稿；Kernel 應進 Engine；三個子代理讀 Bevy、bevy_replicon、lightyear。理由：「framework 強而 Engine 弱的味道＝framework 在代替不存在的 Kernel」。
2. 2026-11-11｜同檔 `:8`｜**架構師誤讀兩次**：先默認「改造現有 GYO」並畫掛接圖，被糾正後又當成「決定了 GYO2」。使用者澄清：「要的是 Bevy 的抽象能力帶入 GYO，改現有不是 GYO2」。
3. 2026-11-11｜同檔 `:25` `v8-arch-kernel-bring-into-gyo`｜「帶入現有 GYO，不是 GYO2；架構改造完成前功能線停。」同日 `:24` `foundation-first`：基盤協定不等壓力、先設計。
4. 2026-11-11～11-13｜同檔 `:29-86`｜spec v0.2→v0.3→v0.4、K.3 十七項、-audit、mechanism、遷移計畫 34→37 批（見 R3-08）。11-10～11-14 master 合併 47 個 PR（`git log origin/master --since=2026-11-10 --until=2026-11-15 --merges`，#174～#223）。
5. 2026-11-14｜`docs/architecture/target/v2/global-audit.zh-Hant.md:5`｜使用者要求全局審計，原話：「現在的決策都是局部決策，最嚴重的是架構上的偏差，越到實作越明顯，整個架構都開始偏回之前系統的形狀。」
6. 2026-11-14｜同檔 §0、§3｜結論：「Kernel 的資料模型、Host 契約與 Kernel API 的一部分，是照舊實作與 PvP 塑形、而且對所有 World 生效的」；機制：「Engine／Kernel 的設計選項以『不擾動已驗證的東西』決勝（#218 宣告：『選 `Cell<T>` 時 es-row 突變不動』）」；趨勢：計畫層 37 批中「帶 O 約 21 批、結論會變約 16 批」。提三個停點（小 8～16 h／中＋24～46 h／大 120～250 h）。
7. 2026-11-14｜`docs/architecture/target/v2/HANDOFF.md:40-43`｜`engine-scope-general`（「我的目標依然是通用引擎……例如我做一個 2D 橫版通關遊戲，Engine 的機制也必然要支持。」）；`gyo2-in-repo` 取代 `bring-into-gyo`（「其實就是 GYO2，但是還是放在 GYO 的 git repo 中。」）；`rederive-medium` 選停點「中」（「其實現在有壞味道，但基礎邏輯還沒問題。」「現在新舊框架混在一起，而且我怕你自己也區分不開。」）。
8. 2026-11-14（同日）｜同檔 `:44` `rebuild-branch`｜取代「中」：「如果是人類的做法，現在最好的方式就是開一個新分支，在那個新分支里移除掉所有的舊實現重新搭建新的架構。完成之後再把產品一直過去。」master 凍結。`rebuild-declaration.zh-Hant.md:§8`：PR #218、#219 關閉；卡 01～05 分支、卡 08 patch「留作參考，不再推進」；遷移計畫與 target 在 gyo2 刪除。
9. 2026-11-14（同日）｜`target/v2/HANDOFF.md:58` `gyo2-skeleton-first`｜架構師提議「撤回 11 月 13 日的 engine/kernel」，被使用者否決：「13 號的東西，也不全是受污染的。你去看看已經實作的東西再來說話。」讀過後只切 `Zone`、`Role`、`Rollback`、`DigestSet`、`CFingerprint`，骨架留下。同日 `rebuild-declaration.zh-Hant.md §3b` 寫入「內容、名字、歸屬分開問」（使用者：「不是所有舊說法都是錯的，也不是所有舊設計都有問題。這個就是你要區分的。」）。

**推翻次數**：路線本身 3 次（bring-into-gyo → gyo2-in-repo；rederive-medium → rebuild-branch；「撤回 11-13 kernel」→ 只切決定性與 PvP 部分）。另有架構師對「GYO2 還是改造」的兩次誤讀（步驟 2）。觸發：使用者的觀測（步驟 5 原話）→ 審計（Fable×3 審計、Opus 前提對抗、Fable 敵對）→ 使用者決定；第三次由使用者糾正過度的撤回。

**隱性前提**
- 「改造現有」的前提＝舊名詞與舊模組邊界可以沿用（mechanism「名詞留、換動詞」，審計 §5.1 第 3 題原文：「要不要重開 2026-11-11 的『帶入現有 GYO，不是 GYO2』……A 把它標為 O 的總入口」）。
- Engine 的服務範圍＝這個 FPS 家族（審計 §1.3：證據「v6 HANDOFF:238-242 單機＝本機跑同一套權威模擬；……HO:40 刪 object_fps」）。單機沒有名指的 Feature（審計 §6）。
- 閘門全是 PvP、golden 37 與 wire 不改（審計 §1.2 末段）。

**訊號（依步驟）**
- 步驟 2：同一個問題被誤讀兩次（方向不清）。
- 步驟 3～4：刪除唯一的非 PvP 遊戲產品（`v8-arch-remove-object-fps`，`kernel/HANDOFF.md:40`）在 Kernel 設計前；審計判「後果 P」。
- 步驟 4：K.3 多項是使用者經側邊會話「採規格」定的（審計 §1.4：「K.3 第 1、3、4、7、11、12 項也是使用者經側邊會話『採規格』定的」）——選項由 spec 框定。
- 步驟 4：守衛與突變成本成為設計決勝理由（#218 `Cell<T>`）；已存在的規則（target README「是不是在為舊形狀找位置」）沒擋住（審計 §3 第 5 點）。
- 步驟 4：遷移計畫估時一路上漲（R3-08）、#212 的「越修越大」（R3-04）。
- 步驟 5：使用者表示不滿＝「整個架構都開始偏回之前系統的形狀」。
- 11-11 使用者已提到壞味道（`kernel/HANDOFF.md:16`）：「我感覺到架構組織其實有壞味道，我沒有辦法使用統一的邏輯來執行工作。」

**別家對照**：步驟 1 讀了 Bevy、replicon、lightyear；結論是「Bevy 的實作選擇……不是設計思想，照抄會在核心埋債」（`kernel/HANDOFF.md:6`）。審計 A1 指出「最小協定從 netcode 倒推」（`global-audit §2`）；未查證的反例「Photon Quantum、Netcode for Entities 這類多人引擎把決定性放在核心」（同節）。GYO2 宣告要求「參考 Bevy，偏離時寫獨立理由」（`rebuild-declaration §3` R1）——換掉的做法更接近 Bevy（推論：決定性與 zone 從基礎機制拿掉，Bevy 的核心也不含決定性）。

**代價**：11-10～11-14 的 47 個 PR 中，遷移計畫（約 701～1,450 h 的規劃）、#218、#219、卡 01～05、卡 08 停止；審計自身「大」選項估 120～250 h。實際重建工時：本範圍未找到（R1 起才估）。

**結局**：重建（gyo2 分支）；舊程式只當參考；11-13 的 kernel 骨架部分照帶。

---

## R3-02　Gateway：無狀態邊緣 → 漸進持有 Match 狀態 → 2026-10-10 事故 → 補丁 → 回到無狀態；歸屬三次健檢未立案

**鏈**（出處除特別標註外為 `origin/master:docs/object_fps_pvp/plans/v7.1/Incident/2026-10-15-gateway-state-drift.md` §4 時間線）
1. 2026-09-24｜`bbc1832`（MVP）｜Client → Go Gateway → Adapter → C++ Match；adapter 只驗格式、版本、數值範圍。原意（使用者 10-15 才說明）：外部多接口、內部一套抽象協議、Gateway 無狀態。
2. 2026-09-26｜`391ca00`（v3）｜為輸入停滯的恢復，Gateway 加 `lastResolved` 副本（第一個 Match 決策狀態的副本）。
3. 2026-09-28｜`edb6de4`（v4）｜動作窗口：帳本、重送、30 Hz 節拍、以帳本副本驗證（A3）。
4. 2026-10-02｜`a4ccaa5`｜相位追蹤常數在被截斷的樣本上決定。
5. 2026-10-09｜`a954aa3`（v7 08b）｜結果退役狀態（`retiredSent`、`retirementAsked`）。同日 v7 D44：「解釋不了的」epoch 重設，使用者懷疑「Gateway 的頻率也改了」，被當獨立問題處理。
6. 2026-10-10｜事故認定｜Gateway 悄悄丟掉已解析的命令；D49「Gateway 執行，Match 決定」。v5、v6 的 STABLE_BASELINE 標「缺陷版」（`origin/master:docs/object_fps_pvp/plans/v6/STABLE_BASELINE.md:3`，D69）。
7. 2026-10-11｜`8a36855`（v7 08c F1a）｜為修事故，在 Gateway **再加一層狀態**：拒絕線與已寫出去重。
8. 2026-10-15｜`origin/master:docs/object_fps_pvp/plans/v7.1/HANDOFF.md:253`｜v7.1 第一次分批規劃，兩份草稿估 359～398 h（43～65 批）。使用者：「400 小時是一個很恐怖的工作量」，規劃停止、草稿不採用。
9. 2026-10-15｜事故紀錄 `:74`｜pv7-line 重估約 111 h 後，使用者質疑「還不如把 Godot 的網路部分抄過來」；對照 Godot、從 git 追出狀態加入順序；認定為「設計事故」（`:17`）。
10. 2026-10-16｜D94、D95｜方向選 (a) 回到無狀態邊緣，內部協議保留身分與冪等；pv7-line 約 170～179 h。edge 系列（PR #78）刪除；Design Invariants＋Go 白名單守衛；AGENTS 加各元件約束（PR #79、#80）。10-21 結案。
11. 2026-10-27｜`docs/checkup/architecture/2026_10_27_architecture.zh-Hant.md:87-95`｜「Engine 擁有的 Gateway：設計約束寫在產品文件，修改由產品的批次發起」；v7.1 在 session 加新狀態（`lastVerified`、`schedule`）晚於 RC 規則生效；限速 120 寫死。**未立案**。
12. 2026-11-01、11-04｜同目錄兩份健檢｜「Gateway 的歸屬（延續，無變化）……**未立案**」。
13. 2026-11-13｜`kernel/HANDOFF.md:202`｜#212 未決 6：產品獨有需求做成產品目錄下的 plugin（例：PvP 的 Gateway）。
14. 2026-11-14｜`rebuild-declaration §4.1`｜`services/gyo_gateway` 在 R0b 不帶，R5 才依新架構搬回。

**推翻次數**：無狀態 → 有狀態（4 次加入、8 種機制，事故紀錄 §11 表第 1 層）→ 無狀態（1 次方向推翻）。歸屬問題：3 次健檢都未處理，最後由 GYO2 整體帶走。觸發：事故（10-10）→ 估時（400 h、111 h）→ 使用者質疑並說出原意。

**隱性前提**：原文 §5「內部協議抽象得太乾淨，把可靠送達的責任放進了轉換這一步，Gateway 不可能保持無狀態」；§6「『Gateway 無狀態』只存在於設計者的想法裡，沒有寫進……不可破壞的契約」；「每個 agent 接手時，只看得到程式碼、文件與眼前的任務」（v3、v4 由 Codex，08b、08c 由 Claude）。

**訊號**
- 步驟 2～5：同一元件第 2、3、4 次加狀態（每次都「局部合理」，§6）。
- 步驟 5：D44「解釋不了」——事後判為「漂移最早、也最直接的症狀」（§7 補充）。
- 步驟 7：事故修正本身又在同一元件加狀態（補丁上補丁）。
- 步驟 8～9：估時爆掉（359～398 h；111 h）；使用者表示不滿。
- 步驟 9：別家（Godot）沒有這個做法——「伺服器單一程序，可靠通道在伺服器內，去重用自己的狀態」（§7）。
- network-architecture 後來寫成置換條件：「同一類丟棄或延遲問題，需要第二次在 Gateway 加特例才能通過驗收」（`origin/master:docs/object_fps_pvp/network-architecture.zh-Hant.md:908`）。

**別家對照**：原決定時未找到對照；推翻時對照 Godot，換掉的做法更接近 Godot（端點自己去重）。

**代價**：丟棄回報約 16 h、Gateway 職責約 6 h（§3）；補丁總量「8 種狀態機制，帶出 33 個計數鍵、11 個過渡原因、3 組在錯誤資料上推導的常數，以及待評估清單上的 9 項」（§11）；v5 收尾、v6、v7 的驗收「都建在被截斷的資訊流上」（§3）。

**結局**：回到原意（無狀態邊緣）；歸屬問題在 master 未定，隨 GYO2 重建。

---

## R3-03　組合層：tools/framework → 頂層 framework → 整改 → 加元件 → 退役 → plugins/ → GYO2 的 Module／Plugin

**鏈**
1. 2026-10-31｜`5b8147be3`｜建工具共通層 `tools/framework`（`v8-tool-framework-shell`）。
2. 2026-10-31（同日）｜`18f5c7269`｜移到頂層，改成「遊戲與工具共用的一層」。
3. 2026-10-31｜`docs/checkup/architecture/2026_11_01_architecture.zh-Hant.md:182`｜「架構會話在 10-31 的一天內對工具線發了五則互相矛盾的訊息，原因是把使用者的補充原則誤讀成推翻結論，在使用者確認前就改寫。」
4. 2026-11-01｜同健檢 §二「framework 層（新）」高｜「共通層直接嵌入具體元件」（ImGuiSdlHost 直呼 SDL、CatalogRegistration 用 nlohmann）。
5. 2026-11-01｜`docs/architecture/plans/framework-rework/README.md`｜整改計畫：framework＝controller、綁定模組可替換；使用者原則 5：「ImGui的問題和Json一樣，他不是Engine的職責」；原則 7：「framework 可以遊戲和tool的公用層」。11-01～11-02 完成（PR #127、#131、#133、#134）。過程見 R3-09（守衛回歸）；DI 2 被「等合併後重做」（`framework-rework/HANDOFF.md:57`）。
6. 2026-11-04｜`docs/checkup/architecture/2026_11_04_architecture.zh-Hant.md:14`｜第一次套用判斷 4：「沒有門面」，但「兩個產品」這一半只有兩段成立。
7. 2026-11-05～06｜`plans/framework-preview/README.md`｜把 3D 預覽抽成 framework 元件（PR #157）。
8. 2026-11-11｜`kernel/HANDOFF.md:49` `v8-arch-framework-retire`｜framework 退役，新 top-level `plugins/`；framework DI 整節廢止。使用者原則：「思想不變，修改就是在破船上打補丁。」
9. 2026-11-13｜`kernel/HANDOFF.md:60-61、56`｜plugin 的判準與 adapter（見 R3-04）。
10. 2026-11-14｜`rebuild-declaration §4.3`｜`framework/`「不帶」（「已決定退役」）。
11. 2026-11-16（GYO2）｜`target/v2/HANDOFF.md:148`｜Module／Plugin 改定義：Module＝自己維護、介面是我們的；Plugin＝第三方官方維護（參照 O3DE）。

**推翻次數**：組合層的位置與形狀改 5 次（tools 內 → 頂層 → 核心＋綁定 → 退役改 plugins → Module／Plugin 重定義），12 天內。觸發：使用者原則（步驟 2、5）、健檢（步驟 4）、Kernel 研究（步驟 8，「framework 在代替不存在的 Kernel」，`kernel/HANDOFF.md:5`）、#212 複核（R3-04）。

**隱性前提**：沒有 Kernel 的前提下，需要一個「把 Engine 的能力組起來」的層（framework-rework README「目標分層」表）。Kernel 進 Engine 後，這個前提消失（推論，依 `kernel/HANDOFF.md:5`）。

**訊號**：步驟 3 一天五則矛盾訊息；步驟 5 同一條 DI 重做；步驟 6 判斷 4 只半成立（「兩個產品」只有兩段）；步驟 7 退役前 5 天仍在往裡加元件。

**別家對照**：framework 層建立與整改時，未找到對照別家的紀錄；退役時改用 Bevy 的 plugin／runner（審計 §1.1：「plugins 的 runner／egui 切法 | 對得上 Bevy 的 winit runner、ScheduleRunner、bevy_egui」）；GYO2 的 Module／Plugin 參照 O3DE。換掉的做法更接近別家。

**代價**：PR #123、#127、#131、#133、#134、#157 等；整改線估時與實際見 framework-rework HANDOFF（例：v8-framework-shell 估 12～16 h、實際約 5 h，`:38`）。總天數約 2 週。

**結局**：重建（framework 刪除，概念由 plugin／Module 接手）。

---

## R3-04　Engine 或 plugin：判準換兩次、adapter plugins 計畫越修越大後被複核縮回

**鏈**
1. 2026-11-11｜`kernel/HANDOFF.md:49`｜framework 退役，組合與第三方對接由 plugin 承擔。
2. 2026-11-13｜`kernel/HANDOFF.md:60` `engine-or-plugin-criteria`｜判斷順序（沒有它 Engine 是否成立 → 對外介面 → 固化基礎還是會被替換的規則）。「這個準則取代架構師先前提的『是不是機制的一部分』」。
3. 2026-11-13｜`kernel/HANDOFF.md:61` `external-components-as-adapters`｜外部組件是可升級、可替換的後端；**刻意與 Bevy 不同**：「bevy_render 直接依賴 wgpu 並對外露出它的型別……Bevy 的做法換不到『升級只改 adapter』，所以不照它」。
4. 2026-11-13｜`kernel/HANDOFF.md:200`｜規劃稿 `adapter-plugins-plan`：選項 C（adapter 都是 plugin）＋新 DI 5「Engine 不連外部組件」；未決 17 題；批數 34→36；非條件合計 632～1,299 → 681～1,400 h。事前宣告判定 6（Fable 敵對 0 blocker）**不成立**。
5. 2026-11-13｜`kernel/HANDOFF.md:202`｜使用者決定：未決 3 選 (a)「model 的取樣規則與 audio core 照判斷順序做成 plugin，不開例外；實作時若發現強行外移降低效率或膠水過多，停下附證據回報」。
6. 2026-11-13｜`kernel/HANDOFF.md:203`｜使用者：「這個規範其實是給 Engine 套上了鐐銬。我本來想做的是讓產品能自由使用 Engine 的能力，但是這些看下來都還有在做功能之前還有一堆規矩要守……這樣和我新架構的設計反而有些背道而馳了。」
7. 2026-11-13｜`plans/kernel/adapter-plugins-review.zh-Hant.md §1`｜複核盤點：新增或加嚴的規範 74 條，其中規劃稿自己加的 40；往產品加步驟 23；configure 錯誤代號 1→9；新常駐守衛 +7。§3.3：未決 3 要做成 plugin 反而要新增跨 plugin 契約（Match 與 Client 必須選同一個取樣 plugin），「這正是使用者說的『膠水過多』的訊號，而且是事前就看得到的」。
8. 2026-11-13｜`kernel/HANDOFF.md:56` `adapter-plugins-review`｜根因：「選項 C……把『怎麼碰外部組件（三原則）』綁到『能力放哪（判斷順序）』，判為 Engine 的能力被強推成 plugin、逐個開例外」。使用者：「我抱怨的是越修越大但是壞味道不減反增」。方向：「往 Bevy 靠——plugin 是組成單位，不等於在 Engine 外面」。未決 3 由 (a) 改為 model 取樣與 audio core **留 Engine**。
9. 2026-11-16（GYO2）｜`target/v2/HANDOFF.md:148`｜Module／Plugin 改定義（同 R3-03 步驟 11）。

**推翻次數**：判準 2 次（「是不是機制」→ 判斷順序；(b) 的讀法改為「產品會在多個實作之間選的規則」）；未決 3 一次 (a)→留 Engine；Bevy 立場一次（刻意不同 → 往 Bevy 靠），都在 11-13 同一天。觸發：使用者的不滿（步驟 6）→ 架構師複核（盤點 Opus）→ 使用者逐項確認。

**隱性前提**：「Engine 不連外部組件」＝把「隔離外部組件」與「能力放在哪一層」當同一件事（步驟 8 原文）。規劃稿自己寫「升級靠型別隔離今天已大致成立」（review §1）——推論：Feature 已大致成立時，新規則多半在守位置與流程。

**訊號**：步驟 4 計畫長大、判定 6 不成立；步驟 5 使用者預先設了「膠水過多就停」的條件；步驟 7 規範由規劃稿自加的佔多數、答不出「不守的話誰會壞」4 條；步驟 3 刻意偏離別家。

**別家對照**：原決定時對照了 Bevy，但選擇與它不同；最後的做法更接近 Bevy。

**代價**：計畫合計 632～1,299 → 681～1,400 → 700～1,448 → 701～1,450 h（`adapter-plugins-plan.zh-Hant.md:18`）；一次規劃批＋一次複核卡＋一次 Fable 最終檢查（同日）。

**結局**：修補（複核縮回）後，隨 GYO2 重建；GYO2 改用 Module／Plugin 的新定義。

---

## R3-05　JSON：「不是 Engine 的職責」→「是 Engine 的能力」；轉換實作再換一次

**鏈**
1. 2026-11-01｜`plans/framework-rework/README.md` 使用者原則 5｜「ImGui的問題和Json一樣，他不是Engine的職責」；規則「『換掉 JSON 函式庫只換綁定模組』只對 framework 成立：Engine 自己的 `CatalogParser`、`ContentManifest`、ui codec 都內建 nlohmann」。
2. 2026-11-07｜`plans/big-map/HANDOFF.md:71` `v8-arch-big-map-encoding`｜Engine 內部解析換成嚴格解析（nlohmann 的 SAX 查重複鍵）；「換第三方解析器另案（Engine 新依賴，要使用者決定）」。
3. 2026-11-13｜`kernel/HANDOFF.md:53` `json-yyjson-raw-number`｜「JSON 是 Engine 的能力（Q-b：Engine 讀自己的資料契約，拿掉會壞），一般規則的實例、不是例外」；函式庫 yyjson；數字走原文路，「Engine 以 `std::from_chars` 轉」。
4. 2026-11-13（同日）｜`kernel/HANDOFF.md:54` `json-fast-float`｜Fable 最終檢查實測：浮點 `std::from_chars` 在 macOS 部署目標 13.3 不可用（「introduced in macOS 26.0」）→ 改用 fast_float（第二個外部組件）。「架構師的建議來自知識、未查證」。
5. 2026-11-13｜`kernel/HANDOFF.md:55`｜同一輪 Fable 檢查也推翻「shader 工具整個搬進 SDL plugin」的落字，以及「兩份都在 SDL plugin 內」是錯的。

**推翻次數**：歸屬 1 次（framework 綁定 → Engine 的能力）；轉換實作 1 次（from_chars → fast_float）。觸發：#212 規劃與 JSON 調查卡（PR #216）；Fable 最終檢查（實測）。

**隱性前提**：步驟 1 把 JSON 當「可替換的 UI 類元件」，沒有區分「Engine 讀自己的資料契約」這個用途（推論，依步驟 3 的理由 Q-b）。步驟 3 的前提「from_chars 三平台可用」來自知識、未查證（步驟 4 原文）。

**訊號**：步驟 1 規則自帶例外（「只對 framework 成立」，Engine 內建 nlohmann）；步驟 3 調查只測 linux-x64（`:53`「三平台（調查只測 linux-x64）由……L1 補驗」）。

**別家對照**：第三方評估卡 PR #176、JSON 調查卡 PR #216 有比較函式庫；歸屬問題未找到別家對照。

**代價**：json-adapter 由條件批改非條件批（遷移計畫 +17～34 h 等級，`migration-plan` §2.2）。

**結局**：GYO2 照帶（`target/v2/HANDOFF.md:148`：「JSON——yyjson 是外部的，介面是我們的」，歸為 Module）。

---

## R3-06　entity_store 與 World：產品內 → Engine 容器 → Kernel 的欄 → 重審判「理由只是它已存在」

**鏈**
1. 2026-11-01｜`plans/entity-store/HANDOFF.md:16`｜「ECS 只採資料佈局，不採通用執行期，留在產品（PR #140、entity-model.zh-Hant.md）」。
2. 2026-11-05｜同檔 `:17、:20`｜ECS 放進 Engine 共通模組（案 (b)）；容器版；batch 3 拆 3a（欄）／3b（`DeferredChanges`，與第一個非玩家批同時）；DI 1～10、RC 1～15 生效。DI 1：「鍵由外部給、無 generation」。
3. 2026-11-06｜PR #156 合併（3a）。
4. 2026-11-11｜`kernel/HANDOFF.md:39` `kernel-delta-approved`｜「entity-store DI 4 延伸到 insert／remove、DI 5 仍成立、DeferredChanges（3b）撤回」。
5. 2026-11-11｜`kernel/HANDOFF.md:32` `kernel-entity-key`｜EntityId＝u64、低 32 index、高 32 generation（Bevy 格式）——推翻 DI 1 的「無 generation」半條（`origin/master:docs/architecture/plans/entity-store/rereview.zh-Hant.md` §1 表 DI 1 列：「『無 generation』半條已被 K.3 第 1 項推翻」）。
6. 2026-11-12～13｜遷移計畫 Delta-3：World 重用 entity_store 當欄；PR #218（未合併）實作。
7. 2026-11-14｜rereview（PR #220）摘要｜「Delta-3（entity_store 當 World 的欄）主要理由是『它已經存在』，同意出處也標錯（§5）；#176 要求的 EnTT 重判沒做。」「Feature 支持的是『(c) 查詢順序只取決於兩端共有的契約鍵』，不是『欄的容器順序』；後者與『以 EntityId 為鍵』都是從 PvP 的 `std::map` 一路傳下來的形狀」。
8. 2026-11-14｜`global-audit §1.2`｜「Delta-3 World 重用 entity_store | O-結 | #218：store 呼叫 6 處（含 const 版重複）、鍵集合上手寫二分 11 處、兩層虛擬包裝、守衛 3 件；理由『突變一覽不必重列』」。
9. 2026-11-14｜`rebuild-declaration §4.3`｜其餘 engine 模組（含 entity_store）不帶。

**推翻次數**：位置 2 次（產品 → Engine 模組 → Kernel 的欄）；撤回 3b 1 次；鍵格式 1 次（無 generation → 含 generation）；最後由重審與審計推翻 Delta-3。觸發：使用者（步驟 2）、Kernel 規格 K.3（步驟 4、5）、重審卡與審計（步驟 7、8）。

**隱性前提**：DI 1 的唯一根據是 PvP 的 E-2、E-3（rereview §1：「survey 自標『沒有參照先例、根據只有 E-2』」）；DI 2 的上游是「增刪歷史會讓 Client 與 Match desync」（entity-model :57），而 entity-model 自己已改寫該理由（rereview §1）。規模前提「同時約 400 實體」（`origin/master:docs/architecture/plans/entity-store/survey.zh-Hant.md:23`）。

**訊號**：步驟 4 已核准的 batch 3b 在 6 天內撤回；步驟 6 決勝理由是守衛與突變的維護成本（「突變一覽不必重列」）；步驟 7 重審者自我檢查：「既有設計是同一群會話寫的，審查者容易覺得『還能救』」。

**別家對照**：步驟 2 前做了 Bevy／EnTT 逐機制調查（survey，111 個 permalink，`entity-store/HANDOFF.md`）；但重審指出 Bevy「Iteration order is not guaranteed」、要決定性順序須自己排序（rereview §2.1）——GYO 的「容器依 id 排序」比 Bevy 嚴，來源是 PvP。最後的做法（GYO2）：本範圍未查證。

**代價**：PR #140、#156、#218（關閉）、#220；survey＋delta＋3a 約 2.5＋1.5＋（3a 9～13 h 估）。

**結局**：重建（GYO2 不帶 entity_store 模組，R1 重新推導）。

---

## R3-07　決定性：「不是全部一級」的契約 → Kernel 內建 zone／(c) → 暫停 → 審計判範圍錯 → GYO2 從基礎機制拿掉

**鏈**
1. 2026-11-10｜`plans/determinism/README.zh-Hant.md`｜決定性等級卡：「不是全部一級，是一條邊界」；但「預測核心今天也不是 (c)」（11/9 場次 1～4 ULP，原因未明，DET-0 先偵測）。
2. 2026-11-11｜`kernel/HANDOFF.md:48` `determinism-recheck`｜「決定性分級契約在新架構下成立，不另開核對卡」；mechanism 以 zone (c) 區、Z5、digestSet、cFingerprint 把決定性放進 Kernel（`kernel/HANDOFF.md:9`「(c) 區歧義＝啟動錯誤」）。
3. 2026-11-12｜`kernel/HANDOFF.md:52` `pending-paused`｜DET-0～3 暫停：「在新架構下是否成立都還不知道，改造完成前不討論、不排程」。
4. 2026-11-12～13｜-zones、registry-schedule 把 zone／role／rollback 等宣告面合併進 master（審計 §1.2：「已在 master、被 7 個指紋 golden 固定」）。
5. 2026-11-14｜`global-audit §1.2、§2`｜zone 等「P-範」；「determinism target 照搬 legacy 區表；legacy 那一節自標 Candidate | O-理」；「cFingerprint 與 G1 (iv) | S | 規格自己的組合下 Match 與 ClientSim 必不同，G1 照現狀過不了」；前提對抗致命項 A2：「Kernel 把通用 ECS 與決定性平台綁在一起」。
6. 2026-11-14（GYO2）｜`target/v2/HANDOFF.md:58`｜「把 `Zone` 從基礎機制拿掉……`Role`、`Rollback`、`DigestSet`、`CFingerprint`、zone C 匯出一起拿掉」。

**推翻次數**：1 次大推翻（Kernel 內建 → 拿出基礎機制），連帶推翻 K.3 多項與已合併的宣告面、7 個指紋 golden 的前提。觸發：審計（前提對抗 Opus／xhigh）＋使用者的範圍決定（`engine-scope-general`）。

**隱性前提**：Engine 的主要用途是 PvP 的 Match／Client 共用模擬（審計 §1.3）；「同平台順序決定性 | 成本低」（審計 §1.1）。步驟 1 自己記下的前提修正：「11/9 的 Match 在 macOS x64 不在 Linux」。

**訊號**：步驟 1 底層事實未查明（ULP）就進入步驟 2 的機制化；步驟 3 未決事項暫停而機制照建；步驟 5 規格自相矛盾（「spec:214『Kernel 不知道 digest』對 :376 `digestSet`」）。

**別家對照**：審計：Bevy 文件不聲稱查詢順序可重現；lightyear 的 checksum 不含 entity id（rereview §2.1）。未查證的反例：Photon Quantum、Netcode for Entities 把決定性放在核心（審計 §2）。換掉的做法更接近 Bevy（推論）。

**代價**：E0～E5 的計畫（數天級，README 的樹）全部未執行；zone 宣告面相關的 PR（#197、#213 等）。

**結局**：GYO2 把決定性從基礎機制拿掉（之後的去向不在本範圍）。

---

## R3-08　Kernel 遷移計畫：估時一路上修、判定文字看結果後改、觸發點不調，最後整份作廢

**鏈**
1. 2026-11-12｜`plans/kernel/migration-plan.zh-Hant.md:1010` 對照表｜三案 545～1,070／530～1,050／560～1,130 h；統合 632～1,299 h。內部：第一輪對抗前 560～1,140 → 第一輪後 594～1,222 → 第二輪 +30～61 → 第三輪 +8～16。
2. 2026-11-12｜`kernel/HANDOFF.md:73` `migration-plan-a9`｜受理判定 A9 原文「第二輪對抗 0 blocker」，**看到第二輪 blocker 1 後**改成「最終輪對抗 0 blocker」。原文自陳：「這是看結果後改判定文字（AGENTS §14.1 禁止的形狀），所以明列請使用者核准」。使用者 11-13 核准。
3. 2026-11-12｜`kernel/HANDOFF.md:74` `round2`｜第二輪 blocker 1、「第一輪 5 條只改一半」；**撤回第一輪修訂時的決定**「loader 由 host 直接登記」。
4. 2026-11-13｜`kernel/HANDOFF.md:68-69`｜計畫核准；未決 13 項定。
5. 2026-11-13｜#212（R3-04）｜632～1,299 → 681～1,400 → 700～1,448 → 701～1,450 h；批 34→37。
6. 2026-11-13｜`migration-plan.zh-Hant.md:989` RC-11｜錨點 1,299 h **不調**：「計畫長大後把觸發點一起調高，等於讓置換條件失效；這次超出正是複核的理由」（`adapter-plugins-review §3.2`）；觸發點 1,948.5 h 未到。
7. 2026-11-14｜`global-audit §1.2`｜「計畫：批以舊模組切；audit 的判定詞成為批與估時；前提改了不重跑（HO:136，架構師的決定）| O-理」；37 批中「結論會變約 16 批」。
8. 2026-11-14｜`rebuild-declaration §8`｜「遷移計畫 `migration-plan.zh-Hant.md` 與 target 文件 | master 不動。`gyo2` 在 R0b 刪除它們」。

**推翻次數**：判定文字 1 次（A9）；計畫內決定撤回 1 次（loader 登記）；估時 6 次上修；整份計畫 1 次作廢。觸發：對抗檢查輪次、#212、審計、使用者的重建決定。

**隱性前提**：計畫以舊模組切批、以 PvP 閘門（G1、G2a、G2b、G3）驗收（審計 §1.2）。

**訊號**：步驟 2 看結果改判定；步驟 3「只改一半」與撤回；步驟 5～6 上限超出錨點 151 h；檔案本身 433 KB（`ls -la plans/kernel`），單一 RC 的說明行超過 1,000 字。

**別家對照**：未找到（計畫層）。

**代價**：規劃本身：三輪對抗（Opus／xhigh）＋三份提案＋統合＋#212 規劃與複核；計畫估 701～1,450 h 未執行。

**結局**：作廢（GYO2 重建；R1 結束時重估）。

---

## R3-09　守衛與突變：補丁鏈 → 「守衛會把架構拉回原形」→ 隨程式遷移 → 審計判為偏差機制 → GYO2 不加誤用守衛

**鏈**
1. 2026-11-01｜`plans/framework-rework/HANDOFF.md:25`｜「停止（AGENTS §14：發現回歸）」：guard-ratchet 批 `0a635225` 加的 configure 連結檢查，把例外清單的一行誤判，導致「只選 audio_editor」configure 失敗。
2. 2026-11-01｜同檔 `:26、:29、:74、:83`｜突變判定多次不成立（25/26、15/17、16/18、25/26），原因多為守衛訊息格式或錨點被改（wrong_failure、stale）。修法：守衛自測再加 2 條、例外行改由 Python 守衛擋（`link-check-judgment-change.md`，`:183`）。
3. 2026-11-06｜`plans/framework-preview/HANDOFF.md:55-90`｜configure 時的 render 檢查：引號 token 誤判 → 補強（讀 INTERFACE、跟進 genex）→ 補強造成**回歸**（`seen` 混用 entry 與實名）→ 第二次改方法 → 第 3 輪仍找到兩種繞法。「configure 檢查已改了兩次方法，不再追第三次（§14 冒頭），兩種繞法照實寫進……限界」。
4. 2026-11-12｜`kernel/HANDOFF.md:75` `guards-migrate-with-code`｜使用者：「很多概念會變，以前的突變和守衛不一定能判斷新架構，這些檢查也要重構，否則會把架構拉回原來的形狀。」→ 每批四選一（留／改寫／退役／新增）。
5. 2026-11-12｜`kernel/HANDOFF.md:179`｜guards-inventory：21 個 legacy 守衛拆 63 子列、1841 條突變（留 1131／重列 627／退役 83）；「最重要的四個『拉回舊形狀』」。
6. 2026-11-13｜`adapter-plugins-review §1`｜#212 新增常駐守衛 +7，其中 4 份「只減不增」的白名單 → 多數刪除。
7. 2026-11-14｜`global-audit §3`｜「守衛把被否決的替代案寫成必殺突變（J-32、J-34），新守衛釘住新邊（`expect_links`、`store_stamp_guard`）」；決勝理由「#218 宣告：『選 `Cell<T>` 時 es-row 突變不動』」；§5.3 第 2 點：「Engine 與 Kernel 的設計選項，不得以守衛、突變、golden 的維護成本決勝」。
8. 2026-11-14｜`rebuild-declaration §1`｜「舊模組、舊守衛、舊 golden 把設計拉回舊形狀……新分支上沒有這些舊實現，這股拉力就機械地消失」。
9. GYO2（11-21～22，記憶檔 `no-guards-against-misuse`、`design-review-not-guards`）：誤用不加守衛、改由 review。本範圍外，未在 repo 核對原文。

**推翻次數**：守衛政策 2 次（守衛是設計保證 → 守衛要隨遷移重判 → 守衛本身是偏差來源、底層不加誤用守衛）。觸發：回歸（步驟 1、3）、使用者觀測（步驟 4）、審計（步驟 7）。

**隱性前提**：守衛釘住的是「當時的形狀」，而形狀與性質沒有分開（步驟 4 的規則「判斷標準是性質不是測試名」是事後補的）。

**訊號**：步驟 3 同一判定第二次改方法；步驟 1、3 守衛修補本身引入回歸；步驟 7 守衛成本成為設計決勝理由。

**別家對照**：未找到。

**代價**：framework-preview 一批停 3 次（估 7～9 h）；guards-inventory 一張卡；遷移計畫每批 +1～2 h 守衛去處（非條件 23 批＝23～46 h，`migration-plan:1109`）。

**結局**：GYO2 不帶舊守衛與突變；政策改為 review。

---

## R3-10　OS 子系統：範圍漂移後收口 → 壓力規則改兩次（等觀測 → 基盤可預見 → 機制就是壓力）

**鏈**
1. 2026-10-25｜`plans/os-subsystem/HANDOFF.md:14-15、149`｜PLAN 第 1 版核准（D46，剩下 13 批放在 v7.1 發行後）；同日 D48 取代：其餘批次現在開始、產品呼叫端由架構批次一起改。
2. 2026-10-25～28｜`plans/os-subsystem/closeout.md §0 第 5 點`｜「PR #96 的標題只寫『OS サブシステム A1～A3 と windows-long-path P1～P5』。實際上 D59 之後，另外 10 批 OS 工作也以 5 次 `--no-ff` 合併進來了……這就是範圍漂移的具體位置。」發行線整合樹自 10-26 起沒跑過 L1（§0 第 3 點）。
3. 2026-10-28｜`closeout.md`（D78）｜收口：「核心：讓 Engine 支撐遊戲跑起來」；4 批「沒有功能支撐的 ★」標「已出貨、未經功能驗收」；os-wait-backend（W3 超出 0.0032 ms）凍結撤出；os-net-errors 不開始；os-close 取消；os-linux-run 取消。「os-wait-backend 沒有功能支撐，先凍結」。
4. 2026-11-07｜`fd1bb81ea`｜AGENTS §2 加「Architecture の反復を計画する条件」。
5. 2026-11-10｜`9b17bfe43`、`kernel/HANDOFF.md:24`｜AGENTS §2 加基盤／應用之分，「基盤 Architecture は予見される Pressure で先に設計する」；`foundation-first`：「基盤的協定不等壓力、先設計；功能層才等壓力」。
6. 2026-11-14｜`global-audit §2`｜前提對抗致命 A1：「Derivation Order 沒有執行（最小協定從 netcode 倒推；AGENTS §2：參考實作單獨不成根據）」。同日 `8834ce335`、`01d6b5a95` 加「基盤の選択肢の決め手と系譜の確認」。
7. 2026-12-01（GYO2）｜`target/v2/HANDOFF.md:646`｜使用者：「機制就是壓力」；#403 檔案監看選 OS 原生 API 包在 OS 層（`target/v2/asset-builder-bake-declaration.zh-Hant.md:177`）。

**推翻次數**：OS 子系統排程 1 次（D46 → D48）＋收口 1 次（D78）；壓力規則 2 次（只看觀測 → 基盤看預見 → 機制本身就是壓力）。觸發：OS 線自己的盤點（範圍漂移、W3 不通過）；Kernel 研究；GYO2 的使用者決定。

**隱性前提**：D78 的判準是「支撐遊戲運行的功能」（F-deep、F-nonascii），沒有功能點名的機制視為可凍結；11-10 之後基盤改為可預見（推論：D78 凍結的 wait-backend、net-errors 在新規則下的判斷會不同，未找到有人回頭重判的紀錄）。

**訊號**：步驟 2 PR 標題與內容不符；整合樹長時間未驗；步驟 3 有批次「已出貨、未經功能驗收」。

**別家對照**：未找到（OS 線）。GYO2 #403 對照了三家 OS 原生 API 與 efsw（步驟 7 出處）。

**代價**：OS 線 D40～D77、約 16 批；W3 的 Windows 實機一次；取消的量測估 6～10 h 等（closeout §3 表）。

**結局**：OS 層照帶進 GYO2（`rebuild-declaration §4.3`「`engine/os` | adaptor 原意；2026-10-28 收口」）；「壓力」的判準仍在演變。

---

## R3-11　Kernel 的錯誤與存取驗證：Go 式 Err＋debug 斷言 → 驗證不是斷言 → 刪 debug handler；頁保護 spike 判定不成立

**鏈**
1. 2026-10-04｜`plans/result-unification/HANDOFF.md:3`｜Assert／Result 統一 R0～R6 完成（#30～#36）。
2. 2026-11-11｜`kernel/HANDOFF.md:45` `kernel-result-errors`｜K.3 第 17 項「有變更」：不採常開檢查巨集，改 Go 式；「debug 另在記錯當下呼叫 assertion handler」。
3. 2026-11-11｜`kernel/HANDOFF.md:29、31`｜spike 判定 2「照事前宣告原文記『成立』」，實作者發現的攔不到形狀記為 L1～L8；新增 `-spike-pageguard`（原文「只在 debug」）。
4. 2026-11-12｜`kernel/HANDOFF.md:50` `verification-not-assert`（B-9 結案）｜兩層存取核對與句柄 epoch「不叫斷言，叫『驗證』（可關）」，執行期開關；頁保護也改歸「存取驗證（可關）」。
5. 2026-11-12｜`kernel/HANDOFF.md:51` `break-hook`（第三輪 B-8）｜刪第 17 項的 debug handler：「一個事件只有一種性質」。
6. 2026-11-12｜`kernel/HANDOFF.md:82` `pageguard-reading`｜spike-pageguard 判定 1「採讀法 (i) 照原文：不成立（宣告列了 (b3) 而範圍排除 Resource，是宣告自相矛盾；不事後改判定文字）」；不進 A.6。
7. 2026-11-13｜`kernel/HANDOFF.md:69` U1｜頁保護延後到 G2a 後再定。
8. 2026-11-14（GYO2）｜`target/v2/HANDOFF.md:67` `gyo2-err-is-bug-world-readable`｜維持機制。之後 11-20 的異常分級（`:219-222`）不在本範圍。

**推翻次數**：第 17 項 2 次（加 debug handler → 驗證另立 → 刪 debug handler），2 天內；頁保護 1 次（debug only → 可關驗證 → 判定不成立、延後）。觸發：規格對抗（v0.3 的 B-8、B-9）、spike 結果。

**隱性前提**：「debug／release 二分」可以承載檢查強度（步驟 2）；改參考 Go 之後拿掉（步驟 5 引出處：「Go：……無 assert 無 debug／release 二分」）。

**訊號**：步驟 3 判定「成立」但攔不到的形狀有 8 種；步驟 6 宣告自相矛盾。

**別家對照**：步驟 5 才寫入 Go 的參考出處（`kernel/HANDOFF.md:51`）；步驟 2 時未找到。

**代價**：spike 與 pageguard 兩批（PR #180、#184）；規格三輪對抗。

**結局**：錯誤機制照帶進 GYO2；頁保護未用。

---

## R3-12　架構文件的權威位置：分資料夾 → legacy 標示 → 收窄 → 入口 → GYO2 再搬

**鏈**
1. 2026-11-11｜`kernel/HANDOFF.md:34` `docs-next-folder`｜新舊分開，現況留 `docs/architecture/`，目標放 `target/`。
2. 2026-11-12｜`kernel/HANDOFF.md:80` `docs-legacy`（取代上一列）｜使用者：舊架構「一下新一下舊」；設計權威即刻移到 target/，舊檔降為 legacy 現況紀錄。
3. 2026-11-13｜`kernel/HANDOFF.md:59` `docs-scope-of-target`｜發現「所有架構設計決定只寫在 target」與頂層十幾份沒有 target 對應的現行文件不一致 → 收窄為「改變目標架構的」決定。
4. 2026-11-13｜`kernel/HANDOFF.md:58` `architecture-entry`｜固定入口 `docs/architecture/README.md`（「target 清空也不受影響」）。
5. 2026-11-14｜`rebuild-declaration §8`｜gyo2 在 R0b 刪除 target 與遷移計畫；GYO2 文件放 `target/v2/`（使用者記憶檔 `gyo2-docs-target-v2`：11-14 使用者指正，不放 plans/；本範圍未在 repo 核對該原話）。

**推翻次數**：3 次（4 天內）。觸發：使用者（新舊混用的感受）、圖書管理員與風紀委員點檢（步驟 3）、GYO2。

**隱性前提**：「設計只在一處」可以靠資料夾規則保證；頂層無 target 對應的文件被忽略（步驟 3 原文）。

**訊號**：步驟 2 同一天之內前一個決定被取代；步驟 3 規則與現況矛盾。

**別家對照**：不適用。

**代價**：圖書管理員批（PR #190、#209、#210 等），9 份舊文件原地標示（`2e5357fb4`）。

**結局**：重建（GYO2 用 target/v2）。

---

## R3-13　大地圖：v0.1 的「不做 LOD、二進位快取只列 RC」被密度基準帶回候選

**鏈**
1. 2026-11-07 前｜`plans/big-map/HANDOFF.md:71、74`｜`big-map-encoding`：契約只有 JSON 文字，「二進位快取記為 Replacement Criterion」；`big-map-lod`：「v0.1 不做 LOD」。
2. 2026-11-07｜同檔 `:79` `big-map-density`｜使用者：「覆蓋率要高不能低，設計出來遊戲跑不動比保險更貴」；規劃基準改高建築密度（487 萬 quads、103 萬盒）。「後果：格子 v2（工具）必要；二進位快取、LOD 回到候選。」
3. 2026-11-07｜同檔 `:75、:80`｜km² 不縮；規模量測等第一張真的大地圖。另：當天 km² 預覽量測讓機器卡死（使用者記憶檔 `warn-before-heavy-local-runs`；本範圍未在 repo 找到原始紀錄）。
4. 同日｜`:78` `map-scene-split`｜arena v3 改名 scene v1，地圖與場景分開。

**推翻次數**：1 次（密度基準），連帶 3 項（格子 v2、二進位快取、LOD）。觸發：使用者的規劃基準。

**隱性前提**：v0.1 的規模假設是低密度（推論，依步驟 2「正確的參照」一句）。

**訊號**：量測（ve-scale-measure 的 km2-building）與 v0.1 假設差距大。

**別家對照**：survey.zh-Hant.md 有來源調查（本次未細讀）。

**代價**：未找到。

**結局**：仍未定（master 凍結；GYO2 另有 big-map 宣告，不在本範圍）。

---

## 附：本範圍內看到、但判為單次或證據不足而未收的

- `v8-arch-kernel-app-name`（Runtime → App），單次改名。
- input-and-present D37（DI 7 改寫）、ip3d 的 L1「四平台成功」更正（`input-and-present/HANDOFF.md:313`：draft PR 的 L1 被跳過卻寫成功）——是報告失實的事故，但沒有連帶推翻，未收；可供統合者當「驗證未執行卻宣稱通過」的例子。
- math-foundation 2026-10-03 向量命名「原計畫的 `Float*`、`Double3` 名稱作廢」（`math-foundation/HANDOFF.md:28`），單次。
- 架構健檢「絕對路徑判斷有多份」：10-27 三份 → 11-01 四份 → 11-04 仍在，三次都「未立案」（`2026_11_04_architecture.zh-Hant.md:85、157`）。不是推翻，是「重複發現不處理」的型；可供參考。
- foundation-followups FF-9、time-threads-trace、audio、event-sounds：只看了 HANDOFF 開頭與關鍵字掃描，未見 ≥2 次的推翻鏈。

## 沒讀完的範圍

- `plans/kernel/spec.zh-Hant.md`（293 KB）、`migration-plan.zh-Hant.md`（433 KB）、`adapter-plugins-plan.zh-Hant.md`（130 KB）、`legacy-impact`、`guards-inventory`、`audit*` 只讀了被引用的段落與關鍵字命中處。
- `plans/os-subsystem/HANDOFF.md`（193 KB）只讀開頭、D 表的關鍵字命中與 closeout。
- `plans/input-and-present`、`math-foundation`、`foundation-followups`、`audio`、`big-map`、`third-party-evaluation` 的 HANDOFF 只做關鍵字掃描與開頭。
- `docs/architecture/target/*.md`（v2 以外）只經審計與 HANDOFF 間接引用，沒有逐頁讀。
- `docs/checkup/documentation/` 只讀了與 R3-12 相關的段落。
- 產品文件（`docs/object_fps_pvp/`）只讀了 2026-10-15 設計事故紀錄與 v7.1 HANDOFF 的 400 h 一行；10-10 事故紀錄本體未讀。
