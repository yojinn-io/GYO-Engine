<!-- batch: 2026_12_12_gyo2_sync_diff -->
# 2026-12-12 net 的同步差分（作者定義的操作記錄）與 HitLog（`v8-arch-gyo2-sync-diff`）

Owner：任務卡「同步差分」（主會話開，local_2a57d7a5）。分支 `claude/gyo2-sync-diff-51bbdc`（開向 `gyo2`，PR #499）。作者 Opus 5.5／high。宣告：[net-sync-diff-declaration.zh-Hant.md](../architecture/target/v2/net-sync-diff-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：使用者 2026-12-12「Q1 A，Q2 A，下一件」（side chat 轉主會話，主會話對過 transcript；HANDOFF `v8-arch-gyo2-1212-approve-499-start`）。依據宣告修訂 1 `e6c9b6bb5`。估時 44 h、停止門檻 57 h。
2. Q2＝A 與「守機制，不防誤用」：直接寫是已核准的正規路徑，`Mut<T>::LastChanged()` 讓這條路徑算得對；「同一次呼叫裡，入口之後又直接寫」是 RC-NT15 已列的限界，不加防護（宣告開頭也記了）。**2026-12-13 改判**：使用者在合併前核准時判定 RC-NT15 是機制的缺口，見〈缺陷版〉。
3. 動工時 merge `origin/gyo2`（`dc6ac896e`），不 rebase。
4. 和 #498（Kernel 淨結果卡，同日動工）的檔案：它的宣告改 `World.cpp`（`ApplySync` 第 3～5 步）與 `Executor.cpp:641` 一帶，`Params.hpp` 只引用不改；本卡 S1 只改 `Params.hpp` 的 `Mut`。共用的只有 Kernel 的突變清單（`docs/architecture/plans/kernel/scripts/mutations.json`），兩邊都是加條目，合併時一般 merge 處理。
5. 算力：Mac（Intel，`test` preset）；L1 三平台由 CI 跑。

## S1 Kernel `Mut<T>::LastChanged()`

- `engine/ecs/kernel/include/engine/kernel/Params.hpp`：`Mut<T>` 加唯讀的 `LastChanged()`，回格的 `changed` 戳記（Bevy `DetectChanges::last_changed` 同名）。不改戳記規則，`Read()` 不動戳記、`Get()` 設成這次呼叫的戳記，照舊。
- 測試：`tests/common/kernel/ExecutorTests.cpp`「J-30: Mut::LastChanged reads the cell's changed stamp; Read keeps it, Get sets this call's」。stage A 的 `BumpTag` 寫一次並記下戳記，stage B 的 `LogLastChanged` 讀：`Get()` 前＝`BumpTag` 的戳記，`Read()` 之後不變，`Get()` 之後＝這次呼叫的戳記（＝`World::Stamps`），兩者不同。
  - 第一版測試用「兩次 Run 之間主機寫」，突變**存活**：主機在 Run 之間寫的戳記＝下一步的戳記（既有 J-30 的註解「A Host write in Ready carries the stamp the next step takes」），而被測的 System 剛好是第一步，所以格的戳記＝這次呼叫的戳記，分不出來。改成兩個 stage 的兩個 System 之後殺掉。
  - 這對入口的偵測沒有影響：入口比的是「`before` 和自己上次記的 `lastStamp`」，主機寫的戳記不等於上次呼叫的戳記，照樣偵測到（宣告 4.4 第 3 點）。
- 突變（D184）：`sd-last-changed-returns-call-stamp`（回這次呼叫的戳記而不是格的戳記），登記在 Kernel 的清單；1/1 killed（改測試後）。
- Kernel 的 ctest（`kernel.*`，57 個）全過（Mac Intel，`test` preset）。

## S2・S3 net 的送出與接收

S2 與 S3 改的是同一組檔案（`Replication.hpp`、`Replication.cpp`），一個 commit。

- **作者介面**（新檔 `engine/modules/net/include/engine/net/Diff.hpp`）：概念 `Diffable<T>`（`T::Diff` 可預設建構、可複製；`static bool T::ApplyDiff(T&, const T::Diff&)`；可選 `kHistoryLength`，預設 64）、`DiffHistory<T>`（`index`、`base`、`lastStamp`、環形的 `ring`＋`start`、`directWrites`；`kInSummary = false`）、入口 `Net::ApplyDiff(Mut<T>, Mut<DiffHistory<T>>, diff)`（宣告 4.4 的順序：先比戳記再看結果）、`RegisterDiffHistory<T>(registrar, name)`。
  - `RegisterDiffHistory` 多一個 `name` 參數（宣告 4.1 的寫法沒有）：Kernel 的元件要有名字，登記成 `DiffHistory:<name>`。
  - `ring` 用 `std::vector`＋起點，不用 `std::deque`：元件要能 nothrow move（W-8），MSVC 的 `deque` 移動建構不是 `noexcept`。
