#include "pch.h"

#include "auto_battle.h"

#include "unitysdk/RPG/Client/BattleGamePhase.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/OtherSettings.h"
#include "unitysdk/RPG/Client/Prefs.h"
#include "unitysdk/RPG/Client/SettingsPrefs.h"
#include "unitysdk/RPG/Client/SystemOpenModule.h"
#include "unitysdk/RPG/GameCore/BattleInstance.h"
#include "unitysdk/RPG/GameCore/TurnBasedGameMode.h"

namespace AutoBattle
{
	static constexpr System::UInt32 AutoBattleFeatureId = 0x4A3A;

	static HOOK IsUnlockedHook = {};
	static HOOK CanShowHook = {};
	static HOOK IsStageForbidAutoBattleHook = {};

	static RPG::GameCore::BattleInstance* TrackedBattle = NULL;
	static bool AutoBattleConfirmed = false;
	static int ForceAttempts = 0;
	static DWORD NextForceTick = 0;
	static bool PersistedSettingTouched = false;
	static bool OriginalAutoBattleOpen = false;

	static bool IsActive()
	{
		return Options.UnlockAutoBattle != FALSE;
	}

	static bool IsBattlePhase(RPG::Client::GamePhaseType Phase)
	{
		return Phase == RPG::Client::GamePhaseType::Battle || Phase == RPG::Client::GamePhaseType::BattleNew;
	}

	static RPG::Client::OtherSettings* GetOtherSettings()
	{
		RPG::Client::SettingsPrefs* Settings = RPG::Client::Prefs::get_Settings();

		if (!Settings)
		{
			return NULL;
		}

		return Settings->get_Other();
	}

	static System::Boolean IsStageForbidAutoBattleDetour(RPG::GameCore::BattleInstance* _this)
	{
		if (IsActive())
		{
			return FALSE;
		}

		return CALL_ORIGINAL(IsStageForbidAutoBattleHook, IsStageForbidAutoBattleDetour, _this);
	}

	static System::Boolean IsUnlockedDetour(System::UInt32 Id)
	{
		if (IsActive() && Id == AutoBattleFeatureId)
		{
			return TRUE;
		}

		return CALL_ORIGINAL(IsUnlockedHook, IsUnlockedDetour, Id);
	}

	static System::Boolean CanShowDetour(System::UInt32 Id)
	{
		if (IsActive() && Id == AutoBattleFeatureId)
		{
			return TRUE;
		}

		return CALL_ORIGINAL(CanShowHook, CanShowDetour, Id);
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Unlock Auto Battle", "MED");

		ImGui::Checkbox("Enable", &Options.UnlockAutoBattle);

		if (Options.UnlockAutoBattle)
		{
			ImGui::Indent();
			ImGui::Checkbox("Auto Ultimate (AI flag)", &Options.AutoBattleAutoUltimate);
			ImGui::SameLine();
			ImGui::Checkbox("Insert Ultimate in advance", &Options.AutoBattleInsertUltraAdvance);
			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
	}

	void Update()
	{
		if (!IsActive())
		{
			// Restore the persisted AutoBattleOpen value if we changed it, so
			// disabling the feature does not permanently alter the user's
			// in-game setting.
			if (PersistedSettingTouched)
			{
				if (!OriginalAutoBattleOpen)
				{
					RPG::Client::OtherSettings* OtherSettings = GetOtherSettings();

					if (OtherSettings)
					{
						OtherSettings->set_AutoBattleOpen(FALSE);
					}
				}

				PersistedSettingTouched = false;
			}

			TrackedBattle = NULL;
			AutoBattleConfirmed = false;
			ForceAttempts = 0;
			NextForceTick = 0;
			return;
		}

		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (!GamePhaseManager || !*GamePhaseManager || !IsBattlePhase((*GamePhaseManager)->get_CurrentGamePhaseType()))
		{
			TrackedBattle = NULL;
			AutoBattleConfirmed = false;
			ForceAttempts = 0;
			NextForceTick = 0;
			return;
		}

		RPG::Client::BattleGamePhase* BattleGamePhase = (RPG::Client::BattleGamePhase*)(*GamePhaseManager)->_CurrentPhase;

		if (!BattleGamePhase || !BattleGamePhase->_BattleInstance)
		{
			return;
		}

		RPG::GameCore::BattleInstance* BattleInstance = BattleGamePhase->_BattleInstance;

		// BattleGamePhase::SetAutoBattleFlag calls into TurnBasedGameMode
		// without a null check; wait until the battle has a game mode.
		if (!BattleInstance->_TurnBasedGameMode)
		{
			return;
		}

		if (TrackedBattle != BattleInstance)
		{
			TrackedBattle = BattleInstance;
			AutoBattleConfirmed = BattleGamePhase->IsAutoBattle();
			ForceAttempts = 0;
			NextForceTick = 0;
		}

		RPG::GameCore::TurnBasedGameMode* Mode = BattleInstance->_TurnBasedGameMode;

		if (Options.AutoBattleAutoUltimate)
		{
			Mode->AutoInsertUltraSkill = TRUE;
		}

		if (Options.AutoBattleInsertUltraAdvance)
		{
			Mode->InsertUltraAIInAdvance = TRUE;
		}

		if (AutoBattleConfirmed || ForceAttempts >= 3)
		{
			return;
		}

		DWORD Now = GetTickCount();

		if (NextForceTick != 0 && (LONG)(Now - NextForceTick) < 0)
		{
			return;
		}

		if (BattleGamePhase->IsAutoBattle())
		{
			AutoBattleConfirmed = true;
			return;
		}

		// SetAutoBattleFlag path writes OtherSettings.AutoBattleOpen when the
		// value changes. Remember the original value once so it can be
		// restored if the feature is disabled later.
		if (!PersistedSettingTouched)
		{
			RPG::Client::OtherSettings* OtherSettings = GetOtherSettings();

			if (OtherSettings)
			{
				OriginalAutoBattleOpen = OtherSettings->get_AutoBattleOpen() != FALSE;
				PersistedSettingTouched = true;
			}
		}

		// Call once per battle (retried at most 3 times if the battle had not
		// finished initialising yet); never every frame.
		BattleGamePhase->SetAutoBattleFlag(TRUE);
		ForceAttempts++;
		NextForceTick = Now + 700;

		if (BattleGamePhase->IsAutoBattle())
		{
			AutoBattleConfirmed = true;
		}

	}

	bool Setup()
	{
		if (!IsHookActive(&IsUnlockedHook) && !CreateHook(&IsUnlockedHook, (PBYTE)hIl2Cpp + RPG_CLIENT_SYSTEMOPENMODULE_ISUNLOCKED_OFFSET, IsUnlockedDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&CanShowHook) && !CreateHook(&CanShowHook, (PBYTE)hIl2Cpp + RPG_CLIENT_SYSTEMOPENMODULE_CANSHOW_OFFSET, CanShowDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&IsStageForbidAutoBattleHook) && !CreateHook(&IsStageForbidAutoBattleHook, (PBYTE)hIl2Cpp + RPG_GAMECORE_BATTLEINSTANCE_ISSTAGEFORBIDAUTOBATTLE_OFFSET, IsStageForbidAutoBattleDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
