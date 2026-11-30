#ifndef HASH_H
#define HASH_H

#include <string>

// FNV-1a hash with a seed. Different seeds give different, independent-looking
// hash values for the same key, so each Count-Min Sketch row can use its own seed.
unsigned int hashWithSeed(const std::string& key, unsigned int seed);

#endif
