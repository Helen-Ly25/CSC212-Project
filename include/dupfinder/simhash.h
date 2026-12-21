#ifndef SIMHASH_H
#define SIMHASH_H

#include "analysis_trace.hpp"
#include <cstdint>
#include <string>
#include <vector>

// Text -> 64-bit fingerprint where similar texts get fingerprints that differ
// in few bits. This is what the BK-tree stores.

// Number of neighbouring words hashed together ("shingle").
const int shingleWords = 2;

// Hash of every run of shingleWords neighbouring words, in order. Case and
// punctuation are ignored. A text with fewer words gives one shingle; a text
// with no words gives none.
std::vector<std::uint64_t> shingles(const std::string& text);

// Each shingle votes +1 or -1 on each of the 64 bits; the sign of the total
// decides the bit. Changing a few words only changes a few votes, so most
// bits stay the same. Cost O(64 * number of shingles).
std::uint64_t simHash(const std::vector<std::uint64_t>& shingleHashes, detail_trace::Signature* trace = nullptr);

// Whole file as a string. Throws std::runtime_error if it cannot be opened.
std::string readFile(const std::string& path);

#endif
