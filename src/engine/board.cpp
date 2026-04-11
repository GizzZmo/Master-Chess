#include "board.h"
#include <sstream>
#include <stdexcept>
#include <cassert>
#include <random>
#include <cstring>

// ─── Zobrist random numbers ───────────────────────────────────────────────────
static uint64_t ZOBRIST_PIECE[PIECE_NB][64];
static uint64_t ZOBRIST_STM;
static uint64_t ZOBRIST_CASTLING[16];
static uint64_t ZOBRIST_EP[8]; // file index

static bool zobristInit = false;
static void initZobristTables() {
    if (zobristInit) return;
    std::mt19937_64 rng(0xDEADBEEFCAFEBABEULL);
    for (int p = 0; p < PIECE_NB; ++p)
        for (int s = 0; s < 64; ++s)
            ZOBRIST_PIECE[p][s] = rng();
    ZOBRIST_STM = rng();
    for (int i = 0; i < 16; ++i) ZOBRIST_CASTLING[i] = rng();
    for (int i = 0; i <  8; ++i) ZOBRIST_EP[i] = rng();
    zobristInit = true;
}

// ─── Piece-Square Tables (midgame, from Rofchade / PeSTO) ────────────────────
static const int PST[PIECE_TYPE_NB][64] = {
    {0}, // NO_PIECE_TYPE placeholder
    { // PAWN
         0,  0,  0,  0,  0,  0,  0,  0,
        50, 50, 50, 50, 50, 50, 50, 50,
        10, 10, 20, 30, 30, 20, 10, 10,
         5,  5, 10, 25, 25, 10,  5,  5,
         0,  0,  0, 20, 20,  0,  0,  0,
         5, -5,-10,  0,  0,-10, -5,  5,
         5, 10, 10,-20,-20, 10, 10,  5,
         0,  0,  0,  0,  0,  0,  0,  0
    },
    { // KNIGHT
       -50,-40,-30,-30,-30,-30,-40,-50,
       -40,-20,  0,  0,  0,  0,-20,-40,
       -30,  0, 10, 15, 15, 10,  0,-30,
       -30,  5, 15, 20, 20, 15,  5,-30,
       -30,  0, 15, 20, 20, 15,  0,-30,
       -30,  5, 10, 15, 15, 10,  5,-30,
       -40,-20,  0,  5,  5,  0,-20,-40,
       -50,-40,-30,-30,-30,-30,-40,-50
    },
    { // BISHOP
       -20,-10,-10,-10,-10,-10,-10,-20,
       -10,  0,  0,  0,  0,  0,  0,-10,
       -10,  0,  5, 10, 10,  5,  0,-10,
       -10,  5,  5, 10, 10,  5,  5,-10,
       -10,  0, 10, 10, 10, 10,  0,-10,
       -10, 10, 10, 10, 10, 10, 10,-10,
       -10,  5,  0,  0,  0,  0,  5,-10,
       -20,-10,-10,-10,-10,-10,-10,-20
    },
    { // ROOK
         0,  0,  0,  0,  0,  0,  0,  0,
         5, 10, 10, 10, 10, 10, 10,  5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
         0,  0,  0,  5,  5,  0,  0,  0
    },
    { // QUEEN
       -20,-10,-10, -5, -5,-10,-10,-20,
       -10,  0,  0,  0,  0,  0,  0,-10,
       -10,  0,  5,  5,  5,  5,  0,-10,
        -5,  0,  5,  5,  5,  5,  0, -5,
         0,  0,  5,  5,  5,  5,  0, -5,
       -10,  5,  5,  5,  5,  5,  0,-10,
       -10,  0,  5,  0,  0,  0,  0,-10,
       -20,-10,-10, -5, -5,-10,-10,-20
    },
    { // KING (midgame)
       -30,-40,-40,-50,-50,-40,-40,-30,
       -30,-40,-40,-50,-50,-40,-40,-30,
       -30,-40,-40,-50,-50,-40,-40,-30,
       -30,-40,-40,-50,-50,-40,-40,-30,
       -20,-30,-30,-40,-40,-30,-30,-20,
       -10,-20,-20,-20,-20,-20,-20,-10,
        20, 20,  0,  0,  0,  0, 20, 20,
        20, 30, 10,  0,  0, 10, 30, 20
    }
};

// ─── Board ────────────────────────────────────────────────────────────────────
Board::Board() {
    initZobristTables();
}

void Board::putPiece(Piece p, Square s) {
    board_[s] = p;
    setBit(byColor_[p > 8 ? BLACK : WHITE], s);
    PieceType pt = static_cast<PieceType>(p > 8 ? p - 8 : p);
    setBit(byType_[pt], s);
    state_.zobristKey ^= ZOBRIST_PIECE[p][s];
}

