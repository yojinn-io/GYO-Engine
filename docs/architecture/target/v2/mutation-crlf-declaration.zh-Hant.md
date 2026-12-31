<!-- batch: old-architecture-target-v2 -->
# 事前宣告：突變 runner 在 CRLF 檔上套用多行 `find`（`v8-arch-gyo2-mutation-crlf`）

更新：2026-12-08。Owner：架構（GYO2 主會話開的任務卡）。**狀態：使用者 2026-12-08 動工前核准（主會話轉述原話「其他照建議」：小宣告連同 (a)、(b)；HANDOFF `v8-arch-gyo2-approve-mutation-crlf`），實作中**。
來源：`rebuild-batch-plan.zh-Hant.md`〈後續小事〉第 137 行（D3D12 卡 #455，Windows）；同節第 141 行的兩件一起評估（第 5 節）。

## 0. 根據、分段、時間估計

- 程式：`origin/gyo2` `1b191dd5d`。
- **分段：上段**。runner 決定所有突變清單的 stale／killed（改判定，AGENTS §2.5），而且判斷不了是否只算工具小修，照 navigator「判斷不了」歸上段。
  實作者：本卡（Opus／high）。審查：`pure-code-reviewer`（Fable／high）看這批的 diff。檢證者：本卡（照實作者）。
- **時間估計**：4.5 小時（換行與測試 1；`cases` 檢查與測試 1；runner 自己的突變 0.5；Mac 建置＋CRLF 重現＋D184 突變 1；文件與 dev_log 0.5；審查與 L1 0.5）。超過 1.5 倍（6.75 小時）或單一問題超過 2 小時就停下回報。

## 1. 先用例子講

Windows 的 git（`core.autocrlf=true`）checkout 後，`build/cmake/GyoUnitRegistry.cmake` 每行結尾是 `\r\n`。
`sdl_mutations.json` 的 `sdlp-selection-no-closure` 的 `find` 是兩行文字，中間是 `\n`。

- 現在：runner 拿 `…\n…` 去 CRLF 檔裡找，0 處，判成 **stale**；同一份清單在 Mac 上是 killed。#455 在 Windows 有 8 條這樣，靠 Mac 補跑收尾。
- 做完：runner 看出這個檔是「每個 LF 前面都有 CR」，把 `find` 和 `replace` 的 `\n` 換成 `\r\n` 再找、再換。命中 1 處，照常跑測試；寫回的檔其餘行不動，換進去的行也是 CRLF；跑完照原位元組還原。Windows 和 Mac 的判定一樣。

## 2. 盤點：所有突變 runner（`git ls-files` 加 `git grep run_mutations` 找到兩支）

| runner | 清單 | 讀檔 | 比對 | 寫回／還原 |
|---|---|---|---|---|
| `tests/common/mutation/run_mutations.py` | 66 份 `*mutations*.json` 共 4771 條，其中 2019 條的 `find` 有換行（`--catalog` 指定） | `path.read_bytes()`（`:111`） | `find`／`replace` 以 UTF-8 編成位元組，`original.count(find) != 1` → stale（`:112-115`） | `original.replace(find, replace)` 寫回；`finally` 寫回原位元組（`:116-120`） |
| `tests/common/authority_scan/run_mutations.py` | 同目錄的 `mutations.json`（18 條，10 條多行） | `read_bytes()` 後 `decode("utf-8")`（`:48-49`） | `text.count(find) != 1` → stale（`:50-51`） | 文字 `replace` 後編回 UTF-8 寫入；`finally` 寫回原位元組（`:52-56`） |

兩支都用「位元組或文字的精確比對」，都不看換行，所以兩支都有這個問題。`docs/architecture/plans/framework-rework/scripts/run_shell_test.py` 只是被 `command` 呼叫的轉接，不讀清單。
清單裡的 `find`／`replace` 沒有一條含 `\r`（掃描 4771 條，0 條）。repo 裡 index 是 CRLF 的只有 2 個檔（`.csv`、`.cmd`），都不是突變的對象；沒有 `.gitattributes`。

## 3. 別家對照（AGENTS §2.1）

