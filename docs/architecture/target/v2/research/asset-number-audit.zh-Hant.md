<!-- batch: v8-arch-gyo2-asset-real-size -->
# Object_PvP 的模型數字：哪些是在補模型的問題（`v8-arch-gyo2-asset-real-size`）

2026-12-31。審核卡（GYO2 重建主會話開）。只查現況、定規格、驗收；沒有改 `games/`、`engine/`、`assets/`、測試或任何模型。查的版本：`origin/master` `80a5bc62c`。

使用者原話（2026-12-31）：「把那些魔術數給刪掉。如果模型有問題就改模型，遊戲裡面一堆魔術數（縮放、翻倍），沒有辦法做編輯器的。下次我通過編輯器導入模型，豈不是還要去猜數字？」更早：「把模型統一。把貼圖分離、模型獨立、骨骼動畫獨立。」

**判準**：使用者在編輯器導入一個模型時，不必猜任何數字就能用。

數字都由 [`scripts/asset_number_audit.py`](../scripts/asset_number_audit.py) 讀檔算出（第 6 節），沒有目測。它用的讀檔選項和 `engine/modules/model/src/adapters/ufbx/UfbxImport.cpp:60-90` 相同，但不是執行引擎本身。沒有建置，也沒有跑 repo 的測試。

---

## 1. 導入一把新槍：現在和之後

以 Patchwood AK 為例，三個 JSON 裡有 24 個數字和模型有關。

| 檔案 | 現在要填 | 之後 |
|---|---|---|
| `world/character.json` | `grip`：位置 3 個、旋轉 4 個、`scale 0.308163` | 沒有。模型裡的掛點 `grip` 對上人物手上的 `weapon_r` |
| `viewmodel/*_viewmodel.json` | `offset_meters` 3 個、`rotation_degrees` 3 個、`scale`、`muzzle` 位置 3 個 | 沒有。檔案原點就是眼睛；槍口是掛點 `muzzle` |
| 同上 | `vertical_fov_degrees`、`near_clip`、`far_clip` | 不必填。三把武器的值全部相同，合成一份預設 |
| `items/*/item.json` | `ground.size` 3 個 | 不必填。由模型的外框算 |

- **現在**：握持、第一人稱位置那些數字沒辦法從模型上直接看出來，只能填一個、開遊戲看、再改。`0.308163` 就是例子：槍的模型本來就是真實大小（1.008 m），這個數字只是在抵消「玩家模型只有 0.555 m 高、執行時放大 3.245 倍」（0.308163 × 3.245039 ＝ 1.0000）。
- **之後**：選檔案，槍就在手上。留給作者填的是玩法和手感：傷害、射速、後座力、握法（`hold`）。

## 2. 每個檔現在的樣子

「朝向」是引擎讀進來之後的方向；引擎規定 +Z 是前方（`model.zh-Hant.md`）。

| 檔 | 單位、大小 | 朝向 | 其他問題 |
|---|---|---|---|
| `Player_V20` | 高 **0.5547 m**，要放大 3.245039 倍；最低點 −0.0015 | +Z | 9 個 `Face …` 物件縮放 0.299；有本機路徑 |
| `UAL1_Standard`、`UAL2_Standard` | 1.8287 m，真實大小 | +Z | 檔頭宣告的正面和實際相反；含人偶網格；有原作者電腦的路徑。UAL2 只在資產表登記，沒有別處引用 |
| `boxing_guard` | 真實大小、無網格 | +Z | 有本機路徑 |
| `Patchwood_AK_TPS`、`_FPS` | 1.0082 m，真實大小；兩檔的網格與節點完全相同 | 槍管朝 **+X** | 有本機路徑 |
| `Nailer_TPS` | 高 0.995 m，遊戲裡畫成 0.3471 m | 槍管朝 **−Z** | 有本機路徑 |
| `Nailer_FPS` | 真實大小；和 TPS 是不同的模型 | 由第一人稱的動作決定 | 3 個網格物件縮放 0.01 |
| `Arms`、`Punch_Arms_FPS` | 真實大小 | 同上 | `Hand_Mesh` 縮放 0.01；兩檔網格相同、綁定差到 13 mm；後者有本機路徑 |
| 第一人稱動作 14 個 | — | 同上 | AK 的 6 個和拳頭的 3 個有本機路徑 |
| 怪物素材（還沒進 repo，實測 2 個） | 檔案單位 0.01 m、根縮放 100 | −Z（背對前方） | 另外看的 2 個沒有腳趾骨，朝向沒確認；其餘沒量 |

