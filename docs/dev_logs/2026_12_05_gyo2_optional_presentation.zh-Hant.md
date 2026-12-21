<!-- batch: 2026_12_05_gyo2_optional_presentation -->
# 2026-12-05 呈現檔與段落可缺、grip 不中斷（`v8-product-optional-presentation`，A1）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-assets-fix`（PR #433，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[required-assets-fix-declaration.zh-Hant.md](../architecture/target/v2/required-assets-fix-declaration.zh-Hant.md)（第 4.1 節 G5、G6、G8；第 6 節 A1 三列）。

## 前提

1. 動工前核准：使用者在主會話說「#433 核准」（HANDOFF `v8-arch-gyo2-approve-433`）。
2. 原則（宣告第 2 節）：錯誤只告訴外面發生了什麼；遺棄＝那個效果不出，載入時告知一次；沒寫＝不要這個效果，寫了就要寫對（只放寬「缺」）。
3. `sfx.json` 檔內的 cue 與段落歸音效卡（#427）；本批只做「檔不在」。`ParseSoundSettings` 的遺棄清單由音效卡加，`LoadPresentation` 先忽略它的部分（宣告第 8 節的對齊）。

## 做了什麼

### G5：四個呈現設定檔可以不在

- `LoadPresentation`：`audio/sfx.json`、`ui/doors.json`、`ui/hit_feedback.json`、`ui/overhead.json` 不在（`IOErrorCode::NotFound`）→ 用預設建構的設定（每段都沒有），`PresentationContent::omitted` 記一筆「`<檔>`: not there: … are left out」。檔在但讀不了、或內容不合法，照舊是錯誤並帶檔名。
- 每個 parser 自己的遺棄（缺的段落）併進同一份清單，前面加檔名。
- `client_main`：載入成功後逐筆 `Base::Log` Warning「does not show: …」。`LoadPresentation` 自己不記 log。
- 刪掉被 `ReadIfThere` 取代、沒有呼叫者的 `ReadText`（`-Wunused-function`）。

### G6：效果段落整段可缺

- `HitFeedbackSettings`：`flash`、`hpHighlight`、`direction`、`shake`、`hitMarker`、`hitMarker.kill` 都變成「可能沒有」。沒有的那一段：那個效果不出（閃光、紅字、方向弧、震動、命中標記、擊殺標記）。
- `OverheadSettings`：`head_clearance_metres`、`name`、`bar`、`engaged` 四部分可缺。沒有 `head_clearance`：不加頭上標籤；沒有 `name`：不顯示名字（縮放為 1）；沒有 `bar`：不顯示血條；沒有 `engaged`：血條只在 `Always` 的地方顯示。
- `DoorPictureSettings::swingSeconds` 可缺（拿掉原本藏在程式裡的預設值 0.4）：沒有就不擺動，門的畫面直接是門的狀態。
- 每段有寫就整段照舊檢查；段內缺欄位照舊拒絕並點名。未知的鍵用 `data::OnlyMembers` 拒絕，放在必填欄位讀完之後，讓「缺必填欄位」先報（既有的點名測試照過）。

### G8：grip socket 找不到

- `RequestAssets`：武器的 grip 指向角色沒有的 socket → `Base::Log` Warning 一次、不再 `Failed`、那把武器的第三人稱模型**不要求載入**（`heldWeapons` 放空 handle）。
- 過程中測試抓到的錯：第一版只讓 `heldSockets` 為空、模型照樣載入，`AddCharacters` 照樣生成部件、`PoseCharacters` 跳過設位置，結果槍畫在原點。改成不要求載入後，部件不生成。

## 測試

- logic（104 案全過）：
  - `HitFeedbackTests`：既有案例改成經 optional 讀；新增「a section left out does not show and is told; a section kept is read whole」（[pvp-hit-feedback-omitted]、[pvp-hit-feedback-section-optional]、[pvp-hit-feedback-unknown-member]）。
  - `OverheadTests`：既有案例改成巢狀；新增兩案（[pvp-overhead-omitted]、[pvp-overhead-part-optional]、[pvp-overhead-part-whole]、[pvp-overhead-unknown-member]）。
  - `DoorPictureTests`：新增「no swing_seconds is read, told, …」（[pvp-door-swing-omitted]、[pvp-door-swing-optional]）與未知鍵的拒絕。
