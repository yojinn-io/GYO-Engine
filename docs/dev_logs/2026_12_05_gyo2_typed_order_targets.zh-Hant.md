<!-- batch: 2026_12_05_gyo2_typed_order_targets -->
# 2026-12-05 排序目標改成型別標籤（`v8-arch-gyo2-typed-order-targets`，C1）

Owner：「任務卡」寫死必填的修正（主會話 2026-12-05 開）。分支 `claude/gyo2-typed-order-targets`（PR C ＝ #439，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：`required-assets-fix-declaration.zh-Hant.md`（#433，修訂 2）4.4 節 C1、第 6 節 C1 三列。

## 前提

1. 動工前核准：使用者在主會話核准修訂 2（HANDOFF `v8-arch-gyo2-433-c1-c2-shape`，主會話判 A）：「C1：輸入型別帶 `static constexpr std::string_view name`。`net.Input<T>()` 不再收名字字串，`PeerInput:`、`ApplyInput:` 都在編譯期從它組出來。19 個呼叫點一起改；Kernel 的 `Component<T>({.name})` 不動。」
2. 分支從 gyo2 `2a4189062` 開。PR A（#433 的實作）、PR B（#436）還沒合併；本批和它們有重疊的檔案（見「合併時」）。

## 做了什麼

### Kernel

- `Declarations.hpp`：新 concept `OrderLabel`（class 型別、有 `kName` 可轉成 `std::string_view`）與值型別 `OrderTarget`（只能從標籤建構，存名字；`Name()`、`==`）。`SetOptions::before`／`after` 改成 `std::vector<OrderTarget>`。
- `Registry.hpp`：`Mount::before`／`after`／`sets` 改成 `std::vector<OrderTarget>`。新 `OrderRelation{Before, After, InSet}`、`UnresolvedOrder{schedule, subject, relation, target}`、`FrozenRegistry::UnresolvedOrders()`（`std::span`；順序：schedule 照登記順序，schedule 內先 System〔照 registrationSeq〕後 set〔照登記順序〕，每個主體內照它寫的順序）。
- `Scheduler.cpp`（`DeclaredEdges`）：
  - 宣告過的 set 一律先放進 `setMembers_`（空 set 也是已知的名字）。
  - before／after 指向這個 schedule 沒有的 System 或 set：不加邊、不報錯，記一筆 `UnresolvedOrder`。
  - `sets` 寫了這個 schedule 沒宣告的 set：同上（`InSet`；原本也是 D-E4）。只有宣告過的 set 是 set：加入沒宣告的 set 不產生成員，所以排在那個名字前後的排序也列進清單（原本 D-E4 擋在前面，沒有這個問題；不擋之後若照舊收成員，「加入」列為未解析、「排在它後面」卻有邊，兩邊不一致）。
  - E1：指向宣告過的空 set，不加邊、不列入清單（同 Bevy 在沒有成員時沒有邊；遞移不保留，宣告 4.3）。
- `Registry.cpp`：`StartupCode::DE4` 與它的訊息拿掉（`KernelError.hpp` 的列舉值跟著拿掉，DE5 起的數值往前一位；列舉值不進任何 fingerprint 或檔案，文字形式才是（`KernelError.hpp` 的註解））。`PlanStage` 開頭與失敗時清空清單（重新登記一輪不留上一輪的）。
- `Executor.cpp`、`World.cpp`、`Registry.cpp` 的 set 條件迴圈改讀 `OrderTarget::Name()`。

### 標籤的寫法（照命名規範與 kernel spec `:228`「名字是顯式常數」）

- 形狀：`struct XxxSystem final { static constexpr std::string_view kName = "Xxx"; };`（System）、`struct XxxSet final { … };`（set）。目標 System 登記時用 `std::string(XxxSystem::kName)`，名字只有一份。
- 公開的標籤只放在真的被別的 Module／Product 排序的地方；只在自己的 Module 內排序的放 `.cpp` 的匿名 namespace 或 `private`。
- Engine：camera（`UpdateSet`）、camera_render（`ComposeCameraPassesSystem`）、input（`InputSet`）、transform（`PropagateSet`）、visibility（`CheckSet`）、window（`WindowSet`）、world_timeline（`TimelineSet`、`AdvanceTimelinesSystem`）、world_ui（`UiSet`）、rollback（`RunRollbackSystem`）；私用：camera 的 `UpdateCamerasSystem`、camera_render 的 `ExtractCamerasSystem`、mesh_render 的 `Queue3dPassesSystem`、world_ui 的 `MapUiInputSystem`、net 的 `ReceiveNetSystem`／`SendNetSystem`／`SendInputsSystem`、boot_logo 的 `BootLogoTargetHereSystem`。
- Plugin：sdl_gpu 的 `GPUSubmitSystem`（公開，Product 排在它前面）；sdl_window 的 `Writer` 收 `Kernel::OrderTarget`。
- Product：object_fps_pvp、object_connect 被排序的 System 都有標籤（公開的放在宣告那個 System 的標頭，只在一個檔案內用的放匿名 namespace）。名字字串一字不改（`object_fps_pvp.` 前綴照舊），`FrozenRegistry` 與 Snapshot 裡看到的名字不變。