- 24 個 FBX 有 **17 個**帶著某台電腦的路徑。
- 貼圖都是外部檔、沒有內嵌。動作檔在資產表寫了 `meshes: false`，所以 UAL 的人偶網格沒有被畫出來，但檔案裡有。
- 同一個遊戲裡有 +Z、+X、−Z 三種朝向。這就是握持要寫一組四元數的原因。
- **不是模型的有**：`hooded_spirit` 是方塊（`hitbox.json` 的 `box` 加 `blocks` 的顏色）；地上的物品是方塊（`GroundView.cpp:94`），尺寸來自 `ground.size`。

## 3. 三類清單

### (a) 模型造成的：改模型，然後刪掉

| 數字 | 在哪 | 模型要改成 | 改完刪掉 |
|---|---|---|---|
| 執行時的 `rig.scale`（1.8 ÷ 模型高） | `CharacterRig.cpp:437-441`、用在 `:518-522` | 玩家做成 1.8 m | 這個縮放與 `RestBounds` 的呼叫 |
| `rig.anchor`（最低點補償） | `CharacterRig.cpp:442` | 最低點在 0 | 同上 |
| 握持 `grip.scale` 0.308163／0.107491 | 兩把槍的 `world/character.json` | 玩家與槍都是真實大小 | 欄位 |
| 握持 `translation`、`rotation_xyzw` | 同上；`PlayerAnimation.cpp` 解析、`CharacterRig.cpp:564-572` 使用 | 槍上加掛點 `grip`，手骨 `hand_r` 下加 `weapon_r` | 出貨檔的整個 `grip` 區塊（可省略的微調見第 5 節） |
| `sockets.hand_r` | `presentation.json` | 掛點名稱固定為 `weapon_r` | 欄位 |
| `offset_meters`、`rotation_degrees`、`anchor_node` | 3 個 viewmodel JSON；`ClientWorld.cpp:3224-3380` | 第一人稱的檔案原點＝眼睛 | 出貨檔的三個欄位；後座力改成繞 `grip` 轉 |
| `scale`（viewmodel） | 同上 | — | **沒有任何程式讀它**，現在就能刪 |
| `muzzle` | 同上 | 掛點 `muzzle` | **沒有任何程式讀它**，數值還小了 100 倍，現在就能刪。遊戲目前沒有槍口火光，也沒有彈道 |
| `ignored_source_nodes: ["Mannequin"]` | `character.json` | 動作檔不含網格 | 欄位（現在就沒有作用） |
| 命中形狀的 `offset`（以模型單位寫） | `hitbox.json` | 玩家做成真實大小 | 欄位不刪，**數值換算成公尺**（第 4 節） |
| 怪物卡原本打算加的 `turn_degrees`、`height_metres` | 還沒寫 | 怪物也照第 5 節的規格出檔 | 不必加 |

握持**不是**正常的調整值：瞄準姿勢下，AK 的槍管和人物正前方完全對齊，Nailer 只歪最多 2.4 度，所以「前方對前方、上方對上方」的掛點就能提供同樣的結果。

### (b) 能由模型算出來的：由程式算，不要人填

| 數字 | 現在 | 由誰、何時算 | 這次做嗎 |
|---|---|---|---|
| `translation_scale` 0.3125 | 人填（`character.json`；`CharacterRig.cpp:338-350`） | 載入時，每個動作檔各算一次：玩家骨架與那個檔的骨架，骨盆高度的比 | 做（第 4 節） |
| `unanimated_nodes`（10 個名字） | 人填 | 載入時：皮膚用到的骨頭都有動作就好，其他節點不必列。`BindViewmodelNodes`（`ClientWorld.cpp:3443-3485`）已經這樣做 | 做 |
| `ground.size` | 人填，AK 寫 0.9 × 0.12 × 0.25，實際 1.008 × 0.326 × 0.106 | 導入時由模型的外框算；沒有模型的物品才由人填 | 不做；和地上物品改畫模型一起 |
| 步行、慢跑的 `native_speed` | 人填 0.93、6.0 | 導入動作時，由著地那隻腳後退的速度算：步行 0.97、慢跑 6.02 m/s，和現在填的幾乎相同 | 不做；見下 |
| `aim` 的上下角度 | 人填 85.08、87.30 度 | 載入時由瞄準片段算：85.35、88.71 度 | 不做；見下 |
| `reference_speed` 3.0 | 和 `movement_speed` 3 重複 | 直接讀 `movement_speed` | 不做，值相同 |
| `nav_bodies.json` 的 `human` 0.25／1.8 | 和 `character.json` 的 `body` 重複 | 建導航資料時讀 `body` | 不做，值相同 |

`native_speed` 和 `aim` 改了會動到跑步與瞄準的姿勢，命中位置也跟著動，不符合這次「打得中的位置和現在一樣」。現在填的值也沒有錯，不急著改；由程式算的好處是導入新的走路、跑步動作時不必猜。

