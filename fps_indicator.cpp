#include "pch.h"
#include "fps_indicator.h"

namespace FpsIndicator
{
	static double LastSampleTime = 0.0;
	static int FramesSinceSample = 0;
	static float MeasuredFps = 0.0f;

	void Menu()
	{
		ImGui::BeginGroupPanel("FPS Indicator");

		ImGui::Checkbox("Enable", &Options.FpsIndicator);

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
		if (!Options.FpsIndicator)
		{
			return;
		}

		double Now = ImGui::GetTime();
		FramesSinceSample++;

		if (LastSampleTime == 0.0)
		{
			LastSampleTime = Now;
		}
		else if (Now - LastSampleTime >= 0.25)
		{
			MeasuredFps = (float)(FramesSinceSample / (Now - LastSampleTime));
			FramesSinceSample = 0;
			LastSampleTime = Now;
		}

		ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_FirstUseEver);

		if (ImGui::Begin("FPS Indicator", NULL, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus))
		{
			ImGui::Text("FPS: %.0f", MeasuredFps);
		}

		ImGui::End();
	}

	bool Setup()
	{
		return TRUE;
	}
}
