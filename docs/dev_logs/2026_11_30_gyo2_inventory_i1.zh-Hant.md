<!-- batch: 2026_11_30_gyo2_inventory_i1 -->
# 2026-11-30 I1 武器實體掛在玩家的裝備欄（`v8-arch-gyo2-inventory-i1`）

Owner：任務卡（原 W1 卡）。分支 `claude/infallible-mayer-554ad2`（PR #390，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[inventory-i1-declaration.zh-Hant.md](../architecture/target/v2/inventory-i1-declaration.zh-Hant.md)、[inventory-integration-declaration.zh-Hant.md](../architecture/target/v2/inventory-integration-declaration.zh-Hant.md)。

## 前提（使用者的決定，經主會話轉達）

1. 「#390 照推薦，核准」（HANDOFF `v8-arch-gyo2-inventory-i1-approved`，head `9481047b`）。
2. 修訂 10（`weapon.json` 兩層）：「OK沒問題。」（`v8-arch-gyo2-inventory-i1-two-layer-confirmed`，head `bcab3b9c`）。
3. 開工條件：#387、#393 合併（#393 merge commit `d4faaa33`）。開工時 `git merge origin/gyo2`（`de854432`，README 的衝突兩邊都留）。
4. 算力分工（主會話）：建置、測試、突變在 Linux 主機（gcc-14，preset `ci-linux`）；Mac 只跑 Metal。
5. 實作中問主會話的兩題（`v8-arch-gyo2-inventory-i1-impl-q1-q2`，使用者「照建議」）：Q1 權威模組的 `Component<T>` 認得關係來源、`ItemIn` 進權威 digest；Q2 `WeaponTiming` 公開。
6. I2 卡與存檔批卡讀 I1 實作時發現兩個缺口（主會話 2026-12-01 轉來）：(1) 斷線刪玩家後物品成為孤兒——使用者定 I1 不修、由斷線保留座位那一批（#406，`v8-arch-gyo2-disconnect-keep-seat`）修（`v8-arch-gyo2-i1-gap1-deferred`）；(2) 進場清單用完沒拿掉——I1 修。B1 的「三批接著合」解除（`v8-arch-gyo2-i1-b-lifted`）：I1 合併後 #384 可以先合。

## 做了什麼

- **資料**：`weapons/weapons.json`、`weapons/nailer_v2/weapon.json`（`rules` 兩層：共同的 4 個數值＋`body_action`，選填的 `rules.magazine`）；`items/items.json`、`items/nailer_v2/item.json`、`items/nail_ammo/item.json`；`rules/death_rules.json`；`characters/player/character.json` version 3（`equipment_slots` 6 格、`health`）；兩個模式加 `death`；catalog 加 6 列。
- **sim**：`WeaponRules`（`ParseWeaponList`、`ParseWeapon`）、`ItemDefinition`（`ParseItemList`、`ParseItem`、`EquipmentSlot`）、`DeathRules`、`CharacterStats`；`CombatRules` 結構拿掉（H1），`ShotDamage` 改成讀武器與被打的人的值，另有不分部位的版本（靶子）。
- **world**：`Item`、`Magazine`、`WeaponTiming`、`Stack`、`ItemIn`（關係）、`HeldItems`、`ActiveItem`；`PlayerCombat` 拿掉 `ammo`、`nextShotTick`、`reloadEndTick`（Codec 3）。`FinalWeaponRules`／`FinalCharacterStats`（現在原樣回傳）。讀「持有的武器」與「餵這把槍的疊」各只有一份實作（`src/world/Wielding.hpp`，System 的 Query 與 World 共用）。進場：`PlanCarried`（純函式）→ `TakeCarried`（用一次就拿掉）→ `MakeCarried`（遊戲與測試共用的同一個對應）。`UseWeapons` 分成結束換彈、開始換彈、開火；`RemoveEmptyStacks`（只在權威端）；`Die` 連同取消換彈。`ShowPlayers` 一律放 `PeerVisibility`（開打後 `everything` 加私人資料）。`rulesDigest` 標籤 `rules/3`、`characterDigest` 標籤 `character/3`。
- **Engine（權威模組）**：`AuthorityEntry::Component<T>` 遇到關係來源改用 Kernel 的 `Registrar::Relationship<T>()` 登記、不帶輸入紀錄；目標側編譯期拒絕；關係來源設成輸入是程式錯誤（`GYO_ASSERT`）。權威頁 DI-A 11 補兩句、第 4 節限界改寫。
- **Client**：第一人稱與第三人稱照每把武器的 `weapon.json` 讀（拿掉 `kViewmodelWeapon`）；`HeldView`（Sim World 用最終值算好，Frame World 不讀規則表）；viewmodel 的相機投影跟著持有的武器；HUD「彈匣 / 容量　予備 N」，空手或沒有彈匣時不顯示。
- **文件**：`docs/object_fps_pvp/assets.zh-Hant.md`、`assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md`、`mode-config-declaration.zh-Hant.md:181`／`:265`／`:267`、兩份宣告的修訂 10、11 與實作時的定案。

