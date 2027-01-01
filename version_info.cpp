#include "pch.h"

#include "version_info.h"

#include <string>

#include "sdk_version.h"

namespace VersionInfo
{
	static std::string GameVersion = "Unknown";
	static bool VersionMatches = false;

	static std::string WideToUtf8(const wchar_t* Value)
	{
		if (!Value || !*Value)
		{
			return std::string();
		}

		int Length = WideCharToMultiByte(CP_UTF8, 0, Value, -1, NULL, 0, NULL, NULL);

		if (Length <= 1)
		{
			return std::string();
		}

		std::string Result((size_t)Length, '\0');
		WideCharToMultiByte(CP_UTF8, 0, Value, -1, &Result[0], Length, NULL, NULL);
		Result.resize((size_t)(Length - 1));
		return Result;
	}

	static std::string ReadGameVersion()
	{
		wchar_t ModulePath[MAX_PATH] = {};
		DWORD PathLength = GetModuleFileNameW(NULL, ModulePath, MAX_PATH);

		if (PathLength == 0 || PathLength >= MAX_PATH)
		{
			return "Unknown";
		}

		std::wstring GameDirectory(ModulePath, PathLength);
		size_t Slash = GameDirectory.find_last_of(L"\\/");

		if (Slash == std::wstring::npos)
		{
			return "Unknown";
		}

		GameDirectory.resize(Slash);
		std::wstring ConfigPath = GameDirectory + L"\\config.ini";
		wchar_t Version[64] = {};

		GetPrivateProfileStringW(L"General", L"game_version", L"", Version, (DWORD)_countof(Version), ConfigPath.c_str());

		std::string Result = WideToUtf8(Version);
		return Result.empty() ? "Unknown" : Result;
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Version & Updates", "LOW");

		ImGui::Text("Game version: %s", GameVersion.c_str());
		ImGui::Text("Cheat SDK: %s", PIPSI_SDK_VERSION);
		ImGui::TextDisabled("SDK commit: %.8s", PIPSI_SDK_COMMIT);

		if (VersionMatches)
		{
			ImGui::TextColored(ImVec4(0.45f, 0.90f, 0.55f, 1.0f), "Status: Compatible");
		}
		else
		{
			ImGui::TextColored(ImVec4(1.00f, 0.72f, 0.30f, 1.0f), "Status: Version mismatch");
			ImGui::TextWrapped("Run tools\\Update-SDK.ps1, then rebuild the DLL for the installed game version.");
		}

		ImGui::Spacing();
		ImGui::TextWrapped("After a game update, run this from the project folder:");
		ImGui::TextWrapped("powershell -ExecutionPolicy Bypass -File tools\\Update-SDK.ps1");

		if (ImGui::Button("Copy update command"))
		{
			ImGui::SetClipboardText("powershell -ExecutionPolicy Bypass -File tools\\Update-SDK.ps1");
		}

		ImGui::SameLine();

		if (ImGui::Button("Copy SDK commit"))
		{
			ImGui::SetClipboardText(PIPSI_SDK_COMMIT);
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
		GameVersion = ReadGameVersion();
		VersionMatches = GameVersion == PIPSI_SDK_VERSION;
		return TRUE;
	}
}
