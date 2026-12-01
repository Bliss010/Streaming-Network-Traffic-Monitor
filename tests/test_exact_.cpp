#include <iostream>
#include <string>
#include "../src/exact.h"
#include "../src/bloom_filter.h"
using namespace std;

int failures = 0;

void check(string name, bool passed) {
    if (passed) {
        cout << name << ": PASS" << endl;
    } else {
        cout << name << ": FAIL" << endl;
        failures++;
    }
}

void testExact() {
    HashTable table(10);
    string a = "10.0.0.1->10.0.1.1";
    string b = "10.0.0.1->10.0.1.2";

    check("Empty table", table.uniqueCount() == 0);

    table.hashUpdate(a);
    check("New connection", table.hashCount(a) == 1);

    table.hashUpdate(a);
    check("Repeated connection", table.hashCount(a) == 2);

    table.hashUpdate(b);
    check("Different destination", table.hashCount(b) == 1 &&
          table.uniqueCount() == 2);
    check("Unknown connection", table.hashCount("unknown") == 0);

    // One bucket forces the connections to collide.
    HashTable smallTable(1);
    smallTable.hashUpdate(a);
    smallTable.hashUpdate(b);
    smallTable.hashUpdate(a);
    check("Collision", smallTable.hashCount(a) == 2 &&
          smallTable.hashCount(b) == 1 && smallTable.uniqueCount() == 2);
}

void testLargeInput(int n) {
    HashTable table(100000);
    int unique = n / 10;
    int exactNew = 0;
    int bloomNew = 0;
    int falsePositives = 0;
    int falseNegatives = 0;
    bool correct = true;

    cout << "\nTesting " << n << " records" << endl;
    if (!bloomInit(1, 3)) {
        check("Bloom setup", false);
        return;
    }

    // Each connection appears exactly 10 times.
    for (int i = 0; i < n; i++) {
        string key = "source" + to_string(i % unique) + "->destination";
        bool first = i < unique;
        bool seen = bloomContains(key);

        if (table.hashCount(key) == 0) {
            exactNew++;
            if (!first) correct = false;
        } else if (first) {
            correct = false;
        }
        table.hashUpdate(key);

        if (first && seen) falsePositives++;
        if (!first && !seen) falseNegatives++;
        if (!seen) bloomNew++;
        bloomInsert(key);
    }

    for (int i = 0; i < unique; i++) {
        string key = "source" + to_string(i) + "->destination";
        if (table.hashCount(key) != 10) correct = false;
    }

    check("Exact counts", correct && table.uniqueCount() == unique &&
          exactNew == unique);
    check("Bloom false negatives", falseNegatives == 0);
    check("Bloom new count", bloomNew == exactNew - falsePositives);

    cout << "Exact new connections: " << exactNew << endl;
    cout << "Bloom new connections: " << bloomNew << endl;
    cout << "False positives: " << falsePositives << endl;
}

int main() {
    testExact();
    testLargeInput(1000);
    testLargeInput(10000);
    testLargeInput(100000);
    cout << "\nFailed tests: " << failures << endl;
    return failures != 0;
}
