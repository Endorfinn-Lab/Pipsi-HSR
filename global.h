#pragma once
#include <windows.h>

struct OPTIONS
{
	unsigned char MenuKey = VK_INSERT;
	bool MenuCustomScale = TRUE;
	float MenuCustomScaleValue = 1.5f;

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
	unsigned char DumbEnemiesKey = 0;
	bool DumbEnemiesKeyHeld = FALSE;

	bool GlobalSpeedChanger = FALSE;
	unsigned char GlobalSpeedChangerKey = 0;
	bool GlobalSpeedChangerKeyHeld = FALSE;
	float GlobalSpeedChangerValue = 2.0f;

	bool Noclip = FALSE;
	unsigned char NoclipKey = VK_F8;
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

	// Legacy Auto Quest fields. The feature was removed; these remain only so
	// existing config.cfg files keep their byte layout for the options below.
	bool AutoQuest = FALSE;
	float AutoQuestDelay = 1.0f;
	bool AutoQuestAutoTalk = TRUE;

	// Auto Dialogue
	bool AutoDialogue = FALSE;
	unsigned char AutoDialogueKey = 0;
	bool AutoDialogueKeyHeld = FALSE;
	float AutoDialogueDelay = 0.7f;

	// Remove skip dialogue confirmation
	bool RemoveSkipDialogueConfirm = FALSE;
	unsigned char RemoveSkipDialogueConfirmKey = 0;
	bool RemoveSkipDialogueConfirmKeyHeld = FALSE;

	// Teleport to marked quest
	bool TeleportToQuest = FALSE;
	unsigned char TeleportToQuestKey = 0;
	bool TeleportToQuestKeyHeld = FALSE;

	// Infinite Technique
	bool InfiniteTechnique = FALSE;
	unsigned char InfiniteTechniqueKey = 0;
	bool InfiniteTechniqueKeyHeld = FALSE;

	// Unlock Auto Battle
	bool UnlockAutoBattle = FALSE;
	unsigned char UnlockAutoBattleKey = 0;
	bool UnlockAutoBattleKeyHeld = FALSE;

	// Vacuum Monster
	bool VacuumMonster = FALSE;
	unsigned char VacuumMonsterKey = 0;
	bool VacuumMonsterKeyHeld = FALSE;
	float VacuumMonsterRadius = 25.0f;
};

extern OPTIONS Options;

void PipsiEnableLogging();
void PipsiLog(const char* Format, ...);
