#include "pch.h"

#include "auto_quest.h"

#include <float.h>

#include "unitysdk/RPG/Client/DialogueManager.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/MainMissionData.h"
#include "unitysdk/RPG/Client/MissionModule.h"
#include "unitysdk/RPG/Client/MissionWaypointInfo.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/SubMissionData.h"
#include "unitysdk/RPG/Client/TalkModule.h"
#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/EntityType.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/System/Collections/Generic/List_1.h"
#include "unitysdk/UnityEngine/GameObject.h"
#include "unitysdk/UnityEngine/Transform.h"
#include "unitysdk/UnityEngine/Vector3.h"

namespace AutoQuest
{
	enum class LookupResult
	{
		Found,
		NotReady,
		NoQuest,
		NoObjective,
		TargetOnAnotherMap,
		UnsupportedTarget,
		TargetNotLoaded,
	};

	struct QuestTarget
	{
		RPG::Client::SubMissionData* SubMission;
		RPG::GameCore::GameEntity* Entity;
		System::UInt32 SubMissionID;
		System::UInt32 Progress;
		System::UInt32 RuntimeID;
	};

	static bool HasObjective = false;
	static bool HasInteracted = false;
	static bool PendingInteract = false;
	static bool DialogueSeenForObjective = false;
	static DWORD NextActionTick = 0;
	static DWORD RetryTick = 0;
	static int InteractionRetries = 0;
	static System::UInt32 LastSubMissionID = 0;
	static System::UInt32 LastProgress = 0;
	static System::UInt32 LastRuntimeID = 0;
	static const char* QuestStatus = "Idle";

	static RPG::Client::GamePhaseType GetCurrentPhase()
	{
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (GamePhaseManager && *GamePhaseManager)
		{
			return (*GamePhaseManager)->get_CurrentGamePhaseType();
		}

		return RPG::Client::GamePhaseType::Unknown;
	}

	static System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* GetEntityList()
	{
		RPG::GameCore::EntityManager* EntityManager = RPG::GameCore::AdventureStatic::GetEntityManager();

		if (!EntityManager)
		{
			return NULL;
		}

		RPG::GameCore::GameWorld* World = EntityManager->get_OwnerWorldRef();

		if (!World)
		{
			return NULL;
		}

		return World->_EntityList;
	}

	static bool GetEntityPosition(RPG::GameCore::GameEntity* Entity, UnityEngine::Vector3* Position)
	{
		if (!Entity || !Position)
		{
			return false;
		}

		UnityEngine::GameObject* GameObject = Entity->get_UnityGO();

		if (!GameObject)
		{
			return false;
		}

		UnityEngine::Transform* Transform = GameObject->get_transform();

		if (!Transform)
		{
			return false;
		}

		*Position = Transform->get_position();
		return true;
	}

	static bool SetEntityPosition(RPG::GameCore::GameEntity* Entity, const UnityEngine::Vector3& Position)
	{
		if (!Entity)
		{
			return false;
		}

		UnityEngine::GameObject* GameObject = Entity->get_UnityGO();

		if (!GameObject)
		{
			return false;
		}

		UnityEngine::Transform* Transform = GameObject->get_transform();

		if (!Transform)
		{
			return false;
		}

		UnityEngine::Vector3 Value = Position;
		Transform->set_position(Value);
		return true;
	}

