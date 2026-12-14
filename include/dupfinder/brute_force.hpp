#pragma once
#include <cstddef>
#include <string>
#include <vector>

// Baseline: compares every pair of files byte by byte, with no size check
// and no hashing. That is n(n-1)/2 comparisons, so cost O(n^2 * file size).
// The hash map finder should return the same groups, much faster.
//
// Returns groups of 2 or more identical files, as indexes into files.
// If comparisons is not null, it receives the number of pairs compared.
std::vector<std::vector<int>> bruteForceDuplicates(
    const std::vector<std::string>& files, std::size_t* comparisons = nullptr);
