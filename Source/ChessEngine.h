#pragma once
#include <array>
#include <vector>
#include <cstdint>
#include <cstdlib>

// Small self-contained chess rules engine.
// Squares: 0 = a1, 7 = h1, 56 = a8, 63 = h8.  Positive pieces = white, negative = black.
namespace chess
{
enum { EMPTY = 0, PAWN = 1, KNIGHT = 2, BISHOP = 3, ROOK = 4, QUEEN = 5, KING = 6 };

struct Move
{
    int8_t from = 0, to = 0, promo = 0;
    bool capture = false, enPassant = false, castle = false;
};

struct PlayedMove
{
    int piece = 0;           // 0..5 = pawn, knight, bishop, rook, queen, king
    int from = 0, to = 0;
    bool capture = false, check = false, mate = false, stalemate = false, castle = false, promo = false;
};

struct Position
{
    std::array<int8_t, 64> b{};
    bool whiteToMove = true;
    bool cwk = true, cwq = true, cbk = true, cbq = true;
    int ep = -1;

    static Position start()
    {
        Position p;
        const int8_t back[8] = { ROOK, KNIGHT, BISHOP, QUEEN, KING, BISHOP, KNIGHT, ROOK };
        for (int i = 0; i < 8; ++i)
        {
            p.b[i] = back[i];
            p.b[8 + i] = PAWN;
            p.b[48 + i] = -PAWN;
            p.b[56 + i] = (int8_t) -back[i];
        }
        return p;
    }

    static bool in(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }

    bool attacked(int sq, bool byWhite) const
    {
        const int f = sq & 7, r = sq >> 3;
        const int s = byWhite ? 1 : -1;

        for (int df = -1; df <= 1; df += 2)
        {
            int pf = f + df, pr = r - s;
            if (in(pf, pr) && b[pr * 8 + pf] == s * PAWN) return true;
        }
        static const int kn[8][2] = { {1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1} };
        for (auto& d : kn)
        {
            int nf = f + d[0], nr = r + d[1];
            if (in(nf, nr) && b[nr * 8 + nf] == s * KNIGHT) return true;
        }
        for (int df = -1; df <= 1; ++df)
            for (int dr = -1; dr <= 1; ++dr)
            {
                if (!df && !dr) continue;
                int nf = f + df, nr = r + dr;
                if (in(nf, nr) && b[nr * 8 + nf] == s * KING) return true;
            }
        static const int dirs[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1} };
        for (int i = 0; i < 8; ++i)
        {
            const bool diag = i >= 4;
            int nf = f + dirs[i][0], nr = r + dirs[i][1];
            while (in(nf, nr))
            {
                int8_t p = b[nr * 8 + nf];
                if (p != 0)
                {
                    if (p * s > 0)
                    {
                        int t = std::abs(p);
                        if (t == QUEEN || (diag && t == BISHOP) || (!diag && t == ROOK)) return true;
                    }
                    break;
                }
                nf += dirs[i][0]; nr += dirs[i][1];
            }
        }
        return false;
    }

    bool inCheck(bool white) const
    {
        for (int i = 0; i < 64; ++i)
            if (b[i] == (white ? KING : -KING))
                return attacked(i, !white);
        return false;
    }

