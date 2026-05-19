#include "Offsets.h"
#include "ProcMem.h"
#include "MemoryUtils.h"
#include <fstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <string>
#include <sstream>
#include <algorithm>
#include <ctime>
#include <cmath>
#include <iomanip>
#include <tlhelp32.h>

using std::cout;
using std::endl;
using std::uppercase;
using std::hex;

ProcMem Mem;
HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
bool close = false;

bool IsProcessRunning(const char* processName) {
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);
    if (Process32First(snapshot, &entry) == TRUE) {
        while (Process32Next(snapshot, &entry) == TRUE) {
            if (strcmp(entry.szExeFile, processName) == 0) {
                CloseHandle(snapshot);
                return true;
            }
        }
    }
    CloseHandle(snapshot);
    return false;
}

struct Vector3 {
    float x, y, z;
};

struct BackstabCheck {
    bool hasKnife;
    bool ready;
    bool flagReady;
    bool geometryReady;
    int weaponID;
    uintptr_t flagOffset;
    float targetDistance;
};

struct WeaponLookup {
    uintptr_t entity;
    uintptr_t handleOffset;
    int weaponID;
};

struct Matrix4x4 {
    float m[4][4];
};

float Dot2D(const Vector3& a, const Vector3& b) {
    return a.x * b.x + a.y * b.y;
}

float Length2D(const Vector3& v) {
    return sqrtf(v.x * v.x + v.y * v.y);
}

bool Normalize2D(Vector3& v) {
    float len = Length2D(v);
    if (len < 0.001f || !std::isfinite(len)) return false;
    v.x /= len;
    v.y /= len;
    v.z = 0.0f;
    return true;
}

Vector3 YawToForward(float yawDegrees) {
    const float radians = yawDegrees * 0.01745329252f;
    Vector3 forward = { cosf(radians), sinf(radians), 0.0f };
    return forward;
}

bool IsReasonableOrigin(const Vector3& pos) {
    return std::isfinite(pos.x) && std::isfinite(pos.y) && std::isfinite(pos.z)
        && fabsf(pos.x) < 30000.0f && fabsf(pos.y) < 30000.0f && fabsf(pos.z) < 30000.0f;
}

bool TryReadVector3(uintptr_t entity, const uintptr_t* offsets, int count, Vector3& out) {
    for (int i = 0; i < count; i++) {
        Vector3 value = Mem.Read<Vector3>(entity + offsets[i]);
        if (IsReasonableOrigin(value)) {
            out = value;
            return true;
        }
    }
    return false;
}

int ReadFirstReasonableInt(uintptr_t entity, const uintptr_t* offsets, int count, int minValue, int maxValue, int fallback) {
    for (int i = 0; i < count; i++) {
        int value = Mem.Read<int>(entity + offsets[i]);
        if (value >= minValue && value <= maxValue) return value;
    }
    return fallback;
}

bool IsKnifeItemDefinition(int weaponID) {
    const int TF_WEAPON_KNIFE = 7;
    switch (weaponID) {
    case TF_WEAPON_KNIFE: // TF2 weapon-type enum value from CTFWeaponBase.
    case 4:
    case 194:
    case 225:
    case 356:
    case 461:
    case 574:
    case 638:
    case 649:
    case 665:
    case 727:
    case 794:
    case 803:
    case 883:
    case 892:
    case 901:
    case 910:
    case 959:
    case 968:
    case 423:
    case 1071:
    case 15062:
    case 15094:
    case 15095:
    case 15096:
    case 15118:
    case 15119:
    case 15143:
    case 15144:
    case 30758:
        return true;
    default:
        return false;
    }
}

int ReadWeaponID(uintptr_t weapon) {
    const uintptr_t itemDefOffsets[] = {
        0x6B0, // DT_EconEntity + m_AttributeManager + m_Item + m_iItemDefinitionIndex in VDC 2024 netprop dump
        0x4D8  // older external references
    };
    return ReadFirstReasonableInt(weapon, itemDefOffsets, sizeof(itemDefOffsets) / sizeof(itemDefOffsets[0]), 1, 20000, -1);
}

int ReadRawItemDefAt(uintptr_t weapon, uintptr_t offset) {
    return Mem.Read<int>(weapon + offset);
}

bool IsValidPlayerEntity(uintptr_t entity) {
    if (!entity || entity < 0x10000) return false;
    const uintptr_t healthOffsets[] = { 0xA8, 0x19C };
    const uintptr_t teamOffsets[] = { 0xA4, 0xB0 };
    const uintptr_t originOffsets[] = { 0x46C, 0x364, 0x260 };

    int health = ReadFirstReasonableInt(entity, healthOffsets, sizeof(healthOffsets) / sizeof(healthOffsets[0]), 1, 500, -1);
    if (health <= 0 || health > 500) return false;
    int team = ReadFirstReasonableInt(entity, teamOffsets, sizeof(teamOffsets) / sizeof(teamOffsets[0]), 2, 3, -1);
    if (team < 2 || team > 3) return false;
    Vector3 pos = {};
    if (!TryReadVector3(entity, originOffsets, sizeof(originOffsets) / sizeof(originOffsets[0]), pos)) return false;
    return true;
}

bool IsValidEntityListArray(uintptr_t listBase) {
    if (!listBase || listBase < 0x10000) return false;
    int validCount = 0;
    const int maxEntries = 64;
    uintptr_t localPlayer = 0;
    if (Offset.dwClient && Offset.dwLocalPlayer) {
        localPlayer = Mem.Read<uintptr_t>(Offset.dwClient + Offset.dwLocalPlayer);
    }

    for (int i = 0; i < maxEntries; i++) {
        uintptr_t entity = Mem.Read<uintptr_t>(listBase + i * 0x10);
        if (localPlayer && entity == localPlayer) return true;
        if (IsValidPlayerEntity(entity)) {
            validCount++;
            if (validCount >= 2) return true;
        }
    }
    return false;
}

