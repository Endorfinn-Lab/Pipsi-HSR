#include "pch.h"

#include "log_viewer.h"

#include <string>

namespace LogViewer
{
	static std::string DisplayText;
	static DWORD LastRefreshTick = 0;
	static bool Loaded = false;

	static void Refresh()
	{
		LastRefreshTick = GetTickCount();

		wchar_t TempPath[MAX_PATH] = {};

		if (GetTempPathW(MAX_PATH, TempPath) == 0)
		{
			DisplayText = "(could not resolve %TEMP%)";
			return;
		}

		std::wstring Path = std::wstring(TempPath) + L"Pipsi-HSR.log";
		HANDLE hFile = CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

		if (hFile == INVALID_HANDLE_VALUE)
		{
			DisplayText = "(log file not created yet - open a feature once and refresh)";
			return;
		}

		LARGE_INTEGER FileSize = {};

		if (!GetFileSizeEx(hFile, &FileSize) || FileSize.QuadPart <= 0)
		{
			CloseHandle(hFile);
			DisplayText = "(log is empty)";
			return;
		}

		const LONGLONG MaxRead = 16384;
		LONGLONG Offset = FileSize.QuadPart > MaxRead ? FileSize.QuadPart - MaxRead : 0;
		LONGLONG Available = FileSize.QuadPart - Offset;
		std::string Raw((size_t)Available, '\0');
		LARGE_INTEGER Position = {};
		Position.QuadPart = Offset;
		SetFilePointerEx(hFile, Position, NULL, FILE_BEGIN);
		DWORD BytesRead = 0;
		ReadFile(hFile, &Raw[0], (DWORD)Raw.size(), &BytesRead, NULL);
		CloseHandle(hFile);
		Raw.resize(BytesRead);

		// Keep only a bounded number of the most recent complete lines.
		std::string Shown;
		int Lines = 0;
		const int MaxLines = 40;
		// Walk backwards to gather up to MaxLines lines so the newest log
		// output is visible.
		size_t End = Raw.size();

		while (End > 0 && Lines < MaxLines)
		{
			size_t Pos = Raw.rfind('\n', End == 0 ? 0 : End - 1);

			if (Pos == std::string::npos)
			{
				Shown = Raw.substr(0, End) + Shown;
				++Lines;
				break;
			}

			Shown = Raw.substr(Pos + 1, End - Pos - 1) + Shown;
			End = Pos;
			++Lines;
		}

		while (!Shown.empty() && (Shown.back() == '\r' || Shown.back() == '\n'))
		{
			Shown.pop_back();
		}

		DisplayText = Shown.empty() ? "(no log lines)" : Shown;
	}

	void Menu()
	{
		ImGui::BeginRiskyPanel("Log Viewer", "LOW");

		if (ImGui::Button("Refresh"))
		{
			Loaded = true;
			Refresh();
		}

		ImGui::SameLine();
		ImGui::TextDisabled("%%TEMP%%\\Pipsi-HSR.log (last 40 lines)");

		if (!Loaded)
		{
			Loaded = true;
			Refresh();
		}

		if (ImGui::BeginChild("##LogViewerText", ImVec2(0.0f, 170.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar))
		{
			ImGui::TextUnformatted(DisplayText.c_str());
		}

		ImGui::EndChild();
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
		return TRUE;
	}
}
