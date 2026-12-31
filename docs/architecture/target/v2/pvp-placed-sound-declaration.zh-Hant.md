<!-- batch: v8-product-pvp-placed-sound -->
# 事前宣告：定點的聲音，和聲音的區域（`v8-product-pvp-placed-sound`）

- 狀態：**使用者 2027-01-01 核准動工**（主會話轉達，原話「定點的聲音和聲音的區域都動工」）。程式還沒寫。第 4 節「要改的既有斷言」等主會話看過才動手。
- **以設計為準**：工具設計卡的「定點的聲音，和室內室外的環境音」第 4 版（在主會話的共用筆記夾，不在 repo）。敵對式檢查最後一輪 blocker 0、major 0、minor 0。欄位、規則、數字、比過的做法都在那裡，這裡只寫動工要用的，不重抄。以下「設計第 N 節」指它。
- 日期、作者：2027-01-01，Opus 5.6。
- **上段**：場景檔多兩種物件、`sfx.json` 多一格、說明檔的契約多一個成員（資料格式）。
- **種類**：功能，在遊戲層與工具。**Engine 改 0 行。**

## 1. 兩個 PR

```
master
└─ claude/pvp-bgm-9b4486        環境音（等素材 PR 合併後建置；它優先）
   └─ claude/pvp-placed-sound   PR 1 定點的聲音     估 1,100 行，停止線 1,450
      └─ claude/pvp-sound-areas PR 2 聲音的區域     估   700 行，停止線   900
```

- 行數是增加＋刪除，含測試，不含這份宣告。
- 現在只在本機寫：不建置、不推。環境音的建置與合併由主會話通知，通知一到就先做它，這兩個 PR 停在當時的 commit。
- 環境音合併後，兩個分支都用 merge 跟上，不 rebase。
- 模型／檔位：實作、審查、檢驗都是 Opus／high。**純淨 Code Review 分兩份**：播放與挑選（PR 1 的 `present/PlacedSounds`、`client/PlacedSounds`）用 Fable／high（主會話指定；每幀送音量、停止要重送、跨 World 的狀態，複雜度和機制相當），其餘用 Opus／high。
- 時間盒：不設，是實作。

## 2. 用 Engine 的哪些

全部是現有的公開介面，在 `engine/audio/Mixer.hpp`：

- `Mixer::CreateSubmitter`：定點的聲音自己一個，是遊戲的第 3 個（上限 4）。**排在環境音後面建**，環境音的測試是照「第 2 個」找聲音的。
- `Submitter::Play`：`loop`、`clipOffset`（接到現在該播的地方）、起始音量 0。
- `Submitter::SetGain`：每幀一次，時刻寫成 1 秒前、50 毫秒變過去（設計第 2.3 節的 C）。淡掉時用現在的時刻。
- `Submitter::Stop`：用現在的時刻；另外照環境音，每幀送一次空的 handle 來回收。
- `AssetRequests`／`AssetView`：聲音和場景裡的過場一起載入。

遊戲自己寫的：每個聲音現在該多大聲、挑哪 8 個、什麼時候開始與停（設計第 2.2 節）；PR 2 是耳朵在哪個箱子、兩個變化同時走時怎麼分段送（第 3.2、4 節）。這些是規則，別的遊戲會不同。

隔牆用現有的 `Occluded` 與 `spatial.occluded_gain`，左右用現有的 `SpatialGains` 的分法（把那一段抽成共用的函式，數值不變，由現有的 `SoundCuesTests` 守）。

## 3. 改哪些檔

**PR 1**

