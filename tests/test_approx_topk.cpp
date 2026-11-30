// Tests for the approximate top-k candidate list (Bliss, Iteration 4).
#include <cassert>
#include <iostream>
#include <string>
#include "../src/approx_topk.h"
#include "../src/count_min_sketch.h"

static int checks = 0;
#define CHECK(x) do { assert(x); checks++; } while (0)

int main() {
    // Invalid k
    { ApproxTopK t; CHECK(!topkInit(t, 0)); CHECK(!topkInit(t, -3)); }

    // Empty: nothing added, nothing returned
    { ApproxTopK t; topkInit(t, 5); DeviceCount out[5]; CHECK(topkSorted(t, out) == 0); topkFree(t); }

    // Normal: same counts as test file tc01 (8, 6, 4, 2), k = 3
    {
        CountMinSketch c; cmsInit(c, 64, 4);
        ApproxTopK t; topkInit(t, 3);
        const char* ips[] = {"10.0.0.1", "10.0.0.2", "10.0.0.3", "10.0.0.4"};
        int counts[] = {8, 6, 4, 2};
        for (int round = 0; round < 8; round++)
            for (int d = 0; d < 4; d++)
                if (round < counts[d]) { cmsUpdate(c, ips[d]); topkUpdate(t, ips[d], cmsEstimate(c, ips[d])); }
        DeviceCount out[3];
        CHECK(topkSorted(t, out) == 3);
        CHECK(out[0].ip == "10.0.0.1" && out[0].count == 8);
        CHECK(out[1].ip == "10.0.0.2" && out[1].count == 6);
        CHECK(out[2].ip == "10.0.0.3" && out[2].count == 4);
        topkFree(t); cmsFree(c);
    }

    // Boundary: k larger than the number of devices (k = 100, 5 devices)
    {
        ApproxTopK t; topkInit(t, 100);
        for (int d = 1; d <= 5; d++) topkUpdate(t, "10.0.0.2" + std::to_string(d), d);
        DeviceCount out[100];
        CHECK(topkSorted(t, out) == 5);
        CHECK(out[0].ip == "10.0.0.25" && out[0].count == 5);
        CHECK(out[4].ip == "10.0.0.21" && out[4].count == 1);
        topkFree(t);
    }

    // Replacement: a bigger device pushes out the smallest one
    {
        ApproxTopK t; topkInit(t, 2);
        topkUpdate(t, "A", 5); topkUpdate(t, "B", 3); topkUpdate(t, "C", 9);
        DeviceCount out[2];
        topkSorted(t, out);
        CHECK(out[0].ip == "C" && out[1].ip == "A");
        topkUpdate(t, "D", 1);                       // smaller than both: ignored
        topkSorted(t, out);
        CHECK(out[1].ip == "A");
        topkFree(t);
    }

    // Ties: same count, sorted by IP so output is always the same
    {
        ApproxTopK t; topkInit(t, 2);
        topkUpdate(t, "10.0.0.9", 4); topkUpdate(t, "10.0.0.1", 4);
        DeviceCount out[2];
        topkSorted(t, out);
        CHECK(out[0].ip == "10.0.0.1" && out[1].ip == "10.0.0.9");
        topkFree(t);
    }

    // Fixed memory: the list never grows past k entries
    {
        ApproxTopK t; topkInit(t, 10);
        for (int i = 0; i < 10000; i++) topkUpdate(t, "10.1." + std::to_string(i / 250) + "." + std::to_string(i % 250), i);
        CHECK(t.size == 10);
        size_t bytes = topkMemoryBytes(t);
        CHECK(bytes < 2000);
        topkFree(t);
    }

    std::cout << "All approximate top-k tests passed (" << checks << " checks).\n";
    return 0;
}
