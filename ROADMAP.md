# Master-Chess Roadmap

This document outlines the planned development milestones for Master-Chess. Items are grouped into phases. Completed items are marked ✅; in-progress items are marked 🔄; planned items are unmarked.

---

## Phase 1 — Core Engine (✅ Complete)

The foundational chess engine is fully implemented and tested.

- ✅ Bitboard board representation with 64-bit `uint64_t` boards
- ✅ Pre-computed attack tables (knight, king, pawns) and classical fill for sliding pieces
- ✅ Full FEN parsing and generation (castling rights, en passant, clocks)
- ✅ Zobrist hashing with incremental updates on make/unmake
- ✅ Pseudo-legal move generation with legality filtering
- ✅ Move scoring: MVV-LVA captures, promotions, killer moves, history heuristic
- ✅ Iterative deepening alpha-beta with principal variation extraction
- ✅ Quiescence search (depth 8)
- ✅ Two-bucket transposition table (depth-preferred + always-replace) with age-based replacement
- ✅ Mate-score normalisation in TT
- ✅ Piece-square table static evaluation
- ✅ UCI protocol loop (`uci`, `isready`, `position`, `go`, `stop`, `quit`, `setoption`)
- ✅ Time management (fixed movetime, per-side clock with increment)
- ✅ Peace Protocol callback interface for Gemini policy weights
- ✅ Gemini evaluation callback interface for leaf-node scoring
- ✅ Unit tests for bitboards, board state, search, TT, and Peace Protocol

---

## Phase 2 — Search Improvements (✅ Complete)

Strengthen the classical search to reduce tactical errors and improve time usage.

- ✅ Null-move pruning (R=2/3 adaptive) — also fixed critical `unmakeMove` capture-restore bug
- ✅ Late move reductions (LMR)
- ✅ Futility pruning and reverse futility pruning
- ✅ Aspiration windows in iterative deepening
- ✅ Internal iterative deepening (IID) when no TT move is available
- ✅ Delta pruning in quiescence search
- ✅ Singular extension and multi-cut pruning
- ✅ Improved time management: soft/hard limits, panic time, increment usage, movestogo handling
- ✅ Syzygy endgame tablebase probing infrastructure (`USE_SYZYGY` CMake option + fathom stub)

---

## Phase 3 — Evaluation Enhancements

Improve the static evaluator to provide a stronger baseline when the Gemini callback is absent.

- Passed pawn detection and bonus
- Doubled, isolated, and backward pawn penalties
- King safety: pawn shelter, open files near king, attacker count
- Mobility evaluation (weighted reachable squares per piece)
- Rook on open/semi-open file bonus
- Outpost bonuses for knights and bishops
- Bishop pair bonus
- Endgame detection and tapered evaluation (interpolation between middlegame and endgame scores)
- Basic drawn-endgame recognition (K vs K, KN vs K, KB vs K, etc.)

---

## Phase 4 — Gemini / LLM Integration

Formalise and deepen the hybrid search-transformer layer.

- Design and document the Gabriel bridge protocol (structured interface between the engine and any LLM orchestration layer)
- Policy head integration: normalise raw logits into `PolicyWeights`; handle temperature scaling
- Value head integration: calibrate Gemini centipawn output to match the engine's internal scale
- Confidence-gated delegation: only invoke Gemini eval when position complexity exceeds a threshold
- Fallback chain: Gemini → neural network (NNUE) → static PST eval
- Latency budget: enforce a per-move Gemini query timeout so the search never stalls
- Optional NNUE evaluation layer as an intermediate fallback between static PST and Gemini

---

## Phase 5 — Infrastructure and Tooling

Improve developer experience and long-term maintainability.

- GitHub Actions CI: build matrix (GCC, Clang, MSVC) + test run on every push and pull request
- Automated performance regression suite: compare NPS and test-position scores against a baseline binary
- `clang-format` configuration file and CI enforcement
- `clang-tidy` static analysis integration
- Benchmark suite (perft, tactical test sets: WAC, CCR, STS)
- Conan or vcpkg package manifest for optional dependencies (fathom, Catch2)
- Docker image for reproducible builds

---

## Phase 6 — Advanced Features

Long-term aspirations once the engine is competitive.

- Opening book support (Polyglot `.bin` format)
- Monte Carlo Tree Search (MCTS) variant as an alternative search back-end
- Multi-PV mode (`MultiPV` UCI option)
- Pondering improvements and `ponderhit` support
- Chess960 (Fischer Random) support
- Analysis mode: annotate games with blunder detection and alternative lines
- Web assembly build for browser-based play
- Rating estimation against established engines (Stockfish, Leela) via `cutechess-cli` gauntlets

---

## Version History

| Version | Description |
|---------|-------------|
| 1.0.0 | Initial release — full Phase 1 feature set |
| 1.1.0 | Phase 2 complete — all search improvements, capture-restore bug fix |

---

*This roadmap is subject to change. Community feedback and contributions are welcome — see [CONTRIBUTING.md](CONTRIBUTING.md).*
