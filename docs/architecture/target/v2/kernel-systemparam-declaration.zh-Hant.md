<!-- batch: v2-kernel-systemparam -->
# 事前宣告：Kernel SystemParam 打包（`v8-arch-gyo2-kernel-systemparam`）

**修訂 1**（2026-12-12；修訂 0 的敵對式檢查的處理在第 13 節）。**2026-12-12 動工前核准**：Q1～Q4 全選 A，範圍就是修訂 1（`9025d942a`），估時 19 h（16～23）。純淨 Code Review 用 Fable／high（HANDOFF `v8-arch-gyo2-1212-approve-506-start`；決定寫在第 11 節）。Owner：「任務卡」Kernel SystemParam 打包（GYO2 重建主會話 `local_cb825af5` 開出，回報主會話）。分支 `claude/gyo2-kernel-systemparam-cd60d5`，draft PR 開向 `gyo2`；宣告與之後的實作同一條功能線、同一張 PR。

**上段**（`agents/navigator.md`）：加 Kernel 的公開介面（System 參數的三種新形狀），碰 Design Invariants（DI-KS 1）與規格條文（spec S-2、S-3、B.4 第 5 點）。

**程式依據**：`gyo2` 的 `41633e5cf`（本 worktree 的 HEAD）。本文的行號一律以這個版本為準。Bevy 是 `~/Code/GitHome/bevy` 的 `6a911653f`。

**依據**：
- HANDOFF `v8-arch-gyo2-1212-483-b5-a-and-systemparam-card`。使用者原話：「不不不，照用Bevy 的3種方式，tuple 打包；一組常一起用的參數定義成一個具名 struct；ParamSet；」；開卡：「Kernel SystemParam 開卡」。
- side chat 比過、使用者沒選的兩種做法：Mass 式「先宣告、再執行」與 flecs 式 lambda 捕捉。本宣告保留「從簽名推出存取」（DI-KS 1）。
- 批次表〈後續小事〉「Kernel 沒有 SystemParam 打包」（`rebuild-batch-plan.zh-Hant.md:195`）。

**跑過的東西**：兩個語法探針（`clang++ -std=c++20 -fsyntax-only`，Apple clang 21）。一個確認第 5.1、5.2 節的形狀能經過現有的呼叫路徑編譯，一個確認第 5.2 節參考欄位的判法（修訂 1）；探針在主 checkout 的 `build/evidence/v8-arch-gyo2-kernel-systemparam/`（`declaration-probe.{cpp,log}`、`revision1-refcheck-probe.cpp`）。敵對式檢查者另寫的探針在它的報告裡，結論寫在第 13 節。沒有跑 MSVC、沒有跑測試。其餘凡是「從程式讀出、沒有跑過」的判斷，標「未確認」。

---

## 1. 這一批做什麼

### 1.1 先用遊戲講

撿東西的 System `MoveItems`（#483 分支 `games/object_fps_pvp/src/world/MoveItems.cpp:256`）要讀互動訊息、地上的物品、手上的物品、玩家、牆、規則、tick，寫堆疊數、武器冷卻、帳本，還要生成、刪除、下指令、送訊息。#483 把它擠到 16 個參數（Kernel 的上限），之後要把帳本拆成三個 Resource，就裝不下了。

這一批之後，同一個 System 可以這樣寫：

- **具名 struct**：帳本的三個部分總是一起用，定義成一個型別 `ItemLedger`，欄位是 `record`、`inbox`、`outbox` 三個 `ResMut`，再加幾個成員函式（例：「這個請求處理過沒」）。別的 System 也能拿同一個 `ItemLedger`。
- **tuple**：只在這個 System 裡一起出現的幾個唯讀參數（規則、tick、比賽資訊）包成一個參數，在函式裡用 `auto& [rules, tick, info] = context;` 拆開。
- **`ParamSet`**：地上的堆疊和手上的堆疊都要改 `Stack`，寫成兩個 `Query<Write<Stack>, …>` 今天編不過（S-3：同一個東西寫兩次）。放進同一個 `ParamSet`，兩個 Query 可以並存，排程把它當成「寫 `Stack`」。

函式體裡的邏輯不變；排程看到的讀寫集合和攤平寫的一樣。

### 1.2 用機制的詞

System 的參數多三種形狀。每一種本身是一個有 `ParamTraits` 的參數，它的 Contribution 由成員的 `ParamTraits` 推出：

| 形狀 | 寫法（暫定名，第 10 節） | 存取 | S-3（自我衝突） |
|---|---|---|---|
| tuple 打包 | `ParamTuple<P…>` | 成員的聯集 | 照舊，成員之間也判 |
| 具名 struct | 自己的 aggregate，宣告 `using ParamFields = TypeList<P…>;`（Q1） | 成員的聯集 | 照舊，成員之間也判 |
| `ParamSet` | `ParamSet<P…>` | 成員的聯集，寫蓋過讀 | 成員之間不判（訊息的一讀一寫除外，Q4）；每個成員自己、整個 set 對其他參數照判 |

打包可以巢狀（tuple 裡放具名 struct、具名 struct 裡放 `ParamSet` 等），和 Bevy 一樣，因為每一種都只是「有 `ParamTraits` 的參數」。

---

## 2. 前提表

