# 式と型

## 型推論

- ヘッダに置くコンパイル時定数は `UPPER_SNAKE_CASE` にする。
- 右辺を見れば型が分かるときは `auto` を使う。`std::string` を値で返す関数は `const auto name = make_name();`。
- 参照を受け取り、コピーしたくないときは `auto &name = source();`。`auto` だけにするとコピーになるが、MSVCは「autoは参照を推論しない」というサジェストを出すことがあるので注意する。
- コピーしたいとき、ナローイングのとき、アップキャストのときは左辺の型を書く
  - `std::string name = source();`
  - `constexpr short max_count = 1000;`
  - `std::unique_ptr<Base> value = std::make_unique<Derived>();`。
- 文字列リテラルを所有するローカル変数は、適宜使い分ける。引数は `std::string_view`、ワイド文字列の定数は `constexpr std::wstring_view` のままにする。
  - ほとんどの場合で文字列を使う。`std::string text = "Hello, world!";`
  - `const char *` を使いたいときは、概ね fmt ライブラリにテンプレートを渡す場合である
    - `constexpr auto format_none = "Hello, world, {}!";`
    - `constexpr auto format_order = "Hello, world, {0} and {1}!";`
- 整数の `0` から数値型の幅を推論させない。`size_t count = 0;` のように書く。`size_t` は `std::size_t` と書かない。`<cstddef>` を使う。既存の `std::size_t` は、その箇所を直すとき以外はそのままにする。

## const

- 書き換えないローカル変数には `const` を付ける。
- 呼び出し連鎖が非 const なために付けられないときは、その連鎖を const にする。
- クラスや構造体を非 const 参照で受け取っているのに、中で書き換えていない関数を触ったら、その引数を下の例のように const 参照にする。
- クラスや構造体を非 const ポインタで受け取っているのに、指しているオブジェクトを中で書き換えていない関数を触ったら、その引数を `const ItemEntity *` のように const へのポインタにする。
- `PlayerType *` の引数は、中で書き換えていなくてもそのままにする。
- 値渡しの引数には、中で書き換えていなくても `const` を付けない。`int power` を `const int power` にしない。

```cpp
int calculate_average(const ItemEntity &left, const ItemEntity &right)
{
    return (left.ac + right.ac) / 2;
}
```

## 制御

- early return、early continue、early break を活用する。関数またはメソッドは、原則として 50 行まで、ネストは 3 段以下にする。段が増えるほど、品質を厳しく見る。
- プロダクトコードは、少なくとも次の指標で見る。
  - 循環的複雑度（McCabe）は、原則として 10 以下にする。
    起点を 1 とし、`if`、`else if`、`for`、`while`、`catch`、三項演算子、`&&`、`||` を 1 つずつ足す。
    `enum` または `enum class` を振り分ける一段の `switch` の `case` と `default` は数えない。
    `case` の中の分岐は数える。
  - 認知的複雑度は、低いほど良い。
    入れ子、`&&`、`||`、ループから抜ける `break` と `continue` があると高くなる。
    一段の列挙 `switch` の `case` と `default` は数えない。
  - 保守性指数は、高いほど良い。
    循環的複雑度、Halstead の体積、行数から求める。
    一段の列挙 `switch` の `case` の個数では下げない。
  - 結合度は、低いほど良い。
    一つの型や関数が直接使う相手が少ない。
  - 凝集度は、高いほど良い。
    一つの型にある手続きは、一つの役割のために揃っている。
  - 依存の向きは一方向にする。
    循環を残したまま、他の指標だけ下げても成功ではない。
    依存性逆転や DI コンテナは、この指標の要件ではない。
  - 入力を覚えて判断する処理や、複数の値を一つの役割として持つ処理がグローバル関数のままなら、クラスへ移す。
    乱数と文字列処理のユーティリティは、グローバル関数のままにする。
  - ネストは、原則として 3 段以下にする。関数またはメソッドは、原則として 50 行までにする。
  - Halstead の困難度、継承の深さ、クラスの応答、不安定性も見る。
    このファイルに数値の上限が無い指標は、テストが複雑になったときに下がる方向へプロダクトコードを分ける。
