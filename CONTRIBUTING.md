# Contributing to Master-Chess

Thank you for your interest in contributing! This document describes the development workflow, code style, testing requirements, and pull-request process.

---

## Table of Contents

- [Getting Started](#getting-started)
- [Development Workflow](#development-workflow)
- [Code Style](#code-style)
- [Architecture Guidelines](#architecture-guidelines)
- [Testing](#testing)
- [Pull Request Process](#pull-request-process)
- [Reporting Bugs](#reporting-bugs)
- [Suggesting Features](#suggesting-features)

---

## Getting Started

1. **Fork** the repository on GitHub.
2. **Clone** your fork locally:
   ```bash
   git clone https://github.com/<your-username>/Master-Chess.git
   cd Master-Chess
   ```
3. **Build** the project to verify your environment:
   ```bash
   cmake -B build -DCMAKE_BUILD_TYPE=Debug
   cmake --build build --parallel
   ```
4. **Run the tests** to confirm everything passes before making any changes:
   ```bash
   ctest --test-dir build --output-on-failure
   ```

---

## Development Workflow

- Work on a **feature branch** named descriptively, e.g. `feature/null-move-pruning` or `fix/ep-capture-hash`.
- Keep commits small and focused. Each commit should represent a single logical change.
- Rebase onto `main` before opening a pull request to keep history linear.
- Do **not** force-push to branches that have open pull requests.

---

## Code Style

The project is written in **C++20**. Follow these conventions consistently with the existing codebase:

### Naming
| Construct | Convention | Example |
|-----------|-----------|---------|
| Types / classes | `PascalCase` | `TranspositionTable`, `SearchInfo` |
| Functions / methods | `camelCase` | `startSearch`, `makeMove` |
| Private member variables | `trailingUnderscore_` | `nodes_`, `tt_` |
| Constants / enumerators | `UPPER_SNAKE_CASE` | `MATE_SCORE`, `TT_EXACT` |
| Local variables | `camelCase` | `bestMove`, `alpha` |

### Formatting
- **Indentation**: 4 spaces (no tabs).
- **Brace style**: K&R — opening brace on the same line for functions and control structures.
- **Line length**: aim for ≤ 100 characters.
- **Header guards**: use `#pragma once`.
- **Section separators**: use the `// ─── Section name ───...` banner style already present in the codebase.

### Includes
- List standard library headers before project headers.
- Prefer forward declarations in `.h` files when the full definition is not needed.

### Comments
- Write comments for non-obvious decisions, not for self-documenting code.
- Use the existing inline banner style for major logical sections within a file.

---

## Architecture Guidelines

- **Keep the callback interface clean.** The `GeminiPolicyCb` and `GeminiEvalCb` callbacks in `Search` are the only points of contact with external (Gemini/LLM) components. New features that integrate external models should go through these or analogous callback types — never via direct coupling.
- **Bitboard first.** Prefer bitboard operations for any board-representation logic. Avoid iterating over squares when a bitboard manipulation is equivalent.
- **No dynamic allocation in hot paths.** The search and move-generation paths should be allocation-free. Use `std::vector` with pre-reserved capacity or fixed-size arrays.
- **Thread safety.** The only state shared between the UCI main thread and the search thread is `Search::stop_` (an `std::atomic<bool>`). Do not introduce additional shared mutable state without explicit synchronisation.
- **Separation of concerns.** `Board` knows nothing about search. `Search` knows nothing about UCI. `UCIEngine` orchestrates them.

---

## Testing

Every non-trivial change must be accompanied by a corresponding test or an update to an existing test.

Tests live in `tests/` and are compiled into the `master-chess-tests` binary via CMake. The framework is a minimal hand-rolled macro-based harness (`CHECK(expr)`).

### Adding a test

1. Find the appropriate test file (`test_bitboard.cpp`, `test_board.cpp`, or `test_search.cpp`).
2. Write a static function following the existing pattern:
   ```cpp
   static void testMyFeature() {
       // setup
       CHECK(expected_condition);
   }
   ```
3. Call your function from the corresponding `test_*_main()` function.

### Running tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
# or for verbose output:
./build/master-chess-tests
```

All tests must pass (0 failures) before a pull request can be merged.

---

## Pull Request Process

1. Ensure your branch is up to date with `main` and all tests pass.
2. Open a pull request against `main` with a clear title and description:
   - **What** changed and **why**.
   - Any relevant issue numbers (`Closes #123`).
   - Any known limitations or follow-up work.
3. At least one review approval is required before merging.
4. Squash or rebase merges are preferred to keep the history clean.

---

## Reporting Bugs

Open a GitHub Issue with:
- A minimal FEN or sequence of UCI commands that reproduces the problem.
- The expected behaviour and the observed behaviour.
- Your compiler version and operating system.

---

## Suggesting Features

Open a GitHub Issue describing:
- The use case or problem the feature solves.
- A rough design or API sketch if you have one.
- Whether the feature fits within the existing hybrid search-transformer paradigm or extends it.
