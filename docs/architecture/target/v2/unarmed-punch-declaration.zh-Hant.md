# 空手揮拳：事前宣告（`v8-arch-gyo2-unarmed-punch`）

任務卡 2026-11-30。這份是事前宣告；修訂 4 已由使用者核准（修訂 5），**修訂 7 也已核准**（修訂 8，「#397 修訂 7 核准，Jab／Cross 隨機」）。實作排在換槍 #384 合併之後（F1，已定）。**收槍的目標怎麼記（K）已定 K3′**（修訂 12）；K3′ 的實作排在 #427（音效）合併進 `gyo2` 之後。修訂 12 已由使用者動工前核准（「#397 修訂 12 核准」）；**修訂 13（第一人稱的事件表）是使用者已定的方向，照主會話的指示寫完直接做**；修訂 14（玩家身上的 `WeaponTiming` 公開）是主會話判的；修訂 16（第一人稱表的 `seconds` 與拳頭的片段）是使用者定的（主會話轉來）；修訂 17 是照已定的 K3′ 實作；修訂 18（開槍聲看武器的格式）、修訂 19（sfx 沒有 groups 時武器的聲音）是主會話判的；修訂 20（撿槍走正常換手、開槍聲從 `sync_seconds` 的對齊點起播）是使用者定的（主會話轉來），在 #397 合併後用後續 PR 做；修訂 21（#437 審查的處置）是使用者定的兩題（「#437 兩題都 A」）加主會話交的範圍，用另一個後續 PR 做。作者 Opus 5.5／high。

修訂 1（2026-11-30）：照主會話轉來的使用者問題「第一人稱的動畫，能不能用第三人稱的來改？」，第 2.4 節加 `Model::Retarget` 的查證與兩套 rest pose 的比較，第 3 節加網路查證（UAL 能不能做第一人稱），決策點 E 改成主會話給的三個方向（E1 離線、E2 執行期、E3 真第一人稱）加 E4（E2 原型→E1 精修）、E5（不畫）。推薦不變（E1）。

修訂 2（2026-11-30）：**使用者動工前核准**（HANDOFF `v8-arch-gyo2-render-b2-b4-punch-approved`）。原話：引用主會話列的「等你核准的：換槍 #384、I1 #390、B2 #394、B4 #396、揮拳 #397」回「核准」（head `3787d44c`）。使用者沒有逐題選，視為照推薦：A1、B1、C1、D1、E1、F1；「卡片自己判」的各項一起核准。照 F1，實作等換槍 #384 合併進 `gyo2` 後才開工，由主會話通知。加第一人稱手臂片段的交付規格。

修訂 3（2026-11-30）：**使用者在本卡改了方向，推翻 A1**。原話（依序）：「Punch 其實可以把他當成一個武器，默認持有的，放下武器就默認有這個」；卡片問兩題，使用者選「武器圖鑑裡一把，非物品（推薦）」「有槍時也能主動收槍」；卡片給看法後：「可以，照這個寫修訂 3，轉給主會話」。改了的地方：
- **A**：A1（角色資料 `unarmed`）→ **A4：拳頭是武器圖鑑裡的一把預設武器，不是物品**（第 4.1 節）。拿掉 `UnarmedRules`、`UnarmedTiming`、`JudgeAttack`：揮拳就是用預設武器開一槍，走開槍的同一條路。
- **新功能：主動收槍**：有槍時也能收起來換成拳頭（第 4.9 節）。原本在「不做」。
- **新的決策點 G～J**（第 10 節）：收槍鍵、拳頭的拔出收起片段、手臂片段放哪、武器表的兩層由誰改（修訂 4 已定）。
- B1、C1、D1、E1、F1 的決定不變；D1、E1 的寫法跟著 A4 調整（第 4.6、4.7 節）。
- 這一版要使用者再核准一次（第 10 節的改判與新決策點）。

修訂 4（2026-11-30）：使用者在主會話對第 10.3 節的決定（HANDOFF `v8-arch-gyo2-unarmed-punch-g-j`；**還不是核准**）。原話：「收槍鍵：長按F」「拳頭的拔出、收起動畫：照建議」「手臂揮拳片段放哪：照建議」「weapon.json 拆兩層的改動誰來做：照建議」。照這個改：
- **G：長按 F**（使用者自己提的，不是卡片推薦的 G1 另設 `X`）。長按在 Client 判、門檻是資料（初值 0.4 s）、短按 F 沒有意思（第 4.9.1 節）。
- **H1**：拳頭不做拔出、收起片段，各 0.1 s。
- **I1**：手臂片段放 `weapons/fists/viewmodel/animations/`（推翻 `-weapon-model-draw-hide-emptyhand` (4)）；交付規格的檔名與位置跟著改（第 4.7.1 節）。
- **J1**：`weapon.json` 的兩層（與 `world` 選填）在 I1 裡一開始就做，由主會話轉給 I1 卡；本份不再自己定一份形狀，改寫成「照 I1 的兩層」。
- 要使用者在主會話核准這一版。

修訂 5（2026-11-30）：**使用者動工前核准修訂 4**（HANDOFF `v8-arch-gyo2-unarmed-punch-approved`）。原話：「#397 核准」（head `17602407`）。核准的內容：A4、主動收槍、B1、C1、D1、E1、F1、G 長按 F、H1、I1、J1；卡片自判（長按 F 在 Client 的輸入層判、門檻寫成資料 `controls.json`、短按 F 沒有意思，以及第 10 節列的其他自判）一併核准。**開工條件**：照 F1，換槍 #384 合併進 `gyo2` 之後（#384 排在 I1 之後，I1 等 net 批 #393），由主會話通知。手臂片段由使用者做好直接交給本卡：開工前收到時只照第 4.7.1 節檢查格式（骨架、幀率、長度、單位），結果回報主會話、不提交；開工後照第 4.7.1 節放進 repo、登記 catalog。

修訂 6（2026-12-02）：記下使用者在換槍卡 #384 的新原話「1）沒有武器，使用拳擊姿勢，攻擊就是揮拳，動畫是Punch_Jab + Punch_Cross 隨機放。」——和 D1「輪流」不同、也碰到第 7 節「不做」的拳擊姿勢；**決定先不改**，寫在第 4.6 節末與第 10.1 節，等使用者定與第三人稱持握狀態的研究卡結論。

修訂 7（2026-12-02）：照第三人稱持握研究 #409 的決定（HANDOFF `v8-arch-gyo2-tp-holding-q1-q5`）改。原話：Q2「Q2 照建議，其實是有動畫的，但是要付錢，所以目前，先這麼作，但是，不要寫成硬編碼，直接在切成性的fbx。統一的資產管理。」（複述後「對，烘成新的 FBX」）；Q4「Q4 照建議」；Q5「Q5 換成拳擊姿勢，沒有單純的空手。（拳擊的第一人稱我自己調）」。照 #409 研究 `research/third-person-holding-states.zh-Hant.md` 第 6.3 節改：
- **第三人稱**（第 4.6 節整段改寫）：拳擊架式是角色的**基本組**（持握批做，烘成獨立 FBX、走資產管理）；出拳是拳頭 `weapon.json` 覆寫表的 `shoot`：`[Punch_Jab, Punch_Cross]`。拿掉本份原本的 `punch_left`／`punch_right`、`UpperClip::PunchLeft`／`PunchRight`、`shotAction`、`presentation.json` 的 `punch_seconds`、`body_action: "punch"`。本批只定「這一拳播第幾段」的規則與拳頭的表。
- **先後**（F）：持握批（T1）先，本批接著（Q4）；仍要等 #384。
- **第一人稱**（E）：對照 Q5「拳擊的第一人稱我自己調」，E1 不變，待機片段就是拳擊架式（第 4.7、4.7.1 節）。
- **I1 已合併**（#390，2026-12-01）：武器表的兩層就是本份要的形狀（`rules.magazine{capacity, reload_seconds, caliber}`、`world` 選填、`body_action` 只有 `shoot`），第 4.1 節照實際的寫。
- 「不做」拿掉拳擊姿勢那一條（第 7 節）、RC-3 改寫。
- 這是改已核准的宣告：要使用者在主會話再核准（已核准，修訂 8）。Jab／Cross 輪流還是隨機仍待使用者定（已定隨機，修訂 8）。

修訂 8（2026-12-02）：**使用者核准修訂 7，Jab／Cross 改成隨機**。原話（主會話）：「#397 修訂 7 核准，Jab／Cross 隨機」。第 4.6 節的「待定」改成定案：序號＝`hash(Owner.userId, PlayerCombat.shots)`，兩端各自算出同一值，不加狀態；第一人稱照同一個值選左右。D1（輪流）改成 D4（隨機）。實作仍等 #384 與持握批 T1 合併。

修訂 9（2026-12-02）：使用者補充（主會話）：「注意，這個隨機，是動畫而已。傷害和出拳頻率（攻擊間隔）還是一樣的。」寫明：序號**只選動畫**（`Punch_Jab` 或 `Punch_Cross` 的片段）；傷害、攻擊間隔（冷卻）、射程、判定時機都不看序號，兩段一樣。兩段片段長度不同（0.867 s、1.000 s）：第三人稱一律拉伸到同一個跨度（0.5 s＝冷卻），第一人稱照原速播、不影響間隔。**唯一會因序號不同的是上半身姿勢，也就是 Match 擺命中形狀用的姿勢**——這是姿勢，不是數值（第 4.6 節）。檢查過全文，沒有讓兩段數值不同的寫法。

修訂 10（2026-12-04）：**開工前對照**（主會話通知 #410 已合併，HANDOFF `v8-arch-gyo2-1204-merge-410-approve-413-425`；本分支已 merge `origin/gyo2` `91ecf06e`）。對照 #384（`cdd3402e`）與 #410（`51a04c14`）實際合併的程式，結果在第 12 節。**有一處要先決定（第 12.1 節 K）**，其他照合併後的名字改、不改意思。決定前不動工。

修訂 11（2026-12-04）：使用者對 K 的回覆（side chat 轉主會話轉來）：「K3′，先讓卡片估範圍」。**不是動工前核准，也不是 K 的最終決定。** K3′：`ActiveItem.target` 改成「想要的槽」，`target == slot`＝沒在換、`target != slot`＝正在換；0 只代表槽 0（預設武器／拳頭）。收槍＝`target = 0`，收完 `slot = 0`、`target = 0`。範圍估算在第 13 節（對照 `origin/gyo2` `87c8c3da`）。不動工。

修訂 12（2026-12-04）：**K 已定 K3′**（主會話轉來，HANDOFF `v8-arch-gyo2-unarmed-k3prime`）。原話：「照建議」（回答 side chat 問的 K3′／K1）。比過的：第 13.6 節的 K1 與 K3′。理由（side chat 轉述）：這一輪是建機制，保守的選項會被上層蓋住、沒人回頭改；K1 留下的形狀之後還得改，codec 屆時一樣要升版。照第 13.6 節卡片的建議一起定：加建構函式（第 13.7 節）、`ActiveItemCodec` 版本 2 → 3。**先後**：#427 先合併（K3′ 會碰 #427 的 `change.target != 0` 那一行），K3′ 的實作在 #427 合進 `gyo2` 之後 merge `gyo2` 再接上；那一行由本批改。第 12.1、13 節、第 9.1～9.3 節、第 4.9 節跟著改。**這不是動工前核准**；動工前核准仍要使用者在主會話給。本分支已 merge `origin/gyo2` `8c2613c3`（`87c8c3da` 之後只改文件，第 13 節的行號不變）。

修訂 13（2026-12-04）：**第一人稱改成「事件 → 片段」的表**（主會話轉來，HANDOFF `v8-arch-gyo2-viewmodel-event-clip-table`；起因是第 0～2 步碰到停止條件 7：拳頭沒有 `Reload`／`Draw`／`Hide`，Client 讀不進來）。使用者原話（先提方向）：「這個能改到配置裡面去嗎？查一下各家，是如何做動畫的？我感覺這個就是一個類似事件的東西。不一定需要規定的素材，而是我什麼狀態下觸發了什麼Event，畫面出現了什麼片段，如果送出的事件沒有對應實現，畫面就沒有變化（遺棄事件）」；看完對照後：「照 Bevy 的方式改，遺棄事件選 B，轉給主會話。」比過的：遺棄事件 A（靜默丟掉）與 B（每把武器、每個事件只記一次 log），選 B；原本卡片問的 viewmodel 整個改選填（A）／等素材（B）／臨時片段（C）因此不成立。主會話判在本批做、寫完修訂 13 推上後直接接著做（使用者已定的方向）；估時超過 1.5 倍、要動 Engine、碰到其他使用者決定時停下。範圍、檔案、測試、突變、估時在第 14 節。拳頭的 `Idle`、`Shoot` 片段未交時：**使用者選 D**（主會話轉來，HANDOFF `v8-arch-gyo2-fists-fp-clips-d`；原話「D，轉給主會話」）——拳頭的表先不列第一人稱片段，事件全部遺棄（第一人稱畫面不變，每事件記一次 log），傷害、冷卻、第三人稱出拳照常；片段交了只在表裡補兩列、程式不動；#397 的 PR 不等素材。比過的：B 等片段才收 PR、C 先放「仮」臨時片段。

修訂 14（2026-12-04）：**玩家身上的 `WeaponTiming` 公開複製**（主會話判，HANDOFF `v8-arch-gyo2-unarmed-weapon-timing-public`；原本第 4.2、4.5 節寫私人）。起因：實作時發現 Engine 的 `privateComponent` 是「整個型別」的開關（`engine/net/Replication.hpp` `ComponentEntry::privateComponent`；誰看得到由 `PeerVisibility::ShowPrivate<T>(entity)` 逐實體開），而物品上的 `WeaponTiming` 本來就公開（第三人稱的換彈動畫、Match 擺 hitbox 讀 `ReloadOf`）。查證：沒有呈現或判定要讀別人預設武器的時序（`ReloadOf` 對沒有彈匣的武器回空，第三人稱出拳讀 `ShotRecord`／`lastShotTick`）；公開也不多洩漏：預設武器一定沒有彈匣（`reloadEndTick` 恆 0），`nextShotTick`＝公開的 `lastShotTick`＋規則的冷卻；頻寬每一拳每個 Peer 多一筆 16 B 差分；rollback digest 不受影響（`authority.Component<WeaponTiming>` 本來就在）。比過的：B 型別改私人、`ShowPlayers` 對每個 Peer 開全部物品的時序（約 10 行，O(Peer×物品)，物品那份變成「私人但人人看得到」、動到 I1 已合併的物品複製）；C 另立玩家專用的私人型別（`Wielded.state` 一條路拆兩條，`UseWeapons`／`Die`／重生／`AnimatePlayers`／`JudgeShots` 都要分）。選 A（保持公開）：私人藏不住任何東西，B、C 只是為了對應宣告字面加結構。第 4.2、4.5、9.1、9.7、9.8 節跟著改。

修訂 15（2026-12-04）：第 6 步審查後的修正（卡片自判，報告給主會話）。設計審查指出兩件，第 14.3 節跟著改：(1) 換槍、換彈的時間段只檢查「現在 ＜ 結束」，換槍收起時（拔出的時間段還沒開始）若沒有 `Hide` 列，會掉進 `Draw` 的第 0 幀——改成「開始 ≤ 現在 ＜ 結束」；(2) 一幀只記第一個被跳過的事件，排在後面的 `Idle` 缺列永遠不記——改成全部記下。審查建議的「缺列一律回 `Idle`」沒有採用：新一條命的 `Draw` 進行中開了一槍、`Shoot` 沒有列時，回 `Idle` 會讓畫面跳掉，和「畫面就沒有變化」不合；往下找（沒送這個事件時會顯示的）才合。

修訂 16（2026-12-04）：**拳頭的第一人稱片段交付；第一人稱表加選填的 `seconds`**（主會話轉來，HANDOFF `v8-arch-gyo2-fists-fp-clips-delivered-seconds`）。使用者原話：「等等，揮拳速率不能在配置裡面改嗎？」；看完主會話的答覆後：「用設定版的 A，轉給 #397」。定下的：第一人稱「事件 → 片段」表比照第三人稱的 `third_person.shot_seconds` 加兩個選填欄位——每個事件可填 `seconds`（播放長度，不填＝原速）、`Shoot` 可填一組片段隨機選一段（同第三人稱 `shoot` 陣列與 D4 的序號；修訂 13 已做）；拳頭寫 `Shoot: [Punch_Attack_Left, Punch_Attack_Right]`、`seconds: 0.5`；冷卻不改、素材不改、程式不寫死「拉伸到冷卻」。比過的：改冷卻（改玩法、進 rulesDigest）、使用者把素材剪到 0.5 s 內、照原速接受連打被切。格式與語意在第 14.3 節；素材的五點（檔名、待機長度、手臂模型、根骨頭補償、`authoring/`）卡片自判，理由在第 14.8 節，不需要再問使用者。第 4.7、11、14.3、14.5、14.6 節跟著改。

修訂 17（2026-12-04）：**第 3 步：K3′、`select 255`、長按 F**（#427、#416 已合併，主會話通知；本分支已 merge `origin/gyo2` `44a696b4a`，merge commit `088ae1e89`）。照第 13.7 節做。第 13.7 節沒寫到、由卡片自判的地方：
1. **「在不在換」只有一個讀法**：`ActiveItem::Changing()`（`target != slot`）。`Ready()`、`SwitchWeapons`、`HeldChangeOf`、`PickUpItems` 都呼叫它，`target != slot` 不散在各處。
2. **撿起**（第 13.1 節 #9）：條件是「`slot == 0` 且沒在換」，成立時整個換成 `Holding(plan.slot)`，連 `readyTick` 一起歸零。以前只改 `slot`、留著 `readyTick`；兩者只在「收槍後、拳頭還在拔出時撿起槍」才不同。照 I2 的原意，撿起的槍直接在手上、不拔，所以歸零。
3. **目標格空了**（第 13.1 節 #6）：`target = slot`，`since` 留著（#384 原本也留著 `since`）。#384 沒有這一支的測試，K3′ 改了它，所以補 `[ws-target-gone]`。
4. **長按 F 怎麼交給 step**：`StepInput` 多一個 press `holster`；Sim World 的 `StepInputOf` 把它寫成 `select = 255`。present 層不認得 world 的保留值，所以不在 `Controls` 寫 255。同一 step 同時有數字鍵時，收槍優先（兩個鍵同一 step 很少見，選一個固定的）。
5. **`Controls` 一定要有設定**：`explicit Controls(const ControlsSettings&)`，沒有預設建構（第 4.9.1 節「程式不留預設值」）。按住的計時不看遊戲有沒有拿著指標；按住到門檻時遊戲沒拿著指標，這次按住就不送（重新拿到指標後仍按著，也不補送）。
6. **#384 的兩個測試改了 `select` 的值**：`[ws-one-weapon]`、`[ws-ignore]` 原本把 `255` 當「超過角色欄位的值」。現在 `255` 是收槍，所以從那兩個迴圈拿掉 `255`。「超過欄位」仍由 `7` 守（角色只有 6 欄）。「拳頭在手上時 `255` 不理」改成新斷言 `[ws-holster-in-hand]`。寫進 dev_log 的改判定的檢證。
7. **第 4.8 節「開槍聲看武器」不在本修訂**：要改 #427 的 `sfx.json` 格式（v6 → v7）和 `SoundCuesTests.cpp` 的期望值（停止條件 7），已轉主會話（A：shot cue 拿掉 clip，武器的 `viewmodel.event_sounds.json` 加選填 `shoot`；B：sfx 不動，武器的蓋過；C：只加「不出聲」旗標）。主會話判 A，見修訂 18。

