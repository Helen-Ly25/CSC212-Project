#include "dupfinder/file_utils.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

std::vector<std::string> listFiles(const std::string& root) {
    std::vector<std::string> files;
    std::error_code ec;
    fs::recursive_directory_iterator it(
        root, fs::directory_options::skip_permission_denied, ec);
    for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it->is_regular_file(ec)) files.push_back(it->path().string());
    }
    std::sort(files.begin(), files.end());
    return files;
}

std::uint64_t fileSize(const std::string& path) {
    std::error_code ec;
    std::uintmax_t size = fs::file_size(path, ec);
    return ec ? 0 : static_cast<std::uint64_t>(size);
}

std::uint64_t hashFile(const std::string& path) {
    std::uint64_t h = 0xcbf29ce484222325ULL;   // FNV offset basis
    std::ifstream in(path, std::ios::binary);
    char buf[1 << 16];
    while (in) {
        in.read(buf, sizeof(buf));
        std::streamsize got = in.gcount();
        for (std::streamsize i = 0; i < got; ++i) {
            h ^= static_cast<unsigned char>(buf[i]);
            h *= 0x100000001b3ULL;                // FNV prime
        }
    }
    return h;
}

bool sameContents(const std::string& a, const std::string& b) {
    std::ifstream fa(a, std::ios::binary), fb(b, std::ios::binary);
    if (!fa || !fb) return false;

    char bufA[1 << 16], bufB[1 << 16];
    while (true) {
        fa.read(bufA, sizeof(bufA));
        fb.read(bufB, sizeof(bufB));
        std::streamsize gotA = fa.gcount(), gotB = fb.gcount();
        if (gotA != gotB) return false;            // one file ended first
        for (std::streamsize i = 0; i < gotA; ++i) {
            if (bufA[i] != bufB[i]) return false;  // byte by byte
        }
        if (gotA == 0) return true;                // both ended together
    }
}

void normalizeGroups(std::vector<std::vector<int>>& groups) {
    for (auto& g : groups) std::sort(g.begin(), g.end());
    std::sort(groups.begin(), groups.end());
}
