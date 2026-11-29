#include <iostream>
#include <string>
#include "spike_detector.h"

using namespace std;

//the most devices we can track in one window
const int MAX_DEVICES = 100000;

string devices[MAX_DEVICES];   //device IPs seen in this window
int newCounts[MAX_DEVICES];    //new connections for each device
int numDevices = 0;            //how many devices are in the lists

//starts a new window: clears all counts
void spikeReset() {
    numDevices = 0;
}

//adds 1 to a device's count of new connections in this window
void spikeAddNew(const string& device) {
    // look for the device in the list
    for (int i = 0; i < numDevices; i++) {
        if (devices[i] == device) {
            newCounts[i]++;
            return;
        }
    }

    // not found: add it to the end of the list
    if (numDevices < MAX_DEVICES) {
        devices[numDevices] = device;
        newCounts[numDevices] = 1;
        numDevices++;
    }
}

//prints every device with more new connections than the threshold
int spikeCheck(int threshold) {
    int alerts = 0;
    for (int i = 0; i < numDevices; i++) {
        if (newCounts[i] > threshold) {
            cout << "ALERT: " << devices[i] << " made "
                 << newCounts[i] << " new connections" << endl;
            alerts++;
        }
    }
    return alerts;
}