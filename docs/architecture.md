# Architecture Reference

This document describes the design and implementation details of each component in the Master-Chess engine.

---

## Table of Contents

- [Type System (`types.h`)](#type-system-typesh)
- [Bitboard Layer (`bitboard.h/.cpp`)](#bitboard-layer-bitboardhcpp)
- [Board State (`board.h/.cpp`)](#board-state-boardhcpp)
- [Move Generation (`movegen.h/.cpp`)](#move-generation-movegenhhcpp)
- [Transposition Table (`transposition.h/.cpp`)](#transposition-table-transpositionhcpp)
- [Search (`search.h/.cpp`)](#search-searchhcpp)
- [UCI Protocol (`uci.h/.cpp`)](#uci-protocol-ucihcpp)
- [Hybrid Search-Transformer Layer](#hybrid-search-transformer-layer)

---

## Type System (`types.h`)

All fundamental types used throughout the engine are defined here.

### Core types

| Type | Underlying type | Description |
|------|----------------|-------------|
| `Bitboard` | `uint64_t` | 64-bit board mask; bit *i* corresponds to square *i* |
| `Square` | `int` | Square index 0–63; `A1=0`, `H8=63`, file-major order |
| `Move` | `uint32_t` | Packed move word (see below) |

### Move encoding

```
 bits 15-12   bits 11-6    bits 5-0
┌──────────┬────────────┬──────────┐
│  flags   │    to      │   from   │
│  (4 bit) │  (6 bit)   │  (6 bit) │
└──────────┴────────────┴──────────┘
```

Helper functions `makeMove`, `moveFrom`, `moveTo`, and `moveFlag` in `types.h` pack and unpack moves.

### Move flags (`MoveFlag`)

| Value | Name | Description |
|-------|------|-------------|
| 0 | `QUIET` | Non-capture, non-special move |
| 1 | `DOUBLE_PUSH` | Pawn double push (sets en passant square) |
| 2 | `KING_CASTLE` | Kingside castling |
| 3 | `QUEEN_CASTLE` | Queenside castling |
| 4 | `CAPTURE` | Standard capture |
| 5 | `EP_CAPTURE` | En passant capture |
| 8–11 | `PR_KNIGHT`…`PR_QUEEN` | Quiet promotions |
| 12–15 | `CPR_KNIGHT`…`CPR_QUEEN` | Capture promotions |

Bits 2 (`& 4`) and 3 (`& 8`) serve as capture and promotion flags respectively, allowing fast classification without a full switch statement.

### Score constants

| Constant | Value | Meaning |
|----------|-------|---------|
| `INF_SCORE` | 32000 | Initial alpha/beta window bounds |
| `MATE_SCORE` | 31000 | Forced mate (distance from root subtracted) |
| `DRAW_SCORE` | 0 | Stalemate / repetition / 50-move draw |

### Piece values (centipawns)

| Piece | Value |
|-------|-------|
| Pawn | 100 |
| Knight | 320 |
| Bishop | 330 |
| Rook | 500 |
| Queen | 900 |
| King | 20000 |

---

## Bitboard Layer (`bitboard.h/.cpp`)

### Bit utilities (inline, `bitboard.h`)

| Function | Description |
|----------|-------------|
| `sqBit(s)` | Returns a bitboard with only square `s` set |
| `testBit(b, s)` | Tests whether square `s` is set in `b` |
| `setBit(b, s)` | Sets square `s` in `b` |
| `clearBit(b, s)` | Clears square `s` in `b` |
| `popcount(b)` | Number of set bits (delegates to `std::popcount`) |
| `lsb(b)` | Index of least-significant set bit (`std::countr_zero`) |
| `popLsb(b)` | Returns `lsb(b)` and clears that bit in `b` |

### File and rank masks

Pre-computed constant bitboards `FILE_A`…`FILE_H` and `RANK_1`…`RANK_8` provide masks for entire files and ranks. `NOT_FILE_A` and `NOT_FILE_H` are used by the shift helpers to prevent wrap-around.

### Directional shift helpers

| Function | Shift |
|----------|-------|
| `shiftN(b)` | `b << 8` |
| `shiftS(b)` | `b >> 8` |
| `shiftE(b)` | `(b & NOT_FILE_H) << 1` |
| `shiftW(b)` | `(b & NOT_FILE_A) >> 1` |
| `shiftNE/NW/SE/SW` | Combined rank and file shifts |

### Attack tables (`Attacks` namespace, `bitboard.cpp`)

`Attacks::init()` must be called once at program startup (before any board or search operation). It populates:

- `knightAttacks[64]` — all knight destinations from each square
- `kingAttacks[64]` — all king destinations from each square
- `pawnAttacks[2][64]` — pawn attack squares for each color and square

Sliding-piece attacks (`rookAttacks`, `bishopAttacks`, `queenAttacks`) use a classical ray-fill algorithm: iterate each ray direction until an occupied square or board edge is hit. This is correct and straightforward; a future improvement would be magic bitboards for higher throughput (see [ROADMAP.md](../ROADMAP.md)).

---

## Board State (`board.h/.cpp`)

### Data layout

```cpp
Bitboard  byType_[PIECE_TYPE_NB]   // one bitboard per piece type (all colors)
Bitboard  byColor_[COLOR_NB]       // one bitboard per color (all piece types)
Piece     board_[64]               // mailbox: piece at each square (fast piece lookup)
Color     stm_                     // side to move
StateInfo state_                   // current state snapshot (see below)
int       fullMove_                // full-move counter
std::vector<StateInfo> history_    // stack for unmake
std::vector<Move>      moveHistory_
```

The redundant triple representation (two bitboard arrays + mailbox) enables:
- Fast *all pieces of type X* and *all pieces of color C* queries via bitboard AND
- Fast *what piece is on square S* via the mailbox without iterating bitboards

### `StateInfo`

Captures everything needed to restore a position on unmake:

| Field | Description |
|-------|-------------|
| `zobristKey` | Full Zobrist hash before the move |
| `epSquare` | En passant target square (`SQ_NONE` if none) |
| `castling` | Castling rights bitmask |
| `halfMoveClock` | 50-move rule counter |
| `captured` | Piece removed from the target square |

### Zobrist hashing

Zobrist keys are initialised once with a fixed-seed `std::mt19937_64` for reproducibility. The hash is updated incrementally in `makeMove` and restored from `history_` in `unmakeMove`. Components:

- One key per (piece, square) combination
- One key for the side to move
- 16 keys for the castling rights nibble (0–15)
- 8 keys for the en passant file

### Static evaluation (`staticEval`)

The evaluation is material + piece-square tables (PST). PST values are sourced from the PeSTO/Rofchade tables (midgame only). The score is always returned from White's perspective; the caller negates for Black.

---

## Move Generation (`movegen.h/.cpp`)

### `MoveList`

```cpp
struct ScoredMove { Move move; int score; };
using MoveList = std::vector<ScoredMove>;
```

### Generation pipeline

`MoveGenerator::generateMoves(board)` calls six piece-specific generators in sequence: pawn, knight, bishop, rook, queen, king. Each generator iterates the appropriate bitboard and appends to `MoveList`.

**Pawn moves** handle: quiet single push, double push (with `DOUBLE_PUSH` flag), captures (with `CAPTURE` flag), en passant captures (`EP_CAPTURE`), and all eight promotion types.

**Castling** is generated inside `genKingMoves` after verifying that intermediate squares are not attacked and the king and rook have not moved.

Moves are **pseudo-legal**: the caller is responsible for filtering illegal moves (king left in check) via `makeMove` → `isInCheck` → `unmakeMove`.

### Move scoring (`scoreMoves`)

| Priority | Condition | Score |
|----------|-----------|-------|
| 1st | TT move | `INT_MAX` |
| 2nd | Capture | MVV-LVA: `victim_value * 10 - attacker_value` |
| 3rd | Promotion | piece value of promotion target |
| 4th | Killer moves | small bonus based on slot |
| 5th | History | accumulated history score |
| Default | Quiet | 0 |

### `generateCaptures`

Used exclusively in quiescence search. Returns only moves with `isCapture(m)` true, avoiding futile quiet moves in the quiescence loop.

---

## Transposition Table (`transposition.h/.cpp`)

### Entry format

```cpp
struct TTEntry {
    uint64_t key;    // full Zobrist key (for verification)
    int16_t  score;  // centipawn score (mate-normalised)
    Move     best;   // best move from this position
    uint8_t  depth;  // search depth
    TTBound  bound;  // EXACT | LOWER | UPPER
    uint8_t  age;    // search generation counter
};
```

### Bucket structure

Each index maps to a `Bucket` containing two entries:

| Slot | Replacement policy |
|------|--------------------|
| `[0]` | **Depth-preferred**: replaced only if the new entry has greater depth |
| `[1]` | **Always-replace**: always overwritten with the newest entry |

This two-bucket scheme retains deep analyses (slot 0) while always accepting the most recent position (slot 1).

### Indexing

```cpp
size_t indexFor(uint64_t key) = key & (numBuckets_ - 1)
```

`numBuckets_` is always a power of two so the modulo is a cheap bitwise AND.

### Mate score normalisation

Mate scores are stored relative to the *current root* but retrieved relative to the *current ply*. `scoreToTT(score, ply)` adjusts mates by `+ply` before storage; `scoreFromTT(score, ply)` adjusts by `-ply` on retrieval. This ensures a forced-mate score retains its correct distance regardless of where in the tree it was stored.

---

## Search (`search.h/.cpp`)

### Algorithm overview

```
startSearch
  └─ iterativeDeepening(depth 1..N)
       └─ alphaBeta(depth, α, β, ply, isPV)
            ├─ TT probe → cutoff or best-move hint
            ├─ generateMoves + scoreMoves
            ├─ [Peace Protocol at root/PV nodes]
            ├─ foreach move:
            │    makeMove → recurse alphaBeta(depth-1) → unmakeMove
            │    alpha/beta update
            ├─ quiescence(α, β, ply)   [at depth==0]
            └─ TT store
```

### Iterative deepening

The engine searches to depth 1, then 2, then 3, etc. Each completed depth provides an increasingly accurate best move and a PV to seed the next iteration's move ordering. The search halts when the time limit is reached or the maximum depth is reached.

### Alpha-beta pruning

Standard negamax alpha-beta with fail-soft bounds. The search distinguishes PV nodes (`isPV=true`) from non-PV nodes to enable future selective extensions.

### Quiescence search

Called when `depth == 0`. Continues the search through captures (and checks in future) to avoid the horizon effect. Uses `generateCaptures` for efficiency. The `stand-pat` (static eval) is used as a lower bound; captures that cannot improve alpha are pruned (delta pruning planned for Phase 2).

### Move ordering

1. TT best move
2. Captures ordered by MVV-LVA
3. Killer moves (2 per ply)
4. History heuristic (accumulated over the search)
5. Quiet moves

### Time management

`isTimeUp()` checks elapsed time against `timeLimit_` (derived from the UCI `go` parameters). The check is performed every node inside `alphaBeta`. When the remaining time is expired, the search sets `stop_` and unwinds immediately.

### Search heuristics

**Killer moves**: Two quiet moves per ply that caused a beta cutoff are saved. They are tried before other quiet moves in sibling nodes.

**History heuristic**: A 3-D array `history_[color][from][to]` accumulates `depth²` bonuses for moves that improved alpha. Used as a tiebreaker in move ordering for quiet moves.

---

## UCI Protocol (`uci.h/.cpp`)

`UCIEngine` implements the [Universal Chess Interface](https://www.chessprogramming.org/UCI) specification. Communication is via unbuffered `stdin`/`stdout`.

### Threading model

The UCI main loop runs on the **main thread**. When `go` is received, the search is launched on a **dedicated search thread** (`searchThread_`). The only cross-thread communication is via `searching_` (an `std::atomic<bool>`) and `Search::stop_` (an `std::atomic<bool>`). `stop` and `quit` commands set `stop_` which causes the search thread to terminate at the next time check.

### Command dispatch

| Incoming token | Handler |
|---------------|---------|
| `uci` | `cmdUci` — prints `id` lines, options, `uciok` |
| `isready` | `cmdIsReady` — prints `readyok` |
| `ucinewgame` | `cmdUciNewGame` — clears TT, resets board |
| `position` | `cmdPosition` — parses FEN + move list |
| `go` | `cmdGo` — parses limits, launches search thread |
| `stop` | `cmdStop` — sets `stop_` flag |
| `setoption` | `cmdSetOption` — handles `Hash` size |
| `quit` | exits the loop |

### Info output format

```
info depth D seldepth SD score cp S nodes N nps NPS hashfull H time T pv m1 m2 ...
```

Mate scores are reported as `score mate N` where N is the number of moves to mate (positive = engine wins, negative = engine is being mated).

---

## Hybrid Search-Transformer Layer

The engine exposes two callback hooks that allow an external LLM (Gemini or similar) to influence the search without requiring recompilation.

### `GeminiPolicyCb` — Peace Protocol

```cpp
using PolicyWeights = std::vector<std::pair<Move, float>>;
using GeminiPolicyCb = std::function<PolicyWeights(const Board&)>;
```

Called once per root search at each depth before move ordering. The callback returns a list of `(move, policy_score)` pairs. The `applyPeaceProtocol` function applies these scores to the move sorter:

- The top `PEACE_TOP_N` moves receive a large ordering bonus (`policy_score × 500000 + rank_bonus`)
- Remaining moves receive a small penalty (`-50000`) to discourage exploration of low-priority lines

This effectively steers the tree towards humanly logical continuations while still allowing the engine to find tactical refutations.

### `GeminiEvalCb` — Leaf Evaluation

```cpp
using GeminiEvalCb = std::function<int(const Board&)>;
```

Called instead of `Board::staticEval()` when the remaining search depth is ≤ `TRANSFORMER_THRESHOLD`. At these shallow depths, static PST evaluation is least reliable; delegating to a Gemini value head can provide positionally superior assessments.

**Fallback chain**: If `GeminiEvalCb` is not registered, `geminiLeafEval` falls back to `Board::staticEval()` transparently.

### Graceful degradation

Both callback paths include exception handlers (`try/catch (...)`) so that a failing or unavailable Gemini endpoint does not crash or stall the search. The engine silently falls back to classical evaluation in that case.
