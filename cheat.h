#pragma once
#include <windows.h>

namespace Cheat
{
	void MenuAdventure();
	void MenuBattle();
	void MenuVisuals();
	void MenuMisc();
	void SetMenuSearch(const char* Search);
	bool MenuMatchesSearch(const char* Keywords);

	void BeforeFrame();
	void OnFrame();

	bool EnsureInitialized();
	bool Setup();
}