## 和宣告不同的地方（實作時的判斷）

- `WeaponRules::shotRange` 維持 `float`（現在的型別；宣告的程式片段寫 `double`）。
- `CarriedAtEntry` 同時放清單與拒收的紀錄（`refused`），沒有另立 `EntryRefusals`：`SeatPlayers` 的參數已到 Kernel 的上限 16。
- `WorldOptions::carried` 是清單的入口（Match 與 Local；存檔批填）。
- 靶子的傷害改成不分部位（第 6.1 節的判定改動）。
- 進場時的生命與清單的 `rounds` 檢查用角色與武器的基礎值（玩家還沒有物品）。

## 核心 PvP 結果不變的證明（宣告第 6 節）

- **第 0 步**（`4af8a11f`，單獨一個 commit）：`CorePvpScript` 多印 `res` 行（每個玩家依 `userId`：身體、生命、拿著的那把的彈匣與時序、`ShotRecord`／`HitRecord`（編號換成 `userId`）、累計裝進彈匣的發數）。Client 只印自己玩家的武器行。
- **基準的累計裝彈數**：最多 12 發（每個玩家），不超過 240，停止條件 1 沒有觸發。
- **比對**（Linux 主機，gcc-14，同一台機器）：`res` 行與 coverage 行 **14003 行逐位元組相同**；子彈守恆（「240 − 身上的備彈總數」＝「累計裝進彈匣的發數」）在權威端（lone、fall、land、net m、local）**1960 行全部成立**。證據：主 checkout `build/evidence/gyo2-inventory-i1/`（`step0-base.txt`、`head1.txt`、`ab_res.py`）。
- **在哪跑**：宣告寫 macOS；照主會話的算力分工改在 Linux 主機跑（浮點只在同一台比，兩邊都在 Linux）。
- **probe**：base（`4af8a11f` 的 `CombatRules{}`）與 head（`LoadGameContent` 的武器表第 1 把、角色的 `health`、每個模式的 `death`）的 11 個值逐位元相同（`%a`）。證據：`probe-base.txt`、`probe-head.txt`、`probe_*.cpp`。
- **允許不同的**：每一幀的權威 digest（組成變了）、實體編號、`--report` 的 protocol hash 與 `DatasetReport`、`rulesDigest`／`characterDigest` 的值（照宣告第 6 節）。

- **重跑**：Q1／Q2 之後（`head2.txt`）與審查的修正之後（`head3.txt`）各重跑一次，都是 14003 行相同、守恆 1960 行成立。

## 改了判定的地方（宣告第 6.1、6.2 節；檢證者 Opus／high）

| 項目 | 改了什麼 | 守著的性質、由誰守 |
|---|---|---|
| 核心 PvP 的受入判定 | 「每一幀權威 digest 逐位元相同」→「結果逐步相同」 | `-inventory-u3` (a)；`res` 行與 coverage 逐位元、子彈守恆 |
| 網路一案「兩個 Client 都看得到一號的彈藥」 | 二號 Client 看得到一號的槍、看不到 `Magazine` | 宣告 3.3（`Magazine` 私人）；`[pvp-item-private]` |
| 模式檔的測試 | `rules` 多寫 `death`（必填） | G1；`ModeTests` 的拒收清單多一案「no death rules」 |
| `TargetTests` 的 `BodyHit`、`DamageTargets` | 靶子受「不分部位」的傷害 | F；值不變；`[pvp-damage-partless]` 單元測試 |
| `weapon.json` 少了彈匣或 `world`（相對已核准稿） | 放寬：合法 | 出貨內容的斷言（容量 12、`world` 路徑）與 A/B |
| `body_action`、`CarriedItem.rounds` 給沒有彈匣的武器 | 收緊 | 各一案 |
| 刪除或合併的測試 | 沒有 | — |

