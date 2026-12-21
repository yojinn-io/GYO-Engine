<!-- batch: 2026_12_09_gyo2_tools_audio -->
# 2026-12-09 工具移植 T1a：audio_editor 的命令列（`v8-arch-gyo2-tools-audio`）

Owner：「任務卡」工具移植（主會話 2026-12-04 開）。分支 `claude/gyo2-tools-audio`（開向 `gyo2`，PR #477；2026-12-10 已合併，merge commit `84d6d2667`）。作者 Opus 5.5／high。宣告：[tools-port-declaration.zh-Hant.md](../architecture/target/v2/tools-port-declaration.zh-Hant.md) 第 5.1 節、第 6.1 節 T1a 列、第 7.2 節、第 7.3 節。

## 前提

1. 動工：使用者 12-09 在本卡說「開始 T1」。宣告的動工前核准是 12-04（`v8-arch-gyo2-1204-approve-428-416`），T1 照第 6 節拆成 T1a（CLI，`release=false`）與 T1b（視窗＋打包），各一個 PR（L-6）。
2. 基底：`origin/gyo2` `df9589974`（T0 #434 已合併）。

## 做了什麼

- `tools/audio_editor`：
  - master 的 WAV 讀（PCM 8／16／24／32、float32、1 或 2 聲道）、重取樣（`convert_wav.py` 的窗化 sinc）、量化（以 id 為種子的抖動）、剪頭尾與增益照搬，只改命名空間（`audio_editor`）與錯誤型別；`ConvertToClip`（只有測試在用）拿掉。
  - `convert <wav> --content <內容根> --id --path [--catalog]`：寫 48 kHz PCM16 的 clip，登記成 `audio` 的 sound loader 的型別（`WavLoader::kTypeName`）。登記到哪份、拒絕什麼由 `PlanRegistration` 對整個內容根判；文字由 `EditCatalogText` 只改那一行（master `CatalogText` 的移植，照 id 找條目、照原檔的換行與縮排）；寫前比對兩次讀到的 catalog，寫後 `ReadContent` 讀回要等於計畫。
  - clip 不可覆蓋來源、`content.json`、任何 catalog、別的已登記 asset 的檔（比 `ResolvedPath`）。
  - `config/tools.csv` 加一列（`release=false`，三平台）。
- `tests/audio_editor`：29 案（重取樣對 Python 參考值 1e-9、量化、`WavLoader` 讀回、剪與增益、catalog 的文字編輯、內容根的登記與匯出）＋ CLI 腳本。master 測試的逐條分類在宣告第 7.3 節。
- 突變 25 個（`tests/audio_editor/mutations.json`），其中 10 個是 master 的 `ae-*` 照搬。

## 審查

- 設計審查（Opus／high，general-purpose，只讀）：blocker 0、should 4、nit 7。實跑重現了「大小寫不同的 path 覆蓋別的 asset 的 clip」（master 也有）、CRLF 檔插入單獨的 LF、tab 縮排變混合。
- 純粹 Code Review（Opus／high，pure-code-reviewer，model 參數覆寫）：12 點。宣告第 9 節的表（12-04）寫 Fable／high；使用者 12-09 的試行把「工具移植」列為普通功能、用 Opus，在宣告之後，照它。批次的分類由主會話判，判為要 Fable 時再審。
- 處理逐條在宣告第 7.3 節的表；採納的都在第二個 commit。

## 驗證

- 本機（Intel macOS，`-DGYO_TOOLS=audio_editor -DBUILD_TESTING=ON`）：doctest 29 案、8996 條全過；`gyo_audio_editor.cli` 過；`cmake.*` 守衛 12 條過。
- 突變（D184，本批全部是新的）：25/25 killed（`build/audio-mutations.log`）。`overwrite-other-asset` 只在 macOS、Windows 跑。`overwrite-catalog` 第一次是 wrong_failure：拿掉保護後 clip 寫進去、讀回才失敗（`WriteFailed`），`REQUIRE_FALSE` 不紅；expect 改指到「那個檔的內容不變」的判定後 killed。
- L1：
  - 第一個 commit（`a60a2d88b`）的 run 48308970017 被第二個 commit 取代，中途取消。
  - 第二個 commit（`154a8b67d`）的 run 48311822930：macos-arm64、windows-x64 綠；linux-x64 的測試全過，但警告閘門紅。原因是 GCC 14 對省略 `EditSettings::trimEnd` 的指定初始化子報 `-Wmissing-field-initializers`（`tests/audio_editor/EditTests.cpp` 8 處，基準 0）。clang 不報，本機看不到。
  - 處理：公開結構的 `std::optional` 成員都加上 `{}` 預設初始化，不放寬基準。
  - 第三個 commit（`046657210`）的 run 48322829065：linux-x64、windows-x64、macos-arm64 全綠，CI gate 綠。

## 沒做／之後

- T1b：視窗（波形、剪、增益、試聽、匯出、登記）、`gui` 預設變體、打包與授權告示、`checks.json`。
- 純粹 Code Review 第 4 點的「檔案身分比對」需要 `core/os` 的新機制，本批不做（第 8 節停止條件）；`ResolvedPath` 在 macOS、Windows 已給磁碟上的大小寫。
- `voxel_map_editor` 的突變 expect 也指到 `TEST CASE`（設計審查 S3 順帶指出），不在本批範圍。
