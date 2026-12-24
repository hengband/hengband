/*!
 * @file lighting-level-table.cpp
 * @brief 照明状態の表示名
 */

#include "knowledge/lighting-level-table.h"

const std::flat_map<FeatureLighting, concptr> lighting_level_str{
    { FeatureLighting::STANDARD, _("標準色", "standard") },
    { FeatureLighting::LITE, _("明色", "brightly lit") },
    { FeatureLighting::DARK, _("暗色", "darkened") },
};
