#include "count_min_sketch.h"
#include "hash.h"

// Column for a key in row r.
static int columnFor(const CountMinSketch& cms, const std::string& key, int r) {
    return static_cast<int>(hashWithSeed(key, cms.seeds[r]) % cms.width);
}

bool cmsInit(CountMinSketch& cms, long memoryKB, int depth) {
    if (memoryKB <= 0 || depth <= 0) return false;
    long totalCounters = memoryKB * 1024 / static_cast<long>(sizeof(unsigned int));
    long width = totalCounters / depth;
    if (width < 1) return false;

    cmsFree(cms);
    cms.depth = depth;
    cms.width = static_cast<int>(width);
    cms.table = new unsigned int[static_cast<size_t>(depth) * cms.width]();  // all zeros
    cms.seeds = new unsigned int[depth];
    for (int r = 0; r < depth; r++) {
        cms.seeds[r] = 0x9E3779B9u * static_cast<unsigned int>(r + 1);  // different seed per row
    }
    return true;
}

void cmsUpdate(CountMinSketch& cms, const std::string& key, unsigned int amount) {
    for (int r = 0; r < cms.depth; r++) {
        cms.table[r * cms.width + columnFor(cms, key, r)] += amount;
    }
}

void cmsUpdateConservative(CountMinSketch& cms, const std::string& key,
                           unsigned int amount) {
    unsigned int newValue = cmsEstimate(cms, key) + amount;
    for (int r = 0; r < cms.depth; r++) {
        unsigned int& counter = cms.table[r * cms.width + columnFor(cms, key, r)];
        if (counter < newValue) counter = newValue;   // raise only counters that are too low
    }
}

unsigned int cmsEstimate(const CountMinSketch& cms, const std::string& key) {
    unsigned int smallest = cms.table[columnFor(cms, key, 0)];
    for (int r = 1; r < cms.depth; r++) {
        unsigned int value = cms.table[r * cms.width + columnFor(cms, key, r)];
        if (value < smallest) smallest = value;
    }
    return smallest;
}

size_t cmsMemoryBytes(const CountMinSketch& cms) {
    return static_cast<size_t>(cms.depth) * cms.width * sizeof(unsigned int);
}

void cmsClear(CountMinSketch& cms) {
    size_t n = static_cast<size_t>(cms.depth) * cms.width;
    for (size_t i = 0; i < n; i++) cms.table[i] = 0;
}

void cmsFree(CountMinSketch& cms) {
    delete[] cms.table;
    delete[] cms.seeds;
    cms.table = nullptr;
    cms.seeds = nullptr;
    cms.depth = 0;
    cms.width = 0;
}
