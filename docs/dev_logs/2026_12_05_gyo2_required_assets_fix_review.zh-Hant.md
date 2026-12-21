<!-- batch: 2026_12_05_gyo2_required_assets_fix_review -->
# 2026-12-05 PR A（#433）純粹 Code Review 的回應（`v8-arch-gyo2-required-assets-fix`）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-assets-fix`（PR #433）。作者 Opus 5.5／high。

## 審查

- 審查者：`pure-code-reviewer`，Fable 5.2／high（作者是 Opus，模型分開）。
- 範圍：`520b2db01..f0383d96a`，只限 `games/` 與 `tests/`。prompt 只給範圍。
- 審查者自己說明：沒有建置、沒有執行，全部是讀程式碼推出來的。
- 共 10 項。下表每項寫「改／不改」與理由。

## 逐項

| # | 指出的事 | 處理 | 理由／做了什麼 |
|---|---|---|---|
| 1 | `sfx.json` 列成可缺，但 `SoundSettings` 沒有表示「缺」：有武器時 `ParseEventSound` 會 throw；沒武器時，全零設定讓 `FootstepTracker` 做 `fmod(x, 0)` | 本卡不改 | 重驗前提：「缺」不一定要用 optional 表示。預設建構的 `SoundSettings`（0 個 cue、沒有群組）配上 #435 的 `LeftOut`，就能完整表達「沒寫＝那個聲音不出、並告知」，和本卡其他三個檔的語意相同；做成 optional 反而要每個讀聲音的地方都判一次（同第 3 項的問題）。審查指出的兩個後果都是讀的一方沒處理「沒有」：武器側 `ParseEventSound` 的 throw 由 #397、cue 側由 #435 處理（主會話裁定 A，HANDOFF `v8-arch-gyo2-sound-groups-absent`；A1 的 dev_log 已記下）。footsteps 全零（站著時每一幀都得到 NaN 並回傳 Footstep，因為 clip 是空的所以沒有聲音）同屬音效卡處理 footsteps 段的範圍，已轉告主會話。本卡不改 `SoundCues.cpp`（宣告第 8 節分工） |
| 2 | `omitted` 和 optional 欄位重複；parser 自己知道顯示的後果 | **改**（原判不改，後來推翻） | 一開始以「和音效卡的形對齊」為理由不改。審查之後 #435 通知：音效卡也改成從結構推出（`present::LeftOut(const SoundSettings&)`、欄位叫 `leftOut`、每筆一句 `the … section (…)`）。對齊的理由反過來了，所以本卡跟進：三個 parser 拿掉 `omitted` 參數，各自加 `LeftOut(const XSettings&)`；`PresentationContent::omitted` 改名 `leftOut`；`LoadPresentation` 寫 `<path> is not there (…)`（檔不在，只寫這一筆，不再列預設建構推出的每一段，和 #435 的傾向相同），或 `<path> does not write <LeftOut 的句子>`；`client_main` 逐筆記 Warning，不加前綴。`sfx.json` 的 `LeftOut` 由 #435 提供；在那之前 `LoadPresentation` 對聲音傳一個回空清單的函式，後合併的一方換成 `present::LeftOut` |
| 3 | 純函式吃整個 settings 卻只用其中一段，「段在不在」散在約 20 處 | **改** | `AimedNameAlpha`、`NameScale` 只收 `OverheadSettings::Name`；`OverheadBarAlpha` 只收 `std::optional<Engaged>`，有沒有 bar 段由呼叫的一方判；`HitMarker::ConfirmKill`、`Sample` 只收 `HitFeedbackSettings::HitMarker`。現在沒有那一段時，型別上就呼叫不了。`ShowOverheads` 與 HUD 各在入口判一次 |
| 4 | object_connect 靠 `failure.parent` 推斷「這是圖的失敗」 | 不改 | 改成用 `failure.id` 對照各張表的 textures，會漏掉「路徑對不到 id」的情況：這時 `id` 是空的（`engine/modules/world_asset/include/engine/world_asset/AssetView.hpp:59`），那張缺掉的圖會被當成必要的失敗。用 parent 判斷涵蓋這個情況。游標、聲音是頂層的請求，圖是表的依存，寫法本來就不同 |
| 5 | `ReadIfThere` 用「nullopt＋error 是否為空」表示三種狀態；`LoadPresentation` 前半用 bool、後半用例外 | **改** | `ReadIfThere` 回傳 `std::optional<std::string>`（沒有值＝檔不在），讀不了就丟出帶檔名的例外；四個檔與武器放進同一個 try。`Base::Result` 的錯誤要是帶 code 的型別（`CodedError`），不能放字串，所以沒有用 Result。三個只做轉呼叫的 lambda 拿掉，直接傳 parser |
| 6 | 用「純量不存在」當開關（`headClearanceMetres`、`swingSeconds`）；`low_health` 放在 `engaged` 裡，卻也決定 bar 的顏色 | 分三點，見右 | **`head_clearance_metres`：重驗後判審查對，建議改；主會話已裁定照建議做（見文末追記）**（G6 是使用者核准的形狀，推翻要先問，AGENTS §2.6）。前提：它是名字與血條的擺放位置，不是一個效果；名字和血條才是效果。現狀下，作者寫了 `name` 和 `bar`（表示要它們），只少寫高度，結果什麼都不顯示，只得到一行告知，違反「寫了就要寫對」。建議：寫了 `name` 或 `bar` 時 `head_clearance_metres` 必填（缺了就報錯並點名）；兩段都沒寫時它可以不寫，也不告知（沒有標籤可擺）。**`swing_seconds`：不改**。前提：沒寫和寫 0，擺動的結果相同，但「沒寫要告知一次」需要分得出沒寫；optional 是唯一能分出來的表示，0 是作者明寫的「不擺」。**`low_health` 在 `engaged` 裡：不改，列為後續觀察**。這個資料形狀在本 PR 之前就有（`02df5b010`）；它確實同時決定 Engaged 何時顯示與 bar 的低血色，但搬動它是 `overhead.json` 的格式變更，不屬於「寫死必填」這張卡的問題 |
| 7 | 告知的方式有三種；grip 的 log 只給編號 | **部分改** | grip 的 log 改成點名武器的第三人稱模型 id，拿掉 `does not show:` 前綴（和 `leftOut` 的句子一致）。沒有 shoot／reload 片段時不記 log。重驗前提：角色自己的那一組本來就合法地沒有 shoot 片段，`Compose` 退回 idle 的動作是兩端相同、由資料決定的姿勢，不是「少了一個效果」；在這裡記 log，會對合法的設定發出警告 |
| 8 | object_connect 游標：同一個判斷寫兩處、陣列大小寫死 | **改** | `MakeTextures` 改讀 `GameContent::cursorShown`，只有一個來源；`cursors`、`cursorShown` 的大小改由 `kCursorIds.size()` 推出 |
| 9 | 兩個 parser 用兩種寫法表示「可缺的段」 | 不改 | 要共用就得在 `data::` Module 加 helper，超出本卡（只改兩個 Product）。兩邊各自都一致 |
| 10 | 測試：寫死資產 id、`ContentWithout` 與舊測試重複、以文字切除出貨檔 | **部分改** | grip 案例改從 `setup.presentation` 取第三人稱模型 id，並 `REQUIRE` 至少有一把；舊的「聲音缺檔」案例改用 `ContentWithout`（刪檔改成 `REQUIRE`，比原本更嚴）；`ContentWithout` 禁止複製。切除出貨檔的寫法有 `REQUIRE` 擋住空洞通過，留著 |