uintptr_t GetEntityListBase() {
    if (!Offset.dwClient || !Offset.dwEntityList) return 0;

    uintptr_t listBase = Mem.Read<uintptr_t>(Offset.dwClient + Offset.dwEntityList);
    if (MemoryUtils::IsValidPointer(listBase)) return listBase;

    return Offset.dwClient + Offset.dwEntityList;
}

bool IsValidClientPointerOffset(uintptr_t offset, bool listCheck) {
    if (!offset || offset + sizeof(uintptr_t) >= Offset.dwClientSize) return false;
    uintptr_t candidate = Mem.Read<uintptr_t>(Offset.dwClient + offset);
    if (!MemoryUtils::IsValidPointer(candidate)) return false;
    return listCheck ? IsValidEntityListArray(candidate) : IsValidPlayerEntity(candidate);
}

uintptr_t FindKnownClientPointerOffset(const uintptr_t* offsets, int count, bool listCheck, const char* label) {
    cout << "  Checking known " << label << " candidates..." << endl;
    for (int i = 0; i < count; i++) {
        if (IsValidClientPointerOffset(offsets[i], listCheck)) {
            cout << "  Found valid " << label << " at client.dll + 0x" << std::hex << offsets[i] << std::dec << endl;
            return offsets[i];
        }
    }
    return 0;
}

void PrintProgressBar(DWORD current, DWORD total, const char* label = "") {
    if (total == 0) return;
    int barWidth = 30;
    float progress = (float)current / total;
    int filled = (int)(barWidth * progress);
    
    SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_CYAN);
    cout << "\r" << label << " [";
    for (int i = 0; i < barWidth; i++) {
        if (i < filled) cout << "=";
        else cout << " ";
    }
    cout << "] " << (int)(progress * 100) << "% (" << std::dec << (current / 0x100000) << "MB/" << (total / 0x100000) << "MB)     ";
    SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_WHITE);
    cout << std::flush;
}

uintptr_t GetRipRelativeAddress(uintptr_t instructionAddress) {
    int32_t displacement = Mem.Read<int32_t>(instructionAddress + 3);
    return instructionAddress + 7 + displacement;
}

uintptr_t GetAbsoluteAddress(uintptr_t instructionAddress) {
    return Mem.Read<uintptr_t>(instructionAddress + 2);
}

uintptr_t FindGlobalPointerOffset(uintptr_t moduleBase, DWORD moduleSize, const BYTE* signature, const char* mask, bool listCheck) {
    uintptr_t current = 0;
    int matchesChecked = 0;
    const int maxMatches = 512;
    while (current + 7 < moduleSize) {
        uintptr_t found = Mem.FindSignature(moduleBase + current, moduleSize - current, (BYTE*)signature, (char*)mask);
        if (!found) break;
        matchesChecked++;
        if (matchesChecked > maxMatches) break;

        uintptr_t pointerAddr = 0;
        bool canReadTarget = false;
        uintptr_t target = 0;

        BYTE first = Mem.Read<BYTE>(found);
        BYTE second = Mem.Read<BYTE>(found + 1);
        if (first == 0x48 && second == 0x8B) {
            pointerAddr = GetRipRelativeAddress(found);
            canReadTarget = true;
        } else if (first == 0x48 && second == 0xA1) {
            pointerAddr = GetAbsoluteAddress(found);
            canReadTarget = true;
        } else if (first == 0x48 && second == 0x8D) {
            pointerAddr = GetRipRelativeAddress(found);
            canReadTarget = true;
        }

        if (canReadTarget && pointerAddr) {
            if (pointerAddr >= moduleBase && pointerAddr < moduleBase + moduleSize) {
                target = Mem.Read<uintptr_t>(pointerAddr);
                if (target && (listCheck ? IsValidEntityListArray(target) : IsValidPlayerEntity(target))) {
                    return pointerAddr - moduleBase;
                }
            }
        }

        current = (found - moduleBase) + 1;
    }
    return 0;
}

uintptr_t FindLocalPlayerCandidate() {
    cout << "Searching client.dll for local player pointer..." << endl;
    const uintptr_t knownLocalPlayerOffsets[] = { 0xB00F30, 0xB00EF0, 0xB00E70, 0xAFEF30 };
    uintptr_t known = FindKnownClientPointerOffset(knownLocalPlayerOffsets, sizeof(knownLocalPlayerOffsets) / sizeof(knownLocalPlayerOffsets[0]), false, "local player");
    if (known) return known;

    cout << "  Trying bounded signature patterns..." << endl;
    
    static const BYTE patterns[][7] = {
        { 0x48, 0x8B, 0x05, 0x00, 0x00, 0x00, 0x00 },
        { 0x48, 0x8B, 0x0D, 0x00, 0x00, 0x00, 0x00 },
        { 0x48, 0x8B, 0x15, 0x00, 0x00, 0x00, 0x00 },
        { 0x48, 0x8B, 0x1D, 0x00, 0x00, 0x00, 0x00 }
    };
    const char* mask = "xxx????";
    int patternIdx = 0;
    for (auto& pat : patterns) {
        cout << "    Pattern " << patternIdx << "..." << std::flush;
        uintptr_t result = FindGlobalPointerOffset(Offset.dwClient, Offset.dwClientSize, pat, mask, false);
        cout << " (result: 0x" << std::hex << result << std::dec << ")" << endl;
        if (result) {
            cout << "Found local player pointer via RIP-relative pattern." << endl;
            return result;
        }
        patternIdx++;
    }

    cout << "  No signature match, starting full scan..." << endl;
    const DWORD maxSearch = std::min< DWORD >(Offset.dwClientSize, 0x02000000);
    cout << "  Scanning memory (total size: " << maxSearch / 0x100000 << "MB)..." << endl;
    int dotCounter = 0;
    
    for (DWORD off = 0; off + sizeof(uintptr_t) < maxSearch; off += 0x8) {
        dotCounter++;
        
        // Print a dot every 4096 iterations
        if (dotCounter >= 4096) {
            cout << "." << std::flush;
            dotCounter = 0;
        }
        
        uintptr_t candidate = Mem.Read<uintptr_t>(Offset.dwClient + off);
        if (IsValidPlayerEntity(candidate)) {
            cout << "\n\nFound local player pointer by memory scan at client.dll + 0x" << std::hex << off << std::dec << endl;
            return off;
        }
    }
    cout << "\n  Scan complete - no local player found" << endl;
    return 0;
}

