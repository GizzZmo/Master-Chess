#pragma once
#include <cstdint>
#include <string>
#include <array>
#include <vector>

// ─── Square / Piece Encoding ─────────────────────────────────────────────────
using Bitboard = uint64_t;
using Square   = int;   // 0-63  (a1=0 … h8=63)
using Move     = uint32_t; // packed: from(6) | to(6) | promo(4) | flags(4)

enum Color { WHITE = 0, BLACK = 1, COLOR_NB = 2 };
enum PieceType {
    NO_PIECE_TYPE = 0,
    PAWN = 1, KNIGHT = 2, BISHOP = 3, ROOK = 4, QUEEN = 5, KING = 6,
    PIECE_TYPE_NB = 7
};
enum Piece {
    NO_PIECE = 0,
    W_PAWN = 1, W_KNIGHT, W_BISHOP, W_ROOK, W_QUEEN, W_KING,
    B_PAWN = 9, B_KNIGHT, B_BISHOP, B_ROOK, B_QUEEN, B_KING,
    PIECE_NB = 16
};

// ─── Move Flags ───────────────────────────────────────────────────────────────
enum MoveFlag : uint32_t {
    QUIET      = 0,
    DOUBLE_PUSH= 1,
    KING_CASTLE= 2,
    QUEEN_CASTLE=3,
    CAPTURE    = 4,
    EP_CAPTURE = 5,
    PR_KNIGHT  = 8,
    PR_BISHOP  = 9,
    PR_ROOK    = 10,
    PR_QUEEN   = 11,
    CPR_KNIGHT = 12,
    CPR_BISHOP = 13,
    CPR_ROOK   = 14,
    CPR_QUEEN  = 15,
};

// ─── Move encoding helpers ────────────────────────────────────────────────────
inline Move makeMove(Square from, Square to, MoveFlag flags = QUIET) {
    return (static_cast<uint32_t>(flags) << 12)
         | (static_cast<uint32_t>(to)    <<  6)
         | static_cast<uint32_t>(from);
}
inline Square moveFrom(Move m)   { return static_cast<Square>(m & 0x3F); }
inline Square moveTo(Move m)     { return static_cast<Square>((m >> 6) & 0x3F); }
inline MoveFlag moveFlag(Move m) { return static_cast<MoveFlag>((m >> 12) & 0xF); }
inline bool isCapture(Move m)    { return (moveFlag(m) & 4) != 0; }
inline bool isPromotion(Move m)  { return (moveFlag(m) & 8) != 0; }

// ─── Board squares ────────────────────────────────────────────────────────────
enum Squares : Square {
    A1,B1,C1,D1,E1,F1,G1,H1,
    A2,B2,C2,D2,E2,F2,G2,H2,
    A3,B3,C3,D3,E3,F3,G3,H3,
    A4,B4,C4,D4,E4,F4,G4,H4,
    A5,B5,C5,D5,E5,F5,G5,H5,
    A6,B6,C6,D6,E6,F6,G6,H6,
    A7,B7,C7,D7,E7,F7,G7,H7,
    A8,B8,C8,D8,E8,F8,G8,H8,
    SQ_NONE = 64
};

// ─── Score constants ──────────────────────────────────────────────────────────
constexpr int INF_SCORE    = 32000;
constexpr int MATE_SCORE   = 31000;
constexpr int DRAW_SCORE   = 0;
constexpr int UNKNOWN_SCORE= -32001;

// ─── Piece values (centipawns) ────────────────────────────────────────────────
constexpr int PIECE_VALUE[PIECE_TYPE_NB] = { 0, 100, 320, 330, 500, 900, 20000 };

inline std::string squareName(Square s) {
    if (s == SQ_NONE) return "-";
    return std::string{char('a' + (s % 8)), char('1' + (s / 8))};
}
