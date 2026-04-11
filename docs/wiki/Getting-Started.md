# Getting Started

This page walks you through running Master-Chess for the first time, issuing UCI commands by hand, and using the built-in debug tools.

---

## Table of Contents

- [Launching the Engine](#launching-the-engine)
- [The UCI Handshake](#the-uci-handshake)
- [Setting a Position](#setting-a-position)
- [Searching for the Best Move](#searching-for-the-best-move)
- [Reading the Search Output](#reading-the-search-output)
- [Debug Commands](#debug-commands)
- [Configuring Options](#configuring-options)
- [Typical Game Session](#typical-game-session)

---

## Launching the Engine

```bash
./build/master-chess          # Linux / macOS
build\Release\master-chess.exe   # Windows
```

The engine starts silently and waits for commands on **stdin**. All output goes to **stdout**. This is standard UCI behaviour — the engine is driven by a chess GUI or by typing commands directly.

---

## The UCI Handshake

Type `uci` and press Enter:

```
uci
id name MasterChess (Michael Defense)
id author Hybrid Search-Transformer System
option name Hash type spin default 64 min 1 max 8192
option name Threads type spin default 1 min 1 max 1
option name GeminiEnabled type check default false
option name GeminiModel type string default gemini-2.5-pro
option name PeaceTopN type spin default 3 min 1 max 10
option name TransformerThreshold type spin default 4 min 0 max 12
option name SyzygyPath type string default <empty>
uciok
```

Confirm the engine is ready:

```
isready
readyok
```

---

## Setting a Position

### Starting position

```
position startpos
```

### Starting position + moves played

Moves are in long algebraic notation (`<from><to>[promotion]`):

```
position startpos moves e2e4 e7e5 g1f3 b8c6 f1b5
```

### Arbitrary FEN

```
position fen r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3
```

### FEN + continuation moves

```
position fen r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3 moves a7a6 b5a4
```

---

## Searching for the Best Move

### Fixed depth

```
go depth 10
```

### Fixed time (milliseconds)

```
go movetime 2000
```

### Time controls (clock-based)

```
go wtime 120000 btime 120000 winc 1000 binc 1000
```

White has 2 minutes on the clock with a 1-second increment. Master-Chess will allocate time automatically.

### Time controls with movestogo

```
go wtime 60000 btime 60000 movestogo 40
```

### Infinite analysis

```
go infinite
```

Stop with:

```
stop
```

---

## Reading the Search Output

Each completed depth produces an `info` line:

```
info depth 6 seldepth 9 score cp 18 nodes 24320 hashfull 12 pv g1f3 g8f6 f1b5 ...
```

| Field | Meaning |
|-------|---------|
| `depth` | Completed search depth |
| `seldepth` | Maximum depth reached including quiescence |
| `score cp N` | Position score in centipawns (from the side to move's perspective) |
| `score mate N` | Forced mate in N moves (positive = engine wins, negative = engine is being mated) |
| `nodes` | Total nodes evaluated |
| `nps` | Nodes per second |
| `hashfull` | Transposition table usage in per-mille (0–1000) |
| `pv` | Principal variation — the sequence of best moves |

After the search completes (or `stop` is sent):

```
bestmove g1f3
```

---

## Debug Commands

These are non-standard extensions not found in the UCI specification but useful for development and analysis:

### `d` — display position

Prints the current board as ASCII art and outputs the FEN:

```
d
  +---+---+---+---+---+---+---+---+
8 | r | n | b | q | k | b | n | r |
  +---+---+---+---+---+---+---+---+
7 | p | p | p | p | p | p | p | p |
  +---+---+---+---+---+---+---+---+
6 | . | . | . | . | . | . | . | . |
  +---+---+---+---+---+---+---+---+
5 | . | . | . | . | . | . | . | . |
  +---+---+---+---+---+---+---+---+
4 | . | . | . | . | . | . | . | . |
  +---+---+---+---+---+---+---+---+
3 | . | . | . | . | . | . | . | . |
  +---+---+---+---+---+---+---+---+
2 | P | P | P | P | P | P | P | P |
  +---+---+---+---+---+---+---+---+
1 | R | N | B | Q | K | B | N | R |
  +---+---+---+---+---+---+---+---+
    a   b   c   d   e   f   g   h
rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1
```

Uppercase letters are White's pieces, lowercase are Black's, `.` is an empty square.

### `eval` — static evaluation

Returns the static PST-based evaluation in centipawns from White's perspective:

```
eval
Static eval: 14 cp
```

---

## Configuring Options

Options are set with `setoption` before starting a game:

```
setoption name Hash value 256
setoption name PeaceTopN value 5
```

To start a new game and clear the transposition table:

```
ucinewgame
```

---

## Typical Game Session

Below is a complete example of a UCI session for one move:

```
uci
id name MasterChess (Michael Defense)
...
uciok

isready
readyok

setoption name Hash value 128

ucinewgame

position startpos
go movetime 1000
info depth 1 score cp 14 nodes 21 nps 21000 pv e2e4
info depth 2 score cp 0  nodes 87 ...
...
bestmove e2e4

position startpos moves e2e4 e7e5
go movetime 1000
...
bestmove g1f3

quit
```

---

*Next: [Using with Chess GUIs](Using-with-Chess-GUIs.md)*
