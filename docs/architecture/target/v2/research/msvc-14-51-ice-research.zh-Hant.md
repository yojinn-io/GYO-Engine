<!-- batch: v2-msvc-14-51-ice-research -->
# Windows 本機 MSVC 14.51 建置 `CombinationTests.cpp` 時的 ICE：研究（`v8-research-msvc-ice`）

2026-12-08 新建。Owner：研究卡（GYO2 重建主會話開出；來源是批次表〈後續小事〉的「Windows 本機 MSVC 14.51 … ICE」一列）。作者 Opus 5.5／high。**只研究、不實作**：選哪個選項由使用者決定。

查證等級分三種。**CI log**：GitHub Actions 的 job log，存在主 checkout 的 `build/evidence/msvc-ice/`。**GYO 源碼**：本 worktree，`gyo2` `1b191dd5d`。**未確認**：只找到二手資料，或要在使用者的 Windows 上才能確認。

---

## 1. 結論

- CI 的 Windows L1 用的是 **MSVC 14.52.37025**（`cl` 19.52.37029.0），不是 14.51。`CombinationTests.cpp` 從加進來（11-22）到現在，CI 一次都沒有用 14.51 編過。所以「CI 綠」只說明 14.52 編得過，不說明 14.51 編得過。
- 錯誤位置「第 358 行」不是程式的某一句：這個檔只有 357 行（最後一個字元是第 357 行的換行），358 是檔尾。ICE 發生在編譯器處理到檔尾時，沒有指向任何一句測試。
- 14.51 有 x64 `/O2` 最佳化器（back end）ICE 的第三方回報；14.52 的修正清單也列了多則 14.51 的 ICE。沒有找到和這個檔完全對得上的回報。
- **推薦 D：把使用者 Windows 本機的 MSVC 更新到 14.52，和 CI 一致**。更新前後各跑一次本卡的探測腳本（第 5 節），確認是 14.51 的問題、14.52 沒有。不改測試（B）、先不向 Microsoft 回報（C）。
- **2026-12-08 使用者選 A（只記錄），後續再說**（HANDOFF `v8-arch-gyo2-msvc-ice-a`）。

## 2. 版本比較

| | CI 的 Windows L1 | 使用者的 Windows 本機 |
|---|---|---|
| MSVC 工具集 | 14.52.37025（`VCToolsVersion`） | 14.51（dev_log 只寫到這一層；build 號**未確認**） |
| `cl` 版本 | 19.52.37029.0（CMake 的 compiler identification） | **未確認** |
| Visual Studio | 18（Enterprise，`VisualStudioVersion: 18.0`），runner image `windows-2025-vs2026` 20261129.326.1 | **未確認** |
| 設定 | preset `ci-windows`：RelWithDebInfo（`/O2 /Ob1`），除錯資訊 `/Z7`（Embedded） | preset **未確認**；建置對象是 `all`。有測試 target 的 preset（`test`、`core`、`ci-*`）都繼承 `base` 的 RelWithDebInfo，所以大概也是 `/O2 /Ob1`；除錯資訊大概是 CMake 預設的 `/Zi`（**未確認**） |
| 這個檔的編譯旗標 | `/W4 /permissive- /bigobj`，`NOMINMAX`（`tests/common/state_machine/CMakeLists.txt`） | 同左 |

出處：

- CI：`gyo2` 上最近一次綠的 Cross-platform CI，run 47991975462，job `L1 / windows-x64` 147226477316（2026-12-08）。log 第 380 行 `VCToolsVersion: 14.52.37025`、第 812 行 `The CXX compiler identification is MSVC 19.52.37029.0`、第 2201 行 `CombinationTests.cpp.obj` 編譯成功、第 2906 行 `state_machine.combination ... Passed`。存檔：`build/evidence/msvc-ice/ci-l1-windows-x64-147226477316.log`。
- CI 的版本歷史：抽查 11-23、11-26、11-29、12-01、12-03、12-05 各一個綠的 run 的 Windows L1，`VCToolsVersion` 都是 14.52.37025。CI 用 `TheMrMilchmann/setup-msvc-dev`（`.github/actions/native-setup/action.yml:46-51`），沒有釘版本，用 runner image 預設的工具集。
- 檔案的歷史：`CombinationTests.cpp` 只有一個 commit，`d614a34ca`（2026-11-22）。
- 本機：`docs/dev_logs/2026_12_06_gyo2_d3d12_pipeline.zh-Hant.md:122`。D3D12 的 Windows 卡在使用者的 Windows 上跑，本機的 transcript 搜不到（`C1001`、`Internal Compiler Error` 只找到這一行 dev_log），所以確切的 build 號、ICE 訊息全文（含「compiler file」那一行）都沒有留下。

公開資料（**未確認**，第三方或官方部落格）：14.51 在 2026-05 GA，VS 2026 18.6 起是預設；14.52 是 LTS，2026-11-10 隨 VS 2026 18.12（Stable）與 LTSC 18.11 GA。

