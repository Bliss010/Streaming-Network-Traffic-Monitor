// Benchmark: exact counting vs. Count-Min Sketch (Bliss, Iteration 4).
//
// Same files, same task (count each source IP and report the top-k), same settings.
//   Approach A (exact):  every device stored with its exact count, top-k at the end.
//   Approach B (approx): Count-Min Sketch + fixed top-k candidate list.
//
// The exact side here is a reference counter (std::unordered_map). It is used to
// time the exact approach and as the answer key for accuracy. After merging, it is
// replaced by Tapuwa's hash table (see exactCount below).
//
// Build:  g++ -std=c++17 -O2 -Isrc -o benchmark tools/benchmark.cpp src/hash.cpp
//             src/count_min_sketch.cpp src/approx_topk.cpp
// Run:    ./benchmark            (writes results/benchmark_results.csv)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include "approx_topk.h"
#include "count_min_sketch.h"

using Clock = std::chrono::steady_clock;

static const int K = 10;            // top-k size
static const int DEPTH = 4;         // sketch rows
static const int RUNS = 5;          // repeated runs per measurement
static const long MIN_WORK = 1000000;  // each run processes at least this many records

// Source IP column (2nd field) of every valid line. File reading is done once,
// before timing, so the timings measure only the data structures.
static std::vector<std::string> loadSources(const std::string& file) {
    std::vector<std::string> keys;
    std::ifstream in(file);
    std::string line;
    std::getline(in, line);   // header
    while (std::getline(in, line)) {
        size_t a = line.find(','), b = line.find(',', a + 1);
        if (a == std::string::npos || b == std::string::npos) continue;
        keys.push_back(line.substr(a + 1, b - a - 1));
    }
    return keys;
}

// ---------------- Approach A: exact (reference counter until merge)
struct ExactResult { std::unordered_map<std::string, long> counts; std::vector<DeviceCount> top; size_t bytes = 0; };

static void exactCount(const std::vector<std::string>& keys, ExactResult& r) {
    r.counts.clear();
    for (const std::string& k : keys) r.counts[k]++;
    std::vector<DeviceCount> all;
    all.reserve(r.counts.size());
    for (const auto& kv : r.counts) all.push_back({kv.first, kv.second});
    size_t k = std::min<size_t>(K, all.size());
    std::partial_sort(all.begin(), all.begin() + k, all.end(), [](const DeviceCount& a, const DeviceCount& b) {
        return a.count != b.count ? a.count > b.count : a.ip < b.ip;
    });
    r.top.assign(all.begin(), all.begin() + k);
    // Memory estimate: bucket array + one node per device (key, count, next pointer) + key text.
    r.bytes = r.counts.bucket_count() * sizeof(void*);
    for (const auto& kv : r.counts) r.bytes += sizeof(std::string) + sizeof(long) + sizeof(void*) + kv.first.capacity();
}

// ---------------- Approach B: Count-Min Sketch + candidate list
static void approxCount(const std::vector<std::string>& keys, long memoryKB, bool conservative,
                        CountMinSketch& cms, ApproxTopK& top) {
    cmsInit(cms, memoryKB, DEPTH);
    topkInit(top, K);
    for (const std::string& k : keys) {
        if (conservative) cmsUpdateConservative(cms, k); else cmsUpdate(cms, k);
        topkUpdate(top, k, cmsEstimate(cms, k));
    }
}

struct Timing { double nsPerRecord = 0, sd = 0; };

template <typename F> static Timing timeIt(long n, F work) {
    long reps = std::max(1L, MIN_WORK / n);
    std::vector<double> perRecord;
    for (int run = 0; run < RUNS; run++) {
        auto t0 = Clock::now();
        for (long i = 0; i < reps; i++) work();
        auto t1 = Clock::now();
        perRecord.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count() / (double)(reps * n));
    }
    Timing t;
    for (double x : perRecord) t.nsPerRecord += x;
    t.nsPerRecord /= RUNS;
    for (double x : perRecord) t.sd += (x - t.nsPerRecord) * (x - t.nsPerRecord);
    t.sd = std::sqrt(t.sd / (RUNS - 1));
    return t;
}

