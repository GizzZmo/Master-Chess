// tests/test_bitboard.cpp  –  Basic bitboard and attack-table unit tests
#include "bitboard.h"
#include "movegen.h"
#include "board.h"
#include <utility>
#include <cstdio>
#include <string>

// ── Tiny test framework ────────────────────────────────────────────────────────
static int passed = 0, failed = 0;
#define CHECK(expr) do { \
    if (expr) { ++passed; } \
    else { ++failed; std::fprintf(stderr, "FAIL: %s  (%s:%d)\n", #expr, __FILE__, __LINE__); } \
} while(0)

// ── Test helpers ──────────────────────────────────────────────────────────────
static void testPopcount() {
    CHECK(popcount(0ULL) == 0);
    CHECK(popcount(~0ULL) == 64);
    CHECK(popcount(RANK_1) == 8);
    CHECK(popcount(FILE_A) == 8);
}

static void testLsb() {
    CHECK(lsb(sqBit(A1)) == A1);
    CHECK(lsb(sqBit(H8)) == H8);
    CHECK(lsb(RANK_1)    == A1);
}

static void testKnightAttacks() {
    Attacks::init();
    // Knight on e4 attacks d2, f2, c3, g3, c5, g5, d6, f6
    Bitboard kn = Attacks::knightAttacks[E4];
    CHECK(popcount(kn) == 8);
    CHECK(testBit(kn, D2));
    CHECK(testBit(kn, F2));
    CHECK(testBit(kn, C3));
    CHECK(testBit(kn, G3));
    CHECK(testBit(kn, C5));
    CHECK(testBit(kn, G5));
    CHECK(testBit(kn, D6));
    CHECK(testBit(kn, F6));
}

static void testKnightCorner() {
    Attacks::init();
    CHECK(popcount(Attacks::knightAttacks[A1]) == 2);
    CHECK(popcount(Attacks::knightAttacks[H8]) == 2);
}

static void testKingAttacks() {
    Attacks::init();
    // King on e4 has 8 surrounding squares
    CHECK(popcount(Attacks::kingAttacks[E4]) == 8);
    // Corner king has 3
    CHECK(popcount(Attacks::kingAttacks[A1]) == 3);
}

static void testRookAttacks() {
    Attacks::init();
    // Empty board rook on e4
    Bitboard rook = Attacks::rookAttacks(E4, 0ULL);
    // Should cover rank 4 (7 squares) + file E (7 squares) = 14
    CHECK(popcount(rook) == 14);
}

static void testBishopAttacks() {
    Attacks::init();
    // Empty board bishop on e4
    Bitboard bishop = Attacks::bishopAttacks(E4, 0ULL);
    CHECK(popcount(bishop) == 13);
}

static void testQueenAttacks() {
    Attacks::init();
    // Queen = rook + bishop
    Bitboard queen = Attacks::queenAttacks(E4, 0ULL);
    CHECK(popcount(queen) == 27);
}

static void testPawnAttacks() {
    Attacks::init();
    // White pawn on e4 attacks d5 and f5
    Bitboard wa = Attacks::pawnAttacks[WHITE][E4];
    CHECK(testBit(wa, D5));
    CHECK(testBit(wa, F5));
    CHECK(popcount(wa) == 2);
    // Black pawn on e5 attacks d4 and f4
    Bitboard ba = Attacks::pawnAttacks[BLACK][E5];
    CHECK(testBit(ba, D4));
    CHECK(testBit(ba, F4));
}

// ── Entry point (shared across all test files) ─────────────────────────────────
// Sub-modules return {passed, failed} counts
extern std::pair<int,int> test_board_main();
extern std::pair<int,int> test_search_main();

int main() {
    testPopcount();
    testLsb();
    testKnightAttacks();
    testKnightCorner();
    testKingAttacks();
    testRookAttacks();
    testBishopAttacks();
    testQueenAttacks();
    testPawnAttacks();

    auto [bbp, bbf] = test_board_main();
    auto [bsp, bsf] = test_search_main();

    int total_passed = passed + bbp + bsp;
    int total_failed = failed + bbf + bsf;

    std::fprintf(stdout, "\n=== Results: %d passed, %d failed ===\n",
                 total_passed, total_failed);
    return (total_failed == 0) ? 0 : 1;
}
