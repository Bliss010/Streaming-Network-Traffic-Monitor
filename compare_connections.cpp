#include <iostream>
#include <fstream>
#include <string>
#include <ctime>
#include "src/csv_reader.h"
#include "src/bloom_filter.h"
#include "src/exact.h"

using namespace std;

//the most records we can load from one file
const int MAX_RECORDS = 200000;
string keys[MAX_RECORDS];   //one connection key per record
int numKeys = 0;

int main() {
    string fileName;
    cout << "Enter file name: ";
    cin >> fileName;

    int memoryKB = 0;
    cout << "Enter Bloom filter memory (KB): ";
    cin >> memoryKB;

    if (memoryKB < 1 || memoryKB > 4096) {
        cout << "Invalid memory size" << endl;
        return 1;
    }

    //step 1: read the file once and save each connection key
    ifstream in;
    if (!openStream(in, fileName)) {
        return 1;
    }
    string line;
    getline(in, line);   //skip the header
    Record rec;
    while (getline(in, line) && numKeys < MAX_RECORDS) {
        if (parseLine(line, rec)) {
            keys[numKeys] = rec.src_ip + "->" + rec.dst_ip;
            numKeys++;
        }
    }
    cout << "Records loaded: " << numKeys << endl;

    //step 2: time each approach 5 times and take the average
    const int RUNS = 5;
    double exactTotal = 0;
    double bloomTotal = 0;
    int exactNew = 0;
    int bloomNew = 0;
    int uniqueConnections = 0;

    for (int run = 0; run < RUNS; run++) {
        //exact approach: Tapuwa's hash table
        HashTable exact(100000);
        exactNew = 0;
        clock_t start = clock();
        for (int i = 0; i < numKeys; i++) {
            if (exact.hashCount(keys[i]) == 0) {
                exactNew++;
            }
            exact.hashUpdate(keys[i]);
        }
        clock_t end = clock();
        exactTotal = exactTotal + (double)(end - start) * 1000 / CLOCKS_PER_SEC;
        uniqueConnections = exact.uniqueCount();

        //approximate approach: my Bloom filter
        bloomInit(memoryKB, 3);
        bloomNew = 0;
        start = clock();
        for (int i = 0; i < numKeys; i++) {
            if (bloomContains(keys[i]) == false) {
                bloomNew++;
                bloomInsert(keys[i]);
            }
        }
        end = clock();
        bloomTotal = bloomTotal + (double)(end - start) * 1000 / CLOCKS_PER_SEC;
    }

    //step 3: print the results
    int missedNew = exactNew - bloomNew;   //new connections the Bloom filter called "seen"

    cout << "Exact:  new connections = " << exactNew
         << ", average time = " << exactTotal / RUNS << " ms"
         << ", stores " << uniqueConnections << " connections" << endl;
    cout << "Bloom:  new connections = " << bloomNew
         << ", average time = " << bloomTotal / RUNS << " ms"
         << ", memory = " << memoryKB << " KB" << endl;
    cout << "New connections the Bloom filter missed: " << missedNew << endl;
    return 0;
}