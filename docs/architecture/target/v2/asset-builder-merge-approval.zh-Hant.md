# 合併前核准：AssetBuilder AB-core（`v8-arch-gyo2-asset-builder`）

更新：2026-12-12。**狀態：等使用者合併前核准。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#508](https://github.com/yojinn-io/GYO-Engine/pull/508)（開向 `gyo2`）。宣告：[asset-builder-declaration.zh-Hant.md](asset-builder-declaration.zh-Hant.md) 修訂 1（2026-12-12 動工前核准）＋修訂 2（第 15 節）。架構頁：[asset-builder.zh-Hant.md](asset-builder.zh-Hant.md)。dev_log：[2026_12_12_gyo2_asset_builder.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_asset_builder.zh-Hant.md)。

要你看的有五件。

## 1. Design Invariants 與 Replacement Criteria 的最終文字（架構頁第 3、6 節）

和宣告第 8 節的草稿相比，只有 AB-DI3 補了兩句（實作做了、草稿沒寫）：

- **AB-DI1** 遊戲、它的建置與 CI 不呼叫 AssetBuilder；AssetBuilder 的產物是內容根裡一般的檔與 catalog 項目，手寫的同樣有效（AS-12）。
- **AB-DI2** AssetBuilder 不連結任何遊戲；遊戲規則的一致由只在選了遊戲時建的對齊測試保證。
- **AB-DI3** `build` 的檢查有一項不過就什麼都不寫；全部過了才寫，順序是產物、catalog，每個檔原子替換，**寫完讀回要等於預期**。寫入中途的 I/O 失敗會留下已寫的部分（跨檔沒有交易），回報已寫了哪些，重跑會補齊。**產物不蓋掉 `content.json`、`asset_build.json`、catalog、清單的來源與別的資產的檔。**
- **AB-DI4** 中間文件的格式歸各工具；AssetBuilder 只讀，自己解析。
- **AB-DI5** 一個檔換位元組、和平台有關的轉換不在 AssetBuilder（歸組裝的處理器，AS-14）；AssetBuilder 最多驅動組裝（AB-bake），不另做一套。
- **AB-DI6** 清單與 catalog 對同一個輸出說法不同時拒絕，不改 catalog 去配合清單（AS-12：catalog 是 id↔path 的契約）。
- Replacement Criteria：RC-AB1（手改產物或忘了 build 反覆發生 → 產物改成建置時產生）、RC-AB2（清單太大或常衝突 → 每個來源一個旁檔）、RC-AB3（依平台或要快取 → 組裝的處理器）、RC-AB4（重複的遊戲規則追不上 → 轉換器由遊戲提供，先問 §1-7）。文字同草稿。

## 2. 修訂 2：對齊 T3 修訂 4（宣告第 15 節）

主會話 12-12 已核過，說合併前一起確認。內容：中間文件的路徑寫法照 T3 修訂 4（`..` 只在開頭、沒有空段與 `.`、不是絕對路徑），不符回 `InvalidDocument`；`\` 留給 asset 的解析拒絕（`InvalidReference`）。

## 3. 審查後改了判定的三處（dev_log〈改判定（第 8 步）〉）

1. **聲音設定沒有 `groups` 時，AssetBuilder 不再拒絕**（原本 `GameRule`）。遊戲那時不拒絕，只跳過所有事件聲音並警告；工具比遊戲嚴，會拒絕遊戲能跑的內容。緩掉的「建置時抓到忘了寫 groups」沒有別的判定守，靠遊戲的 log。缺 `group` 仍拒。
2. **`check` 的不一致由錯誤改成資料**（`up_to_date`、`missing`、`different`、`unregistered`），CLI 仍回 4。
3. **audio_editor 的 dither 種子由輸出檔名改成來源檔名**（推翻我在動工時的卡片判 1）：原本輸出沒選時，預覽用空字串的種子，和之後的匯出不同；改成來源後預覽等於匯出。代價：同一來源匯出成兩個名字，位元組相同（沒有需求依賴「不同」）。

## 4. 審查提了、我沒有改的（要你看要不要另開）

| 項 | 內容 | 不改的理由 |
|---|---|---|
| P2-A | 遊戲規則做成資料（遊戲出一份規則檔，工具與遊戲都讀），取代對齊測試 | 推翻 Q-AB-1／AB-DI2（你選的 A）。RC-AB4 是它的觸發條件 |
| P7、P9 的一部分 | `Registration` 的手寫 JSON 掃描換成 Engine json 的編輯 API；`Writer` 公開「照原文寫數字」 | 要改 Engine 的 json，不是這張卡 |
| P8 | audio_editor 與 AssetBuilder 的 CLI 骨架、檔案存取共用 | 跨工具的 shell 模組，另一張卡 |
| P1 的一部分 | 非 JSON 的來源、二進位輸出 | 宣告範圍外；AB-bake 時再看 |
| N11 | build 之間的依賴（一筆的來源引用另一筆的輸出要跑兩次） | AB-core 不會發生；AB-items 的子宣告判 |

其他小項（命名、字面值、測試 helper 的一部分）的處理逐項寫在 dev_log〈第 8 步〉。

## 5. 突變的數量

`tests/common/mutation/README.md` 第 8 點的門檻：改的 Design Invariants 條數 × 5＝6 × 5＝30。

- `tests/asset_builder/mutations.json` 33 個：從 audio_editor 搬來 11 個（判定不變），新增 22 個（第 1～7 步 19 個、審查後 3 個：`source-not-kept`、`no-groups-refused`、`sound-settings-outside`）。新增的在門檻內。
- `tests/audio_editor/mutations.json` 38 個：審查後撤 1 個（`audio-editor-failure-writes-status`：`Editor` 沒有訊息了），加 1 個（`export-path-kept-on-failure`）。
- 結果：全量重跑 asset_builder 30／33、audio_editor 38／38；沒殺的三個是目錄的寫法（期待的斷言、`replace` 跟著改名、案例名的逗號），改後 3／3 killed。判定都沒動（dev_log〈突變（第 8 步）〉）。

## 不需要你核准、事後報告的

- 卡片判 7（N9）：`check` 不列「catalog 指錯」，指錯和 `build` 一樣是 `CatalogMismatch` 錯誤（宣告第 4.5 節寫了「缺或指錯」）。
- 錯誤碼：加 `ReplacesKeptFile`（原本 build 借 `InvalidImport`）；拿掉 `OutOfDate`。
- 清單的 `source` 原本沒被保護（產物可以蓋掉另一筆的中間文件），審查後補上。

## 驗證

- 本機 macOS arm64：`-DGYO_GAMES= "-DGYO_TOOLS=audio_editor;asset_builder"` 的 `ctest -R "audio_editor|asset_builder"` 5／5；`-DGYO_GAMES=object_fps_pvp -DGYO_TOOLS=asset_builder` 的 `gyo_asset_builder.alignment` 過；不選遊戲（AB-9）建置與測試過。
- 設計審查 Opus／high、純淨 Code Review Fable／high：報告在主 checkout `build/evidence/v8-arch-gyo2-asset-builder/`。
- L1 三平台：（待補）