| # | 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|---|
| P1 | 存取只從簽名推出，登記 API 不收第二份手寫宣告（DI-KS 1） | 使用者（既有；本卡 side chat 再確認不改） | 三種形狀都要從型別推出存取；`ParamFields` 是型別清單、由編譯器對齊欄位，不是第二份存取宣告（第 5.2 節） |
| P2 | 照 Bevy 的三種方式 | 使用者 2026-12-12 | 範圍＝第 1.2 節三列；不加 Bevy 沒有的形狀 |
| P3 | 句柄不可複製、不可移動、建構子私有，以值傳入（spec B.4 第 8 點；`Params.hpp:236`～`:252`） | 既有設計 | `std::tuple` 不能裝句柄（要移動建構）；打包用 aggregate 初始化讓 prvalue 直接初始化成員（第 5.1 節，探針已過） |
| P4 | `Fetch` 沒有副作用（spec B.4 第 7 點；`SystemTraits.hpp:379`～`:383` 的註解） | 既有設計 | `ParamSet` 可以一次取齊所有成員，不必像 Bevy 那樣延後取（第 5.3 節） |
| P5 | 非獨占的句柄不當場改結構；當場改結構只在 `ExclusiveWorld`（`Params.hpp:1076` 起）。**修訂 1：有一個例外**——`MessageWriter::Send` 當場往訊息緩衝 `push_back`（滿時先 `erase` 最舊的，`detail/Storage.hpp:249`～`:256`），會讓同一個 `M` 的 `MessageReader::Read` 已交出的指標（`Params.hpp:507`～`:519`，指向 `buffer.records` 的元素）失效；今天 S-3 禁止同一簽名讀又寫同一個 `M`（`SystemTraits.hpp:136`～`:138`），所以做不出來 | 既有設計（從程式讀出；例外由敵對式檢查找到，本卡核對過程式） | `ParamSet` 的成員之間不能一個讀 `M`、另一個寫 `M`（第 5.3 節、Q4）；其他鍵的成員同時拿著不會讓句柄失效，所以除此之外不加「一次只用一個」的檢查 |
| P6 | Registry 把同一 System 的讀與寫合併時「寫蓋過讀」（`Registry.cpp:1017`～`:1025`）。**修訂 1**：只有 System 這條路有；hook（`Registry.cpp:1065`～`:1085`）與 observer 只做 `Normalize` | 既有設計 | `ParamSet` 的 Contribution 自己先做「寫蓋過讀、讀去重」，讓 System、hook、observer 看到的形狀一樣（第 5.3 節） |
| P7 | 16 的上限的理由是 spec B.6 風險 3（constexpr 與模板深度） | spec v0.x | 這個理由不限制「葉子」的數目（一個 `Query` 的項本來就沒有上限），所以上限放哪一層要重看（第 6 節、Q2） |
| P8 | 誤用不加守衛（AGENTS §3；記憶 `no-guards-against-misuse`） | 使用者 | `ParamSet` 不檢查同時持有（訊息除外，P5）；具名 struct 的非句柄欄位不攔（第 5.2、5.3 節） |
| P9 | 參數以值接收，`T&`、`const T&` 不是參數（S-2；`ParamTraits<const X&>` 不 valid，`SignatureTests.cpp:96`～`:97`） | 既有契約 | 「看葉子」也套到 S-2：具名 struct 的欄位是參考時拒絕（第 5.2 節，修訂 1）。這是既有契約套到葉子，不是新加的誤用守衛 |

---

## 3. 現況

- **推出存取**：`SystemTraits.hpp` 的 `ParamFacts`（`:100`）、`ValidParamFacts`（`:110`）把每個參數的 `ParamTraits<P>::Contribution` 串起來；`SelfConflictT`（`:120`～`:140`）在串好的清單上判 S-3（O(n²)）；`CheckParams`（`:143`）先判個數 `> kMaxParameters`（`:29`、`:145`），再判每個參數有沒有 `ParamTraits`、S-3、S-10（`:154`：`ExclusiveWorld` 只能單獨）。
- **登記時解析**：`ResolveParams`（`:374`）對每個頂層參數呼叫 `resolver.Parameter(position)`，再解析它的 Contribution；R-E4 的訊息只報頂層位置（`Registry.cpp:357`、`:372`）。
- **呼叫**：`InvokerOf`（`:391`）把 `ParamTraits<P>::Fetch(call)...` 當 prvalue 直接初始化參數，沒有 tuple、沒有移動。
- **只看頂層參數的檢查**：hook 不能有 `MessageReader`（`HookHoldsMessageReader`，`:319`）、observer 不能有 `ExclusiveWorld`（`:345`）、observer 恰有一個自己的 `On<E>`（`:358`）。
- **三種打包都沒有**：`engine/ecs/kernel` 搜 `ParamSet`、tuple 型的 `ParamTraits` 特化、具名 struct 的偵測，都沒有（side chat 核對過，本卡重搜一次結果相同）。
- **已在上限的 System**（腳本數頂層逗號，**未編譯確認**）：16 個——`ImguiBegin`（`plugins/world_imgui`）、`SeatPlayers`（`object_fps_pvp`）、`DrawFrame`（`object_connect`）、`ExtractMeshes3d`（`mesh_render`）、`ExtractCameras`、`ExtractCameraSettings`（`camera_render`）；15 個——`MoveItems`（`gyo2` 上的舊版，`GroundItems.cpp:543`）、`ShowHud`、`PoseCharacters`、`ReadPlayerInput`、`UpdateUi`。過去為了上限拆過 System 的：`ShowFocusCard`（焦點卡 dev_log 第 16 行）、渲染 D3 的兩個抽取 System（D3 dev_log 第 26 行）。

---

## 4. 別家對照

### 4.1 Bevy（主參考）

| 項目 | 出處 | 內容 |
|---|---|---|
| tuple | `bevy_ecs/src/system/system_param.rs:2235`～`:2320` | `impl_system_param_tuple`：tuple 的 `init_access` 依序呼叫每個成員的（`:2266`～`:2270`），衝突照一般參數判；`all_tuples!(…, 0, 16, P)`（`:2314`） |
| 函式參數上限 | `bevy_ecs/src/system/function_system.rs:1126` | `all_tuples!(impl_system_function, 0, 16, F)`：函式最多 16 個參數 |
| 具名 struct | `bevy_ecs/src/system/system_param.rs:23`（`pub use bevy_ecs_macros::SystemParam`）、`:65`、`:99`（範例）；`bevy_ecs/macros/src/lib.rs:274` | `derive(SystemParam)` 把欄位型別組成一個 tuple 別名（`lib.rs:399`、`:488`），`init_access`、`get_param` 全部委給那個 tuple（`:508`～`:513`）。欄位超過 16 個時，巨集把它切成巢狀 tuple（`lib.rs:381`～`:386`，`LIMIT = 16`），所以具名 struct 沒有欄位上限 |
| `ParamSet` | `bevy_ecs/src/system/system_param.rs:752`～`:865` | 成員 1～8 個（`:865`）。`init_access`（`:793`～`:809`）：每個成員各自拿「外面已有的存取」的複本判衝突（成員對外照判），然後把每個成員的存取併進 System（成員之間不判）。`p0()`、`p1()`… 每次呼叫才取那個成員（`:844`～`:862`），借用檢查保證一次只拿一個 |
| 實際用法 | `bevy_ui/src/layout/mod.rs:350` `ui_layout_system` | 同一個 System 用了 `ParamSet`（`:370`）與兩個 tuple 參數（`:383`～`:406`，在簽名裡直接拆成具名變數） |
| `Local` | `system_param.rs:1192` 起 | 每個 `Local` 參數各有一份狀態（GYO 依型別共用，spec B-12；第 9 節 F-6） |

### 4.2 Unity Entities（對照，1.5.0）

- System 沒有參數列：`OnUpdate(ref SystemState)`，存取由 `SystemAPI.Query<…>` 與 source generator 在編譯期收集。Query 的項可以寫成 tuple（`SystemAPI.Query<RefRW<A>, RefRO<B>>`），但那是 Query 層的打包，不是 System 參數。
- Unity 有過「具名的元件組合」：`IAspect`（`Unity.Entities/AspectTypes.cs:7`～`:22`），一個 struct 裝多個 `RefRW<T>` 欄位、由 source generator 產生存取。**已棄用**（`AspectTypes.cs:19` 的 `[Obsolete]`；`CHANGELOG.md:184`：「In order to consolidate our API and improve iteration time … Component and EntityQuery APIs should be used directly」）。
- 對本卡的意義：Unity 的棄用理由是 API 重複與 codegen 拖慢編譯；它的 aspect 是「每個實體的元件組」（對應 Bevy 的 `derive(QueryData)`），不是 System 參數的組。本卡的具名 struct 對應的是 Bevy 的 `derive(SystemParam)`，不產生程式碼，沒有 Unity 那層 codegen 成本；但「同一件事兩種寫法」的疑慮相同，所以第 5 節三種形狀都只是包法，不加新的存取種類。

