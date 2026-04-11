#include "search.h"
#include "syzygy.h"
#include <algorithm>
#include <climits>
#include <cstring>
#include <sstream>

Search::Search(TranspositionTable& tt) : tt_(tt) {}

// ─── Time management ─────────────────────────────────────────────────────────
bool Search::isTimeUp() const {
    if (timeLimit_ <= 0) return false;
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - startTime_).count();
    return elapsed >= timeLimit_;
}

bool Search::isSoftTimeUp() const {
    if (softLimit_ <= 0) return false;
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - startTime_).count();
    return elapsed >= softLimit_;
}

// ─── Gemini leaf evaluation ───────────────────────────────────────────────────
int Search::geminiLeafEval(const Board& b) {
    if (evalCb_) return evalCb_(b);
    return b.staticEval();
}

// ─── Peace Protocol: apply Gemini policy weights ──────────────────────────────
//
// At the root or PV nodes, apply Gemini's policy head probabilities to boost
// the ordering score of the top-N strategically preferred moves.
// Non-top moves receive a slight ordering penalty, effectively reducing the
// practical branching factor from ~35 down towards PEACE_TOP_N.
//
void Search::applyPeaceProtocol(MoveList& ml, const Board& b, bool /*rootNode*/) {
    if (!policyCb_ || ml.empty()) return;

    PolicyWeights weights;
    try { weights = policyCb_(b); }
    catch (...) { return; }  // graceful degradation if Gemini unavailable

    // Build a lookup map
    std::vector<std::pair<Move,float>> sorted = weights;
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b){ return a.second > b.second; });

    for (auto& sm : ml) {
        for (size_t i = 0; i < sorted.size(); ++i) {
            if (sorted[i].first == sm.move) {
                // Top-N moves get a large ordering bonus
                if (i < static_cast<size_t>(PEACE_TOP_N))
                    sm.score += static_cast<int>(sorted[i].second * 500000.0f)
                               + (PEACE_TOP_N - static_cast<int>(i)) * 200000;
                else
                    sm.score -= 50000;  // reduce branching for lower-priority moves
                break;
            }
        }
    }
    std::stable_sort(ml.begin(), ml.end(), std::greater<ScoredMove>());
}

// ─── History / Killer helpers ────────────────────────────────────────────────
void Search::updateKillers(Move m, int ply) {
    if (ply >= 128) return;
    if (killers_[ply][0] != m) {
        killers_[ply][1] = killers_[ply][0];
        killers_[ply][0] = m;
    }
}

int Search::scoreHistory(Move m, Color c) const {
    return history_[c][moveFrom(m)][moveTo(m)];
}

void Search::updateHistory(Move m, Color c, int depth) {
    history_[c][moveFrom(m)][moveTo(m)] += depth * depth;
    // Decay history to avoid overflow
    if (history_[c][moveFrom(m)][moveTo(m)] > 200000)
        for (auto& row : history_[c])
            for (auto& v : row) v >>= 1;
}

// ─── Extract PV from TT ───────────────────────────────────────────────────────
void Search::extractPV(Board& b, std::vector<Move>& pv, int maxDepth) {
    if (maxDepth <= 0) return;
    TTEntry tte;
    if (!tt_.probe(b.zobristKey(), tte) || tte.best == 0) return;

    // Verify move is pseudo-legal
    MoveList ml = MoveGenerator::generateMoves(b);
    bool found = false;
    for (auto& sm : ml) if (sm.move == tte.best) { found = true; break; }
    if (!found) return;

    b.makeMove(tte.best);
    pv.push_back(tte.best);
    extractPV(b, pv, maxDepth - 1);
    b.unmakeMove(tte.best);
}

std::string Search::formatScore(int score, int /*ply*/) const {
    if (score >= MATE_SCORE - 500)
        return "mate " + std::to_string((MATE_SCORE - score + 1) / 2);
    if (score <= -MATE_SCORE + 500)
        return "mate -" + std::to_string((MATE_SCORE + score + 1) / 2);
    return "cp " + std::to_string(score);
}

