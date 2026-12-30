#pragma once
#include "chess.hpp"

namespace bot {
static const int ELO_MIN = 200, ELO_MAX = 2500;
const char* levelName(int elo);
// Позиция должна иметь хотя бы один легальный ход
chess::Move think(const chess::Position& p, int elo, int maxMs);
// оценка с точки зрения ходящего, в best - лучший ход
int analyse(const chess::Position& p, int maxMs, chess::Move& best);
int evaluate(const chess::Position& p); // с точки зрения ходящего
}
