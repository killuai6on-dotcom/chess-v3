#include "chess.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace chess {

static inline int rk(int s) { return s >> 3; }
static inline int fl(int s) { return s & 7; }
static inline bool isWhite(int p) { return p > 0; }

std::string squareName(int s) {
    std::string r;
    r += char('a' + fl(s));
    r += char('1' + rk(s));
    return r;
}

Position Position::start() {
    Position p;
    std::memset(p.sq, 0, sizeof(p.sq));
    const int back[8] = {ROOK, KNIGHT, BISHOP, QUEEN, KING, BISHOP, KNIGHT, ROOK};
    for (int f = 0; f < 8; f++) {
        p.sq[f] = back[f];
        p.sq[8 + f] = PAWN;
        p.sq[48 + f] = -PAWN;
        p.sq[56 + f] = -back[f];
    }
    p.whiteToMove = true;
    p.castle = 15;
    p.ep = -1;
    p.halfmove = 0;
    p.fullmove = 1;
    return p;
}

bool Position::fromFen(const std::string& fen, Position& out) {
    std::istringstream ss(fen);
    std::string board, side, cas, ep;
    int hm = 0, fm = 1;
    if (!(ss >> board >> side >> cas >> ep)) return false;
    ss >> hm >> fm;
    Position p;
    std::memset(p.sq, 0, sizeof(p.sq));
    int r = 7, f = 0;
    for (char c : board) {
        if (c == '/') { r--; f = 0; continue; }
        if (std::isdigit((unsigned char)c)) { f += c - '0'; continue; }
        if (r < 0 || f > 7) return false;
        int t = 0;
        switch (std::tolower((unsigned char)c)) {
            case 'p': t = PAWN; break; case 'n': t = KNIGHT; break; case 'b': t = BISHOP; break;
            case 'r': t = ROOK; break; case 'q': t = QUEEN; break; case 'k': t = KING; break;
            default: return false;
        }
        p.sq[r * 8 + f] = std::isupper((unsigned char)c) ? t : -t;
        f++;
    }
    p.whiteToMove = (side == "w");
    p.castle = 0;
    for (char c : cas) {
        if (c == 'K') p.castle |= 1; else if (c == 'Q') p.castle |= 2;
        else if (c == 'k') p.castle |= 4; else if (c == 'q') p.castle |= 8;
    }
    p.ep = -1;
    if (ep.size() == 2 && ep[0] >= 'a' && ep[0] <= 'h') p.ep = (ep[1] - '1') * 8 + (ep[0] - 'a');
    p.halfmove = hm;
    p.fullmove = fm;
    out = p;
    return true;
}

std::string Position::fen() const {
    std::string s;
    const char* wp = ".PNBRQK";
    for (int r = 7; r >= 0; r--) {
        int empty = 0;
        for (int f = 0; f < 8; f++) {
            int p = sq[r * 8 + f];
            if (!p) { empty++; continue; }
            if (empty) { s += char('0' + empty); empty = 0; }
            char c = wp[std::abs(p)];
            s += p > 0 ? c : (char)std::tolower(c);
        }
        if (empty) s += char('0' + empty);
        if (r) s += '/';
    }
    s += whiteToMove ? " w " : " b ";
    std::string c;
    if (castle & 1) c += 'K';
    if (castle & 2) c += 'Q';
    if (castle & 4) c += 'k';
    if (castle & 8) c += 'q';
    s += c.empty() ? "-" : c;
    s += ' ';
    s += ep < 0 ? "-" : squareName(ep);
    s += ' ' + std::to_string(halfmove) + ' ' + std::to_string(fullmove);
    return s;
}

std::string Position::key() const {
    // Взятие на проходе учитывается только если оно реально возможно
    Position q = *this;
    if (q.ep >= 0) {
        bool can = false;
        int dir = whiteToMove ? -1 : 1;
        for (int df = -1; df <= 1; df += 2) {
            int f = fl(ep) + df, r = rk(ep) + dir;
            if (f < 0 || f > 7 || r < 0 || r > 7) continue;
            if (sq[r * 8 + f] == (whiteToMove ? PAWN : -PAWN)) can = true;
        }
        if (!can) q.ep = -1;
    }
    std::string f = q.fen();
    // убрать счётчики ходов
    size_t pos = f.rfind(' ');
    pos = f.rfind(' ', pos - 1);
    return f.substr(0, pos);
}

