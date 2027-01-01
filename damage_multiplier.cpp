#include "pch.h"

#include "damage_multiplier.h"

#include "unitysdk/RPG/GameCore/AbilityStatic.h"
#include "unitysdk/RPG/GameCore/CampType.h"
#include "unitysdk/RPG/GameCore/FixPoint.h"
#include "unitysdk/RPG/GameCore/GameEntity.h"
#include "unitysdk/RPG/GameCore/TeamType.h"
#include "unitysdk/NCJILFFNINI.h"

namespace DamageMultiplier
{
	static HOOK DamagePostProcessHook = {};

	using FixPoint = RPG::GameCore::FixPoint;
	using GameEntity = RPG::GameCore::GameEntity;

	// DamagePostProcess's real signature (headers describe it loosely):
	//   void (NCJILFFNINI** a1, FixPoint* a2, GameEntity* attacker, GameEntity* target)
	// a2 points at the final HP-damage value that is reloaded and passed to
	// AbilityStatic::TargetDamageHP by the caller after this returns.
	typedef void (*DamagePostProcessFn)(void** DamageInfo, FixPoint* Damage, GameEntity* Attacker, GameEntity* Target);
	typedef FixPoint (*FixPointMultiplyFn)(FixPoint A, FixPoint B);

	static bool IsActive()
	{
		return Options.DamageMultiplier != FALSE &&
			Input::GetKeyStateValue(Options.DamageMultiplierKey, Options.DamageMultiplierKeyHeld) != FALSE;
	}

	static bool IsPlayerSide(GameEntity* Entity)
	{
		if (!Entity)
		{
			return false;
		}

		const RPG::GameCore::CampType Camp = Entity->get_CampID();

		if (Camp == RPG::GameCore::CampType::Player || Camp == RPG::GameCore::CampType::MazePlayerAlly)
		{
			return true;
		}

		return Entity->get_Team() == RPG::GameCore::TeamType::TeamLight;
	}

	static bool IsEnemySide(GameEntity* Entity)
	{
		if (!Entity)
		{
			return false;
		}

		if (Entity->get_CampID() == RPG::GameCore::CampType::NpcMonster)
		{
			return true;
		}

		return Entity->get_Team() == RPG::GameCore::TeamType::TeamDark;
	}

	static void DamagePostProcessDetour(void** DamageInfo, FixPoint* Damage, GameEntity* Attacker, GameEntity* Target)
	{
		CALL_ORIGINAL(DamagePostProcessHook, DamagePostProcessDetour, DamageInfo, Damage, Attacker, Target);

		if (!Damage || !IsActive())
		{
			return;
		}

		// Only scale damage from the player's side into an enemy. Enemy hits on
		// the player, friendly fire and non-combat damage stay untouched.
		if (!IsPlayerSide(Attacker) || !IsEnemySide(Target) || Attacker == Target)
		{
			return;
		}

		float Multiplier = Options.DamageMultiplierValue;

		if (Multiplier < 1.0f)
		{
			Multiplier = 1.0f;
		}
		else if (Multiplier > 10.0f)
		{
			Multiplier = 10.0f;
		}

		if (Multiplier <= 1.0001f)
		{
			return;
		}

		// Use the game's own FixPoint multiply so standard/extended encodings
		// stay correct. 2^33 is the standard-mode scale (raw & 1 == 0).
		int64_t MultiplierRaw = (int64_t)((double)Multiplier * 8589934592.0);
		MultiplierRaw &= ~1LL;

		FixPoint MultiplierFix = {};
		MultiplierFix.m_rawValue = MultiplierRaw;

		FixPointMultiplyFn Multiply = (FixPointMultiplyFn)((PBYTE)hIl2Cpp + RPG_GAMECORE_FIXPOINT_OP_MULTIPLY_OFFSET);
		FixPoint Scaled = Multiply(*Damage, MultiplierFix);
		*Damage = Scaled;

		// The caller reads NCJILFFNINI+0x130 (ECGPMEJIHOK) again after this
		// hook for damage logging, finish/kill processing and statistics, so
		// keep the damage source object in sync with the scaled value.
		if (DamageInfo && *DamageInfo)
		{
			NCJILFFNINI* Data = (NCJILFFNINI*)(*DamageInfo);
			Data->ECGPMEJIHOK = Scaled;
		}
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Damage Multiplier", "HIGH");

		ImGui::Checkbox("Enable", &Options.DamageMultiplier);
		ImGui::SameLine();
		ImGui::Hotkey("##DamageMultiplierHotkey", &Options.DamageMultiplierKey, &Options.DamageMultiplierKeyHeld);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Multiplies real damage dealt by your team to enemies through the game's damage post-process and writes the scaled value back to the damage info, so enemy HP, damage numbers, finish/kill processing and battle stats all reflect it. HIGH RISK: may break battle balance, boss phase gates or be rejected/detected by server-side validation. Enemy damage to you is not scaled.");
		}

		if (Options.DamageMultiplier)
		{
			ImGui::Indent();
			ImGui::SliderFloat("Multiplier", &Options.DamageMultiplierValue, 1.0f, 10.0f, "%.2f x");
			ImGui::TextDisabled("Real damage (server-visible), gated to player-team attackers hitting enemies.");
			ImGui::TextDisabled("Covers DamageByAttackProperty + ProcessStoredDamage hits;");
			ImGui::TextDisabled("LoseHP/LoseHPByRatio/AfterPropertyChanged paths are not covered.");
			ImGui::TextDisabled("Post-original scaling can bypass non-lethal/boss-phase clamps. Start low.");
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

	void Update()
	{
	}

	bool Setup()
	{
		if (!IsHookActive(&DamagePostProcessHook) &&
			!CreateHook(&DamagePostProcessHook, (PBYTE)hIl2Cpp + RPG_GAMECORE_ABILITYSTATIC_DAMAGEPOSTPROCESS_OFFSET, DamagePostProcessDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
