// Runs every comparison in the evaluation plan and writes one CSV per plot.
//
//   benchmark <results_dir> <dataset>... [--runs N] [--brute-max N] [--jaccard-max N]
//
// Each dataset is a folder made by make_dataset (files/ and answer_key.csv).
// Baselines are skipped on datasets above their max, because they are O(n^2).
// Times are the mean of --runs runs (default 5), after one untimed run that
// loads the files into the operating system's cache.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include "baselines.h"
#include "dupfinder/bk_tree.hpp"
#include "dupfinder/brute_force.hpp"
#include "dupfinder/cuckoo_filter.hpp"
#include "dupfinder/duplicate_finder.hpp"
#include "dupfinder/file_utils.hpp"
#include "dupfinder/hash_map.hpp"
#include "pipeline.h"
#include "simhash.h"
#include "union_find.h"

// ---- Memory ----
// Our structures report their own size (memoryBytes). The standard containers
// they are compared with get this allocator, which counts what they allocate.
// (Replacing the global operator new instead crashes on Windows.)
static std::size_t liveBytes = 0;

template <typename T>
struct Counting{
    using value_type = T;
    Counting() = default;
    template <typename U> Counting(const Counting<U>&) {}
    T* allocate(std::size_t n){
        liveBytes += n * sizeof(T);
        return std::allocator<T>().allocate(n);
    }
    void deallocate(T* p, std::size_t n){
        liveBytes -= n * sizeof(T);
        std::allocator<T>().deallocate(p, n);
    }
};
template <typename T, typename U> bool operator==(const Counting<T>&, const Counting<U>&) {return true;}
template <typename T, typename U> bool operator!=(const Counting<T>&, const Counting<U>&) {return false;}

// BKTree does not report its size. Each node holds a fingerprint, a vector of
// ids and 65 child indexes (bk_tree.hpp); every id adds 4 bytes.
std::size_t bkTreeBytes(const BKTree& tree, std::size_t ids){
    const std::size_t node = sizeof(std::uint64_t) + sizeof(std::vector<std::uint32_t>) + 65 * sizeof(int);
    return tree.size() * ((node + 7) / 8 * 8) + ids * sizeof(std::uint32_t);
}

namespace fs = std::filesystem;

namespace {
    using Fingerprints = std::vector<std::uint64_t>;
    using Groups = std::vector<std::vector<int>>;
    int runs = 5;
    volatile std::size_t sink = 0;      // keeps the compiler from removing timed work

