#include "pipeline.h"

#include <chrono>
#include <memory>
#include <stdexcept>

#include "dupfinder/bk_tree.hpp"
#include "dupfinder/duplicate_finder.hpp"
#include "fingerprint_cache.h"
#include "near_dup_grouping.h"
#include "simhash.h"
#include "union_find.h"

namespace {
    using Clock = std::chrono::steady_clock;

    // Milliseconds since start; also moves start to now.
    double lap(Clock::time_point& start){
        const Clock::time_point now = Clock::now();
        const double ms = std::chrono::duration<double, std::milli>(now - start).count();
        start = now;
        return ms;
    }
}

PipelineResult findDuplicates(const std::string& directory, const PipelineOptions& options){
    PipelineResult r;
    Clock::time_point start = Clock::now();

    // 1. Scan. A file's id is its position in r.files. Every later stage uses
    //    that id, so the paths are handed to DuplicateFinder in the same order.
    ScanOptions scanOptions;
    scanOptions.extensions = {".txt"};
    r.files = scanDirectory(directory, scanOptions, &r.scan);
    const std::size_t n = r.files.size();
    std::vector<std::string> paths;
    for (const FileRecord& f : r.files){
        paths.push_back(f.path.string());
    }
    r.scanMs = lap(start);

    // 2. Exact duplicates: size map, then content-hash map.
    DuplicateFinder finder(paths);
    finder.build();
    r.exactGroups = finder.duplicateGroups();
    r.filesHashed = finder.filesHashed();

    UnionFind uf(n);
    std::vector<int> copyOf(n);             // copyOf[id] = first file with the same bytes
    for (std::size_t i = 0; i < n; ++i){
        copyOf[i] = static_cast<int>(i);
    }
    for (const std::vector<int>& g : r.exactGroups){
        for (std::size_t i = 1; i < g.size(); ++i){
            uf.unite(g[0], g[i]);
            copyOf[g[i]] = g[0];
        }
    }
    r.exactMs = lap(start);

    // 3. Similarity hash of one file per exact group. Its copies would get the
    //    same fingerprint, and union-find already links them to it.
    std::vector<std::uint64_t> fingerprints(n, 0);
    std::vector<int> ids;                   // files that go into the BK-tree
    std::unique_ptr<FingerprintCache> cache;
    if (!options.cacheFile.empty()){
        cache = std::make_unique<FingerprintCache>(options.cacheFile);
    }
    for (std::size_t i = 0; i < n; ++i){
        if (copyOf[i] != static_cast<int>(i)){
            continue;
        }
        std::uint64_t key = 0;
        if (cache){     // the cuckoo filter decides whether the saved hashes are searched
            key = FingerprintCache::keyFor(r.files[i]);
            if (cache->find(key, fingerprints[i])){
                cache->add(key, fingerprints[i]);
                ids.push_back(static_cast<int>(i));
                ++r.cacheHits;
                continue;
            }
        }
        std::string text;
        try{
            text = readFile(paths[i]);
        }
        catch (const std::runtime_error&){
            ++r.unreadable;
            continue;
        }
        ++r.filesFingerprinted;
        const std::vector<std::uint64_t> s = shingles(text);
        if (s.empty()){
            continue;       // no words: nothing to compare
        }
        fingerprints[i] = simHash(s);
        ids.push_back(static_cast<int>(i));
        if (cache){
            cache->add(key, fingerprints[i]);
        }
    }
    if (cache){
        r.definitelyNew = cache->definitelyNew();
        r.falsePositives = cache->falsePositives();
        cache->save();
    }
    r.fingerprintMs = lap(start);

    // 4. BK-tree finds similar pairs, union-find turns them into groups.
    BKTree tree;
    r.nearPairs = groupNearDuplicates(fingerprints, ids, options.threshold, tree, uf);
    for (const std::vector<int>& g : uf.groups(2)){
        bool allIdentical = true;
        for (int id : g){
            if (copyOf[id] != copyOf[g[0]]){
                allIdentical = false;
            }
        }
        if (!allIdentical){
            r.nearGroups.push_back(g);
        }
    }
    r.groupMs = lap(start);
    return r;
}