| 塊 | 檔 | 約幾行 |
|---|---|---|
| 物件 `sounds`：欄位、讀取、固定的 digest | `world/PlacedSounds.{hpp,cpp}`（新）、`SceneKinds.{hpp,cpp}`、`Placeables.hpp` | 130 |
| 環境音的欄位兩邊共用 | `data/AmbienceFields.{hpp,cpp}`（改成樣板） | 15 |
| 算音量、挑聲音（沒有狀態的函式，可以單獨測） | `present/PlacedSounds.{hpp,cpp}`（新）、`present/SoundCues.cpp` | 130 |
| 播放、淡掉、重送、記住最後的位置 | `client/PlacedSounds.{hpp,cpp}`（新）、`ClientWorld.cpp`、`Screens.cpp` | 260 |
| `ambience.placed_voices` | `present/SoundCues.hpp`、`SoundSettings.cpp` | 12 |
| 說明檔的 `rings`、圖示、編輯器畫圈 | `GameDescription.cpp`、`tools/editor/foundation`、`level/gui`、`description.json` | 110 |
| 文件 | `scene-format`、`game-contract` 第 2.2 節 | 33 |
| 測試 | 第 4、5 節 | 410 |

**PR 2**

| 塊 | 檔 | 約幾行 |
|---|---|---|
| 物件 `sound_areas`；箱子的計算和 `Area` 共用 | `world/SoundAreas.{hpp,cpp}`（新）、`Areas.{hpp,cpp}` | 120 |
| 選哪個箱子（最小的、離開 0.5 公尺才換） | `present/`，單獨的函式 | 50 |
| 記住是哪張圖的、照時間接著播、演出的那一項分開、分段送 | `client/Ambience.{hpp,cpp}`、`ClientWorld.cpp` | 200 |
| 說明檔、圖示、文件 | 同上 | 50 |
| 測試 | 第 5 節 | 280 |

`Ambience::ChangeVolume(float volume, double seconds)` 與 `GoTo` 的簽名和意思都不變；演出用新的函式。

## 4. 要改的既有斷言

**PR 1 改一條，PR 2 不改。**

**`DescriptionTests.cpp` 的「what it says a field may be is what the game takes」（`[pvp-description-range]`，第 588～604 行）**：它把每一格單獨換成範圍的兩端，要求「說明檔說可以，遊戲就要收」。`far` 要比 `near` 大，是兩格之間的規則，單看一格的範圍說不出來；例：`far` 試到 0 附近，而 `near` 是 2。照同一處 `rest_to_seconds is under rest_seconds` 的先例，加一個 `continue`，只認這一句拒絕。

1. 守的性質：說明檔寫的範圍，就是遊戲收的範圍。
2. 放寬的面：錯誤剛好是「遠的沒有比近的大」那一句，而且說明檔說可以時，不算錯。只有 `sounds` 會有這一句。
3. 收緊的面：沒有。
4. 由誰繼續守：兩格的規則由新的案例守（遠的等於近的、比近的小都讀不進，大一點就讀得進）；`near`、`far` 各自的範圍，這一條照舊會試，超出範圍的不經過例外。
5. 證據：拿掉例外，這一條在 `sounds` 上紅；拿掉遊戲裡兩格的檢查，新的案例紅。兩個都等能建置時跑。

**不是斷言，但會碰到的測試檔**

- `ClientTests.cpp` 的 `WithoutAmbience`：連 `sounds` 的物件也拿掉（PR 2 再加 `sound_areas`）。不拿掉的話，作者在訓練場放一台收音機，量槍聲的案例會跟著變。要測的案例自己放。
- `games/object_fps_pvp/editor/description.json`：由程式重新寫出；能建置之前先手寫，之後用程式的蓋過去並對一次。

**只加的**：`SoundCuesTests`（`placed_voices` 有寫、沒寫、超出範圍）、`tests/editor/contract/description.json` 與 `cases.json`（`rings` 的例子：指到沒有的欄位、指到不是數字的欄位）、`DescriptionTests`（`rings` 指到的欄位都在）。

**查過、不用改的**

