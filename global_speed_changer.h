#pragma once
#include <windows.h>

namespace GlobalSpeedChanger
{
	void Menu();
	void BeforeFrame();
	void Update();
	bool Setup();

	// Used by BattleSpeedChanger's GlobalVars::get_s_SimulationSpeed detour so
	// World Speed also drives the adventure/world simulation and Time.timeScale,
	// while Walk Speed drives the local player's reference speed separately and
	// UI Speed drives the UIManager.Tick hook.
	bool IsSimulationSpeedActive();
	float GetSimulationSpeedValue();
}