## 改判定

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `OverheadTests`「without a name part: no name shows, at no scale」→「with none of the parts: each is left out and told」 | 缺段不出、並告知 | 不再呼叫 `AimedNameAlpha`、`NameScale`、`OverheadBarAlpha` 去驗「沒有段時回 0／1」：這些函式現在收不到「沒有段」 | 四段都檢查 `has_value()` 為 false；遺棄清單 4 筆照舊 | 型別（呼叫端必須先解開 optional）；`pvp-overhead-part-untold` |
| grip 案例的否定斷言 | 不畫在原點 | — | 比對的 id 改從內容取，並 `REQUIRE` 非空（換武器表後不會空洞通過） | 改後的案例 |
| object_connect「聲音缺檔」 | 缺聲音照樣能玩 | — | 刪檔改成 `REQUIRE` | 改後的案例 |
| `HitFeedbackTests`、`OverheadTests`、`DoorPictureTests` 的遺棄清單 | 缺段要告知 | 不再經 parser 的 out 參數 | 改成對 `LeftOut(settings)` 檢查筆數與點名（`the flash section`、`the hit_marker.kill section` 等） | 改後的案例；`pvp-*-untold` 改寫 |
| client「a presentation file not there」 | 缺檔、缺段都告知一次 | `overhead.json` 不再保證「有就照讀」 | 檔在但四段都沒寫 → `does not write` 四筆、總數 6；改用 `sfx.json` 的 `groups` 驗「有檔照讀」 | 改後的案例；新突變 `pvp-presentation-written-untold` |

