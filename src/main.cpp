// Usage: dupfinder <folder>
// Finds exact duplicate files with the two hash maps and with the brute force
// baseline, prints the groups, and checks that both methods agree.
#include <chrono>
#include <iostream>

#include "dupfinder/brute_force.hpp"
#include "dupfinder/duplicate_finder.hpp"
#include "dupfinder/file_utils.hpp"

namespace {
    double msSince(std::chrono::steady_clock::time_point start) {
        auto d = std::chrono::steady_clock::now() - start;
        return std::chrono::duration<double, std::milli>(d).count();
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <folder>\n";
        return 1;
    }

    std::vector<std::string> files = listFiles(argv[1]);
    std::cout << "Scanned " << files.size() << " files\n\n";

    // Hash maps
    auto t0 = std::chrono::steady_clock::now();
    DuplicateFinder finder(files);
    finder.build();
    auto hashGroups = finder.duplicateGroups();
    double hashMs = msSince(t0);

    std::cout << "Hash maps: " << finder.sizeMap().size() << " distinct sizes, "
              << finder.hashMap().size() << " distinct hashes, "
              << finder.filesHashed() << " files hashed, " << hashMs << " ms\n";
    std::cout << "  memory: " << finder.sizeMap().memoryBytes() +
                                     finder.hashMap().memoryBytes()
              << " bytes\n";

    // Brute force baseline
    t0 = std::chrono::steady_clock::now();
    std::size_t comparisons = 0;
    auto bruteGroups = bruteForceDuplicates(files, &comparisons);
    double bruteMs = msSince(t0);
    std::cout << "Brute force: " << comparisons << " pair comparisons, "
              << bruteMs << " ms\n\n";

    normalizeGroups(hashGroups);
    normalizeGroups(bruteGroups);

    std::cout << hashGroups.size() << " duplicate groups:\n";
    for (const auto& g : hashGroups) {
        std::cout << "  -";
        for (int id : g) std::cout << ' ' << files[id];
        std::cout << '\n';
    }

    bool agree = hashGroups == bruteGroups;
    std::cout << "\nBoth methods agree: " << (agree ? "yes" : "NO") << '\n';
    return agree ? 0 : 2;
}
