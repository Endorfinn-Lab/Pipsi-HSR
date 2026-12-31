#include "pch.h"

#include "auto_loot.h"

#include <algorithm>
#include <vector>

#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/RPG/GameCore/ColliderTriggerComponent.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/RPG/GameCore/PropComponent.h"
#include "unitysdk/RPG/GameCore/PropInteractionTrigger.h"
#include "unitysdk/RPG/GameCore/PropRow.h"
#include "unitysdk/RPG/GameCore/PropState.h"
#include "unitysdk/RPG/GameCore/PropType.h"
#include "unitysdk/System/Collections/Generic/List_1.h"
#include "unitysdk/UnityEngine/GameObject.h"
#include "unitysdk/UnityEngine/Transform.h"
#include "unitysdk/UnityEngine/Vector3.h"

namespace AutoLoot
{
	static bool RunStarted = false;
	static bool PendingInteract = false;
	static bool MovedFromOrigin = false;
	static bool HasSavedPosition = false;
	static DWORD NextActionTick = 0;
	static System::UInt32 PendingChestID = 0;
	static RPG::GameCore::GameEntity* PlayerEntity = NULL;
	static UnityEngine::Vector3 SavedPosition = {};
	static std::vector<System::UInt32> AttemptedChestIDs;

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

	static void SendInteractKey()
	{
		if (!IsGameForeground())
		{
			return;
		}

		INPUT Inputs[2] = {};

		Inputs[0].type = INPUT_KEYBOARD;
		Inputs[0].ki.wVk = 'F';
		Inputs[0].ki.wScan = (WORD)MapVirtualKeyW('F', MAPVK_VK_TO_VSC);
		Inputs[0].ki.dwFlags = 0;

		Inputs[1] = Inputs[0];
		Inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;

		SendInput(2, Inputs, sizeof(INPUT));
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

	static bool IsOtherCollectible(RPG::GameCore::PropComponent* Prop)
	{
		if (!Prop || Prop->get_PropType() == RPG::GameCore::PropType::PROP_TREASURE_CHEST || !Prop->_RewardCallback)
		{
			return false;
		}

		return HasInteractionTrigger(Prop);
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

	static RPG::GameCore::GameEntity* FindNextChest(const UnityEngine::Vector3& Origin)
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

			if (!Entity || Entity->_EntityType != RPG::GameCore::EntityType::Prop)
			{
				continue;
			}

			RPG::GameCore::PropComponent* Prop = GetComponent<RPG::GameCore::PropComponent>(Entity, RPG::GameCore::PropComponent_TypeDefinitionIndex);

			if (!IsEligibleProp(Prop))
			{
				continue;
			}

			System::UInt32 RuntimeID = Entity->_RuntimeID_k__BackingField;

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

	static RPG::GameCore::PropComponent* FindChestByRuntimeID(System::UInt32 RuntimeID)
	{
		System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* Entities = GetEntityList();

		if (!Entities || !Entities->_items)
		{
			return NULL;
		}

		for (int i = 0; i < Entities->_size; i++)
		{
			RPG::GameCore::GameEntity* Entity = Entities->_items->vector[i];

			if (!Entity || Entity->_EntityType != RPG::GameCore::EntityType::Prop || Entity->_RuntimeID_k__BackingField != RuntimeID)
			{
				continue;
			}

			RPG::GameCore::PropComponent* Prop = GetComponent<RPG::GameCore::PropComponent>(Entity, RPG::GameCore::PropComponent_TypeDefinitionIndex);

			if (IsEligibleProp(Prop))
			{
				return Prop;
			}
		}

		return NULL;
	}

	static void FinishRun(bool RestorePosition)
	{
		if (RestorePosition && MovedFromOrigin && HasSavedPosition && PlayerEntity)
		{
			SetEntityPosition(PlayerEntity, SavedPosition);
		}

		RunStarted = false;
		PendingInteract = false;
		MovedFromOrigin = false;
		HasSavedPosition = false;
		PendingChestID = 0;
		PlayerEntity = NULL;
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Auto Loot");

		ImGui::Checkbox("Enable", &Options.AutoLoot);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Teleports to selected lootables within Range, opens them with F, then restores your position. Keep the game window focused.");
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
				ImGui::SetTooltip("Targets non-chest interactive reward props (collectibles, books, and similar objects).");
			}

			ImGui::SliderFloat("Delay", &Options.AutoLootDelay, 0.2f, 10.0f, "%.2f s");
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Time to wait after teleporting to a chest before pressing F. Increase this if chests or their reward popups fail to open.");
			}

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
		if (!Options.AutoLoot)
		{
			if (RunStarted || PendingInteract || MovedFromOrigin)
			{
				FinishRun(true);
			}

			AttemptedChestIDs.clear();
			NextActionTick = 0;

			return;
		}

		if (GetCurrentPhase() != RPG::Client::GamePhaseType::Adventure)
		{
			FinishRun(false);
			AttemptedChestIDs.clear();
			NextActionTick = 0;

			return;
		}

		if (!IsGameForeground())
		{
			return;
		}

		DWORD Now = GetTickCount();

		if (PendingInteract)
		{
			if ((LONG)(Now - NextActionTick) < 0)
			{
				return;
			}

			if (FindChestByRuntimeID(PendingChestID))
			{
				SendInteractKey();
			}

			PendingInteract = false;
			PendingChestID = 0;
			NextActionTick = Now + 600;

			return;
		}

		if ((LONG)(Now - NextActionTick) < 0)
		{
			return;
		}

		if (!RunStarted)
		{
			PlayerEntity = RPG::GameCore::AdventureStatic::GetLocalPlayer();
			HasSavedPosition = PlayerEntity && GetEntityPosition(PlayerEntity, &SavedPosition);

			if (!HasSavedPosition)
			{
				NextActionTick = Now + 500;
				return;
			}

			RunStarted = true;
			MovedFromOrigin = false;
		}

		RPG::GameCore::GameEntity* Chest = FindNextChest(SavedPosition);

		if (!Chest)
		{
			FinishRun(true);
			NextActionTick = Now + 3000;

			return;
		}

		System::UInt32 RuntimeID = Chest->_RuntimeID_k__BackingField;
		UnityEngine::Vector3 ChestPosition = {};

		if (!GetEntityPosition(Chest, &ChestPosition) || !SetEntityPosition(PlayerEntity, ChestPosition))
		{
			AttemptedChestIDs.push_back(RuntimeID);
			NextActionTick = Now + 100;

			return;
		}

		AttemptedChestIDs.push_back(RuntimeID);
		PendingChestID = RuntimeID;
		PendingInteract = true;
		MovedFromOrigin = true;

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
	}

	bool Setup()
	{
		return TRUE;
	}
}
