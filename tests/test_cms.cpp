// Tests for the hash function and Count-Min Sketch (Bliss).
// Note: std::map is used here only as a simple "answer key" inside the test.
// The sketch itself uses no library containers.
#include <cassert>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include "../src/hash.h"
#include "../src/count_min_sketch.h"

// Reads the src_ip column (2nd field) from our CSV format.
static long loadSources(const std::string& file, std::map<std::string, unsigned int>& exact,
                        std::string*& keys) {
    std::ifstream in(file);
    std::string line;
    std::getline(in, line);  // header
    long n = 0;
    std::string* buffer = new std::string[200000];
    while (std::getline(in, line) && n < 200000) {
        size_t a = line.find(','), b = line.find(',', a + 1);
        if (a == std::string::npos || b == std::string::npos) continue;
        buffer[n] = line.substr(a + 1, b - a - 1);
        exact[buffer[n]]++;
        n++;
    }
    keys = buffer;
    return n;
}

// Average relative error over all distinct devices (same measure as the reference paper).
static double averageRelativeError(const CountMinSketch& cms,
                                   const std::map<std::string, unsigned int>& exact) {
    double total = 0;
    for (const auto& kv : exact) {
        total += (static_cast<double>(cmsEstimate(cms, kv.first)) - kv.second) / kv.second;
    }
    return total / exact.size();
}

int main() {
    // ---- Hash function ----
    assert(hashWithSeed("10.0.0.1", 7) == hashWithSeed("10.0.0.1", 7));   // same input, same output
    assert(hashWithSeed("10.0.0.1", 1) != hashWithSeed("10.0.0.1", 2));   // different seeds differ
    {   // spread: 10,000 keys into 100 buckets, each bucket should get roughly 100
        int buckets[100] = {0};
        for (int i = 0; i < 10000; i++)
            buckets[hashWithSeed("10.0." + std::to_string(i / 250) + "." + std::to_string(i % 250), 3) % 100]++;
        for (int b = 0; b < 100; b++) assert(buckets[b] > 50 && buckets[b] < 150);
    }

    // ---- Invalid settings ----
    { CountMinSketch c; assert(!cmsInit(c, 0, 4)); }     // zero memory
    { CountMinSketch c; assert(!cmsInit(c, 64, 0)); }    // zero rows
    { CountMinSketch c; assert(!cmsInit(c, -5, 4)); }    // negative memory

    // ---- Memory stays inside the budget ----
    { CountMinSketch c; assert(cmsInit(c, 64, 4)); assert(cmsMemoryBytes(c) <= 64 * 1024); cmsFree(c); }

    // ---- Small known example (large sketch, so no collisions: estimates are exact) ----
    {
        CountMinSketch c; cmsInit(c, 64, 4);
        for (int i = 0; i < 3; i++) cmsUpdate(c, "10.0.0.1");
        for (int i = 0; i < 2; i++) cmsUpdate(c, "10.0.0.2");
        assert(cmsEstimate(c, "10.0.0.1") == 3);
        assert(cmsEstimate(c, "10.0.0.2") == 2);
        assert(cmsEstimate(c, "10.0.0.9") == 0);   // never seen
        cmsClear(c);
        assert(cmsEstimate(c, "10.0.0.1") == 0);   // clear works
        cmsFree(c);
    }

    // ---- Larger input: never undercounts, and error shrinks as memory grows ----
    std::map<std::string, unsigned int> exact;
    std::string* keys = nullptr;
    long n = loadSources("tests/test_data/synthetic_large.csv", exact, keys);
    assert(n == 100000);

    std::cout << "Records: " << n << ", distinct devices: " << exact.size() << "\n";
    std::cout << std::left << std::setw(10) << "Memory" << std::setw(18) << "ARE standard"
              << "ARE conservative\n";
    long sizes[] = {1, 4, 16, 64};
    double previous = 1e18;
    for (long kb : sizes) {
        CountMinSketch standard, conservative;
        cmsInit(standard, kb, 4);
        cmsInit(conservative, kb, 4);
        for (long i = 0; i < n; i++) {
            cmsUpdate(standard, keys[i]);
            cmsUpdateConservative(conservative, keys[i]);
        }
        for (const auto& kv : exact) {
            assert(cmsEstimate(standard, kv.first) >= kv.second);       // never too low
            assert(cmsEstimate(conservative, kv.first) >= kv.second);   // never too low
            assert(cmsEstimate(conservative, kv.first) <= cmsEstimate(standard, kv.first));
        }
        double areStd = averageRelativeError(standard, exact);
        double areCon = averageRelativeError(conservative, exact);
        assert(areStd <= previous + 1e-12);   // more memory, error not worse
        previous = areStd;
        std::cout << std::setw(10) << (std::to_string(kb) + " KB") << std::setw(18)
                  << areStd << areCon << "\n";
        cmsFree(standard);
        cmsFree(conservative);
    }
    delete[] keys;

    std::cout << "All hash and Count-Min Sketch tests passed.\n";
    return 0;
}
