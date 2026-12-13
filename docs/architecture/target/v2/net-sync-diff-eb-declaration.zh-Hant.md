# 事前宣告：同步差分的 E-b——Engine 依型別的欄位生成無損 codec（`v8-arch-gyo2-sync-diff`，#499 合併前重看）

更新：2026-12-13（初版，送出前）。Owner：net Module（GYO2 主會話開出的任務卡 local_2a57d7a5）。**狀態：等動工前核准；核准前不寫程式。** 作者 Opus 5.5／high。上段：net 的公開介面（`ReplicateDiff` 的簽名、`Diffable` 的要求）、複製協議的 wire（差分型別的編碼）、新的序列化機制。

- 由來：#499 合併前重看時重現了 P1、P2（合併核准頁 8.2），使用者「#499 選 E-b；打錯了。」（12-13 side chat，主會話核對過 transcript）。8.6 的評估裡 E-b 的定義是：「Engine 從作者宣告的欄位清單自己做出無損的 codec，差分型別**不能**給 codec」。上一則的 E-a 作廢；E-a 寫到一半的程式留在 `claude/gyo2-sync-diff-ea` 的 WIP commit `a96fe2a6d`（沒有 build，也沒跑測試），本份沿用其中 Client 那一段（第 3.4 節）。
- 母宣告：`net-sync-diff-declaration.zh-Hant.md`（修訂 2，`4b83f8933` 時的版本）。本份只寫變的部分，沒寫的照母宣告。
- 讀的程式：`4b83f8933`（#510 的 HEAD）。參考實作：bevy 本機、bevy_replicon 本機 `d80c849`、Unity Netcode（`com.unity.netcode` 7.2.0 鏡像）、flecs 本機、godot 本機。行號都是這些版本的。
- **不參考 master**：本份沒有引用 master 的網路算法、常數、數據。

---

## 0. 用遊戲講（只是例子，不是理由）

`HitLog` 是一個玩家這一命被打的清單，每被打一次加一筆 `Hit{tick, attacker, part}`。現在作者要手寫兩個 codec（`PvpWorld.cpp:272-311`，約 40 行）：清單怎麼寫、一筆操作怎麼寫。寫錯（例如少寫 `part`、把 tick 截成 u32）時，Client 的清單會和伺服器不同，而且沒有任何東西會發現。

E-b 之後，作者只寫型別本身（`struct Hit { u64 tick; EntityId attacker; HitPart part; }`），`ReplicateDiff<HitLog>("HitLog")` 不再收 codec。Engine 看型別的欄位自己寫出 codec，每個欄位按位元原樣寫，不會少、不會截。

---

## 1. 前提表

| # | 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|---|
| P1 | 差分是狀態同步，不是 lockstep；Client 照同樣的順序套同樣的操作，兩端的 `T` 相同只靠「codec 無損」和「`ApplyDiff` 兩端算出一樣」 | 使用者 12-13（評估 E 的 brief） | 本份的範圍 |
| P2 | 選 E-b：作者寫不出錯的 codec | 使用者 12-13「#499 選 E-b」 | 第 3 節全部 |
| P3 | D-5「數值與 enum 有預設的編碼；其他型別由作者給編碼函式，不用位元組照抄（padding 不上 wire）」 | net 宣告 `net-module-declaration.zh-Hant.md:263` | 第 3.1 節、第 10 節 Q1 |
| P4 | Engine 只提供機制；誤用不加守衛（AGENTS §1-1、§3） | AGENTS | 第 4 節 P2 的處理 |
| P5 | Bevy（含 replicon）是 ECS 機制的主參考 | 使用者 11-23 | 第 2 節 |
| P6 | #510（寫入序號）已實作、L1 三平台通過，HEAD `4b83f8933`；本份的基底 | 主會話 12-13 | 第 5 節 |
| P7 | Linux 上 935 條的完整重跑，等 #510 跟上後跑，開跑前找主會話排時段 | 主會話 12-13 | 第 9 節 |

---

## 2. 別家怎麼做（沒有手寫 codec 也能序列化）

