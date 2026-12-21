#include "near_dup_grouping.h"

std::size_t groupNearDuplicates(const std::vector<std::uint64_t>& fingerprints,
                                const std::vector<int>& ids,
                                int t,
                                BKTree& tree,
                                UnionFind& uf, detail_trace::Trace* trace) {
    std::size_t pairs = 0;

    int sampled = 0;
    for (int id : ids) {
        const std::uint64_t fp = fingerprints[static_cast<std::size_t>(id)];

        // Query BEFORE inserting: the tree only holds earlier files, so each
        // pair is found once and a file never matches itself.
        detail_trace::Query* query = nullptr;
        if (trace && !trace->query.matched && sampled < 256 && tree.size()) {
            ++sampled;
            trace->query = {};
            query = &trace->query;
            query->id = id;
        }
        for (std::uint32_t match : tree.query(fp, t, query)) {
            uf.unite(id, static_cast<int>(match), trace);
            ++pairs;
        }
        tree.insert(fp, static_cast<std::uint32_t>(id));
    }
    return pairs;
}