修訂 18（2026-12-04）：**開槍聲看武器（第 4.8 節）照 A 做**（主會話判，不交使用者；使用者要推翻時主會話再轉）。主會話的理由：沒有推翻使用者的決定（#427 的 sfx 格式是卡片自己的設計）；A 讓 `sfx.json` 管「怎麼聽到」、武器表管「播哪個聲音」，格式說的就是實際行為；B 留下沒人讀的 clip，C 只做了第 4.8 節的一半。格式與播放在第 4.8 節。卡片自判一點：**開槍 cue 也不帶 `group`**——武器的 `shoot` 用 `ParseEventSound` 的格式，本來就必填 `group`，cue 再帶一個就有一邊沒人讀（已告知音效卡）。和音效卡（G4，PR #435）的分工：`sfx.json` 只由本批升 v7；G4 只放寬讀取、不升版；`SoundCues.cpp` 的 cue 迴圈兩邊都動，後合併的一方解衝突（`IsShotCue` 的分支留在「有寫」那一邊）。`SoundCuesTests.cpp` 的期望值改變寫進 dev_log 的改判定的檢證（停止條件 7，照主會話先前的條件）。
修訂 19（2026-12-05）：**sfx 沒有 groups 時武器的聲音**（主會話判 A，HANDOFF `v8-arch-gyo2-sound-groups-absent`；#435 的審查發現）。`ParseEventSound` 不動；呼叫端 `LoadViewmodel` 在 sound settings 整段沒有群組時跳過那個聲音（`magazine_in`、`shoot`）、記一次 log；群組有寫但沒有那個名字，照舊拒絕。本分支的 `ParseSoundSettings` 要求每個帶 clip 的 cue 都有群組，所以「沒有群組」要等 #435（只寫版本的 `sfx.json`）才出現；端到端的測試由後合併的一方補（本批後合併就在 merge #435 時補）。同批也照第 6 步的審查改：開槍聲的 gain 乘積上限 4（`present::Scaled`；volume 4 × gain 4 原本是 16，超過混音器的 `kMaxGain` 8 會 assert）、拿掉 `HeldChange::target`（沒有正式程式讀）、撿起時正在換的判定補測試。

修訂 20（2026-12-05）：**撿槍走正常換手；`sync_seconds` 是音檔裡的對齊點，開槍聲從那裡起播**（使用者定，主會話轉來；#397 第 6 步審查留給主會話的兩題）。#397 已合併（`efeb9dd2a`），本修訂是後續 PR（分支 `claude/gyo2-punch-pickup-sync`，從 `origin/gyo2` `f767dc596` 開）。
1. **撿槍**（HANDOFF `v8-arch-gyo2-unarmed-pickup-sync-seconds`，原話「兩題都照你的建議」；改修訂 17 第 2 點與第 13.1 節 #9）：空手（`slot == 0` 且沒在換）撿起武器時，不再整個換成 `Holding(plan.slot)`，改成開始一次換手：`target = plan.slot`、`since` 是撿起那一步的 tick（`Interacted::tick`，和 `PickupRecord` 同一個）。之後由 `SwitchWeapons` 照一般換手走：拳頭收起（拳頭的 `hide_seconds`）→ 換到那一格 → 槍拔出（槍的 `draw_seconds`，`readyTick`），拔出前不能開槍。拳頭還在拔出時（收槍剛走完）撿起，拳頭的拔出被切掉，和按數字鍵換槍時一樣（`-weapon-switch-draw-interrupt`），`readyTick` 不歸零、等換到槍時改成槍的。理由（主會話，使用者採納）：撿槍不該跳過換手的時間成本，否則「收槍→撿槍」比正常換槍快。正在換的時候撿起，照舊只放進那一格、不動換手（`[ws-pickup-changing]`）。聲音跟著換手（`PlayerSoundWatch` 不用改；`[sound-pickup-not-draw]` 的單元測試判定不變，只改註解）：~~撿起後會聽到收起與拔出~~（修訂 21 改：撿起只在權威端跑，Local World 與 Client 領先不多時聽到收起與拔出；Client 領先超過拳頭的收起〔約 7 步〕時，重新模擬後第一個看到的已是換完的狀態，只聽到拔出。遊戲的時間不受影響，拔完的時刻由權威定）。
2. **`sync_seconds`**（HANDOFF `v8-arch-gyo2-shot-sound-sync-offset`；使用者問「那我如何對其音效？例如換彈時的音效我如何與音頻文件對其。」，看完主會話的 A、B 後原話「改選B」；同一題先前的「開槍聲寫了就拒絕」作廢；改第 4.8 節的格式）：`sync_seconds` 只有一個意思：**音檔裡的對齊點**（事件在音檔的第幾秒被聽到）。兩種聲音都改成選填，不寫＝不對齊、從頭播，不可為負。
   - `magazine_in`：照舊，提前 `sync_seconds` 起播，讓對齊點落在 `magazine_in` 那一刻（`ClientWorld.cpp` 換彈聲那一段）。不寫＝在 `magazine_in` 那一刻從頭播。（修訂 21 改：來不及提前時，已過去的部分用 `clipOffset` 跳過，和 `shoot` 同一個模型。）
   - `shoot`：在開槍那一刻起播，從對齊點開始，前段跳過：`PlayRequest::clipOffset`（Engine 混音器，`Mixer.hpp:58-60`）＝`present::SyncFrames(sound, AU::kSampleRate)`（`sync_seconds × 48000`，取最近的 frame；修訂 21 起是 `present::ClipFrameAt(sound, 0.0, AU::kSampleRate)`）。不寫＝從頭播。
   - 出貨的 Nailer、AK 的 `shoot` 拿掉 `"sync_seconds": 0.0`（不寫就是從頭播，聽起來不變）；`magazine_in` 的 0.33 不動。
3. **測試與突變**：新測試 `[ws-pickup-change]`（拳頭拔出中撿起 AK：開始換手、`since` 是撿起那一步、拳頭收起後換到 AK、`readyTick` 是撿起 + 拳頭收起 + AK 拔出、拔出前開槍不出、拔完開一槍）；`[sound-sync-optional]`（不寫對齊點讀得進來、是 0）；`[sound-sync-frames]`（秒換 frame，0.25 s＝12000、最近的 frame、超過上限取最大值）；`[pvp-shot-sound-sync]`（Client 端到端：Nailer 的對齊點改 0.1 s，開一槍後 Client 的混音器裡有一個播放從第 4800 個 frame 起播：排程中的播放頭在 4800，送出時刻已過、已混一個 frame 的在 4801；修訂 21 照實際測試改寫）；拒絕的輸入加「開槍聲的對齊點是負的」。期望值改變的既有測試（`[pu-local-pickup]`、`[ws-pickup-ak]`、Local World 的撿起）寫在第 9.6 節與 dev_log 的改判定的檢證。突變照 D184：新的、find 改寫的、殺它們的測試被改到的。
4. **A/B（第 9.5 節）不重跑**（沒有跑，是讀程式的判斷）：核心 PvP 的腳本只按跳、開火、換彈、蹲（`tests/object_fps_pvp/script/CorePvpScript.cpp:385-389`），不按互動，所以沒有撿起；每個玩家進場就拿 Nailer（同檔 `:276-277`），撿起的分支（`slot == 0`）也進不去。武器的事件聲音只有 Client 的聲音讀，腳本的結果行不讀。各 digest 有沒有變沒有查；就算變，也在第 9.5 節「允許不同」裡。審查認為要跑時再跑。

修訂 21（2026-12-05）：**#437 審查的處置**（批次 `v8-arch-gyo2-unarmed-punch-review-fixes`；分支 `claude/gyo2-punch-review-fixes`，從 `origin/gyo2` `c695e4a38` 開）。範圍是主會話交的五條（主會話轉使用者原話「#437 兩題都 A」）；不另交核准，碰到停止條件或要動 Engine 就停。
1. **建議採用的 8 條**（#437 的設計審查 S1～S4、C3、C4，純粹的 Code Review 1、6、7）：
   - 「開始換手」只有一個定義：`BeginChange(ActiveItem&, to, now, inHand, timings)`（`world/Wielding.hpp`，和 `StopReload` 放在一起），`SwitchWeapons` 與 `PickUpItems` 都呼叫它；撿起那一份原本沒有停換彈。行為不變：預設武器帶彈匣在載入時就被拒（`PvpWorld.cpp` 讀 `default_weapon` 那一段），拳頭不會在換彈中，所以撿起時停換彈是空操作，也沒有能殺的突變。
   - 預設武器的 `hide_seconds` 是 0 時，撿起比選槍晚一步換到（#437 設計審查 C1）：**不改**。原因在排程：撿起在 PostUpdate、`SwitchWeapons` 在 Update，撿起那一步的 `SwitchWeapons` 已經跑過。拳頭的 `hide_seconds` 是 0.1 s，出貨內容碰不到。
   - Local World 的撿起：同一個測試再跑 1 s，查 `slot == kPrimary`；第 9.6 節那一列更正（「Local World 會把換手走完」修訂 20 時沒有判定在守）。
   - 第 13.3 節、第 13.7 節與 `SoundCues.hpp` 的 `WeaponChangeTicks` 註解裡「撿起直接拿上手」的說法，標上修訂 20 起的實際行為。
   - 修訂 20 第 1 點「撿起後會聽到收起與拔出」改成實際行為（見該點）。
   - `SyncFrames` 改名 `ClipFrameAt`（第 2 點），下限夾到 0：負數或 NaN 轉成 `uint32` 原本是 undefined behavior。
   - 修訂 20 第 3 點對 `[pvp-shot-sound-sync]` 的描述照實際測試改寫（已起播的收 4801）。
   - 新的 Client 測試移到 punch 測試的說明註解前面；`SendSound` 的 `PlayRequest` 改成 designated initializer。
2. **換彈聲的對齊模型（使用者 A）**：兩種聲音同一個模型。對齊點在事件那一刻被聽到，所以起播時刻是「事件 − 對齊點」；起播晚於這個時刻時（換彈開始得比它晚、frame 晚到），已過去的部分用 `clipOffset` 跳過，不再從頭播、讓對齊點落在事件之後。`present::ClipFrameAt(sound, sinceEvent, framesPerSecond)`：事件後 `sinceEvent` 秒聽到的 frame＝`round((sync + sinceEvent) × fps)`，下限 0、上限 `uint32` 最大值。開槍聲是 `sinceEvent = 0`（在開槍那一刻起播）。換彈聲經 `present::StartOf(sound, 這一 frame 的時刻 − 事件, 一個 step, fps)`：起播時刻在下一個 step 之內就預排（`PlayRequest::at` 往後推那麼多、從頭播），已過去才用 `ClipFrameAt` 跳過；畫面一次看到一個 step 的模擬，不預排的話正常情況下每次都要切掉開頭 0～1 step（#447 純粹的 Code Review should 2）。別家：kira 把「何時播」和「從哪裡播」分成 `start_time`、`start_position`（#437 審查引 `kira/crates/kira/src/sound/static_sound/settings.rs:47-63`，未抽查）；這裡「何時播」照舊是送出的時刻，「從哪裡播」是 `clipOffset`。
3. **主動收槍後撿槍（使用者 A）**：不改行為。「空手」只看 `slot == 0` 且沒在換，不記收槍是不是主動的；有槍、主動收成拳頭的玩家撿到槍也換過去。補一個測試把它固定下來（`[ws-pickup-after-holster]`）。
4. **Client 的短暫取消（#437 純粹的 Code Review 8b，未確認）**：先量。新測試逐 frame 看自己的 Client 的 `ActiveItem`：撿起後開始換手、還沒拿上手之前，有沒有一個 frame 回到「沒在換、拳頭在手上」。量到確實會短暫取消就停下回報主會話，不自己修。
5. **不做**：`PlaySounds` 抽純函式（主會話記進〈後續小事〉）；測試裡寫死的武器時間、`[sound-pickup-not-draw]` 改名（暫緩，照 #437 審查處置）。
6. **測試與突變**：新測試 `[sound-clip-frame-at]`（單元：提前起播＝0、晚 50 ms＝2400、事件後＝對齊點之後、比起點還早＝0）、`[sound-sync-frames]` 加負數與 NaN、`[pvp-reload-sound-late]`（Client 端到端：換彈事件放在換彈開始、對齊點 0.2 s，播放從約第 9600 個 frame 起播，不是 0）、`[ws-pickup-after-holster]`、`[pu-local-pickup]` 的 Local World 斷言、`[pu-client-change-kept]`（第 4 點的量測）。`[sound-start-of]`（單元：起播時刻在 step 之內＝延後送、從頭播；剛好＝現在、從頭；已過 50 ms＝現在、2400；在事件＝現在、對齊點；更遠＝還不送）。突變照 D184：find 改寫的 8 個、新的 6 個。

**使用者原話**（最初）：「我要加一個功能，應該不算複雜，就是空手的情況下如果是用使用射擊鍵（鼠標左鍵）就是揮拳，動畫應該在UAL系列裡面有。」

**依據**：HANDOFF `v8-arch-gyo2-inventory-i1-a`～`-f`、`-inventory-i1-approved`、`-inventory-settlement`、`-authority-hash-not-fixed-needs`、`-weapon-switch-*`、`-weapon-model-draw-hide-emptyhand`、`-render-b2-b4-punch-approved`；#390 分支（`claude/infallible-mayer-554ad2`，head `04816cb7`）的 `inventory-integration-declaration.zh-Hant.md`、`inventory-i1-declaration.zh-Hant.md`；#384 分支（`claude/gyo2-weapon-switch`，head `2132e237`）的 `weapon-switch-declaration.zh-Hant.md`；`origin/gyo2` `3eac99d5` 的程式。

---

## 0. 結論先講

### 0.1 用遊戲的例子

你在訓練圖剛進場，身上沒有槍（I1 之後，裝備欄沒有武器＝`ActiveItem{0}`）。這時手上拿的是角色的**預設武器：拳頭**。按滑鼠左鍵：

1. 第一人稱看到手臂打出一拳；第三人稱的對手看到你的上半身打出一記刺拳，下一拳換另一隻手。
2. 按下那一步，Match 從你的眼睛沿視線往前判 1.5 m：打到人就扣血（打頭照被打的人的部位倍率加倍），打到牆就停在牆上。
3. 0.5 秒內再按不會再打（冷卻）。

撿起槍（I2）、換到槍（`1`）以後，左鍵就是開槍。**長按 F**（約 0.4 秒），槍播 `Hide` 收起來，手上換回拳頭；按 `1` 再拿出槍。死了重生，回到第 1 把槍（沒有槍就是拳頭）。

### 0.2 結論

- **前提：作者能處理**。全部是遊戲層的資料、component、System；Engine 不改（命中判定是開槍現有的 `CastRay`，第一人稱用現有的載入路徑）。
- **拳頭是武器圖鑑裡的一把預設武器，不是物品**（A4，使用者定）：`weapons/fists/weapon.json`，和 Nailer、AK 同一種定義；角色資料寫 `default_weapon` 指到它（怪物可以指到別的）。拳頭不生成物品實體、不佔裝備欄、不進存檔、不能撿起或丟下；`ActiveItem{0}` 的意思從「空手」變成「用預設武器」。
- **揮拳＝用預設武器開一槍**：`UseWeapons`、`JudgeShots` 照舊，讀「目前的武器」時，`ActiveItem{0}` 就是持有者的預設武器；數值經 `FinalWeaponRules`（參數形狀不變）。預設武器的時序 `WeaponTiming` 放在持有者（玩家）身上。
- **武器表分兩層，I1 已做**（J1；#390 已合併）：所有武器都有的欄放 `rules`，彈匣、換彈、口徑放選填的 `rules.magazine`；`world` 選填。拳頭沒有 `magazine`＝不用彈藥、不能換彈。
- **`PlayerInput` 的欄位與 codec 都不改**；#384 的 `select` 多一個保留值「換到預設武器」。長按 F 在 Client 判，到門檻的那一步送一次這個值（第 4.9 節）。
- **命中判定**：視線射線，長度＝拳頭的 `shot_range`（B1，已定）；**時間點**：按下那一步就判（C1，已定）。
- **第三人稱**（修訂 7）：拿拳頭時的上半身是角色基本組的**拳擊架式**（持握批做）；出拳是拳頭 `weapon.json` 覆寫表的 `shoot`：`[Punch_Jab, Punch_Cross]`，本批定「這一拳播第幾段」的規則：**隨機**，序號＝`hash(Owner.userId, PlayerCombat.shots)`（D4，已定）。**隨機只選動畫**：傷害、攻擊間隔、射程、判定時機兩段一樣。Match 的 hitbox 姿勢照同一套。
- **第一人稱**：使用者在 Blender 做手臂片段（E1，已定）；掛在拳頭的 `viewmodel` 定義底下，和 Nailer、AK 同一條路（第 4.7 節）。
- **只拿 Nailer 的場次結果逐步相同**；權威 digest 的組成會變（玩家身上多了預設武器的 `WeaponTiming`）。

---

## 1. 前提表