| 家 | 靠什麼知道欄位 | 作者能不能換 | 出處 |
|---|---|---|---|
| **Bevy reflect** | `#[derive(Reflect)]` 這個 proc macro 在編譯時讀結構體，生成欄位的走訪；序列化器在執行時照欄位一個個寫 | 能：型別可以登記自己的 `ReflectSerialize`，序列化器先找它（`try_custom_serialize`）；欄位可以標 `#[reflect(skip_serializing)]` 不寫 | `bevy/crates/bevy_reflect/derive/src/lib.rs:416-417`；`bevy_reflect/src/serde/ser/structs.rs:17-62`（:51 起逐欄位寫）；`ser/custom_serialization.rs:13`；`derive/src/field_attributes.rs:20` |
| **bevy_replicon**（主參考） | serde 的 `#[derive(Serialize, Deserialize)]`（proc macro）＋ postcard 格式 | **差分路徑不能換函式**：`replicate_diff` 固定用 `RuleFns::new_diff()`；一般元件可以用 `replicate_with` 給自己的函式（例：量化位置）。但型別的 `Serialize` 仍可手寫 | `bevy_replicon/src/shared/replication/rules.rs:45-58`（diff）、`:774`（`replicate_with`）；`diff.rs:101-103`（`Diffable` 要 `Serialize + DeserializeOwned`）；`registry/rule_fns.rs:186-194`、`:220-227` |
| **Unity Netcode** | Roslyn 的 C# source generator 在編譯時讀語法樹，用模板生成序列化程式；欄位標 `[GhostField]` | 能：`Quantization`（有損）、`SendData = false`（不送）、`UserDefinedTemplates` 加型別的模板、`GhostComponentVariation` 換一個型別的整套序列化 | `com.unity.netcode/Runtime/SourceGenerators/Source~/Documentation/code-gen-spec.md:12-26`、`:131-147`（支援的型別）、`:215-216`；`Runtime/Authoring/GhostFieldAttribute.cs:16-58`；`Runtime/Authoring/UserDefinedTemplates.cs:9-14` |
| **flecs**（C++） | 執行時登記：`.member<float>("x")` 或成員指標 `.member(&T::x, "x")`（從指標算 offset）；或 `ECS_STRUCT` 巨集把結構體原文變成字串，執行時解析 | 能：可以登記 opaque type 的自訂序列化（`examples/cpp/reflection/custom_serializer`） | `flecs/include/flecs/addons/cpp/mixins/meta/untyped_component.inl:51-56`；`flecs/include/flecs/addons/meta_c.h:46-48`；`flecs/examples/cpp/reflection/basics/src/main.cpp:14-15` |
| **Godot**（C++） | 執行時登記：`ADD_PROPERTY` 把屬性和 setter／getter 登記進 `ClassDB`；存檔時走 `get_property_list`，只寫標了 `PROPERTY_USAGE_STORAGE` 的 | 能：屬性的 usage 決定寫不寫 | `godot/core/object/object.h:47`；`godot/scene/resources/resource_format_text.cpp:1702-1710` |
| **Unreal UHT** | 一個獨立的工具在建置前掃描標頭檔裡的 `UPROPERTY` 巨集，生成反射資料 | — | **未讀**：本機沒有 Unreal 的原始碼（`reference-engines-local`） |
| **Boost.PFR**（C++ 函式庫） | 不需要任何登記：對 aggregate，用 structured binding 取出每個欄位 | 不適用（只是取欄位的手段） | **未讀**：本機沒有；技術是 C++17 的標準用法，本份自己寫，不引入函式庫 |

**歸納**：
- 有反射的語言（Rust、C#）都靠**編譯時的程式生成**（proc macro、source generator）。C++ 這一側有三種：**外部工具掃描**（UHT）、**執行時登記**（flecs、Godot）、**語言本身的 aggregate 拆解**（PFR 的技術）。
- **沒有一家是完全不能換的**。最接近 A 的是 replicon：差分路徑不收自訂函式，但型別的 `Serialize` 還是作者的，可以手寫成有損。Unity 甚至把有損（量化）當正規功能。所以 A（第 10 節 Q1）比所有參考都嚴，這是有意的偏離：使用者選 E-b 的理由就是「作者寫不出錯的 codec」。

