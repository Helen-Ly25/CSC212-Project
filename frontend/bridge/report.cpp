// The web adapter shares the CLI pipeline. Only relative paths and metadata leave the engine.
#include "pipeline.h"
#include "dupfinder/brute_force.hpp"
#include "dupfinder/file_utils.hpp"
#include <chrono>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
using namespace std;
namespace fs = std::filesystem;

void quote(const string& s) {
    cout << '"';
    for (unsigned char c: s) {
        if (c == '"' || c == '\\') cout << '\\' << c;
        else if (c < 32) cout << "\\u00" << hex << setw(2) << setfill('0') << int(c) << dec;
        else cout << c;
    }
    cout << '"';
}
template<class T,class F> void arrayJson(const T& range,F emit){
    cout << '[';
    bool first = true;
    for (const auto& v : range) {
        if (!first) cout << ',';
        first = false;
        emit(v);
    }
    cout << ']';
}
template<class Range> void numbers(const Range& v){
    arrayJson(v,[](auto n){ cout << n; });
}
void emitTrace(const detail_trace::Trace& tr){
    cout << R"(,"trace":{"candidates":)";
    arrayJson(tr.candidates,[](const auto& x){
        cout << R"({"hash":")" << hex << setw(16) << setfill('0') << x.hash << dec;
        cout << R"(","sameSize":)"; numbers(x.sameSize);
        cout << R"(,"sameHash":)"; numbers(x.sameHash);
        cout << R"(,"confirmed":)"; numbers(x.confirmed);
        cout << '}';
    });
    cout << R"(,"probes":)";
    arrayJson(tr.probes,[](const auto& x){
        cout << R"({"id":)" << x.id << R"(,"tag":)" << x.tag
             << R"(,"a":)" << x.a << R"(,"b":)" << x.b
             << R"(,"positive":)" << boolalpha << x.positive << R"(,"reused":)" << x.reused;
        cout << R"(,"first":)"; numbers(x.first);
        cout << R"(,"second":)"; numbers(x.second);
        cout << '}';
    });
    cout << R"(,"signatures":)";
    arrayJson(tr.signatures,[](const auto& x){
        cout << R"({"id":)" << x.id << R"(,"shingles":)" << x.shingles << R"(,"votes":)";
        numbers(x.votes);
        cout << '}';
    });
    cout << R"(,"query":{"id":)" << tr.query.id << R"(,"count":)" << tr.query.count
         << R"(,"steps":)";
    arrayJson(tr.query.steps,[](const auto& x){
        cout << R"({"order":)" << x.order << R"(,"node":)" << x.node
             << R"(,"file":)" << x.file << R"(,"distance":)" << x.distance << R"(,"children":)";
        arrayJson(x.children,[](const auto& edge){ numbers(edge); });
        cout << '}';
    });
    cout << R"(},"merges":[)";
    bool first = true;
    for (const auto* list : {&tr.exact,&tr.near}){
        for (const auto& x : *list) {
            if (!first) cout << ',';
            first = false;
            cout << R"({"a":)" << x.a << R"(,"b":)" << x.b
                 << R"(,"left":)" << x.left << R"(,"right":)" << x.right
                 << R"(,"root":)" << x.root << R"(,"size":)" << x.size
                 << R"(,"exact":)" << boolalpha << x.exact << '}';
        }
    }
    cout << "]}";
}

int main(int argc, char** argv) try {
    if (argc != 5) return 2;
    const fs::path root = argv[1];
    PipelineOptions opts;
    opts.threshold = stoi(argv[2]);
    if (opts.threshold < 0 || opts.threshold > 64) return 2;
    opts.cacheFile = argv[3];
    opts.includeEvidence = true;
    auto r = findDuplicates(root.string(), opts);
    // The map and baseline may enumerate the same groups in different orders.
    normalizeGroups(r.exactGroups);
    cout << "{\"threshold\":" << opts.threshold << ",\"files\":";
    arrayJson(r.files,[&](const FileRecord& f){
        cout << '[';
        quote(f.path.lexically_relative(root).generic_u8string());
        cout << ',' << f.size << ',';
        if (r.hasSimHash[f.id])
            cout << '"' << hex << setw(16) << setfill('0') << r.simHashes[f.id] << dec << '"';
        else cout << "null";
        cout << ']';
    });
    auto group=[](const vector<int>& g){ arrayJson(g,[](int i){ cout << i; }); };
    cout << ",\"exact\":"; arrayJson(r.exactGroups,group);
    cout << ",\"near\":"; arrayJson(r.nearGroups,group);
    cout << ",\"times\":[" << r.scanMs << ',' << r.exactMs << ',' << r.fingerprintMs << ',' << r.groupMs << ']'
         << ",\"errors\":" << r.unreadable+r.scan.errors
         << ",\"ignored\":" << r.scan.skippedEmpty+r.scan.skippedExtension+r.scan.skippedOther+r.scan.skippedSymlinks
         << ",\"hashed\":" << r.filesHashed << ",\"read\":" << r.filesFingerprinted
         << ",\"hits\":" << r.cacheHits << ",\"fresh\":" << r.definitelyNew
         << ",\"falsePositives\":" << r.falsePositives << ",\"pairs\":" << r.nearPairs
         << ",\"cache\":" << (opts.cacheFile.empty()?"false":"true");
    emitTrace(r.trace);
    if (string(argv[4]) == "1" && r.files.size() <= 500) {
        vector<string> paths;
        for (auto& f : r.files) paths.push_back(f.path.string());
        size_t comparisons=0;
        auto start=chrono::steady_clock::now();
        auto baseline=bruteForceDuplicates(paths,&comparisons);
        double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
        normalizeGroups(baseline);
        cout << ",\"baseline\":{\"ms\":" << ms << ",\"comparisons\":" << comparisons
             << ",\"agrees\":" << (baseline==r.exactGroups?"true":"false") << '}';
    }
    cout << "}\n";
} catch (const exception& e) {
    cerr << e.what() << endl;
    return 1;
}
