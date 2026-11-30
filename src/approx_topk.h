#ifndef APPROX_TOPK_H
#define APPROX_TOPK_H

#include <string>
#include "count_min_sketch.h"
#include "monitor_types.h"

// Approximate top-k: the Count-Min Sketch does not store device names, so we keep
// a small fixed list of k candidate devices next to it. Each candidate stores the
// sketch's estimate for that device. Memory is fixed: k entries, no matter how
// many devices appear in the stream.
struct ApproxTopK {
    int capacity = 0;              // k
    int size = 0;                  // candidates stored so far
    DeviceCount* items = nullptr;  // candidate list (unsorted)
};

// Sets up a candidate list for k devices. Returns false if k < 1.
bool topkInit(ApproxTopK& t, int k);

// Called after cmsUpdate for a device: refreshes its estimate in the list,
// adds it if there is room, or replaces the smallest candidate if it is bigger.
void topkUpdate(ApproxTopK& t, const std::string& ip, long estimate);

// Copies the candidates into out (must have room for t.size), highest first.
// Ties are broken by IP so the order is always the same. Returns the count copied.
int topkSorted(const ApproxTopK& t, DeviceCount* out);

// Memory used by the candidate list, in bytes (entries plus IP text).
size_t topkMemoryBytes(const ApproxTopK& t);

void topkFree(ApproxTopK& t);

#endif
