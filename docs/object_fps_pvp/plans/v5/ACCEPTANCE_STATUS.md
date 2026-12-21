<!-- batch: old-object_fps_pvp-plans-v5 -->
# PvP v5 驗收狀態與回報表

更新：2026-10-03。Owner：`object_fps_pvp`。**完整驗收已通過（macOS）；v5升格為穩定基線，見[STABLE_BASELINE](STABLE_BASELINE.md)。**
操作入口：[手動驗收指南](MANUAL_ACCEPTANCE.md)。契約：[Protocol v5](../../protocol-v5.zh-Hant.md)。
v4的[驗收狀態](../v4/ACCEPTANCE_STATUS.md)與[穩定基線](../v4/STABLE_BASELINE.md)原樣保留，不繼承其完成勾選。

狀態只用：`通過`、`失敗`、`受干擾`、`缺資料`、`未執行`。欄位未填不視為通過。
一個平台通過不代表其他平台。使用者決定（2026-10-02）：v5只在本機macOS驗收；Windows／Linux標「未執行」。

環境：macOS 26.7.1（Darwin 25.6.0）、Intel x86_64、SDL視訊驅動cocoa、Metal、60 Hz顯示器、同機三角色、SDL注入輸入（L3為人工）。
證據都在`build/target/_build/test/logs/`（git忽略，只在本機）。

## 短測與工具（第03–05批）

| 項目 | macOS | Windows | Linux | 指標與證據 |
|---|---|---|---|---|
| CPU／CTest全標籤 | 通過 | 未執行 | 未執行 | 43／43（`4f91a0a`；之後只有文件變更）；CI另在四平台跑L1建置與測試 |
| 25案真網路玩法矩陣 | 通過 | 未執行 | 未執行 | 25／25、1075／1075動作、新裁決恢復最慢1.081秒；`pvp-v5-batch05-3-20261003/matrix/` |
| 雙GUI整合短測（移動＋v5戰鬥，16秒） | 通過 | 未執行 | 未執行 | 可見P50／P95 36.3／38.1ms（20／20）、2次死亡／重生、視窗乾淨；`pvp-v5-batch05-3-20261003/gui-short-1/` |
| 長測短模式（2循環） | 通過 | 未執行 | 未執行 | `pvp-v5-batch05-3-20261003/soak-short/` |
| L1 動作短測30／60／144 FPS | 通過 | 未執行 | 未執行 | 第04批，來源`a3962cf`；`pvp-v5-batch04-20261002-run2/`（第一次因實體滑鼠移動失敗，保留） |
| L2 GPU capture（Metal） | 通過 | 未執行 | 未執行 | 第04批，8張截圖目視；同上 |
| L3 原生操作清單1–8 | 通過 | 未執行 | 未執行 | 第04批使用者人工操作；`pvp-v5-batch04-20261002-manual-2/` |
| 步態（Walk／Jog混合） | 通過 | 未執行 | 未執行 | 第04批使用者目視接受；`pvp-v5-batch04-5-gait-manual/` |
| 計次GUI可見延遲短測3輪（第03批結案） | 通過 | 未執行 | 未執行 | P50 37.3／36.6／35.9ms；第04批改了Client呈現，完整驗收的GUI三輪會以新Client重量 |
| Match不連結SDL／Renderer | 通過 | 未執行 | 未執行 | `otool -L`只有系統庫 |
| 產品移除 | 通過 | 未執行 | 未執行 | 隔離副本刪除281檔與登錄列後建置與CTest通過（`build.ci`須在git repo內）；`pvp-v5-batch05-3-20261003/removal/` |

## 完整驗收（第05批05-5）

| 項目 | macOS | Windows | Linux | 指標與證據 |
|---|---|---|---|---|
| GUI round 1（120秒＋戰鬥） | 通過 | 未執行 | 未執行 | 可見P50／P95 36.6／38.7ms（200／200）、Actual P95 37.3ms、116動作／18次死亡、裁決P95 104ms、回饋P95 6.2ms、視窗乾淨；`pvp-v5-acceptance-20261003/gui-round-1/` |
| GUI round 2 | 通過 | 未執行 | 未執行 | 35.8／38.8ms（200／200）、Actual P95 36.9ms、116／18、104ms、6.2ms、乾淨；`pvp-v5-acceptance-20261003/gui-round-2/` |
| GUI round 3 | 通過 | 未執行 | 未執行 | 34.9／37.7ms（200／200）、Actual P95 37.2ms、116／18、106ms、6.3ms、乾淨；`pvp-v5-acceptance-20261003/gui-round-3/` |
| Headless長測60 Hz（113循環／1808秒） | 通過（規則B重新分析） | 未執行 | 未執行 | 原判定失敗、保留；使用者選規則B後以同一份原始資料重新分析為通過（`soak60-reanalysis-rule-B.json`）。原唯一錯誤：3次重生首幀時間重設未配對（幀長21.8／21.8／23.1ms，超過規則上限1/60秒＋5ms＝21.7ms）；其餘全過：4971／4971動作、每循環判定簽名1、113次死亡／重生、Actual P50／P95 33.6／38.4ms、漂移窗口全過、最長幀87ms；`pvp-v5-acceptance-20261003/soak60/` |
| Headless長測144 Hz（113循環／1808秒） | 通過 | 未執行 | 未執行 | 第三次通過：4971／4971、簽名1、113次死亡／重生、Actual P50／P95 34.1／38.7ms、最長幀32ms、漂移窗口全過；`pvp-v5-acceptance-20261003/soak144/`。第一次工具中斷（`soak144-interrupted/`）、第二次整機瞬間停頓受干擾（`soak144-disturbed/`），皆保留不計 |
| Client／Host時鐘漂移（兩台實體機器） | 未執行 | 未執行 | 未執行 | 同機測不到；須另行授權 |

## 回報欄位

每個跑次回報以下欄位；請複製本節到新檔填寫。

```text
跑次／日期：
平台（OS／架構／GPU／GPU驅動／SDL視訊驅動／顯示器更新率）：
同機或LAN：
來源HEAD與工作樹狀態：
Match／Gateway／Client／probe SHA（artifacts.json或run-manifest.json）：
事前宣告（總輪數、補跑規則）：
完整輸出目錄：
已知干擾（休眠、切換視窗、其他大型工作）：

GUI每輪：狀態｜可見P50／P95｜配對數／事件數｜移動送出P95／Actual P50／P95／Actual比例｜
  動作送出／裁決／接受｜死亡／重生｜裁決抵達P95｜射擊回饋P95｜視窗狀態｜非預期重設｜退出碼
長測每組：狀態｜循環數／秒數｜動作宣告／送達｜每循環判定簽名數｜死亡／重生｜
  移動Actual P50／P95／比例｜漂移窗口全數通過？｜合法動作Match／Client P95｜慢幀｜Gateway限流｜退出碼
L3清單：每項 通過／失敗／無法判定＋備註
```

## 升格條件

以下全部滿足才把v5升格為穩定基線（寫`STABLE_BASELINE.md`）——**2026-10-03全部滿足，已升格**：

1. 完整驗收的GUI三輪與兩組長測在macOS全部`通過`，依事前宣告執行；受干擾輪依fix/06補跑規則處理，原輪保留。
2. 短測項目指紋與完整驗收同一來源與產物；若期間有程式變更，受影響項目重跑。
3. 未執行的平台與項目在本表明示，不寫成通過；基線範圍明寫「macOS Intel／Metal、同機」。
