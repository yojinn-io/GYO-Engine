<!-- batch: 2026_12_09_gyo2_animation_pure_review_1 -->
# 2026-12-09 動畫 Profile 線 純淨 Code Review①（Engine：M1～M2b）的處置（`v8-arch-gyo2-animation-profile` review-1）

Owner：「任務卡」動畫 Profile 實作（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-animation-profile-51a111`（PR #462，開向 `gyo2`）。審查 `pure-code-reviewer`（Fable 5.2／high，照 navigator 不另徵同意）；處置 Opus 5.5／high。

## 前提

1. 宣告 `docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md` 修訂 1 第 6.5 節：純淨 Code Review 分兩次，①給 Engine 的 git 範圍（M1～M2b），預算「審查與處置 3 小時」。
2. 審查的 prompt 只寫範圍：M1 `3d56045f4` 在 `model` 的改動（`Mask.hpp`／`Mask.cpp`、`Animation.hpp`／`Animation.cpp`、`tests/common/model/AnimationTests.cpp`），`engine/modules/animation/`、`engine/modules/animation_model/` 全部，`tests/common/animation/`、`tests/common/animation_model/` 的 `.cpp`、`.hpp`。
3. 報告全文：主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/review-1/pure-review-1.md`。結論：must 0、should 14、nit 13；沒有明顯的邏輯錯誤，依賴方向乾淨。

## 處置的判準

- 小、確定、不動已核准設計的：這次就改。
- 指向已核准設計的（使用者的決定或宣告寫明的形狀）：不改，轉主會話，附審查的論點與別家對照，由使用者決定要不要重開。
- 改的是公開型別的大形狀、超過這次預算的：記為後續候選，寫成本與理由。
- 誤用的檢查（AGENTS §3「誤用を防ぐためのガードは足さない」）：不加。

## should

