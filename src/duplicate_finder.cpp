#include "dupfinder/duplicate_finder.hpp"

#include <utility>

#include "dupfinder/file_utils.hpp"

DuplicateFinder::DuplicateFinder(std::vector<std::string> files)
    : paths(std::move(files)) {}

void DuplicateFinder::build() {
    buildSizeMap();
    buildHashMap();
}

// Map 1: file size -> files of that size.
// Cost O(n): one size lookup and one insert per file.
void DuplicateFinder::buildSizeMap() {
    for (std::size_t i = 0; i < paths.size(); ++i) {
        bySize.insert(fileSize(paths[i]), static_cast<int>(i));
    }
}

// Map 2: content hash -> files with that hash.
// A file whose size is unique cannot have a duplicate, so it is never read.
void DuplicateFinder::buildHashMap() {
    for (const HashMap::Entry& e : bySize.entries()) {
        if (e.ids.size() < 2) continue;
        for (int id : e.ids) {
            byHash.insert(hashFile(paths[id]), id);
            ++hashed;
        }
    }
}

std::vector<std::vector<int>> DuplicateFinder::duplicateGroups() const {
    std::vector<std::vector<int>> groups;
    for (const HashMap::Entry& e : byHash.entries()) {
        if (e.ids.size() < 2) continue;

        // Split the list into sets of truly identical files. Normally this
        // is a single set; it only splits on a hash collision.
        std::vector<std::vector<int>> sets;
        for (int id : e.ids) {
            bool placed = false;
            for (auto& s : sets) {
                if (sameContents(paths[s[0]], paths[id])) {
                    s.push_back(id);
                    placed = true;
                    break;
                }
            }
            if (!placed) sets.push_back({id});
        }
        for (auto& s : sets) {
            if (s.size() >= 2) groups.push_back(std::move(s));
        }
    }
    return groups;
}

const HashMap& DuplicateFinder::sizeMap() const { return bySize; }
const HashMap& DuplicateFinder::hashMap() const { return byHash; }
const std::vector<std::string>& DuplicateFinder::files() const { return paths; }
std::size_t DuplicateFinder::filesHashed() const { return hashed; }
