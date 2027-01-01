#include "pch.h"

#include "menu_settings.h"

namespace MenuSettings
{
	struct HotkeyEntry
	{
		const char* Name;
		unsigned char* Key;
		bool* Held;
	};

	static bool IsSameKey(const HotkeyEntry& A, const HotkeyEntry& B)
	{
		return A.Key != B.Key && *A.Key != 0 && *A.Key == *B.Key;
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Menu Settings", "LOW");

		ImGui::Text("Menu Key:");
		ImGui::SameLine();
		ImGui::SmallHotkey("##MenuHotkey", &Options.MenuKey);
		ImGui::SameLine();

		if (ImGui::SmallButton("Reset"))
		{
			Options.MenuKey = VK_INSERT;
		}

		if (Options.MenuKey == VK_LBUTTON)
		{
			Options.MenuKey = 0;
		}

		ImGui::Text("Panic Key (disable all):");
		ImGui::SameLine();
		ImGui::SmallHotkey("##PanicHotkey", &Options.PanicKey);
		ImGui::SameLine();

		if (ImGui::SmallButton("Reset##PanicReset"))
		{
			Options.PanicKey = VK_F12;
		}

		if (Options.PanicKey == VK_LBUTTON)
		{
			Options.PanicKey = VK_F12;
		}

		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Instantly turns off every feature toggle. Settings, hotkeys and speed values are kept. Set to NONE to disable the panic key.");
		}

		ImGui::Checkbox("Custom Menu Scale", &Options.MenuCustomScale);

		if (Options.MenuCustomScale)
		{
			ImGui::Indent();

			ImGui::SliderFloat("Value", &Options.MenuCustomScaleValue, 0.75f, 3.0f, "%.2f");

			ImGui::Unindent();
		}

		ImGui::EndGroupPanel();

		ImGui::BeginRiskyPanel("Hotkeys", "LOW");

		HotkeyEntry Entries[] = {
			{ "Menu", &Options.MenuKey, NULL },
			{ "Panic (Disable All)", &Options.PanicKey, NULL },
			{ "FOV Changer", &Options.FovChangerKey, &Options.FovChangerKeyHeld },
			{ "Hide UI", &Options.HideUiKey, &Options.HideUiKeyHeld },
			{ "Global Speed", &Options.GlobalSpeedChangerKey, &Options.GlobalSpeedChangerKeyHeld },
			{ "Noclip", &Options.NoclipKey, &Options.NoclipKeyHeld },
			{ "Free Camera", &Options.FreeCameraKey, &Options.FreeCameraKeyHeld },
			{ "Battle Speed", &Options.BattleSpeedChangerKey, &Options.BattleSpeedChangerKeyHeld },
			{ "Damage Multiplier", &Options.DamageMultiplierKey, &Options.DamageMultiplierKeyHeld },
			{ "Combat Stats", &Options.CombatStatsKey, &Options.CombatStatsKeyHeld },
			{ "Auto Dialogue", &Options.AutoDialogueKey, &Options.AutoDialogueKeyHeld },
			{ "Auto Loot", &Options.AutoLootKey, &Options.AutoLootKeyHeld },
			{ "Auto Interact", &Options.AutoInteractKey, &Options.AutoInteractKeyHeld },
			{ "Teleport to Marked Quest", &Options.TeleportToQuestKey, &Options.TeleportToQuestKeyHeld },
			{ "Vacuum Monster", &Options.VacuumMonsterKey, &Options.VacuumMonsterKeyHeld },
			{ "Auto Puzzle", &Options.AutoPuzzleKey, &Options.AutoPuzzleKeyHeld },
		};

		bool AnyConflict = false;

		for (const HotkeyEntry& Entry : Entries)
		{
			const unsigned char Key = *Entry.Key;
			const char* KeyName = Key == 0 ? "NONE" : Input::GetKeyName(Key);
			bool Conflict = false;

			for (const HotkeyEntry& Other : Entries)
			{
				if (IsSameKey(Entry, Other))
				{
					Conflict = true;
					break;
				}
			}

			if (Conflict)
			{
				AnyConflict = true;
			}

			ImGui::Text("%s:", Entry.Name);
			ImGui::SameLine();

			if (Conflict)
			{
				ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s (conflict)", KeyName ? KeyName : "UNKNOWN");
			}
			else if (Key == 0)
			{
				ImGui::TextDisabled("NONE");
			}
			else
			{
				ImGui::Text("%s", KeyName ? KeyName : "UNKNOWN");
			}

			if (Entry.Held && Key != 0)
			{
				ImGui::SameLine();
				ImGui::TextDisabled("(%s)", *Entry.Held ? "HOLD" : "TOGGLE");
			}
		}

		if (AnyConflict)
		{
			ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "Duplicate bound keys detected - change one of the conflicting bindings.");
		}
		else
		{
			ImGui::TextDisabled("No conflicting bound keys.");
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
		float Scale = Options.MenuCustomScale ? Options.MenuCustomScaleValue : 1.0f;

		ImGuiStyle& Style = ImGui::GetStyle();

		if (Style.FontScaleDpi != Scale)
		{
			ImGuiStyle NewStyle;

			NewStyle.ScaleAllSizes(Scale);
			NewStyle.FontScaleDpi = Scale;

			Style = NewStyle;
		}
	}

	void OnFrame()
	{
	}

	bool Setup()
	{
		return TRUE;
	}
}
