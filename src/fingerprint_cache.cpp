#include "fingerprint_cache.h"

#include <algorithm>
#include <stdexcept>

#include "simhash.h"

// File layout, in 8-byte numbers: magic, shingleWords, number of entries, then
// one (key, fingerprint) pair per entry, sorted by key.
namespace {
    const std::uint64_t magic = 0x3145484341435544ULL;
    const std::size_t headerBytes = 3 * 8;

    bool readNumber(std::ifstream& in, std::uint64_t& x){
        return static_cast<bool>(in.read(reinterpret_cast<char*>(&x), sizeof x));
    }

    void writeNumber(std::ofstream& out, std::uint64_t x){
        out.write(reinterpret_cast<const char*>(&x), sizeof x);
    }

    // Number of saved entries, or 0 if this is not a complete cache file made
    // with the same shingle size.
    std::size_t readHeader(std::ifstream& in){
        std::uint64_t m = 0, words = 0, n = 0;
        if (!readNumber(in, m) || !readNumber(in, words) || !readNumber(in, n)){
            return 0;
        }
        in.seekg(0, std::ios::end);
        const std::uint64_t body = static_cast<std::uint64_t>(in.tellg()) - headerBytes;
        if (m != magic || words != static_cast<std::uint64_t>(shingleWords) ||
            body % 16 != 0 || body / 16 != n){
            return 0;
        }
        return static_cast<std::size_t>(n);
    }

    // cuckoo_filter.hpp says to size the table for about 95% load.
    std::size_t capacityFor(std::size_t n){
        return n + n / 19 + 1;
    }
}

FingerprintCache::FingerprintCache(const std::string& path)
    : path(path), in(path, std::ios::binary), savedCount(readHeader(in)),
      filter(capacityFor(savedCount)) {
    in.clear();
    in.seekg(headerBytes);
    std::uint64_t key, fp;
    for (std::size_t i = 0; i < savedCount && readNumber(in, key) && readNumber(in, fp); ++i){
        // If an insert ever failed, some file would look new and be read again:
        // slower, but the result would still be right.
        filter.insert(key);
    }
}

std::uint64_t FingerprintCache::keyFor(const FileRecord& file){
    const std::string s = file.path.string() + '\n' + std::to_string(file.size) + '\n' +
                          std::to_string(file.modifiedTime);
    std::uint64_t h = 14695981039346656037ULL;      // FNV-1a
    for (unsigned char c : s){
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

bool FingerprintCache::find(std::uint64_t key, std::uint64_t& fp, detail_trace::Probe* probe){
    if (!filter.contains(key, probe)){
        ++newCount;
        return false;
    }
    std::size_t low = 0, high = savedCount;
    while (low < high){
        const std::size_t middle = low + (high - low) / 2;
        std::uint64_t savedKey = 0, savedFp = 0;
        in.clear();
        in.seekg(static_cast<std::streamoff>(headerBytes + 16 * middle));
        if (!readNumber(in, savedKey) || !readNumber(in, savedFp)){
            break;
        }
        if (savedKey == key){
            fp = savedFp;
            return true;
        }
        if (savedKey < key) low = middle + 1;
        else high = middle;
    }
    ++falseCount;
    return false;
}

void FingerprintCache::add(std::uint64_t key, std::uint64_t fp){
    entries.push_back({key, fp});
}

void FingerprintCache::save(){
    in.close();
    std::sort(entries.begin(), entries.end());
    std::ofstream out(path, std::ios::binary);
    writeNumber(out, magic);
    writeNumber(out, static_cast<std::uint64_t>(shingleWords));
    writeNumber(out, entries.size());
    for (const auto& e : entries){
        writeNumber(out, e.first);
        writeNumber(out, e.second);
    }
    out.close();
    if (!out){
        throw std::runtime_error("cannot write cache file " + path);
    }
}
