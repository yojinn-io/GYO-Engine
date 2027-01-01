<p align="center">
  <img src="docs/images/readme/banner.png" alt="GYO Engine" width="1280">
</p>

**日本語** · [English](README.en.md) · [繁體中文](README.zh-Hant.md)

**GYO は、ECS（Entity Component System）を中核とする C++20 のゲームエンジンです。** このリポジトリには、エンジン本体、GYO で作った 2 つのゲーム、ゲームのコンテンツを作る制作ツールが入っています。

[![Cross-platform CI](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml/badge.svg?branch=master)](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml)
![Platform: Windows x64 | Linux x64](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20Linux%20x64-blue)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![Code: MIT](https://img.shields.io/badge/code-MIT-blue)](LICENSE)

| ![ブラックホールが空に浮かぶ町で銃を構えている、一人称視点のゲーム画面](docs/images/readme/object_fps_pvp.jpg) | ![GYO Editor でゲームのマップを開き、宝箱を選んでいる画面](docs/images/readme/editor.png) |
|---|---|
| **Object_FPS_PVP**：GYO で作った一人称視点の脱出シューター（エクストラクションシューター） | **GYO Editor**：ゲームのマップにオブジェクトを配置し、数値を調整するツール |

> [!NOTE]
> **開発中です。** API とデータ形式は今後も変わり、互換性は保証しません。単体の SDK はなく、ゲームはこのリポジトリの中に置いて一緒にビルドします。

## 試してみる

### ダウンロードして遊ぶ

[Releases](https://github.com/yojinn-io/GYO-Engine/releases) で、名前が `object_connect-snapshot-` または `object_fps_pvp-snapshot-` で始まるリリースを開きます。`gyo-<ゲーム>-windows-x64.tar.gz`（Linux は `gyo-<ゲーム>-linux-x64.tar.gz`）をダウンロードして展開し、`bin/` の中の `gyo_<ゲーム>` を実行してください。

- snapshot は、`master` ブランチが CI を通るたびに自動で作られるテスト版です。コード署名はしていません。
- 「Latest」と表示される `object_fps_pvp-v1.2.0` は、エンジンを作り直す前の古い版です。
- `object_fps_pvp` は一人でもすぐ遊べます。マルチプレイには、別途サーバーを起動する必要があります。

### ソースからビルドする

Git、CMake 3.30 以降、Ninja、Python 3、C++20 のコンパイラが必要です（CI では MSVC と GCC 14 を使っています）。Windows では、x64 用の MSVC 開発者コマンドプロンプトの中で次のコマンドを実行してください。Linux で必要なパッケージは[こちら](docs/architecture.md#linux-packages)（英語）にあります。

```sh
git clone https://github.com/yojinn-io/GYO-Engine.git
cd GYO-Engine
cmake --preset dev -DGYO_GAMES=object_connect
cmake --build --preset dev --target gyo_object_connect
./build/target/object_connect/bin/gyo_object_connect
```

初回は、サードパーティのソースの取得とシェーダーコンパイラのビルドがあるため、時間がかかります。

## エンジンの機能

- **ECS（Kernel）**：ゲームの状態はすべて World に置きます。System は普通の関数で、何を読み、何を書くかは引数の型に表れます。Kernel はその型をもとに、System 間のアクセスの競合と実行順序を判断します。
- **選んで使う Module と Plugin**：ゲームやツールには、選んだ機能だけが組み込まれます。SDL3 や Dear ImGui などのサードパーティ製ソフトウェアは Plugin の中に収めてあり、選ばなければダウンロードもビルドもされません。
- **描画**：SDL_GPU による 2D と 3D。PBR マテリアル、影、SSAO、ブルーム、被写界深度、モーションブラー、TAA／FXAA、パーティクル。
- **マルチプレイ**：UDP、サーバー権威型、ロールバック。
- **そのほか**：スケルタルアニメーション、タイムライン、UI、テキストレイアウト、オーディオミキシング、ボクセルマップ、経路探索、3D の衝突クエリ。

**現在対応していないもの**：剛体の物理演算、スクリプト言語、モバイル・家庭用ゲーム機・Web。

## GYO で作ったゲーム

| ![血管で臓器をつないでいる Object_Connect の画面](docs/images/readme/object_connect.png) | ![銃を構え、ほかのプレイヤーと向き合っているゲーム画面](docs/images/readme/object_fps_pvp-2.jpg) |
|---|---|
| **Object_Connect**：血管で臓器をつなぐ 2D パズル | **Object_FPS_PVP**：一人称視点の脱出シューター。一人でも複数人でも遊べます |

2 つのゲームは互いに独立しています。どちらかを削除しても、エンジンともう一方のゲームはそのままビルドできます。

## 制作ツール

| ツール | できること |
|---|---|
| GYO Editor（`editor`） | マップへのオブジェクトの配置、オブジェクト同士の接続、ゲームデータの編集（開発中） |
| `voxel_map_editor` | ボクセルマップの編集 |
| `ui_editor` | ゲームの UI 画面の編集 |
| `item_editor` | アイテムデータの編集 |
| `audio_editor` | WAV ファイルの編集 |
| `model_viewer` | モデルの表示、アニメーションイベントの編集 |
| `asset_builder` | 素材の取り込み、ゲームデータの生成 |

ビルド済みのツールは、Releases の `tools-snapshot-` で始まるリリースにあります（ゲームのデータは含まれません）。ツールはデータを書き出すだけなので、ゲームはツールがなくても動きます。ビルドの方法は[ツールの登録とビルド](docs/tool_projects.md)（英語）にあります。

## 自分のゲームを作る

System は 1 つの関数です（[examples/ecs_basics](examples/ecs_basics/main.cpp) から抜粋。`K` は `GYO::Kernel`）。

```cpp
struct Position {
    std::int32_t x = 0;
};
struct Velocity {
    std::int32_t dx = 0;
};

// Moves every ball that is not tired. Write<Position> gives Mut<Position>; Read<Velocity> gives const Velocity&.
K::SystemResult MoveBalls(K::Query<K::Write<Position>, K::Read<Velocity>, K::Without<Tired>> balls) {
    balls.ForEach([](K::EntityId, K::Mut<Position> position, const Velocity& velocity) { position->x += velocity.dx; });
    return {};
}
```

まず[開発者ハンドブック](docs/handbook/README.ja.md)を読んでください。新しいゲームに必要なファイルは[ゲームの作成とコピー](docs/creating_games.md)（英語）にあります。

## ドキュメント

| 知りたいこと | 読むもの |
|---|---|
| エンジンの使い方、Module の一覧 | [開発者ハンドブック](docs/handbook/README.ja.md) |
| リポジトリの構成とビルド | [Repository structure and build](docs/architecture.md)（英語） |
| 設計の原則、レイヤーと依存関係 | [Engine architecture: entry](docs/architecture/README.md)（英語） |
| 各 Module の仕様（契約） | [target/v2](docs/architecture/target/v2/README.md)（繁体字中国語） |
| CI とリリース | [日本語](docs/releasing.ja.md)、[繁体字中国語](docs/releasing.zh-Hant.md) |
| AI エージェントと開発するときの規則 | [AGENTS.md](AGENTS.md) |

## 対応プラットフォーム

コードの変更はすべて、Windows x64 と Linux x64 の CI に通ってからマージします。macOS（Apple Silicon）の CI はマージ後に別途実行し、失敗してもマージの可否には影響しません。macOS 向けの配布物はありません。CI の環境に物理 GPU はありません。

## フィードバック

バグの報告や質問は [Issues](https://github.com/yojinn-io/GYO-Engine/issues) で受け付けています。アーキテクチャを大幅に変更している最中のため、Pull Request は現在受け付けていません。

## ライセンス

- **ソースコード**：[MIT License](LICENSE)。
- **素材**（モデル、画像、音、マップなどのゲームデータ）：MIT License の対象外です。このプロジェクトのために作った素材は、すべての権利を留保しています（All rights reserved）。このリポジトリのゲームをビルドして実行する目的に限り利用でき、それ以外の利用には許可が必要です。外部から取り入れた素材には、それぞれのライセンスが適用されます。詳細は [assets/README.md](assets/README.md)（英語）にあります。
- **サードパーティのコードと、別のライセンスが明記されたファイル**：それぞれのライセンスが適用されます。

シェーダーと C++ のコードの一部は、オープンソースのプロジェクトから移植したものです。主な移植元は [Bevy](https://github.com/bevyengine/bevy) で、ほかに Godot、avian、Intel XeGTAO、Google Filament などがあります。ライセンスの全文は、リポジトリではコードのそばの `licenses/` に、配布物では `THIRD_PARTY_NOTICES.txt` に収録しています。
