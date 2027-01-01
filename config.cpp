#include "pch.h"

#include "config.h"

namespace Config
{
	static bool ConfigLoaded = false;
	static constexpr unsigned int CurrentConfigVersion = 5;

	static void SaveConfig()
	{
		HANDLE hFile = CreateFileW(L"config.cfg", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

		if (hFile == INVALID_HANDLE_VALUE)
		{
			return;
		}

		WriteFile(hFile, &Options, sizeof(Options), NULL, NULL);

		CloseHandle(hFile);
	}

	static void LoadConfig()
	{
		HANDLE hFile = CreateFileW(L"config.cfg", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

		if (hFile == INVALID_HANDLE_VALUE)
		{
			return;
		}

		LARGE_INTEGER FileSize = {};
		DWORD ReadSize = 0;
		DWORD BytesRead = 0;

		if (GetFileSizeEx(hFile, &FileSize) && FileSize.QuadPart > 0)
		{
			ReadSize = (DWORD)(FileSize.QuadPart < (LONGLONG)sizeof(Options) ? FileSize.QuadPart : (LONGLONG)sizeof(Options));

			if (ReadFile(hFile, &Options, ReadSize, &BytesRead, NULL) && BytesRead > 0)
			{
				// Compare against the real file size: ReadSize is clamped to
				// sizeof(Options), so an older, larger config could otherwise
				// look like a current one after a prefix read.
				const bool SizeMatches = FileSize.QuadPart == (LONGLONG)sizeof(Options);
				const bool VersionMatches = SizeMatches && Options.ConfigVersion == CurrentConfigVersion;

				if (!SizeMatches || !VersionMatches)
				{
					// The menu/toggle layout changed. Discard stale persisted
					// state so the new defaults (x1 menu, no hotkeys, checkbox
					// toggles for the simplified features) start clean.
					Options = OPTIONS{};
					CloseHandle(hFile);
					SaveConfig();
					PipsiLog("Config reset to defaults (legacy %lu bytes, version mismatch).", BytesRead);
					return;
				}
				else
				{
					PipsiLog("Config loaded.");
				}
			}
		}

		CloseHandle(hFile);
	}

	static void SaveProfileSlot(int Slot)
	{
		wchar_t Path[64] = {};
		swprintf_s(Path, L"config-profile-%d.cfg", Slot);

		HANDLE hFile = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

		if (hFile == INVALID_HANDLE_VALUE)
		{
			PipsiLog("Config: failed to save profile slot %d.", Slot);
			return;
		}

		WriteFile(hFile, &Options, sizeof(Options), NULL, NULL);
		CloseHandle(hFile);
		PipsiLog("Config: saved profile slot %d.", Slot);
	}

	static void LoadProfileSlot(int Slot)
	{
		wchar_t Path[64] = {};
		swprintf_s(Path, L"config-profile-%d.cfg", Slot);

		HANDLE hFile = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

		if (hFile == INVALID_HANDLE_VALUE)
		{
			PipsiLog("Config: profile slot %d does not exist.", Slot);
			return;
		}

		OPTIONS Loaded = {};
		DWORD BytesRead = 0;
		LARGE_INTEGER FileSize = {};

		const bool ReadOk = GetFileSizeEx(hFile, &FileSize) &&
			FileSize.QuadPart == (LONGLONG)sizeof(Loaded) &&
			ReadFile(hFile, &Loaded, sizeof(Loaded), &BytesRead, NULL) &&
			BytesRead == sizeof(Loaded);

		CloseHandle(hFile);

		if (!ReadOk || Loaded.ConfigVersion != CurrentConfigVersion)
		{
			PipsiLog("Config: profile slot %d is invalid or from an older layout.", Slot);
			return;
		}

		Options = Loaded;
		PipsiLog("Config: loaded profile slot %d.", Slot);
	}

	static HOOK NtTerminateProcessHook = {};

	static NTSTATUS NtTerminateProcessDetour(HANDLE ProcessHandle, NTSTATUS ExitStatus)
	{
		SaveConfig();

		return CALL_ORIGINAL(NtTerminateProcessHook, NtTerminateProcessDetour, ProcessHandle, ExitStatus);
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Config", "LOW");

		if (ImGui::Button("Save"))
		{
			SaveConfig();
		}

		ImGui::SameLine();

		if (ImGui::Button("Load"))
		{
			LoadConfig();
		}

		ImGui::SameLine();

		if (ImGui::Button("Reset"))
		{
			Options = OPTIONS{};
			SaveConfig();
		}

		ImGui::Separator();
		ImGui::TextDisabled("Profiles (separate from config.cfg)");

		for (int Slot = 1; Slot <= 3; ++Slot)
		{
			ImGui::PushID(Slot);
			ImGui::Text("Slot %d", Slot);
			ImGui::SameLine();

			if (ImGui::SmallButton("Save"))
			{
				SaveProfileSlot(Slot);
			}

			ImGui::SameLine();

			if (ImGui::SmallButton("Load"))
			{
				LoadProfileSlot(Slot);
			}

			ImGui::PopID();
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
		if (Input::IsKeyHeld(VK_HOME))
		{
			Options = OPTIONS{};
		}
	}

	void OnFrame()
	{
	}

	bool Setup()
	{
		if (!ConfigLoaded)
		{
			ConfigLoaded = true;
			LoadConfig();
		}

		HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");

		if (!hNtdll)
		{
			return FALSE;
		}

		if (!IsHookActive(&NtTerminateProcessHook) && !CreateHook(&NtTerminateProcessHook, GetProcAddress(hNtdll, "NtTerminateProcess"), NtTerminateProcessDetour, FALSE))
		{
			return FALSE;
		}

		return TRUE;
	}
}