### 4.3 flecs（對照）

- System 是 builder 加 lambda（`ecs.system<A, B>().each(...)`），存取在 builder 上宣告，沒有參數列，也就沒有「參數打包」這個問題。每個 query 的項上限是 `FLECS_TERM_COUNT_MAX = 32`（`include/flecs.h:339`，可用巨集改）。
- 和 DI-KS 1 衝突（lambda 捕捉、宣告與執行分開），side chat 已比過、使用者沒選。

### 4.4 本卡偏離 Bevy 的地方（衝突點與膠水量）

| 偏離 | 原因 | 膠水 |
|---|---|---|
| tuple 要寫成 `ParamTuple<…>`，不能用語言內建的 tuple | C++ 的 `std::tuple` 建構要移動成員，句柄不可移動（P3） | 0：自己的 aggregate 型別，提供 `Get<I>()` 與結構化綁定，用法和 Bevy 在簽名裡拆 tuple 相同 |
| 具名 struct 多寫一行 `ParamFields`（Q1 選 A 時） | C++20 沒有 derive，也拿不到欄位型別（反射要等 C++26 P2996） | 每個具名 struct 一行；清單和欄位不合時編譯失敗（第 5.2 節），不會悄悄錯 |
| `ParamSet` 一次取齊成員，不延後取；不保證一次只用一個 | Bevy 延後取是為了 Rust 的借用規則；GYO 的 `Fetch` 沒有副作用（P4）、非獨占句柄不當場改結構（P5） | 0 |
| `ExclusiveWorld` 不能和別的參數同在一個打包裡（含 `ParamSet`） | Bevy 的 `ParamSet` 可放 `&World`（唯讀）；GYO 的 `ExclusiveWorld` 讀寫整個 World、可跑巢狀 schedule，對應的是 Bevy 的 `&mut World`，在 Bevy 也不是 SystemParam。只裝一個 `ExclusiveWorld` 的打包（葉子只有一個）照 S-10 接受，和直接寫 `ExclusiveWorld` 相同（修訂 1） | 0：S-10 改看葉子即可（第 5.4 節） |
| `ParamSet` 的成員之間不能一個讀 `M`、另一個寫 `M`（Q4＝A 時） | Bevy 說明文件的例子正是 `ParamSet<(MessageReader<M>, MessageWriter<M>)>`（`system_param.rs:724`～`:744`），安全靠借用檢查；GYO 的 `Read()` 交出指向緩衝的指標，`Send` 會讓它失效（P5），C++ 擋不住「邊讀邊送」 | 0：要邊讀邊送的作者用兩個 System，或先把讀到的複製出來再送 |
| 上限放哪一層（Q2） | 第 6 節 | — |
| `Query` 的 `With`／`Without` 不相交時不視為衝突：**Bevy 有、GYO 沒有，本卡也不做** | 那是 S-3 的另一種放寬，不在使用者定的三種方式裡 | 本卡不改；在 GYO，兩個 `Write<T>` 的 Query 一律要用 `ParamSet`（第 9 節 F-5） |

---

## 5. 設計

新標頭 `engine/ecs/kernel/include/engine/kernel/ParamPacks.hpp`（由 `Kernel.hpp` 與 `SystemTraits.hpp` 引入）。**不改 `Params.hpp`、`Registry.hpp`、`Registry.cpp`、`Scheduler.cpp`、`Executor.cpp`、`World.cpp`**（避開 #498、#505，第 8 節）。

### 5.1 tuple：`ParamTuple<P…>`

- 成員：任何有 `ParamTraits` 的參數，含另一個打包。0 個以上（Bevy 0～16，上限見 Q2）。
- 形狀：每個成員放在一個以索引區分的 aggregate 底層裡（探針裡的 `Slot<I, P>`），`ParamTuple` 本身是 aggregate。`Fetch` 回傳 `ParamTuple<P…>{{{ParamTraits<P>::Fetch(call)}…}}`：每個成員由 prvalue 直接初始化，不需要複製或移動（C++17 起保證省略）。
- 取用：`Get<I>()` 回傳左值參考；提供 `std::tuple_size`、`std::tuple_element`、`get` 的特化，讓 `auto& [a, b] = pack;` 可用（綁的是參考，句柄不動）。
- `ParamTraits`：`valid`＝每個成員都 valid；`readOnly`＝全部唯讀；`extractOnly`＝任一成員是；`sole`＝false（第 5.4 節）；`Contribution`＝成員 Contribution 的串接。
- 成員不合法時（例：`ParamTuple<Res<A>, int>`）：`readOnly`、`Contribution` 等只在全部成員 valid 時才推（照 `ValidParamFacts` 的 `requires`，`SystemTraits.hpp:108`～`:115`），否則只有 `valid = false`，結果是 `Rejection::Parameter`（`GYO_KERNEL_REJECT_PARAMETER`），不是原始的編譯錯誤（修訂 1）。
- 不可複製、不可移動（成員不可），外面建不出來（成員的建構子私有）。

### 5.2 具名 struct

推薦寫法（Q1 的 A）：

```cpp
struct ItemLedger {
    using ParamFields = Kernel::TypeList<Kernel::ResMut<LedgerRecord>, Kernel::ResMut<LedgerInbox>,
                                         Kernel::ResMut<LedgerOutbox>>;
    Kernel::ResMut<LedgerRecord> record;
    Kernel::ResMut<LedgerInbox> inbox;
    Kernel::ResMut<LedgerOutbox> outbox;

    bool Handled(RequestId id) const;  // 成員函式可以有
};
SystemResult MoveItems(ItemLedger ledger, …);
```

