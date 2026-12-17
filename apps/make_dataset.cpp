// Builds a folder of .txt files with known duplicates, plus an answer key.
//
//   make_dataset <out_dir> <count> [seed] [--originals DIR]
//
// --originals takes the source texts from DIR (for example the Enron chunks).
// Without it, texts are made up from an invented vocabulary.
//
// Of all files, 10% are copies: 80% of those are exact, 20% are near copies.
// Half of the groups have 2 files, the rest have 3 to 5.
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

        const std::size_t copies = count / 10;
        const std::size_t nearCopies = copies / 5;
        const std::size_t exactCopies = copies - nearCopies;
        const std::size_t originals = count - copies;
        const std::vector<std::string> vocabulary = makeVocabulary(rng);

        std::vector<std::string> texts;
        if (originalsDir.empty()){
            while (texts.size() < originals) texts.push_back(joinText(makeText(vocabulary, rng)));
        }
        else{
            ScanOptions options;
            options.extensions = {".txt"};
            std::vector<FileRecord> files = scanDirectory(originalsDir, options);
            if (files.size() < originals){
                throw std::runtime_error("need " + std::to_string(originals) + " originals, found " +
                                         std::to_string(files.size()));
            }
            rng.shuffle(files);
            for (std::size_t i = 0; i < originals; ++i) texts.push_back(readFile(files[i].path.string()));
        }

        std::vector<Output> outputs;
        for (std::size_t g = 0; g < originals; ++g) outputs.push_back({texts[g], g, "original", "none", 0});

        std::size_t next = 0;               // next original without copies
        auto addCopies = [&](std::size_t remaining, bool near){
            bool small = true;              // alternate: 2 files, then 3 to 5
            while (remaining > 0){
                if (next >= originals) throw std::runtime_error("not enough usable originals");
                const std::size_t g = next++;
                if (near && shingles(texts[g]).empty()) continue;   // no words to edit
                const std::size_t extra = std::min(remaining, small ? 1 : rng.range(2, 4));
                small = !small;
                remaining -= extra;
                for (std::size_t c = 0; c < extra; ++c){
                    if (!near){
                        outputs.push_back({texts[g], g, "exact", "none", 0});
                        continue;
                    }
                    const std::size_t percents[] = {1, 2, 5, 10};
                    const std::size_t percent = percents[rng.below(4)];
                    const std::string before = joinText(splitText(texts[g]));
                    std::string after, type;
                    do{                     // an edit can cancel itself out; try again
                        Lines text = splitText(texts[g]);
                        type = edit(text, percent, vocabulary, rng);
                        after = joinText(text);
                    } while (after == before);
                    outputs.push_back({after, g, "near", type, percent});
                }
            }
        };
        addCopies(exactCopies, false);
        addCopies(nearCopies, true);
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
        std::cout << count << " files in " << out.string() << ": " << originals << " originals, "
                  << exactCopies << " exact copies, " << nearCopies << " near copies\n";
    }
    catch (const std::exception& e){
        std::cerr << "make_dataset: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
