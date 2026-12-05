# Scene 檔的格式（資料契約，version 1）

Scene 檔是 arena 的「裝修」：門之類放在地圖上的東西。地圖（`map`）是毛坯房的牆，scene 是擺在裡面的物件。
Game 只讀這個檔；之後的 scene 編輯工具只寫這個檔，兩邊只經這個格式交接（AGENTS §1.7）。Game 沒有工具也能跑：手寫的 JSON 就能玩。

出處：`v8-arch-gyo2-interact-door` 宣告第 5 節（`docs/architecture/target/v2/interact-door-declaration.zh-Hant.md`）；物件照地圖放、不看模式：`v8-arch-gyo2-map-is-map` 宣告第 3 節（`docs/architecture/target/v2/map-is-map-declaration.zh-Hant.md`）。
讀的程式：`games/object_fps_pvp/src/world/Scene.cpp`（`ParseScene`）。

## 1. 位置

- `assets/object_fps_pvp/scenes/<名字>.json`。
- 由 arena 檔（`maps/*.json`，version 5）的選填欄位 `scene` 引用：相對 content 根的路徑，例 `"scene": "scenes/pvp_arena.json"`。
- arena 沒有 `scene` 欄＝沒有裝修。

## 2. 格式

```json
{
  "version": 1,
  "id": "pvp_arena",
  "objects": [
    { "id": 1, "set": "doors", "data": { "...": "那一種物件自己的欄位" } }
  ]
}
```

| 欄位 | 意思 | 讀取失敗 |
|---|---|---|
| `version` | 1 | 不是 1 |
| `id` | scene 的名字，1～64 bytes | 缺、空、超過 64 |
| `objects` | 物件的陣列，照檔內順序放進 World | 不是陣列 |
| `objects[].id` | 物件的**穩定身分**：正整數 1～99 999，scene 內唯一 | 0、超過範圍、和另一個物件相同 |
| `objects[].set` | 物件的種類（scene 的種類 `SceneKind` 的名字：`doors`、`targets`、`pickups`、`merchants`、`stash`、`deploy`）。欄位名沿用 `set`，意思是「物件的種類」（map-is-map 宣告 3.2：改名要重寫出貨 scene 與測試，卡片判不改） | 遊戲沒有這一種 |
| `objects[].data` | 那一種物件自己的資料（物件），由種類的 `readScene` 解析 | 不是物件、或種類的 reader 說的 |

- 錯誤訊息寫出是第幾個物件、它的 `id`、哪一欄：例 `object 2 (id 7): kind 'doors': width is not positive`。
- scene 讀不到或解析失敗，引用它的 arena 讀取失敗（整份內容不載入）。

## 3. 物件的 `id`

- 物件的 `EntityId`＝`3 100 000`＋`id`（`world::SceneEntity`）。兩端讀同一份 scene，所以兩端同號；物件不經網路生成，每一端在第一幀前自己放。
- **刪掉的 `id` 不再重用**（像資料庫的 id）：一個 `id` 一直指同一個物件。由寫檔的人（之後是工具）負責，reader 只查唯一。
- **手寫期間的分配約定**（只是寫檔的人之間的約定；格式不規定，reader 也不檢查）：
  - 門（`doors`）從 1 起。
  - 靶子（`targets`，頭頂 UI 卡 #372）從 101 起。
  - 擺放點（`pickups`，I2 宣告 `inventory-i2-declaration.zh-Hant.md` 第 4.1 節）從 201 起。
  - 安全屋的商人（`merchants`）從 301 起、倉庫箱（`stash`）從 401 起、出發口（`deploy`）從 501 起（安全屋第一期宣告 S1-J4）。
  - 之後由工具負責分配。

## 4. 比對（兩端是否讀同一份）

- `MatchInfo::sceneDigest`：這一場的 scene 的**全部物件**，每個物件的 `id`、種類名、種類的 reader 讀到的值（用 Kernel 的 Hasher，不 hash 檔案位元組；照 `id` 排序，檔內順序不算）。不看這一場的規則：同一張圖、不同的規則，值相同。
- Client 的值和 Match 不同：`ContentMismatch{Scene}`，帶原因回大廳。
- arena 沒有 scene、或 scene 沒有物件：空集合的值，兩端相同。

