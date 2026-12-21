<!-- batch: 2026_12_05_gyo2_summary_exclude -->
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
- 原本空的 `HashValue(...){}` 224 個換掉（base `7810f8de6` 224 個；審查後 object_fps_pvp 三個沒有欄位、屬於模擬狀態的標記改回空的雜湊函式，見審查 4），標頭裡對應的宣告一起拿掉；原本寫在函式旁的理由（「派生值」「handle」等）搬到型別上的常數旁。`kInSummary` 在 Engine、Plugin、Product、測試共 233 處（審查對應後）：替換空函式的型別，加上 `KernelSettings`、`FromPeer`、`RelationshipTarget`（跟著來源）、審查時找到的 `UiText`、`NetConnectTarget`、`HeldView`，與 Kernel 測試的 5 個型別。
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

## 純粹 Code Review（Fable 5.2／high，範圍 `7810f8de6..8e108ed49`）

報告 11 項。處置：

| # | 指出 | 處置 |
|---|---|---|
| 1 高 | `Ui::UiText` 的空 `HashValue`（在 `UiRoot.hpp`）被刪了，型別（在 `UiText.hpp`）卻沒加宣告；有 world_ui 的 World 的 `Summary` 從 Ok 變成 `HashMissing` | **確認並修了**（轉換腳本只看同一個檔案；我用名字比對 221 個被刪的型別時，又被 object_connect 同名的 `UiText` 蓋過）。先寫會失敗的測試：`WorldUiTests`「ui_world: a World with the UI, and its render World, each has a summary」——修之前 `[ui-world-summary]` 失敗（`resource UiText`，本機確認過），`UiText` 加宣告後通過。逐一比對同名多處定義的型別，只漏了這一個。 |
| 2 高 | 三種狀態用兩套機制；「兩者皆無」只在執行期、有值、有人呼叫時才發現 | **不改，交主會話**：把「兩者皆無」變成編譯錯誤（A）或改成 opt-in（B）都會推翻使用者 11-20 的 (d)，E3 的 C 明確保留了 (d)。本批的證據交給主會話：新加的 `[pvp-summary-ok]`（object_fps_pvp 的 Client 與 Match 每個 World 的摘要都成功）第一次跑就找到 base 就沒有雜湊的 `Net::NetConnectTarget`（Sim World）與 `HeldView`（Frame World）——兩個都不是模擬狀態（連線的設定、Frame World 的畫面副本），加了宣告；object_connect 的遊戲 World 有 6 個 Resource 沒有雜湊（`Catalog`、`Playfield`、`FrameInput`、`MenuSelection`、`Session`、`RunResults`），其中 `Playfield` 等是遊戲狀態，照 (d) 由作者決定寫雜湊還是宣告，本批不改、列後續。三處都只是因為剛好有測試對那個 World 取摘要才看得到。 |
| 3 中高 | 宣告釘在型別上，World／Product 不能選；不是自己的型別寫不了 | **不改**：放在型別上是主會話判 A（`-433-c1-c2-shape` 題 2，比過 lightyear 的登記時 opt-in）。目前沒有要排除的第三方型別。 |
| 4 中高 | 一律把空 `HashValue` 換成排除，抹掉了沒有欄位的標記「有它本身是狀態」 | **修了**：object_fps_pvp 的 `Shootable`（JudgeShots 用它判定擊中）、`Interactable`（互動的目標）、`Sensor`（撿拾物的碰撞，隨物品增刪）在 Match 的玩法裡被查詢、增刪，是模擬狀態；對沒有欄位的型別，空的雜湊函式就是完整的雜湊（值不寫位元組，欄的格數與鍵照樣進摘要），不是「故意不比」。這三個改回空的雜湊函式（hidden friend，放在型別上）。其他沒有欄位的標記（net 的 `Placed`、`NotReceiving`，rollback 的 `KeepThroughRollback`，camera、render 的標記，`LeaveMatch` 訊息）是傳輸、回滾控制或畫面，照舊排除。Kernel 加案「DI-KS 27: a marker with no field is in the summary by which entities hold it」。DI-KS 27 寫明標記的作法。 |
| 5 中 | `RelationshipTarget<R>` 沒有跟著 `R` | **修了**：`RelationshipTarget<R>::kInSummary = !ExcludedFromSummary<R>`，它的 `HashValue` 只在 `R` 不排除時存在（和 `FromPeer<M>` 同一種作法）。新案「DI-KS 27: a relationship whose source is declared out of the summary is out of it with its target」，突變 `sx-relationship-target-in-summary`。 |
| 6 中 | 名字一正一反（`kInSummary`、`ExcludedFromSummary`），`!` 出現 5 次 | **不改**：常數照主會話給的暫名 `summary = false` 的意思取正向；concept 取 `static_assert` 與登記表要的那一面（「宣告了排除」）。拿掉 `ChildOf`／`Children` 的手寫之後，`!ExcludedFromSummary` 只剩 `TypeShape::Of`、`FromPeer`、`RelationshipTarget` 三處。 |
| 7 中 | 形狀資料三處重複；Kernel 自己的登記繞過 `static_assert`；相鄰 bool 的位置式初始化 | **修了**：`Registrar::Shape` 搬到 `Detail::TypeShape`（`Registrar` 留 `using Shape`），`RelationshipComponent` 收 `TypeShape`，`KernelSettings`、`ChildOf`、`Children` 都用 `TypeShape::Of<T>()`（經過 `static_assert`）；`ColumnInfo`、`ResourceInfo`、`TypeKeyCollisionProbe` 的 `Shape` 都改 designated initializer（`ColumnOf` 一處建欄的資訊）。`RegisterEvent` 收 `Shape` 但不讀 `inSummary`：事件不在 World 的狀態裡，照舊。 |
| 8 低中 | 約 25 個不再用的 `#include "engine/kernel/Hash.hpp"` | **修了**：本批改過、程式碼裡已不出現 `Hasher`／`HashValue`／`Hashable`／`ExcludedFromSummary` 的 25 個檔拿掉（本機建置通過；gcc、MSVC 交給 L1）。 |
| 9 低 | `Summary` 每次建三個索引、九個相似迴圈 | **不改**：`Summary` 只有測試與診斷呼叫；照種類分開寫，讀的人一眼看得到每一類雜湊什麼。 |
| 10 低 | `static_assert` 沒有編譯失敗樣本；排除的關係、標記沒有測試 | **修了**：`compile_fail/SummarySample.cpp`（`kernel.summary_compile_fail`；對照組＋元件、Resource、訊息、關係四個變體，各自以 `GYO_KERNEL_REJECT_SUMMARY_EXCLUDED_HASHED` 失敗，configure 時本機確認過）。`HashTests` 拿掉只斷言兩個 concept 的 `LeftOutButHashed`。關係與標記見 4、5。 |
| 11 低 | 刪函式後留下連續空行；`Hashable` 對可隱式轉型的型別意外為真 | **修了空行**（33 個檔，加上兩個 base 就有連續空行的檔裡新出現的三處）。隱式轉型是 `Hash.hpp` 既有的多載，不在本批。 |

