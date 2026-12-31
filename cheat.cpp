#include "pch.h"

#include "cheat.h"

/* Adventure */
#include "auto_loot.h"
#include "auto_puzzle.h"
#include "dialogue_tools.h"
#include "dumb_enemies.h"
#include "infinite_technique.h"
#include "marked_quest.h"
#include "noclip.h"
#include "peeking.h"
#include "phone_chat.h"
#include "skip_cutscene.h"
#include "vacuum_monster.h"

/* Battle */
#include "auto_battle.h"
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
	static HOOK RPGApplicationOnUpdateHook = {};
	static bool LoggedFirstGameUpdate = false;
	static bool TableResolved = false;
	static bool SdkReady = false;
	static bool ConfigLoaded = false;
	static bool VersionLoaded = false;
	static bool GameHooksReady = false;
	static DWORD LastHookAttempt = 0;

	static HMODULE LoadLibraryExWDetour(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags)
	{
		HMODULE hModule = CALL_ORIGINAL(LoadLibraryExWHook, LoadLibraryExWDetour, lpLibFileName, hFile, dwFlags);

		if (!hIl2Cpp && hModule)
		{
			// Only discover the modules here. Installing hooks while the loader
			// lock is held is unsafe and often fails because IL2CPP has not
			// resolved its jump-table pointers yet. Setup happens on the first
			// rendered frame instead.
			HMODULE GameAssembly = GetModuleHandleW(L"GameAssembly.dll");

			if (GameAssembly && GetModuleHandleW(L"UnityPlayer.dll"))
			{
				hIl2Cpp = GameAssembly;
			}
		}

		return hModule;
	}

	static System::Void RPGApplicationOnUpdateDetour(RPG::Client::RPGApplication* _this)
	{
		CALL_ORIGINAL(RPGApplicationOnUpdateHook, RPGApplicationOnUpdateDetour, _this);

		if (!LoggedFirstGameUpdate)
		{
			LoggedFirstGameUpdate = true;
			PipsiLog("Game update hook is active.");
		}

		// Run game-world work on the game's main update thread. The overlay's
		// Present callback belongs to the render thread, where mutating Unity
		// transforms, cameras and Time values is unsafe.
		AutoLoot::Update();
		AutoPuzzle::Update();
		DialogueTools::Update();
		MarkedQuest::Update();
		InfiniteTechnique::Update();
		Noclip::Update();
		VacuumMonster::Update();
		AutoBattle::Update();
		HideUi::Update();
		FpsUnlocker::Update();
		GlobalSpeedChanger::Update();
	}

	static bool SetupGameHooks()
	{
		bool Ready = true;

		/* Adventure */
		Ready &= AutoLoot::Setup() != FALSE;
		Ready &= AutoPuzzle::Setup() != FALSE;
		Ready &= DialogueTools::Setup() != FALSE;
		Ready &= DumbEnemies::Setup() != FALSE;
		Ready &= InfiniteTechnique::Setup() != FALSE;
		Ready &= MarkedQuest::Setup() != FALSE;
		Ready &= Noclip::Setup() != FALSE;
		Ready &= Peeking::Setup() != FALSE;
		Ready &= PhoneChat::Setup() != FALSE;
		Ready &= SkipCutscene::Setup() != FALSE;
		Ready &= VacuumMonster::Setup() != FALSE;

		/* Battle */
		Ready &= AutoBattle::Setup() != FALSE;
		Ready &= BattleSpeedChanger::Setup() != FALSE;
		CritIndicator::Setup();

		/* Visuals */
		Ready &= FovChanger::Setup() != FALSE;
		FpsIndicator::Setup();
		Ready &= FreeCamera::Setup() != FALSE;
		Ready &= HideUi::Setup() != FALSE;

		/* Misc */
		Ready &= Config::Setup() != FALSE;
		Ready &= FpsUnlocker::Setup() != FALSE;
		Ready &= GlobalSpeedChanger::Setup() != FALSE;
		MenuSettings::Setup();

		if (!IsHookActive(&RPGApplicationOnUpdateHook) && !CreateHook(&RPGApplicationOnUpdateHook, (PBYTE)hIl2Cpp + RPG_CLIENT_RPGAPPLICATION_ONUPDATE_OFFSET, RPGApplicationOnUpdateDetour, FALSE))
		{
			Ready = false;
		}

		return Ready;
	}

	bool EnsureInitialized()
	{
		PipsiEnableLogging();

		if (!hIl2Cpp)
		{
			HMODULE GameAssembly = GetModuleHandleW(L"GameAssembly.dll");

			if (GameAssembly && GetModuleHandleW(L"UnityPlayer.dll"))
			{
				hIl2Cpp = GameAssembly;
				PipsiLog("IL2CPP modules detected: GameAssembly=%p UnityPlayer=%p", GameAssembly, GetModuleHandleW(L"UnityPlayer.dll"));
			}
		}

		if (!hIl2Cpp)
		{
			return false;
		}

		if (!SdkReady)
		{
			if (!TableResolved)
			{
				if (!UnitySDK::ResolveTable())
				{
					static DWORD LastTableLog = 0;
					DWORD Now = GetTickCount();

					if (LastTableLog == 0 || (Now - LastTableLog) >= 5000)
					{
						LastTableLog = Now;
						PipsiLog("Waiting for the UnityPlayer dispatch table...");
					}

					return false;
				}

				TableResolved = true;
			}

			if (!UnitySDK::BuildMap())
			{
				static DWORD LastMapLog = 0;
				DWORD Now = GetTickCount();

				if (LastMapLog == 0 || (Now - LastMapLog) >= 5000)
				{
					LastMapLog = Now;
					PipsiLog("Waiting for the IL2CPP class map...");
				}

				return false;
			}

			SdkReady = true;
			PipsiLog("IL2CPP class map ready: %zu classes.", UnitySDK::g_classes ? UnitySDK::g_classes->size() : (size_t)0);
		}

		if (!ConfigLoaded)
		{
			ConfigLoaded = true;
			Config::Setup();
		}

		if (!VersionLoaded)
		{
			VersionLoaded = true;
			VersionInfo::Setup();
		}

		if (GameHooksReady)
		{
			return true;
		}

		DWORD Now = GetTickCount();

		if (LastHookAttempt != 0 && (Now - LastHookAttempt) < 1000)
		{
			return true;
		}

		LastHookAttempt = Now;

		if (SetupGameHooks())
		{
			GameHooksReady = true;
			PipsiLog("All game hooks initialized successfully.");
		}
		else
		{
			PipsiLog("Some game hooks are not ready; retrying in 1 second.");
		}

		return true;
	}

	void MenuAdventure()
	{
		AutoLoot::Menu();
		AutoPuzzle::Menu();
		DialogueTools::Menu();
		MarkedQuest::Menu();
		InfiniteTechnique::Menu();
		DumbEnemies::Menu();
		Noclip::Menu();
		Peeking::Menu();
		PhoneChat::Menu();
		SkipCutscene::Menu();
		VacuumMonster::Menu();
		GlobalSpeedChanger::Menu();
	}

	void MenuBattle()
	{
		BattleSpeedChanger::Menu();
		CritIndicator::Menu();
		AutoBattle::Menu();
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
		MenuSettings::Menu();
		VersionInfo::Menu();

		ImGui::BeginGroupPanel("Credits");
		ImGui::Text("Pipsi-HSR");
		ImGui::TextDisabled("Credit: Endorfinn-Lab");
		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
		/* Adventure */
		AutoLoot::BeforeFrame();
		AutoPuzzle::BeforeFrame();
		DialogueTools::BeforeFrame();
		DumbEnemies::BeforeFrame();
		InfiniteTechnique::BeforeFrame();
		MarkedQuest::BeforeFrame();
		Noclip::BeforeFrame();
		Peeking::BeforeFrame();
		PhoneChat::BeforeFrame();
		SkipCutscene::BeforeFrame();
		VacuumMonster::BeforeFrame();

		/* Battle */
		AutoBattle::BeforeFrame();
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
		if (!EnsureInitialized())
		{
			return;
		}

		/* Adventure */
		DialogueTools::OnFrame();
		AutoPuzzle::OnFrame();
		DumbEnemies::OnFrame();
		InfiniteTechnique::OnFrame();
		MarkedQuest::OnFrame();
		Peeking::OnFrame();
		PhoneChat::OnFrame();
		SkipCutscene::OnFrame();
		VacuumMonster::OnFrame();

		/* Battle */
		AutoBattle::OnFrame();
		BattleSpeedChanger::OnFrame();
		CritIndicator::OnFrame();

		/* Visuals */
		FovChanger::OnFrame();
		FpsIndicator::OnFrame();
		FreeCamera::OnFrame();

		/* Misc */
		Config::OnFrame();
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