| 家 | 換行怎麼處理 | 出處 |
|---|---|---|
| **git**（CRLF 的來源） | checkout 時，`autocrlf`／`text=auto` 只在 blob **沒有任何 CR**（沒有 CRLF、沒有單獨的 CR）而且有單獨的 LF 時才轉，轉法是每個單獨的 LF 換成 CRLF；blob 已有 CR 就原樣放出（「safer autocrlf」）。所以 worktree 的檔只有兩種：blob 原樣，或「每個 LF 前面都補了 CR」 | `convert.c`（`git/git` `63621bcbba`）`:44-63` `gather_stats`（數 `crlf`／`lonelf`／`lonecr`）、`:247-266` `will_convert_lf_to_crlf`、`:592-625` `crlf_to_worktree` |
| **cosmic-ray** | 讀用 `tokenize.open`（文字模式、universal newlines，CRLF 讀成 LF），在 AST 上突變，寫回用 `open(mode="wt")`（換行換成平台的 `os.linesep`）。整個檔的換行跟著平台走 | `sixty-north/cosmic-ray` `c86fdc25c4`：`src/cosmic_ray/util.py:17`、`src/cosmic_ray/mutating.py:171-194` |
| **mutmut** | 一樣是文字模式讀寫（`open(path, "w", encoding="utf-8")`），突變在 libcst 的樹上做；libcst 記得模組的 `default_newline` | `boxed/mutmut` `bb60c3d8d4`：`src/mutmut/mutation/diff_apply.py:204-205`、`src/mutmut/mutation/file_mutation.py:641-643` |

取捨：

- cosmic-ray／mutmut 是「讀時正規化、寫時用平台換行」。它們的突變是從語法樹生成，不是文字比對，所以整檔改換行無所謂。照搬到這裡，Mac 上遇到 CRLF 檔時一次突變會把整個檔改成 LF，違反「不能讓一次突變把整個檔案的換行改掉」，**不取**。
- 取 git 的分類：照 `gather_stats` 的三個數判斷檔的換行，**只在「有 CRLF、沒有單獨的 LF」時**把 `find`／`replace` 的 `\n` 換成 `\r\n`（正好是 `crlf_to_worktree` 的反向），其他情形照原樣比對（和現在一樣）。
  - 這是 git 轉換的反函數：CRLF 檔裡「`\r\n` 版的 find」出現的位置，和 blob（LF）裡「`\n` 版的 find」出現的位置一一對應，所以 Windows 上的命中數＝Mac 上的命中數。
  - 混合換行（同時有 CRLF 與單獨 LF）的檔，git 不會轉，worktree 就是 blob 原樣，照原樣比對就和 Mac 一樣。單獨的 CR 不另外處理（清單沒有這種對象；git 在這種情形也不轉）。

## 4. 設計

1. **放在哪一層**：新模組 `tests/common/mutation/find_replace.py`，一個函式 `apply(original: bytes, find: str, replace: str) -> (count, mutated)`：判斷換行 → 必要時把 `find`／`replace` 的 `\n` 換成 `\r\n` → 以 UTF-8 位元組計數與取代。兩支 runner 都改呼叫它（authority_scan 的 runner 把 `tests/common/mutation` 加進 `sys.path` 匯入）。runner 本身的流程（count≠1 → stale、`finally` 還原原位元組）不變。
2. **還原**：不變，照舊寫回讀進來的原位元組（已經是位元組精確）。
3. **突變檔的換行**：只有被換掉的那一段改變，其餘位元組不動；換進去的文字照檔的換行（CRLF 檔裡就是 `\r\n`）。

## 5. 同一節的兩件（建議一起做）

**(a) `cases` 含逗號**（第 141 行；`2026_12_03_gyo2_cutscene` dev_log 第 269 行點名 `pvp-gw-seat-kept`、`pvp-gw-admission-token-ignored`、`pvp-gw-seat-newer-refused`、`pvp-character-digest-no-movement`，「沒查」）。

- 查了程式：這 4 條的逗號是 README〈合わせ方〉的**刻意清單**，每一段都帶 `*`，各對到一個測試名（`tests/object_fps_pvp/world/AdmissionTests.cpp:44`、`:59`、`:88`；`ContentTests.cpp:13`、`:143`）。用讀的看不出問題，實跑確認在實作時做。
- 但同一個坑在 26 份 dev_log 裡都記過（`git grep` 逗號＋`-tc`／`cases`；測試名含逗號，doctest 的 `-tc` 在逗號切開，0 案被選中，突變假 survived），每次都靠人追。根源在 runner：它沒確認過濾條件真的選到測試。
- **建議**：runner 在基準階段，對每條帶 `cases` 的突變，照 doctest 的切法（逗號分隔、`\,` 跳脫；doctest 2.5.3 `parseCommaSepArgs`）把 `cases` 切成段，每段用 `<測試執行檔> -tc=<段> -c` 數一次（doctest 印 `unskipped test cases passing the current filters: N`）。有一段是 0 → 這條突變報 **`no_case`**（和 stale 同類的清單錯誤，逐條報、不算 killed、整批照跑）。用 doctest 自己數，不在 Python 重寫 doctest 的萬用字元規則。
- 實作時對 66 份清單全部做一次這個掃描（只數 case、不跑突變），結果記 dev_log；有 0 段的，照 README「尋ねずに行う」改 `cases`（守的性質不變），列在 dev_log。

