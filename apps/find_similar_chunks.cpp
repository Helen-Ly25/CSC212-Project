// Finds chunks that are already similar to each other before any copies are
// planted, and can write a cleaned folder that keeps one chunk per similar group.
//
//   find_similar_chunks <chunks_dir> <report.csv> [--t BITS] [--clean OUT_DIR]
//
// Run it on split_txt.py's output. Email text repeats a lot (quoted replies,
// forwards, signatures, disclaimers), so different chunks can be near-duplicates
// of each other. make_dataset treats every chunk as a separate original, so
// those pairs count as wrong matches and lower precision. Making the datasets
// from the cleaned folder removes them.
//
// Similarity uses the same SimHash fingerprints as the finder. Every pair of
// chunks is compared directly (n(n-1)/2 Hamming distances, each one XOR and a
// popcount), which takes about a second for 23,537 chunks. For the report,
// similar pairs are merged into groups with union-find, so chains (A~B, B~C)
// form one group.
//
// The cleaned folder does NOT drop whole groups: through chains, a group can
// hold chunks that are not similar to each other at all. Instead each chunk is
// kept unless it is within t bits of a chunk already kept, so the fewest chunks
// are dropped and no two kept chunks are similar.
//
// --t defaults to 12, a little above the finder's working threshold (8 to 10),
// so the originals left are clearly apart from each other.

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "dupfinder/bk_tree.hpp"    // hamming
#include "file_scanner.h"
#include "simhash.h"
#include "union_find.h"

namespace fs = std::filesystem;

int main(int argc, char** argv){
    std::vector<std::string> args;
    int t = 12;
    std::string cleanDir;
    for (int i = 1; i < argc; ++i){
        const std::string a = argv[i];
        if (a == "--t" && i + 1 < argc) t = std::atoi(argv[++i]);
        else if (a == "--clean" && i + 1 < argc) cleanDir = argv[++i];
        else args.push_back(a);
    }
    if (args.size() != 2 || t < 0 || t > 64){
        std::cerr << "Usage: find_similar_chunks <chunks_dir> <report.csv> [--t BITS] [--clean OUT_DIR]\n";
        return 2;
    }
    try{
        if (!cleanDir.empty() && fs::exists(cleanDir) && !fs::is_empty(cleanDir)){
            throw std::runtime_error(cleanDir + " already has files in it");
        }

        ScanOptions options;
        options.extensions = {".txt"};
        const std::vector<FileRecord> files = scanDirectory(args[0], options);
        const std::size_t n = files.size();
        std::cout << "Fingerprinting " << n << " chunks..." << std::endl;

        std::vector<std::uint64_t> fps(n);
        std::vector<std::size_t> words(n);
        std::vector<int> ids;                       // chunks with at least one word
        for (std::size_t i = 0; i < n; ++i){
            const std::vector<std::uint64_t> s = shingles(readFile(files[i].path.string()));
            words[i] = s.size();
            if (s.empty()) continue;
            fps[i] = simHash(s);
            ids.push_back(static_cast<int>(i));
        }

        std::cout << "Comparing every pair within " << t << " bits..." << std::endl;
        UnionFind uf(n);
        std::size_t pairs = 0;
        for (std::size_t a = 0; a < ids.size(); ++a){
            for (std::size_t b = a + 1; b < ids.size(); ++b){
                if (hamming(fps[ids[a]], fps[ids[b]]) <= t){
                    uf.unite(ids[a], ids[b]);
                    ++pairs;
                }
            }
        }

        // Largest groups first, so the report starts with the worst repeats.
        std::vector<std::vector<int>> groups = uf.groups(2);
        std::sort(groups.begin(), groups.end(), [](const auto& a, const auto& b){ return a.size() > b.size(); });

        const fs::path reportPath = args[1];
        if (reportPath.has_parent_path()) fs::create_directories(reportPath.parent_path());
        std::ofstream report(reportPath);
        if (!report) throw std::runtime_error("cannot write " + args[1]);
        report << "group,file,shingles,bits_from_first\n";
        std::size_t inGroups = 0;
        for (std::size_t g = 0; g < groups.size(); ++g){
            inGroups += groups[g].size();
            for (int id : groups[g]){
                report << g + 1 << ',' << files[id].path.filename().string() << ',' << words[id] << ','
                       << hamming(fps[id], fps[groups[g][0]]) << '\n';
            }
        }

        // Greedy pick for the cleaned folder: keep a chunk unless a kept one is similar.
        std::vector<int> keptIds;
        std::vector<std::uint64_t> keptFps;
        for (int id : ids){
            bool similar = false;
            for (std::uint64_t k : keptFps){
                if (hamming(fps[id], k) <= t){
                    similar = true;
                    break;
                }
            }
            if (!similar){
                keptIds.push_back(id);
                keptFps.push_back(fps[id]);
            }
        }
        const std::size_t kept = keptIds.size();
        std::cout << "\n" << n << " chunks, " << n - ids.size() << " with no words\n"
                  << pairs << " similar pairs within " << t << " bits\n"
                  << groups.size() << " groups of similar chunks, holding " << inGroups << " chunks";
        if (!groups.empty()) std::cout << " (largest: " << groups[0].size() << ")";
        std::cout << "\nDropping only what is needed so no two chunks are similar leaves " << kept << " chunks\n"
                  << "Report: " << args[1] << "\n";

        if (!cleanDir.empty()){
            fs::create_directories(cleanDir);
            std::size_t copied = 0;
            for (int id : keptIds){
                fs::copy_file(files[id].path, fs::path(cleanDir) / files[id].path.filename());
                ++copied;
            }
            std::cout << "Copied " << copied << " chunks to " << cleanDir
                      << " (no similar pairs left, and no chunks without words)\n";
        }
    }
    catch (const std::exception& e){
        std::cerr << "find_similar_chunks: " << e.what() << "\n";
        return 1;
    }
    return 0;
}