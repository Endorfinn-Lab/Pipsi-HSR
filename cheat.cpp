#include "pch.h"

#include "cheat.h"

/* Adventure */
#include "auto_loot.h"
#include "auto_interact.h"
#include "auto_puzzle.h"
#include "bookmarks.h"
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
#include "combat_stats.h"
#include "crit_indicator.h"

/* Visuals */
#include "esp.h"
#include "fov_changer.h"
#include "fps_indicator.h"
#include "free_camera.h"
#include "hide_ui.h"
#include "skin_unlocker.h"

/* Misc */
#include "config.h"
#include "fps_unlocker.h"
#include "global_speed_changer.h"
#include "log_viewer.h"
#include "menu_settings.h"
#include "version_info.h"

namespace Cheat
{
	static char MenuSearchText[64] = {};

	static char MenuLower(char Value)
	{
		return (Value >= 'A' && Value <= 'Z') ? (char)(Value + 32) : Value;
	}

	void SetMenuSearch(const char* Search)
	{
		if (!Search)
		{
			MenuSearchText[0] = '\0';
			return;
		}

		strncpy_s(MenuSearchText, sizeof(MenuSearchText), Search, _TRUNCATE);
	}

	bool MenuMatchesSearch(const char* Keywords)
	{
		if (!MenuSearchText[0])
		{
			return true;
		}

		if (!Keywords)
		{
			return false;
		}

		char Needle[64] = {};

		for (size_t i = 0; MenuSearchText[i] && i + 1 < sizeof(Needle); ++i)
		{
			Needle[i] = MenuLower(MenuSearchText[i]);
		}

		const size_t NeedleLength = strlen(Needle);

		for (size_t i = 0; Keywords[i]; ++i)
		{
			size_t j = 0;

			while (j < NeedleLength && Keywords[i + j] && MenuLower(Keywords[i + j]) == Needle[j])
			{
				++j;
			}

			if (j == NeedleLength)
			{
				return true;
			}
		}

		return false;
	}

	static HOOK LoadLibraryExWHook = {};
	static HOOK RPGApplicationOnUpdateHook = {};
	static bool LoggedFirstGameUpdate = false;
	static bool TableResolved = false;
	static bool SdkReady = false;
	static bool ConfigLoaded = false;
	static bool VersionLoaded = false;
	static bool GameHooksReady = false;
	static DWORD LastHookAttempt = 0;
	static bool PanicWasDown = false;

	static void DisableAllFeatures()
	{
		Options.FpsIndicator = false;
		Options.FovChanger = false;
		Options.HideUi = false;
		Options.HideHud = false;
		Options.Esp = false;
		Options.SkinUnlocker = false;
		Options.FpsUnlocker = false;
		Options.DumbEnemies = false;
		Options.GlobalSpeedChanger = false;
		Options.Noclip = false;
		Options.FreeCamera = false;
		Options.Peeking = false;
		Options.CritIndicator = false;
		Options.CombatStats = false;
		Options.BattleSpeedChanger = false;
		Options.SkipCutscene = false;
		Options.SkipCutsceneAuto = false;
		Options.PhoneSkipChatDelay = false;
		Options.PhoneAutoReply = false;
		Options.AutoLoot = false;
		Options.AutoInteract = false;
		Options.AutoDialogue = false;
		Options.AutoDialogueChoice = false;
		Options.AutoSkipPerformance = false;
		Options.RemoveSkipDialogueConfirm = false;
		Options.TeleportToQuest = false;
		Options.InfiniteTechnique = false;
		Options.UnlockAutoBattle = false;
		Options.AutoBattleAutoUltimate = false;
		Options.AutoBattleInsertUltraAdvance = false;
		Options.VacuumMonster = false;
		Options.AutoPuzzle = false;
		PipsiLog("Panic: all features disabled.");
	}

	static void CheckPanicKey()
	{
		if (Options.PanicKey == 0)
		{
			PanicWasDown = false;
			return;
		}

		const bool Down = Input::GetKeyStateValue(Options.PanicKey, TRUE) != FALSE;

		if (Down && !PanicWasDown)
		{
			DisableAllFeatures();
		}

		PanicWasDown = Down;
	}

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

		CheckPanicKey();

