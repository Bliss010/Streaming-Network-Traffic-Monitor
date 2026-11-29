#include <string>
#include "bloom_filter.h"

using namespace std;

//the largest filter we allow: 4096 KB
const int MAX_BITS = 4096 * 1024;

bool bits[MAX_BITS];   //the row of true/false slots
int numBits = 0;       //how many slots we are using
int numHashes = 0;     //how many hash functions (k)

//turns a key into a number. a different seed gives a different number
unsigned int bloomHash(const string& key, unsigned int seed) {
    unsigned int h = 2166136261u + seed;
    for (size_t i = 0; i < key.size(); i++) {
        h = h ^ key[i];
        h = h * 16777619u;
    }
    return h;
}

//sets up the filter, returns false if the settings are invalid
bool bloomInit(int memoryKB, int k) {
    if (memoryKB < 1 || memoryKB > 4096) {
        return false;
    }
    if (k < 1 || k > 10) {
        return false;
    }

    numBits = memoryKB * 1024;
    numHashes = k;

    //start with every slot set to false
    for (int i = 0; i < numBits; i++) {
        bits[i] = false;
    }
    return true;
}

//remembers a key by setting k slots to true
void bloomInsert(const string& key) {
    if (numBits == 0) {
        return;   // filter was not set up
    }
    for (int i = 0; i < numHashes; i++) {
        unsigned int index = bloomHash(key, i) % numBits;
        bits[index] = true;
    }
}

//returns false if the key is definitely new, true if probably seen
bool bloomContains(const string& key) {
    if (numBits == 0) {
        return false;   // filter was not set up
    }
    for (int i = 0; i < numHashes; i++) {
        unsigned int index = bloomHash(key, i) % numBits;
        if (bits[index] == false) {
            return false;
        }
    }
    return true;
}