#include "union_find.h"
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

UnionFind::UnionFind(std::size_t n) : parent(n), rank(n, 0), sizeofSets(n,1),
    numofSets(n) {
        // each element has its own root or "parent"
        for (std::size_t i = 0; i < n; ++i){
            parent[i] = static_cast<int>(i);
        }
}
// Space: three arrays of n entries is O(n), and that much is unavoidable
// (every file needs a parent). To save one array, drop rank and attach the
// smaller set under the larger one using sizeofSets ("union by size"); it
// gives the same near-constant time guarantee.

void UnionFind::checkIndex(int x) const{
    if (x < 0 || static_cast<std::size_t>(x) >= parent.size()){
        throw std::out_of_range("UnionFind: index " + std::to_string(x) + " out of range");
    }
}

int UnionFind::find(int x) {
    checkIndex(x);
    // Walk up to root
    int root = x;
    while (parent[root] != root){
        root = parent[root];
    }

    // point every node directly to the root
    // iterative to avoid overflowing the stack
    while (parent[x] != root) {
        int next = parent[x];
        parent[x] = root;
        x = next;
    }

    return root;
}

bool UnionFind::unite(int a, int b, detail_trace::Trace* trace, bool exact){
    int rootA = find(a);
    int rootB = find(b);

    const int left = rootA, right = rootB;
    auto record = [&](){
        if (!trace) return;
        auto& log = exact ? trace->exact : trace->near;
        if (log.size() < 16) log.push_back({a,b,left,right,rootA,sizeofSets[rootA],exact});
    };
    if (rootA == rootB){
        record();
        return false;       // same group, no need to unite
    }
    if (rank[rootA] < rank[rootB]) {
        std::swap(rootA, rootB);        // attach shorter tree to taller
                                        // tree
    }

    // After the swap, rootA is the taller tree's root. Hanging rootB under it
    // merges the two sets without making the combined tree any taller.
    parent[rootB] = rootA;
    sizeofSets[rootA] += sizeofSets[rootB];

    // height grows when two equally tall trees are joined
    if (rank[rootA] == rank[rootB]){
        ++rank[rootA];
    }

    --numofSets;
    record();
    return true;
}

bool UnionFind::connected(int a, int b){
    return find(a) == find(b);
}


std::size_t UnionFind::setSize(int x){
    return sizeofSets[find(x)];
}

std::vector<std::vector<int>> UnionFind::groups(std::size_t minSize){
    // map each root to its index in the result
    std::unordered_map<int, std::size_t> rootToGroup;
    std::vector<std::vector<int>> result;

    for (std::size_t i = 0; i < parent.size(); ++i){
        int root = find(static_cast<int>(i));
        if (sizeofSets[root] < minSize){  // skips files with no match
            continue;
        }
        auto it = rootToGroup.find(root);
        if(it == rootToGroup.end()) {
            rootToGroup[root] = result.size();
            result.push_back({static_cast<int>(i)});
        }
        else{
            result[it->second].push_back(static_cast<int>(i));
        }
    }
    return result;

}

std::size_t UnionFind::memoryBytes() const {
    return sizeof(*this) + parent.capacity() * sizeof(int) +
        rank.capacity() * sizeof(int) + sizeofSets.capacity() * sizeof(std::size_t);
}