	static float DistanceSquared(const UnityEngine::Vector3& A, const UnityEngine::Vector3& B)
	{
		float DeltaX = A.x - B.x;
		float DeltaY = A.y - B.y;
		float DeltaZ = A.z - B.z;
		return DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ;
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

	static bool SendKey(WORD VirtualKey)
	{
		if (!IsGameForeground())
		{
			return false;
		}

		INPUT Inputs[2] = {};

		Inputs[0].type = INPUT_KEYBOARD;
		Inputs[0].ki.wVk = VirtualKey;
		Inputs[0].ki.wScan = (WORD)MapVirtualKeyW(VirtualKey, MAPVK_VK_TO_VSC);
		Inputs[0].ki.dwFlags = 0;

		Inputs[1] = Inputs[0];
		Inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;

		return SendInput(2, Inputs, sizeof(INPUT)) == 2;
	}

	static DWORD GetDelayMs()
	{
		float Delay = Options.AutoQuestDelay;

		if (Delay < 0.2f)
		{
			Delay = 0.2f;
		}
		else if (Delay > 10.0f)
		{
			Delay = 10.0f;
		}

		return (DWORD)(Delay * 1000.0f);
	}

	static RPG::Client::ModuleManager* GetModuleManager()
	{
		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (ModuleManager && *ModuleManager)
		{
			return *ModuleManager;
		}

		return NULL;
	}

	static RPG::Client::DialogueManager* GetDialogueManager()
	{
		RPG::Client::DialogueManager** DialogueManager = RPG::Client::GlobalVars::StaticGet_s_DialogueManager();

		if (DialogueManager && *DialogueManager)
		{
			return *DialogueManager;
		}

		return NULL;
	}

	static RPG::Client::TalkModule* GetTalkModule()
	{
		RPG::Client::ModuleManager* ModuleManager = GetModuleManager();
		return ModuleManager ? ModuleManager->TalkModule : NULL;
	}

	static bool IsNpcEntityType(RPG::GameCore::EntityType Type)
	{
		return Type == RPG::GameCore::EntityType::NPC ||
			Type == RPG::GameCore::EntityType::StoryCharacter ||
			Type == RPG::GameCore::EntityType::AtmoNpc ||
			Type == RPG::GameCore::EntityType::Partner;
	}

	static bool IsExpectedEntityType(RPG::GameCore::EntityType Type, RPG::GameCore::MissionWayPointType WayPointType)
	{
		if (WayPointType == RPG::GameCore::MissionWayPointType::NPC)
		{
			return IsNpcEntityType(Type);
		}

		if (WayPointType == RPG::GameCore::MissionWayPointType::Prop)
		{
			return Type == RPG::GameCore::EntityType::Prop ||
				Type == RPG::GameCore::EntityType::PuzzleGameObjectProp;
		}

		return false;
	}

	static RPG::GameCore::GameEntity* ResolveTargetEntity(const RPG::Client::MissionWaypointInfo& Info, RPG::GameCore::GameEntity* Player, bool HasPlayerPosition, const UnityEngine::Vector3& PlayerPosition)
	{
		RPG::GameCore::EntityManager* EntityManager = RPG::GameCore::AdventureStatic::GetEntityManager();

		if (EntityManager && Info.GroupID != 0 && Info.EntityID != 0)
		{
			RPG::GameCore::GameEntity* Entity = EntityManager->FindEntityByGroupEntityID(Info.GroupID, Info.EntityID);

			if (Entity && Entity != Player && Entity->get_RuntimeID() != 0)
			{
				return Entity;
			}
		}

		System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* Entities = GetEntityList();

		if (!Entities || !Entities->_items)
		{
			return NULL;
		}

		RPG::GameCore::GameEntity* ByServerID = NULL;
		RPG::GameCore::GameEntity* ByType = NULL;
		float BestDistance = FLT_MAX;

		for (int i = 0; i < Entities->_size; i++)
		{
			RPG::GameCore::GameEntity* Entity = Entities->_items->vector[i];

			if (!Entity || Entity == Player || Entity->_EntityType == RPG::GameCore::EntityType::LocalPlayer)
			{
				continue;
			}

			if (Entity->get_RuntimeID() == 0)
			{
				continue;
			}

			if (Info.GroupID != 0)
			{
				if (Entity->get_GroupID() != Info.GroupID)
				{
					continue;
				}
			}
			else if (Info.EntityID == 0 || Entity->get_GroupEntityID() != Info.EntityID)
			{
				continue;
			}

			if (Info.EntityID != 0)
			{
				if (Entity->get_GroupEntityID() == Info.EntityID)
				{
					return Entity;
				}

				if (!ByServerID && Entity->get_ServerEntityID() == Info.EntityID)
				{
					ByServerID = Entity;
				}
			}

			if (IsExpectedEntityType(Entity->_EntityType, Info.Type))
			{
				if (!HasPlayerPosition)
				{
					if (!ByType)
					{
						ByType = Entity;
					}
				}
				else
				{
					UnityEngine::Vector3 EntityPosition = {};

					if (GetEntityPosition(Entity, &EntityPosition))
					{
						float Distance = DistanceSquared(PlayerPosition, EntityPosition);

						if (Distance < BestDistance)
						{
							BestDistance = Distance;
							ByType = Entity;
						}
					}
				}
			}
		}

		return ByServerID ? ByServerID : ByType;
	}

	static bool ResolveSubMissionTarget(RPG::Client::SubMissionData* SubMission, RPG::GameCore::GameEntity* Player, bool HasPlayerPosition, const UnityEngine::Vector3& PlayerPosition, QuestTarget* Target, bool& TargetOnOtherMap, bool& UnsupportedTarget, bool& TargetNotLoaded)
	{
		if (!SubMission || SubMission->get_IsFinish() || SubMission->get_IsTakenAndNotstarted() || !SubMission->get_IsStart())
		{
			return false;
		}

		RPG::Client::MissionWaypointInfo Info = SubMission->GetWaypointInfo();

		if (Info.MissionWaypointInfoType == RPG::Client::MissionWaypointInfoType::Assist)
		{
			return false;
		}

		if (Info.Type == RPG::GameCore::MissionWayPointType::None)
		{
			return false;
		}

		if (!Info.TargetInCurrentMap)
		{
			TargetOnOtherMap = true;
			return false;
		}

		if (Info.Type != RPG::GameCore::MissionWayPointType::NPC && Info.Type != RPG::GameCore::MissionWayPointType::Prop)
		{
			UnsupportedTarget = true;
			return false;
		}

		RPG::GameCore::GameEntity* Entity = ResolveTargetEntity(Info, Player, HasPlayerPosition, PlayerPosition);

		if (!Entity)
		{
			TargetNotLoaded = true;
			return false;
		}

		System::UInt32 RuntimeID = Entity->get_RuntimeID();

		if (RuntimeID == 0)
		{
			TargetNotLoaded = true;
			return false;
		}

		Target->SubMission = SubMission;
		Target->Entity = Entity;
		Target->SubMissionID = SubMission->get_ID();
		Target->Progress = SubMission->get_CurrentProgress();
		Target->RuntimeID = RuntimeID;
		return true;
	}

	static LookupResult FindQuestTarget(QuestTarget* Target)
	{
		if (!Target)
		{
			return LookupResult::NoObjective;
		}

		*Target = {};

		RPG::Client::ModuleManager* ModuleManager = GetModuleManager();

		if (!ModuleManager || !ModuleManager->MissionModule)
		{
			return LookupResult::NotReady;
		}

		RPG::Client::MissionModule* MissionModule = ModuleManager->MissionModule;
		RPG::Client::MainMissionData* TrackingMission = MissionModule->get_TrackingMission();

		if (!TrackingMission || TrackingMission->get_IsFinish())
		{
			return LookupResult::NoQuest;
		}

		System::UInt32 MainMissionID = TrackingMission->ID;
		RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();
		UnityEngine::Vector3 PlayerPosition = {};
		bool HasPlayerPosition = GetEntityPosition(Player, &PlayerPosition);
		bool TargetOnOtherMap = false;
		bool UnsupportedTarget = false;
		bool TargetNotLoaded = false;

		auto ConsiderList = [&](System::Collections::Generic::List_1<RPG::Client::SubMissionData*>* SubMissions, bool FilterByMainMission) -> bool
		{
			if (!SubMissions || !SubMissions->_items)
			{
				return false;
			}

			for (int i = 0; i < SubMissions->_size; i++)
			{
				RPG::Client::SubMissionData* SubMission = SubMissions->_items->vector[i];

				if (!SubMission)
				{
					continue;
				}

				if (FilterByMainMission && SubMission->get_MainMissionID() != MainMissionID)
				{
					continue;
				}

				if (ResolveSubMissionTarget(SubMission, Player, HasPlayerPosition, PlayerPosition, Target, TargetOnOtherMap, UnsupportedTarget, TargetNotLoaded))
				{
					return true;
				}
			}

			return false;
		};

		if (ConsiderList(TrackingMission->get_SubMissions(), false))
		{
			return LookupResult::Found;
		}

		if (ConsiderList(MissionModule->GetAllUnfinishSubmissions(), true))
		{
			return LookupResult::Found;
		}

		if (TargetNotLoaded)
		{
			return LookupResult::TargetNotLoaded;
		}

		if (TargetOnOtherMap)
		{
			return LookupResult::TargetOnAnotherMap;
		}

		if (UnsupportedTarget)
		{
			return LookupResult::UnsupportedTarget;
		}

		return LookupResult::NoObjective;
	}

	static void SetLookupStatus(LookupResult Result)
	{
		switch (Result)
		{
		case LookupResult::NotReady:
			QuestStatus = "Waiting for mission data...";
			break;
		case LookupResult::NoQuest:
			QuestStatus = "No tracked quest. Track one in the Quest menu first.";
			break;
		case LookupResult::NoObjective:
			QuestStatus = "The tracked quest has no active in-map objective.";
			break;
		case LookupResult::TargetOnAnotherMap:
			QuestStatus = "The objective is on another map. Switch maps manually.";
			break;
		case LookupResult::UnsupportedTarget:
			QuestStatus = "The objective must be handled manually (combat, anchor, or minigame).";
			break;
		case LookupResult::TargetNotLoaded:
			QuestStatus = "The objective target is not loaded yet.";
			break;
		default:
			break;
		}
	}

	static void ClearObjective()
	{
		HasObjective = false;
		HasInteracted = false;
		PendingInteract = false;
		DialogueSeenForObjective = false;
		RetryTick = 0;
		InteractionRetries = 0;
		LastSubMissionID = 0;
		LastProgress = 0;
		LastRuntimeID = 0;
	}

	static void ResetRun()
	{
		ClearObjective();
		NextActionTick = 0;
		QuestStatus = "Idle";
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Auto Quest");

		ImGui::Checkbox("Enable", &Options.AutoQuest);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Follows the tracked quest's current in-map NPC or prop objective. Teleports to it, then interacts after Delay. It does not switch maps, fight combat objectives, or choose dialogue options.");
		}

		if (Options.AutoQuest)
		{
			ImGui::Indent();

			ImGui::SliderFloat("Delay", &Options.AutoQuestDelay, 0.2f, 10.0f, "%.2f s");
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Time to wait after teleporting before pressing F, and between Space presses while advancing dialogue.");
			}

			ImGui::Checkbox("Auto Talk", &Options.AutoQuestAutoTalk);
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Sends Space to advance dialogue text while Auto Quest is running. Dialogue choices still require manual selection.");
			}

