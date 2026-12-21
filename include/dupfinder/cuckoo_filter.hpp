#pragma once
#include "analysis_trace.hpp"
#include <cstdint>
#include <vector>
#include <cstddef>

// Scrambles an integer. Content hashes are fine already, but file sizes and
// sequential ids have very low entropy in their low bits, and this table
// indexes by masking, so without mixing everything piles into a few buckets.
// Cost: O(1)
uint64_t mix(uint64_t x);

class CuckooFilter {
private:
    // --- constants ---

    static constexpr int SLOTS     = 4;    // fingerprints per bucket
    static constexpr int FP_BITS   = 12;   // bits kept per fingerprint
    static constexpr int MAX_KICKS = 500;  // relocations before giving up

    // --- data ---

    std::vector<uint16_t> table;   // numBuckets * SLOTS entries, 0 == empty
    size_t   numBuckets;           // ALWAYS a power of two
    size_t   mask;                 // numBuckets - 1
    size_t   count;                // items currently stored
    uint64_t rngState;             // fixed seed, so benchmarks reproduce

    // --- private functions ---

    // 12 bits derived from the key, never 0 (0 marks an empty slot).
    // Cost: O(1)
    static uint16_t fingerprint(uint64_t key);

    // First candidate bucket for a key.
    // Cost: O(1)
    size_t index(uint64_t key) const;

    // The other candidate bucket. XOR is its own inverse, so this maps i to the
    // alternate and back again knowing only the fingerprint. That is what lets
    // a displaced fingerprint be rehomed without its original key, and it is
    // why numBuckets must be a power of two.
    // Cost: O(1)
    size_t altIndex(size_t i, uint16_t fp) const;

    // xorshift64. Only used to choose which fingerprint to evict.
    // Cost: O(1)
    uint64_t nextRandom();

    // Write fp into the first free slot of bucket i. False if it is full.
    // Cost: O(SLOTS) = O(1)
    bool putInBucket(size_t i, uint16_t fp);

    // Cost: O(SLOTS) = O(1)
    bool bucketHas(size_t i, uint16_t fp) const;

    // Clear one occurrence of fp from bucket i.
    // Cost: O(SLOTS) = O(1)
    bool takeFromBucket(size_t i, uint16_t fp);

public:
    // Rounds the bucket count up to a power of two and zeroes the table.
    // Cost: O(capacity)
    explicit CuckooFilter(size_t capacity);

    // Records a key. Returns false when the table is full.
    // NOTE: on failure the last displaced fingerprint is dropped, so the filter
    // stops being exact about what it holds. Size for ~95% load and treat false
    // as "this table needs to be bigger".
    // Cost: O(1) expected, O(MAX_KICKS) worst case
    bool insert(uint64_t key);

    // "Probably yes" or "definitely no". Never a false negative.
    // Checks exactly two buckets, so at most 2 * SLOTS comparisons.
    // Cost: O(1)
    bool contains(uint64_t key, detail_trace::Probe* probe = nullptr) const;

    // Only erase a key you actually inserted: an identical fingerprint in the
    // same bucket may belong to a different file.
    // Cost: O(1)
    bool erase(uint64_t key);

    // Cost: O(1)
    size_t size() const;

    // How full the table is. Needed to explain the memory numbers.
    // Cost: O(1)
    double loadFactor() const;

    // Cost: O(1)
    size_t memoryBytes() const;

    // 2 * SLOTS / 2^FP_BITS. Compare the measured rate against this.
    // Cost: O(1)
    static double theoreticalFalsePositiveRate();
};
