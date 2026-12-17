# ビルド

## Unix 系: autotools

依存パッケージは CI の `.github/workflows/build-with-autotools.yml` を参照（macOS の環境変数の設定もここにある）。
Ubuntu/Debian の最小構成は次のとおり（X11 版には `libx11-dev` など、TrueType フォントを使うには `libxft-dev` も要る）。
ビルドには GCC 16 以降、または Clang 21 以降のバージョンが必要である。

Ubuntu 26.04用 (推奨)：
```bash
sudo apt-get install build-essential autoconf automake pkg-config libncurses-dev libcurl4-openssl-dev gcc-16 g++-16 ccache
```

Ubuntu 24.04用 (非推奨だが禁止ではない)：
```bash
sudo apt-get install software-properties-common
sudo add-apt-repository ppa:ubuntu-toolchain-r/test
sudo apt-get update
sudo apt-get install build-essential autoconf automake pkg-config libncurses-dev libcurl4-openssl-dev gcc-16 g++-16 ccache
sudo update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-16 60
sudo update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-16 60
```

その後の configure 時においては、システムデフォルトに依存しないよう GCC 16 を明示的に指定すること。
update-alternatives で登録しても、以前手動で選んだ GCC 15 以前が残っている場合がある。
Clang または macOS (Apple Clang) では、 CC と CXX を読み替えること。

ビルド手順:

```bash
./bootstrap # configure スクリプトを生成
CC=gcc-16 CXX=g++-16 ./configure CXXFLAGS="-O2 -Wall -Wextra" # 日本語版（デフォルト）。英語版は --disable-japanese を足す
make -j$(getconf _NPROCESSORS_ONLN) # src/hengband が生成される
```

- **`make` には必ず `-j` で並列数を付ける。** `.cpp` が 900 を超え、並列化しないと非常に時間がかかる。
  `getconf _NPROCESSORS_ONLN` は Linux でも macOS でも CPU の数を返す（macOS には `nproc` が無い）。
- `CXXFLAGS` には最低限 `-Wall -Wextra` を付ける。プリコンパイル済みヘッダは `--disable-pch` で無効にできる。
- 日本語版の内部の文字コードは UTF-8 で（`JP` が定義される）、文字列リテラルは日本語版・英語版ともソースの UTF-8 のままビルドされる
  （Windows 版も同じ）。

下記のコマンドにおいて、ccache を使うことで日英の切り替えが速くなる。
`CXX` は configure 時に `src/Makefile` へ焼き込まれるため、**`make` ではなく `configure` に渡す**。
(configure を回し直すたびに必要)

```bash
# base_dir と -fdebug-prefix-map は、パスの違う git worktree 間でもキャッシュを共有するため
# sloppiness と pch_external_checksum は ccache の引数で渡す。値は CI と同じである。
# ccache --set-config は利用者の共有設定を書き換えるので使わない。引数の値はこのビルドだけに効く。
# 日本語版が既定。英語版にするときは --disable-japanese を足す。前の configure で足したオプションを省くと、その設定は戻る。
# 作業ツリーのパスに空白があるときは、base_dir と -fdebug-prefix-map を付けない。make は CXX と CXXFLAGS を空白で分ける。
CXX="ccache base_dir=$PWD sloppiness=pch_defines,time_macros,include_file_mtime,include_file_ctime pch_external_checksum=true g++-16" CXXFLAGS="-g -O2 -Wall -Wextra -fdebug-prefix-map=$PWD=." ./configure
```

## Windows: Visual Studio

Visual Studio 2026（ツールセット v145）でビルドする。ソリューションは `VisualStudio/Hengband.sln` で、
次の 3 プロジェクトから成る。

| プロジェクト   | 種別                   | 出力                                             |
| -------------- | ---------------------- | ------------------------------------------------ |
| `HengbandCore` | スタティックライブラリ | ゲーム本体のコード（`main-win.cpp` 等を除く）    |
| `Hengband`     | アプリケーション       | リポジトリのトップの `Hengband.exe`              |
| `HengbandTest` | コンソールアプリ       | `VisualStudio/Hengband/<構成>/hengband-test.exe` |

構成は `Debug` / `Release`（日本語版）と `English-Debug` / `English-Release`（英語版）。プラットフォームは `Win32` のみ。

MSBuild が PATH に無い場合（Developer PowerShell 以外）は vswhere で探して呼ぶ。

```powershell
$msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" `
    -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
