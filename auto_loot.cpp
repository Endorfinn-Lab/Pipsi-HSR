#include "pch.h"

#include "auto_loot.h"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <vector>

#include "unitysdk/RPG/Client/MapPropDef.h"
#include "unitysdk/RPG/Client/DialogueManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/LockSource.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/TalkModule.h"
#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/RPG/GameCore/ColliderTriggerComponent.h"
#include "unitysdk/RPG/GameCore/DynamicString.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/RPG/GameCore/HoyoTag.h"
#include "unitysdk/RPG/GameCore/HoyoTagContainer.h"
#include "unitysdk/RPG/GameCore/PropButtonConfig.h"
#include "unitysdk/RPG/GameCore/PropComponent.h"
#include "unitysdk/RPG/GameCore/PropConfig.h"
#include "unitysdk/RPG/GameCore/PropInteractionTrigger.h"
#include "unitysdk/RPG/GameCore/PropRow.h"
#include "unitysdk/RPG/GameCore/PropState.h"
#include "unitysdk/RPG/GameCore/PropType.h"
#include "unitysdk/System/Collections/Generic/List_1.h"
#include "unitysdk/UnityEngine/GameObject.h"
#include "unitysdk/UnityEngine/Quaternion.h"
#include "unitysdk/UnityEngine/Transform.h"
#include "unitysdk/UnityEngine/Vector3.h"

namespace AutoLoot
{
	static bool RunStarted = false;
	static bool PendingInteract = false;
	static bool PendingCloseUi = false;
	static bool MovedFromOrigin = false;
	static bool HasSavedTransform = false;
	static bool LoggedSweepStart = false;
	static bool LoggedEmptySweep = false;
	static DWORD NextActionTick = 0;
	static int InteractSendFailures = 0;
	static int RepositionAttempts = 0;
	static int CloseUiAttempts = 0;
	static System::UInt32 PendingChestID = 0;
	static bool PendingIsChest = false;
	static UnityEngine::Vector3 PendingTargetPosition = {};
	static UnityEngine::Vector3 PendingApproachPosition = {};
	static UnityEngine::Vector3 SavedPosition = {};
	static UnityEngine::Quaternion SavedRotation = {};
	static std::vector<System::UInt32> AttemptedChestIDs;
	static const char* LootStatus = "Idle";
	static DWORD NextOnFootTick = 0;
	static bool OnFootClosePending = false;
	static DWORD OnFootCloseTick = 0;
	static int OnFootCloseAttempts = 0;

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

