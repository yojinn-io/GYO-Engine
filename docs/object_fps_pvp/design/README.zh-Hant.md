# Object_PvP 的設計稿

遊戲的設計 PDF 放在這裡，檔名標明語言（`.ja`、`.zh-Hant`）。只放定稿，草稿留在 `build/evidence/`：每換一版都會留在 git 歷史裡，repo 會一直變大。換新版時取代舊檔，舊版看 git 歷史。還會常改的設計用 Markdown（例如怪物），改了哪裡看得出來。

| 檔案 | 內容 | 頁數 | 語言 | 日期 |
|---|---|---|---|---|
| [GYO-Game-Design-v1.ja.pdf](GYO-Game-Design-v1.ja.pdf) | 遊戲的整體設計：流程、玩法、戰鬥、怪物、物品、撤離、存檔 | 28 | 日文 | 2026-12-31 |
| [GYO-Menu-v5.3.zh-Hant.pdf](GYO-Menu-v5.3.zh-Hant.pdf) | 主選單、大廳、房間、載入、暫停、結算、設定 | 19 | 正體中文 | 2026-12-24 |
| [GYO-HUD-v15.zh-Hant.pdf](GYO-HUD-v15.zh-Hant.pdf) | 局內畫面（HUD） | 14 | 正體中文 | 2026-12-28 |
| [GYO-Merchant-final.zh-Hant.pdf](GYO-Merchant-final.zh-Hant.pdf) | 商人的介面與工具裡的編輯頁 | 25 | 正體中文 | 2026-12-30 |
| [GYO-Quest-v2.ja.pdf](GYO-Quest-v2.ja.pdf) | 任務頁、白板、自己放東西的籃子、物品的量詞與工具裡的編輯頁 | 20 | 日文 | 2027-01-01 |
| [monsters.ja.md](monsters.ja.md) | 外面地圖的三種怪物：從平常到離開、攻擊、還沒決定的 | — | 日文 | 2027-01-01 |
| [boss-hall.ja.md](boss-hall.ja.md) | Boss 的房間：七間和室與大廳、進場的時間表、進去到出來的規則、還沒決定的 | — | 日文 | 2027-01-02 |
| [map-blocks.ja.md](map-blocks.ja.md) | 地圖的方塊：三種形狀的尺寸、誰走得上去、哪裡用哪一種、在哪裡做、還做不到的 | — | 日文 | 2027-01-02 |

## 讀的時候要知道

- 總設計每一頁標明「已在遊戲裡」「已決定、製作中」「還沒決定」。標記是 2026-12-31 的狀況。
- 選單 v5.3 只採用畫面，不採用它寫的規則（使用者 2026-12-24：「照建議，採用畫面，規則維持現在的」）。例如時間是 15 分鐘，不是稿子上的 5 分鐘。
- 設計稿說的是要做成什麼樣子。現在的行為看程式與 `assets/object_fps_pvp/` 的資料。
