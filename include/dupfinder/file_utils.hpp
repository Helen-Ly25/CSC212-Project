#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Every regular file under root, searched recursively. Folders the program
// cannot open are skipped. The list is sorted so runs are repeatable.
std::vector<std::string> listFiles(const std::string& root);

// Size of the file in bytes.
std::uint64_t fileSize(const std::string& path);

// 64-bit FNV-1a hash of the file's whole contents.
// Cost O(file size).
std::uint64_t hashFile(const std::string& path);

// True if both files hold exactly the same bytes. Reads both files side by
// side and stops at the first byte that differs.
// Cost O(size of the smaller file) in the worst case.
bool sameContents(const std::string& a, const std::string& b);

// Sorts each group and then the list of groups, so two finders' answers can
// be compared with ==.
void normalizeGroups(std::vector<std::vector<int>>& groups);
