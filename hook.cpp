#include "pch.h"

#include "hook.h"

#include "MinHook.h"

static bool MinHookInitialized = false;
static SRWLOCK HookLock = SRWLOCK_INIT;

static bool IsReadableRange(const void* Address, SIZE_T Size)
{
	if (!Address || Size == 0)
	{
		return false;
	}

	MEMORY_BASIC_INFORMATION Info = {};

	if (VirtualQuery(Address, &Info, sizeof(Info)) == 0)
	{
		return false;
	}

	if (Info.State != MEM_COMMIT || (Info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0)
	{
		return false;
	}

	ULONG_PTR Start = (ULONG_PTR)Address;
	ULONG_PTR End = Start + Size;
	ULONG_PTR RegionEnd = (ULONG_PTR)Info.BaseAddress + Info.RegionSize;

	return End >= Start && End <= RegionEnd;
}

static bool IsExecutableRange(const void* Address)
{
	if (!Address)
	{
		return false;
	}

	MEMORY_BASIC_INFORMATION Info = {};

	if (VirtualQuery(Address, &Info, sizeof(Info)) == 0 || Info.State != MEM_COMMIT)
	{
		return false;
	}

	if ((Info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0)
	{
		return false;
	}

	DWORD Protection = Info.Protect & 0xFF;

	return Protection == PAGE_EXECUTE ||
		Protection == PAGE_EXECUTE_READ ||
		Protection == PAGE_EXECUTE_READWRITE ||
		Protection == PAGE_EXECUTE_WRITECOPY;
}

static const char* MinHookStatusName(MH_STATUS Status)
{
	switch (Status)
	{
	case MH_OK: return "MH_OK";
	case MH_ERROR_ALREADY_INITIALIZED: return "MH_ERROR_ALREADY_INITIALIZED";
	case MH_ERROR_NOT_INITIALIZED: return "MH_ERROR_NOT_INITIALIZED";
	case MH_ERROR_ALREADY_CREATED: return "MH_ERROR_ALREADY_CREATED";
	case MH_ERROR_NOT_CREATED: return "MH_ERROR_NOT_CREATED";
	case MH_ERROR_ENABLED: return "MH_ERROR_ENABLED";
	case MH_ERROR_DISABLED: return "MH_ERROR_DISABLED";
	case MH_ERROR_NOT_EXECUTABLE: return "MH_ERROR_NOT_EXECUTABLE";
	case MH_ERROR_UNSUPPORTED_FUNCTION: return "MH_ERROR_UNSUPPORTED_FUNCTION";
	case MH_ERROR_MEMORY_ALLOC: return "MH_ERROR_MEMORY_ALLOC";
	case MH_ERROR_MEMORY_PROTECT: return "MH_ERROR_MEMORY_PROTECT";
	case MH_ERROR_MODULE_NOT_FOUND: return "MH_ERROR_MODULE_NOT_FOUND";
	case MH_ERROR_FUNCTION_NOT_FOUND: return "MH_ERROR_FUNCTION_NOT_FOUND";
	default: return "MH_UNKNOWN";
	}
}

static PVOID ResolveJumpTarget(PVOID pStartAddress)
{
	if (!IsReadableRange(pStartAddress, 1))
	{
		return NULL;
	}

	PBYTE pCurrentAddress = (PBYTE)pStartAddress;
	int Follows = 0;

	for (int Step = 0; Step < 256; ++Step)
	{
		if (!IsReadableRange(pCurrentAddress, 10))
		{
			break;
		}

		if (pCurrentAddress[0] == 0x90)
		{
			pCurrentAddress += 1;

			continue;
		}
		else if (pCurrentAddress[0] == 0xE9)
		{
			if (!IsReadableRange(pCurrentAddress, 5))
			{
				return NULL;
			}

			pCurrentAddress = pCurrentAddress + *(int*)(pCurrentAddress + 0x1) + 0x5;

			if (++Follows > 16)
			{
				return NULL;
			}

			continue;
		}
		else if (pCurrentAddress[0] == 0xEB)
		{
			if (!IsReadableRange(pCurrentAddress, 2))
			{
				return NULL;
			}

			pCurrentAddress = pCurrentAddress + *(signed char*)(pCurrentAddress + 0x1) + 0x2;

			if (++Follows > 16)
			{
				return NULL;
			}

			continue;
		}
		else if (pCurrentAddress[0] == 0xFF && pCurrentAddress[1] == 0x25)
		{
			if (!IsReadableRange(pCurrentAddress, 6))
			{
				return NULL;
			}

			PVOID* Slot = (PVOID*)(pCurrentAddress + *(int*)(pCurrentAddress + 0x2) + 0x6);

			if (!IsReadableRange(Slot, sizeof(PVOID)) || !*Slot)
			{
				return NULL;
			}

			pCurrentAddress = (PBYTE)*Slot;

			if (++Follows > 16)
			{
				return NULL;
			}

			continue;
		}
		else if (pCurrentAddress[0] == 0x48 && pCurrentAddress[1] == 0xFF && pCurrentAddress[2] == 0x25)
		{
			if (!IsReadableRange(pCurrentAddress, 7))
			{
				return NULL;
			}

			PVOID* Slot = (PVOID*)(pCurrentAddress + *(int*)(pCurrentAddress + 0x3) + 0x7);

			if (!IsReadableRange(Slot, sizeof(PVOID)) || !*Slot)
			{
				return NULL;
			}

			pCurrentAddress = (PBYTE)*Slot;

			if (++Follows > 16)
			{
				return NULL;
			}

			continue;
		}
		else if ((pCurrentAddress[0] == 0x48 && pCurrentAddress[1] == 0x8B && pCurrentAddress[2] == 0x05)
			&& ((pCurrentAddress[7] == 0x48 && pCurrentAddress[8] == 0xFF && pCurrentAddress[9] == 0xE0)
				|| (pCurrentAddress[7] == 0xFF && pCurrentAddress[8] == 0xE0)))
		{
			if (!IsReadableRange(pCurrentAddress, 10))
			{
				return NULL;
			}

			PVOID* Slot = (PVOID*)(pCurrentAddress + *(int*)(pCurrentAddress + 0x3) + 0x7);

			if (!IsReadableRange(Slot, sizeof(PVOID)) || !*Slot)
			{
				return NULL;
			}

			pCurrentAddress = (PBYTE)*Slot;

			if (++Follows > 16)
			{
				return NULL;
			}

			continue;
		}

		break;
	}

	if (!IsExecutableRange(pCurrentAddress))
	{
		return NULL;
	}

	return pCurrentAddress;
}

BOOL IsHookActive(const HOOK* pHook)
{
	if (!pHook)
	{
		return FALSE;
	}

	AcquireSRWLockShared(&HookLock);
	BOOL Active = pHook->ppTrampoline ? TRUE : FALSE;
	ReleaseSRWLockShared(&HookLock);

	return Active;
}

BOOL CreateHookRaw(HOOK* pHook, PVOID pAddress, PVOID pDetour, BOOL bUseResolveJumpTarget)
{
	if (!pHook || !pAddress || !pDetour)
	{
		return FALSE;
	}

	AcquireSRWLockExclusive(&HookLock);

	if (pHook->ppTrampoline)
	{
		ReleaseSRWLockExclusive(&HookLock);
		return TRUE;
	}

	if (!MinHookInitialized)
	{
		MH_STATUS Status = MH_Initialize();

		if (Status != MH_OK && Status != MH_ERROR_ALREADY_INITIALIZED)
		{
			PipsiLog("MinHook initialization failed: %d (%s)", (int)Status, MinHookStatusName(Status));
			ReleaseSRWLockExclusive(&HookLock);
			return FALSE;
		}

		MinHookInitialized = true;
	}

	PVOID Target = bUseResolveJumpTarget ? ResolveJumpTarget(pAddress) : pAddress;

	if (!Target || !IsExecutableRange(Target))
	{
		PipsiLog("Hook target unavailable: source=%p resolved=%p detour=%p", pAddress, Target, pDetour);
		ReleaseSRWLockExclusive(&HookLock);
		return FALSE;
	}

	PVOID Trampoline = NULL;
	MH_STATUS Status = MH_CreateHook(Target, pDetour, &Trampoline);

	if (Status != MH_OK)
	{
		PipsiLog("MH_CreateHook failed: %d (%s) target=%p detour=%p", (int)Status, MinHookStatusName(Status), Target, pDetour);
		ReleaseSRWLockExclusive(&HookLock);
		return FALSE;
	}

	pHook->ppTrampoline = new PVOID;
	*pHook->ppTrampoline = Trampoline;
	pHook->pTarget = Target;

	Status = MH_EnableHook(Target);

	if (Status != MH_OK)
	{
		PipsiLog("MH_EnableHook failed: %d (%s) target=%p detour=%p", (int)Status, MinHookStatusName(Status), Target, pDetour);
		delete pHook->ppTrampoline;
		pHook->ppTrampoline = NULL;
		pHook->pTarget = NULL;
		MH_RemoveHook(Target);

		ReleaseSRWLockExclusive(&HookLock);
		return FALSE;
	}

	PipsiLog("Hook installed: target=%p detour=%p", Target, pDetour);
	ReleaseSRWLockExclusive(&HookLock);
	return TRUE;
}

BOOL RemoveHook(HOOK* pHook, PVOID pDetour)
{
	if (!pHook)
	{
		return FALSE;
	}

	AcquireSRWLockExclusive(&HookLock);

	if (!pHook->ppTrampoline || !pHook->pTarget)
	{
		ReleaseSRWLockExclusive(&HookLock);
		return FALSE;
	}

	if (MH_DisableHook(pHook->pTarget) != MH_OK)
	{
		ReleaseSRWLockExclusive(&HookLock);
		return FALSE;
	}

	if (MH_RemoveHook(pHook->pTarget) != MH_OK)
	{
		ReleaseSRWLockExclusive(&HookLock);
		return FALSE;
	}

	delete pHook->ppTrampoline;
	pHook->ppTrampoline = NULL;
	pHook->pTarget = NULL;

	ReleaseSRWLockExclusive(&HookLock);
	return TRUE;
}
