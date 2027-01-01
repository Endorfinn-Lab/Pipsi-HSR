#include "pch.h"

#include "global_speed_changer.h"

#include <atomic>
#include <cmath>

#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/UIManager.h"
#include "unitysdk/RPG/GameCore/AdventureCharacterController.h"
#include "unitysdk/RPG/GameCore/AdventureStatic.h"

namespace GlobalSpeedChanger
{
	static HOOK set_timeScaleHook = {};
	static HOOK get_ReferenceSpeedHook = {};
	static HOOK uiManagerTickHook = {};
	static std::atomic<float> LastGameTimeScale = 1.0f;
	static std::atomic<bool> AppliedByUs = false;
	static thread_local bool InternalTimeScaleChange = false;
	static RPG::GameCore::AdventureCharacterController* CachedLocalController = NULL;
	static float CachedWalkMultiplier = 1.0f;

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

	static float ClampSpeed(float Speed)
	{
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

	static float GetWalkSpeed()
	{
		return ClampSpeed(Options.GlobalSpeedWalkValue);
	}

	static float GetWorldSpeed()
	{
		return ClampSpeed(Options.GlobalSpeedChangerValue);
	}

	static float GetUiSpeed()
	{
		return ClampSpeed(Options.GlobalSpeedUiValue);
	}

	static bool ShouldApply()
	{
		if (!Options.GlobalSpeedChanger || !Input::GetKeyStateValue(Options.GlobalSpeedChangerKey, Options.GlobalSpeedChangerKeyHeld))
		{
			return false;
		}

		// No pausing: keep running through dialogue, UI/fullscreen/pause overlays
		// and while the window is unfocused. Only combat is left to Battle Speed
		// Changer so the two speed controls do not stack.
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (!GamePhaseManager || !*GamePhaseManager)
		{
			return false;
		}

		return !IsBattlePhase((*GamePhaseManager)->get_CurrentGamePhaseType());
	}

	bool IsSimulationSpeedActive()
	{
		return ShouldApply();
	}

	float GetSimulationSpeedValue()
	{
		return GetWorldSpeed();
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
				value = GetWorldSpeed();
				AppliedByUs.store(true);
			}
			else
			{
				AppliedByUs.store(false);
			}
		}

		CALL_ORIGINAL(set_timeScaleHook, set_timeScaleDetour, value);
	}

	static System::Single get_ReferenceSpeedDetour(RPG::GameCore::AdventureCharacterController* _this)
	{
		float Value = CALL_ORIGINAL(get_ReferenceSpeedHook, get_ReferenceSpeedDetour, _this);

		if (_this && _this == CachedLocalController && CachedWalkMultiplier > 0.0f)
		{
			Value *= CachedWalkMultiplier;
		}

		return Value;
	}

	static System::Void uiManagerTickDetour(RPG::Client::UIManager* _this, System::Single a1)
	{
		if (ShouldApply())
		{
			// HSR's tick-driven UI (menu controllers, UI state machines, UI3D)
			// runs from UIManager.Tick, whose delta is based on real time rather
			// than Time.timeScale. Scale only this UI tick and cap it so high
			// speeds cannot feed huge deltas into UI state machines.
			const float MaxUiDelta = 0.1f;
			a1 *= GetUiSpeed();

			if (a1 > MaxUiDelta)
			{
				a1 = MaxUiDelta;
			}
		}

		CALL_ORIGINAL(uiManagerTickHook, uiManagerTickDetour, _this, a1);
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

			ImGui::SliderFloat("Walk Speed", &Options.GlobalSpeedWalkValue, 0.1f, 50.0f, "%.1f");
			ImGui::SliderFloat("World Speed", &Options.GlobalSpeedChangerValue, 0.1f, 50.0f, "%.1f");
			ImGui::SliderFloat("UI Speed", &Options.GlobalSpeedUiValue, 0.1f, 50.0f, "%.1f");
			ImGui::TextDisabled("Walk = local player movement; World = simulation + Time.timeScale;");
			ImGui::TextDisabled("UI = UIManager tick. Time.deltaTime-driven UI follows World speed.");
			ImGui::TextDisabled("Keeps running in dialogues and menus; use Battle Speed Changer in combat.");
			ImGui::TextDisabled("Presets:");
			ImGui::SameLine();

			const float Presets[] = { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f };

			for (int i = 0; i < IM_ARRAYSIZE(Presets); ++i)
			{
				ImGui::PushID(i);

				char Label[16];
				snprintf(Label, sizeof(Label), "%.0fx", Presets[i]);

				if (ImGui::SmallButton(Label))
				{
					Options.GlobalSpeedWalkValue = Presets[i];
					Options.GlobalSpeedChangerValue = Presets[i];
					Options.GlobalSpeedUiValue = Presets[i];
				}

				ImGui::PopID();

				if (i + 1 < IM_ARRAYSIZE(Presets))
				{
					ImGui::SameLine();
				}
			}

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void Update()
	{
		// Time.timeScale covers Time.deltaTime-driven visuals/UI; the
		// GlobalVars::get_s_SimulationSpeed hook (see BattleSpeedChanger) covers
		// the adventure simulation; UIManager.Tick covers HSR's tick-driven UI.
		if (ShouldApply())
		{
			float Speed = GetWorldSpeed();
			RPG::GameCore::GameEntity* Player = RPG::GameCore::AdventureStatic::GetLocalPlayer();
			CachedLocalController = Player
				? GetComponent<RPG::GameCore::AdventureCharacterController>(Player, RPG::GameCore::AdventureCharacterController_TypeDefinitionIndex, "RPG.GameCore", "AdventureCharacterController")
				: NULL;
			CachedWalkMultiplier = CachedLocalController ? GetWalkSpeed() : 1.0f;
			float Current = UnityEngine::Time::get_timeScale();

			if (std::fabs(Current - Speed) > 0.001f)
			{
				SetTimeScaleInternal(Speed);
			}

			AppliedByUs.store(true);
		}
		else if (AppliedByUs.load())
		{
			SetTimeScaleInternal(LastGameTimeScale.load());
			AppliedByUs.store(false);
			CachedLocalController = NULL;
			CachedWalkMultiplier = 1.0f;
		}
		else
		{
			CachedLocalController = NULL;
			CachedWalkMultiplier = 1.0f;
		}
	}

	bool Setup()
	{
		if (!IsHookActive(&set_timeScaleHook) && !CreateHook(&set_timeScaleHook, (PBYTE)hIl2Cpp + UNITYENGINE_TIME_SET_TIMESCALE_OFFSET, set_timeScaleDetour, TRUE))
		{
			return FALSE;
		}

		if (!IsHookActive(&uiManagerTickHook) && !CreateHook(&uiManagerTickHook, (PBYTE)hIl2Cpp + RPG_CLIENT_UIMANAGER_TICK_OFFSET, uiManagerTickDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&get_ReferenceSpeedHook) && !CreateHook(&get_ReferenceSpeedHook, (PBYTE)hIl2Cpp + RPG_GAMECORE_ADVENTURECHARACTERCONTROLLER_GET_REFERENCESPEED_OFFSET, get_ReferenceSpeedDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
