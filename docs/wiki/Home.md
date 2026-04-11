# Master-Chess Wiki

Welcome to the Master-Chess wiki — the comprehensive documentation hub for the UCI chess engine built on a **Hybrid Search-Transformer** architecture.

---

## Quick Links

| Topic | Description |
|-------|-------------|
| [Installation](Installation.md) | How to build and install on Linux, macOS, and Windows |
| [Getting Started](Getting-Started.md) | First-run walkthrough, UCI workflow, debug commands |
| [Using with Chess GUIs](Using-with-Chess-GUIs.md) | Connect to Arena, CuteChess, Scid, BanksiaGUI, Lichess |
| [Engine Configuration](Engine-Configuration.md) | All UCI options and compile-time knobs |
| [Hybrid Search-Transformer](Hybrid-Search-Transformer.md) | Gemini / LLM integration — Peace Protocol and leaf evaluation |
| [Search Algorithms](Search-Algorithms.md) | Alpha-beta, iterative deepening, heuristics, quiescence |
| [FAQ](FAQ.md) | Common questions and troubleshooting |

---

## About Master-Chess

Master-Chess is a **C++20 UCI chess engine** that combines:

- **Classical alpha-beta search** — iterative deepening, null-move pruning, LMR, futility pruning, aspiration windows, and a two-bucket transposition table.
- **Hybrid callback layer** — two runtime hooks (`GeminiPolicyCb` and `GeminiEvalCb`) that allow an external LLM (e.g. Google Gemini) to influence move ordering and leaf evaluation without touching the core search.
- **Full UCI compliance** — plug into any UCI-compatible chess GUI or analysis tool immediately.

The engine compiles and plays at full strength with **no external dependencies**. The Gemini integration is purely optional and activates only when the Gabriel bridge process is running alongside.

---

## Version History

| Version | Highlights |
|---------|-----------|
| 1.0.0 | Initial release — full Phase 1 core engine |
| 1.1.0 | Phase 2 complete — null-move pruning, LMR, futility pruning, aspiration windows, IID, delta pruning, singular extensions, Syzygy stub, improved time management |

See [ROADMAP.md](../../ROADMAP.md) for planned future milestones.

---

## Repository Layout

```
Master-Chess/
├── CMakeLists.txt          # CMake build system
├── LICENSE                 # License terms
├── README.md               # Project overview + quick-start
├── CONTRIBUTING.md         # Developer workflow and code style
├── ROADMAP.md              # Feature milestones
├── docs/
│   ├── architecture.md     # Detailed component reference
│   ├── img/                # Screenshots and diagrams
│   └── wiki/               # This wiki
├── src/
│   └── engine/             # All engine source files
└── tests/                  # Unit test suite
```

---

*Found an error or want to improve the docs? Open a PR — see [CONTRIBUTING.md](../../CONTRIBUTING.md).*
