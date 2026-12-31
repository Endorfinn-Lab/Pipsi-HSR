#include "pch.h"

#include "auto_puzzle.h"

#include "unitysdk/RPG/Client/GamePlayLockModule.h"
#include "unitysdk/RPG/Client/LockSource.h"
#include "unitysdk/RPG/Client/Prop/CablePuzzleBoard.h"
#include "unitysdk/RPG/Client/Prop/CablePuzzleItem.h"
#include "unitysdk/RPG/Client/Prop/InsertionPuzzleItem.h"
#include "unitysdk/RPG/Client/Prop/JigsawPuzzleBoard.h"
#include "unitysdk/RPG/Client/Prop/OpticalIllusionPuzzleBoard.h"
#include "unitysdk/RPG/Client/Prop/OpticalIllusionPuzzleBoard_PuzzlePhase.h"
#include "unitysdk/RPG/Client/Prop/RotatePillarPuzzleFragment.h"
#include "unitysdk/RPG/Client/Prop/RubikCubePuzzleCube.h"
#include "unitysdk/System/Collections/Generic/List_1.h"

namespace AutoPuzzle
{
	static HOOK CableCanConnectHook = {};
	static HOOK OpticalUpdateHook = {};
	static HOOK RubikOnRotateFinishHook = {};
	static HOOK RotatePillarGetIsCompleteHook = {};
	static HOOK InsertionIsMatchItemHook = {};
	static HOOK JigsawCheckIsGameFinishHook = {};
	static HOOK GamePlayLockHook = {};

	static bool IsActive()
	{
		return Options.AutoPuzzle && Input::GetKeyStateValue(Options.AutoPuzzleKey, Options.AutoPuzzleKeyHeld);
	}

	static System::Boolean CableCanConnectDetour(RPG::Client::Prop::CablePuzzleBoard* _this, RPG::Client::Prop::CablePuzzleItem* a1,
		System::Collections::Generic::List_1<System::Collections::Generic::List_1<RPG::Client::Prop::CablePuzzleItem*>*>* a2)
	{
		// RefreshItemsConnectionRelation ANDs this check over every item; when
		// all items report connectable the board itself calls OnFinish.
		if (IsActive())
		{
			return TRUE;
		}

		return CALL_ORIGINAL(CableCanConnectHook, CableCanConnectDetour, _this, a1, a2);
	}

	static System::Void OpticalUpdateDetour(RPG::Client::Prop::OpticalIllusionPuzzleBoard* _this)
	{
		CALL_ORIGINAL(OpticalUpdateHook, OpticalUpdateDetour, _this);

		if (!IsActive() || !_this)
		{
			return;
		}

		if (_this->DesignPaths)
		{
			_this->DesignPaths->max_length = 0;
		}

		const RPG::Client::Prop::OpticalIllusionPuzzleBoard_PuzzlePhase Phase = _this->get_Phase();

		if (Phase == RPG::Client::Prop::OpticalIllusionPuzzleBoard_PuzzlePhase::FreeOP ||
			Phase == RPG::Client::Prop::OpticalIllusionPuzzleBoard_PuzzlePhase::PathEffect ||
			Phase == RPG::Client::Prop::OpticalIllusionPuzzleBoard_PuzzlePhase::NPCMove)
		{
			// Enter the finish delay directly; TickPuzzle then finishes the
			// puzzle through the game's own event flow.
			_this->PGMEGIAGOLL();
		}
	}

	static System::Void RubikOnRotateFinishDetour(RPG::Client::Prop::RubikCubePuzzleCube* _this)
	{
		if (IsActive() && _this)
		{
			// The cube's order/rotation target is complete when it becomes 0.
			_this->Order = 0;
		}

		CALL_ORIGINAL(RubikOnRotateFinishHook, RubikOnRotateFinishDetour, _this);
	}

	static System::Boolean RotatePillarGetIsCompleteDetour(RPG::Client::Prop::RotatePillarPuzzleFragment* _this)
	{
		if (IsActive())
		{
			return TRUE;
		}

		return CALL_ORIGINAL(RotatePillarGetIsCompleteHook, RotatePillarGetIsCompleteDetour, _this);
	}

	static System::Boolean InsertionIsMatchItemDetour(RPG::Client::Prop::InsertionPuzzleItem* _this, RPG::Client::Prop::InsertionPuzzleItem* a1)
	{
		if (IsActive())
		{
			return TRUE;
		}

		return CALL_ORIGINAL(InsertionIsMatchItemHook, InsertionIsMatchItemDetour, _this, a1);
	}

