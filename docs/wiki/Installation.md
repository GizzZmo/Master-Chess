# Installation

This page covers how to obtain, build, and install Master-Chess on **Linux**, **macOS**, and **Windows**.

---

## Table of Contents

- [Prerequisites](#prerequisites)
- [Linux](#linux)
- [macOS](#macos)
- [Windows](#windows)
- [Build Options](#build-options)
- [Verifying the Build](#verifying-the-build)
- [Pre-built Binaries](#pre-built-binaries)

---

## Prerequisites

| Requirement | Minimum version | Notes |
|-------------|----------------|-------|
| C++ compiler | GCC ≥ 10, Clang ≥ 12, or MSVC ≥ 19.29 | Must support C++20 (`<bit>`, `std::popcount`) |
| CMake | ≥ 3.16 | Available via most package managers |
| Git | any recent version | For cloning |

No third-party libraries are required. The engine is fully self-contained.

---

## Linux

### Install dependencies (Ubuntu / Debian)

```bash
sudo apt update
sudo apt install -y build-essential cmake git
```

### Install dependencies (Fedora / RHEL)

```bash
sudo dnf install -y gcc-c++ cmake git
```

### Install dependencies (Arch Linux)

```bash
sudo pacman -S base-devel cmake git
```

### Build

```bash
# Clone
git clone https://github.com/GizzZmo/Master-Chess.git
cd Master-Chess

# Configure and build (Release)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel

# The engine binary is now at:
./build/master-chess
```

### Optional: install system-wide

```bash
sudo cmake --install build --prefix /usr/local
# binary installed to /usr/local/bin/master-chess
```

---

## macOS

### Install dependencies

Using [Homebrew](https://brew.sh):

```bash
brew install cmake git
```

Apple Clang (Xcode 14+) or `brew install gcc` both satisfy the C++20 requirement.

### Build

```bash
git clone https://github.com/GizzZmo/Master-Chess.git
cd Master-Chess
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/master-chess
```

---

## Windows

### Install dependencies

1. Install **Visual Studio 2022** (Community edition is free) with the *Desktop development with C++* workload, or install the [Build Tools for Visual Studio 2022](https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022).
2. Install **CMake** from [cmake.org](https://cmake.org/download/) or via `winget install Kitware.CMake`.
3. Install **Git** from [git-scm.com](https://git-scm.com/).

### Build (Developer Command Prompt or PowerShell)

```bat
git clone https://github.com/GizzZmo/Master-Chess.git
cd Master-Chess
cmake -B build
cmake --build build --config Release --parallel
```

The binary is placed at `build\Release\master-chess.exe`.

### Build with MinGW / MSYS2

```bash
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake
cmake -B build -DCMAKE_BUILD_TYPE=Release -G "MinGW Makefiles"
cmake --build build --parallel
```

---

## Build Options

Pass these to `cmake -B build` as `-D<OPTION>=<VALUE>`:

| Option | Default | Description |
|--------|---------|-------------|
| `CMAKE_BUILD_TYPE` | `Release` | `Release`, `Debug`, or `RelWithDebInfo` |
| `BUILD_TESTS` | `ON` | Build the unit-test binary `master-chess-tests` |
| `USE_SYZYGY` | `OFF` | Enable Syzygy endgame tablebase probing (requires fathom) |

### Debug build (with AddressSanitizer)

```bash
cmake -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --parallel
./build-debug/master-chess
```

---

## Verifying the Build

Run the unit tests to confirm everything works:

```bash
ctest --test-dir build --output-on-failure
```

Expected output:
```
Test project /path/to/Master-Chess/build
    Start 1: master-chess-tests
1/1 Test #1: master-chess-tests ...............   Passed    0.12 sec

100% tests passed, 0 tests failed out of 1
```

Or run the test binary directly for more detail:

```bash
./build/master-chess-tests
```

---

## Pre-built Binaries

Pre-built binaries for Linux, macOS, and Windows are produced automatically by the CI pipeline for every push to `main`. Download them from the [GitHub Actions artifacts](https://github.com/GizzZmo/Master-Chess/actions/workflows/ci.yml) page, or from the [Releases](https://github.com/GizzZmo/Master-Chess/releases) page once a versioned release is published.

---

*Next: [Getting Started](Getting-Started.md)*
