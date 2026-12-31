#pragma once
#include <windows.h>

struct HOOK
{
    PVOID* ppTrampoline;
    PVOID pTarget;
};

BOOL IsHookActive(const HOOK* pHook);

BOOL CreateHookRaw(HOOK* pHook, PVOID pAddress, PVOID pDetour, BOOL bUseResolveJumpTarget);

template <typename TAddress, typename TDetour>
inline BOOL CreateHook(HOOK* pHook, TAddress pAddress, TDetour pDetour, BOOL bUseResolveJumpTarget)
{
	return CreateHookRaw(pHook, (PVOID)pAddress, (PVOID)pDetour, bUseResolveJumpTarget);
}

BOOL RemoveHook(HOOK* pHook, PVOID pDetour);

#define CALL_ORIGINAL(Hook, Detour, ...) ((decltype(Detour)*)(*(Hook).ppTrampoline))(__VA_ARGS__)
