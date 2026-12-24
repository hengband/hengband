#pragma once

#include "system/angband.h"
#include "system/terrain/terrain-definition.h"
#include "view/display-symbol.h"
#include <string>
#include <string_view>
#include <vector>

class DisplaySymbol;
class TempFile;
class DisplaySymbolsClipboard {
public:
    DisplaySymbolsClipboard(const DisplaySymbolsClipboard &) = delete;
    DisplaySymbolsClipboard(DisplaySymbolsClipboard &&) = delete;
    DisplaySymbolsClipboard &operator=(const DisplaySymbolsClipboard &) = delete;
    DisplaySymbolsClipboard &operator=(DisplaySymbolsClipboard &&) = delete;
    ~DisplaySymbolsClipboard() = default;

    static DisplaySymbolsClipboard &get_instance();

    DisplaySymbol symbol;
    std::flat_map<FeatureLighting, DisplaySymbol> symbols = make_terrain_symbols();

    void reset_symbols();
    void set_symbol(const std::flat_map<FeatureLighting, DisplaySymbol> &symbol_configs);

private:
    DisplaySymbolsClipboard() = default;
    static DisplaySymbolsClipboard instance;
};

byte calc_visual_list_char_left(char character);
bool visual_mode_command(char ch, bool *visual_list_ptr, int height, int width,
    TERM_COLOR *attr_top_ptr, byte *char_left_ptr,
    TERM_COLOR *cur_attr_ptr, char *cur_char_ptr, bool *need_redraw);

void show_temp_file(std::string_view player_name, TempFile &file, std::string_view title);
void browser_cursor(char ch, int *column, IDX *grp_cur, int grp_cnt, IDX *list_cur, int list_cnt);
void display_group_list(int wid, int per_page, const std::vector<short> &grp_idx, const std::vector<std::string> &group_text, int grp_cur, int grp_top);
void display_visual_list(int col, int row, int height, int width, TERM_COLOR attr_top, byte char_left);
void place_visual_list_cursor(TERM_LEN col, TERM_LEN row, TERM_COLOR a, byte c, TERM_COLOR attr_top, byte char_left);
