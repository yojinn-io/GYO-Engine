<!-- batch: 2026_12_05_gyo2_boot_logo_unreadable -->
# 2026-12-05 boot_logo：作者的圖讀不到改成告知、只畫背景（`v8-arch-gyo2-boot-logo-unreadable`，B4）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-fix-engine`（PR B #436，開向 `gyo2`）。作者 Opus 5.5／high。宣告：`docs/architecture/target/v2/required-assets-fix-declaration.zh-Hant.md`（在 PR A #433 的分支上；第 4.3 節 M5、第 6 節 B4 一列）。

## 前提

1. 動工前核准：使用者在主會話說「#433 核准」（HANDOFF `v8-arch-gyo2-approve-433`），範圍含 B4 改 BL-5；side chat 選 A 時已含這一項（`v8-arch-gyo2-required-fix-bl5-preview`）。**BL-5 的最終文字在合併前核准**。
2. 上段：改 Design Invariant BL-5，並新增公開型別（`BootLogoPicture`、`PictureFailureCode`、`PictureFailure` 移到公開標頭）。
3. 順序：B2 → B3 → B5 → B4，本批是 PR B 的最後一批。

## 做了什麼

### 公開標頭（`BootLogoModule.hpp`）

- `PictureFailureCode`（BadPath／Unreadable／NotPng）、`ToString`（照舊回 BL-E1～BL-E3）、`PictureFailure = Base::Error<PictureFailureCode>` 從 `BootLogoModule.cpp` 的匿名 namespace 移到公開標頭，加 `static_assert(Base::CodedError<PictureFailure>)`。
- 新增 `BootLogoPicture`：`Configure` 一律放進 Product buffer（關掉時也放），`Failure()` 回傳 `const PictureFailure*`，圖畫得出來或關掉時是 null。形照 `sdl_audio` 的 `AudioOutput::Failure()`（`plugins/sdl_audio/include/plugins/sdl_audio/AudioOutput.hpp:91`）：建好之後不變、作者用 `std::as_const(product->Buffer()).Find<BootLogoPicture>()` 讀。

### `Configure`（`BootLogoModule.cpp`）

- 讀不到時不再 `setup.Report(...)` 與 `return`，改成把錯誤放進 `BootLogoPicture`，照常建 `BootLogoState`（圖是 null）。
- 不拿 Engine 的圖代替（照留）。

### 狀態與畫法（`BootLogoState`、`QueueBootLogo`）

- 原本 `BootLogoState` 用「圖是 null」表示關掉。讀不到時圖也是 null，但 Logo 要照常顯示，所以「開／關」和「有沒有圖」分開：建構子多一個 `on`，`Join` 看 `on_`。
- `QueueBootLogo`：沒有圖時不建貼圖、`PictureRect` 不算，pass 只有背景（`LogoPass` 的 picture 為 nullopt，原本「大小未知時只畫背景」的路徑）。
- 時間、閘門、淡出的程式不動：`Advance` 本來就不看圖。

## 本批自己判的

- **名字**：宣告寫「暫名 `BootLogoPicture::Failure()`」。照用：Product buffer 裡這個物件只回答「作者的圖」的事，和 `AudioOutput` 回答「輸出裝置」同一個層次。
- **關掉時也放 `BootLogoPicture`**：作者讀的時候不必先分「有沒有開」；`AudioOutput` 也是不論成敗都放。
- **碼的字串**：`ToString` 照舊回 `BL-E1`～`BL-E3`（宣告「碼仍是 BL-E1～E3」），不改成 enum 名。

## 系譜

- Godot：讀不到 boot splash 時記錄，改用預設的 splash（`godot/main/main.cpp:3994-4000`）。本批不換成 Engine 的圖，只畫背景，理由照 BL-5：「Engine 不拿自己的圖代替作者的」。
- Bevy：資源讀失敗不中斷（`bevy_asset/src/server/mod.rs:2114` `LoadState::Failed`），畫的時候跳過（`bevy_pbr/src/render/mesh.rs:4706`）。和本批「畫背景、圖跳過」一致（HANDOFF `-bl5-preview` 的對照）。

## 測試