**更正（2026-12-31）**：這份報告原本寫慢跑實際是 3.05 m/s、和填的 6.0 差一倍，那是量錯了。慢跑多半時間兩腳都離地，當時把騰空的格也算進去。只算腳在地上的格（腳掌離最低點 5 cm 以內，56 格裡的 16 格），玩家 1.8 m 時是 6.02 m/s。日後由程式算，也要只算著地的格。

### (c) 真的是作者的選擇：留著，編輯器要讓人看得到

| 數字 | 編輯器怎麼呈現 |
|---|---|
| `body.height`、`radius`、`eye_height`、蹲下的高度 | 移動和碰撞的規則，不是模型的大小。模型旁邊畫出膠囊與眼睛的高度線，直接拖。模型的眼睛在 1.614 m，`eye_height` 是 1.6，可以顯示當參考 |
| 命中形狀：掛哪根骨、半徑、兩端位置、部位 | 在模型上畫出膠囊，拖端點和半徑。初值可由骨頭長度自動產生（第 7 節） |
| 怪物方塊的 `half`、`offset` | 同上；方塊就是它的外形 |
| 移動速度、跳躍、傷害、射速、後座力、動作的長短 | 一般欄位 |
| `vertical_fov_degrees` 55、`near_clip` 0.01、`far_clip` 5 | 一份預設，個別武器想不同才寫 |
| 畫面的 `kVerticalFov` 1.2、`kNear` 0.05、`kFar` 150 | 寫死在 `ClientWorld.cpp:177-179`，和模型無關。視野角之後應該是設定 |
| `head_clearance_metres` 0.35 | 名牌離頭頂的距離，看著預覽拖 |

`CharacterDefinition.cpp:149` 的 `kSlack` 0.02 是計算用的餘裕，不必給作者看。

## 4. 命中：改模型之後會不會變

- **伺服器和客戶端是同一份**：兩邊都用 `LoadCharacters` 讀、用 `PlaceHitShapes` 擺（Match `PvpWorld.cpp:878`、`:2592`；Client `ClientWorld.cpp:952`），`ContentHash.cpp:123-161` 把骨架、片段、縮放和形狀都算進去，內容不同就連不上。
- **單位混著用**：`PlaceHitShapes`（`CharacterRig.cpp:524-548`）的 `offset` 會乘上 3.245 倍，`radius` 不乘。同一行裡一個是模型單位、一個是公尺，作者沒辦法直接填。玩家改成真實大小後，兩個都是公尺。
- **要一起改的**（同一個 PR）：換模型、換動作檔、換 `offset` 與 `offset_to`、倍率改由程式算。只做其中一件，命中就會偏。
- **`offset` 怎麼換**：單看大小是乘 3.245039。改了讀檔方向（第 5 節），每根骨頭自己的 X、Z 軸也會反過來，所以這次要換成 (−x, y, −z) × 3.245039；漏掉正負號，命中會偏到 198 mm。

**做法：共用動作直接烘到玩家的骨架上。** 三個動作檔這次本來就要重新匯出，所以把遊戲載入時的那一步先做在檔案裡：骨架換成玩家自己的，關鍵格就是現在畫面上的結果。來源和目標是同一副骨架，倍率算出來剛好是 1，參考姿勢的差、最低點的補償也都變成零。用現有檔案試算五段（蹲走、死亡、慢跑、瞄準、出拳待機），18 個形狀最多差 0.006 mm；實際的檔驗收時再量。

以後新加的動作不必烘。骨架和人偶相同的檔，載入時由骨盆高度比算出倍率就能用；和「先烘再用」的差別如下表第二列。舊動作要烘，只是因為命中必須和現在一樣，新動作沒有「現在」要保持。

不烘、只改倍率時，把遊戲用到的每個片段套上去，每 1/30 秒量 18 個形狀的兩端，和現在比：

| `translation_scale` | 命中最多差 | 蹲下時 | 說明 |
|---|---|---|---|
| 1.0141（等值） | **0.0 mm** | 0.0 mm | 完全相同，但每個新角色都要填一個這樣的數字 |
| 1.0214（骨盆高度比，自動算） | 7.4 mm，死亡動作 | 3.7 mm | 屍體不判命中；活著時最多 3.7 mm |
| 1（不乘） | 14.2 mm，死亡動作 | 7.1 mm | 最簡單，但身高和人偶差很多的角色會浮空或陷地 |

身材不同的角色共用動作時，也用同一個比例。Godot 也是這樣算（第 7 節）。

## 5. 模型規格

每個交進 `assets/object_fps_pvp/` 的檔：