| # | 前提 | 誰解決 | 依據／掛在它上面的決定 |
|---|---|---|---|
| P1 | `ActiveItem{0}`、身上沒有武器實體（I1 叫「空手」）；本份把它定成「用持有者的預設武器」 | 作者（I1 引入；本份加意思） | I1 宣告第 3.3 節表（`ActiveItem`：`slot`，0＝空手）、統合 S6；A4 掛在它上面 |
| P2 | 攻擊的輸入是 press `Fire`；#384 起 `automatic` 的武器看 hold `Fire`；#384 加 `PlayerInput.select`（`uint8`，0＝沒按，n＝第 n 個武器欄） | 作者 | `Components.hpp:127-132`（`PressKey::Fire`）；#384 第 4.2 節（`-weapon-switch-i`）；收槍（第 4.9 節）掛在 `select` 上 |
| P3 | 數值是資料：基礎值＋修正值，讀的地方經「取最終值」函式 | 作者 | `-inventory-i1-f`（F 選 A）、統合 S10；拳頭的數值經 `FinalWeaponRules` |
| P4 | 數值跟擁有者走 | 作者 | `-inventory-i1-f`；拳頭的數值屬拳頭這把武器，**用哪一把當預設**屬角色（`default_weapon`） |
| P5 | 權威 hash 不依賴固定的玩法需求 | 作者（遊戲的 hash 寫法）；Kernel 的 per-component `HashValue` 是 Engine 已有的機制 | `-authority-hash-not-fixed-needs`；預設武器的 `WeaponTiming` 一律在玩家身上、用 per-component hash |
| P6 | Match 判命中、Client 預測自己的時序；只回滾輸入改的值 | 作者（規則）；預測與回滾的機制是 Engine 的 net、rollback Module（不改） | `PvpWorld.cpp:1227-1229`（`UseWeapons` 兩端跑、`JudgeShots` 只在 Match）；`-inventory-u4` (a) |
| P7 | 射線查詢 `CastRay` 對 Ball、Capsule、Cuboid、BoxSet 都能用；**球掃掠打 Capsule 沒有實作**；球與 Capsule 的重疊（`FindContact`）有 | Engine（已有，不改） | `engine/modules/physics_3d/include/engine/physics_3d/Queries.hpp:11-18`；決策點 B |
| P8 | 片段搬到另一套骨架：`Model::Retarget` 吃作者給的骨對照（`JointBinding`），`BindByName` 只是其中一種做法 | Engine（已有，不改） | `engine/modules/model/include/engine/model/Retarget.hpp:11-14`、`:47-51`、`:96-102`；決策點 E 的 E2 |
| P9 | 第三人稱的片段全部來自同一個片段庫（目前 UAL1） | 作者（`CharacterRig` 的規則） | `CharacterRig.cpp:166-174`；持握批要拿掉這條（#409 研究 `research/third-person-holding-states.zh-Hant.md` 第 4.3 節） |
| P14 | 第三人稱的持握：基本組＝拳擊架式（烘成獨立 FBX、走資產管理）；每把武器在 `weapon.json` 寫覆寫表 `third_person`，一個 role 可以是片段陣列，播第幾段由 sim 給序號；換槍經 `lowered` 中間姿勢 | 使用者（#409 Q1～Q5）；做的是持握批 T1 | HANDOFF `v8-arch-gyo2-tp-holding-q1-q5`；#409 研究 `research/third-person-holding-states.zh-Hant.md` 第 4、6 節；本份第 4.6 節掛在它上面 |
| P10 | 拔槍 `Draw`、收槍 `Hide` 是武器的片段，放 `weapons/<weapon>/viewmodel/animations/`；空手的第一人稱片段放 `characters/player/arms/animations/` | 使用者（2026-11-28） | `-weapon-model-draw-hide-emptyhand` (1)(4)；拳頭變成武器後，(4) 要不要改成跟著武器放，是決策點 I |
| P11 | 換槍：舊武器 `Hide` 播完 → 換 → 新武器 `Draw`；`select` 指到空格或目前那一格時不理 | 使用者（#384 已核准） | #384 第 4.2 節規則 1～4、`-weapon-model-draw-hide-emptyhand` (2)；收槍照同一套（第 4.9 節） |
| P12 | I1、I2、存檔批三批接著合，中間不插別批 | 使用者 | `-inventory-i1-b`（B1）；F1 |
| P13 | 武器定義 `weapon.json` 的形狀（S1）由 I1 定，**已合併**：兩層（`rules`＋選填的 `rules.magazine`）、`world` 選填、`body_action` 只有 `shoot`（`games/object_fps_pvp/include/object_fps_pvp/sim/WeaponRules.hpp:1-15`、`:26-45`） | 作者（I1 定的 S1） | I1 宣告第 2.3 節、統合 S1；J1（HANDOFF `v8-arch-gyo2-unarmed-punch-g-j`） |

---

## 2. 現況（`origin/gyo2` `3eac99d5`；I1 合併後會改的地方標「I1 後」）

### 2.1 開槍的路

- **輸入**：`PlayerInput`（`world/Components.hpp:149-166`）的 `presses`、`holds`；`PressKey::Fire`（`:127-132`）。Client 把左鍵按下變成 `step.fire`，寫進 press `Fire`（`client/ClientWorld.cpp:580` 讀滑鼠、`:632` `input.Press(PW::kPressFire, step.fire)`）。
- **時序（兩端）**：`UseWeapons`（`world/PvpWorld.cpp:444-468`）：活著、沒在換彈、press `Fire`、有彈、過了冷卻 → 扣彈、設 `nextShotTick`、`lastShotTick = now`、`++shots`。I1 後改讀 `ActiveItem` 那一件的 `Magazine`、`WeaponTiming`，`lastShotTick`、`shots` 留在 `PlayerCombat`（I1 宣告第 3.3 節末）。
- **判定（只在 Match）**：`JudgeShots`（`PvpWorld.cpp:472-544`）：`lastShotTick == now` 的玩家，`ViewRay` 沿視線（`:484`），牆（`:488` `P::CastRay(walls, ray, range)`）、地板、每個活著的對手在**這一步的姿勢**上的 hitbox capsule（`:499-516`，`ResolveActions`＋`ComposeBody`＋`PlaceHitShapes`），取最近的（`sim::ChooseShotOutcome`），寫 `ShotRecord`、扣血（`:532` `sim::ShotDamage`）、寫被打的人的 `HitRecord`、`Die`。
- **登記**：`PvpWorld.cpp:1227-1230`：`UseWeapons` 兩端（Client 預測），`AnimatePlayers`、`JudgeShots`、`RespawnPlayers` 只在 Match（`Fixed(..., networked)` 的最後一個參數是 `OnServer`，`:961-969`）。
- **數值**：現在是 `sim::CombatRules`（`sim/CombatRules.hpp:20-35`）的程式預設；I1 後武器 6 欄進 `weapon.json`、部位倍率與生命上限進角色資料的 `health`、經 `FinalWeaponRules`／`FinalCharacterStats` 讀（I1 宣告第 2.1、2.5 節）。

### 2.2 第三人稱的動畫與 hitbox

- `sim::AnimationInput`（`sim/PlayerAnimation.hpp:64-78`）有 `shotSeconds`、`reloadStart/End`、`hitSeconds`；`UpperClip { Aim, Shoot, Reload, Hit, HitHead }`（`:100`）。
- `ResolveActions`（`src/sim/PlayerAnimation.cpp:139-182`）：受擊優先、換彈次之、開槍再次之，每個動作的時間跨度映到整段片段（`upperProgress`）。
- `ComposeBody`（`src/character/CharacterRig.cpp:248` 起）：上半身＝瞄準姿勢＋動作片段相對第 0 幀的差（`:286-318`），只套在 `upperMask` 的骨頭上，下半身照走路。
- 片段的角色清單寫死在 `kClipNames`（`CharacterRig.cpp:29-31`，16 個），由 `characters/player/animations.animset.json` 指到 UAL1（全部 `object_fps_pvp.model.animation.ual1_mannequin`）。片段庫只能一個（`:166-174`），載入時 `BindByName`＋`Model::Retarget` 搬到 `Player_V20`（`:176-190`）。
- Match 每一步用同一套算 hitbox 的姿勢（`AnimatePlayers`、`JudgeShots` 的 `AnimationInputOf`，`PvpWorld.cpp:1380-1405`）：**第三人稱的上半身動作會改變 hitbox**。
- `CharacterDigest`（`world/ContentHash.cpp:162-176`）收所有片段的每一個 key 與 `AnimationRules`：兩端片段不同時 `MatchInfo::characterDigest` 擋下。

### 2.3 第一人稱

- 第一人稱定義 `weapons/nailer_v2/viewmodel/nailer_v2_viewmodel.json`：槍的模型、手臂模型 `object_fps_pvp.model.player.arms`、片段集（`Idle`、`Shoot`、`Reload`、`Draw`、`Hide`）、`anchor_node: main_j`、擺放。
- 片段接到模型：`BindViewmodelNodes`（`ClientWorld.cpp:2535-2570`）——`BindByName`，並要求每個對上的骨頭在兩邊的父骨頭也對上、rest scale 相同；**直接複製局部值，不經 `Retarget`**。
- 片段的選法：`ViewmodelClipAt`（`ClientWorld.cpp:920-933`）：換彈 → 開槍 → 新命的 `Draw` → `Idle`。
- 現在只有一把：`kViewmodelWeapon`（`ClientWorld.cpp:2416`）；I1 後照 `weapon.json` 的 `viewmodel` 讀，空手時不畫（I1 宣告第 3.6 節）。

### 2.4 骨架查證（本卡用 FBX 讀檔腳本列出節點樹）

證據：主 checkout `build/evidence/gyo2-unarmed-punch/`（`bones_*.txt`、`durations.txt`、`compare.txt`，腳本 `fbxbones.py`、`fbxdur.py`；只讀 FBX 二進位的節點與連結）。

| 檔 | 根 | 骨頭 | 對照 |
|---|---|---|---|
| `characters/player/arms/models/Arms.fbx` | `Armature` → `Mark23_Root` | 53 個：`Spine2_1` → `LeftShoulder1` → `LeftArm1` → `LeftForeArm1` → `LeftHand1` → 手指 `LeftHandIndex1_1`…（右手同），另有槍骨 `main_j`、`Mag_j`、`side_j` | 和 `Nailer_FPS_Idle.fbx`、AK 的 `Patchwood_AK_Idle.fbx`（art-source version03）**骨頭清單完全相同** |
| `animations/ual_mannequin/UAL1_Standard.fbx` | `Armature` → `root` | 65 個（Unreal mannequin 式）：`pelvis` → `spine_01`～`spine_03` → `clavicle_l` → `upperarm_l` → `lowerarm_l` → `hand_l` → `index_01_l`…；腿 `thigh_l`… | 和 `Player_V20.fbx` 同名（所以 `BindByName` 對得上） |
| UAL2 `UAL2_Standard.fbx`（使用者的原始檔 `Unity/`；#395 未合併） | 同上 | 65 個 | 和 UAL1 **骨頭清單完全相同** |

- **UAL 與手臂共同的骨名：0 個**（`compare.txt`）。所以照 `BindByName` 對骨，UAL 的片段一根骨頭都對不上手臂；`BindViewmodelNodes` 也要求父子關係一致（UAL 的 `clavicle_l` 在 `spine_03` 下、手臂的 `LeftShoulder1` 在 `Spine2_1` 下，中間沒有 `pelvis`、`spine_01`、`spine_02`）。
- 手臂骨架的來源仍未確認（`SOURCES.zh-Hant.md:14`）；使用者 `~/Documents/3DModel/` 的兩個 FPS 槍包的檔案清單裡沒有 `Mark23` 或揮拳片段（只看了 zip 的檔名，沒解壓）。但 AK 的第一人稱片段就是在這套骨架上做的，所以在 Blender 用這套骨架做新片段是走得通的路（E1）。
- **`Model::Retarget` 能不能吃骨名對照表**：能。它收的是 `JointBinding{source, target}` 的清單（`Retarget.hpp:47-51`），是兩邊節點的**索引**，不看名字；`BindByName` 只是產生這份清單的一種做法（`Retarget.hpp:11-14`）。實作只檢查每個索引在範圍內、每個節點最多綁一次、綁到的節點上面的 rest scale 是均勻的正數（`Retarget.cpp:123-154`）。每個節點的父座標各自從自己那一邊的參考姿勢算（`Retarget.cpp:138-141`、`:165-168`），所以兩邊的骨頭層數不同也可以（UAL 的 `clavicle_l` 上面有 `pelvis`～`spine_03`，手臂的 `LeftShoulder1` 上面只有 `Spine2_1`）。參考姿勢可以由作者給（`sourceReference`、`targetReference`，`Retarget.hpp:96-102`；不給就用 rest）。**沒有實際跑過 UAL → 手臂的 retarget**，畫面好不好看不知道。
- **兩套 rest pose 差多少**（`fbxrest.py`：用 FBX 的 `Lcl Translation`／`Lcl Rotation`／`Lcl Scaling` 加 `PreRotation`、`PostRotation`、Euler XYZ 算出模型空間的關節位置；方向用兩肩連線當「右」、胸椎到兩肩中點當「上」建一個身體座標，兩邊的軸向慣例不同也能比。Engine 讀 FBX 時另外轉成左手 Y 朝上、1 m（`engine/modules/model/src/adapters/ufbx/UfbxImport.cpp:65-68`），兩邊都轉，不影響這裡比的角度。檔裡沒有非零的 pivot 或其他旋轉順序）：

  | | UAL1（`upperarm`→`lowerarm`→`hand`） | 手臂 `Arms.fbx`（`LeftArm1`→`LeftForeArm1`→`LeftHand1`） |
  |---|---|---|
  | 姿勢 | **T-pose**：上臂水平朝外（右手 (1.00, 0.01, −0.02)） | **持握姿勢**：右上臂朝前上 (0.05, 0.58, 0.81)，左上臂朝前上、往中間 (0.41, 0.33, 0.85) |
  | 手肘的角度 | 178°（幾乎打直） | 右 122°、左 129° |
  | 上臂、前臂長／肩寬 | 0.72、0.71 | 0.75、0.78～0.80 |
  | 兩邊上臂方向差 | — | 右 約 87°、左 約 114° |

  意思：照 rest 當參考姿勢做 retarget，UAL 的「從 T-pose 到出拳」的旋轉差會疊到手臂的「持握姿勢」上，拳會打到別的方向。所以 E2 一定要另給參考姿勢（例：UAL 一段出拳前的待機幀對手臂 `Idle` 的第 0 幀），再用 IK 把拳頭拉到相機前方。比例也不同（肩寬的單位不同：UAL 0.384、手臂 0.334，檔案單位），位移要用 `translationScale` 或不帶位移。
- 片段長度（`durations.txt`）：UAL1 `Punch_Jab` 0.867 s、`Punch_Cross` 1.000 s、`Pistol_Shoot` 0.633 s；UAL2 `Melee_Hook` 0.467 s、`Melee_Hook_Rec` 0.600 s。UAL1 另有 `A_TPose`（E2 可當參考姿勢）、`Idle_Loop`（不拿槍的待機）。

---

## 3. 別家對照

| 參考 | 看到的做法 | 讀了原始碼？ | 這份怎麼用 |
|---|---|---|---|
| lightyear `demos/projectiles/src/hit_detection/server_current.rs:32-60`、`server_rewound.rs:133-170` | 即時命中（hitscan）在伺服器用射線判；回溯版用 lag compensation 的 `cast_ray_predicate_with_sample` | 讀了 | 揮拳的判定走同一種「伺服器射線」，只是短 |
| lightyear `crates/integration/avian/src/lag_compensation/query.rs:99-190` | lag compensation 只提供射線（`cast_ray`、`cast_ray_predicate`），沒有形狀掃掠 | 讀了 | 成熟的網路方案也把「打到誰」收斂成射線；B1 的依據之一 |
| avian `src/spatial_query/system_param.rs:478` `cast_shape` | 物理引擎本身有形狀掃掠 | 讀了（只看介面） | GYO 的 physics_3d 沒有做 Ball→Capsule 的掃掠（P7），B3 要改 Engine |
| lightyear `demos/projectiles/src/protocol.rs:113-133`（#384 第 1 節引） | 影響遊戲的動作放在預測的輸入裡 | #384 卡讀了 | 輸入只帶「按了攻擊」，不另加「揮拳」位元（第 4.2 節） |
| Source SDK 2013 的鈍器（`CBaseHLBludgeonWeapon::Swing`，HL2 的撬棍） | 按下就先射一條短線（約 75 單位），沒打到再用一個方塊做 hull trace 補；動畫在判定之後播 | **未讀原始碼（憑記憶）**，本機沒有 | B2（射線＋體積補）與 C1（按下就判）的參考 |
| CS 系列的刀 | 刀是固定在身上的一格；按下就判、很短的距離 | **未讀原始碼（憑記憶）** | C1 的參考 |
| GTA 系列的 `WEAPON_UNARMED` | 空手被當成一種「武器」放在武器表裡、一直在身上 | **未讀原始碼（憑記憶）** | A4（拳頭是預設武器）的參考；GYO 不把它做成物品 |
| Tarkov 的近戰欄 | 近戰武器是一件物品、佔專用的一格（刀鞘欄）；我記得的是沒有徒手揮拳 | **未讀原始碼、憑記憶**（閉源） | 近戰武器將來若做成物品，就照 S2 的物品＋專用格；和空手揮拳是兩件事（第 4.1 節） |
| Unreal Lyra 的近戰（`GA_Melee`）與 Unreal GAS 的 base＋modifier | 近戰是一個 ability，用膠囊掃掠；數值 base＋modifier | **未讀原始碼**（本機沒有 Unreal 原始碼，`reference-engines-local`） | 不當依據；只列為「有另一種做法」 |
| Bevy 生態（bevy、lightyear、bevy_replicon、avian） | 本機 `git grep -i "melee\|punch"` 沒有近戰的範例 | 查了，0 件 | — |
| Unity Netcode 7.2.0 | 同上，0 件；伺服器回溯的文件只講射線 | 查了 | — |

**第一人稱的片段**：CoD、Tarkov 這類 FPS 的第一人稱手臂片段是另外做的，不從第三人稱搬（**憑記憶，未讀原始碼**）。本 repo 的 Nailer、AK 也是：第一人稱片段在手臂骨架上，第三人稱片段在 UAL 上，兩套分開（第 2.3、2.4 節）。

**UAL 能不能拿來做第一人稱（網路查證；使用者要求查，主會話給網址，本卡派 web-fetch 子 agent 打開原文確認，Opus／medium，2026-11-30）**：

| 來源 | 原文確認的結果 | 和決策點 E 的關係 |
|---|---|---|
| Quaternius UAL1、UAL2 官方頁（`quaternius.com/packs/universalanimationlibrary.html`、`…library2.html`） | **部分確認**：兩頁都寫用通用人形骨架做、可用於 Unreal、Godot、Unity。頁面沒有寫「第三人稱」「全身」，也沒有提第一人稱或只有手臂的內容（沒寫，不等於「沒有」） | 官方沒有第一人稱的片段可以直接用 |
| Godot 商店 UAL 頁（`store.godotengine.org/asset/quaternius/universal-animation-library/`） | 一則「不推薦」評論（2026-08-08）確認寫了：UpperChest 的骨頭彎太多，套到別的角色上很難看。主會話摘要裡的「Rigify 上臂轉錯、改手動 X 軸或用 Rigodotify」**在這頁的 12 則評論裡找不到**（出處未確認）。商店說明寫「Compatible with other common rigs (Mixamo for example)」 | 執行期 retarget（E2）若把胸椎也對上，會帶進 UpperChest 的彎曲；只對手臂可避開 |
| 作者 Patreon `posts/universal-120-124709737` | **頁面打不開（403），未讀原文** | — |
| Codeberg `jamesonBradfield/Quaternius_IK_Rigged_with_animations` | 確認：Godot 4.6＋的 CC0 外掛，Quaternius 角色的手腳加 two-bone IK（`TwoBoneIK3D`），附已 retarget 好的 UAL1 片段；README 自稱「a foundation, not a finished system」 | 社群把 UAL 套到別的骨架時配 two-bone IK，和 E2 的做法相同方向 |
| Cascadeur `help/first_person_camera` | 確認：相機拖到頭的關節上、跟著頭動；頭的網格擋視線時藏起來 | 真第一人稱（E3）的做法 |
| Opsive `?p=985` | **部分**：只讀到模型做的摘要，提到跟著頭、沒有頭骨時取頭的位移平均；沒有讀到「相機綁頭骨、藏頭」的原文 | 同上，不當依據 |
| Unreal `first-person-rendering`（頁面標題是 5.9 文件） | 確認：第一人稱的物件用自己的 FOV 與縮放畫；進階設定另放一個世界可見的全身網格給影子與反射，第一人稱網格本身是手臂（可加腿）。**頁面沒有寫「beta」，也沒有 UE-250355**（主會話摘要裡這兩點未確認） | 這是渲染線的功能，不放在本批（第 7 節） |

---

## 4. 設計

### 4.1 拳頭的數值放在哪（決策點 A：已改判為 A4）

**A4（使用者 2026-11-30 在本卡定，推翻 A1）：拳頭是武器圖鑑裡的一把預設武器，不是物品。**

`weapons/fists/weapon.json`，照 I1 已合併的形狀（`WeaponRules.hpp:1-15` 的說明、`assets/object_fps_pvp/weapons/nailer_v2/weapon.json`）：