// ─── Quiescence search ────────────────────────────────────────────────────────
int Search::quiescence(Board& b, int alpha, int beta, int ply) {
    ++nodes_;
    if (ply > seldepth_) seldepth_ = ply;

    // Syzygy WDL probe in quiescence (endgame positions)
    if (!syzygyPath_.empty() && Syzygy::maxPieces() > 0) {
        int pieceCount = popcount(b.allPieces());
        if (pieceCount <= Syzygy::maxPieces() && b.halfMoveClock() == 0) {
            auto wdl = Syzygy::probeWDL(
                b.pieces(WHITE), b.pieces(BLACK),
                b.pieces(KING),  b.pieces(QUEEN),
                b.pieces(ROOK),  b.pieces(BISHOP),
                b.pieces(KNIGHT),b.pieces(PAWN),
                static_cast<unsigned>(b.halfMoveClock()),
                static_cast<unsigned>(b.castlingRights()),
                static_cast<unsigned>(b.epSquare() == SQ_NONE ? 0 : b.epSquare()),
                b.sideToMove() == WHITE);
            if (wdl != Syzygy::PROBE_FAILED) {
                int tbScore = (wdl == Syzygy::PROBE_WIN)  ?  (MATE_SCORE - ply - 1) :
                              (wdl == Syzygy::PROBE_LOSS) ? -(MATE_SCORE - ply - 1) : DRAW_SCORE;
                if (tbScore >= beta) return beta;
                if (tbScore > alpha) alpha = tbScore;
                return alpha;
            }
        }
    }

    int standPat = b.staticEval();
    if (standPat >= beta) return beta;
    if (standPat > alpha) alpha = standPat;

    if (ply >= QUIESCENCE_DEPTH) return alpha;

    MoveList ml = MoveGenerator::generateCaptures(b);
    MoveGenerator::scoreMoves(ml, b);

    for (auto& sm : ml) {
        // Delta pruning: skip captures that can't possibly raise alpha
        Piece cap = b.pieceOn(moveTo(sm.move));
        int capVal = (cap != NO_PIECE) ? PIECE_VALUE[cap > 8 ? cap - 8 : cap] : 0;
        if (standPat + capVal + 200 < alpha) continue;

        b.makeMove(sm.move);
        // Verify legality (king not left in check)
        Color prev = static_cast<Color>(1 - b.sideToMove());
        Square ks = b.kingSquare(prev);
        if (ks != SQ_NONE && b.isSquareAttacked(ks, b.sideToMove())) {
            b.unmakeMove(sm.move);
            continue;
        }
        int score = -quiescence(b, -beta, -alpha, ply + 1);
        b.unmakeMove(sm.move);

        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }
    return alpha;
}

