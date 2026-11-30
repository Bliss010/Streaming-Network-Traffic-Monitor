// Demo: approximate top-k with the Count-Min Sketch (Bliss, Iteration 4).
// Reads a CSV file one line at a time, updates the sketch and candidate list,
// prints the k busiest devices, and saves them with saveResults().
//
// Build: g++ -std=c++17 -O2 -Isrc -o topk_demo tools/topk_demo.cpp src/hash.cpp src/count_min_sketch.cpp src/approx_topk.cpp src/menu.cpp src/output.cpp
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include "approx_topk.h"
#include "count_min_sketch.h"
#include "menu.h"
#include "output.h"

int main() {
    std::string file;
    std::cout << "Enter data file: ";
    std::getline(std::cin, file);
    std::ifstream in(file);
    if (!in) { std::cout << "File not found: " << file << "\n"; return 1; }

    long memoryKB = 64, k = 10;
    readSetting(std::cin, std::cout, "memory (KB)", 1, 4096, memoryKB);
    readSetting(std::cin, std::cout, "k", 1, 1000, k);

    CountMinSketch cms;
    ApproxTopK top;
    cmsInit(cms, memoryKB, 4);
    topkInit(top, (int)k);

    std::string line;
    std::getline(in, line);                       // header
    long good = 0, bad = 0;
    auto t0 = std::chrono::steady_clock::now();
    while (std::getline(in, line)) {
        size_t a = line.find(','), b = line.find(',', a + 1);
        if (a == std::string::npos || b == std::string::npos || b == a + 1) { bad++; continue; }
        std::string ip = line.substr(a + 1, b - a - 1);
        cmsUpdate(cms, ip);
        topkUpdate(top, ip, cmsEstimate(cms, ip));
        good++;
    }
    auto t1 = std::chrono::steady_clock::now();
    if (good == 0) { std::cout << "No records\n"; return 0; }

    std::cout << "Processed " << good << " records (" << bad << " bad lines skipped) in "
              << std::chrono::duration<double, std::milli>(t1 - t0).count() << " ms\n";
    std::cout << "Memory: sketch " << cmsMemoryBytes(cms) << " bytes + candidate list "
              << topkMemoryBytes(top) << " bytes\n";

    DeviceCount* list = new DeviceCount[k];
    int n = topkSorted(top, list);
    printTopK(std::cout, list, n);
    if (saveResults("results/topk_demo.csv", list, n, std::cout))
        std::cout << "Saved results/topk_demo.csv\n";
    delete[] list;
    cmsFree(cms);
    topkFree(top);
    return 0;
}
