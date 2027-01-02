# 模型 Module（`engine/modules/model`）

更新：2026-11-24（`v8-arch-gyo2-model`：新建；照使用者 2026-11-23 的兩個決定——model 現在就開、做成不依賴 render／GPU／SDL 的函式庫（HANDOFF `v8-arch-gyo2-model-now`），骨骼動畫第 1 層放 model、第 2 層先不做、第 3 層歸 render（HANDOFF `v8-arch-gyo2-skeletal-animation-layers`）；ufbx 走 Module 這一側（`v8-arch-gyo2-sdl-q2-ufbx-stb-module`）。需求來源：PvP 移植盤點 `games/object_fps_pvp/docs/porting-inventory.zh-Hant.md` 第 4 節。新 AGENTS（#296）下不另寫事前宣告；卡片自己判的取捨在第 6 節，**最終文字在合併前核准時定稿**）。

2026-11-24 修訂 1（合併後的設計審查，`build/evidence/v8-arch-gyo2-model/design-review.md`）：skin 的共用資料移到 `ModelData::skins`（M-13）；retarget 的參考姿勢可由呼叫者給（M-6）；ufbx 的記憶體上限跟著檔案大小上限（M-14）；材質在 FBX 值是空的時退回 PBR（M-15）；拿掉 adapter 自己的一套錯誤碼。貼圖照 asset 宣告的使用者決定 11 改成宣告 reference、加 `textures` 設定（M-16；主會話 2026-11-24 判 (a)：改回已核准的決定，不是推翻）。

2026-12-31（`v8-arch-gyo2-asset-real-size`）：FBX 的正面（Blender 的 −Y）讀進來朝 +Z，格式版本 3（第 3 節）。根據：使用者 2026-12-31「模型正面就改引擎的讀檔方向」；[宣告](asset-real-size-declaration.zh-Hant.md)。

2026-12-28（`v8-arch-gyo2-fbx-winding`）：FBX 的三角形照檔案的繞向讀，和 render 的正面一致（第 3 節「三角形的繞向」、MD-6）。

2026-11-30（`v8-arch-gyo2-render-b4`）：網格加 `tangents` 與 `GenerateTangents`（MikkTSpace）；FBX loader 在有 uv 時產生 tangent；MikkTSpace 是第二個外部組件，只在 `src/adapters/mikktspace/`（第 2 節、3 節的網格、MD-1、MD-2、MD-5、MD-6）。照[渲染管線宣告](render-pipeline-declaration.zh-Hant.md)第 19 節（使用者定 Q-B4-3＝A：參考實作；卡片判「tangent 一律 MikkTSpace 產生、不讀檔案的」）。

2026-11-28（`v8-arch-gyo2-model-pose-ops`）：照研究 #363 的 D3（HANDOFF `v8-arch-gyo2-anim-layers-decisions`），第 1 層補逐節點權重的 `Blend`、`ApplyAdditive`、`CrossedEvents`（4.2、4.6 節、MD-3、MD-7）；事前宣告與卡片自判的 K-1～K-16 在 [`model-pose-ik-declaration.zh-Hant.md`](model-pose-ik-declaration.zh-Hant.md)，U1 (A) 是使用者 2026-11-28 定的。同日（`v8-arch-gyo2-model-two-bone-ik`）：照 D2、D5 (b) 加 two-bone IK 的純函式 `SolveTwoBoneIK`（4.7 節、MD-8），U2 (a) 是使用者 2026-11-28 定的。

## 一個例子

一個 PvP 的 Match（伺服器，沒有視窗）開局：catalog 裡兩個 `type` 為 `model` 的項目——身體（`settings: {"meshes": false}`，只要骨架）與片段來源（同樣不要網格）。Match 經 asset 請求 `Handle<ModelData>`；worker 讀檔、`FbxLoader` 經 ufbx 解成 `ModelData`。遊戲用 `BindByName` 把片段來源的骨頭對上身體的骨頭、拿掉不要的、以 `Retarget` 把要用的片段搬到身體上（載入時一次）。之後每個 tick，遊戲自己算片段時刻與權重，`SampleClip` 取兩個姿勢、`Blend` 混合、`ComputeModelSpace` 得到每根骨頭在模型空間的矩陣，再把命中判定用的形狀擺上去。Client 用同一份資料畫角色：網格與蒙皮資料交給 render（R2b）；loader 把材質的貼圖宣告成依賴，store 照 catalog 把它載成 `image`，材質的 `baseColorImage` 帶著它的 id。Match 沒有登記 image 的 loader，依賴就略過、不去載貼圖。整個 model 不需要 SDL、GPU 或 World。

## 1. 位置與依賴

```text
GYO::Base、GYO::Math ◄── GYO::Model ──► GYO::Asset（loader 介面）、GYO::Image（貼圖引用的型別）
                            │  └─(私有)─► GYO::Json（settings）
                            └─(私有)─► gyo_ufbx（只在 src/adapters/ufbx/）
```

- 函式庫（`library_only`、`default=no`），沒有 `ModelModule`、不進 World：連結恰好是 `GYO::Base`、`GYO::Math`、`GYO::Asset`、`GYO::Image`、`GYO::Json`、`gyo_ufbx`（MD-5）。依賴 image 只為了材質引用貼圖的型別 `ImageData`（image 不含 SDL，Match 照樣能用；照 Bevy，`bevy_gltf` 依賴 `bevy_image`）。不認得 SDL、渲染、GPU、World、產品。
- 數學型別用 core 的 `GYO::Math`（`Vec3`、`Quaternion`、`Matrix4`），不依賴 transform Module（它連 Kernel、是 World 的登記單位）；姿勢用自己的 `LocalTransform`（和 transform 的 `Transform` 同一組欄位，沒有 hash 與回滾的語意）。
- loader（`FbxLoader`）由產品登記：在 `Configure` 經 `AssetLoaderRegistry::Register<FbxLoader>()`，同 image 的 `PngLoader`、audio 的 `WavLoader`。
- 一個 Module、不拆 `mesh`／`animation`：使用者定了第 1 層放 model 函式庫（`-skeletal-animation-layers`）。Bevy 拆成 `bevy_mesh`、`bevy_animation`、`bevy_gltf` 是因為網格與動畫各自是 ECS 的元件與系統（`bevy_mesh/src/skinning.rs:16` 的 `SkinnedMesh` 是 Component、`bevy_animation/src/lib.rs:748` 的 `AnimationPlayer` 是 Component）；這裡沒有 World 的部分，拆開只多一層依賴。真的出現「只要網格、不要動畫」的使用者（程序產生的網格）、不是模型的取樣／混合使用者（Bevy 的 `bevy_animation` 能對任何屬性做動畫），或第 2 層 `AnimationModule` 時再拆。另外 Bevy 的 `Gltf` 資產本身也把網格與動畫放在一起（`bevy_gltf/src/assets.rs:41-46`，以 feature 開關）。

## 2. 資料（`ModelData`）

### 2.1 型別

一個檔載成一個 `ModelData`，擁有全部的值（照 Bevy 的 `Gltf` 資產，`bevy_gltf/src/assets.rs:18-49` 收場景、網格、材質、節點、蒙皮、動畫；不同處見 M-3）：

