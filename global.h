#pragma once
#include <windows.h>

struct OPTIONS
{
	unsigned char MenuKey = VK_INSERT;
	bool MenuCustomScale = FALSE;
	float MenuCustomScaleValue = 1.0f;

	bool FpsIndicator = TRUE;

	bool FovChanger = FALSE;
	unsigned char FovChangerKey = 0;
	bool FovChangerKeyHeld = FALSE;
	float FovChangerValue = 90.0f;

	bool HideUi = FALSE;
	unsigned char HideUiKey = 0;
	bool HideUiKeyHeld = FALSE;

	bool FpsUnlocker = FALSE;
	int FpsUnlockerValue = 120;

	bool DumbEnemies = FALSE;

	bool GlobalSpeedChanger = FALSE;
	unsigned char GlobalSpeedChangerKey = 0;
	bool GlobalSpeedChangerKeyHeld = FALSE;
	float GlobalSpeedChangerValue = 2.0f;

	bool Noclip = FALSE;
	unsigned char NoclipKey = 0;
	bool NoclipKeyHeld = FALSE;
	float NoclipSpeed = 15.0f;
	bool NoclipUseCameraDirection = FALSE;

	bool FreeCamera = FALSE;
	unsigned char FreeCameraKey = 0;
	bool FreeCameraKeyHeld = FALSE;
	float FreeCameraSpeed = 15.0f;
	float FreeCameraMouseSensitivity = 1.0f;
	unsigned char FreeCameraForwardKey = 'W';
	unsigned char FreeCameraBackwardKey = 'S';
	unsigned char FreeCameraLeftKey = 'A';
	unsigned char FreeCameraRightKey = 'D';
	unsigned char FreeCameraUpKey = VK_SPACE;
	unsigned char FreeCameraDownKey = VK_CONTROL;
	unsigned char FreeCameraBoostKey = VK_SHIFT;

	bool Peeking = FALSE;

	bool CritIndicator = FALSE;

	bool BattleSpeedChanger = FALSE;
	unsigned char BattleSpeedChangerKey = 0;
	bool BattleSpeedChangerKeyHeld = FALSE;
	float BattleSpeedChangerValue = 5.0f;

	bool SkipCutscene = FALSE;
	bool SkipCutsceneAuto = FALSE;

	bool PhoneSkipChatDelay = FALSE;
	bool PhoneAutoReply = FALSE;

	bool AutoLoot = FALSE;
	float AutoLootDelay = 1.0f;
	bool AutoLootChests = TRUE;
	bool AutoLootOtherCollectibles = FALSE;
	float AutoLootRange = 30.0f;

	// Auto Dialogue
	bool AutoDialogue = FALSE;
	unsigned char AutoDialogueKey = 0;
	bool AutoDialogueKeyHeld = FALSE;
	float AutoDialogueDelay = 0.7f;

	// Remove skip dialogue confirmation
	bool RemoveSkipDialogueConfirm = FALSE;

	// Teleport to marked quest
	bool TeleportToQuest = FALSE;
	unsigned char TeleportToQuestKey = 0;
	bool TeleportToQuestKeyHeld = FALSE;

	// Infinite Technique
	bool InfiniteTechnique = FALSE;

	// Unlock Auto Battle
	bool UnlockAutoBattle = FALSE;

	// Vacuum Monster
	bool VacuumMonster = FALSE;
	unsigned char VacuumMonsterKey = 0;
	bool VacuumMonsterKeyHeld = FALSE;
	float VacuumMonsterRadius = 25.0f;

	// Auto Puzzle
	bool AutoPuzzle = FALSE;
	unsigned char AutoPuzzleKey = 0;
	bool AutoPuzzleKeyHeld = FALSE;

	// Config schema version. Bumped when the saved option layout/defaults
	// change; older config.cfg files are discarded and recreated with
	// defaults instead of restoring stale menu/toggle state.
	unsigned int ConfigVersion = 2;
};

extern OPTIONS Options;

void PipsiEnableLogging();
void PipsiLog(const char* Format, ...);
