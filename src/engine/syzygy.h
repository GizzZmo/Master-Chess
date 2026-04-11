#pragma once
// ─── Syzygy endgame tablebase interface (Phase 2) ─────────────────────────────
//
// When compiled with -DUSE_SYZYGY and the fathom library is linked this header
// provides thin wrappers around the fathom API.  Without USE_SYZYGY the stubs
// below are used so the engine compiles and runs without any tablebase files.
//
// To enable:
//   1. Clone fathom into thirdparty/fathom/
//   2. Configure with  cmake -B build -DUSE_SYZYGY=ON
//
// fathom: https://github.com/jdart1/Fathom
//
#include "types.h"
#include <string>
#include <cstdint>

namespace Syzygy {

#ifdef USE_SYZYGY
#include <tbprobe.h>
// TB_RESULT value meanings (fathom)
static constexpr unsigned TB_RESULT_FAILED   = 0xFFFFFFFF;
static constexpr unsigned TB_RESULT_CHECKMATE= 0;
static constexpr unsigned TB_RESULT_STALEMATE= 1;
#endif

// Probe result
enum ProbeResult { PROBE_FAILED, PROBE_WIN, PROBE_LOSS, PROBE_DRAW };

// Initialise tablebases from the given directory path.
// Returns true on success (at least one table loaded).
inline bool init(const std::string& path) {
    if (path.empty()) return false;
#ifdef USE_SYZYGY
    return tb_init(path.c_str());
#else
    (void)path;
    return false;
#endif
}

// Number of pieces supported by the loaded tablebases (0 if none loaded).
inline int maxPieces() {
#ifdef USE_SYZYGY
    return static_cast<int>(TB_LARGEST);
#else
    return 0;
#endif
}

// Probe the WDL tablebase for the given position.
// Returns PROBE_FAILED if the position has too many pieces or is not in the TB.
inline ProbeResult probeWDL(uint64_t white, uint64_t black,
                             uint64_t kings,  uint64_t queens,
                             uint64_t rooks,  uint64_t bishops,
                             uint64_t knights,uint64_t pawns,
                             unsigned halfMove, unsigned /*castling*/,
                             unsigned epSquare, bool stmIsWhite) {
#ifdef USE_SYZYGY
    unsigned result = tb_probe_wdl(white, black, kings, queens, rooks,
                                   bishops, knights, pawns,
                                   static_cast<unsigned>(halfMove),
                                   static_cast<unsigned>(epSquare),
                                   stmIsWhite);
    if (result == TB_RESULT_FAILED) return PROBE_FAILED;
    if (result == TB_WIN)  return PROBE_WIN;
    if (result == TB_LOSS) return PROBE_LOSS;
    return PROBE_DRAW;
#else
    (void)white; (void)black; (void)kings; (void)queens;
    (void)rooks; (void)bishops; (void)knights; (void)pawns;
    (void)halfMove; (void)epSquare; (void)stmIsWhite;
    return PROBE_FAILED;
#endif
}

} // namespace Syzygy