| 型別 | 內容 |
|---|---|
| `Node` | `name`、`parent`（**在它之前的節點**，或 `kNoParent`）、`rest`（`LocalTransform`：檔案裡沒有動畫時的姿勢）。骨架就是節點表本身：片段與蒙皮都用節點的索引 |
| `Material` | `name`、`baseColor`（linear RGB＋straight alpha，沒有就白）、`baseColorTexture`（檔裡寫的貼圖檔名，`\` 換成 `/`，沒有就空）。只是資料：不開檔、不解碼 |
| `Mesh` | 一個材質的三角形表：`node`、`material`（或 `kNoMaterial`）、`positions`、`normals`、`uvs`（空或每頂點一個；(0, 0) 是貼圖左上角，和 image IM-2 一致）、`tangents`（空或每頂點一個：xyz 是 u 增加的方向、單位長，w 是 ±1，`w × cross(normal, tangent)` 指向 v 減少的方向＝貼圖的上方、法線圖的綠色；照 Bevy 的 `ATTRIBUTE_TANGENT`，`bevy_mesh/src/mesh.rs:402`；`GenerateTangents` 以 MikkTSpace 產生，同一個頂點的角拿到不同 tangent 時拆開頂點）、`indices`（每三角形三個）、`skin`（`ModelData::skins` 的索引或 `kNoSkin`）；有 skin 時每頂點 4 個 `vertexJoints`（`uint16`，指 skin 的 `joints`）與 `vertexWeights`（由大到小，和為 1 或全為 0），照 Bevy 的 `Uint16x4`／`Float32x4` 屬性（`bevy_mesh/src/mesh.rs:416-424`） |
| `Skin` | 一副 skin 共用的部分：`joints`（節點索引）、`inverseBindMatrices`（每 joint 一個：bind 時網格空間→joint 空間）。放在 `ModelData::skins`，網格以索引指它；同一個 FBX 網格的各材質分區共用一份，render 每副 skin 算一次 joint palette。照 Bevy：skin 是共用的 `GltfSkin`（`bevy_gltf/src/assets.rs:236-247`），每個 primitive 的 `SkinnedMesh` 指同一份 inverse bindposes（`bevy_mesh/src/skinning.rs:16-19,34`） |
| `AnimationClip` | `name`、`duration`（秒）、`nodeCount`（為哪個大小的節點表做的）、`tracks`（每節點至多一條） |
| `Track` | `node` 與三個 channel：`translation`、`rotation`、`scale`，各是 `Keys`（`times` 嚴格遞增、在 [0, duration] 內，`values` 一對一）。空的 channel＝那個節點的 rest 值 |

**模型空間**：照 Math 的慣例——公尺、+Y 上、+Z 前、左手系、column vector（`Math::Multiply(parent, local)`）。

**蒙皮後的位置**（第 3 層的 render 照這個算）：模型空間的位置＝Σ（4 個影響）weight × global(joint) × inverseBind(joint) × position。沒有蒙皮的網格放在它的節點上（global(node) × position）。

`ModelData` 是不可變的值：任何執行緒都能讀、在任何執行緒解構（asset AS-10 (c)）。

### 2.2 規則（`Validate`）

loader 回的每個 `ModelData` 都守這些規則；工具或測試手做的先用 `Validate` 查，`Retarget` 做出的片段用 `ValidateClip` 查。先查節點，再查 skin，再逐個網格（網格的規則、再它的蒙皮），最後查片段；回第一條違反的碼（`ModelDataCode`）：

| 碼 | 規則 |
|---|---|
| `BadNode` | 節點的 parent 在它之前（或沒有）；rest 值有限 |
| `BadMesh` | 網格的節點在範圍內；材質在範圍內或 `kNoMaterial`；`normals` 每頂點一個、`uvs` 空或每頂點一個、`tangents` 空或每頂點一個；索引數是 3 的倍數、每個在範圍內；頂點值有限 |
| `BadSkin` | skin：joint 在範圍內；inverse bind 每 joint 一個、有限。網格：`skin` 在範圍內或 `kNoSkin`；沒有 skin 就沒有 `vertexJoints`／`vertexWeights`；有就每頂點一個、指的 joint 在 skin 的 `joints` 裡；權重有限、不為負、和為 1（容許 1e-4）或全為 0 |
| `BadClip` | `nodeCount` 等於節點數；track 的節點在範圍內、不重複；channel 的 times 與 values 一樣多、times 有限、嚴格遞增、在 [0, duration] 內；值與 duration 有限、duration 不為負 |

「父在子之前」照 Jolt（`Skeleton.h:57`：多數演算法要求父關節在子之前）；ozz-animation 也這樣要求。好處是 `ComputeModelSpace` 一趟由前往後就好。

### 2.3 量法（`Measure.hpp`）

只說模型裡有什麼，不說可不可以；門檻與要說的話由呼叫者定（AGENTS §1 第 1、9 條）。都是純函式，輸入要先過 `Validate`。

- `RestNodes(model)`：每個節點靜止時在模型空間的矩陣。
- `BonesOf(model)`：哪些節點是骨頭：skin 動到的，和夾在兩個這種節點中間的。
- `FindScaled(model, tolerance)`：縮放離 1 超過 `tolerance` 的地方：先是靜止時的節點（照節點的順序），再是每個片段的節點（照片段的順序，取第一個超過的 key）。`factor` 是三軸裡離 1 最遠的。
- `RestDifference(model, other)`：兩邊都有的骨頭（同名），靜止時各在自己模型空間的哪裡。

## 3. 模型的 Data Contract（`model`／`fbx`）

**誰產生、誰讀**：任何能輸出 FBX 的軟體（Blender、Maya、Script），一樣有效；遊戲經 asset 讀原始檔。工具要驗證自己的輸出就呼叫同一個 loader（只連 `GYO::Model`）。

**catalog 的項目**：

```json
{"id": "game.hero", "type": "model", "path": "characters/hero.fbx"}
{"id": "game.hero.skeleton", "type": "model", "path": "characters/hero.fbx", "settings": {"meshes": false, "textures": false}}
{"id": "game.hero.skin", "type": "image", "path": "characters/textures/hero_d.png"}
```

- `type`：`model`。`format`：`fbx`（副檔名推得出，可省）。
- `settings`：可以不寫（＝三個都 `true`）。寫的話只能有 `meshes`、`textures`、`tangents`（B4 加，第 2 版），值是 `true` 或 `false`：`meshes: false` 不讀幾何（`meshes` 空，節點、材質、片段照樣），給只要骨架與動畫的使用者（Match）；`textures: false` 不宣告貼圖的 reference（檔名照樣留在材質裡），給要自己對貼圖的作者（M-16）；`tangents: false` 不產生 tangent（`Mesh::tangents` 空），給不畫法線圖或根本不畫的使用者（Match；同 Godot 匯入的 `meshes/ensure_tangents`，那邊也預設開）。其他成員、其他值都是 `BadSettings`。不認得的成員不忽略：之後加設定是放寬（加版本）。

**大小**（不是 loader 的規則）：預設上限 64 MiB，產品可用 asset 的 `byteLimits` 依（`model`、`fbx`）覆寫；超過是 asset 的 `TooLarge`。ufbx 本身的工作記憶體與結果各限「至少 256 MiB、且是這一項檔案上限的 8 倍」：產品放寬 `byteLimits` 時跟著放寬（超過是 `Undecodable`；M-14）。

**檔案格式（`fbx` 第 3 版；第 3 版＝`v8-arch-gyo2-asset-real-size`：檔案的正面讀進來朝 +Z；第 2 版＝B4：有 uv 的網格帶 MikkTSpace 的 tangent、settings 加 `tangents`）**：FBX（binary 與 ASCII，ufbx 收的版本）。loader 照下表判，回第一條違反的碼（`FbxLoaderCode`）：

| # | 規則 | 碼 |
|---|---|---|
| 1 | 是 FBX 檔：ufbx 自己認格式（不強制 FBX），空的、認不出的、認成別的格式（例：OBJ）的都不是 | `NotFbx` |
| 2 | ufbx 讀得完（資料完整、在記憶體上限內）、每個動畫 stack 烘得出 key | `Undecodable` |
| 3 | 每個網格至多一個 skin；skin 至多 65536 個 joint；網格少於 2^32 個頂點 | `Unsupported` |
| 4 | 結果守第 2.2 節的規則（例：沒有 NaN） | `BadData` |

**怎麼轉成 `ModelData`**（都在 adapter 裡，ufbx 的選項見 `UfbxImport.cpp` 的 `LoadOptions`）：

- **格式**：不強制 FBX、讓 ufbx 從內容認——強制時任何文字都被當成截斷的 ASCII FBX（回 Truncated），分不出「不是 FBX」與「壞掉的 FBX」。所以只有 FBX 的檔頭、後面缺的（例：前 27 位元組）是規則 2。
- **空間**：轉到 Math 的模型空間（公尺、+Y 上、左手系，鏡像軸 X），換算放進幾何與變換，根節點不帶換算。檔案的正面讀進來朝 +Z，也就是前方：照 Blender 的預設匯出，面向 −Y 的角色在模型空間面向 +Z，不用轉。上是 +Y；左手系，所以正面圖的右邊是 −X——Blender 的 (1, −0.3, 0.5)（−Y 是正面圖朝向觀看者那一側）到這裡是 (−1, 0.5, 0.3)（範例檔的 `Tag` 驗這件事）。第 2 版以前相反，正面朝 −Z；使用者 2026-12-31 決定改（[`asset-real-size-declaration.zh-Hant.md`](asset-real-size-declaration.zh-Hant.md) 第 2 節）。幾何變換（FBX 的 geometric transform）放進頂點；非「parent × local」的繼承（例：Maya 的 segment scale compensate）由 ufbx 加 helper 節點表示，所以 `ComputeModelSpace` 的單純連乘就是對的。
- **三角形的繞向**：從法線指的那一側看，三個角在畫面上是逆時針（render 的正面，`CullMode`）；模型空間是左手系，所以 `cross(b − a, c − a)` 和法線相反。鏡像換手性時，ufbx 預設會把每個面反過來，`handedness_conversion_retain_winding` 讓它照檔案原樣（2026-12-28 `v8-arch-gyo2-fbx-winding` 前沒有設，全部的面都反了：只畫正面會剩背面、受光從反面、法線圖的上下相反；兩面都畫又不受光時看不出來）。
- **節點**：從 ufbx 的根節點（名字空）深度優先、子節點照檔案順序，所以父在子之前。helper 節點也是節點。
- **材質**：`baseColor` 取 FBX 的 diffuse color 乘 diffuse factor（RGB），alpha 照原樣；材質用自訂 shader、FBX 的這兩個值是空的時，退回 ufbx 的 PBR base color 乘 base factor（ufbx 對每種 shading model 都定義它，`ufbx.h:2646-2652`；M-15）。`baseColorTexture` 取那張貼圖的 relative filename（沒有就 absolute filename）。
  - **貼圖是模型的依賴（asset 宣告的使用者決定 11：Engine 推出、loader 宣告引用）**：`textures` 不是 `false` 時，每個有貼圖檔名的材質做一次 `ReferencePath<ImageData>`（相對於模型檔所在的目錄），材質的 `baseColorImage` 帶著 store 對到的 id（沒有 catalog 時是空的）。路徑對不到 catalog 的項目（`UnlistedReference`）、超出內容根目錄或是絕對路徑（`BadReference`），是**依賴**的失敗：模型自己照樣 `Loaded`，只有「連同依賴」是 `Failed`（asset.zh-Hant.md 第 7 節）。沒有登記 image 的 loader（Match）時依賴略過。照 Bevy：glTF 的路徑貼圖宣告成依賴（`bevy_gltf/src/loader/mod.rs:1344-1353`），要不要載材質由 `GltfLoaderSettings::load_materials`（`:254`）控制。
  - **轉過檔的貼圖**（RC-AS6 的情況）：FBX 寫的是原檔名，catalog 裡是轉過的檔時，引用對不到。PvP 有兩個：viewmodel 寫 `../textures/Nailer1_D.jpg`、第三人稱武器寫 `nailer2_world_v02.fbm/…_basecolor_1k.jpg`，catalog 裡是 PNG。PvP 移植時二選一：重新匯出 FBX 讓它寫 PNG 的路徑，或那兩項設 `textures: false`、產品自己照 `baseColorTexture` 對（記在 PvP 盤點第 4.1 節）。
  - #313 曾不宣告 reference，理由寫「宣告了會讓模型載入失敗」——不成立（見上），而且等於推翻決定 11；合併後的設計審查找出，修訂 1 改回。
- **網格**：每個材質分區一個 `Mesh`（名字是節點名）；多邊形照 ufbx 三角化；完全相同的頂點（位置、法線、UV、joint、權重的位元組）合併（`ufbx_generate_indices`）。法線缺的由 ufbx 產生。UV 的 v 翻成 `1 − v`（FBX 的原點在左下）。settings 的 `tangents` 開著時（預設），有 uv 的網格以 `GenerateTangents`（MikkTSpace）產生 tangent（同 Godot 匯入的 `meshes/ensure_tangents` 預設），在規則 4 之前做，產出的也照規則 4 判；檔案裡的 tangent 不讀（一種來源：法線圖是對著 MikkTSpace 烘的）。
- **蒙皮**：每頂點取權重最大的 4 個（同權重時 joint 小的先），再縮放成和為 1；沒有正權重的頂點四個都是 0。inverse bind＝ufbx 的 `geometry_to_bone`。dual-quaternion 蒙皮照 linear 讀、blend shape（morph）與 cache deformer 不讀（基本形照常）——見 M-7。
- **片段**：每個 animation stack 一個片段（名字是 stack 名），`ufbx_bake_anim` 以每秒 60 個 key 烘（`kBakeRate`；ufbx 保留原本就是 24／30 Hz 的 key），開頭對齊 0。key 時間轉成 float 後若相同，留後面那個（一個 step 烘成的兩個 key）。`duration`＝stack 的播放長度與最後一個 key 的較大者。

- **Version**：FBX 沒有 GYO 的版本欄，版本記在這一節（今天第 3 版）。放寬（多收：例 morph、多一個設定）時版本加一、`format` 名不變；收窄或改變已收內容的意思，用新的 `format` 名登記另一個 loader（AS-9）。同 image、audio。**例外**：全部內容都在同一個 repo、同一次合併換掉時，可以不取新名，只把版本加一，因為沒有哪一份舊內容會被新的意思讀到。第 3 版（正面朝 +Z）是這樣做的，使用者 2026-12-31 決定。
- **範例**：`tests/common/model/contract/skinned_bar.fbx`（107 KB；`make_skinned_bar.py` 用 Blender 4.5 從零做的：5 根骨頭、蒙皮的長方柱（中段權重 0.3／0.3、未正規化）、有 5 個影響的三角形、兩個材質分區的 `Pair`、一個帶貼圖名的材質、兩個片段，場景寫在腳本開頭）。貼圖指在 FBX 旁的 `textures/paint.png`（檔案本身不寫）；腳本從中性的 `/tmp/gyo_model_contract/` 匯出再複製進來，FBX 裡的絕對路徑才不帶本機的使用者名稱。Blender 對骨架的每根骨頭都輸出 cluster，所以長方柱的 skin 有 5 個 joint；每個 FBX 網格有自己的 skin deformer，所以三個網格各一副 skin。PvP 的 4 個 FBX 在本機從 master 取出載過一次（dev_log），**不進 Engine 的測試**：Engine 不讀產品的資產（AGENTS §1-8）。

### 3.1 檔裡還有什麼（`FbxFacts.hpp`）

`ReadFbxFacts(bytes)` 給要把外面的檔收進來的人：loader 丟掉、但是收檔時要看的事。錯誤碼和 loader 的規則 1、2 相同。

- `pictures`：每個材質（順序和 `ModelData::materials` 相同）的每一張圖：哪個屬性、檔裡寫的路徑（相對的，寫法和 `baseColorTexture` 相同；沒有就用絕對的）。FBX 7 以前的檔把圖掛在網格上，這裡列不出來。疊成一張的，每一張都列。
- `embedded`：位元組放在檔裡的圖，不論有沒有材質用到。
- `isAnimated`：檔裡有 key。不屬於任何片段的也算，這種在 `ModelData` 裡看不出來。

## 4. 骨骼動畫第 1 層（`Animation.hpp`、`Retarget.hpp`、`Mask.hpp`）

都是純函式：沒有時鐘、沒有 World、呼叫之間不留狀態。「播哪個片段、播到哪裡、權重多少」是呼叫者的（第 2 層先不做，`-skeletal-animation-layers`）。輸出是呼叫者給的 span、每節點一個；大小不合、或拿別的節點數做的片段來取樣，是 Programmer Error（assert）。

### 4.1 取樣：`RestPose`、`SampleClip`

- `RestPose(nodes, out)`：每個節點的 rest。
- `SampleClip(nodes, clip, seconds, wrap, out)`：先填 rest，再逐 track 取樣。channel 在第一個 key 之前是第一個 key 的值、最後一個之後是最後的值；兩個 key 之間 translation 與 scale 線性、rotation 走最短路徑的 slerp。key 用二分搜尋。照 Jolt（`SkeletalAnimation.cpp:62-110`：二分搜尋、首尾夾住、translation 線性、rotation SLERP）與 Bevy（`bevy_animation/src/blendable.rs:172-179`：`Quat` 用 slerp）。
- `Wrap::Clamp`：首尾夾住——0 之前是 0 的姿勢、duration 之後是 duration 的姿勢（key 都在 [0, duration] 內，所以不必改時間：超出時本來就取 channel 的首尾值）。`Wrap::Loop`：對 duration 取餘數（負的從尾端倒數；剛好等於 duration 就是 0）；duration 為 0 的片段永遠在 0。NaN 的時間是 Programmer Error。

### 4.2 混合：`Blend`、`ApplyAdditive`

- `Blend(a, b, weight, out)`：逐節點 translation、scale 線性，rotation 最短路徑 slerp；weight 0 是 a、1 是 b，不夾住；`out` 可以就是 `a` 或 `b`。照 Bevy 的 `Transform` 插值（`blendable.rs:133-139`）。
- `Blend(a, b, weights, out)`：同上，每個節點用自己的 `weights[i]`。遮罩就是 0／1 的權重；Unreal Blend Depth 那種漸變也能表達。每個節點同一個權重時和上一個逐位元相同。**偏離 Bevy**：Bevy 用 u64 的 mask group（`graph.rs:486-489`，最多 64 組）；這裡沒有圖可以掛 mask，權重由呼叫者給；從節點名寫的遮罩算權重用 4.8 節的 `BuildMask`。
- `ApplyAdditive(base, motion, reference, weight, out)`：把 `motion` 相對 `reference` 的動作量乘上 weight 加到 `base` 上：

  ```text
  change          = inverse(reference.rotation) * motion.rotation
  out.rotation    = base.rotation * slerp(identity, change, weight)
  out.translation = base.translation + weight (motion.translation − reference.translation)
  out.scale       = base.scale       + weight (motion.scale       − reference.scale)
  ```

  rotation 先正規化。weight 1 且 base＝reference 得到 motion；weight 0 或 motion＝reference 得到 base；不夾住；`out` 可以是任一個輸入。
- `ApplyAdditive(base, motion, reference, weights, out)`：同上，每個節點用自己的 `weights[i]`（`v8-arch-gyo2-animation-profile` M1）。每個節點同一個權重時和上一個逐位元相同（兩者共用同一個逐節點的式子）。`weights` 的大小不合是 Programmer Error。用途：動畫 Profile 的 Additive 條目帶遮罩時，遮罩外的節點不加（[`animation-profile-declaration.zh-Hant.md`](animation-profile-declaration.zh-Hant.md) 第 2.6 節）。**偏離 Bevy**：Bevy 的 `Add` 節點收的是已經是差值的值，rotation 左乘（`blendable.rs:142-169`，差在父的框架）；這裡收 (motion, reference) 現場算差、右乘（差在節點自己的框架），因為 PvP 的上半身動作就是「動作片段相對第 0 幀、加在瞄準姿勢上」（角色 Profile 的 `action` 層，`assets/object_fps_pvp/characters/player/animation_profile.json`；原本照 master 的 `AddMotion`）。scale 用線性差，和 Bevy 的加法同一種算術（`blendable.rs:150`）。
- 「哪些節點算上半身、權重多少、何時加 additive、時間型 crossfade」是作者的規則；混合本身在這裡。規則寫在動畫 Profile 與遮罩檔，由 `animation_model::Evaluate` 照 Plan 呼叫這些函式（[`animation-profile-declaration.zh-Hant.md`](animation-profile-declaration.zh-Hant.md) 第 2.6 節）。直接用時例：`ApplyAdditive(aim, action, action 的第 0 幀, 1, upper)`，再 `Blend(lower, upper, mask, out)`。

### 4.3 模型空間：`ComputeModelSpace`

`out[i]` 是根節點為自己、其他為 `out[parent] × ToMatrix(local[i])`。一趟由前往後（父在子之前，第 2.2 節）。照 Jolt 的 `SkeletonPose::CalculateJointMatrices`、ozz 的 `LocalToModelJob`。命中形狀擺到骨頭上、附掛、蒙皮矩陣都從這裡出發。

### 4.4 Retarget：`BindByName`、`Retarget`

- `BindByName(source, target)`：名字（位元組）相同的節點綁在一起，回 `bindings`（source 的順序）與兩邊沒對上的節點。同一個名字在一邊出現兩次、而另一邊有這個名字，是 `AmbiguousName`。它只是做 binding 的一種方法：要拿掉的節點（例：網格節點、`Mannequin` 這種不是骨頭的節點）由呼叫者從 `bindings` 刪掉再交給 `Retarget`。
- `BindClip(source, model)`：片段的值不經 `Retarget`、直接抄到模型上時用（手臂和武器共用一份動作）。`BindByName` 之外再要求：模型的每個 joint 都綁到（`UnboundJoint`），綁到的節點在兩邊的父也是同一個（`OtherParent`），因為值是相對於父的。detail 只放節點名。
- `Retarget(source, target, clip, bindings, settings, sourceReference, targetReference)`：搬的是每個節點**相對參考姿勢的動作**，不是絕對值，所以兩邊的參考姿勢可以方向、比例不同；source 的 key 等於 source 的參考姿勢時，結果就是 target 的參考姿勢。參考姿勢用哪個（T-pose、bind pose、某個片段的第 0 幀）是作者的選擇（§1-1）：兩個 span 給每個節點一個 `LocalTransform`，空的就是節點的 `rest`（loader 給的 `rest` 是 FBX 檔裡節點的靜態值 `local_transform`，不一定是 bind pose，`ufbx.h:897-901,958-959`）。照 Jolt：`SkeletonMapper::Initialize` 由呼叫者給兩邊的 neutral pose（`SkeletonMapper.h:77-81`）。下式的 rest 指參考姿勢，S、T 是兩邊父節點在模型空間的參考旋轉（根節點為單位）：

  ```text
  C            = conj(T) * S
  rotation'    = C * rotation * conj(rest_s.rotation) * conj(C) * rest_t.rotation
  translation' = rest_t.translation + C (translation − rest_s.translation) * k
  scale'       = rest_t.scale * scale / rest_s.scale   （逐分量）
  ```

  k＝`translationScale` ×（source 父節點的 rest 均勻縮放 ÷ target 父節點的）。也就是：動作先換到模型空間，再換回 target 父節點的座標。沒綁的 source track 丟掉；沒有 source 的 target 節點保持 rest。key 時間與 duration 照抄，track 照 target 節點排序。
- 規則（照順序）：`translationScale` 有限且大於 0（`BadTranslationScale`）；binding 的節點在範圍內、每個節點至多綁一次（`BadBinding`）；被綁節點的父鏈上參考姿勢的 scale 都是均勻且大於 0、source 節點自己的沒有 0 的分量（`BadRestScale`：否則參考框架沒有單一的旋轉與縮放）。參考姿勢的 span 大小不對是 Programmer Error。
- 參考：Bevy 靠名字路徑的 hash 對 target（`bevy_animation/src/lib.rs:163-186`：「骨頭名字相同就能播」，等於只做到同 rest 的 retarget）；Jolt 的片段也以 joint 名字對上（`SkeletalAnimation.cpp:82`），`ScaleJoints` 就是平移比例（`:55-60`），兩副骨架之間用 `SkeletonMapper`（`SkeletonMapper.h:81,107`，靠中立姿勢對齊）。這裡多做「rest 不同」的修正，因為 PvP 的身體與片段來源是不同的檔、比例不同（盤點 4.3 的 `translation_scale` 0.3125）。

### 4.5 跨平台

同一個建置、同樣的輸入，結果相同。不同平台、不同編譯器之間最後幾個位元可能不同（`sin`、`acos` 與 float 的運算順序沒有固定）：用在每台機器自己判的地方（Match 的命中、Client 的畫面），不要用在兩台機器必須逐位元一致的地方。PvP 在 master 也是這樣（盤點 4.6：取樣結果跨平台不同，命中只在 Match 算）。IK（4.7 節）用 `sqrt` 與 `Slerp` 裡的 `acos`，同樣不保證跨平台逐位元；它只在 Match 判（研究 #363 的 R3、D5 (b)），所以 RC-MD3 不因它觸發。

### 4.6 事件：`CrossedEvents`

`CrossedEvents(times, from, to, duration, wrap, out)`：片段的時間從 `from` 走到 `to` 時穿過了哪些時刻（`times` 遞增、都在 [0, duration] 內），照穿過的順序把索引寫進 `out`、回個數。`from`、`to` 和 `SampleClip` 收的秒數相同（`Wrap::Loop` 不必先取餘數），所以遊戲從 tick 推出來的時間直接能用（第 2 層不做，`-skeletal-animation-layers`）。

| | 前進（from < to） | 倒播（to < from） |
|---|---|---|
| 區間 | `[from, to)` | `(to, from]`（遞減的順序） |
| `Wrap::Clamp` | 時間夾在 [0, duration]；走到尾端的那一段也穿過尾端上的時刻，之後不再 | 走到開頭的那一段也穿過 0 上的時刻 |
| `Wrap::Clamp` 在端點折返 | 從端點離開的那一段再穿過一次（和在中間折返一樣：離開時間所站的時刻就算穿過）；所以在端點來回會報兩次 | 同左 |
| `Wrap::Loop` | 跨過尾端接到開頭（0 與 duration 上的時刻都穿過）：**duration 上的時刻在走到尾端的那一段穿過**（剛好停在尾端也算，同 `Wrap::Clamp`），0 上的在離開開頭的那一段；跨距一整圈以上時，每個時刻一次，從起點的相位開始 | 跨過開頭接到尾端，前進的鏡像：**0 上的時刻在走到開頭的那一段穿過**（剛好停在開頭也算，同 `Wrap::Clamp`），duration 上的在離開開頭的那一段；一圈以上同左 |

`from == to`、duration 0 的片段：沒有時刻。同一個方向的連續區間每個時刻剛好一次（區間停在尾端的倍數上也一樣）。`out` 至少要 `times.size()` 個。

- 照 Bevy `TriggeredEvents::from_animation`（`bevy_animation/src/lib.rs:1455-1528`）：前進與倒播的開閉（`:1482`、`:1493`）、跨圈拆兩段（`:1505-1524`）、播完給剩下的（`:1484-1487`、`:1496-1498`）。和 Bevy 不同：時間是未取餘的秒數，不是播放頭＋`just_completed`；duration 0 沒有時刻（Bevy 每 tick 都觸發，`lib.rs:587-596`）；`Loop` 倒播剛好停在開頭時，這裡在那一段就報 0 上的時刻（Bevy 的倒播 `seek_time` 等於 0 不算跨圈，`lib.rs:589`，要到下一段才和 duration 上的一起報），為了和前進、和 `Clamp` 是同一條規則。
- 一次跨過一圈以上，每個時刻**最多一次**（使用者 2026-11-28 選 U1 (A)；Bevy 的播放頭每 tick 至多跨一圈，`lib.rs:599-605`）。所以結果至多 `times.size()` 個，呼叫者用固定大小的陣列就夠。
- `times` 的遞增與範圍是呼叫者的資料規則（遊戲讀 `gyo.anim_events` 時檢查），每次呼叫不檢查。`out` 太小、非有限的時間、負的 duration 是 Programmer Error。
- 事件資料（`gyo.anim_events`）的讀法、事件 → 聲音是遊戲的。

### 4.7 IK：`SolveTwoBoneIK`

`SolveTwoBoneIK(nodes, chain, target, pole, weight, pose)`：轉 `chain.root` 與 `chain.mid` 的局部旋轉，讓 `chain.tip` 到 `target`、往 `pole` 那一側彎。`target`、`pole` 是模型空間的點（`ComputeModelSpace` 的空間）。`TwoBoneChain{root, mid, tip}`：mid 在 root 之下、tip 在 mid 之下，不必是直接的子節點（中間可以有 twist 骨）。Match 與 Client 都用（研究 #363 的 D5 (b)：手臂進判定）；哪條鏈、握點在哪、權重與何時開是遊戲的。

1. weight 0：直接返回，`pose` 逐位元不變（連正規化都不做）。
2. 沿祖先算 root、mid、tip 在模型空間的位置（矩陣，同 `ComputeModelSpace`）與旋轉（四元數連乘、不看縮放，同 Godot 的 `get_rotation_quaternion`，`two_bone_ik_3d.h:121-141`；縮放均勻時是精確的）。只走這條鏈的祖先，呼叫者 IK 之後照常算一次 `ComputeModelSpace`。
3. 骨長取**目前的姿勢**（Godot 取 rest，`two_bone_ik_3d.cpp:663-681`）。骨長為 0、或目標就在 root 上：不動。
4. tip 的去處：目標到 root 的距離夾在 [|a − b|, a + b]——**伸不到**時鏈沿目標方向伸直，**比兩段的差還近**（目標在身體裡）時鏈折起（Godot `two_bone_ik_3d.cpp:789-805`）。mid 在兩根骨的球面相交的圓上、在 pole 那一側（pole 先投影成垂直於 root→目標的方向，`skeleton_modifier_3d.cpp:387-398`）；**pole 落在 root→目標的直線上**時取目前 mid 那一側，鏈也是直的就取固定的垂直方向（偏離 Godot：Godot 這時 mid 落在直線上，`two_bone_ik_3d.cpp:814-831`）。「在直線上」以 float 分得出的大小判：側邊不到「兩點的大小＋經 u 的捨入」的 1e-6 就當成捨入（pole 靠近 root、或座標很大時，點本身的捨入比側邊大）。側邊正規化之後再去掉一次沿直線的成分：pole 離直線很近時，捨入留下的沿線成分會讓 mid 離開兩根骨的球面、tip 到不了目標（檢證者量到最多 0.107，`v8-arch-gyo2-model-two-bone-ik` 的 dev_log）。
5. 旋轉取最短弧（Godot 的 swing，`two_bone_ik_3d.h:163,176`）：先 root，再 mid（從 root 轉過之後的前臂量起）；方向正好相反時轉半圈。不做 roll 對齊（Godot `:181-215`），上臂的扭轉保留片段的。平移、縮放、其他節點不動，所以骨長不變。
6. 0 < weight：root、mid 的局部旋轉各自 `Slerp(原本, 解出的, weight)`（Godot 的 influence，`skeleton_3d.cpp:1267`；Unity 文件也是線性插值）。不夾住。
7. **末端骨不轉**（使用者 2026-11-28 選 U2 (a)；照 Godot，`two_bone_ik_3d.cpp:840-842`）：命中形狀只看手的位置。要手對齊握把時，呼叫者在 IK 之後設手的局部旋轉。

span 大小不合、chain 的索引超出或不是祖先關係、非有限的 target／pole／weight 是 Programmer Error。

- **偏離 Bevy**：Bevy 的 Engine 沒有 IK（研究 #363 第 2.1 節）；放進 model 是因為這裡本來就是「姿勢的純函式」那一層，只加一個函式、不加 modifier stack 或元件（研究 R3）。
- Unity Two Bone IK、Unreal Two Bone IK 只讀了官方文件、沒有原始碼：目標是位置、pole 是點、三根骨，和這裡相同；兩家另有末端旋轉的選項（U2 沒選），Unreal 另有拉長（沒有需求）。取捨的全表在 [`model-pose-ik-declaration.zh-Hant.md`](model-pose-ik-declaration.zh-Hant.md) 第 1、4 節（K-8～K-13）。

### 4.8 遮罩：`MaskSpec`、`BuildMask`

`BuildMask(nodes, spec)`：從節點名寫的 `MaskSpec` 算出每節點一個權重（節點順序），給 4.2 節的逐節點 `Blend`、`ApplyAdditive` 用（`v8-arch-gyo2-animation-profile` M1）。

1. 每個節點從 0 開始，所以空的 spec 全是 0。
2. `include` 依序：該節點與全部子孫設 1。
3. `exclude` 依序：該節點與全部子孫設回 0（在 include 之後，不看兩張表的順序）。
4. `weights` 依序：只設該節點自己（不含子孫）的權重；同一節點後面的蓋前面的。
5. 名字逐位元組比 `Node::name`。錯誤照上面的先後回第一個：名字沒有節點 `UnknownNode`；名字在多於一個節點上 `AmbiguousNode`（照 `BindByName` 的 `AmbiguousName`：不知道指哪棵子樹）；權重非有限或在 [0, 1] 外 `BadWeight`。detail 帶名字。

子樹一趟走完：父在子之前（`Validate`），節點在子樹裡＝它是根、或它的父在子樹裡。

- **偏離 Bevy**：Bevy 的遮罩是 u64 的 mask group，target 用 `add_target_to_mask_group` 一個一個登記（`bevy_animation/src/graph.rs:489,731`；子樹由作者自己走骨鏈登記，`examples/animation/animation_masks.rs:261-276`），只有 0／1。衝突點：(1) 極性相反——Bevy 的位元 1 是停用、沒登記的 target 全動（`graph.rs:88-94,129-131`），這裡從 0 開始、include 才打開（和 Godot 的 filter 同極性，`scene/animation/animation_tree.cpp:186-193`）；「全身」由上層的「不寫遮罩＝全 1」表達，不由 `BuildMask`。(2) Bevy 一個 target 可屬多個群組、任一群組被遮就遮；這裡的具名遮罩彼此獨立，要那種效果時由規則換遮罩。這裡用子樹＋排除＋單點權重寫，因為作者手寫的遮罩檔（`gyo.bone_masks`）以「上半身＝`spine_01` 以下、排除頭」這種說法最短；結果仍是 4.2 節的逐節點權重，Bevy 的 0／1 是它的特例。膠水：一個函式（約 60 行），不加圖或元件。
- 遮罩的檔案格式與名字 → 遮罩的表在 `animation_model`（宣告第 2.5 節），不在這裡。

## 5. 不在本 Module

- **第 2 層**（每個實體播哪個片段、播到哪裡，`AnimationModule`）：先不做，等有產品要 Bevy `AnimationPlayer`（`lib.rs:748`）那種用法（`-skeletal-animation-layers`）。
- **第 3 層**（蒙皮顯示：網格照姿勢變形、上傳 GPU）：render（R2b 的 3D 段判 **CPU**：`mesh_render` 每幀照 `SkinPose` 算，render 頁第 8.4 節；換 GPU 的條件 RC-RD 6）。第 2.1 節的公式是 render 要照的。
- **事件的資料**：PvP 的事件來自另一份 JSON（`viewmodel.anim_events.json`），不在 FBX 裡；它的讀法與事件 → 聲音是遊戲的（區間穿越在 4.6 節）。
- 命中形狀、何時切片段、哪些骨是哪一層、權重與時機、瞄準、附掛、握點、IK 的鏈與何時開：遊戲規則。
- FABRIK、CCD、roll 對齊、拉長、IK 的末端旋轉：沒有點名的需求，不做（研究 R3；U2 (a)）。
- FBX 以外的格式（glTF、OBJ）：有點名的 Feature 時另加 loader。
- morph（blend shape）、dual-quaternion 蒙皮、頂點色、第二組 UV、切線：今天不讀（M-7）。
- 第三方授權告示：打包時附，在批次表後續（K 的 tools 線）。

## 6. 卡片照 AGENTS §2.6 判的（不是使用者的話；可以推翻）

| # | 判的 | 根據 | 比過的 |
|---|---|---|---|
| M-1 | 一個 Module，不拆 `mesh`／`animation` | 使用者定第 1 層放 model；Bevy 拆是因為各自是 ECS 元件（第 1 節） | 照 Bevy 拆三個 crate |
| M-2 | 姿勢型別 `LocalTransform` 自己定，不用 transform 的 `Transform` | transform 連 Kernel、是 World 的登記單位，Match 用 model 不該把它帶進來；欄位相同，產品換一行就好。同一組 TRS 欄位現在有三個型別（transform 的 `Transform`、physics_3d 的 `Pose`、這裡的 `LocalTransform`）；之後可收斂成「純值的 TRS 放 core Math、transform 的元件另帶 hash 與相等的語意」（Bevy 只有一個 `Transform`，ECS 的部分用 feature 關掉，`bevy_transform/Cargo.toml:44-49`） | 依賴 transform Module |
| M-3 | 一個檔＝一個擁有全部值的 `ModelData`，片段、網格用索引 | GYO2 的 asset 沒有子資產標籤（Bevy 的 `Gltf` 是一組 `Handle`，`assets.rs:18-38`）；Match 取樣是熱路徑，索引比名字快 | 照 Bevy 拆成子資產；片段照 Bevy 用名字 hash 對 target |
| M-4 | 片段帶 `nodeCount`，和節點表不合是 Programmer Error | 每 tick 的取樣不該做資料檢查；片段與骨架誰配誰是程式寫的。**限界**：只比大小，節點數相同、內容不同的骨架會通過（Bevy 用名字路徑的 hash，對不上的不動，`bevy_animation/src/lib.rs:163-187`）；別的骨架的片段先經 `Retarget` | 每次取樣回 `Result` |
| M-5 | key 只有線性（rotation slerp），沒有 step、cubic | FBX 經 `ufbx_bake_anim` 烘成線性的 key；PvP 只用這個 | 照 Bevy 帶插值方式（`gltf_curves.rs` 的 stepped、cubic） |
| M-6 | retarget 搬「相對 rest 的動作」，binding 由呼叫者給、`BindByName` 只是輔助 | AGENTS §1-1（對法是作者選的）；PvP 的兩個檔 rest 比例不同；Jolt 也把對應交給呼叫者（`SkeletonMapper::Initialize` 的 `CanMapJoint`） | 只做同名同 rest（Bevy）；自動人形配對 |
| M-7 | morph、dual-quaternion、cache deformer 不讀但不拒收；拒收的只有存不下的（第 3 節規則 3） | 基本形仍然正確，拒收會讓有無害 shape key 的檔載不了（AGENTS §1-10 預設方便）；PvP 的檔沒有這些。**沒告知**：產品看不出 dual-quaternion 的檔被照 linear 讀（ufbx 有 `skinning_method`）；要告知時在 `Skin` 記下方法，是改 `ModelData` 的形，列在 RC-MD2 | 照 master 全部拒收 |
| M-8 | 幾何變換放進頂點（`MODIFY_GEOMETRY`），`Mesh` 沒有 geometry-to-node 矩陣 | 少一個欄位、render 少一個乘法；蒙皮的 `geometry_to_bone` 已含它 | 照 master 保留 `geometryToNode`（`PRESERVE`） |
| M-9 | settings 只有 `meshes`（預設 true）；烘的頻率固定 60、沒有關掉動畫的 setting | Match 只要骨架與片段（盤點 4.4：載入 0.23 s、93 MB）；不認得的成員拒收讓之後加設定是放寬（例：Bevy 的 `load_animations`，`bevy_gltf/src/loader/mod.rs:259-262`；UAL1 的 336 ms 全在烘 43 個片段） | 不設 settings |
| M-10 | joint 索引 `uint16`（至多 65536） | 照 Bevy 的 `Uint16x4`；Bevy 的渲染上限 256（`bevy_pbr/src/render/skin.rs:28`）是渲染的事，資料不先限制 | `uint8`（256） |
| M-11 | ufbx v0.23.1 抓 `ufbx.h`、`ufbx.c` 兩個檔（FetchContent 的 URL＋SHA-256），不 clone | 照 stb_image（I-6）；釘 commit 的網址加 SHA-256；下載經使用者同意（2026-11-24「同意下載」，主會話轉） | 照 master 用 git tag（tag 會動） |
| M-12 | 不強制 FBX 格式，ufbx 認成別的格式也算 `NotFbx` | 強制時文字被當成截斷的 ASCII FBX，規則 1 與 2 分不開（本機實測：`hello…` 回 Truncated） | 自己判 binary 簽名（ASCII FBX 沒有固定的開頭） |

| M-13 | skin 的共用資料（joints、inverse bind）放 `ModelData::skins`，網格以索引指它；每頂點的 joint 與權重放在 `Mesh` | 照 Bevy（第 2.1 節）；render 每副 skin 只算一次 joint palette；之後再改 `ModelData` 的形是 RC-MD2 等級的代價，現在改最便宜（審查發現 2） | 每個網格各帶一份 skin（#313 的形） |
| M-14 | ufbx 的記憶體上限＝max（256 MiB、檔案上限 × 8） | 產品放寬 `byteLimits` 時不必再找第二個旋鈕（§1-10；審查發現 4） | 固定 256 MiB；做成 setting |
| M-15 | 材質的 FBX diffuse 值是空的時退回 PBR base color | ufbx 寫明自訂 shader 的 FBX 值可能是空的，PBR 對所有 shading model 都有定義（審查發現 5）；FBX 值有的時候照舊（PvP 的檔走這條） | 一律取 PBR（會改 PvP 檔的顏色，未驗證） |
| M-16 | 貼圖預設宣告 reference，`textures: false` 關掉；模型依賴 image（只為型別） | 使用者決定 11；照 Bevy 的 `load_materials`；關掉的開關給轉過檔、要自己對的作者（§1-10）；主會話 2026-11-24 判 (a) | (b) 不宣告、登記成例外（推翻決定 11）；(c) 宣告、由轉檔工具連 FBX 一起改（工具線，今天沒有） |
| M-17 | 4.2 節的逐節點 `Blend`、`ApplyAdditive`、4.6 節的 `CrossedEvents` 與 4.7 節的 `SolveTwoBoneIK` 的取捨（偏離 Bevy 的 u64 mask、差值的收法與乘的順序、未取餘的時間、duration 0、輸出寫進呼叫者的 span、IK 自己算祖先、骨長取目前的姿勢、pole 在直線上的退回等） | 寫在 [`model-pose-ik-declaration.zh-Hant.md`](model-pose-ik-declaration.zh-Hant.md) 第 4 節 K-1～K-16 | 同那一節的「比過的」 |
| M-18 | `BuildMask` 的規則：從 0 開始、include → exclude → weights 的先後、weights 只設單一節點、重名回 `AmbiguousNode` | 宣告第 2.4 節定了 include、exclude、weights 三張表與 `UnknownNode`、`BadWeight`；`AmbiguousNode` 是卡片 M1 加的：重名時不知道指哪棵子樹，照 `BindByName` 拒收而不是取第一個（取第一個時換一個節點順序就換遮罩；`FindNode` 取第一個是查詢的便利函式，綁定作者寫的名字時不用它）。限界：固定的先後寫不出「在排除的子樹裡再加回一棵子樹」；有順序的加減以後要時是放寬 | 空的 include 表示全部（方便但和「從 0 開始」矛盾，exclude 單用時才有意義）；重名取第一個；weights 套到子孫 |

## Design Invariants

條號用 MD-。

1. **MD-1 ufbx 與 MikkTSpace 各只在一個 adapter。** `ufbx.h` 只被 `engine/modules/model/src/adapters/ufbx/` 與 `third_party/ufbx/` 的實作檔 include、`mikktspace.h` 只被 `src/adapters/mikktspace/` 與 `third_party/mikktspace/` 的實作檔 include（B4）；`gyo_ufbx`、`gyo_mikktspace` 只被 `gyo_model` **私有**連結，標頭不出現在任何 `include/` 下（AGENTS §1-4）。adapter 對外只有 `Detail::ImportFbx`，用 model 自己的型別。`UFBX_NO_STDIO` 放在 `gyo_ufbx` 的 PUBLIC 定義。守衛：設定時的檢查 `gyo_expect_model_links`（`tests/common/model/CMakeLists.txt`：連結恰好那五個、`gyo_ufbx` 不在 `gyo_model` 的 INTERFACE 連結裡）；別的 target 沒有 ufbx 的 include 路徑；「沒有別的 target 連 `gyo_ufbx`」靠審查。
2. **MD-2 模型是 CPU 的資料。** `ModelData` 是第 2 節的型別與規則：擁有全部的值，沒有渲染的 handle、解碼的貼圖、匯入器的指標；父在子之前；權重和為 1 或全 0；片段帶 `nodeCount`；tangent 空或每頂點一個（B4），`GenerateTangents` 照第 2 節的慣例（左手、uv 左上原點下 w 照 MikkTSpace 的原值）。守衛：`AnimationTests.cpp` 的 `Validate` 各規則各條件、規則的先後。
3. **MD-3 第 1 層是純函式。** `RestPose`、`SampleClip`、`Blend`（兩個）、`ApplyAdditive`（兩個）、`BuildMask`、`ComputeModelSpace`、`CrossedEvents`、`SolveTwoBoneIK` 沒有時鐘、World、呼叫之間的狀態；照第 4.1～4.3 節與第 4.8 節的定義。守衛：`AnimationTests.cpp` 的取樣（key 之間、key 上、channel 外、Clamp、Loop、duration 0、最短路徑）、混合（含逐節點的權重、和單一權重逐位元相同、寫回輸入）、additive（base＝reference 得 motion、motion＝reference 得 base、節點自己的框架、半個權重、寫回 base；逐節點的權重 0／1 和單一權重逐位元相同、各節點各自的權重、寫回輸入）、遮罩（空、子樹、排除、單點權重與後蓋前、未知與重名的名字、壞權重、錯誤的先後）、模型空間、Programmer Error 各案；`FbxLoaderTests.cpp` 用範例檔的骨頭轉 90 度驗證整條路（載入→取樣→模型空間→蒙皮）。
4. **MD-4 retarget 搬相對 rest 的動作。** 第 4.4 節的公式與規則；binding 是呼叫者的資料。守衛：`AnimationTests.cpp` 的 retarget 各案（相同節點表、rest 的 key 給 target 的 rest、呼叫者給的參考姿勢、父 rest 不同時模型空間的旋轉變化相同、平移換座標與比例、scale 比例、丟掉沒綁的、三條規則與先後）。
5. **MD-5 中立、沒有裝置。** `GYO::Model` 的連結恰好是 `GYO::Base`、`GYO::Math`、`GYO::Asset`、`GYO::Image`、`GYO::Json`、`gyo_ufbx`、`gyo_mikktspace`：沒有 SDL、渲染、GPU、World、產品名。守衛：`gyo_expect_model_links`；中立靠審查。
6. **MD-6 模型的 Data Contract。** `model`／`fbx` 的規則、先後、轉法、settings 與 Version 在第 3 節；loader 是純函式（沒有 World、時鐘、全域可變狀態；不開檔），只連 `GYO::Model` 就能呼叫。守衛：`FbxLoaderTests.cpp` 的 settings、規則 1（含認成 OBJ 的檔）、2、範例檔的節點／空間的左右手／材質／貼圖的 reference 與 `textures: false`／網格／材質分區共用 skin／蒙皮／UV／片段／三角形的繞向（含沒有法線的檔）與 tangent 的上下（`[mf-winding]`、`[mf-tangents-up]`）、「the texture is the model's dependency and not its failure」（經 store：對到 image 項目、對不到時模型照樣 Loaded、關掉）、`meshes: false`、「same model for the same bytes, on any thread (AS-3)」「through the asset store」兩案。規則 3（`Unsupported`）沒有檔案能觸發的測試（要多 skin 的網格，Blender 做不出），靠審查；規則 4（`BadData`）只由突變 `mf-weights-not-scaled`（權重沒正規化→整檔被拒）間接守住。
7. **MD-7 事件的區間穿越。** `CrossedEvents` 照第 4.6 節：前進 `[from, to)`、倒播 `(to, from]` 照穿過的順序；`Clamp` 走到端點的那一段穿過端點上的時刻一次；`Loop` 跨圈接上、一圈以上每個時刻一次；沒有狀態。守衛：`AnimationTests.cpp` 的 `CrossedEvents` 各案（開閉、連續區間不重不漏、倒播的順序、跨尾端與跨開頭、未取餘的時間、一圈以上、0 與 duration 同時、Clamp 的尾端與開頭、不動與 duration 0、Programmer Error）。
8. **MD-8 two-bone IK。** `SolveTwoBoneIK` 照第 4.7 節：只改 root 與 mid 的旋轉；tip 到可達的目標、伸不到時伸直、太近時折起；往 pole 那一側彎，pole 在直線上時取目前 mid 那一側；weight 0 逐位元不動、之間逐骨 slerp；在模型空間解（祖先的旋轉、root 與 mid 之間的節點）。守衛：`AnimationTests.cpp` 的 `SolveTwoBoneIK` 各案（伸得到且其餘不變、pole 的側邊與共面、伸不到、剛好伸到、目標在身體裡與折回半圈、目標在 root 或骨長 0、權重 0、權重 0.5、pole 在直線上、祖先有旋轉與縮放且中間隔一個節點、Programmer Error）。

### Replacement Criteria

下列任一成立時，不再修補，交使用者決定修還是重建。

1. **RC-MD1**：不可信來源的模型成為 Feature（玩家上傳），或 ufbx 的缺陷影響我們的內容，就重新評估 adapter。
2. **RC-MD2**：點名的 Feature 需要第 2.1 節存不下的東西（morph、多組 UV、頂點色、cubic key、每頂點超過 4 個權重），`ModelData` 要改形——讀它的每一處（render、遊戲）都要改。
3. **RC-MD3**：兩台機器必須對同一個姿勢逐位元一致（例：Client 也預測命中、姿勢進回滾或摘要）。第 4.5 節不保證這件事，要換成固定運算順序與自己的三角函數。
4. **RC-MD4**：整檔讀進來再整個轉換放不下（串流、分塊），或載入時間超出預算。
