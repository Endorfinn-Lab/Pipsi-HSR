#include "pch.h"

#include "combat_stats.h"

#include "unitysdk/RPG/Client/BattleGamePhase.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/MemberData.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/TeamData.h"
#include "unitysdk/RPG/Client/TeamModule.h"
#include "unitysdk/RPG/GameCore/BattleInstance.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/GameEntity.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/RPG/GameCore/PVECharacterStt.h"
#include "unitysdk/RPG/GameCore/StatisticsComponent.h"
#include "unitysdk/System/String.h"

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
		char Names[4][48];
		float DpsHistory[120];
		int DpsCount;
	};

	static StatsSnapshot Snapshot = {};
	static SRWLOCK SnapshotLock = SRWLOCK_INIT;
	static DWORD NextScanTick = 0;
	static RPG::GameCore::BattleInstance* LastStatsBattle = NULL;
	static float DpsHistory[120] = {};
	static int DpsHistoryCount = 0;
	static float PreviousDamage = 0.0f;
	static DWORD PreviousDamageTick = 0;

	static bool IsActive()
	{
		return Options.CombatStats && Input::GetKeyStateValue(Options.CombatStatsKey, Options.CombatStatsKeyHeld);
	}

	static void CopyWideToUtf8(System::String* Source, char* Destination, int DestinationSize)
	{
		if (!Source || Source->m_stringLength <= 0)
		{
			Destination[0] = '\0';
			return;
		}

		int Written = WideCharToMultiByte(CP_UTF8, 0, &Source->m_firstChar, Source->m_stringLength,
			Destination, DestinationSize - 1, NULL, NULL);

		if (Written < 0)
		{
			Written = 0;
		}

		Destination[Written] = '\0';
	}

	static void ClearSnapshot()
	{
		AcquireSRWLockExclusive(&SnapshotLock);
		Snapshot = {};
		ReleaseSRWLockExclusive(&SnapshotLock);
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Combat Stats / Damage Meter", "LOW");

		ImGui::Checkbox("Enable", &Options.CombatStats);
		ImGui::SameLine();
		ImGui::Hotkey("##CombatStatsHotkey", &Options.CombatStatsKey, &Options.CombatStatsKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Shows battle damage, DPS, turns, rounds, character names per slot and a DPS history graph from the live battle statistics while in a normal battle.");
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
				ImGui::Text("%s: %.0f", Local.Names[i][0] ? Local.Names[i] : "Slot", Local.SlotDamage[i]);
			}

			if (Local.DpsCount > 1)
			{
				float GraphMax = 100.0f;

				for (int i = 0; i < Local.DpsCount; ++i)
				{
					if (Local.DpsHistory[i] > GraphMax)
					{
						GraphMax = Local.DpsHistory[i];
					}
				}

				ImGui::PlotLines("##DpsGraph", Local.DpsHistory, Local.DpsCount, 0, "DPS", 0.0f, GraphMax * 1.1f, ImVec2(240.0f, 52.0f));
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
			LastStatsBattle = NULL;
			DpsHistoryCount = 0;
			PreviousDamage = 0.0f;
			PreviousDamageTick = 0;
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
			LastStatsBattle = NULL;
			DpsHistoryCount = 0;
			PreviousDamage = 0.0f;
			PreviousDamageTick = 0;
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

		if (LastStatsBattle != BattleGamePhase->_BattleInstance)
		{
			LastStatsBattle = BattleGamePhase->_BattleInstance;
			DpsHistoryCount = 0;
			PreviousDamage = 0.0f;
			PreviousDamageTick = 0;

			for (int i = 0; i < 120; ++i)
			{
				DpsHistory[i] = 0.0f;
			}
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
			RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();
			RPG::Client::TeamData* Team = NULL;

			if (ModuleManager && *ModuleManager && (*ModuleManager)->TeamModule)
			{
				Team = (*ModuleManager)->TeamModule->GetCurrentTeam();
			}

			for (int i = 0; i < Local.SlotCount; ++i)
			{
				RPG::GameCore::PVECharacterStt* Stt = Stats->_LightTeamStt->vector[i];
				snprintf(Local.Names[i], sizeof(Local.Names[i]), "Slot %d", i + 1);

				if (Team)
				{
					RPG::Client::MemberData* Member = Team->GetMemberDataByIndex((System::UInt32)i);

					if (Member)
					{
						System::String* Name = Member->get_Name();

						if (!Name || Name->m_stringLength <= 0)
						{
							Name = Member->get_FullName();
						}

						if (Name && Name->m_stringLength > 0)
						{
							CopyWideToUtf8(Name, Local.Names[i], sizeof(Local.Names[i]));
						}
					}
				}

				if (Stt)
				{
					Local.SlotDamage[i] = Stt->FLDANBDGGLO.ToFloat();
					Local.Damage += Local.SlotDamage[i];
				}
			}
		}

		Local.Dps = Local.PerformTime > 0.01f ? Local.Damage / Local.PerformTime : 0.0f;

		if (PreviousDamageTick == 0)
		{
			PreviousDamage = Local.Damage;
			PreviousDamageTick = Now;
		}
		else if ((LONG)(Now - PreviousDamageTick) >= 500)
		{
			const float DeltaSeconds = (Now - PreviousDamageTick) / 1000.0f;
			float InstantDps = DeltaSeconds > 0.001f ? (Local.Damage - PreviousDamage) / DeltaSeconds : 0.0f;

			if (InstantDps < 0.0f)
			{
				InstantDps = 0.0f;
			}

			if (DpsHistoryCount < 120)
			{
				DpsHistory[DpsHistoryCount++] = InstantDps;
			}
			else
			{
				for (int i = 1; i < 120; ++i)
				{
					DpsHistory[i - 1] = DpsHistory[i];
				}

				DpsHistory[119] = InstantDps;
			}

			PreviousDamage = Local.Damage;
			PreviousDamageTick = Now;
		}

		Local.DpsCount = DpsHistoryCount;

		for (int i = 0; i < DpsHistoryCount; ++i)
		{
			Local.DpsHistory[i] = DpsHistory[i];
		}

		AcquireSRWLockExclusive(&SnapshotLock);
		Snapshot = Local;
		ReleaseSRWLockExclusive(&SnapshotLock);
	}

	bool Setup()
	{
		return TRUE;
	}
}
