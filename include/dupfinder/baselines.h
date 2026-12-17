#ifndef BASELINES_H
#define BASELINES_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The simpler approaches each part of the project is measured against.
// The byte-by-byte baseline for exact duplicates is in brute_force.hpp.

// EXACT, stronger baseline: sort files by size, then use two pointers to mark
// each run of equal sizes and compare bytes only inside a run. No hashing.
std::vector<std::vector<int>> twoPointerDuplicates(
    const std::vector<std::string>& files, std::size_t* comparisons = nullptr);

// NEAR, replaces the BK-tree: check every stored fingerprint.
// Must return the same ids as BKTree::query.
std::vector<std::uint32_t> linearScan(const std::vector<std::uint64_t>& fingerprints,
                                      std::uint64_t fp, int t);

// NEAR, replaces similarity hash + BK-tree: compares the actual words of every
// pair of files. shingleSets[i] must be sorted with no repeats. Returns pairs
// whose Jaccard similarity (shared shingles / all shingles) is >= minSimilarity.
std::vector<std::pair<int,int>> jaccardPairs(
    const std::vector<std::vector<std::uint64_t>>& shingleSets, double minSimilarity);
double jaccard(const std::vector<std::uint64_t>& a, const std::vector<std::uint64_t>& b);

// SEEN BEFORE, replaces the cuckoo filter: a Bloom filter sized for the given
// false-positive rate. It has no erase, because clearing a bit could remove
// other keys that share it.
class BloomFilter{
    public:
        BloomFilter(std::size_t capacity, double falsePositiveRate);
        void insert(std::uint64_t key);
        bool contains(std::uint64_t key) const;
        std::size_t memoryBytes() const {return words.capacity() * sizeof(std::uint64_t);}

    private:
        std::size_t bitFor(std::uint64_t key, int hash) const;
        std::vector<std::uint64_t> words;
        int hashes;
};

// GROUPING, replaces union-find: store every pair as an edge, then BFS.
class PairGraph{
    public:
        explicit PairGraph(std::size_t n) : neighbours(n) {}
        void addPair(int a, int b);
        std::vector<std::vector<int>> groups() const;
        std::size_t memoryBytes() const;

    private:
        std::vector<std::vector<int>> neighbours;
};

#endif
