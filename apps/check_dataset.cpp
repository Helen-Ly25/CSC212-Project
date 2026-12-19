// Runs our finder on a dataset and explains every difference from its answer key.
//
//   check_dataset <dataset> [--t BITS]
//
// <dataset> is a folder made by make_dataset (files/ and answer_key.csv).
// The answer key's groups are what make_dataset put there on purpose. A found
// group that differs is one of:
//   split        a key group came out as two or more found groups
//   partly found some files of a key group were not grouped at all
//   missed       no file of a key group was grouped
//   extra        a found group joins files from different key groups
//                (for real text, these can be genuinely similar files)

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "pipeline.h"

namespace fs = std::filesystem;

namespace {
    struct KeyRow{
        std::string group, kind;
    };

    std::string name(const PipelineResult& r, int id){
        return r.files[id].path.filename().string();
    }

    // Compares the found groups of one kind with the answer key's groups of that kind.
    // Returns the number of problems.
    int compare(const std::string& title, const std::vector<std::vector<int>>& found,
                const std::map<std::string, std::vector<int>>& expected,
                const std::map<int, KeyRow>& key, const PipelineResult& r){
        std::cout << "\n" << title << ": answer key " << expected.size() << " groups, found "
                  << found.size() << " groups\n";
        std::map<int, int> foundGroupOf;            // file id -> index into found
        for (std::size_t i = 0; i < found.size(); ++i)
            for (int id : found[i]) foundGroupOf[id] = static_cast<int>(i);

        int problems = 0;
        std::set<int> explained;                     // found groups that match a key group
        for (const auto& [group, members] : expected){
            std::set<int> pieces;
            std::vector<int> notGrouped;
            for (int id : members){
                const auto it = foundGroupOf.find(id);
                if (it == foundGroupOf.end()) notGrouped.push_back(id);
                else pieces.insert(it->second);
            }
            if (pieces.size() == 1 && notGrouped.empty()){
                explained.insert(*pieces.begin());
                continue;
            }
            ++problems;
            std::cout << "  key group " << group << " (" << members.size() << " files): ";
            if (pieces.empty()) std::cout << "missed";
            else if (pieces.size() > 1) std::cout << "split into " << pieces.size() << " found groups";
            else std::cout << "partly found";
            if (!notGrouped.empty()){
                std::cout << "; not grouped:";
                for (int id : notGrouped) std::cout << " " << name(r, id) << " (" << key.at(id).kind << ")";
            }
            std::cout << "\n";
            for (int p : pieces) explained.insert(p);
        }

        for (std::size_t i = 0; i < found.size(); ++i){
            std::set<std::string> groups;
            for (int id : found[i]) groups.insert(key.at(id).group);
            if (groups.size() == 1 && explained.count(static_cast<int>(i))) continue;
            ++problems;
            if (groups.size() == 1)
                std::cout << "  extra: found group " << i + 1 << " is not a group of this kind in the key"
                          << " (for exact: copies that came out byte-identical):\n";
            else
                std::cout << "  extra: found group " << i + 1 << " joins " << groups.size()
                          << " different key groups:\n";
            for (int id : found[i])
                std::cout << "    " << name(r, id) << "  (key group " << key.at(id).group << ", "
                          << key.at(id).kind << ")\n";
        }
        if (problems == 0) std::cout << "  every group matches the answer key\n";
        return problems;
    }
}

int main(int argc, char** argv){
    std::string dataset;
    PipelineOptions options;
    for (int i = 1; i < argc; ++i){
        const std::string a = argv[i];
        if (a == "--t" && i + 1 < argc) options.threshold = std::atoi(argv[++i]);
        else dataset = a;
    }
    if (dataset.empty()){
        std::cerr << "Usage: check_dataset <dataset> [--t BITS]\n";
        return 2;
    }
    try{
        const PipelineResult r = findDuplicates((fs::path(dataset) / "files").string(), options);

        std::map<std::string, int> idOf;
        for (std::size_t i = 0; i < r.files.size(); ++i) idOf[r.files[i].path.filename().string()] = static_cast<int>(i);

        std::map<int, KeyRow> key;
        std::map<std::string, std::set<std::string>> kindsIn;   // group -> kinds present
        std::ifstream in(fs::path(dataset) / "answer_key.csv");
        if (!in) throw std::runtime_error("cannot open answer_key.csv in " + dataset);
        std::string line;
        std::getline(in, line);
        while (std::getline(in, line)){
            const std::size_t a = line.find(','), b = line.find(',', a + 1), c = line.find(',', b + 1);
            const std::string file = line.substr(0, a);
            const auto it = idOf.find(file);
            if (it == idOf.end()){
                std::cout << "Note: " << file << " is in the answer key but was not scanned\n";
                continue;
            }
            KeyRow row{line.substr(a + 1, b - a - 1), line.substr(b + 1, c - b - 1)};
            key[it->second] = row;
            kindsIn[row.group].insert(row.kind);
        }
        for (std::size_t i = 0; i < r.files.size(); ++i){
            if (!key.count(static_cast<int>(i))){
                std::cout << "Note: " << name(r, static_cast<int>(i)) << " is not in the answer key\n";
                key[static_cast<int>(i)] = {"?" + std::to_string(i), "unknown"};
            }
        }

        // Exact groups in the key: an original with its exact copies.
        // Near groups: an original with its near copies.
        std::map<std::string, std::vector<int>> exactKey, nearKey;
        for (const auto& [id, row] : key){
            if (kindsIn[row.group].count("exact") && row.kind != "near") exactKey[row.group].push_back(id);
            if (kindsIn[row.group].count("near") && row.kind != "exact") nearKey[row.group].push_back(id);
        }

        std::cout << r.files.size() << " files, threshold t = " << options.threshold << "\n";
        int problems = compare("EXACT", r.exactGroups, exactKey, key, r);
        problems += compare("NEAR", r.nearGroups, nearKey, key, r);
        std::cout << "\n" << (problems == 0 ? "Everything matches the answer key." :
                                std::to_string(problems) + " differences, listed above.") << "\n";
        return problems == 0 ? 0 : 1;
    }
    catch (const std::exception& e){
        std::cerr << "check_dataset: " << e.what() << "\n";
        return 1;
    }
}