- **登記**：`NetEntry::ReplicateDiff<T>(name, codec, diffCodec, options)`。`Replicate<T>` 的本體抽成 `MakeComponentEntry<T>`，兩者共用；`ReplicateDiff` 換掉 `encode`（寫 `[form 0][index][T]`），加上 `ComponentEntry::Diff`（`check`、`state`、`encodeNewest`、`applyOperations`）。
- **伺服器**（`ReplicateOut`）：取快照前每個 diff 型元件跑 `check`（補歷史；`lastStamp` ≠ 格的戳記 → 清歷史、索引 +1）。結構送出時 `LedgerEntity` 帶上游標（現在的索引）；值的 part 逐 Peer 選形式（宣告 4.4）：游標＝索引 → 這個 wire 不送；窗內 → 送操作；其他 → 整份並記原因。`Components` 多收「這個 Peer 的選擇」，結構那條路給空的（同一個函式，不另寫一份）。`PendingPart` 帶 `DiffSent`，確認時推進游標。
- **確認的規則**（實作時補，宣告 4.5）：沒有游標時，只有整份的確認會建立游標，操作的確認不建。理由：`DiffReset` 之後在途的操作在 Client 因沒有基準被丟、那則照常確認；讓它建游標的話，伺服器會以為 Client 有那個索引，之後一直送套不上的操作。
- **`DiffReset`（`Kind = 8`）**：伺服器收到 → 拿掉那個游標、`askedWhole` 記一位、實體的 `confirmedStamp = 0`（整個實體的值重送，diff 型送整份，原因「Client 要求」）。
- **Client**：`NetReplicaState` 加 `diffBases`、`diffKept`（K3 的確認值歷史）、`diffAsked`、`diffResets` 與計數。結構裡的整份：生成、附上、替換、刪除、藏起先清那個實體的基準，拿掉的 wire 清它的基準，帶來的每個 diff 型 wire 設成基準。值裡的：`ResolveDiff` 照宣告 4.7 的表；有基準時先更新基準，再走既有的路（K3 inbox、`written` 比較、等待、apply）。沒有基準時，只有 Client 要過整份（`diffAsked`）的那個會收下值裡的整份（實作時補，宣告 4.7），其餘計 `MissingTarget`。
- **一則讀不完就不確認**：`ReadablePart` 先讀過一遍（長度、wire、diff 的形式），讀不完 → 計 `Malformed`、不套、不確認。
- **K3 確認值歷史的修剪**：每幀結尾，比 `latestConfirmed − depth` 舊的丟掉，但留其中最新的一份（之後晚到的、tick 在深度內的那則可能從它開始）。
- 驗證：`gyo_net_tests` 建置通過（本專案警告 0）；net 既有 22 個 ctest 全過（Mac Intel）。宣告第 8 節「net 既有測試裡讀不完的 part 也確認的斷言」：`git grep` 沒有這種斷言，該列不適用。

## S4 Engine 測試與 net 突變

新檔 `tests/common/net/DiffReplicationTests.cpp`（ctest 群組 `net.diff`，標籤 cpu）。

- **測試型別**：`Trail{vector<int32>}`，操作 `Push`、`PopFront(n)`（超過長度回 false）、`Set(i, v)`（超出範圍回 false）、`Clear`；`kHistoryLength = 8`（短歷史，讓「超窗」在幾個 tick 內出現；也順便測到可選的 `kHistoryLength`）。另有複製整份的 `Mark` 元件（只用來造「結構的 Change 帶整份 Trail」）。
- **伺服器劇本**：每 tick 每個 Trail 一個 `Push`，10 的倍數 `PopFront(2)`、7 的倍數 `Set(0, −t)`、45 的倍數 `Clear`；可另加直接寫、拿掉／加回、藏起、`Placed`、`Mark` 的加減、最後一個 Trail 刪除。
- **DI-1 的三種比法**（每個 Client 幀都比）：
  1. World 的值：Client 每個 Trail ＝伺服器在「Client 最後寫它的 tick」的 Trail（伺服器每 tick 在 `PostUpdate` 記一份）。
  2. 基準 bytes：Client 的 `diffBases` 每一筆，逐位元組等於伺服器在那個索引時的 codec bytes（伺服器每幀記「索引 → bytes」；同一索引出現兩個值也算失敗，`indexesReused == 0`）。這是宣告第 6.1 節「基準 bytes 逐位元組」的比法。
  3. K3 的 inbox：inbox 收下的每個 `(tick, 值)` ＝伺服器那 tick 的值。inbox 的 `At` 回「該 tick 以前最後一個值」，所以只比「和前一 tick 不同」的 tick（劇本每 tick 都改，兩 tick 的值必不同）；沒收到值的 tick（丟包後伺服器在之後的 tick 重送現值，MC-1 的既有行為）不比。