| # | 審查的論點 | 處置 |
|---|---|---|
| S1 | `double` 的時鐘在循環取模之前被縮成 `float`；`Phase` 在 `double` 取小數，`Seconds` 不是 | **改**：`SampleInto` 在 `Loop` 時先以 `double` 取模再轉 `float`（`Evaluate.cpp`）。新測試「時鐘跑了三天又 0.3 秒＝0.3 秒的姿勢」；新突變 `am-loop-wrapped-as-float`。M2b 設計審查 N10 把這點寫成「已知限制（M0 基準要逐位元重現）」；重看宣告第 8 節，M3 的基準比較照 Q5 的容許誤差判，沒有逐位元的要求，所以那個理由不成立，推翻自己的處置。場景 1、2 的期望值改成同樣以 `double` 取模後的時刻取樣（`t` 超過 1 秒的兩個時刻；性質「單層單規則＝片段在那一刻的取樣」不變） |
| S2 | 嚴格讀 JSON 的整組函式在兩個 codec 逐字重複，`timeline` 是第三份 | **後續**：併進 M2b dev_log 的後續 S8（共用到 `json` Module），範圍擴大到三個 codec 與錯誤傳遞。動到 `timeline`，不在這條線 |
| S3 | Loader 樣板重複；型別名字串在同一個 header 寫兩次 | **改一半**：三個 loader 的 `kTypeName` 改取 `Asset::AssetTypeName<Output>::value`，型別名只剩一個來源。Loader 樣板（`JsonDocumentLoader<…>`）併進後續 S8；`TimelineLoader` 同樣寫兩次，也留給 S8 |
| S4 | `CanonicalBytes` 只有測試在用，靠手動列舉欄位 | **不改**：宣告第 4.3 節，M3 的 `CharacterDigest` 收它（跨行程比對，`operator==` 做不到）。漏列欄位的風險在 M3 接 digest 時再看 |
| S5 | 用「tag＋只在某 tag 下有效的欄位」取代 sum type | **後續候選**：改的是 `ProfileDocument`、`CompiledProfile` 的公開型別，牽動 codec、Compile、Resolve、`CanonicalBytes`，估 4～6 小時，超過這次預算。轉主會話 |
| S6 | 同層的順序裡「寫了幾個維度」是語法上的計數，寫一個涵蓋全部值的維度就能提高排名 | **不改，轉主會話**〔**使用者核定：維持**（2026-12-09，原話「#462 三題維持」，HANDOFF `-1209-462-s6-s7-s13-keep`）〕：具體度與平手規則是使用者 2026-12-08 Q3 的決定（宣告第 3.2、4.1 節）。別家：CSS 的 specificity 也是語法計數（`:is()` 寫滿也加分），Unity、Godot 沒有具體度。審查提的替代：只用 priority、或以集合的真子集判特定性 |
| S7 | 壓制以「層對層」的靜態圖判循環：兩條不會同時成立的規則互壓也算循環；`"*"` 實際只能出現在一層 | **不改，轉主會話**〔**使用者核定：維持**（2026-12-09，原話「#462 三題維持」，HANDOFF `-1209-462-s6-s7-s13-keep`）〕：宣告第 4.1 節第 4 點寫明「壓制關係無循環，照編譯時的拓撲順序套」。這是真的限制（例：死亡與表情動作分在兩層、都寫 `"*"`、條件互斥，會被拒）。改成逐規則要以可同時成立的規則對判循環，執行時的套用順序也要跟著改 |
| S8 | `Condition` 的位元佈局（每 word 64 位）寫在 Compile 與 Resolve 兩處 | **改**：`Condition` 加 `kBitsPerWord`、`WordsFor`、`Set`、`Has`，Compile 與 Resolve 只呼叫它們 |
| S9 | ID 的強型別只做一半；兩份測試各寫了一個相同的 `Input` builder | **M3 再判**：第一個真正的使用者是 M3 的「遊戲狀態 → `ResolveInput`」函式；那時看它需要的形狀，再決定收進 `animation` |
| S10 | 固定容量的序列手寫兩次，容量要傳兩次，`+ 1` 藏在實作裡 | **後續候選**：`LayerFade`、`PlanLayer` 是公開型別；改成共用的固定容量序列約 2 小時，牽動淡出的突變。轉主會話 |
| S11 | `Evaluate` 的參數必須來自同一次 `Bind`，只檢查大小，沒查索引；`sampleCount == 0` 仍讀 `samples[0]` | **不改**：索引的檢查是誤用的守衛（AGENTS §3）。`Resolve` 寫的條目至少一個取樣；手寫的 Plan 是呼叫端的程式錯誤 |
| S12 | `CheckCoverage` 只用 Model 的型別、重算 `unmatchedTarget` 已有的資料、共用錯誤碼、參數名 `binding` 易讀錯 | **改一半**：參數改名 `names`。不改用 `unmatchedTarget`：`Retarget.hpp` 寫明呼叫端在 retarget 前會拿掉不要的綁定，拿掉的節點不在 `unmatchedTarget` 裡，所以要看 `bindings`（審查的第 2 點不成立；理由寫進 `Binding.hpp` 與文件第 7.2 節）。位置與 `IncompatibleSkeleton` 是宣告第 5 節定的，不改 |
| S13 | `BuildMask` 的套用順序固定（include → exclude → weights），三種清單的作用範圍不對稱 | **不改，轉主會話**〔**使用者核定：維持**（2026-12-09，原話「#462 三題維持」，HANDOFF `-1209-462-s6-s7-s13-keep`）〕：宣告第 3.3 節、修訂 1 定的形狀。審查的替代：作者排順序的操作清單 `{node, weight, subtree}`，一個迴圈涵蓋三種 |
| S14 | enum 與字串的對應靠陣列位置加一（含 `Math::TimeWrap`） | **改**：`WordOf<E>{word, value}` 的對照表，`Word` 直接回 enumerator（`ProfileCodec.cpp`） |

## nit

