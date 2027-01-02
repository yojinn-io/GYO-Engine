# Object_PvP 的文件

依種類分資料夾。要找什麼，先看它是哪一種。

| 資料夾 | 放什麼 | 現在有 |
|---|---|---|
| [design/](design/README.zh-Hant.md) | 設計稿：遊戲要做成什麼樣子 | 總設計、選單、HUD、商人、任務、怪物、Boss 的房間、地圖的方塊 |
| [spec/](spec/) | 規格：遊戲與服務該怎麼運作 | [後端服務](spec/services.zh-Hant.md)、[遊戲流程](../../games/object_fps_pvp/docs/game-flow.zh-Hant.md)（還沒搬進來） |
| [protocol/](protocol/) | 協議：兩個程式之間傳什麼、用什麼形式 | [Gateway 與進場憑證](protocol/gateway.zh-Hant.md) |
| `conventions/` | 規範：東西要照什麼標準做 | [素材標準](assets.zh-Hant.md)（還沒搬進來） |
| `formats/` | 資料格式：檔案怎麼寫、誰讀 | [場景檔](../../games/object_fps_pvp/docs/scene-format.zh-Hant.md)（還沒搬進來） |

新文件放哪裡，依序問：

1. 給人看的設計稿？定稿放 `design/`，草稿留在 `build/evidence/`。
2. 規定兩個程式之間傳的東西？放 `protocol/`。
3. 規定一種檔案的寫法？放 `formats/`。
4. 規定做東西的標準（命名、尺寸、放哪裡）？放 `conventions/`。
5. 說遊戲或服務該怎麼運作？放 `spec/`。

`games/object_fps_pvp/docs/` 不再加新文件，裡面的會搬來這裡或退役。

- 一頁只屬於一種。同一個主題有規格也有協議時，分成兩頁互相連結。
- 規格與協議只寫現在的樣子，改了就直接改正文；經過看 git 歷史與批次宣告。
- 檔名標明語言（`.zh-Hant`、`.ja`），一頁一種語言。
- 遊戲的數值不寫在這裡，看 `assets/object_fps_pvp/`。
