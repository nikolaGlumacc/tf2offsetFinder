#include <Windows.h>
#include <stdint.h>
#define FOREGROUND_WHITE		    (FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_GREEN)
#define FOREGROUND_YELLOW       	(FOREGROUND_RED | FOREGROUND_GREEN)
#define FOREGROUND_CYAN		        (FOREGROUND_BLUE | FOREGROUND_GREEN)
#define FOREGROUND_MAGENTA	        (FOREGROUND_RED | FOREGROUND_BLUE)
#define FOREGROUND_BLACK		    0

#define FOREGROUND_INTENSE_RED		(FOREGROUND_RED | FOREGROUND_INTENSITY)
#define FOREGROUND_INTENSE_GREEN	(FOREGROUND_GREEN | FOREGROUND_INTENSITY)
#define FOREGROUND_INTENSE_BLUE		(FOREGROUND_BLUE | FOREGROUND_INTENSITY)
#define FOREGROUND_INTENSE_WHITE	(FOREGROUND_WHITE | FOREGROUND_INTENSITY)
#define FOREGROUND_INTENSE_YELLOW	(FOREGROUND_YELLOW | FOREGROUND_INTENSITY)
#define FOREGROUND_INTENSE_CYAN		(FOREGROUND_CYAN | FOREGROUND_INTENSITY)
#define FOREGROUND_INTENSE_MAGENTA	(FOREGROUND_MAGENTA | FOREGROUND_INTENSITY)

struct Offsets
{
	//DLL Module Shit

	uintptr_t dwClient;
	DWORD dwClientSize;

	uintptr_t dwEngine;
	DWORD dwEngineSize;


	//Offsets

	uintptr_t dwLocalPlayer;
	uintptr_t dwEntityList;

	uintptr_t dwButtonBase;
	uintptr_t dwButtonBase_2;
	uintptr_t dwDuck;
	uintptr_t dwMoveForwards;
	uintptr_t dwMoveBackwards;

	uintptr_t dwJump;
	uintptr_t dwAttack;
	uintptr_t dwAttack2;

	uintptr_t dwMoveLeft;
	uintptr_t dwMoveRight;

	uintptr_t dwLeft;
	uintptr_t dwRight;

	uintptr_t dwGetMaxClients;
	uintptr_t dwIsInGame;
	uintptr_t dwIsConnected;

	uintptr_t dwGlowObjectManager;
	uintptr_t dwWorldToScreen;

	uintptr_t dwViewAngles;

	uintptr_t dwBackstabReady;

	uintptr_t dwViewMatrix;

}Offset;