#ifndef FILE_SCANNER_H
#define FILE_SCANNER_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct FileRecord{
    int id;     // the file's index within the vector returned by scanDirectory()
    std::filesystem::path path;
    std::uintmax_t size;
    std::int64_t modifiedTime;
    std::string extension;
};

struct ScanOptions{
    bool skipEmpty = true;  // skip zero-byte files
    std::vector<std::string> extensions;    // if not empty, only keeps files with these extensions (e.g. {".txt", ".pdf"})
};

struct ScanStats{
    std::size_t filesKept = 0;
    std::size_t skippedSymlinks = 0;
    std::size_t skippedEmpty = 0;
    std::size_t skippedExtension = 0;
    std::size_t skippedOther = 0;
    std::size_t errors = 0;             // files that couldn't be read
};

// test if properly identifies empty files, extensions that are not .txt or .pdf

std::vector<FileRecord> scanDirectory(const std::filesystem::path& root,
    const ScanOptions & options = {}, ScanStats* stats = nullptr);

#endif