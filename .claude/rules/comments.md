# コメント

## 本文

- コメントは日本語で、今のコードがそうなっている理由を書く。
- 以前の設計が何であったかは書かない。削除した番兵や、もう存在しない分岐への言及は書かない。
- `term` を日本語で表記する際は「ターミナル」と書く。識別子と英文はそのままにする。
- 新しく書くウィンドウの説明は「ウィンドウ」とする。

## ファイル先頭

新しく作るファイルの先頭は、次の Doxygen にする。
既存ファイルを編集したときも、先頭がこの形と違うときは、その編集で書き直す。
次のファイルは著作権表記のため、ファイル先頭に書かれている日付と著作権者の情報を残す。

- main-win.cpp
- main.cpp
- main-cap.cpp
- main-gcu.cpp
- main-x11.cpp

書く項目は次のとおり。

- `@file`: そのファイルの名前 (拡張子つき)
- `@brief`: ファイルの簡単な概要
- `@details`: 特記事項があるときだけ書く

```cpp
/*!
 * @file hoge.cpp
 * @brief Homu が Mado を Mami するクラスの実装
 */
```

## 関数

- 関数とメソッドの Doxygen は、宣言ではなく定義に書く。`@brief`、`@param`、`@return`、`@details` を使う。
- 型、構造体、定数、ファイル全体の説明はヘッダに書いてよい。
- ヘッダ内で inline 定義する関数は、その定義にコメントを書く。
- 関数を追加したとき、または 1 行でも変更したときに、コメントが無い、または今の動作を表していないなら足す。

```cpp
/*!
 * @brief クエスト内で生成しても良いモンスターか否かのフィルタ処理
 * @param level 生成基準階
 * @return 生成許可ならばtrue、禁止ならばfalse
 * @details RES_ALL、または生成標準階未満でのダメージ低減フラグ持ちは生成禁止
 */
bool MonraceAllocationEntry::is_defeatable(int threshold_level) const
{
    const auto &monrace = this->get_monrace();
    const auto has_resist_all = monrace.resistance_flags.has(MonsterResistanceType::RESIST_ALL);
    const auto can_diminish = monrace.special_flags.has(MonsterSpecialType::DIMINISH_MAX_DAMAGE);
    const auto is_shallow = monrace.level > threshold_level;
    return !has_resist_all && !(can_diminish && is_shallow);
}
```
