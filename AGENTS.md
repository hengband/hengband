# AGENTS.md

このファイルは索引である。手順と設計の本文は `.claude/rules/` にある。

「しない」「必ず」は、そのまま守る。
「原則として」は守る。守らないときは、理由をコミット本文か PR に書く。
「適宜」は、その場で決めてよい。

ルールの文に書いてある場合は、その文の通りにする。守らなくてよい場合を、別の一覧にはしない。
書いていない場合は、「しない」と「必ず」以外で、その文が止めたい失敗を見て、同じ失敗を避ける書き方にする。別の書き方にするなら、理由をコミット本文か PR に書く。
コードのコメントか PR に書いてある書き方には従う。同じ話をやり直さない。コンパイルできない、動作が変わる、は決定のあとでも指摘する。

個人の環境や好みに依存する設定はここに書かず、各エージェントの個人用設定
（Claude Code なら `CLAUDE.local.md` など、Git の管理外のファイル）に書くこと。

[変愚蛮怒 開発Wiki](https://github.com/hengband/hengband/wiki/%E5%A4%89%E6%84%9A%E8%9B%AE%E6%80%92-%E9%96%8B%E7%99%BAWiki) とこれらのルールが食い違うときは、`.claude/rules/` を優先する。

- [プロジェクト](.claude/rules/project.md)
- [ビルド](.claude/rules/build.md)
- [テスト](src/test/README.md)。テストを書く前に必ず読む。
- [コミット](.claude/rules/commit.md)
- [ヘッドレス確認](.claude/rules/headless.md)
- [式と型](.claude/rules/cpp.md)
- [クラス](.claude/rules/classes.md)
- [コメント](.claude/rules/comments.md)
- [ファイル構成](.claude/rules/modules.md)
- [Windows](.claude/rules/windows.md)