## 5. 放進 World

- 全部物件都放（種類的 reader 給的 `put`），不看這一場的規則：scene 物件是地圖的內容，和牆一樣。
- 放的時機：World 的 `Prepare`（第一幀前），每一端都放。

## 6. 版本

- version 1：本頁。
- 改格式（加必填欄位、改意思）時版本加一，舊版本讀取失敗（Client 與 Match 從同一個 commit 建，沒有舊檔要讀）。
- 各種類 `data` 的欄位由那一種定，寫在那一種的說明（門：宣告 5.1「門的 `data`」；靶子 `targets`：頭頂 UI 宣告 3.5，欄位名照 11.2 第 1 列的 `reset_seconds`；商人、倉庫箱、出發口：下面第 6.1 節）。

### 6.1 商人、倉庫箱、出發口的 `data`

[安全屋第一期宣告](../../../docs/architecture/target/v2/safehouse-phase1-declaration.zh-Hant.md)第 3 節 S1-J4。三種同一個形：一個立在地上的盒子，視線碰得到（`Interactable`、碰撞體）。

| 欄位 | 種類 | 意思 | 讀不進的情形 |
|---|---|---|---|
| `at` | 三種 | 盒子底面中心 `[x, y, z]`（公尺） | 缺、不是三個有限數 |
| `yaw` | 三種 | 繞 +Y 轉的角度（和 `PlayerBody` 的 yaw 同義） | 缺、不是有限數 |
| `size` | 三種 | 寬、高、深 `[x, y, z]`（公尺） | 缺、有一個不是正數 |
| `color` | 三種 | 畫面的顏色 `[r, g, b]`，各 0～1；**不進** `sceneDigest`（只是畫面，和門的顏色一樣） | 缺、有一個不在 0～1 |
| `reach` | 三種，可省略 | 從眼睛起算能用到它的距離（公尺）；省略＝規則的 `interaction.reach` | 不是正數 |
| `cutscene` | 只有 `deploy`，可省略 | 從這個出發口出發時播的過場：內容的 timeline 的 asset id（`content.json` 所列 catalog 裡 `type` 是 `timeline` 的一項，照 asset store 的找法找；內容只讀 scene 指名的 timeline；[過場宣告 product-deploy-shot](../../../docs/architecture/target/v2/cutscene-product-deploy-shot-declaration.zh-Hant.md) J3）。省略＝沒有過場，出發後馬上接下去 | 不是字串、內容沒有這個 timeline（沒有這個 id，或它不是 timeline）、讀不了 |
| `merchant` | 只有 `merchants` | 哪一位商人（商人資料的 id，1～64 bytes）；scene 不檢查它存不存在，由 Client 的商人頁讀：對到 `merchants/merchants.json` 所列商人的 `id`；對不到時交流頁寫原因、交易頁沒有交易（[商人宣告](../../../docs/architecture/target/v2/merchant-declaration.zh-Hant.md)第 4.2 節） | 缺、空、超過 64 bytes |

- 每一種只收自己的欄位，多的欄位讀取失敗（例 `a stash chest takes no 'merchant'`）。
- `sceneDigest` 收：種類、盒子（`at`、`yaw`、`size`）、`merchant`、有寫時的 `reach`；出發口另收 `cutscene` 與它的長度（秒，讀 scene 時從 timeline 取得），兩端的過場不同就對不上。
- 出發口另外帶一個「幾人出發了／幾人要出發」（`DeployState`），由權威端（Match、Local World）算、送到 Client；全員出發，這一段就結束（宣告 S1-J5）。出發的玩家拿到的出發紀錄（`DepartureRecord`）寫出發的 tick、出發口與過場的長度（步數）；Match 等那個玩家的過場長度過完才結束他的這一局，Client 播那個出發口的 `cutscene`（過場宣告 J4～J6）。


## 7. 工具

之後的 scene 編輯工具自己持有這個格式的知識，加一個對齊測試：工具寫出的檔，遊戲讀得進來、`sceneDigest` 和手寫的一樣。
