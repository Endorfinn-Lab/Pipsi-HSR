#include "pch.h"

#include "dialogue_tools.h"

#include "unitysdk/RPG/Client/DialogueManager.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/NotifyManager.h"
#include "unitysdk/RPG/Client/NotifyType.h"
#include "unitysdk/RPG/Client/AdventurePhase.h"
#include "unitysdk/RPG/Client/PerformanceManager.h"
#include "unitysdk/RPG/Client/PerformanceSkipUtils.h"
#include "unitysdk/RPG/Client/TalkModule.h"
#include "unitysdk/RPG/Client/TalkOptionData.h"
#include "unitysdk/RPG/Client/TextID.h"
#include "unitysdk/EDPHMDDGGGL.h"
#include "unitysdk/RPG/GameCore/AdventureStatic.h"
#include "unitysdk/RPG/GameCore/EntityManager.h"
#include "unitysdk/RPG/GameCore/GameWorld.h"
#include "unitysdk/RPG/GameCore/GameWorldStatic.h"
#include "unitysdk/System/Action_1.h"
#include "unitysdk/System/Collections/Generic/List_1.h"
#include "unitysdk/System/String.h"
#include "unitysdk/BBDBABJLIIB.h"
#include <cwctype>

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

	static bool WideContainsNoCase(System::String* String, const wchar_t* Needle)
	{
		if (!String || String->m_stringLength <= 0 || !Needle || !Needle[0])
		{
			return false;
		}

		const wchar_t* Haystack = &String->m_firstChar;
		const size_t NeedleLength = wcslen(Needle);
		const int Length = String->m_stringLength;

		for (int i = 0; i + (int)NeedleLength <= Length; ++i)
		{
			size_t j = 0;

			while (j < NeedleLength && towlower(Haystack[i + j]) == towlower(Needle[j]))
			{
				++j;
			}

			if (j == NeedleLength)
			{
				return true;
			}
		}

		return false;
	}

	static void UpdateAutoChoice()
	{
		static unsigned int LatchedSignature = 0;
		static bool ChoiceLatched = false;
		static DWORD NextChoiceTick = 0;

		if (!Options.AutoDialogueChoice)
		{
			ChoiceLatched = false;
			return;
		}

		if (!IsAdventurePhase())
		{
			ChoiceLatched = false;
			return;
		}

		RPG::Client::DialogueManager* DialogueManager = GetDialogueManager();

		if (!DialogueManager || !DialogueManager->get_IsInDialog() || DialogueManager->get_IsInPerformance())
		{
			ChoiceLatched = false;
			return;
		}

		if (!IsGameForeground())
		{
			return;
		}

		RPG::Client::TalkModule* TalkModule = GetTalkModule();

		if (!TalkModule || !TalkModule->get_IsWaitingChoice() || TalkModule->get__IsWaitingTalkEvent() ||
			TalkModule->_IsWaitingMissionData)
		{
			ChoiceLatched = false;
			return;
		}

		System::Collections::Generic::List_1<RPG::Client::TalkOptionData*>* OptionsList = TalkModule->GetCurrentOptionDataList();

		if (!OptionsList || !OptionsList->_items || OptionsList->_size <= 0)
		{
			return;
		}

		unsigned int Signature = 2166136261u ^ (unsigned int)OptionsList->_size;

		for (int i = 0; i < OptionsList->_size; ++i)
		{
			RPG::Client::TalkOptionData* Item = OptionsList->_items->vector[i];
			Signature = (Signature ^ (unsigned int)(Item ? Item->InfoIndex : 0)) * 16777619u;
		}

		if (ChoiceLatched && Signature == LatchedSignature && (LONG)(GetTickCount() - NextChoiceTick) < 0)
		{
			return;
		}

		ChoiceLatched = true;
		LatchedSignature = Signature;
		NextChoiceTick = GetTickCount() + 900;

		int ChosenInfoIndex = -1;
		int ChosenPosition = -1;
		wchar_t Keyword[48] = {};

		if (Options.AutoDialogueChoiceKeyword[0])
		{
			MultiByteToWideChar(CP_UTF8, 0, Options.AutoDialogueChoiceKeyword, -1, Keyword, (int)_countof(Keyword));

			for (int i = 0; i < OptionsList->_size; ++i)
			{
				RPG::Client::TalkOptionData* Item = OptionsList->_items->vector[i];

				if (Item && WideContainsNoCase(Item->Text.ToString(), Keyword))
				{
					ChosenInfoIndex = Item->InfoIndex;
					ChosenPosition = i;
					break;
				}
			}
		}

		if (ChosenInfoIndex < 0 && Options.AutoDialogueChoiceIndex >= 0 && Options.AutoDialogueChoiceIndex < OptionsList->_size)
		{
			RPG::Client::TalkOptionData* Item = OptionsList->_items->vector[Options.AutoDialogueChoiceIndex];

			if (Item)
			{
				ChosenInfoIndex = Item->InfoIndex;
				ChosenPosition = Options.AutoDialogueChoiceIndex;
			}
		}

		if (ChosenInfoIndex < 0)
		{
			ChosenInfoIndex = TalkModule->GetCurrentSkipDefaultOptionIndex();
		}

		if (ChosenInfoIndex < 0)
		{
			return;
		}

		Il2CppClass* Int32Class = UnitySDK::FromName("System", "Int32");

		if (!Int32Class)
		{
			PipsiLog("DialogueTools: could not resolve System.Int32 for auto choice.");
			return;
		}

		int Value = ChosenInfoIndex;
		typedef void* (*BoxFn)(Il2CppClass*, void*);
		void* Boxed = ((BoxFn)((PBYTE)hIl2Cpp + 0x3FC8CC0))(Int32Class, &Value);

		if (!Boxed)
		{
			PipsiLog("DialogueTools: failed to box dialogue option index.");
			return;
		}

		RPG::Client::NotifyManager::Notify(RPG::Client::NotifyType::TalkChooseOption, (System::Object*)Boxed, TRUE);
		RPG::Client::NotifyManager::Notify(RPG::Client::NotifyType::ClearTalkOption, NULL, TRUE);
		PipsiLog("DialogueTools: auto-selected dialogue option infoIndex=%d position=%d.", ChosenInfoIndex, ChosenPosition);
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
		return Options.RemoveSkipDialogueConfirm != FALSE;
	}

	static RPG::Client::PerformanceManager* GetPerformanceManager()
	{
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (!GamePhaseManager || !*GamePhaseManager ||
			(*GamePhaseManager)->get_CurrentGamePhaseType() != RPG::Client::GamePhaseType::Adventure)
		{
			return NULL;
		}

		RPG::Client::AdventurePhase* Phase = (RPG::Client::AdventurePhase*)(*GamePhaseManager)->_CurrentPhase;
		return Phase ? Phase->_PerformanceManager : NULL;
	}

	static System::String* GetForceStoryEndString()
	{
		// Managed System.String object: Il2CppObject header (0x10), length
		// (0x10), then UTF-16 characters (0x14). The buffer is static so it
		// stays valid if the event manager keeps the string for later ticks.
		alignas(8) static BYTE Buffer[0x60] = {};
		static bool Initialized = false;

		if (!Initialized)
		{
			Il2CppClass* StringClass = Il2CppClass::FromTypeDefinitionIndex(System::String_TypeDefinitionIndex);

			if (!StringClass)
			{
				StringClass = UnitySDK::FromName("System", "String");
			}

			if (!StringClass)
			{
				return NULL;
			}

			static const wchar_t Text[] = L"Force_Story_End";
			const int Length = (int)(sizeof(Text) / sizeof(Text[0])) - 1;

			*(Il2CppClass**)Buffer = StringClass;
			*(void**)(Buffer + 0x8) = NULL;
			*(int*)(Buffer + 0x10) = Length;
			memcpy(Buffer + 0x14, Text, (size_t)(Length + 1) * sizeof(wchar_t));
			Initialized = true;
		}

		return (System::String*)Buffer;
	}

	static RPG::GameCore::GameWorld* GetCurrentPerformanceWorld(RPG::Client::PerformanceManager* PerformanceManager)
	{
		if (PerformanceManager && PerformanceManager->_CurrentInstance && PerformanceManager->_CurrentInstance->IMMBMILPPFB)
		{
			return PerformanceManager->_CurrentInstance->IMMBMILPPFB;
		}

		RPG::GameCore::EntityManager* EntityManager = RPG::GameCore::AdventureStatic::GetEntityManager();
		return EntityManager ? EntityManager->get_OwnerWorldRef() : NULL;
	}

	// Mirrors EDPHMDDGGGL::JLGPHJKBCJF's "can skip" decision without sending
	// the SetupSkipStory notification: Never -> false, Always -> true,
	// AfterSeen -> the performance has been seen (plus the override row when
	// the performance config enables it).
	static bool IsPerformanceSkippable(RPG::Client::PerformanceManager* PerformanceManager)
	{
		if (!PerformanceManager || !PerformanceManager->_CurrentInstance)
		{
			return false;
		}

		BBDBABJLIIB* Config = PerformanceManager->_CurrentInstance->CNPACIJMEOL;

		if (!Config)
		{
			return false;
		}

		if (Config->BALBCKJGOKC && Config->LIJJCKLMDMO())
		{
			return Config->IDDENENGCPK() != FALSE;
		}

		return Config->MPDGBLFIGEE() != FALSE;
	}

	static void UpdateAutoSkip()
	{
		static DWORD NextAttemptTick = 0;
		static unsigned int SessionKey = 0;
		static int Attempts = 0;

		if (!Options.AutoSkipPerformance)
		{
			SessionKey = 0;
			Attempts = 0;
			NextAttemptTick = 0;
			return;
		}

		if (!IsAdventurePhase())
		{
			SessionKey = 0;
			Attempts = 0;
			return;
		}

		RPG::Client::DialogueManager* DialogueManager = GetDialogueManager();
		RPG::Client::PerformanceManager* PerformanceManager = GetPerformanceManager();
		const bool InDialog = DialogueManager && DialogueManager->get_IsInDialog();
		const bool InPerformance = (DialogueManager && DialogueManager->get_IsInPerformance()) ||
			(PerformanceManager && PerformanceManager->get_IsInPerformance());

		if (!InDialog && !InPerformance)
		{
			SessionKey = 0;
			Attempts = 0;
			NextAttemptTick = 0;
			return;
		}

		if (!IsGameForeground())
		{
			return;
		}

		// Never skip while an explicit choice prompt is waiting; let Auto Choose
		// (or the player) answer it first.
		RPG::Client::TalkModule* TalkModule = GetTalkModule();

		if (TalkModule && (TalkModule->get_IsWaitingChoice() || TalkModule->get__IsWaitingTalkEvent()))
		{
			return;
		}

		EDPHMDDGGGL* Instance = PerformanceManager ? PerformanceManager->_CurrentInstance : NULL;
		unsigned int Key = (unsigned int)((UINT_PTR)Instance & 0xFFFFFFFFu);

		if (PerformanceManager)
		{
			Key = Key * 131u + (unsigned int)PerformanceManager->get_CurrentPerformanceID();
			Key = Key * 131u + (unsigned int)PerformanceManager->get_CurrentPerformanceType();
		}

		DWORD Now = GetTickCount();

		if (Key != SessionKey)
		{
			SessionKey = Key;
			Attempts = 0;
			NextAttemptTick = Now + 400;
			return;
		}

		// Only skip when the game's own permission rule says this dialogue or
		// performance is skippable (Always, or AfterSeen once it has been seen).
		// Never force-end Never / unseen AfterSeen story segments.
		if (!IsPerformanceSkippable(PerformanceManager))
		{
			return;
		}

		if (Attempts >= 4)
		{
			return;
		}

		if (PerformanceManager && PerformanceManager->get_IsCurrentPerformanceSkipping())
		{
			return;
		}

		if ((LONG)(Now - NextAttemptTick) < 0)
		{
			return;
		}

		NextAttemptTick = Now + 1500;

		// Ask the Lua dialogue layer to skip the current talk part, then fire
		// the same custom story event the game's skip confirmation uses.
		RPG::Client::NotifyManager::NotifyToLua(RPG::Client::NotifyType::GMSkipTalkPart, NULL);

		RPG::Client::DialogueManager* Recheck = GetDialogueManager();

		if (!Recheck || (!Recheck->get_IsInDialog() && !Recheck->get_IsInPerformance()))
		{
			return;
		}

		RPG::GameCore::GameWorld* World = GetCurrentPerformanceWorld(PerformanceManager);
		System::String* EventName = GetForceStoryEndString();

		if (World && EventName)
		{
			RPG::GameCore::GameWorldStatic::TriggerCustomStringEvent(World, NULL, EventName);
		}

		++Attempts;
		PipsiLog("AutoSkip: requested dialogue/performance skip (attempt=%d, dialog=%d, performance=%d).", Attempts, InDialog ? 1 : 0, InPerformance ? 1 : 0);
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
		ImGui::BeginRiskyPanel("Auto Dialogue", "MED");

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

		ImGui::Separator();
		ImGui::Checkbox("Auto Choose option", &Options.AutoDialogueChoice);
		ImGui::SameLine();
		ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.42f, 1.0f), "[HIGH]");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("HIGH risk: automatically selects dialogue choices, which can permanently change quest outcomes or skip content. Verify the selected position/keyword before enabling.");
		}

		if (Options.AutoDialogueChoice)
		{
			ImGui::Indent();
			ImGui::InputInt("Choice position (0-based)", &Options.AutoDialogueChoiceIndex, 1, 1);

			if (Options.AutoDialogueChoiceIndex < 0)
			{
				Options.AutoDialogueChoiceIndex = 0;
			}
			else if (Options.AutoDialogueChoiceIndex > 15)
			{
				Options.AutoDialogueChoiceIndex = 15;
			}

			ImGui::InputTextWithHint("##AutoChoiceKeyword", "Keyword match (overrides position)", Options.AutoDialogueChoiceKeyword, sizeof(Options.AutoDialogueChoiceKeyword));
			ImGui::TextDisabled("Falls back to the game's default option if nothing matches.");
			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();

		ImGui::BeginRiskyPanel("Auto Skip Dialogue / Performance", "HIGH");

		ImGui::Checkbox("Enable", &Options.AutoSkipPerformance);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Automatically requests a skip while a story dialogue/performance is active, then fires the game's Force_Story_End event. Only acts when the game's own skip rule allows it (Always, or AfterSeen once the segment has been seen); Never/unseen segments are left alone. Pauses on choice prompts; does not handle battles or video cutscenes. Experimental: avoid story segments you have not seen and disable it if a segment misbehaves.");
		}

		ImGui::TextDisabled("Polls every 1.5 s; up to 4 attempts per dialogue/performance.");
		ImGui::EndGroupPanel();

		ImGui::BeginRiskyPanel("Remove Skip Confirmation", "MED");

		ImGui::Checkbox("Enable", &Options.RemoveSkipDialogueConfirm);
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
		UpdateAutoSkip();
		UpdateAutoChoice();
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