uintptr_t FindEntityListCandidate() {
    cout << "Searching client.dll for entity list pointer..." << endl;
    const uintptr_t knownEntityListOffsets[] = { 0x1120690, 0x10F5BB8, 0xDEC8D8, 0xDEC898, 0xDEC818, 0xDEB8D8 };
    uintptr_t known = FindKnownClientPointerOffset(knownEntityListOffsets, sizeof(knownEntityListOffsets) / sizeof(knownEntityListOffsets[0]), true, "entity list");
    if (known) return known;

    cout << "  Trying bounded signature patterns..." << endl;
    
    static const BYTE patterns[][7] = {
        { 0x48, 0x8B, 0x05, 0x00, 0x00, 0x00, 0x00 },
        { 0x48, 0x8B, 0x0D, 0x00, 0x00, 0x00, 0x00 },
        { 0x48, 0x8B, 0x15, 0x00, 0x00, 0x00, 0x00 },
        { 0x48, 0x8B, 0x1D, 0x00, 0x00, 0x00, 0x00 }
    };
    const char* mask = "xxx????";
    int patternIdx = 0;
    for (auto& pat : patterns) {
        cout << "    Pattern " << patternIdx << "..." << std::flush;
        uintptr_t result = FindGlobalPointerOffset(Offset.dwClient, Offset.dwClientSize, pat, mask, true);
        cout << " (result: 0x" << std::hex << result << std::dec << ")" << endl;
        if (result) {
            cout << "Found entity list pointer via RIP-relative pattern." << endl;
            return result;
        }
        patternIdx++;
    }

    cout << "  No signature match, starting full scan..." << endl;
    uintptr_t base = Offset.dwClient;
    DWORD size = Offset.dwClientSize;
    const DWORD step = 0x8;
    const DWORD maxSearch = std::min< DWORD >(size, 0x02000000);
    cout << "  Scanning memory (total size: " << maxSearch / 0x100000 << "MB)..." << endl;
    int dotCounter = 0;
    
    for (DWORD off = 0; off + sizeof(uintptr_t) < maxSearch; off += step) {
        dotCounter++;
        
        // Print a dot every 4096 iterations
        if (dotCounter >= 4096) {
            cout << "." << std::flush;
            dotCounter = 0;
        }
        
        uintptr_t candidate = Mem.Read<uintptr_t>(base + off);
        if (IsValidEntityListArray(candidate)) {
            cout << "\n\nFound entity list pointer by memory scan at client.dll + 0x" << std::hex << off << std::dec << endl;
            return off;
        }
    }
    cout << "\n  Scan complete - no entity list found" << endl;
    return 0;
}

bool IsValidViewMatrix(uintptr_t address) {
    Matrix4x4 matrix;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            matrix.m[i][j] = Mem.Read<float>(address + i * 16 + j * 4);
            if (!std::isfinite(matrix.m[i][j])) return false;
        }
    }
    if (fabsf(matrix.m[3][3] - 1.0f) > 0.1f) return false;
    if (fabsf(matrix.m[3][0]) > 0.1f || fabsf(matrix.m[3][1]) > 0.1f || fabsf(matrix.m[3][2]) > 0.1f) return false;
    if (fabsf(matrix.m[0][0]) < 0.1f || fabsf(matrix.m[1][1]) < 0.1f || fabsf(matrix.m[2][2]) < 0.1f) return false;
    return true;
}

uintptr_t FindViewMatrixCandidate() {
    cout << "Searching engine.dll for view matrix..." << endl;
    uintptr_t base = Offset.dwEngine;
    DWORD size = Offset.dwEngineSize;
    const DWORD step = 0x4;
    cout << "  Scanning memory (total size: " << size / 0x100000 << "MB)..." << endl;
    int dotCounter = 0;

    for (DWORD off = 0; off + sizeof(Matrix4x4) < size; off += step) {
        dotCounter++;
        
        // Print a dot every 8192 iterations
        if (dotCounter >= 8192) {
            cout << "." << std::flush;
            dotCounter = 0;
        }
        
        if (IsValidViewMatrix(base + off)) {
            cout << "\n\nFound view matrix candidate at engine.dll + 0x" << std::hex << off << std::dec << endl;
            return off;
        }
    }
    cout << "\n  Scan complete - no view matrix found" << endl;
    return 0;
}

bool AskForHexOffset(const char* prompt, uintptr_t& offset) {
    char input[64] = {0};
    cout << prompt << " (hex) or 0 to skip: ";
    std::cin >> input;
    if (input[0] == '\0' || strcmp(input, "0") == 0) return false;
    offset = (uintptr_t)strtoull(input, nullptr, 16);
    return offset != 0;
}



uintptr_t ResolveEntityFromHandle(DWORD handle, bool weaponOnly);

WeaponLookup GetActiveWeapon(uintptr_t localPlayer) {
    WeaponLookup lookup = {};
    if (!MemoryUtils::IsValidPointer(localPlayer)) return lookup;
    
    // Try multiple known handle offsets for active weapon
    const uintptr_t handleOffsets[] = { 0x9E8, 0x2F28, 0x2F18, 0x2F08, 0x2EE8, 0x2EF8, 0xCF8, 0xDB8 };
    for (uintptr_t off : handleOffsets) {
        DWORD handle = Mem.Read<DWORD>(localPlayer + off);
        if (!handle) continue;
        
        uintptr_t result = ResolveEntityFromHandle(handle, true);
        if (MemoryUtils::IsValidWeapon(Mem.GetHandle(), result)) {
            lookup.entity = result;
            lookup.handleOffset = off;
            lookup.weaponID = ReadWeaponID(result);
            return lookup;
        }
    }
    return lookup;
}

uintptr_t GetActiveWeaponEntity(uintptr_t localPlayer) {
    return GetActiveWeapon(localPlayer).entity;
}

