#include "uci.h"
#include "movegen.h"
#include <sstream>
#include <algorithm>
#include <functional>
#include <mutex>

static std::mutex gOutMutex;

UCIEngine::UCIEngine() : tt_(64), search_(tt_) {
    board_.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    attachGeminiCallbacks();
}

UCIEngine::~UCIEngine() {
    if (searchThread_.joinable()) {
        search_.requestStop();
        searchThread_.join();
    }
}

// ─── Gemini stub callbacks ────────────────────────────────────────────────────
//
// In a deployed system these are replaced by IPC calls from the Gabriel
// Python bridge.  Here we register no-op placeholders so the engine works
// as a standalone UCI binary without the orchestration layer.
//
void UCIEngine::attachGeminiCallbacks() {
    // Policy callback stub – returns empty weights (no prioritisation)
    search_.setGeminiPolicyCb([](const Board&) -> PolicyWeights {
        return {};
    });
    // Eval callback stub – returns UNKNOWN_SCORE to trigger static eval fallback
    search_.setGeminiEvalCb(nullptr);
}

// ─── UCI output helpers ────────────────────────────────────────────────────────
std::string UCIEngine::moveToUci(Move m) {
    if (m == 0) return "0000";
    std::string s;
    s += squareName(moveFrom(m));
    s += squareName(moveTo(m));
    if (isPromotion(m)) {
        static const char promoChar[] = "?nbrq";
        MoveFlag f = moveFlag(m);
        PieceType pt = static_cast<PieceType>((f & 3) + 2); // knight=2..queen=5
        if (pt >= 2 && pt <= 5) s += promoChar[pt - 1];
    }
    return s;
}

Move UCIEngine::uciToMove(const Board& b, const std::string& s) {
    if (s.size() < 4) return 0;
    Square from = static_cast<Square>((s[1]-'1')*8 + (s[0]-'a'));
    Square to   = static_cast<Square>((s[3]-'1')*8 + (s[2]-'a'));
    char   promo = (s.size() > 4) ? s[4] : 0;

    MoveList ml = MoveGenerator::generateMoves(b);
    for (auto& sm : ml) {
        if (moveFrom(sm.move) != from || moveTo(sm.move) != to) continue;
        if (promo) {
            if (!isPromotion(sm.move)) continue;
            PieceType pt = static_cast<PieceType>((moveFlag(sm.move) & 3) + 2);
            static const char pc[] = "?nbrq";
            if (pc[pt-1] != promo) continue;
        }
        return sm.move;
    }
    return 0;
}

void UCIEngine::printInfo(const SearchInfo& info, std::ostream& out) {
    std::lock_guard<std::mutex> lk(gOutMutex);
    out << "info depth "     << info.depth
        << " seldepth "      << info.seldepth
        << " score "         << info.scoreString
        << " nodes "         << info.nodes
        << " hashfull "      << info.hashfull
        << " pv";
    for (Move m : info.pv) out << ' ' << moveToUci(m);
    out << '\n' << std::flush;
}

// ─── UCI command handlers ─────────────────────────────────────────────────────
void UCIEngine::cmdUci(std::ostream& out) {
    out << "id name "   << ENGINE_NAME   << '\n'
        << "id author " << ENGINE_AUTHOR << '\n'
        << "option name Hash type spin default 64 min 1 max 8192\n"
        << "option name Threads type spin default 1 min 1 max 1\n"
        << "option name GeminiEnabled type check default false\n"
        << "option name GeminiModel type string default gemini-2.5-pro\n"
        << "option name PeaceTopN type spin default 3 min 1 max 10\n"
        << "option name TransformerThreshold type spin default 4 min 0 max 12\n"
        << "option name SyzygyPath type string default <empty>\n"
        << "uciok\n" << std::flush;
}

void UCIEngine::cmdIsReady(std::ostream& out) {
    out << "readyok\n" << std::flush;
}

