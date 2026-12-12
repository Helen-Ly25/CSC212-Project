#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// Hash map from a 64-bit key to a list of file ids, using separate chaining.
// The project uses it twice:
//   file size    -> files with that size
//   content hash -> files with that content
class HashMap {
public:
    // One distinct key and every id inserted under it.
    struct Entry {
        std::uint64_t key;
        std::vector<int> ids;
        int next;   // index of the next entry in the same slot, or -1
    };

    HashMap();

    // Appends id to the list for key, creating the list if the key is new.
    // Cost O(1) on average.
    void insert(std::uint64_t key, int id);

    // The ids stored under key, or nullptr if the key is absent.
    // The pointer is only valid until the next insert. Cost O(1) on average.
    const std::vector<int>* find(std::uint64_t key) const;

    // Number of distinct keys.
    std::size_t size() const;

    // Every entry, in the order its key was first inserted.
    const std::vector<Entry>& entries() const;

    // Bytes held by the map, including the id lists.
    std::size_t memoryBytes() const;

private:
    std::size_t slotFor(std::uint64_t key) const;
    int findEntry(std::uint64_t key) const;   // index into items, or -1
    void grow();

    std::vector<int> slots;     // slots[s] = first entry in slot s, or -1
    std::vector<Entry> items;
};