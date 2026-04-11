#pragma once
#include "types.h"
#include "bitboard.h"
#include <array>
#include <string>
#include <vector>
#include <optional>

// ─── Castling rights ──────────────────────────────────────────────────────────
enum CastlingRight : uint8_t {
    NO_CASTLING     = 0,
    WHITE_OO        = 1,
    WHITE_OOO       = 2,
    BLACK_OO        = 4,
    BLACK_OOO       = 8,
    ANY_CASTLING    = 15,
};

// ─── Board state snapshot (for undo) ─────────────────────────────────────────
struct StateInfo {
    uint64_t       zobristKey  = 0;
    Square         epSquare    = SQ_NONE;
    CastlingRight  castling    = NO_CASTLING;
    int            halfMoveClock = 0;
    Piece          captured    = NO_PIECE;
};

// ─── Board ────────────────────────────────────────────────────────────────────
class Board {
public:
    Board();

    // FEN I/O
    void setFromFen(const std::string& fen);
    std::string toFen() const;

    // Accessors
    Color      sideToMove() const         { return stm_; }
    Bitboard   pieces(PieceType pt) const { return byType_[pt]; }
    Bitboard   pieces(Color c) const      { return byColor_[c]; }
    Bitboard   pieces(Color c, PieceType pt) const { return byColor_[c] & byType_[pt]; }
    Bitboard   allPieces() const          { return byColor_[WHITE] | byColor_[BLACK]; }
    Piece      pieceOn(Square s) const    { return board_[s]; }
    Square     kingSquare(Color c) const;
    Square     epSquare() const           { return state_.epSquare; }
    CastlingRight castlingRights() const  { return state_.castling; }
    int        halfMoveClock() const      { return state_.halfMoveClock; }
    int        fullMoveNumber() const     { return fullMove_; }
    uint64_t   zobristKey() const         { return state_.zobristKey; }

    // Move execution
    void makeMove(Move m);
    void unmakeMove(Move m);

    // Null-move execution (flips side to move without touching pieces)
    void makeNullMove();
    void unmakeNullMove();

    // Legality helpers
    bool isInCheck() const;
    bool isSquareAttacked(Square s, Color attacker) const;
    bool isQuiet() const;   // no captures / checks on the board

    // Piece-Square table evaluation (static, material + PST)
    int  staticEval() const;

    // String representation (pretty print)
    std::string prettyPrint() const;

private:
    Bitboard  byType_[PIECE_TYPE_NB]  = {};
    Bitboard  byColor_[COLOR_NB]      = {};
    Piece     board_[64]              = {};
    Color     stm_                    = WHITE;
    StateInfo state_                  = {};
    int       fullMove_               = 1;

    // History stack for unmake
    std::vector<StateInfo> history_;
    std::vector<Move>      moveHistory_;

    void putPiece(Piece p, Square s);
    void removePiece(Square s);
    void movePiece(Square from, Square to);
    void initZobrist();
    uint64_t computeZobrist() const;
};
