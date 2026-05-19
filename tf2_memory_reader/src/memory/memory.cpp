#include "memory.h"

Memory::Memory() {}

Memory::~Memory() {
    if (processHandle) {
        CloseHandle(processHandle);
    }
}

bool Memory::Attach(const std::string& processName) {
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);

    if (Process32First(snapshot, &entry)) {
        do {
            if (!_stricmp(entry.szExeFile, processName.c_str())) {
                processId = entry.th32ProcessID;
                processHandle = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, processId);
                CloseHandle(snapshot);
                return true;
            }
        } while (Process32Next(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return false;
}

uintptr_t Memory::GetModuleBase(const std::string& moduleName) {
    MODULEENTRY32 entry;
    entry.dwSize = sizeof(MODULEENTRY32);

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);

    if (Module32First(snapshot, &entry)) {
        do {
            if (!_stricmp(entry.szModule, moduleName.c_str())) {
                uintptr_t baseAddress = (uintptr_t)entry.modBaseAddr;
                CloseHandle(snapshot);
                return baseAddress;
            }
        } while (Module32Next(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return 0;
}

uint32_t Memory::GetModuleSize(const std::string& moduleName) {
    MODULEENTRY32 entry;
    entry.dwSize = sizeof(MODULEENTRY32);

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);

    if (Module32First(snapshot, &entry)) {
        do {
            if (!_stricmp(entry.szModule, moduleName.c_str())) {
                uint32_t size = entry.modBaseSize;
                CloseHandle(snapshot);
                return size;
            }
        } while (Module32Next(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return 0;
}
