// Small checks on cases that can be verified by hand, plus random checks of
// each structure against its simpler baseline.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <set>

#include "baselines.h"
#include "dupfinder/brute_force.hpp"
#include "dupfinder/cuckoo_filter.hpp"
#include "dupfinder/duplicate_finder.hpp"
#include "dupfinder/hash_map.hpp"
#include "near_dup_grouping.h"
#include "pipeline.h"
#include "simhash.h"

namespace fs = std::filesystem;
static int failures = 0;

static void check(bool ok, const std::string& name){
    std::cout << (ok ? "  ok    " : "  FAIL  ") << name << "\n";
    if (!ok) ++failures;
}

static void write(const fs::path& p, const std::string& text){
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

int main(){
    std::mt19937_64 rng(7);

    {   // HashMap against std::map, with many repeated keys
        HashMap mine;
        std::map<std::uint64_t, std::vector<int>> reference;
        for (int i = 0; i < 20000; ++i){
            const std::uint64_t k = rng() % 5000;
            mine.insert(k, i);
            reference[k].push_back(i);
        }
        bool same = mine.size() == reference.size();
        for (std::uint64_t k = 0; k < 6000; ++k){
            const auto it = reference.find(k);
            const std::vector<int>* found = mine.find(k);
            same = same && (it == reference.end() ? found == nullptr : found && *found == it->second);
        }
        check(same, "hash map matches std::map");
    }

    {   // BK-tree against linear scan, on clustered fingerprints
        std::vector<std::uint64_t> fps;
        for (int i = 0; i < 3000; ++i){
            std::uint64_t fp = fps.empty() || rng() % 2 ? rng() : fps[rng() % fps.size()];
            for (std::uint64_t flips = rng() % 6; flips > 0; --flips) fp ^= std::uint64_t{1} << (rng() % 64);
            fps.push_back(fp);
        }
        BKTree tree;
        for (std::size_t i = 0; i < fps.size(); ++i) tree.insert(fps[i], static_cast<std::uint32_t>(i));
        bool same = true;
        for (int t : {0, 1, 3, 8, 20, 64}){
            for (int q = 0; q < 50; ++q){
                const std::uint64_t fp = fps[rng() % fps.size()];
                auto a = tree.query(fp, t);
                std::sort(a.begin(), a.end());
                same = same && a == linearScan(fps, fp, t);
            }
        }
        check(same, "BK-tree matches linear scan");
    }

    {   // Cuckoo filter at many sizes: no false negatives, also after erasing
        bool full = false, lost = false;
        for (std::size_t n = 1; n <= 9000; n = n * 5 / 4 + 1){
            CuckooFilter filter(n + n / 19 + 1);
            std::vector<std::uint64_t> keys;
            for (std::size_t i = 0; i < n; ++i) keys.push_back(rng());
            for (auto k : keys) full = full || !filter.insert(k);
            for (auto k : keys) lost = lost || !filter.contains(k);
            for (std::size_t i = 0; i < n / 2; ++i) filter.erase(keys[i]);
            for (std::size_t i = n / 2; i < n; ++i) lost = lost || !filter.contains(keys[i]);
        }
        check(!full && !lost, "cuckoo filter never forgets a key, also after erasing others");
    }

    {   // Union-find against BFS on random pairs
        UnionFind uf(2000);
        PairGraph graph(2000);
        for (int i = 0; i < 1200; ++i){
            const int a = static_cast<int>(rng() % 2000), b = static_cast<int>(rng() % 2000);
            uf.unite(a, b);
            if (a != b) graph.addPair(a, b);
        }
        auto g1 = uf.groups(), g2 = graph.groups();
        std::set<std::vector<int>> s1, s2;
        for (auto& g : g1){ std::sort(g.begin(), g.end()); s1.insert(g); }
        for (auto& g : g2){ std::sort(g.begin(), g.end()); s2.insert(g); }
        check(s1 == s2, "union-find matches BFS");
    }

    {   // The proposal's A-B-C chain: A and C are 4 bits apart, t is 2
        BKTree tree;
        UnionFind uf(4);
        groupNearDuplicates({0x0, 0x3, 0xF, 0xFF00FF00FF00FF00ULL}, {0, 1, 2, 3}, 2, tree, uf);
        check(uf.connected(0, 2) && uf.setSize(3) == 1, "A~B and B~C put A, B, C in one group");
    }

    {   // SimHash
        check(shingles("The cat, sat!") == shingles("the CAT sat"), "case and punctuation are ignored");
        check(shingles("") .empty() && shingles(" ... \n").empty(), "text without words gives no shingles");
        check(shingles("hello").size() == 1, "one-word text gives one shingle");
    }

    {   // Whole pipeline on a folder that can be checked by hand
        const fs::path dir = fs::temp_directory_path() / ("dupfinder_test_" + std::to_string(std::random_device{}()));
        std::string essay, edited, other;
        for (int i = 0; i < 400; ++i){
            const std::string w = "word" + std::to_string(rng() % 900) + (i % 10 == 9 ? "\n" : " ");
            essay += w;
            edited += i == 200 ? "changed " : w;
            other += "other" + std::to_string(rng() % 900) + " ";
        }
        write(dir / "a.txt", essay);
        write(dir / "sub/a_copy.txt", essay);
        write(dir / "a_edited.txt", edited);
        write(dir / "other.txt", other);
        write(dir / "same_size_1.txt", "12345");
        write(dir / "same_size_2.txt", "54321");
        write(dir / "empty.txt", "");
        write(dir / "a.md", essay);

        PipelineOptions options;
        options.cacheFile = (dir / "run.cache").string();
        const PipelineResult r = findDuplicates(dir.string(), options);
        check(r.files.size() == 6, "scanner keeps 6 files (not empty.txt, a.md)");
        auto names = [&](const std::vector<std::vector<int>>& groups){
            std::set<std::string> s;
            for (const auto& g : groups) for (int id : g) s.insert(r.files[id].path.filename().string());
            return s;
        };
        check(r.exactGroups.size() == 1 && names(r.exactGroups) == std::set<std::string>{"a.txt", "a_copy.txt"},
              "exact group is a.txt and its copy");
        check(r.nearGroups.size() == 1 &&
              names(r.nearGroups) == std::set<std::string>{"a.txt", "a_copy.txt", "a_edited.txt"},
              "near group adds the edited version");

        std::vector<std::string> paths;
        for (const FileRecord& f : r.files) paths.push_back(f.path.string());
        check(bruteForceDuplicates(paths) == r.exactGroups && twoPointerDuplicates(paths) == r.exactGroups,
              "both exact baselines find the same groups");

        const PipelineResult again = findDuplicates(dir.string(), options);
        check(again.filesFingerprinted == 0 && again.cacheHits == 5 && again.nearGroups == r.nearGroups,
              "second run reuses every fingerprint and gives the same groups");
        write(dir / "other.txt", other + "one more line");
        check(findDuplicates(dir.string(), options).filesFingerprinted == 1, "only the changed file is read again");
        fs::remove(dir / "other.txt");
        write(options.cacheFile, "not a cache file");
        const PipelineResult fresh = findDuplicates(dir.string(), options);
        check(fresh.cacheHits == 0 && fresh.filesFingerprinted == 4, "a damaged cache file is ignored");
        fs::remove_all(dir);
    }

    std::cout << (failures == 0 ? "All checks passed.\n" : "SOME CHECKS FAILED\n");
    return failures == 0 ? 0 : 1;
}
