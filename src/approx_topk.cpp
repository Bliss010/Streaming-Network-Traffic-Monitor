#include "approx_topk.h"

bool topkInit(ApproxTopK& t, int k) {
    if (k < 1) return false;
    topkFree(t);
    t.capacity = k;
    t.size = 0;
    t.items = new DeviceCount[k];
    return true;
}

void topkUpdate(ApproxTopK& t, const std::string& ip, long estimate) {
    if (t.capacity < 1) return;
    int smallest = -1;
    for (int i = 0; i < t.size; i++) {
        if (t.items[i].ip == ip) {          // already a candidate: refresh its estimate
            t.items[i].count = estimate;
            return;
        }
        if (smallest < 0 || t.items[i].count < t.items[smallest].count) smallest = i;
    }
    if (t.size < t.capacity) {              // room left: add it
        t.items[t.size].ip = ip;
        t.items[t.size].count = estimate;
        t.size++;
    } else if (estimate > t.items[smallest].count) {   // bigger than the smallest: replace it
        t.items[smallest].ip = ip;
        t.items[smallest].count = estimate;
    }
}

// Higher count first; equal counts sorted by IP.
static bool before(const DeviceCount& a, const DeviceCount& b) {
    if (a.count != b.count) return a.count > b.count;
    return a.ip < b.ip;
}

int topkSorted(const ApproxTopK& t, DeviceCount* out) {
    for (int i = 0; i < t.size; i++) out[i] = t.items[i];
    for (int i = 1; i < t.size; i++) {      // insertion sort: k is small
        DeviceCount cur = out[i];
        int j = i - 1;
        while (j >= 0 && before(cur, out[j])) { out[j + 1] = out[j]; j--; }
        out[j + 1] = cur;
    }
    return t.size;
}

size_t topkMemoryBytes(const ApproxTopK& t) {
    size_t bytes = static_cast<size_t>(t.capacity) * sizeof(DeviceCount);
    for (int i = 0; i < t.size; i++) bytes += t.items[i].ip.capacity();
    return bytes;
}

void topkFree(ApproxTopK& t) {
    delete[] t.items;
    t.items = nullptr;
    t.capacity = 0;
    t.size = 0;
}