### net 的輸入（主會話判 A 的 C1）

- 輸入型別帶 `static constexpr std::string_view kName`（`PlayerInput::kName = "PlayerInput"`，測試的 `Move`、`Push` 同）。
- `NetEntry::Input<T>(InputOptions<T> = {})` 不再收名字字串。`PeerInput:`＋`T::kName` 與 `ApplyInput:`＋`T::kName` 由 `Detail::PrefixedName<Prefix, T>` 在編譯期組成；`ApplyInputSystem<T>` 是排序用的標籤（Client 用 `N::ApplyInputSystem<world::PlayerInput>{}` 排在它前面）。
- `Component<T>({.name})` 不動（主會話原話）。

### 測試的輔助

- `tests/common/support/OrderName.hpp`（新）：`OrderName<"X">{}` 從字面值做一個標籤，**只給測試用**——測試大量用一次性的名字，逐一寫 struct 只增加雜訊。Engine、Plugin、Product 不用它（一個字串字面值就能當目標，等於把拼錯擋在編譯期的意義拿掉）。
- `KernelTestSupport` 加 `Unresolved(registry)`／`Unresolved(built)`，把清單轉成「schedule: subject before|after|in target」字串，方便斷言。
- 同一個檔還有 `NumberedOrderName<"System", N>`（前綴＋十進位數字，編譯期組成），給一排編號 System 的測試（`FinishRecord`、`TraceBudget`）；它們原本在執行期組名字字串。
- 約 80 個測試檔的字串目標用腳本換成 `OrderName<"…">{}`，判定不動。

### 文件

- `docs/architecture/target/kernel.zh-Hant.md`：DI-KS 15 啟動錯誤清單拿掉 D-E4（註明推翻與出處）；DI-KS 25 `FrozenRegistry` 多 `UnresolvedOrders()`。
- `docs/architecture/plans/kernel/spec.zh-Hant.md`：決定表第 4 列與 `:552` 標「已推翻（C1）」，原文留著。
- `kernel-subtract-structure-declaration.zh-Hant.md` 規則 7 的註：`RemoveSystem` 拿掉的 System 被別人排序時，那條排序列進清單（不再是 D-E4）。
- `system-contract-page.zh-Hant.md` §4 與 RemoveSystem 一行同上。
- camera、input、timeline、transform、ui、window 的文件：常數名改成標籤名。

## 改判定（宣告第 6 節 C1 三列，逐條）

