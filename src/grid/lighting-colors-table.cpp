/*!
 * @file lighting-colors-table.cpp
 * @brief 文字表示の明暗に使う色の対応表
 */

#include "grid/lighting-colors-table.h"
#include "system/terrain/terrain-definition.h"
#include "term/term-color-types.h"

const std::flat_map<TERM_COLOR, std::flat_map<FeatureLighting, TERM_COLOR>> lighting_colours{
    { TERM_DARK, { { FeatureLighting::LITE, TERM_L_DARK }, { FeatureLighting::DARK, TERM_DARK } } },
    { TERM_WHITE, { { FeatureLighting::LITE, TERM_YELLOW }, { FeatureLighting::DARK, TERM_SLATE } } },
    { TERM_SLATE, { { FeatureLighting::LITE, TERM_WHITE }, { FeatureLighting::DARK, TERM_L_DARK } } },
    { TERM_ORANGE, { { FeatureLighting::LITE, TERM_L_UMBER }, { FeatureLighting::DARK, TERM_UMBER } } },
    { TERM_RED, { { FeatureLighting::LITE, TERM_RED }, { FeatureLighting::DARK, TERM_RED } } },
    { TERM_GREEN, { { FeatureLighting::LITE, TERM_L_GREEN }, { FeatureLighting::DARK, TERM_GREEN } } },
    { TERM_BLUE, { { FeatureLighting::LITE, TERM_BLUE }, { FeatureLighting::DARK, TERM_BLUE } } },
    { TERM_UMBER, { { FeatureLighting::LITE, TERM_L_UMBER }, { FeatureLighting::DARK, TERM_RED } } },
    { TERM_L_DARK, { { FeatureLighting::LITE, TERM_SLATE }, { FeatureLighting::DARK, TERM_L_DARK } } },
    { TERM_L_WHITE, { { FeatureLighting::LITE, TERM_WHITE }, { FeatureLighting::DARK, TERM_SLATE } } },
    { TERM_VIOLET, { { FeatureLighting::LITE, TERM_L_RED }, { FeatureLighting::DARK, TERM_BLUE } } },
    { TERM_YELLOW, { { FeatureLighting::LITE, TERM_YELLOW }, { FeatureLighting::DARK, TERM_ORANGE } } },
    { TERM_L_RED, { { FeatureLighting::LITE, TERM_L_RED }, { FeatureLighting::DARK, TERM_L_RED } } },
    { TERM_L_GREEN, { { FeatureLighting::LITE, TERM_L_GREEN }, { FeatureLighting::DARK, TERM_GREEN } } },
    { TERM_L_BLUE, { { FeatureLighting::LITE, TERM_L_BLUE }, { FeatureLighting::DARK, TERM_L_BLUE } } },
    { TERM_L_UMBER, { { FeatureLighting::LITE, TERM_L_UMBER }, { FeatureLighting::DARK, TERM_UMBER } } },
};