```json
{
  "version": 1,
  "rules": {
    "shot_damage": 15,
    "maximum_shot_damage": 30,
    "shot_range": 1.5,
    "cooldown_seconds": 0.5,
    "body_action": "shoot"
  },
  "third_person": { "shoot": "…[Punch_Jab, Punch_Cross]，格式照持握批（第 4.6 節）" },
  "viewmodel": "viewmodel/fists_viewmodel.json"
}
```

- 加 #384 的 `automatic: false`、`hide_seconds: 0.1`、`draw_seconds: 0.1`（H1）；欄名照 #384 合併後的。
- **沒有** `magazine`＝不用彈藥、不能換彈；**沒有** `world`＝第三人稱手上不畫東西。
- `body_action` 填 `"shoot"`（I1 現在唯一的值，必填）。選哪一段片段改看覆寫表（第 4.6 節），本批**不加** `punch`；`body_action` 留不留是持握批的事（#409 研究 `research/third-person-holding-states.zh-Hant.md` 第 6.3 節）。
- **欄名**：拳頭也用 `shot_damage`、`shot_range` 這些名字；改名不在本批（設計審查看）。
- `weapons/weapons.json` 列 `fists/weapon.json`。`items/items.json` **不列**拳頭（不是物品）。
- **角色資料**：`characters/player/character.json`（I1 後 version 3 → 本批 version 4）加必填的 `"default_weapon": "fists/weapon.json"`（路徑相對 `weapons/`，必須在 `weapons/weapons.json` 裡；不在、或指到有彈匣那一層的武器，都是讀檔錯誤——預設武器沒有實體，沒有地方放彈匣）。進 `characterDigest`（存武器表的索引）。
- **初值**（第 9.4 節）：我定，使用者打過再改（`-weapon-switch-j` 的做法）。

**為什麼比 A1 好**（卡片給的看法，使用者同意「照這個寫」）：

| | A1（原核准） | A4（現在） |
|---|---|---|
| 規則的型別 | 武器一種 `WeaponRules`、拳頭另一種 `UnarmedRules` | 只有 `WeaponRules` |
| 開槍與揮拳的路 | 要把判定抽成 `JudgeAttack`，兩個來源各叫一次 | `UseWeapons`、`JudgeShots` 原樣，`ActiveItem{0}` 時「目前的武器」是預設武器 |
| 第一人稱的定義 | 空手另一份定義、另一條讀法 | `weapon.json` 的 `viewmodel`，和 Nailer、AK 同一條讀法（I1 的 C3） |
| 收槍 | 要另想「收到哪裡」 | 收到預設武器，照 #384 的換槍（第 4.9 節） |
| 之後的近戰武器（刀） | 另外再想 | 「沒有彈匣那一層的武器」，刀是物品、拳頭是預設，形狀相同 |
| 數值跟擁有者走 | 拳頭數值在角色 | 拳頭數值在拳頭這把武器；用哪一把當預設在角色（怪物可以指到爪子） |
| 代價 | 不改 S1 | S1 要兩層、`world` 選填（J1：I1 已做） |

被比過、沒選的：A1 角色資料 `unarmed`；A2 武器圖鑑的隱含武器（要把三個欄各自改選填、`FinalWeaponRules` 多一個版本）——A4 是 A2 的整理版：兩層形狀取代各自選填，`FinalWeaponRules` 參數不變（下一節）；A3 模式規則表；「一件一直在身上的物品」（使用者在本卡比過、沒選：`ActiveItem` 永遠不是 0、撿起丟下存檔都要排除它）。

### 4.2 讀「目前的武器」

I1 第 3.5 節定了「讀玩家的那一件只有一個函式」。本批把它的答案改成兩種：

| `ActiveItem` | 目前的武器（規則） | 時序 `WeaponTiming` 在哪 | 彈匣 |
|---|---|---|---|
| 指到一格、那一格有武器物品 | 那一件的 `Item` → 物品定義 → `weapon` | 那一件物品上（I1） | 那一件的 `Magazine` |
| `0` | 持有者角色的 `default_weapon` | **持有者（玩家）身上** | 沒有（預設武器不能有彈匣那一層） |
| 指到一格、那一格是空的或不是武器 | 沒有（不開槍、不換彈），照 I1 | — | — |

- `FinalWeaponRules(world, weapon, holder)`（I1 第 2.5 節）的**參數形狀不變**：`weapon == 0` 時回傳 `holder` 角色的預設武器的基礎值（之後的修正值，例如拳套加傷害，一樣在函式裡面找）。
- 預設武器的 `WeaponTiming`：玩家生成時就給（固定登記、一律存在，和 `ActiveItem` 同一處）；**同一個 component 型別**，公開複製、回滾，和物品上的 `WeaponTiming` 一樣（修訂 14：原寫私人；`privateComponent` 是型別的開關，物品那份本來就公開，玩家那份的值也都能從公開的 `lastShotTick` 與規則算出）。
- `UseWeapons`：開槍的規則不分武器——活著、可以操作、沒在換槍（#384）、不在冷卻、（有彈匣那一層的）有彈、press `Fire`（`automatic` 看 hold）→ 開一槍：`WeaponTiming.nextShotTick`、`PlayerCombat.lastShotTick`、`++shots`；有彈匣那一層的扣彈。沒有彈匣那一層的武器：按 `R` 不理。
- `JudgeShots`：**原樣**。射程、傷害讀 `FinalWeaponRules`（I1 已是），被打的人的部位倍率讀 `FinalCharacterStats`（I1 已是）。所以修訂 2 的 `JudgeAttack` 抽出不用做了。
- `ShotRecord`、`HitRecord`、命中標記、受擊聲：原樣。揮拳就是一槍。
- **`PlayerInput` 不改欄位、不升 codec 版本**：左鍵照舊是 press `Fire`，意思由「目前的武器」決定。
- 不再新增 `UnarmedTiming`、`UnarmedRules`（修訂 2 的設計拿掉）。

### 4.3 命中判定（決策點 B：已定 B1）

視線射線，長度＝拳頭的 `shot_range`（1.5 m）。這就是 `JudgeShots` 本來的射線（`PvpWorld.cpp:484-488`）：牆、地板、`Shootable`、對手 hitbox、`ChooseShotOutcome`，一行都不用為拳頭改。

被比過、沒選的：B2 射線落空再用球重疊（`FindContact` Ball→Capsule）補；B3 球掃掠（physics_3d 沒有 Ball→Capsule 的 `CastShape`，`Queries.hpp:14-18`，要改 Engine）。

### 4.4 打擊的時間點（決策點 C：已定 C1）

按下那一步就判，和開槍同一步。沒有「出拳中」的狀態。被比過、沒選的：C2 `impact_seconds` 延遲判定（要處理中途死亡、換槍、回滾）。

### 4.5 權威、複製、回滾

| 項目 | 做法 | 依據 |
|---|---|---|
| 新 component | **沒有**。預設武器用既有的 `WeaponTiming`，放在玩家身上 | 第 4.2 節 |
| 玩家身上的 `WeaponTiming` | 權威（Mark）、公開複製、回滾；固定登記、一律存在 | 同物品上的 `WeaponTiming`（I1 第 3.3 節）；不設開關（`-weapon-switch-review-2b` 同理）；公開的理由見修訂 14 |
| 對手怎麼知道你揮拳 | `PlayerCombat.lastShotTick`、`shots`（公開，I1 保留）＋`ActiveItem`（公開）＝拿著預設武器開了一槍 | 不用公開時序 |
| 重生 | 玩家身上的 `WeaponTiming` 歸零（照 I1 的「每件武器的時序歸零」）；`ActiveItem` 照 I1／#384：第 1 個有武器的格，沒有就是 0（拳頭） | I1 第 3.4 節、#384 規則 6 |
| hash | per-component；每個玩家多一份 `WeaponTiming` 的 `HashValue` | P5 |

### 4.6 第三人稱的片段（決策點 D：已定 D4 隨機；修訂 7 照 #409 改寫）

**分工**（#409 研究 `research/third-person-holding-states.zh-Hant.md` 第 6.1 節，使用者 Q4、Q5 照建議）：

| | 持握批 T1（`v8-product-pvp-tp-holding`，先做） | 本批（揮拳） |
|---|---|---|
| 拿拳頭時的上半身（架式） | 角色的**基本組**＝拳擊架式；使用者 Q5「換成拳擊姿勢，沒有單純的空手」。Q2：架式不寫死在程式或組合規則裡，**烘成獨立的 FBX、走資產管理**（之後換付費動畫只換檔） | 不做 |
| 武器的覆寫表 `weapon.json` 的 `third_person`、一個 role 可以是片段陣列、`CharacterRig` 多片段庫、進 `CharacterDigest` | 定格式與載入 | 照它的格式寫拳頭的表 |
| 出拳的片段 | — | 拳頭 `third_person.shoot`：UAL1 `Armature|Punch_Jab`、`Armature|Punch_Cross`（兩段都在 UAL1，同一個庫） |
| 出拳播多久 | 覆寫表裡的跨度欄（研究建議 `"shoot": { "clips": […], "span_seconds": … }`；欄名以持握批為準） | 填 0.5 s（等於冷卻） |
| 這一拳播第幾段 | 只定介面：`AnimationInput` 帶一個片段序號，`ComposeBody` 取 `shoot[序號 % 段數]` | **定規則**（下面） |
| 傷害、射程、冷卻、判定時機 | 不碰 | 本批 |

**疊法不變**：上半身＝架式（基本組）＋出拳片段相對它第 0 幀的動作量（只在 `upperMask`）。這是現在開槍的疊法（研究第 6.2 節）。`UpperClip::Shoot` 不變——揮拳就是用預設武器開一槍（A4），開槍那一格播的是「目前武器的覆寫表的 `shoot`」。

**這一拳播第幾段的規則**（本批定；**已定：隨機**，修訂 8）：

- **D4 隨機**（使用者 12-02，原話「#397 修訂 7 核准，Jab／Cross 隨機」；更早在換槍卡 #384 的原話：「1）沒有武器，使用拳擊姿勢，攻擊就是揮拳，動畫是Punch_Jab + Punch_Cross 隨機放。」）。
- **序號＝`hash(Owner.userId, PlayerCombat.shots)`**，取 `% 段數`。兩個值都是公開複製的，Match 與 Client 各自算出同一值；同一個玩家同一拳兩端一樣，回滾重播時 `shots` 還原，序號也一樣。**不加狀態**、不用任何一端自己的亂數（上半身片段會改 Match 算 hitbox 的姿勢，兩端必須選到同一段）。
- 雜湊用遊戲已有的決定性雜湊（實作時照 `K::Hasher` 這類兩端相同的寫法），不用平台的 `std::hash`（各平台結果不同）。
- 第一人稱照**同一個序號**選左右（第 4.7 節）。
- **隨機只選動畫，不選數值**（使用者 12-02：「注意，這個隨機，是動畫而已。傷害和出拳頻率（攻擊間隔）還是一樣的。」）：序號只決定播 `Punch_Jab` 還是 `Punch_Cross` 的片段。**傷害、最大傷害、攻擊間隔（冷卻）、射程（`shot_range`）、判定時機（按下那一步，C1）都不看序號**：它們只讀拳頭 `weapon.json` 的 `rules`（經 `FinalWeaponRules`），兩段一樣。`UseWeapons`、`JudgeShots` 不讀序號；序號只在動畫那一側（`AnimationInput` → `ComposeBody`、第一人稱的片段選擇）。
- **兩段片段長度不同時**（UAL1 `Punch_Jab` 0.867 s、`Punch_Cross` 1.000 s，第 2.4 節）：
  - **第三人稱：拉伸**。兩段都拉到覆寫表的同一個跨度（0.5 s＝冷卻），用 `progress × 片段長度` 取樣（現在開槍片段的做法，`ResolveActions` 的 `upperProgress`）。跨度是一個值，不分段。
  - **第一人稱：照原速播**（現在開槍片段的做法，`ViewmodelClipAt`，`ClientWorld.cpp:920-933`）。交付規格要求兩段都在 0.5 s 以內（第 4.7.1 節）；超過時下一拳把它切掉，不會拖慢下一拳。
  - 兩邊都是**動畫跟著間隔走，不會反過來改間隔**：冷卻只讀 `rules.cooldown_seconds`。
- **唯一因序號不同的：上半身姿勢，也就是 Match 擺命中形狀用的姿勢**。Jab 與 Cross 出拳時的轉身不同，所以那 0.5 s 裡，打拳的人自己的軀幹與頭的 hitbox 位置會不一樣（hitbox 掛在 `spine_01`、`spine_03`、`Head` 上，手臂沒有）。這是**姿勢**，不是數值：被別人打中的機率可能略有不同，但打出去的傷害、間隔、距離完全相同。兩端用同一個序號，所以 Match 與 Client 看到的是同一個姿勢。
- **停止條件**：實作時若發現這個種子不夠（例：同一個 step 連打、回滾重播的邊界讓兩端算出不同值），**停下回報，不自己換種子**（第 9.3 節第 10 條）。
- 被比過、沒選的：D1 輪流（`shots` 的奇偶，修訂 2 核准，修訂 8 改掉）。

**拿掉的**（修訂 3～6 寫的，持握批的格式取代）：角色 `animations.animset.json` 加 `punch_left`、`punch_right`；`kClipNames` 加兩個；`UpperClip::PunchLeft`／`PunchRight`；`AnimationInput.shotAction`；`presentation.json` 的 `punch_seconds`（version 2）；`body_action: "punch"`。

**hitbox**：hitbox 掛在 `pelvis`、`spine_01`、`spine_03`、`Head` 與腿上，手臂沒有（`characters/player/hitbox.json`）；架式與出拳的轉身讓軀幹與頭的 hitbox 跟著動，兩端用同一套（研究第 5 節：持握的組從 `ActiveItem`＋手上的物品＋靜態資料推出，不加複製狀態）。

被比過、沒選的：D2 只用 `Punch_Jab`；D3 UAL2 `Melee_Hook`（持握批拿掉「一個庫」後技術上可行，但使用者 12-02 點名的是 Jab＋Cross）。

### 4.7 第一人稱的動畫（決策點 E：已定 E1）

UAL 的片段照骨名套不上手臂（第 2.4 節：共同骨名 0 個；rest pose 一邊 T-pose、一邊持握姿勢），一定要轉換一次。**使用者 12-02（#409 Q5）：「拳擊的第一人稱我自己調」**——和 E1 一致：第一人稱的拳擊架式與出拳由使用者在 Blender 做；待機片段就是第一人稱的拳擊架式。已定 E1：使用者在 Blender 把 UAL 的拳 retarget 到 `Arms` 的骨架、從相機角度調、匯出成手臂片段（主會話的 A）。

A4 之後的接法：

- 拳頭的第一人稱定義 `weapons/fists/viewmodel/fists_viewmodel.json`（I1，已定）：**沒有槍的模型**，只有手臂 `arms_model_asset_id`（`object_fps_pvp.model.player.arms`）、片段集、事件、擺放。`model_asset_id` 改選填（沒有＝只畫手臂）。I1 的 C3 照 `weapon.json` 的 `viewmodel` 讀，`ActiveItem{0}` 時讀預設武器的那一份——I1 的「空手什麼都不畫」變成「畫拳頭」。
- `anchor_node` 用手臂裡的骨頭（`Arms.fbx` 有 `main_j`，或 `RightHand1`），擺放初值照片段第 0 幀算，使用者看畫面調（`-weapon-switch-placement`）。**修訂 16**：交付的片段的根骨頭帶「擺到 Nailer 鏡頭前」的補償，錨點改用片段不移動的 `Armature`，offset 算成和 Nailer 同一個「模型 → 鏡頭」轉換（第 14.8 節）；手臂模型用交付的 `Punch_Arms_FPS.fbx`。
- 片段集的角色（`viewmodel.animset.json`）：`Idle`、`Shoot` 必填；`Shoot` 可以寫**一段或兩段**，兩段時用第 4.6 節同一個序號選（隨機，第三人稱與第一人稱一致）；`Reload` 在沒有彈匣的武器可以不寫；`Draw`、`Hide` 可以不寫（拳頭不寫，H1）。
- `ViewmodelClipAt`（`ClientWorld.cpp:920-933`）：不用加「揮拳」的分支，開槍那一格照第 4.6 節的序號選（隨機）；沒有 `Draw` 時新的一命直接播 `Idle`。

被比過、沒選的：E2 執行期 retarget（`Retarget`＋骨名對照表＋two-bone IK；rest pose 差 87°～114° 的校正與從眼睛看的位置沒試過）；E3 真第一人稱（渲染線）；E4 E2 原型→E1 精修；E5 不畫。

#### 4.7.1 第一人稱手臂片段的交付規格（E1，給使用者）

照現有的 Nailer 第一人稱片段檔的實際格式寫（`build/evidence/gyo2-unarmed-punch/clip_files.txt`：`Nailer_FPS_{Idle,Shoot,Reload,Draw,Hide}.fbx` 每個檔只有 `Armature`＋53 根骨頭、沒有網格，一個動作，30 fps，FBX 單位 100，`Armature` 縮放 1）。

| 項目 | 規格 |
|---|---|
| **要幾段** | **三段**：待機 1 段＋揮拳**左右手各 1 段**（D4：每一拳隨機播一段，第一人稱和第三人稱選同一邊）。只做得出一段揮拳時，交一段也可以：兩拳都播它 |
| **檔名** | `Fists_FPS_Idle.fbx`、`Fists_FPS_Punch_L.fbx`、`Fists_FPS_Punch_R.fbx`（照 `Nailer_FPS_<動作>.fbx` 的命名：武器名＋`_FPS_`＋動作） |
| **放的位置** | repo 的 `assets/object_fps_pvp/weapons/fists/viewmodel/animations/`（I1，已定：片段跟著武器走，推翻 `-weapon-model-draw-hide-emptyhand` (4) 的「空手片段放手臂資料夾」）。使用者交 FBX 給卡片，卡片放進 repo、登記 catalog。Blender 原始檔放主 checkout 的 `build/art-source/object_fps_pvp/weapons/fists/`（不進 git） |
| **骨架** | 沿用 `Arms.fbx` 的 `Armature` → `Mark23_Root`，53 根骨頭**一根都不改**：名字、父子關係、rest 都和 `Arms.fbx` 相同（載入時照骨名對、要求父骨頭也對上、rest scale 相同，`ClientWorld.cpp:2535-2570`）。槍骨 `main_j`、`Mag_j`、`side_j` 留著、不用動 |
| **縮放與單位** | `Armature` 縮放 1；匯出的單位和現有的 Nailer 片段相同（FBX 的 UnitScaleFactor 100）。最簡單：用匯出 Nailer 片段的同一組匯出設定 |
| **檔裡放什麼** | 只放骨架和一個動作（不帶網格、材質、貼圖）。動作名：`Idle`、`Punch_L`、`Punch_R`（匯出後 FBX 裡是 `Armature|Idle` 等，和 Nailer 同一種） |
| **幀率** | 30 fps |
| **待機的長度** | 約 1 秒（30 幀，和 Nailer 的 `Idle` 一樣），**循環**：最後一幀等於第 0 幀 |
| **揮拳的長度** | **0.4～0.5 秒（12～15 幀），不要超過 0.5 秒**：冷卻 0.5 秒（第 9.4 節初值），第一人稱照原速播，比冷卻長下一拳會切掉它。左右兩段長度可以不同；**片段長度不會改變攻擊間隔或傷害**（每一拳隨機選一段只換動畫）。拳頭打到最遠的那一幀放在 **第 3～5 幀（0.1～0.15 秒）**：命中在按下那一步就判（C1） |
| **第 0 幀的姿勢** | **待機和兩段揮拳的第 0 幀都是同一個「舉拳護臉」的拳擊架式**（使用者 #409 Q5：「拳擊的第一人稱我自己調」）；揮拳的最後一幀回到這個姿勢，互換時不會跳。從相機看：兩個拳頭在畫面下半部左右兩側，不擋準星 |
| **從哪裡改** | 可以用 UAL1 的 `Punch_Jab`、`Punch_Cross` 在 Blender retarget 到 `Arms` 的骨架當底，再從相機的角度調；也可以直接在手臂骨架上做。UAL 是 T-pose、手臂是持握姿勢（第 2.4 節），retarget 時先對好參考姿勢；社群碰過上臂轉錯（第 3 節，原文未確認） |
| **看畫面** | 相機照 `nailer_v2_viewmodel.json`（`vertical_fov_degrees` 55、`near_clip` 0.01）。擺放初值由卡片照第 0 幀算，使用者看畫面調 |
| **拔出、收起** | **不用做**（H1，已定）：拳頭的 `draw_seconds`、`hide_seconds` 各 0.1 s，這段時間第一人稱直接播待機 |