- client（排除 `network*`，132 案全過，2 skipped）：
  - 新增「a presentation file not there: the presentation loads, its effects are left out and told」：複製內容到暫存目錄、刪兩個檔（[pvp-presentation-file-optional]、[pvp-presentation-omitted]、[pvp-presentation-file-there-read]）。
  - 新增「a grip on a socket the character lacks: …」：測試用的 `setupPresentation` 改寫每把武器的 socket（[pvp-grip-socket-optional]）。
  - 既有案例跟著改成經 optional 讀（hit marker、overhead）。
- world：全過。
- `network*`：只在本機跑（CI 不跑）。2 案回報通過，但 assertion 是 0 個（這台機器上提早返回），等於沒有驗到；見下面「未跑／未確認」。

## 改判定（宣告第 6 節）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `DoorPictureTests`「`{"version": 1}` 拒絕」 | 寫了的要寫對 | 缺 `swing_seconds` 不再拒絕 | 改成：讀得進、遺棄清單一筆、`SwingToward` 直接到狀態；未知鍵拒絕（新列） | 改後的案例 |
| `OverheadTests` 的「`"engaged"`→`"engagement"`」列 | 名字錯要點名 | 錯的鍵不再被當成「缺 engaged」報 | 改成點名 `engagement`（`OnlyMembers` 報未知鍵） | 改後的列 |
| `HitFeedbackTests:213`「reject a missing number」 | 段內缺欄位照舊拒絕 | 不改 | — | 測試輸出 |
| 新增：缺檔／缺段 | Client 不因呈現缺件起不來 | 缺檔、缺段不再是錯誤 | 遺棄必須出現在清單（四個突變守） | 新案例＋突變 |
| 新增：grip socket 不在 | 第三人稱武器只影響畫面 | 不再 `SystemFailed` | 不畫（不在原點）、記一次 | 新案例＋突變 |

## 突變（31／31 killed）

- 改寫 21 個：`find` 跟著 optional 的新程式改寫，語意不變（`pvp-hit-*`、`pvp-marker-*`、`pvp-overhead-*`、`pvp-kill-*`、`pvp-door-swing-*`）。
- 新增 5 個：`pvp-presentation-file-untold`、`pvp-hit-feedback-section-untold`、`pvp-overhead-part-untold`、`pvp-door-swing-untold`、`pvp-grip-socket-model-asked`。
- 另外重跑 present 三個檔裡其餘的 5 個（殺它們的測試被改過）。
- 命令：`python3 -B tests/common/mutation/run_mutations.py --build-dir build/target/_build/test --catalog games/object_fps_pvp/docs/mutations.json --only …`。

## 未跑／未確認

- 宣告第 7 節「本機實際開一次 Client、拿掉一個檔」：**沒跑**。自動測試涵蓋載入路徑（複製內容、刪檔、`LoadPresentation` 成功、清單有一筆）；`client_main` 的 log 那一行沒有在實際視窗裡看過。
- `network*` 兩案：0 個 assertion，沒有驗到。本批沒有改網路路徑（`LoadPresentation` 與 `RequestAssets` 在兩種模式共用，已由非網路案例走過）。
- `sfx.json` 不在＋有武器：本批的測試**沒有**這個情況（缺檔案例只拿掉 `doors.json` 與 `hit_feedback.json`）。#435 的審查發現：預設建構的 `SoundSettings` 沒有群組，武器的換彈聲、開槍聲帶群組，`ParseEventSound` 會 throw，所以在有武器的產品裡「`sfx.json` 不在」要等兩邊接上才成立。主會話裁定 A（HANDOFF `v8-arch-gyo2-sound-groups-absent`）：`groups` 整段沒寫時帶群組的聲音都不出、記一次；cue 側由 #435、武器側由 #397 在呼叫端處理。G5 的做法不改；#435、#397 合併之前，G5 對 `sfx.json` 只在沒有武器的情況下成立。
- L1 三平台：推送後看。

## 合併 gyo2（`5c79da6cc`）

主會話轉來使用者的話「叫各卡 merge gyo2 解衝突」。merge（不 rebase），只解機械性衝突。

