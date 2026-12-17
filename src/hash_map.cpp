// STAND-IN: written only from the header so the project builds.
// Replace with the version from the teammate who owns this file.
#include "dupfinder/hash_map.hpp"

namespace {
    const std::size_t startSlots = 16;      // always a power of two
}

HashMap::HashMap() : slots(startSlots, -1) {}

// File sizes are often close together, so the key's bits are mixed before
// taking the low ones. (This is the splitmix64 finalizer.)
std::size_t HashMap::slotFor(std::uint64_t key) const {
    key ^= key >> 30;
    key *= 0xbf58476d1ce4e5b9ULL;
    key ^= key >> 27;
    key *= 0x94d049bb133111ebULL;
    key ^= key >> 31;
    return static_cast<std::size_t>(key) & (slots.size() - 1);
}

int HashMap::findEntry(std::uint64_t key) const {
    for (int i = slots[slotFor(key)]; i != -1; i = items[i].next) {
        if (items[i].key == key) return i;
    }
    return -1;
}

void HashMap::insert(std::uint64_t key, int id) {
    int i = findEntry(key);
    if (i != -1) {
        items[i].ids.push_back(id);
        return;
    }
    if (items.size() >= slots.size()) grow();   // keep load factor <= 1

    std::size_t s = slotFor(key);
    items.push_back(Entry{key, {id}, slots[s]});
    slots[s] = static_cast<int>(items.size()) - 1;
}

const std::vector<int>* HashMap::find(std::uint64_t key) const {
    int i = findEntry(key);
    return i == -1 ? nullptr : &items[i].ids;
}

// Doubles the slots and relinks every entry. The entries do not move.
void HashMap::grow() {
    slots.assign(slots.size() * 2, -1);
    for (std::size_t i = 0; i < items.size(); ++i) {
        std::size_t s = slotFor(items[i].key);
        items[i].next = slots[s];
        slots[s] = static_cast<int>(i);
    }
}

std::size_t HashMap::size() const { return items.size(); }

const std::vector<HashMap::Entry>& HashMap::entries() const { return items; }

std::size_t HashMap::memoryBytes() const {
    std::size_t bytes = sizeof(*this) + slots.capacity() * sizeof(int) +
                        items.capacity() * sizeof(Entry);
    for (const Entry& e : items) bytes += e.ids.capacity() * sizeof(int);
    return bytes;
}
