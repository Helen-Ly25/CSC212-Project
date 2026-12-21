#ifndef PIPELINE_H
#define PIPELINE_H

#include "analysis_trace.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "file_scanner.h"

// Default BK-tree threshold: fingerprints at most this many bits apart count
// as near-duplicates. Chosen with "benchmark quality"; see the README.
const int defaultThreshold = 5;

struct PipelineOptions{
    int threshold = defaultThreshold;
    std::string cacheFile;      // where fingerprints are kept between runs; empty = off
    bool includeEvidence = false;
};

struct PipelineResult{
    std::vector<FileRecord> files;              // files[id] is the file with that id
    ScanStats scan;
    detail_trace::Trace trace;

    std::vector<std::vector<int>> exactGroups;  // byte-for-byte identical files
    std::vector<std::vector<int>> nearGroups;   // similar files; exact copies of a
                                                // member are in the group too

    // Optional similarity evidence, indexed by scanner ID. Copies share a fingerprint.
    std::vector<std::uint64_t> simHashes;
    std::vector<bool> hasSimHash;

    // Operation counts
    std::size_t filesHashed = 0;        // read for the content hash
    std::size_t filesFingerprinted = 0; // read for the similarity hash
    std::size_t cacheHits = 0;          // fingerprint reused from the last run
    std::size_t definitelyNew = 0;      // cuckoo filter: "definitely not seen"
    std::size_t falsePositives = 0;     // cuckoo filter: "probably seen", but it was not
    std::size_t unreadable = 0;         // could not be opened for the similarity hash
    std::size_t nearPairs = 0;          // matching pairs from the BK-tree

    // Milliseconds per stage
    double scanMs = 0, exactMs = 0, fingerprintMs = 0, groupMs = 0;
    double totalMs() const {return scanMs + exactMs + fingerprintMs + groupMs;}
};

// scanner -> hash maps -> cuckoo filter + similarity hash -> BK-tree -> union-find
PipelineResult findDuplicates(const std::string& directory, const PipelineOptions& options = {});

#endif