bool Position::attacked(int s, bool byWhite) const {
    int r = rk(s), f = fl(s);
    // пешки
    int pr = byWhite ? r - 1 : r + 1;
    if (pr >= 0 && pr < 8) {
        for (int df = -1; df <= 1; df += 2) {
            int pf = f + df;
            if (pf >= 0 && pf < 8 && sq[pr * 8 + pf] == (byWhite ? PAWN : -PAWN)) return true;
        }
    }
    // кони
    static const int kn[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
    for (auto& d : kn) {
        int nr = r + d[0], nf = f + d[1];
        if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
        if (sq[nr * 8 + nf] == (byWhite ? KNIGHT : -KNIGHT)) return true;
    }
    // король
    for (int dr = -1; dr <= 1; dr++)
        for (int df = -1; df <= 1; df++) {
            if (!dr && !df) continue;
            int nr = r + dr, nf = f + df;
            if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
            if (sq[nr * 8 + nf] == (byWhite ? KING : -KING)) return true;
        }
    // дальнобойные
    static const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    for (int i = 0; i < 8; i++) {
        bool diag = i >= 4;
        int nr = r + dirs[i][0], nf = f + dirs[i][1];
        while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            int p = sq[nr * 8 + nf];
            if (p) {
                if ((p > 0) == byWhite) {
                    int t = std::abs(p);
                    if (t == QUEEN || (diag && t == BISHOP) || (!diag && t == ROOK)) return true;
                }
                break;
            }
            nr += dirs[i][0];
            nf += dirs[i][1];
        }
    }
    return false;
}

bool Position::inCheck() const {
    int k = whiteToMove ? KING : -KING;
    for (int i = 0; i < 64; i++)
        if (sq[i] == k) return attacked(i, !whiteToMove);
    return false;
}

static void addPawnMove(std::vector<Move>& out, int from, int to, bool promo) {
    if (promo) {
        for (int t : {QUEEN, ROOK, BISHOP, KNIGHT}) out.push_back({(uint8_t)from, (uint8_t)to, (int8_t)t});
    } else {
        out.push_back({(uint8_t)from, (uint8_t)to, 0});
    }
}

void Position::legalMoves(std::vector<Move>& out) const {
    out.clear();
    std::vector<Move> pseudo;
    pseudo.reserve(64);
    bool w = whiteToMove;
    static const int kn[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
    static const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

    for (int s = 0; s < 64; s++) {
        int p = sq[s];
        if (!p || (p > 0) != w) continue;
        int t = std::abs(p), r = rk(s), f = fl(s);
        if (t == PAWN) {
            int dir = w ? 1 : -1;
            int startRank = w ? 1 : 6, promoRank = w ? 7 : 0;
            int nr = r + dir;
            if (nr < 0 || nr > 7) continue;
            if (!sq[nr * 8 + f]) {
                addPawnMove(pseudo, s, nr * 8 + f, nr == promoRank);
                if (r == startRank && !sq[(r + 2 * dir) * 8 + f])
                    pseudo.push_back({(uint8_t)s, (uint8_t)((r + 2 * dir) * 8 + f), 0});
            }
            for (int df = -1; df <= 1; df += 2) {
                int nf = f + df;
                if (nf < 0 || nf > 7) continue;
                int to = nr * 8 + nf, q = sq[to];
                if ((q && (q > 0) != w) || to == ep) {
                    if (to == ep && q) continue;
                    addPawnMove(pseudo, s, to, nr == promoRank);
                }
            }
        } else if (t == KNIGHT) {
            for (auto& d : kn) {
                int nr = r + d[0], nf = f + d[1];
                if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
                int q = sq[nr * 8 + nf];
                if (!q || (q > 0) != w) pseudo.push_back({(uint8_t)s, (uint8_t)(nr * 8 + nf), 0});
            }
        } else if (t == KING) {
            for (int dr = -1; dr <= 1; dr++)
                for (int df = -1; df <= 1; df++) {
                    if (!dr && !df) continue;
                    int nr = r + dr, nf = f + df;
                    if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
                    int q = sq[nr * 8 + nf];
                    if (!q || (q > 0) != w) pseudo.push_back({(uint8_t)s, (uint8_t)(nr * 8 + nf), 0});
                }
            // рокировка
            int home = w ? 4 : 60;
            if (s == home && !attacked(home, !w)) {
                int ks = w ? 1 : 4, qs = w ? 2 : 8;
                int rook = w ? ROOK : -ROOK;
                if ((castle & ks) && sq[home + 3] == rook && !sq[home + 1] && !sq[home + 2] &&
                    !attacked(home + 1, !w) && !attacked(home + 2, !w))
                    pseudo.push_back({(uint8_t)home, (uint8_t)(home + 2), 0});
                if ((castle & qs) && sq[home - 4] == rook && !sq[home - 1] && !sq[home - 2] && !sq[home - 3] &&
                    !attacked(home - 1, !w) && !attacked(home - 2, !w))
                    pseudo.push_back({(uint8_t)home, (uint8_t)(home - 2), 0});
            }
        } else {
            int from = (t == ROOK) ? 0 : (t == BISHOP ? 4 : 0);
            int to = (t == ROOK) ? 4 : 8;
            for (int i = from; i < to; i++) {
                int nr = r + dirs[i][0], nf = f + dirs[i][1];
                while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
                    int q = sq[nr * 8 + nf];
                    if (!q) pseudo.push_back({(uint8_t)s, (uint8_t)(nr * 8 + nf), 0});
                    else {
                        if ((q > 0) != w) pseudo.push_back({(uint8_t)s, (uint8_t)(nr * 8 + nf), 0});
                        break;
                    }
                    nr += dirs[i][0];
                    nf += dirs[i][1];
                }
            }
        }
    }
    // фильтр: свой король не должен остаться под боем
    for (auto& m : pseudo) {
        Position n = apply(m);
        int k = w ? KING : -KING;
        int ks = -1;
        for (int i = 0; i < 64; i++) if (n.sq[i] == k) { ks = i; break; }
        if (ks >= 0 && !n.attacked(ks, !w)) out.push_back(m);
    }
}

