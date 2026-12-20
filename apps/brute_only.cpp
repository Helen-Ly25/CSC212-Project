// Runs only the brute-force baseline on one dataset and reports its own stats.
//
//   brute_only <dataset> [results_dir]
//
// <dataset> is a folder made by make_dataset (files/ and answer_key.csv).
// The groups found are checked against the answer key, not against our model.
// With results_dir, one row is added to results_dir/exact.csv in the same
// format the benchmark writes, so it can sit beside the other methods' rows.

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "dupfinder/brute_force.hpp"
#include "dupfinder/file_utils.hpp"
#include "file_scanner.h"

namespace fs = std::filesystem;

int main(int argc, char** argv){
    if (argc < 2 || argc > 3){
        std::cerr << "Usage: brute_only <dataset> [results_dir]\n";
        return 2;
    }
    try{
        const fs::path dataset = argv[1];

        // Same files, in the same order, as the benchmark uses.
        std::vector<std::string> paths;
        for (const FileRecord& f : scanDirectory(dataset / "files")){
            paths.push_back(f.path.string());
        }
        const std::size_t n = paths.size();
        const double pairs = 0.5 * static_cast<double>(n) * static_cast<double>(n - 1);
        std::cout << n << " files: comparing " << static_cast<std::size_t>(pairs)
                  << " pairs byte by byte. This can take a while." << std::endl;

        std::size_t comparisons = 0;
        const auto start = std::chrono::steady_clock::now();
        std::vector<std::vector<int>> groups = bruteForceDuplicates(paths, &comparisons);
        const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;
        const double ms = elapsed.count();

        // Exact groups from the answer key: each original with its exact copies.
        std::map<std::string, int> idOf;
        for (std::size_t i = 0; i < n; ++i){
            idOf[fs::path(paths[i]).filename().string()] = static_cast<int>(i);
        }
        std::map<std::string, std::vector<int>> byGroup;
        std::map<std::string, bool> hasExact;
        std::ifstream key(dataset / "answer_key.csv");
        std::string line;
        std::getline(key, line);
        while (std::getline(key, line)){
            const std::size_t a = line.find(','), b = line.find(',', a + 1), c = line.find(',', b + 1);
            const std::string file = line.substr(0, a), group = line.substr(a + 1, b - a - 1);
            const std::string kind = line.substr(b + 1, c - b - 1);
            const auto it = idOf.find(file);
            if (it == idOf.end() || kind == "near") continue;
            byGroup[group].push_back(it->second);
            if (kind == "exact") hasExact[group] = true;
        }
        std::vector<std::vector<int>> expected;
        for (auto& g : byGroup){
            if (hasExact[g.first]) expected.push_back(g.second);
        }
        normalizeGroups(expected);

        std::size_t inGroups = 0;
        for (const auto& g : groups) inGroups += g.size();
        std::printf("Time:            %.1f ms (%.2f s)\n", ms, ms / 1000);
        std::printf("Comparisons:     %zu (n(n-1)/2 = %.0f)\n", comparisons, pairs);
        std::printf("Per comparison:  %.2f microseconds\n", comparisons ? 1000 * ms / static_cast<double>(comparisons) : 0.0);
        std::printf("Groups found:    %zu (%zu files)\n", groups.size(), inGroups);
        std::printf("Answer key:      %zu exact groups -> %s\n", expected.size(),
                    groups == expected ? "MATCHES" : "DOES NOT MATCH");

        if (argc == 3){
            const fs::path out = fs::path(argv[2]) / "exact.csv";
            fs::create_directories(argv[2]);
            const bool isNew = !fs::exists(out);
            std::ofstream csv(out, std::ios::app);
            if (isNew) csv << "files,method,ms,work_unit,work\n";
            csv << n << ",brute_force," << ms << ",file_comparisons," << comparisons << '\n';
            if (!csv) throw std::runtime_error("cannot write " + out.string());
            std::cout << "Added a row to " << out.string() << "\n";
        }
        return groups == expected ? 0 : 1;
    }
    catch (const std::exception& e){
        std::cerr << "brute_only: " << e.what() << "\n";
        return 1;
    }
}