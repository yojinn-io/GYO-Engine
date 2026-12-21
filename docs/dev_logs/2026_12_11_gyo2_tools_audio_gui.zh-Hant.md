<!-- batch: 2026_12_11_gyo2_tools_audio_gui -->
# 2026-12-11 工具移植 T1b：audio_editor 的視窗與第一個 release 工具（`v8-arch-gyo2-tools-audio`）

Owner：「任務卡」工具移植（主會話 2026-12-04 開）。分支 `claude/gyo2-tools-audio-gui`（開向 `gyo2`）。作者 Opus 5.5／high。宣告：[tools-port-declaration.zh-Hant.md](../architecture/target/v2/tools-port-declaration.zh-Hant.md) 第 5.1 節、第 6.1 節 T1b 列、第 7.2 節、第 7.4 節、第 7.5 節。

## 前提

1. 動工：主會話 12-10 轉來「T1b 開工」（12-04 的動工前核准 `v8-arch-gyo2-1204-approve-428-416` 之內；T1 的純粹 Code Review 用 Opus／high）。
2. 基底：`origin/gyo2` `195bcdc58`（T1a #477 已合併）。開工前把殘留對 `origin/gyo2` 核對過，回報主會話；只寫在 T1a dev_log 的兩件，主會話登記進〈後續小事〉（gyo2 `2d0133110`）。
3. 打包的調查（Opus／high，general-purpose，只讀）：release 工具在 CMake 與 CI 會觸發什麼、`project.json` 的 schema、`checks.json` 的契約、授權告示、Windows 的子系統。結論見下面「打包」。

## 做了什麼

- `tools/audio_editor`：
  - 視窗背後的狀態 `Editor`（不碰 ImGui）：開 WAV 或專案、剪、增益、試聽、存專案、匯出登記；系統對話框的記帳（只認最新一次的 `tag`）；有沒存的變更時關窗先問。
  - `PreviewPlayer` 改到 gyo2 的 `Mixer`（clip 共用、沒有槽位）；`Waveform` 照搬；`ProjectFile` 改到 json Module，格式版本 2（內容根與 catalog）。
  - 視窗 `src/gui/EditorWindow.cpp`：world_imgui 上的一個 System，照 master 的版面（選單、來源、波形、剪、增益、試聽、匯出）；對話框走 window 的 `ShowFileDialog`／`FileDialogResult`，關窗走 `WindowCloseRequested`（`closeWhenRequested=false`）；試聽的 submitter 在 Product 的 Configure 從 sdl_audio 的混音器拿。
  - `gui` 變體（預設）：同一個執行檔收 `info`、`convert`，沒有命令或給一個 `.wav`／`.json` 時開視窗；`cli` 變體不連 SDL、ImGui。
  - `config/tools.csv` 改 `release=true`；`build/acceptance/audio_editor/checks.json`（`--help`、`info`，四個平台、quick 與 release）。
- `tests/audio_editor`：preview、waveform、project、editor 的測試（master 的分類在宣告第 7.4 節）；GUI 冒煙（不帶 `sdl_*`，ImGui 的相機收到一個 `Pass2D`、關窗請求照有沒有沒存的變更）。
- README：視窗的操作、專案檔、各平台第一次開啟（未簽章）。

## 打包

- 調查的結論：
  - release 工具的預設變體要 packageable，輸出放到 `build/target/toolchain/bin`。
  - 每個開打包的 configure 都要 `checks.json` 涵蓋 quick 與 release；`components` 要空著（列了 SDL 會被當成要帶 SDL3 執行期，但 SDL 是靜態連結）。
  - 組包與安裝後驗收不在 L1，在 `build-and-validate.yml` 的 toolchain 列。PR 加 `package` label 觸發（主會話 12-11 同意，宣告第 7.4 節第 7 點）。
- **授權告示**：
  - 使用者 12-11 選 A（`v8-arch-gyo2-1211-tools-t1b-license-notice-a`），設計寫在宣告第 7.5 節，主會話看過後才寫程式。
  - `build/cmake/GyoLicenses.cmake`：
    - `gyo_third_party_license` 把授權檔記在編進第三方程式碼的 target 上。
    - 打包時沿每個執行檔的連結閉包收集（私有、interface、ALIAS、generator expression 都算），每個產品寫一份 `share/gyo/products/<產品>/THIRD_PARTY_NOTICES.txt`，並登記進 manifest 的 `required_files`。Python 端沒改。
  - 修訂 3（使用者 12-11「授權檔不存在不直接失敗，報警告就好。我這個不是商業專案。」，`v8-arch-gyo2-1211-license-missing-warns`）：授權檔不在只報警告，照常 configure，告示缺那一筆。
  - 記錄的位置：
    - third_party 八個。stb_image、mikktspace、ufbx 放逐字的 `LICENSE.txt`；ufbx 的取自上游同一 commit。
    - imgui 四筆：Dear ImGui、內附的 stb、ProggyClean、BIZ UDPGothic。
    - SDL 三筆（SDL、hidapi、yuv2rgb）記在 `SDL3::SDL3-static`。
  - 實際的告示（macOS、`ci-macos-x64` preset、`-DGYO_TOOLS=audio_editor:gui`、packaging ON）有 12 筆，和連結行的靜態庫一一對得上（宣告第 7.5 節第 9 點第 6 項）。toolchain 包的 `required_files` 是 `bin/gyo_audio_editor` 加上告示。
  - 合成 fixture `cmake.LicenseNotice` 抓到一個錯：generator expression 裡的 `Fixture::C` 被 `:` 切開。