### 這一段的改判定

| 測試 | 守的性質 | 緩的面 | 緊的面 | 緩掉的由誰守 |
|---|---|---|---|---|
| object_fps_pvp「client: it connects…」 | Client 與 Match 的每個 World 都有摘要 | — | 新 `[pvp-summary-ok]`（`SummaryErrors` 逐 World） | 突變 `pvp-held-view-in-summary` |
| `WorldUiTests` 新案 | 有 UI 的 World 與它的渲染 World 都有摘要 | — | `[ui-world-summary]` | 突變 `ui-text-in-summary` |
| `HashTests` 拿掉 `LeftOutButHashed` 與它的 `static_assert` | 「排除又有雜湊」是錯誤 | 執行檔裡不再有這個型別 | 改由編譯失敗樣本確認登記真的拒絕（原本只確認兩個 concept 同時成立） | `kernel.summary_compile_fail` 四個變體 |
| 突變 `sx-undeclared-left-out`、`sx-kernel-settings-in-summary` 的 `find` | 不變 | — | — | 只跟著 `TypeShape` 改字面 |

### 這一段的結果

- `8e108ed49` 的 L1（run 47445240073）：windows-x64、macos-arm64 綠；linux-x64 的測試全過（292、gpu 16、core 258），但 gcc-14 的 `-Wmissing-field-initializers` 把 `MessageInfo` 的 designated initializer（沒寫 `readers`、`writers`）當錯誤。補上兩欄。
- 本機 macOS x86_64：完整建置、0 個警告；configure 時 `kernel.summary_compile_fail` 對照組通過、四個變體都以自己的標記失敗；`ctest -L 'cpu|shader' -LE network` 292／292。
- 相關突變 15／15 killed。選法：`find` 落在這一段改動行（前後 3 行）內的、新加與 `find` 改過的，加上 `sx-excluded-*`。
  - kernel（11）：新 `sx-relationship-target-in-summary`；`find` 改過的 `sx-undeclared-left-out`、`sx-kernel-settings-in-summary`；`sx-excluded-column-hashed`、`-resource-hashed`、`-message-hashed`、`sx-excluded-counted`；相鄰的 `kr-hash-children-empty`、`kr-hash-children-unordered`、`krg-despawn-as-detach`、`krg-author-despawn-as-detach`。
  - 其他（4）：新 `ui-text-in-summary`（ui）、`pvp-held-view-in-summary`（object_fps_pvp）；相鄰的 `tf-hash-transform-drops-scale`、`pvp-stale-limit-zero`。
  - `sx-relationship-target-in-summary` 第一次是 `build_failed`：編譯失敗樣本的對照組裡有一行 `static_assert` 斷言關係的目標跟著來源，Kernel 標頭是 configure 的依賴，突變讓 configure 停下。那一行拿掉（同一件事由執行期的 `[ks-sx-relationship-follows]` 守），重跑 killed。
  - 改過檔案的 catalog 逐條確認 `find` 在現在的檔案裡正好出現一次。