### 2.1 我們選的做法：aggregate 拆解（structured binding）

| 選項 | 作者要寫什麼 | 會不會漏欄位 | 代價 |
|---|---|---|---|
| (a) 外部工具掃描標頭（UHT 式） | 標記巨集 | 不會 | 建置多一個工具、一套 C++ 解析器；三平台的建置都要接。量最大 |
| (b) 執行時登記（flecs、Godot 式） | 每個欄位登記一次（`member(&T::x)`） | **會**：少登記一個欄位，codec 就少寫它，又回到「作者寫得出錯的 codec」 | 登記本身就是另一種手寫 codec |
| (c) 成員指標清單（編譯時的 (b)） | `static constexpr auto kNetFields = std::tuple{&T::a, &T::b}` | **會**（同 (b)） | 同 (b) |
| **(d) aggregate 拆解** | **不用寫**，型別是 aggregate 就行 | **不會**：structured binding 一定拿到全部的非 static 成員 | 型別要是 aggregate（public 成員、沒有使用者寫的建構子、沒有帶成員的基底類別、沒有 C 陣列）；欄位數有上限（本份 32） |
| (e) C++26 static reflection（P2996） | 不用寫 | 不會 | MSVC、AppleClang 都還沒有；不能用 |

**選 (d)**。理由：
- 只有 (a)、(d)、(e) 能做到「作者漏不了欄位」，也就是 E-b 要的保證。(e) 現在不能用，(a) 的成本遠大於 (d)。
- `HitLog`、`Hit`、`HitLog::Diff` 現在都是 aggregate（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:109-132`），不用改型別。
- 不靠任何外部工具或函式庫，三平台的編譯器都支援（C++17 起）。

**(d) 的代價**：
- 型別有 private 成員、建構子，或帶成員的基底類別，就不能當 diff 型。這時編譯錯誤，訊息指向本份第 3.2 節。
- 沒有欄位名，因為 structured binding 不給名字，所以 wire 不帶名字，版本用型別結構算（第 3.3 節）。
- 欄位數的偵測靠「用 N 個可轉成任何型別的值做 brace 初始化」的技巧。這是 PFR 的做法，本機沒有它的原始碼可對照，第 11 節列為未查。

---

## 3. 設計

### 3.1 和 D-5 的關係（第 10 節 Q1，**要使用者定**）

- **A（建議；8.6.2 定義的 E-b）**：
  - `ReplicateDiff<T>` 的 `T` 與 `T::Diff` 一律用生成的 codec，簽名拿掉兩個 codec 參數，作者不能換。
  - `Replicate<T>` 照 D-5，作者給 codec。生成的 codec 另外公開成 `Net::FieldCodec<T>()`，作者可以拿來當 `Replicate<T>` 的 codec。
  - **D-5 在差分路徑上被推翻**。
- **B**：
  - 生成的 codec 在所有路徑都只是預設，`ReplicateDiff` 仍可給自己的 codec。
  - D-5 完整保留。
  - 但作者自己給有損的 codec 時，P1 又只是「違反約定，屬於誤用」，保證和 E-a 一樣。E-b 只多了「不寫 codec 也能用」的方便。

**主會話的 brief 說「推翻 D-5 就停下來交給我」**。所以第 3.2 節以後照 **A** 寫，B 和 A 只有第 3.2 節的簽名、第 4 節的 P1 那一列不同。A／B 定了再改那兩處。

### 3.2 作者介面

```cpp
// 作者的型別（概念 Net::Diffable<T>）：和現在一樣，另外 T 與 T::Diff 要是「可生成 codec 的型別」（FieldEncodable）
struct HitLog final {
    std::vector<Hit> hits;
    struct Diff final { enum class Op : std::uint8_t { Add, Clear } op; Hit hit; };
    static bool ApplyDiff(HitLog& log, const Diff& diff);
};

