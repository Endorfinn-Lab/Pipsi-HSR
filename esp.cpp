#include "pch.h"

#include "esp.h"

#include <cmath>

#include "auto_loot.h"
#include "marked_quest.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/EntityType.h"
#include "unitysdk/RPG/GameCore/GameEntity.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/RPG/GameCore/PropComponent.h"
#include "unitysdk/RPG/GameCore/PropType.h"
#include "unitysdk/System/Collections/Generic/List_1.h"
#include "unitysdk/UnityEngine/Camera.h"
#include "unitysdk/UnityEngine/GameObject.h"
#include "unitysdk/UnityEngine/Screen.h"
#include "unitysdk/UnityEngine/Transform.h"
#include "unitysdk/UnityEngine/Vector3.h"

namespace Esp
{
	enum class MarkerKind : unsigned char
	{
		Chest = 0,
		Collectible = 1,
		Puzzle = 2,
		Npc = 3,
		Monster = 4,
		Quest = 5,
		Count = 6,
	};

	struct Marker
	{
		float Nx;
		float Ny;
		float Distance;
		unsigned int RuntimeID;
		MarkerKind Kind;
	};

	static constexpr int MaxMarkers = 256;
	static Marker Snapshot[MaxMarkers] = {};
	static int SnapshotCount = 0;
	static int Counts[(int)MarkerKind::Count] = {};
	static bool SnapshotActive = false;
	static SRWLOCK SnapshotLock = SRWLOCK_INIT;
	static DWORD NextScanTick = 0;