uintptr_t ResolveEntityFromHandle(DWORD handle, bool weaponOnly) {
    if (!handle) return 0;

    uint32_t index = handle & 0xFFF;
    if (!index) return 0;

    const uintptr_t entityListBase = GetEntityListBase();
    if (!MemoryUtils::IsValidPointer(entityListBase)) return 0;
    const uintptr_t strides[] = { 0x10, 0x20, 0x18, 0x8 };
    const int indexAdjustments[] = { -1, 0 };

    for (int a = 0; a < sizeof(indexAdjustments) / sizeof(indexAdjustments[0]); a++) {
        int adjustedIndex = (int)index + indexAdjustments[a];
        if (adjustedIndex < 0) continue;

        for (int s = 0; s < sizeof(strides) / sizeof(strides[0]); s++) {
            uintptr_t entity = Mem.Read<uintptr_t>(entityListBase + adjustedIndex * strides[s]);
            if (!MemoryUtils::IsValidPointer(entity)) continue;
            if (weaponOnly) {
                if (MemoryUtils::IsValidWeapon(Mem.GetHandle(), entity)) return entity;
            } else {
                return entity;
            }
        }
    }

    return 0;
}

WeaponLookup FindKnifeInInventory(uintptr_t localPlayer) {
    WeaponLookup lookup = {};
    if (!MemoryUtils::IsValidPointer(localPlayer)) return lookup;

    const uintptr_t weaponArrayOffsets[] = {
        0x928, // m_hMyWeapons in VDC 2024 netprop dump
        0x2DF8,
        0x2E08,
        0x2E18
    };

    for (uintptr_t baseOffset : weaponArrayOffsets) {
        for (int slot = 0; slot < 16; slot++) {
            DWORD handle = Mem.Read<DWORD>(localPlayer + baseOffset + slot * sizeof(DWORD));
            if (!handle) continue;

            uintptr_t entity = ResolveEntityFromHandle(handle, true);
            if (!MemoryUtils::IsValidWeapon(Mem.GetHandle(), entity)) continue;

            int weaponID = ReadWeaponID(entity);
            if (IsKnifeItemDefinition(weaponID)) {
                lookup.entity = entity;
                lookup.handleOffset = baseOffset + slot * sizeof(DWORD);
                lookup.weaponID = weaponID;
                return lookup;
            }
        }
    }

    return lookup;
}

std::string BuildWeaponInventorySummary(uintptr_t localPlayer) {
    std::ostringstream out;
    const uintptr_t weaponArrayOffsets[] = { 0x928, 0x2DF8, 0x2E08, 0x2E18 };
    bool foundAny = false;

    for (uintptr_t baseOffset : weaponArrayOffsets) {
        bool printedBase = false;
        for (int slot = 0; slot < 16; slot++) {
            DWORD handle = Mem.Read<DWORD>(localPlayer + baseOffset + slot * sizeof(DWORD));
            if (!handle) continue;

            uintptr_t entity = ResolveEntityFromHandle(handle, true);
            if (!MemoryUtils::IsValidPointer(entity)) continue;

            int itemDef = ReadWeaponID(entity);
            int raw6B0 = ReadRawItemDefAt(entity, 0x6B0);
            int raw4D8 = ReadRawItemDefAt(entity, 0x4D8);
            if (!printedBase) {
                if (foundAny) out << " | ";
                out << "base 0x" << std::hex << baseOffset << std::dec << ": ";
                printedBase = true;
            } else {
                out << ", ";
            }

            out << "s" << slot << "=id" << itemDef
                << "(6B0=" << raw6B0 << ",4D8=" << raw4D8 << ")";
            foundAny = true;
        }
    }

    if (!foundAny) {
        out << "no valid weapon handles found in candidate m_hMyWeapons arrays";
    }

    return out.str();
}

bool ReadBackstabReadyFlag(uintptr_t activeWeapon, uintptr_t& matchedOffset) {
    const uintptr_t flagOffsets[] = {
        0xC5C, // older public DT_TFWeaponKnife dumps
        0xC64, // older hard-coded reference; now adjacent to knife timing in some dumps
        0xB90  // very old pre-x64 references
    };

    for (int i = 0; i < sizeof(flagOffsets) / sizeof(flagOffsets[0]); i++) {
        BYTE value = Mem.Read<BYTE>(activeWeapon + flagOffsets[i]);
        if (value == 1) {
            matchedOffset = flagOffsets[i];
            return true;
        }
    }

    matchedOffset = 0;
    return false;
}

bool IsEnemyPlayer(uintptr_t entity, uintptr_t localPlayer) {
    const uintptr_t teamOffsets[] = { 0xA4, 0xB0 };
    const uintptr_t healthOffsets[] = { 0xA8, 0x19C };

    int localTeam = ReadFirstReasonableInt(localPlayer, teamOffsets, sizeof(teamOffsets) / sizeof(teamOffsets[0]), 2, 3, -1);
    int entityTeam = ReadFirstReasonableInt(entity, teamOffsets, sizeof(teamOffsets) / sizeof(teamOffsets[0]), 2, 3, -1);
    int health = ReadFirstReasonableInt(entity, healthOffsets, sizeof(healthOffsets) / sizeof(healthOffsets[0]), 1, 500, -1);

    return localTeam >= 2 && entityTeam >= 2 && localTeam != entityTeam && health > 0;
}

bool TryReadFacing(uintptr_t entity, Vector3& forward) {
    const uintptr_t angleOffsets[] = {
        0x478, // m_angRotation in the VDC 2024 netprop dump
        0x370  // older m_angRotation references
    };

    for (int i = 0; i < sizeof(angleOffsets) / sizeof(angleOffsets[0]); i++) {
        Vector3 angles = Mem.Read<Vector3>(entity + angleOffsets[i]);
        if (std::isfinite(angles.y) && fabsf(angles.y) <= 360.0f) {
            forward = YawToForward(angles.y);
            return true;
        }
    }
    return false;
}

