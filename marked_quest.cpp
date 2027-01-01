#include "pch.h"

#include "marked_quest.h"

#include <cmath>
#include <cstring>
#include <float.h>

#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/MainMissionData.h"
#include "unitysdk/RPG/Client/MissionModule.h"
#include "unitysdk/RPG/Client/MissionWaypointInfo.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/SubMissionData.h"
#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/EntityType.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/System/Collections/Generic/List_1.h"
#include "unitysdk/UnityEngine/GameObject.h"
#include "unitysdk/UnityEngine/Transform.h"
#include "unitysdk/UnityEngine/Vector3.h"

namespace MarkedQuest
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
		RPG::GameCore::MissionWayPointType WayPointType;
		System::UInt32 GroupID;
		System::UInt32 EntityID;
	};

	static bool WasActive = false;
	static bool TeleportPending = false;
	static DWORD NextAttemptTick = 0;
	static const char* QuestStatus = "Idle";

	static void SetStatus(const char* NewStatus)
	{
		if (!NewStatus || strcmp(QuestStatus, NewStatus) == 0)
		{
			return;
		}

		QuestStatus = NewStatus;
		PipsiLog("MarkedQuest: %s", QuestStatus);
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

	static RPG::Client::ModuleManager* GetModuleManager()
	{
		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (ModuleManager && *ModuleManager)
		{
			return *ModuleManager;
		}

		return NULL;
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

	static bool IsPlayerControlLocked()
	{
		RPG::Client::ModuleManager* ModuleManager = GetModuleManager();

		if (!ModuleManager || !ModuleManager->GamePlayLockModule)
		{
			return false;
		}

		RPG::Client::GamePlayLockModule* GamePlayLockModule = ModuleManager->GamePlayLockModule;

		return GamePlayLockModule->IsLockBy(RPG::Client::LockSource::TaskLockPlayerControl) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::TaskLockAll) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UI) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UIWithoutSound) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PauseGame) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PropInteract) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::FullScreenLock) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::Teleport);
	}

	static System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* GetEntityList()
	{
		RPG::GameCore::EntityManager* EntityManager = RPG::GameCore::AdventureStatic::GetEntityManager();

		if (!EntityManager)
		{
			return NULL;
		}

		RPG::GameCore::GameWorld* World = EntityManager->get_OwnerWorldRef();
		return World ? World->_EntityList : NULL;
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

	static float DistanceSquared(const UnityEngine::Vector3& A, const UnityEngine::Vector3& B)
	{
		float DeltaX = A.x - B.x;
		float DeltaY = A.y - B.y;
		float DeltaZ = A.z - B.z;
		return DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ;
	}

	static UnityEngine::Vector3 ComputeApproachPosition(const UnityEngine::Vector3& Target, const UnityEngine::Vector3& Origin)
	{
		float DeltaX = Origin.x - Target.x;
		float DeltaZ = Origin.z - Target.z;
		float Length = std::sqrt(DeltaX * DeltaX + DeltaZ * DeltaZ);

		if (Length < 0.05f)
		{
			return Target;
		}

		float Offset = Length > 0.85f ? 0.85f : Length;
		return { Target.x + (DeltaX / Length) * Offset, Target.y, Target.z + (DeltaZ / Length) * Offset };
	}

	static bool TeleportNearTarget(RPG::GameCore::GameEntity* Player, const UnityEngine::Vector3& TargetPosition)
	{
		if (!Player)
		{
			return false;
		}

		UnityEngine::GameObject* GameObject = Player->get_UnityGO();

		if (!GameObject)
		{
			return false;
		}

		UnityEngine::Transform* Transform = GameObject->get_transform();

		if (!Transform)
		{
			return false;
		}

		UnityEngine::Vector3 PlayerPosition = TargetPosition;

		if (!GetEntityPosition(Player, &PlayerPosition))
		{
			return false;
		}

		UnityEngine::Vector3 ApproachPosition = ComputeApproachPosition(TargetPosition, PlayerPosition);
		UnityEngine::Vector3 Position = ApproachPosition;
		Transform->set_position(Position);

		float DeltaX = TargetPosition.x - ApproachPosition.x;
		float DeltaZ = TargetPosition.z - ApproachPosition.z;

		if (DeltaX * DeltaX + DeltaZ * DeltaZ > 0.0001f)
		{
			Transform->LookAt_3(TargetPosition);
		}

		return true;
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

			if (Entity && Entity != Player && Entity->get_RuntimeID() != 0 && IsExpectedEntityType(Entity->_EntityType, Info.Type))
			{
				return Entity;
			}
		}

		if (EntityManager && Info.EntityID != 0)
		{
			RPG::GameCore::GameEntity* Entity = EntityManager->FindEntityByServerEntityID(Info.EntityID);

			if (Entity && Entity != Player && Entity->get_RuntimeID() != 0 &&
				(Info.GroupID == 0 || Entity->get_GroupID() == Info.GroupID) &&
				IsExpectedEntityType(Entity->_EntityType, Info.Type))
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

			if (Info.GroupID != 0 && Entity->get_GroupID() != Info.GroupID)
			{
				continue;
			}

			if (Info.GroupID == 0 && Info.EntityID == 0)
			{
				continue;
			}

			if (Info.EntityID != 0)
			{
				if (!IsExpectedEntityType(Entity->_EntityType, Info.Type))
				{
					continue;
				}

				if (Entity->get_GroupEntityID() == Info.EntityID)
				{
					return Entity;
				}

				if (!ByServerID && Entity->get_ServerEntityID() == Info.EntityID)
				{
					ByServerID = Entity;
				}

				continue;
			}

			if (!IsExpectedEntityType(Entity->_EntityType, Info.Type))
			{
				continue;
			}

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

		return Info.EntityID != 0 ? ByServerID : ByType;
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

		if (!Entity || Entity->get_RuntimeID() == 0)
		{
			TargetNotLoaded = true;
			return false;
		}

		Target->SubMission = SubMission;
		Target->Entity = Entity;
		Target->SubMissionID = SubMission->get_ID();
		Target->Progress = SubMission->get_CurrentProgress();
		Target->RuntimeID = Entity->get_RuntimeID();
		Target->WayPointType = Info.Type;
		Target->GroupID = Info.GroupID;
		Target->EntityID = Info.EntityID;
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

				if (!SubMission || (FilterByMainMission && SubMission->get_MainMissionID() != MainMissionID))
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

		if (ConsiderList(TrackingMission->get_SubMissions(), false) ||
			ConsiderList(MissionModule->GetAllUnfinishSubmissions(), true))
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
			SetStatus("Waiting for mission data...");
			break;
		case LookupResult::NoQuest:
			SetStatus("No tracked quest. Track one in the Quest menu first.");
			break;
		case LookupResult::NoObjective:
			SetStatus("The tracked quest has no active in-map objective.");
			break;
		case LookupResult::TargetOnAnotherMap:
			SetStatus("The objective is on another map. Switch maps manually.");
			break;
		case LookupResult::UnsupportedTarget:
			SetStatus("The objective must be handled manually (combat, anchor, or minigame).");
			break;
		case LookupResult::TargetNotLoaded:
			SetStatus("The objective target is not loaded yet.");
			break;
		default:
			break;
		}
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Teleport to Marked Quest", "MED");

		ImGui::Checkbox("Enable", &Options.TeleportToQuest);
		ImGui::SameLine();
		ImGui::Hotkey("##TeleportToQuestHotkey", &Options.TeleportToQuestKey, &Options.TeleportToQuestKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Teleports to the tracked quest's active in-map NPC or prop objective once each time this toggle is switched on. Toggle off and on again to teleport again.");
		}

		if (Options.TeleportToQuest)
		{
			ImGui::Indent();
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
	}

	void Update()
	{
		bool Active = Options.TeleportToQuest && Input::GetKeyStateValue(Options.TeleportToQuestKey, Options.TeleportToQuestKeyHeld);

		if (!Active)
		{
			WasActive = false;
			TeleportPending = false;
			NextAttemptTick = 0;

			if (!Options.TeleportToQuest)
			{
				SetStatus("Idle");
			}

			return;
		}

		if (!WasActive)
		{
			WasActive = true;
			TeleportPending = true;
			NextAttemptTick = 0;
			SetStatus("Finding marked quest...");
		}

		if (!TeleportPending)
		{
			return;
		}

		DWORD Now = GetTickCount();

		if ((LONG)(Now - NextAttemptTick) < 0)
		{
			return;
		}

		if (GetCurrentPhase() != RPG::Client::GamePhaseType::Adventure)
		{
			SetStatus("Waiting for Adventure mode.");
			NextAttemptTick = Now + 500;
			return;
		}

		if (!IsGameForeground())
		{
			SetStatus("Game window is not focused.");
			NextAttemptTick = Now + 500;
			return;
		}

		if (IsPlayerControlLocked())
		{
			SetStatus("Waiting for player control...");
			NextAttemptTick = Now + 500;
			return;
		}

		QuestTarget Target = {};
		LookupResult Result = FindQuestTarget(&Target);

		if (Result != LookupResult::Found)
		{
			SetLookupStatus(Result);
			NextAttemptTick = Now + 500;
			return;
		}

		RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();
		UnityEngine::Vector3 TargetPosition = {};

		if (!Player || !GetEntityPosition(Target.Entity, &TargetPosition) || !TeleportNearTarget(Player, TargetPosition))
		{
			SetStatus("Could not teleport to the marked quest.");
			NextAttemptTick = Now + 500;
			return;
		}

		TeleportPending = false;
		SetStatus("Teleported to the marked quest.");
		PipsiLog("MarkedQuest: teleported to subMission=%u runtimeID=%u waypointType=%d group=%u entity=%u.",
			Target.SubMissionID, Target.RuntimeID, (int)Target.WayPointType, Target.GroupID, Target.EntityID);
	}

	bool GetTrackedTargetEntity(RPG::GameCore::GameEntity** OutEntity)
	{
		if (!OutEntity)
		{
			return false;
		}

		QuestTarget Target = {};

		if (FindQuestTarget(&Target) != LookupResult::Found || !Target.Entity)
		{
			return false;
		}

		*OutEntity = Target.Entity;
		return true;
	}

	bool Setup()
	{
		return TRUE;
	}
}
