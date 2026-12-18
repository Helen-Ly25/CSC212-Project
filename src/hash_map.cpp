#include "dupfinder/hash_map.hpp"

namespace {
    // Scrambles the key (the splitmix64 finalizer). Without this, file sizes
    // that share their low bits (e.g. multiples of 4096) would pile into the
    // same few slots.
    std::uint64_t mix(std::uint64_t x) {
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ULL;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebULL;
        x ^= x >> 31;
        return x;
    }
}

// The slot count is always a power of two, so & replaces the slower %.
HashMap::HashMap() : slots(16, -1) {}

std::size_t HashMap::slotFor(std::uint64_t key) const {
    return static_cast<std::size_t>(mix(key)) & (slots.size() - 1);
}

int HashMap::findEntry(std::uint64_t key) const {
    for (int i = slots[slotFor(key)]; i != -1; i = items[i].next) {
        if (items[i].key == key) return i;
    }
    return -1;
}

void HashMap::insert(std::uint64_t key, int id) {
    int found = findEntry(key);
    if (found != -1) {
        items[found].ids.push_back(id);
        return;
    }

    // Keep the load factor at or below 0.75 so chains stay short.
    if ((items.size() + 1) * 4 > slots.size() * 3) grow();

    std::size_t s = slotFor(key);
    items.push_back(Entry{key, {id}, slots[s]});
    slots[s] = static_cast<int>(items.size()) - 1;
}

// Doubles the slot array and re-links every entry. Entries do not move.
// Cost O(n), but rare enough that insert stays O(1) amortized.
void HashMap::grow() {
    slots.assign(slots.size() * 2, -1);
    for (std::size_t i = 0; i < items.size(); ++i) {
        std::size_t s = slotFor(items[i].key);
        items[i].next = slots[s];
        slots[s] = static_cast<int>(i);
    }
}

const std::vector<int>* HashMap::find(std::uint64_t key) const {
    int found = findEntry(key);
    return found == -1 ? nullptr : &items[found].ids;
}

std::size_t HashMap::size() const {
    return items.size();
}

const std::vector<HashMap::Entry>& HashMap::entries() const {
    return items;
}

std::size_t HashMap::memoryBytes() const {
    std::size_t bytes = sizeof(*this) + slots.capacity() * sizeof(int) +
                        items.capacity() * sizeof(Entry);
    for (const Entry& e : items) bytes += e.ids.capacity() * sizeof(int);
    return bytes;
}