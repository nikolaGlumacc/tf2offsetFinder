#include "ProcMem.h"

using namespace std;

#pragma region Misc Functions

ProcMem::ProcMem() {
	//Constructor For Class, Do Not Remove!
	hProcess = NULL;
	dwPID = 0;
}

ProcMem::~ProcMem() {
	//De-Constructor
	//Clean Up! (Close Handle - Not Needed Anymore)
	CloseHandle(hProcess);
}

#pragma region Memory Functions

/* This Function Will Return A Handle To The Process So We Can Write & Read Memeory From The Process. */
void ProcMem::Process(char* ProcessName) {

	//Variables
	HANDLE hPID = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL); //Snapshot To View All Active Processes
	PROCESSENTRY32 ProcEntry;
	ProcEntry.dwSize = sizeof(ProcEntry); //Declare Structure Size And Populate It

										  //Loop Through All Running Processes To Find Process
	if (Process32First(hPID, &ProcEntry)) {
		do {
			if (!strcmp(ProcEntry.szExeFile, ProcessName))
			{
				//Store Process ID
				dwPID = ProcEntry.th32ProcessID;
				CloseHandle(hPID);

				hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, dwPID);
				if (!hProcess) {
					hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, dwPID);
				}
				if (!hProcess) {
					cout << "Failed to open TF2 process. Run this program with the same permissions as TF2." << endl;
					system("pause");
					exit(0);
				}
				return;
			}
		} while (Process32Next(hPID, &ProcEntry));
	}
	cout << "You haven't even started the game yet.";
	system("pause");
	exit(0);
}

bool ProcMem::DataCompare(BYTE* data, BYTE* sign, char* mask)
{
	for (; *mask; mask++, sign++, data++)
	{
		if (*mask == 'x' && *data != *sign)
		{
			return false;
		}
	}
	return true;
}

uintptr_t ProcMem::FindSignature(uintptr_t base, SIZE_T size, BYTE* sign, char* mask)
{
	MEMORY_BASIC_INFORMATION mbi = { 0 };
	SIZE_T offset = 0;
	while (offset < size)
	{
		VirtualQueryEx(hProcess, (LPCVOID)(base + offset), &mbi, sizeof(MEMORY_BASIC_INFORMATION));
		if (mbi.State != MEM_FREE)
		{
			BYTE* buffer = new BYTE[mbi.RegionSize];
			ReadProcessMemory(hProcess, mbi.BaseAddress, buffer, mbi.RegionSize, NULL);
			for (SIZE_T i = 0; i < mbi.RegionSize; i++)
			{
				if (DataCompare(buffer + i, sign, mask))
				{
					delete[] buffer;
					return (uintptr_t)mbi.BaseAddress + i;
				}
			}

			delete[] buffer;
		}
		offset += mbi.RegionSize;
	}
	return 0;
}


/* Returns The Base Address Of The Specified Module Inside The Target Process
/* e.g.[ Module("client.dll"); ]. */
uintptr_t ProcMem::Module(LPSTR ModuleName) {

	//Variables
	HANDLE hModule = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, dwPID); //Take A Module Snapshot Of The Process (Grab All Loaded Modules)
	if (hModule == INVALID_HANDLE_VALUE) return 0;
	MODULEENTRY32 mEntry; //Declare Module Entry Structure
	mEntry.dwSize = sizeof(mEntry); //Declare Structure Size And Populate It With Loaded Modules

	if (Module32First(hModule, &mEntry)) {
		do {
			if (!strcmp(mEntry.szModule, ModuleName))
			{
				CloseHandle(hModule);
				return (uintptr_t)mEntry.modBaseAddr;
			}
		} while (Module32Next(hModule, &mEntry));
	}

	CloseHandle(hModule);
	return 0;
}

DWORD ProcMem::ModuleSize(char* ModuleName)
{
	HANDLE hModule = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, dwPID);
	if (hModule == INVALID_HANDLE_VALUE) return 0;
	MODULEENTRY32 mEntry;
	mEntry.dwSize = sizeof(mEntry);

	if (Module32First(hModule, &mEntry)) {
		do {
			if (!strcmp(mEntry.szModule, ModuleName))
			{
				CloseHandle(hModule);
				return (DWORD)mEntry.modBaseSize;
			}
		} while (Module32Next(hModule, &mEntry));
	}

	CloseHandle(hModule);
	return 0;
}

uintptr_t ProcMem::FindAddress(uintptr_t mod, DWORD modsize, BYTE *sig, char *mask, scandefintions_t def, int extra) {
	if (def == scandefintions_t::read)
	{
		uintptr_t initAddress = FindSignature(mod, modsize, sig, mask);
		if (!initAddress) return 0;
		uintptr_t ptrAddress = Read<uintptr_t>(initAddress + extra);
		if (!ptrAddress || ptrAddress < mod || ptrAddress >= mod + modsize) return 0;
		return ptrAddress - mod;
	}

	if (def == scandefintions_t::subtract)
	{
		uintptr_t initAddress = FindSignature(mod, modsize, sig, mask);
		return initAddress ? initAddress - mod : 0;
	}

	if (def == scandefintions_t::none)
	{
		return FindSignature(mod, modsize, sig, mask);
	}

	return 0;
}
#pragma endregion
