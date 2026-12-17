# ユニットテスト

変愚蛮怒のユニットテストは [doctest](https://github.com/doctest/doctest) で記述します。
autotools（Unix 系）では `make check`、Windows では Visual Studio の `HengbandTest` プロジェクトで実行します。

## どちらのテスト手段を使うか

本プロジェクトのテストは 2 層あります。**まず対象がどちらに向いているかを判断してください。**

| 層             | 手段                                               | 向いている対象                                                                |
| -------------- | -------------------------------------------------- | ----------------------------------------------------------------------------- |
| ユニットテスト | doctest / `make check`・Visual Studio（このドキュメント） | 純粋関数、値クラス、計算ロジック（`util/`、`system/` の型、ダメージ計算など） |
| シナリオテスト | `--headless --control-port` + `tools/bot/hbctl.py` | ゲームループ、コマンド処理、画面表示、グローバル状態をまたぐ挙動              |

判断の基準は **「対象を呼び出すために `PlayerType` やフロア、ターミナル (`term`) を用意する必要があるか」** です。

- 不要 → ユニットテストを書く
- 必要 → [シナリオテスト](#テストしにくいコードをどう確かめるか)で確かめる。可能なら純粋関数として切り出してユニットテスト化する

ただし、キー入力を待つ処理のうち、メモリ上の端末と `PlayerType` を用意するだけで呼べ、フロアやゲームデータを使わないものは、
`test::ScopedInputTerm` を使ってユニットテストにできます（[入力を待つ処理をテストする](#入力を待つ処理をテストする)）。

---

## 実行方法

### autotools（Unix 系）

```sh
cd src
make check                    # テストをビルドして実行する
make check VERBOSE=1          # 失敗時にテストの出力をその場で表示する
```

`make check` はゲーム本体 (`libhengband.a`) のビルドも行うため、初回は時間がかかります。
ビルド済みであれば、テストバイナリを直接実行するほうが手軽です。

```sh
./hengband-test                              # 全テストを実行する
./hengband-test --list-test-cases            # テストケースの一覧を表示する
./hengband-test --test-case="*SHA256*"       # 名前で絞り込んで実行する
./hengband-test --success                    # 成功したアサーションも表示する
./hengband-test --help                       # doctest のオプション一覧
```

テストが失敗すると `make check` は非ゼロで終了し、`src/test-suite.log` に出力が残ります。

### Visual Studio（Windows）

`VisualStudio/Hengband.sln` の `HengbandTest` プロジェクトがテスト実行ファイルを生成します。
ソリューションをビルドすればゲーム本体と一緒にビルドされます。

コマンドラインからビルドする場合は次のとおりです。

```pwsh
MSBuild .\VisualStudio\Hengband.sln /p:Configuration=Debug
.\VisualStudio\Hengband\Debug\hengband-test.exe
```

出力先は構成ごとに分かれます（`Debug` / `English-Debug` / `Release` / `English-Release`）。

```pwsh
.\VisualStudio\Hengband\<構成>\hengband-test.exe
```

Visual Studio の IDE から実行する場合は、`HengbandTest` を右クリックして
「スタートアップ プロジェクトに設定」してから開始してください
（既定のスタートアッププロジェクトはゲーム本体の `Hengband` です）。

`--list-test-cases` などの doctest のオプションは autotools 版と共通です。
MSVC の Debug 構成（`/ZI`）では、失敗した行（`__LINE__`）がずれて表示されることがあります。

## テストの追加手順

1. **テストファイルを作る**

   `src/test/` 以下は `src/` のディレクトリ構造をミラーします。ファイル名は `test-<対象のファイル名>.cpp` です。

   | テスト対象                    | テストファイル                       |
   | ----------------------------- | ------------------------------------ |
   | `src/util/sha256.cpp`         | `src/test/util/test-sha256.cpp`      |
   | `src/combat/shoot.cpp`        | `src/test/combat/test-shoot.cpp`     |

2. **テストを書く**

   ```cpp
   /*!
    * @brief 〇〇のテスト
    */

   #include "util/sha256.h"   // テスト対象のヘッダ

   #include <doctest/doctest.h>

   TEST_CASE("SHA256 hashes an empty message")
   {
       util::SHA256 hash;
       CHECK_EQ(util::to_string(hash.digest()), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
   }
   ```

3. **2 つのビルド定義の両方に登録する**

   **どちらも自動収集はされません。** 登録を忘れたテストはビルドも実行もされないので、
   必ず両方に追加してください（CI の `check_test_registration` が**両方**の追加忘れを検出します。
   コメントアウトによる無効化も検出しますが、vcxproj の `<ExcludedFromBuild>` は検出できません）。

   `src/Makefile.am` の `hengband_test_SOURCES`:

   ```make
   hengband_test_SOURCES = \
       test/test-main.cpp \
       \
       test/util/test-probability-table.cpp \
       test/util/test-sha256.cpp \
       ...
   ```

   `VisualStudio/Hengband/HengbandTest.vcxproj` の `<ClCompile>`（パスの昇順に並べる）:

   ```xml
   <ItemGroup>
     <ClCompile Include="..\..\src\test\test-main.cpp" />
     <ClCompile Include="..\..\src\test\util\test-probability-table.cpp" />
     <ClCompile Include="..\..\src\test\util\test-sha256.cpp" />
     ...
   </ItemGroup>
   ```

   Visual Studio 上でのフォルダ分けの表示に使う `HengbandTest.vcxproj.filters` は、
   `python3 .github/scripts/check-vcxproj.py --fix` で vcxproj の登録内容から作り直します
   （vcxproj の並び順もあわせて直ります）。CI の `check_vcxproj` は、vcxproj と `hengband_test_SOURCES` の
   食い違いや、並び順・filters が `--fix` の結果と違うことを検出します。

4. **ビルドして確認する**

   autotools では `make check` を実行します（`Makefile.am` を変更したので、`make` が
   自動的に `configure` を回し直します）。Windows では Visual Studio でソリューションを
   ビルドし、`hengband-test.exe` を実行します。

## doctest の書き方

よく使うものだけ挙げます。アサーションマクロの一覧は
[doctest のドキュメント](https://github.com/doctest/doctest/blob/master/doc/markdown/assertions.md) を参照してください。

### テストケースとアサーション

失敗しても後続の検証を続けるときは `CHECK` 系、これ以降を実行すると壊れるときだけ `REQUIRE` 系でそのテストケースを中断します。
`REQUIRE` 系は、対応する `CHECK` 系の `CHECK` を `REQUIRE` に読み替えた名前です（`REQUIRE_EQ`、`REQUIRE_UNARY`、`REQUIRE_UNARY_FALSE` など）。

単体テストの比較と真偽は、式を分解しないマクロだけで書きます。
`CHECK`、`CHECK_FALSE`、`REQUIRE`、`REQUIRE_FALSE` は式を `ExpressionDecomposer` に流して分解するので、書きません。
分解が要る書き方になったときは、下のマクロへ分けてください。
`&&` で結んだ条件は、それぞれの比較に分けてください。一つの比較にまとめないでください。
`||` でいずれかであることを確かめるときは、二つの比較に分けると、成り立たない側が必ず失敗します。
`CHECK_UNARY(a || b)` または `REQUIRE_UNARY(a || b)` のように、一つの真偽として書いてください。

doctest は引数を期待値と実測値に区別しません。第 1 引数は実測値、第 2 引数は期待値です。

| 確かめたいこと | 使うマクロ |
| --- | --- |
| `actual == expected` | `CHECK_EQ(actual, expected)` |
| `actual != expected` | `CHECK_NE(actual, expected)` |
| `actual < expected` | `CHECK_LT(actual, expected)` |
| `actual > expected` | `CHECK_GT(actual, expected)` |
| `actual <= expected` | `CHECK_LE(actual, expected)` |
| `actual >= expected` | `CHECK_GE(actual, expected)` |
| 式が真である | `CHECK_UNARY(expression)` |
| 式が偽である | `CHECK_UNARY_FALSE(expression)` |

```cpp
TEST_CASE("test case name")
{
    CHECK_EQ(actual, expected); // 失敗しても後続の検証を続ける
    CHECK_NE(actual, expected);
    CHECK_LT(actual, expected);
    CHECK_LE(n, 6);             // n <= 6
    CHECK_UNARY(ready);
    CHECK_UNARY_FALSE(failed);
    REQUIRE_NE(ptr, nullptr);    // これ以降を実行すると壊れる場合に中断する
}
```

失敗時の展開は `左の値, 右の値` で、ラベルは付きません。左が実測値、右が期待値になるように書いてください。
マクロ名は左の引数と右の引数の比較です。`CHECK_LE(actual, expected)` は `actual <= expected` です。
ポインタがヌルであることは `CHECK_EQ(ptr, nullptr)`、ヌルでないことは `CHECK_NE(ptr, nullptr)` と書いてください。
両辺が `const char *` のときはポインタとして比べます。文字列として比べるときは `std::string` にしてください。
同梱の doctest に `CHECK_TRUE` はないので、式が真であることは `CHECK_UNARY`、偽であることは `CHECK_UNARY_FALSE` と書きます。

この書き方には次の効果があります。

- マクロ名から、等しいのか、大小なのか、真偽なのかが読めます。
- 比較の両辺が別の引数になるので、失敗したときの展開で両方の値を読めます。
- これらのマクロは式を分解しません。
  分解するマクロよりコンパイルが短い、という結果が doctest 2.2.0 の公開ベンチマークにあります（[Cost of an assertion macro](https://github.com/doctest/doctest/blob/master/doc/markdown/benchmarks.md#cost-of-an-assertion-macro)）。
  同梱しているのは doctest 2.5.0 で、この数字はこのリポジトリで測ったものではありません。

これらの 2 引数は関数の引数として評価され、評価順は未規定です。
乱数を引く呼び出しを、1 つのマクロの中に 2 つ書かないでください。
`check-rng-evaluation-order.py` は、`CHECK_EQ` などの比較マクロと、対応する `REQUIRE` 系の引数を検出します。

### SUBCASE

`SUBCASE` は、その `TEST_CASE` の本体を先頭から実行し直したうえで、1 つずつ実行されます。
**共通の準備処理を各サブケースで独立にやり直せる**のが利点です。

```cpp
TEST_CASE("ProbabilityTable")
{
    ProbabilityTable<int> table;  // 各SUBCASEごとに作り直される
    table.entry_item(1, 10);

    SUBCASE("entried item is counted")
    {
        CHECK_EQ(table.item_count(), 1);
    }

    SUBCASE("cleared table is empty")
    {
        table.clear();
        CHECK_UNARY(table.empty());
    }
}
```

### 例外と浮動小数点数

浮動小数点数は、許容誤差を明記してください。
誤差の出る計算を、厳密な一致だけで判定しないでください。

```cpp
CHECK_THROWS_AS(table.pick_one_at_random(), std::runtime_error); // 第 1 引数は式、第 2 引数は例外の型
CHECK_NOTHROW(do_something());
CHECK_EQ(calculated_rate, doctest::Approx(0.25).epsilon(0.001));
```

### 失敗時の情報を増やす

ループの中で検証する場合、そのままでは何番目で落ちたのか分かりません。`CAPTURE` で変数を記録しておくと、
失敗したときにその値が表示されます。

```cpp
for (const auto &test : TEST_VECTORS) {
    CAPTURE(test.expected);
    CHECK_EQ(actual, test.expected);
}
```

## 守ること

### `PlayerType` と `FloorType` はヒープに作る

`PlayerType` と `FloorType` をスタックに作ると、Visual Studio が警告を出します。`std::unique_ptr` で包み、ヒープに作ります。

所有者、生ポインタ、参照は、別の変数にします。

- `unique_ptr` は `player_unique` と `floor_unique`
- 生ポインタは `player_ptr` と `floor_ptr`
- 参照は `player` と `floor`

呼び出す関数がポインタを取るなら生ポインタだけを、参照を取るなら参照だけを宣言します。
フィールドも、その変数で読み書きします。
一つの関数が両方を呼ぶときは、両方を宣言し、それぞれ対応する引数へ渡します。
フィールドは参照で読み書きします。
所有者は、オブジェクトをヒープに置いたあとの読み書きには使いません。
テストコードだけにあるヘルパーの `PlayerType` 引数は参照にします。
本体がポインタを取るときは、ヘルパーの中でアドレスを渡します。

呼び出し先がポインタだけのとき:

```cpp
auto player_unique = std::make_unique<PlayerType>();
auto *const player_ptr = player_unique.get();
describe_flavor(player_ptr, item, 0);
```

呼び出し先が参照だけのとき:

```cpp
auto floor_unique = std::make_unique<FloorType>();
auto &floor = *floor_unique;
apply_town_map_feature(floor, feature);
```

一つの関数が両方を呼ぶとき:

```cpp
auto player_unique = std::make_unique<PlayerType>();
auto &player = *player_unique;
auto *const player_ptr = &player;
cache.prepare(player);
cache.get(player_ptr, MapVisibilityContext(player), pos);
```

### テストケース名は ASCII で書く

ソース中の文字列リテラルは日本語版・英語版とも UTF-8 のままビルドされるため、テストケース名に日本語を使うと、
文字コードの合わないコンソール（日本語の Windows の既定は CP932）でテスト結果が文字化けします。

**コメントはこれまでどおり日本語で構いません。** 制約を受けるのは実行時に出力される文字列（テストケース名、
`CAPTURE` する文字列など）だけです。

### 多バイト文字のテストデータは16進エスケープで書く

多バイト文字のテストデータは、UTF-8 の文字も含めて16進エスケープで書き、期待するバイト列を明示してください
（旧版の文字コード (EUC-JP・Shift_JIS) のバイト列は文字では書けないため、書き方をそろえています）。

よく使う文字と文字列の操作は `test/string-helpers.h` にまとめてあります。新しく定義する前に確かめてください。

| 名前 | 内容 |
| --- | --- |
| `test::cat()` | 文字列を連結する（16進エスケープの後に文字を続けるときはリテラルを隣接させずにこれを使う） |
| `test::repeat()` | 文字列を指定回数繰り返す |
| `test::KANJI_KAN` など | 多バイト文字（UTF-8 で 3 バイト、表示幅 2 桁。日本語版のみ） |

```cpp
#include "test/string-helpers.h"

using namespace test;

#ifdef JP
TEST_CASE("make_player_base_name truncates a long name")
{
    CHECK_EQ(make_player_base_name(repeat(KANJI_KAN, 16)), repeat(KANJI_KAN, 15));
}
#endif
```

1 つのテストファイルでしか使わない文字は、そのファイルの無名名前空間に定義して構いません。
2 つ以上のファイルで使うようになったら、`test/string-helpers.h` へ移してください。

### ファイルスコープの定義は無名名前空間に入れる

すべてのテストは `hengband-test` という 1 つの実行ファイルにリンクされます。
テストファイル内のヘルパー関数や定数をそのままファイルスコープに置くと、
別のテストファイルの同名のものとシンボルが衝突します。

```cpp
namespace {

constexpr auto TEST_SEED = 12345;
void setup() { ... }

}
```

テストが複雑になるのは、呼んでいるプロダクトコードが複雑なときです。
テストを分けて複雑度を下げず、プロダクトコードを分けます。
`switch` の中の `switch` だけは、テスト側でも必ず分けます。
基準は `.claude/rules/modules.md` の「テスト」に従います。

### テストは決定的にする

`make check` は何度実行しても同じ結果になる必要があります。

実行のたびに異なる乱数で確率的な検証を行うと、ごくまれに失敗する不安定なテストになり、
CI が信用されなくなります。

乱数を使う場合は `test/scoped-rng.h` の `test::scoped_rng()` でシードを固定してください。
戻り値を変数で受けている間だけシードが固定され、スコープを抜けると乱数生成器の状態が元に戻ります。
出目が範囲に収まることは、1 回だけではなく、固定した乱数で何度か確かめてください。外れた回は `CAPTURE` に残します。

```cpp
#include "test/scoped-rng.h"

#include <ranges>

TEST_CASE("dice roll stays within its range")
{
    const auto restore_rng = test::scoped_rng(); // シードを指定するなら test::scoped_rng(999)

    // 一般に、最大値の10倍も検査すれば十分である。
    for (const auto i : std::views::iota(0, 60)) {
        CAPTURE(i);
        const auto rand_result = randint1(6);
        CHECK_GE(rand_result, 1);
        CHECK_LE(rand_result, 6);
    }
}
```

**戻り値は必ず変数で受けてください。** 受け損ねるとその場で復元されてシードの固定が効きません。

`[[nodiscard]]` を付けてあるので、受け損ねた場合はコンパイラが警告を出します。
CI と Visual Studio のビルドは警告をエラーとして扱う設定（`-Werror` /
`TreatWarningAsError`）なので、そこではビルドが失敗します。
手元のビルドで警告のままにしている場合は見落とさないよう注意してください。

### グローバルな状態を変えたら元に戻す

`AngbandSystem` のようなシングルトンを書き換えるテストは、他のテストに影響します。
ゲーム本体と同じく `util::make_finalizer()` を使って、スコープを抜けるときに元へ戻してください。
前節の `test::scoped_rng()` も、この仕組みで乱数生成器の状態を復元しています。

```cpp
auto &system = AngbandSystem::get_instance();
const auto restore_hoge = util::make_finalizer([&system, backup = system.get_hoge()]() { system.set_hoge(backup); });
```

変数を書き換えるだけなら、`test/scoped-restore.h` の `test::scoped_restore()` に変数を並べて渡せば、
まとめて退避して元へ戻せます。`test::scoped_rng()` と同じく、戻り値は必ず変数で受けてください。

```cpp
#include "test/scoped-restore.h"

TEST_CASE("VaultReader keeps the existing vaults on a parse error")
{
    const auto restore = test::scoped_restore(vaults_info);
    vaults_info.clear();
    auto session = VaultReader::create_session();
    // test::read_and_commit(VaultReader(data, session), session) で成功した記録を確定する。
    ...
}
```

新しい `Session` で 1 件だけ読むときは、`test/definitions-reader/parse-result-helpers.h` の `test::read_record<VaultReader>(data)` を使ってください。
`Session` を作って `read_and_commit()` を呼ぶところまでをまとめて行います。上の例のように `Session` を自分で作るのは、
同じ `Session` で続けて読むときや、`Session` の状態を確かめるときだけにします。

配列のようにコピー代入できないものや、関数を呼んで戻すもの（`initialize()` など）は、
`util::make_finalizer()` を直接使ってください。

エゴの一覧（`egos_info`）はエゴの定義をコピーできないので、`test::scoped_restore()` は使えません。
`test/scoped-ego-list.h` の `test::ScopedEgoList` を使ってください。構築時に空の一覧と入れ替え、
スコープを抜けるときに元の一覧へ戻します。

更新フラグ（`DeferredUpdateRequests`）を立てたり調べたりするテストでは、`test/scoped-redrawing-flags.h` の
`test::scoped_restore_redrawing_flags<Flag>()` で、フラグの型ごとにすべてのフラグを退避して元へ戻せます。
これも戻り値は必ず変数で受けてください。

データの読み込み処理（`definitions-reader/`）のテストでは、`test/definitions-reader/scoped-reader-state.h` の
`test::ScopedReaderState` を使ってください。端末が無くてもメッセージを
出さないようにして、スコープを抜けるときに元へ戻します。

そのうえで、**必要な前提は各テストケースの中で自分で設定してください。**
テストの実行順序や `--test-case=` での絞り込み実行に依存しないようにするためです。

### 入力を待つ処理をテストする

`input_string()` やメッセージの `-続く-`（`msg_print()`・`msg_erase()`）のようにキー入力を待つ処理は、`test/scoped-input-term.h` の `test::ScopedInputTerm` を使うと
テストできます。メモリ上の端末と `PlayerType` を用意してゲームの端末として登録し、端末が入力を待つたびに、
`expect()` で指定した入力待ちの文脈（`io/input-context.h`）が公開されているかを確かめて、指定したキーを 1 つずつ渡します。
文脈のプロンプトは前後の空白を除いたものなので、`expect()` には表示する文字列から空白を除いて書きます（下の例の `"Text:"`）。
キーを使い切った後にさらに入力を待つと、例外でテストが失敗します（入力を待たないことは、`expect()` を呼ばずに処理を呼べば確かめられます）。
1 つの処理の中でキーに応じて文脈が変わる場合（アイテムの選択で区分を切り替えるなど）は、`expect()` の後に `then_expect()` で、
続けて待つ入力の文脈とキーを足します。
スコープを抜けるときに、キーをすべて渡したことと、入力待ちの文脈が残っていないことを確かめます。
キーは端末が入力を待つたびに 1 つずつ渡すので、待たずに後続のキーを読む処理（マクロのトリガーの照合など）は確かめられません。
入力の処理が触るグローバル変数（`p_ptr`、`angband_terms`、入力のオプション、最後に選んだターゲットなど）は、作るときに既定にし、スコープを抜けるときに元へ戻します。
ただし、コマンドの繰り返しの記録（`io/command-repeater.cpp`）とメッセージ行の表示位置など `view/display-messages.cpp` の内部の状態は
外から戻せないため、戻しません。繰り返しの記録は `test::ScopedInputTerm` を作るたびに書き換わります。
メッセージの表示を途中で終えるテストは、後のテストに影響することがあります。

```cpp
#include "core/asking-player.h"
#include "test/scoped-input-term.h"

TEST_CASE("example: input_string waits for a string")
{
    test::ScopedInputTerm term;
    term.expect({ InputKind::STRING, "Text:", StringInputDetails{ 20, "seed" } }, "\r");
    CHECK_EQ(input_string("Text: ", 20, "seed", false), "seed");
}
```

テストケースごとに作り、同時に 2 つ作らないでください。フロアやゲームデータ（`lib/`）が要る処理は対象外で、
シナリオテストで確かめてください。

## リンクについて

テストは、ゲーム本体のソースをエントリポイントだけ除いてすべてまとめた静的ライブラリに
リンクされます。autotools では `libhengband.a`（`main.cpp` 以外）、MSVC では
`HengbandCore.lib`（`main-win.cpp` 以外）です。
**テスト対象の `.cpp` を個別に指定する必要はありません。** ゲーム内のどの関数・クラスでも、
ヘッダを `#include` すればテストから呼び出せます。

ただし、静的ライブラリからは**未定義シンボルの解決に必要なオブジェクトしか取り込まれません。**
静的初期化子による自己登録だけを目的とする翻訳単位を追加しても、リンクされず、警告も出ないまま
無視されます。autotools には `--whole-archive` という逃げ道がありますが、**MSVC で
`/WHOLEARCHIVE` は使えません。** GUI 専用のオブジェクト（`main-win.cpp` にしか定義のない
シンボルを参照する `main-win/commandline-win.cpp` など）まで引き込んでリンクエラーになります。

## doctest の警告について

MSVC のビルドは `/Wall`（`EnableAllWarnings`）と `TreatWarningAsError` を使っていますが、
doctest のヘッダの中で出る警告を個別に抑止する指定は必要ありません。

doctest は `src/external-lib/include/` にあり、`check_include_style` が同ディレクトリの
ヘッダを `<>` で include するよう強制しています。そのため
`Hengband.Common.props` の `TreatAngleIncludeAsExternal` と
`ExternalWarningLevel=TurnOffAllWarnings` が必ず効きます
（`/external:templates-` を指定していないので、テンプレートの実体化も対象です）。

例外は、テストファイル側で展開される式が出す評価順序の警告 **C4866** です。
展開先はテストファイルなので、`ExternalWarningLevel` では抑止できません。
どのマクロを書くかは「テストケースとアサーション」に従います。

左辺の構築には副作用がなく、評価順序はテストの結果に影響しないため、
`HengbandTest.vcxproj` の `DisableSpecificWarnings` で **テストプロジェクトに限って** C4866 を
無効化しています（ゲーム本体では無効化していません）。
**検証したい式は、結果を一旦変数で受けずに、式を分解しないアサーションマクロへ直接書いて構いません。**

## テストしにくいコードをどう確かめるか

冒頭の判断基準でシナリオテスト側に振り分けたもの
（`PlayerType` やフロア、`term` を用意しないと呼べないコード）は、
ゲームを実際に起動して外部から操作・観測することで確かめます。

`--headless` を付けると端末を持たない環境でも起動でき、`--control-port` で開いたソケット越しに
`tools/bot/hbctl.py` からキー入力の注入と画面・内部状態の読み取りができます。
**起動方法・オプション・注意点は [tools/bot/README.md](../../tools/bot/README.md) を参照してください。**

テストとして使ううえでの要点は 2 つです。

- **再現性**: `--fixed-seed` に同じ値を与え、同じキー列を送れば、画面は完全に一致します。
  バグの再現手順をキー列ファイルとして記録し、`hbctl.py replay keys.txt` で再生できます。
- **何を検証するか**: 画面の文字列よりも `hbctl.py state` が返す内部状態の値を突き合わせるほうが、
  表示の変更に影響されにくく壊れにくいテストになります。

シナリオテストを自動実行する仕組みは現時点では用意されていません（`make check` の対象は
doctest によるユニットテストのみです）。

なお、計算部分をグローバル状態に触らない関数へ切り出せば、ユニットテストが書けるようになります。
テストを書きやすい形へのリファクタリングは歓迎されます。

## 制限

### 共通描画の回帰プローブ

画面消去に伴うメッセージ待ち中に、リサイズによる消去・再描画要求が追加されるケースは、
メモリ上の端末と本体の `msg_erase()` / `redraw_stuff()` を使う独立プロセスで検証します。
既存のビルドディレクトリで実行してください（`make check` とは別の明示実行です）。

```sh
make -C src check-main-window-wipe
```

`plain`（待ちなし）、`deferred`（待ち中に追加した要求を保留）、`reenter`（待ち中に描画へ再入）の
3ケースで、WIPEが残らないこと、消去後に所持金が描かれること、次の呼び出しで消えないこと、
さらに別の更新を描画できることを確認します。各ケースは独立プロセスで実行します。

入力イベントで `term_resize()` とWIPE/GOLD要求を直接注入するため、フロントエンドのリサイズ処理、
地図・基本/拡張ステータス、制御サーバのRPCまでは検証しません。それらは実機シナリオで確認してください。
ソースは `tools/tests/main-window-wipe-probe.cpp` にあり、doctestやMSVCのユニットテストには登録していません。

### アリーナの状態解除の回帰プローブ

既存の Unix ビルドディレクトリで `make -C src -j2 check-arena-status` を明示実行します。
`tools/tests/arena-status-probe.cpp` は本体のゲームデータとメモリ上の端末を初期化し、
各ケースを独立プロセスで実行します。スコア等の書き込み先も一時ディレクトリへ分離します。
doctest や MSVC のユニットテストには登録しません。

通常の時限効果の無言解除、無敵解除時の行動待ち時間、練気・変わり身の解除と
`reset_tim_flags()` からの分離、詠唱中の歌・呪術の実際の STOP 処理が一度だけ呼ばれること、
中断後の再開待ちと我慢・復讐の破棄を確認します。つよしは STR・CON の現在値と最大値・徳の減少を
検証し、通常入場・最終挑戦者への入場・観戦・入場取り消しも施設コマンドから確認します。
つよしの終了通知は施設画面が消える前に確認でき、通常の強化状態だけなら通知待ちが増えないことも確認します。

このプローブはコマンドの直前状態を用意して施設コマンドを直接呼ぶため、マップ移動、
施設メニューへの出入り、アリーナ敗北後のフロア遷移、制御サーバの RPC は検証しません。
これらのゲーム進行は制御サーバで別途確認してください。

### 通常テストの制限

- **`PlayerType` やフロア、`term` を必要とするコードはユニットテストにできません。**
  冒頭の判断基準のとおり、シナリオテストで確かめてください。
  例外は、メモリ上の端末で入力を待つ処理です（[入力を待つ処理をテストする](#入力を待つ処理をテストする)）。
- **シナリオテストを自動実行する仕組みはありません。** `make check` と MSVC の CI が
  対象とするのは doctest によるユニットテストのみです。
- **MSVC の CI がビルドしてテストを実行するのは `Release` と `English-Debug` の構成だけです。**
  手元では 4 構成すべてでビルド・実行できます。日本語版の `Debug` と英語版の `English-Release` は
  CI では確かめないので、それらの構成でだけ壊れる変更は CI をすり抜けます。Release 系は警告の除外リストが
  Debug 系と異なる（`4711;4738` が加わる）ため、`English-Release` でだけ壊れる変更もありえます。
  `tools/release/Build-Windows-Release-Package.ps1` はソリューション全体をリビルドするので、
  リリースパッケージの作成もテストプロジェクトのビルドが通ることに依存します。
