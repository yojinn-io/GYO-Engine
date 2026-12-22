<!-- batch: v8-arch-gyo2-harness-dead-refs -->
# 純淨 Code Review 的模型試行結果（2026-12-09～12-20；`harness-dead-refs` 的附件）

方案 `harness-adjustment-proposal.zh-Hant.md` 第 6 節 U2 的條件：把「機構級才用 Fable」寫成 `agents/navigator.md` 條文的 PR，要附 12-09 之後實際用 Fable 與用 Opus 的批次清單，以及各自抓到幾條、誤報幾條。

**做法**：唯讀子 agent（Opus／medium）照日期分段，讀 dev_log、合併前核准頁與 HANDOFF 的處置表，逐輪數出各欄的數字。本卡抽查了 #498、#531、#474、#537、#523、#541，數字和核准頁一致；其餘各列沒有逐條複核。
**欄位**：「採」＝照指出修，或延後處理（列後續、RC、〈後續小事〉、待開卡），括號寫「當場＋延後」，部分照改也算採。「不採」不含誤報，三欄互斥。「誤報」只算文件明寫「不成立／查過／已保證／預期內／設計內」的指出。「級別」照當時文件寫的理由，沒寫的填「未寫」。
**出處縮寫**：DL＝`docs/dev_logs/`，v2＝`docs/architecture/target/v2/`。

## A. Fable（37 輪）

