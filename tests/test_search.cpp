// tests/test_search.cpp  –  Search, TT, and Peace Protocol unit tests
#include "search.h"
#include "transposition.h"
#include "board.h"
#include "bitboard.h"
#include "movegen.h"
#include <utility>
#include <cstdio>
#include <string>

static int passed = 0, failed = 0;
#define CHECK(expr) do { \
    if (expr) { ++passed; } \
    else { ++failed; std::fprintf(stderr, "FAIL: %s  (%s:%d)\n", #expr, __FILE__, __LINE__); } \
} while(0)

// ─── Transposition table tests ────────────────────────────────────────────────
static void testTTStoreAndProbe() {
    TranspositionTable tt(4); // 4 MB
    TTEntry out;

    // Fresh TT should not find any entry
    CHECK(!tt.probe(0x123456789ABCULL, out));

    // Store and retrieve
    tt.store(0x123456789ABCULL, 300, TT_EXACT, 5, makeMove(E2, E4, DOUBLE_PUSH), 0);
    bool hit = tt.probe(0x123456789ABCULL, out);
    CHECK(hit);
    CHECK(out.score == 300);
    CHECK(out.depth == 5);
    CHECK(out.bound == TT_EXACT);
}

static void testTTDepthPreferred() {
    TranspositionTable tt(4);
    uint64_t key = 0xDEADBEEFULL;
    Move m1 = makeMove(E2, E4, DOUBLE_PUSH);
    Move m2 = makeMove(D2, D4, DOUBLE_PUSH);

    tt.store(key, 100, TT_EXACT, 3, m1, 0);
    tt.store(key, 200, TT_EXACT, 7, m2, 0); // deeper — should replace depth-preferred slot

    TTEntry out;
    CHECK(tt.probe(key, out));
    // Depth-preferred slot should hold the deeper entry
    CHECK(out.depth == 7);
    CHECK(out.score == 200);
}

static void testTTMateScoreAdjust() {
    int matePlus5  = TranspositionTable::scoreToTT(MATE_SCORE - 3, 5);
    int mateBack   = TranspositionTable::scoreFromTT(matePlus5, 5);
    CHECK(mateBack == MATE_SCORE - 3);
}

// ─── Search tests ─────────────────────────────────────────────────────────────
static void testFindMateInOne() {
    Attacks::init();
    // Qb6# - queen from b3 to b6, black king on a6 is trapped:
    //   King c6 covers b6 (queen defended), queen b6 covers a5,a6-adj,b5,b7,a7.
    //   This is a clean position: queen does NOT currently attack black king.
    Board b;
    b.setFromFen("8/8/k1K5/8/8/1Q6/8/8 w - - 0 1");

    TranspositionTable tt(4);
    Search search(tt);

    SearchLimits lim;
    lim.depth = 3;

    SearchInfo info = search.startSearch(b, lim);
    // Score should be a forced mate
    CHECK(info.score >= MATE_SCORE - 10);
    CHECK(info.bestMove != 0);
}

static void testSearchStartPos() {
    Attacks::init();
    Board b;
    b.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    TranspositionTable tt(16);
    Search search(tt);

    SearchLimits lim;
    lim.depth = 4;
    SearchInfo info = search.startSearch(b, lim);

    CHECK(info.bestMove != 0);
    // Starting position should be roughly equal (allow PST/search variance ±200cp)
    CHECK(info.score >= -200 && info.score <= 200);
}

static void testPeaceProtocolCallbackInvoked() {
    Attacks::init();
    Board b;
    b.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    TranspositionTable tt(4);
    Search search(tt);

    bool callbackInvoked = false;
    search.setGeminiPolicyCb([&callbackInvoked](const Board&) -> PolicyWeights {
        callbackInvoked = true;
        return {};
    });

    SearchLimits lim;
    lim.depth = 2;
    search.startSearch(b, lim);
    CHECK(callbackInvoked);
}

static void testGeminiEvalCallbackUsed() {
    Attacks::init();
    Board b;
    // Simple endgame where Gemini eval hook should be triggered
    b.setFromFen("8/8/8/8/8/8/4K3/4k3 w - - 0 1");

    TranspositionTable tt(4);
    Search search(tt);

    bool evalCalled = false;
    search.setGeminiEvalCb([&evalCalled](const Board&) -> int {
        evalCalled = true;
        return 0;
    });

    SearchLimits lim;
    lim.depth = 5;
    search.startSearch(b, lim);
    // Eval callback should have been triggered at shallow depth
    CHECK(evalCalled);
}

// ─── Phase 2: null-move correctness ──────────────────────────────────────────
static void testNullMoveNoCorruption() {
    Attacks::init();
    // Position with material on both sides – null-move will be attempted
    Board b;
    b.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    std::string fenBefore = b.toFen();
    b.makeNullMove();
    // After null move, side flips but position is otherwise unchanged
    CHECK(b.sideToMove() == BLACK);
    b.unmakeNullMove();
    // Board must be fully restored
    CHECK(b.toFen() == fenBefore);
    CHECK(b.sideToMove() == WHITE);
}

// ─── Phase 2: reverse futility / futility do not mis-prune ───────────────────
static void testPruningDoesNotMissMate() {
    Attacks::init();
    // Rg8# - rook from g6 to g8. Black king f8 is mated: e8/g8 on rook's rank,
    // f7/g7 covered by king on f6.  Clean position: rook not on king's rank/file.
    Board b;
    b.setFromFen("5k2/8/5KR1/8/8/8/8/8 w - - 0 1");
    TranspositionTable tt(4);
    Search search(tt);
    SearchLimits lim;
    lim.depth = 4;
    SearchInfo info = search.startSearch(b, lim);
    // Must find the forced win
    CHECK(info.score >= MATE_SCORE - 10);
    CHECK(info.bestMove != 0);
}

// ─── Phase 2: IID populates TT move ──────────────────────────────────────────
static void testIIDFindsMove() {
    Attacks::init();
    // Start position at depth 5 should produce a best move via IID
    Board b;
    b.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    TranspositionTable tt(8);
    Search search(tt);
    SearchLimits lim;
    lim.depth = 5;
    SearchInfo info = search.startSearch(b, lim);
    CHECK(info.bestMove != 0);
    CHECK(info.seldepth >= lim.depth);
}

// ─── Phase 2: time management soft limit ─────────────────────────────────────
static void testSoftTimeLimitStops() {
    Attacks::init();
    Board b;
    b.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    TranspositionTable tt(4);
    Search search(tt);
    // Give 200 ms per side with 50 ms increment; engine should stop within time
    SearchLimits lim;
    lim.wtime = 200; lim.btime = 200; lim.winc = 50; lim.binc = 50;
    SearchInfo info = search.startSearch(b, lim);
    CHECK(info.bestMove != 0);
    CHECK(info.depth >= 1);
}

std::pair<int,int> test_search_main() {
    testTTStoreAndProbe();
    testTTDepthPreferred();
    testTTMateScoreAdjust();
    testFindMateInOne();
    testSearchStartPos();
    testPeaceProtocolCallbackInvoked();
    testGeminiEvalCallbackUsed();
    testNullMoveNoCorruption();
    testPruningDoesNotMissMate();
    testIIDFindsMove();
    testSoftTimeLimitStops();
    return {passed, failed};
}