## 測試

- 新：logic 8 案（武器表、武器、物品表、物品、死亡規則）、world 22 案（出貨內容、讀檔拒收、角色 digest、入場的計畫與拒收、空手、第二把武器、沒有彈匣的武器、換彈的扣法與順序、清單只用一次、持有的武器照格找、重生、最終值、死亡取消換彈、複製三案）、權威模組 1 案（關係來源）。
- 既有測試：只改讀的位置（`Magazine`、`ShippedContent()` 的值）與上表的判定。

## 突變（D184）

- 第一輪（`b1c9d8a7`，選 110 條：新的、find 在改動範圍、殺它的測試被改到）：object_fps_pvp 108 條中 102 條殺掉，4 條 `wrong_failure`、2 條存活；權威 2/2。
  - `wrong_failure`：`pvp-weapon-milli-points-unchecked`、`pvp-weapon-capacity-least-unchecked` 的 expect 改成拒收清單的標籤；`pvp-item-weapon-not-in-table`、`pvp-item-not-following` 見第二輪。
  - 存活：`pvp-held-not-active-slot`（原指的測試裡槍本來就排第一）→ 補測試 `world: the weapon a player uses is the one in its ActiveItem's slot…`；`pvp-rules-digest-no-magazine-presence` 拿掉（彈匣不在時欄位本來就不寫，「有沒有」那一個位元組只是讓兩種編碼分開，殺不掉）。
  - 舊的 `pvp-rules-digest-no-combat` 改成角色 digest 的腿部倍率（`pvp-character-digest-no-leg-permille`）。
- 殺不掉、由設計審查看的：讀的地方繞過最終值函式（現在原樣回傳）；`rulesDigest` 不收 `body_action`（只有一個值，揮拳批加 `punch` 時補）；傷害讀開槍的人的部位倍率（只有一種角色，單元層由 `[pvp-damage-target-permille]` 守）。

## 設計審查與純粹的 Code Review

- 設計審查（Opus／high，唯讀）、純粹的 Code Review（Fable／high，`pure-code-reviewer`，只給 git 範圍）。
- 採用：孤兒物品（I1 不修，見前提 6）；清單用一次；讀持有武器合一（判武器一律經 `FinalWeaponRules`）；物品生成合一（`MakeCarried`）；`UseWeapons` 拆步驟、子彈只在按 R 時才找；死亡連同取消換彈；進場只算一次計畫；Client 的 `HeldView` 帶最終值、Frame World 不讀規則表；靶子的不分部位傷害（判定改動寫進 6.1）；權威模組對關係來源的輸入設 `GYO_ASSERT`、DI-A 11 補句；Components 的過時註解。
- 記下、不在本批：最終值的接縫只做一半（進場用基礎值，修正值批再收）；`StatView` 每次建 `std::function`；Client 重新解析武器表、四個陣列靠同序（多把武器的 #384）；格號沒有型別（1 起算、0＝空手）；拒收原因是自由文字；權威紀錄名與 Kernel 名來源不同（DI-A 11 已寫明）；`presentation.json` 的 `weapon.character_asset_id` 沒人讀了（#384 換 `sockets` 時處理）；解析輔助重複、`4'294'967'295` 寫死；空手時 viewmodel 投影停在上一把；`PvpWorld.cpp`、`ClientWorld.cpp` 太大；測試的 `AddPlayer` 三份、`Session` 參數過多。
- Client 端的測試缺口：使用者定「測試保護機制，不保護功能；機制分 Engine／Module／遊戲層，各層只測自己的」（`v8-arch-gyo2-i1-client-test-gaps`，選 A）。只補遊戲層的兩項：照格號找（Match 端已有的兩案就是，`UseWeapons` 兩端同一份）、Client 預測的空疊留到 Match 刪除（新一案＋突變 `pvp-client-removes-stack`，Mac 上跑 4/4 殺掉）。分類表在宣告第 7.1 節。

