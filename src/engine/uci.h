#pragma once
#include "board.h"
#include "search.h"
#include "transposition.h"
#include <string>
#include <iostream>
#include <sstream>
#include <thread>
#include <atomic>

// ─── UCI Engine ───────────────────────────────────────────────────────────────
//
// Implements the Universal Chess Interface (UCI) protocol.
// Communication is via stdin/stdout as per the UCI specification.
// Supports "setoption" for TT size, "position", "go", "stop", "quit".
//
class UCIEngine {
public:
    static constexpr const char* ENGINE_NAME    = "MasterChess (Michael Defense)";
    static constexpr const char* ENGINE_AUTHOR  = "Hybrid Search-Transformer System";
    static constexpr const char* ENGINE_VERSION = "1.0.0";

    UCIEngine();
    ~UCIEngine();

    // Enter the UCI main loop (blocking)
    void loop(std::istream& in = std::cin, std::ostream& out = std::cout);

private:
    Board              board_;
    TranspositionTable tt_;
    Search             search_;
    std::thread        searchThread_;
    std::atomic<bool>  searching_ { false };

    // Gemini orchestration callback hooks (populated by Gabriel bridge)
    void attachGeminiCallbacks();

    // UCI command handlers
    void cmdUci       (std::ostream& out);
    void cmdIsReady   (std::ostream& out);
    void cmdSetOption (const std::string& line, std::ostream& out);
    void cmdPosition  (const std::string& line);
    void cmdGo        (const std::string& line, std::ostream& out);
    void cmdStop      ();
    void cmdUciNewGame();

    // Helpers
    static SearchLimits parseLimits(const std::string& line);
    static std::string  moveToUci(Move m);
    static Move         uciToMove(const Board& b, const std::string& s);

    void printInfo(const SearchInfo& info, std::ostream& out);
};