	static bool IsActive()
	{
		return Options.Esp && Input::GetKeyStateValue(Options.EspKey, Options.EspKeyHeld);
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

	static bool IsPuzzleEntity(RPG::GameCore::GameEntity* Entity, RPG::GameCore::PropComponent* Prop)
	{
		if (Entity->_EntityType == RPG::GameCore::EntityType::PuzzleGameObjectProp)
		{
			return true;
		}

		if (!Prop)
		{
			return false;
		}

		const RPG::GameCore::PropType Type = Prop->get_PropType();
		return Type == RPG::GameCore::PropType::PROP_PUZZLES ||
			Type == RPG::GameCore::PropType::PROP_MAZE_PUZZLE ||
			Type == RPG::GameCore::PropType::PROP_MAZE_JIGSAW;
	}

	static const char* KindLabel(MarkerKind Kind)
	{
		switch (Kind)
		{
		case MarkerKind::Chest: return "Chest";
		case MarkerKind::Collectible: return "Collectible";
		case MarkerKind::Puzzle: return "Puzzle";
		case MarkerKind::Npc: return "NPC";
		case MarkerKind::Monster: return "Monster";
		case MarkerKind::Quest: return "Quest";
		default: return "Object";
		}
	}

	static ImU32 KindColor(MarkerKind Kind)
	{
		switch (Kind)
		{
		case MarkerKind::Chest: return IM_COL32(255, 200, 60, 255);
		case MarkerKind::Collectible: return IM_COL32(80, 220, 255, 255);
		case MarkerKind::Puzzle: return IM_COL32(235, 100, 255, 255);
		case MarkerKind::Npc: return IM_COL32(100, 255, 140, 255);
		case MarkerKind::Monster: return IM_COL32(255, 90, 90, 255);
		case MarkerKind::Quest: return IM_COL32(255, 240, 80, 255);
		default: return IM_COL32(220, 220, 220, 255);
		}
	}

	static void ClearSnapshot()
	{
		AcquireSRWLockExclusive(&SnapshotLock);
		SnapshotCount = 0;
		SnapshotActive = false;

		for (int i = 0; i < (int)MarkerKind::Count; ++i)
		{
			Counts[i] = 0;
		}

		ReleaseSRWLockExclusive(&SnapshotLock);
	}

	static void Update()
	{
		if (!IsActive())
		{
			ClearSnapshot();
			NextScanTick = 0;
			return;
		}

		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (!GamePhaseManager || !*GamePhaseManager ||
			(*GamePhaseManager)->get_CurrentGamePhaseType() != RPG::Client::GamePhaseType::Adventure ||
			!IsGameForeground())
		{
			ClearSnapshot();
			NextScanTick = 0;
			return;
		}

		DWORD Now = GetTickCount();

		if ((LONG)(Now - NextScanTick) < 0)
		{
			return;
		}

		NextScanTick = Now + 120;

		UnityEngine::Camera** Camera = RPG::Client::GlobalVars::StaticGet_s_MainCamera();

		if (!Camera || !*Camera)
		{
			ClearSnapshot();
			return;
		}

		const int ScreenWidth = UnityEngine::Screen::get_width();
		const int ScreenHeight = UnityEngine::Screen::get_height();

		if (ScreenWidth <= 0 || ScreenHeight <= 0)
		{
			ClearSnapshot();
			return;
		}

		RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();
		UnityEngine::Vector3 PlayerPosition = {};

		if (Player && Player->get_UnityGO() && Player->get_UnityGO()->get_transform())
		{
			PlayerPosition = Player->get_UnityGO()->get_transform()->get_position();
		}

		RPG::GameCore::EntityManager* EntityManager = RPG::GameCore::AdventureStatic::GetEntityManager();

		if (!EntityManager)
		{
			ClearSnapshot();
			return;
		}

		RPG::GameCore::GameWorld* World = EntityManager->get_OwnerWorldRef();

		if (!World || !World->_EntityList || !World->_EntityList->_items)
		{
			ClearSnapshot();
			return;
		}

		RPG::GameCore::GameEntity* QuestTarget = NULL;
		MarkedQuest::GetTrackedTargetEntity(&QuestTarget);

		const float MaxDistance = Options.EspMaxDistance > 1.0f ? Options.EspMaxDistance : 1.0f;
		System::Collections::Generic::List_1<RPG::GameCore::GameEntity*>* Entities = World->_EntityList;
		Marker LocalMarkers[MaxMarkers];
		int LocalCount = 0;
		int LocalCounts[(int)MarkerKind::Count] = {};

		for (int i = 0; i < Entities->_size && LocalCount < MaxMarkers; ++i)
		{
			RPG::GameCore::GameEntity* Entity = Entities->_items->vector[i];

			if (!Entity || Entity == Player || Entity->HasDisposed || Entity->Disposing || Entity->get_RuntimeID() == 0)
			{
				continue;
			}

			UnityEngine::GameObject* GameObject = Entity->get_UnityGO();

			if (!GameObject || !GameObject->get_transform())
			{
				continue;
			}

			RPG::GameCore::PropComponent* Prop = NULL;
			RPG::GameCore::EntityType Type = Entity->_EntityType;
			bool IsProp = Type == RPG::GameCore::EntityType::Prop || Type == RPG::GameCore::EntityType::PuzzleGameObjectProp;

			if (IsProp)
			{
				Prop = GetComponent<RPG::GameCore::PropComponent>(Entity, RPG::GameCore::PropComponent_TypeDefinitionIndex, "RPG.GameCore", "PropComponent");
			}

			MarkerKind Kind;
			bool Show = false;
			bool IsQuest = QuestTarget && Entity == QuestTarget;

			if (IsQuest && Options.EspQuestTarget)
			{
				Kind = MarkerKind::Quest;
				Show = true;
			}
			else if (Options.EspChests && IsProp && AutoLoot::IsChestEntityOpenableEntity(Entity))
			{
				Kind = MarkerKind::Chest;
				Show = true;
			}
			else if (Options.EspCollectibles && IsProp && AutoLoot::IsCollectibleEntity(Entity))
			{
				Kind = MarkerKind::Collectible;
				Show = true;
			}
			else if (Options.EspPuzzles && IsPuzzleEntity(Entity, Prop))
			{
				Kind = MarkerKind::Puzzle;
				Show = true;
			}
			else if (Options.EspMonsters && (Type == RPG::GameCore::EntityType::NPCMonster || Type == RPG::GameCore::EntityType::Monster) &&
				Entity->get_StateAlive() == RPG::GameCore::AliveState::Alive)
			{
				Kind = MarkerKind::Monster;
				Show = true;
			}
			else if (Options.EspNpcs && (Type == RPG::GameCore::EntityType::NPC || Type == RPG::GameCore::EntityType::AtmoNpc))
			{
				Kind = MarkerKind::Npc;
				Show = true;
			}

			if (!Show)
			{
				continue;
			}

			UnityEngine::Vector3 Position = GameObject->get_transform()->get_position();
			float DeltaX = Position.x - PlayerPosition.x;
			float DeltaY = Position.y - PlayerPosition.y;
			float DeltaZ = Position.z - PlayerPosition.z;
			float Distance = std::sqrt(DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ);

			if (Distance > MaxDistance)
			{
				continue;
			}

			LocalCounts[(int)Kind]++;

			UnityEngine::Vector3 ScreenPosition = (*Camera)->WorldToScreenPoint_1(Position);

			if (ScreenPosition.z <= 0.0f || ScreenPosition.x < 0.0f || ScreenPosition.y < 0.0f ||
				ScreenPosition.x > (float)ScreenWidth || ScreenPosition.y > (float)ScreenHeight)
			{
				continue;
			}

			Marker& Out = LocalMarkers[LocalCount++];
			Out.Nx = ScreenPosition.x / (float)ScreenWidth;
			Out.Ny = ScreenPosition.y / (float)ScreenHeight;
			Out.Distance = Distance;
			Out.RuntimeID = Entity->get_RuntimeID();
			Out.Kind = Kind;
		}

		AcquireSRWLockExclusive(&SnapshotLock);
		SnapshotCount = LocalCount;

		for (int i = 0; i < LocalCount; ++i)
		{
			Snapshot[i] = LocalMarkers[i];
		}

		for (int i = 0; i < (int)MarkerKind::Count; ++i)
		{
			Counts[i] = LocalCounts[i];
		}

		SnapshotActive = true;
		ReleaseSRWLockExclusive(&SnapshotLock);
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("ESP / Markers", "LOW");

		ImGui::Checkbox("Enable", &Options.Esp);
		ImGui::SameLine();
		ImGui::Hotkey("##EspHotkey", &Options.EspKey, &Options.EspKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Draws input-transparent world markers for nearby chests, collectibles, puzzle props, NPCs, monsters and the tracked quest target.");
		}

		if (Options.Esp)
		{
			ImGui::Indent();
			ImGui::Checkbox("Chests", &Options.EspChests);
			ImGui::SameLine();
			ImGui::Checkbox("Collectibles", &Options.EspCollectibles);
			ImGui::SameLine();
			ImGui::Checkbox("Puzzles", &Options.EspPuzzles);
			ImGui::Checkbox("NPCs", &Options.EspNpcs);
			ImGui::SameLine();
			ImGui::Checkbox("Monsters", &Options.EspMonsters);
			ImGui::SameLine();
			ImGui::Checkbox("Quest target", &Options.EspQuestTarget);
			ImGui::SliderFloat("Max distance", &Options.EspMaxDistance, 10.0f, 300.0f, "%.0f m");
			ImGui::Checkbox("Show tracker", &Options.EspTracker);
			ImGui::SameLine();
			ImGui::Checkbox("Lines to markers", &Options.EspLines);
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Draws a line from the bottom-center of the screen to each on-screen marker.");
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
		Marker LocalMarkers[MaxMarkers];
		int LocalCount = 0;
		int LocalCounts[(int)MarkerKind::Count] = {};
		bool Active = false;

		AcquireSRWLockShared(&SnapshotLock);
		Active = SnapshotActive;
		LocalCount = SnapshotCount;

		for (int i = 0; i < LocalCount; ++i)
		{
			LocalMarkers[i] = Snapshot[i];
		}

		for (int i = 0; i < (int)MarkerKind::Count; ++i)
		{
			LocalCounts[i] = Counts[i];
		}

		ReleaseSRWLockShared(&SnapshotLock);

		if (Active && LocalCount > 0)
		{
			ImDrawList* DrawList = ImGui::GetBackgroundDrawList();
			ImVec2 Display = ImGui::GetIO().DisplaySize;
			ImVec2 LineOrigin(Display.x * 0.5f, Display.y);

			if (Options.EspLines)
			{
				for (int i = 0; i < LocalCount; ++i)
				{
					const Marker& Item = LocalMarkers[i];
					ImVec2 Pos(Item.Nx * Display.x, (1.0f - Item.Ny) * Display.y);

					if (Pos.x < 0.0f || Pos.x > Display.x || Pos.y < 0.0f || Pos.y > Display.y)
					{
						continue;
					}

					ImU32 LineColor = (KindColor(Item.Kind) & 0x00FFFFFFu) | (150u << IM_COL32_A_SHIFT);
					DrawList->AddLine(LineOrigin, Pos, LineColor, 1.25f);
				}
			}

			for (int i = 0; i < LocalCount; ++i)
			{
				const Marker& Item = LocalMarkers[i];
				ImVec2 Pos(Item.Nx * Display.x, (1.0f - Item.Ny) * Display.y);
				ImU32 Color = KindColor(Item.Kind);
				const char* Label = KindLabel(Item.Kind);
				char Text[64];
				snprintf(Text, sizeof(Text), "%s %dm", Label, (int)(Item.Distance + 0.5f));
				ImVec2 TextSize = ImGui::CalcTextSize(Text);
				ImVec2 TextPos(Pos.x - TextSize.x * 0.5f, Pos.y - TextSize.y - 8.0f);
				DrawList->AddCircleFilled(Pos, 4.0f, Color);
				DrawList->AddCircle(Pos, 6.0f, IM_COL32(0, 0, 0, 180), 12, 1.5f);
				DrawList->AddText(ImVec2(TextPos.x + 1.0f, TextPos.y + 1.0f), IM_COL32(0, 0, 0, 220), Text);
				DrawList->AddText(TextPos, Color, Text);
			}
		}

		if (Options.EspTracker && Active)
		{
			ImVec2 Display = ImGui::GetIO().DisplaySize;
			ImGui::SetNextWindowPos(ImVec2(Display.x - 230.0f, 12.0f), ImGuiCond_FirstUseEver);
			ImGui::SetNextWindowBgAlpha(0.75f);

			if (ImGui::Begin("ESP Tracker", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoInputs))
			{
				ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.24f, 1.0f), "Chests: %d", LocalCounts[(int)MarkerKind::Chest]);
				ImGui::TextColored(ImVec4(0.31f, 0.86f, 1.0f, 1.0f), "Collectibles: %d", LocalCounts[(int)MarkerKind::Collectible]);
				ImGui::TextColored(ImVec4(0.92f, 0.39f, 1.0f, 1.0f), "Puzzles: %d", LocalCounts[(int)MarkerKind::Puzzle]);
				ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Monsters: %d", LocalCounts[(int)MarkerKind::Monster]);
				ImGui::TextColored(ImVec4(0.39f, 1.0f, 0.55f, 1.0f), "NPCs: %d", LocalCounts[(int)MarkerKind::Npc]);
				ImGui::TextColored(ImVec4(1.0f, 0.94f, 0.31f, 1.0f), "Quest: %d", LocalCounts[(int)MarkerKind::Quest]);
			}

			ImGui::End();
		}
	}

	bool Setup()
	{
		return TRUE;
	}
}
