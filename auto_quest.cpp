#include "pch.h"

#include "auto_quest.h"

#include <cmath>
#include <cstring>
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
		RPG::GameCore::MissionWayPointType WayPointType;
		System::UInt32 GroupID;
		System::UInt32 EntityID;
	};

	static bool HasObjective = false;
	static bool HasInteracted = false;
	static bool PendingInteract = false;
	static bool DialogueSeenForObjective = false;
	static DWORD NextActionTick = 0;
	static DWORD RetryTick = 0;
	static DWORD PostDialogueTick = 0;
	static int InteractionRetries = 0;
	static int RepositionAttempts = 0;
	static int SendFailureCount = 0;
	static int CloseUiAttempts = 0;
	static DWORD CloseUiTick = 0;
	static System::UInt32 LastSubMissionID = 0;
	static System::UInt32 LastProgress = 0;
	static System::UInt32 LastRuntimeID = 0;
	static const char* QuestStatus = "Idle";

	static void SetStatus(const char* NewStatus)
	{
		if (!NewStatus || strcmp(QuestStatus, NewStatus) == 0)
		{
			return;
		}

		QuestStatus = NewStatus;
		PipsiLog("AutoQuest: %s", QuestStatus);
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

	static RPG::Client::ModuleManager* GetModuleManager();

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

	static bool IsInteractionWindowOpen()
	{
		RPG::Client::ModuleManager* ModuleManager = GetModuleManager();

		if (!ModuleManager || !ModuleManager->GamePlayLockModule)
		{
			return false;
		}

		RPG::Client::GamePlayLockModule* GamePlayLockModule = ModuleManager->GamePlayLockModule;

		return GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UI) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UIWithoutSound) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PropInteract) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::FullScreenLock);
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

		if (Info.EntityID != 0)
		{
			return ByServerID;
		}

		return ByType;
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

	static void ClearObjective()
	{
		HasObjective = false;
		HasInteracted = false;
		PendingInteract = false;
		DialogueSeenForObjective = false;
		RetryTick = 0;
		PostDialogueTick = 0;
		InteractionRetries = 0;
		RepositionAttempts = 0;
		SendFailureCount = 0;
		CloseUiAttempts = 0;
		CloseUiTick = 0;
		LastSubMissionID = 0;
		LastProgress = 0;
		LastRuntimeID = 0;
	}

	static void ResetRun()
	{
		ClearObjective();
		NextActionTick = 0;
		SetStatus("Idle");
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
				ImGui::SetTooltip("Sends Space to advance dialogue text opened by Auto Quest. Dialogue choices still require manual selection.");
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

	void Update()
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
			SetStatus("Waiting for Adventure mode.");

			return;
		}

		if (!IsGameForeground())
		{
			PendingInteract = false;
			SetStatus("Game window is not focused.");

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

				if (!HasInteracted)
				{
					PostDialogueTick = 0;
					SetStatus("Dialogue open. Finish it to continue.");
					return;
				}

				DialogueSeenForObjective = true;
				PostDialogueTick = 0;

				if (!Options.AutoQuestAutoTalk)
				{
					SetStatus("Dialogue open. Advance it manually.");
					return;
				}

				RPG::Client::TalkModule* TalkModule = GetTalkModule();

				if (!TalkModule)
				{
					SetStatus("Waiting for dialogue data...");
					return;
				}

				if (TalkModule->get_IsWaitingChoice())
				{
					SetStatus("Dialogue choice waiting. Select it manually.");
					return;
				}

				if ((LONG)(Now - NextActionTick) < 0)
				{
					return;
				}

				if (!SendKey(VK_SPACE))
				{
					SetStatus("Game window is not focused.");
					return;
				}

				NextActionTick = Now + DelayMs;
				SetStatus("Advancing dialogue...");

				return;
			}

			if (DialogueManager->get_IsInPerformance())
			{
				PendingInteract = false;
				PostDialogueTick = 0;
				SetStatus("Waiting for the current scene to finish...");

				return;
			}
		}

		if (IsPlayerControlLocked())
		{
			PendingInteract = false;

			RPG::Client::TalkModule* TalkModule = GetTalkModule();
			bool InDialogue = (DialogueManager && (DialogueManager->get_IsInDialog() || DialogueManager->get_IsInPerformance())) ||
				(TalkModule && TalkModule->get_IsWaitingChoice());

			if (HasInteracted && !DialogueSeenForObjective && !InDialogue && IsInteractionWindowOpen() && (LONG)(Now - NextActionTick) >= 0)
			{
				if (CloseUiAttempts < 3 && (LONG)(Now - CloseUiTick) >= 0)
				{
					bool Sent = SendKey(VK_ESCAPE);
					CloseUiAttempts++;
					CloseUiTick = Now + 400;

					if (Sent)
					{
						RetryTick = Now + 1500;
						PipsiLog("AutoQuest: closing interaction window (attempt %d).", CloseUiAttempts);
						SetStatus("Closing interaction window...");
						return;
					}
				}
			}

			SetStatus("Waiting for player control...");
			return;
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
			PostDialogueTick = 0;
			InteractionRetries = 0;
			RepositionAttempts = 0;
			SendFailureCount = 0;
			CloseUiAttempts = 0;
			CloseUiTick = 0;
			LastSubMissionID = Target.SubMissionID;
			LastProgress = Target.Progress;
			LastRuntimeID = Target.RuntimeID;
			NextActionTick = Now;
			SetStatus("Objective found. Teleporting...");
			PipsiLog("AutoQuest: objective subMission=%u progress=%u runtimeID=%u waypointType=%d group=%u entity=%u.",
				Target.SubMissionID, Target.Progress, Target.RuntimeID, (int)Target.WayPointType, Target.GroupID, Target.EntityID);
		}

		if (HasInteracted)
		{
			if (DialogueSeenForObjective)
			{
				RPG::Client::TalkModule* TalkModule = GetTalkModule();
				bool DialogueStillOpen = (DialogueManager && (DialogueManager->get_IsInDialog() || DialogueManager->get_IsInPerformance())) ||
					(TalkModule && TalkModule->get_IsWaitingChoice());

				if (DialogueStillOpen)
				{
					PostDialogueTick = 0;
					SetStatus("Interacted. Waiting for the quest to update...");
					return;
				}

				if (PostDialogueTick == 0)
				{
					PostDialogueTick = Now + 3000;
					SetStatus("Dialogue ended. Waiting for the quest to update...");
					return;
				}

				if ((LONG)(Now - PostDialogueTick) >= 0)
				{
					if (InteractionRetries < 3)
					{
						HasInteracted = false;
						DialogueSeenForObjective = false;
						PostDialogueTick = 0;
						InteractionRetries++;
						NextActionTick = Now + 500;
						SetStatus("Dialogue ended without an objective update. Retrying...");
						PipsiLog("AutoQuest: retrying interaction after dialogue (attempt %d).", InteractionRetries + 1);
						return;
					}

					SetStatus("Dialogue did not advance the quest. Re-enable Auto Quest to retry.");
					return;
				}

				SetStatus("Interacted. Waiting for the quest to update...");
				return;
			}

			if (InteractionRetries < 3 && (LONG)(Now - RetryTick) >= 0)
			{
				HasInteracted = false;
				InteractionRetries++;
				NextActionTick = Now + 500;
				SetStatus("Interaction did not register. Retrying...");
				return;
			}

			if (InteractionRetries >= 3)
			{
				SetStatus("Interaction did not advance the quest. Re-enable Auto Quest to retry.");
				return;
			}

			SetStatus("Interacted. Waiting for the quest to update...");
			return;
		}

		if (PendingInteract)
		{
			if ((LONG)(Now - NextActionTick) < 0)
			{
				SetStatus("Teleported. Waiting before interaction...");
				return;
			}

			RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();
			UnityEngine::Vector3 TargetPosition = {};
			UnityEngine::Vector3 PlayerPosition = {};

			if (!Player || !GetEntityPosition(Target.Entity, &TargetPosition))
			{
				PendingInteract = false;
				NextActionTick = Now + 500;
				SetStatus("The objective target is not ready.");

				return;
			}

			bool HasPlayerPosition = GetEntityPosition(Player, &PlayerPosition);
			bool TooFar = true;

			if (HasPlayerPosition)
			{
				float DeltaX = PlayerPosition.x - TargetPosition.x;
				float DeltaZ = PlayerPosition.z - TargetPosition.z;
				TooFar = (DeltaX * DeltaX + DeltaZ * DeltaZ) > 4.0f;
			}

			if (TooFar)
			{
				if (RepositionAttempts >= 2)
				{
					PendingInteract = false;
					HasInteracted = true;
					PostDialogueTick = 0;

					if (InteractionRetries < 3)
					{
						InteractionRetries++;
					}

					NextActionTick = Now + 500;
					RetryTick = Now + 500;
					SetStatus("Could not reach the objective. Retrying...");
					PipsiLog("AutoQuest: reposition limit reached for runtimeID=%u.", Target.RuntimeID);
					return;
				}

				if (!TeleportNearTarget(Player, TargetPosition))
				{
					PendingInteract = false;
					NextActionTick = Now + 500;
					SetStatus("Could not teleport to the objective.");

					return;
				}

				RepositionAttempts++;
				NextActionTick = Now + DelayMs;
				SetStatus("Repositioned. Waiting before interaction...");

				return;
			}

			if (!SendKey((WORD)'F'))
			{
				SendFailureCount++;
				PendingInteract = false;

				if (SendFailureCount >= 3)
				{
					HasInteracted = true;
					PostDialogueTick = 0;

					if (InteractionRetries < 3)
					{
						InteractionRetries++;
					}

					NextActionTick = Now + 500;
					RetryTick = Now + 500;
					SetStatus("Could not send the interact key. Retrying...");
					PipsiLog("AutoQuest: failed to send F to runtimeID=%u three times.", Target.RuntimeID);
					return;
				}

				NextActionTick = Now + 300;
				SetStatus("Could not send the interact key. Retrying...");

				return;
			}

			SendFailureCount = 0;
			RepositionAttempts = 0;
			CloseUiAttempts = 0;
			CloseUiTick = 0;
			PendingInteract = false;
			HasInteracted = true;
			NextActionTick = Now + 600;
			RetryTick = Now + 2500;
			SetStatus("Interacted. Waiting for the quest to update...");
			PipsiLog("AutoQuest: sent F to runtimeID=%u (attempt %d).", Target.RuntimeID, InteractionRetries + 1);

			return;
		}

		if ((LONG)(Now - NextActionTick) < 0)
		{
			return;
		}

		RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();
		UnityEngine::Vector3 TargetPosition = {};

		if (!Player || !GetEntityPosition(Target.Entity, &TargetPosition))
		{
			NextActionTick = Now + 500;
			SetStatus("The objective target is not ready.");

			return;
		}

		if (!TeleportNearTarget(Player, TargetPosition))
		{
			NextActionTick = Now + 500;
			SetStatus("Could not teleport to the objective.");

			return;
		}

		RepositionAttempts = 0;
		PendingInteract = true;
		NextActionTick = Now + DelayMs;
		SetStatus("Teleported. Waiting before interaction...");
	}

	bool Setup()
	{
		return TRUE;
	}
}
