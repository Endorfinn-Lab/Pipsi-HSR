#pragma once
#include <windows.h>

namespace RPG::GameCore { class GameEntity; }

namespace AutoLoot
{
	void Menu();
	void BeforeFrame();
	void Update();
	bool Setup();

	// Shared with ESP/tracker so the classification stays in one place.
	bool IsChestEntityOpenableEntity(RPG::GameCore::GameEntity* Entity);
	bool IsCollectibleEntity(RPG::GameCore::GameEntity* Entity);
	bool IsInteractablePropEntity(RPG::GameCore::GameEntity* Entity);
}
