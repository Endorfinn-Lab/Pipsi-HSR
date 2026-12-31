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

	static bool IsActive()
	{
		return Options.InfiniteTechnique && Input::GetKeyStateValue(Options.InfiniteTechniqueKey, Options.InfiniteTechniqueKeyHeld);
	}

	static bool IsAdventurePhase()
	{
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();
		return GamePhaseManager && *GamePhaseManager &&
			(*GamePhaseManager)->get_CurrentGamePhaseType() == RPG::Client::GamePhaseType::Adventure;
	}

	static System::Void CostMazeSkillMpDetour(RPG::GameCore::AdventureSkillCharacterComponent* _this, System::UInt32 a1, System::UInt32 a2, System::UInt32 a3, System::Int32 a4, System::Boolean a5)
	{
		if (IsActive() && IsAdventurePhase())
		{
			return;
		}

		CALL_ORIGINAL(CostMazeSkillMpHook, CostMazeSkillMpDetour, _this, a1, a2, a3, a4, a5);
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Infinite Technique");

		ImGui::Checkbox("Enable", &Options.InfiniteTechnique);
		ImGui::SameLine();
		ImGui::Hotkey("##InfiniteTechniqueHotkey", &Options.InfiniteTechniqueKey, &Options.InfiniteTechniqueKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Keeps Technique Points full and prevents overworld technique MP from being consumed.");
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

		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (!ModuleManager || !*ModuleManager || !(*ModuleManager)->TeamModule)
		{
			return;
		}

		RPG::Client::TeamData* Team = (*ModuleManager)->TeamModule->GetCurrentTeam();

		if (!Team)
		{
			return;
		}

		// MP is the overworld Technique Point pool shown in the HUD.
		Team->MP = Team->MPMax;
	}

	bool Setup()
	{
		if (!IsHookActive(&CostMazeSkillMpHook) && !CreateHook(&CostMazeSkillMpHook, (PBYTE)hIl2Cpp + RPG_GAMECORE_ADVENTURESKILLCHARACTERCOMPONENT__COSTMAZESKILLMP_OFFSET, CostMazeSkillMpDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