void UCIEngine::cmdSetOption(const std::string& line, std::ostream& out) {
    // setoption name <N> value <V>
    std::string name, value;
    std::istringstream ss(line);
    std::string tok;
    ss >> tok; // "setoption"
    ss >> tok; // "name"
    while (ss >> tok && tok != "value") name += (name.empty() ? "" : " ") + tok;
    while (ss >> tok) value += (value.empty() ? "" : " ") + tok;

    if (name == "Hash") {
        try {
            size_t mb = std::stoul(value);
            tt_.resize(mb);
        } catch (...) {}
    } else if (name == "SyzygyPath") {
        if (value != "<empty>") search_.setSyzygyPath(value);
    }
    (void)out;
}

void UCIEngine::cmdPosition(const std::string& line) {
    std::istringstream ss(line);
    std::string tok;
    ss >> tok; // "position"
    ss >> tok; // "startpos" or "fen"

    if (tok == "startpos") {
        board_.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
        ss >> tok; // "moves" (optional)
    } else if (tok == "fen") {
        std::string fen;
        // FEN is 6 space-separated tokens
        int fenParts = 0;
        while (ss >> tok && fenParts < 6 && tok != "moves") {
            fen += (fen.empty() ? "" : " ") + tok;
            ++fenParts;
        }
        board_.setFromFen(fen);
        // tok might already be "moves" here
        if (tok != "moves") ss >> tok;
    }

    if (tok == "moves") {
        while (ss >> tok) {
            Move m = uciToMove(board_, tok);
            if (m) board_.makeMove(m);
        }
    }
}

SearchLimits UCIEngine::parseLimits(const std::string& line) {
    SearchLimits lim;
    std::istringstream ss(line);
    std::string tok;
    ss >> tok; // "go"
    while (ss >> tok) {
        if      (tok == "depth")     ss >> lim.depth;
        else if (tok == "movetime")  ss >> lim.movetime;
        else if (tok == "wtime")     ss >> lim.wtime;
        else if (tok == "btime")     ss >> lim.btime;
        else if (tok == "winc")      ss >> lim.winc;
        else if (tok == "binc")      ss >> lim.binc;
        else if (tok == "movestogo") ss >> lim.movestogo;
        else if (tok == "infinite")  lim.infinite = true;
        else if (tok == "ponder")    lim.ponder   = true;
    }
    return lim;
}

void UCIEngine::cmdGo(const std::string& line, std::ostream& out) {
    // Wait for any existing search to finish
    if (searchThread_.joinable()) {
        search_.requestStop();
        searchThread_.join();
    }
    searching_.store(true);

    SearchLimits lim = parseLimits(line);
    Board boardCopy = board_;

    search_.setInfoCb([this, &out](const SearchInfo& info) {
        printInfo(info, out);
    });

    searchThread_ = std::thread([this, boardCopy, lim, &out]() mutable {
        SearchInfo result = search_.startSearch(boardCopy, lim);
        {
            std::lock_guard<std::mutex> lk(gOutMutex);
            out << "bestmove " << moveToUci(result.bestMove) << '\n' << std::flush;
        }
        searching_.store(false);
    });
}

void UCIEngine::cmdStop() {
    search_.requestStop();
    if (searchThread_.joinable()) searchThread_.join();
}

void UCIEngine::cmdUciNewGame() {
    cmdStop();
    tt_.clear();
    board_.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

// ─── Main UCI loop ────────────────────────────────────────────────────────────
void UCIEngine::loop(std::istream& in, std::ostream& out) {
    Attacks::init();
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        std::string cmd;
        ss >> cmd;

        if      (cmd == "uci")        cmdUci(out);
        else if (cmd == "isready")    cmdIsReady(out);
        else if (cmd == "setoption")  cmdSetOption(line, out);
        else if (cmd == "position")   cmdPosition(line);
        else if (cmd == "go")         cmdGo(line, out);
        else if (cmd == "stop")       cmdStop();
        else if (cmd == "ucinewgame") cmdUciNewGame();
        else if (cmd == "quit")       { cmdStop(); break; }
        else if (cmd == "d")          { out << board_.prettyPrint() << board_.toFen() << '\n'; }
        else if (cmd == "eval")       {
            out << "Static eval: " << board_.staticEval() << " cp\n" << std::flush;
        }
    }
}