			ImGui::Spacing();
			ImGui::TextWrapped("Status: %s", QuestStatus);

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
		if (!Options.AutoQuest)
		{
			ResetRun();
			return;
		}

		if (GetCurrentPhase() != RPG::Client::GamePhaseType::Adventure)
		{
			ClearObjective();
			NextActionTick = 0;
			QuestStatus = "Waiting for Adventure mode.";

			return;
		}

		if (!IsGameForeground())
		{
			PendingInteract = false;
			QuestStatus = "Game window is not focused.";

			return;
		}

		DWORD Now = GetTickCount();
		DWORD DelayMs = GetDelayMs();
		RPG::Client::DialogueManager* DialogueManager = GetDialogueManager();

		if (DialogueManager)
		{
			if (DialogueManager->get_IsInDialog())
			{
				PendingInteract = false;
				DialogueSeenForObjective = true;

				if (!Options.AutoQuestAutoTalk)
				{
					QuestStatus = "Dialogue open. Advance it manually.";
					return;
				}

				RPG::Client::TalkModule* TalkModule = GetTalkModule();

				if (!TalkModule)
				{
					QuestStatus = "Waiting for dialogue data...";
					return;
				}

				if (TalkModule->get_IsWaitingChoice())
				{
					QuestStatus = "Dialogue choice waiting. Select it manually.";
					return;
				}

				if ((LONG)(Now - NextActionTick) < 0)
				{
					return;
				}

				if (!SendKey(VK_SPACE))
				{
					QuestStatus = "Game window is not focused.";
					return;
				}

				NextActionTick = Now + DelayMs;
				QuestStatus = "Advancing dialogue...";

				return;
			}

			if (DialogueManager->get_IsInPerformance())
			{
				PendingInteract = false;
				QuestStatus = "Waiting for the current scene to finish...";

				return;
			}
		}

