// STAND-IN: written only from the header so the project builds.
// Replace with the version from the teammate who owns this file.
#include "dupfinder/brute_force.hpp"

#include "dupfinder/file_utils.hpp"

std::vector<std::vector<int>> bruteForceDuplicates(
    const std::vector<std::string>& files, std::size_t* comparisons) {
    const std::size_t n = files.size();
    std::vector<int> leader(n, -1);     // first file seen with the same contents
    std::size_t count = 0;

    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = i + 1; j < n; ++j) {
            ++count;
            if (sameContents(files[i], files[j]) && leader[j] == -1) {
                leader[j] = leader[i] == -1 ? static_cast<int>(i) : leader[i];
            }
        }
    }
    if (comparisons) *comparisons = count;

    std::vector<std::vector<int>> members(n);
    for (std::size_t i = 0; i < n; ++i) {
        members[leader[i] == -1 ? i : leader[i]].push_back(static_cast<int>(i));
    }
    std::vector<std::vector<int>> result;
    for (auto& g : members) {
        if (g.size() >= 2) result.push_back(g);
    }
    normalizeGroups(result);
    return result;
}
