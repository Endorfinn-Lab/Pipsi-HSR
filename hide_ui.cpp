#include "pch.h"

#include "hide_ui.h"

#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/UIController.h"
#include "unitysdk/RPG/Client/UIManager.h"

namespace HideUi
{
	static float LastUpdateTime = 0.0f;
	static RPG::Client::UIController* HiddenPage = NULL;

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

			RPG::Client::UIManager** UIManager = RPG::Client::GlobalVars::StaticGet_s_UIManager();
			RPG::Client::UIController* Page = NULL;

			if (Options.HideHud && UIManager && *UIManager)
			{
				System::String* PageName = (*UIManager)->_GetFirstMazeMainPageName();

				if (PageName)
				{
					Page = (*UIManager)->GetPageByName(PageName);
				}
			}

			if (HiddenPage && HiddenPage != Page)
			{
				HiddenPage->SetViewAlpha(1.0f);
				HiddenPage = NULL;
			}

			if (Page)
			{
				Page->SetViewAlpha(0.0f);
				HiddenPage = Page;
			}

			LastUpdateTime = CurrentTime;
		}
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Hide UI", "LOW");

		ImGui::Checkbox("Enable", &Options.HideUi);
		ImGui::SameLine();
		ImGui::Hotkey("##HideUiHotkey", &Options.HideUiKey, &Options.HideUiKeyHeld);

		ImGui::Checkbox("Hide HUD (main page only)", &Options.HideHud);
		ImGui::TextDisabled("Hides the main HUD page while keeping the world visible.");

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
