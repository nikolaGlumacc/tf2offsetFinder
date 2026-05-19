#pragma once
#include <windows.h>
#include <TlHelp32.h>
#include <string>
#include <iostream>

class Memory {
private:
    DWORD processId = 0;
    HANDLE processHandle = nullptr;

public:
    Memory();
    ~Memory();

    bool Attach(const std::string& processName);
    uintptr_t GetModuleBase(const std::string& moduleName);
    uint32_t GetModuleSize(const std::string& moduleName);

    template <typename T>
    T Read(uintptr_t address) {
        T value{};
        ReadProcessMemory(processHandle, (LPCVOID)address, &value, sizeof(T), nullptr);
        return value;
    }

    bool ReadBytes(uintptr_t address, void* buffer, size_t size) {
        SIZE_T bytesRead;
        return ReadProcessMemory(processHandle, (LPCVOID)address, buffer, size, &bytesRead) && bytesRead == size;
    }

    template <typename T>
    bool Write(uintptr_t address, const T& value) {
        return WriteProcessMemory(processHandle, (LPVOID)address, &value, sizeof(T), nullptr);
    }
};