		// Run game-world work on the game's main update thread. The overlay's
		// Present callback belongs to the render thread, where mutating Unity
		// transforms, cameras and Time values is unsafe.
		AutoLoot::Update();
		AutoInteract::Update();
		AutoPuzzle::Update();
		Bookmarks::Update();
		DialogueTools::Update();
		MarkedQuest::Update();
		InfiniteTechnique::Update();
		Noclip::Update();
		VacuumMonster::Update();
		AutoBattle::Update();
		CombatStats::Update();
		Esp::Update();
		HideUi::Update();
		SkinUnlocker::Update();
		FpsUnlocker::Update();
		GlobalSpeedChanger::Update();
	}

	static bool SetupGameHooks()
	{
		bool Ready = true;

		/* Adventure */
		Ready &= AutoLoot::Setup() != FALSE;
		Ready &= AutoInteract::Setup() != FALSE;
		Ready &= AutoPuzzle::Setup() != FALSE;
		Ready &= Bookmarks::Setup() != FALSE;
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
		CombatStats::Setup();
		CritIndicator::Setup();

		/* Visuals */
		Ready &= Esp::Setup() != FALSE;
		Ready &= FovChanger::Setup() != FALSE;
		FpsIndicator::Setup();
		Ready &= FreeCamera::Setup() != FALSE;
		Ready &= HideUi::Setup() != FALSE;
		Ready &= SkinUnlocker::Setup() != FALSE;

		/* Misc */
		Ready &= Config::Setup() != FALSE;
		Ready &= FpsUnlocker::Setup() != FALSE;
		Ready &= GlobalSpeedChanger::Setup() != FALSE;
		LogViewer::Setup();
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
		if (MenuMatchesSearch("Auto Loot chest collectible loot")) AutoLoot::Menu();
		if (MenuMatchesSearch("Auto Interact F interact prop")) AutoInteract::Menu();
		if (MenuMatchesSearch("Auto Puzzle puzzle cable optical rubik pillar insertion jigsaw")) AutoPuzzle::Menu();
		if (MenuMatchesSearch("Teleport Bookmarks bookmark save position")) Bookmarks::Menu();
		if (MenuMatchesSearch("Auto Dialogue Remove Skip Confirmation dialogue skip auto skip performance")) DialogueTools::Menu();
		if (MenuMatchesSearch("Teleport to Marked Quest quest teleport")) MarkedQuest::Menu();
		if (MenuMatchesSearch("Infinite Technique")) InfiniteTechnique::Menu();
		if (MenuMatchesSearch("Dumb Enemies")) DumbEnemies::Menu();
		if (MenuMatchesSearch("Noclip")) Noclip::Menu();
		if (MenuMatchesSearch("Peeking")) Peeking::Menu();
		if (MenuMatchesSearch("Phone Chat")) PhoneChat::Menu();
		if (MenuMatchesSearch("Skip Cutscene")) SkipCutscene::Menu();
		if (MenuMatchesSearch("Vacuum Monster")) VacuumMonster::Menu();
		if (MenuMatchesSearch("Global Speed Changer")) GlobalSpeedChanger::Menu();
	}

	void MenuBattle()
	{
		if (MenuMatchesSearch("Battle Speed Changer")) BattleSpeedChanger::Menu();
		if (MenuMatchesSearch("Combat Stats Damage Meter DPS")) CombatStats::Menu();
		if (MenuMatchesSearch("Crit Indicator")) CritIndicator::Menu();
		if (MenuMatchesSearch("Unlock Auto Battle")) AutoBattle::Menu();
	}

	void MenuVisuals()
	{
		if (MenuMatchesSearch("ESP Markers tracker chest collectible")) Esp::Menu();
		if (MenuMatchesSearch("FOV Changer")) FovChanger::Menu();
		if (MenuMatchesSearch("FPS Indicator")) FpsIndicator::Menu();
		if (MenuMatchesSearch("Free Camera")) FreeCamera::Menu();
		if (MenuMatchesSearch("Hide UI")) HideUi::Menu();
		if (MenuMatchesSearch("Skin Unlocker skin visual")) SkinUnlocker::Menu();
	}

	void MenuMisc()
	{
		if (MenuMatchesSearch("Config profile save load reset")) Config::Menu();
		if (MenuMatchesSearch("FPS Unlocker")) FpsUnlocker::Menu();
		if (MenuMatchesSearch("Menu Settings Hotkeys panic disable all")) MenuSettings::Menu();
		if (MenuMatchesSearch("Version Updates")) VersionInfo::Menu();
		if (MenuMatchesSearch("Log Viewer")) LogViewer::Menu();

		if (MenuMatchesSearch("Credits Endorfinn"))
		{
			ImGui::BeginGroupPanel("Credits");
			ImGui::Text("Pipsi-HSR");
			ImGui::TextDisabled("Credit: Endorfinn-Lab");
			ImGui::EndGroupPanel();
		}
	}

	void BeforeFrame()
	{
		/* Adventure */
		AutoLoot::BeforeFrame();
		AutoInteract::BeforeFrame();
		AutoPuzzle::BeforeFrame();
		Bookmarks::BeforeFrame();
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
		CombatStats::BeforeFrame();
		CritIndicator::BeforeFrame();

		/* Visuals */
		Esp::BeforeFrame();
		FovChanger::BeforeFrame();
		FpsIndicator::BeforeFrame();
		FreeCamera::BeforeFrame();
		HideUi::BeforeFrame();
		SkinUnlocker::BeforeFrame();

		/* Misc */
		Config::BeforeFrame();
		FpsUnlocker::BeforeFrame();
		GlobalSpeedChanger::BeforeFrame();
		LogViewer::BeforeFrame();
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
		AutoInteract::OnFrame();
		Bookmarks::OnFrame();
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
		CombatStats::OnFrame();
		CritIndicator::OnFrame();

		/* Visuals */
		Esp::OnFrame();
		FovChanger::OnFrame();
		FpsIndicator::OnFrame();
		FreeCamera::OnFrame();
		SkinUnlocker::OnFrame();

		/* Misc */
		Config::OnFrame();
		MenuSettings::OnFrame();
		VersionInfo::OnFrame();
		LogViewer::OnFrame();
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
