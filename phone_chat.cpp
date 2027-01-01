#include "pch.h"

#include "phone_chat.h"

#include "unitysdk/RPG/Client/MessageModule.h"
#include "unitysdk/RPG/Client/MessageSectionData.h"
#include "unitysdk/RPG/Client/MessageUtils.h"

namespace PhoneChat
{
	static HOOK GetWritingTimeHook = {};
	static HOOK GetWritingTimeBlockHook = {};
	static HOOK GetWaitingItemIDsHook = {};

	static System::Single GetWritingTimeDetour(RPG::Client::MessageItemData* a1)
	{
		if (Options.PhoneSkipChatDelay)
		{
			return 0.0f;
		}

		return CALL_ORIGINAL(GetWritingTimeHook, GetWritingTimeDetour, a1);
	}

	static System::Single GetWritingTimeBlockDetour(RPG::Client::MessageContentBlock* a1)
	{
		if (Options.PhoneSkipChatDelay)
		{
			return 0.0f;
		}

		return CALL_ORIGINAL(GetWritingTimeBlockHook, GetWritingTimeBlockDetour, a1);
	}

	static System::UInt32 LastReplyItemID = 0;
	static DWORD LastReplyTick = 0;

	static Il2CppArray<System::UInt32>* GetWaitingItemIDsDetour(RPG::Client::MessageSectionData* _this)
	{
		Il2CppArray<System::UInt32>* Result = CALL_ORIGINAL(GetWaitingItemIDsHook, GetWaitingItemIDsDetour, _this);

		if (!Options.PhoneAutoReply || !Result || Result->max_length == 0)
		{
			LastReplyItemID = 0;
			LastReplyTick = 0;

			return Result;
		}

		System::UInt32 ItemID = Result->vector[0];
		DWORD Now = GetTickCount();

		float Delay = Options.PhoneReplyDelay;

		if (Delay < 0.05f)
		{
			Delay = 0.05f;
		}
		else if (Delay > 3.0f)
		{
			Delay = 3.0f;
		}

		const DWORD CooldownMs = (DWORD)(Delay * 1000.0f);

		// Avoid submitting the same reply repeatedly while the previous choice is still being confirmed.
		if (ItemID != 0 && (ItemID != LastReplyItemID || Now - LastReplyTick >= CooldownMs))
		{
			RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

			if (ModuleManager && *ModuleManager && (*ModuleManager)->MessageModule)
			{
				LastReplyItemID = ItemID;
				LastReplyTick = Now;

				(*ModuleManager)->MessageModule->FinishItemByChoice(ItemID);
			}
		}

		return Result;
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Phone Chat", "MED");

		ImGui::Checkbox("Skip Chat Delay", &Options.PhoneSkipChatDelay);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Removes the typing delay for phone messages.");
		}

		ImGui::Checkbox("Auto Reply", &Options.PhoneAutoReply);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Automatically selects the first available reply option in phone messages.");
		}

		if (Options.PhoneAutoReply)
		{
			ImGui::Indent();
			ImGui::SliderFloat("Auto-reply delay", &Options.PhoneReplyDelay, 0.05f, 3.0f, "%.2f s");
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Time before retrying the same auto reply. Lower is faster; increase it if replies are sent twice or before the message is ready.");
			}

			ImGui::Unindent();
		}

		ImGui::TextDisabled("Skip Chat Delay forces phone typing/wait time to 0.");

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
	}

	bool Setup()
	{
		if (!IsHookActive(&GetWritingTimeHook) && !CreateHook(&GetWritingTimeHook, (PBYTE)hIl2Cpp + RPG_CLIENT_MESSAGEUTILS_GETWRITINGTIME_OFFSET, GetWritingTimeDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&GetWritingTimeBlockHook) && !CreateHook(&GetWritingTimeBlockHook, (PBYTE)hIl2Cpp + RPG_CLIENT_MESSAGEUTILS_GETWRITINGTIME_1_OFFSET, GetWritingTimeBlockDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&GetWaitingItemIDsHook) && !CreateHook(&GetWaitingItemIDsHook, (PBYTE)hIl2Cpp + RPG_CLIENT_MESSAGESECTIONDATA_GET_WAITINGITEMIDS_OFFSET, GetWaitingItemIDsDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
