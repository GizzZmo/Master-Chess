#pragma once
#include "board.h"
#include "movegen.h"
#include "transposition.h"
#include <functional>
#include <atomic>
#include <chrono>
#include <string>
#include <array>
#include <vector>

// ─── Search limits ────────────────────────────────────────────────────────────
struct SearchLimits {
    int  depth      = 64;        // maximum depth
    int  movetime   = 0;         // fixed time in ms (0 = unlimited)
    int  wtime      = 0;         // white clock ms
    int  btime      = 0;         // black clock ms
    int  winc       = 0;
    int  binc       = 0;
    int  movestogo  = 0;
    bool infinite   = false;
    bool ponder     = false;
};

// ─── Search information per node ─────────────────────────────────────────────
struct SearchInfo {
    int   depth         = 0;
    int   seldepth      = 0;
    long  nodes         = 0;
    int   score         = 0;
    int   hashfull      = 0;
    Move  bestMove      = 0;
    std::vector<Move> pv;
    std::string       scoreString; // "cp X" or "mate N"
};

// ─── Peace Protocol: Gemini policy callback ───────────────────────────────────
//
// The engine calls this function before sorting moves at the root.  It returns
// a vector of (move, policy_score) pairs from the Gemini orchestration layer.
// The move sorter uses these scores to prioritise the top-N "humanly logical"
// moves and reduce the effective branching factor toward the top-N strategically
// preferred moves.
//
using PolicyWeights = std::vector<std::pair<Move, float>>;
using GeminiPolicyCb = std::function<PolicyWeights(const Board&)>;

// ─── Search ───────────────────────────────────────────────────────────────────
class Search {
public:
    // Configuration knobs
    static constexpr int TRANSFORMER_THRESHOLD = 4;  // depth <= N -> use Gemini eval
    static constexpr int PEACE_TOP_N           = 3;  // Peace Protocol: top-N moves
    static constexpr int QUIESCENCE_DEPTH      = 8;  // max quiescence depth

    // Phase 2 pruning margins
    static constexpr int RFP_MARGIN        = 80;   // reverse futility: cp per depth
    static constexpr int FUTILITY_MARGIN   = 120;  // forward futility: base cp
    static constexpr int NMP_MIN_DEPTH     = 3;    // min depth for null-move pruning
    static constexpr int IID_MIN_DEPTH     = 4;    // min depth for IID on PV
    static constexpr int SING_MIN_DEPTH    = 8;    // min depth for singular extension

    explicit Search(TranspositionTable& tt);

    // Attach Gemini callbacks (optional - falls back to static eval when absent)
    void setGeminiPolicyCb(GeminiPolicyCb cb) { policyCb_ = std::move(cb); }

    // Callback type for GPU-accelerated Gemini evaluation
    using GeminiEvalCb = std::function<int(const Board&)>;
    void setGeminiEvalCb(GeminiEvalCb cb)     { evalCb_   = std::move(cb); }

    // Callback invoked after each completed depth iteration
    using InfoCb = std::function<void(const SearchInfo&)>;
    void setInfoCb(InfoCb cb)                 { infoCb_   = std::move(cb); }

    // Optional Syzygy tablebase path (empty = disabled)
    void setSyzygyPath(const std::string& path) { syzygyPath_ = path; }

    // Main entry point
    SearchInfo startSearch(Board& b, const SearchLimits& limits);

    // Stop the search from another thread
    void requestStop() { stop_.store(true); }

private:
    TranspositionTable& tt_;
    GeminiPolicyCb      policyCb_;
    GeminiEvalCb        evalCb_;
    InfoCb              infoCb_;
    std::atomic<bool>   stop_  { false };
    std::string         syzygyPath_;

    // Per-search state
    long   nodes_     = 0;
    int    seldepth_  = 0;
    int    rootDepth_ = 0;
    std::chrono::steady_clock::time_point startTime_;
    int    timeLimit_ = 0;  // hard time limit ms, 0 = no limit
    int    softLimit_ = 0;  // soft time limit ms (stop between depths), 0 = no limit

    // Killer moves heuristic [ply][slot]
    std::array<std::array<Move,2>, 128> killers_ {};
    // History heuristic [color][from][to]
    std::array<std::array<std::array<int,64>,64>,2> history_ {};

    // Iterative deepening
    SearchInfo iterativeDeepening(Board& b, const SearchLimits& limits);

    // Alpha-Beta + Quiescence
    // excludedMove: when non-zero, that move is skipped (singular extension probe)
    int alphaBeta(Board& b, int depth, int alpha, int beta, int ply, bool isPV,
                  Move excludedMove = 0);
    int quiescence(Board& b, int alpha, int beta, int ply);

    // Peace Protocol helpers
    // Apply Gemini policy weights to move list: boost top-N moves,
    // optionally prune moves below a threshold from deeper search.
    void applyPeaceProtocol(MoveList& ml, const Board& b, bool rootNode);

    // GPU/Gemini evaluation at leaf nodes
    int geminiLeafEval(const Board& b);

    // Utility
    bool isTimeUp() const;
    bool isSoftTimeUp() const;
    void updateKillers(Move m, int ply);
    int  scoreHistory(Move m, Color c) const;
    void updateHistory(Move m, Color c, int depth);
    void extractPV(Board& b, std::vector<Move>& pv, int maxDepth);
    std::string formatScore(int score, int ply) const;
};