| PR／批次 | 級別 | 指出 | 採 | 不採 | 誤報 | 出處 |
|---|---|---|---|---|---|---|
| #462 動畫 ① | 未寫（HANDOFF L911 判 Fable） | 27 | 15（12＋3） | 11 | 0 | DL/2026_12_09_gyo2_animation_pure_review_1 L20–66（S9 待定） |
| #462 動畫 ② | 複雜功能 | 13 | 10 | 3 | 0 | DL/…animation_pure_review_2 L14–33 |
| #463 安全屋 S0 | 未寫 | 13 | 12（10＋2） | 1 | 0 | v2/safehouse-phase2-declaration L170–186 |
| #469 安全屋 E2 | 未寫（L911） | 9 | 7（6＋1） | 2 | 0 | v2/safehouse-phase2-declaration L292–303 |
| #468 C3 | 未寫（L911） | 13 | 13（11＋2） | 0 | 0 | v2/render-c-shadow-environment-declaration L567–600 |
| #465 C4 | 未寫（L911） | 10 | 9（4＋5） | 1 | 0 | 同宣告 L702–728；HANDOFF L912 |
| #478 E3 | 機制級 | 12 | 8（4＋4） | 4 | 0 | DL/2026_12_09_gyo2_render_e3_forward_decal L58–88 |
| #467 F2 | 機制級 | 14 | 12（5＋7） | 2 | 0 | DL/…render_f2_lod_fade L59–94；HANDOFF L918 |
| #484 C2 | 未寫（L911） | 15 | 15（6＋9） | 0 | 0 | v2/render-c-shadow-environment-declaration L440–462 |
| #473 焦點卡 | 複雜功能 | 15 | 9（7＋2） | 6 | 0 | v2/focus-card-declaration L307–342 |
| #475 I4-search | 機制級 | 13 | 10（6＋4） | 1 | 0 | DL/2026_12_10_gyo2_inventory_i4_search L90–112（#9 待定，#7 無處置紀錄） |
| #481 Kernel 傳播 | 機制級 | 9 | 5 | 4 | 0 | DL/…kernel_event_propagation L47 |
| #485 picking P1 | 機制級 | 20 | 9 | 10 | 0 | DL/…picking_p1 L58–81（T2 未確認） |
| #482 UI PR-1 | 未寫 | 15 | 15（4＋11） | 0 | 0 | DL/…ui_node_entities L74–86、L156–168 |
| #491 UI PR-2 | 機制級 | 21 | 16（8＋8） | 5 | 0 | 同檔 L219–249 |
| #472 UI wrap | 機制級 | 14 | 12（5＋7） | 1 | 0 | DL/…ui_wrap_binding L54–73（#6 未確認） |
| #496 P2 第 1 輪 | 機制級 | 14 | 14（11＋3） | 0 | 0 | DL/…picking_p2 L77–111 |
| #496 P2 第 2 輪 | 機制級 | 11 | 7 | 4 | 0 | 同檔 L167–189 |
| #508 AB-core | 機制級 | 16 | 13 | 3 | 0 | DL/2026_12_12_gyo2_asset_builder L68–108 |
| #498 net-result | 機制級 | 8 | 8（2＋6） | 0 | 0 | v2/kernel-net-result-merge-approval L55–83 |
| #506 systemparam | 使用者指定 | 10 | 7（5＋2） | 3 | 0 | DL/…kernel_systemparam L72–87 |
| #507 picking P3 | 機制級 | 20 | 10（7＋3） | 10 | 0 | DL/…picking_p3 L54–88 |
| #497 shell | 未寫（核准頁 L93：新 Module＝機制級） | 14 | 10（6＋4） | 2 | 0 | v2/shell-merge-approval L29–59（#13、#14 無處置紀錄） |
| #499 sync-diff | 機制級 | 12（不含 nit） | 9（4＋5） | 3 | 0 | DL/…sync_diff L150–169 |
| #499 EB4 | 機制級（協議／格式） | 15 | 8（4＋4） | 7 | 0 | DL/2026_12_13_gyo2_sync_diff_eb L156–176 |
| #501 T3 第 1 輪 | 未寫 | 15 | 15 | 0 | 0 | DL/…tools_model_viewer L50–80 |
| #523 loader-deps | 機制級 | 8 | 5（4＋1） | 3 | 0 | v2/asset-loader-deps-merge-approval L48–60 |
| #524 picking P5/P6 | 機制級 | 20 | 7（5＋2） | 13 | 0 | v2/picking-p5-p6-declaration L347–362 |
| #525 G1 | 機制級 | 10 | 8 | 2 | 0 | DL/…render_g1_depth_of_field L58–62 |
| #525 G2＋G3 | 機制級 | 10 | 7（1＋6） | 1 | 0 | v2/render-pipeline-g-declaration L268–282（#4、#9 無處置紀錄） |
| #526 字型段 | 機制級 | 14 | 12（5＋7） | 2 | 0 | v2/ui-editor-merge-approval L62–82 |
| #531 diff-reset | 機制級 | 8 | 8（3＋5） | 0 | 0 | v2/diff-reset-whole-merge-approval L47–72 |
| #530 net-channels | 機制級（協議） | 17 | 15 | 2 | 0 | v2/net-channels-merge-approval L71–91 |
| #527 S4 | 機制級 | 9 | 6 | 0 | 2（6、7「設計內」） | v2/world-generation-gate-merge-approval L265–283（1 條待使用者定，L270） |
| #527 S6 | 機制級 | 12 | 12（8＋4） | 0 | 0 | 同頁 L305–327 |
| #540 health-h | 未寫 | 10 | 9 | 1 | 0 | v2/health-h-close-merge-approval L76–89 |
| #541 withhold | 機制級 | 9 | 8 | 1 | 0 | v2/net-withhold-at-write-merge-approval L74–86 |

小計：指出 495｜採 375（76%）｜不採 108｜誤報 2（0.4%）｜約 10 條待定或無處置紀錄。其中「級別」欄寫機制級的 24 輪：指出 316｜採 229（72%）｜誤報 2。

## B. Opus（30 輪；「暫停期」＝12-13～12-15 Fable 停用，`-1213-fable-paused`）

