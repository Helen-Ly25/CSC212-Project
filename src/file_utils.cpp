// STAND-IN: written only from the header so the project builds.
// Replace with the version from the teammate who owns this file.
#include "dupfinder/file_utils.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>

#include "file_scanner.h"

namespace {
    std::ifstream openFile(const std::string& path) {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("cannot open " + path);
        return in;
    }
}

std::vector<std::string> listFiles(const std::string& root) {
    ScanOptions options;
    options.skipEmpty = false;
    std::vector<std::string> files;
    for (const FileRecord& r : scanDirectory(root, options)) files.push_back(r.path.string());
    return files;
}

std::uint64_t fileSize(const std::string& path) {
    return std::filesystem::file_size(path);
}

std::uint64_t hashFile(const std::string& path) {
    std::ifstream in = openFile(path);
    std::uint64_t h = 14695981039346656037ULL;
    char buf[65536];
    while (in.read(buf, sizeof buf), in.gcount() > 0) {
        for (std::streamsize i = 0; i < in.gcount(); ++i) {
            h ^= static_cast<unsigned char>(buf[i]);
            h *= 1099511628211ULL;
        }
    }
    return h;
}

bool sameContents(const std::string& a, const std::string& b) {
    std::ifstream fa = openFile(a), fb = openFile(b);
    char ba[4096], bb[4096];
    while (true) {
        fa.read(ba, sizeof ba);
        fb.read(bb, sizeof bb);
        if (fa.gcount() != fb.gcount()) return false;
        if (fa.gcount() == 0) return true;
        if (std::memcmp(ba, bb, static_cast<std::size_t>(fa.gcount())) != 0) return false;
    }
}

void normalizeGroups(std::vector<std::vector<int>>& groups) {
    for (auto& g : groups) std::sort(g.begin(), g.end());
    std::sort(groups.begin(), groups.end());
}
