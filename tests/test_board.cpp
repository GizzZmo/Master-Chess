// tests/test_board.cpp  –  Board, FEN, move make/unmake tests
#include "board.h"
#include "movegen.h"
#include "bitboard.h"
#include <utility>
#include <cstdio>
#include <string>

static int passed = 0, failed = 0;
#define CHECK(expr) do { \
    if (expr) { ++passed; } \
    else { ++failed; std::fprintf(stderr, "FAIL: %s  (%s:%d)\n", #expr, __FILE__, __LINE__); } \
} while(0)

static const char* STARTPOS = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

static void testFenRoundtrip() {
    Board b;
    b.setFromFen(STARTPOS);
    std::string fen = b.toFen();
    CHECK(fen == STARTPOS);
}

static void testStartingMoveCount() {
    Attacks::init();
    Board b;
    b.setFromFen(STARTPOS);
    MoveList ml = MoveGenerator::generateMoves(b);
    // Starting position: 16 pawn moves + 4 knight moves = 20
    int legal = 0;
    for (auto& sm : ml) {
        b.makeMove(sm.move);
        Color prev = static_cast<Color>(1 - b.sideToMove());
        Square ks = b.kingSquare(prev);
        if (ks == SQ_NONE || !b.isSquareAttacked(ks, b.sideToMove()))
            ++legal;
        b.unmakeMove(sm.move);
    }
    CHECK(legal == 20);
}

static void testMakeMoveAndUnmake() {
    Attacks::init();
    Board b;
    b.setFromFen(STARTPOS);
    std::string fenBefore = b.toFen();
    uint64_t keyBefore = b.zobristKey();

    // 1. e2-e4
    Move m = makeMove(E2, E4, DOUBLE_PUSH);
    b.makeMove(m);
    CHECK(b.sideToMove() == BLACK);
    CHECK(b.pieceOn(E4) == W_PAWN);
    CHECK(b.pieceOn(E2) == NO_PIECE);
    CHECK(b.epSquare() == E3);

    b.unmakeMove(m);
    CHECK(b.toFen() == fenBefore);
    CHECK(b.zobristKey() == keyBefore);
    CHECK(b.sideToMove() == WHITE);
    CHECK(b.pieceOn(E2) == W_PAWN);
    CHECK(b.pieceOn(E4) == NO_PIECE);
}

static void testZobristUniqueness() {
    Attacks::init();
    Board b;
    b.setFromFen(STARTPOS);

    // After 1.e4 and 1.d4 the keys should differ
    Move e4 = makeMove(E2, E4, DOUBLE_PUSH);
    Move d4 = makeMove(D2, D4, DOUBLE_PUSH);

    b.makeMove(e4);
    uint64_t keyE4 = b.zobristKey();
    b.unmakeMove(e4);

    b.makeMove(d4);
    uint64_t keyD4 = b.zobristKey();
    b.unmakeMove(d4);

    CHECK(keyE4 != keyD4);
}

static void testIsInCheck() {
    Attacks::init();
    Board b;
    // Position where black king is in check: white queen on d8 vs black king on e8
    b.setFromFen("4k3/8/8/8/8/8/8/3QK3 b - - 0 1");
    // Queen on d1, King on e8 — d1-e8 diagonal does not attack directly; need rook file
    // Try a direct check: Qd8+ (queen already on d8)
    b.setFromFen("3Qk3/8/8/8/8/8/8/4K3 b - - 0 1");
    CHECK(b.isInCheck()); // black king e8 attacked by white queen d8
}

static void testStaticEvalSymmetry() {
    Attacks::init();
    Board b;
    // Starting position should be roughly equal (small PST bias acceptable)
    b.setFromFen(STARTPOS);
    int score = b.staticEval();
    // Allow a small asymmetry due to tempo (white to move)
    CHECK(score >= -50 && score <= 50);
}

static void testCastlingRights() {
    Attacks::init();
    Board b;
    b.setFromFen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");
    CHECK(b.castlingRights() == ANY_CASTLING);

    // After white king moves, white castling rights vanish
    Move km = makeMove(E1, E2, QUIET);
    b.makeMove(km);
    CHECK(!(b.castlingRights() & WHITE_OO));
    CHECK(!(b.castlingRights() & WHITE_OOO));
    CHECK( (b.castlingRights() & BLACK_OO));
    b.unmakeMove(km);
    CHECK(b.castlingRights() == ANY_CASTLING);
}

std::pair<int,int> test_board_main() {
    testFenRoundtrip();
    testStartingMoveCount();
    testMakeMoveAndUnmake();
    testZobristUniqueness();
    testIsInCheck();
    testStaticEvalSymmetry();
    testCastlingRights();
    return {passed, failed};
}
