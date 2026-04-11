# Hybrid Search-Transformer Architecture

Master-Chess uniquely combines a classical alpha-beta search engine with an optional large language model (LLM) integration layer. This page explains the design, the two callback hooks, the *Peace Protocol*, and how to connect the Gabriel bridge.

---

## Table of Contents

- [Design Goals](#design-goals)
- [The Two Callback Hooks](#the-two-callback-hooks)
  - [GeminiPolicyCb — Peace Protocol](#geminipolicycb--peace-protocol)
  - [GeminiEvalCb — Leaf Evaluation](#geminievacb--leaf-evaluation)
- [Graceful Degradation](#graceful-degradation)
- [Connecting the Gabriel Bridge](#connecting-the-gabriel-bridge)
- [Architecture Diagram](#architecture-diagram)
- [Configuration Reference](#configuration-reference)
- [Design Rationale](#design-rationale)

---

## Design Goals

Classical engines excel at tactics but can miss subtle positional plans that require long-range understanding. Large language models understand chess strategy at a high level but cannot calculate accurately. The hybrid design exploits both strengths:

| Strength | Provider |
|----------|----------|
| Tactical calculation, forced sequences | Classical alpha-beta |
| Strategic move ranking, positional plans | Gemini policy head |
| Accurate leaf evaluation in quiet positions | Gemini value head |

The key constraint is that neither callback path touches the core search logic. The engine compiles and runs at full classical strength without any LLM backend.

---

## The Two Callback Hooks

Both hooks are `std::function` objects registered on the `Search` object:

```cpp
// In search.h
using PolicyWeights = std::vector<std::pair<Move, float>>;
using GeminiPolicyCb = std::function<PolicyWeights(const Board&)>;
using GeminiEvalCb   = std::function<int(const Board&)>;

void setGeminiPolicyCb(GeminiPolicyCb cb);
void setGeminiEvalCb(GeminiEvalCb cb);
```

---

### GeminiPolicyCb — Peace Protocol

**When it runs:** Once per root search at the start of each iteration of iterative deepening, before move ordering.

**What it returns:** A list of `(Move, float)` pairs, where the float is a policy score (higher = more preferred by the LLM).

**How it influences the search:**

The `applyPeaceProtocol` function uses the returned scores to re-order root moves:

1. The top `PEACE_TOP_N` moves (by policy score) each receive a bonus of `policy_score × 500 000 + rank_bonus` added to their move-ordering score. This pushes them to the front of the root move list.
2. All remaining moves receive a penalty of `-50 000`, discouraging shallow exploration of low-priority lines.
3. The classical move-ordering hierarchy (TT move, MVV-LVA, killers, history) still applies within each group, so tactically strong moves are not suppressed.

**Effect:** The tree is steered toward LLM-preferred continuations while the engine retains the ability to find tactical refutations at depth.

---

### GeminiEvalCb — Leaf Evaluation

**When it runs:** Inside `alphaBeta`, when the remaining depth is ≤ `TRANSFORMER_THRESHOLD`, instead of calling `Board::staticEval()`.

**What it returns:** A centipawn score from the side-to-move's perspective.

**Fallback chain:**

```
GeminiEvalCb registered?
  YES → call it
    → throws or returns error? → fall back to Board::staticEval()
  NO  → call Board::staticEval()
```

**Rationale:** Static PST evaluation is least reliable at shallow depths, where positional subtleties matter most. A Gemini value head can provide a more holistic assessment at these leaf nodes while the deeper tactical calculation is still handled classically.

---

## Graceful Degradation

Both callback paths are wrapped in `try/catch (...)` blocks. If the Gemini endpoint is unavailable, returns an error, times out, or throws an exception, the engine silently falls back to classical evaluation. There is no crash, no stall, and no visible effect on the UCI output.

This means GUIs, tournament managers, and CI pipelines can use the engine as a normal UCI engine without the bridge running, and it will simply play at its classical strength.

---

## Connecting the Gabriel Bridge

The Gabriel bridge is a Python process that:

1. Listens for JSON-RPC calls from the engine (policy and eval requests).
2. Forwards them to the Gemini API.
3. Returns the results.

> **Note:** The Gabriel bridge is not yet included in this repository (planned in Phase 4 of the [Roadmap](../../ROADMAP.md)). The stubs in `uci.cpp` register no-op callbacks so the engine works standalone.

When the bridge becomes available, the integration will look like:

```bash
# Terminal 1: start the bridge
python gabriel_bridge.py --model gemini-2.5-pro --port 8765

# Terminal 2: launch the engine with Gemini enabled
./build/master-chess
setoption name GeminiEnabled value true
setoption name GeminiModel value gemini-2.5-pro
```

---

## Architecture Diagram

```
┌─────────────────────────────────────────────────────────────┐
│                         UCI Loop                            │
│  (uci.cpp / uci.h)  stdin ↔ stdout                          │
└─────────────────────┬───────────────────────────────────────┘
                      │
           ┌──────────▼──────────┐
           │       Search        │  iterativeDeepening
           │  (search.cpp/.h)    │  alphaBeta / quiescence
           │                     │
           │  ┌───────────────┐  │
           │  │ GeminiPolicyCb│  │◄── Peace Protocol (root moves)
           │  │ GeminiEvalCb  │  │◄── Leaf evaluation (depth ≤ threshold)
           │  └───────┬───────┘  │
           └──────────│──────────┘
                      │ (optional, async IPC)
           ┌──────────▼──────────┐
           │   Gabriel Bridge    │  Python process
           │  (gabriel_bridge.py)│  JSON-RPC ↔ Gemini API
           └─────────────────────┘
```

---

## Configuration Reference

| UCI Option | Default | Effect on hybrid layer |
|-----------|---------|----------------------|
| `GeminiEnabled` | `false` | Activates both callbacks (requires bridge) |
| `GeminiModel` | `gemini-2.5-pro` | Passed to bridge for model selection |
| `PeaceTopN` | `3` | Number of policy-boosted root moves |
| `TransformerThreshold` | `4` | Depth below which Gemini eval is used |

---

## Design Rationale

**Why callbacks, not a compiled-in neural net?**

- The LLM inference cost (latency, GPU, API quota) is non-trivial. A callback allows the integration to be optional and swappable without recompiling the engine.
- Different deployment contexts (local GPU, cloud API, ONNX model) can be handled purely in the bridge layer.
- The engine remains a clean, minimal C++20 binary that passes all UCI compliance tests.

**Why only at root and shallow depth?**

- Calling the LLM at every node would dominate latency — even a fast API call is orders of magnitude slower than a bitboard evaluation.
- Policy guidance is most valuable at the root (choosing which lines to explore) and at leaf nodes (providing positional judgement where static eval struggles).
- Deep tactical lines are best left to the classical search.

---

*Next: [Search Algorithms](Search-Algorithms.md)*
