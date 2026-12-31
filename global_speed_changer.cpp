#include "pch.h"

#include "global_speed_changer.h"

#include <atomic>
#include <cmath>

#include "unitysdk/RPG/Client/DialogueManager.h"
#include "unitysdk/RPG/Client/GamePhaseManager.h"
#include "unitysdk/RPG/Client/GlobalVars.h"
#include "unitysdk/RPG/Client/LockSource.h"
#include "unitysdk/RPG/Client/ModuleManager.h"
#include "unitysdk/RPG/Client/TalkModule.h"

namespace GlobalSpeedChanger
{
	static HOOK set_timeScaleHook = {};
	static std::atomic<float> LastGameTimeScale = 1.0f;
	static std::atomic<bool> AppliedByUs = false;
	static thread_local bool InternalTimeScaleChange = false;

	static bool IsAdventurePhase()
	{
		RPG::Client::GamePhaseManager** GamePhaseManager = RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();
		return GamePhaseManager && *GamePhaseManager &&
			(*GamePhaseManager)->get_CurrentGamePhaseType() == RPG::Client::GamePhaseType::Adventure;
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

	static bool IsDialogueOrPerformanceOpen()
	{
		RPG::Client::DialogueManager** DialogueManager = RPG::Client::GlobalVars::StaticGet_s_DialogueManager();

		if (DialogueManager && *DialogueManager &&
			((*DialogueManager)->get_IsInDialog() || (*DialogueManager)->get_IsInPerformance()))
		{
			return true;
		}

		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (ModuleManager && *ModuleManager && (*ModuleManager)->TalkModule)
		{
			return (*ModuleManager)->TalkModule->get_IsWaitingChoice();
		}

		return false;
	}

	static bool IsPlayerControlLocked()
	{
		RPG::Client::ModuleManager** ModuleManager = RPG::Client::GlobalVars::StaticGet_s_ModuleManager();

		if (!ModuleManager || !*ModuleManager || !(*ModuleManager)->GamePlayLockModule)
		{
			return false;
		}

		RPG::Client::GamePlayLockModule* GamePlayLockModule = (*ModuleManager)->GamePlayLockModule;

		return GamePlayLockModule->IsLockBy(RPG::Client::LockSource::TaskLockPlayerControl) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::TaskLockAll) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UI) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::UIWithoutSound) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PauseGame) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::PropInteract) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::FullScreenLock) ||
			GamePlayLockModule->IsLockBy(RPG::Client::LockSource::Teleport);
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

	static bool ShouldApply()
	{
		if (!Options.GlobalSpeedChanger || !Input::GetKeyStateValue(Options.GlobalSpeedChangerKey, Options.GlobalSpeedChangerKeyHeld))
		{
			return false;
		}

		// Adventure only. Combat is handled by Battle Speed Changer; other
		// phases (login, loading, cutscene players) keep their own clocks.
		if (!IsAdventurePhase() || !IsGameForeground() || IsDialogueOrPerformanceOpen() || IsPlayerControlLocked())
		{
			return false;
		}

		return true;
	}

	bool IsSimulationSpeedActive()
	{
		return ShouldApply();
	}

	float GetSimulationSpeedValue()
	{
		return GetDesiredSpeed();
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
			ImGui::TextDisabled("Adventure only: speeds walking, world simulation and Unity-scaled UI/animations.");
			ImGui::TextDisabled("Real-time HUD and the overlay stay at normal speed. Use Battle Speed Changer in combat.");

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void Update()
	{
		// Time.timeScale keeps Unity-scaled visuals and UI responsive while
		// the adventure simulation speed is applied through the existing
		// GlobalVars::get_s_SimulationSpeed hook (see BattleSpeedChanger),
		// which is the actual lever for overworld walking/movement speed.
		if (ShouldApply())
		{
			float Speed = GetDesiredSpeed();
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