// ─── Alpha-Beta with all Phase 2 enhancements ────────────────────────────────
//
// excludedMove: when non-zero the move is skipped from the move list; used by
// the singular extension probe to check whether a TT move stands alone.
//
int Search::alphaBeta(Board& b, int depth, int alpha, int beta, int ply, bool isPV,
                      Move excludedMove) {
    if (stop_.load() || isTimeUp()) return 0;

    ++nodes_;
    if (ply > seldepth_) seldepth_ = ply;

    // ── TT probe ───────────────────────────────────────────────────────────
    TTEntry tte;
    Move ttMove = 0;
    bool ttHit = !excludedMove && tt_.probe(b.zobristKey(), tte);
    if (ttHit) {
        ttMove = tte.best;
        int ttScore = TranspositionTable::scoreFromTT(tte.score, ply);
        if (!isPV && tte.depth >= depth) {
            if (tte.bound == TT_EXACT) return ttScore;
            if (tte.bound == TT_LOWER && ttScore >= beta)  return ttScore;
            if (tte.bound == TT_UPPER && ttScore <= alpha) return ttScore;
        }
    }

    // ── Syzygy probe (main search, endgame positions) ──────────────────────
    if (!excludedMove && !syzygyPath_.empty() && Syzygy::maxPieces() > 0) {
        int pieceCount = popcount(b.allPieces());
        if (pieceCount <= Syzygy::maxPieces() && b.halfMoveClock() == 0) {
            auto wdl = Syzygy::probeWDL(
                b.pieces(WHITE), b.pieces(BLACK),
                b.pieces(KING),  b.pieces(QUEEN),
                b.pieces(ROOK),  b.pieces(BISHOP),
                b.pieces(KNIGHT),b.pieces(PAWN),
                static_cast<unsigned>(b.halfMoveClock()),
                static_cast<unsigned>(b.castlingRights()),
                static_cast<unsigned>(b.epSquare() == SQ_NONE ? 0 : b.epSquare()),
                b.sideToMove() == WHITE);
            if (wdl != Syzygy::PROBE_FAILED) {
                int tbScore = (wdl == Syzygy::PROBE_WIN)  ?  (MATE_SCORE - ply - 1) :
                              (wdl == Syzygy::PROBE_LOSS) ? -(MATE_SCORE - ply - 1) : DRAW_SCORE;
                TTBound tbBound = (wdl == Syzygy::PROBE_WIN)  ? TT_LOWER :
                                  (wdl == Syzygy::PROBE_LOSS) ? TT_UPPER  : TT_EXACT;
                tt_.store(b.zobristKey(), TranspositionTable::scoreToTT(tbScore, ply),
                          tbBound, depth, 0, static_cast<uint8_t>(rootDepth_));
                if (tbBound == TT_EXACT) return tbScore;
                if (tbBound == TT_LOWER && tbScore >= beta) return tbScore;
                if (tbBound == TT_UPPER && tbScore <= alpha) return tbScore;
                if (tbBound == TT_LOWER && tbScore > alpha) alpha = tbScore;
            }
        }
    }

    // ── Leaf / quiescence ──────────────────────────────────────────────────
    if (depth <= 0) {
        if (depth == 0 && b.isQuiet() && evalCb_) {
            return geminiLeafEval(b);
        }
        return quiescence(b, alpha, beta, ply);
    }

    // ── Check detection ────────────────────────────────────────────────────
    bool inCheck = b.isInCheck();

    // ── Lazy static evaluation (computed once, used by RFP + futility) ─────
    // Sentinel value: UNKNOWN_SCORE means "not yet computed".
    int eval = UNKNOWN_SCORE;
    auto getEval = [&]() -> int {
        if (eval == UNKNOWN_SCORE) eval = b.staticEval();
        return eval;
    };

    // ── Reverse Futility Pruning (static null-move) ─────────────────────────
    // At non-PV nodes with no check and no exclusion, if our static eval already
    // exceeds beta by a depth-scaled margin the position is very likely a fail-high
    // regardless of what moves we search: return early.
    if (!isPV && !inCheck && !excludedMove && depth <= 6) {
        if (getEval() - RFP_MARGIN * depth >= beta)
            return getEval();
    }

    // ── Null-Move Pruning (adaptive R = 2 / 3) ─────────────────────────────
    if (!isPV && !inCheck && !excludedMove && depth >= NMP_MIN_DEPTH) {
        // Skip null move in endgame-like positions to avoid zugzwang
        int nonPawnMat = 0;
        Color c = b.sideToMove();
        for (PieceType pt : {KNIGHT, BISHOP, ROOK, QUEEN})
            nonPawnMat += PIECE_VALUE[pt] * popcount(b.pieces(c, pt));
        if (nonPawnMat > 300) {
            int R = (depth >= 6) ? 3 : 2;   // adaptive reduction
            b.makeNullMove();
            int nullScore = -alphaBeta(b, depth - R - 1, -beta, -beta + 1, ply + 1, false);
            b.unmakeNullMove();
            if (nullScore >= beta) return beta;
        }
    }

    // ── Internal Iterative Deepening (IID) ─────────────────────────────────
    // When we are on a PV node without a TT move and the depth is sufficient,
    // run a shallower search first to populate the TT so we get a good move
    // to search first in the full-depth iteration.
    if (isPV && depth >= IID_MIN_DEPTH && !ttMove && !excludedMove) {
        alphaBeta(b, depth - 2, alpha, beta, ply, true);
        TTEntry iidTTE;
        if (tt_.probe(b.zobristKey(), iidTTE) && iidTTE.best != 0)
            ttMove = iidTTE.best;
    }

    // ── Singular Extension check ────────────────────────────────────────────
    // Before generating moves, probe whether the TT move is singular: if no
    // other move exceeds ttScore - margin we extend the TT move by one ply.
    bool singularExt = false;
    if (ply > 0 && !excludedMove && ttHit && ttMove != 0 && depth >= SING_MIN_DEPTH &&
        tte.depth >= depth - 3 && tte.bound == TT_LOWER && !inCheck) {
        int ttScore = TranspositionTable::scoreFromTT(tte.score, ply);
        // Only consider positions far from mate
        if (ttScore > -MATE_SCORE + 500 && ttScore < MATE_SCORE - 500) {
            int singBeta  = ttScore - depth * 2;
            int singDepth = (depth - 1) / 2;
            int singScore = alphaBeta(b, singDepth, singBeta - 1, singBeta,
                                      ply, false, ttMove);
            if (singScore < singBeta) {
                // TT move is singular: extend it
                singularExt = true;
            } else if (singBeta >= beta) {
                // Multi-cut: multiple moves seem to beat beta, prune early
                return singBeta;
            }
        }
    }

    // ── Generate and sort moves ────────────────────────────────────────────
    MoveList ml = MoveGenerator::generateMoves(b);
    MoveGenerator::scoreMoves(ml, b, ttMove);

    // Apply history heuristic to quiet moves
    Color c = b.sideToMove();
    for (auto& sm : ml) {
        if (!isCapture(sm.move) && !isPromotion(sm.move))
            sm.score += scoreHistory(sm.move, c);
    }

    // Killers
    for (auto& sm : ml) {
        if (!isCapture(sm.move) && ply < 128) {
            if (sm.move == killers_[ply][0]) sm.score += 90000;
            else if (sm.move == killers_[ply][1]) sm.score += 80000;
        }
    }
    std::stable_sort(ml.begin(), ml.end(), std::greater<ScoredMove>());

    // ── Peace Protocol: apply Gemini policy at PV / root nodes ────────────
    bool atRoot = (ply == 0);
    if (isPV || atRoot) applyPeaceProtocol(ml, b, atRoot);

    if (ml.empty()) {
        // Checkmate or stalemate
        return inCheck ? (-MATE_SCORE + ply) : DRAW_SCORE;
    }

    int  bestScore = -INF_SCORE;
    Move bestMove  = 0;
    TTBound bound  = TT_UPPER;
    int  moveCount = 0;

    for (auto& sm : ml) {
        // Skip excluded move for singular extension search
        if (sm.move == excludedMove) continue;

        b.makeMove(sm.move);
        // Verify legality
        Color prev = static_cast<Color>(1 - b.sideToMove());
        Square ks = b.kingSquare(prev);
        if (ks != SQ_NONE && b.isSquareAttacked(ks, b.sideToMove())) {
            b.unmakeMove(sm.move);
            continue;
        }
        ++moveCount;

        bool isQuiet = !isCapture(sm.move) && !isPromotion(sm.move);

        // ── Futility Pruning ─────────────────────────────────────────────
        // At very shallow non-PV nodes, skip quiet moves whose static eval
        // plus a generous margin cannot reach alpha.
        if (!isPV && !inCheck && depth <= 2 && isQuiet && moveCount > 1) {
            if (getEval() + FUTILITY_MARGIN * depth <= alpha) {
                b.unmakeMove(sm.move);
                continue;
            }
        }

        // ── Extensions ──────────────────────────────────────────────────
        int extension = 0;
        if (singularExt && sm.move == ttMove) extension = 1;  // singular extension

        int newDepth = depth - 1 + extension;

        // ── Late Move Reductions (LMR) ─────────────────────────────────
        int score;
        if (!isPV && moveCount > 3 && depth >= 3 && isQuiet && !inCheck) {
            int reduction = 1 + (depth > 6 ? 1 : 0) + (moveCount > 10 ? 1 : 0);
            int reduced = newDepth - reduction;
            if (reduced < 1) reduced = 1;
            score = -alphaBeta(b, reduced, -alpha - 1, -alpha, ply + 1, false);
            if (score > alpha)
                score = -alphaBeta(b, newDepth, -alpha - 1, -alpha, ply + 1, false);
        } else if (!isPV && moveCount > 1) {
            score = -alphaBeta(b, newDepth, -alpha - 1, -alpha, ply + 1, false);
        } else {
            score = -alphaBeta(b, newDepth, -beta, -alpha, ply + 1, isPV);
        }

        // PV re-search
        if (isPV && moveCount > 1 && score > alpha && score < beta)
            score = -alphaBeta(b, newDepth, -beta, -alpha, ply + 1, true);

        b.unmakeMove(sm.move);

        if (score > bestScore) {
            bestScore = score;
            bestMove  = sm.move;
        }
        if (score > alpha) {
            alpha = score;
            bound = TT_EXACT;
            if (score >= beta) {
                if (isQuiet) {
                    updateKillers(sm.move, ply);
                    updateHistory(sm.move, c, depth);
                }
                if (!excludedMove)
                    tt_.store(b.zobristKey(),
                              TranspositionTable::scoreToTT(score, ply),
                              TT_LOWER, depth, bestMove,
                              static_cast<uint8_t>(rootDepth_));
                return beta;
            }
        }
    }

    if (moveCount == 0)
        return inCheck ? (-MATE_SCORE + ply) : DRAW_SCORE;

    if (!excludedMove)
        tt_.store(b.zobristKey(),
                  TranspositionTable::scoreToTT(bestScore, ply),
                  bound, depth, bestMove,
                  static_cast<uint8_t>(rootDepth_));
    return bestScore;
}

