# Search Algorithms

This page describes every search technique implemented in Master-Chess, how they interact, and the parameters that control them.

---

## Table of Contents

- [Overview](#overview)
- [Iterative Deepening](#iterative-deepening)
- [Alpha-Beta Pruning](#alpha-beta-pruning)
- [Move Ordering](#move-ordering)
- [Null-Move Pruning](#null-move-pruning)
- [Late Move Reductions (LMR)](#late-move-reductions-lmr)
- [Futility Pruning](#futility-pruning)
- [Aspiration Windows](#aspiration-windows)
- [Internal Iterative Deepening (IID)](#internal-iterative-deepening-iid)
- [Singular Extensions](#singular-extensions)
- [Quiescence Search](#quiescence-search)
- [Transposition Table](#transposition-table)
- [Time Management](#time-management)
- [Heuristics Reference](#heuristics-reference)

---

## Overview

The search is structured as **iterative deepening alpha-beta** with a suite of pruning and reduction techniques to minimize the number of nodes evaluated. The algorithm is negamax (black and white scores are negated at each ply), with fail-soft bounds.

```
startSearch
  └─ iterativeDeepening(maxDepth)
       for depth = 1 to maxDepth:
         alphaBeta(depth, -INF, +INF, ply=0, isPV=true)
         if time limit hit: break
         report best move and PV
```

---

## Iterative Deepening

The engine always completes depth 1 before attempting depth 2, and so on. Benefits:

1. **Best-first move ordering**: the best move from depth *d* seeds the transposition table and is tried first at depth *d+1*, yielding better alpha-beta cutoffs.
2. **Anytime behaviour**: if the time limit fires mid-search, the engine always has a valid best move from the last completed depth.
3. **Aspiration windows**: successive iterations start with a narrow window around the previous score.

---

## Alpha-Beta Pruning

Classic negamax alpha-beta with fail-soft bounds. At each node:

1. Probe the transposition table — if a hit with sufficient depth is found, return immediately.
2. Generate and score all pseudo-legal moves.
3. For each move (in score order):
   - `makeMove` → recurse → `unmakeMove`
   - Update alpha. If score ≥ beta: **beta cutoff** (store lower bound, update killer/history, return).
4. Store result in TT with appropriate bound type (`EXACT`, `LOWER`, or `UPPER`).

PV nodes (`isPV=true`) are tracked separately to enable future selective extensions.

---

## Move Ordering

Good move ordering is critical for alpha-beta efficiency. Moves are scored as follows (higher = tried first):

| Priority | Condition | Score |
|----------|-----------|-------|
| 1 | TT best move from previous iteration | `INT_MAX` |
| 2 | Winning captures (MVV-LVA positive) | `victim × 10 − attacker + 10 000 000` |
| 3 | Equal captures | similar formula |
| 4 | Promotions | piece value of promotion target |
| 5 | Killer move slot 1 | large bonus |
| 6 | Killer move slot 2 | slightly smaller bonus |
| 7 | Counter move heuristic | moderate bonus |
| 8 | History heuristic | accumulated score |
| 9 | Quiet moves | 0 |
| 10 | Losing captures (MVV-LVA negative) | negative score |

---

## Null-Move Pruning

If the side to move can afford to **pass** (make a null move) and the resulting position still produces a score ≥ beta, it is very likely that at least one real move also beats beta. The subtree is pruned.

- Reduction R = 3 (adaptive: R = 4 at depths ≥ 6).
- Not applied in PV nodes, when in check, or when the side to move has only kings and pawns (zugzwang risk).

---

## Late Move Reductions (LMR)

Moves tried late in the move list (after the expected best moves) are less likely to be good. Their search depth is reduced:

- Applies at depth ≥ 3, for the Nth move (N ≥ 4 in non-PV nodes, N ≥ 6 in PV nodes).
- Reduction = `max(1, floor(sqrt(depth) × sqrt(moveCount) × 0.5))`.
- If a reduced search beats alpha, the move is re-searched at full depth.
- Captures and promotions are never reduced.

---

## Futility Pruning

Near the leaves (depth ≤ 3), if the static evaluation plus a margin cannot beat alpha, quiet moves at that node are skipped:

| Depth | Margin |
|-------|--------|
| 1 | 200 cp (one pawn) |
| 2 | 400 cp (two pawns) |
| 3 | 600 cp (three pawns) |

**Reverse futility pruning** (also called *static null-move pruning*): if the static eval minus the margin exceeds beta, return the static eval immediately — the position is almost certainly a fail-high.

---

## Aspiration Windows

After the first depth-1 search, each subsequent iteration starts with a narrow window `[prev_score − delta, prev_score + delta]` where delta = 50 centipawns. If the search fails high or low, the window is widened and the search is re-run.

This typically saves significant time when the score is stable across iterations.

---

## Internal Iterative Deepening (IID)

When a PV node has no TT move (rare at depth ≥ 5), the engine performs a reduced-depth search (depth − 2) to generate a move to try first. This improves move ordering and usually recovers the cost in cutoffs.

---

## Singular Extensions

If a TT move appears to be significantly better than all alternatives (its score exceeds a threshold above the remaining moves), the search extends that move by one extra ply. This helps the engine find and confirm forced wins or critical defensive resources that would otherwise be cut off.

---

## Quiescence Search

Called at `depth == 0`. Continues the search through tactical exchanges to avoid evaluating positions mid-capture (the *horizon effect*):

1. **Stand-pat**: the static eval is a lower bound (the side to move can always stand pat).
2. Generate captures only (`generateCaptures`).
3. **Delta pruning**: skip captures where `stand_pat + captured_piece_value + 200 < alpha`.
4. Maximum quiescence depth: `QUIESCENCE_DEPTH` (default 8).

---

## Transposition Table

A two-bucket hash table keyed by Zobrist hash:

| Slot | Replacement policy |
|------|--------------------|
| Depth-preferred | Replaced only if new entry has greater depth |
| Always-replace | Always overwritten with newest entry |

Each entry stores:

| Field | Description |
|-------|-------------|
| `key` | Full 64-bit Zobrist key for collision verification |
| `score` | Centipawn score (mate-normalised) |
| `best` | Best move from this position |
| `depth` | Search depth |
| `bound` | `EXACT`, `LOWER` (fail-low), or `UPPER` (fail-high) |
| `age` | Generation counter for replacement policy |

**Mate-score normalisation:** mate scores are stored relative to the root, not the TT entry's ply, so they remain correct when retrieved at different positions in the tree.

---

## Time Management

Master-Chess supports:

| UCI parameter | Behaviour |
|--------------|-----------|
| `movetime N` | Exactly N milliseconds |
| `wtime / btime` | Allocates `remaining / 30 + increment × 0.8` ms per move |
| `movestogo N` | Adjusts allocation for N moves until the next time control |
| `infinite` | Searches until `stop` is received |
| `depth N` | Searches exactly to depth N (ignores clock) |

**Soft / hard limits:** The engine uses a soft time limit (target) and a hard limit (abort). If iterative deepening crosses the soft limit, the next iteration is not started. If the hard limit fires mid-search, the search thread terminates at the next node check.

**Time check frequency:** The `isTimeUp()` function is called inside `alphaBeta` to check `std::chrono::steady_clock`. To avoid clock overhead, the check is performed every 1024 nodes.

---

## Heuristics Reference

| Heuristic | Storage | Update condition | Effect |
|-----------|---------|-----------------|--------|
| Killer moves | `killers[2][MAX_PLY]` | Quiet move causes beta cutoff | Tried before other quiet moves at sibling nodes |
| History heuristic | `history[color][from][to]` | Quiet move improves alpha | `+= depth²` bonus; used as tiebreaker in move ordering |
| Counter move | `counterMove[from][to]` | Quiet move causes beta cutoff | The best reply to the previous move |
| TT best move | Transposition table | Any depth | Always tried first |

---

*Back to: [Wiki Home](Home.md)*
