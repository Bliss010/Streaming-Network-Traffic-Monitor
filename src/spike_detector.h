#ifndef SPIKE_DETECTOR_H
#define SPIKE_DETECTOR_H

#include <string>

//starts a new window: clears all counts
void spikeReset();

//adds 1 to a device's count of new connections in this window
void spikeAddNew(const std::string& device);

//prints every device with more new connections than the threshold
//returns how many devices were flagged.
int spikeCheck(int threshold);

#endif