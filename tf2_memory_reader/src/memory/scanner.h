#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include "memory.h"

class PatternScanner {
public:
    static void ParseSignature(const std::string& signature, std::vector<uint8_t>& bytes, std::string& mask);
    
    // Returns offset from start of buffer
    static uintptr_t FindPattern(const std::vector<uint8_t>& buffer, const std::string& signature);
    
    // Resolve a RIP-relative address: reads int32 at (instructionAddress + offsetOffset),
    // then returns instructionAddress + instructionSize + that int32
    static uintptr_t ResolveRIP(Memory& mem, uintptr_t instructionAddress, int offsetOffset, int instructionSize);
    
    // Search for a UTF-8 string inside a memory dump, returns offset into buffer or 0
    static uintptr_t FindString(const std::vector<uint8_t>& buffer, const std::string& str);
    
    // Find a 64-bit pointer value inside a buffer
    static uintptr_t FindQword(const std::vector<uint8_t>& buffer, uintptr_t value);
};