bool IsGeometricBackstabCandidate(uintptr_t localPlayer, uintptr_t target, float& distance) {
    const uintptr_t originOffsets[] = {
        0x46C, // m_vecOrigin in the VDC 2024 netprop dump
        0x364, // older DT_BaseEntity references
        0x260  // legacy project reference
    };

    Vector3 localPos = {};
    Vector3 targetPos = {};
    Vector3 localForward = {};
    Vector3 targetForward = {};

    if (!TryReadVector3(localPlayer, originOffsets, sizeof(originOffsets) / sizeof(originOffsets[0]), localPos)) return false;
    if (!TryReadVector3(target, originOffsets, sizeof(originOffsets) / sizeof(originOffsets[0]), targetPos)) return false;
    if (!TryReadFacing(localPlayer, localForward)) return false;
    if (!TryReadFacing(target, targetForward)) return false;

    Vector3 targetToLocal = { localPos.x - targetPos.x, localPos.y - targetPos.y, 0.0f };
    distance = Length2D(targetToLocal);
    if (distance > 105.0f) return false;
    if (!Normalize2D(targetToLocal)) return false;

    Vector3 localToTarget = { -targetToLocal.x, -targetToLocal.y, 0.0f };

    const float behindTargetDot = Dot2D(targetForward, targetToLocal);
    const float localFacingTargetDot = Dot2D(localForward, localToTarget);

    return behindTargetDot < -0.45f && localFacingTargetDot > 0.50f;
}

bool HasGeometricBackstabTarget(uintptr_t localPlayer, float& bestDistance) {
    bestDistance = 0.0f;
    bool found = false;
    uintptr_t entityListBase = GetEntityListBase();
    if (!MemoryUtils::IsValidPointer(entityListBase)) return false;

    for (int i = 1; i <= 64; i++) {
        uintptr_t entity = Mem.Read<uintptr_t>(entityListBase + i * 0x10);
        if (!MemoryUtils::IsValidPointer(entity) || entity == localPlayer) continue;
        if (!IsEnemyPlayer(entity, localPlayer)) continue;

        float distance = 0.0f;
        if (IsGeometricBackstabCandidate(localPlayer, entity, distance)) {
            if (!found || distance < bestDistance) {
                bestDistance = distance;
                found = true;
            }
        }
    }

    return found;
}

BackstabCheck EvaluateBackstab(uintptr_t localPlayer, uintptr_t activeWeapon) {
    BackstabCheck check = {};
    check.weaponID = ReadWeaponID(activeWeapon);
    check.hasKnife = IsKnifeItemDefinition(check.weaponID);

    if (!check.hasKnife) {
        return check;
    }

    check.flagReady = ReadBackstabReadyFlag(activeWeapon, check.flagOffset);
    check.geometryReady = HasGeometricBackstabTarget(localPlayer, check.targetDistance);
    check.ready = check.flagReady || check.geometryReady;
    return check;
}

bool WorldToScreen(Vector3 pos, Vector3& screen, Matrix4x4 matrix, int width, int height) {
    float w = matrix.m[3][0] * pos.x + matrix.m[3][1] * pos.y + matrix.m[3][2] * pos.z + matrix.m[3][3];
    if (w < 0.01f) return false;
    screen.x = (matrix.m[0][0] * pos.x + matrix.m[0][1] * pos.y + matrix.m[0][2] * pos.z + matrix.m[0][3]) / w;
    screen.y = (matrix.m[1][0] * pos.x + matrix.m[1][1] * pos.y + matrix.m[1][2] * pos.z + matrix.m[1][3]) / w;
    screen.x = (width / 2) * (1 + screen.x);
    screen.y = (height / 2) * (1 - screen.y);
    return true;
}

LRESULT CALLBACK ESPProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

void CreateESP() {
    WNDCLASS wc = {0};
    wc.lpfnWndProc = ESPProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = "ESPClass";
    RegisterClass(&wc);
    RECT rect;
    HWND tf2Window = FindWindowA(NULL, "Team Fortress 2");
    if (!tf2Window) {
        MessageBoxA(NULL, "Could not find the TF2 window for ESP overlay.", "ESP Error", MB_OK | MB_ICONERROR);
        return;
    }
    GetWindowRect(tf2Window, &rect);
    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;
    HWND hwnd = CreateWindowEx(WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED, "ESPClass", "ESP", WS_POPUP, rect.left, rect.top, width, height, NULL, NULL, GetModuleHandle(NULL), NULL);
    SetLayeredWindowAttributes(hwnd, RGB(0,0,0), 0, LWA_COLORKEY);
    ShowWindow(hwnd, SW_SHOW);
    if (!Offset.dwLocalPlayer || !Offset.dwEntityList || !Offset.dwViewMatrix) {
        MessageBoxA(NULL, "Missing key offsets for ESP. Ensure dwLocalPlayer, dwEntityList, and dwViewMatrix are valid.", "ESP Error", MB_OK | MB_ICONERROR);
        return;
    }
    UpdateWindow(hwnd);
    MSG msg;
    while (true) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                return;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        HDC hdc = GetDC(hwnd);
        RECT clientRect;
        GetClientRect(hwnd, &clientRect);
        FillRect(hdc, &clientRect, (HBRUSH)GetStockObject(BLACK_BRUSH));
        // read matrix
        Matrix4x4 matrix;
        uintptr_t matrixAddr = Offset.dwEngine + Offset.dwViewMatrix;
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) matrix.m[i][j] = Mem.Read<float>(matrixAddr + i*16 + j*4);
        // read players
        uintptr_t localPlayer = Mem.Read<uintptr_t>(Offset.dwClient + Offset.dwLocalPlayer);
        uintptr_t entityListBase = GetEntityListBase();
        if (!MemoryUtils::IsValidPointer(entityListBase)) {
            ReleaseDC(hwnd, hdc);
            Sleep(16);
            continue;
        }
        for (int i = 1; i < 32; i++) {
            uintptr_t entity = Mem.Read<uintptr_t>(entityListBase + i * 0x10);
            if (!entity || entity == localPlayer) continue;
            int health = Mem.Read<int>(entity + 0xA8); // m_iHealth
            if (health <= 0) continue;
            Vector3 pos = Mem.Read<Vector3>(entity + 0x260); // m_vecOrigin
            Vector3 screen;
            if (WorldToScreen(pos, screen, matrix, width, height)) {
                HBRUSH brush = CreateSolidBrush(RGB(255,0,0));
                RECT box = { (int)screen.x - 10, (int)screen.y - 10, (int)screen.x + 10, (int)screen.y + 10 };
                FillRect(hdc, &box, brush);
                DeleteObject(brush);
            }
        }
        ReleaseDC(hwnd, hdc);
        Sleep(16);
    }
}