    void pseudoMoves(std::vector<Move>& out) const
    {
        const bool w = whiteToMove;
        const int s = w ? 1 : -1;
        for (int sq = 0; sq < 64; ++sq)
        {
            int8_t p = b[sq];
            if (p == 0 || (p > 0) != w) continue;
            const int t = std::abs(p);
            const int f = sq & 7, r = sq >> 3;

            if (t == PAWN)
            {
                const int startRank = w ? 1 : 6, promoRank = w ? 7 : 0;
                int nr = r + s;
                if (in(f, nr) && b[nr * 8 + f] == 0)
                {
                    addPawn(out, sq, nr * 8 + f, nr == promoRank, false, false);
                    if (r == startRank && b[(r + 2 * s) * 8 + f] == 0)
                    {
                        Move m; m.from = (int8_t) sq; m.to = (int8_t) ((r + 2 * s) * 8 + f);
                        out.push_back(m);
                    }
                }
                for (int df = -1; df <= 1; df += 2)
                {
                    int nf = f + df;
                    if (!in(nf, nr)) continue;
                    int to = nr * 8 + nf;
                    if (b[to] != 0 && (b[to] > 0) != w)
                        addPawn(out, sq, to, nr == promoRank, true, false);
                    else if (to == ep && b[to] == 0)
                        addPawn(out, sq, to, false, true, true);
                }
            }
            else if (t == KNIGHT || t == KING)
            {
                static const int kn[8][2] = { {1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1} };
                static const int kg[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1} };
                const int(*d)[2] = (t == KNIGHT) ? kn : kg;
                for (int i = 0; i < 8; ++i)
                {
                    int nf = f + d[i][0], nr = r + d[i][1];
                    if (!in(nf, nr)) continue;
                    int to = nr * 8 + nf;
                    if (b[to] == 0 || (b[to] > 0) != w)
                    {
                        Move m; m.from = (int8_t) sq; m.to = (int8_t) to; m.capture = b[to] != 0;
                        out.push_back(m);
                    }
                }
                if (t == KING) addCastling(out, sq);
            }
            else
            {
                static const int dirs[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1} };
                int start = (t == BISHOP) ? 4 : 0;
                int end = (t == ROOK) ? 4 : 8;
                for (int i = start; i < end; ++i)
                {
                    int nf = f + dirs[i][0], nr = r + dirs[i][1];
                    while (in(nf, nr))
                    {
                        int to = nr * 8 + nf;
                        if (b[to] == 0)
                        {
                            Move m; m.from = (int8_t) sq; m.to = (int8_t) to; out.push_back(m);
                        }
                        else
                        {
                            if ((b[to] > 0) != w)
                            {
                                Move m; m.from = (int8_t) sq; m.to = (int8_t) to; m.capture = true;
                                out.push_back(m);
                            }
                            break;
                        }
                        nf += dirs[i][0]; nr += dirs[i][1];
                    }
                }
            }
        }
    }

    static void addPawn(std::vector<Move>& out, int from, int to, bool promo, bool cap, bool ep)
    {
        if (promo)
        {
            for (int pt : { QUEEN, ROOK, BISHOP, KNIGHT })
            {
                Move m; m.from = (int8_t) from; m.to = (int8_t) to; m.promo = (int8_t) pt; m.capture = cap;
                out.push_back(m);
            }
        }
        else
        {
            Move m; m.from = (int8_t) from; m.to = (int8_t) to; m.capture = cap; m.enPassant = ep;
            out.push_back(m);
        }
    }

    void addCastling(std::vector<Move>& out, int sq) const
    {
        const bool w = whiteToMove;
        const int base = w ? 0 : 56;
        if (sq != base + 4) return;
        if (attacked(sq, !w)) return;
        const int8_t rook = (int8_t) (w ? ROOK : -ROOK);

        if ((w ? cwk : cbk) && b[base + 7] == rook && b[base + 5] == 0 && b[base + 6] == 0
            && !attacked(base + 5, !w) && !attacked(base + 6, !w))
        {
            Move m; m.from = (int8_t) sq; m.to = (int8_t) (base + 6); m.castle = true; out.push_back(m);
        }
        if ((w ? cwq : cbq) && b[base + 0] == rook && b[base + 1] == 0 && b[base + 2] == 0 && b[base + 3] == 0
            && !attacked(base + 3, !w) && !attacked(base + 2, !w))
        {
            Move m; m.from = (int8_t) sq; m.to = (int8_t) (base + 2); m.castle = true; out.push_back(m);
        }
    }

    void apply(const Move& m)
    {
        const int8_t p = b[m.from];
        const bool white = p > 0;
        const int type = std::abs(p);

        if (m.enPassant) b[m.to + (white ? -8 : 8)] = 0;
        if (m.castle)
        {
            if (m.to > m.from) { b[m.from + 1] = b[m.from + 3]; b[m.from + 3] = 0; }
            else               { b[m.from - 1] = b[m.from - 4]; b[m.from - 4] = 0; }
        }
        b[m.to] = m.promo ? (int8_t) (white ? m.promo : -m.promo) : p;
        b[m.from] = 0;

        ep = -1;
        if (type == PAWN && std::abs(m.to - m.from) == 16) ep = (m.from + m.to) / 2;

        auto touch = [this](int sq)
        {
            if (sq == 0)  cwq = false;
            if (sq == 7)  cwk = false;
            if (sq == 56) cbq = false;
            if (sq == 63) cbk = false;
            if (sq == 4)  { cwk = false; cwq = false; }
            if (sq == 60) { cbk = false; cbq = false; }
        };
        touch(m.from);
        touch(m.to);
        whiteToMove = !whiteToMove;
    }

    std::vector<Move> legalMoves() const
    {
        std::vector<Move> pseudo, legal;
        pseudoMoves(pseudo);
        const bool mover = whiteToMove;
        for (auto& m : pseudo)
        {
            Position n = *this;
            n.apply(m);
            if (!n.inCheck(mover)) legal.push_back(m);
        }
        return legal;
    }
};

class Game
{
public:
    Game() { reset(); }

    void reset()
    {
        pos = Position::start();
        history.clear();
        ended = false; checkmate = false;
    }

    std::vector<Move> legalMoves() const { return pos.legalMoves(); }

    PlayedMove play(const Move& m)
    {
        PlayedMove r;
        r.piece = std::abs((int) pos.b[m.from]) - 1;
        r.from = m.from; r.to = m.to;
        r.capture = m.capture || m.enPassant;
        r.castle = m.castle;
        r.promo = m.promo != 0;

        history.push_back(pos);
        pos.apply(m);

        const bool chk = pos.inCheck(pos.whiteToMove);
        const bool any = !pos.legalMoves().empty();
        r.check = chk;
        r.mate = chk && !any;
        r.stalemate = !chk && !any;
        ended = !any;
        checkmate = r.mate;
        return r;
    }

    bool undo()
    {
        if (history.empty()) return false;
        pos = history.back();
        history.pop_back();
        ended = false; checkmate = false;
        return true;
    }

    bool over() const { return ended; }
    int plies() const { return (int) history.size(); }

    const char* status() const
    {
        if (ended)
            return checkmate ? (pos.whiteToMove ? "Checkmate - Black wins" : "Checkmate - White wins")
                             : "Stalemate";
        if (pos.inCheck(pos.whiteToMove))
            return pos.whiteToMove ? "White to move - CHECK!" : "Black to move - CHECK!";
        return pos.whiteToMove ? "White to move" : "Black to move";
    }

    Position pos;

private:
    std::vector<Position> history;
    bool ended = false, checkmate = false;
};
} // namespace chess
