<p align="center">
  <img src="docs/images/readme/banner.png" alt="GYO Engine" width="1280">
</p>

**日本語** · [English](README.en.md) · [繁體中文](README.zh-Hant.md)

**GYO は、ECS を中心にした C++20 のゲームエンジンです。** このリポジトリには、エンジンと、それで作った 2 つのゲーム、ゲームの中身を作る設計ツールが入っています。

[![Cross-platform CI](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml/badge.svg?branch=master)](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml)
![Platform: Windows x64 | Linux x64](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20Linux%20x64-blue)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![Code: MIT](https://img.shields.io/badge/code-MIT-blue)](LICENSE)

| ![空にブラックホールが浮かぶ町で、一人称視点で銃を構えている場面](docs/images/readme/object_fps_pvp.jpg) | ![GYO Editor でゲームのマップを開き、宝箱を選んでいる画面](docs/images/readme/editor.png) |
|---|---|
| **Object_FPS_PVP**：GYO で作った一人称視点の脱出シューター | **GYO Editor**：ゲームのマップに物を置き、数値を変える |

> [!NOTE]
> **開発中です。** API とデータ形式はこれからも変わり、互換性は約束していません。単独の SDK はなく、ゲームはこのリポジトリの中に置いて一緒にビルドします。

## 試してみる

### ダウンロードして遊ぶ

[Releases](https://github.com/yojinn-io/GYO-Engine/releases) から、名前が `object_connect-snapshot-` か `object_fps_pvp-snapshot-` で始まるものを開き、`gyo-<ゲーム>-windows-x64.tar.gz` か `gyo-<ゲーム>-linux-x64.tar.gz` を展開して、`bin/` の中の `gyo_<ゲーム>` を実行します。

- snapshot は、master が CI を通るたびに自動で作られるテスト版です。コード署名はしていません。
- 「Latest」と表示される `object_fps_pvp-v1.2.0` は、エンジンを作り直す前の古い版です。
- `object_fps_pvp` は一人でもすぐ遊べます。マルチプレイには、別にサーバーを動かす必要があります。

### ソースからビルドする

Git、CMake 3.30 以降、Ninja、Python 3、C++20 のコンパイラが必要です（CI では MSVC と GCC 14 を使っています）。Windows では x64 の MSVC 開発環境を開いてから実行してください。Linux で必要なパッケージは[こちら](docs/architecture.md#linux-packages)（英語）にあります。

```sh
git clone https://github.com/yojinn-io/GYO-Engine.git
cd GYO-Engine
cmake --preset dev -DGYO_GAMES=object_connect
cmake --build --preset dev --target gyo_object_connect
./build/target/object_connect/bin/gyo_object_connect
```

初回は、第三者のソースの取得と shader compiler のビルドがあるため、時間がかかります。

## エンジンの機能

- **ECS（Kernel）**：ゲームの状態はすべて World に置きます。System は普通の関数で、何を読み、何を書くかは引数の型に表れます。Kernel はそこから System どうしの衝突と順序を判断します。
- **選んで使う Module と Plugin**：製品には、選んだ機能だけが入ります。SDL3 や Dear ImGui などの第三者のソフトウェアは Plugin の中にあり、選ばなければ取得もビルドもしません。
- **描画**：SDL_GPU による 2D と 3D。PBR マテリアル、影、SSAO、ブルーム、被写界深度、モーションブラー、TAA／FXAA、パーティクル。
- **マルチプレイ**：UDP、サーバー権威、ロールバック。
- **そのほか**：スケルタルアニメーション、タイムライン、UI、文字組版、音のミキシング、ボクセルマップ、経路探索、3D の衝突判定。

**今はないもの**：剛体の物理演算、スクリプト言語、モバイル・家庭用ゲーム機・Web への対応。

## GYO で作ったゲーム

| ![血管で臓器をつないでいる Object_Connect の画面](docs/images/readme/object_connect.png) | ![別の銃を構え、ほかのプレイヤーと向き合っている場面](docs/images/readme/object_fps_pvp-2.jpg) |
|---|---|
| **Object_Connect**：血管で臓器をつなぐ 2D パズル | **Object_FPS_PVP**：一人称視点の脱出シューター。一人でも、複数人でも |

2 つのゲームは互いに独立しています。どちらかを削除しても、エンジンともう一方のゲームはそのままビルドできます。

## 設計ツール

| ツール | できること |
|---|---|
| GYO Editor（`editor`） | ゲームのマップに物を置く、物どうしをつなぐ、ゲームのデータを変える。開発中のため配布物には入っておらず、ソースからビルドします |
| `voxel_map_editor` | ボクセルマップの編集 |
| `ui_editor`、`item_editor`、`audio_editor` | ゲームの画面、アイテムのデータ、WAV の編集 |
| `model_viewer`、`asset_builder` | モデルとアニメーションイベントの確認、素材の取り込みとゲームのデータの生成 |

ツールはデータを書き出すだけなので、ゲームはツールがなくても動きます。ビルドの方法は[ツールの登録とビルド](docs/tool_projects.md)（英語）にあります。

## 自分のゲームを作る

System は一つの関数です（[examples/ecs_basics](examples/ecs_basics/main.cpp) から抜粋）。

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
| 設計の原則、層と依存 | [Engine architecture: entry](docs/architecture/README.md)（英語） |
| Module ごとの契約 | [target/v2](docs/architecture/target/v2/README.md)（繁体字中国語） |
| CI とリリース | [日本語](docs/releasing.ja.md)、[繁体字中国語](docs/releasing.zh-Hant.md) |

## 対応プラットフォーム

Windows x64 と Linux x64 は、変更を取り込む前に必ず CI で確かめます。macOS（Apple Silicon）は取り込んだ後に別に確かめるだけで、失敗しても取り込みは止まらず、配布物もありません。CI に実機の GPU はありません。

## 参加するには

バグの報告や質問は [Issues](https://github.com/yojinn-io/GYO-Engine/issues) で受け付けています。アーキテクチャを大きく変えている途中のため、Pull Request は現在受け付けていません。

## ライセンス

- **ソースコード**：[MIT License](LICENSE)。
- **素材**（モデル、画像、音、マップなどのゲームデータ）：MIT の対象外です。このプロジェクトのために作った素材は権利を留保しており、このリポジトリのゲームをビルドして動かす以外の利用には許可が必要です。ほかから取り入れた素材は、それぞれのライセンスに従います。詳しくは [assets/README.md](assets/README.md)（英語）にあります。
- **第三者のコードと、別のライセンスが示されたファイル**：それぞれのライセンスに従います。

シェーダーと C++ のコードの一部は、オープンソースのプロジェクトから移植したものです。主な移植元は [Bevy](https://github.com/bevyengine/bevy) で、ほかに Godot、avian、Intel XeGTAO、Google Filament などがあります。ライセンスの全文は各 Module の `licenses/` に、配布物では `THIRD_PARTY_NOTICES.txt` にまとめてあります。
