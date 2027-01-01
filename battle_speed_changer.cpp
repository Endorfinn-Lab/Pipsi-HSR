#include "pch.h"

#include "battle_speed_changer.h"
#include "global_speed_changer.h"

namespace BattleSpeedChanger
{
	static float LastSpeedUpRatio = 1.0f;
	static int LastTotalSkillPerformTime = 0;
	static int LastRealTimeCounter = 0;

	static HOOK get_s_SimulationSpeedHook = {};

	static bool IsBattlePhase(RPG::Client::GamePhaseType Phase)
	{
		return Phase == RPG::Client::GamePhaseType::Battle;
	}

	static System::Single get_s_SimulationSpeedDetour()
	{
		if (Options.BattleSpeedChanger && Input::GetKeyStateValue(Options.BattleSpeedChangerKey, Options.BattleSpeedChangerKeyHeld))
		{
			RPG::Client::GamePhaseManager* GamePhaseManager = *RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

			if (GamePhaseManager)
			{
				RPG::Client::GamePhaseType GamePhaseType = GamePhaseManager->get_CurrentGamePhaseType();

				if (IsBattlePhase(GamePhaseType))
				{
					RPG::Client::BattleGamePhase* BattleGamePhase = (RPG::Client::BattleGamePhase*)GamePhaseManager->_CurrentPhase;

					if (BattleGamePhase)
					{
						RPG::GameCore::BattleInstance* BattleInstance = BattleGamePhase->_BattleInstance;

						if (BattleInstance)
						{
							RPG::GameCore::GameWorld* GameWorld = BattleInstance->_GameWorld;

							if (GameWorld && !GameWorld->get_IsPause())
							{
								return Options.BattleSpeedChangerValue;
							}
						}
					}
				}

				// BattleNew (real-time/defence mode) uses BattlePhaseNew, not
				// BattleGamePhase, so it has no _BattleInstance. Speed only the
				// global simulation for it and avoid the BattleGamePhase cast.
				if (GamePhaseType == RPG::Client::GamePhaseType::BattleNew)
				{
					return Options.BattleSpeedChangerValue;
				}
			}
		}

		// Global Speed Changer (Adventure tab) shares this hook: the
		// simulation speed drives overworld movement/walking and world
		// simulation, while Time.timeScale covers Unity-scaled visuals/UI.
		if (GlobalSpeedChanger::IsSimulationSpeedActive())
		{
			return GlobalSpeedChanger::GetSimulationSpeedValue();
		}

		return CALL_ORIGINAL(get_s_SimulationSpeedHook, get_s_SimulationSpeedDetour);
	}

	static HOOK TickHook = {};

	static System::Void TickDetour(Class_2_C53551EA56D92DA8* _this, System::Single a1)
	{
		RPG::Client::GamePhaseManager* GamePhaseManager = *RPG::Client::GlobalVars::StaticGet_s_GamePhaseManager();

		if (GamePhaseManager)
		{
			RPG::Client::GamePhaseType GamePhaseType = GamePhaseManager->_CurrentGamePhaseType_k__BackingField;

			if (IsBattlePhase(GamePhaseType))
			{
				RPG::Client::BattleGamePhase* BattleGamePhase = (RPG::Client::BattleGamePhase*)GamePhaseManager->_CurrentPhase;

				if (BattleGamePhase)
				{
					RPG::GameCore::BattleInstance* BattleInstance = BattleGamePhase->_BattleInstance;

					if (BattleInstance)
					{
						RPG::GameCore::TurnBasedGameMode* TurnBasedGameMode = BattleInstance->_TurnBasedGameMode;
						RPG::GameCore::GameWorld* GameWorld = BattleInstance->_GameWorld;

						if (TurnBasedGameMode && GameWorld)
						{
							RPG::GameCore::EntityManager* EntityManager = GameWorld->_EntityManager;

							if (EntityManager)
							{
								RPG::GameCore::GameEntity* LevelEntity = EntityManager->_LevelEntity_k__BackingField;

								if (LevelEntity)
								{
			RPG::GameCore::StatisticsComponent* StatisticsComponent = GetComponent<RPG::GameCore::StatisticsComponent>(LevelEntity, RPG::GameCore::StatisticsComponent_TypeDefinitionIndex, "RPG.GameCore", "StatisticsComponent");

									if (StatisticsComponent)
									{
										if (StatisticsComponent->_totalBattleTurns == 0)
										{
											LastSpeedUpRatio = RPG::Client::BattleUIUtils::GetSpeedUpRatio();
										}

										LastTotalSkillPerformTime = (int)(StatisticsComponent->_totalSkillPerformTime / LastSpeedUpRatio);
										LastRealTimeCounter = (int)TurnBasedGameMode->get_RealTimeCounter();

										if (LastTotalSkillPerformTime > LastRealTimeCounter)
										{
											return;
										}
									}
								}
							}
						}
					}
				}
			}
		}

		CALL_ORIGINAL(TickHook, TickDetour, _this, a1);
	}

