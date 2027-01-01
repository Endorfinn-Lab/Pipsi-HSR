#include "pch.h"

#include "auto_interact.h"

#include <cmath>

#include "auto_loot.h"
#include "unitysdk/RPG/Client/DialogueManager.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/LockSource.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/TalkModule.h"
#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/EntityType.h"
#include "unitysdk/RPG/GameCore/GameEntity.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/RPG/GameCore/PropComponent.h"
#include "unitysdk/RPG/GameCore/PropType.h"
#include "unitysdk/System/Collections/Generic/List_1.h"
#include "unitysdk/UnityEngine/GameObject.h"
#include "unitysdk/UnityEngine/Transform.h"
#include "unitysdk/UnityEngine/Vector3.h"

namespace AutoInteract
{
	static char Status[160] = "Idle";
	static DWORD NextPressTick = 0;

	static bool IsActive()
	{
		return Options.AutoInteract && Input::GetKeyStateValue(Options.AutoInteractKey, Options.AutoInteractKeyHeld);
	}

	static bool IsGameForeground()
	{
		HWND ForegroundWindow = GetForegroundWindow();

		if (!ForegroundWindow)
		{
			return false;
		}

		DWORD ProcessID = 0;
		GetWindowThreadProcessId(ForegroundWindow, &ProcessID);
		return ProcessID == GetCurrentProcessId();
	}

	static bool IsDialogueOrPerformanceOpen()
	{
		RPG::Client::DialogueManager** DialogueManager = RPG::Client::GlobalVars::StaticGet_s_DialogueManager();

		if (DialogueManager && *DialogueManager &&
			((*DialogueManager)->get_IsInDialog() || (*DialogueManager)->get_IsInPerformance()))
		{
			return true;
		}

		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (ModuleManager && *ModuleManager && (*ModuleManager)->TalkModule)
		{
			return (*ModuleManager)->TalkModule->get_IsWaitingChoice();
		}

		return false;
	}

	static bool IsPlayerControlLocked()
	{
		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (!ModuleManager || !*ModuleManager || !(*ModuleManager)->GamePlayLockModule)
		{
			return false;
		}

		RPG::Client::GamePlayLockModule* LockModule = (*ModuleManager)->GamePlayLockModule;

		return LockModule->IsLockBy(RPG::Client::LockSource::TaskLockPlayerControl) ||
			LockModule->IsLockBy(RPG::Client::LockSource::TaskLockAll) ||
			LockModule->IsLockBy(RPG::Client::LockSource::UI) ||
			LockModule->IsLockBy(RPG::Client::LockSource::UIWithoutSound) ||
			LockModule->IsLockBy(RPG::Client::LockSource::PauseGame) ||
			LockModule->IsLockBy(RPG::Client::LockSource::PropInteract) ||
			LockModule->IsLockBy(RPG::Client::LockSource::FullScreenLock) ||
			LockModule->IsLockBy(RPG::Client::LockSource::Teleport);
	}

	static bool SendF()
	{
		if (!IsGameForeground())
		{
			return false;
		}

		INPUT Inputs[2] = {};
		Inputs[0].type = INPUT_KEYBOARD;
		Inputs[0].ki.wVk = 'F';
		Inputs[0].ki.wScan = (WORD)MapVirtualKeyW('F', MAPVK_VK_TO_VSC);
		Inputs[1] = Inputs[0];
		Inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
		return SendInput(2, Inputs, sizeof(INPUT)) == 2;
	}