1. **單位**：1 單位＝1 公尺，做成真實大小。所有節點的縮放＝1。
2. **方向**：Blender 裡正面朝 −Y、上方 +Z，用預設的 FBX 軸向匯出。這是 Mixamo、Tripo 給的檔本來的朝向。
3. **原點**：人物、怪物在兩腳中間的地面，最低點 0。第一人稱的檔在眼睛。槍的原點隨意，因為位置由 `grip` 決定。
4. **掛點**：空物件，−Y 是前方、+Z 是上方、縮放 1，名稱固定。

   | 名稱 | 在哪 | 意思 |
   |---|---|---|
   | `weapon_r` | 人物的骨頭 `hand_r` 下 | 右手掌心握東西的地方，所有武器共用 |
   | `grip` | 槍 | 握把中心，對上 `weapon_r` |
   | `muzzle` | 槍 | 槍管口的圓心 |

   槍的位置 ＝ `weapon_r` × `grip` 的反矩陣。左手的 `grip_l` 等做左手 IK 那一批再加（`weapon-model-research.zh-Hant.md`）。
   **微調**：模型的掛點就是答案，出貨的檔不寫任何位置與角度。編輯器的「拖箭頭把槍移到手裡」要有地方存，所以 `translation`、`rotation` 留成可省略的欄位，由拖曳寫入，沒寫就是零；第一人稱的 `offset_meters`、`rotation_degrees` 也一樣。倍率不留。槍沒有 `grip` 時，用模型的原點當握把並提醒，不拒收：從外面拿來的槍沒有這個點，導入後拖到手上就好。
5. **骨架**：同一類角色的骨頭名稱、父子、順序相同；骨頭局部的 rest 旋轉不重算。
6. **分開放**：模型檔只有網格、骨架、掛點；動作檔只有骨架與片段；貼圖是外部檔，用相對路徑 `../textures/…`。
   - **貼圖只能是 PNG，每個材質只引用底色那一張**。素材標準的 texture 只收 `.png`（`docs/object_fps_pvp/assets.zh-Hant.md` 第 5 節），讀 FBX 時也只取底色（`UfbxImport.cpp` 的 `ReadMaterials`）。normal、roughness、metallic 遊戲不會讀，不要引用。
   - 幾個材質就可以有幾張底色；純色的材質可以沒有貼圖。引用的檔要真的在，內容也要真的是 PNG，不能只改副檔名。
7. **命名**：片段、節點、材質的名稱是資料在引用的，改檔時不變。
8. **不含任何電腦的路徑與帳號名稱**。Mixamo 來的動作不進公開 repo。
9. **用 Linux 的 Blender 5.2.3 匯出，不用 Mac 的 4.5.8**（主會話 2026-12-31 定，產線卡轉達）。產線卡把 `boxing_guard`（四段）讀進來再匯出：5.2.3 四段都對；4.5.8 只有第一段對，其他三段最多差 131 度、86 公分。原因沒有查。只有一段動作或沒有動作的檔，兩版相同。
   - 現有的 `boxing_guard.fbx` 雖然是 4.5.8 匯出的，但四段都對：照 `tp-holding-declaration.zh-Hant.md` 的做法對 UAL1 重算，差在 0.002 mm、0.002 度以內。它是在 Blender 裡新做的動作，不是讀進來再匯出，所以不必重出。
   - **帶 `weapon_r` 的動作檔，兩版讀進來再匯出都不對**：`prp_rifle_idle_loop` 從一段變成三段。第一段的骨盆不再晃動，全身位置最多差 9.3 mm（產線卡後來查到：Blender 裡 `pelvis` 和 `root` 相連，會忽略骨盆自己的位移）；另外兩段最多差 6.8 度、18.5 mm。這種檔要直接改檔裡的數字（產線卡現在的做法），真的要從 Blender 匯出時，先解決這一點。

不合規格的檔，載入時應該拒收並說出是哪個節點、哪一條，不要默默補一個縮放。

**和先前研究不同的一點**：`weapon-model-research.zh-Hant.md` 建議第三人稱的槍「原點放在右手握把」。這裡改用具名的 `grip`：AK 的動作直接寫在槍的根節點上，移原點會讓所有動作的關鍵格都要重算；多一個空物件就不必動。

**正面由引擎讀檔時轉（使用者 2026-12-31：「模型正面就改引擎的讀檔方向」）。** 照標準匯出的檔（Blender −Y）現在讀進來是背對前方的 −Z，玩家的檔是特地反著做才對。所以改引擎讀檔的一處設定，讓標準的檔讀進來就朝 +Z：目標軸向改成 {−X, +Y, +Z}、鏡射軸改成 X，兩個要一起改（用同一份 ufbx 試過；只改鏡射軸沒有效果）。引擎、所有模型、`hitbox.json`、`FbxLoaderTests.cpp` 看朝向的期望值在 PR 3（`-files`）同一次換掉。

