#ifndef NEAR_DUP_GROUPING_H
#define NEAR_DUP_GROUPING_H

#include <cstddef>
#include <cstdint>
#include <vector>

#include "dupfinder/bk_tree.hpp"
#include "union_find.h"

// Connects the BK-tree to union-find.
//
// fingerprints[id] is the 64-bit similarity hash of file id. Every pair of
// files within t bits of each other is united, so a chain (A~B, B~C) ends up
// in one group even if A and C are more than t bits apart.
//
// ids lists the files to process. Returns the number of matching pairs found.
std::size_t groupNearDuplicates(const std::vector<std::uint64_t>& fingerprints,
                                const std::vector<int>& ids,
                                int t,
                                BKTree& tree,
                                UnionFind& uf, detail_trace::Trace* trace = nullptr);

#endif
