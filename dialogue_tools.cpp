#include "pch.h"

#include "dialogue_tools.h"

#include "unitysdk/RPG/Client/DialogueManager.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/PerformanceSkipUtils.h"
#include "unitysdk/RPG/Client/TalkModule.h"
#include "unitysdk/System/Action_1.h"

namespace DialogueTools
{
	static DWORD NextSpaceTick = 0;
	static HOOK ShowPerformanceSkipDialogHook = {};

	static RPG::Client::DialogueManager* GetDialogueManager()
	{
		RPG::Client::DialogueManager** DialogueManager = RPG::Client::GlobalVars::StaticGet_s_DialogueManager();
		return (DialogueManager && *DialogueManager) ? *DialogueManager : NULL;
	}

	static RPG::Client::TalkModule* GetTalkModule()
	{
		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (ModuleManager && *ModuleManager)
		{
			return (*ModuleManager)->TalkModule;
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

	static bool IsAdventurePhase()
	{
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();
		return GamePhaseManager && *GamePhaseManager &&
			(*GamePhaseManager)->get_CurrentGamePhaseType() == RPG::Client::GamePhaseType::Adventure;
	}

	static DWORD GetDelayMs()
	{
		float Delay = Options.AutoDialogueDelay;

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

	static bool SendSpace()
	{
		if (!IsGameForeground())
		{
			return false;
		}

		INPUT Inputs[2] = {};

		Inputs[0].type = INPUT_KEYBOARD;
		Inputs[0].ki.wVk = VK_SPACE;
		Inputs[0].ki.wScan = (WORD)MapVirtualKeyW(VK_SPACE, MAPVK_VK_TO_VSC);
		Inputs[0].ki.dwFlags = 0;

		Inputs[1] = Inputs[0];
		Inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;

		return SendInput(2, Inputs, sizeof(INPUT)) == 2;
	}

	static void UpdateAutoDialogue()
	{
		if (!Options.AutoDialogue || !Input::GetKeyStateValue(Options.AutoDialogueKey, Options.AutoDialogueKeyHeld))
		{
			NextSpaceTick = 0;
			return;
		}

		if (!IsAdventurePhase())
		{
			NextSpaceTick = 0;
			return;
		}

		RPG::Client::DialogueManager* DialogueManager = GetDialogueManager();

		if (!DialogueManager || !DialogueManager->get_IsInDialog() || DialogueManager->get_IsInPerformance())
		{
			NextSpaceTick = 0;
			return;
		}

		if (!IsGameForeground())
		{
			return;
		}

		RPG::Client::TalkModule* TalkModule = GetTalkModule();

		if (!TalkModule || TalkModule->get_IsWaitingChoice() || TalkModule->get__IsWaitingTalkEvent())
		{
			NextSpaceTick = 0;
			return;
		}

		DWORD Now = GetTickCount();
		DWORD DelayMs = GetDelayMs();

		if (NextSpaceTick == 0)
		{
			NextSpaceTick = Now + DelayMs;
			return;
		}

		if ((LONG)(Now - NextSpaceTick) < 0)
		{
			return;
		}

		if (SendSpace())
		{
			NextSpaceTick = Now + DelayMs;
		}
	}

	static bool IsSkipConfirmRemovalActive()
	{
		return Options.RemoveSkipDialogueConfirm && Input::GetKeyStateValue(Options.RemoveSkipDialogueConfirmKey, Options.RemoveSkipDialogueConfirmKeyHeld);
	}

	static System::Boolean ShowPerformanceSkipDialogDetour(RPG::GameCore::ELevelPerformanceType Type, System::UInt32 PerformanceID, System::Action_1<System::Boolean>* Dispatch)
	{
		if (IsSkipConfirmRemovalActive() && Dispatch)
		{
			// The game's confirm callbacks invoke Action<bool> through this
			// delegate stub. Call dispatch(true) directly so the skip proceeds
			// without showing the confirmation dialog.
			BYTE* Delegate = (BYTE*)Dispatch;
			void* InvokeImpl = *(void**)(Delegate + 0x18);
			void* Method = *(void**)(Delegate + 0x28);
			void* MethodCode = *(void**)(Delegate + 0x40);

			if (InvokeImpl && MethodCode)
			{
				typedef void(*InvokeFn)(void*, System::Boolean, void*, void*);
				((InvokeFn)InvokeImpl)(MethodCode, TRUE, Method, InvokeImpl);
				PipsiLog("DialogueTools: auto-confirmed performance skip (type=%d id=%u).", (int)Type, PerformanceID);
				return TRUE;
			}
		}

		return CALL_ORIGINAL(ShowPerformanceSkipDialogHook, ShowPerformanceSkipDialogDetour, Type, PerformanceID, Dispatch);
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Auto Dialogue");

		ImGui::Checkbox("Enable", &Options.AutoDialogue);
		ImGui::SameLine();
		ImGui::Hotkey("##AutoDialogueHotkey", &Options.AutoDialogueKey, &Options.AutoDialogueKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Automatically presses Space to advance dialogue text. Dialogue choices are left for you to select.");
		}

		if (Options.AutoDialogue)
		{
			ImGui::Indent();
			ImGui::SliderFloat("Delay", &Options.AutoDialogueDelay, 0.2f, 10.0f, "%.2f s");
			ImGui::TextDisabled("Stops automatically when a dialogue choice appears.");
			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();

		ImGui::BeginGroupPanel("Remove Skip Confirmation");

		ImGui::Checkbox("Enable", &Options.RemoveSkipDialogueConfirm);
		ImGui::SameLine();
		ImGui::Hotkey("##RemoveSkipDialogueConfirmHotkey", &Options.RemoveSkipDialogueConfirmKey, &Options.RemoveSkipDialogueConfirmKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Skips the 'Skip Story / Skip Dialogue' confirmation dialog and proceeds immediately when you press the game's skip button.");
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
		UpdateAutoDialogue();
	}

	bool Setup()
	{
		if (!IsHookActive(&ShowPerformanceSkipDialogHook) && !CreateHook(&ShowPerformanceSkipDialogHook, (PBYTE)hIl2Cpp + RPG_CLIENT_PERFORMANCESKIPUTILS_SHOWPERFORMANCESKIPDIALOG_OFFSET, ShowPerformanceSkipDialogDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
