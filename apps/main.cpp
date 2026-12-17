// dupfinder: prints the duplicate and near-duplicate .txt files in a folder.

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>

#include "pipeline.h"

namespace {
    void usage(){
        std::cerr << "Usage: dupfinder <directory> [--t BITS] [--cache FILE] [--show N]\n"
                     "  --t BITS     near-duplicate threshold, 0-64 (default " << defaultThreshold << ")\n"
                     "  --cache FILE keep fingerprints here so the next run can skip unchanged files\n"
                     "  --show N     print at most N groups of each kind (default 10, 0 = all)\n";
    }

    // Whole string must be a number in [lo, hi].
    bool parseInt(const std::string& s, int lo, int hi, int& out){
        char* end = nullptr;
        const long v = std::strtol(s.c_str(), &end, 10);
        if (s.empty() || *end != '\0' || v < lo || v > hi){
            return false;
        }
        out = static_cast<int>(v);
        return true;
    }

    void printGroups(const std::string& title, const std::vector<std::vector<int>>& groups,
                     const PipelineResult& r, const std::string& root, int show){
        std::cout << "\n" << title << ": " << groups.size() << " groups\n";
        for (std::size_t i = 0; i < groups.size(); ++i){
            if (show > 0 && i == static_cast<std::size_t>(show)){
                std::cout << "  ... " << groups.size() - i << " more (use --show 0 to see all)\n";
                break;
            }
            std::cout << "  Group " << i + 1 << " (" << groups[i].size() << " files)\n";
            for (int id : groups[i]){
                std::cout << "    " << r.files[id].path.lexically_relative(root).string()
                          << "  (" << r.files[id].size << " bytes)\n";
            }
        }
    }
}

int main(int argc, char** argv){
    std::string directory;
    PipelineOptions options;
    int show = 10;
    for (int i = 1; i < argc; ++i){
        const std::string a = argv[i];
        const bool hasValue = i + 1 < argc;
        bool ok = true;
        if (a == "--t" && hasValue) ok = parseInt(argv[++i], 0, 64, options.threshold);
        else if (a == "--show" && hasValue) ok = parseInt(argv[++i], 0, 1000000000, show);
        else if (a == "--cache" && hasValue) options.cacheFile = argv[++i];
        else if (a.rfind("--", 0) != 0 && directory.empty()) directory = a;
        else ok = false;
        if (!ok){
            usage();
            return 2;
        }
    }
    if (directory.empty()){
        usage();
        return 2;
    }

    try{
        const PipelineResult r = findDuplicates(directory, options);
        std::cout << "Scanned " << r.files.size() << " .txt files in " << directory << "\n";
        if (r.scan.errors + r.unreadable > 0){
            std::cout << "WARNING: " << r.scan.errors + r.unreadable
                      << " read errors, so results may be incomplete\n";
        }
        printGroups("EXACT DUPLICATES", r.exactGroups, r, directory, show);
        printGroups("NEAR-DUPLICATES (within " + std::to_string(options.threshold) + " bits)",
                    r.nearGroups, r, directory, show);

        std::cout << std::fixed << std::setprecision(1) << "\nTIME\n"
                  << "  scan folder              " << std::setw(9) << r.scanMs << " ms\n"
                  << "  exact (hash maps)        " << std::setw(9) << r.exactMs << " ms   "
                  << r.filesHashed << " files hashed\n"
                  << "  similarity hash          " << std::setw(9) << r.fingerprintMs << " ms   "
                  << r.filesFingerprinted << " files read, " << r.cacheHits << " reused from cache\n"
                  << "  near (BK-tree + union)   " << std::setw(9) << r.groupMs << " ms   "
                  << r.nearPairs << " similar pairs\n"
                  << "  total                    " << std::setw(9) << r.totalMs() << " ms\n";
        if (!options.cacheFile.empty()){
            std::cout << "\nCUCKOO FILTER\n"
                      << "  seen before, hash reused " << std::setw(9) << r.cacheHits << " files\n"
                      << "  definitely new           " << std::setw(9) << r.definitelyNew << " files\n"
                      << "  false positives          " << std::setw(9) << r.falsePositives << " files\n";
        }
    }
    catch (const std::exception& e){
        std::cerr << "dupfinder: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