void Board::removePiece(Square s) {
    Piece p = board_[s];
    if (p == NO_PIECE) return;
    state_.zobristKey ^= ZOBRIST_PIECE[p][s];
    clearBit(byColor_[p > 8 ? BLACK : WHITE], s);
    PieceType pt = static_cast<PieceType>(p > 8 ? p - 8 : p);
    clearBit(byType_[pt], s);
    board_[s] = NO_PIECE;
}

void Board::movePiece(Square from, Square to) {
    Piece p = board_[from];
    state_.zobristKey ^= ZOBRIST_PIECE[p][from];
    state_.zobristKey ^= ZOBRIST_PIECE[p][to];
    clearBit(byColor_[p > 8 ? BLACK : WHITE], from);
    PieceType pt = static_cast<PieceType>(p > 8 ? p - 8 : p);
    clearBit(byType_[pt], from);
    board_[from] = NO_PIECE;
    board_[to] = p;
    setBit(byColor_[p > 8 ? BLACK : WHITE], to);
    setBit(byType_[pt], to);
}

void Board::setFromFen(const std::string& fen) {
    // Reset
    std::memset(board_, 0, sizeof(board_));
    std::memset(byType_, 0, sizeof(byType_));
    std::memset(byColor_, 0, sizeof(byColor_));
    state_ = {};
    history_.clear();
    moveHistory_.clear();

    std::istringstream ss(fen);
    std::string piecePlacement, activeColor, castling, epStr;
    int halfMove, fullMove;
    ss >> piecePlacement >> activeColor >> castling >> epStr >> halfMove >> fullMove;

    // Piece placement
    int rank = 7, file = 0;
    for (char c : piecePlacement) {
        if (c == '/') { --rank; file = 0; }
        else if (c >= '1' && c <= '8') file += c - '0';
        else {
            auto sq = static_cast<Square>(rank * 8 + file);
            static const std::string pieceChars = "PNBRQK  pnbrqk";
            int idx = static_cast<int>(std::string("PNBRQKpnbrqk").find(c));
            if (idx != (int)std::string::npos) {
                Piece p = (idx < 6)
                    ? static_cast<Piece>(idx + 1)           // white
                    : static_cast<Piece>(idx - 6 + 9);      // black
                putPiece(p, sq);
            }
            ++file;
        }
    }

    // Side to move
    stm_ = (activeColor == "b") ? BLACK : WHITE;
    if (stm_ == BLACK) state_.zobristKey ^= ZOBRIST_STM;

    // Castling
    state_.castling = NO_CASTLING;
    for (char c : castling) {
        if (c == 'K') state_.castling = static_cast<CastlingRight>(state_.castling | WHITE_OO);
        if (c == 'Q') state_.castling = static_cast<CastlingRight>(state_.castling | WHITE_OOO);
        if (c == 'k') state_.castling = static_cast<CastlingRight>(state_.castling | BLACK_OO);
        if (c == 'q') state_.castling = static_cast<CastlingRight>(state_.castling | BLACK_OOO);
    }
    state_.zobristKey ^= ZOBRIST_CASTLING[state_.castling];

    // En passant
    if (epStr != "-") {
        int epFile = epStr[0] - 'a';
        int epRank = epStr[1] - '1';
        state_.epSquare = static_cast<Square>(epRank * 8 + epFile);
        state_.zobristKey ^= ZOBRIST_EP[epFile];
    }

    state_.halfMoveClock = halfMove;
    fullMove_ = fullMove;
}

std::string Board::toFen() const {
    std::string fen;
    static const char pieceChar[] = ".PNBRQK..pnbrqk.";
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            Piece p = board_[rank * 8 + file];
            if (p == NO_PIECE) { ++empty; }
            else {
                if (empty) { fen += char('0' + empty); empty = 0; }
                fen += pieceChar[p];
            }
        }
        if (empty) fen += char('0' + empty);
        if (rank > 0) fen += '/';
    }
    fen += ' ';
    fen += (stm_ == WHITE) ? 'w' : 'b';
    fen += ' ';
    std::string castle;
    if (state_.castling & WHITE_OO)  castle += 'K';
    if (state_.castling & WHITE_OOO) castle += 'Q';
    if (state_.castling & BLACK_OO)  castle += 'k';
    if (state_.castling & BLACK_OOO) castle += 'q';
    fen += castle.empty() ? "-" : castle;
    fen += ' ';
    fen += (state_.epSquare == SQ_NONE) ? "-" : squareName(state_.epSquare);
    fen += ' ';
    fen += std::to_string(state_.halfMoveClock);
    fen += ' ';
    fen += std::to_string(fullMove_);
    return fen;
}