- 偵測：`ParamTraits<T>` 加一個部分特化，條件是單層的 `requires { typename T::ParamFields; }`（spec B.6 風險 4：MSVC 對複雜約束的部分特化有缺陷，只用單層 `requires`；同形的前例是 `Params.hpp:212`～`:217` 的 `PropagationOf<E>`（`requires requires { typename E::PropagateAlong; }`），L1 的 MSVC 已編過）。
- `Fetch`：`return T{ParamTraits<F>::Fetch(call)…};`（`F` 走 `ParamFields`）。存取、唯讀、extract 照 `ParamFields` 推，和 `ParamTuple<F…>` 相同（Bevy 的 derive 也是委給 tuple，`lib.rs:488`～`:513`）。
- **清單和欄位不合時**（修訂 1 依敵對式檢查的探針改寫）：
  - 編譯器擋的：順序或型別不同、讀寫互換（`Res`↔`ResMut`、`Query<Read>`↔`Query<Write>`）、清單比欄位多、有句柄欄位沒列、沒列的非句柄欄位放在中間、私有欄位。兩個同型別的欄位互換不影響存取，也無從分辨，不算錯。
  - **編譯器不擋、本卡要擋的**：欄位是參考（`const Res<A>& a;`、`Res<A>&& a;`，清單寫 `Res<A>`）。它會綁到 `Fetch` 裡的暫存句柄，`return` 之後就懸空（檢查者用仿句柄型別實跑，ASan 報 `stack-use-after-return`）。這是 S-2「以值接收」套到葉子（P9），用 `ValidParamFacts` 同樣的位置判：對每個位置 i，試「位置 i 放 xvalue、其他放 prvalue」初始化 `T`；以值宣告的句柄欄位不能從 xvalue 建（不可移動），初始化得了就表示那個欄位是參考，`valid = false` → `Rejection::Parameter`。探針 `revision1-refcheck-probe.cpp` 驗過 `const&`、`&&` 都測得出、以值的不誤判（clang；MSVC 未確認，停止條件 1）。
  - 編譯器不擋、本卡也不擋的（P8）：
    - 清單沒列、放在最後、有預設值的**非句柄**欄位（例：`int scratch = 0;`）。每次呼叫重新初始化，不是跨次的狀態，也沒有存取。
    - 欄位型別有樣板轉換建構子、把句柄吞進去（要特意寫）。
    - 清單照攤平列、欄位是巢狀 aggregate、陣列或基底類別（brace elision）：存取仍一致。
- `ParamFields` 不是第二份存取宣告（DI-KS 1）：它列的是參數型別，存取仍由這些型別的 `ParamTraits` 推出，而且編譯器強制它等於欄位。
- 不採用的寫法見 Q1。

### 5.3 `ParamSet<P…>`

- 成員：任何有 `ParamTraits` 的參數，1 個以上（含打包）；取用 `Get<I>()`（左值參考）。**不提供**結構化綁定（Bevy 的 `p0()`…一次只給一個；這裡給 `Get<I>()`，寫法上一次取一個，但不檢查）。
- 取法：`Fetch` 一次把成員全部取好（P4：`Fetch` 沒有副作用，先取後取結果相同）。Bevy 延後取是 Rust 借用規則的需要（`system_param.rs:844`～`:862`）。
- **Contribution**（修訂 1）：成員 Contribution 的聯集，先做「同一個鍵有寫就只留一個寫、讀去重」。這樣 System、hook、observer 從 Registry 拿到的都是同一個形狀（P6），不必改 `Registry.cpp`。
- **S-3 的判法**（`SystemTraits.hpp:120` 的 `SelfConflictT` 本身不改）：
  1. 每個成員自己照 S-3 判（成員是 `Query<Read<A>, Write<A>>` 或內含衝突的打包時，照舊拒絕，`Rejection::SelfConflict`）。
  2. 整個 set 對外是一個參數，S-3 看的就是上面那個 Contribution。所以 set 對其他參數照判（set 寫 `A`，外面再有 `Res`／`Query` 讀或寫 `A` 就拒絕）。
  3. 成員之間不判，**訊息除外**（Q4＝A）：一個成員讀 `M`、另一個成員寫 `M` 時拒絕（`Rejection::SelfConflict`），理由是 P5 的例外。兩個成員都寫 `M` 可以（寫者不持有指標）。
  - 實作上 `ParamTraits` 只多一個成員「內部是否已有衝突」：一般參數＝false；`ParamTuple`、具名 struct＝成員的 OR；`ParamSet`＝每個成員自己的 S-3 結果、成員的這個旗標、成員之間的訊息讀寫，三者的 OR。`CheckParams` 在原本的判斷上多 OR 這個旗標。tuple 與具名 struct 給 S-3 看的就是它們的 Contribution（成員 Contribution 的串接），因為 `ParamSet` 的 Contribution 已經收斂過，放在 tuple 或具名 struct 裡也不會被誤判成自我衝突（修訂 1，第 13 節第 5 項）。
- **排程不失真**：set 交給 Registry 的 Contribution 是成員的聯集、已收斂成「寫蓋過讀」（上面；System 這條路 Registry 本來也會做，P6）。排程看到的是 set 裡最強的存取（例：一個成員讀 `A`、另一個寫 `A` → 寫 `A`），比這次呼叫實際用到的寬，不會少任何衝突邊；和 Bevy 把每個成員的存取併進 System（`system_param.rs:803`～`:808`）相同。TieBreaks（有衝突、又沒有順序路徑的每一對 System，`Scheduler.cpp:368`～`:410`）也照這個存取集合算，和攤平寫成「只寫 `A`」的 System 一樣。敵對式檢查者另從 `Scheduler.cpp:104`～`:115`（衝突用寫∪讀）、`Registry.cpp:911`～`:923`（run 條件只併入讀）、`:950`～`:953`（訊息讀者用過濾前的讀登記）核對過不會漏衝突邊。
- **不檢查同時持有兩個成員**（P5、P8）：訊息讀寫已由上面第 3 點擋掉；其餘的鍵，同時拿著 `Get<0>()` 與 `Get<1>()` 不會讓句柄失效；交錯讀寫的先後由作者負責，和在同一個 `Query` 裡又讀又寫一樣。說明頁寫「一次用一個成員」的建議，不寫成規則。

### 5.4 「看葉子」的檢查

以下檢查今天只看頂層參數（第 3 節），改成看**展開後的葉子**（把 `ParamTuple`、具名 struct、`ParamSet` 遞迴攤開成原本的參數）：

- S-10：`ExclusiveWorld` 只能是唯一的葉子。`ExclusiveWorld` 放進任何打包且旁邊還有別的葉子，照舊 `Rejection::ExclusiveWorldNotAlone`。只裝一個 `ExclusiveWorld` 的打包，或 `ExclusiveWorld` 旁邊只有空的 `ParamTuple<>`（葉子仍只有一個），接受（無害，和直接寫相同；修訂 1）。
- S-2：具名 struct 的參考欄位（第 5.2 節，修訂 1）。
- hook 不能有 `MessageReader`、observer 不能有 `ExclusiveWorld`、observer 恰有一個自己的 `On<E>`：都看葉子（打包不能拿來繞過）。

不新增 `Rejection` 的種類，也就不新增負向編譯樣本的標記（第 9 節第 334 列不觸發）。

### 5.5 R-E4 的訊息

型別沒登記時，訊息照舊報頂層參數的位置（打包內第幾個成員不報）。要報成員的路徑得改 `Access.hpp` 的 `AccessResolver` 與 `Registry.cpp` 的 `SystemResolver`，會撞 #505、突變完整重跑多 `Registry.cpp` 的 113 條；本卡不做，列待開卡（第 9 節 F-4）。

### 5.6 不改的