	static HOOK DisposeHook = {};

	static System::Void DisposeDetour(Class_2_C53551EA56D92DA8* _this)
	{
		LastTotalSkillPerformTime = 0;
		LastRealTimeCounter = 0;

		CALL_ORIGINAL(DisposeHook, DisposeDetour, _this);
	}

	static HOOK TryQuitBattleHook = {};

	static System::Void TryQuitBattleDetour(RPG::GameCore::TurnBasedGameMode* _this, System::Boolean bFromReplay, System::Boolean fromServerNotify, System::Boolean manualExitRetry)
	{
		if (LastTotalSkillPerformTime > LastRealTimeCounter)
		{
			return;
		}

		CALL_ORIGINAL(TryQuitBattleHook, TryQuitBattleDetour, _this, bFromReplay, fromServerNotify, manualExitRetry);
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Battle Speed Changer", "MED");

		ImGui::Checkbox("Enable", &Options.BattleSpeedChanger);
		ImGui::SameLine();
		ImGui::Hotkey("##BattleSpeedHotkey", &Options.BattleSpeedChangerKey, &Options.BattleSpeedChangerKeyHeld);

		if (Options.BattleSpeedChanger)
		{
			ImGui::Indent();

			ImGui::SliderFloat("Speed", &Options.BattleSpeedChangerValue, 0.1f, 100.0f, "%.1f");

			ImGui::TextDisabled("Presets:");
			ImGui::SameLine();

			const float Presets[] = { 2.0f, 5.0f, 10.0f, 20.0f };

			for (int i = 0; i < IM_ARRAYSIZE(Presets); ++i)
			{
				ImGui::PushID(i);

				char Label[16];
				snprintf(Label, sizeof(Label), "%.0fx", Presets[i]);

				if (ImGui::SmallButton(Label))
				{
					Options.BattleSpeedChangerValue = Presets[i];
				}

				ImGui::PopID();

				if (i + 1 < IM_ARRAYSIZE(Presets))
				{
					ImGui::SameLine();
				}
			}

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
	}

	void OnFrame()
	{
	}

	bool Setup()
	{
		if (!IsHookActive(&get_s_SimulationSpeedHook) && !CreateHook(&get_s_SimulationSpeedHook, (PBYTE)hIl2Cpp + RPG_CLIENT_GLOBALVARS_GET_S_SIMULATIONSPEED_OFFSET, get_s_SimulationSpeedDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&TickHook) && !CreateHook(&TickHook, (PBYTE)hIl2Cpp + CLASS_2_C53551EA56D92DA8_TICK_OFFSET, TickDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&DisposeHook) && !CreateHook(&DisposeHook, (PBYTE)hIl2Cpp + CLASS_2_C53551EA56D92DA8_DISPOSE_OFFSET, DisposeDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&TryQuitBattleHook) && !CreateHook(&TryQuitBattleHook, (PBYTE)hIl2Cpp + RPG_GAMECORE_TURNBASEDGAMEMODE_TRYQUITBATTLE_OFFSET, TryQuitBattleDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
