#include "near_dup_grouping.h"

std::size_t groupNearDuplicates(const std::vector<std::uint64_t>& fingerprints,
                                const std::vector<int>& ids,
                                int t,
                                BKTree& tree,
                                UnionFind& uf) {
    std::size_t pairs = 0;

    for (int id : ids) {
        const std::uint64_t fp = fingerprints[static_cast<std::size_t>(id)];

        // Query BEFORE inserting: the tree only holds earlier files, so each
        // pair is found once and a file never matches itself.
        for (std::uint32_t match : tree.query(fp, t)) {
            uf.unite(id, static_cast<int>(match));
            ++pairs;
        }
        tree.insert(fp, static_cast<std::uint32_t>(id));
    }
    return pairs;
}