- 登記 API（`AddSystem`、`Condition`、hook、observer）、`Registry.hpp` 全部不變。
- 既有參數型別與 `Params.hpp` 不變；wire、protocol hash、Registry 指紋的計算不變（打包和攤平寫法的存取 id 相同；第 7 節 T10 以測試確認）。
- 產品 System 一個都不改（第 9 節）。

---

## 6. 16 的上限算在哪一層（Q2）

- 今天：`kMaxParameters = 16`（`SystemTraits.hpp:29`），算頂層參數。理由是 spec B.6 風險 3（constexpr、模板深度），但 S-3 的 O(n²) 是對**葉子的存取項**做的，一個 `Query` 的項數本來就沒有上限，所以這個上限從來沒有真的限制住那個成本。
- Bevy：函式 16（`function_system.rs:1126`）、tuple 16（`system_param.rs:2314`）、`ParamSet` 8（`:865`）、具名 struct 不限（巨集切成巢狀 tuple，`lib.rs:381`～`:386`）。tuple 16 與 `ParamSet` 8 是 Rust 用巨集逐一產生 impl 的結果；C++ 的可變參數模板不需要逐一產生，沒有這個限制。

| 選項 | 內容 | 影響 |
|---|---|---|
| **A（推薦）** | 頂層保留 16；打包內不另設上限 | 和 Bevy 的函式上限相同；超過 16 時編譯錯誤的訊息改成指向三種打包（標記 `GYO_KERNEL_REJECT_TOO_MANY` 不變，判定不變）；J-10 的 `Seventeen` 不改 |
| B | 每一層都 16（照 Bevy 的數字：tuple 16、具名 struct 不限或 16、`ParamSet` 8） | 多三個上限要判、要測；理由只剩「Bevy 的數字」，而那些數字是 Rust 巨集的產物 |
| C | 全部拿掉 | J-10 `Seventeen` 改判定（要寫「改判定的檢證」五點）；失去「參數太多就該分組」的提醒 |

不論選哪個，第 7 節 T12 都量一次「葉子很多」時的編譯（16 個頂層參數、每個是 16 個成員的打包，共 256 個葉子），三個平台的 L1 都要編得過；編不過就停（第 11 節）。

---

## 7. 測試、突變、判定

### 7.1 新案（`tests/common/kernel/ParamPackTests.cpp`，標記 `[pk-…]`；ctest `kernel.*`，`cpu` 標籤）

| # | 內容 |
|---|---|
| T1 | `ParamTuple` 的 Contribution 和攤平寫法 `SameSet`；`Get<I>()` 與結構化綁定 |
| T2 | 具名 struct 的 Contribution 和攤平寫法相同；有成員函式；有沒列的 `int` 欄位也編得過 |
| T3 | 巢狀：tuple 裡的具名 struct、具名 struct 裡的 `ParamSet`、`ParamSet` 裡的 tuple |
| T4 | S-3 穿過打包：打包內兩個成員衝突、打包和外面的參數衝突，都是 `SelfConflict` |
| T5 | `ParamSet`：成員之間讀寫同一個鍵、寫兩次都接受；成員和外面衝突拒絕；成員自己內部衝突拒絕；set 交出的存取是「寫」 |
| T6 | S-10 看葉子：`ExclusiveWorld` 在打包裡、旁邊還有別的葉子 → `ExclusiveWorldNotAlone` |
| T7 | hook 的 `MessageReader`、observer 的 `ExclusiveWorld` 與 `On<E>`，藏在打包裡也照判 |
| T8 | run 條件：打包裡有寫 → `ConditionNotReadOnly`；全讀的打包可以當條件參數 |
| T9 | `Extract` 參數在打包裡：`extractOnly` 傳上來（不在 extract schedule 時照舊報錯） |
| T10 | 執行：用三種打包寫的 System 真的跑、讀寫到值；它的存取集合（`FrozenRegistry`）、衝突邊與 `TieBreaks` 和攤平寫的雙胞胎相同 |
| T11 | 執行：`ParamSet` 裡兩個 `Query<Write<T>, With<X>>`／`Query<Write<T>, With<Y>>` 都寫得進去；另一個讀 `T` 的 System 排在它之後（有衝突邊） |
| T12 | 編譯量：16 個頂層參數 × 每個 16 個成員（256 個葉子）的 System 編得過（Q2 的任何選項都做）；本機 clang 量一次編譯時間記進 dev_log，L1 三平台編得過即可 |
| T13 | `Local<T>` 在打包裡和頂層的 `Local<T>` 同一個 T 時共用一份（現行 spec B-12 的行為，寫成測試讓它看得見；第 9 節 F-6） |
| T14 | 打包裡有不合法成員（`ParamTuple<Res<A>, int>`、`ParamFields` 列了 `const Res<A>&`）→ `Rejection::Parameter`（修訂 1） |
| T15 | 具名 struct 的參考欄位（`const Res<A>&`、`Res<A>&&`）→ `Rejection::Parameter`；以值的欄位不誤判（修訂 1） |
| T16 | `ParamSet` 的成員之間一個讀 `M`、另一個寫 `M` → `SelfConflict`；兩個成員都寫 `M` 接受（修訂 1，Q4＝A） |
| T17 | `ParamSet` 放在 tuple 或具名 struct 裡、成員之間讀寫同一個鍵 → 接受（修訂 1） |
| T18 | hook 與 observer 用 `ParamSet{Res<A>, ResMut<A>}`：`HookInfo`／`ObserverInfo` 只列寫 `A`、不同時列讀（修訂 1） |
| T19 | 只裝一個 `ExclusiveWorld` 的打包接受；`ExclusiveWorld` 加空的 `ParamTuple<>` 接受（修訂 1） |

### 7.2 改判定

Q2 選 A 或 B：**沒有既有判定被改**。`GYO_KERNEL_REJECT_TOO_MANY` 的訊息文字會改（指向打包），標記不變。`Seventeen` 是 `SignatureTests.cpp:115` 的 constexpr `CHECK`，比的是 `Rejection::TooManyParameters`，不看訊息文字；負向編譯樣本的清單（`tests/common/kernel/CMakeLists.txt:224`～`:235`）沒有 `TOO_MANY`。所以判定不變（修訂 1 改正理由）。Q2 選 C 時 J-10 的 `Seventeen` 改判定，五點在核准後補進本宣告。

### 7.3 突變（D184 範圍 A；`docs/architecture/plans/kernel/scripts/mutations.json`，前綴 `pk-`）

約 10 條，各對到第 7.1 節的一案：tuple 的串接漏一個成員（T1）、具名 struct 的唯讀漏一個欄位（T8）、`ParamSet` 不收斂寫（T5）、`ParamSet` 成員之間也判（T5）、`ParamSet` 不判成員內部（T5）、葉子展開漏 `ExclusiveWorld`（T6）、葉子展開漏 hook 的 `MessageReader`（T7）、`extractOnly` 不往上傳（T9）、上限改成算葉子（T12，Q2＝A 時）、`Fetch` 漏一個成員（T10）；修訂 1 加：參考欄位的判法拿掉（T15）、`ParamSet` 不判成員間的訊息讀寫（T16）、`ParamSet` 的 Contribution 不收斂（T18）、不合法成員時仍推 Contribution（T14）。共約 14 條。另跑 `SystemTraits.hpp` 上既有的 11 條（`rs-…`、`cv-value-not-passed`）。