- `switch` の中の `switch` は、内側を必ず別の関数またはメソッドへ出す。プロダクトコードでもテストコードでも同じである。
- テストコードは、これらの上限を理由に分けない。
- ファイルは、原則として 500 行までにする。500 行はプロダクトコードの行数である。テストのファイルには当てはめない。超えたら単一責務を見て適宜分割する。行数だけを理由に分割するのは、リファクタリングを頼まれたとき、またはそのファイルの責務を直す作業のときに限る。順は `.claude/rules/modules.md` の「リファクタリングの手順」に従う。
- `system/` の広いエンティティ型（`PlayerType`、`FloorType`、`MonsterEntity`、`ItemEntity`、`QuestList`）は、責務が散らばっていても一旦クラス内に凝集させ、分割は後で検討する。行数だけでは分割しない。
- 1 つの式で乱数を 2 回以上引かない。関数・コンストラクタの引数の評価順や、多くの二項演算子の両辺の評価順は規定されておらず、コンパイラによってゲームの進行が食い違う。
- `Pos2D(randint0(h), randint0(w))` は一時変数に分けるか、左から順に評価される波括弧の初期化 `Pos2D{ randint0(h), randint0(w) }` にする。引数が 17 個以上の関数やメソッドは生成しない。

## 文字列とポインタ

- 所有する文字には `char *` や `wchar_t *` を使わない。`std::string` と `std::wstring` を使う。`std::string_view` と `std::wstring_view` は所有しない参照に使う。
- `std::string` と `std::wstring` の `c_str()` は使わない。`data()` を使う。これらの `data()` はヌル終端である。
- `std::string_view` と `std::wstring_view` の `data()` はヌル終端を保証しない。C の API へ渡すときは `std::string` または `std::wstring` にコピーしてから `data()` を渡す。
- 文字列リテラル全体を指すビューは、終端がリテラルの NUL なので、ポインタを要求する API へ `data()` を渡してよい。リテラルの途中で終わるビューはヌル終端ではない。C の API へ渡す前に `std::string` または `std::wstring` へコピーする。
- `std::filesystem::path` に `data()` はない。`path` は `c_str()` を使う。
- `to_multibyte::c_str()` と `to_wchar::wc_str()` は変換失敗でヌルを返すための名前なので、このまま使う。
- 新しく作る関数の引数は `concptr` や `const char *` にしない。ナロー文字列は `std::string_view`、ワイド文字列は `std::wstring_view` にする。
- `const char *` から作った `std::string_view` は、最初の NUL で終わる。NUL より先のバイトが要るときは、長さを明示してビューを作る。
- ヌル終端されていないビューを別の関数へ渡すときは、渡す前に開発者に確認する。
- Windows API のようにポインタを要求する境界では、ヌル終端のある `std::string` または `std::wstring` の `.data()` で渡す。前後を見てもなお必要なら `const_cast` を使う。
- 原則として参照にする。既存の `PlayerType *player_ptr` と、空であり得る箇所は、参照にしない。空であり得る所有はスマートポインタにする。その置換だけで差分が大きいときは、置換だけのコミットにする。
- `std::unique_ptr` と `std::shared_ptr` の有無は、`if (ptr)` のように真偽として見る。`nullptr` との比較は書かない。`std::weak_ptr` に真偽変換は無いので、`expired()` か `lock()` で見る。

## 出力引数と配列

- 出力引数を表すポインタは、リファクタリングで触った範囲ではすべて廃止し、戻り値にする。変更していない箇所までは広げない。
- 戻り値は `tl::optional`、`tl::expected`、`std::pair`、`std::tuple`、自作のクラスになることがある。`std::optional` と `std::expected` は使わない。
- 配列の先頭を表すポインタも、触った範囲ではコンテナクラス (`std::vector` 、 `std::array` 、その他) にする。
- 開発者が関数シグネチャを変えられない外部 API へ配列の先頭を渡すときは、そのまま `.data()` で渡す。整数のような単一の出力引数は、宣言された型の変数を作り、`&` で渡す。その整数型の選び方は「整数と列挙」に書く。

## 整数と列挙

