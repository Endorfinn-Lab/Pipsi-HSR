#include "pch.h"

#include "vacuum_monster.h"

#include <cmath>

#include "unitysdk/RPG/Client/AdventurePhase.h"
#include "unitysdk/RPG/Client/DialogueManager.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/MapNpcDef.h"
#include "unitysdk/RPG/Client/MapNpcType.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/NPCManager.h"
#include "unitysdk/RPG/Client/TalkModule.h"
#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/RPG/GameCore/AliveState.h"
#include "unitysdk/RPG/GameCore/EntityType.h"
#include "unitysdk/RPG/GameCore/GameEntityExtensions.h"
#include "unitysdk/RPG/GameCore/NPCComponent.h"
#include "unitysdk/RPG/GameCore/NPCMonsterPurposeType.h"
#include "unitysdk/System/Collections/Generic/List_1.h"
#include "unitysdk/UnityEngine/GameObject.h"
#include "unitysdk/UnityEngine/Transform.h"
#include "unitysdk/UnityEngine/Vector3.h"

namespace VacuumMonster
{
	static DWORD NextApplyTick = 0;
	static const DWORD ApplyIntervalMs = 350;
	static const int MaxPullsPerTick = 24;
	static const float MaxVerticalDifference = 3.5f;
	static const float RingHysteresis = 0.55f;

	static RPG::GameCore::GameEntity* GetLocalPlayer()
	{
		return RPG::GameCore::AdventureStatic::GetLocalPlayer();
	}

	static RPG::Client::GamePhaseType GetCurrentPhase()
	{
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (GamePhaseManager && *GamePhaseManager)
		{
			return (*GamePhaseManager)->get_CurrentGamePhaseType();
		}

		return RPG::Client::GamePhaseType::Unknown;
	}

