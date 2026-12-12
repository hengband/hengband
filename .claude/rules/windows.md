---
paths:
  - "src/main-win/**"
  - "src/main-win.cpp"
  - "src/test/main-win/**"
---

# Windows

このファイルは、先頭の `paths` に書いたファイルを変更するときにだけ従う。

- ワイド文字列の定数は、ヘッダの `constexpr std::wstring_view` で文字列リテラル全体を指す。`LPCWSTR` を求める API には `.data()` を渡す。リテラル全体を指すビューは終端が NUL なので、ヌル終端のままである。リテラルの途中で終わるビューは渡さない。
- `FILE *`、`freopen`、`freopen_s` で CRT の標準出力を付け替えない。デバッグコンソールは `std::cout` のバッファだけをコンソールへ繋ぐ。
- `CommandLineToArgvW` の失敗を `fmt::print` で出さない。コンソールの無い GUI では例外になる。
- 起動引数のダンプは標準エラーへ出す。`--bot-json-output=-` が標準出力を占有する。
- 起動処理を移すときも、起動順、`CreateWindow` の順、`size_hack` の前後は変えない。