| 測試 | 守的性質 | 緩的面 | 緊的面 | 緩掉的由誰守 |
|---|---|---|---|---|
| `RegistryTests` DI-KS 15（啟動錯誤清單） | 啟動錯誤的種類是封閉清單 | 清單少 D-E4 | — | 拼錯：編譯錯誤（`OrderTarget` 只能從 `OrderLabel` 建構）；目標不在：下面新案例 |
| `SchedulerTests` 原「J-24: D-E4…」 | 排序只在兩端都在時成立 | 目標不在不再是啟動錯誤 | 新案「J-24: an order whose target the schedule does not have makes no edge and is listed, not an error」：啟動成功、沒有那條邊、清單正好列出它（主體、before／after／in、目標名）；加入沒宣告的 set 與排在它後面的都列出、沒有邊 | 本案＋突變 `c1-missing-target-resolved`、`c1-unresolved-not-listed`、`c1-set-membership-unlisted`、`c1-undeclared-set-has-members` |
| `SchedulerTests` 「several errors」 | 一次回報所有錯誤（不在第一個停） | 原本用 D-E4 湊一個錯誤 | 改用 ReadA 在 Present、排在 WriteA 前（D-E5），斷言 DE3、DE5、DE7、DE19 都在、`>= 4` | 突變 `rs-j24-stop-at-first`（改 expect DE5） |
| `CoverageTests` 兩案 | 同一 schedule 的多種錯誤都回報 | 原本其中一個是 D-E4 | 改成「逆 stage 順序＋排序循環都回報」「目標不在＋逆 stage 順序：只回報後者」 | 同上 |
| `RegistrationRoundTests` DI-KS 26（RemoveSystem） | 拿掉被排序的 System 時，引用者看得到 | 原本是 D-E4 啟動錯誤 | 拿掉後 Version 2、清單正好是 {AfterNew after NewSystem, AfterNew after NeverThere} | 突變 `ks-s2-tombstone-planned`、`c1-unresolved-not-cleared` |
| 新案：排序指向宣告過的空 set（E1） | 宣告過的名字是名字 | 不加邊、不報錯 | 不進清單（同一案鎖住） | 突變 `c1-empty-set-unknown` |
| `CameraTests`、`TransformTests` 的 D-E4 守衛（註解） | CM-1、TF-1：set 之後的 System 讀到這一幀的值 | 不再靠啟動錯誤殺 | 由行為案例殺 | 突變 `cm-update-set-missing`、`tf-set-membership-missing`、`tf-default-stage-last` 重跑（見下） |

## 判定的結果

- 本機 macOS x86_64（Apple clang，preset `test`）：完整建置；`ctest -L 'cpu|shader' -LE network` 292／292。gcc-14、MSVC 交給 L1。
- 相關突變（D184）：35／35 killed。選法：catalog 裡新的、改過的、`find` 落在改動行附近的，加上宣告第 6 節點名的 camera、transform 三條。
  - kernel（18）：`c1-missing-target-resolved`、`c1-unresolved-not-listed`、`c1-empty-set-unknown`、`c1-unresolved-not-cleared`、`c1-set-membership-unlisted`、`c1-undeclared-set-has-members`（新 6）；`rs-j24-stop-at-first`、`rs-fix-b2-stop-after-declared-edges`、`rs-adv-set-order-dropped`、`rs-adv-set-conditions-dropped`、`we-j29-condition-cached`、`we-j29-set-once`、`ks-diks15-code-without-text`、`ks-s2-ties-not-cleared`、`ks-s2-orders-not-cleared`、`ks-s2-plans-not-cleared`、`ks-s2-tombstone-planned`、`ks-s3-declared-edge-as-stage`。
  - 其他（17）：`cm-camera-no-target`、`cm-update-set-missing`、`tf-sync-not-mounted`、`tf-restore-hook-missing`、`tf-set-membership-missing`、`tf-default-stage-last`、`in-set-missing`、`sw-writer-unordered`、`ui-pass-before-compose-dropped`、`au-fp-set-conditions-dropped`、`nt-clock-not-tick-writer`、`wr-sizes-after-update`、`wtl-after-propagate`、`pvp-door-state-not-replicated`、`pvp-client-removes-stack`、`ks-leave-after-seat`、`sv-refusal-sent-as-text`。
  - 改了 catalog 的兩條：`in-set-missing` 原本 expect 啟動錯誤，現在由行為案例 `[in-press-same-frame]` 殺（宣告第 6 節：不改回啟動錯誤）；`rs-fix-b2-stop-after-declared-edges` 的 `cases` 指向改名前的案名，第一次跑 0 案而 survived，改指新案名後 killed。
  - `c1-empty-set-unknown` 的 `find` 改到 `Exists`（「空 set 不算存在」），因為宣告過的 set 先放進 `setMembers_` 之後，那一行是所有 set 的成員的來源，拿掉它不只影響空 set。

## 和宣告不同的地方

1. **名字常數叫 `kName`，不叫 `name`**（宣告 4.4 的例子與主會話原話用 `name`）：Engine 現有的型別名字常數都是 `kName`（N15、`TimelineKind::kName`、`kTypeName`），照命名規範一致。
2. **寫法是 `mount.after = {Camera::UpdateSet{}}`，不是 `mount.After<…>()`**：`Mount` 與 `SetOptions` 照舊是 aggregate，只把元素型別換成 `OrderTarget`（只能從標籤建構）。拼錯照樣是編譯錯誤，`AddSystem` 的形狀與 designated initializer 的寫法不變，改動只在目標那一格。
3. **System 標籤帶 `System` 後綴**：System 本身是函式，同名的 struct 會和函式名衝突。
4. **`sets` 寫了沒宣告的 set 也列進清單**（宣告 4.4 只寫 before／after）：原本也是 D-E4，同一條規則；而且沒宣告的 set 不收成員（見上）。
5. **測試專用的 `OrderName<"…">`**：見上；不給 Engine／Product。

