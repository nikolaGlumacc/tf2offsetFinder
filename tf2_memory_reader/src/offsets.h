#pragma once
#include <cstdint>

namespace offsets {
    // Dynamically found offsets (updated by the offset dumper)
    inline uintptr_t dwEntityList = 0x0;
    inline uintptr_t dwLocalPlayer = 0x0;
    inline uintptr_t dwViewMatrix = 0x0;

    // Netvars (these are common and often stable, but may require manual verification)
    inline uintptr_t m_iHealth = 0x108; 
    inline uintptr_t m_iTeamNum = 0x128; 
    inline uintptr_t m_lifeState = 0x105; 
    inline uintptr_t m_vecOrigin = 0x4D4; 
    // Add other netvars as needed, e.g., m_vecViewOffset, m_angEyeAngles, etc.
}