## 突變第二輪（審查的修正之後，照 D184 對 `b1c9d8a7` 之後的改動選）

- 選法：find 落在之後改到的行、殺它的測試被改到、第一輪沒殺掉的；加兩條新的（`pvp-entry-list-kept`、`pvp-partless-damage-uncapped`）與 `Targets.cpp` 的 7 條（`BodyHit` 改了）。find 被重構改到的 6 條（`pvp-fall-no-death`、`pvp-reload-*` 四條、`pvp-no-magazine-no-fire`）與權威的 `au-component-input-no-history` 改寫 find。
- 結果：object_fps_pvp 22 條中 20 條殺掉；2 條 `wrong_failure` 查明：`pvp-item-weapon-not-in-table` 是測試的訊息把 `const char*` 標籤印成「1」（改成 `std::string`），`pvp-item-not-following` 是被「開打前看得到自己的物品」先抓到（expect 改成那個標籤）；重跑 3/3 殺掉。權威 1/1。

## 改判定的檢證（檢證者 Opus／high，2026-12-01）

照 §14.4 的 1～5 逐項用實際資料確認（範圍 `de854432..b189d52e`）：核心 PvP 的受入判定、二號 Client 看不到對手的彈匣、模式檔多寫 `death`、靶子不分部位、`weapon.json` 的放寬與收緊、其他既有測試只移動期望值、沒有刪測試——**全部成立，沒有未宣告、也沒有不受保護的放寬**。檢證者自己跑了 `ab_res.py`（`head1`、`head3` 都相同）、在 Linux 重跑核心腳本（和 `head3.txt` 逐位元組相同）、確認第 0 步 `4af8a11f` 只改了腳本。

檢證者指出的低嚴重度幾點與處置：
- `ab_res.py` 沒有比 input 行 → 加上（去掉實體編號比；實體編號因物品佔編號而移動，已宣告）：res＋input＋coverage **16869 行逐位元相同**。
- 宣告第 6.2 節要的「拿掉 Nailer 的 `magazine` 要紅」沒有證據 → 在 Linux 實跑：讀檔測試 `PvP weapons: the shipped…`（`InventoryRulesTests.cpp:106` FATAL）、`world: the shipped content…`（`[pvp-shipped-magazine]`）都紅，核心腳本以「the loadout is refused」結束（exit 2）；跑完還原。
- A/B 不再逐步比 Client 看到的對手 `WeaponTiming`（舊的 digest 每幀都比）：只有 `InventoryTests` 一案 `[pvp-item-timing-public]`；記下。
- `DamageTargets` 用開槍那一把的武器，目前只有一把武器、測不出來；記下（換槍 #384 有第二把時補）。
- 測試的 `BuildMatch`／`Session` 預設給 1～8 號使用者裝備，出貨的遊戲是空手（宣告 3.4 已寫），A/B 只涵蓋有裝備的情形；記下。

## 最後的檢驗

- Linux（gcc-14，preset `ci-linux`）：cpu＋shader 273/273 通過；警告閘門新增 0。
- 本機才跑的（network 等）：object_fps_pvp 的 world、client 1～4 通過；go、main（要 GPU 與視窗）、match_process、gateway_client 因環境（沒有 Go、沒有顯示裝置、缺 Go 建的服務）失敗，和本批無關，沒有跑成。
- macOS（x86_64，preset `test`，Metal）：`object_fps_pvp.main`、`object_fps_pvp.main_connect`（gpu 標籤）通過（2026-12-01，head `b189d52e`）。
- L1 第一次（run `46487544117`，head `b189d52e`）：windows-x64 在 `PvpWorld.cpp` 編譯失敗，MSVC C1128（obj 的 section 數超過上限：這批的 System 與模板讓它變多）→ world 函式庫在 MSVC 加 `/bigobj`（和 `tests/object_fps_pvp` 的 world 測試、`boot_logo` 同一個寫法）。Client 函式庫沒有報錯，不加。
- 三平台 L1 見 PR。
