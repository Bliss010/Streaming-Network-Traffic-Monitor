#ifndef BLOOM_FILTER_H
#define BLOOM_FILTER_H

#include <string>

//sets up the Bloom filter, returns false if the settings are invalid.
bool bloomInit(int memoryKB, int numHashes);

//remembers a key, like "10.0.0.1->10.0.1.1"
void bloomInsert(const std::string& key);

//returns false if the key is definitely new,
//true if it was probably seen before
bool bloomContains(const std::string& key);

#endif