- **結尾的不變式**（每個測試）：`diffGaps == 0`；Client 只對自己有的 Trail 留基準，K3 的確認值歷史只對有基準的鍵留。
- **各情境的實作重點**：
  - T4：Client 停 12 幀不跑（不確認），超過 8 筆的窗。
  - T7：兩個 Client 掛在同一個 HubLink（一個 30% 丟包），伺服器每個 Trail 只有一份歷史。
  - T8：先 resync（換 Client World），再斷線重連（`Close`＋換 World，新連線、新帳本）。
  - T9：`PeerVisibility` 藏起再看到（亂數延遲）；`Placed` 的 Detach／Retain 兩種；另加一個確定性的情境：tick 39 的 datagram 固定延遲 6 步，晚於 40 的藏起才到，計 `MissingTarget`、不是斷層（亂數延遲的那個情境沒有自然出現這種晚到，所以另做）。
  - T10：伺服器換 World。Client 不換 World（產品自己決定怎麼處理通知），新 World 重用舊的實體 id 2、3；結尾比伺服器的每個 Trail。換 World 後的 5 幀不比 DI-1，理由見下面「觀察到的既有行為」。
  - T11：K3。宣告要求「不因 diff 多出回滾」：同一條 link（同種子）跑整份與 diff 兩次，Client 的 FixedUpdate 步數（含重跑）都是 658。
  - T12：值預算 40 bytes／tick，`valuesDeferred > 0`。
  - T13：沒有 diff 型的登記，hash 釘成固定字串；加上 `:diff=1`；一端整份、一端 diff → `ProtocolMismatch`。
  - T14／T17：直接用 Kernel 的 `Cell` 造 `Mut`，沒有 World。
  - T15：同一劇本、無損、170 幀，伺服器送出的 bytes：**整份 48,321、Diffable 24,693**（約 51%）。兩次結尾 Client 的 Trail 相同。
  - T16：`ReadablePart` 移到 `Net::Detail::ReadableValuePart`（宣告在 `Replication.hpp`），測試直接餵壞的 part（操作數 0、未知形式、未知 wire、尾端多餘、截短）；再從伺服器的 Connection 送一則形式壞掉的 part，Client 計 `Malformed`、那個 tick 不確認、之後 DI-1 照舊。
  - T19：同 tick 拿掉又加回、拿掉後下一 tick 加回、`Mark` 的加與減（結構的 Change 帶整份 Trail）、最後一個 Trail 在 130 刪除。
  - T20：伺服器在 35（一個 `Set`）之後不再寫；Client 的 diff codec 拒絕一次 `Set` → `DiffReset` 一次 → 伺服器原因「Client 要求」的整份一次。之後 Trail 不再變，所以整份只能靠 `confirmedStamp = 0` 送出。
- **觀察到的既有行為（不是本批造成，未改）**：
  1. 伺服器換 World 而 Client 不換時，舊 World 的實體留在 Client（整份複製也一樣）。契約是「通知 Client，由產品決定」，所以不改。
  2. 同一情境下，換代的那一幀有 1～2 個實體「`written` 記的是新世代的 tick，World 裡還是舊值」（整份複製時也出現，2/714）。只出現在 Client 不換 World 的情況，記在這裡，不在本卡處理。
- **為了突變補的測試**（第一輪突變後加的，見下面）：
  - 「exactly as many operations as the history holds…」：前後安靜、一 tick 一次推 8 筆（＝歷史長度）仍送操作，推 9 筆才整份。
  - 「K1 a whole Trail older than the client's value is not taken」：直接寫之後，tick 40 的整份固定延遲 6 步，比 tick 41 的整份晚到，要被當成舊值丟掉。
  - 「a Trail taken off for good…」：實體留著 `Mark`、Trail 在 70 拿掉不再加回；69 直接寫的整份延遲到拿掉之後才到，要計 `MissingTarget`、不留基準。
  - T10 加一條：換 World 之後，Client 的基準只屬於新 World 的 Trail。
  - 拿掉 `Mark` 用不到的 `operator==`（未使用函式的警告）。
