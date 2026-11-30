// Count-Min Sketch demo (Bliss): file in -> stream processing -> estimates out.
// Build: g++ -std=c++17 -O2 -o cms_demo tools/cms_demo.cpp src/hash.cpp src/count_min_sketch.cpp src/menu.cpp
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include "../src/count_min_sketch.h"
#include "../src/menu.h"

int main() {
    std::string file;
    std::cout << "Enter data file: ";
    std::getline(std::cin, file);
    std::ifstream in(file);
    if (!in) { std::cout << "File not found: " << file << "\n"; return 1; }

    long memoryKB = 64;
    readSetting(std::cin, std::cout, "memory (KB)", 1, 4096, memoryKB);

    CountMinSketch cms;
    cmsInit(cms, memoryKB, 4);

    std::string line;
    std::getline(in, line);                       // skip header
    long records = 0, badLines = 0;
    auto start = std::chrono::steady_clock::now();
    while (std::getline(in, line)) {
        size_t a = line.find(','), b = line.find(',', a + 1);
        if (a == std::string::npos || b == std::string::npos || b == a + 1) { badLines++; continue; }
        cmsUpdateConservative(cms, line.substr(a + 1, b - a - 1));
        records++;
    }
    double ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count();

    if (records == 0) { std::cout << "No records.\n"; cmsFree(cms); return 0; }
    std::cout << "Processed " << records << " records (" << badLines << " bad lines skipped) in "
              << ms << " ms\n";
    std::cout << "Sketch: " << cms.depth << " rows x " << cms.width << " columns = "
              << cmsMemoryBytes(cms) << " bytes\n";

    std::string ip;
    std::cout << "Enter device IPs to look up (blank line to stop):\n";
    while (std::getline(std::cin, ip) && !ip.empty()) {
        std::cout << "  " << ip << " -> estimated count " << cmsEstimate(cms, ip) << "\n";
    }
    cmsFree(cms);
    return 0;
}
