#include "pch.h"

#include "skin_unlocker.h"

#include "unitysdk/RPG/Client/AvatarSkinHelper.h"

namespace SkinUnlocker
{
	static HOOK CheckSkinIsOwnedHook = {};

	static bool IsActive()
	{
		return Options.SkinUnlocker && Input::GetKeyStateValue(Options.SkinUnlockerKey, Options.SkinUnlockerKeyHeld);
	}

	static System::Boolean CheckSkinIsOwnedDetour(System::UInt32 SkinID)
	{
		if (IsActive())
		{
			return TRUE;
		}

		return CALL_ORIGINAL(CheckSkinIsOwnedHook, CheckSkinIsOwnedDetour, SkinID);
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Skin Unlocker (local UI)");

		ImGui::Checkbox("Enable", &Options.SkinUnlocker);
		ImGui::SameLine();
		ImGui::Hotkey("##SkinUnlockerHotkey", &Options.SkinUnlockerKey, &Options.SkinUnlockerKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Marks skin entries as owned in the local skin list/preview (visual only). It does not equip skins in-world and does not change server data; other players will not see it.");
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
		if (!IsHookActive(&CheckSkinIsOwnedHook) && !CreateHook(&CheckSkinIsOwnedHook, (PBYTE)hIl2Cpp + RPG_CLIENT_AVATARSKINHELPER_CHECKSKINISOWNED_OFFSET, CheckSkinIsOwnedDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