- boot_logo 14／14（原本的「startup error」一案改寫，新增「without the author's picture …」一案）。
- 全量建置：沒有 error、沒有 warning。object_fps_pvp client 130（排除 `network*`，2 skipped）、object_connect runtime 23 全過（兩個產品都用 Engine 的圖，結果不變）。
- 新的「an author's picture that cannot be read is told …」：四種讀不到（BL-E2 檔案不在、BL-E3 不是 PNG、BL-E1 路徑出界、BL-E1 沒有 content root）都能建起 Product（[bl-unreadable-starts]），`Failure()` 的碼對（[bl-e1-path]、[bl-e1-root]、[bl-e2]、[bl-e3]），message 帶作者寫的路徑。
- 新的「without the author's picture the background stays its time …」：只有背景一個 draw、黑（[bl-unreadable-background]）；沒有建貼圖（[bl-unreadable-no-engine-picture]）；0.3 秒內不透明、再 0.1 秒是 80%（[bl-unreadable-time]）；淡完前遊戲不跑、淡完生成結束、遊戲開始（[bl-unreadable-gate]）。
- 「the author's picture and background replace the engine's」加一條：畫得出來時 `Failure()` 是 null（[bl-drawn-not-failed]）。

## 改判定（宣告第 6 節 B4）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `[bl-e1-path]`、`[bl-e1-root]`、`[bl-e2]`、`[bl-e3]`（原：`Product::Build` 失敗、報告含 `boot_logo BL-E…`） | 作者的圖讀不到要讓作者知道、不換成 Engine 的圖 | Product 不再起不來 | 改成：Product 起得來（`[bl-unreadable-starts]`）、`BootLogoPicture::Failure()` 帶對的碼、message 帶作者寫的路徑（四種都查，原本只查 BL-E2 的路徑） | 改後的案例；`bl-unreadable-stops`、`bl-unreadable-untold`、`bl-path-unchecked`、`bl-not-png-code` |
| 新增：讀不到時畫什麼、時間與閘門 | 不換成 Engine 的圖；Logo 期間還沒進入正式遊戲（BL-4） | — | 只畫背景（一個 draw、黑）、沒有貼圖；最短時間內不透明、之後淡出；淡完前遊戲不跑、淡完閘門放開 | 新案例；`bl-unreadable-engine-picture`、`bl-unreadable-off` |
| 新增：圖畫得出來時 `Failure()` 是 null（`[bl-drawn-not-failed]`） | 告知只在真的失敗時 | — | 新判定 | 改後的案例 |
| `[bl-once]`（不改案例） | 一個 Product 一次 | — | 原本 `Join` 的 Off 檢查沒有突變（圖淡完就放掉，再顯示不了，等價）；現在 Logo 沒有圖也會顯示，這個檢查變得有作用 | 新突變 `bl-once-again` |

## 突變

- 新增 5 個：`bl-unreadable-stops`（又變回啟動錯誤）、`bl-unreadable-untold`（不告知）、`bl-unreadable-engine-picture`（換成 Engine 的圖，宣告第 6 節 B4 指定的）、`bl-unreadable-off`（沒有圖就當關掉）、`bl-once-again`（`Join` 的 Off 檢查，見上表）。
- 清單描述加修訂 3 一句；`bl-unused-holds` 的 `find` 照新程式碼改寫，語意不變。
- 改了公開標頭、`Configure`、`BootLogoState`、`QueueBootLogo`，所以整份 boot_logo 清單重跑：第一次 26／29，`bl-path-unchecked`、`bl-not-png-code`、`bl-unreadable-untold` 三個 `wrong_failure`：測試裡的標籤是 `const char*`，doctest 的 `CHECK_MESSAGE` 把它印成 `1`，突變確實讓測試失敗，只是印不出標籤。標籤改成 `std::string` 後這三個重跑 3／3 killed，合計 29／29。

## 未跑／未確認

- L1 三平台：推送後看。
- BL-5 的最終文字在合併前給使用者看。
- 產品（object_fps_pvp、object_connect）都用 Engine 的圖，沒有讀 `BootLogoPicture`；用作者的圖的產品要不要記 log，是產品的事。