// ─── Iterative deepening ──────────────────────────────────────────────────────
SearchInfo Search::iterativeDeepening(Board& b, const SearchLimits& limits) {
    SearchInfo info;
    info.bestMove = 0;

    int maxDepth = limits.depth;
    if (maxDepth < 1) maxDepth = 64;

    Move lastBestMove = 0;

    for (int d = 1; d <= maxDepth; ++d) {
        if (stop_.load() || isTimeUp()) break;

        rootDepth_ = d;
        seldepth_  = 0;
        tt_.newSearch();

        // Aspiration windows (widen exponentially on fail)
        int alpha, beta;
        int delta = 25;
        if (d >= 5) {
            alpha = info.score - delta;
            beta  = info.score + delta;
        } else {
            alpha = -INF_SCORE;
            beta  =  INF_SCORE;
        }

        int score;
        while (true) {
            score = alphaBeta(b, d, alpha, beta, 0, true);
            if (stop_.load() || isTimeUp()) break;
            if (score <= alpha) {
                alpha -= delta;
                delta *= 2;
            } else if (score >= beta) {
                beta += delta;
                delta *= 2;
            } else {
                break;
            }
        }
        if (stop_.load() || isTimeUp()) break;

        info.depth     = d;
        info.seldepth  = seldepth_;
        info.score     = score;
        info.nodes     = nodes_;
        info.hashfull  = static_cast<int>(tt_.hashFull());
        info.scoreString = formatScore(score, 0);

        // Extract PV
        info.pv.clear();
        extractPV(b, info.pv, d);
        if (!info.pv.empty()) info.bestMove = info.pv[0];

        // Report info line
        if (infoCb_) infoCb_(info);

        // Soft-time check: stop between depths once soft limit is reached
        if (!limits.infinite && isSoftTimeUp()) break;

        // Panic extension: if the best move changed, spend a bit more time
        if (lastBestMove != 0 && info.bestMove != lastBestMove && d > 4) {
            softLimit_ = static_cast<int>(softLimit_ * 1.3);
        }
        lastBestMove = info.bestMove;
    }
    return info;
}

