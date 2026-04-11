# Master-Chess

**Master-Chess** is a UCI-compatible chess engine that fuses classical α-β search with a *Hybrid Search-Transformer* architecture. The engine exposes a clean callback interface so that a Gemini (or any large language model) orchestration layer can inject policy weights and positional evaluations at runtime — without touching the core search logic.

---

## Table of Contents

- [Features](#features)
- [Architecture Overview](#architecture-overview)
- [Requirements](#requirements)
- [Building](#building)
- [Usage](#usage)
  - [Running as a UCI Engine](#running-as-a-uci-engine)
  - [Supported UCI Commands](#supported-uci-commands)
  - [Supported UCI Options](#supported-uci-options)
- [Engine Configuration](#engine-configuration)
- [Project Structure](#project-structure)
- [Testing](#testing)
- [Contributing](#contributing)
- [Roadmap](#roadmap)
- [License](#license)

---

## Features

- **Full UCI protocol** — plug into any UCI-compatible GUI (Arena, CuteChess, Scid, Banksia, etc.)
- **Bitboard representation** — 64-bit `uint64_t` boards with hardware `popcount` / `lsb` via C++20 `<bit>`
- **Classical attack tables** — pre-computed knight, king, and pawn attack tables; classical fill for sliding pieces
- **Alpha-Beta search** — negamax with:
  - Iterative deepening
  - Principal Variation (PV) extraction
  - Null-move pruning
  - Killer-move heuristic (2 slots per ply)
  - History heuristic
  - Quiescence search (depth 8)
- **Transposition table** — two-bucket (depth-preferred + always-replace) with mate-score normalisation and age-based replacement
- **Peace Protocol** — optional Gemini policy-head callback that re-orders root moves, shrinking the effective branching factor toward the top-N strategically preferred moves
- **Gemini evaluation hook** — at shallow depths (≤ `TRANSFORMER_THRESHOLD`), the engine can delegate leaf evaluation to a GPU-accelerated Gemini model
- **FEN I/O** — full FEN parsing and generation including castling rights, en passant, half-move clock, and full-move number
- **Zobrist hashing** — incremental hash updates on make/unmake; used for TT keying and repetition detection

---

## Architecture Overview

```
┌──────────────────────────────────────────────────────────┐
│                        UCI Loop                          │
│  (uci.cpp / uci.h)  stdin ↔ stdout                      │
└────────────────────┬─────────────────────────────────────┘
                     │
          ┌──────────▼──────────┐
          │      Search         │  Alpha-Beta + Quiescence
          │  (search.cpp/.h)    │  Iterative deepening
          │                     │  Peace Protocol callback
          └──┬──────────────┬───┘
             │              │
   ┌─────────▼──┐   ┌───────▼────────────┐
   │  MoveGen   │   │ TranspositionTable  │
   │(movegen.*)  │   │ (transposition.*)   │
   └─────────┬──┘   └────────────────────┘
             │
   ┌─────────▼──────────┐
   │       Board        │  FEN I/O, make/unmake, Zobrist
   │   (board.cpp/.h)   │  static PST evaluation
   └─────────┬──────────┘
             │
   ┌─────────▼──────────┐
   │     Bitboard       │  Attack tables, bit utilities
   │  (bitboard.cpp/.h) │  File/rank masks, shift helpers
   └────────────────────┘
```

The **Gemini bridge** is an optional external layer. It communicates with the engine through two callbacks registered on the `Search` object:

| Callback | Type | Purpose |
|----------|------|---------|
| `GeminiPolicyCb` | `PolicyWeights(const Board&)` | Returns per-move policy scores used to re-order root moves (*Peace Protocol*) |
| `GeminiEvalCb` | `int(const Board&)` | Returns a centipawn score used instead of static PST eval at shallow depths |

When neither callback is registered the engine operates entirely on classical evaluation and move ordering.

---

## Requirements

| Dependency | Version |
|------------|---------|
| C++ compiler | C++20 (GCC ≥ 10, Clang ≥ 12, MSVC ≥ 19.29) |
| CMake | ≥ 3.16 |

No third-party libraries are required. The Gemini integration callbacks are injected at runtime and the engine compiles and runs fully without them.

---

## Building

```bash
# Clone the repository
git clone https://github.com/GizzZmo/Master-Chess.git
cd Master-Chess

# Configure (Release by default)
cmake -B build -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build --parallel

# The engine binary is at:
./build/master-chess
```

### Debug build (with AddressSanitizer)

```bash
cmake -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --parallel
```

---

## Usage

### Running as a UCI Engine

```bash
./build/master-chess
```

The engine then waits for UCI commands on standard input. Typical interaction (note: the engine self-identifies as `MasterChess` per the UCI `id name` response):

```
uci
id name MasterChess (Michael Defense)
id author Hybrid Search-Transformer System
option name Hash type spin default 64 min 1 max 4096
uciok

isready
readyok

position startpos
go depth 6
info depth 1 score cp 14 nodes 21 nps 21000 pv e2e4
info depth 2 score cp 0  nodes 87 nps 43500 pv e2e4 e7e5
...
bestmove e2e4
```

### Supported UCI Commands

| Command | Description |
|---------|-------------|
| `uci` | Identify the engine and list options |
| `isready` | Synchronise — engine replies `readyok` |
| `ucinewgame` | Reset for a new game (clears TT) |
| `position [startpos\|fen <fen>] [moves <m1> ...]` | Set the board position |
| `go [depth N] [movetime N] [wtime N btime N winc N binc N movestogo N] [infinite] [ponder]` | Start search |
| `stop` | Abort the current search immediately |
| `quit` | Exit the engine |

### Supported UCI Options

| Option | Type | Default | Range | Description |
|--------|------|---------|-------|-------------|
| `Hash` | spin | 64 | 1 – 4096 | Transposition table size in MB |

---

## Engine Configuration

The following compile-time constants in `search.h` control the hybrid behaviour:

| Constant | Default | Description |
|----------|---------|-------------|
| `TRANSFORMER_THRESHOLD` | 4 | Remaining depth ≤ this value triggers `GeminiEvalCb` instead of static PST eval |
| `PEACE_TOP_N` | 3 | Number of top policy moves that receive an ordering bonus from `GeminiPolicyCb` |
| `QUIESCENCE_DEPTH` | 8 | Maximum quiescence search depth |

---

## Project Structure

```
Master-Chess/
├── CMakeLists.txt          # Build system
├── LICENSE
├── README.md
├── CONTRIBUTING.md         # Development guidelines
├── ROADMAP.md              # Planned features and milestones
├── docs/
│   └── architecture.md     # Detailed component documentation
├── src/
│   └── engine/
│       ├── types.h         # Square, Piece, Move types and constants
│       ├── bitboard.h/.cpp # Bitboard utilities and attack tables
│       ├── board.h/.cpp    # Board state, FEN I/O, make/unmake, Zobrist, PST eval
│       ├── movegen.h/.cpp  # Pseudo-legal move generation and move scoring
│       ├── transposition.h/.cpp  # Two-bucket transposition table
│       ├── search.h/.cpp   # Iterative-deepening alpha-beta + Peace Protocol
│       ├── uci.h/.cpp      # UCI protocol loop
│       └── main.cpp        # Entry point
└── tests/
    ├── test_bitboard.cpp   # Bitboard and attack-table unit tests
    ├── test_board.cpp      # Board state, FEN, and move execution tests
    └── test_search.cpp     # Search, TT, and Peace Protocol unit tests
```

---

## Testing

```bash
# Build and run all unit tests
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Or run the test binary directly for verbose output:

```bash
./build/master-chess-tests
```

Expected output:

```
=== Results: N passed, 0 failed ===
```

---

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for development guidelines, code style, branching strategy, and the pull-request process.

---

## Roadmap

See [ROADMAP.md](ROADMAP.md) for the planned feature milestones and long-term vision.

---

## License

This project is licensed under the terms in the [LICENSE](LICENSE) file.

