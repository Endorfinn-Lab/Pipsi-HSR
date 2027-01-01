#include "pch.h"

#include "fps_unlocker.h"

namespace FpsUnlocker
{
	static float LastUpdateTime = 0.0f;

	static void Apply()
	{
		float CurrentTime = UnityEngine::Time::get_unscaledTime();

		if (CurrentTime - LastUpdateTime >= 0.1f)
		{
			if (Options.FpsUnlocker)
			{
				UnityEngine::Application::set_targetFrameRate(Options.FpsUnlockerValue);
			}

			LastUpdateTime = CurrentTime;
		}
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("FPS Unlocker", "LOW");

		ImGui::Checkbox("Enable", &Options.FpsUnlocker);

		if (Options.FpsUnlocker)
		{
			ImGui::Indent();

			ImGui::SliderInt("FPS Limit", &Options.FpsUnlockerValue, 1, 1000);

			ImGui::Unindent();
		}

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
