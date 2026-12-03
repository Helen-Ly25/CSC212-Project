#include "file_scanner.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace fs = std::filesystem;

namespace {
    std::string toLower(std::string s){
        for (char& c : s){
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return s;
    }

    bool extensionAllowed(const std::string& ext, const std::vector<std::string>& allowed){
        if (allowed.empty()){
            return true;
        }
        return std::find(allowed.begin(), allowed.end(), ext) != allowed.end();
    }
}

std::vector<FileRecord> scanDirectory(const fs::path& root, const ScanOptions& options, ScanStats* stats){
    ScanStats local;
    ScanStats& st = stats ? *stats : local;
    st = ScanStats{};

    if (!fs::is_directory(root)){
        throw fs::filesystem_error("scanDirectory: not a directory ", root, std::make_error_code(std::errc::not_a_directory));
    }

    std::vector<FileRecord> records;
    std::error_code ec;

    fs::recursive_directory_iterator it(
        root, fs::directory_options::skip_permission_denied,ec);
    if (ec){
        throw fs::filesystem_error("scanDirectory: cannot open ", root, ec);
    }

    const fs::recursive_directory_iterator end;
    for (; it != end; it.increment(ec)){
        if (ec){
            ++st.errors;
            ec.clear();
            continue;
        }


        const fs::directory_entry& entry = *it;

        if (entry.is_symlink(ec)){
            ++st.skippedSymlinks;
            continue;
        }

        if (ec) {
            ++st.errors;
            ec.clear();
            continue;
        }

        if (entry.is_directory(ec)){
            continue;
        }

        if (ec){
            ++st.errors;
            ec.clear();
            continue;
        }

        if (!entry.is_regular_file(ec)){
            if (ec){
                ++st.errors;
                ec.clear();
            }
            else{
                ++st.skippedOther;
            }
            continue;
        }

        const std::string ext = toLower(entry.path().extension().string());
        if (!extensionAllowed(ext, options.extensions)){
            ++st.skippedExtension;
            continue;
        }

        const std::uintmax_t size = entry.file_size(ec);
        if (ec){
            ++st.errors;
            ec.clear();
            continue;
        }

        if (size == 0 && options.skipEmpty){
            ++st.skippedEmpty;
            continue;
        }

        const fs::file_time_type mtime = entry.last_write_time(ec);
        if (ec){
            ++st.errors;
            ec.clear();
            continue;
        }

        records.push_back(FileRecord{
            -1,
            entry.path(),
            size,
            static_cast<std::int64_t>(mtime.time_since_epoch().count()),
            ext});

    }

    std::sort(records.begin(), records.end(), [](const FileRecord& a, const FileRecord& b){
        return a.path < b.path; });

    for (std::size_t i = 0; i < records.size(); ++i){
        records[i].id = static_cast<int>(i);
    }

    st.filesKept = records.size();
    return records;
}