#include "pch.h"

#include "global_speed_changer.h"

#include <atomic>

namespace GlobalSpeedChanger
{
	static HOOK set_timeScaleHook = {};
	static std::atomic<float> LastGameTimeScale = 1.0f;
	static std::atomic<bool> AppliedByUs = false;
	static thread_local bool InternalTimeScaleChange = false;

	static bool IsBattlePhase(RPG::Client::GamePhaseType Phase)
	{
		switch (Phase)
		{
		case RPG::Client::GamePhaseType::BattleLineup:
		case RPG::Client::GamePhaseType::BattleLineupV2:
		case RPG::Client::GamePhaseType::QABattleLineup:
		case RPG::Client::GamePhaseType::Battle:
		case RPG::Client::GamePhaseType::BattleNew:
		case RPG::Client::GamePhaseType::Replay:
			return true;
		default:
			return false;
		}
	}

	static bool ShouldApply()
	{
		if (!Options.GlobalSpeedChanger || !Input::GetKeyStateValue(Options.GlobalSpeedChangerKey, Options.GlobalSpeedChangerKeyHeld))
		{
			return false;
		}

		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (!GamePhaseManager || !*GamePhaseManager)
		{
			return false;
		}

		return !IsBattlePhase((*GamePhaseManager)->get_CurrentGamePhaseType());
	}

	static float GetDesiredSpeed()
	{
		float Speed = Options.GlobalSpeedChangerValue;

		if (Speed < 0.1f)
		{
			Speed = 0.1f;
		}
		else if (Speed > 50.0f)
		{
			Speed = 50.0f;
		}

		return Speed;
	}

	static void SetTimeScaleInternal(float Value)
	{
		InternalTimeScaleChange = true;
		UnityEngine::Time::set_timeScale(Value);
		InternalTimeScaleChange = false;
	}

	static System::Void set_timeScaleDetour(System::Single value)
	{
		if (!InternalTimeScaleChange)
		{
			LastGameTimeScale.store(value);

			if (ShouldApply())
			{
				value = GetDesiredSpeed();
				AppliedByUs.store(true);
			}
			else
			{
				AppliedByUs.store(false);
			}
		}

		CALL_ORIGINAL(set_timeScaleHook, set_timeScaleDetour, value);
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Global Speed Changer");

		ImGui::Checkbox("Enable", &Options.GlobalSpeedChanger);
		ImGui::SameLine();
		ImGui::Hotkey("##GlobalSpeedChangerHotkey", &Options.GlobalSpeedChangerKey, &Options.GlobalSpeedChangerKeyHeld);

		if (Options.GlobalSpeedChanger)
		{
			ImGui::Indent();

			ImGui::SliderFloat("Speed", &Options.GlobalSpeedChangerValue, 0.1f, 50.0f, "%.1f");
			ImGui::TextDisabled("Applies outside battle. Use Battle Speed Changer in combat.");

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void Update()
	{
		// Applying here keeps the feature working even if the game's OnUpdate
		// hook target is unavailable. The set_timeScale detour additionally
		// prevents the game from overwriting our value during normal updates.
		if (ShouldApply())
		{
			float Speed = GetDesiredSpeed();
			float Current = UnityEngine::Time::get_timeScale();
			float Difference = Current - Speed;

			if (Difference < 0.0f)
			{
				Difference = -Difference;
			}

			if (Difference > 0.001f)
			{
				SetTimeScaleInternal(Speed);
			}

			AppliedByUs.store(true);
		}
		else if (AppliedByUs.load())
		{
			SetTimeScaleInternal(LastGameTimeScale.load());
			AppliedByUs.store(false);
		}
	}

	bool Setup()
	{
		if (!IsHookActive(&set_timeScaleHook) && !CreateHook(&set_timeScaleHook, (PBYTE)hIl2Cpp + UNITYENGINE_TIME_SET_TIMESCALE_OFFSET, set_timeScaleDetour, TRUE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