| PR／批次 | 級別 | 指出 | 採 | 不採 | 誤報 | 出處 |
|---|---|---|---|---|---|---|
| #470 gw 突變／file_watch | 一般（測試與工具） | 6 | 2 | 4 | 0 | DL/2026_12_09_gyo2_gw_mut_filewatch L42–47 |
| #466 Linux 突變工具 | 一般（工具） | 15 | 12 | 3 | 0 | DL/…linux_mutation L39–44 |
| #477 T1a | 一般（工具移植） | 12 | 7 | 5 | 0 | v2/tools-port-declaration L419–441 |
| #483 item-funnel | 未寫（宣告 9.3：和實作者同模型） | 16 | 14（5＋9） | 1 | 1（#12「查過不成立」） | DL/…item_funnel_refactor L348–395 |
| #488 move-stutter | 一般 | 6 | 4 | 2 | 0 | DL/…move_stutter_sdl_metal_fence L141–152 |
| #487 T1b | 一般 | 15 | 7（5＋2） | 8 | 0 | DL/…tools_audio_gui L47–85 |
| AB-case-voxel | 暫停期，未寫 | 13 | 7 | 6 | 0 | DL/…asset_builder L211–224 |
| #515 AB-bake | 暫停期；上段（OS 公開介面） | 11 | 9（8＋1） | 2 | 0 | 同檔 L265–280；HANDOFF `-1214-ab-bake-review-two` |
| AB-items 第 1 輪 | 未寫 | 10（只計 should） | 7 | 3 | 0 | 同檔 L385–424（nit 12 條未確認） |
| AB-items 第 2 輪 | 未寫 | 10 | 9（8＋1） | 1 | 0 | 同檔 L426–457 |
| #502 S6 | 未寫 | 14 | 11（9＋2） | 3 | 0 | DL/…item_editor L154–181 |
| #502 S9 | 未寫 | 10 | 8 | 2 | 0 | 同檔 L280–289 |
| #502 S12 | 未寫 | 8 | 5（3＋2） | 3 | 0 | 同檔 L417；item-editor-declaration L844–868 |
| #502 S16 | 暫停期 | 5 | 5 | 0 | 0 | 同檔 L482–490 |
| picking P4 | 暫停期（Fable 中途停，改 Opus 重跑） | 13 | 12（9＋3） | 1 | 0 | DL/…picking_p4 L63–110 |
| #501 修訂 5 | 暫停期 | 8 | 6 | 2 | 0 | DL/…tools_model_viewer L216–233 |
| #501 修訂 6 | 暫停期 | 9 | 5（3＋2） | 4 | 0 | 同檔 L279–295 |
| #501 修訂 7 | 暫停期；機制級（Engine 公開介面） | 8 | 6 | 2 | 0 | 同檔 L327–342 |
| #516 container_run | 暫停期 | 8 | 5（4＋1） | 3 | 0 | DL/2026_12_13_gyo2_container_run_step_environment L51–63 |
| diff-write-detection | 暫停期（Kernel 機制） | 8 | 7（2＋5） | 1 | 0 | v2/diff-write-detection-merge-approval L55、L86–90 |
| #474 I4-ui | 一般（遊戲層 UI） | 18 | 16（6＋10） | 0 | 1（S7「查過不成立」） | v2/inventory-i4-ui-merge-approval L31 |
| #512 executor | 一般（遊戲層） | 9 | 6 | 2 | 1（#5：Engine 已保證） | DL/…item_executor_refactor L170–190 |
| #505 follow-target | 暫停期（Kernel 機制） | 11 | 9（3＋6） | 2 | 0 | DL/…kernel_follow_target L96–122（PR 號由決定 id 推得） |
| player-bundle | 暫停期 | 7 | 2 | 4 | 1（#7「預期內」） | DL/…player_bundle L113–128 |
| #517 depart-shot | 暫停期 | 6 | 5 | 1 | 0 | v2/depart-shot-flaky-declaration L74 |
| #500 gpu-validation | 一般（只把開關轉給 SDL） | 7 | 4（3＋1） | 3 | 0 | DL/2026_12_16_gyo2_gpu_validation L66–76 |
| #504 corpse-search | 一般（遊戲層） | 11 | 10（9＋1） | 1 | 0 | DL/…inventory_i4_corpse_search L65–86 |
| #521 mouse-sensitivity | 一般（遊戲層） | 8 | 5（1＋4） | 3 | 0 | v2/mouse-sensitivity-merge-approval L30–52（報告寫七點，核准頁處置 8 項；指出照處置數） |
| #520 start-to-loading | 一般（遊戲層） | 9 | 7（4＋3） | 0 | 1（#3 前半「查證後不成立」） | DL/…start_to_loading L26–38（#5 無處置紀錄） |
| #537 matchinfo | 一般（遊戲層重構） | 7 | 6（4＋2） | 1 | 0 | v2/matchinfo-leg-ids-merge-approval L67–79 |

