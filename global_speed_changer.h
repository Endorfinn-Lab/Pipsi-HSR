#pragma once
#include <windows.h>

namespace GlobalSpeedChanger
{
	void Menu();
	void BeforeFrame();
	void Update();
	bool Setup();

	// Used by BattleSpeedChanger's GlobalVars::get_s_SimulationSpeed detour so
	// Global Speed also drives the adventure/world simulation (walking speed,
	// world animations) in addition to Time.timeScale visuals.
	bool IsSimulationSpeedActive();
	float GetSimulationSpeedValue();
}