	static bool IsActive()
	{
		return Options.VacuumMonster && Input::GetKeyStateValue(Options.VacuumMonsterKey, Options.VacuumMonsterKeyHeld);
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

		RPG::Client::GamePlayLockModule* GamePlayLockModule = (*ModuleManager)->GamePlayLockModule;

		return GamePlayLockModule->IsLockBy(RPG::Client::LockSource::TaskLockPlayerControl) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::TaskLockAll) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UI) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UIWithoutSound) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PauseGame) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PropInteract) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::FullScreenLock) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::Teleport);
	}

	static bool IsOverworldMonster(RPG::GameCore::GameEntity* Entity, RPG::GameCore::GameEntity* Player)
	{
		if (!Entity || Entity == Player || Entity->HasDisposed || Entity->Disposing)
		{
			return false;
		}

		if (Entity->_EntityType != RPG::GameCore::EntityType::NPCMonster &&
			Entity->_EntityType != RPG::GameCore::EntityType::Monster)
		{
			return false;
		}

		if (Entity->get_RuntimeID() == 0 || Entity->get_StateAlive() != RPG::GameCore::AliveState::Alive)
		{
			return false;
		}

		if (!RPG::GameCore::GameEntityExtensions::IsEnemyOf(Entity, Player))
		{
			return false;
		}

		RPG::GameCore::NPCComponent* NPC = GetComponent<RPG::GameCore::NPCComponent>(
			Entity,
			RPG::GameCore::NPCComponent_TypeDefinitionIndex,
			"RPG.GameCore",
			"NPCComponent");

		if (!NPC || !NPC->_AdvCharCtrlCmpt || !NPC->get_IsMonster())
		{
			return false;
		}

		RPG::Client::MapNpcDef* MapNpcDef = NPC->get_MapNpcDef();

		if (MapNpcDef)
		{
			if (MapNpcDef->get_MapNpcType() != RPG::Client::MapNpcType::Monster)
			{
				return false;
			}

			// Leave special encounters (FarmElement / Stagnant Shadow, Rogue
			// relic guardians) where they are; only pull regular overworld
			// monsters.
			if (MapNpcDef->get_PurposeType() != RPG::GameCore::NPCMonsterPurposeType::Normal)
			{
				return false;
			}
		}

		return true;
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Vacuum Monster", "MED");

		ImGui::Checkbox("Enable", &Options.VacuumMonster);
		ImGui::SameLine();
		ImGui::Hotkey("##VacuumMonsterHotkey", &Options.VacuumMonsterKey, &Options.VacuumMonsterKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Pulls living overworld monsters within Radius to a ring around you.\nSpecial encounters (FarmElement / RogueRelic) are left untouched.");
		}

		if (Options.VacuumMonster)
		{
			ImGui::Indent();
			ImGui::SliderFloat("Radius", &Options.VacuumMonsterRadius, 2.0f, 100.0f, "%.0f m");
			ImGui::TextDisabled("Pulls regular monsters inside the radius to a small ring.");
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
		if (!IsActive() || GetCurrentPhase() != RPG::Client::GamePhaseType::Adventure)
		{
			NextApplyTick = 0;
			return;
		}

		if (!IsGameForeground() || IsDialogueOrPerformanceOpen() || IsPlayerControlLocked())
		{
			return;
		}

		DWORD Now = GetTickCount();

		if ((LONG)(Now - NextApplyTick) < 0)
		{
			return;
		}

		NextApplyTick = Now + ApplyIntervalMs;

		RPG::GameCore::GameEntity* Player = GetLocalPlayer();

		if (!Player || !Player->get_UnityGO() || !Player->get_UnityGO()->get_transform())
		{
			return;
		}

		RPG::Client::AdventurePhase* AdventurePhase = RPG::GameCore::AdventureStatic::GetAdventurePhase();

		if (!AdventurePhase)
		{
			return;
		}

		RPG::Client::NPCManager* NPCManager = AdventurePhase->GetNPCManager();

		if (!NPCManager)
		{
			return;
		}

		System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* Monsters = NPCManager->GetAllMonsterNpc();

		if (!Monsters || !Monsters->_items || Monsters->_size <= 0)
		{
			return;
		}

		UnityEngine::Vector3 PlayerPosition = Player->get_UnityGO()->get_transform()->get_position();
		float Radius = Options.VacuumMonsterRadius;

		if (Radius < 2.0f)
		{
			Radius = 2.0f;
		}
		else if (Radius > 100.0f)
		{
			Radius = 100.0f;
		}

		float RadiusSquared = Radius * Radius;
		int PulledCount = 0;
		int Slot = 0;

		for (int i = 0; i < Monsters->_size && PulledCount < MaxPullsPerTick; i++)
		{
			RPG::GameCore::GameEntity* Entity = Monsters->_items->vector[i];

			if (!IsOverworldMonster(Entity, Player))
			{
				continue;
			}

			UnityEngine::GameObject* GameObject = Entity->get_UnityGO();

			if (!GameObject)
			{
				continue;
			}

			UnityEngine::Transform* Transform = GameObject->get_transform();

			if (!Transform)
			{
				continue;
			}

			UnityEngine::Vector3 Position = Transform->get_position();
			float DeltaX = Position.x - PlayerPosition.x;
			float DeltaY = Position.y - PlayerPosition.y;
			float DeltaZ = Position.z - PlayerPosition.z;

			if (DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ > RadiusSquared)
			{
				continue;
			}

			// Do not drag monsters across floors or through large height
			// changes; they would snap back or fall out of the map.
			if (DeltaY > MaxVerticalDifference || DeltaY < -MaxVerticalDifference)
			{
				continue;
			}

			float Angle = (float)Slot * 2.39996323f;
			float RingRadius = 1.25f + (float)(Slot % 4) * 0.55f;
			UnityEngine::Vector3 Target = {
				PlayerPosition.x + std::cos(Angle) * RingRadius,
				PlayerPosition.y,
				PlayerPosition.z + std::sin(Angle) * RingRadius
			};

			float TargetDeltaX = Position.x - Target.x;
			float TargetDeltaY = Position.y - Target.y;
			float TargetDeltaZ = Position.z - Target.z;

			// Hysteresis: once a monster is already sitting on its ring slot,
			// leave it alone instead of rewriting its transform every tick.
			if (TargetDeltaX * TargetDeltaX + TargetDeltaY * TargetDeltaY + TargetDeltaZ * TargetDeltaZ < RingHysteresis * RingHysteresis)
			{
				Slot++;
				continue;
			}

			RPG::GameCore::NPCComponent* NPC = GetComponent<RPG::GameCore::NPCComponent>(
				Entity,
				RPG::GameCore::NPCComponent_TypeDefinitionIndex,
				"RPG.GameCore",
				"NPCComponent");
			UnityEngine::Vector3 TargetOnGround = Target;

			// Sync both presentation and gameplay positions: the transform
			// drives rendering while SetPosition updates entity/component
			// state; _ResetMonsterPos keeps "return to spawn" behavior from
			// walking the monster back to its original location.
			Transform->set_position(TargetOnGround);
			RPG::GameCore::GameEntityExtensions::SetPosition(Entity, TargetOnGround);

			if (NPC)
			{
				NPC->_ResetMonsterPos = TargetOnGround;
			}

			Slot++;
			PulledCount++;
		}
	}

	bool Setup()
	{
		return TRUE;
	}
}
