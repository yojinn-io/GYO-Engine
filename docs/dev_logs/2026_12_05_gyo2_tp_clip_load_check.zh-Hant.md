<!-- batch: 2026_12_05_gyo2_tp_clip_load_check -->
# 2026-12-05 拿掉第三人稱 shoot／reload 片段的載入檢查（`v8-product-tp-clip-load-check`，A2）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-assets-fix`（PR #433）。作者 Opus 5.5／high。宣告：[required-assets-fix-declaration.zh-Hant.md](../architecture/target/v2/required-assets-fix-declaration.zh-Hant.md)（第 4.1 節 G7；第 6 節 A2 一列）。

## 前提

1. 動工前核准：「#433 核准」（HANDOFF `v8-arch-gyo2-approve-433`）。
2. 上段：Match 接受的內容變寬，而姿勢會進 hitbox 與 `CharacterDigest`（第三人稱片段不是純呈現）。兩端用同一份資料、同一個 `Compose`，所以「沒有片段時播 idle 的動作」在兩端相同。
3. #397 空手揮拳確認過不改 `WeaponSet` 的兩個 throw 與 [tp-table-refused]（宣告第 8 節）。

## 做了什麼

- `CharacterRig.cpp` `WeaponSet`：拿掉「表與角色的組都沒有 shoot 片段」「有彈匣卻沒有 reload 片段」兩個 throw。用不到的參數 `character` 跟著拿掉。
- `Compose` 本來就處理沒有片段的情況：`Shoot`／`Reload` 沒有片段時播 idle 的動作（[tp-compose-no-shot] 已鎖住角色自己的組）。本批沒有改 `Compose`。
- `CharacterRig.hpp` 的 `LoadCharacterRig` 說明拿掉那兩種錯誤。

## 測試

- world 192 案、logic 104 案全過。
- `HoldingTests.cpp`「a weapon's table gives only the hands' roles; …」：[tp-table-refused] 的三列（`Weapon(std::nullopt)`、`Table({reload})` 的 "no shoot clip"，`Table({shoot})` 的 "no reload clip"）改成一個區塊 [tp-table-no-action-clip]：三把武器一起載入成功；沒有 shoot 的兩組開槍＝idle 的姿勢、沒有 reload 的那組換彈＝idle 的姿勢；有 shoot 的那組開槍仍不是 idle（片段照播）。

## 改判定（宣告第 6 節 A2）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| [tp-table-refused] 的 "no shoot clip"×2、"no reload clip" | 姿勢由資料決定、兩端相同 | 載入時不再拒絕 | 改成：接受，且 `Shoot`／`Reload` 時的姿勢＝idle 的動作；有片段的照播（同一區塊鎖住） | 改後的案例；[tp-compose-no-shot] 照留；突變 `pvp-tp-no-shot-clip-not-idle`、`pvp-tp-no-reload-clip-not-idle` |

## 突變

- 移除 `pvp-tp-shoot-not-required`、`pvp-tp-reload-not-required`：它們守的 throw 已不存在。
- 新增 `pvp-tp-no-shot-clip-not-idle`、`pvp-tp-no-reload-clip-not-idle`：沒有片段的那個動作改播 hit 的動作。
- 第一版是一個突變 `pvp-tp-no-clip-not-idle`（把退回的 `motion = &clipFor(Clip::Idle)` 改成 hit），**存活**：測試拿來比的「idle 姿勢」（`upper=Aim`）也走同一條退回路徑，突變把兩邊一起改掉。這個突變沒有只改「沒有片段的動作」那一側，是突變設計錯，不是測試漏；改成上面兩個只動動作一側的突變。
- 重跑以「world: a weapon's table gives only*」為判定的全部突變（殺它們的測試被改過）：`pvp-tp-walk-allowed`、`pvp-tp-pool-key-clip-only` killed；新的兩個 killed（4／4）。
- 順帶記下（不在本批範圍）：既有的 [tp-compose-no-shot] 也拿 `upper=Aim` 的姿勢當基準，同樣分不出「退回路徑本身換了片段」。
