# コメント

## 本文

- コメントは日本語で、今のコードがそうなっている理由を書く。
- 以前の設計が何であったかは書かない。削除した番兵や、もう存在しない分岐への言及は書かない。
- `term` を日本語で表記する際は「ターミナル」と書く。識別子と英文はそのままにする。
- 新しく書くウィンドウの説明は「ウィンドウ」とする。

## ファイル先頭

新しく作るファイルの先頭は、次の Doxygen にする。
既存ファイルを編集したときも、先頭がこの形と違うときは、その編集で書き直す。
「著作権表記」のファイルは、この書き換えの対象にしない。

書く項目は次の通り。

- `@file`: そのファイルの名前 (拡張子つき)
- `@brief`: ファイルの簡単な概要
- `@details`: 特記事項があるときだけ書く

ヘッダの例
```cpp
/*!
 * @file hoge.h
 * @brief Homu が Mado を Mami するクラスの定義
 */
```

実装ファイルの例
```cpp
/*!
 * @file hoge.cpp
 * @brief Homu が Mado を Mami するクラスの実装
 * @details Builderパターンでフィールドを組み立てている
 */
```

## 著作権表記

次の 5 ファイルは、著作権表記を含み、修正に慎重を要する。

- main-win.cpp
- main.cpp
- main-cap.cpp
- main-gcu.cpp
- main-x11.cpp

先頭の Doxygen のうち、西暦以外を変えるときは、開発者へ通知し、必ず許可を求める。
許可があっても、下に書いた文言は変えない。

文言を変えないものは次のとおり。

- `Copyright (c) Hengband Dev Team, 2000 - ` まで
- 【ライセンス条項】の英文と和文。権利者は `Copyright (c) 1997 Ben Harrison, Skirmantas Kligys, and others`
- 【フォーク元の開発者】。原著作者から `Angband Windows版` までの名前、メールアドレス、年

`Copyright (c) Hengband Dev Team, 2000 - ` の後ろの西暦は、そのファイルを書き換えた年にする。
年が同じときは、この行を変えない。
この年の更新に、開発者の許可は要らない。

先頭の Doxygen の外にある既存コメント（`main-x11.cpp` の起動スクリプトを含む）を、本文の「以前の設計が何であったかは書かない」で消さない。
消すときは、西暦以外の変更と同じく、開発者へ通知し、必ず許可を求める。

【全体の概要】と、ファイルに既にある固有の節は残す。
固有の節は、【コンパイル】、【設定ファイル】、【既知の実装上の注意】、【X11 固有実装】、【termcap 固有実装】、【GCU 固有実装】である。
節が無いファイルへは、その節を足さない。
この節のファイル以外の先頭へ、上の著作権表記を写さない。

## 関数

- 関数とメソッドの Doxygen は、宣言ではなく定義に書く。`@brief`、`@param`、`@return`、`@details` を使う。
- 型、構造体、定数、ファイル全体の説明はヘッダに書いてよい。
- ヘッダ内で inline 定義する関数は、その定義にコメントを書く。
- 関数を追加したとき、または 1 行でも変更したときに、コメントが無い、または今の動作を表していないなら足す。

```cpp
/*!
 * @brief クエスト内で生成しても良いモンスターか否かのフィルタ処理
 * @param threshold_level 生成基準階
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
