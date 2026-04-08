#include "search.h"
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

    int standPat = b.staticEval();
    if (standPat >= beta) return beta;
    if (standPat > alpha) alpha = standPat;

    if (ply >= QUIESCENCE_DEPTH) return alpha;

    MoveList ml = MoveGenerator::generateCaptures(b);
    MoveGenerator::scoreMoves(ml, b);

    for (auto& sm : ml) {
        // Delta pruning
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

// ─── Alpha-Beta with all Peace Protocol hooks ─────────────────────────────────
int Search::alphaBeta(Board& b, int depth, int alpha, int beta, int ply, bool isPV) {
    if (stop_.load() || isTimeUp()) return 0;

    ++nodes_;

    // ── TT probe ───────────────────────────────────────────────────────────
    TTEntry tte;
    Move ttMove = 0;
    bool ttHit = tt_.probe(b.zobristKey(), tte);
    if (ttHit) {
        ttMove = tte.best;
        int ttScore = TranspositionTable::scoreFromTT(tte.score, ply);
        if (!isPV && tte.depth >= depth) {
            if (tte.bound == TT_EXACT) return ttScore;
            if (tte.bound == TT_LOWER && ttScore >= beta)  return ttScore;
            if (tte.bound == TT_UPPER && ttScore <= alpha) return ttScore;
        }
    }

    // ── Transformer leaf evaluation (Peace Protocol / GPU hook) ────────────
    // At shallow depths with quiet positions, delegate to Gemini for
    // strategic evaluation instead of pure static eval.
    if (depth <= 0) {
        if (depth == 0 && b.isQuiet() && evalCb_) {
            return geminiLeafEval(b);
        }
        return quiescence(b, alpha, beta, ply);
    }

    // ── Null-Move Pruning ──────────────────────────────────────────────────
    bool inCheck = b.isInCheck();
    if (!isPV && !inCheck && depth >= 3) {
        // Skip null move if few pieces remain (zugzwang risk)
        int nonPawnMat = 0;
        Color c = b.sideToMove();
        for (PieceType pt : {KNIGHT, BISHOP, ROOK, QUEEN})
            nonPawnMat += PIECE_VALUE[pt] * popcount(b.pieces(c, pt));
        if (nonPawnMat > 300) {
            // Make a "null" move (just flip side)
            Move nullM = makeMove(SQ_NONE, SQ_NONE);
            b.makeMove(nullM);
            int nullScore = -alphaBeta(b, depth - 3, -beta, -beta + 1, ply + 1, false);
            b.unmakeMove(nullM);
            if (nullScore >= beta) return beta;
        }
    }

    // ── Generate and sort moves ────────────────────────────────────────────
    MoveList ml = MoveGenerator::generateMoves(b);
    MoveGenerator::scoreMoves(ml, b, ttMove);

    // Apply history heuristic to quiet moves
    Color c = b.sideToMove();
    for (auto& sm : ml)
        if (!isCapture(sm.move) && !isPromotion(sm.move))
            sm.score += scoreHistory(sm.move, c);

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
        b.makeMove(sm.move);
        // Verify legality
        Color prev = static_cast<Color>(1 - b.sideToMove());
        Square ks = b.kingSquare(prev);
        if (ks != SQ_NONE && b.isSquareAttacked(ks, b.sideToMove())) {
            b.unmakeMove(sm.move);
            continue;
        }
        ++moveCount;

        // ── Late Move Reductions (LMR) ─────────────────────────────────
        int newDepth = depth - 1;
        int score;
        bool isQuiet = !isCapture(sm.move) && !isPromotion(sm.move);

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

    int alpha = -INF_SCORE, beta = INF_SCORE;

    for (int d = 1; d <= maxDepth; ++d) {
        if (stop_.load() || isTimeUp()) break;

        rootDepth_ = d;
        tt_.newSearch();

        // Aspiration window (widen if score falls outside)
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

        info.depth  = d;
        info.score  = score;
        info.nodes  = nodes_;
        info.hashfull = static_cast<int>(tt_.hashFull());
        info.scoreString = formatScore(score, 0);

        // Extract PV
        info.pv.clear();
        extractPV(b, info.pv, d);
        if (!info.pv.empty()) info.bestMove = info.pv[0];

        // Report info line
        if (infoCb_) infoCb_(info);
    }
    return info;
}

// ─── Public startSearch ───────────────────────────────────────────────────────
SearchInfo Search::startSearch(Board& b, const SearchLimits& limits) {
    stop_.store(false);
    nodes_ = 0;
    startTime_ = std::chrono::steady_clock::now();
    std::memset(killers_.data(), 0, sizeof(killers_));
    for (auto& c : history_) for (auto& row : c) row.fill(0);

    // Calculate time limit
    if (limits.movetime > 0) {
        timeLimit_ = limits.movetime;
    } else if (limits.wtime > 0 || limits.btime > 0) {
        int myTime = (b.sideToMove() == WHITE) ? limits.wtime : limits.btime;
        int myInc  = (b.sideToMove() == WHITE) ? limits.winc  : limits.binc;
        int moves  = (limits.movestogo > 0) ? limits.movestogo : 30;
        timeLimit_  = myTime / moves + myInc / 2;
        timeLimit_  = std::max(timeLimit_, 50);
    } else {
        timeLimit_ = 0; // unlimited
    }

    return iterativeDeepening(b, limits);
}
