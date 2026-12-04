# 2026-12-05 型別宣告不進 World 摘要（`v8-arch-gyo2-summary-exclude`，C2）

Owner：「任務卡」寫死必填的修正（主會話 2026-12-05 開）。分支 `claude/gyo2-typed-order-targets`（PR C ＝ #439，開向 `gyo2`，draft；C1 之後）。作者 Opus 5.5／high。宣告：`required-assets-fix-declaration.zh-Hant.md`（#433，修訂 2）4.4 節 C2、第 6 節 C2 一列。

## 前提

1. 決定：E3 選 C（使用者 side chat「C，下一個」，HANDOFF `v8-arch-gyo2-required-fix-e3-summary-exclude`）；修訂 2 把「排除又寫雜湊函式」定成登記時 `static_assert`（`-required-fix-rev1-review`）；使用者本人在主會話核准修訂 2。
2. 形狀：主會話判 A（HANDOFF `v8-arch-gyo2-433-c1-c2-shape` 題 2）——宣告放在型別上，空的 `HashValue` 就地換成它，登記處 `static_assert(!(排除 && Hashable<T>))`，登記形狀不變。
3. C1 收完（`7810f8de6`）後照順序做。

## 做了什麼

### Kernel

- `Hash.hpp`：型別上的常數 `static constexpr bool kInSummary = false;` 宣告不進摘要；concept `ExcludedFromSummary<T>`（有 `T::kInSummary` 且為 false）。
- `Registry.hpp`：`Registrar::Shape` 多 `inSummary`；`Shape::Of<T>()` 做 `static_assert(!(ExcludedFromSummary<T> && Hashable<T>))`——元件、Resource、訊息的登記都經過它，所以三處一起擋。`ColumnInfo`、`ResourceInfo`、`MessageInfo` 多 `inSummary`（DI-KS 25：`FrozenRegistry` 列出每個型別在不在摘要裡）。`KernelSettings` 宣告 `kInSummary = false`。
- `Registry.cpp`：各登記點把 `shape.inSummary` 寫進 Info；`ChildOf`、`Children`、`KernelSettings` 這類 Kernel 自己登記的照它們的型別算。
- `World.cpp`：`Summary` 先收在摘要裡的欄、Resource、訊息緩衝，只對它們數個數、雜湊、查 `HashMissing`。`KernelSettings` 的特例（`r == data_->kernelSettings` 跳過、`size() - 1`）拿掉，改由它的宣告排除。摘要格式升到版本 5（見下）。

### 宣告的寫法（照命名規範：型別的性質用型別上的常數，和 `kName`、`kRelationship` 同一種）

- 宣告放在 class 的 public 區（放在 private 時 concept 看不到常數、會靜默當成沒宣告；15 個 class 搬到 `public:` 之後）。
- 包住別的型別的模板跟著它：net 的 `FromPeer<M>` 宣告 `kInSummary = !Kernel::ExcludedFromSummary<M>`，`HashValue` 只在 `Kernel::Hashable<M>` 時存在。
- 原本空的 `HashValue(...){}` 224 個全部換掉（base `7810f8de6` 224 個，現在 0 個），標頭裡對應的宣告一起拿掉；原本寫在函式旁的理由（「派生值」「handle」等）搬到型別上的常數旁。`kInSummary` 在 Engine、Plugin、Product、測試共 231 處：224 個替換＋`KernelSettings`＋`FromPeer`＋新測試的 5 個型別。
- 沒採的寫法：ADL 找的宣告函式（`ExcludeFromSummary(const T*)` 只宣告不定義）。本機 Apple clang 對只宣告、沒定義的函式出 51 個警告（gcc、MSVC 沒有實測），另有 4 處 `static_assert` 失敗，而且寫在型別外、和 `kName` 的作法不一致；系譜上 Bevy 的性質也是型別上的關聯常數（`Component::STORAGE_TYPE`、`Mutability`，`bevy_ecs/src/component/mod.rs:532`、`:540`）。

### 文件

- `kernel.zh-Hant.md`：DI-KS 27 加「宣告不進摘要」一段（版本 5、`KernelSettings` 不再是特例、排除又有函式是編譯錯誤、`FromPeer<M>` 跟著 `M`、守衛）；DI-KS 25 加 `inSummary`；DI-KS 10「版本 4 起」不含序號與游標（原文寫「版本 4」，現在是 5）；DI-KS 15 職責清單的摘要一句加「也可以宣告不進摘要」。
- 其他宣告（authority-rollback、kernel-summary-messages、mode-config、sdl 等）裡講空 `HashValue` 或 `KernelSettings` 排除的句子是當時的紀錄，不改。

## 摘要格式升到版本 5（和宣告不同的地方）

宣告 `:171`、`:389` 讀碼推論「排除的型別今天是空函式（雜湊不寫任何位元組），改成不呼叫，結果相同；以 J-32 golden 實測，結果不同才升」。實際：版本 4 對空函式的型別，**欄仍雜湊格數與每格的實體鍵、Resource 仍雜湊有無、訊息仍雜湊筆數**，種類數也算它們。照決定（宣告了的型別不進摘要），這些都不再雜湊，結果在 World 裡有排除型別的值時就不同（例：有 `GlobalTransform` 的 World），所以升版。

J-32 的 World 沒有排除的型別：把新程式的版本號暫時改回 4，得到原本的 golden `4:31a810e4…`（同樣的位元組只差版本號）；版本 5 的 golden 是 `5:17953e8e…`。也就是說，沒有排除型別的 World 只有版本號不同。