	static bool IsDialogueOrPerformanceOpen()
	{
		RPG::Client::DialogueManager* DialogueManager = GetDialogueManager();

		if (DialogueManager && (DialogueManager->get_IsInDialog() || DialogueManager->get_IsInPerformance()))
		{
			return true;
		}

		RPG::Client::TalkModule* TalkModule = GetTalkModule();
		return TalkModule && TalkModule->get_IsWaitingChoice();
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

	static bool CanPlayerAct()
	{
		return !IsDialogueOrPerformanceOpen() && !IsPlayerControlLocked();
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

	static UnityEngine::Transform* GetLocalPlayerTransform()
	{
		RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();

		if (!Player)
		{
			return NULL;
		}

		UnityEngine::GameObject* GameObject = Player->get_UnityGO();

		if (!GameObject)
		{
			return NULL;
		}

		return GameObject->get_transform();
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

	static bool SavePlayerTransform()
	{
		UnityEngine::Transform* Transform = GetLocalPlayerTransform();

		if (!Transform)
		{
			return false;
		}

		SavedPosition = Transform->get_position();
		SavedRotation = Transform->get_rotation();
		HasSavedTransform = true;
		return true;
	}

	static bool RestorePlayerTransform()
	{
		if (!HasSavedTransform)
		{
			return false;
		}

		UnityEngine::Transform* Transform = GetLocalPlayerTransform();

		if (!Transform)
		{
			return false;
		}

		UnityEngine::Vector3 Position = SavedPosition;
		UnityEngine::Quaternion Rotation = SavedRotation;
		Transform->set_position(Position);
		Transform->set_rotation(Rotation);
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

	static bool IsChestOpenable(RPG::GameCore::PropComponent* Prop)
	{
		if (!Prop || Prop->get_PropType() != RPG::GameCore::PropType::PROP_TREASURE_CHEST)
		{
			return false;
		}

		RPG::GameCore::PropState State = Prop->get_PropState();
		return State == RPG::GameCore::PropState::ChestClosed || State == RPG::GameCore::PropState::CheckPointDisable;
	}

	static bool HasInteractionTrigger(RPG::GameCore::PropComponent* Prop)
	{
		if (!Prop)
		{
			return false;
		}

		System::String** TriggerName = RPG::GameCore::PropInteractionTrigger::StaticGet_TriggerName();

		if (!TriggerName || !*TriggerName)
		{
			return false;
		}

		if (Prop->GetTrigger(*TriggerName))
		{
			return true;
		}

		if (Prop->_TriggerComponent && Prop->_TriggerComponent->GetTrigger(*TriggerName))
		{
			return true;
		}

		return false;
	}

	static bool HasInteractionAffordance(RPG::GameCore::PropComponent* Prop)
	{
		if (!Prop)
		{
			return false;
		}

		if (HasInteractionTrigger(Prop))
		{
			return true;
		}

		RPG::Client::TextID Title = Prop->get_InteractTitle();
		return !Title.IsEmpty();
	}

	enum class CollectibleKind
	{
		None,
		OrigamiBird,
		Nymph,
		Reading,
		Sticker,
	};

	static bool WideContains(System::String* String, const wchar_t* Needle)
	{
		if (!String || String->m_stringLength <= 0 || !Needle)
		{
			return false;
		}

		return wcsstr(&String->m_firstChar, Needle) != NULL;
	}

	static bool WideEquals(System::String* String, const wchar_t* Literal)
	{
		if (!String || !Literal)
		{
			return false;
		}

		size_t Length = wcslen(Literal);
		return String->m_stringLength == (int)Length && wmemcmp(&String->m_firstChar, Literal, Length) == 0;
	}

	static bool GetInteractButton(RPG::GameCore::PropConfig* Config, System::String** OutIcon, System::String** OutText)
	{
		if (!Config || !Config->PropButtonConfigs)
		{
			return false;
		}

		for (size_t i = 0; i < Config->PropButtonConfigs->max_length; ++i)
		{
			RPG::GameCore::PropButtonConfig* Button = Config->PropButtonConfigs->vector[i];

			if (!Button || !WideEquals(Button->ID, L"Interact"))
			{
				continue;
			}

			*OutIcon = Button->ButtonIcon ? Button->ButtonIcon->Value : NULL;
			*OutText = Button->ButtonText ? Button->ButtonText->Value : NULL;
			return true;
		}

		return false;
	}

	static CollectibleKind ClassifyCollectible(RPG::GameCore::PropComponent* Prop)
	{
		if (!Prop)
		{
			return CollectibleKind::None;
		}

		RPG::GameCore::PropType Type = Prop->get_PropType();

		// In HSR 4.x, books, Origami Birds and Nymphs live in PROP_LIGHT;
		// PROP_ORDINARY is dominated by doors/switches/quest mechanisms.
		if (Type != RPG::GameCore::PropType::PROP_LIGHT && Type != RPG::GameCore::PropType::PROP_ORDINARY)
		{
			return CollectibleKind::None;
		}

		RPG::Client::MapPropDef* MapPropDef = Prop->get_MapPropDef();
		RPG::GameCore::PropConfig* Config = Prop->get_JsonConfig();

		if (!Config && MapPropDef)
		{
			Config = MapPropDef->get_PropConfigData();
		}

		if (!Config)
		{
			return CollectibleKind::None;
		}

		if (Config->TagContainer && Config->TagContainer->List)
		{
			for (size_t i = 0; i < Config->TagContainer->List->max_length; ++i)
			{
				RPG::GameCore::HoyoTag* Tag = Config->TagContainer->List->vector[i];

				if (Tag && (WideContains(Tag->Tag, L"Prop.FloorUsage.Door") ||
					WideContains(Tag->Tag, L"Prop.FloorUsage.Destructible")))
				{
					return CollectibleKind::None;
				}
			}
		}

		System::String* Icon = NULL;
		System::String* Text = NULL;

		if (GetInteractButton(Config, &Icon, &Text))
		{
			// TriggerProp is the generic doors/gates/switches/quest-prop button.
			if (WideContains(Icon, L"TriggerProp"))
			{
				return CollectibleKind::None;
			}

			if (WideContains(Icon, L"OrigamiBirdIcon"))
			{
				return CollectibleKind::OrigamiBird;
			}

			if (WideContains(Icon, L"SpecimenIcon") && WideContains(Text, L"PropInteractTitle_1"))
			{
				return CollectibleKind::Nymph;
			}

			if (WideContains(Icon, L"PickUpIcon") && WideContains(Text, L"PropInteractTitle_3"))
			{
				return CollectibleKind::Reading;
			}

			if (WideContains(Icon, L"StickerIcon"))
			{
				return CollectibleKind::Sticker;
			}
		}

		System::String* GraphPath = MapPropDef ? MapPropDef->GetRealLevelGraphPath() : NULL;

		if (!GraphPath && MapPropDef)
		{
			GraphPath = MapPropDef->get_LevelGraphPath();
		}

		if (!GraphPath)
		{
			GraphPath = Config->DefaultLevelGraphPath;
		}

		if (WideContains(GraphPath, L"PickupReadings"))
		{
			return CollectibleKind::Reading;
		}

		if (WideContains(GraphPath, L"OrigamiBird"))
		{
			return CollectibleKind::OrigamiBird;
		}

		if (WideContains(GraphPath, L"CollectSample"))
		{
			return CollectibleKind::Nymph;
		}

		return CollectibleKind::None;
	}

	static bool IsOtherCollectible(RPG::GameCore::PropComponent* Prop)
	{
		if (!Prop || ClassifyCollectible(Prop) == CollectibleKind::None)
		{
			return false;
		}

		RPG::GameCore::PropState State = Prop->get_PropState();

		if (State == RPG::GameCore::PropState::EventOpen ||
			State == RPG::GameCore::PropState::Open ||
			State == RPG::GameCore::PropState::Hidden ||
			State == RPG::GameCore::PropState::ChestUsed)
		{
			return false;
		}

		return true;
	}

	static bool IsEligibleProp(RPG::GameCore::PropComponent* Prop)
	{
		if (Options.AutoLootChests && IsChestOpenable(Prop))
		{
			return true;
		}

		if (Options.AutoLootOtherCollectibles && IsOtherCollectible(Prop))
		{
			return true;
		}

		return false;
	}

	static bool IsAttempted(System::UInt32 RuntimeID)
	{
		return std::find(AttemptedChestIDs.begin(), AttemptedChestIDs.end(), RuntimeID) != AttemptedChestIDs.end();
	}

	static float DistanceSquared(const UnityEngine::Vector3& A, const UnityEngine::Vector3& B)
	{
		float DeltaX = A.x - B.x;
		float DeltaY = A.y - B.y;
		float DeltaZ = A.z - B.z;
		return DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ;
	}

	static bool IsCandidateEntity(RPG::GameCore::GameEntity* Entity)
	{
		if (!Entity)
		{
			return false;
		}

		return Entity->_EntityType == RPG::GameCore::EntityType::Prop;
	}

	static RPG::GameCore::PropComponent* GetEntityProp(RPG::GameCore::GameEntity* Entity)
	{
		if (!Entity)
		{
			return NULL;
		}

		return GetComponent<RPG::GameCore::PropComponent>(Entity, RPG::GameCore::PropComponent_TypeDefinitionIndex, "RPG.GameCore", "PropComponent");
	}

	static RPG::GameCore::GameEntity* FindNextLoot(const UnityEngine::Vector3& Origin)
	{
		System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* Entities = GetEntityList();

		if (!Entities || !Entities->_items)
		{
			return NULL;
		}

		float Range = Options.AutoLootRange;

		if (Range < 1.0f)
		{
			Range = 1.0f;
		}
		else if (Range > 500.0f)
		{
			Range = 500.0f;
		}

		float RangeSquared = Range * Range;
		float BestDistance = RangeSquared + 1.0f;
		RPG::GameCore::GameEntity* BestEntity = NULL;

		for (int i = 0; i < Entities->_size; i++)
		{
			RPG::GameCore::GameEntity* Entity = Entities->_items->vector[i];

			if (!IsCandidateEntity(Entity))
			{
				continue;
			}

			RPG::GameCore::PropComponent* Prop = GetEntityProp(Entity);

			if (!IsEligibleProp(Prop))
			{
				continue;
			}

			System::UInt32 RuntimeID = Entity->get_RuntimeID();

			if (RuntimeID == 0 || IsAttempted(RuntimeID))
			{
				continue;
			}

			UnityEngine::Vector3 Position = {};

			if (!GetEntityPosition(Entity, &Position))
			{
				continue;
			}

			float Distance = DistanceSquared(Origin, Position);

			if (Distance <= RangeSquared && Distance < BestDistance)
			{
				BestDistance = Distance;
				BestEntity = Entity;
			}
		}

		return BestEntity;
	}

	static RPG::GameCore::GameEntity* FindNearestLootOnFoot(const UnityEngine::Vector3& Origin, float Range)
	{
		System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* Entities = GetEntityList();

		if (!Entities || !Entities->_items)
		{
			return NULL;
		}

		float BestDistance = Range * Range;
		RPG::GameCore::GameEntity* BestEntity = NULL;

		for (int i = 0; i < Entities->_size; ++i)
		{
			RPG::GameCore::GameEntity* Entity = Entities->_items->vector[i];

			if (!IsCandidateEntity(Entity))
			{
				continue;
			}

			RPG::GameCore::PropComponent* Prop = GetEntityProp(Entity);

			if (!IsEligibleProp(Prop) || Entity->get_RuntimeID() == 0)
			{
				continue;
			}

			UnityEngine::Vector3 Position = {};

			if (!GetEntityPosition(Entity, &Position))
			{
				continue;
			}

			float DeltaX = Position.x - Origin.x;
			float DeltaY = Position.y - Origin.y;
			float DeltaZ = Position.z - Origin.z;
			float DistanceSq = DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ;

			if (DistanceSq <= BestDistance)
			{
				BestDistance = DistanceSq;
				BestEntity = Entity;
			}
		}

		return BestEntity;
	}

	static void UpdateOnFoot(DWORD Now, const UnityEngine::Vector3& PlayerPosition)
	{
		if (OnFootClosePending)
		{
			if ((LONG)(Now - OnFootCloseTick) < 0)
			{
				return;
			}

			if (IsDialogueOrPerformanceOpen())
			{
				OnFootClosePending = false;
				OnFootCloseAttempts = 0;
				NextOnFootTick = Now + 300;
				LootStatus = "Dialogue open. Finish it to continue.";
				return;
			}

			if (IsInteractionWindowOpen())
			{
				if (OnFootCloseAttempts < 3 && SendKey(VK_ESCAPE))
				{
					OnFootCloseAttempts++;
					OnFootCloseTick = Now + 400;
					LootStatus = "Closing interaction window...";
					return;
				}

				OnFootClosePending = false;
				OnFootCloseAttempts = 0;
				NextOnFootTick = Now + 300;
				return;
			}

			OnFootClosePending = false;
			OnFootCloseAttempts = 0;
			NextOnFootTick = Now + 200;
			return;
		}

		if ((LONG)(Now - NextOnFootTick) < 0)
		{
			return;
		}

		if (!CanPlayerAct())
		{
			LootStatus = IsDialogueOrPerformanceOpen() ? "Dialogue open. Finish it to continue." : "Waiting for player control...";
			NextOnFootTick = Now + 300;
			return;
		}

		float Range = Options.AutoLootOnFootRange;

		if (Range < 1.0f)
		{
			Range = 1.0f;
		}
		else if (Range > 20.0f)
		{
			Range = 20.0f;
		}

		RPG::GameCore::GameEntity* Loot = FindNearestLootOnFoot(PlayerPosition, Range);

		if (!Loot)
		{
			LootStatus = "On-foot: no lootable in range.";
			NextOnFootTick = Now + 300;
			return;
		}

		RPG::GameCore::PropComponent* Prop = GetEntityProp(Loot);

		if (!Prop || (!IsChestOpenable(Prop) && !HasInteractionAffordance(Prop)))
		{
			LootStatus = "On-foot: lootable has no interaction prompt yet.";
			NextOnFootTick = Now + 300;
			return;
		}

		if (SendKey((WORD)'F'))
		{
			LootStatus = "On-foot: pressed F.";
			OnFootClosePending = true;
			OnFootCloseTick = Now + 650;
			OnFootCloseAttempts = 0;
			NextOnFootTick = Now + 650;
		}
		else
		{
			LootStatus = "On-foot: could not send F.";
			NextOnFootTick = Now + 300;
		}
	}

	static RPG::GameCore::PropComponent* FindPropByRuntimeID(System::UInt32 RuntimeID)
	{
		System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* Entities = GetEntityList();

		if (!Entities || !Entities->_items)
		{
			return NULL;
		}

		for (int i = 0; i < Entities->_size; i++)
		{
			RPG::GameCore::GameEntity* Entity = Entities->_items->vector[i];

			if (!IsCandidateEntity(Entity) || Entity->get_RuntimeID() != RuntimeID)
			{
				continue;
			}

			RPG::GameCore::PropComponent* Prop = GetEntityProp(Entity);

			if (Prop)
			{
				return Prop;
			}
		}

		return NULL;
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

	static void FinishRun(bool RestorePosition)
	{
		if (RestorePosition && MovedFromOrigin && HasSavedTransform)
		{
			RestorePlayerTransform();
		}

		RunStarted = false;
		PendingInteract = false;
		PendingCloseUi = false;
		MovedFromOrigin = false;
		HasSavedTransform = false;
		PendingChestID = 0;
		PendingIsChest = false;
		PendingTargetPosition = {};
		PendingApproachPosition = {};
		InteractSendFailures = 0;
		RepositionAttempts = 0;
		CloseUiAttempts = 0;
	}

	bool IsChestEntityOpenableEntity(RPG::GameCore::GameEntity* Entity)
	{
		RPG::GameCore::PropComponent* Prop = GetEntityProp(Entity);
		return Prop && IsChestOpenable(Prop);
	}

	bool IsCollectibleEntity(RPG::GameCore::GameEntity* Entity)
	{
		RPG::GameCore::PropComponent* Prop = GetEntityProp(Entity);
		return Prop && IsOtherCollectible(Prop);
	}

	bool IsInteractablePropEntity(RPG::GameCore::GameEntity* Entity)
	{
		RPG::GameCore::PropComponent* Prop = GetEntityProp(Entity);
		return Prop && HasInteractionAffordance(Prop);
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Auto Loot", "MED");

		ImGui::Checkbox("Enable", &Options.AutoLoot);
		ImGui::SameLine();
		ImGui::Hotkey("##AutoLootHotkey", &Options.AutoLootKey, &Options.AutoLootKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Teleports to selected lootables within Range, opens them with F, closes reading/reward windows, then restores your position. Keep the game window focused.");
		}

		if (Options.AutoLoot)
		{
			ImGui::Indent();

			ImGui::SliderFloat("Range", &Options.AutoLootRange, 1.0f, 500.0f, "%.0f m");
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Only targets lootables within this distance of your position when the sweep starts.");
			}

			ImGui::Checkbox("Chests", &Options.AutoLootChests);
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Targets unopened treasure chests.");
			}

			ImGui::Checkbox("Other Collectibles", &Options.AutoLootOtherCollectibles);
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Targets non-chest reward and interactive collectible props (collectibles, books, and similar objects).");
			}

			ImGui::SliderFloat("Delay", &Options.AutoLootDelay, 0.2f, 10.0f, "%.2f s");
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Time to wait after teleporting before pressing F. Increase this if lootables or their reward popups fail to open.");
			}

			ImGui::Checkbox("On-foot mode (no teleport)", &Options.AutoLootOnFoot);
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Does not move the player. Presses F on the nearest lootable within the on-foot range instead.");
			}

			if (Options.AutoLootOnFoot)
			{
				ImGui::SliderFloat("On-foot range", &Options.AutoLootOnFootRange, 1.0f, 20.0f, "%.1f m");
				ImGui::SameLine();
				ImGui::TextDisabled("(?)");

				if (ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("Maximum distance for pressing F without teleporting. The player must still be close enough for the game's interaction prompt; larger ranges only widen the search.");
				}
			}

			ImGui::Checkbox("Collect All (continuous)", &Options.AutoLootContinuous);
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Keeps sweeping automatically without re-enabling. After each sweep it rescans around your current position instead of returning to the starting point.");
			}

			if (!Options.AutoLootContinuous)
			{
				ImGui::Checkbox("Return to start", &Options.AutoLootReturnToStart);
			}

			ImGui::Spacing();
			ImGui::TextWrapped("Status: %s", LootStatus);

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void Update()
	{
		if (!Options.AutoLoot || !Input::GetKeyStateValue(Options.AutoLootKey, Options.AutoLootKeyHeld))
		{
			if (RunStarted || PendingInteract || MovedFromOrigin || PendingCloseUi)
			{
				FinishRun(Options.AutoLootReturnToStart || Options.AutoLootContinuous);
			}

			AttemptedChestIDs.clear();
			NextActionTick = 0;
			LoggedSweepStart = false;
			LoggedEmptySweep = false;
			InteractSendFailures = 0;
			RepositionAttempts = 0;
			CloseUiAttempts = 0;
			NextOnFootTick = 0;
			OnFootClosePending = false;
			OnFootCloseAttempts = 0;
			LootStatus = "Idle";
			return;
		}

		if (GetCurrentPhase() != RPG::Client::GamePhaseType::Adventure)
		{
			FinishRun(false);
			AttemptedChestIDs.clear();
			NextActionTick = 0;
			PendingCloseUi = false;
			LoggedSweepStart = false;
			LoggedEmptySweep = false;
			InteractSendFailures = 0;
			RepositionAttempts = 0;
			CloseUiAttempts = 0;
			NextOnFootTick = 0;
			OnFootClosePending = false;
			OnFootCloseAttempts = 0;
			LootStatus = "Waiting for Adventure mode.";
			return;
		}

		if (!IsGameForeground())
		{
			LootStatus = "Game window is not focused.";
			return;
		}

		DWORD Now = GetTickCount();

		if (Options.AutoLootOnFoot)
		{
			if (RunStarted || PendingInteract || PendingCloseUi || MovedFromOrigin)
			{
				FinishRun(true);
			}

			AttemptedChestIDs.clear();
			NextActionTick = 0;
			LoggedEmptySweep = false;
			UnityEngine::Transform* PlayerTransform = GetLocalPlayerTransform();

			if (!PlayerTransform)
			{
				LootStatus = "Waiting for player...";
				NextOnFootTick = Now + 300;
				return;
			}

			UnityEngine::Vector3 PlayerPosition = PlayerTransform->get_position();
			UpdateOnFoot(Now, PlayerPosition);
			return;
		}
		else
		{
			NextOnFootTick = 0;
			OnFootClosePending = false;
			OnFootCloseAttempts = 0;
		}

		if (PendingInteract)
		{
			if ((LONG)(Now - NextActionTick) < 0)
			{
				return;
			}

			if (!CanPlayerAct())
			{
				LootStatus = IsDialogueOrPerformanceOpen() ? "Dialogue open. Finish it to continue." : "Waiting for player control...";
				NextActionTick = Now + 300;
				return;
			}

			RPG::GameCore::PropComponent* PendingProp = FindPropByRuntimeID(PendingChestID);

			if (!PendingProp)
			{
				PendingInteract = false;
				PendingChestID = 0;
				PendingIsChest = false;
				PendingCloseUi = false;
				NextActionTick = Now + 300;
				LootStatus = "Lootable disappeared. Checking next target...";
				return;
			}

			UnityEngine::Transform* PlayerTransform = GetLocalPlayerTransform();

			if (!PlayerTransform)
			{
				NextActionTick = Now + 300;
				LootStatus = "Waiting for player...";
				return;
			}

			UnityEngine::Vector3 PlayerPosition = PlayerTransform->get_position();
			float DeltaX = PlayerPosition.x - PendingTargetPosition.x;
			float DeltaZ = PlayerPosition.z - PendingTargetPosition.z;
			bool TooFar = (DeltaX * DeltaX + DeltaZ * DeltaZ) > 4.0f;

			if (TooFar)
			{
				if (RepositionAttempts >= 2)
				{
					PendingInteract = false;
					PendingChestID = 0;
					PendingIsChest = false;
					PendingCloseUi = false;
					NextActionTick = Now + 300;
					LootStatus = "Could not reach lootable. Skipping target...";
					PipsiLog("AutoLoot: reposition limit reached; skipping target.");
					return;
				}

				// The game may have moved the player while the delay elapsed.
				UnityEngine::Vector3 Position = PendingApproachPosition;
				PlayerTransform->set_position(Position);

				float FaceX = PendingTargetPosition.x - PendingApproachPosition.x;
				float FaceZ = PendingTargetPosition.z - PendingApproachPosition.z;

				if (FaceX * FaceX + FaceZ * FaceZ > 0.0001f)
				{
					PlayerTransform->LookAt_3(PendingTargetPosition);
				}

				RepositionAttempts++;
				float Delay = Options.AutoLootDelay;

				if (Delay < 0.2f)
				{
					Delay = 0.2f;
				}
				else if (Delay > 10.0f)
				{
					Delay = 10.0f;
				}

				NextActionTick = Now + (DWORD)(Delay * 1000.0f);
				LootStatus = "Repositioned. Waiting before interaction...";
				return;
			}

			// Check affordance only after the player is at the approach point;
			// some interaction triggers are created by proximity.
			if (!PendingIsChest && !HasInteractionAffordance(PendingProp))
			{
				PendingInteract = false;
				PendingChestID = 0;
				PendingIsChest = false;
				PendingCloseUi = false;
				NextActionTick = Now + 300;
				LootStatus = "Lootable has no interaction prompt. Skipping...";
				PipsiLog("AutoLoot: skipping target with no F interaction affordance.");
				return;
			}

			if (!SendKey((WORD)'F'))
			{
				InteractSendFailures++;

				if (InteractSendFailures >= 3)
				{
					PendingInteract = false;
					PendingChestID = 0;
					PendingIsChest = false;
					PendingCloseUi = false;
					InteractSendFailures = 0;
					NextActionTick = Now + 300;
					LootStatus = "Could not send interact key. Skipping target...";
					PipsiLog("AutoLoot: failed to send F three times; skipping target.");
					return;
				}

				NextActionTick = Now + 200;
				LootStatus = "Could not send interact key. Retrying...";
				return;
			}

			InteractSendFailures = 0;
			RepositionAttempts = 0;
			CloseUiAttempts = 0;
			PendingInteract = false;
			PendingCloseUi = true;
			PendingChestID = 0;
			PendingIsChest = false;
			NextActionTick = Now + 650;
			LootStatus = "Interacted. Checking for reward/reading window...";
			return;
		}

		if (PendingCloseUi)
		{
			if ((LONG)(Now - NextActionTick) < 0)
			{
				return;
			}

			if (IsDialogueOrPerformanceOpen())
			{
				PendingCloseUi = false;
				CloseUiAttempts = 0;
				LootStatus = "Dialogue open. Finish it to continue.";
				return;
			}

			if (IsInteractionWindowOpen())
			{
				if (CloseUiAttempts < 3 && SendKey(VK_ESCAPE))
				{
					CloseUiAttempts++;
					PipsiLog("AutoLoot: closing interaction window with Escape (attempt %d).", CloseUiAttempts);
					NextActionTick = Now + 400;
					LootStatus = "Closing interaction window...";
					return;
				}

				PendingCloseUi = false;
				CloseUiAttempts = 0;
				return;
			}

			PendingCloseUi = false;
			CloseUiAttempts = 0;
		}

		if ((LONG)(Now - NextActionTick) < 0)
		{
			return;
		}

		if (!CanPlayerAct())
		{
			LootStatus = IsDialogueOrPerformanceOpen() ? "Dialogue open. Finish it to continue." : "Waiting for player control...";
			NextActionTick = Now + 300;
			return;
		}

		if (!RunStarted)
		{
			if (!SavePlayerTransform())
			{
				NextActionTick = Now + 500;
				LootStatus = "Waiting for player...";
				return;
			}

			RunStarted = true;
			MovedFromOrigin = false;
			LootStatus = "Scanning for lootables...";

			if (!LoggedSweepStart)
			{
				LoggedSweepStart = true;
				PipsiLog("AutoLoot: sweep started (range=%.1f, chests=%d, collectibles=%d, delay=%.2f).",
					Options.AutoLootRange, Options.AutoLootChests ? 1 : 0, Options.AutoLootOtherCollectibles ? 1 : 0, Options.AutoLootDelay);
			}
		}

		RPG::GameCore::GameEntity* Loot = FindNextLoot(SavedPosition);

		if (!Loot)
		{
			if (Options.AutoLootContinuous)
			{
				FinishRun(false);
				AttemptedChestIDs.clear();
				NextActionTick = Now + 1000;
				LootStatus = "Collect All: rescanning for more lootables...";
				LoggedEmptySweep = false;
				return;
			}

			FinishRun(Options.AutoLootReturnToStart);
			NextActionTick = Now + 3000;
			LootStatus = "No more lootables in range.";

			if (!LoggedEmptySweep)
			{
				PipsiLog("AutoLoot: no eligible lootables found in range.");
				LoggedEmptySweep = true;
			}

			return;
		}

		UnityEngine::Transform* PlayerTransform = GetLocalPlayerTransform();
		UnityEngine::Vector3 LootPosition = {};

		if (!PlayerTransform || !GetEntityPosition(Loot, &LootPosition))
		{
			AttemptedChestIDs.push_back(Loot->get_RuntimeID());
			NextActionTick = Now + 100;
			return;
		}

		System::UInt32 RuntimeID = Loot->get_RuntimeID();
		RPG::GameCore::PropComponent* Prop = GetEntityProp(Loot);
		bool IsChest = IsChestOpenable(Prop);
		UnityEngine::Vector3 ApproachPosition = ComputeApproachPosition(LootPosition, SavedPosition);
		UnityEngine::Vector3 Position = ApproachPosition;
		PlayerTransform->set_position(Position);

		float DeltaX = LootPosition.x - ApproachPosition.x;
		float DeltaZ = LootPosition.z - ApproachPosition.z;

		if (DeltaX * DeltaX + DeltaZ * DeltaZ > 0.0001f)
		{
			PlayerTransform->LookAt_3(LootPosition);
		}

		AttemptedChestIDs.push_back(RuntimeID);
		PendingChestID = RuntimeID;
		PendingIsChest = IsChest;
		PendingTargetPosition = LootPosition;
		PendingApproachPosition = ApproachPosition;
		InteractSendFailures = 0;
		RepositionAttempts = 0;
		CloseUiAttempts = 0;
		PendingInteract = true;
		MovedFromOrigin = true;
		LoggedEmptySweep = false;

		float Delay = Options.AutoLootDelay;

		if (Delay < 0.2f)
		{
			Delay = 0.2f;
		}
		else if (Delay > 10.0f)
		{
			Delay = 10.0f;
		}

		NextActionTick = Now + (DWORD)(Delay * 1000.0f);
		LootStatus = IsChest ? "Teleported to chest. Waiting to open..." : "Teleported to collectible. Waiting to interact...";
		PipsiLog("AutoLoot: target id=%u kind=%s propType=%d at (%.1f, %.1f, %.1f).",
			RuntimeID, IsChest ? "chest" : "collectible", Prop ? (int)Prop->get_PropType() : -1,
			LootPosition.x, LootPosition.y, LootPosition.z);
	}

	bool Setup()
	{
		return TRUE;
	}
}
