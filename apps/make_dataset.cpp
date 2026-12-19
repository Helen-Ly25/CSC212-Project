// Builds a folder of .txt files with known duplicates, plus an answer key.
//
//   make_dataset <out_dir> <count> [seed] [--originals DIR]
//
// --originals takes the source texts from DIR (for example the Enron chunks).
// Without it, texts are made up from an invented vocabulary.
//
// For 500, 1000, 2000, 4000, 8000, 16000 and 25000 files, the copies follow the team's table
// (datasetPlans below): how many originals get 2, 3, 4 or 5 copies, exact or
// near. Every other file is an original with no copies.
// For any other count: 8% of files are exact copies and 2% near copies, with
// 1 to 4 copies per original.
// A near copy has 1, 2, 5 or 10% of its words (or lines) edited.
//
// Output: <out_dir>/files/*.txt and <out_dir>/answer_key.csv

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "file_scanner.h"
#include "simhash.h"    // readFile

namespace fs = std::filesystem;
using Lines = std::vector<std::vector<std::string>>;   // lines of words

namespace {
    // std::mt19937_64 gives the same numbers on every compiler, but the std
    // distributions and std::shuffle do not, so ranges are done by hand.
    struct Rng{
        std::mt19937_64 engine;
        explicit Rng(std::uint64_t seed) : engine(seed) {}
        std::size_t below(std::size_t n) {return static_cast<std::size_t>(engine() % n);}
        std::size_t range(std::size_t lo, std::size_t hi) {return lo + below(hi - lo + 1);}
        template <typename T> void shuffle(std::vector<T>& v){
            for (std::size_t i = v.size(); i > 1; --i){
                std::swap(v[i - 1], v[below(i)]);
            }
        }
    };

    std::vector<std::string> makeVocabulary(Rng& rng){
        const std::string consonants = "bcdfghjklmnprstvwz", vowels = "aeiou";
        std::vector<std::string> words;
        for (int i = 0; i < 4000; ++i){
            std::string w;
            for (std::size_t s = rng.range(1, 4); s > 0; --s){
                w += consonants[rng.below(consonants.size())];
                w += vowels[rng.below(vowels.size())];
            }
            words.push_back(w);
        }
        return words;
    }

    // Squaring a uniform number favours low indexes, so some words are common
    // and most are rare, roughly as in real text.
    const std::string& pickWord(const std::vector<std::string>& vocabulary, Rng& rng){
        const double u = static_cast<double>(rng.below(1000000)) / 1000000.0;
        return vocabulary[static_cast<std::size_t>(u * u * static_cast<double>(vocabulary.size()))];
    }

    Lines makeText(const std::vector<std::string>& vocabulary, Rng& rng){
        Lines text(rng.range(10, 60));
        for (auto& line : text){
            for (std::size_t w = rng.range(6, 14); w > 0; --w){
                line.push_back(pickWord(vocabulary, rng));
            }
        }
        return text;
    }

    Lines splitText(const std::string& s){
        Lines text;
        std::istringstream in(s);
        std::string line, word;
        while (std::getline(in, line)){
            std::istringstream words(line);
            text.emplace_back();
            while (words >> word){
                text.back().push_back(word);
            }
        }
        return text;
    }

    std::string joinText(const Lines& text){
        std::string s;
        for (const auto& line : text){
            for (std::size_t i = 0; i < line.size(); ++i){
                if (i > 0) s += ' ';
                s += line[i];
            }
            s += '\n';
        }
        return s;
    }

    // Edits percent% of the words or lines (at least one). Returns the edit's name.
    std::string edit(Lines& text, std::size_t percent, const std::vector<std::string>& vocabulary, Rng& rng){
        std::vector<std::size_t> full;      // lines that have words on them
        std::size_t wordCount = 0;
        for (std::size_t i = 0; i < text.size(); ++i){
            if (!text[i].empty()) full.push_back(i);
            wordCount += text[i].size();
        }
        const std::size_t wordEdits = std::max<std::size_t>(1, wordCount * percent / 100);
        const std::size_t lineEdits = std::max<std::size_t>(1, full.size() * percent / 100);
        const std::size_t kind = full.size() < 4 ? 0 : rng.below(3);

        if (kind == 0){
            for (std::size_t e = 0; e < wordEdits; ++e){
                auto& line = text[full[rng.below(full.size())]];
                line[rng.below(line.size())] = pickWord(vocabulary, rng);
            }
            return "change_words";
        }
        if (kind == 1){
            for (std::size_t e = 0; e < lineEdits; ++e){
                std::swap(text[full[rng.below(full.size())]], text[full[rng.below(full.size())]]);
            }
            return "swap_lines";
        }
        for (std::size_t e = 0; e < lineEdits; ++e){
            auto& line = text[full[rng.below(full.size())]];
            if (rng.below(2) == 0){
                line.clear();
            }
            else{
                for (std::size_t w = rng.range(6, 14); w > 0; --w){
                    line.push_back(pickWord(vocabulary, rng));
                }
            }
        }
        return "insert_delete";
    }

