/*!
 * @file angband-version.h
 * @date 2026/12/11
 * @author Habu
 * @brief ゲームとセーブファイルの版の定義
 */

#pragma once

#include <cstdint>
#include <string>

/*!
 * @brief 現在のバリアント名
 */
constexpr std::string_view VARIANT_NAME("Hengband");

/*!
 * @brief 基底バリアント名
 * @details
 * 変愚蛮怒から更にバリアントを派生させても、ここは変更しないこと.
 * 変更ではなく削除はOKだが、h_older_than() 及びそれを呼んでいる箇所全てを削除すること.
 */
constexpr std::string_view ROOT_VARIANT_NAME("Hengband");

/*!
 * @brief セーブファイル上のバージョン定義
 * @details v1.1.1以上にのみ適用.
 * angband.rc に影響があるため、constexpr ではなくdefine 定数のままにしておくこと.
 */
#define H_VER_MAJOR 3 //!< ゲームのバージョン定義(メジャー番号)
#define H_VER_MINOR 0 //!< ゲームのバージョン定義(マイナー番号)
#define H_VER_PATCH 2 //!< ゲームのバージョン定義(パッチ番号)
#define H_VER_EXTRA 7 //!< ゲームのバージョン定義(エクストラ番号)

/*!
 * @brief セーブファイルのバージョン(3.0.0から導入)
 */
inline constexpr uint32_t SAVEFILE_VERSION = 33;

/*!
 * @brief バージョンが開発版が安定版かを返す(廃止予定)
 */
constexpr bool IS_STABLE_VERSION = (H_VER_MINOR % 2 == 0 && H_VER_EXTRA == 0);

enum class VersionStatusType {
    ALPHA,
    BETA,
    RELEASE_CANDIDATE,
    RELEASE,
};

/*!
 * @brief バージョンの立ち位置
 */
constexpr VersionStatusType VERSION_STATUS = VersionStatusType::BETA;

enum class VersionExpression {
    WITHOUT_EXTRA,
    WITH_EXTRA,
    FULL,
};

/*!
 * @brief バージョン番号
 * @details
 * OpenBSD等のsys/types.hはmajor()/minor()を関数形式マクロとして定義しており、
 * ソース中に "major(" や "minor(" というトークン列があるとそこで展開されてしまう。
 * コンストラクタを持たない集成体とすることでその形の記述を避けているので、
 * メンバ初期化子リスト等でmajor/minorを関数呼び出しの形で書かないこと。
 */
class AngbandVersion {
public:
    uint8_t major = 0; //!< 変愚蛮怒バージョン(メジャー番号)
    uint8_t minor = 0; //!< 変愚蛮怒バージョン(マイナー番号)
    uint8_t patch = 0; //!< 変愚蛮怒バージョン(パッチ番号)
    uint8_t extra = 0; //!< 変愚蛮怒バージョン(エクストラ番号)

    std::string build_expression(VersionExpression expression) const;
};
