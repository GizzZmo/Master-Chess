#include "transposition.h"
#include <cstdlib>
#include <stdexcept>

TranspositionTable::TranspositionTable(size_t sizeMB) {
    resize(sizeMB);
}

TranspositionTable::~TranspositionTable() {
    free();
}

void TranspositionTable::free() {
    if (table_) {
        std::free(table_);
        table_ = nullptr;
        numBuckets_ = 0;
    }
}

void TranspositionTable::resize(size_t sizeMB) {
    free();
    size_t bytes = sizeMB * 1024ULL * 1024ULL;
    numBuckets_ = 1;
    while (numBuckets_ * sizeof(Bucket) <= bytes / 2)
        numBuckets_ <<= 1;
    // Align to power of 2
    table_ = static_cast<Bucket*>(std::malloc(numBuckets_ * sizeof(Bucket)));
    if (!table_) throw std::runtime_error("TT allocation failed");
    clear();
}

void TranspositionTable::clear() {
    for (size_t i = 0; i < numBuckets_; ++i)
        table_[i] = Bucket{};
    currentAge_ = 0;
}

bool TranspositionTable::probe(uint64_t key, TTEntry& out) const {
    const Bucket& bucket = table_[indexFor(key)];
    for (int i = 0; i < 2; ++i) {
        if (bucket.entries[i].key == key && bucket.entries[i].bound != TT_NONE) {
            out = bucket.entries[i];
            return true;
        }
    }
    return false;
}

void TranspositionTable::store(uint64_t key, int score, TTBound bound,
                               int depth, Move best, uint8_t age) {
    Bucket& bucket = table_[indexFor(key)];
    TTEntry& dp   = bucket.entries[0]; // depth-preferred slot
    TTEntry& ar   = bucket.entries[1]; // always-replace slot

    // Always-replace slot gets the newest entry
    ar = { key, static_cast<int16_t>(score), best,
           static_cast<uint8_t>(depth), bound, age };

    // Depth-preferred: replace if new entry is deeper, or old entry is stale
    if (dp.key == key || depth >= dp.depth || dp.age != age) {
        dp = ar;
    }
}

int TranspositionTable::scoreToTT(int score, int ply) {
    if (score >= MATE_SCORE - 500)  return score + ply;
    if (score <= -MATE_SCORE + 500) return score - ply;
    return score;
}

int TranspositionTable::scoreFromTT(int score, int ply) {
    if (score >= MATE_SCORE - 500)  return score - ply;
    if (score <= -MATE_SCORE + 500) return score + ply;
    return score;
}

size_t TranspositionTable::hashFull() const {
    size_t used = 0;
    size_t sample = std::min(numBuckets_, size_t(1000));
    for (size_t i = 0; i < sample; ++i)
        for (int j = 0; j < 2; ++j)
            if (table_[i].entries[j].bound != TT_NONE && table_[i].entries[j].age == currentAge_)
                ++used;
    return used * 1000 / (sample * 2);
}
