#include "movegen.h"
#include <algorithm>

// ─── Helper macros ────────────────────────────────────────────────────────────
static void addMove(MoveList& ml, Square from, Square to, MoveFlag flag = QUIET) {
    ml.push_back({ makeMove(from, to, flag), 0 });
}

// ─── Pawn moves ───────────────────────────────────────────────────────────────
void MoveGenerator::genPawnMoves(const Board& b, Color c, MoveList& ml) {
    Bitboard pawns = b.pieces(c, PAWN);
    Bitboard occ   = b.allPieces();
    Bitboard opp   = b.pieces(static_cast<Color>(1 - c));
    Bitboard empty = ~occ;
    Square ep      = b.epSquare();

    while (pawns) {
        Square from = popLsb(pawns);
        int    rank = rankOf(from);

        if (c == WHITE) {
            // Single push
            Square to = static_cast<Square>(from + 8);
            if (testBit(empty, to)) {
                if (rank == 6) { // promotion rank
                    for (auto f : {PR_QUEEN, PR_ROOK, PR_BISHOP, PR_KNIGHT})
                        addMove(ml, from, to, static_cast<MoveFlag>(f));
                } else {
                    addMove(ml, from, to);
                    // Double push from rank 2
                    if (rank == 1) {
                        Square to2 = static_cast<Square>(from + 16);
                        if (testBit(empty, to2))
                            addMove(ml, from, to2, DOUBLE_PUSH);
                    }
                }
            }
            // Captures
            Bitboard attacks = Attacks::pawnAttacks[WHITE][from] & opp;
            while (attacks) {
                Square t = popLsb(attacks);
                if (rankOf(t) == 7)
                    for (auto f : {CPR_QUEEN, CPR_ROOK, CPR_BISHOP, CPR_KNIGHT})
                        addMove(ml, from, t, static_cast<MoveFlag>(f));
                else
                    addMove(ml, from, t, CAPTURE);
            }
            // En passant
            if (ep != SQ_NONE && (Attacks::pawnAttacks[WHITE][from] & sqBit(ep)))
                addMove(ml, from, ep, EP_CAPTURE);
        } else {
            // Single push
            Square to = static_cast<Square>(from - 8);
            if (testBit(empty, to)) {
                if (rank == 1) { // promotion
                    for (auto f : {PR_QUEEN, PR_ROOK, PR_BISHOP, PR_KNIGHT})
                        addMove(ml, from, to, static_cast<MoveFlag>(f));
                } else {
                    addMove(ml, from, to);
                    if (rank == 6) {
                        Square to2 = static_cast<Square>(from - 16);
                        if (testBit(empty, to2))
                            addMove(ml, from, to2, DOUBLE_PUSH);
                    }
                }
            }
            // Captures
            Bitboard attacks = Attacks::pawnAttacks[BLACK][from] & opp;
            while (attacks) {
                Square t = popLsb(attacks);
                if (rankOf(t) == 0)
                    for (auto f : {CPR_QUEEN, CPR_ROOK, CPR_BISHOP, CPR_KNIGHT})
                        addMove(ml, from, t, static_cast<MoveFlag>(f));
                else
                    addMove(ml, from, t, CAPTURE);
            }
            // En passant
            if (ep != SQ_NONE && (Attacks::pawnAttacks[BLACK][from] & sqBit(ep)))
                addMove(ml, from, ep, EP_CAPTURE);
        }
    }
}

// ─── Knight moves ─────────────────────────────────────────────────────────────
void MoveGenerator::genKnightMoves(const Board& b, Color c, MoveList& ml) {
    Bitboard knights = b.pieces(c, KNIGHT);
    Bitboard own = b.pieces(c);
    while (knights) {
        Square from = popLsb(knights);
        Bitboard attacks = Attacks::knightAttacks[from] & ~own;
        while (attacks) {
            Square to = popLsb(attacks);
            MoveFlag flag = b.pieceOn(to) != NO_PIECE ? CAPTURE : QUIET;
            addMove(ml, from, to, flag);
        }
    }
}

// ─── Bishop moves ─────────────────────────────────────────────────────────────
void MoveGenerator::genBishopMoves(const Board& b, Color c, MoveList& ml) {
    Bitboard bishops = b.pieces(c, BISHOP);
    Bitboard own = b.pieces(c);
    Bitboard occ = b.allPieces();
    while (bishops) {
        Square from = popLsb(bishops);
        Bitboard attacks = Attacks::bishopAttacks(from, occ) & ~own;
        while (attacks) {
            Square to = popLsb(attacks);
            MoveFlag flag = b.pieceOn(to) != NO_PIECE ? CAPTURE : QUIET;
            addMove(ml, from, to, flag);
        }
    }
}

// ─── Rook moves ───────────────────────────────────────────────────────────────
void MoveGenerator::genRookMoves(const Board& b, Color c, MoveList& ml) {
    Bitboard rooks = b.pieces(c, ROOK);
    Bitboard own = b.pieces(c);
    Bitboard occ = b.allPieces();
    while (rooks) {
        Square from = popLsb(rooks);
        Bitboard attacks = Attacks::rookAttacks(from, occ) & ~own;
        while (attacks) {
            Square to = popLsb(attacks);
            MoveFlag flag = b.pieceOn(to) != NO_PIECE ? CAPTURE : QUIET;
            addMove(ml, from, to, flag);
        }
    }
}

