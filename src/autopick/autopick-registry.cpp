/*!
 * @brief 自動拾いにアイテムを登録する
 * @date 2020/04/26
 * @author Hourier
 */

#include "autopick/autopick-registry.h"
#include "autopick/autopick-entry.h"
#include "autopick/autopick-finder.h"
#include "autopick/autopick-methods-table.h"
#include "autopick/autopick-reader-writer.h"
#include "autopick/autopick-util.h"
#include "core/asking-player.h"
#include "flavor/flavor-describer.h"
#include "io/files-util.h"
#include "object-enchant/item-feeling.h"
#include "perception/object-perception.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "util/angband-files.h"
#include "view/display-messages.h"
#include <string>
#include <utility>
#include <vector>

static const char autoregister_header[] = "?:$AUTOREGISTER";

/*!
 * @brief Clear auto registered lines in the picktype.prf .
 */
static bool clear_auto_register(std::string_view player_base_name)
{
    const auto path_pref = search_pickpref_path(player_base_name);
    if (path_pref.empty()) {
        return true;
    }
    auto *pref_fff = angband_fopen(path_pref, FileOpenMode::READ);
    if (!pref_fff) {
        return true;
    }

    // 書き戻す行 (自動登録の部分より前の行)
    std::vector<std::string> kept_lines;
    auto autoregister = false;
    auto num = 0;
    while (true) {
        auto buf = angband_fgets(pref_fff, MAX_LINELEN);
        if (!buf) {
            break;
        }

        if (autoregister) {
            if (!buf->starts_with('#') && !buf->starts_with('?')) {
                num++;
            }
            continue;
        }

        if (streq(*buf, autoregister_header)) {
            autoregister = true;
        } else {
            kept_lines.push_back(std::move(*buf));
        }
    }

    angband_fclose(pref_fff);

    bool okay = true;
    if (num) {
        msg_print(_("以前のキャラクター用の自動設定({}行)が残っています。", "Auto registered lines ({} lines) for previous character are remaining."), num);
        constexpr auto mes = _("古い設定行は削除します。よろしいですか？", "These lines will be deleted.  Are you sure? ");

        if (!input_check(mes)) {
            okay = false;
            autoregister = false;

            msg_print(_("エディタのカット&ペースト等を使って必要な行を避難してください。", "Use cut & paste of auto picker editor (_) to keep old prefs."));
        }
    }

    if (!autoregister) {
        return okay;
    }

    auto ofs = open_ofstream(path_pref);
    if (!ofs) {
        msg_print(_("{} を開くことができませんでした。", "Failed to open {}."), path_pref.string());
        msg_erase();
        return false;
    }

    for (const auto &line : kept_lines) {
        ofs << line << '\n';
    }

    ofs.close();
    if (!ofs) {
        msg_print(_("ファイル {} に書き込めませんでした。", "Failed to write file {}."), path_pref.string());
        msg_erase();
        return false;
    }

    return okay;
}

/*!
 * @brief Automatically register an auto-destroy preference line
 */
bool autopick_autoregister(PlayerType *player_ptr, const ItemEntity *o_ptr)
{
    autopick_type an_entry, *entry = &an_entry;
    int autopick_registered = find_autopick_list(player_ptr, o_ptr);
    if (autopick_registered != -1) {
        std::string_view what;
        const auto &act = autopick_list[autopick_registered].action;
        if (act.has(AutopickMethod::AUTOPICK)) {
            what = _("自動で拾う", "auto-pickup");
        } else if (act.has(AutopickMethod::AUTODESTROY)) {
            what = _("自動破壊する", "auto-destroy");
        } else if (act.has(AutopickMethod::NOT_AUTOPICK)) {
            what = _("放置する", "leave on floor");
        } else {
            what = _("確認して拾う", "query auto-pickup");
        }

        msg_print(_("そのアイテムは既に{}ように設定されています。", "The object is already registered to {}."), what);
        return false;
    }

    if ((o_ptr->is_known() && o_ptr->is_fixed_or_random_artifact()) || (o_ptr->has_identification_flag(IdentificationFlag::SENSE) && (o_ptr->feeling == FEEL_TERRIBLE || o_ptr->feeling == FEEL_SPECIAL))) {
        const auto item_name = describe_flavor(player_ptr, *o_ptr, 0);
        msg_print(_("{}は破壊不能だ。", "You cannot auto-destroy {}."), item_name);
        return false;
    }

    if (!player_ptr->autopick_autoregister) {
        if (!clear_auto_register(player_ptr->base_name)) {
            return false;
        }
    }

    const auto path_pref = search_pickpref_path(player_ptr->base_name);
    auto *pref_fff = !path_pref.empty() ? angband_fopen(path_pref, FileOpenMode::READ) : nullptr;

    if (pref_fff) {
        while (true) {
            const auto buf = angband_fgets(pref_fff, MAX_LINELEN);
            if (!buf) {
                player_ptr->autopick_autoregister = false;
                break;
            }

            if (streq(*buf, autoregister_header)) {
                player_ptr->autopick_autoregister = true;
                break;
            }
        }

        fclose(pref_fff);
    } else {
        /*
         * File could not be opened for reading.  Assume header not
         * present.
         */
        player_ptr->autopick_autoregister = false;
    }

    /* If file was not there.  Create one specific to the player. */
    const auto path_pref_append = !path_pref.empty() ? path_pref : path_build(ANGBAND_DIR_USER, pickpref_filename(player_ptr->base_name, PickType::WITH_PNAME));
    const AppendRollback rollback(path_pref_append);
    auto ofs = open_ofstream(path_pref_append, std::ios::app);
    if (!ofs) {
        msg_print(_("{} を開くことができませんでした。", "Failed to open {}."), path_pref_append.string());
        msg_erase();
        return false;
    }

    if (!player_ptr->autopick_autoregister) {
        ofs << autoregister_header << '\n';
        ofs << _("# *警告!!* 以降の行は自動登録されたものです。", "# *Warning!* The lines below will be deleted later.") << '\n';
        ofs << _("# 後で自動的に削除されますので、必要な行は上の方へ移動しておいてください。", "# Keep it by cut & paste if you need these lines for future characters.") << '\n';
    }

    autopick_entry_from_object(player_ptr, entry, o_ptr);
    entry->action.clear();
    entry->action.set(AutopickMethod::AUTODESTROY);
    ofs << autopick_line_from_entry(*entry) << '\n';
    ofs.close();
    if (!ofs) {
        // 見出しの書きかけが残ると、次の登録の見出しと一続きの行になって見出しと一致しなくなるので、追記した分を取り消す
        rollback.rollback();
        msg_print(_("ファイル {} に書き込めませんでした。", "Failed to write file {}."), path_pref_append.string());
        msg_erase();
        return false;
    }

    // 書き込めたときだけ、見出しを書いた印と登録を覚える。
    // 書けなかったときは追記した分を取り消してあるので、次の登録で見出しから書き直す
    // (印を先に立てると、見出しが書けなかったときに次の登録の行が見出しの無い利用者の行になってしまう)
    player_ptr->autopick_autoregister = true;
    autopick_list.push_back(*entry);
    return true;
}
