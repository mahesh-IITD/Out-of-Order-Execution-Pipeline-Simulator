
#pragma once
#include <iostream>
#include <fstream>
#include <vector>
#include <iomanip>
#include <sstream>
#include <string>
#include <cctype>
#include <stdexcept>

#include "Basics.h"
#include "BranchPredictor.h"
#include "ExecutionUnit.h"
#include "LoadStoreQueue.h"

class Processor {
private:
    OpCode stringToOpCode(const std::string& op) {
        if (op == "add") return OpCode::ADD;
        if (op == "sub") return OpCode::SUB;
        if (op == "addi") return OpCode::ADDI;
        if (op == "mul") return OpCode::MUL;
        if (op == "div") return OpCode::DIV;
        if (op == "rem") return OpCode::REM;
        if (op == "lw") return OpCode::LW;
        if (op == "sw") return OpCode::SW;
        if (op == "beq") return OpCode::BEQ;
        if (op == "bne") return OpCode::BNE;
        if (op == "blt") return OpCode::BLT;
        if (op == "ble") return OpCode::BLE;
        if (op == "j") return OpCode::J;
        if (op == "slt") return OpCode::SLT;
        if (op == "slti") return OpCode::SLTI;
        if (op == "and") return OpCode::AND;
        if (op == "or") return OpCode::OR;
        if (op == "xor") return OpCode::XOR;
        if (op == "andi") return OpCode::ANDI;
        if (op == "ori") return OpCode::ORI;
        if (op == "xori") return OpCode::XORI;
        return OpCode::ADD; // Fallback
    }

    int parseReg(const std::string& reg) {
        std::string clean = "";
        for (char c : reg) {
            if (isdigit(c) || (c == '-' && clean.empty())) clean += c;
        }
        return clean.empty() ? 0 : std::stoi(clean);
    }

public:
    int pc;
    int clock_cycle;

    // pipeline registers
    Instruction fetch_latch; 
    bool fetch_latch_valid = false;
    bool decode_stalled = false;
    bool just_flushed = false; 
    std::vector<Instruction> inst_memory;

    // architectural state
    std::vector<int> ARF; // regFile
    std::vector<int> Memory; // Memory
    bool exception = false; // exception bit

    // register alias table 
    std::vector<int> RAT; 
    
    std::vector<ROBEntry> ROB; 
    std::vector<int> rob_predicted_pc; 
    int rob_head;
    int rob_tail;
    int rob_count;

    std::vector<ExecutionUnit> units;
    LoadStoreQueue* lsq;
    BranchPredictor bp;

    Processor(ProcessorConfig& config) {
        pc = 0;
        clock_cycle = 0;
        ARF.resize(config.num_regs, 0);
        Memory.resize(config.mem_size, 0);

        RAT.resize(config.num_regs, -1);
        ROB.resize(config.rob_size);
        rob_predicted_pc.resize(config.rob_size, 0);
        rob_head = 0;
        rob_tail = 0;
        rob_count = 0;

        units.push_back(ExecutionUnit(UnitType::ADDER, config.add_lat, config.adder_rs_size));
        units.push_back(ExecutionUnit(UnitType::MULTIPLIER, config.mul_lat, config.mult_rs_size));
        units.push_back(ExecutionUnit(UnitType::DIVIDER, config.div_lat, config.div_rs_size));
        units.push_back(ExecutionUnit(UnitType::BRANCH, config.add_lat, config.br_rs_size)); 
        units.push_back(ExecutionUnit(UnitType::LOGIC, config.logic_lat, config.logic_rs_size));
        
        lsq = new LoadStoreQueue(config.mem_lat, config.lsq_rs_size);
    }

    void loadProgram(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) throw std::runtime_error("Cannot open file: " + filename);

        std::string line;
        int current_pc = 0;
        int mem_idx = 0;

