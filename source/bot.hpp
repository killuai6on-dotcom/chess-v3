#pragma once
#include "chess.hpp"

namespace bot {
static const int LEVELS = 5;
extern const char* const NAMES[LEVELS];
extern const int RATING[LEVELS];
// Позиция должна иметь хотя бы один легальный ход
chess::Move think(const chess::Position& p, int level, int maxMs);
int evaluate(const chess::Position& p); // с точки зрения ходящего
}
