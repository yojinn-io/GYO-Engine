# GYO2（`v8-arch-rebuild`）：交接

GYO2 線的入口：現況（停下時覆寫）與 2026-12-21 以後使用者的決定。2026-11-14～2026-12-21 的現況、決定、經過、下一步封存在 [handoff-2026-11-14_2026-12-21.zh-Hant.md](handoff-2026-11-14_2026-12-21.zh-Hant.md)（不再追加）；2026-11-14 以前 Kernel 研究線的記錄在 [plans/kernel/HANDOFF.md](../../plans/kernel/HANDOFF.md)。
找某個決定 id：`git grep -n -- '<id>' docs/architecture/target/v2/`（兩份都搜得到）。
合併列只寫一行：merge commit、核准頁連結、四條件的結論、規則對照（寫法見流程文件 [card-flow.zh-Hant.md](card-flow.zh-Hant.md) 第 5.3 節；開卡、合併的流程都在那份）。之後的經過寫在 dev_log 與合併列，不再寫進這份。

## 現況

（2026-12-16 晚更新；`-1216-unfinished-record`。11-15 版的現況已過時，那時的待辦都已在「決定」「經過」處理；查舊現況看 git 歷史）

- **2026-12-19 gyo2 已搬進 master**（#539，`v8-arch-gyo2-1219-moved-to-master`）：之後的 PR base 是 master，各卡 `merge origin/master`；gyo2 停在 tag `gyo2-final`（`26b9609c3`）。下面 12-16 的內容還沒改寫。
- **方針**（`-1216-week-close-out`、`-1216-518-freeze-followups-a`）：這週不開新功能；收完現有的卡、計畫內已定的卡，與這批卡自己留下的後續（範圍 A）；之後開「gyo2 搬到 master＋harness 調整」的計畫卡交核准。延到搬 master 之後：#518、尋路、任務白板、Boss、寶箱、解謎、場景編輯器、設定頁重整＋開發者模式、#429 門研究。
- **gyo2**：12-16 合併 #503、#502、#515（`-1216-merge-503-502-515`）；cross-platform run 49746933458（`f65644b00`）在跑。
- **開著的卡**（全部 draft，沒有一張到合併前核准）：

| PR | 卡（session） | 停在 | 下一步 |
|---|---|---|---|
| #505 | Kernel 子實體跟目標（`local_d8cef234`） | L1 三平台綠（`3f53a448f`）；Linux 完整重跑 680 條在跑（約 9～10 h） | 收結果 → 合併前核准頁 |
| #499 | 同步差分（`local_2a57d7a5`） | EB3、EB4、審查修正 `ebe528ce2`，L1 綠；25 條 sd- 突變重跑中；和 gyo2 有衝突 | 解衝突 → 合併前核准頁 |
| #510 | 寫入偵測（`local_39bc50d4`） | 等 #499 | #499 合併後跟上 |
| — | net 通道（`local_f05e7d2e`） | 宣告已推，等 #499、#510 合併 | 主會話通知後動工 |
| #474 | 背包 I4-ui（`local_83d2c4ed`） | gcc 警告修正 `06053ecf2`，L1 49745062582 跑中 | L1 綠 → Linux 完整重跑（約 504 條） |
| #512 | 物品 executor 重構（`local_2235a479`） | B6 照 B′（`-1216-512-taken-by-message`）；82 條突變跑中 | 提交 → L1 → Linux 完整重跑 |
| #500 | sdl_gpu 驗證層（`local_1f8f9d2e`） | 決定 1＝B（`-1216-500-validation-b`）；49 條突變跑中 | merge gyo2 → L1 → 合併前核准頁 |
| #517 | 離場過場偶發（`local_3cde16a7`） | 方向 1（`-1216-517-direction-1`）：B 照做、A 查根因（時間盒 4 h） | A 要改機制就停下交使用者 |
| #504 | 翻找認屍體（`local_94cf412c`） | 跟上 gyo2（`acf9c795d`），B0 | B1 起實作 |
| #520 | 開始就全員進 loading（`local_6b34a9f7`） | 動工前核准（`-1216-start-to-loading-approved`）；rooms 段 `95b69c089`；C++ 突變跑中 | Client 段 → L1 |
| #521 | 滑鼠靈敏度（`local_2d61996a`） | 動工前核准（`-1216-approve-521-522`） | 實作（約 4.5 h） |
| #522 | AssetBuilder AB-items（`local_cc050cc5`） | 動工前核准，Q-IT-1＝A | 實作（17.5～23 h）→ 之後 AB-adopt |
| #518 | UI 執行期取值（`local_a5198dc8`） | 凍結到搬 master 之後 | — |
| #429 | 門研究（`local_8cc5446a`） | 延到搬 master 之後 | — |

