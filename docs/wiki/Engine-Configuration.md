# Engine Configuration

This page documents every UCI option and compile-time constant that controls Master-Chess behaviour.

---

## Table of Contents

- [UCI Options](#uci-options)
  - [Hash](#hash)
  - [Threads](#threads)
  - [GeminiEnabled](#geminienabled)
  - [GeminiModel](#geminimodel)
  - [PeaceTopN](#peacetopn)
  - [TransformerThreshold](#transformerthreshold)
  - [SyzygyPath](#syzygypath)
- [Compile-Time Constants](#compile-time-constants)
- [Recommended Configurations](#recommended-configurations)

---

## UCI Options

All options are set with:

```
setoption name <OptionName> value <value>
```

Send `ucinewgame` after changing options to apply them to a fresh game state.

---

### Hash

| Attribute | Value |
|-----------|-------|
| Type | `spin` |
| Default | `64` |
| Range | 1 – 8192 |
| Unit | Megabytes |

Size of the transposition table (TT) in MB. Larger TT reduces hash collisions in long searches and deep analysis. In tournament play, 256–512 MB is a good default. For analysis or pondering, up to your available RAM.

```
setoption name Hash value 256
```

---

### Threads

| Attribute | Value |
|-----------|-------|
| Type | `spin` |
| Default | `1` |
| Range | 1 – 1 |

Number of search threads. Currently only single-threaded search is implemented. Multi-threaded SMP search (Lazy SMP) is planned for a future release.

---

### GeminiEnabled

| Attribute | Value |
|-----------|-------|
| Type | `check` (boolean) |
| Default | `false` |

Enables the Gemini LLM integration. Requires the Gabriel Python bridge process to be running and reachable. When `false` (the default), the engine runs entirely on classical evaluation and move ordering — no external connections are made.

```
setoption name GeminiEnabled value true
```

See [Hybrid Search-Transformer](Hybrid-Search-Transformer.md) for full setup instructions.

---

### GeminiModel

| Attribute | Value |
|-----------|-------|
| Type | `string` |
| Default | `gemini-2.5-pro` |

The Gemini model identifier forwarded to the Gabriel bridge when `GeminiEnabled` is `true`. Any model supported by the bridge can be specified here.

```
setoption name GeminiModel value gemini-2.0-flash
```

---

### PeaceTopN

| Attribute | Value |
|-----------|-------|
| Type | `spin` |
| Default | `3` |
| Range | 1 – 10 |

Number of top policy-ranked moves that receive a large move-ordering bonus from the Peace Protocol when `GeminiEnabled` is `true`. Higher values give the policy more influence; lower values tighten the LLM's role to only the single best suggested move.

```
setoption name PeaceTopN value 5
```

---

### TransformerThreshold

| Attribute | Value |
|-----------|-------|
| Type | `spin` |
| Default | `4` |
| Range | 0 – 12 |

When `GeminiEnabled` is `true`, leaf nodes at remaining depth ≤ `TransformerThreshold` are evaluated by the Gemini value head instead of the static PST evaluator. Increasing this value enlarges the portion of the tree delegated to Gemini (at the cost of more API calls); decreasing it towards 0 disables Gemini leaf evaluation entirely.

```
setoption name TransformerThreshold value 2
```

---

### SyzygyPath

| Attribute | Value |
|-----------|-------|
| Type | `string` |
| Default | `<empty>` |

Path to a directory (or colon-separated list of directories) containing Syzygy endgame tablebase files (`.rtbw` / `.rtbz`). When set, the engine probes the tablebases at the root and in late-endgame positions to play perfect endgame technique.

```
setoption name SyzygyPath value /data/syzygy
```

To disable after setting:

```
setoption name SyzygyPath value <empty>
```

> **Note:** The Syzygy probing infrastructure uses the fathom library stub. Full tablebase support requires building with `-DUSE_SYZYGY=ON` and providing the fathom sources.

---

## Compile-Time Constants

These constants are defined in `src/engine/search.h` and control the hybrid search behaviour at compile time. They can be overridden by their corresponding UCI option equivalents at runtime.

| Constant | Default | UCI equivalent | Description |
|----------|---------|----------------|-------------|
| `TRANSFORMER_THRESHOLD` | `4` | `TransformerThreshold` | Depth at which Gemini leaf evaluation activates |
| `PEACE_TOP_N` | `3` | `PeaceTopN` | Number of policy-preferred root moves boosted |
| `QUIESCENCE_DEPTH` | `8` | — | Maximum depth of quiescence search (no UCI override) |

To change `QUIESCENCE_DEPTH` at compile time:

```bash
cmake -B build -DCMAKE_CXX_FLAGS="-DQUIESCENCE_DEPTH=12"
cmake --build build --parallel
```

---

## Recommended Configurations

### Casual / fast games (blitz)

```
setoption name Hash value 64
```

### Analysis / correspondence

```
setoption name Hash value 512
```

### Hybrid LLM mode (requires Gabriel bridge)

```
setoption name GeminiEnabled value true
setoption name GeminiModel value gemini-2.5-pro
setoption name PeaceTopN value 3
setoption name TransformerThreshold value 4
setoption name Hash value 256
```

### Endgame perfection (Syzygy tablebases)

```
setoption name SyzygyPath value /path/to/syzygy
setoption name Hash value 128
```

---

*Next: [Hybrid Search-Transformer](Hybrid-Search-Transformer.md)*
