#pragma once
#include "Basics.h"
#include <iostream>
#include <vector>
#include <map>

class BranchPredictor {
public:
    int total_branches = 0;
    int correct_predictions = 0;

    // Maps a PC to its 2-bit state (0, 1, 2, or 3)
    std::map<int, int> state_table;

    int predict(int current_pc, int imm, OpCode op) {
        if (op == OpCode::J) {
            return current_pc + imm;
        }

        // Initialize to State 0
        if (state_table.find(current_pc) == state_table.end()) {
            state_table[current_pc] = 0; 
        }

        int state = state_table[current_pc];

        // State 0 and 1: Predict taken
        if (state == 0 || state == 1) {
            return current_pc + imm; 
        } 
        // State 2 and 3: Predict not taken (PC + 1)
        else {
            return current_pc + 1;
        }
    }

    void update(int pc, int actual_target, bool taken, bool was_correct) {
        total_branches++;
        if (was_correct) {
            correct_predictions++;
        }

        // Safety check
        if (state_table.find(pc) == state_table.end()) {
            state_table[pc] = 0;
        }

        int state = state_table[pc];

        // State machine transitions
        if (taken) {
            if (state == 1) state_table[pc] = 0;
            else if (state == 2) state_table[pc] = 1;
            else if (state == 3) state_table[pc] = 2;
            // If state is 0, it remains 0
        } else {
            if (state == 0) state_table[pc] = 1;
            else if (state == 1) state_table[pc] = 2;
            else if (state == 2) state_table[pc] = 3;
            // If state is 3, it remains 3
        }
    }
};