- `IDX`、`FEAT_IDX`、`FLOOR_IDX` のような型エイリアス、及び型エイリアスを使った変数を新しく作らない。既存の変数に対する変更があったら、エイリアスを使わないように変更しつつ変数名で意味を表現する。
- 符号なし整数を新しく書くときは `<cstdint>` の型にする。`unsigned char` は `uint8_t`、`unsigned short` は `uint16_t`、`unsigned int` は `uint32_t` にする。
- 16ビットのフィールドは、`short` か `uint16_t` の今の型のままにする。`int` には広げない。新しく書く `uint16_t` は、そのフィールドに置く。そのフィールドへ値を渡す関数とメソッドの引数、および途中の計算は `int` にする。縮小の `static_cast` は、フィールドへ書く式に一度だけ書く。引数や途中の計算を 16 ビット型にすると、同じキャストと MSVC の C4242 が呼び出し側へ増える。
- 32bit に収まる値は、符号付きを `int`、符号なしを `uint32_t` にする。32bit に収まらない値は、符号付きを `int64_t`、符号なしを `uint64_t` にする。
- 外部 API の宣言で型が決まる値は、宣言のままにする。出力引数は、宣言された型の変数を作り、`&` で渡す。
- 変更範囲に `byte` が含まれるならば、その箇所を `uint8_t` に替える。`byte` は `src/system/h-type.h` で `unsigned char` と定義されており、このプロジェクトのビルドでは `uint8_t` と同じ型である。
- 三項演算子の両辺の型を揃える。`int` の式を `short` や `uint16_t` に渡すと MSVC の C4242 になる。受け側の型の一時変数へ代入しても、初期化の箇所で同じ警告が出る。値域を確認してから `static_cast` で受け側の型へ変換する。受け側が `TERM_COLOR` なら `flag ? picked : TERM_COLOR{ 255 }` のように、両辺を受け側の型にする。gcc の `-Wconversion` でも多くは検出できるが、値の範囲を推定できる式などでは警告せず、MSVC だけが失敗することがある。clang の `-Wimplicit-int-conversion` も併用し、変更したファイルの警告を変更前と比べる。
- `enum class` の型名はパスカルケース、列挙子は大文字スネークケースにする。
- 既存の C 由来の enum を `enum class` に変えるのは、その型を直す作業を頼まれたとき、またはその型の責務を直す作業のときに行う。変更範囲に名前が見えるだけでは変えない。列挙子からは、下の例のように型名の接頭辞を外す。
- 原則として、列挙の値と同じ整数定数を別に作らない。新しい整数定数を足すときは、開発者に許可を求める。
- `main.cpp` と `main-x11.cpp` の `GRAPHICS_*` は、Windows の `GraphicsMode` とは別の一覧である。
- 添字や外部形式のように整数が要る箇所では `enum2i()` を使う。比較には使わない。既存の添字や出力と同じ `enum2i()` を踏襲するときは、そのたびに許可を求めない。
- `enum class` の最後の列挙子にもカンマを付け、併せてフォーマット調整も行う。`MAX` は `EnumClassFlagGroup` または `EnumRange` と併用するときだけ付ける。
- 原則として、同じ `enum class` 同士は直接比べる。比較のためだけに整数へキャストしない。

```cpp
// リファクタリング前
enum puella_magi {
    PUELLA_MAGI_MADO,
    PUELLA_MAGI_HOMU,
    PUELLA_MAGI_MAMI,
    PUELLA_MAGI_KYOU,
};

// リファクタリング後
enum class PuellaMagi {
    MADO,
    HOMU,
    MAMI,
    KYOU,
};
```

## ライブラリ

- `std::optional` と `std::expected` は使わない。`tl::optional` と `tl::expected` を使う。`tl::expected::error_or()` はこのプロジェクトで追加した。
- `tl::optional` の真偽は値の有無である。入っている値が `0` でも、値があれば真になる。

```cpp
if (const auto exit_code = this->perform(); exit_code) {
    return *exit_code;
}
```

- アルゴリズムとビューは `std::ranges` と `std::views` を使う。`std::views::enumerate` はまだ libc++ に無いので、`std::views::zip(std::views::iota(0), 範囲)` を使う。
- `printf` 系は使わない。`fmt` を使う。
- `util::make_finalizer` の戻り値は `[[nodiscard]]` である。変数で受ける。捨てた一時オブジェクトは式の終わりで破棄され、登録した関数が直ちに走る。

## 定数

コンパイル時定数は以下のように定義する。

- 名前空間スコープのヘッダ (.h): `inline constexpr` を使う
- クラスのメンバ: `static constexpr` を使う
- 本体 (.cpp): `constexpr` を使う
