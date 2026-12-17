#pragma once
/*!
 * @file main-win-initialization.h
 * @brief Windows版固有実装(設定ファイルの読み書き)ヘッダ
 */

#include <filesystem>

/*!
 * @brief ANGBAND.INI のパスと設定の読み書き
 * @details プロセスに 1 つ。パスは実行ファイルの場所から remember_path() が覚える。
 * ファイルは開かない。読み書きは load_prefs() と save_prefs() が行う。
 */
class AngbandIni {
public:
    AngbandIni(const AngbandIni &) = delete;
    AngbandIni(AngbandIni &&) = delete;
    AngbandIni &operator=(const AngbandIni &) = delete;
    AngbandIni &operator=(AngbandIni &&) = delete;

    static AngbandIni &get_instance();

    void remember_path(const std::filesystem::path &file);
    void load_prefs();
    void save_prefs();

private:
    AngbandIni() = default;

    static AngbandIni instance;

    std::filesystem::path path; //!< ANGBAND.INI のフルパス
#ifdef JP
    bool utf16 = false; //!< ini を UTF-16LE にできたか。できなければ、BOM の無い ini に UTF-8 を書き込んで CP932 と混ぜないよう、設定を保存しない
#endif
};