		QuestTarget Target = {};
		LookupResult Result = FindQuestTarget(&Target);

		if (Result != LookupResult::Found)
		{
			PendingInteract = false;

			if (Result == LookupResult::NoQuest || Result == LookupResult::NoObjective || Result == LookupResult::TargetOnAnotherMap || Result == LookupResult::UnsupportedTarget)
			{
				ClearObjective();
			}

			SetLookupStatus(Result);
			return;
		}

		bool NewObjective = !HasObjective || Target.SubMissionID != LastSubMissionID || Target.Progress != LastProgress || Target.RuntimeID != LastRuntimeID;

		if (NewObjective)
		{
			HasObjective = true;
			HasInteracted = false;
			PendingInteract = false;
			DialogueSeenForObjective = false;
			RetryTick = 0;
			InteractionRetries = 0;
			LastSubMissionID = Target.SubMissionID;
			LastProgress = Target.Progress;
			LastRuntimeID = Target.RuntimeID;
			NextActionTick = Now;
		}

		if (HasInteracted)
		{
			if (!DialogueSeenForObjective && InteractionRetries == 0 && (LONG)(Now - RetryTick) >= 0)
			{
				HasInteracted = false;
				InteractionRetries++;
				NextActionTick = Now + 500;
				QuestStatus = "Interaction did not register. Retrying...";
				return;
			}

			QuestStatus = "Interacted. Waiting for the quest to update...";
			return;
		}

