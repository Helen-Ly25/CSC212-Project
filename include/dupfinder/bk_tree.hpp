#pragma once
#include "analysis_trace.hpp"
#include <cstdint>
#include <vector>
#include <cstddef>

// How many bits differ between a and b.
// Kept outside the class: the tests and the linear-scan baseline you compare
// the tree against both need it too.
int hamming(uint64_t a, uint64_t b);

class BKTree {
private:
//Private data types 

    //Each node of the tree
    struct Node {
        uint64_t fp;                 // 64-bit fingerprint
        std::vector<uint32_t> ids;   // files that share this fingerprint
        int children[65];            // children[d] = index of the child at
                                     // distance d, or -1 if there is none
    };

    //Array which contains the nodes of the tree (nodes[0] is the root)
    std::vector<Node> nodes;        


    //Private functions 
    static Node makeNode(uint64_t fp, uint32_t id);

public:
    //Public functions

    // Adds a fingerprint. If that exact fingerprint is already in the tree,
    // the id is appended to the existing node instead of creating a new one.
    void insert(uint64_t fp, uint32_t id);

    // Every id whose fingerprint is within t bits of fp.
    std::vector<uint32_t> query(uint64_t fp, int t, detail_trace::Query* trace = nullptr) const;

    // Number of distinct fingerprints, not number of files.
    size_t size() const;
};