- **突變**（`net_mutations.json` 的 `sd-*`，D184 範圍 A；證據 `build/evidence/v8-arch-gyo2-sync-diff/s4-net-mutations*.txt`）：
  - 第一輪 22 個：14 killed、7 survived、1 wrong_failure。
  - `sd-check-direct-write`（wrong_failure）：被 DI-3 的檢查（`indexesReused`，一個索引兩個值）抓到，訊息不在 expect 裡。把那句加進 expect。
  - `sd-window-boundary`、`sd-client-older-whole`、`sd-whole-without-base`、`sd-removed-keeps-base`、`sd-generation-keeps-base`：原本的情境走不到（T1 沒有剛好等於窗的差距；晚到的舊整份與拿掉之後才到的整份沒有確定性的情境；T19 的拿掉之後又加回、結構的整份蓋掉基準；T10 的新 World 重用了舊的編號）。補上面的測試，改 cases／expect。
  - `sd-client-skip`：T1 無延遲，伺服器的游標每次都等於 Client 的基準，跳過的那幾筆是 0。cases 加 T2 T3（有延遲，游標落後於基準）。
  - `sd-confirm-max`（確認不取 max，游標可能往回走）：第一輪的 cases 是 T2 T3 與 T7，存活。
    - 起初判為等價、從目錄拿掉，理由是值照樣對、只多送 bytes。
    - 改判定的檢證者指出兩點：
      - 這不是嚴格的等價。`diffOps`、`StaleValue`、`diffHistoryRebuilt`、整份的計數都會變。
      - 宣告第 7 節列了它，實作者不能自己判等價。
    - 所以改成殺掉它：測試台每幀記每個 Peer 每個（實體, wire）的游標，往回走就計數，`CheckEnd` 要求 0（`[sd-cursor-forward]`）。突變放回目錄，cases 是 T2 T3 與 K1，結果見下面〈審查後的修正〉。
  - 第二輪：上面 7 個 7/7 killed。
  - 宣告列了、沒做成突變的兩個（理由也寫進 `net_mutations.json` 的 description）：
    - 「拿掉 `T` 時歷史留著」：沒有任何程式會刪歷史，做成突變得「加程式」。守它的是 `CheckEnd` 的 `indexesReused == 0`：歷史若重來，同一個索引會對到兩個值。T19 走到這條路。
    - 「基準先更新的順序」：要讓這個順序有影響，必須有一則超出回滾深度（或 `written` 較新）、但索引比基準新的值晚到。伺服器對沒確認的改變每個 tick 重送（`changedMask` 看 `confirmedStamp`），所以同一個實體較新的值一定先到，基準已經前進，晚到的那則是舊值。
      - 這是推論，沒有用突變確認。使用者核定等價：「做不出還留著測試幹什麼？」（HANDOFF `v8-arch-gyo2-1212-499-baseline-order-mutation-equivalent`）；宣告修訂 2 把它從第 7 節拿掉。
      - 若真的出現，抓它的是 DI-4 的 `diffGaps == 0`（下一則操作從舊基準之後開始），不是 DI-1 的基準 bytes（基準沒前進時，bytes 仍等於伺服器在那個索引的值）。
      - 起初寫「不是一處 find／replace 改得出來」不對：執行器支援多行的插入。
  - 本批的改動讓 3 個既有突變的 find 對不上（`nt-ledger-at-send`、`nt-first-message-epoch-unchecked`、`nr-relationship-stamp-unset`：帳本與 `LedgerEntity` 多了游標、世代換時多清 diff 狀態）。find 改成現在的程式，replace 的意思不變，3/3 killed。
- 驗證：`gyo_net_tests` 的 diff 群組 25 個測試案例全過；`ctest -R '^net\.'` 23 個群組全過（Mac Intel）。

## S5 遊戲：`HitRecord` → `HitLog`

- **型別**（`world/Components.hpp`）：`Hit{tick, attacker, part}`；`HitLog{vector<Hit> hits}`，操作 `Diff{Add, Clear}`，`ApplyDiff` 兩種都回 true；`Count()`、`Last()`（沒有命中時 `nullptr`）。歷史長度用預設 64（一命的命中數遠少於 64，超窗只在 Client 很久沒確認時出現，退整份）。
- **codec**（`PvpWorld.cpp`）：整份＝`u32 筆數`＋每筆 `kHitBytes`＝17 bytes（tick u64、attacker u64、part u8）；讀之前比剩下的長度，筆數不合就 false。操作＝`u8 op`＋一筆（`Clear` 也帶一筆、內容不用，讓長度固定）。版本都是 1。
- **寫入**：`JudgeShots` 每次命中 `Net::ApplyDiff(…, Add)`；`RespawnPlayers` 新一命 `Net::ApplyDiff(…, Clear)`。兩個 System 各多一個 `Query<Write<DiffHistory<HitLog>>>`。生成時 `HitLog{}`。
- **登記**：authority 照舊登記 `HitLog`（進 digest）；有網路的 World `ReplicateDiff<HitLog>("HitLog", …)`，沒有網路的（Local World）`RegisterDiffHistory<HitLog>`（入口在歷史是空的時只套用）。
- **讀的地方**：
  - `AnimationInputOf` 讀 `Last()`（受擊動畫看最後一次命中）。
  - `HitMarks::KilledBy` 讀被害者 `Last()` 的 tick 與攻擊者（擊殺標記，判定照舊）。
  - `match_main` 的統計用 `Count()`。
