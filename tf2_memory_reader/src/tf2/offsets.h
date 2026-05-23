#pragma once
#include <cstdint>

namespace offsets {
    inline uintptr_t dwEntityList      = 0x10833A8;
    inline uintptr_t dwLocalPlayer     = 0x1082ED8;
    inline uintptr_t dwViewMatrix      = 0x393F0C;
    inline bool      bViewMatrixDirect = true;

    inline uintptr_t m_iHealth      = 0x100;
    inline uintptr_t m_lifeState    = 0x25F;
    inline uintptr_t m_iTeamNum     = 0x120;
    inline uintptr_t m_vecOrigin    = 0x138;
    inline constexpr uintptr_t kEntityStride = 0x20;
}