## 純粹 Code Review（Fable 5.2／high，範圍 `2a4189062..9afd11663`）

報告 8 項。處置：

| # | 指出 | 處置 |
|---|---|---|
| 1 高 | 拿掉 D-E4 後，標籤擋不住的錯（schedule 不同、對象改名或移除）都靜默；清單沒有讀者；測試用字串指向 Engine 的 System | **修了三件**：(a) object_fps_pvp 的 Client 測試斷言 Client 與 Match 每個 World 的清單為空（`[pvp-orders-resolved]`，突變 `pvp-orders-unresolved`：window Module 不宣告 `WindowSet`）；object_connect 的 runtime 測試同樣斷言（`[oc-orders-resolved]`；object_connect 沒有突變 catalog，沒加突變）。(b) `PipelineWorldTests` 改用公開的 `MeshRender::Queue3dPassesSystem`、`SpriteRender::Queue2dPassesSystem`（兩個標籤搬進 Module 的標頭），`StrategyTests` 改用 `Rollback::RunRollbackSystem`。(c) **不改**：「目標不在＝不是錯誤」是使用者的決定（宣告 4.4），Bevy 也一樣——`.after()` 指向不存在的 set 或 System 只是一個空的 set 節點，`ScheduleBuildSettings` 只有 ambiguity 與 hierarchy 的等級，沒有「目標不在」的等級（`bevy/crates/bevy_ecs/src/schedule/schedule.rs:1891-1903`、`error.rs:24-74`）。審查說呼叫端用條件避開未解析是矛盾——不是：沒有那個 System 的設定就不寫那條排序，清單在正常設定下才會是空的，斷言它為空才有意義。world_inspection 的 snapshot 要不要寫進清單，問主會話（資料格式）。 |
| 2 高 | 只有編譯期標籤能當目標，執行期組名的 System（`Timeline:<name>` 等）不能被排序 | 現在沒有排序指向它們。Bevy 的作法是標籤可以帶值（`SystemSet` 是有欄位的型別）。問主會話要不要在本批做。 |
| 3 中 | System、set、sync point 共用一個名字空間；`Mount::sets` 收得下 System 標籤；`Visibility::CheckSet` 與 System 同名 `"CheckVisibility"` | 同名是既有問題（gyo2 `2a4189062` 的 `kCheckSet` 就叫 `"CheckVisibility"`）。分種類的標籤（Bevy 對 System 的 type set 做 `in_set` 會 panic）問主會話。 |
| 4 中 | `Input<T>` 要求 `T::kName`，和 `Replicate<T>("…")` 不一致；沒有 `requires` | 侵入式的 `kName` 是主會話判 A，不改。加了 concept `NamedInput`（`Input<T>`、`ApplyInputSystem<T>` 都受它約束）。`PeerInput:` 的名字只拿來登記，改回執行期接字串；`PrefixedName` 只留給 `ApplyInputSystem`（它是標籤）。 |
| 5 中 | 67 個標籤 struct、60 處 `std::string(X::kName)`；一個 System 三種寫法 | 「標籤當登記的唯一來源」是登記形狀的改動，和 3 一起問。 |
| 6 低 | set 條件在三處各自線性掃 | 既有結構，列後續。 |
| 7 低 | `DeclaredEdges` 兩個幾乎相同的 lambda、`Exists` 之後再 `Resolve`、`Unresolved` 是形容詞 | **修了**：`Resolve` 回 `std::optional`（沒有這個名字＝nullopt），`OrderAgainst` 一個成員函式給 System 與 set 共用，`RecordUnresolved`。突變 `c1-missing-target-resolved`、`c1-empty-set-unknown`、`ks-s9-set-before-dropped`、`c1-set-membership-unlisted` 的 `find` 跟著改。 |
| 8 低 | concept 不要求常數；沒有編譯期閘的測試；enum 位移；net include rollback | **修了前兩件**：`OrderLabel` 要求 `kName` 是常數（長度能當模板引數），`SchedulerTests` 加 `static_assert`（字串、`const char*`、`string_view` 都建不出 `OrderTarget`；`static inline std::string kName` 不算標籤）。enum：值不進任何 fingerprint 或檔案，只比文字。net → rollback 的依賴在 gyo2 `2a4189062` 就有（`NetModule.cpp:15-16` include rollback 的標頭），不是新的。 |