## 改判定（逐條）

| 測試／突變 | 守的性質 | 緩的面 | 緊的面 | 緩掉的由誰守 |
|---|---|---|---|---|
| `WorldTests` J-32 golden | 摘要的格式與內容固定 | 字串從 `4:31a810e4…` 換成 `5:17953e8e…` | — | 版本 4 的新程式重算出舊 golden（上一節）：只有版本號變；突變 `msg-summary-version-not-bumped`（改成 5→4，expect 鎖 `4:… == 5:17953e8e`） |
| `ConsistencyTests`「authority consistency: each item…」`[au-fp-c-mark]` | 權威 fingerprint 的 types 段收標記的型別 | 夾具原本標記 rollback 的 `RollbackInbox` | — | `RollbackInbox` 不是模擬狀態、宣告排除、沒有雜湊函式，照 DI-A 12 已不能標記（編譯錯誤）。改成登記一個普通的 Resource `Score` 再標記；斷言照舊（只有 types 段變）。突變 `au-fp-marks-dropped` 重跑 |
| 突變 `cm-hash-computed-nonempty`、`cm-hash-target-sizes-nonempty`（camera）、`tf-hash-global-nonempty`（transform） | 派生值與機器相關的值不進摘要 | 原本把空函式換成會寫值的函式；現在空函式不在了 | 改成把 `kInSummary = false` 那行換成會寫值的 hidden friend `HashValue`（＝「它在摘要裡」） | 原本殺它們的案例照舊 |
| kernel 突變的 `find` 跟著程式改：`msg-summary-next-seq-back`、`-record-seq-back`、`-cursors-back`、`ks-hash-summary-column-bytes`、`ks-summary-message-payload-dropped`、`-first-only`、`ks-s10-summary-unchecked`、`msg-registry-capacity-default` | 不變 | — | — | 只改 `find`／`replace` 的字面，突變的意思不變；全部重跑 |

## 新的守衛

- `HashTests.cpp`：
  - 「DI-KS 27: a type declared out of the summary leaves nothing in it; an undeclared one with no hash is still an Err」：宣告排除的元件與 Resource 有值時 `Summary` 成功；沒宣告、沒函式的元件照舊 `HashMissing`，錯誤只列它（`component Unhashed`）；`FrozenRegistry` 列出各型別的 `inSummary`。
  - 「DI-KS 27: a type declared out of the summary changes nothing in it: not its values, not that it is registered」：有沒有登記排除的型別、它的值怎麼變，摘要都一樣。
  - `static_assert`：`ExcludedFromSummary` 對 `kInSummary = false` 的型別（含 `KernelSettings`）成立、對 `= true` 與沒寫的不成立；宣告排除又有雜湊函式的型別兩個 concept 都成立（登記時才擋）。
- `MessageCursorTests.cpp`：「DI-KS 27: held records of a message type declared out of the summary leave nothing in it」。
- 突變（kernel catalog）：`sx-excluded-column-hashed`、`sx-excluded-resource-hashed`、`sx-excluded-message-hashed`（宣告了仍雜湊）、`sx-excluded-counted`（種類數算進排除的）、`sx-undeclared-left-out`（沒宣告也略過＝lightyear 的略過，沒採的 B）、`sx-kernel-settings-in-summary`。
- 「宣告排除又寫雜湊函式」是編譯錯誤：沒有執行期的測試能殺它，沒寫突變（突變會讓建置失敗、不是被測試殺）。

## 判定的結果

- 本機 macOS x86_64（Apple clang，preset `test`）：完整建置、0 個警告；`ctest -L 'cpu|shader' -LE network` 292／292。gcc-14、MSVC 交給 L1。
- 相關突變（D184）：36／36 killed。選法：`find` 落在改動行（前後 3 行）內的、catalog 裡新加或改過的，加上 `[au-fp-c-mark]` 的突變。
  - kernel（25）：新 `sx-` 6 條；`find` 改過的 `msg-summary-next-seq-back`、`-record-seq-back`、`-cursors-back`、`msg-summary-version-not-bumped`、`msg-registry-capacity-default`、`ks-hash-summary-column-bytes`、`ks-summary-message-payload-dropped`、`-first-only`、`ks-s10-summary-unchecked`；相鄰的 `hf-default-limit-nine`、`ks-s10-mark-in-summary`、`msg-capacity-zero-allowed`、`ks-hash-summary-resource-bytes`、`ks-hash-missing-not-reported`、`ks-hash-missing-without-value`、`ks-hash-missing-resource-unnamed`、`ks-summary-message-unhashed-unreported`、`krg-despawn-as-detach`、`krg-author-despawn-as-detach`。
  - 其他（11）：camera `cm-hash-computed-nonempty`、`cm-hash-target-sizes-nonempty`、`cm-hash-letterbox-empty`；transform `tf-hash-global-nonempty`、`tf-hash-transform-drops-scale`；object_fps_pvp `pvp-stale-limit-zero`、`pu-walls-include-ground`、`pvp-exp-solo-name-not-shown`；lighting `lt-exposure-default`；world_asset `aw-sample-view-copy-assign`；authority `au-fp-marks-dropped`。
  - 改過檔案的 catalog 逐條確認 `find` 在現在的檔案裡正好出現一次。

## 後續（不在本批）

- world_inspection 的 snapshot 沒有寫 `inSummary`（資料格式；要不要加給主會話判）。
- System 與 sync point 同名時 System 先贏（C1 第二次審查 3，既有）。
