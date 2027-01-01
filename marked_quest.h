#pragma once
#include <windows.h>

namespace RPG::GameCore { class GameEntity; }

namespace MarkedQuest
{
	void Menu();
	void BeforeFrame();
	void OnFrame();
	void Update();
	bool Setup();
	bool GetTrackedTargetEntity(RPG::GameCore::GameEntity** OutEntity);
}