Square Board::kingSquare(Color c) const {
    Bitboard bb = pieces(c, KING);
    if (!bb) return SQ_NONE;
    return lsb(bb);
}

bool Board::isSquareAttacked(Square s, Color attacker) const {
    // Pawns
    if (Attacks::pawnAttacks[1 - attacker][s] & pieces(attacker, PAWN)) return true;
    // Knights
    if (Attacks::knightAttacks[s] & pieces(attacker, KNIGHT)) return true;
    // King
    if (Attacks::kingAttacks[s] & pieces(attacker, KING)) return true;
    // Bishops / Queens
    Bitboard occ = allPieces();
    if (Attacks::bishopAttacks(s, occ) & (pieces(attacker, BISHOP) | pieces(attacker, QUEEN))) return true;
    // Rooks / Queens
    if (Attacks::rookAttacks(s, occ) & (pieces(attacker, ROOK) | pieces(attacker, QUEEN))) return true;
    return false;
}

bool Board::isInCheck() const {
    Square ks = kingSquare(stm_);
    return ks != SQ_NONE && isSquareAttacked(ks, static_cast<Color>(1 - stm_));
}

bool Board::isQuiet() const {
    // "Quiet" = no captures available and not in check
    if (isInCheck()) return false;
    // We consider the position quiet if not in check; full quiescence is handled by the search
    return true;
}

void Board::makeMove(Move m) {
    history_.push_back(state_);
    moveHistory_.push_back(m);

    // XOR out old castling / ep from key
    state_.zobristKey ^= ZOBRIST_CASTLING[state_.castling];
    if (state_.epSquare != SQ_NONE)
        state_.zobristKey ^= ZOBRIST_EP[fileOf(state_.epSquare)];

    Square from = moveFrom(m);
    Square to   = moveTo(m);
    MoveFlag flag = moveFlag(m);

    state_.captured = NO_PIECE;
    state_.halfMoveClock++;

    Piece moving = board_[from];
    PieceType movingType = static_cast<PieceType>(moving > 8 ? moving - 8 : moving);

    // En passant reset
    state_.epSquare = SQ_NONE;

    // Capture
    if (flag == EP_CAPTURE) {
        Square capSq = static_cast<Square>(to + (stm_ == WHITE ? -8 : 8));
        state_.captured = board_[capSq];
        removePiece(capSq);
        state_.halfMoveClock = 0;
    } else if (isCapture(m)) {
        state_.captured = board_[to];
        removePiece(to);
        state_.halfMoveClock = 0;
    }

    // Pawn special handling
    if (movingType == PAWN) {
        state_.halfMoveClock = 0;
        if (flag == DOUBLE_PUSH) {
            state_.epSquare = static_cast<Square>(from + (stm_ == WHITE ? 8 : -8));
        }
    }

    // Castling rook move
    if (flag == KING_CASTLE) {
        Square rookFrom = static_cast<Square>(to + 1);
        Square rookTo   = static_cast<Square>(to - 1);
        movePiece(rookFrom, rookTo);
    } else if (flag == QUEEN_CASTLE) {
        Square rookFrom = static_cast<Square>(to - 2);
        Square rookTo   = static_cast<Square>(to + 1);
        movePiece(rookFrom, rookTo);
    }

    // Move piece
    movePiece(from, to);

    // Promotion
    if (isPromotion(m)) {
        static const PieceType promoPT[] = { KNIGHT, BISHOP, ROOK, QUEEN, KNIGHT, BISHOP, ROOK, QUEEN };
        PieceType pt = promoPT[flag - PR_KNIGHT];
        removePiece(to);
        Piece promo = (stm_ == WHITE)
            ? static_cast<Piece>(pt)
            : static_cast<Piece>(pt + 8);
        putPiece(promo, to);
    }

    // Update castling rights
    auto updateCastle = [&]() {
        CastlingRight c = state_.castling;
        if (from == E1 || to == E1) c = static_cast<CastlingRight>(c & ~(WHITE_OO  | WHITE_OOO));
        if (from == A1 || to == A1) c = static_cast<CastlingRight>(c & ~WHITE_OOO);
        if (from == H1 || to == H1) c = static_cast<CastlingRight>(c & ~WHITE_OO);
        if (from == E8 || to == E8) c = static_cast<CastlingRight>(c & ~(BLACK_OO  | BLACK_OOO));
        if (from == A8 || to == A8) c = static_cast<CastlingRight>(c & ~BLACK_OOO);
        if (from == H8 || to == H8) c = static_cast<CastlingRight>(c & ~BLACK_OO);
        state_.castling = c;
    };
    updateCastle();

    // XOR in new castling / ep
    state_.zobristKey ^= ZOBRIST_CASTLING[state_.castling];
    if (state_.epSquare != SQ_NONE)
        state_.zobristKey ^= ZOBRIST_EP[fileOf(state_.epSquare)];

    // Flip side
    stm_ = static_cast<Color>(1 - stm_);
    state_.zobristKey ^= ZOBRIST_STM;

    if (stm_ == WHITE) ++fullMove_;
}