- 逐一走每一種物件的案例（種類剛好一次、起始編號不重複、有圖示、能用的有動作）：新的兩種照規則寫就會過。
- 存檔 digest 的案例（`[pvp-field-digest]`）：比對的是指名的種類，新的不在裡面。
- `sfx.json` 每一格都要有說明的案例：`placed_voices` 照寫。
- `[pvp-ambience-*]` 全部：PR 1 不碰 `Ambience`；PR 2 要原樣全過，一條都不改，這是它的判定。
- 環境音宣告第 5 節「舊的還在淡出，又換回去，從頭播」那一列，PR 2 要改文字（同一張圖裡換回來時，照時間接著）。沒有案例守著這一列，所以沒有斷言要改；新的行為由新的案例守。

## 5. 新的判定

設計第 6 節「怎麼證明」全部照做，不重抄。測試用真的混音器、不開聲音裝置，聲音由測試自己產生。另外加這幾條：

| 判定 | 改壞它，要變紅 |
|---|---|
| PR 1：檔案裡的物件讀得進；空的 `clip`、超出範圍、多一個成員、`far` 沒有比 `near` 大都讀不進 | 拿掉兩格的檢查 |
| PR 1：改 `sounds` 的內容，場景的 digest 不變；多一個物件就不同 | 把 `volume` 算進去 |
| PR 1：正在播的只差一點就不讓，大過 1.25 倍才讓；沒在淡出的不超過 8 個 | 拿掉 1.25 |
| PR 1：混音器的隊伍滿了，停止會再送，最後沒有還在響的 | 送失敗也忘掉 handle |
| PR 1：離開再回來，接在照時間該播的地方（用內容會變的聲音） | `clipOffset` 固定 0 |
| PR 1：檔讀不到時不響，紀錄剛好一行；其他聲音照播 | 每幀都記 |
| PR 1：編輯器選起來時畫出 `rings` 指到的兩個圈，改數字就跟著變；沒寫 `rings` 的種類不畫 | 半徑寫死 |
| PR 2：**開遊戲時接回上一場**（重新連線的那一頁帶著 `resume`，而且沒有地圖）：主選單的環境音有響。帶 `resume` 時，「沒有記住的圖」和「這一頁沒有圖」不算同一張 | 直接比兩個 `optional` 相不相等 |
| PR 2：分段的函式單獨測：兩邊同時變、同時結束、途中來第三個、只有一邊變 | 後面的直接接手 |

要人聽的：合併後由測試卡排一次，放一台收音機、一間小屋。不擋合併。

### 5.1 已知限制（審查時找到，沒有修）

混音器的 32 個聲音都有人用時，新的 `Play` 會被丟掉，但 handle 仍然有效。遊戲不知道它沒響，所以不會重送；那個定點的聲音會一直安靜，直到走遠再回來、或輪到別的又輪回來。環境音也是這樣。查得到狀態的只有 `Mixer::PlayheadOf`，它的說明寫明只供顯示。要補就得讓 Engine 告訴送出的人「沒有位子」，會改到公開介面（第 7 節的停止條件），所以這次不補。發生得多頻繁沒有量過。

## 6. 會撞到誰

- **怪物巡邏的編輯器**：也在「マップ」上畫東西，也改 `Description` 的 `Kind` 與 `LevelWindow`。後合併的一邊解衝突；它若先有畫圈的函式，就用它的。
- **演出**：設計第 4 節。這裡的 PR 2 先做，演出就直接用分開的那一格；演出先做，由這裡的 PR 2 分開。
- **場景編輯器卡**：`Placeable` 與說明檔多一個選填成員，寫好時告訴它。

## 7. 停止條件

- 超過第 1 節的停止線。
- 要改 Engine 的公開介面，1 個成員也算。
- 要改或放寬第 4 節那一條以外的既有斷言。
- 工具的契約要改 `rings` 以外的東西，或要換契約的版本。
- 要改 `ChangeVolume` 或 `GoTo` 的簽名或意思。
- 設計的規則照寫會互相矛盾，或和現在的程式對不上：停下來問工具設計卡，不自己換做法。

## 8. 要使用者決定的

沒有。
