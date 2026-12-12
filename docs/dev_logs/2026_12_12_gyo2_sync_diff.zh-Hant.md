# 2026-12-12 net 的同步差分（作者定義的操作記錄）與 HitLog（`v8-arch-gyo2-sync-diff`）

Owner：任務卡「同步差分」（主會話開，local_2a57d7a5）。分支 `claude/gyo2-sync-diff-51bbdc`（開向 `gyo2`，PR #499）。作者 Opus 5.5／high。宣告：[net-sync-diff-declaration.zh-Hant.md](../architecture/target/v2/net-sync-diff-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：使用者 2026-12-12「Q1 A，Q2 A，下一件」（side chat 轉主會話，主會話對過 transcript；HANDOFF `v8-arch-gyo2-1212-approve-499-start`）。依據宣告修訂 1 `e6c9b6bb5`。估時 44 h、停止門檻 57 h。
2. Q2＝A 與「守機制，不防誤用」：直接寫是已核准的正規路徑，`Mut<T>::LastChanged()` 讓這條路徑算得對；「同一次呼叫裡，入口之後又直接寫」是 RC-NT15 已列的限界，不加防護（宣告開頭也記了）。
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
  - **`sd-confirm-max` 判為等價，從目錄拿掉**。確認不取 max 時，游標可能往回走。往回走之後：
    - 伺服器從較舊的游標送操作，Client 跳過已有的那幾筆，值照樣對；
    - 舊到超出窗或早於直接寫的，送整份，Client 只收比基準新的整份，值照樣對；
    - `DiffReset` 之後游標已拿掉，舊的確認不建游標。
    差別只在多送的 bytes，沒有穩定可斷言的量。
  - 第二輪：上面 7 個 7/7 killed。
  - 宣告列了、沒做成突變的兩個：「拿掉 `T` 時歷史留著」沒有對應的程式行（歷史跟著實體，拿掉 `T` 時由下一次驗證的戳記比較處理），行為由 T19 與上面「taken off for good」守；「基準先更新的順序」不是一處 find／replace 改得出來的，由 DI-1 的基準 bytes 檢查守。
  - 本批的改動讓 3 個既有突變的 find 對不上（`nt-ledger-at-send`、`nt-first-message-epoch-unchecked`、`nr-relationship-stamp-unset`：帳本與 `LedgerEntity` 多了游標、世代換時多清 diff 狀態）。find 改成現在的程式，replace 的意思不變，3/3 killed。
- 驗證：`gyo_net_tests` 的 diff 群組 25 個測試案例全過；`ctest -R '^net\.'` 23 個群組全過（Mac Intel）。

## S5 遊戲：`HitRecord` → `HitLog`

- **型別**（`world/Components.hpp`）：`Hit{tick, attacker, part}`；`HitLog{vector<Hit> hits}`，操作 `Diff{Add, Clear}`，`ApplyDiff` 兩種都回 true；`Count()`、`Last()`（沒有命中時 `nullptr`）。歷史長度用預設 64（一命的命中數遠少於 64，超窗只在 Client 很久沒確認時出現，退整份）。
- **codec**（`PvpWorld.cpp`）：整份＝`u32 筆數`＋每筆 17 bytes（tick u32、attacker u64、part u8）；讀之前比剩下的長度，筆數不合就 false。操作＝`u8 op`＋一筆（`Clear` 也帶一筆、內容不用，讓長度固定）。版本都是 1。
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
| `HitMarkTests.cpp` 的 `HitBy` | 擊殺標記看「最後一次命中」的 tick 與攻擊者（照舊） | 無 | 造 3 筆，只有最後一筆是擊殺的那一擊（原本只能造一筆） | 原斷言＋`[pvp-kill-last-hit]`；突變 `pvp-kill-any-attacker`（find 改成 `last->…`） | 本節突變結果 |
| `HitFeedbackTests.cpp`（24 處 `Observe`） | 新的命中開始一次效果、新一命不重播、死了不播、重複或晚到的狀態不重播（斷言照舊，輸入改成清單） | 無：`Observe` 不再收「一個攻擊者」，改從每一筆讀；舊的方向斷言改讀 `directions[0]`，值不變 | 每一筆新的命中各一個方向（`[pvp-hit-direction-each]`） | 原斷言；突變 `pvp-hit-direction-last-only`、`pvp-hit-direction-not-drawn` | 本節突變結果 |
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

## 待開卡清單

（批次表〈後續的觸發與開卡〉第 1 項，2026-12-12 起）

| 項目 | 觸發條件 | 備註 |
|---|---|---|
| 伺服器換 World 而 Client 不換時：(1) 舊 World 的實體留在 Client；(2) 換代那一幀有 1～2 個實體「`written` 記新世代的 tick，World 裡還是舊值」（S4 的「觀察到的既有行為」；整份複製也一樣，不是本批造成） | #499 合併後 | 可能併入「World 世代接收端閘門」卡（主會話 2026-12-12 回覆 S4 時指出），主會話核准時對照那張卡的 brief 判斷。程式在 `engine/modules/net/src/Replication.cpp` 的世代處理 |

## 收尾

- 估時 44 h，到 S6 為止在估時內；未碰停止條件。
- 還沒做：
  - L1 三平台（draft PR 要手動 dispatch）；
  - 純淨 Code Review（Fable／high，只給 git 範圍）；
  - 改判定的檢證者（Opus／high）；
  - Linux 主機上突變的完整重跑（`docker --context gyo-linux`）；
  - 更新 PR 本文。
