#pragma once
#include <iostream>
#include <vector>
#include <string>
#include "Basics.h"

class ExecutionUnit {
public:
    std::vector<RSEntry> RS;

    UnitType name;
    int latency;
    
    bool has_result = false; // result flag
    bool has_exception = false; // exception flag
    
    // Output buffers for the Common Data Bus 
    int result_value = 0;
    int result_rob_tag = -1;

    // Constructors
    ExecutionUnit() = default; 
    ExecutionUnit(UnitType n, int lat, int rs_size) {
        name = n;
        latency = lat;
        RS.resize(rs_size);
    }

    void capture(int tag, int val) {};
    void executeCycle() {};
};