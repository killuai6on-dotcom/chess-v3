#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace chess {

// Фигуры: положительные - белые, отрицательные - чёрные
enum : int { EMPTY = 0, PAWN = 1, KNIGHT = 2, BISHOP = 3, ROOK = 4, QUEEN = 5, KING = 6 };

// Клетки: индекс = ряд*8 + колонка. Ряд 0 = первая горизонталь (белые), колонка 0 = линия a.
struct Move {
    uint8_t from = 0, to = 0;
    int8_t promo = 0; // тип фигуры превращения (2..5) или 0
    bool operator==(const Move& o) const { return from == o.from && to == o.to && promo == o.promo; }
};

struct Position {
    int8_t sq[64];
    bool whiteToMove = true;
    uint8_t castle = 15; // 1=белые O-O, 2=белые O-O-O, 4=чёрные O-O, 8=чёрные O-O-O
    int ep = -1;         // клетка взятия на проходе или -1
    int halfmove = 0, fullmove = 1;

    static Position start();
    static bool fromFen(const std::string& fen, Position& out);
    std::string fen() const;
    std::string key() const; // ключ для повторения позиций

    bool attacked(int square, bool byWhite) const;
    bool inCheck() const;
    void legalMoves(std::vector<Move>& out) const;
    Position apply(const Move& m) const;
    std::string san(const Move& m) const;
    bool insufficientMaterial() const;
    bool hasMatingMaterial(bool white) const;
};

uint64_t perft(const Position& p, int depth);
std::string squareName(int s);

enum class Result { Ongoing, WhiteWins, BlackWins, Draw };
enum class Reason { None, Checkmate, Stalemate, Insufficient, FiftyMove, Repetition, Resign, Timeout, Agreement };

class Game {
public:
    Game();
    void reset(const Position& start = Position::start());
    const Position& current() const { return pos.back(); }
    const std::vector<Position>& positions() const { return pos; }
    const std::vector<Move>& moves() const { return mv; }
    const std::vector<std::string>& sans() const { return san_; }
    std::vector<Move> legal() const;
    bool play(const Move& m); // false если ход нелегален
    bool undo();              // отмена одного полухода
    void resign(bool whiteResigns);
    void agreeDraw();
    void timeout(bool whiteLost);
    Result result() const { return res; }
    Reason reason() const { return why; }
    bool over() const { return res != Result::Ongoing; }

private:
    std::vector<Position> pos;
    std::vector<Move> mv;
    std::vector<std::string> san_;
    Result res = Result::Ongoing;
    Reason why = Reason::None;
    void updateStatus();
};

} // namespace chess