- **受擊回饋**（`present/HitFeedback`）：
  - `LifeHitRecord` 改成 `{lifeGeneration, attackers}`：每一筆命中一個（攻擊者的位置，可能沒有）。
  - `Observe` 對每一筆新的命中各開一個方向；`HitFeedbackSample::directions` 是清單。
  - `ClientWorld` 的 `HitDirection` 畫每一個方向。
  - 原本一個 `HitRecord` 只留最後一個攻擊者，同一 tick 兩人命中只會畫一個方向；現在各畫一個。這是本批要的行為（宣告第 5 節）。
- **新的測試**：
  - `WorldTests`「each hit of a life is added to the HitLog through Net::ApplyDiff…」：`Session(2, 4)`，4 次身體命中。
    - `[pvp-hitlog-add]` 一命 4 筆；攻擊者、部位、tick 遞增；
    - `[pvp-hitlog-entry]` Match 的 `DiffHistory<HitLog>::directWrites == 0`（`JudgeShots` 經入口）；
    - `[pvp-hitlog-client]` 兩個 Client 的清單＝Match 的；
    - `[pvp-hitlog-clear]` 復活後清空，`RespawnPlayers` 也經入口，Client 跟著清空。
  - `WorldTests`「two shooters hit one player in the same step…」：`Session(3, 4)`。
    - 目標選「到另外兩人距離和最小」的玩家。出生點三人在同一條線上，第一版選錯目標，另一發被中間的人擋下，只命中一次；這樣選，兩發都不經過另一名射手。
    - 另外兩人同一步開火：`[pvp-hitlog-two]` 兩筆、同一 tick、攻擊者是那兩人；`[pvp-hitlog-two-client]` 三個 Client 都有兩筆。
  - `LocalTests`：Local World 的玩家死掉、清單裡有一筆，復活後 `[pvp-local-hitlog-clear]` 清空；沒有 `DiffHistory`（沒有網路就不記）。
  - `HitFeedbackTests`「each new hit points at its own attacker」：`[pvp-hit-direction-each]` 一個狀態帶兩筆新的命中，畫兩個方向（東與北）。
  - `HitMarkTests`：`[pvp-kill-last-hit]` 擊殺看最後一筆；空的清單不是擊殺。

### 改判定的檢證（宣告第 8 節）

| 項目 | 守的性質 | 緩的面 | 緊的面 | 誰接著守 | 證據 |
|---|---|---|---|---|---|
| `HitMarkTests.cpp` 的 `HitBy` | 擊殺標記看「最後一次命中」的 tick 與攻擊者（照舊） | 無 | 造 3 筆，只有最後一筆是擊殺的那一擊（原本只能造一筆） | 原斷言＋`[pvp-kill-last-hit]`。突變 `pvp-kill-any-attacker`（find 改成 `last->…`）守的是「攻擊者」這個條件；「最後一筆」由審查後加的 `pvp-kill-not-last`（改讀第一筆）守 | 本節突變結果、〈審查後的修正〉 |
| `HitFeedbackTests.cpp`（24 處 `Observe`） | 新的命中開始一次效果、新一命不重播、死了不播、重複或晚到的狀態不重播（斷言照舊，輸入改成清單） | 無：`Observe` 不再收「一個攻擊者」，改從每一筆讀；舊的方向斷言改讀 `directions[0]`，值不變 | 每一筆新的命中各一個方向（`[pvp-hit-direction-each]`） | 原斷言；突變 `pvp-hit-direction-last-only`、`pvp-hit-direction-not-drawn`。行為上的改變：以前新的命中會換掉舊的方向（`attackerBearing_.reset()`），現在各方向累積、各自從自己的時間淡出。舊測試沒有斷言「換掉」，所以不算放鬆；新的行為由 `[pvp-hit-direction-each]` 的 `alpha` 斷言守。另外 `Observe` 拿掉 `noexcept`（要配置記憶體） | 本節突變結果 |
| `ClientTests.cpp` 的兩處 Match 寫入、Client `Count() == 1` | Match 的命中到得了 Client（照舊） | **和宣告不同**：宣告寫「改經入口加一筆」，實作是測試從 System 外直接 `push_back`（World 的 `GetMut` 不是 `Mut<T>`，沒有入口可用）。直接寫是核准的路徑（Q2），伺服器偵測後送整份，所以這兩個測試改成守「直接寫的值到得了 Client」；「經入口」由 `[pvp-hitlog-entry]` 守 | 無 | `[pvp-hitlog-client]`（經入口的那條）；net 的 T5、T6（直接寫） | 測試名與標籤 |
| 機械改名（`CorePvpScript`、`Corpse`、`Inventory`、`Pickup`、`Safehouse`、`Switch`、`WorldTestSupport`、`WorldTests`） | 判定不變：`hits` 計數→`Count()`，`tick`／`attacker`→`Last()->…`（先 `REQUIRE(Last())`） | 無 | 多了 `REQUIRE(Last() != nullptr)` | 原斷言 | git diff |

