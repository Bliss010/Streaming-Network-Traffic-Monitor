#include <iostream>
#include <fstream>
#include <string>
#include "src/csv_reader.h"
#include "src/bloom_filter.h"

using namespace std;

int main() {
    // Test 1: invalid settings should be rejected
    cout << "Test 1: invalid settings" << endl;
    if (bloomInit(0, 3) == false) {
        cout << "  0 KB rejected: PASS" << endl;
    } else {
        cout << "  0 KB rejected: FAIL" << endl;
    }
    if (bloomInit(64, 0) == false) {
        cout << "  0 hash functions rejected: PASS" << endl;
    } else {
        cout << "  0 hash functions rejected: FAIL" << endl;
    }

    // Test 2: a small example we can check by hand
    cout << "Test 2: small example" << endl;
    bloomInit(64, 3);
    bloomInsert("10.0.0.1->10.0.1.1");
    bloomInsert("10.0.0.2->10.0.1.2");
    if (bloomContains("10.0.0.1->10.0.1.1") && bloomContains("10.0.0.2->10.0.1.2")) {
        cout << "  inserted connections found: PASS" << endl;
    } else {
        cout << "  inserted connections found: FAIL" << endl;
    }
    if (bloomContains("10.0.0.9->10.0.1.9") == false) {
        cout << "  new connection reported as new: PASS" << endl;
    } else {
        cout << "  new connection reported as new: FAIL" << endl;
    }

    // Test 3: every connection in a file must be found after inserting it
    cout << "Test 3: connections from a file" << endl;
    string fileName;
    cout << "  Enter file name: ";
    cin >> fileName;

    int memoryKB = 0;
    cout << "  Enter memory (KB): ";
    cin >> memoryKB;

    if (!bloomInit(memoryKB, 3)) {
        cout << "  Invalid memory size" << endl;
        return 1;
    }

    ifstream in;
    if (!openStream(in, fileName)) {
        return 1;
    }

    string line;
    getline(in, line);   // skip the header

    int inserted = 0;
    Record rec;
    while (getline(in, line)) {
        if (parseLine(line, rec)) {
            bloomInsert(rec.src_ip + "->" + rec.dst_ip);
            inserted++;
        }
    }
    in.close();

    // read the file again and check every connection
    ifstream again;
    openStream(again, fileName);
    getline(again, line);   // skip the header

    int missed = 0;
    while (getline(again, line)) {
        if (parseLine(line, rec)) {
            if (bloomContains(rec.src_ip + "->" + rec.dst_ip) == false) {
                missed++;
            }
        }
    }
    cout << "  Records inserted: " << inserted << endl;
    cout << "  Missed (should be 0): " << missed << endl;

    // Test 4: false positives on 10,000 connections that were never inserted
    int falsePositives = 0;
    for (int i = 0; i < 10000; i++) {
        string key = "192.168.0." + to_string(i) + "->8.8.8.8";
        if (bloomContains(key)) {
            falsePositives++;
        }
    }
    cout << "Test 4: false positives" << endl;
    cout << "  Wrongly reported as seen: " << falsePositives << " out of 10000" << endl;

    return 0;
}