#include "dupfinder/brute_force.hpp"

#include <numeric>

#include "dupfinder/file_utils.hpp"

namespace {
    // Union-find, so that matches found in any order end up in one group.
    int findRoot(std::vector<int>& parent, int x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];   // path halving
            x = parent[x];
        }
        return x;
    }
}

std::vector<std::vector<int>> bruteForceDuplicates(
    const std::vector<std::string>& files, std::size_t* comparisons) {
    int n = static_cast<int>(files.size());
    std::vector<int> parent(n);
    std::iota(parent.begin(), parent.end(), 0);

    std::size_t count = 0;
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            ++count;
            if (sameContents(files[i], files[j])) {
                parent[findRoot(parent, j)] = findRoot(parent, i);
            }
        }
    }
    if (comparisons) *comparisons = count;

    // Collect the members of each set; keep the sets with 2 or more files.
    std::vector<std::vector<int>> byRoot(n);
    for (int i = 0; i < n; ++i) byRoot[findRoot(parent, i)].push_back(i);

    std::vector<std::vector<int>> groups;
    for (auto& g : byRoot) {
        if (g.size() >= 2) groups.push_back(std::move(g));
    }
    return groups;
}
