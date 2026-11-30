#include <iostream>
#include <fstream>
#include <string>
#include "src/csv_reader.h"
#include "src/bloom_filter.h"
#include "src/spike_detector.h"

using namespace std;

int main() {
    string fileName;
    cout << "Enter file name: ";
    cin >> fileName;

    int windowSize = 0;
    cout << "Enter window size (records): ";
    cin >> windowSize;

    int threshold = -1;
    cout << "Enter alert threshold: ";
    cin >> threshold;

    if (windowSize < 1 || threshold < 0) {
        cout << "Invalid settings" << endl;
        return 1;
    }

    ifstream in;
    if (!openStream(in, fileName)) {
        return 1;
    }

    bloomInit(64, 3);
    spikeReset();

    string line;
    getline(in, line);   //skip the header

    Record rec;
    int recordsInWindow = 0;
    int totalAlerts = 0;

    while (getline(in, line)) {
        if (parseLine(line, rec)) {
            string connection = rec.src_ip + "->" + rec.dst_ip;

            //a connection is new if the Bloom filter has not seen it
            if (bloomContains(connection) == false) {
                bloomInsert(connection);
                spikeAddNew(rec.src_ip);
            }

            recordsInWindow++;
            if (recordsInWindow == windowSize) {
                totalAlerts = totalAlerts + spikeCheck(threshold);
                spikeReset();
                recordsInWindow = 0;
            }
        }
    }

    //check the last window even if it is not full
    if (recordsInWindow > 0) {
        totalAlerts = totalAlerts + spikeCheck(threshold);
    }

    cout << "Total alerts: " << totalAlerts << endl;
    return 0;
}