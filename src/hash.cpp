#include "hash.h"

unsigned int hashWithSeed(const std::string& key, unsigned int seed) {
    unsigned int h = 2166136261u ^ seed;          // FNV offset basis mixed with the seed
    for (size_t i = 0; i < key.size(); i++) {
        h ^= static_cast<unsigned char>(key[i]);  // mix in one character
        h *= 16777619u;                           // FNV prime (wraps at 32 bits)
    }
    // Final mixing step so similar keys (like 10.0.0.1 and 10.0.0.2) spread out well
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    return h;
}
