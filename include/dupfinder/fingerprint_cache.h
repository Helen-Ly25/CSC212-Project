#ifndef FINGERPRINT_CACHE_H
#define FINGERPRINT_CACHE_H

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "dupfinder/cuckoo_filter.hpp"
#include "file_scanner.h"

// Similarity hashes saved by the last run, so unchanged files are not read again.
//
// The saved hashes stay on disk, sorted by key. The cuckoo filter is in memory
// and answers "was this file seen before, unchanged?" first:
//   definitely not -> no disk lookup at all
//   probably seen  -> binary search in the file, which also catches the
//                     filter's false positives
class FingerprintCache{
    public:
        // Opens the file and fills the filter with its keys. A missing or
        // unusable file counts as an empty cache.
        explicit FingerprintCache(const std::string& path);

        // Changes whenever the file is edited, moved or renamed.
        static std::uint64_t keyFor(const FileRecord& file);

        // True if key was saved last time; fp then receives its similarity hash.
        bool find(std::uint64_t key, std::uint64_t& fp, detail_trace::Probe* probe = nullptr);

        // Remembers an entry for the next run.
        void add(std::uint64_t key, std::uint64_t fp);

        // Replaces the file with the entries added this run. Deleted and changed
        // files were not added, so their old entries disappear.
        void save();

        std::size_t definitelyNew() const {return newCount;}    // filter said no
        std::size_t falsePositives() const {return falseCount;} // filter said yes, file said no

    private:
        std::string path;
        std::ifstream in;
        std::size_t savedCount;
        CuckooFilter filter;
        std::vector<std::pair<std::uint64_t, std::uint64_t>> entries;
        std::size_t newCount = 0;
        std::size_t falseCount = 0;
};

#endif
