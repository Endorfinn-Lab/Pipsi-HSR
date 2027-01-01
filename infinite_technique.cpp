#include "pch.h"

#include "infinite_technique.h"

#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/TeamData.h"
#include "unitysdk/RPG/Client/TeamModule.h"
#include "unitysdk/RPG/GameCore/AdventureSkillCharacterComponent.h"

namespace InfiniteTechnique
{
	static HOOK CostMazeSkillMpHook = {};
	static HOOK CheckLightTeamMPCostHook = {};

	static bool IsActive()
	{
		return Options.InfiniteTechnique != FALSE;
	}

	static bool IsAdventurePhase()
	{
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();
		return GamePhaseManager && *GamePhaseManager &&
			(*GamePhaseManager)->get_CurrentGamePhaseType() == RPG::Client::GamePhaseType::Adventure;
	}

	static void RestoreCurrentTeamMp()
	{
		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (!ModuleManager || !*ModuleManager || !(*ModuleManager)->TeamModule)
		{
			return;
		}

		RPG::Client::TeamData* Team = (*ModuleManager)->TeamModule->GetCurrentTeam();

		if (Team)
		{
			// MP (TeamData+0x50) is the overworld Technique Point pool that
			// _CheckAllowUseSkill_LightTeamMPCost and the HUD read.
			Team->MP = Team->MPMax;
		}
	}

	static System::Void CostMazeSkillMpDetour(RPG::GameCore::AdventureSkillCharacterComponent* _this, System::UInt32 a1, System::UInt32 a2, System::UInt32 a3, System::Int32 a4, System::Boolean a5)
	{
		// The original must run in full: it performs the pre-cost bookkeeping
		// and sends the SceneCastSkillCostMp request (opcode 0x584) that makes
		// the server authorize the technique. Skipping it (the old approach)
		// left only the visual MP bar working while the cast itself never
		// happened. Restore the local pool immediately after the deduct so the
		// bar stays full and the next cast still passes the client gate.
		CALL_ORIGINAL(CostMazeSkillMpHook, CostMazeSkillMpDetour, _this, a1, a2, a3, a4, a5);

		if (IsActive() && IsAdventurePhase())
		{
			RestoreCurrentTeamMp();
		}
	}

	static System::Boolean CheckLightTeamMPCostDetour(RPG::GameCore::AdventureSkillCharacterComponent* _this, System::Int32 a1)
	{
		if (IsActive() && IsAdventurePhase())
		{
			return TRUE;
		}

		return CALL_ORIGINAL(CheckLightTeamMPCostHook, CheckLightTeamMPCostDetour, _this, a1);
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Infinite Technique", "MED");

		ImGui::Checkbox("Enable", &Options.InfiniteTechnique);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Keeps Technique Points full and restores the local cost right after each technique cast, while still sending the cast request normally.");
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
		if (!IsActive() || !IsAdventurePhase())
		{
			return;
		}

		// Server MP-update notifications can lower the local pool between
		// casts; keep it topped up so the client-side gate stays open.
		RestoreCurrentTeamMp();
	}

	bool Setup()
	{
		if (!IsHookActive(&CostMazeSkillMpHook) && !CreateHook(&CostMazeSkillMpHook, (PBYTE)hIl2Cpp + RPG_GAMECORE_ADVENTURESKILLCHARACTERCOMPONENT__COSTMAZESKILLMP_OFFSET, CostMazeSkillMpDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&CheckLightTeamMPCostHook) && !CreateHook(&CheckLightTeamMPCostHook, (PBYTE)hIl2Cpp + RPG_GAMECORE_ADVENTURESKILLCHARACTERCOMPONENT__CHECKALLOWUSESKILL_LIGHTTEAMMPCOST_OFFSET, CheckLightTeamMPCostDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