Position Position::apply(const Move& m) const {
    Position n = *this;
    int p = n.sq[m.from];
    int t = std::abs(p);
    bool w = p > 0;
    bool capture = n.sq[m.to] != 0;
    n.ep = -1;
    // взятие на проходе
    if (t == PAWN && m.to == ep && !capture && fl(m.from) != fl(m.to)) {
        n.sq[w ? m.to - 8 : m.to + 8] = 0;
        capture = true;
    }
    n.sq[m.to] = (int8_t)p;
    n.sq[m.from] = 0;
    if (t == PAWN && std::abs(rk(m.to) - rk(m.from)) == 2) n.ep = (m.from + m.to) / 2;
    if (m.promo) n.sq[m.to] = (int8_t)(w ? m.promo : -m.promo);
    // рокировка: двигаем ладью
    if (t == KING && std::abs(fl(m.to) - fl(m.from)) == 2) {
        if (m.to > m.from) { n.sq[m.from + 1] = n.sq[m.from + 3]; n.sq[m.from + 3] = 0; }
        else { n.sq[m.from - 1] = n.sq[m.from - 4]; n.sq[m.from - 4] = 0; }
    }
    // права на рокировку
    if (t == KING) n.castle &= w ? ~3 : ~12;
    auto touch = [&](int s) {
        if (s == 0) n.castle &= ~2;
        if (s == 7) n.castle &= ~1;
        if (s == 56) n.castle &= ~8;
        if (s == 63) n.castle &= ~4;
    };
    touch(m.from);
    touch(m.to);
    n.halfmove = (t == PAWN || capture) ? 0 : n.halfmove + 1;
    if (!w) n.fullmove++;
    n.whiteToMove = !whiteToMove;
    return n;
}

std::string Position::san(const Move& m) const {
    int p = sq[m.from], t = std::abs(p);
    std::string s;
    bool capture = sq[m.to] != 0 || (t == PAWN && m.to == ep && fl(m.from) != fl(m.to));
    if (t == KING && std::abs(fl(m.to) - fl(m.from)) == 2) {
        s = m.to > m.from ? "O-O" : "O-O-O";
    } else {
        const char* L = ".PNBRQK";
        if (t == PAWN) {
            if (capture) { s += char('a' + fl(m.from)); s += 'x'; }
        } else {
            s += L[t];
            std::vector<Move> all;
            legalMoves(all);
            bool amb = false, sameFile = false, sameRank = false;
            for (auto& o : all) {
                if (o.from == m.from || o.to != m.to || std::abs(sq[o.from]) != t) continue;
                amb = true;
                if (fl(o.from) == fl(m.from)) sameFile = true;
                if (rk(o.from) == rk(m.from)) sameRank = true;
            }
            if (amb) {
                if (!sameFile) s += char('a' + fl(m.from));
                else if (!sameRank) s += char('1' + rk(m.from));
                else { s += char('a' + fl(m.from)); s += char('1' + rk(m.from)); }
            }
            if (capture) s += 'x';
        }
        s += squareName(m.to);
        if (m.promo) { s += '='; s += L[m.promo]; }
    }
    Position n = apply(m);
    if (n.inCheck()) {
        std::vector<Move> r;
        n.legalMoves(r);
        s += r.empty() ? '#' : '+';
    }
    return s;
}

