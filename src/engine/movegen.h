#pragma once
#include "board.h"
#include <vector>

// ─── Move list ────────────────────────────────────────────────────────────────
struct ScoredMove {
    Move  move  = 0;
    int   score = 0;
    bool operator>(const ScoredMove& o) const { return score > o.score; }
};

using MoveList = std::vector<ScoredMove>;

// ─── Move Generator ───────────────────────────────────────────────────────────
// Generates pseudo-legal moves; legality (king not left in check) is checked
// by the caller via makeMove / isInCheck / unmakeMove.
class MoveGenerator {
public:
    static MoveList generateMoves(const Board& b);
    static MoveList generateCaptures(const Board& b); // for quiescence

    // Score moves for ordering: captures > promos > quiets
    static void scoreMoves(MoveList& ml, const Board& b, Move ttMove = 0);

private:
    static void genPawnMoves  (const Board& b, Color c, MoveList& ml);
    static void genKnightMoves(const Board& b, Color c, MoveList& ml);
    static void genBishopMoves(const Board& b, Color c, MoveList& ml);
    static void genRookMoves  (const Board& b, Color c, MoveList& ml);
    static void genQueenMoves (const Board& b, Color c, MoveList& ml);
    static void genKingMoves  (const Board& b, Color c, MoveList& ml);
};