- toolchain 列與 L1 時間差：見下面「驗證」的 CI 一項。

## 審查

- 設計審查（Opus／high，general-purpose，只讀）：blocker 0、should 2、nit 7。
  - S1：專案檔的 `trim_end` 是 0 時，Dear ImGui 的 assert 讓編輯器 abort，審查者實際重現了 exit 134。
  - S2：開專案後訊息被蓋掉，而且剛開的專案就算「沒存」。
- 純粹 Code Review（Opus／high，照 12-09 的試行）：15 點。
- 處理見宣告第 7.4 節「審查的處理」的表。
  - 修了：S1、S2（＝純粹 1）、N2＋純粹 7、N4、N6、純粹 3、4、8。
  - 交 T2：N1＝純粹 6。
  - 不改，附理由：N3、N5、N7、純粹 2、5、9～14。
  - 本卡範圍外，回報主會話：純粹 15（Engine）。
  - 每個修正都先寫失敗的測試，或附突變。

## 驗證

- 本機（Intel macOS，`-DGYO_TOOLS=audio_editor -DBUILD_TESTING=ON`，預設變體 `gui`），審查修正之後：
  - doctest 43 案、9533 條全過；GUI 3 案過。
  - ctest 全部 317 個過，含 `gyo_audio_editor.cli`、`cmake.*` 13 條（新 `cmake.LicenseNotice`）。
  - `cli` 變體另建（`build/target/_build/audio-cli`），測試 2 個過。
- 實開：Mac 上開一個 WAV，跑 6 秒沒有錯誤輸出。執行檔沒有 app bundle，computer-use 截不到圖，畫面沒有用截圖確認。
- 移植的 master 測試抓到一個錯：`PreviewPlayer::Update` 每幀都把正在播的聲音停掉。改回 master 的語意（只重送被塞滿的佇列擋下的停止）。
- 突變（D184）：T1b 的全部 21 個（加上路徑改過的 `cli-read-failed`）21/21 killed（`build/audio-t1b-mutations.log`）。
  - 新增：審查修正 7 個、授權告示 6 個。
  - 依照 README「尋ねずに行い、事後に報告するもの」改過兩個：
    - `tools-audio-preview-keeps-previous`：原始碼多了兩行，把 find 換成新寫法。
    - `tools-audio-gui-close-not-asked`：關窗的寫法改了，把 find 換成新寫法。
  - `tools-license-private-links-skipped` 第一次跑是 wrong_failure：只走 interface 時一筆都收不到，先斷在 `[license-notice-written]`。是同一個錯，expect 放寬成兩者都接受。
- 合併 `origin/gyo2` 之後本機 ctest 318 個全過。
- CI（PR #487，head `29c843dba`）：
  - L1 run 48599353463 三平台都過。時間和 T1a 的基準（run 48322829065）比，用 job 的開始到結束：

    | 平台 | T1a | T1b | 差 |
    |---|---|---|---|
    | linux-x64 | 42m07s | 43m55s | +1m48s |
    | windows-x64 | 58m53s | 61m23s | +2m30s |
    | macos-arm64 | 50m52s | 47m08s | −3m44s |

    只有一次的量測，差在 ±4 分鐘以內，看不出登記 release 工具對 L1 的影響。L1 本來就不組包，所以這個結果符合預期。
  - repo 沒有 `package` label，PR 加不上。改用 `workflow_dispatch` 手動跑 package-trial（run 48599345603）：toolchain 列三平台的組包、包的檢查、安裝後驗收都過（linux 37m40s、windows 47m11s、macos 44m17s）。遊戲包 object_fps_pvp、object_connect 三平台也都過，加了告示沒有弄壞它們。

## 沒做／之後

- 交主會話登記〈後續小事〉：ProggyClean 的 MIT 全文不在上游樹裡（告示只收了上游的三行）；啟動報告的格式化在 Engine 側重複（純粹 15）。
- T2：相機的實體 id、視窗骨架與 Product 的組法（設計 N1＝純粹 6）。

- 對外發第一版前，每個平台在乾淨的機器實開一次（L2，第 6.1 節）。
- Windows 維持主控台子系統：雙擊時多開一個主控台視窗（第 7.4 節第 6 點）。