### 4.8 HUD、聲音

- HUD：沒有彈匣那一層的武器不顯示彈藥（拳頭）；不加圖示。
- 聲音：開槍聲現在是看 `lastShotTick` 播同一個聲音（`ClientWorld.cpp:1173-1188`）。揮拳也會寫 `lastShotTick`，**會播出射釘槍的槍聲**。所以本批把「開槍聲」改成看目前的武器：現在開槍聲是固定的 `present::SoundCue::LocalShot`／`RemoteShot`，不是每把武器各一個；本批讓聲音由武器的定義帶（帶在哪一個檔，實作時照現有的 `viewmodel.event_sounds.json` 這類每把各一份的檔定，第 11 節），拳頭沒有聲音素材＝不播；第三人稱別人開槍的聲音一樣看那個人目前的武器。揮拳、打中的音效有素材時另加（第 7 節）。
- **格式（修訂 18，A）**：
  - `audio/sfx.json` version 6 → 7：`local_shot`、`remote_shot` 只有 `volume`（必填）與 `maximum_distance`（選填），是「開槍聲多大聲、傳多遠」；寫了 `clip` 或 `group` 是讀檔錯誤（`present::IsShotCue`）。其他 11 個 cue 不變。
  - 每把武器的 `viewmodel.event_sounds.json`（version 2 不變）的 `events` 加選填的 `"shoot"`，格式同 `magazine_in`（`sound_asset_id`、`gain`、`group`，選填的 `sync_seconds`；**修訂 20**：`sync_seconds` 是音檔裡的對齊點，兩種聲音都選填、不寫＝從頭播；開槍聲在開槍那一刻從對齊點起播〔`clipOffset`〕，換彈聲照舊提前起播；**修訂 21**：兩種聲音同一個模型，對齊點在事件那一刻被聽到，起播晚於「事件 − 對齊點」時，已過去的部分用 `clipOffset` 跳過）。Nailer、AK 寫 `gun_shoot`、gain 1.0、`effects`；拳頭沒有 `event_sounds` 檔＝不播。
  - 播放：自己＝置中、音量 `LocalShot.volume × shoot.gain`；別人＝`HeardGains(RemoteShot, …)`（距離、遮擋照 RemoteShot）× `shoot.gain`；group 用武器的。開槍的人目前的武器讀 Client 的 `HeldView.weapon`。出貨的值和改前相同（gain 1.0、同一個 clip、同一個 group），聽起來不變。
- **別家對照**：本機查得到的是 Doom 3：角色身上的聲音是它自己定義裡的 `snd_*` 鍵（`~/Code/GitHome/doom3-files/neo/game/Actor.cpp:685-688`，頭部附件照抄身體定義的 `snd_*`）——每個實體自帶聲音，和「每把武器自帶開槍聲」同一型。本機的 Doom 3 只有 11 個檔，沒有武器的那一份。Source（`weapon_*.txt` 的 SoundData）、Unreal Lyra 未讀到原始碼（本機的 Source SDK 只有 NPC 等幾個檔），不當出處。

### 4.9 主動收槍（使用者 2026-11-30 加：「有槍時也能主動收槍」）

有槍時**長按 F** → 目前的槍播 `Hide` → 換到預設武器（拳頭）→ 拳頭的 `Draw`。走 #384 的換槍，不另做一條路。

- **輸入**：#384 的 `select`（`uint8`；0＝沒按，1～9＝第 n 個武器欄）多一個保留值 **`255`＝換到預設武器**（`kSelectDefaultWeapon`）。欄位、codec 不變；只是規則認得這個值。`select` 指到空格、口袋、目前那一格仍然不理（#384 規則，不改）。
- **鍵位**：**長按 F**（G，使用者定）。怎麼判見第 4.9.1 節。
- **規則**（`SwitchWeapons`，#384 新加的 System；Match 判定、Client 預測同一段）：#384 的規則 1 加一句：`select == 255`、玩家活著、沒在換、`ActiveItem != 0` → 開始換，目標＝0（K3′，修訂 12：「沒在換」＝`target == slot`，所以目標＝0 可以記在 `target`，第 13 節）。之後照 #384 規則 2～4：收的期間（舊武器的 `hide_seconds`）不能開槍、不能換彈；收完那一步 `ActiveItem` 變成 0；拔的期間（拳頭的 `draw_seconds`）不能開槍。從拳頭換到槍：按 `1`，`select == 1` 本來就成立（#384 規則 1「指到另一個有武器實體的欄」，舊＝拳頭，收的時間＝拳頭的 `hide_seconds`）。
- **換彈中收槍**：照 #384 規則 1：舊武器的換彈中止、彈藥不補（I1 的子彈扣法照 #384 那一條）。
- **重生**：照 #384 規則 6：回到第 1 個有武器的欄；沒有就是 0（拳頭）。收槍不是「記住的狀態」，死了就回到第 1 把槍。
- **權威差異**：`select` 多一個會被用到的值；`ActiveItem` 多了「從槍換到 0」的轉換。沒有新 component。

#### 4.9.1 長按 F 怎麼判

**判在 Client 的輸入層；`PlayerInput` 送的仍是一步一次的 `select = 255`，欄位與 codec 都不改。**

- **怎麼送**：`Controls`（`present/Controls.hpp`）記 F 按下的時刻；按住到門檻的那一刻，留一個「收槍」的 press，下一個 step 取走時寫成 `select = 255`（和 `pendingFire_`、`pendingJump_` 一樣，每個 press 只給一個 step，`Controls.hpp:60-67`、`:80-83`）。同一次按住只送一次；放開再按才會再送。放開時沒到門檻：什麼都不送。
- **為什麼放 Client**：Match 只需要知道「這一步要收槍」，不需要知道鍵按了多久。先例：`hold_jump` 也是 Client 照規則把「按住」轉成每一步的 press（`ClientWorld.cpp:613-630`，`sim::StepJumps`），Match 只收到 press。收槍不影響別人，作弊沒有好處（誰都能直接送 `select = 255`），所以不需要 Match 自己數。
- **門檻是資料**：`assets/object_fps_pvp/controls/controls.json`（新檔，`{"version": 1, "holster_hold_seconds": 0.4}`）。只有 Client 讀，**不進任何 digest**（兩端的判定不看它；每個 Client 的門檻不同也不會分岔）。之後要讓玩家自己調，就是 `settings.json`（`client/Settings.hpp:8-9`）蓋過它，不在本批。程式不留預設值：檔裡少了是讀檔錯誤。
- **初值 0.4 s**：Unity Input System 的 Hold 互動預設 0.4 s（`InputSettings.defaultHoldTime`）；Unreal Enhanced Input 的 Hold 觸發預設 1.0 s（`UInputTriggerHold::HoldTimeThreshold`）。兩者都**憑記憶，未讀原始碼**（本機沒有 Unity Input System 與 Unreal 的原始碼）。選短的那個：收槍是戰鬥中的動作，1 秒太久；比 0.4 s 再短，按一下 F 就容易誤收。使用者試過再改資料。
- **計時用的時鐘**：Client 的實際時間（`WT::RealTime`，`ClientWorld.cpp:936` 等處已在用），不是 Sim 的 tick；門檻是手感，不是規則。
- **短按 F**：**沒有意思**。互動仍是 E（`ClientWorld.cpp:584` `frame.interact = keys->JustPressed(I::KeyCode::E)`）。不把短按 F 綁別的事：使用者只定了長按；短按留空，之後要用時（例：檢視武器）再定，那時要想「短按在放開時才觸發」才不會和長按衝突。
- **按住 F 時其他鍵照常**：可以邊按住邊移動、開槍；到門檻那一步才開始收槍，收的期間照 #384 不能開槍。
- **在 Match 判的做法**（比過、沒選）：`HoldKey` 加一個「F 按住」的位元，Match 在玩家身上記按下的 tick、到門檻才換。代價：多一個權威、回滾的狀態；門檻變成規則、要進 `rulesDigest`；`holds` 的意思改變，codec 要升版——#384 已經把 codec 升到 4，本批在 #384 之後，要再升到 5，或回頭改已核准的 #384 一起升。都不需要。

---

## 5. 比對值與權威 digest

- `rulesDigest`：武器表多一把（拳頭）。值會變；舊 Client 連新 Match 判成「規則不同」，這是對的。
- `characterDigest`：多收 `default_weapon`（武器表的索引）；拳頭覆寫表的兩段出拳片段照持握批的做法進 `CharacterDigest`（研究第 4.3 節）。值會變。
- 每一幀的權威 digest：每個玩家多一份 `WeaponTiming`（預設武器的）。值會變。
- `--report` 的 protocol hash 與 `DatasetReport`：玩家身上多一種已登記的 component；`PlayerInput` 的 codec 不變。
- 長按的門檻 `controls.json` 不進任何 digest（只有 Client 讀，第 4.9.1 節）。

---

## 6. 和 I1、#384 碰到的檔、先後（決策點 F：已定 F1）

| 檔 | I1（#390） | #384 換槍 | 本批 |
|---|---|---|---|
| `weapons/*/weapon.json`、`weapons/weapons.json`、讀它們的程式（`WeaponRules`） | 新建（一層） | 加 `hide_seconds`、`draw_seconds`、`automatic`，加 AK | 加拳頭（I1 的兩層已合併） |
| `world/PvpWorld.cpp` 的 `UseWeapons`、讀目前武器的函式 | 改讀 `ActiveItem` 那一件 | 加收槍、拔槍、`automatic` | `ActiveItem{0}`＝預設武器；沒有彈匣那一層的不換彈 |
| 同檔 `SwitchWeapons` | — | 新建 | `select == 255` |
| 同檔 `AnimationInputOf`、登記 | 新 component 登記 | `ActiveItem.since`、目標 | 玩家身上的 `WeaponTiming`；片段序號填進 `AnimationInput` |
| `sim/PlayerAnimation.{hpp,cpp}` | — | `AnimationInput` 加換槍的時間點 | 片段序號的規則（介面是持握批的） |
| `character/CharacterRig.cpp`、`animations.animset.json`、`presentation.json` | — | `presentation.json` 的 `weapon` 換成 `sockets`（H1） | 不碰（持握批改：基本組、多庫、覆寫表） |
| `characters/player/character.json` | version 3 | — | version 4（`default_weapon`） |
| `client/ClientWorld.cpp` 的 `LoadViewmodel`、`ViewmodelClipAt`、聲音、輸入 | 照 `weapon.json` 讀、空手不畫 | 多把切換、`Hide`／`Draw`、數字鍵 | 沒有槍模型的定義、`Shoot` 照序號選、聲音看武器、長按 F（`Controls`、`controls.json`） |

三批都改同一批檔，不能並行。已定 F1：排在 #384 合併之後；**修訂 7（#409 Q4）：持握批 T1 也要先合併**。順序：#384 → 持握批 T1 → 本批。I1 已合併。

**和 I1 的接口**：兩層與 `world` 選填由 I1 一開始就做（J1）。本批還要加的「預設武器」（`default_weapon`、`ActiveItem{0}` 的新意思、`FinalWeaponRules(0)`）是共用形狀 S5、S6、S10 的擴充：照統合宣告「改形狀先改統合宣告」，本批的 PR 先改統合宣告那三列，再改程式。`FinalWeaponRules` 現在回傳 `optional`（`world/FinalStats.hpp:25`），本批讓 `weapon == 0` 時回傳持有者的預設武器。

---

## 7. 不做

- 拿拳頭時第三人稱的拳擊架式：持握批做（修訂 7，#409 Q5）。
- 揮拳、打中的音效素材（沒有素材；本批只讓拳頭不播槍聲）。
- 近戰武器（刀）、近戰欄（RC-1；形狀已能放：「沒有彈匣那一層的武器物品」）。
- 按住連打、蓄力、組合技、格擋（拳頭的 `automatic` 是 `false`）。
- 回溯判定（lag compensation）：開槍現在也不回溯。
- `ShotRecord`、`shot_*` 欄名的改名。
- 收槍狀態跨過重生保留（死了回到第 1 把槍）。
- 真第一人稱（畫全身、相機在頭上）、Unreal 那種第一人稱物件另用 FOV 與縮放畫：屬渲染線（決策點 E 的 E3），要做時另開批。

---

## 8. DI／RC

### 8.1 Design Invariants（本批起要守的）

- **DI-UP-1** 攻擊的輸入只有 `Fire`；開槍還是揮拳由「目前的武器」決定，輸入不帶「揮拳」。
- **DI-UP-2** 揮拳就是用預設武器開一槍：`UseWeapons`、`JudgeShots`、`ShotRecord`、`HitRecord` 不分武器，只有一條路。
- **DI-UP-3** 預設武器不是物品：沒有 `Item`、沒有 `ItemIn`、不在裝備欄、不進存檔、不能撿起丟下；它的時序 `WeaponTiming` 在持有者身上。`ActiveItem{0}`＝用預設武器。
- **DI-UP-4** 「用不用彈匣」是武器有沒有彈匣那一層（I1 的兩層形狀）；沒有的武器不換彈、不扣子彈、HUD 不顯示彈藥。
- **DI-UP-5** 收槍是換槍的一種（目標＝預設武器），不另做一條路。
- **DI-UP-6** 長按只在 Client 的輸入層判；Match 只收到一步一次的 `select = 255`，門檻不是規則。

### 8.2 Revisit Conditions（什麼時候重看）

- **RC-1** 要做近戰武器（刀）時：刀是「沒有 `magazine` 的武器物品」，第三人稱寫自己的覆寫表；重看 `shot_*` 欄名夠不夠。
- **RC-2** 使用者覺得打不到（B1 太難對準）或打擊感不對（C1 先扣血）時：重看 B2、C2。
- **RC-3** 持握批的覆寫表格式、片段序號的介面和第 4.6 節寫的不同時：照持握批合併後的改，不另定。
- **RC-4** 開槍加了回溯判定時：揮拳自動跟著（DI-UP-2）。
- **RC-6** 短按 F 要給意思時：短按改成放開時才觸發，和長按分開（第 4.9.1 節）。
- **RC-5** 修正值批做「拳套」「力量」這類改拳頭數值的東西時：在 `FinalWeaponRules(world, 0, holder)` 裡找，不另開路。

---

## 9. 判定、測試、突變、分批、停止條件

### 9.1 分批、模型／檔位

上段：資料格式（拳頭的 `weapon.json`、角色資料 version 4、新檔 `controls.json`）、交換內容、權威 digest 的組成、核心 PvP 的規則、`select` 的新值。一個 PR、一條功能線，目標 `gyo2`，#384 合併後開工。

```text
v8-arch-gyo2-unarmed-punch（一個 PR，開向 gyo2；#384 與持握批 T1 合併後開工）
├─ 第 0 步｜Opus/medium｜下段｜git merge origin/gyo2；對照 I1、#384 合併後的欄位名與兩層形狀；統合宣告 S1、S6、S10 的擴充；A/B 基準
├─ 第 1 步｜Opus/high  ｜上段｜fists；default_weapon；讀目前武器的函式、
│                              FinalWeaponRules(0)、玩家身上的 WeaponTiming 與複製（修訂 14：公開）；UseWeapons；world／rollback／network 測試
├─ 第 2 步｜Opus/high  ｜上段｜第三人稱：拳頭的覆寫表（照持握批的格式）、片段序號的規則；聲音看武器
├─ 第 3 步｜Opus/high  ｜上段｜收槍：K3′（ActiveItem::Holding、SwitchWeapons、HeldChange.changing、codec 2→3、#427 那一行）；
│                              select 255；長按 F（Controls、controls.json）；測試
├─ 第 4 步｜Opus/high  ｜上段｜第一人稱：沒有槍模型的定義、Shoot 照序號選（素材交付後）
├─ 第 5 步｜Opus/medium｜下段｜A/B、相關突變、文件、dev_log；改判定的檢證由另一個檢證者 Opus/high 照實際資料確認
└─ 第 6 步｜Opus/high＋Fable/high｜設計審查（Opus/high）、純粹的 Code Review（Fable/high，只給 git 範圍）、處置、dispatch 三平台 L1
```

| 步 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 |
|---|---|---|---|---|
| 0 | 下段（合併、基準、文件） | Opus／medium | — | 第 5 步一起 |
| 1～4 | **上段**：資料格式、交換內容、權威 digest、核心 PvP 規則、輸入的新值 | Opus／high | 設計審查 Opus／high；純粹的 Code Review Fable／high | Opus／high |
| 5 | 下段（執行與紀錄）；檢驗上段的成果，不用小模型 | Opus／medium | — | Opus／high |
| 6 | 審查與處置 | 處置 Opus／high | 同第 1～4 步 | Opus／high |

- 除純粹的 Code Review 的 Fable，模型都不超過主會話（Opus）。
- 第 1、3 步的時序（冷卻、收槍與拔槍的 tick）屬「決定性、容易錯」；照 `xhigh-only-for-investigation`，仍 high，用測試與突變守住。
- 建置、測試、突變在 Linux 主機（`~/Workspace/unarmed-punch`）；GPU 測試用 Lavapipe 對照 CI。看畫面要使用者在場，先問。

### 9.2 估計

第 0 步 1.5 小時；第 1 步 6 小時；第 2 步 3 小時；第 3 步 3 小時＋K3′ 4～5 小時（修訂 12）；第 4 步 3 小時（素材交付後）；第 5 步 2 小時；第 6 步 3 小時。超過估計 1.5 倍就停下回報。

### 9.3 停下回報的條件

1. 開工時 #384 或持握批 T1 還沒合併進 `gyo2`；第 3 步的 K3′ 開始時 #427 還沒合併進 `gyo2`（修訂 12；第 0～2 步不用等 #427）。
2. #384、持握批合併後的 `ActiveItem`、`select`、`SwitchWeapons`、覆寫表、片段序號的介面讓第 4.2、4.6、4.9 節的意思改變（只是名字或欄位位置不同時照改、不停）。
3. I1 合併時沒有做成兩層，或做法讓「拳頭沒有彈匣那一層」放不進去：停下，不在本批補。
4. 要改 S10 的函式參數形狀才做得下去。
5. 要改 Engine（physics_3d、model、net、rollback）才做得下去。
6. 第 9.5 節的 A/B 有任何一行不同。
7. 第 9.6 節與第 13.3 節（K3′ 的改寫）以外，有既有測試的期望值非改不可。
8. 片段載入後 Jab 與 Cross 的手和名字對不上，而改名之外還要改片段。
9. 使用者交的手臂片段和第 4.7.1 節的規格不同、改設定接不上：停下回報，不改片段。
10. 隨機的種子 `hash(Owner.userId, PlayerCombat.shots)` 不夠（例：同一 step 連打、回滾重播的邊界讓 Match 與 Client 算出不同的序號）：停下回報，不自己換種子（修訂 8）。

