#pragma once
#include <windows.h>

#define PIPSI_VERSION "1.3.1"

struct OPTIONS
{
	unsigned char MenuKey = VK_INSERT;
	unsigned char PanicKey = VK_F12;
	bool MenuCustomScale = FALSE;
	float MenuCustomScaleValue = 1.0f;

	bool FpsIndicator = TRUE;
	bool FpsGraph = TRUE;

	bool FovChanger = FALSE;
	unsigned char FovChangerKey = 0;
	bool FovChangerKeyHeld = FALSE;
	float FovChangerValue = 90.0f;

	bool HideUi = FALSE;
	unsigned char HideUiKey = 0;
	bool HideUiKeyHeld = FALSE;
	bool HideHud = FALSE;

	bool Esp = FALSE;
	unsigned char EspKey = 0;
	bool EspKeyHeld = FALSE;
	bool EspChests = TRUE;
	bool EspCollectibles = TRUE;
	bool EspPuzzles = TRUE;
	bool EspNpcs = FALSE;
	bool EspMonsters = FALSE;
	bool EspQuestTarget = TRUE;
	bool EspTracker = TRUE;
	bool EspLines = TRUE;
	float EspMaxDistance = 120.0f;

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
	bool CombatStats = FALSE;
	unsigned char CombatStatsKey = 0;
	bool CombatStatsKeyHeld = FALSE;

	bool DamageMultiplier = FALSE;
	unsigned char DamageMultiplierKey = 0;
	bool DamageMultiplierKeyHeld = FALSE;
	float DamageMultiplierValue = 2.0f;

	bool BattleSpeedChanger = FALSE;
	unsigned char BattleSpeedChangerKey = 0;
	bool BattleSpeedChangerKeyHeld = FALSE;
	float BattleSpeedChangerValue = 5.0f;

	bool SkipCutscene = FALSE;
	bool SkipCutsceneAuto = FALSE;

	bool PhoneSkipChatDelay = TRUE;
	bool PhoneAutoReply = FALSE;
	float PhoneReplyDelay = 0.15f;

	bool AutoLoot = FALSE;
	unsigned char AutoLootKey = 0;
	bool AutoLootKeyHeld = FALSE;
	float AutoLootDelay = 1.0f;
	bool AutoLootChests = TRUE;
	bool AutoLootOtherCollectibles = FALSE;
	float AutoLootRange = 30.0f;
	bool AutoLootContinuous = FALSE;
	bool AutoLootReturnToStart = TRUE;
	bool AutoLootOnFoot = FALSE;
	float AutoLootOnFootRange = 6.0f;

	bool AutoInteract = FALSE;
	unsigned char AutoInteractKey = 0;
	bool AutoInteractKeyHeld = FALSE;
	float AutoInteractRange = 3.0f;
	float AutoInteractDelay = 0.7f;
	bool AutoInteractIgnoreLoot = TRUE;

	// Auto Dialogue
	bool AutoDialogue = FALSE;
	unsigned char AutoDialogueKey = 0;
	bool AutoDialogueKeyHeld = FALSE;
	float AutoDialogueDelay = 0.7f;
	bool AutoDialogueChoice = FALSE;
	int AutoDialogueChoiceIndex = 0;
	char AutoDialogueChoiceKeyword[48] = {};
	bool AutoSkipPerformance = FALSE;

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
	bool AutoBattleAutoUltimate = FALSE;
	bool AutoBattleInsertUltraAdvance = FALSE;

	// Vacuum Monster
	bool VacuumMonster = FALSE;
	unsigned char VacuumMonsterKey = 0;
	bool VacuumMonsterKeyHeld = FALSE;
	float VacuumMonsterRadius = 25.0f;

	// Auto Puzzle
	bool AutoPuzzle = FALSE;
	unsigned char AutoPuzzleKey = 0;
	bool AutoPuzzleKeyHeld = FALSE;
	bool AutoPuzzleCable = TRUE;
	bool AutoPuzzleOptical = TRUE;
	bool AutoPuzzleRubik = TRUE;
	bool AutoPuzzleRotatePillar = TRUE;
	bool AutoPuzzleInsertion = TRUE;
	bool AutoPuzzleJigsaw = TRUE;
	bool AutoPuzzleOracle = TRUE;
	bool AutoPuzzleSuppressLocks = TRUE;

	// Config schema version. Bumped when the saved option layout/defaults
	// change; older config.cfg files are discarded and recreated with
	// defaults instead of restoring stale menu/toggle state.
	unsigned int ConfigVersion = 5;
};

extern OPTIONS Options;

void PipsiEnableLogging();
void PipsiLog(const char* Format, ...);
