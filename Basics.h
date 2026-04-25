#pragma once
#include <string>

enum class OpCode { ADD, SUB, ADDI, MUL, DIV, REM, LW, SW, BEQ, BNE, BLT, BLE, J, SLT, SLTI, AND, OR, XOR, ANDI, ORI, XORI };
enum class UnitType { ADDER, MULTIPLIER, DIVIDER, LOADSTORE, BRANCH, LOGIC };

struct Instruction {
    OpCode op;
    int dest;
    int src1;
    int src2;
    int imm;
    int pc;
    int predicted_pc;
};

struct ProcessorConfig {
    int num_regs = 32;
    int rob_size = 64;
    int mem_size = 1024;

    int logic_lat = 1;
    int add_lat = 2;
    int mul_lat = 4;
    int div_lat = 5;
    int mem_lat = 4;

    int logic_rs_size = 4;
    int adder_rs_size = 4;
    int mult_rs_size = 2;
    int div_rs_size = 2;
    int br_rs_size = 2;
    int lsq_rs_size = 32;
};

struct ROBEntry {
    // valid bit, ready bit, architectural register ID
    bool valid = false;       
    bool ready = false;       
    int dest_arch_reg = -1;   

    // other fields
    Instruction inst;         // Keep the original instruction for Commit stage
    int value = 0;            
    bool exception = false;   // Set to true if divide-by-zero or memory out-of-bounds occurs
};

struct RSEntry {
    // value, tag, ready ... for both operands
    int Vj = 0;              
    int Vk = 0;               
    int Qj = -1;              
    int Qk = -1;             
    
    // other fields as required
    bool busy = false;        
    Instruction inst;         
    int dest_rob_tag = -1;    
    int executing_cycles = 0; 
};