### 9.4 初值（我定，使用者打過再改）

| 欄 | 初值 | 對照 |
|---|---|---|
| `fists` 的 `shot_damage` | 15 點 | Nailer 一槍 25 點 |
| `maximum_shot_damage` | 30 點 | 打頭 2000‰＝30 點；Nailer 上限 50 點 |
| `shot_range` | 1.5 m | 身體半徑 0.25 m；Source 的撬棍約 75 單位≈1.9 m（憑記憶） |
| `cooldown_seconds` | 0.5 s | Nailer 1/6 s |
| `hide_seconds`、`draw_seconds` | 0.1 s | H1（已定，沒有片段）：很短的空檔；Nailer 的 `Hide` 片段 0.367 s、`Draw` 0.833 s |
| `controls.json` 的 `holster_hold_seconds` | 0.4 s | Unity Input System 的 Hold 預設 0.4 s、Unreal Enhanced Input 的 Hold 預設 1.0 s（都憑記憶） |
| 拳頭覆寫表 `shoot` 的跨度 | 0.5 s | 等於冷卻；`Punch_Jab` 0.867 s、`Punch_Cross` 1.000 s 都拉成 0.5 s（一個值，不分段；欄名照持握批） |

### 9.5 核心 PvP 結果不變的證明（A/B）

照 I1 第 6 節的腳本與比法（`CorePvpScript` 多印的結果行、`ab.py`）。

- 每個玩家照 I1 的做法拿一把 Nailer 與子彈：沒有人用預設武器、沒有人按收槍鍵。
- **必須相同**：I1 第 6 節列的全部結果行（兩層的搬動由 I1 自己的 A/B 證明，J1）。
- **允許不同**：每一幀的權威 digest（玩家身上多了 `WeaponTiming`）、`rulesDigest`（武器表多拳頭）、`characterDigest`（`default_weapon`、拳頭的覆寫表）、`--report` 的 protocol hash 與 `DatasetReport`。每一種寫進 dev_log。
- 多印每個玩家身上（預設武器）的 `WeaponTiming`：整場都是初值。
- 證據放主 checkout `build/evidence/gyo2-unarmed-punch/`。

### 9.6 改判定的檢證

| 項目 | 改了什麼 | 依據 |
|---|---|---|
| 核心 PvP 的權威 digest | 組成變（玩家身上多 `WeaponTiming`）；驗收照 I1 的「結果逐步相同」 | `-inventory-u3` (a) 已核准的放寬 |
| I1 的測試「空清單＝空手、按開火沒有 `ShotRecord`」 | 空清單＝拿預設武器，按開火**會**開一槍（附近沒有人時 `ShotRecord` 是 `Miss`，或打到牆的 `World`）。改成：「空清單＝`ActiveItem{0}`；按開火用預設武器開一槍，射程、傷害是預設武器的；沒有任何物品被扣彈」 | 使用者要的新行為（A4）；守的性質（沒有槍就不會用槍）由新寫法繼續守 |
| I1 的「空手時第一人稱、第三人稱都不畫槍」 | 第一人稱改成畫拳頭（手臂）；第三人稱照舊不畫東西（拳頭沒有 `world`） | E1、A4 |
| I1 的 `weapon.json` 讀檔測試 | 本批不改（兩層與 `body_action` 是 I1 的，已合併） | A4、J1 |
| #384 的「`select` 指到空格不理」 | 不變；多一條「`select == 255` 換到預設武器」 | 4.9 節 |
| #384 的 `[ws-one-weapon]`、`[ws-ignore]`（修訂 17） | 兩個迴圈拿掉 `select = 255`（以前代表「超過角色欄位」，現在是收槍）；「超過欄位」由 `7` 繼續守；拳頭在手上時 `255` 不理，另立 `[ws-holster-in-hand]` | 4.9 節；K3′ 第 13.3 節 |
| K3′ 的「沒在換」寫法（修訂 17） | 第 13.3 節的 10 處：`target` 從 0 改成等於 `slot` | 第 13.3 節 |
| #427 的 `SoundCuesTests.cpp`（修訂 18） | `LocalShot.clip == gun_shoot` → 開槍 cue 沒有 clip；「每個 cue 在 effects」→「有 clip 的 cue」；拒絕的輸入換成還有 group 的 cue；`[sound-assets-load]` 跳過空 clip、加武器的 `shoot` | 第 4.8 節（A，主會話判；停止條件 7 照主會話給的條件逐條寫進 dev_log） |
| 撿起的槍直接在手上（修訂 20） | `[pu-local-pickup]`：撿起後「`slot == kPrimary`」→「`target == kPrimary`」，換手走完（1 s）後才查 `slot == kPrimary`，換彈的部分照舊；`[ws-pickup-ak]`：「`ActiveItem{2, 2, 0, 0}`（立刻拿上手）」→「`ActiveItem{0, 2, 撿起的 tick, 0}`（開始換手）」，走完後 `slot == 2` 再開槍；Local World 的撿起：「`slot == kPrimary`」→「`target == kPrimary`」（撿起後只跑 5 步，拳頭還沒收完）；修訂 21 補：同一個測試再跑 1 s 後查 `slot == kPrimary`（`[pu-local-pickup]`） | 修訂 20 第 1 點（使用者定）；新寫法由 `[ws-pickup-change]` 守住時間；「Local World 會把換手走完」修訂 20 時沒有判定在守（表上寫的兩個測試都只跑 Match，#437 設計審查 S2），修訂 21 由 Local World 那個測試新加的斷言守 |
| 刪除或合併的測試 | 沒有 | — |

守的性質、緩的面、締的面、其他判定是否繼續守、證據位置，寫在 dev_log；檢證者 Opus／high 照實際資料確認。

### 9.7 新測試（本機＋L1 三平台；network 照檔案原本的標籤）

- **讀檔**：拳頭沒有 `magazine`、沒有 `world` 讀得進來；`controls.json` 少檔、少欄、門檻不是有限正數是錯誤；`default_weapon` 少、不在武器表、指到有彈匣那一層的武器都是錯誤；第一人稱 `Shoot` 一段或兩段。
- **比對值**：拳頭各欄、`default_weapon`、拳頭覆寫表的片段各改一個，`rulesDigest`／`characterDigest` 跟著變；改 `controls.json` 時都不變。
- **規則**：`ActiveItem{0}` 時 press `Fire` 開一槍（預設武器的射程、傷害、冷卻）；冷卻內不開；按 `R` 不理；有槍時 press `Fire` 開槍、預設武器的時序不變；死亡時不開；重生後時序歸零。
- **判定**：1.5 m 內正面打到對手、扣 15 點；1.5 m 外打不到；中間有牆打不到；打頭照**被打的人**的部位倍率、30 點封頂；打死照 `Die`；打到 `Shootable` 寫 `World`。
- **收槍**：有槍時 `select 255` → 收的期間不能開槍 → 收完 `ActiveItem` 是 0 → 拔的期間不能開槍 → 之後揮拳；`ActiveItem{0}` 時 `select 255` 不理；換彈中收槍，換彈中止、彈匣與子彈不變；收槍後死亡，重生回到第 1 把槍；從拳頭 `select 1` 換回槍，收的時間是拳頭的 `hide_seconds`。裝備欄 0、1、2 把各跑一次（P5）。
- **長按 F**（`Controls` 的單元測試，不用 World）：按住不到門檻放開＝不送；按住到門檻＝那一個 step 的 `select` 是 255、之後的 step 不是；一直按著＝只送一次；放開再按＝再送一次；兩個 frame 之間跨過門檻、但這段時間沒有 step＝下一個 step 取走；門檻讀自資料（臨時 `controls.json` 改成 1.0 s 時，0.5 s 不送）；短按 F 不送任何東西、也不觸發互動。
- **最終值**：臨時 content 改拳頭的 `weapon.json`，傷害、距離、冷卻跟著變；改 `default_weapon` 指到另一把沒有彈匣那一層的武器，用那一把。
- **隨機只選動畫**：同一個玩家、同一組數值，讓序號分別選到第 1 段與第 2 段的兩拳，`ShotRecord.damage`、下一拳可以出的 tick（`WeaponTiming.nextShotTick`）、射程內外的判定、命中的那一步都相同；兩段片段長度不同（0.867 s、1.000 s）時第三人稱的跨度都是 0.5 s。
- **第三人稱**：片段序號＝`hash(Owner.userId, shots) % 2`；同一拳 Match 與 Client 的序號相同；回滾重播後序號不變；兩個玩家同一個 `shots` 可以選到不同段；長時間下兩段都會出現；第一人稱與第三人稱選同一段；拿槍開槍仍播槍的 `shoot`；揮拳中 Match 的軀幹與頭的 hitbox 照出拳片段的姿勢放。
- **聲音**：拿拳頭開一槍不播射釘槍的槍聲；別人揮拳也不播。
- **複製與回滾**（`network` 標籤，只在本機）：對手看得到 `ActiveItem` 與 `lastShotTick`（`WeaponTiming` 公開，修訂 14）；Client 預測揮拳後被修正時 `WeaponTiming` 回到 Match 的值；收槍的 `select 255` 在 Client 預測、被修正時 `ActiveItem` 回到 Match 的值。
- **第一人稱**：拿拳頭時畫手臂、`Shoot` 照第 4.6 節的序號選（和第三人稱同一段）；拿槍時畫槍。

### 9.8 突變（D184：新的、find 在改動範圍、殺它的測試被改）

新增約 22 個：`ActiveItem{0}` 不用預設武器（不開槍）；預設武器讀成第 1 件物品；`FinalWeaponRules(0)` 回傳錯的武器；沒有彈匣那一層也換彈；沒有彈匣那一層也扣彈；`default_weapon` 指到有彈匣那一層的不報錯；玩家身上的 `WeaponTiming` 不回滾、不進 `HashValue`；片段序號固定成同一段；序號影響傷害（例：第 2 段加倍）；序號影響冷卻（例：第 2 段冷卻改用片段長度）；第三人稱的跨度改用片段自己的長度；序號不用 `userId`（兩個玩家一樣）；序號用一端自己的亂數；拳頭播槍聲；`select 255` 不理；`select 255` 在 `ActiveItem{0}` 時也換；收的期間可以開槍；收完不變成 0；重生保留收槍；長按不到門檻也送；一次按住送兩次；門檻寫死不讀資料；短按 F 也收槍。只跑這些與殺它們的測試被改到的；完整重跑不在這一批。

---

## 10. 要使用者決定的點

### 10.1 已定（修訂 2，`v8-arch-gyo2-render-b2-b4-punch-approved`，原話：引用主會話列的「等你核准的：…揮拳 #397」回「核准」）

| # | 已定 | 修訂 3 的影響 |
|---|---|---|
| A | ~~A1 角色資料 `unarmed`~~ → **A4**（本卡，見 10.2） | 改判 |
| B | **B1** 視線射線 | 不變；射程改讀拳頭的 `shot_range` |
| C | **C1** 按下那一步就判 | 不變 |
| D | ~~D1 輪流~~ → **D4** UAL1 `Punch_Jab`＋`Punch_Cross` **隨機**，序號＝`hash(Owner.userId, PlayerCombat.shots)`（修訂 8，原話「#397 修訂 7 核准，Jab／Cross 隨機」）。**只選動畫**（修訂 9，原話「注意，這個隨機，是動畫而已。傷害和出拳頻率（攻擊間隔）還是一樣的。」）：傷害、間隔、射程、判定時機兩段一樣；唯一不同的是上半身姿勢（Match 的命中形狀） | 片段放拳頭的覆寫表（持握批的格式），本批只定序號的規則（第 4.6 節） |
| E | **E1** 使用者在 Blender retarget 到 `Arms`、匯出手臂片段 | 不變；片段掛在拳頭的 `viewmodel` 定義下（I1）；#409 Q5「拳擊的第一人稱我自己調」和它一致 |
| F | **F1** 排在 #384 之後 | 修訂 7（#409 Q4）：也排在持握批 T1 之後 |

### 10.2 修訂 3 的改判（使用者在本卡定，核准時一起確認）

| # | 內容 | 原話 | 比過的 | 理由 |
|---|---|---|---|---|
| **A4** | 拳頭是武器圖鑑裡的一把預設武器，不是物品；角色資料 `default_weapon` 指到它 | 「Punch 其實可以把他當成一個武器，默認持有的，放下武器就默認有這個」；選「武器圖鑑裡一把，非物品（推薦）」；「可以，照這個寫修訂 3」 | 武器圖鑑裡一把（非物品）／一件一直在身上的物品／維持 A1 | 只剩一種規則、一條開槍的路；第一人稱照 `viewmodel` 讀；收槍有地方收；刀之後照樣放（第 4.1 節的表） |
| **收槍** | 有槍時也能主動收起來，換成拳頭；走 #384 的換槍，`select` 多一個保留值 | 選「有槍時也能主動收槍」 | 身上沒有槍時才是拳頭（原設計）／有槍時也能主動收槍 | 使用者選的；放在本批，#384 已核准的宣告一字不改（F1 排在 #384 之後） |

### 10.2b 修訂 7 的改動（**已核准**，修訂 8，原話「#397 修訂 7 核准，Jab／Cross 隨機」；#409 的決定，HANDOFF `v8-arch-gyo2-tp-holding-q1-q5`；要使用者再核准）

| 改了什麼 | 原話 | 理由 |
|---|---|---|
| 拿拳頭時第三人稱是拳擊架式（基本組，持握批做，烘成獨立 FBX） | Q5「Q5 換成拳擊姿勢，沒有單純的空手。（拳擊的第一人稱我自己調）」；Q2「…不要寫成硬編碼，直接在切成性的fbx。統一的資產管理。」→「對，烘成新的 FBX」 | 使用者的要求；架式屬持握，不屬揮拳 |
| 出拳片段放拳頭 `weapon.json` 的覆寫表 `shoot`，本批只定序號規則；拿掉 `punch_left`／`punch_right`、`PunchLeft`／`PunchRight`、`shotAction`、`punch_seconds`、`body_action: "punch"` | Q4「Q4 照建議」（研究第 6.3、6.4 節的 A） | 出拳是拳頭這把武器的；「揮拳＝用預設武器開一槍」，開槍那一格不變 |
| 順序：#384 → 持握批 T1 → 本批 | Q4 | 不先做再搬（研究第 6.4 節） |

### 10.3 修訂 3 的決策點（已定，HANDOFF `v8-arch-gyo2-unarmed-punch-g-j`；原話：「收槍鍵：長按F」「拳頭的拔出、收起動畫：照建議」「手臂揮拳片段放哪：照建議」「weapon.json 拆兩層的改動誰來做：照建議」）

| # | 已定 | 比過的 | 理由 |
|---|---|---|---|
| **G** | **長按 F**（使用者自己提的） | G1 另設 `X`（卡片推薦）／G2 再按目前那一格的數字鍵／G3 兩者都可以 | 使用者定；F 目前沒有綁定（互動是 E）。卡片接著自判的：判在 Client、門檻 0.4 s 寫成資料、短按 F 沒有意思（第 4.9.1 節） |
| **H** | **H1** 拳頭不做拔出、收起片段，各 0.1 s | H2 使用者另做兩段 | 照推薦：先做三段手臂片段就好 |
| **I** | **I1** 手臂片段放 `weapons/fists/viewmodel/animations/` | I2 `characters/player/arms/animations/` | 照推薦：拳頭是武器，片段跟著武器走；**推翻 `-weapon-model-draw-hide-emptyhand` (4)** |
| **J** | **J1** 兩層與 `world` 選填由 I1 一開始就做（主會話轉給 I1 卡） | J2 本批再改 | 照推薦：不先做一個之後馬上要改的形狀；本份改成照 I1 的形狀 |

**卡片自己判、不交決定的**（核准時一起看）：

- 長按 F 在 Client 的輸入層判，`PlayerInput` 的欄位與 codec 不改（第 4.9.1 節）。
- 長按的門檻寫在新檔 `controls/controls.json`，初值 0.4 s，不進 digest（第 4.9.1 節）。
- 短按 F 沒有意思、不綁別的事（第 4.9.1 節）。

- `PlayerInput` 不改欄位；收槍用 `select` 的保留值 `255`（第 4.9 節）。
- 預設武器的時序用既有的 `WeaponTiming`，放在玩家身上，不新增 component（第 4.5 節）。
- `default_weapon` 不能指到有彈匣那一層的武器（第 4.1 節）。
- 開槍後馬上換槍時，那一槍的上半身片段看這一步的目前武器（第 4.6 節）。
- 拳頭不播槍聲：開槍聲改看目前的武器（第 4.8 節）。
- 第 9.4 節的初值表；之後使用者自己改。
- 收槍不跨過重生保留（第 7 節）。
- `docs/architecture/target/v2/README.md` 的連結在實作的 PR 裡加（現在加會和 #390 改同一處）。

---

## 11. 沒查到、未確認的

- 手臂骨架的來源（`Mark23_Root`）：仍未確認；本卡只看了使用者兩個 FPS 槍包 zip 的檔名，沒有解壓。
- ~~UAL1 `Punch_Jab` 出的是左手還是右手~~：修訂 16 查了（`build/evidence/gyo2-unarmed-punch/fbxhands.py`，讀 FBX 的關鍵幀算手的最大位移）：`Punch_Jab` 左手 0.493 m、右手 0.213 m；`Punch_Cross` 左手 0.127 m、右手 0.578 m。Jab＝左、Cross＝右，和第一人稱的 `[Punch_Attack_Left（左手 0.298 m、右手 0.016 m）, Punch_Attack_Right（左 0.016、右 0.324）]` 同一邊。
- Source、CS、GTA、Tarkov、Lyra 的做法都是憑記憶，沒有原始碼（第 3 節已標明）。Unity Input System、Unreal Enhanced Input 的長按預設值（0.4 s、1.0 s）也是憑記憶。
- E2 的效果：`Retarget` 的介面與實作讀過，UAL → 手臂沒有實際跑過（E1 已定，不做 E2）。
- rest pose 的比較是用 FBX 的原始屬性算的（`fbxrest.py`），沒有經過 Engine 的 ufbx 讀檔；兩邊的角度關係不受 Engine 的座標轉換影響，但數值和 Engine 讀到的不會逐位相同。
- 主會話摘要裡的「Rigify 上臂轉錯、改手動 X 軸或 Rigodotify」「Unreal First Person Rendering 5.6 是 beta、已知問題 UE-250355」：打開的原文裡找不到；作者 Patreon 那篇打不開（第 3 節）。
- I1 的兩層形狀的實際欄名與版本：主會話轉給 I1 卡的是卡片的建議，以 I1 合併後的為準（第 9.3 節第 3 條）。
- I1、#384 合併後的實際欄位名與行號：本份照兩份宣告的文字寫，開工時照合併後的程式（第 9.3 節第 2 條）。#384 的 `hide_seconds`、`draw_seconds` 接不接受 0.1 這種沒有片段的值（有沒有要求和片段長度一致）：#384 宣告沒寫，開工時查。
- `LoadViewmodel` 讀「沒有槍模型」的定義要改幾處：實作時查。
- 持握批的覆寫表格式、跨度欄名、片段序號的介面：照研究第 4.3、6.1 節寫，以持握批合併後為準（RC-3）。
- `Punch_Cross` 的第 0 幀是不是架式（疊在架式上像不像原片段）：研究也標未確認，看畫面。
- 揮拳片段的 `spine_01`、`spine_03` 轉多少（軀幹與頭的 hitbox 會移動多少）：沒有量，實作時用第 9.7 節的測試看。
- 開槍聲改看武器時，射釘槍現在的聲音從哪一份檔來（`viewmodel.event_sounds.json` 還是寫死）：`ClientWorld.cpp:1173-1188` 用的是 `present::SoundCue::LocalShot`，聲音檔對應沒有追，實作時查。

