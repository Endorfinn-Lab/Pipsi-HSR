#include "pch.h"

#include "cheat.h"

/* Adventure */
#include "auto_loot.h"
#include "auto_quest.h"
#include "dumb_enemies.h"
#include "noclip.h"
#include "peeking.h"
#include "phone_chat.h"
#include "skip_cutscene.h"

/* Battle */
#include "battle_speed_changer.h"
#include "crit_indicator.h"

/* Visuals */
#include "fov_changer.h"
#include "fps_indicator.h"
#include "free_camera.h"
#include "hide_ui.h"

/* Misc */
#include "config.h"
#include "fps_unlocker.h"
#include "global_speed_changer.h"
#include "menu_settings.h"
#include "version_info.h"

namespace Cheat
{
	static HOOK LoadLibraryExWHook = {};

	static HMODULE LoadLibraryExWDetour(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags)
	{
		HMODULE hModule = CALL_ORIGINAL(LoadLibraryExWHook, LoadLibraryExWDetour, lpLibFileName, hFile, dwFlags);

		if (!hIl2Cpp)
		{
			if (hModule && hModule == GetModuleHandleW(L"telemetry.dll"))
			{
				hIl2Cpp = GetModuleHandleW(L"GameAssembly.dll");

				/* Adventure */
				AutoLoot::Setup();
				AutoQuest::Setup();
				DumbEnemies::Setup();
				Noclip::Setup();
				Peeking::Setup();
				PhoneChat::Setup();
				SkipCutscene::Setup();

				/* Battle */
				BattleSpeedChanger::Setup();
				CritIndicator::Setup();

				/* Visuals */
				FovChanger::Setup();
				FpsIndicator::Setup();
				FreeCamera::Setup();
				HideUi::Setup();

				/* Misc */
				Config::Setup();
				FpsUnlocker::Setup();
				GlobalSpeedChanger::Setup();
				MenuSettings::Setup();
				VersionInfo::Setup();
			}
		}

		return hModule;
	}

	void MenuAdventure()
	{
		AutoLoot::Menu();
		AutoQuest::Menu();
		DumbEnemies::Menu();
		Noclip::Menu();
		Peeking::Menu();
		PhoneChat::Menu();
		SkipCutscene::Menu();
	}

	void MenuBattle()
	{
		BattleSpeedChanger::Menu();
		CritIndicator::Menu();
	}

	void MenuVisuals()
	{
		FovChanger::Menu();
		FpsIndicator::Menu();
		FreeCamera::Menu();
		HideUi::Menu();
	}

	void MenuMisc()
	{
		Config::Menu();
		FpsUnlocker::Menu();
		GlobalSpeedChanger::Menu();
		MenuSettings::Menu();
		VersionInfo::Menu();
	}

	void BeforeFrame()
	{
		/* Adventure */
		AutoLoot::BeforeFrame();
		AutoQuest::BeforeFrame();
		DumbEnemies::BeforeFrame();
		Noclip::BeforeFrame();
		Peeking::BeforeFrame();
		PhoneChat::BeforeFrame();
		SkipCutscene::BeforeFrame();

		/* Battle */
		BattleSpeedChanger::BeforeFrame();
		CritIndicator::BeforeFrame();

		/* Visuals */
		FovChanger::BeforeFrame();
		FpsIndicator::BeforeFrame();
		FreeCamera::BeforeFrame();
		HideUi::BeforeFrame();

		/* Misc */
		Config::BeforeFrame();
		FpsUnlocker::BeforeFrame();
		GlobalSpeedChanger::BeforeFrame();
		MenuSettings::BeforeFrame();
		VersionInfo::BeforeFrame();
	}

	void OnFrame()
	{
		/* Adventure */
		AutoLoot::OnFrame();
		AutoQuest::OnFrame();
		DumbEnemies::OnFrame();
		Noclip::OnFrame();
		Peeking::OnFrame();
		PhoneChat::OnFrame();
		SkipCutscene::OnFrame();

		/* Battle */
		BattleSpeedChanger::OnFrame();
		CritIndicator::OnFrame();

		/* Visuals */
		FovChanger::OnFrame();
		FpsIndicator::OnFrame();
		FreeCamera::OnFrame();
		HideUi::OnFrame();

		/* Misc */
		Config::OnFrame();
		FpsUnlocker::OnFrame();
		GlobalSpeedChanger::OnFrame();
		MenuSettings::OnFrame();
		VersionInfo::OnFrame();
	}

	bool Setup()
	{
		HMODULE hKernelBase = GetModuleHandleW(L"kernelbase.dll");

		if (!hKernelBase)
		{
			return FALSE;
		}

		if (!IsHookActive(&LoadLibraryExWHook) && !CreateHook(&LoadLibraryExWHook, GetProcAddress(hKernelBase, "LoadLibraryExW"), LoadLibraryExWDetour, TRUE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
