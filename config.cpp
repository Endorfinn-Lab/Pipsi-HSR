#include "pch.h"

#include "config.h"

namespace Config
{
	static bool ConfigLoaded = false;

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
				if (ReadSize < sizeof(Options))
				{
					// Config from an older build: keep its known prefix and use new
					// default values for appended options. The previous config did
					// not enable custom scaling, so migrate to the larger default.
					Options.MenuCustomScale = TRUE;
					Options.MenuCustomScaleValue = 1.5f;

					if (Options.NoclipKey == 0)
					{
						Options.NoclipKey = VK_F8;
						Options.NoclipKeyHeld = FALSE;
					}

					PipsiLog("Config loaded (legacy %lu bytes); new defaults applied.", BytesRead);
				}
				else
				{
					PipsiLog("Config loaded.");
				}
			}
		}

		CloseHandle(hFile);
	}

	static HOOK NtTerminateProcessHook = {};

	static NTSTATUS NtTerminateProcessDetour(HANDLE ProcessHandle, NTSTATUS ExitStatus)
	{
		SaveConfig();

		return CALL_ORIGINAL(NtTerminateProcessHook, NtTerminateProcessDetour, ProcessHandle, ExitStatus);
	}

	void Menu()
	{
		ImGui::BeginGroupPanel("Config");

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
			Options = {};
		}

		ImGui::EndGroupPanel();
	}

	void BeforeFrame()
	{
		if (Input::IsKeyHeld(VK_HOME))
		{
			Options = {};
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
