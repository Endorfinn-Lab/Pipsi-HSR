#pragma once
#include <windows.h>

namespace GlobalSpeedChanger
{
	void Menu();
	void BeforeFrame();
	void Update();
	bool Setup();

	// Used by BattleSpeedChanger's GlobalVars::get_s_SimulationSpeed detour so
	// one global speed multiplier drives walking, world simulation, Time.timeScale
	// and the UIManager.Tick hook together.
	bool IsSimulationSpeedActive();
	float GetSimulationSpeedValue();
}