### 突變與驗證

- `games/object_fps_pvp/docs/mutations.json`（證據 `build/evidence/v8-arch-gyo2-sync-diff/s5-pvp-mutations.txt`），7/7 killed：
  - 新的 5 個：`pvp-hitlog-add-nothing`（加的那一筆沒放進去）、`pvp-hitlog-clear-nothing`（清空沒清）、`pvp-judge-direct-write`（`JudgeShots` 直接寫、不經入口）、`pvp-respawn-direct-write`（`RespawnPlayers` 直接寫）、`pvp-hit-direction-last-only`（受擊回饋只指向最新一筆的攻擊者）。
  - 本批改動讓 2 個既有突變的 find 對不上，find 改成現在的程式，replace 的意思不變：`pvp-hit-direction-not-drawn`（`HitDirection` 改收方向的清單）、`pvp-kill-any-attacker`（改讀 `Last()`）。
- `Clear` 的操作補上 `Hit{}`（`-Wmissing-field-initializers` 警告）。
- 驗證：全建置無警告；`ctest -R 'object_fps_pvp|pvp'` 19 個群組全過（Mac Intel）。

## S6 文件

- `net.zh-Hant.md`：
  - 第 8 節加〈元件內差分〉小節：作者介面、直接寫、選形式、確認、Client、讀不完不確認、K3、斷層、協議 hash、不變式、量、第一個使用者、守衛。
  - RC 表加 RC-NT15～19。Q2＝A，所以沒有 RC-NT20。
  - 頁首的更新紀錄加一筆。
  - 都標「實作，最終文字在合併前核准定稿」。
- `rebuild-batch-plan.zh-Hant.md`：
  - 機制樹的同步差分那一行、〈後續小事〉的「Engine 的同步差分機制」那一列：寫上核准與 PR #499。
  - 照宣告第 4.11a 節：「net 結構更新帶全部複製元件」寫回查證結果，觸發條件寫成檔名；「網路複製的外來編號」標已完成（net D-4）。
  - 「`Handshake.cpp:95` 自己轉 hex」那一列不碰（本批不動）。

## 審查

範圍 `b91ce04eb..ea70efde0`（merge gyo2 之後的本卡改動）。純淨 Code Review 用 Fable 5.2／high（機制級；只給 git 範圍）；改判定的檢證者 Opus／high。

### 純淨 Code Review 的指摘與處置

| 指摘 | 處置 |
|---|---|
| B1 同一次 System 呼叫裡、入口之後的直接寫偵測不到（戳記每次呼叫一個） | **本批不改**：當時視為使用者在 Q2 核准的限界 RC-NT15。審查者不讀文件，所以當 blocker 報。它提的替代（A 只准經操作改；B 每格寫入計數）會推翻 Q2＝A 或改 Kernel。**2026-12-13 使用者改判為缺陷，另開修正卡，見〈缺陷版〉** |
| S1 Client 的 diff 狀態在 side map；`ForgetDiff`／`ForgetDiffs` 不清 `diffAsked` | 漏清的那一處**修了**。side map 的設計照宣告 4.7，不改；改成 component 列入下面的候選 |
| S2 `ReadableValuePart` 和 `ApplyValues` 各讀一次 part | 不改：宣告 4.7「讀不完不確認」的做法。改成「先 parse 成結構再套用」列入候選 |
| S3 `DiffHistory` 出現在遊戲 System 的簽名 | 不改：宣告 4.1，照 replicon（歷史是 component、入口要兩個存取）。包成一個 SystemParam 列入候選 |
| S4 `kHistoryLength` 只檢查 `>= 1`，65536 被截成 0 | **修了**：`static_assert` 加上限 65535；預設值有名字 `kDefaultHistoryLength` |
| S5 不比操作與整份的大小 | 不改：RC-NT17（replicon 同） |
| S6 `DiffReset` 把整個實體的確認點歸 0，不驗 wire | 不改：宣告 4.8。`askedWhole` 只用來標原因，不會讓伺服器多送；確認點歸 0 的效果和一則確認丟失相同，Client 不確認本來就會讓伺服器重送 |
| S7 `DiffHistory` 欄位全公開，`Reset(1／2)` 的意思在呼叫端 | 不改：宣告 4.4 的形。收成有名字的方法列入候選 |
| S8 選形式的邏輯長在 `ReplicateOut` 裡；`DiffChoice::whole` 存兩份 | 不改，列入候選（抽成純函式） |
| S9 驗證每幀對每個歷史都 `Modify`（每幀都蓋戳記） | **修了**：先 `Read` 比戳記，不同才 `Modify` |
| S10 `HitLog` 的 17 bytes 沒有名字；無上限；`Clear` 帶空的一筆 | 17 **修了**（`kHitBytes`，由欄位大小算）。一命的命中數由傷害規則限制；`Clear` 帶固定長度是 codec 的選擇。都不改 |
| S11 `LifeHitRecord` 的音效路徑每幀造全是 `nullopt` 的清單；淡完的方向不刪 | 不改：一命的命中只有幾筆，量不到成本 |
| nit 若干 | 不改 |