	static RPG::GameCore::GameEntity* FindNearestInteractable(RPG::GameCore::GameEntity* Player, float Range, const UnityEngine::Vector3& PlayerPosition)
	{
		RPG::GameCore::EntityManager* EntityManager = RPG::GameCore::AdventureStatic::GetEntityManager();

		if (!EntityManager)
		{
			return NULL;
		}

		RPG::GameCore::GameWorld* World = EntityManager->get_OwnerWorldRef();

		if (!World || !World->_EntityList || !World->_EntityList->_items)
		{
			return NULL;
		}

		System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* Entities = World->_EntityList;
		RPG::GameCore::GameEntity* Best = NULL;
		float BestDistance = Range * Range;

		for (int i = 0; i < Entities->_size; ++i)
		{
			RPG::GameCore::GameEntity* Entity = Entities->_items->vector[i];

			if (!Entity || Entity == Player || Entity->HasDisposed || Entity->Disposing || Entity->get_RuntimeID() == 0)
			{
				continue;
			}

			if (Entity->_EntityType != RPG::GameCore::EntityType::Prop)
			{
				continue;
			}

			RPG::GameCore::PropComponent* Prop = GetComponent<RPG::GameCore::PropComponent>(Entity, RPG::GameCore::PropComponent_TypeDefinitionIndex, "RPG.GameCore", "PropComponent");

			if (!Prop || !AutoLoot::IsInteractablePropEntity(Entity))
			{
				continue;
			}

			if (Options.AutoInteractIgnoreLoot && (AutoLoot::IsChestEntityOpenableEntity(Entity) || AutoLoot::IsCollectibleEntity(Entity)))
			{
				continue;
			}

			RPG::GameCore::PropType Type = Prop->get_PropType();

			if (Options.AutoPuzzle && (Type == RPG::GameCore::PropType::PROP_PUZZLES ||
				Type == RPG::GameCore::PropType::PROP_MAZE_PUZZLE ||
				Type == RPG::GameCore::PropType::PROP_MAZE_JIGSAW))
			{
				continue;
			}

			UnityEngine::GameObject* GameObject = Entity->get_UnityGO();

			if (!GameObject || !GameObject->get_transform())
			{
				continue;
			}

			UnityEngine::Vector3 Position = GameObject->get_transform()->get_position();
			float DeltaX = Position.x - PlayerPosition.x;
			float DeltaY = Position.y - PlayerPosition.y;
			float DeltaZ = Position.z - PlayerPosition.z;
			float DistanceSq = DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ;

			if (DistanceSq <= BestDistance)
			{
				BestDistance = DistanceSq;
				Best = Entity;
			}
		}

		return Best;
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Auto Interact (F)", "MED");

		ImGui::Checkbox("Enable", &Options.AutoInteract);
		ImGui::SameLine();
		ImGui::Hotkey("##AutoInteractHotkey", &Options.AutoInteractKey, &Options.AutoInteractKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Automatically presses F on the nearest interactable prop within Range. Does not teleport. Suspended while Auto Loot is enabled.");
		}

		if (Options.AutoInteract)
		{
			ImGui::Indent();
			ImGui::SliderFloat("Range", &Options.AutoInteractRange, 1.0f, 8.0f, "%.1f m");
			ImGui::SliderFloat("Delay", &Options.AutoInteractDelay, 0.3f, 2.0f, "%.2f s");
			ImGui::Checkbox("Ignore chests & collectibles", &Options.AutoInteractIgnoreLoot);
			ImGui::TextWrapped("Status: %s", Status);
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
			NextPressTick = 0;
			strncpy_s(Status, "Idle", _TRUNCATE);
			return;
		}

		if (Options.AutoLoot)
		{
			strncpy_s(Status, "Suspended while Auto Loot is enabled.", _TRUNCATE);
			return;
		}

		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (!GamePhaseManager || !*GamePhaseManager ||
			(*GamePhaseManager)->get_CurrentGamePhaseType() != RPG::Client::GamePhaseType::Adventure)
		{
			strncpy_s(Status, "Waiting for Adventure mode.", _TRUNCATE);
			return;
		}

		if (!IsGameForeground())
		{
			strncpy_s(Status, "Game window is not focused.", _TRUNCATE);
			return;
		}

		if (IsDialogueOrPerformanceOpen() || IsPlayerControlLocked())
		{
			strncpy_s(Status, "Waiting for player control...", _TRUNCATE);
			return;
		}

		DWORD Now = GetTickCount();

		if ((LONG)(Now - NextPressTick) < 0)
		{
			return;
		}

		RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();

		if (!Player || !Player->get_UnityGO() || !Player->get_UnityGO()->get_transform())
		{
			strncpy_s(Status, "Waiting for player...", _TRUNCATE);
			return;
		}

		UnityEngine::Vector3 PlayerPosition = Player->get_UnityGO()->get_transform()->get_position();
		float Range = Options.AutoInteractRange < 1.0f ? 1.0f : Options.AutoInteractRange;
		RPG::GameCore::GameEntity* Target = FindNearestInteractable(Player, Range, PlayerPosition);

		if (!Target)
		{
			strncpy_s(Status, "No interactable prop in range.", _TRUNCATE);
			return;
		}

		float Delay = Options.AutoInteractDelay < 0.3f ? 0.3f : Options.AutoInteractDelay;

		if (SendF())
		{
			snprintf(Status, sizeof(Status), "Pressed F (target=%u).", Target->get_RuntimeID());
			NextPressTick = Now + (DWORD)(Delay * 1000.0f);
		}
		else
		{
			strncpy_s(Status, "Could not send F.", _TRUNCATE);
			NextPressTick = Now + 300;
		}
	}

	bool Setup()
	{
		return TRUE;
	}
}