合併前的完整重跑（範圍 A）：本卡改到的檔只有 `SystemTraits.hpp`、`Kernel.hpp`、新標頭與測試，預計約 25 條；在 Linux 主機經 `docker --context gyo-linux` 跑，主機排程問主會話。

### 7.4 文件（草稿在實作時寫，最終文字在合併前核准時定）

- `docs/architecture/target/kernel.zh-Hant.md` DI-KS 1：加一段「參數也可以是打包（三種）；打包的 Contribution 是成員的聯集（`ParamSet`：寫蓋過讀）；S-3 在展開後判，`ParamSet` 的成員之間不判（訊息的一讀一寫除外，Q4＝A 時）；具名 struct 的欄位以值宣告（S-2）；S-10、hook、observer 的規則看葉子；上限 16 只算頂層（Q2＝A 時）」。
- `docs/architecture/plans/kernel/spec.zh-Hant.md`：S-3 那一列與 B.4 第 5 點各加一句指向 DI-KS 1（spec 的 K.1、K.2 凍結；S-3、B.4 不在凍結範圍，只加指向、不改原文）。
- `docs/architecture/target/v2/system-contract-page.zh-Hant.md`：第 2 節「最多 16 個」那一行、第 3 節的參數表加三列，附第 1.1 節的例子。
- dev_log、合併前核准頁。

---

## 8. 和其他卡的關係（先後與撞檔）

| 檔 | 本卡 | #498 Kernel 淨結果（`claude/gyo2-kernel-net-result-449edd`） | #505 子實體跟著消失（`claude/charming-moser-e88fb9`，目前只有宣告） |
|---|---|---|---|
| `engine/ecs/kernel/include/engine/kernel/SystemTraits.hpp` | 改 | — | — |
| `…/ParamPacks.hpp`（新）、`Kernel.hpp` | 新增、加一行 include | — | — |
| `Params.hpp`、`Registry.hpp`、`Registry.cpp` | **不改** | — | 改（宣告第 5.7、10 節） |
| `World.cpp`、`Executor.cpp`、`WorldExecutor.hpp` | 不改 | 改 | 改 |
| `tests/common/kernel/CMakeLists.txt` | 加一行（新測試檔） | 加一行 | 未定 |
| `tests/common/kernel/SignatureTests.cpp` | 可能加幾案（或全放新檔） | — | — |
| `docs/architecture/plans/kernel/scripts/mutations.json` | 加 `pk-` 約 10 條 | 大改（+474 行） | 改 |
| `docs/architecture/target/kernel.zh-Hant.md` | DI-KS 1 | 改 4 行（別的條） | 改 |
| `docs/architecture/plans/kernel/spec.zh-Hant.md` | S-3、B.4 各一句 | 改 23 行 | — |
| `docs/architecture/target/v2/system-contract-page.zh-Hant.md` | 第 2、3 節 | 改 13 行 | 改 |

程式碼沒有重疊；重疊的只有文件、`mutations.json` 與 CMake 的一行。後合併的一方用 fetch＋merge 跟上，`mutations.json` 逐條手解。先後交使用者定（Q3）。

#483（`MoveItems`）在等本卡合併；本卡不等 #483。

---

## 9. 〈後續小事〉逐列判斷與待開卡清單

### 9.1 brief 列給本卡的兩列

| 列（`rebuild-batch-plan.zh-Hant.md`） | 判斷 |
|---|---|
| :195「Kernel 沒有 SystemParam 打包」 | **本卡做**。合併時這一列劃掉，「卡合併後」的兩件見第 9.3 節 F-1、F-2 |
| :200「Kernel 在 stage 內沒有同步點」 | **本卡不做**。那是排程何時插同步點（`Scheduler.cpp`、`Executor.cpp`），打包不改延遲指令何時套用；觸發條件（第二個 Module 需要）不變 |

### 9.2 開卡時重搜的列（觸發寫「下一次動 Kernel」或本卡會碰的東西）

| 列 | 判斷 |
|---|---|
| :284 `RejectedSpawn` 的當場回傳值含 hook 輪 | 不做：在 `World.cpp`，本卡不碰，且 #498／#505 正在改那裡 |
| :285 `Detail::Relationships` 和 `Derive` 的旗標重疊 | 不做：同上。#505 宣告第 5.5 節已接手（「旗標整理，本卡做」） |
| :334 負向編譯樣本的骨架三處各一份 | 不觸發：本卡不加新的標記、不碰負向編譯樣本（第 5.4 節） |
| :361 (1) 標籤當登記的唯一來源 | 不觸發：本卡不改登記形狀 |
| :269 `LogWorldLabel`：System 拿不到 World 名（Bevy 的 `WorldId` 是 SystemParam） | 不做：那是新的參數種類，不是打包；照原列「另開小批」 |
| :255 `SchedulerShuffleProbe` | 不觸發：本卡不碰 `Scheduler.cpp` |

### 9.3 待開卡清單

| # | 項目 | 觸發條件 |
|---|---|---|
| F-1 | #483：帳本拆成三個 Resource、`MoveItems` 改用打包整理簽名 | #506 合併後（主會話已寫進批次表，`gyo2` `adc9c4064`） |
| F-2 | `client_main` 的 `WatchFrame`：**判為不另開卡**。它現在 12 個參數（`client_main.cpp:190`），當時是「要再加四個 Query 會超過」，後來改讀 `UiComputedNode`，那個做法本身更直接（UI 節點 dev_log 第 45 行），沒有要拆的東西。主會話已把 :195 的觸發改成「下一次要在 `WatchFrame` 加參數時用打包」（`gyo2` `adc9c4064`） | —（不開卡） |
| F-3 | 第 3 節列的已在 16 個的 System：**不開卡**。下一次有人要再加參數，編譯錯誤的訊息會指向打包（第 6 節 A），這就是提醒 | —（不開卡） |
| F-4 | R-E4 的訊息報打包內成員的位置（第 5.5 節） | 下一次動 `engine/ecs/kernel/src/Registry.cpp` 的 `SystemResolver`，或第一次有人回報「打包裡哪個型別沒登記找不到」 |
| F-5 | `Query` 的 `With`／`Without` 不相交時不算衝突（Bevy 有，第 4.4 節） | 給使用者知悉、不排。要的話是 S-3 的另一次放寬，另開宣告 |
| F-6 | `Local<T>` 依型別共用（spec B-12），Bevy 每個參數各一份；打包讓「重用的具名 struct 裡的 `Local<int>` 和頂層的 `Local<int>`」撞在一起更容易發生（T13 讓它看得見） | 第一次有產品 System 因此出錯時，開 Kernel 研究：要不要改成每個參數一份 |
| F-7 | C++26 反射（P2996）可讓具名 struct 不必寫 `ParamFields`（Q1 選 A 時） | 專案的編譯器基線支援 P2996 時 |
| F-8 | 重看 Q4 B：改 `MessageReader::Read` 的回傳型別，讓同一個 `ParamSet` 能讀寫同一種訊息。主會話已登記在〈後續小事〉「Kernel `ParamSet` 不能同時讀寫同一種訊息」（`rebuild-batch-plan.zh-Hant.md` 那一列，`gyo2` `b5d5085b7`），本卡不另寫 | 第一個需要在同一個 System 讀寫同一種訊息的產品出現時；或下次改 `Params.hpp` 的 `MessageReader` 時 |

