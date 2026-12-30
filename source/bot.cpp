// Простой шахматный движок: альфа-бета, итеративное углубление, форсированные взятия
#include "bot.hpp"
#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace bot {
using namespace chess;

const char* levelName(int e) {
    return e < 600 ? "Новичок" : e < 1000 ? "Любитель" : e < 1500 ? "Игрок" : e < 2000 ? "Сильный" : e < 2300 ? "Эксперт" : "Мастер";
}
static const int VAL[7] = {0, 100, 320, 330, 500, 900, 0};
static const int MATE = 100000;

static std::chrono::steady_clock::time_point deadline;
static bool stopped;
static unsigned nodes;

int evaluate(const Position& p) {
    int score = 0, material = 0;
    for (int i = 0; i < 64; i++) {
        int t = std::abs(p.sq[i]);
        if (t > PAWN && t < KING) material += VAL[t];
    }
    bool endgame = material <= 2600;
    for (int i = 0; i < 64; i++) {
        int pc = p.sq[i];
        if (!pc) continue;
        int t = std::abs(pc), f = i & 7, r = pc > 0 ? i >> 3 : 7 - (i >> 3);
        int center = 6 - (std::abs(2 * f - 7) + std::abs(2 * r - 7)) / 2; // от -1 до 5
        int v = VAL[t];
        if (t == PAWN) v += (r - 1) * (endgame ? 14 : 4) + ((f == 3 || f == 4) && r >= 3 ? 20 : 0);
        else if (t == KNIGHT) v += center * 10 - (r == 0 ? 20 : 0);
        else if (t == BISHOP) v += center * 6 - (r == 0 ? 15 : 0);
        else if (t == ROOK) v += r == 6 ? 25 : 0;
        else if (t == QUEEN) v += center * 2;
        else v += endgame ? center * 12 : -r * 25 + (f <= 2 || f >= 6 ? 30 : 0);
        score += pc > 0 ? v : -v;
    }
    return p.whiteToMove ? score : -score;
}

static int order(const Position& p, const Move& m) {
    int victim = std::abs(p.sq[m.to]);
    return (victim ? 10 * VAL[victim] - VAL[std::abs(p.sq[m.from])] / 10 : 0) + (m.promo ? VAL[m.promo] : 0);
}
static void sortMoves(const Position& p, std::vector<Move>& v) {
    std::stable_sort(v.begin(), v.end(), [&](const Move& a, const Move& b) { return order(p, a) > order(p, b); });
}
static bool timeUp() {
    if ((++nodes & 255) == 0 && std::chrono::steady_clock::now() > deadline) stopped = true;
    return stopped;
}

static int quiet(const Position& p, int alpha, int beta, int depth) {
    if (timeUp()) return 0;
    int stand = evaluate(p);
    if (stand >= beta || depth == 0) return stand;
    alpha = std::max(alpha, stand);
    std::vector<Move> v;
    p.legalMoves(v);
    sortMoves(p, v);
    for (auto& m : v) {
        if (!p.sq[m.to] && !m.promo) continue;
        int s = -quiet(p.apply(m), -beta, -alpha, depth - 1);
        if (s >= beta) return s;
        alpha = std::max(alpha, s);
    }
    return alpha;
}

static int search(const Position& p, int depth, int alpha, int beta, int ply) {
    if (timeUp()) return 0;
    std::vector<Move> v;
    p.legalMoves(v);
    if (v.empty()) return p.inCheck() ? -MATE + ply : 0;
    if (p.halfmove >= 100 || p.insufficientMaterial()) return 0;
    if (depth <= 0) return quiet(p, alpha, beta, 4);
    sortMoves(p, v);
    for (auto& m : v) {
        int s = -search(p.apply(m), depth - 1, -beta, -alpha, ply + 1);
        if (s >= beta) return s;
        alpha = std::max(alpha, s);
    }
    return alpha;
}

Move think(const Position& p, int elo, int maxMs) {
    std::vector<Move> v;
    p.legalMoves(v);
    // слабые уровни иногда делают случайный ход
    if (elo < 900 && std::rand() % 1400 < 900 - elo) return v[std::rand() % v.size()];
    sortMoves(p, v);
    const int maxDepth = elo < 500 ? 1 : elo < 900 ? 2 : elo < 1400 ? 3 : elo < 1900 ? 4 : elo < 2200 ? 6 : 10;
    const int noise = std::max(0, (1900 - elo) / 7);
    deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(maxMs);
    stopped = false;
    Move best = v[0];
    for (int d = 1; d <= maxDepth && !stopped; d++) {
        int bestScore = -2 * MATE, alpha = -2 * MATE;
        Move cur = v[0];
        for (auto& m : v) {
            int s = -search(p.apply(m), d - 1, -2 * MATE, noise ? 2 * MATE : -alpha, 1);
            if (stopped) break;
            if (noise) s += std::rand() % (noise + 1);
            if (s > bestScore) { bestScore = s; cur = m; }
            alpha = std::max(alpha, s);
        }
        if (bestScore > -2 * MATE) best = cur; // учитываем и частично просчитанную глубину
        auto it = std::find(v.begin(), v.end(), best);
        std::rotate(v.begin(), it, it + 1);
    }
    return best;
}
int analyse(const Position& p, int maxMs, Move& best) {
    std::vector<Move> v;
    p.legalMoves(v);
    best = Move();
    if (v.empty()) return p.inCheck() ? -MATE : 0;
    if (p.insufficientMaterial()) return 0;
    sortMoves(p, v);
    deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(maxMs);
    stopped = false;
    int score = evaluate(p);
    best = v[0];
    for (int d = 1; d <= 4 && !stopped; d++) {
        int alpha = -2 * MATE;
        Move cur = v[0];
        for (auto& m : v) {
            int sc = -search(p.apply(m), d - 1, -2 * MATE, -alpha, 1);
            if (stopped) break;
            if (sc > alpha) { alpha = sc; cur = m; }
        }
        if (!stopped) {
            best = cur;
            score = alpha;
            auto it = std::find(v.begin(), v.end(), best);
            std::rotate(v.begin(), it, it + 1);
        }
    }
    return score;
}
}
