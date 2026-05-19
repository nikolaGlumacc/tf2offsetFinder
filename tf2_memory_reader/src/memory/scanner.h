#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include "memory.h"

class PatternScanner {
public:
    static void ParseSignature(const std::string& signature, std::vector<uint8_t>& bytes, std::string& mask);
    static uintptr_t FindPattern(const std::vector<uint8_t>& buffer, const std::string& signature);
    static uintptr_t ResolveRIP(Memory& mem, uintptr_t instructionAddress, int offsetOffset, int instructionSize);
};
