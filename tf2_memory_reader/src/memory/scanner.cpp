#include "scanner.h"
#include <sstream>
#include <cstring>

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
        if (found) return i;
    }
    return 0;
}

uintptr_t PatternScanner::ResolveRIP(Memory& mem, uintptr_t instructionAddress, int offsetOffset, int instructionSize) {
    int32_t relativeOffset = mem.Read<int32_t>(instructionAddress + offsetOffset);
    if (!relativeOffset) return 0;
    return instructionAddress + instructionSize + relativeOffset;
}

uintptr_t PatternScanner::FindString(const std::vector<uint8_t>& buffer, const std::string& str) {
    if (str.empty() || buffer.size() < str.size()) return 0;
    
    const uint8_t* data = buffer.data();
    size_t bufSize = buffer.size();
    size_t strLen = str.size();
    
    for (size_t i = 0; i <= bufSize - strLen; ++i) {
        if (data[i] == (uint8_t)str[0]) {
            if (memcmp(data + i, str.c_str(), strLen) == 0) {
                // Make sure it's null-terminated (a real C string)
                if (i + strLen < bufSize && data[i + strLen] == 0) {
                    return i;
                }
            }
        }
    }
    return 0;
}

uintptr_t PatternScanner::FindQword(const std::vector<uint8_t>& buffer, uintptr_t value) {
    if (buffer.size() < 8) return 0;
    for (size_t i = 0; i <= buffer.size() - 8; ++i) {
        uintptr_t v;
        memcpy(&v, buffer.data() + i, 8);
        if (v == value) return i;
    }
    return 0;
}