    // How many originals get 2, 3, 4 and 5 copies ("Demo Datasets Organized").
    // Originals = files - copies.
    struct Plan{
        std::size_t files;
        std::size_t exact[4];
        std::size_t near[4];
    };
    const Plan datasetPlans[] = {
        // A: 450 originals, 36 exact copies (16 + 6 + 4 + 10), 14 near (2 + 3 + 4 + 5)
        {500,  {8, 2, 1, 2},    {1, 1, 1, 1}},
        // B: 900 originals, 70 exact copies (30 + 18 + 12 + 10), 30 near (8 + 9 + 8 + 5)
        {1000, {15, 6, 3, 2},   {4, 3, 2, 1}},
        // C: 1800 originals, 120 exact copies (40 + 45 + 20 + 15), 60 near (16 + 18 + 16 + 10)
        {2000, {20, 15, 5, 3},  {8, 6, 4, 2}},
        // D: 3600 originals, 280 exact copies (150 + 60 + 40 + 30), 120 near (32 + 36 + 32 + 20)
        {4000, {75, 20, 10, 6}, {16, 12, 8, 4}},
        // E, F: set D doubled and quadrupled. G: set D scaled by 6.25.
        // E: 7200 originals, 560 exact copies, 240 near
        {8000,  {150, 40, 20, 12},  {32, 24, 16, 8}},
        // F: 14400 originals, 1120 exact copies, 480 near
        {16000, {300, 80, 40, 24},  {64, 48, 32, 16}},
        // G: 22500 originals, 1750 exact copies (938 + 375 + 252 + 185), 750 near (200 + 225 + 200 + 125)
        {25000, {469, 125, 63, 37}, {100, 75, 50, 25}},
    };

    struct Group{
        std::size_t copies;     // files besides the original
        bool near;
    };

    // Copies for counts that are not in datasetPlans.
    void addGroups(std::vector<Group>& groups, std::size_t copies, bool near, Rng& rng){
        bool small = true;      // alternate: 1 copy, then 2 to 4
        while (copies > 0){
            const std::size_t n = std::min(copies, small ? std::size_t{1} : rng.range(2, 4));
            groups.push_back({n, near});
            copies -= n;
            small = !small;
        }
    }

    struct Output{
        std::string text;
        std::size_t group;
        std::string kind, editType;
        std::size_t percent;
    };
}