### 改判定的檢證的指摘與處置

- `sd-confirm-max`：見 S4 節。**改成殺掉它**（`[sd-cursor-forward]`），不判等價。
- 「基準先更新的順序」：守護者寫錯（應是 DI-4 的 `diffGaps`），「改不出 find／replace」的理由不對。S4 節已改寫。當作等價的推論交使用者，使用者核定等價（`v8-arch-gyo2-1212-499-baseline-order-mutation-equivalent`），宣告修訂 2。
- 「拿掉 `T` 時歷史留著」：守護者補上 `indexesReused == 0`。
- `[pvp-kill-last-hit]` 沒有專屬突變：加 `pvp-kill-not-last`。
- 受擊回饋從「換掉」改成「累積」：S5 表補一句。
- `net_mutations.json` 的 description 補「沒加入的與理由」「為新程式改寫 find 的」。
- 其他項目檢證成立（`HitBy`、`HitFeedback` 24 處、`ClientTests` 的直接寫、機械改名、讀不完不確認、協議 hash）。

### 審查後的修正

- 程式：`Diff.hpp`（`kHistoryLength` 上限、`kDefaultHistoryLength`）；`Replication.hpp`（驗證先讀再寫）；`Replication.cpp`（`ForgetDiff`／`ForgetDiffs` 清 `diffAsked`）；`PvpWorld.cpp`（`kHitBytes`）。
- 測試：`DiffReplicationTests.cpp` 的測試台記游標、`CheckEnd` 要求 `cursorsBack == 0`。
- 突變：`sd-confirm-max` 放回；`sd-check-direct-write` 的 find 改成新的驗證；加 `pvp-kill-not-last`。結果：`sd-confirm-max`、`sd-check-direct-write` 2/2 killed；`pvp-kill-not-last`、`pvp-kill-any-attacker` 2/2 killed（證據 `review-*-mutations.txt`）。
- 驗證：建置無警告；`ctest -R '^net\.|object_fps_pvp|pvp'` 42 個群組全過（Mac Intel）。

### L1

- run 48945935135（`8ddc70d3d`）：macos-arm64 過；linux-x64 與 windows-x64 都因測試檔的警告失敗（CI 把警告當錯誤）。
  - GCC：`Options` 的 `placed` 沒有預設值，指定初始化時漏掉就警告（`-Wmissing-field-initializers`）。用 L1 的 Linux 工具鏈映像（GCC 14）確認過：成員有預設值時不警告。
  - MSVC：`Converged()` 的區域變數 `server` 遮蔽了成員（C4458）。
  - 修法：`placed = std::nullopt`；區域變數改名 `serverTrails`。只改測試檔，行為不變，所以完整重跑（以 `8ddc70d3d` 為 head）的結果仍適用。
- run 48950535246（`6628cad4d`）：三平台都過。
- 之後的 `dc286271d` 只改宣告、突變清單的 description 與 dev_log，沒有再跑 L1。

### 合併前的完整重跑