小計：指出 298｜採 218（73%）｜不採 73｜誤報 5（1.7%）。照「級別」欄分：「一般」12 輪：指出 123｜採 86（70%）｜不採 32｜誤報 3（2.4%）；「暫停期」12 輪：指出 107｜採 78｜不採 28｜誤報 1，其中 5 輪文件寫明是機制級或上段（#515、#501 修訂 7、diff-write-detection、#505、P4）；「未寫」6 輪：指出 68｜採 54｜不採 13｜誤報 1。小計由本表的列用腳本重算（12-20 敵對式檢查 S5 指出初版的子統計和表對不上）。

## C. 沒有計入的輪次

- #476 I4-death（Fable）：純淨與設計審查合寫，沒有報告本體。
- #490 T2：tool_shell 用 Fable、voxel 與 GUI 用 Opus，多列沒有編號。
- #526 Engine 段第 1～4 輪（Fable）與工具段（Opus）：沒有逐輪的指出數。
- #527 S16（Fable）：報告沒存，兩份審查合寫。
- AB-items 第 1 輪的 nit 12 條、#499 的 nit：沒有逐條處置。
- #528 方案的純淨審查（Fable，審的是文件，不是程式）、#450 的純淨審查、12-14 整棵樹的純淨審查：沒有統計。

## D. 讀法

1. 採納率兩邊接近（Fable 76%、Opus 73%；Opus 在一般功能 70%）。誤報率 Opus 一般功能 2.4%（3／123）、Fable 0.4%（2／495），Opus 高一些，但件數少。這組數字分不出兩種模型的品質，不能單獨證明「機構級用 Fable 比較好」。
2. Fable 在機構級抓到過影響大的缺陷：#498 F-1（DI-KS 9，重現後卡內修）、#499 B1（使用者判為機制缺口並開修正卡）、#527 S4 第 1 項（第一則 `Accepted` 丟失後連線收不到東西）、#530 H1、#524 高-1。
3. Opus 在一般功能上抓到真缺陷：#466 平行度與平均值算錯、#477 大小寫不同的路徑互相覆蓋、#520 本批引入的退化、#512 輪詢改事件（`-1216-512-taken-by-message`）。
4. 暫停期 Opus 審機制級也有收穫（#515 的 Windows 反斜線規則、`waitpid` 回 ECHILD 被當成 exit 0）；但沒有一批讓兩種模型都審，漏抓無法比較。
5. **結論**：資料支持條文改動的那一半——一般功能改用 Opus（原條文是一律 Fable）。「機構級用 Fable」是原條文本來就有的部分，這次不改，資料只有質化案例、沒有對照組。

**缺口**：沒有同一批兩種模型都審的對照；分母是審查者自報的條數，嚴重度標法不一；12-09～12-12 常沒寫級別；幾份報告本體沒存（#476、#504、#520、#521、#527 S16、#526），數字來自 dev_log；「延後」的採納之後有沒有做沒追；誤報只算明寫的，可能偏低；#504 核准頁與 dev_log 不一致、#521 處置 8 項而報告寫七點。