- **Linux 主機**：#505 兩段在跑；排隊 #512、#474（各卡開 seed 前自查：沒有別的 seed、CPU 合計 ≤16）。
- **計畫內的卡**（`-1216-open-planned-wave1`）：第 1 波已開——loader 宣告引用 `local_29920dd3`、渲染 G `local_8d6a278a`、picking P5／P6 `local_b8ca9ff6`、World 世代閘門＋換掉 `legsPlayed` `local_bedf349f`（實作等 #499、#510）、T4（工具卡 `local_b805c545`）；第 2 波：T5、#462 後續可做的部分。
- **等使用者的**：目前沒有。**合併**：12-16 起卡片做完（條件見 `-1216-merge-when-done`）主會話直接合併、事後通知；核准頁有要使用者定的項目時先問。
- **最後**：上面的卡收完 → 開「gyo2 搬到 master＋harness 調整」計畫卡（merge-base `08566260b`；master 之後只有 5 個 commit；`git merge-tree` gyo2→master 乾淨）。

## 決定（使用者）

| 代號 | 內容 |
|---|---|
| `v8-arch-gyo2-1220-handoff-split` | **HANDOFF 拆開**（2026-12-20 主會話核准宣告 `harness-handoff-split-declaration.zh-Hant.md`，方案 D1；2026-12-21 做）。舊的 `HANDOFF.md` 原樣封存成 `handoff-2026-11-14_2026-12-21.zh-Hant.md`（第一行 `<!-- spec -->`，留在熱庫，不進冷庫：10.9 決定列不進冷庫）；這份只留現況與之後的決定，「經過」「下一步」拿掉。決定 id 不改寫，用 `git grep` 找。 |
| `v8-arch-gyo2-1220-guards-expect-review` | **帶 guards 的突變：刪除算規則類，改 expect／find 交主會話核對**（2026-12-20，主會話定；收窄方案第 5 節 should 4，那條是主會話 12-20 定的，不是使用者的決定）。起因：harness 卡用 `tools/merge_step.py` 實跑 #539 之後的 5 個 PR，原本「`expect` 改了就當作放寬」讓 #541（跟著程式改 `expect`）也成了規則類；產品 PR 改程式時跟著改 `expect` 是常態，照舊寫法常設授權幾乎失效，不是使用者定常設授權的意思（使用者的原則：會降低驗證強度的才算）。**做法**：刪掉帶 `guards` 的條目或拿掉它的 `guards` → 規則類；改 `expect` 或 `find` → 列進「主會話核對清單」，不影響結束碼；主會話合併前逐條判收緊／跟著程式改寫／放寬，記在核准頁，放寬的那個 PR 改算規則類。實測：#540 規則類（刪 3 條）、#541 不是（核對 1 條）。出處：流程文件 `card-flow.zh-Hant.md` 第 5.1 節；`harness-process-doc` |
| `v8-arch-gyo2-1221-gearbox-plan-gear` | **計畫用 ultracode，不用時 high**（2026-12-21 主會話，依 12-19 方針；風紀委員核對 #550 時指出；使用者在主會話看過原文與新文字）：`agents/effort-gearbox.md`〈ギアの切り替えの原則〉第 1 項「まず ultracode か xhigh で計画し」→「まず ultracode で計画し（使わないときは high）」，和 :11「xhigh は調査が必要なときにだけ使う」一致；推翻 `harness-resident-trim-declaration.zh-Hant.md:40`「計畫本身就是調查」的判斷；隨 #549（`harness-process-doc` 宣告修訂 3）。 |
