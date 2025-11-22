#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>
#include <windows.h>
#include <commdlg.h>
#include <regex>

struct Rule {
    std::string condition;
    int action;
    double strength;
    int success = 0;
    int failures = 0;
};

// Check if a rule condition matches a data input
bool matches(const std::string& cond, const std::string& data) {
    if (cond.size() != data.size()) return false;
    for (size_t i = 0; i < cond.size(); ++i) {
        if (cond[i] != '#' && cond[i] != data[i])
            return false;
    }
    return true;
}

// Multiplexer function: returns the correct action for a 6-bit input
int multiplexer6bit(const std::string& data) {
    int addr = (data[0] - '0') * 2 + (data[1] - '0'); // first 2 bits as address
    return data[2 + addr] - '0'; // select the addressed data bit
}

// Open file selection dialog and return selected path
std::string selectFile() {
    OPENFILENAMEW ofn;
    wchar_t szFile[260] = { 0 };

    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile) / sizeof(wchar_t);
    ofn.lpstrFilter = L"Text Files\0*.txt\0All Files\0*.*\0";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    ofn.lpstrTitle = L"Select Rule File";

    if (GetOpenFileNameW(&ofn) == TRUE) {
        int size_needed = WideCharToMultiByte(CP_UTF8, 0, szFile, -1, nullptr, 0, nullptr, nullptr);
        std::string filePath(size_needed, 0);
        WideCharToMultiByte(CP_UTF8, 0, szFile, -1, &filePath[0], size_needed, nullptr, nullptr);
        if (!filePath.empty() && filePath.back() == '\0') filePath.pop_back();
        return filePath;
    }
    return "";
}

// Parse a line in "ALL RULES" section
bool parseAllRulesLine(const std::string& line, Rule& rule) {
    // Format: Rule 1: Condition = 11###1, Action = 1, Strength = 30.0725
    std::regex re(R"(Rule\s*\d+:\s*Condition\s*=\s*(\S+),\s*Action\s*=\s*(\d+),\s*Strength\s*=\s*([0-9]*\.?[0-9]+))");
    std::smatch match;
    if (std::regex_match(line, match, re)) {
        rule.condition = match[1].str();
        rule.action = std::stoi(match[2].str());
        rule.strength = std::stod(match[3].str());
        return true;
    }
    return false;
}

// Set console text color
void setConsoleColor(WORD color) {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
}

int main() {
    std::string filepath = selectFile();
    if (filepath.empty()) {
        std::cerr << "No file selected.\n";
        return 1;
    }

    std::ifstream file(filepath);
    if (!file) {
        std::cerr << "Error opening file.\n";
        return 1;
    }

    std::vector<Rule> rules;
    std::string line;
    bool readingRules = false;

    while (std::getline(file, line)) {
        if (line.find("ALL RULES") != std::string::npos) {
            readingRules = true;
            continue;
        }

        if (readingRules) {
            Rule r;
            if (parseAllRulesLine(line, r)) {
                rules.push_back(r);
            }
        }
    }

    if (rules.empty()) {
        std::cerr << "No rules found in ALL RULES section.\n";
        return 1;
    }

    // Sort rules by strength descending for initial display
    std::sort(rules.begin(), rules.end(), [](const Rule& a, const Rule& b) {
        return a.strength > b.strength;
        });

    std::cout << "=== Rules (from ALL RULES section, sorted by strength) ===\n";
    for (size_t i = 0; i < rules.size(); ++i) {
        std::cout << "Rule " << i + 1
            << ": Condition = " << rules[i].condition
            << ", Action = " << rules[i].action
            << ", Strength = " << rules[i].strength
            << ", Success = 0, Failures = 0\n";
    }
    std::cout << "\n";

    // --- Collect rules per run ---
    struct Run {
        std::string data;
        std::vector<int> matchingRules;  // indices of matching rules
        int winner = -1;                 // index of winning rule
    };

    std::vector<Run> runs;

    for (int i = 0; i < 64; ++i) {
        std::string data;
        for (int b = 5; b >= 0; --b)
            data += ((i >> b) & 1) ? '1' : '0';

        int correct_output = multiplexer6bit(data);
        Run currentRun;
        currentRun.data = data;

        for (size_t r = 0; r < rules.size(); ++r) {
            if (matches(rules[r].condition, data)) {
                currentRun.matchingRules.push_back(r);
                if (rules[r].action == correct_output)
                    rules[r].success++;
                else
                    rules[r].failures++;
            }
        }

        // Determine winner by highest strength
        double max_strength = -1.0;
        for (size_t idx = 0; idx < currentRun.matchingRules.size(); ++idx) {
            int ruleIdx = currentRun.matchingRules[idx];
            if (rules[ruleIdx].strength > max_strength) {
                max_strength = rules[ruleIdx].strength;
                currentRun.winner = ruleIdx;
            }
        }

        runs.push_back(currentRun);
    }

    // --- Print all runs at the end ---
    for (size_t runNum = 0; runNum < runs.size(); ++runNum) {
        const Run& r = runs[runNum];
        std::cout << "\n=== Run " << (runNum + 1) << " (Data = " << r.data << ") ===\n";
        if (r.matchingRules.empty()) {
            std::cout << "No rule activated for this data input.\n";
            continue;
        }

        for (size_t i = 0; i < r.matchingRules.size(); ++i) {
            int ruleIdx = r.matchingRules[i];
            if ((int)ruleIdx == r.winner)
                setConsoleColor(10); // green for winner

            std::cout << "Rule " << ruleIdx + 1
                << ": Condition = " << rules[ruleIdx].condition
                << ", Action = " << rules[ruleIdx].action
                << ", Strength = " << rules[ruleIdx].strength
                << ", Success = " << rules[ruleIdx].success
                << ", Failures = " << rules[ruleIdx].failures
                << "\n";

            if ((int)ruleIdx == r.winner)
                setConsoleColor(7); // reset
        }
    }

    // Sort rules by strength descending
    std::sort(rules.begin(), rules.end(), [](const Rule& a, const Rule& b) {
        return a.strength > b.strength;
        });

    // Rule Performance Report
    std::cout << "\n=== Rule Performance Report (sorted by success & strength) ===\n";
    for (size_t i = 0; i < rules.size(); ++i) {
        if (rules[i].failures == 0 && rules[i].success > 0)
            setConsoleColor(9); // Blue for flawless rules

        std::cout << "Rule " << i + 1
            << ": Condition = " << rules[i].condition
            << ", Action = " << rules[i].action
            << ", Strength = " << rules[i].strength
            << ", Success = " << rules[i].success
            << ", Failures = " << rules[i].failures
            << "\n";

        if (rules[i].failures == 0 && rules[i].success > 0)
            setConsoleColor(7); // Reset color
    }

    return 0;
}
