# プロジェクト

変愚蛮怒 (Hengband) は Moria/Angband 系ローグライクゲームの C++23 バリアント。Zangband から派生し、100 階層のダンジョンを探索してラストボスを撃破することが目標。

本家のリポジトリは <https://github.com/hengband/hengband> で、開発ブランチは `develop`。
フォークで作業する場合、作業ブランチはフォークの `develop`（遅れていることがある）ではなく
本家の `develop` から切る。

ビルドは Unix 系（Linux、macOS など）の autotools と、Windows の Visual Studio (MSBuild) の 2 系統があり、
CI は両方でビルドとテストを行う。片方の環境でしか作業できない場合でも、もう片方のビルドを壊さないようにする
（ソースの登録は `build.md`、MSVC の C4242 などは `cpp.md` と `classes.md`）。
日本語版と英語版もそれぞれビルドされるので、日英で分岐するコード（`#ifdef JP`、`_()` の文字列、
文字コードの処理）を変えたときは両方でビルドが通ることを確かめる。

## ディレクトリ

- `src/` — C++ ソースコード。機能ドメインごとにサブディレクトリに分かれている（`ls src/` で一覧できる）。
  - `system/` — ゲーム全体の状態、`term/` — 端末の描画、`util/` — 汎用ユーティリティ
  - `external-lib/` — 同梱の外部ライブラリ（doctest、fmt など）
  - フロントエンドは `main-gcu.cpp`（curses）、`main-x11.cpp`（X11）、`main-unix/`（Unix 系の補助）、
    `main-win.cpp` と `main-win/`（Windows）。エントリポイントは Unix 系が `main.cpp`、Windows が `main-win.cpp`
- `lib/` — ゲームデータ。`edit/` のモンスター・アイテム・地形などの定義は JSON で、スキーマは `schema/` にある
- `VisualStudio/` — Windows 版のソリューションとプロジェクト
- `tools/bot/` — 制御サーバのクライアント (`hbctl.py`)