審查對應後重跑：完整建置；`ctest -L 'cpu|shader' -LE network` 292／292；改到的與新的突變 25／25 killed（kernel 16、net 1、object_fps_pvp 3、camera 1、transform 2、window_input 2）。`pvp-orders-unresolved` 第一次跑 survived：`cases` 寫了完整案名，案名裡的逗號被 doctest 的 `-tc` 當成分隔，0 案；改成 `client: it connects*` 後 killed。

## 主會話對審查問題的判斷（HANDOFF `v8-arch-gyo2-433-c1-review-q`）

- **Q1 → A，本批做**：set 的標籤帶 set 的標記，`Mount::sets` 只收 set 的標籤；before／after 兩種都收，按種類查。
  - Kernel：`struct SetLabel {}`；`concept SetLabelType`（`OrderLabel` 且繼承 `SetLabel`）；`OrderTarget` 記下種類（`IsSet()`）；新的 `SetTarget` 只能從 set 的標籤建構，`Mount::sets` 是 `std::vector<SetTarget>`（把 System 的標籤寫進 `sets` 是編譯錯誤）。
  - 解析（`Scheduler::Resolve`）：set 的標籤只找宣告過的 set 的成員；其他標籤先找 System，再找不是 stage 名的 sync point；找不到＝未解析。原本一個名字依序找 System、set、sync point，同名的 set 與 System 會互吃。
  - Engine 的七個 set 標籤改繼承 `Kernel::SetLabel`：`Camera::UpdateSet`、`Input::InputSet`、`Transform::PropagateSet`、`Visibility::CheckSet`、`Window::WindowSet`、`WorldTimeline::TimelineSet`、`WorldUi::UiSet`。名字字串不變。
  - 先寫會失敗的測試再修（AGENTS §2.5）：`VisibilityTests`「visibility: a System ordered after CheckSet runs after every member of the set」——`CheckSet` 與 System `CheckVisibility` 同名，修之前排在 `CheckSet` 後面的 System 只排在那個 System 後面，`[vis-after-set-every-member]` 失敗（本機確認過）；修之後通過。
  - Kernel 案「J-24: an order to a set label is to the set's members, not to a System of the same name」三向鎖住：set 標籤找成員、不找同名 System；System 標籤找 System、不找同名 set。
  - `UnresolvedOrder` 加 `subjectIsSet`、`targetIsSet`（主體是不是 set、目標是不是 set 的標籤），測試在 J-24 清單案（`[ks-c1-unresolved-kinds]`）。
  - Bevy 行號照主會話核對改正：System 的 type set 不能 `in_set`／不能被設定，`bevy_ecs/src/schedule/config.rs:71-74`、`:615-618`（我原本引的行號不對）。
- **Q2 → 列後續**：帶值的標籤（執行期組名的 System 被排序）是加法，等有需要時加。
- **Q3 → 加**：world_inspection 的 registry 快照新增 `unresolved_order` section（`schedule`；主體是 System 時 `system`＝seq、是 set 時 `set`＝名字；`relation` 為 `before`／`after`／`in`；`name`；`target_set`），`set_order`、`mount_order` 加 `target_set` 欄。
  - **資料格式只追加**：沒有改名、沒有拿掉、順序只在 `tie_break` 之後多一個 section。`contract` 不升，仍是 1：Module 外沒有讀者（`git grep` 只找到 world_inspection 自己與它的測試）。`world-inspection.zh-Hant.md` 的表與 WI-6 寫明。
  - 「目標不在＝不是錯誤」照使用者的決定不改（主會話確認）。

### 這一段的改判定

