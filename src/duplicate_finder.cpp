// STAND-IN: written only from the header so the project builds.
// Replace with the version from the teammate who owns this file.
#include "dupfinder/duplicate_finder.hpp"

#include <utility>

#include "dupfinder/file_utils.hpp"

DuplicateFinder::DuplicateFinder(std::vector<std::string> files) : paths(std::move(files)) {}

void DuplicateFinder::build() {
    bySize = HashMap();
    byHash = HashMap();
    hashed = 0;
    buildSizeMap();
    buildHashMap();
}

void DuplicateFinder::buildSizeMap() {
    for (std::size_t i = 0; i < paths.size(); ++i) {
        bySize.insert(fileSize(paths[i]), static_cast<int>(i));
    }
}

void DuplicateFinder::buildHashMap() {
    for (const HashMap::Entry& e : bySize.entries()) {
        if (e.ids.size() < 2) continue;     // unique size, cannot be a duplicate
        for (int id : e.ids) {
            byHash.insert(hashFile(paths[id]), id);
            ++hashed;
        }
    }
}

std::vector<std::vector<int>> DuplicateFinder::duplicateGroups() const {
    std::vector<std::vector<int>> result;
    for (const HashMap::Entry& e : byHash.entries()) {
        if (e.ids.size() < 2) continue;
        // Normally one group per hash. More than one only after a collision.
        std::vector<std::vector<int>> groups;
        for (int id : e.ids) {
            bool placed = false;
            for (auto& g : groups) {
                if (sameContents(paths[g[0]], paths[id])) {
                    g.push_back(id);
                    placed = true;
                    break;
                }
            }
            if (!placed) groups.push_back({id});
        }
        for (auto& g : groups) {
            if (g.size() >= 2) result.push_back(std::move(g));
        }
    }
    normalizeGroups(result);
    return result;
}

const HashMap& DuplicateFinder::sizeMap() const { return bySize; }
const HashMap& DuplicateFinder::hashMap() const { return byHash; }
const std::vector<std::string>& DuplicateFinder::files() const { return paths; }
std::size_t DuplicateFinder::filesHashed() const { return hashed; }
