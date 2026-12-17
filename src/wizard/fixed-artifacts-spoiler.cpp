/*!
 * @file fixed-artifacts-spoiler.cpp
 * @brief 固定アーティファクトのスポイラーを出力する
 */

#include "wizard/fixed-artifacts-spoiler.h"
#include "io/files-util.h"
#include "locale/multibyte-char.h"
#include "system/angband-system.h"
#include "system/artifact/artifact-definition.h"
#include "system/artifact/artifact-list.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "util/angband-files.h"
#include "view/display-messages.h"
#include "wizard/artifact-analyzer.h"
#include "wizard/spoiler-util.h"
#include <fmt/format.h>
#include <memory>
#include <sstream>

/*!
 * @brief フラグ名称を出力する汎用関数
 * @param header ヘッダに出力するフラグ群の名前
 * @param descriptions フラグ名リスト
 * @param separator フラグ表示の区切り記号
 * @param os 出力先
 */
void spoiler_outlist(std::string_view header, const std::vector<std::string> &descriptions, char separator, std::ostream &os)
{
    if (descriptions.empty()) {
        return;
    }

    std::stringstream line;
    line << spoiler_indent;
    if (!header.empty()) {
        line << header << " ";
    }

    std::stringstream ss;
    ss << list_separator << ' ';
    const auto last_separator = ss.str();
    for (size_t i = 0; i < descriptions.size(); i++) {
        std::stringstream element;
        element << descriptions[i];
        if (i < descriptions.size() - 1) {
            element << separator << ' ';
        }

        const auto element_str = element.str();
        constexpr auto max_line_length = 75;
        const auto line_str = line.str();
        if (str_display_width(line_str) + str_display_width(element_str) <= max_line_length) {
            line << element_str;
            continue;
        }

        if (line_str.ends_with(last_separator)) {
            os << std::string_view(line_str).substr(0, line_str.length() - 2) << '\n';
            line.str("");
            line.clear(std::stringstream::goodbit);
            line << spoiler_indent << element_str;
        } else {
            os << line_str << '\n';
            line.str("");
            line.clear(std::stringstream::goodbit);
            line << "      " << element_str;
        }
    }

    os << line.str() << '\n';
}

/*!
 * @brief アーティファクト情報を出力するためにダミー生成を行う
 * @param fa_id 生成するアーティファクトID
 * @return 生成したアーティファクト (連番で埋まっているので不存在例外は吐かない)
 */
static ItemEntity make_fake_artifact(FixedArtifactId fa_id)
{
    const auto &artifact = ArtifactList::get_instance().get_artifact(fa_id);
    ItemEntity item(artifact.bi_key);
    item.fa_id = fa_id;
    item.pval = artifact.pval;
    item.ac = artifact.ac;
    item.damage_dice = artifact.damage_dice;
    item.to_a = artifact.to_a;
    item.to_h = artifact.to_h;
    item.to_d = artifact.to_d;
    item.weight = artifact.weight;
    return item;
}

/*!
 * @brief アーティファクト一件をスポイラー出力する /
 * Create a spoiler file entry for an artifact
 * @param art_ptr アーティファクト情報をまとめた構造体の参照ポインタ
 * @param os 出力先
 */
static void spoiler_print_art(const ArtifactsDumpInfo *art_ptr, std::ostream &os)
{
    const auto *pval_ptr = &art_ptr->pval_info;
    os << art_ptr->description << '\n';
    if (!pval_ptr->pval_desc.empty()) {
        std::stringstream ss;
        ss << pval_ptr->pval_desc << _("の修正:", " to");
        spoiler_outlist(ss.str(), pval_ptr->pval_affects, item_separator, os);
    }

    spoiler_outlist(_("対:", "Slay"), art_ptr->slays, item_separator, os);
    spoiler_outlist(_("武器属性:", ""), art_ptr->brands, list_separator, os);
    spoiler_outlist(_("免疫:", "Immunity to"), art_ptr->immunities, item_separator, os);
    spoiler_outlist(_("耐性:", "Resist"), art_ptr->resistances, item_separator, os);
    spoiler_outlist(_("弱点:", "Vulnerable"), art_ptr->vulnerabilities, item_separator, os);
    spoiler_outlist(_("維持:", "Sustain"), art_ptr->sustenances, item_separator, os);
    spoiler_outlist("", art_ptr->misc_magic, list_separator, os);

    if (!art_ptr->addition.empty()) {
        os << fmt::format(_("{}追加: {}\n", "{}Additional {}\n"), spoiler_indent, art_ptr->addition);
    }

    if (!art_ptr->activation.empty()) {
        os << fmt::format(_("{}発動: {}\n", "{}Activates for {}\n"), spoiler_indent, art_ptr->activation);
    }

    os << fmt::format("{}{}\n\n", spoiler_indent, art_ptr->misc_desc);
}

/*!
 * @brief アーティファクト情報のスポイラー出力を行うメインルーチン
 * @details エラーコードと実際のエラー処理が不一致だが、後でまとめて修正する.
 */
SpoilerOutputResultType spoil_fixed_artifact()
{
    const auto path = path_build(ANGBAND_DIR_USER, "artifact.txt");
    auto ofs = open_ofstream(path);
    if (!ofs) {
        return SpoilerOutputResultType::FILE_OPEN_FAILED;
    }

    std::stringstream ss;
    ss << "Artifact Spoilers for Hengband Version " << AngbandSystem::get_instance().build_version_expression(VersionExpression::FULL);
    spoiler_underline(ss.str(), ofs);
    for (const auto &[tval_list, name] : group_artifact_list) {
        spoiler_blanklines(2, ofs);
        spoiler_underline(name, ofs);
        spoiler_blanklines(1, ofs);

        for (auto tval : tval_list) {
            for (const auto &[fa_id, artifact] : ArtifactList::get_instance()) {
                if (artifact.bi_key.tval() != tval) {
                    continue;
                }

                const auto item = make_fake_artifact(fa_id);
                auto dummy_unique = std::make_unique<PlayerType>();
                auto *const dummy_ptr = dummy_unique.get();
                const auto artifacts_list = object_analyze(dummy_ptr, item);
                spoiler_print_art(&artifacts_list, ofs);
            }
        }
    }

    ofs.close();
    return ofs ? SpoilerOutputResultType::SUCCESSFUL : SpoilerOutputResultType::FILE_CLOSE_FAILED;
}
