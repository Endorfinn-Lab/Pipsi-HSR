#include "pch.h"
#include "fps_indicator.h"

namespace FpsIndicator
{
	static constexpr int HistorySize = 120;
	static double LastSampleTime = 0.0;
	static int FramesSinceSample = 0;
	static float MeasuredFps = 0.0f;
	static float FpsHistory[HistorySize] = {};
	static int HistoryCount = 0;
	static bool WasEnabled = false;

	static void ResetSamples()
	{
		LastSampleTime = 0.0;
		FramesSinceSample = 0;
		MeasuredFps = 0.0f;
		HistoryCount = 0;

		for (int i = 0; i < HistorySize; ++i)
		{
			FpsHistory[i] = 0.0f;
		}
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("FPS Indicator", "LOW");

		ImGui::Checkbox("Enable", &Options.FpsIndicator);

		if (Options.FpsIndicator)
		{
			ImGui::SameLine();
			ImGui::Checkbox("Show graph", &Options.FpsGraph);
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
		if (!Options.FpsIndicator)
		{
			if (WasEnabled)
			{
				ResetSamples();
				WasEnabled = false;
			}

			return;
		}

		WasEnabled = true;

		double Now = ImGui::GetTime();
		FramesSinceSample++;

		if (LastSampleTime == 0.0)
		{
			LastSampleTime = Now;
		}
		else if (Now - LastSampleTime >= 0.25)
		{
			MeasuredFps = (float)(FramesSinceSample / (Now - LastSampleTime));

			if (HistoryCount < HistorySize)
			{
				FpsHistory[HistoryCount++] = MeasuredFps;
			}
			else
			{
				for (int i = 1; i < HistorySize; ++i)
				{
					FpsHistory[i - 1] = FpsHistory[i];
				}

				FpsHistory[HistorySize - 1] = MeasuredFps;
			}

			FramesSinceSample = 0;
			LastSampleTime = Now;
		}

		ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowBgAlpha(0.75f);

		if (ImGui::Begin("FPS Indicator", NULL, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus))
		{
			float FrameTimeMs = MeasuredFps > 0.01f ? 1000.0f / MeasuredFps : 0.0f;
			ImGui::Text("FPS: %.0f  (%.2f ms)", MeasuredFps, FrameTimeMs);

			if (Options.FpsGraph)
			{
				float GraphMax = 60.0f;

				for (int i = 0; i < HistoryCount; ++i)
				{
					if (FpsHistory[i] > GraphMax)
					{
						GraphMax = FpsHistory[i];
					}
				}

				ImGui::PlotLines("##FpsGraph", FpsHistory, HistoryCount > 0 ? HistoryCount : 1, 0, NULL, 0.0f, GraphMax * 1.1f, ImVec2(220.0f, 42.0f));
			}
		}

		ImGui::End();
	}

	bool Setup()
	{
		return TRUE;
	}
}
