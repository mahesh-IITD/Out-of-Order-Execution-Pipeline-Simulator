#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <map>
#include <sstream>

using namespace std;

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cerr << "Usage: ./compiler <filename.s>\n";
        return 1;
    }
    
    string filepath = argv[1];
    ifstream infile(filepath);
    if (!infile.is_open()) {
        cerr << "Error opening file: " << filepath << "\n";
        return 1;
    }

    vector<string> clean_lines;
    map<string, int> labels;
    vector<string> memory_data;
    int instruction_count = 0;

    string line;
    // Strip comments, collect memory data, map labels
    while (getline(infile, line)) {
        size_t comment_pos = line.find('#');
        if (comment_pos != string::npos) line = line.substr(0, comment_pos);

        size_t first = line.find_first_not_of(" \t\r\n");
        if (first == string::npos) continue;
        line = line.substr(first);
        size_t last = line.find_last_not_of(" \t\r\n");
        line = line.substr(0, last + 1);

        if (line.empty()) continue;

        if (line[0] == '.') {
            size_t colon = line.find(':');
            if (colon != string::npos) {
                string label = line.substr(1, colon - 1);
                labels[label] = memory_data.size();
                stringstream ss(line.substr(colon + 1));
                string val;
                while (ss >> val) memory_data.push_back(val);
            }
        } else if (line.back() == ':') {
            string label = line.substr(0, line.size() - 1);
            labels[label] = instruction_count;
        } else {
            clean_lines.push_back(line);
            instruction_count++;
        }
    }
    infile.close();

    //  Overwrite the file with processed instructn
    ofstream outfile(filepath);
    if (memory_data.size() > 0) {
        outfile << "MEM ";
        for (const auto& m : memory_data) outfile << m << " ";
        outfile << "\n";
    }

    int current_pc = 0;
    for (string& cl : clean_lines) {
        string temp = cl;
        for (char& c : temp) {
            if (c == ',' || c == '(' || c == ')') c = ' ';
        }
        
        stringstream ss(temp);
        vector<string> tokens;
        string t;
        while (ss >> t) tokens.push_back(t);

        if (tokens.empty()) continue;
        string op = tokens[0];

        // Replace textual labels with integer offsets
        for (size_t i = 1; i < tokens.size(); i++) {
            if (labels.count(tokens[i])) {
                if (op == "beq" || op == "bne" || op == "blt" || op == "ble" || op == "j") {
                    tokens[i] = to_string(labels[tokens[i]] - current_pc);
                } else if (op == "lw" || op == "sw") {
                    tokens[i] = to_string(labels[tokens[i]]);
                }
            }
        }

        if ((op == "lw" || op == "sw") && tokens.size() >= 4) {
            outfile << op << " " << tokens[1] << ", " << tokens[2] << "(" << tokens[3] << ")\n";
        } else {
            outfile << op;
            for (size_t i = 1; i < tokens.size(); i++) {
                outfile << (i == 1 ? " " : ", ") << tokens[i];
            }
            outfile << "\n";
        }
        current_pc++;
    }
    outfile.close();
    return 0;
}