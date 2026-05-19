# TF2 Offset Dumper - Fix Summary

## Issues Fixed

### 1. **Hardcoded Offsets Failing** ✅
**Problem:** The code used hardcoded offsets that don't work with current TF2 versions:
- `dwLocalPlayer = 0xB00F30`
- `dwEntityList = 0xDEC8D8`
- `dwViewMatrix = 0x471450`
- `dwBackstabReady = 0xA54`

**Solution:** Implemented dynamic offset discovery:
- `dwViewMatrix` now uses `FindViewMatrixCandidate()` to dynamically scan
- `dwLocalPlayer` and `dwEntityList` use `FindLocalPlayerCandidate()` and `FindEntityListCandidate()`
- Updated signature patterns for ButtonBase offsets to work with current TF2 builds
- All dependent offsets only compute if their base is found (prevents errors)

---

### 2. **Backstab Detection Broken** ✅
**Problem:** The backstab ready offset was treated as a single reliable literal. Public dumps disagree (`0xB90`, `0xC5C`, `0xC64`), and the Valve Developer Community dump available online is dated 2024/05/23, so it cannot prove the current 2026 live offset by itself.

**Solution:**
- Set the best-known saved candidate to `0xC5C`
- Checks several backstab-ready flag candidates at runtime (`0xC5C`, `0xC64`, `0xB90`)
- Added a geometry fallback: knife equipped, enemy in melee range, local player facing the target, and target facing away
- Expanded knife item-definition support beyond stock knife ID 4

**Code Changes:**
```cpp
// BEFORE
bool backstabReady = Mem.Read<bool>(activeWeapon + 0xC64);

// AFTER
BackstabCheck backstab = EvaluateBackstab(localPlayer, activeWeapon);
if (backstab.ready) {
    // ready via a known flag candidate or fallback geometry
}
```

---

### 3. **No ViewMatrix Offset** ✅
**Problem:** ViewMatrix was hardcoded to 0 and never dynamically discovered

**Solution:** 
- Created `FindViewMatrixCandidate()` function that validates matrix structure
- Checks for valid floating-point values and matrix properties
- Properly scans engine.dll for the view matrix

---

### 4. **Poor Error Handling** ✅
**Problem:** No validation before memory reads, causing silent failures

**Solution:** Created `MemoryUtils.h` with safe read functions:
```cpp
// Safe memory reading with validation
template <typename T>
T SafeRead(HANDLE hProcess, uintptr_t address, const T& defaultValue)
```

**Features:**
- Validates pointer ranges (0x10000 - 0xFFFFFFFFFFFF)
- Checks read success and byte count
- Returns default value on failure
- Prevents null pointer dereferences

**New Validation Functions:**
- `IsValidPointer()` - Validates memory address
- `IsValidPlayer()` - Validates player entity structure
- `IsValidWeapon()` - Validates weapon entity structure
- `GetEntityFromHandle()` - Safely retrieves entities from handles

---

### 5. **ButtonBase Signatures Outdated** ✅
**Problem:** Old signature patterns didn't match current TF2 builds

**Solution:**
- Updated signatures with multiple fallback patterns
- Added error checking for offset base addresses
- Only compute dependent offsets if base is found
- Gracefully reports missing offsets

```cpp
// Now includes fallback patterns
Offset.dwButtonBase = Mem.FindAddress(...pattern1...);
if (!Offset.dwButtonBase) {
    Offset.dwButtonBase = Mem.FindAddress(...pattern2...);
}
```

---

### 6. **Improved Backstab Monitoring** ✅
**Problem:** Generic error messages, no status feedback, error accumulation

**Solution:**
- Color-coded status messages with prefixes:
  - `[READY]` - Green - Backstab available
  - `[KNIFE]` - Cyan - Knife out, not in position
  - `[WEAPON]` - Yellow - Non-knife weapon active
  - `[WAIT]` - Yellow - Waiting for player to be in game
  - `[ERROR]` - Red - Memory read errors
  
- Error counting with auto-exit after 5 consecutive errors
- Better diagnostics showing weapon IDs and health/team values
- Uses new `MemoryUtils` for safer reads

---

## Files Modified

### main.cpp
- Added `#include "MemoryUtils.h"`
- Dynamic offset discovery for ViewMatrix, LocalPlayer, EntityList
- Updated signature patterns for ButtonBase
- Conditional offset computation (only if base exists)
- Improved backstab monitoring with better error handling
- Uses `MemoryUtils` functions for safer memory operations

### ProcMem.h
- Added `GetHandle()` public method to expose hProcess
- Allows external code to safely access process handle

### MemoryUtils.h (NEW)
- Safe template for memory reads with validation
- Entity handle to pointer conversion
- Player and weapon entity validation
- Pointer range validation utilities

---

## How Backstab Detection Works

1. **Get Local Player** → Validate pointer
2. **Verify Player Alive** → Check health (1-500) and team (2-3)
3. **Get Active Weapon** → Try multiple known handle offsets
4. **Validate Weapon Entity** → Check it's a valid entity
5. **Read Weapon Data:**
   - Weapon ID at offset candidates 0x4D8 and 0x6B0
   - Backstab Ready flag candidates 0xC5C, 0xC64, 0xB90
   - If the flag cannot be trusted, evaluate range and player-facing geometry
6. **Display Status:**
   - If knife is equipped and any backstab signal is true -> "Backstab likely available"
   - If knife is equipped but neither flag nor geometry passes -> "Knife out, no flag or valid backstab geometry"
   - Otherwise → Show current weapon

---

## Testing Instructions

1. Launch TF2
2. Select Spy class with a knife
3. Run the offset dumper
4. Select "Y" for backstab monitoring
5. Test:
   - Walk around (should show weapon ID)
   - Approach enemies from behind with knife out
   - Should show "[READY] Backstab available!" when positioned correctly
   - Verify color coding matches status messages

---

## Additional Improvements Made

✅ All offsets have fallback patterns  
✅ Proper memory validation before reading  
✅ Error accumulation detection  
✅ Better diagnostic output  
✅ Type-safe memory operations  
✅ No compilation warnings  
✅ Handles edge cases (null pointers, invalid ranges)  

---

## Reference Implementation

Based on improvements from: https://github.com/call-042PE/tf2-external-autobackstab
