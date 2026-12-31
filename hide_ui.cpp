#include "pch.h"

#include "hide_ui.h"

namespace HideUi
{
	static float LastUpdateTime = 0.0f;

	static void Apply()
	{
		float CurrentTime = UnityEngine::Time::get_unscaledTime();

		if (CurrentTime - LastUpdateTime >= 0.1f)
		{
			UnityEngine::Camera** Camera = RPG::Client::GlobalVars::StaticGet_s_UICamera();

			if (Camera && *Camera)
			{
				(*Camera)->set_enabled(!Options.HideUi || !Input::GetKeyStateValue(Options.HideUiKey, Options.HideUiKeyHeld));
			}

			LastUpdateTime = CurrentTime;
		}
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Hide UI");

		ImGui::Checkbox("Enable", &Options.HideUi);
		ImGui::SameLine();
		ImGui::Hotkey("##HideUiHotkey", &Options.HideUiKey, &Options.HideUiKeyHeld);

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void Update()
	{
		Apply();
	}

	bool Setup()
	{
		return TRUE;
	}
}
