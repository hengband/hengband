/*!
 * @file lighting-colors-table.h
 * @brief 文字表示の明暗に使う色の対応表
 * @details 外側のキーは元の文字色、内側のキーは FeatureLighting::LITE と FeatureLighting::DARK である。
 */

#pragma once

#include "system/angband.h"
#include "system/terrain/terrain-definition.h"
#include <flat_map>

extern const std::flat_map<TERM_COLOR, std::flat_map<FeatureLighting, TERM_COLOR>> lighting_colours;