## 3. 成因推測

### 3.1 確定的

1. CI 沒用 14.51 編過這個檔（第 2 節）。CI 和本機至少差在編譯器的版本；除錯資訊的格式（`/Z7` 和大概的 `/Zi`）可能也不同。
2. 錯誤位置是檔尾（357 行的檔，報第 358 行）。
3. 這個檔用到的語言特性（GYO 源碼）：
   - 8 個 doctest `TEST_CASE`：每個都在檔案層級放一個靜態的註冊物件，由這個 TU 的動態初始化函式在執行時註冊。
   - 8 個不捕獲的 lambda，存進 `std::function`（`Setup::extra`、`WorldDescription::build`、`ReplaceRequest::extra`）。
   - 9 次 `Registrar::AddSystem<&F>`：函數指標當 NTTP，從 `F` 的參數推出 System 的存取（`K::Query`、`K::ResMut`、`K::MessageReader`／`Writer`、`K::SpawnWithId`）。
   - 5 個 designated initializer（`{.name = …}`）。
   - 沒有 coroutine、`if constexpr`、module、`operator<=>`。
4. 同一個 run 裡，Windows 的 14.52、Linux 的 GCC 14.2.0（job 147226477384）、macOS 的 AppleClang 17.0.0（job 147226477325）都編得過，`state_machine.combination` 也通過。

### 3.2 推測（未確認）

- **H1（較可能）：14.51 的最佳化器（back end，`c2.dll`）的缺陷**。back end 的 ICE 報的是它正在編的函式的位置。TU 的動態初始化函式（註冊 doctest 的測試）、在檔尾才產生的 template 實例，位置都可能落在檔尾。佐證：14.51.36231 有只在 Release 出現的 x64 最佳化器 ICE 的回報（`p2\main.cpp`）；14.52 的修正清單也有「x64、`/O2`、inline 後產生錯誤程式碼（19.51）」一則。
- **H2：14.51 的前端（`c1xx.dll`）在檔尾補做 template 實例化時的缺陷**。14.52 的修正清單有幾則前端 ICE（例如 CTAD＋designated initializer＋區域 lambda、巢狀 lambda），但都對不上這個檔的寫法。
- 怎麼分辨：ICE 訊息的「compiler file」那一行。路徑裡有 `p2\` 就是 back end（H1），`msc1.cpp` 就是前端（H2）。另外，`/Od` 編得過也指向 H1。第 5 節的探測腳本會收這些。
- `/Zi` 和 `/Z7` 的差別是不是原因：可能性低，但探測腳本會一起測。

## 4. 選項

| | 做什麼 | 代價 | 風險 | 適合的情況 |
|---|---|---|---|---|
| A | 不處理，只記下「本機 14.51 的問題」 | 0 | 本機的全量建置一直壞。Windows 是主戰場，之後每張 Windows 卡都要記得只建個別 target，或像 D3D12 卡一樣在 dev_log 裡再寫一次 | 使用者暫時不想動本機的 VS |
| B | 改寫那段測試繞開 ICE | 要在使用者的 Windows 上二分搜尋（錯誤指向檔尾，看不出是哪一句）；改完要照「改判定的檢證」確認判定沒變 | 為一個 14.52 已經沒有的編譯器缺陷改測試；換一個寫法下次可能又在別處踩到；和 AGENTS §2.2「修原因、不疊補丁」相反 | 14.52 也會 ICE（和 CI 矛盾，代表本機有別的差異） |
| C | 向 Microsoft 回報（Developer Community） | 要附預處理後的原始碼（`.i`，含 GYO 的程式，對外公開）。外部發文要先給使用者看、取得同意 | 14.52 已是 LTS；如果 14.52 沒問題，Microsoft 不太會再修 14.51，回報的價值低 | 14.52 也會 ICE |
| D | **把本機更新到 14.52**（VS 2026 18.12，或在 VS Installer 加裝 14.52 工具集），和 CI 一致 | 使用者的時間；要網路（在使用者方便的時候，不在實機場次中） | 低：CI 一直用 14.52 編這個檔並通過；驗收本來就以 CI 為主 | 預設 |
| D′ | 在 CMake 對這個檔、只在 MSVC 19.51 時改成 `/Od` | 小 | 把特定編譯器版本的繞法寫進建置；14.51 走了以後沒人回頭拿掉 | 不推薦 |

**推薦 D**。理由：

1. 問題只出現在比 CI 舊的工具集上；把本機對齊 CI，原因（版本差）就消失，不用動程式。
2. B 和 D′ 都是為了舊工具集改 repo，屬於繞開而不是修原因。
3. C 只有在 14.52 也壞時才有價值；那時探測腳本收到的資料（第 5 節）就是回報要的材料。

做法：

1. （可選，不用網路）現在就跑一次探測腳本，留下 14.51 的 ICE 訊息全文與分類（H1／H2）。
2. 使用者方便時更新到 14.52。
3. 在 14.52 的「x64 Native Tools Command Prompt」再跑一次探測腳本。14.51 若還裝在旁邊，腳本會順便用 14.51 再編一次做對照。
4. 結果：14.52 編得過 → 結案（A 的紀錄改成「已更新本機」）。14.52 也 ICE → 停下，帶著探測結果回來重判 B／C。

## 5. 探測腳本（Windows 上跑）

放在主 checkout 的 `build/msvc-ice/`（git 不追蹤，要自己複製到 Windows 的 checkout，例如 `D:\gyo-d3d12\build\msvc-ice\`）：

- `probe_msvc_ice.py`：探測本體。不用網路。
- `selftest_probe.py`：在 Mac／Linux 用假的 `cl.exe` 檢查探測本體。

### 5.1 使用者要做的

1. 在 Windows 的 repo 裡，已經用有測試的 preset（例如 `test`）configure 過（要有 `build\target\_build\<preset>\compile_commands.json`；D3D12 卡那次全量建置用的那個就可以）。
2. 開「x64 Native Tools Command Prompt for VS」（和平常建置一樣的環境），到 repo 的根目錄。
3. 執行：

   ```bat
   python build\msvc-ice\probe_msvc_ice.py
   ```

   build 目錄不在預設位置時加 `--build-dir <路徑>`。每次編譯的上限是 900 秒（`--timeout` 可改），全部約幾分鐘到十幾分鐘。
4. 把輸出目錄 `build\evidence\msvc-ice\<時間>\` 整個帶回來（`summary.md`、`summary.json`、每個變體一個 `.log`）。`CombinationTests.i`（預處理後的原始碼）留在本機就好，只有選 C 時才用。

### 5.2 腳本做什麼

從 `compile_commands.json` 讀出這個檔真正的編譯命令，用同一個命令只編這一個檔，並換成幾個變體：

| 變體 | 改了什麼 | 看什麼 |
|---|---|---|
| `base` | 不改（只把輸出導到證據目錄） | 能不能重現；ICE 的「compiler file」與行號 |
| `Od` | 關最佳化 | 編得過 → H1（最佳化器） |
| `Ob0` | 保留 `/O2`、關 inline | 和 inline 有沒有關係 |
| `Z7` | `/Zi` 換成 CI 用的 `/Z7` | 除錯資訊格式是不是原因 |
| `preprocess` | 只做 `/P` | 留下 `.i`，給 C 用 |
| `tool-<版本>` | 換成旁邊裝的其他工具集（含它的標頭） | 14.52（或其他版本）編不編得過 |

另外記下：`cl` 的版本字串、`VCToolsVersion`、裝了哪些工具集、`vswhere` 列出的 VS 版本、git HEAD、原始檔的行數。

### 5.3 交出前在 Mac 上跑過的檢查

`python3 -B build/msvc-ice/selftest_probe.py`：15 項全過（輸出在 `build/evidence/msvc-ice/selftest-mac.txt`）。假的 14.51 `cl.exe` 在 `/O2` 時印出 back end 的 C1001，假的 14.52 一律成功。檢查的項目：各變體的旗標改寫、輸出導向證據目錄、換工具集時標頭路徑跟著換、ICE 訊息的解析（compiler file、行號）、Windows 命令列的拆分（含空白的路徑、`\"`）、找不到 build 目錄時的提示。