// ─── Null-move make / unmake ──────────────────────────────────────────────────
//
// Passes the turn to the opponent without moving any piece.
// Used by null-move pruning in the search; avoids the UB of routing through
// makeMove with SQ_NONE squares.
//
void Board::makeNullMove() {
    history_.push_back(state_);
    moveHistory_.push_back(0);          // 0 marks a null move in the history

    // Remove the en-passant square from the Zobrist key before clearing it
    if (state_.epSquare != SQ_NONE) {
        state_.zobristKey ^= ZOBRIST_EP[fileOf(state_.epSquare)];
        state_.epSquare = SQ_NONE;
    }

    state_.captured = NO_PIECE;
    ++state_.halfMoveClock;

    // Flip side to move
    stm_ = static_cast<Color>(1 - stm_);
    state_.zobristKey ^= ZOBRIST_STM;

    if (stm_ == WHITE) ++fullMove_;
}

void Board::unmakeNullMove() {
    stm_ = static_cast<Color>(1 - stm_);
    if (stm_ == BLACK) --fullMove_;

    state_ = history_.back();
    history_.pop_back();
    moveHistory_.pop_back();
}

void Board::unmakeMove(Move m) {
    stm_ = static_cast<Color>(1 - stm_);
    if (stm_ == BLACK) --fullMove_;

    Square from = moveFrom(m);
    Square to   = moveTo(m);
    MoveFlag flag = moveFlag(m);

    // Undo promotion: put back pawn
    if (isPromotion(m)) {
        removePiece(to);
        Piece pawn = (stm_ == WHITE) ? W_PAWN : B_PAWN;
        putPiece(pawn, to);
    }

    // Undo castling rook
    if (flag == KING_CASTLE) {
        Square rookTo   = static_cast<Square>(to - 1);
        Square rookFrom = static_cast<Square>(to + 1);
        movePiece(rookTo, rookFrom);
    } else if (flag == QUEEN_CASTLE) {
        Square rookTo   = static_cast<Square>(to + 1);
        Square rookFrom = static_cast<Square>(to - 2);
        movePiece(rookTo, rookFrom);
    }

    // Move piece back
    movePiece(to, from);

    // Restore capture: use state_.captured (set during makeMove for this move),
    // not history_.back().captured (which belongs to the previous move).
    Piece cap = state_.captured;
    if (flag == EP_CAPTURE) {
        Square capSq = static_cast<Square>(to + (stm_ == WHITE ? -8 : 8));
        putPiece(cap, capSq);
    } else if (isCapture(m) && cap != NO_PIECE) {
        putPiece(cap, to);
    }

    state_ = history_.back();
    history_.pop_back();
    moveHistory_.pop_back();
}

int Board::staticEval() const {
    int score = 0;
    for (Square s = A1; s < 64; ++s) {
        Piece p = board_[s];
        if (p == NO_PIECE) continue;
        Color c = (p > 8) ? BLACK : WHITE;
        PieceType pt = static_cast<PieceType>(p > 8 ? p - 8 : p);
        int pstIdx = (c == WHITE) ? s : (7 - rankOf(s)) * 8 + fileOf(s);
        int val = PIECE_VALUE[pt] + PST[pt][pstIdx];
        score += (c == WHITE) ? val : -val;
    }
    return (stm_ == WHITE) ? score : -score;
}

std::string Board::prettyPrint() const {
    static const char pieceChar[] = ".PNBRQK..pnbrqk.";
    std::string out = "  +---+---+---+---+---+---+---+---+\n";
    for (int rank = 7; rank >= 0; --rank) {
        out += char('1' + rank);
        out += " |";
        for (int file = 0; file < 8; ++file) {
            Piece p = board_[rank * 8 + file];
            out += ' '; out += pieceChar[p]; out += " |";
        }
        out += '\n';
        out += "  +---+---+---+---+---+---+---+---+\n";
    }
    out += "    a   b   c   d   e   f   g   h\n";
    return out;
}