沒選的做法是引擎不動、每個模型都反著匯出：以後從外面拿來的每一個檔都得先轉一次。

改的時候要一起看的：

- **只是轉半圈**：24 個檔用兩種設定各讀一次，頂點、法線、節點都剛好差 180 度，貼圖座標相同，沒有一個面翻過來。左右手因此不變（轉半圈不會把左右對調）。重跑：`asset_number_audit.py reader`。
- **會跟著變的資料**：寫在骨頭自己座標裡的數字，也就是 `hitbox.json` 的 `offset`（第 4 節）。別處沒有找到。
- **讀 FBX 的地方**：引擎的 `FbxLoader`（唯一的入口）；遊戲的 `CharacterRig.cpp:74-90` 與 `ClientWorld.cpp:3194`、`:3612`；工具的 `asset_builder/src/Loaders.cpp:70-83` 與 `model_viewer/src/Files.cpp:60`。它們都不自己轉方向，所以程式不必改，顯示的方向會跟著變。
- **測試與文件**：`FbxLoaderTests.cpp:378` 的 `Tag` 和其他寫死座標的案例要改期望值；`PipelineWorldTests.cpp`、`TimelineModelTests.cpp`、`asset_builder` 也用同一個 `skinned_bar.fbx`，要跑過才知道。`skinned_bar.fbx` 本身不變。文件是 `model.zh-Hant.md` 第 93 行與 `FbxLoader.hpp` 的註解。
- **繞向、法線圖怎麼守**：已有的測試照跑（`FbxLoaderTests.cpp:679`、`:686` 看繞向，`:697` 看法線圖的上下），期望值不必改。左右手看骨頭 `hand_r` 是不是在角色的右邊。
- **契約的版本**：`model.zh-Hant.md` 第 104 行寫「改變已收內容的意思，用新的 `format` 名登記另一個 loader」。照字面**適用**。但照做會留下兩個 loader，而且資產表每一項都得多寫一個 `format`。這條規則保護的是已經出貨、換不掉的內容；現在所有 FBX 都在這個 repo、會同一次換掉。所以版本加一、不加新的 `format` 名，並把這次例外寫進那一節，條件寫明：「全部內容都在同一個 repo、同一次合併換掉」才適用。使用者 2026-12-31 定案：「不取新的 format 名」。契約的文字在 PR 3 一起改。

## 6. 驗收方法

```bash
python3 docs/architecture/target/v2/scripts/asset_number_audit.py check <新檔的資料夾>
```

新檔照 `assets/object_fps_pvp/` 底下的相對路徑擺。需要 C 編譯器與建置時抓下來的 ufbx 原始碼（或用 `--ufbx` 指定），不需要 Python 套件。

| 檢查 | 容許 |
|---|---|
| 單位 1 m、每個節點縮放 1（讀進來的和檔案裡寫的都看） | 1e-4 |
| 節點名稱、父子、骨頭順序、材質、片段名稱與段數 | 相同 |
| 一個檔有多段動作時 | 每一段都對回來源，不能只看第一段。來源是原始的動作檔；只和「遊戲現在的檔」相同，不代表那個檔本身是對的 |
| 玩家高 1.8 m、最低點 0；掛點的位置／方向 | 1 mm／0.1 度 |
| 每個頂點、每根骨頭的 rest 位置，和「舊檔照規定縮放、旋轉後」比 | 0.1 mm、0.05 度 |
| 動作每 1/60 秒、每根骨頭的世界位置，比法同上 | 0.1 mm、0.05 度 |
| 三個共用動作檔：每 1/60 秒，以及兩格之間 | 0.05 mm、0.01 度（和 `AnimationBaselineTests` 同樣嚴；那個測試的 552 個取樣有 167 個落在兩格之間） |
| 骨頭權重、貼圖座標、法線 | 0.002、1e-4、1 度 |
| 多的網格、動作、內嵌貼圖、本機路徑 | 0 筆 |

三個動作檔比的是「遊戲現在畫出來的」每根骨頭，不是舊檔。

命中另外跑 `hits <新檔的資料夾>`：倍率由骨盆高度算，18 個形狀最多差 0.1 mm。現況的數字用 `summary` 和 `numbers` 重算。

**模型、動作、貼圖分開**（使用者 2026-12-31：「把模型的貼圖、動畫、模型都拆開」）：模型檔有動作、動作檔有網格、任何檔有內嵌貼圖，都不通過。`check` 會一起查；別的資料夾（例如怪物）用 `apart <資料夾>`。放在 `animations` 資料夾的算動作檔，其他算模型檔。這只在交付素材時查，遊戲執行時不查。

