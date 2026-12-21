#pragma once
#include <array>
#include <vector>
#include <cstdint>
#include <cstddef>

// Observations are bounded and optional. File identifiers always refer to the scanner.
namespace detail_trace {
struct Candidate {
    std::uint64_t hash;
    std::vector<int> sameSize, sameHash, confirmed;
};
struct Probe {
    int id = -1;
    std::uint16_t tag = 0;
    std::size_t a = 0, b = 0;
    std::array<std::uint16_t,4> first{}, second{};
    bool positive = false, reused = false;
};
struct Signature {
    int id = -1;
    std::size_t shingles = 0;
    std::array<int,64> votes{};
};
struct Visit {
    int order, node, file, distance;
    std::vector<std::array<int,2>> children;  // edge distance and vector index
};
struct Query {
    int id = -1, count = 0;
    bool matched = false;
    std::vector<Visit> steps;
};
struct Merge {
    int a, b, left, right, root;
    std::size_t size;
    bool exact;
};
struct Trace {
    std::vector<Candidate> candidates;
    std::vector<Probe> probes;
    std::vector<Signature> signatures;
    Query query;
    std::vector<Merge> exact, near;
};
}