---

## 12. 開工前對照（修訂 10，2026-12-04）

對照的是 `origin/gyo2` `91ecf06e` 上的程式：#384 換槍（合併 `cdd3402e`）、#410 第三人稱持握（合併 `51a04c14`）、I1（#390）。

### 12.1 收槍的目標怎麼記（K）：**已定 K3′**（修訂 12）

> **已定**：K3′（第 13 節）。原話「照建議」（HANDOFF `v8-arch-gyo2-unarmed-k3prime`）。下表的 K1～K3 與「推薦 K1」是修訂 10 的紀錄，留著不改；K3′ 是使用者在 K3 的方向上提的（`target`＝想要的槽，不是 K3 例子裡的 `since == 0`）。

- **合併後的程式**：`ActiveItem{slot, target, since, readyTick}`，**`target == 0` 的意思是「沒在換」**（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:239-247`，`Ready()` 也看 `target == 0`）。`SwitchWeapons`（`src/world/PvpWorld.cpp:556-584`）只在 `select` 指到「有武器的另一格」時開始換，收完那一步 `slot = target`、`target = 0`。
- **宣告寫的**（第 4.9 節）：收槍＝換到預設武器，「目標＝0」，收完 `ActiveItem` 變成 0。**這和 `target == 0`＝沒在換衝突**：照字面寫，收槍永遠不會開始。
- 收槍這件事的意思不變（還是走 #384 的換槍、舊槍 `Hide` → slot 0 → 拳頭拔出），要決定的是**資料怎麼記**。這是權威、複製、回滾的資料（`ActiveItem` 進權威 hash、有 codec），所以列出來交使用者：

| 選項 | 做法 | 代價 |
|---|---|---|
| **K1（推薦）** | `target` 用一個保留值代表「換到預設武器」（例 `kDefaultWeaponSlot = 0xFFFFFFFF`，和 `select = 255` 對應），收完那一步 `slot = 0`、`target = 0` | `ActiveItem` 的欄位、codec 不變；`target` 多一個保留值，`SwitchWeapons` 與 `HeldChangeOf`（`PvpWorld.cpp:1718`）認得它；欄位的意思變寬，要在註解與測試寫清楚 |
| K2 | `ActiveItem` 加一個欄位（例 `toDefault`） | 意思最清楚；`ActiveItem` 的 codec 升版、權威 hash 多一欄、#384 剛合併的資料形狀又改 |
| K3 | 把「沒在換」改成另一種記法（例 `since == 0`），`target == 0` 留給預設武器 | 改 #384 的語意，`Ready()`、拔槍中斷等每一處都要改；風險最大 |

推薦 K1 的理由（修訂 10）：資料形狀不變、不升 codec；保留值的做法和 `select` 本來就有的「0＝沒按」同一種。**沒有被選**：使用者選 K3′，理由見修訂 12。

### 12.2 照合併後的名字改、不改意思的（不交決定）

| # | 宣告寫的 | 合併後的程式 | 怎麼改 |
|---|---|---|---|
| 1 | 拳頭 `weapon.json` 填 `body_action: "shoot"`（第 4.1 節） | #410 拿掉了 `body_action`（`weapons/nailer_v2/weapon.json` 沒有這一欄） | 拳頭不寫 `body_action` |
| 2 | 覆寫表 `third_person.shoot`、跨度欄「`span_seconds`，以持握批為準」（第 4.6 節） | `"third_person": { "clips": { "<role>": <clip> 或 [<clip>, …] }, "shot_seconds": … }`（`src/sim/RoleClipsJson.hpp:13-15`、`src/sim/WeaponRules.cpp:82-86`、`include/object_fps_pvp/sim/ClipTable.hpp:20-31`） | 拳頭寫 `"third_person": { "clips": { "shoot": [Punch_Jab, Punch_Cross] }, "shot_seconds": 0.5 }` |
| 3 | 片段序號由 sim 帶進 `AnimationInput`（第 4.6 節） | `AnimationInput::shotClip` 已有、取「模片段數」（`include/object_fps_pvp/sim/PlayerAnimation.hpp:115-118`）；**現在沒有人填，一律 0**（`AnimationInputOf`，`PvpWorld.cpp:1724-1758`） | 本批在 `AnimationInputOf` 填 `hash(Owner.userId, shots)`（D4） |
| 4 | 拿拳頭時第三人稱是基本組的架式、出拳看拳頭的表（第 4.6 節） | `AnimationInput::holding`：0＝角色自己的組、`w + 1`＝武器 `w` 的表（`PlayerAnimation.hpp:115-116`、`HoldingOf`，`PvpWorld.cpp:1722`）；基本組已是 `boxing_guard`（`characters/player/animations.animset.json`） | `ActiveItem{0}` 時 `holding`＝拳頭的索引＋1；拳頭的表只有 `shoot`，其他 role 落回基本組的架式 |
| 5 | 「讀目前的武器」：`ActiveItem{0}`＝預設武器（第 4.2 節） | 唯一的讀法在 `src/world/Wielding.hpp`（`SlotItem` 在 slot 0 回 0、`WeaponInSlot`、`WieldedBy`，`Wielded{item, rules, weapon}`）；`FinalWeaponRules` 不是武器時回 `nullopt`（`world/FinalStats.hpp:24-25`） | slot 0 時回 `Wielded{item = 玩家自己（帶 WeaponTiming）, 預設武器的規則, 拳頭的索引}`；`FinalWeaponRules(view, 0, holder)` 回預設武器。從拳頭換到槍時，`SwitchWeapons` 的「手上那一把」也就是拳頭，收的時間是拳頭的 `hide_seconds`（宣告原意） |
| 6 | 拳頭的 `hide_seconds`、`draw_seconds` 0.1、`automatic: false`（第 4.1 節、H1） | #384 的三欄是 `rules` 的必填（`WeaponRules.cpp:78-80`，`PositiveSeconds`） | 照填 |
| 7 | 沒有 `magazine` 的武器不換彈、按冷卻開槍 | I1 已是（`UseWeapons`，`PvpWorld.cpp:609-612`） | 不用改 `UseWeapons` 的開槍規則 |

### 12.3 另外記下的

- 建置與測試的機器規則換了（Linux 主機只經 docker context，記憶 `linux-host-ssh-key`）：實作時照新規則，第 9.1 節的「`~/Workspace/unarmed-punch`」改成主會話指定的地方。
- 第一人稱的手臂片段（第 4.7.1 節）還沒收到：第 4 步等素材；其他步不受影響。

---

## 13. K3′ 的範圍與實作（修訂 11 估算；修訂 12 已定 K3′）

對照 `origin/gyo2` `87c8c3da`。行號都是這個 commit 的。

### 13.1 要改的檔與函式

**K3′ 的規則**：`ActiveItem{slot, target, since, readyTick}`；`target == slot`＝沒在換；`target != slot`＝正在換到 `target`（0＝預設武器）。

| # | 位置 | 現在 | K3′ 要改成 | 類別 |
|---|---|---|---|---|
| 1 | `include/object_fps_pvp/world/Components.hpp:236-247`（`ActiveItem` 的說明與欄位註解） | `target` 註解「0: no change under way」 | 改說明：`target` 是想要的槽，`== slot` 沒在換 | 註解 |
| 2 | 同檔 `:245` `Ready()` | `target == 0 && tick >= readyTick` | `target == slot && tick >= readyTick` | 規則 |
| 3 | `src/world/PvpWorld.cpp:566` `SwitchWeapons` 開始換的條件 | `active.target == 0 && … && input.select != active.slot && WeaponInSlot(select)` | `active.target == active.slot && …`；`select == 255` 時目標＝0（收槍，`ActiveItem.slot != 0` 才收）；拔槍中斷（`-weapon-switch-draw-interrupt`）的判斷也在這一行，跟著改 | 規則 |
| 4 | 同 `:568` 開始換 | `active.target = input.select` | 收槍時 `active.target = 0` | 規則 |
| 5 | 同 `:571` 換到一半 | `if (active.target != 0)` | `if (active.target != active.slot)` | 規則 |
| 6 | 同 `:574-580` 收完 | 目標格有武器 → `slot = target`、`readyTick = …`；最後 `target = 0`（目標格空了＝「回到原處」也是 `target = 0`） | 目標是 0 或目標格有武器 → `slot = target`、`readyTick`（拳頭的 `draw_seconds`）；**目標格空了 → `target = slot`**（回到原處）。不再有「`target = 0`」這一句 | 規則 |
| 7 | 同 `:855-856` `RespawnPlayers` | `const ActiveItem first{FirstWeaponSlot(…)}`（`target` 預設 0） | `ActiveItem{s, s, 0, 0}`：**`target` 要等於 `slot`**，否則重生後變成「正在換到 0」 | 規則（新的容易錯處） |
| 8 | `src/world/Carried.cpp:101`（進場的「身上」：`plan.active.slot = FirstWeaponSlot(…)`）、`include/object_fps_pvp/world/Carried.hpp:84` | 只設 `slot` | `slot` 與 `target` 一起設 | 同上 |
| 9 | `src/world/GroundItems.cpp:150` `PickUpItems`（空手撿起武器直接拿在手上，I2） | `holding.Read().slot == 0 → holding->slot = plan.slot` | 同時設 `target = plan.slot`；條件改成「`slot == 0` 且沒在換」（正在收槍到 0 的人撿起槍：照現在的規則是「還拿著舊槍」，不套用） | 規則 |
| 10 | `src/world/PvpWorld.cpp:942`、`:1053`（`SeatPlayers`、`SpawnLocalPlayer` 用 `ActiveItem{}`） | `{0,0,0,0}` | 不用改（`slot == target == 0`＝拿預設武器、沒在換） | — |
| 11 | `include/object_fps_pvp/world/PvpWorld.hpp:290-300` `HeldChange`、`src/world/PvpWorld.cpp:1718-1719` `HeldChangeOf` | `HeldChange{target, since, hideSeconds, readyTick, drawSeconds}`，「`target != 0` 正在收」 | `HeldChange` 加 `bool changing`（＝`target != slot`），`HeldChangeOf` 填它。`HeldChange` 只在本機的 World 之間傳（`src/client/ClientExchange.hpp:51-52`），不上網路 | 介面 |
| 12 | `src/world/PvpWorld.cpp:1749` `AnimationInputOf` | `if (change.target != 0)` → `hideStart`／`hideEnd` | `if (change.changing)` | 規則（第一人稱 `Hide`、第三人稱 `lowered` 都讀它） |
| 13 | `src/world/PvpWorld.cpp:476-480` `ChangeOf`、`src/client/ClientWorld.cpp:1957-1959` `HeldViewOf` | 呼叫 `HeldChangeOf` | 不用改（跟著 #11） | — |
| 14 | `src/world/PvpWorld.cpp:124-129` `HashValue(ActiveItem)`、`:204-212` `ActiveItemCodec` | 四欄依序 | **形狀不改**；codec 版本建議 2 → 3（見第 13.2 節） | codec |

共 **6 個檔、約 12 處**（程式碼）。另外本批原本就要改的 `Wielding.hpp`（slot 0＝預設武器）不因 K3′ 多改。

### 13.2 codec／hash：形狀不變，值的意思變

- **欄位形狀**：不變（`slot`、`target`、`since`、`readyTick` 四個整數，同樣的順序寫進 hash 與 codec）。
- **值的意思變**：「拿著 1 號、沒在換」以前是 `{1, 0, …}`，K3′ 是 `{1, 1, …}`；`{1, 0, …}` 在 K3′ 的意思是「正在收槍」。同一串位元組在兩版裡是不同的狀態。
- **所以建議 codec 版本 2 → 3**（`ActiveItemCodec` 最後一個數字）：版本進 protocol hash，舊 Client 連新 Match 會在連線時被擋，不會把 `{1, 0}` 讀成另一個意思。只升版號，讀寫的程式不變。
- **權威 digest**：核心 PvP「只拿射釘槍」的場次，每一幀的 `ActiveItem` 從 `{1, 0, 0, 0}` 變成 `{1, 1, 0, 0}`，digest 的值會變；結果（位置、命中、血量…）不變。本批的 A/B 本來就是比結果、不比 digest（第 9.5 節），不用另外處理。
- **既有資料要不要轉**：
  - 存檔：`ActiveItem` 不在存檔裡（S7 的「身上」只帶物品與格，進場時 `FirstWeaponSlot` 重算），**不用轉**。
  - wire：沒有長期保存的 wire 資料；版本升了，舊的連不上，**不用轉**。
  - 測試資料：repo 裡沒有序列化 `ActiveItem` 的檔（`git grep ActiveItem` 在 `tests/**/*.json`、`assets/**` 都是 0 筆），只有測試程式裡寫的期待值（第 13.3 節）。
  - 錄影：repo 裡沒有存 `ActiveItem` 的錄影檔；主 checkout `build/evidence/` 的證據檔沒有逐一查（實作時 `grep` 一次）。

### 13.3 測試：要改的斷言

全部在 #384、I2 的測試裡；**改的是期待值的寫法（「沒在換」的表示法），守的性質不變**。

| 檔:行 | 現在 | K3′ | 改什麼 |
|---|---|---|---|
| `tests/object_fps_pvp/world/SwitchTests.cpp:254` `[ws-start]` | `ActiveItem{1, 2, began, 0}` | 不變 | — |
| 同 `:266` `[ws-put-away]` | `{2, 0, began, began + hide + draw}` | `{2, 2, …}` | 期待值 |
| 同 `:318`、`:327` `[ws-respawn-first]` | `{1, 0, 0, 0}` | `{1, 1, 0, 0}` | 期待值 |
| 同 `:338`、`:345` `[ws-one-weapon]` | `{1, 0, 0, 0}` | `{1, 1, 0, 0}` | 期待值 |
| 同 `:339`、`:346` `[ws-empty-hand]` | `{0, 0, 0, 0}` | 不變 | — |
| 同 `:353` `[ws-ignore]` | `{1, 0, 0, 0}` | `{1, 1, 0, 0}` | 期待值 |
| 同 `:201`、`:323`、`:370` `[ws-busy]`、`:380` `[ws-draw-interrupt]` | `.target == 2U`／`1U` | 不變 | — |
| 同 `:446` | `.target == 0U`（換完了） | `.target == .slot` | 寫法（判斷「沒在換」） |
| 同 `:532` | `before.change.target == 0U`（沒在換） | `!before.change.changing` | 寫法 |
| 同 `:542` | `hiding.change.target == 2U` | 不變，另加 `hiding.change.changing` | 加一句 |
| `tests/object_fps_pvp/world/PickupTests.cpp:772` `[ws-pickup-ak]` | `{2, 0, 0, 0}` | `{2, 2, 0, 0}` | 期待值 |
| `tests/object_fps_pvp/world/PickupTests.cpp:102` | 生成時 `ActiveItem{}` | 不變 | — |

合計 **SwitchTests 9 處、PickupTests 1 處**。測試裡建 `ActiveItem{s, 0, …}` 當起始狀態的地方（`WorldTestSupport.hpp` 等）實作時 `git grep "ActiveItem{"` 再列一次。

**改判定的檢證**：

- 守的性質：「拿著一把、沒在換的玩家可以開槍、換彈；換槍中不行；重生回到第 1 把；空手撿起武器直接拿在手上」——全部不變。（修訂 20 起「空手撿起」改為開始一次換手，見修訂 20 第 1 點。）
- 緩的面：沒有。所有改的期待值都是同一個狀態換一種寫法（`target` 從 0 改成等於 `slot`）。
- 締的面：新加——`{1, 0, …}`（正在收槍）時 `Ready()` 是 false；重生、進場、撿起後 `target == slot`（防第 13.1 節 #7～#9 那一類錯）；收槍走完 `{0, 0, …}`。
- 其他判定是否繼續守：「沒在換」的每一個舊斷言都改寫成 `target == slot`，沒有刪掉任何一條；檢證者照實際資料確認。

### 13.4 突變

**find 會失效、要改寫的**（`games/object_fps_pvp/docs/mutations.json`）：

| 名稱 | 現在的 find | 為什麼失效 |
|---|---|---|
| `pvp-ws-hide-fires`、`pvp-ws-draw-fires` | `return target == 0 && tick >= readyTick;` | `Ready()` 改寫 |
| `pvp-ws-busy-select`、`pvp-ws-draw-interrupt-ignored` | `if (active.target == 0 && input.present != 0` | 開始換的條件改寫 |
| `pvp-active-fixed-first` | `plan.active.slot = FirstWeaponSlot(rules, made);` | 改成一起設 `slot`、`target` |
| `pu-no-active-on-pickup` | `… holding.Read().slot == 0) holding->slot = plan.slot;` | 一起設 `target`、條件加「沒在換」 |

不受影響：`pvp-ws-no-draw-time`、`pvp-ws-active-not-sent`（codec 的讀寫字面不變）、`pvp-tp-judge-*`。

**新增**（約 6 個）：`Ready()` 改回看 `target == 0`；收完不把 `target` 設成目標（留著不同＝永遠在換）；目標格空了時 `target` 設成 0（應該回到 `slot`）；重生時 `target` 不等於 `slot`；撿起時不設 `target`；`HeldChange.changing` 恆為 false（第一人稱、`lowered` 不播收槍）。

### 13.5 和 #427（音效）、#425（移動屬性）的重疊

| PR | 狀態（2026-12-04） | 和 K3′ 碰到的 |
|---|---|---|
| **#427** `v8-arch-gyo2-sound-fill`（`claude/gyo2-sound-fill` `568b229c`） | 開著，分支上已有程式 | **會碰到**：(1) 換槍音效讀 `held->change.target != 0` 當「正在換」（#427 的 `ClientWorld.cpp` 新加一行，`present::WeaponChangeTicks{…, held->change.target != 0, …}`）——K3′ 之後收槍到 0 也是在換，這一行要改成 `change.changing`；(2) `GroundItems.cpp` 的 `PickUpItems` 同一段（#427 加 `PickupRecord`，K3′ 改 `:150`）；(3) `PvpWorld.cpp` 的玩家生成 bundle（#427 加 `PickupRecord`；本批原本就要加玩家身上的 `WeaponTiming`）與 `UseWeapons` 的開槍那一段（#427 加空膛 `lastDryTick`）。**先後**：#427 先合，本批 merge 後改 (1)；本批先合，#427 要跟著改 (1)。都是一行，但**一定要有人改**，不然收槍不會播音效 |
| **#425** `v8-arch-gyo2-movement-split`（`e6702075`） | 只有宣告（diff 只有一個 `.md`） | 不碰：移動屬性在 `MovePlayers`、角色資料的 `movement`；K3′ 不碰它們。之後 #425 改 `character.json` 時和本批的 `default_weapon`（version 4）會改同一個檔的版本號，要排先後（和 K 無關） |

### 13.6 K1 與 K3′ 並排

| | **K1**（`target` 保留值＝換到預設武器） | **K3′**（`target`＝想要的槽，`== slot` 沒在換） |
|---|---|---|
| 程式要改 | 3 檔約 4 處：`Components.hpp` 加常數與註解；`SwitchWeapons` 認得保留值（開始、收完各一處）；`HeldChangeOf` 不用改（保留值不是 0，`target != 0` 照樣是「正在換」） | 6 檔約 12 處（第 13.1 節） |
| codec／hash | 形狀、值的意思都不變（舊的值照舊）；不用升版 | 形狀不變、**值的意思變**；建議升版 2 → 3 |
| 測試 | #384、I2 的斷言 **0 處**要改；新加收槍的測試 | **10 處**期待值或寫法要改（第 13.3 節）＋新測試 |
| 突變 | 0 個失效；新增約 4 個 | **6 個** find 失效要改寫；新增約 6 個 |
| #427 | 不受影響 | 要改一行（`change.target != 0` → `changing`），看誰先合 |
| 新的容易錯處 | 保留值不能流進 `slot` 或拿來當格的索引（`SwitchWeapons` 收完時換成 0） | 每個建 `ActiveItem` 的地方都要讓 `target == slot`，漏一處就是「正在收槍」（重生、進場、撿起三處已列；之後加新的生成點也要記得）。可用一個建構函式（例 `ActiveItem::Holding(slot)`）減少漏寫 |
| 模型清不清楚 | 「0＝沒在換」與「保留值＝換到 0」兩種特例並存 | `target` 只有一個意思（想要的槽），「在不在換」＝兩欄比較；0 不再兼兩種意思 |
| 估計時間（加在第 9.2 節上） | ＋1.5 小時 | ＋4～5 小時（含改測試、突變、#427 的協調） |
| 風險 | 低（舊行為的程式路徑不動） | 中（#384 剛合併的語意整個換一種寫法；回滾、複製、第一人稱、第三人稱、音效都讀「在不在換」） |

**卡片的看法**（修訂 11）：K3′ 的好處是語意乾淨（0 不再兼兩種意思）。代價是改 #384 剛合併、已核准的資料語意，牽動 #427 正在寫的一行。兩者在玩家看得到的行為上完全相同。要選 K3′，建議把第 13.1 節 #7～#9 收成一個建構函式，並在 #427 合併前後由主會話排好誰改那一行。

**已定（修訂 12）**：K3′，連同上面的建議。

### 13.7 已定後實作照做的（修訂 12）

| 項目 | 照做 |
|---|---|
| 規則 | 第 13.1 節的表，逐處改；`target == slot`＝沒在換，`target != slot`＝正在換到 `target`（0＝預設武器）。收槍：`select == 255` → `target = 0`；收完 `slot = 0`（`target` 已是 0） |
| 建構函式 | `ActiveItem` 加 `static ActiveItem Holding(std::uint32_t slot)`，回 `{slot, slot, 0, 0}`（named constructor，`ActiveItem` 仍是 aggregate，測試裡 `ActiveItem{…}` 的寫法照用）。第 13.1 節 #7（重生）、#8（進場）、#9（撿起；修訂 20 起撿起改為開始換手，不再經它，修訂 21 起經 `BeginChange`）與之後新加的生成點都經它建；`ActiveItem{}`（#10）本來就是 `Holding(0)`，一起改成經它，讀的人不用知道 `{0,0,0,0}` 剛好合規則 |
| codec | `ActiveItemCodec` 版本 2 → 3（第 13.2 節）；讀寫的程式不變 |
| `HeldChange` | 加 `bool changing`（第 13.1 節 #11）；第一人稱 `Hide`、第三人稱 `lowered`、#427 的換槍音效都讀它，不再讀 `target != 0` |
| #427 那一行 | #427 先合併；本批 merge `gyo2` 後把 #427 的 `present::WeaponChangeTicks{…, held->change.target != 0, …}` 改成 `held->change.changing`，並加一個測試：收槍（目標 0）也算在換、會播換槍音效 |
| 測試與突變 | 第 13.3 節的 10 處改寫（改判定的檢證照第 13.3 節）；第 13.4 節 6 個 find 改寫、新增約 6 個，另加「重生、進場、撿起不經 `Holding`（`target` 留 0）」各一個 |
| 估計 | 第 9.2 節加 4～5 小時 |

---

## 14. 第一人稱的事件表（修訂 13）

### 14.1 起因與現況

- `ClientWorld.cpp` 的 `LoadViewmodel`（`origin/gyo2` `f346f140` 的 2640～2644 行）對每把武器寫死讀 `Idle`、`Shoot`、`Reload`、`Draw`、`Hide` 五個片段，缺一個就 throw；換彈的 `magazine_in` 事件、它的聲音、`anchor_node`、`model_asset_id` 也都必填。這是 #384 只有槍時的形狀。
- I1 已定 `magazine` 選填、H1 已定拳頭不做拔出收起：拳頭沒有 `Reload`、`Draw`、`Hide`，Client 讀不進拳頭的第一人稱定義，整個 presentation 載入失敗（client 的四組測試全掛，原因只有這一個）。
- 全部在遊戲層（`games/object_fps_pvp`），Engine 不動。

### 14.2 別家對照（side chat 本地核對，主會話轉來）

| 實作 | 做法 | 沒有片段時 |
|---|---|---|
| Bevy | 作者在資料組 `AnimationGraph`，遊戲碼 `AnimationPlayer::play(node)`（`bevy_animation/src/lib.rs:882`） | 片段沒載到就不推進、不取樣（`:1073`、`:1231`），畫面不變 |
| Source | `SelectWeightedSequence(activity)` | 回 `ACTIVITY_NOT_AVAILABLE` 就不換（`source-sdk-2013-files/src/game/server/ai_basenpc.cpp:471-485`、`:3003-3005`） |
| Godot | `AnimationNodeStateMachine::travel` | 狀態不存在回 false、畫面不變（`animation_node_state_machine.cpp:265-290`、`:556`） |

五家都沒有「每把武器必須有某幾個片段」。

### 14.3 設計（照 Bevy）

- **資料**：`viewmodel.animset.json` 的 `clips` 是「事件名 → 片段」的表，**每一列都選填**。值是一個片段 `{model_asset_id, clip}`，或片段的陣列（`Shoot` 照第 4.6 節的序號選：`shotClip % 個數`；第一人稱與第三人稱選同一段）。不認得的事件名照收（Bevy 的 graph 可以有遊戲碼沒播的 node；之後刀的 `Slash` 只是多一列，Client 開始送這個事件時才會播）。版本 1 → 2（多了陣列；舊檔 Nailer、AK 改成 2，內容不變）。**修訂 16**：頂層加選填的 `"seconds": {"<事件>": <秒>}`——那一列的每個片段播成這個長度（取樣時間＝經過時間 × 片段長度 ÷ 秒數），不寫＝原速；秒數不大於 0、不是數字是錯誤；沒有列的事件的秒數照收、不用（和不認得的事件名同理）。只有片段自己決定長度的事件讀它：`Shoot`、新的一條命的 `Draw`、`Idle` 的一圈；規則時間段裡的事件（換槍的 `Hide`／`Draw`、`Reload`）照規則的秒數拉伸、不讀它（畫面要和規則的時序一致）。版本不升：version 2 是本 PR 新加的、還沒合併過。放在頂層而不是列裡，是因為一列可以是片段的陣列、秒數是整個事件的，而且 `ReadRoleClips`（第三人稱也用）不動。
- **Client**：每幀照規則算出現在的事件（優先序不變：`Hide` → `Draw`（換槍）→ `Reload` → `Shoot` → `Draw`（新的一條命）→ `Idle`），**查表**；這一列沒有＝**遺棄事件**：跳過它，往下一個事件找（畫面是「沒送這個事件時會顯示的」，通常是 `Idle`）。換槍與換彈的事件只在規則的時間段內（開始 ≤ 現在 ＜ 結束）才算進行中，還沒開始的時間段不算（修訂 15）。全都沒有＝不取樣、不寫姿勢（Bevy 的「不推進、不取樣」）。時序全部照規則：冷卻、換彈時間、H1 的 0.1 s 都不看有沒有片段。
- **遺棄事件 B**：每把武器、每個事件第一次被遺棄時記一行 log（`warn`，寫武器、事件名），之後同一對不再記。一幀裡被跳過的事件全部記下（不只第一個），所以排在後面的 `Idle` 沒有列也會記（修訂 15）。`Shoot` 與新一條命的 `Draw` 沒有片段就沒有長度，送出後（開過槍、生成過）就算遺棄。記過的集合放在 Client 畫第一人稱的系統自己的狀態裡。
- **換彈的聲音**：`magazine_in` 是換彈片段上的事件。沒有 `Reload` 列、沒有 `animation_events_asset_id`、片段上沒有 `magazine_in`、沒有 `event_sounds_asset_id`，都是「沒有對應實現」：不播換彈聲（換彈本身照規則）。原本這幾項缺了是錯誤。
- **模型**：`model_asset_id`、`arms_model_asset_id` 都選填；一個都沒有＝不畫第一人稱（繪製端本來就是「`models` 空就不畫」）。有模型時 `anchor_node` 必填；錨點取 `Idle` 第一幀的姿勢，沒有 `Idle` 列時取第一個模型的 rest pose。
- **不變**：`weapon.json` 的 `viewmodel` 仍必填（I1 的 `[pvp-weapon-viewmodel-required]` 不改）；鏡頭欄（`offset_meters`、`rotation_degrees`、`vertical_fov_degrees`、`near_clip`、`far_clip`、`recoil`）仍必填；片段檔、模型、事件檔**有寫**卻讀不到、綁不上，仍是錯誤（資料寫了就要對）。
- **拳頭（修訂 16，片段交付後）**：`fists_viewmodel.json` 只有手臂 `arms_model_asset_id: object_fps_pvp.model.player.arms.punch`（`characters/player/arms/models/Punch_Arms_FPS.fbx`）、`anchor_node: Armature`、offset `[0.069476, -1.623095, 0.89177]`、旋轉 `[8.2115, 180, 0]`、fov 55、near 0.01、far 5（鏡頭欄同 Nailer）、後座 0；`viewmodel.animset.json`：`Idle`＝`Punch_Idle`（原速，2 s 一圈），`Shoot`＝`[Punch_Attack_Left, Punch_Attack_Right]`，`"seconds": {"Shoot": 0.5}`。沒有 `Reload`、`Draw`、`Hide`（H1）：換槍拿出與新的一條命的 `Draw` 遺棄、記一次 log，畫面照 `Idle`。
- **拳頭（決定 D，片段交付前，已被上一條取代）**：`weapons/fists/viewmodel/fists_viewmodel.json` 與 `viewmodel.animset.json`。片段未交：表裡**沒有任何第一人稱片段列**、定義不寫模型；拳頭的每個事件都遺棄：第一人稱畫面不變（不畫）、每事件記一次 log（例：`first person: fists/weapon.json has no clip for Shoot: the event is dropped`；log 寫在「沒有模型就不畫」之前，所以沒有模型也會記）、傷害、冷卻、第三人稱出拳照常。片段交付後（第 4 步）只在資料裡補手臂模型與 `Idle`、`Shoot` 兩列，程式不動；不加 `Reload`、`Draw`、`Hide`（H1）。

### 14.4 要改的檔

| 檔 | 改什麼 |
|---|---|
| `include/object_fps_pvp/client/ClientWorld.hpp` | `ViewmodelDefinition` 的五個固定欄改成事件表（名字 → 片段的陣列）＋查詢函式；`ViewmodelClipAt` 回「片段、秒數、被遺棄的事件」 |
| `src/client/ClientWorld.cpp` | `LoadViewmodel` 照第 14.3 節讀（每列選填、陣列、模型與事件檔選填、錨點的兩種來源）；畫第一人稱的系統：沒片段不取樣、遺棄事件記一次 log、換彈聲只在有事件時排 |
| `assets/object_fps_pvp/weapons/*/viewmodel/viewmodel.animset.json` | Nailer、AK 版本 2；拳頭新檔（空表） |
| `assets/object_fps_pvp/weapons/fists/viewmodel/fists_viewmodel.json`、`asset_catalog.json` | 拳頭的第一人稱定義（不寫模型）與 catalog 兩列 |
| `docs/object_fps_pvp/assets.zh-Hant.md` | 第一人稱定義與 animset 的欄位說明改成事件表 |

### 14.5 測試

改寫（改判定的檢證照第 9.6 節的寫法，寫進 dev_log）：

- `client: every weapon's first-person placement…`、`…arms follow the weapon's clip files…`、`…without a skin hangs its parts…`、`a change of weapons plays Hide, then Draw…`：迴圈從「每把武器」改成「每把有模型的武器」，固定欄改成查表。守的性質（有模型的武器照定義擺、片段綁得上）不變；緩的面是「每把武器都有五個片段」不再成立——這正是使用者要拿掉的規定。

新增：

- 讀檔：只有 `Idle`、`Shoot` 的表讀得進來；空表讀得進來；陣列讀得進來；版本 1 被拒；寫了卻找不到的片段仍是錯誤；沒有模型的定義讀得進來、`anchor_node` 不必填；沒有 `Reload` 時不讀事件檔、沒有換彈聲。
- 選片段：`Hide` 沒有時換槍期間播 `Idle`、回報遺棄 `Hide`；`Shoot` 沒有時開槍後仍是 `Idle`、回報遺棄 `Shoot`；全沒有時回空；`Shoot` 兩段時照 `shotClip` 選，和第三人稱同一段。
- 遺棄 log：同一把武器、同一事件連續幾十幀只記一次；另一把武器的同一事件再記一次。
- 拳頭（決定 D，client 端到端）：出貨的 presentation 讀得進來、拳頭的表沒有列、沒有模型；Client 換成拳頭後，事件遺棄、第一人稱畫面不變（沒有第一人稱模型上鏡頭的層）、每個事件的 log 只一次（`Draw` 與揮拳的 `Shoot`）；揮拳照常到 Match（`shots` 加一）、冷卻內再按不出拳、冷卻後再出一拳（時序照規則）。

**修訂 16 的測試**（改判定的檢證寫進 dev_log）：

- 改：拳頭的端到端——拳頭的手臂上鏡頭的層（每個零件）、槍與槍的手臂都不在；只有 `Draw` 遺棄、記一次；`Shoot`、`Idle` 不記（原本三個事件各記一次、不畫）。讀表——出貨的拳頭有手臂一個模型、`Idle`（沒有秒數）、兩拳（各 0.5 s）、沒有 `Reload`／`Draw`／`Hide`（原本「沒有模型、空表」）；「沒有模型的定義讀得進來」改用複製的內容寫一份沒有模型的拳頭定義來測。「每把有模型的武器」的四個測試：模型可以只有手臂一個（原本要求剛好兩個）；換槍的 `Hide`／`Draw` 測試改成跳過沒有這兩列的武器、要求至少兩把槍有。
- 新：`seconds` 讀進每個片段；沒有列的事件的秒數照收；`0`、`-0.5`、字串讀不進來；開槍照秒數播完（0.5 s 時回 `Idle`，片段本身更長）、取樣時間照比例；新的一條命的 `Draw` 與 `Idle` 的一圈照秒數；換槍的 `Draw` 照規則的時間段、不讀秒數。

### 14.6 突變（D184）

新增約 8 個：遺棄事件不往下找（回空）；遺棄時不回報；log 每幀都記；log 不分武器（只記一次全域）；`Shoot` 的陣列固定選第 0 段；陣列選段不用 `shotClip`；沒有 `Idle` 時錨點不取 rest pose（取原點）；沒有 `Reload` 卻仍要求事件檔。只跑這些與殺它們的測試被改到的。

修訂 16 新增 7 個：秒數讀了不給片段；不大於 0 的秒數照收；開槍照片段自己的長度結束；開槍的取樣不照比例；新的一條命的 `Draw` 照片段自己的長度；`Idle` 照原速；規則時間段改照秒數拉伸。加上殺它們的測試被改到的既有突變。

### 14.7 估計

約 6 小時（格式與讀檔 1.5、選片段與遺棄 log 1.5、測試 2、突變 0.5、文件 0.5）。第 9.2 節的總估計加這 6 小時；超過 1.5 倍（9 小時）停下回報。

### 14.8 交付素材的五點（修訂 16，卡片自判）

主會話轉來五點，交給卡片判；第 (3)(4) 點會讓畫面擺放或格式要再問使用者時停下。都不需要：

| 點 | 判斷 | 理由與證據 |
|---|---|---|
| (1) 檔名、動作名和第 4.7.1 節的規格不同 | **照交付的寫進表**：`Punch_Idle.fbx`／`Punch_Idle` 等，放 `weapons/fists/viewmodel/animations/` | 只改檔名會讓檔名和 FBX 裡的動作名對不上，改動作名要重新匯出（「素材不改」）。表本來就照實際名字對 |
| (2) 待機 2 秒（規格約 1 秒） | 照原樣，原速循環 | `Idle` 循環（`Wrap::Loop`），長度不影響時序 |
| (3) `Punch_Arms_FPS.fbx` 與三張貼圖 | **用它當拳頭的手臂模型**，放 `characters/player/arms/models/`（catalog `object_fps_pvp.model.player.arms.punch`）；**貼圖不複製** | 作者為握拳調過右食指開口的頂點與左食指、右拇指的蒙皮權重（README），用 `Arms.fbx` 會露出這幾處。三張貼圖和 `characters/player/arms/textures/` 的逐位元組相同（SHA-256 相同），FBX 引用 `../textures/`，放在手臂資料夾就直接用現有的三張。骨頭名字、父子、rest scale 和片段綁得上（`BindViewmodelNodes`，測試 `[pvp-viewmodel-as-clip]`）。槍要不要也換成它不在本批（README 稱它「專案共用手臂模型」，交主會話） |
| (4) 根骨頭的固定位置補償會不會和錨點重複 | **不重複，但照 Nailer 的 `main_j` 當錨點會被抵消**；改用 `Armature` | 片段的 `Mark23_Root` 在檔案的 z 是 −0.30（Nailer 與 `Arms.fbx` 的 rest 是 0.18），`main_j` 跟著移 0.48；`Armature` 兩邊相同。擺放是「錨點放到 offset」，錨點用 `main_j` 會把補償扣掉。用 `Armature` 並把 offset 算成 Nailer 的同一個「模型 → 鏡頭」轉換，引擎實際載入後 `Armature` 在鏡頭裡的位置兩邊都是 (0.069476, −1.6231, 0.89177)（`build/evidence/gyo2-unarmed-punch/fists_framing.txt`，暫時的探測，不進 repo）；補償讓雙手在鏡頭前約 0.45 m（Nailer 的手約 0.6 m），左手在左、右手在右。**畫面沒有看**（沒有截圖），使用者看畫面時再調 offset |
| (5) README 的 `authoring/` 不在壓縮檔 | 不影響；來源登記（`LICENSES/SOURCES.zh-Hant.md`）寫明 | — |

其他：揮拳左 0.6 s、右 0.8 s 長於冷卻 0.5 s——`seconds: 0.5` 讓兩拳各播成 0.5 s（左 1.2 倍速、右 1.6 倍速），冷卻內不會被下一拳切掉；打到最遠的那一幀（左第 6 幀、右第 7 幀）落在 0.17 s、0.15 s。
