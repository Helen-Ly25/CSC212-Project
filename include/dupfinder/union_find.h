#ifndef UNION_FIND_H
#define UNION_FIND_H

#include "analysis_trace.hpp"
#include <cstddef>
#include <vector>

// "The Union-Find Disjoint Sets (UFDS) data structure is used to model a
// collection of disjoint sets, which is able to efficiently (i.e., in
// nearly constant time) determine which set an item belongs to, test if
// two items belong to the same set, and union two disjoint sets into
// one when needed. It can be used to find Connected Components (CCs) in
// an undirected graph, and can hence be used as part of Kruskal's
// algorithm for the Minimum Spanning Tree (MST) problem"
//      - https://visualgo.net/en/ufds?slide=1

class UnionFind{
    public:
        explicit UnionFind(std::size_t n);
        int find(int x);                                    // Returns root of set containing x
        bool unite(int a, int b, detail_trace::Trace* trace = nullptr, bool exact = false);                           // True if merge happened, false if already together
        bool connected(int a, int b);                       // True if a and b are of the same set
        std::size_t size() const {return parent.size(); }   // # of elements tracked
        std::size_t numSets() const {return numofSets;}     // # of disjoint sets currently present
        std::size_t setSize(int x);                         // Size of set containing x

        // returns every set with AT LEAST minSize members; 2 -> duplicate groups
        std::vector<std::vector<int>> groups(std::size_t minSize=2);
        std::size_t memoryBytes() const;

    private:
        void checkIndex(int x) const;

        std::vector<int> parent;
        std::vector<int> rank;
        std::vector<std::size_t> sizeofSets;
        std::size_t numofSets;
};

#endif