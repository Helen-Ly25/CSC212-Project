#include "baselines.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <queue>

#include "dupfinder/bk_tree.hpp"
#include "dupfinder/cuckoo_filter.hpp"     // mix
#include "dupfinder/file_utils.hpp"

std::vector<std::vector<int>> twoPointerDuplicates(
    const std::vector<std::string>& files, std::size_t* comparisons){
    std::vector<std::uint64_t> sizes;
    for (const std::string& f : files){
        sizes.push_back(fileSize(f));
    }
    std::vector<int> order(files.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b){ return sizes[a] < sizes[b]; });

    std::vector<std::vector<int>> result;
    std::size_t count = 0;
    std::size_t left = 0;
    while (left < order.size()){
        std::size_t right = left;
        while (right < order.size() && sizes[order[right]] == sizes[order[left]]){
            ++right;
        }
        // order[left, right) all have the same size
        std::vector<std::vector<int>> groups;
        for (std::size_t i = left; i < right; ++i){
            bool placed = false;
            for (std::vector<int>& g : groups){
                ++count;
                if (sameContents(files[g[0]], files[order[i]])){
                    g.push_back(order[i]);
                    placed = true;
                    break;
                }
            }
            if (!placed){
                groups.push_back({order[i]});
            }
        }
        for (std::vector<int>& g : groups){
            if (g.size() >= 2){
                result.push_back(g);
            }
        }
        left = right;
    }
    if (comparisons){
        *comparisons = count;
    }
    normalizeGroups(result);
    return result;
}

std::vector<std::uint32_t> linearScan(const std::vector<std::uint64_t>& fingerprints,
                                      std::uint64_t fp, int t){
    std::vector<std::uint32_t> result;
    for (std::size_t i = 0; i < fingerprints.size(); ++i){
        if (hamming(fp, fingerprints[i]) <= t){
            result.push_back(static_cast<std::uint32_t>(i));
        }
    }
    return result;
}

double jaccard(const std::vector<std::uint64_t>& a, const std::vector<std::uint64_t>& b){
    std::size_t i = 0, j = 0, shared = 0;
    while (i < a.size() && j < b.size()){
        if (a[i] == b[j]){
            ++shared;
            ++i;
            ++j;
        }
        else if (a[i] < b[j]) ++i;
        else ++j;
    }
    const std::size_t all = a.size() + b.size() - shared;
    return all == 0 ? 0.0 : static_cast<double>(shared) / static_cast<double>(all);
}

std::vector<std::pair<int,int>> jaccardPairs(
    const std::vector<std::vector<std::uint64_t>>& shingleSets, double minSimilarity){
    std::vector<std::pair<int,int>> pairs;
    for (std::size_t i = 0; i < shingleSets.size(); ++i){
        for (std::size_t j = i + 1; j < shingleSets.size(); ++j){
            if (jaccard(shingleSets[i], shingleSets[j]) >= minSimilarity){
                pairs.push_back({static_cast<int>(i), static_cast<int>(j)});
            }
        }
    }
    return pairs;
}

// Standard sizing: bits = -n ln(p) / (ln 2)^2 and hashes = -log2(p).
BloomFilter::BloomFilter(std::size_t capacity, double falsePositiveRate)
    : hashes(static_cast<int>(std::lround(-std::log2(falsePositiveRate)))){
    const double bits = -static_cast<double>(capacity) * std::log(falsePositiveRate) /
                        (std::log(2.0) * std::log(2.0));
    words.assign(static_cast<std::size_t>(bits / 64) + 1, 0);
}

std::size_t BloomFilter::bitFor(std::uint64_t key, int hash) const{
    const std::uint64_t h = mix(key) + static_cast<std::uint64_t>(hash) * (mix(~key) | 1);
    return static_cast<std::size_t>(h % (words.size() * 64));
}

void BloomFilter::insert(std::uint64_t key){
    for (int i = 0; i < hashes; ++i){
        const std::size_t b = bitFor(key, i);
        words[b / 64] |= std::uint64_t{1} << (b % 64);
    }
}

bool BloomFilter::contains(std::uint64_t key) const{
    for (int i = 0; i < hashes; ++i){
        const std::size_t b = bitFor(key, i);
        if (!((words[b / 64] >> (b % 64)) & 1)){
            return false;
        }
    }
    return true;
}

void PairGraph::addPair(int a, int b){
    neighbours[a].push_back(b);
    neighbours[b].push_back(a);
}

std::vector<std::vector<int>> PairGraph::groups() const{
    std::vector<std::vector<int>> result;
    std::vector<bool> seen(neighbours.size(), false);
    for (std::size_t s = 0; s < neighbours.size(); ++s){
        if (seen[s] || neighbours[s].empty()){
            continue;
        }
        std::vector<int> group;
        std::queue<int> pending;
        pending.push(static_cast<int>(s));
        seen[s] = true;
        while (!pending.empty()){
            const int v = pending.front();
            pending.pop();
            group.push_back(v);
            for (int w : neighbours[v]){
                if (!seen[w]){
                    seen[w] = true;
                    pending.push(w);
                }
            }
        }
        result.push_back(group);
    }
    return result;
}

std::size_t PairGraph::memoryBytes() const{
    std::size_t bytes = sizeof(*this) + neighbours.capacity() * sizeof(std::vector<int>);
    for (const std::vector<int>& v : neighbours){
        bytes += v.capacity() * sizeof(int);
    }
    return bytes;
}
