#include "wizard/monster-info-spoiler.h"
#include "io/files-util.h"
#include "locale/multibyte-char.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "util/angband-files.h"
#include "util/buffer-shaper.h"
#include "util/enum-converter.h"
#include "util/finalizer.h"
#include "view/display-lore.h"
#include "wizard/spoiler-util.h"
#include <algorithm>
#include <fmt/format.h>

/*!
 * @brief シンボル職の記述名を返す
 * @param monrace モンスター種族の構造体ポインタ
 * @return シンボル職の記述名
 * @todo MonraceDefinition のオブジェクトメソッドへ繰り込む
 */
static std::string attr_to_text(const MonraceDefinition &monrace)
{
    if (monrace.visual_flags.has(MonsterVisualType::CLEAR_COLOR)) {
        return _("透明な", "Clear");
    }

    if (monrace.visual_flags.has(MonsterVisualType::MULTI_COLOR)) {
        return _("万色の", "Multi");
    }

    if (monrace.visual_flags.has(MonsterVisualType::RANDOM_COLOR)) {
        return _("準ランダムな", "S.Rand");
    }

    switch (monrace.symbol_definition.color) {
    case TERM_DARK:
        return _("黒い", "Dark");
    case TERM_WHITE:
        return _("白い", "White");
    case TERM_SLATE:
        return _("青灰色の", "Slate");
    case TERM_ORANGE:
        return _("オレンジの", "Orange");
    case TERM_RED:
        return _("赤い", "Red");
    case TERM_GREEN:
        return _("緑の", "Green");
    case TERM_BLUE:
        return _("青い", "Blue");
    case TERM_UMBER:
        return _("琥珀色の", "Umber");
    case TERM_L_DARK:
        return _("灰色の", "L.Dark");
    case TERM_L_WHITE:
        return _("明るい青灰色の", "L.Slate");
    case TERM_VIOLET:
        return _("紫の", "Violet");
    case TERM_YELLOW:
        return _("黄色の", "Yellow");
    case TERM_L_RED:
        return _("明るい赤の", "L.Red");
    case TERM_L_GREEN:
        return _("明るい緑の", "L.Green");
    case TERM_L_BLUE:
        return _("明るい青の", "L.Blue");
    case TERM_L_UMBER:
        return _("明るい琥珀色の", "L.Umber");
    }

    return _("変な色の", "Icky");
}

SpoilerOutputResultType spoil_mon_desc(std::string_view filename, std::function<bool(const MonraceDefinition &)> filter_monster)
{
    const auto path = path_build(ANGBAND_DIR_USER, filename);
    auto ofs = open_ofstream(path);
    if (!ofs) {
        return SpoilerOutputResultType::FILE_OPEN_FAILED;
    }

    constexpr auto fmt_version = "Monster Spoilers for {}\n";
    ofs << fmt::format(fmt_version, AngbandSystem::get_instance().build_version_expression(VersionExpression::FULL));
    ofs << "------------------------------------------\n\n";
    constexpr auto fmt_line = "{:<45}{:>4} {:>4} {:>4} {:>7} {:>7}  {:>19}\n";
    ofs << fmt::format(fmt_line, "Name", "Lev", "Rar", "Spd", "Hp", "Ac", "Visual Info");
    ofs << fmt::format(fmt_line, std::string(45, '-'), "---", "---", "---", "-----", "-----", "-------------------");

    const auto &monraces = MonraceList::get_instance();
    std::vector<MonraceId> monrace_ids = monraces.get_valid_monrace_ids();
    std::stable_sort(monrace_ids.begin(), monrace_ids.end(), [&monraces](auto x, auto y) { return monraces.order(x, y); });
    for (auto monrace_id : monrace_ids) {
        const auto &monrace = monraces.get_monrace(monrace_id);
        if (filter_monster && !filter_monster(monrace)) {
            continue;
        }

        if (monrace.misc_flags.has(MonsterMiscType::KAGE)) {
            continue;
        }

        // shape_buffer() は表示幅 maxlen - 1 桁ごとに区切るので、名前の欄の幅 + 1 を渡す
        const auto name = shape_buffer(monrace.name, 40 + 1);
        std::string nam;
        if (monrace.kind_flags.has(MonsterKindType::UNIQUE)) {
            nam = "[U] ";
        } else if (monrace.population_flags.has(MonsterPopulationType::NAZGUL)) {
            nam = "[N] ";
        } else {
            nam = _("    ", "The ");
        }
        nam.append(name.front());

        const auto lev = fmt::format("{}", monrace.level);
        const auto rar = fmt::format("{}", monrace.rarity);
        const auto spd = fmt::format("{:+}", monrace.speed - STANDARD_SPEED);
        const auto ac = fmt::format("{}", monrace.ac);
        std::string hp;
        if (monrace.misc_flags.has(MonsterMiscType::FORCE_MAXHP) || (monrace.hit_dice.sides == 1)) {
            hp = fmt::format("{}", monrace.hit_dice.maxroll());
        } else {
            hp = monrace.hit_dice.to_string();
        }

        const auto symbol = fmt::format("{} '{:c}'", attr_to_text(monrace), monrace.symbol_definition.character);
        const auto line = fmt::format(fmt_line, str_prefix_by_width(nam, 45), lev, rar, spd, hp, ac, str_prefix_by_width(symbol, 19));
        ofs << line;

        for (auto i = 1U; i < name.size(); ++i) {
            ofs << fmt::format("    {}\n", name[i]);
        }
    }

    ofs << '\n';
    ofs.close();
    return ofs ? SpoilerOutputResultType::SUCCESSFUL : SpoilerOutputResultType::FILE_CLOSE_FAILED;
}

