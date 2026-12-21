#include "simhash.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {
    // FNV-1a over one word.
    std::uint64_t hashWord(const std::string& w){
        std::uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : w){
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }

    // Spreads the bits out. SimHash needs each of the 64 bits to behave like
    // a coin flip, which plain FNV does not give for short words.
    std::uint64_t mix(std::uint64_t x){
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ULL;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebULL;
        x ^= x >> 31;
        return x;
    }
}

std::vector<std::uint64_t> shingles(const std::string& text){
    std::vector<std::uint64_t> words;
    std::string word;
    for (unsigned char c : text){
        if (std::isalnum(c)){
            word += static_cast<char>(std::tolower(c));
        }
        else if (!word.empty()){
            words.push_back(hashWord(word));
            word.clear();
        }
    }
    if (!word.empty()){
        words.push_back(hashWord(word));
    }

    std::vector<std::uint64_t> result;
    if (words.empty()){
        return result;
    }
    const std::size_t k = std::min<std::size_t>(shingleWords, words.size());
    for (std::size_t i = 0; i + k <= words.size(); ++i){
        std::uint64_t h = 0;
        for (std::size_t j = 0; j < k; ++j){
            h = mix(h + words[i + j]);      // order matters: "a b" != "b a"
        }
        result.push_back(h);
    }
    return result;
}

std::uint64_t simHash(const std::vector<std::uint64_t>& shingleHashes, detail_trace::Signature* trace){
    int votes[64] = {0};
    for (std::uint64_t h : shingleHashes){
        for (int bit = 0; bit < 64; ++bit){
            votes[bit] += ((h >> bit) & 1) ? 1 : -1;
        }
    }
    std::uint64_t fp = 0;
    for (int bit = 0; bit < 64; ++bit){
        if (trace) trace->votes[bit] = votes[bit];
        if (votes[bit] > 0){
            fp |= std::uint64_t{1} << bit;
        }
    }
    return fp;
}

std::string readFile(const std::string& path){
    std::ifstream in(path, std::ios::binary);
    if (!in){
        throw std::runtime_error("cannot open " + path);
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