// ─── Queen moves ──────────────────────────────────────────────────────────────
void MoveGenerator::genQueenMoves(const Board& b, Color c, MoveList& ml) {
    Bitboard queens = b.pieces(c, QUEEN);
    Bitboard own = b.pieces(c);
    Bitboard occ = b.allPieces();
    while (queens) {
        Square from = popLsb(queens);
        Bitboard attacks = Attacks::queenAttacks(from, occ) & ~own;
        while (attacks) {
            Square to = popLsb(attacks);
            MoveFlag flag = b.pieceOn(to) != NO_PIECE ? CAPTURE : QUIET;
            addMove(ml, from, to, flag);
        }
    }
}

// ─── King moves ───────────────────────────────────────────────────────────────
void MoveGenerator::genKingMoves(const Board& b, Color c, MoveList& ml) {
    Bitboard kings = b.pieces(c, KING);
    Bitboard own = b.pieces(c);
    Bitboard occ = b.allPieces();
    Color opp = static_cast<Color>(1 - c);

    while (kings) {
        Square from = popLsb(kings);
        Bitboard attacks = Attacks::kingAttacks[from] & ~own;
        while (attacks) {
            Square to = popLsb(attacks);
            // Skip squares attacked by opponent (basic king safety)
            if (b.isSquareAttacked(to, opp)) continue;
            MoveFlag flag = b.pieceOn(to) != NO_PIECE ? CAPTURE : QUIET;
            addMove(ml, from, to, flag);
        }

        // Castling
        CastlingRight cr = b.castlingRights();
        if (c == WHITE) {
            if ((cr & WHITE_OO) &&
                !testBit(occ, F1) && !testBit(occ, G1) &&
                !b.isSquareAttacked(E1, BLACK) &&
                !b.isSquareAttacked(F1, BLACK) &&
                !b.isSquareAttacked(G1, BLACK))
                addMove(ml, E1, G1, KING_CASTLE);
            if ((cr & WHITE_OOO) &&
                !testBit(occ, D1) && !testBit(occ, C1) && !testBit(occ, B1) &&
                !b.isSquareAttacked(E1, BLACK) &&
                !b.isSquareAttacked(D1, BLACK) &&
                !b.isSquareAttacked(C1, BLACK))
                addMove(ml, E1, C1, QUEEN_CASTLE);
        } else {
            if ((cr & BLACK_OO) &&
                !testBit(occ, F8) && !testBit(occ, G8) &&
                !b.isSquareAttacked(E8, WHITE) &&
                !b.isSquareAttacked(F8, WHITE) &&
                !b.isSquareAttacked(G8, WHITE))
                addMove(ml, E8, G8, KING_CASTLE);
            if ((cr & BLACK_OOO) &&
                !testBit(occ, D8) && !testBit(occ, C8) && !testBit(occ, B8) &&
                !b.isSquareAttacked(E8, WHITE) &&
                !b.isSquareAttacked(D8, WHITE) &&
                !b.isSquareAttacked(C8, WHITE))
                addMove(ml, E8, C8, QUEEN_CASTLE);
        }
    }
}

// ─── Public interface ─────────────────────────────────────────────────────────
MoveList MoveGenerator::generateMoves(const Board& b) {
    MoveList ml;
    ml.reserve(64);
    Color c = b.sideToMove();
    genPawnMoves  (b, c, ml);
    genKnightMoves(b, c, ml);
    genBishopMoves(b, c, ml);
    genRookMoves  (b, c, ml);
    genQueenMoves (b, c, ml);
    genKingMoves  (b, c, ml);
    return ml;
}

MoveList MoveGenerator::generateCaptures(const Board& b) {
    MoveList full = generateMoves(b);
    MoveList caps;
    for (auto& sm : full)
        if (isCapture(sm.move) || isPromotion(sm.move))
            caps.push_back(sm);
    return caps;
}

void MoveGenerator::scoreMoves(MoveList& ml, const Board& b, Move ttMove) {
    for (auto& sm : ml) {
        if (sm.move == ttMove)         { sm.score = 1000000; continue; }
        if (isCapture(sm.move)) {
            // MVV-LVA: Most Valuable Victim – Least Valuable Attacker
            Piece victim  = b.pieceOn(moveTo(sm.move));
            Piece attacker= b.pieceOn(moveFrom(sm.move));
            int vtPt = (victim   > 8) ? victim - 8  : victim;
            int atPt = (attacker > 8) ? attacker - 8: attacker;
            sm.score = 10 * PIECE_VALUE[vtPt] - PIECE_VALUE[atPt] + 100000;
        } else if (isPromotion(sm.move)) {
            sm.score = 80000;
        } else {
            sm.score = 0;
        }
    }
    std::sort(ml.begin(), ml.end(), std::greater<ScoredMove>());
}
