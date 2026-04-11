# Frequently Asked Questions

---

## General

### What strength is Master-Chess?

Master-Chess has not been formally rated yet, but with Phase 2 search improvements complete (null-move pruning, LMR, futility pruning, aspiration windows, IID, singular extensions) it plays at a solid club-to-strong-amateur level in purely classical mode. Formal rating via gauntlets against established engines is planned as part of Phase 5 infrastructure work.

### Does the engine require internet access or API keys?

No. The engine runs fully offline with no external dependencies. The Gemini integration is **strictly optional** and requires separately running the Gabriel bridge. When `GeminiEnabled` is `false` (the default), no network connections are made.

### Is Master-Chess legal to use in tournaments?

Master-Chess is open source (see the [LICENSE](../../LICENSE) file). Check the specific rules of any tournament you wish to participate in regarding open-source engine usage and hybrid LLM engines.

---

## Building

### The build fails with "error: 'popcount' is not a member of 'std'"

Your compiler does not support C++20's `<bit>` header. Update to:

- GCC ≥ 10: `sudo apt install g++-10`
- Clang ≥ 12: `sudo apt install clang-12`
- MSVC: Visual Studio 2019 16.9+ or Visual Studio 2022

Then reconfigure:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=20
cmake --build build --parallel
```

### CMake says "CMake 3.16 or higher is required"

Update CMake:

```bash
# Ubuntu / Debian
sudo apt install cmake
# or via pip for the latest version
pip install cmake
```

### The engine binary is not found after building on Windows

On Windows with MSVC, the binary is placed at `build\Release\master-chess.exe`, not `build\master-chess.exe`. This is because MSVC uses a multi-configuration generator.

---

## Usage

### The engine doesn't respond when I type commands

Make sure you press **Enter** after each command. The UCI protocol is line-based. If using a script, flush stdout after each write.

### Why does `bestmove` sometimes say `0000`?

`0000` is the null move — it means the engine found no legal moves in the position. This occurs in checkmate or stalemate positions, which the search recognises as terminal.

### Can I use the engine for analysis without a GUI?

Yes. The `d` (display board) and `eval` (static evaluation) commands are useful for quick analysis in a terminal. For deep analysis, use `go infinite` and `stop` when you have seen enough.

```
position fen r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4
go infinite
```

Press Ctrl+C or send `stop` then `quit` to exit.

### How do I set up a specific position?

Use a FEN string:

```
position fen <your-fen-here>
```

FEN generators are available in any chess GUI or at sites like [lichess.org/editor](https://lichess.org/editor).

---

## UCI Options

### What happens if I set `Hash` very high?

The engine will allocate a transposition table of that size. If the value exceeds available RAM, the OS will page it to disk, which severely degrades performance. Stay within your system's available RAM (leave ~1–2 GB for the OS and other processes).

### `GeminiEnabled` is `true` but the engine still plays classically

The engine is running without the Gabriel bridge. When the bridge is not available or not responding, the Gemini callbacks fall back to classical evaluation automatically. Start the Gabriel bridge process and ensure it is reachable before enabling this option.

### Can I change `QUIESCENCE_DEPTH` without recompiling?

No — `QUIESCENCE_DEPTH` is a compile-time constant. To change it, recompile with:

```bash
cmake -B build -DCMAKE_CXX_FLAGS="-DQUIESCENCE_DEPTH=12"
cmake --build build --parallel
```

---

## Testing and Development

### How do I add a new test?

1. Find the appropriate file in `tests/` (`test_bitboard.cpp`, `test_board.cpp`, or `test_search.cpp`).
2. Write a static void function with `CHECK(...)` assertions.
3. Call it from the corresponding `test_*_main()` function.
4. Rebuild and run `ctest --test-dir build --output-on-failure`.

See [CONTRIBUTING.md](../../CONTRIBUTING.md) for detailed instructions.

### Some tests pass locally but fail in CI

The most common cause is a stale `build/CMakeCache.txt` checked into the repository with a different absolute path. The CI workflow runs `rm -rf build` before configuring, which resolves this. Make sure you do not commit `build/` directory contents.

### How do I profile the engine?

Build with `RelWithDebInfo` and use `gprof` or `perf`:

```bash
cmake -B build-prof -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS="-pg"
cmake --build build-prof --parallel
./build-prof/master-chess  # run a search
gprof build-prof/master-chess gmon.out | less
```

Or with `perf` (Linux only):

```bash
perf record ./build-prof/master-chess
perf report
```

---

## Contributing

### I found a bug — what do I do?

Open a [GitHub Issue](https://github.com/GizzZmo/Master-Chess/issues) and include:

- A minimal FEN or sequence of UCI commands that reproduces the problem.
- The expected and observed behaviour.
- Your compiler version and OS.

### How do I suggest a new feature?

Open a GitHub Issue describing:

- The use case or problem the feature solves.
- A rough design sketch if you have one.
- Whether it fits within the existing hybrid search-transformer paradigm.

### Is there a code of conduct?

Be respectful and constructive. See [CONTRIBUTING.md](../../CONTRIBUTING.md) for the full contribution guidelines.

---

*Back to: [Wiki Home](Home.md)*