| 測試 | 守的性質 | 緩的面 | 緊的面 | 緩掉的由誰守 |
|---|---|---|---|---|
| `InspectTests`「a set, its order and its conditions carry their schedule」 | set 的排序帶 schedule | `set_order` 由 1 筆變 2 筆（測試登記多了 `Other/Late before NeverDeclared`，為了給 `unresolved_order` 一個主體是 set 的例子） | 兩筆逐欄斷言，含 `target_set`（`[wi-target-set]`） | 本案＋突變 `wi-order-target-kind-dropped` |
| `InspectTests` 的 golden（WI-4，`golden_registry.txt`） | 各平台的快照相同 | golden 照實際輸出重產：多了 `unresolved_order` 三筆、`set_order`／`mount_order` 的 `target_set`、測試登記多出的排序與 set 成員 | — | WI-4 本身（三平台 L1 比同一份 golden）；新欄位由 WI-6 的新案逐欄斷言 |
| `InspectTests` 新案「an order with no target is an unresolved_order…」與 section 數的 `[wi-unresolved-order]` | 清單接到快照 | — | 正好三筆，逐欄 | 突變 `wi-unresolved-order-dropped` |
| `RegistryFingerprint.hpp`（測試用 fingerprint） | fingerprint 涵蓋登記表看得到的內容 | — | `before`／`after` 的每個目標多記一個「是不是 set」的位元組（種類現在是登記表看得到的內容） | 寫死 fingerprint 的案子照實際輸出更新（見下） |

寫死 fingerprint 的案子：J-20 的三個 registry fingerprint（`mixed`、`deferred`、`events`）照實際輸出更新；三個 Plan fingerprint 不變（排序結果沒變，只是 fingerprint 多記了種類）。

### 這一段的結果

- 本機 macOS x86_64：完整建置；`ctest -L 'cpu|shader' -LE network` 292／292。
- 相關突變 45／45 killed。選法：`find` 落在這一段改動行（前後 3 行）內的、catalog 裡新加或改過的，加上各 Module 的 set 成員突變與 object_fps_pvp 的未解析排序。
  - kernel（21）：新 `c1-set-label-resolves-system`、`c1-system-label-resolves-set`、`c1-unresolved-subject-kind-lost`；`c1-` 其餘 7 條、`rs-j24-stop-at-first`、`rs-adv-set-order-dropped`、`rs-adv-set-conditions-dropped`、`we-j29-condition-cached`、`we-j29-set-once`、`ks-s2-` 4 條、`ks-s3-declared-edge-as-stage`、`ks-s9-set-before-dropped`、`msg-condition-shares-cursor`。
  - world_inspection（10）：新 `wi-unresolved-order-dropped`、`wi-order-target-kind-dropped`；`wi-` 其餘 8 條（Snapshot 改過）。
  - 其他（14）：`au-fp-set-conditions-dropped`、`au-fp-conditions-dropped`、`sm-default-place-before`、`cm-update-set-missing`、`tf-set-membership-missing`、`tf-default-stage-last`、`in-set-missing`、`sw-writer-unordered`、`wtl-after-propagate`、`ui-pass-before-compose-dropped`、`wr-sizes-after-update`、`pvp-orders-unresolved`、`pvp-client-removes-stack`、`ks-leave-after-seat`（後三條是 object_fps_pvp 的 catalog）。
  - `wi-order-target-kind-dropped` 第一次 survived：`cases` 的案名有逗號，又被 doctest 的 `-tc` 切開（和 `pvp-orders-unresolved` 同一個坑）；改成 `contract: WI-6: a set*its order and its conditions*` 後 killed。
  - 改過檔案的 catalog 逐條確認 `find` 在現在的檔案裡正好出現一次。

## 純粹 Code Review 第二次（Fable 5.2／high，範圍 `c1f2d8849..d438d5528`）

沒有 bug；報告 7 項。處置：