bool Position::hasMatingMaterial(bool white) const {
    int minors = 0;
    for (int i = 0; i < 64; i++) {
        int p = sq[i];
        if (!p || (p > 0) != white) continue;
        int t = std::abs(p);
        if (t == PAWN || t == ROOK || t == QUEEN) return true;
        if (t == KNIGHT || t == BISHOP) minors++;
    }
    return minors >= 2;
}

bool Position::insufficientMaterial() const {
    int minors = 0, bishopsW = 0, bishopsB = 0, knights = 0;
    int bishopColorW = -1, bishopColorB = -1;
    for (int i = 0; i < 64; i++) {
        int p = sq[i], t = std::abs(p);
        if (!p || t == KING) continue;
        if (t == PAWN || t == ROOK || t == QUEEN) return false;
        minors++;
        if (t == KNIGHT) knights++;
        if (t == BISHOP) {
            int col = (rk(i) + fl(i)) & 1;
            if (p > 0) { bishopsW++; bishopColorW = col; } else { bishopsB++; bishopColorB = col; }
        }
    }
    if (minors <= 1) return true;
    if (knights == 0 && bishopsW <= 1 && bishopsB <= 1 && bishopsW + bishopsB == 2 && bishopColorW == bishopColorB) return true;
    return false;
}

uint64_t perft(const Position& p, int depth) {
    if (depth == 0) return 1;
    std::vector<Move> mv;
    p.legalMoves(mv);
    if (depth == 1) return mv.size();
    uint64_t n = 0;
    for (auto& m : mv) n += perft(p.apply(m), depth - 1);
    return n;
}

// ---------------- Game ----------------

Game::Game() { reset(); }

void Game::reset(const Position& start) {
    pos.clear();
    mv.clear();
    san_.clear();
    pos.push_back(start);
    res = Result::Ongoing;
    why = Reason::None;
}

std::vector<Move> Game::legal() const {
    std::vector<Move> v;
    if (!over()) current().legalMoves(v);
    return v;
}

bool Game::play(const Move& m) {
    if (over()) return false;
    std::vector<Move> v = legal();
    if (std::find(v.begin(), v.end(), m) == v.end()) return false;
    san_.push_back(current().san(m));
    pos.push_back(current().apply(m));
    mv.push_back(m);
    updateStatus();
    return true;
}

bool Game::undo() {
    if (mv.empty()) return false;
    mv.pop_back();
    san_.pop_back();
    pos.pop_back();
    res = Result::Ongoing;
    why = Reason::None;
    updateStatus();
    return true;
}

void Game::updateStatus() {
    const Position& c = current();
    std::vector<Move> v;
    c.legalMoves(v);
    if (v.empty()) {
        if (c.inCheck()) {
            res = c.whiteToMove ? Result::BlackWins : Result::WhiteWins;
            why = Reason::Checkmate;
        } else {
            res = Result::Draw;
            why = Reason::Stalemate;
        }
        return;
    }
    if (c.insufficientMaterial()) { res = Result::Draw; why = Reason::Insufficient; return; }
    if (c.halfmove >= 100) { res = Result::Draw; why = Reason::FiftyMove; return; }
    int count = 0;
    std::string k = c.key();
    for (auto& p : pos) if (p.key() == k) count++;
    if (count >= 3) { res = Result::Draw; why = Reason::Repetition; return; }
}

void Game::resign(bool whiteResigns) {
    if (over()) return;
    res = whiteResigns ? Result::BlackWins : Result::WhiteWins;
    why = Reason::Resign;
}

void Game::agreeDraw() {
    if (over()) return;
    res = Result::Draw;
    why = Reason::Agreement;
}

void Game::timeout(bool whiteLost) {
    if (over()) return;
    // если у соперника нет материала для мата - ничья
    if (!current().hasMatingMaterial(!whiteLost)) {
        res = Result::Draw;
        why = Reason::Timeout;
        return;
    }
    res = whiteLost ? Result::BlackWins : Result::WhiteWins;
    why = Reason::Timeout;
}

} // namespace chess