# リポジトリのトップで実行する
& $msbuild .\VisualStudio\Hengband.sln /m /v:minimal /nologo /p:Configuration=Debug /p:Platform=Win32
```

- 英語版は `Configuration=English-Debug` などにする。特定のプロジェクトだけなら `/t:HengbandTest` などを足す
  （依存する `HengbandCore` も合わせてビルドされる）。
- 日本語版の内部の文字コードは UTF-8 で、`JP` が定義される。
- CI（`.github/workflows/build-test-with-msvc.yml`）は `-warnAsError /t:Rebuild` で `Release` と
  `English-Debug` をビルドする。差分ビルドでは変更のないファイルがコンパイルされず、前回の警告が出ないので、
  プッシュ前の最終確認は CI と同じく `-warnAsError /t:Rebuild` で行う。
- `Hengband.exe` は全構成で同じパス（リポジトリのトップ）に出力されるため、構成を切り替えると差分ビルドでリンクされず、
  前の構成の exe が残ることがある。構成を切り替えたら `Hengband.exe` を削除してからビルドする。
- `Hengband.exe` を起動したままだとリンクが失敗する（出力ファイルを上書きできない）。ビルド前に終了させる。
- Debug 構成はリンカの `LinkVerbose` が有効で、リンク時に大量のログが出る。成否は `$LASTEXITCODE` で見る。0 以外のときは、ログ全体を見る。

## サブモジュール

- `VisualStudio/Hengband/libcurl` — Windows 版のリンクに必須（無いと `curl/curl.h` が見つからない）。
- `lib/xtra`（BGM・効果音・タイル）— Windows 版の起動に必要。Unix 系では、インストール時に加え、タイル表示を選んだ実行時にも読む。画像を読めないときは文字表示に戻る。

Unix 系で、ビルドして手元で実行するだけなら、どちらも初期化しなくてよい。音やタイルを確かめるときだけ `git submodule update --init lib/xtra` を実行する。
`configure` は、実行した時点で `lib/xtra/graf/8x8.bmp` があるかどうかで `HAVE_XTRA` を決める。`--with-setgid` の有無とは別である。
`configure` に `--with-setgid=NAME` を渡したとき、`make install` は `HAVE_XTRA` が真のときだけタイルと効果音を配置する。`NAME` はグループ名である。`configure` の後で `lib/xtra` を初期化したときは、`configure` をやり直してから `make install` する。
`make dist` と `make distcheck` の前には、`git submodule update --init` で `lib/xtra` と `VisualStudio/Hengband/libcurl` の両方を初期化する。ファイルが無いと配布物の作成に失敗する。
Windows でビルド・起動する前には、通常の clone でも追加したワークツリーでも、サブモジュールが未初期化なら `git submodule update --init --recursive` を実行する。`libcurl` が無いとリンクできず、`lib/xtra` が無いと起動に必要なデータが無い。ワークツリーの削除には `git worktree remove --force` が要る。

## ソースファイルの追加・削除

autotools も MSBuild もソースを自動収集しない。`.cpp` / `.h` を追加・削除・移動したら、そのファイルをビルドする側の登録だけを更新する。

- 両方のビルドで使うソースは、`src/Makefile.am` の `libhengband_a_SOURCES` と `VisualStudio/Hengband/HengbandCore.vcxproj`（`<ClCompile>` / `<ClInclude>`）と `.filters` に書く。
- Windows 専用の `main-win/` は、`src/Makefile.am` の `EXTRA_libhengband_a_SOURCES` と `HengbandCore.vcxproj`（と `.filters`）に書く。
- `main-win.cpp` も `EXTRA_libhengband_a_SOURCES` に書く。vcxproj は `Hengband.vcxproj` で、`HengbandCore.vcxproj` には入れない。
- ユニットテストは `src/Makefile.am` の `hengband_test_SOURCES` と `HengbandTest.vcxproj`（と `.filters`）に書く。`HengbandCore.vcxproj` には入れない。
- 独立プローブは `hengband_test_SOURCES` と `HengbandTest.vcxproj` に入れない。`src/Makefile.am` に、既存の `main-window-wipe-probe` と `arena-status-probe` と同じく、専用のターゲットと `EXTRA_DIST` を書く。
- Unix だけで使う `main.cpp`、`main-gcu.cpp`、`main-x11.cpp`、`main-unix/`、`io/exit-panic.cpp`、`io/exit-panic.h` と、ヘッダだけの `external-lib/include/` は `src/Makefile.am` にだけ書く。vcxproj と `.filters` には登録しない。

vcxproj は CRLF・パス区切りは `\`（`..\..\src\...`）で、HengbandCore と HengbandTest の
`<ClCompile>` / `<ClInclude>` はパスの昇順（大文字小文字を区別せず、MSBuild と同じく大文字に寄せて比べる）に並べる。

登録したら `python3 .github/scripts/check-vcxproj.py` で確かめる（CI でも実行される）。vcxproj と `src/Makefile.am` の
食い違い、並び順、`.filters` の不整合を検出する。`--fix` を付けると、HengbandCore と HengbandTest の並び順を直し、`.filters` を vcxproj の
登録内容とディレクトリから作り直す。vcxproj への登録そのものは手で行う。`Hengband.vcxproj` は照合だけで、`--fix` では書き換わらない。