void PrintOffset(char* gname, uintptr_t offset) {

	SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_WHITE);
	cout << gname << " : ";
	if (!offset) {
		SetConsoleTextAttribute(hConsole, FOREGROUND_RED);
		cout << "NOT FOUND" << endl;
		SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_WHITE);
		return;
	}
	SetConsoleTextAttribute(hConsole, FOREGROUND_GREEN);
	cout << "0x";
	cout << hex << uppercase << (unsigned long long)offset << endl;
	cout << std::dec;
	SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_WHITE);
}

void Save() {
	std::ofstream saveF; 

	saveF.open("tf2_offsets.txt"); // Defines the file

	time_t theTime = time(NULL);
	struct tm aTime;
	localtime_s(&aTime, &theTime);

	int day = aTime.tm_mday;
	int month = aTime.tm_mon + 1;
	int year = aTime.tm_year + 1900;
	int hour = aTime.tm_hour;
	int minute = aTime.tm_min;
	int second = aTime.tm_sec;


	//Formatting things

	saveF << "[TF2 Offset Dump | ";
	saveF << day;
	saveF << "/";
	saveF << month;
	saveF << "/";
	saveF << year;
	saveF << " "; 
	saveF << hour;
	saveF << ":";
	saveF << minute;
	saveF << ":";
	saveF << second; // Not the ideal method but eh
	saveF << "] \n\n";

	//Formatting the offsets

	saveF << "dwLocalPlayer : 0x" << hex << uppercase << Offset.dwLocalPlayer << "\n";
	saveF << "dwEntityList : 0x" << hex << uppercase << Offset.dwEntityList << "\n";
	saveF << "dwViewMatrix : 0x" << hex << uppercase << Offset.dwViewMatrix << "\n";
	saveF << "dwBackstabReady : 0x" << hex << uppercase << Offset.dwBackstabReady << "\n\n";

	saveF << "dwDuck : 0x" << hex << uppercase << Offset.dwDuck << "\n";
	saveF << "dwLeft : 0x" << hex << uppercase << Offset.dwLeft << "\n";
	saveF << "dwRight : 0x" << hex << uppercase << Offset.dwRight << "\n\n";
	saveF << "dwMoveLeft : 0x" << hex << uppercase << Offset.dwMoveLeft << "\n";
	saveF << "dwMoveRight : 0x" << hex << uppercase << Offset.dwMoveRight << "\n";
	saveF << "dwMoveForward : 0x" << hex << uppercase << Offset.dwMoveForwards << "\n";
	saveF << "dwMoveBackwards : 0x" << hex << uppercase << Offset.dwMoveBackwards << "\n\n";

	saveF << "dwJump : 0x" << hex << uppercase << Offset.dwJump << "\n";
	saveF << "dwAttack : 0x" << hex << uppercase << Offset.dwAttack << "\n";
	saveF << "dwAttack2 : 0x" << hex << uppercase << Offset.dwAttack2 << "\n\n";

	saveF << "dwGetMaxClients : 0x" << hex << uppercase << Offset.dwGetMaxClients << "\n";
	saveF << "dwIsInGame : 0x" << hex << uppercase << Offset.dwIsInGame << "\n";
	saveF << "dwIsConnected : 0x" << hex << uppercase << Offset.dwIsConnected << "\n";
	saveF << "dwGlowObjectManager : 0x" << hex << uppercase << Offset.dwGlowObjectManager << "\n";

	saveF << "dwViewAngles : 0x" << hex << uppercase << Offset.dwViewAngles << "\n";

	//Closed the files connection

	saveF.close();
}

