#ifndef COUNT_MIN_SKETCH_H
#define COUNT_MIN_SKETCH_H

#include <cstddef>
#include <string>

// Count-Min Sketch: a depth x width table of counters stored in one array.
// Row r uses hash seed seeds[r]. Estimates can be too high, but never too low.
struct CountMinSketch {
    int depth = 0;                  // number of rows (d)
    int width = 0;                  // counters per row (w)
    unsigned int* table = nullptr;  // depth * width counters
    unsigned int* seeds = nullptr;  // one hash seed per row
};

// Sets up the sketch to fit in memoryKB kilobytes of counters, with the given depth.
// Returns false if the settings are invalid (memory or depth too small).
bool cmsInit(CountMinSketch& cms, long memoryKB, int depth);

// Standard update: adds amount to one counter in every row.
void cmsUpdate(CountMinSketch& cms, const std::string& key, unsigned int amount = 1);

// Conservative update: only raises the counters that would otherwise be too small.
// Gives estimates that are never worse, and usually better, than the standard update.
void cmsUpdateConservative(CountMinSketch& cms, const std::string& key,
                           unsigned int amount = 1);

// Returns the estimated count: the smallest counter across the rows.
unsigned int cmsEstimate(const CountMinSketch& cms, const std::string& key);

// Memory used by the counters, in bytes.
size_t cmsMemoryBytes(const CountMinSketch& cms);

// Sets every counter back to 0.
void cmsClear(CountMinSketch& cms);

// Frees the memory used by the sketch.
void cmsFree(CountMinSketch& cms);

#endif