int main() {
    const std::string files[] = {"tests/test_data/synthetic_small.csv", "tests/test_data/synthetic_medium.csv",
                                 "tests/test_data/synthetic_large.csv"};
    const long memories[] = {1, 4, 16, 64};
    std::ofstream csv("results/benchmark_results.csv");
    csv << "file,records,devices,approach,memory_kb,ns_per_record,sd_ns,memory_bytes,are,max_overcount,topk_recall,undercounts\n";
    std::cout << std::fixed;

    for (const std::string& file : files) {
        std::vector<std::string> keys = loadSources(file);
        long n = (long)keys.size();
        if (n == 0) { std::cout << "No records in " << file << "\n"; continue; }

        ExactResult exact;
        Timing te = timeIt(n, [&]() { exactCount(keys, exact); });
        std::cout << "\n" << file << ": " << n << " records, " << exact.counts.size() << " distinct devices, "
                  << RUNS << " runs, each run >= " << MIN_WORK << " records\n";
        std::cout << std::left << std::setw(22) << "approach" << std::setw(8) << "mem KB" << std::setw(12) << "ns/record"
                  << std::setw(8) << "sd" << std::setw(14) << "memory bytes" << std::setw(10) << "ARE" << std::setw(12)
                  << "max over" << std::setw(12) << "top-10 rec" << "undercounts\n";
        std::cout << std::setw(22) << "A exact" << std::setw(8) << "-" << std::setw(12) << std::setprecision(1) << te.nsPerRecord
                  << std::setw(8) << te.sd << std::setw(14) << exact.bytes << std::setw(10) << std::setprecision(4) << 0.0
                  << std::setw(12) << 0 << std::setw(12) << 1.0 << 0 << "\n";
        csv << file << "," << n << "," << exact.counts.size() << ",exact,," << te.nsPerRecord << "," << te.sd << ","
            << exact.bytes << ",0,0,1,0\n";

        for (bool conservative : {false, true}) {
            for (long kb : memories) {
                CountMinSketch cms;
                ApproxTopK top;
                Timing ta = timeIt(n, [&]() { approxCount(keys, kb, conservative, cms, top); });

                double are = 0;
                long maxOver = 0, under = 0;
                for (const auto& kv : exact.counts) {
                    long est = (long)cmsEstimate(cms, kv.first);
                    if (est < kv.second) under++;
                    maxOver = std::max(maxOver, est - kv.second);
                    are += (double)(est - kv.second) / (double)kv.second;
                }
                are /= (double)exact.counts.size();

                DeviceCount sorted[K];
                int got = topkSorted(top, sorted);
                int hits = 0;
                for (const DeviceCount& e : exact.top)
                    for (int i = 0; i < got; i++) if (sorted[i].ip == e.ip) { hits++; break; }
                double recall = exact.top.empty() ? 1.0 : (double)hits / (double)exact.top.size();
                size_t bytes = cmsMemoryBytes(cms) + topkMemoryBytes(top);
                std::string name = conservative ? "B CMS conservative" : "B CMS standard";

                std::cout << std::setw(22) << name << std::setw(8) << kb << std::setw(12) << std::setprecision(1)
                          << ta.nsPerRecord << std::setw(8) << ta.sd << std::setw(14) << bytes << std::setw(10)
                          << std::setprecision(4) << are << std::setw(12) << maxOver << std::setw(12)
                          << std::setprecision(2) << recall << under << "\n";
                csv << file << "," << n << "," << exact.counts.size() << "," << (conservative ? "cms_conservative" : "cms_standard")
                    << "," << kb << "," << ta.nsPerRecord << "," << ta.sd << "," << bytes << "," << are << "," << maxOver
                    << "," << recall << "," << under << "\n";
                cmsFree(cms);
                topkFree(top);
            }
        }
    }
    std::cout << "\nSaved results/benchmark_results.csv\n";
    return 0;
}