| 檔案 | 衝突 | 解法 |
|---|---|---|
| `ClientWorld.cpp` `LoadPresentation` | 本線把四個呈現檔改成共用的 `load`（不在＝遺棄）；gyo2 這段是逐檔 `ReadText`，另加了 `sfx.json` 的 `present::LeftOut`（#435）與 `controls/controls.json`（#397 素手） | 留本線的 `load`。聲音原本的佔位 `soundLeftOut`（「聲音設定還不報遺棄」）換成 gyo2 已有的 `present::LeftOut`，和其他三檔同一條路。`controls.json` 照 gyo2 必讀：沒有＝錯誤（它不是呈現；`ControlsSettings` 的預設 `holsterHoldSeconds = 0` 是解析會拒絕的值，沒有可用的預設） |
| `ClientWorld.hpp` | 兩邊各加了同名的 `leftOut` 欄位與說明 | 合成一份說明，加上 controls 必讀 |
| `client_main.cpp`（自動合併） | 兩邊各加一行把 `leftOut` 記成 warning，自動合併後同一份清單記兩次 | 刪掉本線那行 |
| `ClientTests.cpp` | `setupPresentation` 的說明兩邊不同 | 用 gyo2 的 |
| `ClientTests.cpp`（編譯錯誤） | gyo2 把 `SoundSettings::groups` 改成 `optional`（#435） | `[pvp-presentation-file-there-read]` 改成「有群組且不空」，判定不變 |
| `mutations.json` | 兩邊都在尾端加突變 | 兩邊都留，id 無重複 |

突變目錄：gyo2 的 `pvp-presentation-left-out-unfilled` 的 `find` 指向被合併改寫的那行，改成指向 `load("audio/sfx.json", …, leftOut, …)`、把 `leftOut` 換成回空清單的 lambda。守的性質不變（`LoadPresentation` 要報聲音設定的遺棄），殺它的測試不變。

### 結果

- 本機 macOS x86_64：全量建置（警告只有既有的 ld 重複程式庫）；`ctest -L 'cpu|shader' -LE network` 293/293。
- 相關突變 20/20 killed：衝突與自動合併碰到的 `LoadPresentation` 的 3 個，與 `CharacterRig.cpp`（本線的 tp 缺 clip 照 idle、gyo2 的拳頭組）的 17 個。object_connect 的 `RuntimeWorld.cpp` 沒有突變目錄。
- L1（`803da79ac`，run 47507064984，手動 dispatch）：linux-x64、windows-x64、macos-arm64 全部 success。

### 主會話的判斷（2026-12-05）

1. **`controls/controls.json` 維持必讀**，不改成「不在就略過」。這條線拿掉的是「沒有理由的寫死必填」；controls 沒有可用的預設（`holsterHoldSeconds = 0` 會被解析器拒絕），缺檔時用錯誤告訴外面才對，不算寫死。
2. **「`sfx.json` 不在＋有武器」要補測試**，放在本 PR。它是這條線的契約（呈現檔不在就列入遺棄、照常運作）和 #435／#397 接上後的組合，屬「契約要補」。

### 「`sfx.json` 不在＋有武器」的測試

- 新案例 `client: no sound settings while there are weapons: the game plays, a shot fires silently, the file is told`（`[pvp-sfx-absent-weapons]`），寫的是期望行為：
  - `LoadPresentation` 成功，`leftOut` 只有一行，說 `audio/sfx.json is not there (the sounds are left out)`；`sound.groups` 是空的。
  - 武器數和出貨內容相同，每把都沒有換彈聲和開槍聲。
  - 遊戲進到 playing，點擊開火，Match 的 `shots` 加一，`SoundsSubmitted` 不變。
  - 同一個流程用出貨的呈現（`sfx.json` 在）對照一次：同一槍有出聲。這樣「不出聲」才確定是缺檔造成的，不是預設武器本來就沒聲音。
- 先跑：**現在就通過**。#435 的「沒有 groups 就不出帶群組的聲音」和本線的「檔案不在＝預設 `SoundSettings`」接起來就成立，不用改程式。留著當守衛。
- 新突變 `pvp-sfx-absent-required`：在讀 `sfx.json` 之前加一句「不在就 throw」，也就是讓 `sfx.json` 回到必讀。killed。另外手動確認過：拿掉新案例，套上這個突變，client 149 案、logic 114 案全過，也就是之前沒有任何測試守這件事。
- 一起重跑 `pvp-presentation-left-out-unfilled`、`pvp-presentation-file-untold`、`pvp-sound-groups-absent-weapons-refused`：4/4 killed。
- 順手更正：本線兩個突變的 `guards` 寫成「4.2 G6」，G5～G8 在宣告的 4.1（4.2 是 object_connect），改成 4.1。

上面「未跑／未確認」裡「`sfx.json` 不在＋有武器」那一條，由這個案例補上。
- 本機：`object_fps_pvp` 的 ctest 11 個分片全過。L1（`41a642787`，run 47515262757，手動 dispatch）：linux-x64、windows-x64、macos-arm64 全部 success。
