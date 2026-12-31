#include "pch.h"

#include "hook.h"

#include "MinHook.h"

static bool MinHookInitialized = false;

static PVOID ResolveJumpTarget(PVOID pStartAddress)
{
	PBYTE pCurrentAddress = (PBYTE)pStartAddress;

	while (TRUE)
	{
		if (pCurrentAddress[0] == 0x90)
		{
			pCurrentAddress += 1;

			continue;
		}
		else if (pCurrentAddress[0] == 0xE9)
		{
			pCurrentAddress = pCurrentAddress + *(int*)(pCurrentAddress + 0x1) + 0x5;

			continue;
		}
		else if (pCurrentAddress[0] == 0xEB)
		{
			pCurrentAddress = pCurrentAddress + *(char*)(pCurrentAddress + 0x1) + 0x2;

			continue;
		}
		else if (pCurrentAddress[0] == 0xFF && pCurrentAddress[1] == 0x25)
		{
			pCurrentAddress = *(PBYTE*)(pCurrentAddress + *(int*)(pCurrentAddress + 0x2) + 0x6);

			continue;
		}
		else if (pCurrentAddress[0] == 0x48 && pCurrentAddress[1] == 0xFF && pCurrentAddress[2] == 0x25)
		{
			pCurrentAddress = *(PBYTE*)(pCurrentAddress + *(int*)(pCurrentAddress + 0x3) + 0x7);

			continue;
		}
		else if ((pCurrentAddress[0] == 0x48 && pCurrentAddress[1] == 0x8B && pCurrentAddress[2] == 0x05)
			&& ((pCurrentAddress[7] == 0x48 && pCurrentAddress[8] == 0xFF && pCurrentAddress[9] == 0xE0)
				|| (pCurrentAddress[7] == 0xFF && pCurrentAddress[8] == 0xE0)))
		{
			pCurrentAddress = *(PBYTE*)(pCurrentAddress + *(int*)(pCurrentAddress + 0x3) + 0x7);

			continue;
		}

		break;
	}

	return pCurrentAddress;
}

BOOL IsHookActive(const HOOK* pHook)
{
	return pHook->ppTrampoline ? TRUE : FALSE;
}

BOOL CreateHookRaw(HOOK* pHook, PVOID pAddress, PVOID pDetour, BOOL bUseResolveJumpTarget)
{
	if (!pHook || !pAddress || !pDetour)
	{
		return FALSE;
	}

	if (!MinHookInitialized)
	{
		MH_STATUS Status = MH_Initialize();

		if (Status != MH_OK && Status != MH_ERROR_ALREADY_INITIALIZED)
		{
			return FALSE;
		}

		MinHookInitialized = true;
	}

	PVOID Target = bUseResolveJumpTarget ? ResolveJumpTarget(pAddress) : pAddress;
	PVOID Trampoline = NULL;

	if (MH_CreateHook(Target, pDetour, &Trampoline) != MH_OK)
	{
		return FALSE;
	}

	pHook->ppTrampoline = new PVOID;
	*pHook->ppTrampoline = Trampoline;
	pHook->pTarget = Target;

	if (MH_EnableHook(Target) != MH_OK)
	{
		delete pHook->ppTrampoline;
		pHook->ppTrampoline = NULL;
		pHook->pTarget = NULL;
		MH_RemoveHook(Target);

		return FALSE;
	}

	return TRUE;
}

BOOL RemoveHook(HOOK* pHook, PVOID pDetour)
{
	if (!pHook || !pHook->ppTrampoline || !pHook->pTarget)
	{
		return FALSE;
	}

	if (MH_DisableHook(pHook->pTarget) != MH_OK)
	{
		return FALSE;
	}

	if (MH_RemoveHook(pHook->pTarget) != MH_OK)
	{
		return FALSE;
	}

	delete pHook->ppTrampoline;
	pHook->ppTrampoline = NULL;
	pHook->pTarget = NULL;

	return TRUE;
}