- 交付的 24 個檔與怪物整理版的 116 個檔都通過。
- master 現有的 `UAL1_Standard`、`UAL2_Standard` 各混了 1 個網格，這一批會換掉。
- `prove` 做六個小檔來試：三個故意混放的都抓到，三個分開的都沒有誤報。

**驗收程式自己的檢查**：拿現有檔案和自己比，位置差是 0.0 mm；拿沒改過的檔當成交件，縮放、方向、掛點、本機路徑都會被指出來。烘好的動作用做出來的假檔試：正確的通過，骨盆偏 1 mm、手轉 1 度都會被抓到。工作單給第一人稱的搬移矩陣，和遊戲現在擺出來的位置差 0.0004 mm 以內。

**驗收結果（2026-12-31）**：24 個檔的大小、方向、動作全部通過。**之後 `Nailer_TPS.fbx` 改回待驗**：掛點 `grip` 和工作單相同，但工作單的位置不對，食指從扳機上段掉到最下端。`Patchwood_AK_TPS.fbx` 的食指在扳機上，但手的位置和舊版差 81 mm，等使用者看過前後近照。見 `weapon-hold-spec.zh-Hant.md` 第 4、6 節。

**之後換過的三個檔（2026-12-31，都重驗過，下表是新的）**：

- `Player_V20.fbx`：加了 `weapon_l`；手腕的皮膚和手套分成兩片，頂點 1767 → 1799。使用者已同意。`check` 會把這兩點報成 NG，是刻意改的，不是錯。
- `Patchwood_AK_TPS.fbx`：`grip` 改成 (0, 0, −0.055)，加了 `grip_l`。使用者已同意。
- `Nailer_TPS.fbx`：`grip` 改成 (0.0072, 0.0934, 0.1387)，位置和遊戲現在相同，只把歪的 3.1 度轉正。新的手槍動作到了要再量一次。

三個 PR 的分支 `712b19c5f` 裡的 24 個檔已逐一取出核對：和下表相同，模型、動作、貼圖分開，沒有本機路徑與帳號名稱。

- 兩把第三人稱槍、第一人稱 18 個檔：骨頭與頂點差 0.001 mm 以內。
- `Player_V20`：高 1.8 m、最低點 0，頂點差 0.0006 mm，`weapon_r` 差 0。
- 三個共用動作檔：最多差 0.003 mm、0.0006 度（`UAL1` 的 `Death01`）。倍率是 1，18 個命中形狀最多差 0.006 mm。
- `hitbox.json` 換算後要寫 5 位小數：最多差 0.006 mm。寫 4 位會差到 0.064 mm，超過 `AnimationBaselineTests` 的容許。

通過的就是下面這 24 個檔（放在同一個資料夾重跑 `check`，除了上面說明的 `Player_V20` 兩點，全部 OK）。雜湊不同就不是驗過的檔，要重驗。正面是 Blender 的 −Y（第 5 節）。

| 檔（`assets/object_fps_pvp/` 之下） | sha256 前 12 碼 |
|---|---|
| `animations/ual_mannequin/UAL1_Standard.fbx` | `6c6cf32ebfda` |
| `animations/ual_mannequin/UAL2_Standard.fbx` | `912ae7995b82` |
| `characters/player/animations/boxing_guard.fbx` | `eafeb84f55ef` |
| `characters/player/arms/models/Arms.fbx` | `38df6c5093ae` |
| `characters/player/arms/models/Punch_Arms_FPS.fbx` | `f68b0c4e7136` |
| `characters/player/models/Player_V20.fbx` | `6fc6481c4f75` |
| `weapons/fists/viewmodel/animations/Punch_Attack_Left.fbx` | `3688b9e13d28` |
| `weapons/fists/viewmodel/animations/Punch_Attack_Right.fbx` | `84d406d44b64` |
| `weapons/fists/viewmodel/animations/Punch_Idle.fbx` | `bc67d29a1a20` |
| `weapons/nailer_v2/viewmodel/animations/Nailer_FPS_Draw.fbx` | `eb22f7ca4f67` |
| `weapons/nailer_v2/viewmodel/animations/Nailer_FPS_Hide.fbx` | `affc2ac9aef3` |
| `weapons/nailer_v2/viewmodel/animations/Nailer_FPS_Idle.fbx` | `2567072fb42f` |
| `weapons/nailer_v2/viewmodel/animations/Nailer_FPS_Reload.fbx` | `71d572c10a99` |
| `weapons/nailer_v2/viewmodel/animations/Nailer_FPS_Shoot.fbx` | `ad8ac0258949` |
| `weapons/nailer_v2/viewmodel/models/Nailer_FPS.fbx` | `427edd294803` |
| `weapons/nailer_v2/world/models/Nailer_TPS.fbx` | `7ca16a3c20d0` |
| `weapons/patchwood_ak/viewmodel/animations/Patchwood_AK_Charge.fbx` | `89cd0a6491d6` |
| `weapons/patchwood_ak/viewmodel/animations/Patchwood_AK_Draw.fbx` | `600f55d2e53d` |
| `weapons/patchwood_ak/viewmodel/animations/Patchwood_AK_Hide.fbx` | `cc02a567dbf8` |
| `weapons/patchwood_ak/viewmodel/animations/Patchwood_AK_Idle.fbx` | `56c1fdd91083` |
| `weapons/patchwood_ak/viewmodel/animations/Patchwood_AK_Reload.fbx` | `47114ace3a04` |
| `weapons/patchwood_ak/viewmodel/animations/Patchwood_AK_Shoot.fbx` | `a85d6fc20705` |
| `weapons/patchwood_ak/viewmodel/models/Patchwood_AK_FPS.fbx` | `609729f6326a` |
| `weapons/patchwood_ak/world/models/Patchwood_AK_TPS.fbx` | `75dead9614e0` |