//! モンスターの詳細の書き出し先。roff_func() は関数ポインタで渡すので、spoil_mon_info() の間だけここで書き出し先を渡す
static std::ostream *mon_info_stream = nullptr;

/*!
 * @brief 関数ポインタ用の出力関数 /
 * Hook function used in spoil_mon_info()
 * @param attr 未使用
 * @param str 文字列参照ポインタ
 */
static void roff_func(TERM_COLOR attr, std::string_view str)
{
    (void)attr;
    spoil_out(*mon_info_stream, str);
}

/*!
 * @brief モンスター詳細情報をスポイラー出力するメインルーチン /
 * Create a spoiler file for monsters (-SHAWN-)
 * @param fname ファイル名
 */
SpoilerOutputResultType spoil_mon_info()
{
    const auto path = path_build(ANGBAND_DIR_USER, "mon-info.txt");
    auto ofs = open_ofstream(path);
    if (!ofs) {
        return SpoilerOutputResultType::FILE_OPEN_FAILED;
    }

    mon_info_stream = &ofs;
    const auto reset_stream = util::make_finalizer([] { mon_info_stream = nullptr; });
    constexpr auto fmt_version = "Monster Spoilers for {}\n";
    spoil_out(ofs, fmt::format(fmt_version, AngbandSystem::get_instance().build_version_expression(VersionExpression::FULL)));
    spoil_out(ofs, "------------------------------------------\n\n");

    const auto &monraces = MonraceList::get_instance();
    std::vector<MonraceId> monrace_ids = monraces.get_valid_monrace_ids();
    std::stable_sort(monrace_ids.begin(), monrace_ids.end(), [&monraces](auto x, auto y) { return monraces.order(x, y); });
    for (auto monrace_id : monrace_ids) {
        const auto &monrace = monraces.get_monrace(monrace_id);
        if (monrace.kind_flags.has(MonsterKindType::UNIQUE)) {
            spoil_out(ofs, "[U] ");
        } else if (monrace.population_flags.has(MonsterPopulationType::NAZGUL)) {
            spoil_out(ofs, "[N] ");
        }

        spoil_out(ofs, fmt::format(_("{}/{}  (", "{}{} ("), monrace.name, _(monrace.name.en_string(), ""))); /* ---)--- */
        spoil_out(ofs, attr_to_text(monrace));
        spoil_out(ofs, fmt::format(" '{}')\n", monrace.symbol_definition.character));
        spoil_out(ofs, "=== ");
        spoil_out(ofs, fmt::format("Num:{}  ", enum2i(monrace_id)));
        spoil_out(ofs, fmt::format("Lev:{}  ", monrace.level));
        spoil_out(ofs, fmt::format("Rar:{}  ", monrace.rarity));
        spoil_out(ofs, fmt::format("Spd:{:+}  ", monrace.speed - STANDARD_SPEED));
        if (monrace.misc_flags.has(MonsterMiscType::FORCE_MAXHP) || (monrace.hit_dice.sides == 1)) {
            spoil_out(ofs, fmt::format("Hp:{}  ", monrace.hit_dice.maxroll()));
        } else {
            spoil_out(ofs, fmt::format("Hp:{}  ", monrace.hit_dice.to_string()));
        }

        spoil_out(ofs, fmt::format("Ac:{}  ", monrace.ac));
        spoil_out(ofs, fmt::format("Exp:{}\n", monrace.mexp));
        output_monster_spoiler(monrace_id, roff_func);
        spoil_out(ofs, {}, true);
    }

    ofs.close();
    return ofs ? SpoilerOutputResultType::SUCCESSFUL : SpoilerOutputResultType::FILE_CLOSE_FAILED;
}
