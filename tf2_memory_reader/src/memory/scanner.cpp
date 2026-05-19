#include "scanner.h"
#include <sstream>

void PatternScanner::ParseSignature(const std::string& signature, std::vector<uint8_t>& bytes, std::string& mask) {
    std::istringstream iss(signature);
    std::string word;
    while (iss >> word) {
        if (word == "?" || word == "??") {
            bytes.push_back(0);
            mask += "?";
        } else {
            bytes.push_back((uint8_t)std::strtoul(word.c_str(), nullptr, 16));
            mask += "x";
        }
    }
}

uintptr_t PatternScanner::FindPattern(const std::vector<uint8_t>& buffer, const std::string& signature) {
    std::vector<uint8_t> patternBytes;
    std::string mask;
    ParseSignature(signature, patternBytes, mask);

    size_t scanLength = mask.length();
    if (buffer.size() < scanLength || scanLength == 0) return 0;

    for (size_t i = 0; i <= buffer.size() - scanLength; ++i) {
        bool found = true;
        for (size_t j = 0; j < scanLength; ++j) {
            if (mask[j] == 'x' && patternBytes[j] != buffer[i + j]) {
                found = false;
                break;
            }
        }
        if (found) {
            return i; // Return relative offset from start of buffer
        }
    }
    return 0;
}

uintptr_t PatternScanner::ResolveRIP(Memory& mem, uintptr_t instructionAddress, int offsetOffset, int instructionSize) {
    // In x64, relative addresses are 32-bit offsets from the END of the instruction
    int32_t relativeOffset = mem.Read<int32_t>(instructionAddress + offsetOffset);
    if (!relativeOffset) return 0;
    return instructionAddress + instructionSize + relativeOffset;
}
