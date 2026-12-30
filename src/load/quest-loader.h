#pragma once

class FloorType;

#include "system/angband.h"
#include <tuple>

errr load_town();
std::tuple<uint16_t, byte> load_quest_info();
void analyze_quests(FloorType &floor, const uint16_t max_quests_load, const byte max_rquests_load);
