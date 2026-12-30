#pragma once

class FloorType;

enum class MonraceId : short;
class PlayerType;
bool exchange_cash(PlayerType *player_ptr);
void today_target();
void tsuchinoko();
void show_bounty();
void determine_daily_bounty(const FloorType &floor);
void determine_bounty_uniques(const FloorType &floor);
