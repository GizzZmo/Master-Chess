#include "bitboard.h"
#include <cstdlib>

namespace Attacks {

Bitboard knightAttacks[64];
Bitboard kingAttacks[64];
Bitboard pawnAttacks[2][64];

// ─── Classical sliding attack (o^(o-2r) trick for rays) ──────────────────────
static Bitboard rayAttack(Square s, Bitboard occ, int dx, int dy) {
    Bitboard attacks = 0;
    int x = fileOf(s) + dx;
    int y = rankOf(s) + dy;
    while (x >= 0 && x < 8 && y >= 0 && y < 8) {
        Square t = static_cast<Square>(y * 8 + x);
        attacks |= sqBit(t);
        if (testBit(occ, t)) break;
        x += dx; y += dy;
    }
    return attacks;
}

Bitboard rookAttacks(Square s, Bitboard occ) {
    return rayAttack(s, occ,  1,  0)
         | rayAttack(s, occ, -1,  0)
         | rayAttack(s, occ,  0,  1)
         | rayAttack(s, occ,  0, -1);
}

Bitboard bishopAttacks(Square s, Bitboard occ) {
    return rayAttack(s, occ,  1,  1)
         | rayAttack(s, occ, -1,  1)
         | rayAttack(s, occ,  1, -1)
         | rayAttack(s, occ, -1, -1);
}

Bitboard queenAttacks(Square s, Bitboard occ) {
    return rookAttacks(s, occ) | bishopAttacks(s, occ);
}

// ─── Pre-compute fixed attack tables ─────────────────────────────────────────
void init() {
    for (Square s = A1; s < 64; ++s) {
        int f = fileOf(s), r = rankOf(s);
        // Knight
        Bitboard kn = 0;
        for (auto [df, dr] : std::initializer_list<std::pair<int,int>>{
             {1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}}) {
            int nf = f + df, nr = r + dr;
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8)
                kn |= sqBit(static_cast<Square>(nr * 8 + nf));
        }
        knightAttacks[s] = kn;

        // King
        Bitboard kg = 0;
        for (auto [df, dr] : std::initializer_list<std::pair<int,int>>{
             {0,1},{0,-1},{1,0},{-1,0},{1,1},{1,-1},{-1,1},{-1,-1}}) {
            int nf = f + df, nr = r + dr;
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8)
                kg |= sqBit(static_cast<Square>(nr * 8 + nf));
        }
        kingAttacks[s] = kg;

        // Pawn attacks
        pawnAttacks[WHITE][s] = 0;
        if (f > 0 && r < 7) pawnAttacks[WHITE][s] |= sqBit(static_cast<Square>((r+1)*8+f-1));
        if (f < 7 && r < 7) pawnAttacks[WHITE][s] |= sqBit(static_cast<Square>((r+1)*8+f+1));

        pawnAttacks[BLACK][s] = 0;
        if (f > 0 && r > 0) pawnAttacks[BLACK][s] |= sqBit(static_cast<Square>((r-1)*8+f-1));
        if (f < 7 && r > 0) pawnAttacks[BLACK][s] |= sqBit(static_cast<Square>((r-1)*8+f+1));
    }
}

} // namespace Attacks