// ─── Public startSearch ───────────────────────────────────────────────────────
SearchInfo Search::startSearch(Board& b, const SearchLimits& limits) {
    stop_.store(false);
    nodes_    = 0;
    seldepth_ = 0;
    startTime_ = std::chrono::steady_clock::now();
    std::memset(killers_.data(), 0, sizeof(killers_));
    for (auto& c : history_) for (auto& row : c) row.fill(0);

    // ── Time management ────────────────────────────────────────────────────
    softLimit_ = 0;
    timeLimit_ = 0;

    if (limits.movetime > 0) {
        // Fixed movetime: use it as both soft and hard limit
        timeLimit_ = limits.movetime;
        softLimit_ = limits.movetime;
    } else if (limits.wtime > 0 || limits.btime > 0) {
        int myTime = (b.sideToMove() == WHITE) ? limits.wtime : limits.btime;
        int myInc  = (b.sideToMove() == WHITE) ? limits.winc  : limits.binc;

        // Estimate moves remaining; movestogo=1 means use almost all time
        int moves = (limits.movestogo > 0) ? limits.movestogo : 30;

        // Soft target: time per move plus most of the increment
        softLimit_ = myTime / moves + myInc * 3 / 4;
        softLimit_ = std::max(softLimit_, 20);

        // Hard limit: never exceed half the remaining clock to avoid time forfeits;
        // allow up to 5x soft limit for complex positions (e.g. when we are in time
        // trouble but must complete a critical depth).
        int hardLimit = std::min(myTime / 2, softLimit_ * 5);
        timeLimit_    = std::max(hardLimit, softLimit_);
        timeLimit_    = std::max(timeLimit_, 50);
    }
    // limits.infinite or limits.depth-only: both limits stay 0 (no time limit)

    return iterativeDeepening(b, limits);
}
