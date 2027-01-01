#pragma once
#include <windows.h>

namespace Cheat
{
	void MenuHome();
	void MenuAdventure();
	void MenuBattle();
	void MenuMovement();
	void MenuVisuals();
	void MenuMisc();
	void MenuAll();
	void SetMenuSearch(const char* Search);
	bool MenuMatchesSearch(const char* Keywords);
	int CountActiveFeatures();
	int CountActiveFeaturesInTab(int Tab);
	void PanicDisableAll();

	void BeforeFrame();
	void OnFrame();

	bool EnsureInitialized();
	bool Setup();
}