int main()
{
	//Resizing and formatting the window, it's important.
	SetConsoleTitle("TF2 Offset Dumper by ActualCheats");
	HWND window = GetConsoleWindow();
	MoveWindow(window, 10, 10, 480, 480, true);

	//Checking if the game is open

	if (!IsProcessRunning("tf_win64.exe")) {
		SetConsoleTextAttribute(hConsole, FOREGROUND_RED);
		cout << "Please Open TF2" << endl;
		SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_WHITE);
	}

	while (!IsProcessRunning("tf_win64.exe")) { Sleep(500); }

	system("cls"); //Clears the console

	SetConsoleTextAttribute(hConsole, FOREGROUND_GREEN);
	cout << "TF2 has been found." << endl << endl;
	SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_WHITE);

	//Hooking the main game innit
	Mem.Process("tf_win64.exe");

	//Getting module addresses
	for (int moduleAttempt = 0; moduleAttempt < 40 && (!Offset.dwClient || !Offset.dwEngine); moduleAttempt++) {
		Offset.dwClient = Mem.Module("client.dll"); // Get the module
		Offset.dwEngine = Mem.Module("engine.dll"); // Get the module
		Offset.dwClientSize = Mem.ModuleSize("client.dll"); // Get the module size
		Offset.dwEngineSize = Mem.ModuleSize("engine.dll"); // Get the module size
		if (!Offset.dwClient || !Offset.dwEngine) {
			cout << "Waiting for TF2 modules... client.dll=0x" << std::hex << Offset.dwClient
				 << " engine.dll=0x" << Offset.dwEngine << std::dec << endl;
			Sleep(500);
		}
	}

	if (!Offset.dwClient || !Offset.dwEngine || !Offset.dwClientSize || !Offset.dwEngineSize) {
		SetConsoleTextAttribute(hConsole, FOREGROUND_RED);
		cout << "Failed to find client.dll/engine.dll. Restart TF2 and run this dumper with the same permissions as TF2." << endl;
		SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_WHITE);
		system("pause");
		return 1;
	}

	// Dynamically find ViewMatrix with validation
	Offset.dwViewMatrix = FindViewMatrixCandidate();
	PrintOffset("dwViewMatrix", Offset.dwViewMatrix);

	// Updated signatures for current TF2 build
	Offset.dwButtonBase = Mem.FindAddress(Offset.dwClient, Offset.dwClientSize, (PBYTE)"\x48\x8B\x0D\x00\x00\x00\x00\x48\x8B\x41\x08", "xxx????xxxx", scandefintions_t::read, 1);
	if (!Offset.dwButtonBase) {
		Offset.dwButtonBase = Mem.FindAddress(Offset.dwClient, Offset.dwClientSize, (PBYTE)"\x48\x8B\x15\x00\x00\x00\x00\x8B\x42\x28", "xxx????xxx", scandefintions_t::read, 1);
	}
	
	Offset.dwButtonBase_2 = Mem.FindAddress(Offset.dwClient, Offset.dwClientSize, (PBYTE)"\x48\x8B\x0D\x00\x00\x00\x00\x48\x8B\x89", "xxx????xxx", scandefintions_t::read, 1);
	if (!Offset.dwButtonBase_2) {
		Offset.dwButtonBase_2 = Mem.FindAddress(Offset.dwClient, Offset.dwClientSize, (PBYTE)"\x48\x8B\x1D\x00\x00\x00\x00\x48\x8B\x83", "xxx????xxx", scandefintions_t::read, 1);
	}

	// Dynamically find critical offsets
	Offset.dwLocalPlayer = FindLocalPlayerCandidate();
	Offset.dwEntityList = FindEntityListCandidate();
	Offset.dwBackstabReady = 0xC5C;  // Best-known DT_TFWeaponKnife candidate; monitor also checks fallback offsets and geometry.

	PrintOffset("dwLocalPlayer", Offset.dwLocalPlayer);
	PrintOffset("dwEntityList", Offset.dwEntityList);
	PrintOffset("dwViewMatrix", Offset.dwViewMatrix);
	PrintOffset("dwBackstabReady", Offset.dwBackstabReady);

	cout << endl;

	if (Offset.dwButtonBase) {
		Offset.dwDuck = Offset.dwButtonBase + 0x5C;
		PrintOffset("dwDuck", Offset.dwDuck);
	} else {
		PrintOffset("dwDuck", 0);
	}

	if (Offset.dwButtonBase_2) {
		Offset.dwLeft = Offset.dwButtonBase_2 + 0x24;
		PrintOffset("dwLeft", Offset.dwLeft);
		
		Offset.dwRight = Offset.dwButtonBase_2 + 0x30;
		PrintOffset("dwRight", Offset.dwRight);
	} else {
		PrintOffset("dwLeft", 0);
		PrintOffset("dwRight", 0);
	}

	cout << endl;

	if (Offset.dwButtonBase_2) {
		Offset.dwMoveLeft = Offset.dwButtonBase_2 + 0x78;
		PrintOffset("dwMoveLeft", Offset.dwMoveLeft);
		
		Offset.dwMoveRight = Offset.dwButtonBase_2 + 0x84;
		PrintOffset("dwMoveRight", Offset.dwMoveRight);
	} else {
		PrintOffset("dwMoveLeft", 0);
		PrintOffset("dwMoveRight", 0);
	}

	if (Offset.dwButtonBase) {
		Offset.dwMoveForwards = Offset.dwButtonBase + 0xFCC;
		PrintOffset("dwMoveForwards", Offset.dwMoveForwards);
		
		Offset.dwMoveBackwards = Offset.dwButtonBase + 0xFC0;
		PrintOffset("dwMoveBackwards", Offset.dwMoveBackwards);
	} else {
		PrintOffset("dwMoveForwards", 0);
		PrintOffset("dwMoveBackwards", 0);
	}

	cout << endl;

	if (Offset.dwButtonBase) {
		Offset.dwJump = Offset.dwButtonBase + 0x20;
		PrintOffset("dwJump", Offset.dwJump);
		
		Offset.dwAttack = Offset.dwButtonBase + 0x2C;
		PrintOffset("dwAttack", Offset.dwAttack);
		
		Offset.dwAttack2 = Offset.dwButtonBase + 0x38;
		PrintOffset("dwAttack2", Offset.dwAttack2);
	} else {
		PrintOffset("dwJump", 0);
		PrintOffset("dwAttack", 0);
		PrintOffset("dwAttack2", 0);
	}

	cout << endl;

	Offset.dwGetMaxClients = (DWORD)(Mem.FindAddress(Offset.dwEngine, Offset.dwEngineSize, (PBYTE)"\x83\x3D\x00\x00\x00\x00\x00\x75\x38", "xx?????xx", scandefintions_t::read, 2 ));
	PrintOffset("dwGetMaxClients", Offset.dwGetMaxClients); // Printing the offset for formatting

	Offset.dwIsInGame = (DWORD)(Mem.FindAddress(Offset.dwEngine, Offset.dwEngineSize, (PBYTE)"\x83\x3D\x00\x00\x00\x00\x00\x0F\x9D\xC0\xC3", "xx?????xxxx", scandefintions_t::read, 2 ));
	PrintOffset("dwIsInGame", Offset.dwIsInGame); // Printing the offset for formatting

	Offset.dwIsConnected = (DWORD)(Mem.FindAddress(Offset.dwEngine, Offset.dwEngineSize, (PBYTE)"\x80\x3D\x00\x00\x00\x00\x00\x0F\x85\x00\x00\x00\x00\xE8\x00\x00\x00\x00\x6A\x00", "xx?????xx????x????xx", scandefintions_t::read, 2 ));
	PrintOffset("dwIsInConnected", Offset.dwIsConnected); // Printing the offset for formatting

	Offset.dwGlowObjectManager = (DWORD)(Mem.FindAddress(Offset.dwClient, Offset.dwClientSize, (PBYTE)"\xB9\x00\x00\x00\x00\xE8\x00\x00\x00\x00\xB0\x01\x5D", "x????x????xxx", scandefintions_t::read, 1 ));
	PrintOffset("dwGlowObjectManager", Offset.dwGlowObjectManager); // Printing the offset for formatting

	cout << endl;

	// World to screen is here but I'm not sure if it is the correct offset so I'm not enabling it. If you want it just uncomment
	//Offset.dwWorldToScreen = (DWORD)(Mem.FindAddress(Offset.dwEngine, Offset.dwEngineSize, (PBYTE)"\x8B\x0D\x00\x00\x00\x00\x8B\x01\xFF\x60\x7C", "xx????xxxxx", scandefintions_t::read, 2));
	//PrintOffset("dwWorldToScreen", Offset.dwWorldToScreen); // Printing the offset for formatting
	//PrintOffset("dwWorldToScreen", Offset.dwWorldToScreen + 0x34);

	Offset.dwViewAngles = (DWORD)(Mem.FindAddress(Offset.dwEngine, Offset.dwEngineSize, (PBYTE)"\xD9\x1D\x00\x00\x00\x00\xD9\x46\x04", "xx????xxx", scandefintions_t::read, 2));
	PrintOffset("dwViewAngles", Offset.dwViewAngles); // Printing the offset for formatting

	cout << endl;

	//char yn;

	//SetConsoleTextAttribute(hConsole, FOREGROUND_CYAN);

	//cout << "Do you want to dump the netvars to a file [Y] Yes | [N] No : ";
	//std::cin >> yn;

	//if (yn == 'Y')
	//	DumpNetVars();

	//cout << endl;

	char yn;

	SetConsoleTextAttribute(hConsole, FOREGROUND_CYAN);

	cout << "Do you want to save to a file [Y] Yes | [N] No : ";
	std::cin >> yn;

	if (yn == 'Y')
		Save();

	cout << endl;

	char monitor;

	SetConsoleTextAttribute(hConsole, FOREGROUND_CYAN);

	cout << "Do you want to monitor backstab availability? [Y] Yes | [N] No : ";
	std::cin >> monitor;

	if (monitor == 'Y') {
		cout << "Monitoring backstab... Press Ctrl+C to exit." << endl;
		SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSE_WHITE);
		int errorCount = 0;
		std::string lastMonitorStatus;
		int monitorTick = 0;
		while (true) {
			monitorTick++;
			try {
				uintptr_t localPlayer = Mem.Read<uintptr_t>(Offset.dwClient + Offset.dwLocalPlayer);
				
				if (!MemoryUtils::IsValidPointer(localPlayer)) {
					SetConsoleTextAttribute(hConsole, FOREGROUND_RED);
					cout << "[ERROR] Local player pointer invalid: 0x" << std::hex << localPlayer << std::dec << endl;
					errorCount++;
					if (errorCount > 5) {
						cout << "Too many errors - offsets may be incorrect!" << endl;
						break;
					}
				} else {
					errorCount = 0;  // Reset error counter on success
					
					// Verify player is alive and valid
					if (!MemoryUtils::IsValidPlayer(Mem.GetHandle(), localPlayer)) {
						SetConsoleTextAttribute(hConsole, FOREGROUND_YELLOW);
						int health = Mem.Read<int>(localPlayer + 0xA8);
						int team = Mem.Read<int>(localPlayer + 0xA4);
						cout << "[WAIT] Player not in active game (health: " << health << ", team: " << team << ")" << endl;
					} else {
						// Get active weapon
						WeaponLookup activeWeapon = GetActiveWeapon(localPlayer);
						
						if (!MemoryUtils::IsValidPointer(activeWeapon.entity)) {
							SetConsoleTextAttribute(hConsole, FOREGROUND_YELLOW);
							cout << "[WAIT] No active weapon found" << endl;
						} else {
							BackstabCheck backstab = EvaluateBackstab(localPlayer, activeWeapon.entity);

							if (backstab.hasKnife) {
								if (backstab.ready) {
									SetConsoleTextAttribute(hConsole, FOREGROUND_GREEN);
									cout << "[READY] Backstab likely available";
									if (backstab.flagReady) {
										cout << " (flag 0x" << std::hex << backstab.flagOffset << std::dec << ")";
									}
									if (backstab.geometryReady) {
										cout << " (geometry, " << std::fixed << std::setprecision(1) << backstab.targetDistance << "u)" << std::defaultfloat;
									}
									cout << endl;
								} else {
									SetConsoleTextAttribute(hConsole, FOREGROUND_CYAN);
									cout << "[KNIFE] Knife out, no flag or valid backstab geometry" << endl;
								}
							} else {
								SetConsoleTextAttribute(hConsole, FOREGROUND_YELLOW);
								WeaponLookup inventoryKnife = FindKnifeInInventory(localPlayer);
								std::ostringstream status;
								status << "[WEAPON] Active weapon is ID " << backstab.weaponID
									   << " via m_hActiveWeapon 0x" << std::hex << activeWeapon.handleOffset << std::dec;
								if (MemoryUtils::IsValidPointer(inventoryKnife.entity)) {
									status << "; knife ID " << inventoryKnife.weaponID
										   << " found at m_hMyWeapons 0x" << std::hex << inventoryKnife.handleOffset << std::dec
										   << " but it is not active";
								} else {
									status << "; no knife found in local weapon handles";
								}
								std::string text = status.str();
								if (text != lastMonitorStatus || (monitorTick % 10) == 0) {
									cout << text;
									if (!MemoryUtils::IsValidPointer(inventoryKnife.entity) && (monitorTick % 10) == 0) {
										cout << "; inventory: " << BuildWeaponInventorySummary(localPlayer);
									}
									cout << endl;
									lastMonitorStatus = text;
								}
							}
						}
					}
				}
			} catch (...) {
				SetConsoleTextAttribute(hConsole, FOREGROUND_RED);
				cout << "[EXCEPTION] Memory read error - offsets may be incorrect!" << endl;
				errorCount++;
				if (errorCount > 5) break;
			}
			Sleep(500);
		}
	}

	cout << endl;

	char esp;

	SetConsoleTextAttribute(hConsole, FOREGROUND_CYAN);

	cout << "Do you want external ESP? [Y] Yes | [N] No : ";
	std::cin >> esp;

	if (esp == 'Y') {
		CreateESP();
	}

	cout << "Bye!";
	Sleep(300);

}
