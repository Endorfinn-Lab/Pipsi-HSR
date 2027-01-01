#include "pch.h"

#include "combat_stats.h"

#include "unitysdk/RPG/Client/BattleGamePhase.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/GameCore/BattleInstance.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/GameEntity.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/RPG/GameCore/PVECharacterStt.h"
#include "unitysdk/RPG/GameCore/StatisticsComponent.h"

namespace CombatStats
{
	struct StatsSnapshot
	{
		bool Valid;
		unsigned int BattleTurns;
		unsigned int AvatarTurns;
		unsigned int BattleRounds;
		float PerformTime;
		float Damage;
		float Dps;
		int SlotCount;
		float SlotDamage[4];
	};

	static StatsSnapshot Snapshot = {};
	static SRWLOCK SnapshotLock = SRWLOCK_INIT;
	static DWORD NextScanTick = 0;

	static bool IsActive()
	{
		return Options.CombatStats && Input::GetKeyStateValue(Options.CombatStatsKey, Options.CombatStatsKeyHeld);
	}

	static void ClearSnapshot()
	{
		AcquireSRWLockExclusive(&SnapshotLock);
		Snapshot = {};
		ReleaseSRWLockExclusive(&SnapshotLock);
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Combat Stats / Damage Meter");

		ImGui::Checkbox("Enable", &Options.CombatStats);
		ImGui::SameLine();
		ImGui::Hotkey("##CombatStatsHotkey", &Options.CombatStatsKey, &Options.CombatStatsKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Shows battle damage, DPS, turns and rounds from the live battle statistics while in a normal battle.");
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
		StatsSnapshot Local = {};

		AcquireSRWLockShared(&SnapshotLock);
		Local = Snapshot;
		ReleaseSRWLockShared(&SnapshotLock);

		if (!Local.Valid)
		{
			return;
		}

		ImGui::SetNextWindowPos(ImVec2(12.0f, 140.0f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowBgAlpha(0.78f);

		if (ImGui::Begin("Combat Stats", NULL, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoInputs))
		{
			ImGui::Text("Damage: %.0f", Local.Damage);
			ImGui::Text("DPS: %.0f", Local.Dps);
			ImGui::Text("Turns: %u  (Avatar %u)", Local.BattleTurns, Local.AvatarTurns);
			ImGui::Text("Rounds: %u", Local.BattleRounds);
			ImGui::Text("Perform time: %.2f s", Local.PerformTime);

			for (int i = 0; i < Local.SlotCount && i < 4; ++i)
			{
				ImGui::Text("Slot %d: %.0f", i + 1, Local.SlotDamage[i]);
			}
		}

		ImGui::End();
	}

	void Update()
	{
		if (!IsActive())
		{
			ClearSnapshot();
			NextScanTick = 0;
			return;
		}

		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (!GamePhaseManager || !*GamePhaseManager)
		{
			ClearSnapshot();
			return;
		}

		if ((*GamePhaseManager)->get_CurrentGamePhaseType() != RPG::Client::GamePhaseType::Battle)
		{
			ClearSnapshot();
			NextScanTick = 0;
			return;
		}

		DWORD Now = GetTickCount();

		if ((LONG)(Now - NextScanTick) < 0)
		{
			return;
		}

		NextScanTick = Now + 200;

		RPG::Client::BattleGamePhase* BattleGamePhase = (RPG::Client::BattleGamePhase*)(*GamePhaseManager)->_CurrentPhase;

		if (!BattleGamePhase || !BattleGamePhase->_BattleInstance)
		{
			ClearSnapshot();
			return;
		}

		RPG::GameCore::GameWorld* World = BattleGamePhase->_BattleInstance->_GameWorld;

		if (!World || !World->_EntityManager || !World->_EntityManager->_LevelEntity_k__BackingField)
		{
			ClearSnapshot();
			return;
		}

		RPG::GameCore::StatisticsComponent* Stats = GetComponent<RPG::GameCore::StatisticsComponent>(
			World->_EntityManager->_LevelEntity_k__BackingField,
			RPG::GameCore::StatisticsComponent_TypeDefinitionIndex,
			"RPG.GameCore",
			"StatisticsComponent");

		if (!Stats)
		{
			ClearSnapshot();
			return;
		}

		StatsSnapshot Local = {};
		Local.Valid = true;
		Local.BattleTurns = Stats->_totalBattleTurns;
		Local.AvatarTurns = Stats->_totalAvatarTurns;
		Local.BattleRounds = Stats->_totalBattleRounds;
		Local.PerformTime = Stats->_totalSkillPerformTime;

		if (Stats->_LightTeamStt)
		{
			Local.SlotCount = Stats->_LightTeamStt->max_length < 4 ? Stats->_LightTeamStt->max_length : 4;

			for (int i = 0; i < Local.SlotCount; ++i)
			{
				RPG::GameCore::PVECharacterStt* Stt = Stats->_LightTeamStt->vector[i];

				if (Stt)
				{
					Local.SlotDamage[i] = Stt->FLDANBDGGLO.ToFloat();
					Local.Damage += Local.SlotDamage[i];
				}
			}
		}

		Local.Dps = Local.PerformTime > 0.01f ? Local.Damage / Local.PerformTime : 0.0f;

		AcquireSRWLockExclusive(&SnapshotLock);
		Snapshot = Local;
		ReleaseSRWLockExclusive(&SnapshotLock);
	}

	bool Setup()
	{
		return TRUE;
	}
}
