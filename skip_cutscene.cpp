#include "pch.h"

#include "skip_cutscene.h"

#include "unitysdk/RPG/Client/ManaVideoPageContext.h"
#include "unitysdk/RPG/Client/PlayVideoPageContext.h"

namespace SkipCutscene
{
	static HOOK ManaVideoOnTickHook = {};
	static HOOK PlayVideoOnTickHook = {};

	static RPG::Client::ManaVideoPageContext* LastManaVideoContext = NULL;
	static bool ManaVideoSkipRequested = false;
	static RPG::Client::PlayVideoPageContext* LastPlayVideoContext = NULL;
	static bool PlayVideoSkipRequested = false;

	static System::Void ManaVideoOnTickDetour(RPG::Client::ManaVideoPageContext* _this, System::Single a1)
	{
		if (Options.SkipCutscene && _this)
		{
			_this->_canSkip = TRUE;
		}

		CALL_ORIGINAL(ManaVideoOnTickHook, ManaVideoOnTickDetour, _this, a1);

		if (Options.SkipCutscene && _this)
		{
			_this->_canSkip = TRUE;

			if (_this != LastManaVideoContext || !_this->_isVideoPlaying)
			{
				LastManaVideoContext = _this;
				ManaVideoSkipRequested = false;
			}

			if (Options.SkipCutsceneAuto && _this->_isVideoPlaying && !ManaVideoSkipRequested)
			{
				ManaVideoSkipRequested = true;

				_this->EndPlay();
			}
		}
		else
		{
			LastManaVideoContext = NULL;
			ManaVideoSkipRequested = false;
		}
	}

	static System::Void PlayVideoOnTickDetour(RPG::Client::PlayVideoPageContext* _this, System::Single a1)
	{
		if (Options.SkipCutscene && _this)
		{
			_this->_canSkip = TRUE;
			_this->_isSkipBtnShow = TRUE;
		}

		CALL_ORIGINAL(PlayVideoOnTickHook, PlayVideoOnTickDetour, _this, a1);

		if (Options.SkipCutscene && _this)
		{
			_this->_canSkip = TRUE;
			_this->_isSkipBtnShow = TRUE;

			if (_this != LastPlayVideoContext || !_this->_isVideoPlaying)
			{
				LastPlayVideoContext = _this;
				PlayVideoSkipRequested = false;
			}

			if (Options.SkipCutsceneAuto && _this->_isVideoPlaying && !PlayVideoSkipRequested)
			{
				PlayVideoSkipRequested = true;

				_this->EndPlay();
			}
		}
		else
		{
			LastPlayVideoContext = NULL;
			PlayVideoSkipRequested = false;
		}
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Skip Cutscene", "MED");

		ImGui::Checkbox("Enable", &Options.SkipCutscene);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");

		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Shows and unlocks the in-game skip button on video cutscenes.");
		}

		if (Options.SkipCutscene)
		{
			ImGui::Indent();

			ImGui::Checkbox("Auto Skip", &Options.SkipCutsceneAuto);
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");

			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Directly ends video cutscenes as soon as they start playing, without clicking the skip button.");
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
		if (!IsHookActive(&ManaVideoOnTickHook) && !CreateHook(&ManaVideoOnTickHook, (PBYTE)hIl2Cpp + RPG_CLIENT_MANAVIDEOPAGECONTEXT__ONTICK_OFFSET, ManaVideoOnTickDetour, FALSE))
		{
			return FALSE;
		}

		if (!IsHookActive(&PlayVideoOnTickHook) && !CreateHook(&PlayVideoOnTickHook, (PBYTE)hIl2Cpp + RPG_CLIENT_PLAYVIDEOPAGECONTEXT__ONTICK_OFFSET, PlayVideoOnTickDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
