#pragma once
#include <Windows.h>
#include <stdint.h>
#include <iostream>

// Enhanced memory reading utilities with error handling
namespace MemoryUtils {
    
    // Safe memory read with validation
    template <typename T>
    inline T SafeRead(HANDLE hProcess, uintptr_t address, const T& defaultValue = T()) {
        if (!hProcess || !address || address < 0x10000) {
            return defaultValue;
        }
        
        T value = defaultValue;
        SIZE_T bytesRead = 0;
        
        if (!ReadProcessMemory(hProcess, (LPCVOID)address, &value, sizeof(T), &bytesRead)) {
            return defaultValue;
        }
        
        if (bytesRead != sizeof(T)) {
            return defaultValue;
        }
        
        return value;
    }
    
    // Get entity from handle (weapon/entity list lookup)
    inline uintptr_t GetEntityFromHandle(HANDLE hProcess, uintptr_t entityListBase, DWORD handle) {
        if (!handle) return 0;
        
        uint32_t index = handle & 0xFFF;
        if (!index) return 0;
        
        uintptr_t entityAddr = SafeRead<uintptr_t>(hProcess, entityListBase + (index - 1) * 0x10);
        
        // Validate entity pointer
        if (!entityAddr || entityAddr < 0x10000) {
            return 0;
        }
        
        return entityAddr;
    }
    
    // Validate pointer is in reasonable range
    inline bool IsValidPointer(uintptr_t ptr) {
        return ptr && ptr >= 0x10000 && ptr < 0xFFFFFFFFFFFF;
    }
    
    // Validate player entity
    inline bool IsValidPlayer(HANDLE hProcess, uintptr_t entity) {
        if (!IsValidPointer(entity)) return false;
        
        const uintptr_t healthOffsets[] = { 0xA8, 0x19C };
        const uintptr_t teamOffsets[] = { 0xA4, 0xB0 };
        int health = -1;
        int team = -1;

        for (int i = 0; i < sizeof(healthOffsets) / sizeof(healthOffsets[0]); i++) {
            int value = SafeRead<int>(hProcess, entity + healthOffsets[i], -1);
            if (value > 0 && value <= 500) {
                health = value;
                break;
            }
        }

        for (int i = 0; i < sizeof(teamOffsets) / sizeof(teamOffsets[0]); i++) {
            int value = SafeRead<int>(hProcess, entity + teamOffsets[i], -1);
            if (value >= 2 && value <= 3) {
                team = value;
                break;
            }
        }

        return health > 0 && team >= 2 && team <= 3;
    }
    
    // Validate weapon entity
    inline bool IsValidWeapon(HANDLE hProcess, uintptr_t weapon) {
        if (!IsValidPointer(weapon)) return false;
        
        const uintptr_t itemDefOffsets[] = { 0x6B0, 0x4D8 };
        for (int i = 0; i < sizeof(itemDefOffsets) / sizeof(itemDefOffsets[0]); i++) {
            int weaponID = SafeRead<int>(hProcess, weapon + itemDefOffsets[i], -1);
            if (weaponID > 0 && weaponID < 20000) {
                return true;
            }
        }
        return false;
    }
}