    // Mean milliseconds of one call to work().
    template <typename Work> double meanMs(int times, Work work){
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < times; ++i) work();
        const std::chrono::duration<double, std::milli> d = std::chrono::steady_clock::now() - start;
        return d.count() / times;
    }

    void require(bool ok, const std::string& what){
        if (!ok) throw std::runtime_error("CHECK FAILED: " + what);
    }

    // Two finders agree if they find the same groups, in any order. On a
    // mismatch, says what differs, with file names, so it can be looked into.
    void requireSameGroups(Groups found, const Groups& expected, const std::string& method,
                           const std::vector<std::string>& paths){
        normalizeGroups(found);
        if (found == expected) return;
        auto describe = [&](const Groups& gs){
            std::size_t files = 0;
            for (const auto& g : gs) files += g.size();
            return std::to_string(gs.size()) + " groups (" + std::to_string(files) + " files)";
        };
        std::string msg = method + " found " + describe(found) + ", hash maps found " + describe(expected);
        auto firstMissing = [&](const Groups& a, const Groups& b, const std::string& who){
            for (const auto& g : a){
                if (std::find(b.begin(), b.end(), g) == b.end()){
                    msg += "\n  only " + who + " has:";
                    for (int id : g) msg += " " + fs::path(paths[id]).filename().string();
                    return;
                }
            }
        };
        firstMissing(found, expected, method);
        firstMissing(expected, found, "hash maps");
        throw std::runtime_error("CHECK FAILED: " + msg);
    }

    struct Dataset{
        std::vector<std::string> paths;
        std::vector<int> truth;         // truth[id] = group in the answer key
        std::vector<int> copyOf;        // first file with the same bytes
        Groups exact;
        std::vector<int> ids;           // one file per exact group, with words in it
        Fingerprints fingerprints;      // by file id
        std::vector<std::vector<std::uint64_t>> shingleSets;    // same order as ids
    };

    Dataset load(const fs::path& dir){
        Dataset d;
        std::map<std::string, int> key;
        std::ifstream in(dir / "answer_key.csv");
        std::string line;
        std::getline(in, line);
        while (std::getline(in, line)){
            const std::size_t a = line.find(','), b = line.find(',', a + 1);
            key[line.substr(0, a)] = std::stoi(line.substr(a + 1, b - a - 1));
        }
        for (const FileRecord& f : scanDirectory(dir / "files")){
            const auto it = key.find(f.path.filename().string());
            require(it != key.end(), f.path.string() + " is missing from the answer key");
            d.paths.push_back(f.path.string());
            d.truth.push_back(it->second);
        }
        DuplicateFinder finder(d.paths);
        finder.build();
        d.exact = finder.duplicateGroups();
        normalizeGroups(d.exact);      // so groups can be compared whatever order a finder uses
        for (std::size_t i = 0; i < d.paths.size(); ++i) d.copyOf.push_back(static_cast<int>(i));
        for (const auto& g : d.exact) for (int id : g) d.copyOf[id] = g[0];

        d.fingerprints.resize(d.paths.size());
        for (std::size_t i = 0; i < d.paths.size(); ++i){
            if (d.copyOf[i] != static_cast<int>(i)) continue;
            std::vector<std::uint64_t> s = shingles(readFile(d.paths[i]));
            if (s.empty()) continue;
            d.fingerprints[i] = simHash(s);
            d.ids.push_back(static_cast<int>(i));
            std::sort(s.begin(), s.end());
            s.erase(std::unique(s.begin(), s.end()), s.end());
            d.shingleSets.push_back(s);
        }
        return d;
    }

    // Pairs of files in the same group that are NOT identical, so the easy
    // exact duplicates do not inflate the near-duplicate scores.
    struct PairCounts{ double found = 0, correct = 0, real = 0; };

    double pairsIn(const std::map<std::pair<int,int>, int>& sizes){
        double total = 0;
        for (const auto& e : sizes) total += 0.5 * e.second * (e.second - 1);
        return total;
    }

    PairCounts countPairs(const Dataset& d, UnionFind& uf){
        std::map<std::pair<int,int>, int> byFound, byTruth, byBoth, byCopy;
        for (std::size_t i = 0; i < d.paths.size(); ++i){
            const int g = uf.find(static_cast<int>(i));
            ++byFound[{g, 0}];
            ++byTruth[{d.truth[i], 0}];
            ++byBoth[{g, d.truth[i]}];
            ++byCopy[{d.copyOf[i], 0}];
        }
        // Identical files are always in one group, in the key and in our answer.
        const double identical = pairsIn(byCopy);
        return {pairsIn(byFound) - identical, pairsIn(byBoth) - identical, pairsIn(byTruth) - identical};
    }

    UnionFind exactOnly(const Dataset& d){
        UnionFind uf(d.paths.size());
        for (const auto& g : d.exact) for (int id : g) uf.unite(g[0], id);
        return uf;
    }

    void writeQuality(std::ofstream& out, std::size_t n, const std::string& method, double threshold,
                      const PairCounts& c){
        const double precision = c.found > 0 ? c.correct / c.found : 1;
        const double recall = c.real > 0 ? c.correct / c.real : 1;
        const double f1 = precision + recall > 0 ? 2 * precision * recall / (precision + recall) : 0;
        out << n << ',' << method << ',' << threshold << ',' << precision << ',' << recall << ',' << f1 << '\n';
    }

    // 1. Exact duplicates, whole task, reading files from disk
    void exactFinders(std::ofstream& out, const Dataset& d, std::size_t bruteMax){
        const std::size_t n = d.paths.size();
        std::size_t work = 0;
        double ms = meanMs(runs, [&]{
            DuplicateFinder f(d.paths);
            f.build();
            requireSameGroups(f.duplicateGroups(), d.exact, "hash maps", d.paths);
            work = f.filesHashed();
        });
        out << n << ",hash_maps," << ms << ",files_hashed," << work << '\n';
        ms = meanMs(runs, [&]{ requireSameGroups(twoPointerDuplicates(d.paths, &work), d.exact, "two pointers", d.paths); });
        out << n << ",two_pointer," << ms << ",file_comparisons," << work << '\n';
        if (n <= bruteMax){
            ms = meanMs(n <= 1000 ? runs : 1, [&]{
                requireSameGroups(bruteForceDuplicates(d.paths, &work), d.exact, "brute force", d.paths);
            });
            out << n << ",brute_force," << ms << ",file_comparisons," << work << '\n';
        }
    }

    // BKTree does not report how many nodes a query visits. This keeps the same
    // tree shape (same insert rule, same order) only to count them: each visited
    // node costs one Hamming distance.
    class VisitCounter{
        public:
            void insert(std::uint64_t fp){
                int cur = 0;
                while (!nodes.empty()){
                    const int d = hamming(fp, nodes[cur].fp);
                    if (d == 0) return;
                    const auto it = nodes[cur].children.find(d);
                    if (it == nodes[cur].children.end()){
                        nodes[cur].children[d] = static_cast<int>(nodes.size());
                        break;
                    }
                    cur = it->second;
                }
                nodes.push_back({fp, {}});
            }
            std::size_t visits(std::uint64_t fp, int t) const{
                std::size_t count = 0;
                std::vector<int> pending(nodes.empty() ? 0 : 1, 0);
                while (!pending.empty()){
                    const Node& node = nodes[pending.back()];
                    pending.pop_back();
                    ++count;
                    const int d = hamming(fp, node.fp);
                    for (const auto& c : node.children)
                        if (c.first >= d - t && c.first <= d + t) pending.push_back(c.second);
                }
                return count;
            }

        private:
            struct Node{
                std::uint64_t fp;
                std::map<int, int> children;
            };
            std::vector<Node> nodes;
    };

    // 2. One near-duplicate lookup: BK-tree vs linear scan on the same fingerprints
    void nearSearch(std::ofstream& out, const Dataset& d){
        Fingerprints fps;
        for (int id : d.ids) fps.push_back(d.fingerprints[id]);
        BKTree tree;
        for (std::size_t i = 0; i < fps.size(); ++i) tree.insert(fps[i], static_cast<std::uint32_t>(i));
        const std::size_t treeBytes = bkTreeBytes(tree, fps.size());
        VisitCounter counter;
        for (std::uint64_t fp : fps) counter.insert(fp);
        const std::size_t queries = std::min<std::size_t>(fps.size(), 1000);
        for (int t = 0; t <= 16; ++t ){
            std::size_t distances = 0;
            for (std::size_t q = 0; q < queries; ++q){
                std::vector<std::uint32_t> a = tree.query(fps[q], t);
                distances += counter.visits(fps[q], t);
                std::sort(a.begin(), a.end());
                require(a == linearScan(fps, fps[q], t), "BK-tree and linear scan disagree");
            }
            const double bk = meanMs(runs, [&]{
                for (std::size_t q = 0; q < queries; ++q) sink = sink + tree.query(fps[q], t).size(); });
            const double linear = meanMs(runs, [&]{
                for (std::size_t q = 0; q < queries; ++q) sink = sink + linearScan(fps, fps[q], t).size(); });
            const double q = static_cast<double>(queries);
            out << fps.size() << ',' << t << ",bk_tree," << static_cast<double>(distances) / q << ','
                << 1000 * bk / q << ',' << treeBytes << '\n'
                << fps.size() << ',' << t << ",linear_scan," << fps.size() << ','
                << 1000 * linear / q << ',' << fps.size() * sizeof(std::uint64_t) << '\n';
        }
    }

    // 3. Precision and recall, and the all-pairs word comparison as reference
    void quality(std::ofstream& out, std::ofstream& whole, const Dataset& d, std::size_t jaccardMax){
        const std::size_t n = d.paths.size();
        // One pass over all pairs, sorted into buckets by distance, so each step
        // of t only adds the new pairs. Same groups as running the BK-tree for
        // every t (nearSearch checks that the two agree), but much faster.
        const int maxT = 20;
        std::vector<std::vector<std::pair<int,int>>> byDistance(maxT + 1);
        for (std::size_t i = 0; i < d.ids.size(); ++i){
            for (std::size_t j = i + 1; j < d.ids.size(); ++j){
                const int dist = hamming(d.fingerprints[d.ids[i]], d.fingerprints[d.ids[j]]);
                if (dist <= maxT) byDistance[dist].push_back({d.ids[i], d.ids[j]});
            }
        }
        UnionFind grown = exactOnly(d);
        for (int t = 0; t <= maxT; ++t){
            for (const auto& p : byDistance[t]) grown.unite(p.first, p.second);
            writeQuality(out, n, "simhash", t, countPairs(d, grown));
        }
        if (n > jaccardMax) return;
        const double lowest = 0.3;
        std::vector<std::pair<int,int>> pairs;
        const double ms = meanMs(1, [&]{ pairs = jaccardPairs(d.shingleSets, lowest); });
        whole << n << ",all_pairs_jaccard,compare," << ms << '\n';
        for (int step = 6; step <= 19; ++step){
            const double minimum = step * 0.05;
            UnionFind uf = exactOnly(d);
            for (const auto& p : pairs){
                if (jaccard(d.shingleSets[p.first], d.shingleSets[p.second]) >= minimum - 1e-9)
                    uf.unite(d.ids[p.first], d.ids[p.second]);
            }
            writeQuality(out, n, "jaccard", minimum, countPairs(d, uf));
        }
    }

    // 4. Our whole program, stage by stage
    void wholeProgram(std::ofstream& out, const fs::path& dir){
        double scan = 0, exact = 0, fingerprint = 0, group = 0;
        std::size_t n = 0;
        for (int i = 0; i < runs; ++i){
            const PipelineResult r = findDuplicates((dir / "files").string());
            n = r.files.size();
            scan += r.scanMs / runs;
            exact += r.exactMs / runs;
            fingerprint += r.fingerprintMs / runs;
            group += r.groupMs / runs;
        }
        out << n << ",ours,scan," << scan << '\n' << n << ",ours,exact," << exact << '\n'
            << n << ",ours,fingerprint," << fingerprint << '\n' << n << ",ours,group," << group << '\n';
    }

    // 5. Hash map vs std::map (a balanced binary search tree)
    void lookups(std::ofstream& out){
        std::mt19937_64 rng(1);
        for (std::size_t n = 1000; n <= 1000000; n *= 10){
            Fingerprints keys(n);
            for (auto& k : keys) k = rng();
            Fingerprints order = keys;
            std::shuffle(order.begin(), order.end(), rng);
            auto row = [&](const std::string& name, double insertMs, double findMs, std::size_t bytes){
                const double perKey = 1e6 / static_cast<double>(n);
                out << n << ',' << name << ',' << insertMs * perKey << ',' << findMs * perKey << ',' << bytes << '\n';
            };
            {
                const double insertMs = meanMs(runs, [&]{
                    HashMap m; for (std::size_t i = 0; i < n; ++i) m.insert(keys[i], static_cast<int>(i));
                    sink = sink + m.size(); });
                HashMap m;
                for (std::size_t i = 0; i < n; ++i) m.insert(keys[i], static_cast<int>(i));
                const std::size_t bytes = m.memoryBytes();
                const double findMs = meanMs(runs, [&]{ for (auto k : order) sink = sink + m.find(k)->size(); });
                row("hash_map", insertMs, findMs, bytes);
            }
            {
                using Ids = std::vector<int, Counting<int>>;
                using Tree = std::map<std::uint64_t, Ids, std::less<std::uint64_t>,
                                      Counting<std::pair<const std::uint64_t, Ids>>>;
                const double insertMs = meanMs(runs, [&]{
                    Tree m; for (std::size_t i = 0; i < n; ++i) m[keys[i]].push_back(static_cast<int>(i));
                    sink = sink + m.size(); });
                const std::size_t before = liveBytes;
                Tree m;
                for (std::size_t i = 0; i < n; ++i) m[keys[i]].push_back(static_cast<int>(i));
                const std::size_t bytes = liveBytes - before;
                const double findMs = meanMs(runs, [&]{ for (auto k : order) sink = sink + m.find(k)->second.size(); });
                row("std_map", insertMs, findMs, bytes);
            }
        }
    }

    // "Was this file seen before?": cuckoo filter vs Bloom filter with the same
    // target false-positive rate vs a hash set that stores whole keys
    void seenBefore(std::ofstream& out){
        std::mt19937_64 rng(2);
        for (std::size_t n : {1000, 5000, 25000, 100000, 1000000}){
            Fingerprints keys(n), others(1000000);
            for (auto& k : keys) k = rng();
            for (auto& k : others) k = rng();
            auto row = [&](const std::string& name, const auto& has, std::size_t bytes, const std::string& canDelete){
                for (auto k : keys) require(has(k), name + " forgot a key");
                std::size_t wrong = 0;
                for (auto k : others) wrong += has(k);
                const double ms = meanMs(runs, [&]{ for (auto k : others) sink = sink + has(k); });
                out << n << ',' << name << ',' << bytes << ',' << 8.0 * static_cast<double>(bytes) / static_cast<double>(n)
                    << ',' << static_cast<double>(wrong) / static_cast<double>(others.size()) << ','
                    << ms << ',' << canDelete << '\n';     // ms per million = ns per lookup
            };
            CuckooFilter cuckoo(n + n / 19 + 1);
            for (auto k : keys) require(cuckoo.insert(k), "cuckoo filter is full");
            row("cuckoo_filter", [&](std::uint64_t k){ return cuckoo.contains(k); }, cuckoo.memoryBytes(), "yes");
            BloomFilter bloom(n, CuckooFilter::theoreticalFalsePositiveRate());
            for (auto k : keys) bloom.insert(k);
            row("bloom_filter", [&](std::uint64_t k){ return bloom.contains(k); }, bloom.memoryBytes(), "no");
            const std::size_t before = liveBytes;
            std::unordered_set<std::uint64_t, std::hash<std::uint64_t>, std::equal_to<std::uint64_t>,
                               Counting<std::uint64_t>> set;
            for (auto k : keys) set.insert(k);
            row("hash_set", [&](std::uint64_t k){ return set.count(k) > 0; }, liveBytes - before, "yes");

            // Deleting half the keys must not lose any of the others.
            for (std::size_t i = 0; i < n / 2; ++i) require(cuckoo.erase(keys[i]), "cuckoo erase");
            for (std::size_t i = n / 2; i < n; ++i) require(cuckoo.contains(keys[i]), "cuckoo lost a key after erase");
        }
    }

    // 6. Union-find vs storing every pair and running BFS. 20,000 files where
    //    every file matches everything in its group.
    void grouping(std::ofstream& out){
        const int n = 20000;
        for (int size = 2; size <= 512; size *= 2){
            std::vector<std::pair<int,int>> pairs;
            for (int s = 0; s + size <= n; s += size)
                for (int a = s; a < s + size; ++a)
                    for (int b = a + 1; b < s + size; ++b) pairs.push_back({a, b});
            std::size_t ufBytes = 0, graphBytes = 0, ufGroups = 0, graphGroups = 0;
            const double ufMs = meanMs(runs, [&]{
                UnionFind uf(n);
                for (const auto& p : pairs) uf.unite(p.first, p.second);
                ufGroups = uf.groups().size();
                ufBytes = uf.memoryBytes(); });
            const double graphMs = meanMs(runs, [&]{
                PairGraph g(n);
                for (const auto& p : pairs) g.addPair(p.first, p.second);
                graphGroups = g.groups().size();
                graphBytes = g.memoryBytes(); });
            require(ufGroups == graphGroups, "union-find and BFS disagree");
            out << size << ',' << pairs.size() << ",union_find," << ufMs << ',' << ufBytes << '\n'
                << size << ',' << pairs.size() << ",graph_bfs," << graphMs << ',' << graphBytes << '\n';
        }
    }
}

