#pragma once
#include "types.h"
#include <bit>

// ─── Bitboard utilities ───────────────────────────────────────────────────────

// Set / clear / test single bits
inline Bitboard  sqBit(Square s)              { return Bitboard(1) << s; }
inline bool      testBit(Bitboard b, Square s){ return (b >> s) & 1; }
inline void      setBit(Bitboard &b, Square s){ b |= sqBit(s); }
inline void      clearBit(Bitboard& b, Square s){ b &= ~sqBit(s); }

// Population count and bit scan (C++20 <bit>)
inline int  popcount(Bitboard b)         { return std::popcount(b); }
inline Square lsb(Bitboard b)            { return static_cast<Square>(std::countr_zero(b)); }
inline Square popLsb(Bitboard& b)        {
    Square s = lsb(b);
    b &= b - 1;
    return s;
}

// ─── File / Rank masks ────────────────────────────────────────────────────────
constexpr Bitboard FILE_A = 0x0101010101010101ULL;
constexpr Bitboard FILE_B = FILE_A << 1;
constexpr Bitboard FILE_C = FILE_A << 2;
constexpr Bitboard FILE_D = FILE_A << 3;
constexpr Bitboard FILE_E = FILE_A << 4;
constexpr Bitboard FILE_F = FILE_A << 5;
constexpr Bitboard FILE_G = FILE_A << 6;
constexpr Bitboard FILE_H = FILE_A << 7;

constexpr Bitboard RANK_1 = 0x00000000000000FFULL;
constexpr Bitboard RANK_2 = RANK_1 << 8;
constexpr Bitboard RANK_3 = RANK_1 << 16;
constexpr Bitboard RANK_4 = RANK_1 << 24;
constexpr Bitboard RANK_5 = RANK_1 << 32;
constexpr Bitboard RANK_6 = RANK_1 << 40;
constexpr Bitboard RANK_7 = RANK_1 << 48;
constexpr Bitboard RANK_8 = RANK_1 << 56;

constexpr Bitboard NOT_FILE_A = ~FILE_A;
constexpr Bitboard NOT_FILE_H = ~FILE_H;

inline int fileOf(Square s) { return s % 8; }
inline int rankOf(Square s) { return s / 8; }

// ─── Shift helpers ────────────────────────────────────────────────────────────
inline Bitboard shiftN(Bitboard b)  { return b << 8; }
inline Bitboard shiftS(Bitboard b)  { return b >> 8; }
inline Bitboard shiftE(Bitboard b)  { return (b & NOT_FILE_H) << 1; }
inline Bitboard shiftW(Bitboard b)  { return (b & NOT_FILE_A) >> 1; }
inline Bitboard shiftNE(Bitboard b) { return (b & NOT_FILE_H) << 9; }
inline Bitboard shiftNW(Bitboard b) { return (b & NOT_FILE_A) << 7; }
inline Bitboard shiftSE(Bitboard b) { return (b & NOT_FILE_H) >> 7; }
inline Bitboard shiftSW(Bitboard b) { return (b & NOT_FILE_A) >> 9; }

// ─── Attack tables (pre-computed) ────────────────────────────────────────────
namespace Attacks {

extern Bitboard knightAttacks[64];
extern Bitboard kingAttacks[64];
extern Bitboard pawnAttacks[2][64];  // [color][square]

// Sliding pieces via classical fill (fallback for non-magic builds)
Bitboard rookAttacks(Square s, Bitboard occupancy);
Bitboard bishopAttacks(Square s, Bitboard occupancy);
Bitboard queenAttacks(Square s, Bitboard occupancy);

// Initialise all tables – call once at startup
void init();

} // namespace Attacks