// 登記（兩端）：A 不收 codec
Net::NetEntry(setup).ReplicateDiff<HitLog>("HitLog", options);

// 一般元件可以選用生成的 codec（不強制，D-5 照舊）
Net::NetEntry(setup).Replicate<Pose>("Pose", Net::FieldCodec<Pose>());
```

**`FieldEncodable<T>`**（`engine/modules/net/include/engine/net/FieldCodec.hpp`，新檔）。一個型別可生成 codec，指它是下列其中一種：

| 型別 | wire | 解碼時拒絕（回 false） |
|---|---|---|
| 整數、`bool`、浮點、enum | 現在的 `NetWriter::Value`（little-endian；浮點寫位元；enum 寫底層整數） | 讀不到；`bool` 不是 0／1（現在就有） |
| `std::string` | u32 長度＋位元組 | 長度超過剩下的 |
| `std::vector<E>` | u32 個數＋每個 `E` | 個數 × `E` 的最小長度超過剩下的 |
| `std::array<E, N>` | N 個 `E` | — |
| `std::optional<E>` | u8（0／1）＋有值時的 `E` | 旗標不是 0／1 |
| aggregate（欄位 1～32 個，每個都 `FieldEncodable`） | 照宣告順序寫每個欄位，沒有欄位名 | 任一欄位拒絕 |

**不在表裡的就不可生成，編譯錯誤**：指標、參考、`std::unordered_*`、`std::map`、C 陣列、有 private 成員或建構子的類別、空的 aggregate。
- **刻意不收無序容器**：它的走訪順序是標準函式庫實作的（MSVC 與 libstdc++ 不同），兩端寫出的位元組順序就不同。`ApplyDiff` 如果「刪掉第一個」，兩端也會刪到不同的元素（第 4 節 P2）。
- `std::map` 是有序的，可以安全支援，但現在沒有點名的使用者，不做（RC 列一條）。

**enum 的範圍**：生成的 codec 不知道 enum 有哪些值（C++ 沒有 enum 的反射），所以不檢查範圍，照底層整數原樣收。
- 這和現在的 `NetReader::Value` 一樣（`Codec.hpp:58-63`）。
- `HitLogDiffCodec` 現在有手寫的 `op > Clear` 檢查（`PvpWorld.cpp:305`）。換成生成的 codec 後，這個檢查要搬進 `ApplyDiff`（未知的 op → 回 false），才不會改變行為。

### 3.3 版本與協議 hash

- 生成的 codec 沒有手寫的 `version`。改成用**型別結構的簽名**算：例如 `HitLog` 是 `{vec<{u64,u64,e1}>}`，取這個字串的 FNV-1a。
- 欄位的型別、個數、順序一變，簽名就變，兩端版本不同就會被 `ProtocolMismatch` 擋下。作者不用記得手動加版本。
- 欄位**改名**不會改變簽名：wire 本來就不帶名字，改名不影響 bytes，這樣是對的。
- 協議 hash：`c:name:<T 的簽名 hash>:diff=<T::Diff 的簽名 hash>;`。沒有 diff 型登記時，hash 文字不變（現有測試釘住）。

### 3.4 Client 的基準：存 `T` 本身（X4 (a) 保留，X4 (b) 收回）

- **X4 (a)，基準和 World 的值分開**：K3 的 World 值可能是預測中的（lightyear 的教訓，母宣告 2.2）。**保留**。
- **X4 (b)，基準存成 bytes**：母宣告沒有寫理由，是型別抹除帶來的實作方便。
  - 在 A 之下，codec 一定無損，存 bytes 也不會再累積誤差，所以 P1 不再是收回它的理由。
  - **仍建議收回**，理由有三：
    - 不必每收一則就把基準解碼、套用、再編碼（省一次解碼）。
    - lightyear 的確認值也存 `C` 本身（`crates/core/core/src/confirmed_history.rs:42-45`）。
    - 程式已經寫好一半（E-a 的 WIP `a96fe2a6d`：`ComponentEntry::Diff` 拆成 `decode`／`applyOperations`／`encode`，`DiffBase`、`DiffKept` 存 `std::any`）。
  - 成本：`ReplicateDiff` 的 `T` 要可複製（K3 留複本）。
- 寫 World 和 inbox 仍用 bytes（由基準的 `T` 編碼一次）。在 A 之下，這和直接寫 `T` 的結果相同。
- 這一項不推翻任何使用者的決定（X4 (b) 是我自己的實作選擇），列在第 10 節 Q2 只是讓使用者知道。

### 3.5 `Diffable` 的約定（寫在 `Diff.hpp` 的註解，不加守衛）

1. **codec 無損**：A 之下由生成保證，不必再寫成約定。B 之下仍是約定。
2. **`ApplyDiff` 只做結構性的修改**（加、刪、改一格、清空），只讀 `T` 和操作，不讀 Resource、全域變數、時鐘。
3. **`ApplyDiff` 裡不做浮點運算**：可以存操作帶來的 float，但不能做 `x += d`。
4. **不依賴無序容器的走訪順序**：A 之下 `T` 裡不能有無序容器（第 3.2 節），所以只剩 `ApplyDiff` 自己的區域變數。

---

## 4. P1、P2 怎麼收

| | A | B |
|---|---|---|
| **P1**（codec 有損，誤差累積、各 Client 不同） | **寫不出來**：差分路徑沒有 codec 參數，生成的 codec 每個欄位按位元原樣寫，漏不了欄位、截不了寬度。8.2 的 `Gauge` 重現改寫後，codec 是生成的、無損的，伺服器和兩個 Client 都是 0.236 | 作者給有損的 codec 就寫得出來（不累積，因為基準存 `T`，第 3.4 節）；違反約定 1，屬於誤用 |
| **P2**（兩端 `ApplyDiff` 算出不同） | 只剩誤用：違反約定 2、3 時寫得出來。無序容器的那一種，因為 `T` 裡放不進無序容器，寫不出來 | 同左，但 `T` 裡可以放無序容器（作者自己的 codec 處理），所以無序容器的那一種也寫得出來 |

**P2 為什麼不收到「寫不出來」**：
- 浮點運算：C++ 沒有辦法在編譯時禁止一個函式做浮點運算。
- 讀外部狀態：也禁不了，只能靠約定和審查（AGENTS §3）。replicon 同樣如此。
- `build/cmake/GyoBuild.cmake:48-54` 已經關掉 FMA 合併，但三平台逐位元一致沒有實測證實（`docs/architecture/determinism.md` DET-0：Windows 與 macOS 之間，輸入與狀態相同，`sweep_fraction` 仍差 1～4 ULP），所以約定寫「不做浮點運算」，不只是「不用 libm」。
- **代價**：違反約定時 Client 無聲錯值，直到下一次整份。

---

## 5. 對 #510 與其他卡的影響

- **#510**（`v8-arch-gyo2-diff-write-detection`）：
  - 伺服器那一側（`DiffHistory`、送出前的驗證 `check`、入口 `Net::ApplyDiff`、Kernel 的寫入序號）**都不動**，DI-6 照留。
  - 同檔：`Diff.hpp`（本份改 `Diffable` 的要求和註解，#510 改入口），`Replication.hpp` 的 `ReplicateDiff`（本份改簽名和 Client 的三個函式，#510 改 `check`），是同一個函式的不同段。
  - 本份以 `4b83f8933` 為基底，所以沒有衝突。
- **net 通道卡**（`v8-arch-gyo2-net-channels`，現在只有宣告）：它的兩個前提（同一個（實體, wire）的值走同一條通道；`Confirm` 和 `DiffReset` 在同一條有序通道）不受影響。協議 hash 的段落，它加 `:ch=…`、本份改 `c:` 的版本，互不干擾。
- **遊戲**：`HitLogCodec`、`HitLogDiffCodec`（`PvpWorld.cpp:272-311`）刪掉；`op` 的範圍檢查搬進 `HitLog::ApplyDiff`；`ReplicateDiff` 的呼叫（`PvpWorld.cpp:2272`）拿掉 codec。協議 hash 會變（兩端同一個建置，沒有影響）。
- **存檔**（save_version）：本份不碰。`FieldCodec` 是 net 的；存檔要不要用，等有點名的需求再看（RC 列一條）。

---

## 6. 測試

### 6.1 `FieldCodec`（`tests/common/net/FieldCodecTests.cpp`，新檔）

- **來回**：每種支援的型別（含巢狀：`vector<aggregate{optional<string>, array<enum,3>}>`），encode 再 decode 得到相同的值；浮點含 NaN 的 payload、-0.0、非正規數，逐位元比。
- **拒絕**：每一種「解碼時拒絕」的情況（第 3.2 節表）各一個，回 false，而且不讀出界。
- **簽名**：欄位的型別、個數、順序變了 → 簽名變；欄位改名 → 簽名不變（用兩個同構不同名的型別比）。
- **不可生成的型別**：`static_assert(!FieldEncodable<...>)` 逐項列（指標、`unordered_map`、有 private 成員的類別、C 陣列、空的 aggregate）。這是對機制邊界的測試，不是對作者的守衛。
- **欄位數**：1、2、31、32 個欄位的 aggregate 都能來回。

### 6.2 差分（`tests/common/net/DiffReplicationTests.cpp`）

- `Trail` 的手寫 codec 拿掉，改用生成的。母宣告的 T1～T22 全部照跑。
- DI-1 的比較：Client 基準的 `T` 用生成的 codec 編碼後，和伺服器那個索引的 bytes 逐 bytes 比（在 A 之下等價於比 `T`）。
- **T23（P1 的迴歸）**：8.2 的 `Gauge`（float、操作是加 0.004）。兩個 Client（無損、丟一半），結束時 Client 的 World、基準都和伺服器逐位元相同。
  - 在 A 之下寫不出有損的版本，所以這條測的是「生成的 codec 加上基準存 `T`，從頭到尾沒有東西捨入」。
  - 浮點的加法在同一台機器上算，結果一樣；跨平台不在這條的範圍（第 4 節 P2）。

### 6.3 遊戲（`tests/object_fps_pvp/`）

- 現有的 `HitLog` 測試照跑。
- 加一條：未知的 `op` 被 `ApplyDiff` 拒絕（原本由手寫 codec 擋）。

---

## 7. 突變（D184：只跑相關的）

- `FieldCodec`（約 8 條，新）：
  - vector 個數的上限檢查拿掉；optional 旗標不檢查；string 長度不檢查；
  - 浮點改成先轉 double 再寫（-0.0、NaN payload 會變）；aggregate 少寫最後一個欄位；
  - 簽名不含欄位順序；簽名不含容器的種類；enum 寫成 u8 而不是底層型別。
- 差分：
  - `sd-structure-overwrite`、`sd-kept-rebuild-skip` 的 find 換成新程式（E-a 已做）；
  - 新增 `sd-client-value-is-t`：每則套完再經 codec 來回一次。在 A 之下生成的 codec 是無損的，這條會變成**等價突變**（殺不掉）。照 D184 不加進目錄，在 dev_log 記理由。
- 遊戲：`ApplyDiff` 不拒絕未知的 `op`。
- 範圍：
  - 每批只跑相關的：新的、find 在改動範圍的、殺它的測試被改了的。DI-1 的比較方式改了，`sd-` 的 24 條要重跑。
  - Linux 上 935 條的完整重跑：等 #510 跟上後跑，開跑前找主會話排時段（P7）。

---

## 8. 改判定的檢證

改判定的地方有兩處：
- **DI-1 的比較**：從「基準的 bytes」改成「基準的 `T` 經生成的 codec 編碼後的 bytes」。
- **`Trail` 的 codec**：從手寫的換成生成的。

檢證者（Opus／high，不給它我的推論）要確認：
- 換成生成的 codec 之後，T1～T22 原本會失敗的情況仍然會失敗：用母宣告的 `sd-` 突變實際跑一遍，殺的數量不少於換之前。
- 生成的 `Trail` codec 和原本的手寫 codec 寫出的 bytes 相同，或至少一樣無損：用 T1 的隨機資料比對。

---

## 9. 分批、模型與檔位、估時、停止

上段（新的序列化機制、公開介面、wire）：不用小模型。純淨 Code Review：**Fable 暫停中（12-13 起），改用 Opus／high**，報告寫明是同一個模型。

| 批 | 內容 | 實作者 | 審查／檢證 | 估時 |
|---|---|---|---|---|
| EB1 `field_codec` | `FieldCodec.hpp`：aggregate 拆解、支援的型別、拒絕、簽名；6.1 的測試；7 的 `FieldCodec` 突變 | Opus／high（取欄位數的技巧是編譯時的小把戲，容易錯；拆解的上限與 SFINAE 局部用 xhigh 自查，**需要使用者同意才上 xhigh**，不同意就 high） | — | 8～11 h |
| EB2 `diff_uses_field_codec` | `ReplicateDiff` 拿掉 codec 參數、`Diffable` 要 `FieldEncodable`；Client 存 `T`（沿用 `a96fe2a6d` 的程式段）；`Diff.hpp` 的約定；6.2；`sd-` 突變更新與重跑 | Opus／high | 檢證者 Opus／high（第 8 節） | 5～7 h |
| EB3 `hitlog_field_codec` | 遊戲：刪兩個 codec、`op` 檢查搬進 `ApplyDiff`、6.3、遊戲突變 | Opus／high | — | 1～2 h |
| EB4 `docs_and_review` | 母宣告修訂 3（指向本份）、net 頁〈元件內差分〉與 D-5 的註記、RC、dev_log；純淨 Code Review 與修正；L1 三平台 | 文件 Opus／medium；修正 Opus／high | 純淨審查 Opus／high | 3～5 h |
| — | Linux 完整重跑（935 條） | 主會話排時段 | — | 不計（機器時間） |

- **合計約 17～25 h**，取中間值 **21 h**。8.6.4 估的是 18～27 h：E-a 已寫好的 Client 段落，加上 X4 (b) 的收回，大約省了 1～2 h。
- **停止條件**：
  - 合計超過 32 h（21 h 的 1.5 倍），或單一問題超過 2 h，就停下回報。
  - 若取欄位數的技巧在三平台中有一個編譯器不支援（MSVC 對 brace 初始化偵測的行為不同時），停下回報，不改用 (b)／(c) 的成員清單，因為那會漏欄位，等於放棄 E-b 的保證。
- **驗證**：本機 macOS 跑 net 與遊戲的測試；L1 三平台；相關突變在本機跑；完整重跑照 P7。

---

## 10. 要使用者決定的事

- **Q1（D-5）**：A 或 B（第 3.1 節）。**建議 A**：使用者選 E-b 而不是 E-a，差別就在「作者寫不出錯的 codec」；B 達不到這個保證。代價是 D-5 在差分路徑上被推翻，而且比 replicon 嚴（replicon 的差分路徑不收自訂函式，但型別的 `Serialize` 仍可手寫）。
- **Q2（知會，不用決定）**：Client 的基準改存 `T`，收回 X4 (b)（第 3.4 節）。

---

## 11. 未查、未確認

- Boost.PFR 的原始碼本機沒有，取欄位數的技巧照 C++17 的標準用法自己寫；它在 MSVC 上的已知問題沒有對照。EB1 開工時第一件事是在三平台的 L1 上確認這一點（第 9 節的停止條件）。
- Unreal UHT 沒有原始碼，第 2 節只寫做法，沒有出處。
- `std::map`、存檔用 `FieldCodec`：沒有點名的使用者，不做；列成 RC。
- 8.2 的 `Gauge` 重現在 A 之下的結果（伺服器和兩個 Client 都是 0.236）是推導，還沒有跑；EB2 的 T23 會實際跑。