**它看不到的**：握得好不好看、臉有沒有跑掉。這要看產線卡附的前後對照圖，再進遊戲看。

握把改對準掌心之後，槍在手上的位置**會看得出不同**（當時只寫在這裡，沒有拿近照問使用者，是漏掉的一步）：AK 往右 4.9、往上 4.3、往前 4.9 cm；Nailer 往左 0.5、往上 2.6、往前 1.0 cm。

- **手指穿進槍身**：瞄準姿勢下，右手 217 個頂點有幾個在槍裡面——AK 從 70 個降到 25 個，Nailer 從 23 個變 30 個。`weapon_r` 原本照掌心的幾何中心放，Nailer 會變 64 個；兩把槍一起找過位置後，往右 2 cm、往後 1 cm 對兩把都好。
- **握槍的最後做法**：使用者 2026-12-31 看過新步槍動作的圖後定案，AK 照示意圖做：槍口由動作檔的 `weapon_r` 轉正，左手由遊戲移到槍上的 `grip_l`。釘槍的上半身用舊手槍動作，左手照動作包著右手（暫定），槍的 `grip` 會改。規格在 `weapon-hold-spec.zh-Hant.md`，放在「玩家換成新動作」那一批；上面其他 23 個檔不變。
- **子彈的起點不變**：射擊從眼睛沿視線出發（`PvpWorld.cpp:848` 起），不看槍的位置。槍口火光與彈道現在都沒有；以後要做時用槍上的 `muzzle`。

**怪物的貼圖改規則（2026-12-31，怪物模型卡提出，審核卡查過依據）**：下面驗過的灰色巨口怪、枯木長臂怪引用 4 張 JPG，遊戲讀不到，**這兩個模型檔已重出、重驗通過**（見下面「換貼圖與浮靈」），動作檔的雜湊仍然有效。侍雛是 PNG，符合新規則。`monster` 現在會查貼圖，`prove` 用故意做錯的例子試過。之前的驗收沒有查遊戲讀不讀得到這種格式，是漏掉的。

**三隻怪物**（2026-12-31）：身高由使用者定，量綁定姿勢；50 個檔的數字都符合規格。動作 2026-12-31 經使用者同意推到私人 repo；模型與貼圖還沒進公開 repo，要先問使用者。用哪幾段動作、動起來好不好看，由使用者看過再定（`pvp-monster-model-declaration.zh-Hant.md` 第 3.9 節）。

| 怪物 | 身高 | 動作 |
|---|---|---|
| 枯木長臂怪 `long_armed_husk` | 4 m | 6 |
| 灰色巨口怪 `ashen_maw` | 2 m | 20 |
| 侍雛 `doll_attendant` | 1 m | 21 |

- 驗法：`monster <交件資料夾> <怪物> <身高> --old <來源資料夾>`，和來源放大、轉 180 度之後逐頂點、逐骨頭、逐格比，差 0.1 mm 以內。
- 只有灰色巨口怪的兩段跳躍攻擊拿掉往前的位移，由遊戲在 0.583～1.500 秒之間均勻地移動：`mutant_jump_attack` 往前 1.762 m、往左 0.147 m；`jump_attack` 往前 2.314 m、往左 0.139 m。不拿掉的話，播完會瞬間退回原處。倒下與出去再回來的動作都保留原樣。
- 檔案的正面照新的讀檔方向，PR 3 之前載入會背對。

**換貼圖與浮靈**（2026-12-31，`order-16-hooded-wraith`、`order-17-monster-textures`；離線檢查，還沒用 Engine 載入；模型與貼圖還沒進公開 repo）

