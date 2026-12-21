<!-- batch: 2026_11_29_gyo2_tech_debt_mutations_warning -->
# 2026-11-29 技術負債兩件：突變的 find 對不上、`Render.cpp:225` 的初始化警告（`v8-arch-gyo2-tech-debt-mutations-warning`）

Owner：「任務卡」技術負債兩件（GYO2 重構主會話開）。分支 `claude/gyo2-tech-debt-mutations-warning`（開向 `gyo2`，base `2e4706b8`）。作者 Opus 5.5／high。

## 前提

使用者 2026-11-29 決定處理（HANDOFF `v8-arch-gyo2-tech-debt-mutations-warning`）：8 個突變的 find 對不上現在的程式，等於那些規則沒有突變保護；`Render.cpp:225` 的初始化警告查明並處理。

## 1. 突變的 find

### 原因（`git log -S` 查到的 commit）

8 個規則都還在，只是程式被改過，find 沒跟上：

| 突變 | 目錄 | 改走 find 的 commit | 現在的程式 |
|---|---|---|---|
| `or-runframe-no-gameinit` | orchestration | `d678ee81`（boot-logo，生成閘門） | `RunFrameSteps` 的遊戲初始化後面多了 `gateHeld_.store(...)` 一段 |
| `or-exch-init-after-in` | orchestration | `d678ee81` | 同上 |
| `or-exch-out-before-round` | orchestration | `d678ee81`、`d55f22ab` | `RunRound` 的判定改成多行（`CountHolding`＋閘門） |
| `or-exch-out-before-judgement` | orchestration | `d678ee81`、`d55f22ab` | 同上 |
| `wg-ends-while-held` | orchestration | `d678ee81` | 判定寫成 `if (!after->held && !gateHeld_.load(...))` |
| `ur-disable-not-default-allowed` | orchestration | `ac1162f6`（boot-logo，`default follow`） | `if(NOT default_on AND NOT default_follow)` |
| `ci-plan-no-notice` | `tests/common/ci/r0b3_mutations.json` | `7e08a7e5`（big-map 審查） | notice 文字改成 `No release tool is selected` |
| `au-fp-skip-condition-taken` | authority | `517d52a8`（mode-config） | `condition.Name()` 改成 `condition.Identity()` |

做法：find／replace 改成對上現在的程式，打掉的還是同一條規則（「移到哪」「拿掉哪個條件」都和原來一樣）。每個的 `what` 後面加一句「find/replace updated ... by v8-arch-gyo2-tech-debt-mutations-warning」。

### 掃描其他目錄

所有突變目錄（`git ls-files '*.json'` 裡有 `mutants` 的）逐個檢查 find 在檔案裡是不是剛好出現一次。上面 8 個以外只有一個對不上：

- `ur-select-dep-unchecked`（orchestration）：find 出現 2 次。同一個原因（`ac1162f6` 的 `default follow` 選擇多了一段同樣的 `if(NOT dep_library_only AND NOT dep IN_LIST selected)`），所以一起修：find 多帶下一行的 `message(FATAL_ERROR ... depends on`，只對上最後那道檢查。重跑時是 `wrong_failure`：`UnitRegistryTests.cmake` 在第一個失敗的案例就停，`ac1162f6` 在 `disable_needed` 前面加了 `follow_listed_without_dependency`，它在同一道檢查失敗。expect 改成這個案例。
- `tests/common/authority_scan/mutations.json` 的 18 個：路徑是相對它自己的目錄（它有自己的 `run_mutations.py`），照那個目錄算全部對得上，不是 stale。

### 結果（本機 macOS Intel，`2e4706b8` 加本批改動）

- orchestration 7 個（含 `ur-select-dep-unchecked` 修 expect 前）：6/7 killed、`ur-select-dep-unchecked` wrong_failure；修 expect 後 1/1 killed。
- authority `au-fp-skip-condition-taken`：1/1 killed。
- r0b3 `ci-plan-no-notice`：1/1 killed。

輸出在主 checkout 的 `build/evidence/tech-debt-mutations-warning/`（`mut-orchestration.log`、`mut-ur-select.log`、`mut-authority.log`、`mut-ci.log`）。

## 2. `Render.cpp:225` 的初始化警告

重現（本機 AppleClang，`cmake --preset test`，`build-before.log`）：

```
engine/modules/render/src/Render.cpp:225:44: warning: missing field 'size' initializer [-Wmissing-field-initializers]
  225 |     targets_.push_back(TargetState{id.value});
```

- 原因：`RenderTextures::TargetState`（`RenderTextures.hpp`）的 `size`、`applied` 是沒有預設成員初始化的 `std::optional<TargetSize>`；其他欄位都有 `= 0`／`= false`。Clang 對省略、而且沒有預設成員初始化的欄位發這個警告。
- 風險：沒有。aggregate 初始化省略的欄位由空的初始化子初始化，`std::optional` 得到 `nullopt`，沒有未初始化的值。
- 修法：兩個欄位寫成 `std::optional<TargetSize> size{};`、`applied{};`，和其他欄位一樣都有寫出的預設值；沒加 pragma。CI 警告卡（`v8-arch-gyo2-ci-warnings`）在其他 Engine aggregate 也補 `{}`，兩邊一致；分工是那張卡不碰 `RenderTextures.hpp`／`Render.cpp`，這張卡不碰 `Compose.cpp`。
- 同一次建置的其他警告（`Gateway.cpp`、`Screens.cpp`、測試檔的 `-Wmissing-field-initializers`、`NativeFileSystem.cpp` 的 `-Wswitch` 等）屬於 CI 警告卡，這張卡不改。

## 驗證

本機 macOS Intel（AppleClang），`cmake --preset test`，證據在主 checkout 的 `build/evidence/tech-debt-mutations-warning/`：

- 修前全量建置：`build-before.log`（exit 0；`Render.cpp:225` 的警告在第 994 行）。
- 修後增量建置：`build-after.log`（exit 0；`Render.cpp` 重新編譯、沒有警告。剩下的 3 個警告在 `tests/object_fps_pvp/client/ClientTests.cpp`，屬於 CI 警告卡）。
- `ctest -L 'cpu|shader' -j 6`：270/270 通過（`ctest.log`）。這個建置樹裡 `shader` 標籤沒有測試，shader 測試在 `host-tools`：`ctest --test-dir .../host-tools -C Release -L shader` 3/3 通過（`ctest-shader.log`）。
- 突變：見第 1 節「結果」。L1 由 PR 手動 dispatch。