int main(int argc, char** argv){
    std::vector<std::string> args;
    std::string originalsDir;
    for (int i = 1; i < argc; ++i){
        if (std::string(argv[i]) == "--originals" && i + 1 < argc) originalsDir = argv[++i];
        else args.push_back(argv[i]);
    }
    const std::size_t count = args.size() >= 2 ? std::strtoull(args[1].c_str(), nullptr, 10) : 0;
    if (args.size() < 2 || args.size() > 3 || count < 20){
        std::cerr << "Usage: make_dataset <out_dir> <count, at least 20> [seed] [--originals DIR]\n";
        return 2;
    }
    try{
        const fs::path out = args[0];
        Rng rng(args.size() == 3 ? std::strtoull(args[2].c_str(), nullptr, 10) : 42);
        if (fs::exists(out) && !fs::is_empty(out)){
            throw std::runtime_error(out.string() + " already has files in it");
        }

        std::vector<Group> groups;
        const Plan* plan = nullptr;
        for (const Plan& p : datasetPlans){
            if (p.files == count) plan = &p;
        }
        if (plan){
            for (int k = 0; k < 4; ++k){
                for (std::size_t g = 0; g < plan->exact[k]; ++g) groups.push_back({k + 2u, false});   // 2 to 5 copies
            }
            for (int k = 0; k < 4; ++k){
                for (std::size_t g = 0; g < plan->near[k]; ++g) groups.push_back({k + 2u, true});
            }
        }
        else{
            addGroups(groups, count * 8 / 100, false, rng);
            addGroups(groups, count * 2 / 100, true, rng);
        }
        std::size_t exactCopies = 0, nearCopies = 0, exactGroups = 0, nearGroups = 0;
        for (const Group& g : groups){
            (g.near ? nearCopies : exactCopies) += g.copies;
            ++(g.near ? nearGroups : exactGroups);
        }
        if (exactCopies + nearCopies + groups.size() > count){
            throw std::runtime_error("the copies need more files than the dataset has");
        }
        // Every file that is not a copy is an original with its own text.
        const std::size_t needed = count - exactCopies - nearCopies;
        const std::vector<std::string> vocabulary = makeVocabulary(rng);

        std::vector<std::string> texts;
        if (originalsDir.empty()){
            while (texts.size() < needed) texts.push_back(joinText(makeText(vocabulary, rng)));
        }
        else{
            ScanOptions options;
            options.extensions = {".txt"};
            std::vector<FileRecord> files = scanDirectory(originalsDir, options);
            if (files.size() < needed){
                throw std::runtime_error("need " + std::to_string(needed) + " originals, found " +
                                         std::to_string(files.size()));
            }
            rng.shuffle(files);
            for (std::size_t i = 0; i < needed; ++i) texts.push_back(readFile(files[i].path.string()));
        }

        // Near groups need words to edit: move texts without any to the end,
        // where they are used for files in no group.
        std::stable_partition(texts.begin(), texts.end(),
                              [](const std::string& t){ return !shingles(t).empty(); });
        std::size_t withWords = 0;
        while (withWords < texts.size() && !shingles(texts[withWords]).empty()) ++withWords;
        if (withWords < nearGroups){
            throw std::runtime_error("not enough originals with words for the near groups");
        }

        // Near groups take texts first, so they always get one with words.
        std::stable_partition(groups.begin(), groups.end(), [](const Group& g){ return g.near; });
        std::vector<Output> outputs;
        const std::size_t percents[] = {1, 2, 5, 10};
        for (std::size_t g = 0; g < groups.size(); ++g){
            outputs.push_back({texts[g], g, "original", "none", 0});
            // Every near copy must differ from the original and from the other
            // copies. Two copies with the same edit would be byte-identical and
            // show up as an extra exact group that is not in the answer key.
            std::set<std::string> made{joinText(splitText(texts[g]))};
            for (std::size_t c = 0; c < groups[g].copies; ++c){
                if (!groups[g].near){
                    outputs.push_back({texts[g], g, "exact", "none", 0});
                    continue;
                }
                const std::size_t percent = percents[rng.below(4)];
                std::string after, type;
                int tries = 0;
                do{                     // an edit can cancel itself out or repeat one; try again
                    if (++tries > 1000){
                        throw std::runtime_error("cannot make enough different near copies of a short original");
                    }
                    Lines text = splitText(texts[g]);
                    type = edit(text, percent, vocabulary, rng);
                    after = joinText(text);
                } while (made.count(after));
                made.insert(after);
                outputs.push_back({after, g, "near", type, percent});
            }
        }
        for (std::size_t i = groups.size(); i < needed; ++i){
            outputs.push_back({texts[i], i, "original", "none", 0});
        }
        rng.shuffle(outputs);               // file names give nothing away

        fs::create_directories(out / "files");
        std::ofstream key(out / "answer_key.csv");
        key << "file,group_id,kind,edit_type,edit_strength\n";
        for (std::size_t i = 0; i < outputs.size(); ++i){
            std::ostringstream name;
            name << "file_" << std::setw(6) << std::setfill('0') << i << ".txt";
            std::ofstream f(out / "files" / name.str(), std::ios::binary);
            f << outputs[i].text;
            if (!f) throw std::runtime_error("cannot write " + name.str());
            key << name.str() << ',' << outputs[i].group << ',' << outputs[i].kind << ','
                << outputs[i].editType << ',' << outputs[i].percent << '\n';
        }
        std::cout << count << " files in " << out.string() << (plan ? " (team table)" : "") << "\n"
                  << "  originals:    " << needed << " (" << exactGroups << " with exact copies, "
                  << nearGroups << " with near copies)\n"
                  << "  exact copies: " << exactCopies << "\n"
                  << "  near copies:  " << nearCopies << "\n";
    }
    catch (const std::exception& e){
        std::cerr << "make_dataset: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