Mac 上檢查不到的：真的 `cl.exe` 的輸出格式、`vswhere`、Windows 的環境變數。這幾項要在 Windows 上第一次跑時看 `summary.md` 確認。

## 6. 參考

- CI log（存檔）：`build/evidence/msvc-ice/ci-l1-windows-x64-147226477316.log`
- [MSVC Build Tools Version 14.52 Release Candidate Now Available](https://devblogs.microsoft.com/cppblog/msvc-build-tools-version-14-52-release-candidate-now-available/)（修正清單；本卡只取得全文的前段，後段由子代理摘要，各則的確切文字**未確認**）
- [MSVC Build Tools Version 14.51 Release Candidate Now Available](https://devblogs.microsoft.com/cppblog/msvc-build-tools-version-14-51-release-candidate-now-available/)
- [Ambiguous-Interactive/unity-helpers#374](https://github.com/Ambiguous-Interactive/unity-helpers/issues/374)：14.51.36231，x64 Release，C1001 在 `p2\main.cpp`；刪掉 14.51、退回 14.44 解決；沒有試 14.52
- [shader-slang/slang#14499](https://github.com/shader-slang/slang/issues/14499)：ARM64，14.52.37025 的 C1001（`/LTCG`），14.51.36231 那次通過。和本件的平台不同，只當「新版也有自己的 back end 缺陷」的提醒
- [Visual Studio 2026 release notes](https://learn.microsoft.com/visualstudio/releases/2026/release-notes)