## 測試

- logic 104／104、world 192／192、client 132（排除 `network*`，2 skipped）、object_connect runtime 26／26。

## 突變

- `find` 對不上新程式碼的 12 個，照新程式碼改寫，語意不變：`pvp-marker-not-drawn`、`pvp-marker-never-fades`、`pvp-overhead-low-ignored`、`pvp-overhead-no-hold`、`pvp-overhead-no-fade`、`pvp-overhead-name-unaimed-shown`、`pvp-overhead-name-scale-floorless`、`pvp-kill-marker-any-shot`、`pvp-kill-marker-late-taken`、`pvp-kill-marker-hit-seconds`、`pvp-kill-never-confirmed`、`pvp-kill-target-unwired`。
- `pvp-presentation-file-untold`、`pvp-hit-feedback-section-untold`、`pvp-overhead-part-untold`、`pvp-door-swing-untold` 照 `LeftOut` 的新程式碼改寫。
- 新增 `pvp-presentation-written-untold`：拿掉 `LoadPresentation` 寫 `does not write` 的那一行。
- 重跑：`Overhead.cpp`、`HitFeedback.cpp`、`DoorPicture.cpp` 的全部突變，加上 `ClientWorld.cpp` 裡 marker／overhead／kill／presentation／grip 的突變（共 48 個）。
- 第一次重跑（44 個）跑到一半，因為要做 `LeftOut` 的對齊而停掉。停掉時 `ClientWorld.cpp` 留著 `pvp-marker-no-head` 的突變沒有還原；靠「每個突變的 `find` 在原始檔恰好一次」的檢查找到，已手動還原，之後全部的 `find` 都對得上。
- 結果：48／48 killed。
- object_connect 的暫存清單（不在 repo）重跑 `oc-cursor-shown-ignored`、`oc-picture-failure-required`：2／2 killed。

## 未跑／未確認

- `network*` 的 client 案例：照舊沒有驗到（同 A1）。
- L1 三平台：推送後看。

## 追記：`head_clearance_metres` 的裁定與實作

- 裁定：主會話照第 6 項的建議裁定（HANDOFF `v8-arch-gyo2-required-fix-overhead-clearance`）。寫了 `name` 或 `bar` 時 `head_clearance_metres` 必填，缺了就報錯並點名；兩段都沒寫時可以不寫，也不告知。`swing_seconds` 維持 optional。不給預設值。
- 前提（重驗）：`head_clearance_metres` 是名字與血條的擺放高度，本身不是效果。寫了 `name`／`bar` 就表示要那個效果；少寫高度時，舊的做法是什麼都不顯示、只告知一行，等於「寫了卻沒寫對」被當成「沒寫」。
- 實作：`ParseOverheadSettings` 在讀完各段、`OnlyMembers` 之前檢查，`(name || bar) && !headClearanceMetres` 就 throw，訊息點名 `head_clearance_metres`。`LeftOut` 不再列 head clearance。`ClientWorld` 兩處註解改成「沒有高度（名字、血條都沒寫）：沒有標籤」。

### 改判定（宣告第 6 節）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `OverheadTests`「part left out」裡「拿掉 `head_clearance_metres`：讀得進、告知一筆」 | 寫了的要寫對 | — | 改成：完整檔拿掉高度＝錯誤並點名；只寫 `bar` 不寫高度也是錯誤（新列） | 改後的案例；新突變 `pvp-overhead-clearance-optional` |
| `OverheadTests`「none of the parts」：遺棄清單 4 筆 | 缺段要告知 | 不再為 head clearance 告知一筆（沒有標籤可擺，不是被遺棄的效果） | 3 筆，且逐筆確認沒有提到 head_clearance | 改後的案例 |
| client「a presentation file not there」：`overhead.json` 4 筆、總數 6 | 缺段告知一次 | 同上，少 head clearance 一筆 | 3 筆、總數 5 | 改後的案例 |

### 測試與突變

- logic 104／104、client 132（排除 `network*`，2 skipped）。
- 突變：新增的 `pvp-overhead-clearance-optional`（把檢查改成 `if (false)`），加上殺它們的測試被改過的 `pvp-overhead-settings-unchecked`、`pvp-overhead-name-settings-unchecked`、`pvp-overhead-part-untold`、`pvp-presentation-file-untold`、`pvp-presentation-written-untold`。結果：6／6 killed。