	static System::Boolean JigsawCheckIsGameFinishDetour(RPG::Client::Prop::JigsawPuzzleBoard* _this)
	{
		if (IsActive())
		{
			return TRUE;
		}

		return CALL_ORIGINAL(JigsawCheckIsGameFinishHook, JigsawCheckIsGameFinishDetour, _this);
	}

	static System::Void GamePlayLockDetour(RPG::Client::GamePlayLockModule* _this, RPG::Client::LockSource a1, Il2CppArray<System::Object*>* a2)
	{
		// Some puzzle boards lock player control while they initialize or
		// animate. While Auto Puzzle is active, let those locks pass so the
		// forced completion can proceed; turning Auto Puzzle off restores
		// normal lock behavior immediately.
		if (IsActive())
		{
			return;
		}

		CALL_ORIGINAL(GamePlayLockHook, GamePlayLockDetour, _this, a1, a2);
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Auto Puzzle");

		ImGui::Checkbox("Enable", &Options.AutoPuzzle);
		ImGui::SameLine();
		ImGui::Hotkey("##AutoPuzzleHotkey", &Options.AutoPuzzleKey, &Options.AutoPuzzleKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Automatically completes supported overworld puzzles:\nCable, Optical Illusion, Rubik Cube, Rotate Pillar, Insertion and Jigsaw.\nIn some puzzles you may need to make the first move or start the interaction yourself.");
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
	}

	bool Setup()
	{
		struct HookTarget
		{
			HOOK* Hook;
			void* Target;
			void* Detour;
			const char* Name;
		};

		HookTarget Targets[] = {
			{ &CableCanConnectHook, (PBYTE)hIl2Cpp + RPG_CLIENT_PROP_CABLEPUZZLEBOARD_OPKMOKGFOAH_OFFSET, (void*)CableCanConnectDetour, "CablePuzzleBoard.OPKMOKGFOAH" },
			{ &OpticalUpdateHook, (PBYTE)hIl2Cpp + RPG_CLIENT_PROP_OPTICALILLUSIONPUZZLEBOARD_UPDATE_OFFSET, (void*)OpticalUpdateDetour, "OpticalIllusionPuzzleBoard.Update" },
			{ &RubikOnRotateFinishHook, (PBYTE)hIl2Cpp + RPG_CLIENT_PROP_RUBIKCUBEPUZZLECUBE_ONROTATEFINISH_OFFSET, (void*)RubikOnRotateFinishDetour, "RubikCubePuzzleCube.OnRotateFinish" },
			{ &RotatePillarGetIsCompleteHook, (PBYTE)hIl2Cpp + RPG_CLIENT_PROP_ROTATEPILLARPUZZLEFRAGMENT_GET_ISCOMPLETE_OFFSET, (void*)RotatePillarGetIsCompleteDetour, "RotatePillarPuzzleFragment.get_IsComplete" },
			{ &InsertionIsMatchItemHook, (PBYTE)hIl2Cpp + RPG_CLIENT_PROP_INSERTIONPUZZLEITEM_ISMATCHITEM_OFFSET, (void*)InsertionIsMatchItemDetour, "InsertionPuzzleItem.IsMatchItem" },
			{ &JigsawCheckIsGameFinishHook, (PBYTE)hIl2Cpp + RPG_CLIENT_PROP_JIGSAWPUZZLEBOARD__CHECKISGAMEFINISH_OFFSET, (void*)JigsawCheckIsGameFinishDetour, "JigsawPuzzleBoard._CheckIsGameFinish" },
			{ &GamePlayLockHook, (PBYTE)hIl2Cpp + RPG_CLIENT_GAMEPLAYLOCKMODULE_LOCK_OFFSET, (void*)GamePlayLockDetour, "GamePlayLockModule.Lock" },
		};

		for (const HookTarget& Target : Targets)
		{
			if (!IsHookActive(Target.Hook) && !CreateHook(Target.Hook, (PBYTE)Target.Target, Target.Detour, FALSE))
			{
				PipsiLog("AutoPuzzle: failed to hook %s.", Target.Name);
				return FALSE;
			}
		}

		PipsiLog("AutoPuzzle: hooks installed.");
		return TRUE;
	}
}
