#pragma once
#include "types.h"
#include <cstdint>
#include <atomic>
#include <vector>

// ─── Transposition table entry ────────────────────────────────────────────────
enum TTBound : uint8_t {
    TT_NONE  = 0,
    TT_EXACT = 1,  // PV node – exact score
    TT_LOWER = 2,  // Cut node – lower bound (beta cutoff)
    TT_UPPER = 3,  // All node – upper bound (alpha node)
};

struct TTEntry {
    uint64_t key    = 0;
    int16_t  score  = 0;
    Move     best   = 0;
    uint8_t  depth  = 0;
    TTBound  bound  = TT_NONE;
    uint8_t  age    = 0;
};

// ─── Transposition Table ──────────────────────────────────────────────────────
//
// Classic two-bucket table: "always replace" + "depth preferred" per bucket.
// Size must be a power of 2 for the index mask.
//
class TranspositionTable {
public:
    static constexpr size_t DEFAULT_SIZE_MB = 64;

    explicit TranspositionTable(size_t sizeMB = DEFAULT_SIZE_MB);
    ~TranspositionTable();

    // Resize (clears the table)
    void resize(size_t sizeMB);
    void clear();

    // Probe: returns true and fills entry if a matching entry is found
    bool probe(uint64_t key, TTEntry& out) const;

    // Store an entry (depth-preferred replacement scheme)
    void store(uint64_t key, int score, TTBound bound, int depth, Move best, uint8_t age);

    // Adjust mate scores for distance from root
    static int  scoreToTT(int score, int ply);
    static int  scoreFromTT(int score, int ply);

    size_t hashFull() const; // ‰ (per-mille) of entries used

private:
    struct Bucket {
        TTEntry entries[2]; // [0] depth-preferred, [1] always-replace
    };

    Bucket*  table_    = nullptr;
    size_t   numBuckets_ = 0;
    uint8_t  currentAge_ = 0;

    size_t indexFor(uint64_t key) const { return key & (numBuckets_ - 1); }
    void free();

public:
    void newSearch() { ++currentAge_; }
};
