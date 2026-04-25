#pragma once
#include <iostream>
#include <vector>
#include <string>
#include "Basics.h"

class LoadStoreQueue {
public:
    // LSQ reservation station
    std::vector<RSEntry> RS;
    
    int latency;
    
    bool has_result = false; // result flag
    bool has_exception = false; // exception flag
    int store_data = 0;      // Value to be written to memory (for stores)
    
    // Output buffers for the Common Data Bus (CDB)
    int result_value = 0;
    int result_rob_tag = -1;

    // Constructors
    LoadStoreQueue() = default;
    LoadStoreQueue(int lat, int rs_size) {
        latency = lat;
        RS.resize(rs_size);
    }
    
    void capture(int tag, int val) {};
    void executeCycle(std::vector<int>& Memory) {};
};