int main(int argc, char** argv){
    std::vector<std::string> args;
    std::size_t bruteMax = 2500, jaccardMax = 10000;
    for (int i = 1; i < argc; ++i){
        const std::string a = argv[i];
        if (a == "--runs" && i + 1 < argc) runs = std::max(1, std::atoi(argv[++i]));
        else if (a == "--brute-max" && i + 1 < argc) bruteMax = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "--jaccard-max" && i + 1 < argc) jaccardMax = std::strtoull(argv[++i], nullptr, 10);
        else args.push_back(a);
    }
    if (args.size() < 2){
        std::cerr << "Usage: benchmark <results_dir> <dataset>... [--runs N] [--brute-max N] [--jaccard-max N]\n";
        return 2;
    }
    try{
        const fs::path dir = args[0];
        fs::create_directories(dir);
        auto open = [&](const std::string& name, const std::string& header){
            std::ofstream f(dir / name);
            if (!f) throw std::runtime_error("cannot write " + (dir / name).string());
            f << header << std::endl;
            return f;
        };
        std::ofstream exact = open("exact.csv", "files,method,ms,work_unit,work");
        std::ofstream near = open("near_search.csv", "fingerprints,t,method,distances_per_query,us_per_query,bytes");
        std::ofstream qual = open("quality.csv", "files,method,threshold,precision,recall,f1");
        std::ofstream whole = open("whole.csv", "files,method,stage,ms");
        std::ofstream look = open("lookup.csv", "keys,method,insert_ns,find_ns,bytes");
        std::ofstream group = open("grouping.csv", "group_size,pairs,method,ms,bytes");

        std::ofstream seen = open("seen_before.csv", "keys,method,bytes,bits_per_key,false_positive_rate,lookup_ns,can_delete");
        std::cout << "cuckoo filter vs Bloom filter vs hash set" << std::endl;
        seenBefore(seen);
        std::cout << "hash map vs std::map" << std::endl;
        lookups(look);
        std::cout << "union-find vs BFS" << std::endl;
        grouping(group);
        for (std::size_t i = 1; i < args.size(); ++i){
            const Dataset d = load(args[i]);    // also the untimed warm-up
            std::cout << args[i] << ": " << d.paths.size() << " files" << std::endl;
            wholeProgram(whole, args[i]);
            nearSearch(near, d);
            quality(qual, whole, d, jaccardMax);
            exactFinders(exact, d, bruteMax);
        }
        std::cout << "CSV files are in " << dir.string() << "\n";
    }
    catch (const std::exception& e){
        std::cerr << "benchmark: " << e.what() << "\n";
        return 1;
    }
    return 0;
}