---

## 10. 本卡自己判的（隨動工前核准，可推翻）

1. **名字**：`ParamTuple`、`ParamSet`（和 Bevy 同名）、`ParamFields`、`Get<I>()`；標頭 `ParamPacks.hpp`。`Params<…>` 不用：和 `ParamSet` 太像，而兩者的 S-3 判法不同。
2. `ParamSet` 一次取齊、不檢查同時持有（訊息除外，第 5.3 節、Q4）。
3. 「看葉子」的檢查（S-10、hook、observer 兩條、S-2 的參考欄位）與 `ParamSet` 的訊息規則都不新增拒絕種類，沿用 `ExclusiveWorldNotAlone`、`Parameter`、`SelfConflict` 與既有的 hook／observer 斷言（第 5.3、5.4 節）。
4. R-E4 不報成員路徑（第 5.5 節，F-4）。
5. 打包放新標頭，不改 `Params.hpp`（避開 #505；完整重跑少 `Params.hpp` 的 75 條）。
6. `WatchFrame` 不另開卡（F-2）。
7. 具名 struct 的參考欄位照 S-2 拒絕（第 5.2 節、P9；修訂 1）。不擋樣板轉換建構子與 brace elision（P8）。
8. `ParamSet` 的 Contribution 自己先收斂（寫蓋過讀、讀去重），不改 `Registry.cpp`（第 5.3 節；修訂 1）。
9. 只裝一個 `ExclusiveWorld` 的打包接受（第 5.4 節；修訂 1）。

---

## 11. 要使用者定的（動工前核准時一起看）

**決定（2026-12-12，HANDOFF `v8-arch-gyo2-1212-approve-506-start`）**：使用者原話是「Q1～Q4 全選 A，核准動工，下一件（這個地方的 code review 才是真的需要用 fable 的地方）」。

- Q1＝A：aggregate＋`ParamFields`。
- Q2＝A：頂層保留 16，打包內不另設上限。
- Q3＝A：和 #498、#505 並行。
- Q4＝A：`ParamSet` 的成員之間，不能一個讀 `M`、另一個寫 `M`。Q4 B 的重看登記在〈後續小事〉（F-8）。

純淨 Code Review 依使用者強調用 Fable／high（第 12 節）。下面的表保留核准時的樣子。

**Q1 具名 struct 怎麼宣告成員**（C++ 沒有 derive）

| 選項 | 寫法 | 好處 | 代價 |
|---|---|---|---|
| **A（推薦）** | aggregate 欄位＋一行 `using ParamFields = TypeList<…>;`（第 5.2 節） | 欄位有名字、可加成員函式（和 Bevy 的 derive 型別一樣）；清單和欄位的大部分不合由編譯器擋，參考欄位由本卡照 S-2 擋（修訂 1） | 型別寫兩次；轉換建構子、brace elision 不擋（P8） |
| B | 繼承 `ParamTuple<…>`，名字用存取函式（`auto& Inbox() { return Get<1>(); }`） | 型別只寫一次 | 每個名字一個函式、索引手寫，寫錯索引編得過（同型別時） |
| C | 巨集 `GYO_SYSTEM_PARAM(ItemLedger, (ResMut<A>, record), …)` | 型別只寫一次 | 型別裡有逗號（`Query<Read<A>, Write<B>>`）要再包括號；巨集藏住結構、錯誤訊息難讀 |
| D | 用 aggregate 探測加結構化綁定自動取欄位型別（Boost.PFR 那種） | 什麼都不用多寫，最像 derive；`decltype` 看得出參考欄位 | 要在 Kernel 裡重做 PFR 的欄位數探測（或引入它）；Boost.PFR 官方支援 MSVC，但對「不可複製、不可移動、建構子私有」的欄位能不能用**未確認**；錯誤訊息難讀。**不推薦**（修訂 1 改正理由：修訂 0 寫的「MSVC 與 Clang 都不穩定」沒有證據） |

**Q2 16 的上限**：第 6 節，推薦 A（頂層保留 16、打包內不另設）。

**Q4 `ParamSet` 的成員之間能不能一個讀訊息 `M`、另一個寫 `M`**（修訂 1，敵對式檢查的 blocker）

| 選項 | 內容 | 代價 |
|---|---|---|
| **A（推薦）** | 不能（第 5.3 節第 3 點）。其他鍵照 Bevy 放寬 | 偏離 Bevy 說明文件的一個例子（第 4.4 節）；要邊讀邊送的作者用兩個 System，或先把讀到的複製出來再送 |
| B | 能，改 `MessageReader::Read()` 交出不會失效的東西（複製一份，或改成序號＋按序號取） | 要改 `Params.hpp`（本卡的「不碰」、#505 也在改）與 `MessageReader` 的公開回傳型別，牽動所有讀訊息的 System；屬於停止條件 3，要另議範圍與估時 |

**Q3 和 #498、#505 的先後**

| 選項 | 內容 |
|---|---|
| **A（推薦）** | 核准後就動工，和 #498、#505 並行；程式碼不重疊（第 8 節），誰後合併誰 fetch＋merge 跟上，`mutations.json` 手解 |
| B | 等 #498 合併後再動工 |
| C | 等 #505 合併後再動工 |

---

## 12. 範圍、不碰、估時、停止條件

**範圍**：`engine/ecs/kernel/include/engine/kernel/ParamPacks.hpp`（新）、`SystemTraits.hpp`、`Kernel.hpp`；`tests/common/kernel/ParamPackTests.cpp`（新）、`SignatureTests.cpp`、`tests/common/kernel/CMakeLists.txt`；`docs/architecture/plans/kernel/scripts/mutations.json`；第 7.4 節的文件、本宣告、dev_log、合併前核准頁。

**不碰**：`Params.hpp`、`Registry.hpp`、`Registry.cpp`、`Access.hpp`、`Scheduler.cpp`、`Executor.cpp`、`World.cpp`、`WorldExecutor.hpp`；任何產品 System、Module、Plugin；負向編譯樣本（`compile_fail/`）；`kernel_guard.py`。