        while (std::getline(file, line)) {
            if (line.empty()) continue;

            std::stringstream ss(line);
            std::string token;
            ss >> token;

            if (token == "MEM" || token == ".MEM") {
                std::string rest;
                std::getline(ss, rest);
                for (char& c : rest) { if (c == ',') c = ' '; }
                std::stringstream mem_args(rest);
                int val;
                while (mem_args >> val) {
                    if (mem_idx < (int)Memory.size()) Memory[mem_idx++] = val;
                }
                continue;
            }

            Instruction inst;
            inst.pc = current_pc;
            inst.op = stringToOpCode(token);
            inst.dest = -1; inst.src1 = -1; inst.src2 = -1; inst.imm = 0;

            std::string rest;
            std::getline(ss, rest);
            for (char& c : rest) {
                if (c == ',' || c == '(' || c == ')') c = ' ';
            }
            
            std::stringstream args(rest);
            std::vector<std::string> parts;
            std::string p;
            while (args >> p) parts.push_back(p);

            if (inst.op == OpCode::ADD || inst.op == OpCode::SUB || inst.op == OpCode::MUL || 
                inst.op == OpCode::DIV || inst.op == OpCode::REM || inst.op == OpCode::SLT || 
                inst.op == OpCode::AND || inst.op == OpCode::OR || inst.op == OpCode::XOR) {
                if (parts.size() >= 3) {
                    inst.dest = parseReg(parts[0]); inst.src1 = parseReg(parts[1]); inst.src2 = parseReg(parts[2]);
                }
            } else if (inst.op == OpCode::ADDI || inst.op == OpCode::SLTI || inst.op == OpCode::ANDI || 
                       inst.op == OpCode::ORI || inst.op == OpCode::XORI) {
                if (parts.size() >= 3) {
                    inst.dest = parseReg(parts[0]); inst.src1 = parseReg(parts[1]); inst.imm = parseReg(parts[2]);
                }
            } else if (inst.op == OpCode::LW) {
                if (parts.size() >= 3) {
                    inst.dest = parseReg(parts[0]); inst.imm = parseReg(parts[1]); inst.src1 = parseReg(parts[2]);
                }
            } else if (inst.op == OpCode::SW) {
                if (parts.size() >= 3) {
                    inst.src2 = parseReg(parts[0]); inst.imm = parseReg(parts[1]); inst.src1 = parseReg(parts[2]);
                }
            } else if (inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT || inst.op == OpCode::BLE) {
                if (parts.size() >= 3) {
                    inst.src1 = parseReg(parts[0]); inst.src2 = parseReg(parts[1]); inst.imm = parseReg(parts[2]);
                }
            } else if (inst.op == OpCode::J) {
                if (parts.size() >= 1) inst.imm = parseReg(parts[0]);
            }

            inst_memory.push_back(inst);
            current_pc++;
        }
    }

    void flush() {
        for(auto& unit : units) {
            for(auto& rs : unit.RS) rs.busy = false;
            unit.has_result = false; 
        }
        for(auto& rs : lsq->RS) rs.busy = false;
        lsq->has_result = false; 
        
        rob_count = 0; 
        rob_head = 0; 
        rob_tail = 0;
        
        for(int i = 0; i < (int)RAT.size(); i++) RAT[i] = -1;
        
        fetch_latch_valid = false;
        decode_stalled = false; 
        just_flushed = true;
    }

    void broadcastOnCDB() {
        for(auto& unit : units) {
            if(unit.has_result) {
                int tag = unit.result_rob_tag;
                int val = unit.result_value;
                
                ROB[tag].value = val;
                ROB[tag].exception = unit.has_exception;
                ROB[tag].ready = true;
                
                for(auto& u : units) {
                    for(auto& rs : u.RS) {
                        if(rs.busy && rs.Qj == tag) { rs.Vj = val; rs.Qj = -1; }
                        if(rs.busy && rs.Qk == tag) { rs.Vk = val; rs.Qk = -1; }
                    }
                }
                for(auto& rs : lsq->RS) {
                    if(rs.busy && rs.Qj == tag) { rs.Vj = val; rs.Qj = -1; }
                    if(rs.busy && rs.Qk == tag) { rs.Vk = val; rs.Qk = -1; }
                }
                unit.has_result = false; 
            }
        }
        
        if(lsq->has_result) {
            int tag = lsq->result_rob_tag;
            int val = lsq->result_value;
            
            ROB[tag].value = val;
            ROB[tag].exception = lsq->has_exception;
            ROB[tag].ready = true;
            
            for(auto& u : units) {
                for(auto& rs : u.RS) {
                    if(rs.busy && rs.Qj == tag) { rs.Vj = val; rs.Qj = -1; }
                    if(rs.busy && rs.Qk == tag) { rs.Vk = val; rs.Qk = -1; }
                }
            }
            for(auto& rs : lsq->RS) {
                if(rs.busy && rs.Qj == tag) { rs.Vj = val; rs.Qj = -1; }
                if(rs.busy && rs.Qk == tag) { rs.Vk = val; rs.Qk = -1; }
            }
            lsq->has_result = false;
        }
    }

    void stageFetch() {
        if (decode_stalled) return;

        if (pc < (int)inst_memory.size()) {
            fetch_latch = inst_memory[pc];
            fetch_latch_valid = true;

            if (fetch_latch.op == OpCode::BEQ || fetch_latch.op == OpCode::BNE || 
                fetch_latch.op == OpCode::BLT || fetch_latch.op == OpCode::BLE || fetch_latch.op == OpCode::J) {
                int predicted_target = bp.predict(pc, fetch_latch.imm, fetch_latch.op);
                fetch_latch.predicted_pc = predicted_target; 
                pc = predicted_target; 
            } else {
                pc++; 
                fetch_latch.predicted_pc = pc;
            }
        } else {
            fetch_latch_valid = false;
        }
    }

    void stageDecode() {
        if (!fetch_latch_valid) return;

        Instruction inst = fetch_latch;

        int target_unit_idx = -1;
        bool is_lsq = false;
        
        if (inst.op == OpCode::ADD || inst.op == OpCode::SUB || inst.op == OpCode::ADDI || inst.op == OpCode::SLT || inst.op == OpCode::SLTI) target_unit_idx = 0; 
        else if (inst.op == OpCode::MUL) target_unit_idx = 1; 
        else if (inst.op == OpCode::DIV || inst.op == OpCode::REM) target_unit_idx = 2; 
        else if (inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT || inst.op == OpCode::BLE || inst.op == OpCode::J) target_unit_idx = 3; 
        else if (inst.op == OpCode::AND || inst.op == OpCode::OR || inst.op == OpCode::XOR || inst.op == OpCode::ANDI || inst.op == OpCode::ORI || inst.op == OpCode::XORI) target_unit_idx = 4; 
        else if (inst.op == OpCode::LW || inst.op == OpCode::SW) is_lsq = true; 

        if (rob_count >= (int)ROB.size()) {
            decode_stalled = true; 
            return;
        }

        int available_rs = -1;
        if (is_lsq) {
            for (int i = 0; i < (int)lsq->RS.size(); i++) {
                if (!lsq->RS[i].busy) { available_rs = i; break; }
            }
        } else {
            for (int i = 0; i < (int)units[target_unit_idx].RS.size(); i++) {
                if (!units[target_unit_idx].RS[i].busy) { available_rs = i; break; }
            }
        }

        if (available_rs == -1) {
            decode_stalled = true; 
            return;
        }

        decode_stalled = false;

        int current_rob_idx = rob_tail;
        ROB[current_rob_idx].valid = true;
        ROB[current_rob_idx].ready = false;
        ROB[current_rob_idx].inst = inst;
        ROB[current_rob_idx].dest_arch_reg = inst.dest;
        ROB[current_rob_idx].exception = false;
        
        rob_predicted_pc[current_rob_idx] = inst.predicted_pc; 
        
        rob_tail = (rob_tail + 1) % ROB.size();
        rob_count++;

        RSEntry new_rs;
        new_rs.busy = true;
        new_rs.inst = inst;
        new_rs.dest_rob_tag = current_rob_idx;
        
        if (is_lsq) new_rs.executing_cycles = lsq->latency;
        else new_rs.executing_cycles = units[target_unit_idx].latency;

        if (inst.src1 != -1) {
            if (inst.src1 == 0) {
                new_rs.Vj = 0; new_rs.Qj = -1; 
            } else {
                int rat_val = RAT[inst.src1];
                if (rat_val == -1) {
                    new_rs.Vj = ARF[inst.src1]; new_rs.Qj = -1; 
                } else if (ROB[rat_val].ready) {
                    new_rs.Vj = ROB[rat_val].value; new_rs.Qj = -1; 
                } else {
                    new_rs.Qj = rat_val; 
                }
            }
        }

        if (inst.src2 != -1) {
            if (inst.src2 == 0) {
                new_rs.Vk = 0; new_rs.Qk = -1; 
            } else {
                int rat_val = RAT[inst.src2];
                if (rat_val == -1) {
                    new_rs.Vk = ARF[inst.src2]; new_rs.Qk = -1;
                } else if (ROB[rat_val].ready) {
                    new_rs.Vk = ROB[rat_val].value; new_rs.Qk = -1;
                } else {
                    new_rs.Qk = rat_val;
                }
            }
        }

        if (inst.dest != -1 && inst.dest != 0) {
            RAT[inst.dest] = current_rob_idx;
        }

        if (is_lsq) lsq->RS[available_rs] = new_rs;
        else units[target_unit_idx].RS[available_rs] = new_rs;

        fetch_latch_valid = false;
    }

    void stageExecuteAndBroadcast() {
        for(auto& unit : units) {
            bool unit_issued_this_cycle = false;
            for(auto& rs : unit.RS) {
                if(rs.busy && rs.Qj == -1 && rs.Qk == -1) {
                    
                    if (rs.executing_cycles == unit.latency) {
                        if (!unit_issued_this_cycle) {
                            rs.executing_cycles--;
                            unit_issued_this_cycle = true;
                        }
                    } else if (rs.executing_cycles > 0) {
                        rs.executing_cycles--;
                    }
                    
                    if(rs.executing_cycles == 0 && !unit.has_result) {
                        int val = 0; bool exc = false;
                        OpCode op = rs.inst.op;
                        int vj = rs.Vj;
                        int vk = (rs.inst.src2 == -1) ? rs.inst.imm : rs.Vk; 
                        
                        long long calc_val = 0;
                        long long vj_ll = vj;
                        long long vk_ll = vk;

                        if (op == OpCode::ADD || op == OpCode::ADDI) calc_val = vj_ll + vk_ll;
                        else if (op == OpCode::SUB) calc_val = vj_ll - vk_ll;
                        else if (op == OpCode::MUL) calc_val = vj_ll * vk_ll;
                        else if (op == OpCode::DIV) { if (vk == 0) exc = true; else calc_val = vj_ll / vk_ll; }
                        else if (op == OpCode::REM) { if (vk == 0) exc = true; else calc_val = vj_ll % vk_ll; }
                        else if (op == OpCode::SLT || op == OpCode::SLTI) calc_val = (vj < vk) ? 1 : 0;
                        else if (op == OpCode::AND || op == OpCode::ANDI) calc_val = vj & vk;
                        else if (op == OpCode::OR || op == OpCode::ORI) calc_val = vj | vk;
                        else if (op == OpCode::XOR || op == OpCode::XORI) calc_val = vj ^ vk;
                        
                        else if (op == OpCode::BEQ) calc_val = (vj == vk) ? 1 : 0;
                        else if (op == OpCode::BNE) calc_val = (vj != vk) ? 1 : 0;
                        else if (op == OpCode::BLT) calc_val = (vj < vk) ? 1 : 0;
                        else if (op == OpCode::BLE) calc_val = (vj <= vk) ? 1 : 0;
                        else if (op == OpCode::J) calc_val = 1; 

                        if ((op == OpCode::ADD || op == OpCode::ADDI || op == OpCode::SUB || op == OpCode::MUL) && 
                            (calc_val > 2147483647LL || calc_val < -2147483648LL)) {
                            exc = true;
                        }
                        val = (int)calc_val; 
                        
                        unit.result_value = val;
                        unit.result_rob_tag = rs.dest_rob_tag;
                        unit.has_exception = exc;
                        unit.has_result = true;
                        rs.busy = false; 
                    }
                }
            }
        }
        
        if (!lsq->has_result) {
            bool lsq_issued_this_cycle = false;
            bool lsq_blocked = false;
            int curr = rob_head;
            
            for (int i = 0; i < rob_count; i++) {
                if ((ROB[curr].inst.op == OpCode::LW || ROB[curr].inst.op == OpCode::SW) && !ROB[curr].ready) {
                    for (auto& rs : lsq->RS) {
                        if (rs.busy && rs.dest_rob_tag == curr) {
                            if (rs.executing_cycles == lsq->latency) {
                                if (rs.Qj == -1 && rs.Qk == -1 && !lsq_blocked && !lsq_issued_this_cycle) {
                                    lsq_issued_this_cycle = true;
                                    rs.executing_cycles--;
                                } else {
                                    lsq_blocked = true;
                                }
                            } else if (rs.executing_cycles > 0) {
                                rs.executing_cycles--;
                            }
                            
                            if (rs.executing_cycles == 0 && !lsq->has_result) {
                                int addr = rs.Vj + rs.inst.imm;
                                bool exc = false;
                                int val = 0;
                                
                                if (addr < 0 || addr >= (int)Memory.size()) {
                                    exc = true;
                                } else {
                                    if (rs.inst.op == OpCode::LW) {
                                        int forwarded_val = -1;
                                        bool found_forward = false;
                                        int search = rob_head;
                                        while (search != curr) {
                                            if (ROB[search].inst.op == OpCode::SW && ROB[search].dest_arch_reg == addr) {
                                                forwarded_val = ROB[search].value;
                                                found_forward = true;
                                            }
                                            search = (search + 1) % ROB.size();
                                        }
                                        val = found_forward ? forwarded_val : Memory[addr];
                                    } else if (rs.inst.op == OpCode::SW) {
                                        val = rs.Vk; 
                                        ROB[curr].dest_arch_reg = addr; 
                                    }
                                }
                                
                                lsq->result_value = val;
                                lsq->result_rob_tag = curr;
                                lsq->has_exception = exc;
                                lsq->has_result = true;
                                rs.busy = false; 
                            }
                            break; 
                        }
                    }
                }
                curr = (curr + 1) % ROB.size();
            }
        }
        
        broadcastOnCDB();
    }

    void stageCommit() {
        if(rob_count == 0) return;
        
        int head = rob_head;
        auto& head_entry = ROB[head];
        if(!head_entry.ready) return; 
        
        Instruction inst = head_entry.inst;
        
        if(head_entry.exception) {
            exception = true;
            pc = inst.pc; 
            flush();
            return;
        }
        
        if(inst.op == OpCode::SW) {
            int addr = head_entry.dest_arch_reg; 
            if (addr >= 0 && addr < (int)Memory.size()) {
                Memory[addr] = head_entry.value;
            }
        } else if (head_entry.dest_arch_reg != -1 && head_entry.dest_arch_reg != 0) {
            ARF[head_entry.dest_arch_reg] = head_entry.value;
        }
        
        if(inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT || 
           inst.op == OpCode::BLE || inst.op == OpCode::J) {
            
            bool taken = (head_entry.value == 1);
            int target_pc = taken ? (inst.pc + inst.imm) : (inst.pc + 1);
            int predicted_pc = rob_predicted_pc[head]; 
            bool was_correct = (predicted_pc == target_pc);
            
            bp.update(inst.pc, target_pc, taken, was_correct);
            
            if(!was_correct) {
                pc = target_pc; 
                flush();
                return;         
            }
        }
        
        if(inst.dest != -1 && inst.dest != 0) {
            if(RAT[inst.dest] == head) {
                RAT[inst.dest] = -1; 
            }
        }
        
        head_entry.valid = false;
        rob_head = (rob_head + 1) % ROB.size();
        rob_count--;
    }

    bool step() {
        if (exception) {
            clock_cycle++;
            return false;
        }
        if (rob_count == 0 && !fetch_latch_valid && pc >= (int)inst_memory.size()) {
            return false; 
        }
        
        clock_cycle++;
        just_flushed = false; 
        
        stageCommit();
        stageExecuteAndBroadcast();
        stageDecode();
        
        if (!just_flushed) {
            stageFetch(); 
        }

        return true; 
    }

    void dumpArchitecturalState() {
        std::cout << "\n=== ARCHITECTURAL STATE (CYCLE " << clock_cycle << ") ===\n";
        for (int i = 0; i < (int)ARF.size(); i++) {
            std::cout << "x" << i << ": " << std::setw(4) << ARF[i] << " | ";
            if ((i+1) % 8 == 0) std::cout << std::endl;
        }
        if (exception) {
            std::cout << "EXCEPTION raised by instruction " << pc + 1 << std::endl;
        }
        std::cout << "Branch Predictor Stats: " << bp.correct_predictions << "/" << bp.total_branches << " correct.\n";
    }
};