| # | 論點 | 處置 |
|---|---|---|
| N1 | 用指標相減找回已知的規則序號 | **改**：`FillEntry(profile, index, …)` 直接收序號 |
| N2 | 以位置初始化借 `CompiledTime` 取參考的樣本 | **改**：`StillSample(clip, at)`，`Sample` 的 `still` 與參考的取樣共用 |
| N3 | 名字太短或衝突 | **改兩個**：`Resolve.cpp` 的 `Fill` → `FillEntry`，`Evaluate.cpp` 的 `Fill` → `TakeUnkeyed`。Module 名 `animation` 是使用者核准的，不改；`Animation::Blend`（enum）與 `Model::Blend`（函式）在不同 namespace，不改 |
| N4 | `Position` 用 `if constexpr (is_same)` | **改**：兩個 `NameOf` 多載 |
| N5 | JSON 的 double 直接縮成 float，超出範圍是未定義行為 | **改**：讀數字處先查 `float` 的範圍，超出回 `BadField`（兩個 codec 各一條拒絕的測試） |
| N6 | 魔術索引與裸位元 | **不改**：`Keyed` 是位元旗標的慣用寫法（無 scope 的 enum＋整數）；`total` 的 0／1／2 只在 `Evaluate.cpp` 一處 |
| N7 | `Lerp`／`Slerp` 的包裝重複 | **不改**：`Math::Lerp` 是多載，要包成可傳的函式；`model` 那份在別的 Module 的匿名 namespace |
| N8 | 「有限且在 0..1」寫了三處 | **不改**：一行的判斷，分在三個 Module；共用要多一條依賴 |
| N9 | `BuildMasks` 手動攤平原因 | **改**：用 `Base::CauseDetail`。detail 的形式從「名: 碼 detail」變成「名; 碼: detail」，`BindingTests.cpp` 的檢查跟著改（守的性質「detail 帶遮罩名與 `MaskCode`」不變），文件第 4、6 節同步 |
| N10 | Compile.cpp 的小處 | **不改**：`weight` 與 `{"param"}` 在 JSON 是同一個欄位，兩者並存只在手寫的文件結構裡出現；其餘是可讀性，不影響行為 |
| N11 | `Resolve` 對 NaN 時鐘不查，到 `SampleClip` 才 assert；variant 取模固定在 Engine | **不改**：NaN 時鐘是呼叫端的程式錯誤；variant 取模是宣告寫明的行為（第 6.6 節突變清單「`variants` 不取模」） |
| N12 | 錯誤訊息的英文難讀 | **改**：`Mask.cpp` 的 `AmbiguousNode`、`Compile.cpp` 的兩條 `BadTime` 與 `SuppressionCycle` |
| N13 | 測試的重複、以位置指 fixture、魔術計數、場景編號、量測的 skip、`Pool::Resolver` 忽略 library | **不改**：場景編號指宣告第 9 節；量測的 skip 是宣告 R3 要的；`Pool::Resolver` 是測試用的解析，片段庫比對由 M3 的 `ClipPool` 負責 |

## 驗證

- 相關突變（D184：find 在改動範圍內的、find 因改名失效而更新的、新的）13 條：`animation` 4/4、`animation_model` 8/8（含新的 `am-loop-wrapped-as-float`）、`model` 1/1 killed（主 checkout 的 `build/evidence/v8-arch-gyo2-animation-profile/review-1/mutations.log`）。find 失效而更新的 5 條：`an-still-as-seconds`（`StillSample`）、`am-normalized-not-scaled`（`duration`）、`am-keyed-ignored-additive`、`am-additive-blend-rest-motion`、`am-override-blend-mixes-rest`（`TakeUnkeyed`）。
- `animation_model` 的突變目錄 31 → 32 條。
- 本機建置無 warning；ctest（`-L "cpu|shader"`，RelWithDebInfo，macOS）300/300 通過（`review-1/ctest-cpu.log`）。
- M2b `22e574ca6` 的 L1（run 48120099496）：linux-x64、macos-arm64 通過；windows-x64 編譯失敗。`EvaluateTests.cpp` 場景 4 的區域變數叫 `near`，`windef.h` 把它定義成空巨集（`std::vector<std::size_t> near;` 變成沒有變數名的宣告，C4091 之後一串 C2143）。改名為 `recent`。M2a 的 `<ostream>`（C2027）這次沒有再出現。新的 L1 結果記進下一批（M3）的 dev_log。

## 轉主會話

1. S6（具體度是語法計數）、S7（壓制以層判循環）、S13（遮罩的套用順序固定）：都是已核准的設計，審查有論點，卡片不改。由使用者決定要不要重開。〔**使用者核定：維持**（2026-12-09，原話「#462 三題維持」，HANDOFF `-1209-462-s6-s7-s13-keep`）〕
2. S5（sum type）、S10（固定容量序列）：後續候選，公開型別的形狀，超過這次預算。
3. S2、S3 的其餘：併進後續 S8（嚴格 JSON 讀取與 Loader 樣板共用到 `json`／`asset`，含 `timeline`）。

## 時間

處置約 1.5 小時（預算 3 小時）。
