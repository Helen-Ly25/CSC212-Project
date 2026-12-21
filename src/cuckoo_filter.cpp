#include "dupfinder/cuckoo_filter.hpp"

uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

CuckooFilter::CuckooFilter(size_t capacity) {
    size_t want = capacity / SLOTS + 1;
    numBuckets = 1;
    while (numBuckets < want) numBuckets <<= 1;   // round up to a power of two
    mask     = numBuckets - 1;
    count    = 0;
    rngState = 0x243F6A8885A308D3ULL;
    table.assign(numBuckets * SLOTS, 0);
}

uint16_t CuckooFilter::fingerprint(uint64_t key) {
    // XOR with a constant first, so the fingerprint and the bucket index are
    // two independent derivations of the same key rather than the same number.
    uint16_t fp = (uint16_t)(mix(key ^ 0x5BF03635ULL) & ((1u << FP_BITS) - 1));
    return fp ? fp : 1;                          // 0 means "empty slot"
}

size_t CuckooFilter::index(uint64_t key) const {
    return (size_t)(mix(key) & mask);
}

size_t CuckooFilter::altIndex(size_t i, uint16_t fp) const {
    return (size_t)((i ^ mix(fp)) & mask);
}

uint64_t CuckooFilter::nextRandom() {
    rngState ^= rngState << 13;
    rngState ^= rngState >> 7;
    rngState ^= rngState << 17;
    return rngState;
}

bool CuckooFilter::putInBucket(size_t i, uint16_t fp) {
    for (int s = 0; s < SLOTS; s++) {
        if (table[i * SLOTS + s] == 0) {
            table[i * SLOTS + s] = fp;
            return true;
        }
    }
    return false;
}

bool CuckooFilter::bucketHas(size_t i, uint16_t fp) const {
    for (int s = 0; s < SLOTS; s++) {
        if (table[i * SLOTS + s] == fp) return true;
    }
    return false;
}

bool CuckooFilter::takeFromBucket(size_t i, uint16_t fp) {
    for (int s = 0; s < SLOTS; s++) {
        if (table[i * SLOTS + s] == fp) {
            table[i * SLOTS + s] = 0;
            return true;
        }
    }
    return false;
}

bool CuckooFilter::insert(uint64_t key) {
    uint16_t fp = fingerprint(key);
    size_t   i1 = index(key);
    size_t   i2 = altIndex(i1, fp);

    if (putInBucket(i1, fp) || putInBucket(i2, fp)) {   // a slot was free
        count++;
        return true;
    }

    // Both full. Evict somebody, take its place, and rehome the victim in its
    // own alternate bucket. Repeat until something fits.
    size_t i = (nextRandom() & 1) ? i1 : i2;
    for (int n = 0; n < MAX_KICKS; n++) {
        int slot = (int)(nextRandom() % SLOTS);

        uint16_t victim = table[i * SLOTS + slot];
        table[i * SLOTS + slot] = fp;      // ours goes in
        fp = victim;                       // the victim is now homeless
        i  = altIndex(i, fp);              // ...and this is its other bucket

        if (putInBucket(i, fp)) {
            count++;
            return true;
        }
    }
    return false;                          // table is full
}

bool CuckooFilter::contains(uint64_t key, detail_trace::Probe* probe) const {
    uint16_t fp = fingerprint(key);
    size_t   i1 = index(key);
    const bool positive = bucketHas(i1, fp) || bucketHas(altIndex(i1, fp), fp);
    if (probe) {
        static_assert(SLOTS == 4);
        probe->tag = fp;
        probe->a = i1;
        probe->b = altIndex(i1, fp);
        probe->positive = positive;
        for (int s = 0; s < SLOTS; ++s) {
            probe->first[s] = table[i1*SLOTS+s];
            probe->second[s] = table[probe->b*SLOTS+s];
        }
    }
    return positive;
}

bool CuckooFilter::erase(uint64_t key) {
    uint16_t fp = fingerprint(key);
    size_t   i1 = index(key);
    if (takeFromBucket(i1, fp) || takeFromBucket(altIndex(i1, fp), fp)) {
        count--;
        return true;
    }
    return false;
}

size_t CuckooFilter::size() const {
    return count;
}

double CuckooFilter::loadFactor() const {
    return (double)count / (double)(numBuckets * SLOTS);
}

size_t CuckooFilter::memoryBytes() const {
    return table.capacity() * sizeof(uint16_t);
}

double CuckooFilter::theoreticalFalsePositiveRate() {
    return 2.0 * (double)SLOTS / (double)(1u << FP_BITS);
}