**模型／檔位**（照 brief）：

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high | 上段，不用小模型 |
| 設計審查（批次表〈每批的設計審查〉） | Opus／high，唯讀 | 同上 |
| 純淨 Code Review | Fable／high（`.claude/agents/pure-code-reviewer.md`，prompt 只寫範圍） | 機制級（記憶 `pure-review-fable-only-for-mechanism`） |
| 突變、L1、建置的執行 | 本會話，low 的定型作業 | — |

**估時**（核准後起算）：

| 步 | 內容 | 估時 |
|---|---|---|
| 1 | `ParamPacks.hpp`：三種形狀、`ParamTraits`、結構化綁定 | 3 h |
| 2 | `SystemTraits.hpp`：葉子展開、S-3 的 `ParamSet` 判法、上限訊息 | 2 h |
| 3 | 測試 T1～T19 | 5 h |
| 4 | 突變 `pk-` 約 10 條＋既有 11 條（本機） | 1.5 h |
| 5 | 文件（DI-KS 1、spec 兩句、說明頁、dev_log） | 2 h |
| 6 | 設計審查、純淨 Code Review 與處理 | 3 h |
| 7 | L1 三平台、跟上 `gyo2`（含 #498 合併後的 merge）、合併前核准頁 | 2 h |
| 8 | 完整重跑（範圍 A，約 20 條，Linux 主機） | 0.5 h |
| | **合計** | **19 h（16～23）**（修訂 0：18 h；修訂 1 加 T14～T19 與參考欄位的判法） |

時間盒子：超過 28.5 h（1.5 倍），或單一問題超過 2 h，停下回報。

**停止條件**（碰到就停、回報主會話，不自己換做法）：

1. MSVC（L1 windows-x64）編不過第 5.1～5.3 節的形狀，而修法要換公開的寫法（例：Q1 的 A 改不成）。
2. T12（256 個葉子）在任一平台撞到 constexpr 或模板深度的上限，或編譯時間明顯失常（本機 clang 超過同檔其他案的 10 倍）。
3. 要達成第 5 節，得改「不碰」裡的任何一個檔。
4. 有既有測試的判定要改（Q2 選 C 時的 `Seventeen` 除外）。
5. P5 在訊息以外再找到例外（某個非獨占句柄的當場改動讓另一個成員交出的指標或參考失效）：`ParamSet` 的「不檢查同時持有」要重看。訊息這一個已由 Q4 處理（修訂 1）。

---

## 13. 修訂 0 的敵對式檢查怎麼處理

檢查者：general-purpose，Opus／high，唯讀；只給宣告與使用者原話（主會話 2026-12-12 指定）。結果 blocker 1、should 4、nit 7。報告全文在主 checkout 的 `build/evidence/v8-arch-gyo2-kernel-systemparam/revision0-adversarial-review.md`。

| # | 嚴重度 | 指出的問題 | 處理 |
|---|---|---|---|
| 1 | blocker | P5 有例外：`MessageWriter::Send` 讓同一個 `M` 的 `MessageReader::Read` 交出的指標失效；`ParamSet<MessageReader<M>, MessageWriter<M>>`（Bevy 文件的例子）在 GYO 會懸空 | **採納**。本卡核對過程式（`Params.hpp:507`～`:519`、`detail/Storage.hpp:249`～`:256`）；而且不只緩衝滿時，`push_back` 只要重新配置就會失效。P5 改寫、第 4.4 節加一列、第 5.3 節第 3 點、T16、Q4（推薦 A）、停止條件 5 改寫 |
| 2 | should | 第 5.2 節「唯一漏得過的是沒列的非句柄欄位」不對：參考欄位編得過、會懸空；轉換建構子、brace elision 也漏得過 | **採納**。參考欄位照 S-2 擋（P9，探針驗過判法）；其餘兩種照 P8 不擋，寫明。Q1 的表一起改 |
| 3 | should | 打包裡有不合法成員時出原始編譯錯誤，不是 `Rejection::Parameter` | **採納**。第 5.1 節加一點、T14 |
| 4 | should | 「寫蓋過讀」只在 System 的路上，hook／observer 用 `ParamSet` 會同時列讀與寫 | **採納**。`ParamSet` 的 Contribution 自己先收斂（第 5.3 節），不碰 `Registry.cpp`；T18 |
| 5 | should | tuple／具名 struct 給 S-3 看的清單沒定義，可能把內含的 `ParamSet` 誤判成自我衝突 | **採納**（第 4 項的改法讓它消失）。第 5.3 節寫明；T17 |
| 6 | nit | 第 4.4 節「`ParamSet` 不能放 `ExclusiveWorld`」和第 5.4 節的看葉子不一致 | **採納**。條文改成「不能和別的參數同在一個打包」，單獨的接受；T19 |
| 7 | nit | MSVC 的前例引錯（`EntityKey.hpp:29` 不是受約束的部分特化） | **採納**。改成 `Params.hpp:212`～`:217` 的 `PropagationOf` |
| 8 | nit | 第 7.2 節「負向編譯樣本找的是標記」理由錯 | **採納**。改成 `Seventeen` 是 constexpr `CHECK`、清單沒有 `TOO_MANY` |
| 9 | nit | TieBreaks 的描述錯 | **採納**。改成「有衝突、又沒有順序路徑的每一對」 |
| 10 | nit | 第 3 節 `SystemTraits.hpp:382`～`:386` 應為 `:379`～`:383` | **採納**（第 2 節 P4 的引用） |
| 11 | nit | 第 9.3 節 F-1、F-2 已由主會話做完（`adc9c4064`） | **採納**。改成已做 |
| 12 | nit | Q1 選項 D 的不推薦理由沒證據；D 看得出參考欄位 | **採納**。理由改寫、補上優點 |

檢查者標「未確認」的兩件：
- 指紋或 `world_inspection` 有沒有假設讀與寫不重疊：第 4 項的改法讓 `ParamSet` 不會產生這種形狀，問題不再發生，不另查。
- #505 在 `Params.hpp` 加的新觸發（`TargetDespawned<R>`）和本卡「`ObserverTakesOwnEvent` 看葉子」的互動：本卡的葉子展開只認 `On<…>` 這個樣板，#505 新增的是 `On` 的事件型別，不是新的參數樣板，預期沒有互動；後合併的一方跟上時跑 T7 確認（**未確認**）。

## 修訂紀錄

- 修訂 0（2026-12-12）：初稿。
- 修訂 1（2026-12-12）：處理敵對式檢查（第 13 節）。加 P9、Q4、T14～T19；改 P5、P6、第 4.4、5.1～5.4、7.2、7.3、9.3、10、11、12 節；估時 18 h → 19 h。
- 動工前核准（2026-12-12，`v8-arch-gyo2-1212-approve-506-start`）：Q1～Q4＝A；記錄在開頭、第 11 節，並在第 9.3 節加 F-8。內容不改。