- 在 Linux 主機上跑（`container_run.py`，`docker --context gyo-linux`，L1 的 Linux 工具鏈映像 g++-14）。head `8ddc70d3d`，base `b91ce04eb`，範圍 changed-files，6 段。
- 結果 VALID：654 個突變裡 653 個 killed，survived 0，wrong_failure 1（`we-j12-fetch-side-effect`）。證據在 `build/evidence/v8-arch-gyo2-sync-diff/sync-diff-full/`（`summary.txt`、`classification.txt`）。
- `we-j12-fetch-side-effect`（Kernel 清單，改 `ResMut` 的建構子）：
  - 整批重跑、在 head 單獨重跑、在 base 單獨重跑，三次都是 wrong_failure，所以不是本批造成的。本批 S1 只改了 `Mut<T>`。
  - 它在 07:44:55Z 結束，不在主機被搶 CPU 的時段（11:13～11:42 UTC）。在那個時段結束的突變都是 killed。
  - 不在本卡處理，列入下面的待開卡清單。
- `8ddc70d3d` 之後的 `6628cad4d`（只改測試檔的警告）與 `dc286271d`（只改文件與 description）不影響這次的結果。

## 缺陷版（2026-12-13）

- **PR #499 以缺陷版合併**。使用者在合併前的逐件核准中，看到純淨 Code Review B1（RC-NT15），判定這是**機制的缺口，不是可接受的限界**，決定另開修正卡（HANDOFF `v8-arch-gyo2-1213-diff-write-detection-card`）。
- **缺陷**：同一次 System 呼叫裡，先經 `Net::ApplyDiff`、再直接寫同一個元件時，兩次寫入拿到同一個戳記，伺服器偵測不到那次直接寫。
  - 程式位置：入口把 `lastStamp` 設成這次呼叫的戳記（`Diff.hpp` 的 `ApplyDiff`），送出前的驗證比較 `lastStamp` 和格子的戳記，相等就跳過（`Replication.hpp` 的 `ReplicateDiff` 裡的 `check`）。
  - 伺服器只送那筆操作，Client 的值就少了那次直接寫的改動，沒有錯誤也沒有計數。
  - 之後經入口的操作套在少了改動的值上，也補不回來。只有因為別的原因送整份時才補上：之後在另一次呼叫裡直接寫、超窗、結構更新、`DiffReset`。
  - 以前寫的「值會錯到下一次整份」不對：下一次整份可能永遠不會來。
- **現況**：遊戲寫 `HitLog` 的只有 `JudgeShots`、`RespawnPlayers` 兩處，都經 `N::ApplyDiff`，所以現在的遊戲踩不到。
- **修正卡**：`v8-arch-gyo2-diff-write-detection`。
- **本卡的處理**：只改文件，不動程式。改了 net 頁的 RC-NT15 與〈元件內差分〉的直接寫那一點、本 dev_log、PR 本文、合併前核准頁的 ★1。宣告 4.12 是當時核准的文字，不改。

## 待開卡清單

（批次表〈後續的觸發與開卡〉第 1 項，2026-12-12 起）

| 項目 | 觸發條件 | 備註 |
|---|---|---|
| 伺服器換 World 而 Client 不換時：(1) 舊 World 的實體留在 Client；(2) 換代那一幀有 1～2 個實體「`written` 記新世代的 tick，World 裡還是舊值」（S4 的「觀察到的既有行為」；整份複製也一樣，不是本批造成） | #499 合併後 | 可能併入「World 世代接收端閘門」卡（主會話 2026-12-12 回覆 S4 時指出），主會話核准時對照那張卡的 brief 判斷。程式在 `engine/modules/net/src/Replication.cpp` 的世代處理 |
| 同步差分的結構整理（純淨 Code Review S1、S2、S3、S7、S8）：Client 的 diff 狀態改成 component、值的 part 先 parse 成結構再套用、入口包成一個 SystemParam、`DiffHistory` 收成有名字的方法、選形式抽成純函式 | #499 合併後，下一次動 `engine/modules/net/include/engine/net/Diff.hpp` 或 `engine/modules/net/src/Replication.cpp` 值路徑的批 | 審查者提的整理，不是缺陷；要不要開卡由主會話判斷 |
| Kernel 突變 `we-j12-fetch-side-effect` 是 wrong_failure（被殺了，但失敗訊息不符合 expect `world\.Stamps<Tag>\(1\)\->second\ ==\ 1`）。在 base `b91ce04eb` 也一樣，不是本批造成的 | #499 合併後，或下一次動 `docs/architecture/plans/kernel/scripts/mutations.json` 的批（例 #498） | 要查現在是哪個斷言殺了它，再改 expect 或 cases。證據 `build/evidence/v8-arch-gyo2-sync-diff/sync-diff-full/classification.txt` |

## 收尾

- 估時 44 h，在估時內；未碰停止條件。
- 已完成：L1 三平台、純淨 Code Review、改判定的檢證、Linux 主機上的完整重跑、PR 本文改成實作的內容。
- 等使用者說「合併」；合併後對照 `origin/gyo2` 核對有沒有殘留。