		if (PendingInteract)
		{
			if ((LONG)(Now - NextActionTick) < 0)
			{
				QuestStatus = "Teleported. Waiting before interaction...";
				return;
			}

			RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();
			UnityEngine::Vector3 TargetPosition = {};
			UnityEngine::Vector3 PlayerPosition = {};

			if (!Player || !GetEntityPosition(Target.Entity, &TargetPosition))
			{
				PendingInteract = false;
				NextActionTick = Now + 500;
				QuestStatus = "The objective target is not ready.";

				return;
			}

			if (!GetEntityPosition(Player, &PlayerPosition) || DistanceSquared(PlayerPosition, TargetPosition) > 4.0f)
			{
				if (!SetEntityPosition(Player, TargetPosition))
				{
					PendingInteract = false;
					NextActionTick = Now + 500;
					QuestStatus = "Could not teleport to the objective.";

					return;
				}

				NextActionTick = Now + DelayMs;
				QuestStatus = "Repositioned. Waiting before interaction...";

				return;
			}

			if (!SendKey((WORD)'F'))
			{
				PendingInteract = false;
				NextActionTick = Now + 500;
				QuestStatus = "Game window is not focused.";

				return;
			}

			PendingInteract = false;
			HasInteracted = true;
			NextActionTick = Now + 600;
			RetryTick = Now + 2500;
			QuestStatus = "Interacted. Waiting for the quest to update...";

			return;
		}

		if ((LONG)(Now - NextActionTick) < 0)
		{
			return;
		}

		RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();
		UnityEngine::Vector3 TargetPosition = {};

		if (!Player || !GetEntityPosition(Target.Entity, &TargetPosition) || !SetEntityPosition(Player, TargetPosition))
		{
			NextActionTick = Now + 500;
			QuestStatus = "Could not teleport to the objective.";

			return;
		}

		PendingInteract = true;
		NextActionTick = Now + DelayMs;
		QuestStatus = "Teleported. Waiting before interaction...";
	}

	bool Setup()
	{
		return TRUE;
	}
}
