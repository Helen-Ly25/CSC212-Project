#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "dupfinder/hash_map.hpp"

// Finds exact duplicates with the project's two hash maps:
//   1. file size    -> list of files   (sizeMap)
//   2. content hash -> list of files   (hashMap)
// Files are named by their index in files().
//
// Only files that share their size with another file can be duplicates, so
// only those get hashed. That skips reading most files on a real disk.
class DuplicateFinder {
public:
    explicit DuplicateFinder(std::vector<std::string> files);

    // Builds both maps. Cost O(n) for the size map plus the bytes of every
    // file whose size is shared, for the hash map.
    void build();

    // Groups of 2 or more files with identical contents. Files in the same
    // hash list are checked byte by byte, so a hash collision never puts two
    // different files in one group.
    std::vector<std::vector<int>> duplicateGroups() const;

    const HashMap& sizeMap() const;
    const HashMap& hashMap() const;
    const std::vector<std::string>& files() const;

    // How many files were read in full to fill the hash map.
    std::size_t filesHashed() const;

private:
    void buildSizeMap();
    void buildHashMap();

    std::vector<std::string> paths;
    HashMap bySize;
    HashMap byHash;
    std::size_t hashed = 0;
};