| # | 指出 | 處置 |
|---|---|---|
| 1 中高 | 種類只在引用端有型別；宣告 set 時仍是字串（`SetOptions::name`、8 處 `std::string(X::kName)`）；`CheckSet` 與 System 同名 | **列後續**：就是主會話已記進批次表〈後續小事〉的「標籤當登記的唯一來源」。同名照主會話的 Q1 留著，並由 `VisibilityTests` 鎖住它的行為。 |
| 2 中 | 種類用 bool 散在四層；`UnresolvedOrder` 位置式初始化兩個 bool 相鄰；`RecordUnresolved` 把 `OrderTarget` 拆成名字＋bool | **修了**：`UnresolvedOrder` 的欄位改成「主體、主體是不是 set、關係、目標、目標是不是 set」，Kernel 與測試都用 designated initializer 建；`Subject` 也是；`RecordUnresolved` 收 `OrderTarget`。突變 `c1-unresolved-subject-kind-lost` 的 `find` 跟著改。 |
| 3 中 | 非 set 的標籤：System 與 sync point 同名時 System 先贏 | **列後續**：gyo2 `2a4189062` 的 `Scheduler.cpp:206-207` 就是這個順序（不是本批造成）；sync point 名字只和 stage、彼此比唯一（`Registry.cpp` 的 RE2），不和 System 比。 |
| 4 中低 | `SetLabel`（struct）與 `OrderLabel`（concept）不對稱；`SetTarget` 像 setter | **不改**：`SetTarget` 和 `OrderTarget` 成對（「加入 set 的目標」）；改名要動約 40 處，只是口味。 |
| 5 中低 | Snapshot 三處各寫 relation、name、target_set；relation 的字有兩個來源 | **修了**：`AddOrder` 一處寫三個欄位；`set_order`、`mount_order` 也走 `ToText(OrderRelation)`。輸出文字不變（golden 照過）。突變 `wi-order-target-kind-dropped` 的 `find` 改到 `AddOrder`。`unresolved_order` 的主體用鍵名分（System 用 seq 參照、set 用名字），兩種參照的型別不同，不併成一欄。`contract` 不升的理由在 WI-6。 |
| 6 低 | `SetTarget` 不能當 `OrderTarget` 用 | **修了**：`OrderTarget` 可以從 `SetTarget` 建（種類是 set）；Kernel 記加入 set 的未解析時直接用它。 |
| 7 低 | 11 個檔只加了 `using SetName` 沒用（含一個標頭）；fingerprint 的 `Strings` 不再只寫字串；J-24 用位置查種類、漏了 `[1]`；`VisibilityTests::Make` 在沒有 visibility 時丟掉 `extra` | **修了**：拿掉沒用的 `using`；fingerprint 改成 `Targets`／`Sets`；J-24 整筆比對五個 `UnresolvedOrder`；`extra` 不論有沒有 visibility 都登記。 |

第二次審查對應後重跑：完整建置；`ctest -L 'cpu|shader' -LE network` 292／292；`find` 改到的與相鄰的突變 12／12 killed（kernel `c1-unresolved-not-listed`、`c1-set-membership-unlisted`、`c1-unresolved-subject-kind-lost`、`c1-missing-target-resolved`、`c1-set-label-resolves-system`、`c1-system-label-resolves-set`、`c1-empty-set-unknown`、`ks-s9-set-before-dropped`；world_inspection `wi-order-target-kind-dropped`、`wi-unresolved-order-dropped`、`wi-section-dropped`、`wi-system-referred-by-name`）。`KernelTestSupport.hpp`、`OrchestrationTestSupport.hpp` 的 `using SetName` 不是沒用（include 它們的測試靠它，和 `OrderName` 同一個作法），留著；其他 11 個拿掉。

## 合併時

- 和 PR B（#436）重疊：`ui_mutations.json`、`ui.zh-Hant.md`、`BootLogoModule.cpp`、`WorldUiModule.cpp`、`client_main.cpp`、`WorldUiTests.cpp`。
- 和 PR A（#433 實作）重疊：object_fps_pvp 的 `ClientWorld.*`、`client_main.cpp`，object_connect 的 `RuntimeWorld.*`、`mutations.json`。
- 先合併的一方不動；本批在對方合併後 merge gyo2 解衝突（不 rebase），重跑建置與相關突變。

## 後續（不在本批）

- 7 條突變在 gyo2 `2a4189062` 就已經 `find` 不到（不是本批造成），留給負責的卡：render 的 `gp-world-no-forget`、`p2-new-life-kept`、`p3-mesh-old-life-kept`、`g3-cull-front-cw`、`mh-status-not-told`，shader_asset 的 `sa-tool-variants-not-compared`、`sa-tool-samplers-not-checked`。
- 帶值的標籤（Q2）：執行期組名的 System（`Timeline:<name>` 等）可以被排序。
- 標籤當登記的唯一來源（審查 5；主會話已記進批次表〈後續小事〉）。
- System 與 sync point 同名時 System 先贏（第二次審查 3，既有）：要不要把 sync point 的名字也和 System 比唯一，或讓標籤分三種。
- set 的 run condition 在 `Executor.cpp`、`World.cpp`、`Registry.cpp` 三處各自用名字線性掃 `data.sets`（審查 6，既有結構）：Plan 階段解析成 set 的 id 共用。