**(b) `pvp-lobby-ui-not-drawn`、`pvp-settings-not-saved` 的 find 過時**（#445 留下，`origin/gyo2` 上 0 處）。

- `pvp-lobby-ui-not-drawn`：find 改成現在的 `"mesh_render", "ui_render", "boot_logo",`（`ClientWorld.cpp:4261`，唯一）、replace 拿掉 `"ui_render", `。
- `pvp-settings-not-saved`：find 改成「套用」那條路的 `if (auto saved = SaveSettingsFile(*file, edited); !saved) {`（`Screens.cpp:214`，唯一），replace 換成不存檔、回成功。
- 兩條守的性質不變（`guards` 不動），屬 README「改名に合わせる find の書き換え」；跑到 killed 才算。

如果不要一起做：(a)、(b) 留在〈後續小事〉，本批只做第 4 節。

## 6. 改判定的檢證（AGENTS §2.5）

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| 主 runner `:113-115`、authority_scan runner `:50-51` 的 stale（`count != 1`） | 突變只套在清單指定的唯一一處；對不到就不跑、不算 killed | CRLF 檔（有 CRLF、沒有單獨 LF）上，多行 `find` 由 stale 變成照常跑（可能 killed／survived）。這是 git 轉換的反函數，命中數＝blob 上的命中數，所以不會在別處多命中 | 無 | 「唯一一處」照舊由 `count == 1` 守；LF 檔與混合檔的行為位元組相同（新測試守） | 新測試；Mac 上把 8 條 sdl 突變的對象檔轉成 CRLF，改前 stale、改後 killed |
| 主 runner 的 killed（`:121-129`）在帶 `cases` 時（**(a) 採用時**） | killed＝測試真的跑了而且照預期失敗 | 無 | 有一段過濾選不到測試 → `no_case`。以前這種突變若別的段殺得了會報 killed、全段 0 時報 survived | 以前的 survived 不會變 killed；只會從 killed／survived 變 `no_case` | 新測試（假的計數器）；全清單掃描結果 |
| 突變檔的換行 | 一次突變不改整個檔的換行；跑完位元組還原 | 無 | 無（還原照舊是原位元組） | — | 新測試 |

沒有其他判定被放寬或刪掉。

## 7. 測試與突變

- **先紅後綠**：`tests/common/mutation/test_find_replace.py`（新，unittest）。先寫、在現在的 runner 行為上確認失敗，再修：
  1. CRLF 暫存檔上的兩行 `find` 命中 1 處（現在 0 處 → 紅）；
  2. 換進去的文字是 CRLF、其他位元組不變；
  3. LF 檔、混合檔照原樣比對（混合檔裡 LF 那段的兩行 find 命中 1 處）；
  4. 單行 find 在 CRLF 檔照常；
  5. **(a) 採用時**：`cases` 的切法（逗號、`\,`、`\\`）和 doctest 一致；有一段數到 0 時報 `no_case`；doctest 計數行的解析。
- CTest 登記：新 `tests/common/mutation/CMakeLists.txt`，`mutation.runner`（`-B`，標籤 `cpu`），L1 三平台都跑。
- **runner 自己的突變**：新 `tests/common/mutation/runner_mutations.json`（不用 `mutations.json` 這個名字，免得變成 runner 的預設清單）。預定 5 條（第 5 條是 (a) 採用時）：判不出 CRLF、`replace` 沒換、混合檔當 CRLF、切段不認 `\,`、不檢查 0 段。每條各被第 1、2、3、5 項的測試殺；runner 沒有 Design Invariants 條文，數量照 README 第 3 項逐條寫「別的抓不到的錯」。超過 5 條先停下報。
- **D184 相關突變**：上面的新突變；(b) 的 2 條；(a) 的 4 條；sdl 的 8 條在 Mac 上用 CRLF 重現（暫時把對象檔轉 CRLF，跑完還原，`git status` 確認乾淨）。runner 改了，但對 LF 檔行為位元組相同，所以不做完整重跑。
- Windows 實機：不需要（CRLF 在 Mac 上重現；L1 的 Windows 跑新測試）。

## 8. 完成條件

宣告核准 → 先紅後綠的測試 → 相關突變結果 → PR（base `gyo2`）L1 三平台綠 → dev_log 與本批同一變更 → 合併前核准資料交主會話。

## 9. 要使用者定的

1. (a) 要不要一起做（建議做：同一支 runner、同一類「假結果」，根源一次拿掉）。
2. (b) 要不要一起做（建議做：2 條 find 改寫，不動守的性質）。
