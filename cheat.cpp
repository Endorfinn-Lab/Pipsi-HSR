#include "pch.h"

#include <cstring>

#include "cheat.h"
#include "menu.h"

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
#include "damage_multiplier.h"

/* Visuals */
#include "esp.h"
#include "fov_changer.h"
#include "fps_indicator.h"
#include "free_camera.h"
#include "hide_ui.h"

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
		Options.FpsUnlocker = false;
		Options.DumbEnemies = false;
		Options.GlobalSpeedChanger = false;
		Options.Noclip = false;
		Options.FreeCamera = false;
		Options.Peeking = false;
		Options.CritIndicator = false;
		Options.CombatStats = false;
		Options.DamageMultiplier = false;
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

	void PanicDisableAll()
	{
		DisableAllFeatures();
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
		DamageMultiplier::Update();
		Esp::Update();
		HideUi::Update();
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
		Ready &= DamageMultiplier::Setup() != FALSE;
		CritIndicator::Setup();

		/* Visuals */
		Ready &= Esp::Setup() != FALSE;
		Ready &= FovChanger::Setup() != FALSE;
		FpsIndicator::Setup();
		Ready &= FreeCamera::Setup() != FALSE;
		Ready &= HideUi::Setup() != FALSE;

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

	struct FeatureEntry
	{
		const char* Name;
		const char* Risk;
		bool* Enabled;
		unsigned char* Key;
		bool* Held;
		int Tab;
	};

	static FeatureEntry FeatureTable[] =
	{
		{ "Auto Loot", "MED", &Options.AutoLoot, &Options.AutoLootKey, &Options.AutoLootKeyHeld, 1 },
		{ "Auto Interact", "MED", &Options.AutoInteract, &Options.AutoInteractKey, &Options.AutoInteractKeyHeld, 1 },
		{ "Auto Puzzle", "MED", &Options.AutoPuzzle, &Options.AutoPuzzleKey, &Options.AutoPuzzleKeyHeld, 1 },
		{ "Auto Dialogue", "MED", &Options.AutoDialogue, &Options.AutoDialogueKey, &Options.AutoDialogueKeyHeld, 1 },
		{ "Auto Choose", "HIGH", &Options.AutoDialogueChoice, NULL, NULL, 1 },
		{ "Auto Skip Dialogue/Performance", "HIGH", &Options.AutoSkipPerformance, NULL, NULL, 1 },
		{ "Remove Skip Confirmation", "MED", &Options.RemoveSkipDialogueConfirm, NULL, NULL, 1 },
		{ "Skip Cutscene", "MED", &Options.SkipCutscene, NULL, NULL, 1 },
		{ "Phone: Skip Chat Delay", "LOW", &Options.PhoneSkipChatDelay, NULL, NULL, 1 },
		{ "Phone: Auto Reply", "MED", &Options.PhoneAutoReply, NULL, NULL, 1 },
		{ "Vacuum Monster", "MED", &Options.VacuumMonster, &Options.VacuumMonsterKey, &Options.VacuumMonsterKeyHeld, 1 },
		{ "Infinite Technique", "MED", &Options.InfiniteTechnique, NULL, NULL, 1 },
		{ "Peeking", "LOW", &Options.Peeking, NULL, NULL, 1 },
		{ "Battle Speed Changer", "MED", &Options.BattleSpeedChanger, &Options.BattleSpeedChangerKey, &Options.BattleSpeedChangerKeyHeld, 2 },
		{ "Damage Multiplier", "HIGH", &Options.DamageMultiplier, &Options.DamageMultiplierKey, &Options.DamageMultiplierKeyHeld, 2 },
		{ "Combat Stats", "LOW", &Options.CombatStats, &Options.CombatStatsKey, &Options.CombatStatsKeyHeld, 2 },
		{ "Unlock Auto Battle", "MED", &Options.UnlockAutoBattle, NULL, NULL, 2 },
		{ "Dumb Enemies", "MED", &Options.DumbEnemies, NULL, NULL, 2 },
		{ "Global Speed Changer", "MED", &Options.GlobalSpeedChanger, &Options.GlobalSpeedChangerKey, &Options.GlobalSpeedChangerKeyHeld, 3 },
		{ "Noclip", "MED", &Options.Noclip, &Options.NoclipKey, &Options.NoclipKeyHeld, 3 },
		{ "Free Camera", "LOW", &Options.FreeCamera, &Options.FreeCameraKey, &Options.FreeCameraKeyHeld, 3 },
		{ "FOV Changer", "LOW", &Options.FovChanger, &Options.FovChangerKey, &Options.FovChangerKeyHeld, 3 },
		{ "Teleport to Marked Quest", "MED", &Options.TeleportToQuest, &Options.TeleportToQuestKey, &Options.TeleportToQuestKeyHeld, 3 },
		{ "ESP / Markers", "LOW", &Options.Esp, &Options.EspKey, &Options.EspKeyHeld, 4 },
		{ "Hide UI", "LOW", &Options.HideUi, &Options.HideUiKey, &Options.HideUiKeyHeld, 4 },
		{ "FPS Indicator", "LOW", &Options.FpsIndicator, NULL, NULL, 4 },
		{ "FPS Unlocker", "LOW", &Options.FpsUnlocker, NULL, NULL, 4 },
	};

	static bool IsFeatureEntryActive(const FeatureEntry& Entry)
	{
		if (!Entry.Enabled || !*Entry.Enabled)
		{
			return false;
		}

		if (Entry.Key && Entry.Held)
		{
			return Input::GetKeyStateValue(*Entry.Key, *Entry.Held) != FALSE;
		}

		return true;
	}

	static ImVec4 RiskColor(const char* Risk)
	{
		if (Risk && strcmp(Risk, "HIGH") == 0)
		{
			return ImVec4(1.0f, 0.42f, 0.42f, 1.0f);
		}

		if (Risk && strcmp(Risk, "MED") == 0)
		{
			return ImVec4(1.0f, 0.78f, 0.35f, 1.0f);
		}

		return ImVec4(0.48f, 0.95f, 0.62f, 1.0f);
	}

	static const char* KeyLabel(unsigned char Key)
	{
		if (Key == 0)
		{
			return "NONE";
		}

		const char* Name = Input::GetKeyName(Key);
		return Name ? Name : "UNKNOWN";
	}

	int CountActiveFeatures()
	{
		int Count = 0;

		for (const FeatureEntry& Entry : FeatureTable)
		{
			if (IsFeatureEntryActive(Entry))
			{
				++Count;
			}
		}

		return Count;
	}

	int CountActiveFeaturesInTab(int Tab)
	{
		if (Tab == 0)
		{
			return CountActiveFeatures();
		}

		int Count = 0;

		for (const FeatureEntry& Entry : FeatureTable)
		{
			if (Entry.Tab == Tab && IsFeatureEntryActive(Entry))
			{
				++Count;
			}
		}

		return Count;
	}

	void MenuHome()
	{
		ImGui::BeginGroupPanel("Dashboard");

		ImGui::TextColored(ImVec4(0.62f, 0.82f, 1.0f, 1.0f), "Pipsi-HSR " PIPSI_VERSION);
		ImGui::SameLine();
		ImGui::TextDisabled("| Honkai: Star Rail 4.8.0 | Endorfinn-Lab");
		ImGui::Text("Active features: %d   |   Overlay: %.0f FPS", CountActiveFeatures(), ImGui::GetIO().Framerate);
		ImGui::Text("Menu key: %s   |   Panic key: %s", KeyLabel(Options.MenuKey), KeyLabel(Options.PanicKey));
		ImGui::Spacing();

		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.62f, 0.12f, 0.12f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.78f, 0.18f, 0.18f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.50f, 0.08f, 0.08f, 1.0f));

		if (ImGui::Button("PANIC - Disable All Features", ImVec2(-FLT_MIN, 36.0f)))
		{
			PanicDisableAll();
		}

		ImGui::PopStyleColor(3);

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Turns off every feature toggle (and the same action as your Panic key). Keybinds, menu settings and speed values are kept.");
		}

		ImGui::TextDisabled("Turns off every feature toggle; keybinds, menu settings and speed values are kept.");

		ImGui::EndGroupPanel();

		ImGui::BeginGroupPanel("Quick Toggles");

		struct QuickToggle
		{
			const char* Label;
			bool* Flag;
		};

		static const QuickToggle QuickToggles[] =
		{
			{ "Auto Loot", &Options.AutoLoot },
			{ "Auto Interact", &Options.AutoInteract },
			{ "Auto Dialogue", &Options.AutoDialogue },
			{ "Auto Skip", &Options.AutoSkipPerformance },
			{ "ESP / Markers", &Options.Esp },
			{ "Combat Stats", &Options.CombatStats },
			{ "Global Speed", &Options.GlobalSpeedChanger },
			{ "Damage Multiplier", &Options.DamageMultiplier },
			{ "On-foot Loot", &Options.AutoLootOnFoot },
			{ "Phone Auto Reply", &Options.PhoneAutoReply },
		};

		const float HalfWidth = ImGui::GetContentRegionAvail().x * 0.5f;

		for (int i = 0; i < IM_ARRAYSIZE(QuickToggles); ++i)
		{
			if ((i & 1) != 0)
			{
				ImGui::SameLine(HalfWidth);
			}

			ImGui::Checkbox(QuickToggles[i].Label, QuickToggles[i].Flag);
		}

		ImGui::EndGroupPanel();

		ImGui::BeginGroupPanel("Quick Jump");

		static const char* JumpNames[] = { "Adventure", "Battle", "Movement", "Visuals", "Misc" };

		for (int Tab = 1; Tab <= 5; ++Tab)
		{
			if (Tab > 1)
			{
				ImGui::SameLine();
			}

			char Label[64];
			snprintf(Label, sizeof(Label), "%s (%d)", JumpNames[Tab - 1], CountActiveFeaturesInTab(Tab));

			if (ImGui::SmallButton(Label))
			{
				Menu::SetCurrentTab(Tab);
			}
		}

		ImGui::EndGroupPanel();

		ImGui::BeginGroupPanel("Active Features");

		int ActiveCount = 0;

		for (const FeatureEntry& Entry : FeatureTable)
		{
			if (IsFeatureEntryActive(Entry))
			{
				ImGui::TextColored(RiskColor(Entry.Risk), "[%s] %s", Entry.Risk, Entry.Name);
				++ActiveCount;
			}
		}

		if (ActiveCount == 0)
		{
			ImGui::TextDisabled("No tracked features active. Everything is off.");
		}

		ImGui::TextDisabled("Tip: the Search box searches every tab.");
		ImGui::EndGroupPanel();

		ImGui::BeginGroupPanel("Risk Levels");

		ImGui::TextColored(RiskColor("LOW"), "LOW");
		ImGui::SameLine();
		ImGui::TextWrapped("Visual or client-side convenience; low impact and easily reversible.");

		ImGui::TextColored(RiskColor("MED"), "MEDIUM");
		ImGui::SameLine();
		ImGui::TextWrapped("Changes gameplay, movement, loot, or story flow. Use caution.");

		ImGui::TextColored(RiskColor("HIGH"), "HIGH");
		ImGui::SameLine();
		ImGui::TextWrapped("Can affect server-side state, quest/story progress, or account safety. Use only if you accept the risk.");

		ImGui::EndGroupPanel();
	}

	void MenuAdventure()
	{
		if (MenuMatchesSearch("Auto Loot chest collectible loot on-foot")) AutoLoot::Menu();
		if (MenuMatchesSearch("Auto Interact F interact prop")) AutoInteract::Menu();
		if (MenuMatchesSearch("Auto Puzzle puzzle cable optical rubik pillar insertion jigsaw")) AutoPuzzle::Menu();
		if (MenuMatchesSearch("Auto Dialogue Remove Skip Confirmation dialogue skip auto skip performance")) DialogueTools::Menu();
		if (MenuMatchesSearch("Infinite Technique")) InfiniteTechnique::Menu();
		if (MenuMatchesSearch("Peeking")) Peeking::Menu();
		if (MenuMatchesSearch("Phone Chat skip chat delay auto reply")) PhoneChat::Menu();
		if (MenuMatchesSearch("Skip Cutscene")) SkipCutscene::Menu();
		if (MenuMatchesSearch("Vacuum Monster")) VacuumMonster::Menu();
	}

	void MenuBattle()
	{
		if (MenuMatchesSearch("Battle Speed Changer")) BattleSpeedChanger::Menu();
		if (MenuMatchesSearch("Damage Multiplier damage boost server")) DamageMultiplier::Menu();
		if (MenuMatchesSearch("Combat Stats Damage Meter DPS")) CombatStats::Menu();
		if (MenuMatchesSearch("Unlock Auto Battle")) AutoBattle::Menu();
		if (MenuMatchesSearch("Dumb Enemies")) DumbEnemies::Menu();
		if (MenuMatchesSearch("Crit Indicator")) CritIndicator::Menu();
	}

	void MenuMovement()
	{
		if (MenuMatchesSearch("Global Speed Changer")) GlobalSpeedChanger::Menu();
		if (MenuMatchesSearch("Noclip")) Noclip::Menu();
		if (MenuMatchesSearch("Free Camera")) FreeCamera::Menu();
		if (MenuMatchesSearch("FOV Changer")) FovChanger::Menu();
		if (MenuMatchesSearch("Teleport Bookmarks bookmark save position")) Bookmarks::Menu();
		if (MenuMatchesSearch("Teleport to Marked Quest quest teleport")) MarkedQuest::Menu();
	}

	void MenuVisuals()
	{
		if (MenuMatchesSearch("ESP Markers tracker chest collectible lines")) Esp::Menu();
		if (MenuMatchesSearch("Hide UI")) HideUi::Menu();
		if (MenuMatchesSearch("FPS Indicator")) FpsIndicator::Menu();
		if (MenuMatchesSearch("FPS Unlocker")) FpsUnlocker::Menu();
	}

	void MenuMisc()
	{
		if (MenuMatchesSearch("Config profile save load reset")) Config::Menu();
		if (MenuMatchesSearch("Menu Settings Hotkeys panic disable all")) MenuSettings::Menu();
		if (MenuMatchesSearch("Version Updates")) VersionInfo::Menu();
		if (MenuMatchesSearch("Log Viewer")) LogViewer::Menu();

		if (MenuMatchesSearch("Credits Endorfinn"))
		{
			ImGui::BeginRiskyPanel("Credits", "LOW");
			ImGui::Text("Pipsi-HSR");
			ImGui::TextDisabled("Credit: Endorfinn-Lab");
			ImGui::EndGroupPanel();
		}
	}

	void MenuAll()
	{
		MenuAdventure();
		MenuBattle();
		MenuMovement();
		MenuVisuals();
		MenuMisc();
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
		DamageMultiplier::BeforeFrame();
		CritIndicator::BeforeFrame();

		/* Visuals */
		Esp::BeforeFrame();
		FovChanger::BeforeFrame();
		FpsIndicator::BeforeFrame();
		FreeCamera::BeforeFrame();
		HideUi::BeforeFrame();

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
		DamageMultiplier::OnFrame();
		CritIndicator::OnFrame();

		/* Visuals */
		Esp::OnFrame();
		FovChanger::OnFrame();
		FpsIndicator::OnFrame();
		FreeCamera::OnFrame();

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