## L1

- `01a540ce3`（審查對應後）：run 47457176483，linux-x64、windows-x64、macos-arm64 全綠。
- C1 的最後一版 `7810f8de6`：run 47435142117 全綠。

## merge gyo2（主會話 2026-12-05 要求：#418、#435、#431 合進 gyo2 後 #439 標 CONFLICTING）

fetch 後 merge `origin/gyo2`（`8ed5bf9c9`），一般推送，不 rebase。

- 衝突四檔：
  - `MeshRenderModule.hpp`：gyo2 改了 `kQueue3dPasses` 的註解，本批把它換成標籤 `Queue3dPassesSystem`。留標籤，用 gyo2 的新註解。
  - `Pipeline3d.hpp`：gyo2 加了三個空的 `HashValue`（`Extracted3dItems`、`RenderModelMeshes`、`Queued3dDraws`）。拿掉；前兩個本批已宣告，`Queued3dDraws`（gyo2 新加的型別）補宣告。
  - `Rules.cpp`：留 gyo2 新加的 `ParseStageList`、`ParseStage`，拿掉空的 `HashValue(ActiveRules)`（本批已宣告）。
  - object_fps_pvp 的 `mutations.json`：兩邊都在尾端追加。兩邊都留（本批的在前），id 不重複，格式不變。
- 沒有衝突、但要跟著本批改的（gyo2 新加的 effect_render，#418）：
  - 4 個空的 `HashValue` 換成宣告：`ExtractedEmitters`、`ParticleStore`（渲染 World 的 Resource）、`EffectRenderStatusLink`（指向程式的緩衝）、`ParticleEmitter`（作者的值）。
  - 排序目標改成標籤：`MeshRender::Queue3dPassesSystem{}`，與模組自己的 `SimulateParticlesSystem`、`QueueEffectsSystem`（只在模組內排序，放 `.cpp` 的匿名 namespace，同 C1 的作法）。
  - 兩個標頭不再用 `Hash.hpp`，拿掉 include。
- 改判定：`EffectsTests`「render: a particle emitter's defaults are Godot's CPUParticles3D's, +Y up; its value hashes nothing」改名為「… it is not in the World summary」。
  - 原本斷言兩個不同的值雜湊都是空的；現在 `ParticleEmitter` 宣告不進摘要、沒有雜湊函式，改成 `static_assert(ExcludedFromSummary && !Hashable)`。
  - 守的性質（作者的值不影響摘要與權威的 digest）由 DI-KS 27 的 `[ks-sx-registered-no-trace]`、`[ks-sx-values-no-trace]` 守。
  - 沒有突變指向這個案例。
- 合併後掃過全樹：空的 `HashValue` 只剩三個標記與 Kernel 測試的 `Mark`；所有 catalog 的 `find` 在 origin/gyo2 或本批出現一次的，現在都正好一次。
- 本機：完整建置、0 個警告；`ctest -L 'cpu|shader' -LE network` 293／293（gyo2 多一個）。
- 突變 5／5 killed：衝突檔與手改檔的改動行前後 3 行內沒有突變；跑了本批放進衝突 catalog 的 `pvp-held-view-in-summary`、`pvp-orders-unresolved`，與 effect_render 改過的檔裡的 `ef-own-time`、`ef-author-vertex-replaced`、`ef-alpha-unsorted`。

## 後續（不在本批）

- object_connect 的遊戲 World 有 6 個 Resource 沒有雜湊函式也沒宣告（`Catalog`、`Playfield`、`FrameInput`、`MenuSelection`、`Session`、`RunResults`），那個 World 的 `Summary` 回 `HashMissing`（base 就是這樣）：照 (d) 由 object_connect 的作者決定寫雜湊還是宣告，之後加 `[oc-summary-ok]`。
- 「沒宣告也沒雜湊」要不要改成登記時的編譯錯誤（審查 2；會推翻 (d)，交主會話與使用者）。
- world_inspection 的 snapshot 沒有寫 `inSummary`（資料格式；要不要加給主會話判）。
- System 與 sync point 同名時 System 先贏（C1 第二次審查 3，既有）。
