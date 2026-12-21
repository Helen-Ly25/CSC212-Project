// Build against the DUPLEX C++ demo sources (instructions in README.md).
#include "dupfinder/pipeline.h"
#include "dupfinder/bk_tree.hpp"
#include "dupfinder/brute_force.hpp"
#include "dupfinder/file_utils.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <vector>
namespace fs = std::filesystem;
using namespace std;
using Clock = chrono::steady_clock;
using Groups = vector<vector<int>>;
void verify(bool ok, const string& msg) {
    if(!ok) throw runtime_error(msg);
}
vector<int> groupIds(size_t n, const Groups& gs) {
    vector<int> result(n,-1);
    for(auto& g:gs) for(auto id:g) result.at(id)=g.front();
    return result;
}
int main(int argc,char** argv) {
    verify(argc==3,"Specify the input directory and a fresh result directory.");
    fs::path dir=fs::absolute(argv[1]), out=argv[2];
    verify(fs::is_directory(dir) && fs::create_directory(out),"Need an input directory and new output directory.");
    PipelineOptions o; o.includeEvidence=true;
    o.threshold=5;
    o.cacheFile=(out/"simulation.cache").string();
    auto a=findDuplicates(dir.string(),o);
    auto b=findDuplicates(dir.string(),o);
    auto n=a.files.size();
    verify(n && n==b.files.size() && !a.scan.errors && !b.scan.errors && !a.unreadable && !b.unreadable,"Read failure");
    for(auto p:{&a,&b}){
        normalizeGroups(p->exactGroups); normalizeGroups(p->nearGroups);
    }
    verify(a.simHashes==b.simHashes && a.hasSimHash==b.hasSimHash && a.exactGroups==b.exactGroups &&
           a.nearGroups==b.nearGroups && a.nearPairs==b.nearPairs,"Cold and warm results differ");
    vector<string> paths, names;
    vector<uint32_t> reps;
    auto ex=groupIds(n,a.exactGroups), ne=groupIds(n,a.nearGroups);
    ofstream files(out/"files.csv");
    files<<"file,simhash64,exact_leader,near_leader\n";
    for(size_t i=0;i<n;i++){
        verify(a.hasSimHash.at(i) && a.files[i].path==b.files[i].path,"Missing fingerprint or file");
        paths.push_back(a.files[i].path.string());
        names.push_back(a.files[i].path.filename().string());
        if(ex[i]==-1 || ex[i]==int(i)) reps.push_back(i);
        files<<names[i]<<","<<hex<<setfill('0')<<setw(16)<<a.simHashes[i]<<dec<<","
             <<(ex[i]<0?"":names[ex[i]])<<","<<(ne[i]<0?"":names[ne[i]])<<"\n";
    }
    ofstream results(out/"passes.csv");
    results<<"pass,files,exact_groups,near_groups,near_pairs,fnv_reads,simhash_reads,cache_hits,cuckoo_false_positives,scan_ms,exact_ms,simhash_stage_ms,group_ms,total_ms\n";
    for(auto p:{&a,&b}){
        results<<(p==&a?"cold":"warm")<<','<<n<<','<<p->exactGroups.size()<<','<<p->nearGroups.size()<<','<<p->nearPairs<<','
               <<p->filesHashed<<','<<p->filesFingerprinted<<','<<p->cacheHits<<','<<p->falsePositives<<fixed<<setprecision(3)<<','
               <<p->scanMs<<','<<p->exactMs<<','<<p->fingerprintMs<<','<<p->groupMs<<','<<p->totalMs()<<"\n";
    }
    ofstream pairs(out/"pairs.csv"), thresholds(out/"thresholds.csv");
    thresholds<<"t,representatives,all_pairs,bk_query_visits,matched_pairs,all_neighbor_lists_equal\n";
    pairs<<"file_1,file_2,distance_bits\n";
    for(int t:{3,5,8}){
        BKTree tree;
        size_t visits=0, total=0, matched=0;
        vector<uint32_t> earlier;
        for(auto id:reps){
            const auto fp=a.simHashes[id];
            detail_trace::Query tr;
            auto found=tree.query(fp,t,&tr);
            sort(found.begin(),found.end());
            visits+=tr.count;
            vector<uint32_t> brute;
            for(auto j:earlier){
                auto d=__builtin_popcountll(fp^a.simHashes[j]);
                ++total;
                if(d<=t){
                    brute.push_back(j);
                    if(t==8) pairs<<names[j]<<','<<names[id]<<','<<d<<"\n";
                }
            }
            verify(found==brute,"BK-tree result differs from exhaustive Hamming search");
            matched+=found.size();
            tree.insert(fp,id);
            earlier.push_back(id);
        }
        if(t==5) verify(matched==a.nearPairs,"Pipeline pair count differs");
        thresholds<<t<<','<<reps.size()<<','<<total<<','<<visits<<','<<matched<<",yes\n";
    }
    cout<<dir.filename()<<"  "<<n<<" files, "<<a.exactGroups.size()<<" exact groups, "<<a.nearGroups.size()
        <<" near groups, "<<a.nearPairs<<" pairs, "<<b.cacheHits<<" warm hits. Running byte baseline."<<endl;
    size_t comparisons=0;
    auto t0=Clock::now();
    auto baseline=bruteForceDuplicates(paths,&comparisons);
    double ms=chrono::duration<double,milli>(Clock::now()-t0).count();
    normalizeGroups(baseline);
    verify(baseline==a.exactGroups && comparisons==n*(n-1)/2,"Exact groups differ from byte baseline");
    ofstream bl(out/"baseline.csv");
    bl<<"comparisons,exact_groups_equal,elapsed_ms\n"<<comparisons<<",yes,"<<fixed<<setprecision(3)<<ms<<"\n";
    fs::remove(o.cacheFile);
    cout<<"Verified "<<comparisons<<" file pairs in "<<ms<<" ms"<<endl;
}