- 兜帽浮靈 `hooded_wraith`，身高 1.5 m：模型 `5a4bbbae1273` 與 56 段動作全部通過，包括先進遊戲的 7 段。
- 灰色巨口怪 `b76bb0fda051`、枯木長臂怪 `7c0b5c8315ae`：只換貼圖，幾何、權重、UV 和來源相同，通過。
- 三隻各只引用一張 8-bit RGB 的底色 PNG（浮靈、巨口 1024×1024，枯木 2048×2048），沒有本機路徑或帳號名稱。整體顏色和 4096 原圖相同，接縫沒有滲色。
- 並排比較：浮靈、巨口連臉部近看都看不出差別；枯木全身看不出，頭部近看（0.72 m 寬佔 500 pixel）細紋變糊。怪物模型卡因此決定枯木改用 2048（`order-18-husk-texture`，`795727facf9d`），重驗通過：頭部近看和 4096 幾乎相同，模型檔不變。

## 7. 別家怎麼做

| 題目 | 做法 | 出處 |
|---|---|---|
| 單位 | 讀檔時由檔案的單位換算成引擎的單位 | Unity 的 Convert Units（[Model 分頁](https://docs.unity3d.com/Manual/FBXImporter-Model.html)）；Unreal 的 Convert Scene Unit（[FbxAssetImportData](https://docs.unrealengine.com/5.1/en-US/PythonAPI/class/FbxAssetImportData.html)）；Godot `modules/fbx/fbx_document.cpp:2027-2029` |
| 補救的縮放 | 有，但是**匯入設定**，不在玩法資料裡，也不在執行時乘 | Unity 的 Scale Factor；Godot 的 `root_scale`，`editor/import/3d/resource_importer_scene.cpp:2705-2706` |
| 正面 | 引擎定一個方向，讀檔時轉過去 | Godot `doc/classes/Vector3.xml:473`（`MODEL_FRONT` 是 +Z）；Bevy `crates/bevy_gltf/src/convert_coordinates.rs:33-60`；Unreal 的 Force Front XAxis（同上） |
| 拿東西的位置 | 骨架上的具名掛點 | Unreal 的 [Skeletal Mesh Sockets](https://dev.epicgames.com/documentation/en-us/unreal-engine/skeletal-mesh-sockets-in-unreal-engine)；Source 的 attachment，`src/public/studio.h:511-518` |
| 不同身高共用動作 | 位移乘上骨盆高度的比例，自動算 | Godot 的 `motion_scale`，`editor/import/3d/post_import_plugin_skeleton_rest_fixer.cpp:454-463`、`scene/3d/retarget_modifier_3d.cpp:351-360` |
| 命中形狀 | 跟著模型走；可以由骨架自動產生，再手調 | Source `studio.h:1686-1693`、`:2024`（`AUTOGENERATED_HITBOX`）；Godot 由骨頭長度產生膠囊，`editor/scene/3d/skeleton_3d_editor_plugin.cpp:586-683` |
| 第一人稱 | 模型原點放在眼睛 | Source SDK 2013 `src/game/shared/baseviewmodel_shared.cpp:391`（從 `eyePosition` 開始，再加晃動） |

共同點：**換算在讀檔時做一次，掛點放在模型上，玩法資料裡沒有補模型用的數字。** 這份規格取的就是這一點。

## 8. 之後

- **這一批**（產線卡出檔、有模型的怪物卡改遊戲）：第 3 節 (a) 全部，加上 (b) 標「做」的兩項。工作單 1 是兩把槍與第一人稱，工作單 2 是玩家與共用動作，怪物在其後。
- **另外排**：`native_speed` 與 `aim` 改由動作算（值幾乎不變，為的是導入時不必猜）；地上的物品改畫模型，並拿掉 `ground.size`；三把武器共用一份視野預設；`nav_bodies.json` 讀 `body`。
- **驗收程式的讀檔方向**：`asset_audit_dump.c` 現在照引擎改之前的方向讀。PR 3 合併後，要把 `FRONT_AHEAD` 那組設定改成預設，比對用的方向也一起改。
- **UAL2 要不要留**：沒有東西引用它。刪或留由使用者定，這次照留並一起轉。

## 9. 沒有確認的

- Unreal 的 Physics Asset 在匯入時自動產生膠囊、Unity 的 Ragdoll Wizard、Unreal 第一人稱手臂的原點：沒查到官方出處，沒有拿來當依據。
- 怪物素材只量了 2 個；另外 2 個沒有腳趾骨，朝向要用眼睛看。動作檔沒有量。
- 引擎改讀檔方向之後的實際結果：只用小程式試過，沒有建置引擎。
