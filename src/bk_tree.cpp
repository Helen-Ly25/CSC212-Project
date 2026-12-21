#include "dupfinder/bk_tree.hpp"

// Calls "__builtin_popcountll" that counts how many bits differ between "a" and "b"
//Cost O(1)
int hamming(uint64_t a, uint64_t b) {
    return __builtin_popcountll(a ^ b);
}

// Builds a new node with no children.
// Cost O(1)
BKTree::Node BKTree::makeNode(uint64_t fp, uint32_t id) {
    Node n;
    n.fp = fp;
    n.ids.push_back(id);
    for (int i = 0; i <= 64; i++) n.children[i] = -1;
    return n;
}


//Insert a new node into the bk-tree data structure 
//Cost O(1)
void BKTree::insert(uint64_t fp, uint32_t id) {
    if (nodes.empty()) {
        nodes.push_back(makeNode(fp, id));
        return;
    }

    int cur = 0;
    while (true) {
        int d = hamming(fp, nodes[cur].fp);

        if (d == 0) {                          // same fingerprint
            nodes[cur].ids.push_back(id);
            return;
        }
        if (nodes[cur].children[d] == -1) {    // free slot: hang it here
            int idx = (int)nodes.size();
            nodes.push_back(makeNode(fp, id));
            nodes[cur].children[d] = idx;
            return;
        }
        cur = nodes[cur].children[d];          // taken: walk down that branch
    }
}


std::vector<uint32_t> BKTree::query(uint64_t fp, int t, detail_trace::Query* trace) const {
    std::vector<uint32_t> result;
    if (nodes.empty()) return result;

    std::vector<int> pending;
    pending.push_back(0);                      // Start at the root

    while (!pending.empty()) {
        int cur = pending.back();
        pending.pop_back();

        int d = hamming(fp, nodes[cur].fp);

        if (trace) {
            ++trace->count;
            // Keep the first visits and, if later, the first successful visit.
            if (trace->steps.size() < 18 || (!trace->matched && d <= t)) {
                detail_trace::Visit visit{trace->count,cur,static_cast<int>(nodes[cur].ids.front()),d,{}};
                for (int e=0; e<=64; ++e) {
                    const int child = nodes[cur].children[e];
                    if (child != -1) visit.children.push_back({e,child});
                }
                trace->steps.push_back(std::move(visit));
            }
            if (d <= t) trace->matched = true;
        }
        if (d <= t) {
            for (uint32_t id : nodes[cur].ids) result.push_back(id);
        }

        // Only follow children whose distance falls in [d-t, d+t]. The rest
        // cannot hold anything within t: that is the triangle inequality.
        for (int e = d - t; e <= d + t; e++) {
            if (e < 0 || e > 64) continue;
            if (nodes[cur].children[e] != -1) pending.push_back(nodes[cur].children[e]);
        }
    }
    return result;
}

size_t BKTree::size() const {
    return nodes.size();
}