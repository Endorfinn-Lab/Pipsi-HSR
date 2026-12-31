#include <windows.h>
#include <tlhelp32.h>
#include <commdlg.h>
#include <shellapi.h>

#include <cstdio>
#include <string>
#include <vector>

static void PrintLastError(const wchar_t* Context, DWORD Error)
{
	LPWSTR Buffer = NULL;

	FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL, Error, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&Buffer, 0, NULL);

	while (Buffer && (wcslen(Buffer) > 0) && (Buffer[wcslen(Buffer) - 1] == L'\r' || Buffer[wcslen(Buffer) - 1] == L'\n'))
	{
		Buffer[wcslen(Buffer) - 1] = L'\0';
	}

	wprintf(L"[-] %ls failed (error %lu): %ls\n", Context, Error, Buffer ? Buffer : L"unknown error");

	if (Buffer)
	{
		LocalFree(Buffer);
	}
}

static bool FileExists(const std::wstring& Path)
{
	DWORD Attributes = GetFileAttributesW(Path.c_str());
	return Attributes != INVALID_FILE_ATTRIBUTES && !(Attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring DirectoryOf(const std::wstring& Path)
{
	size_t Slash = Path.find_last_of(L"\\/");
	return Slash == std::wstring::npos ? std::wstring() : Path.substr(0, Slash);
}

static std::wstring FileNameOf(const std::wstring& Path)
{
	size_t Slash = Path.find_last_of(L"\\/");
	return Slash == std::wstring::npos ? Path : Path.substr(Slash + 1);
}

static std::wstring JoinPath(const std::wstring& Directory, const wchar_t* Child)
{
	if (Directory.empty())
	{
		return Child;
	}

	wchar_t Last = Directory[Directory.size() - 1];
	return Directory + (Last == L'\\' || Last == L'/' ? L"" : L"\\") + Child;
}

static std::wstring FullPathOf(const std::wstring& Path)
{
	wchar_t Buffer[MAX_PATH * 4] = {};
	DWORD Length = GetFullPathNameW(Path.c_str(), (DWORD)_countof(Buffer), Buffer, NULL);
	return Length > 0 && Length < _countof(Buffer) ? std::wstring(Buffer, Length) : Path;
}

static std::wstring ExecutableDirectory()
{
	wchar_t Buffer[MAX_PATH * 4] = {};
	DWORD Length = GetModuleFileNameW(NULL, Buffer, (DWORD)_countof(Buffer));
	return DirectoryOf(std::wstring(Buffer, Length));
}

static bool HasStarRailGame(const std::wstring& InstallLocation, std::wstring& GamePath)
{
	const wchar_t* Candidates[] = {
		L"games\\Star Rail Games\\StarRail.exe",
		L"games\\Star Rail\\StarRail.exe",
		L"Star Rail Games\\StarRail.exe",
		L"Game\\StarRail.exe",
		L"StarRail.exe",
	};

	for (const wchar_t* Candidate : Candidates)
	{
		std::wstring FullPath = JoinPath(InstallLocation, Candidate);

		if (FileExists(FullPath))
		{
			GamePath = FullPath;
			return true;
		}
	}

	return false;
}

static bool FindGameFromRegistry(std::wstring& GamePath)
{
	const HKEY Roots[] = { HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER };
	const wchar_t* UninstallKeys[] = {
		L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
		L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
	};

	for (HKEY Root : Roots)
	{
		for (const wchar_t* UninstallKey : UninstallKeys)
		{
			HKEY Uninstall = NULL;

			if (RegOpenKeyExW(Root, UninstallKey, 0, KEY_READ, &Uninstall) != ERROR_SUCCESS)
			{
				continue;
			}

			for (DWORD Index = 0;; ++Index)
			{
				wchar_t SubKeyName[512] = {};
				DWORD SubKeyNameLength = (DWORD)_countof(SubKeyName);

				if (RegEnumKeyExW(Uninstall, Index, SubKeyName, &SubKeyNameLength, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
				{
					break;
				}

				HKEY Entry = NULL;

				if (RegOpenKeyExW(Uninstall, SubKeyName, 0, KEY_READ, &Entry) != ERROR_SUCCESS)
				{
					continue;
				}

				wchar_t DisplayName[256] = {};
				DWORD DisplayNameSize = sizeof(DisplayName);

				if (RegQueryValueExW(Entry, L"DisplayName", NULL, NULL, (LPBYTE)DisplayName, &DisplayNameSize) == ERROR_SUCCESS)
				{
					bool IsStarRail = _wcsicmp(DisplayName, L"Honkai Star Rail") == 0 || _wcsicmp(DisplayName, L"Honkai: Star Rail") == 0;

					if (IsStarRail)
					{
						wchar_t InstallLocation[MAX_PATH * 2] = {};
						DWORD InstallLocationSize = sizeof(InstallLocation);

						if (RegQueryValueExW(Entry, L"InstallLocation", NULL, NULL, (LPBYTE)InstallLocation, &InstallLocationSize) == ERROR_SUCCESS)
						{
							if (HasStarRailGame(InstallLocation, GamePath))
							{
								RegCloseKey(Entry);
								RegCloseKey(Uninstall);
								return true;
							}
						}
					}
				}

				RegCloseKey(Entry);
			}

			RegCloseKey(Uninstall);
		}
	}

	return false;
}

static bool BrowseForFile(std::wstring& Path, const wchar_t* Title, const wchar_t* Filter)
{
	wchar_t Buffer[MAX_PATH * 4] = {};
	OPENFILENAMEW Dialog = {};
	Dialog.lStructSize = sizeof(Dialog);
	Dialog.lpstrFilter = Filter;
	Dialog.lpstrFile = Buffer;
	Dialog.nMaxFile = (DWORD)_countof(Buffer);
	Dialog.lpstrTitle = Title;
	Dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

	if (!GetOpenFileNameW(&Dialog))
	{
		return false;
	}

	Path = Buffer;
	return true;
}

static bool IsStarRailRunning()
{
	HANDLE Snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

	if (Snapshot == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	PROCESSENTRY32W Entry = {};
	Entry.dwSize = sizeof(Entry);
	bool Running = false;

	if (Process32FirstW(Snapshot, &Entry))
	{
		do
		{
			if (_wcsicmp(Entry.szExeFile, L"StarRail.exe") == 0)
			{
				Running = true;
				break;
			}
		} while (Process32NextW(Snapshot, &Entry));
	}

	CloseHandle(Snapshot);
	return Running;
}

static bool InjectLibrary(HANDLE Process, const std::wstring& DllPath)
{
	SIZE_T PathSize = (DllPath.size() + 1) * sizeof(wchar_t);
	PVOID RemotePath = VirtualAllocEx(Process, NULL, PathSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

	if (!RemotePath)
	{
		PrintLastError(L"VirtualAllocEx", GetLastError());
		return false;
	}

	if (!WriteProcessMemory(Process, RemotePath, DllPath.c_str(), PathSize, NULL))
	{
		PrintLastError(L"WriteProcessMemory", GetLastError());
		VirtualFreeEx(Process, RemotePath, 0, MEM_RELEASE);
		return false;
	}

	HMODULE Kernel32 = GetModuleHandleW(L"kernel32.dll");
	LPTHREAD_START_ROUTINE LoadLibraryAddress = Kernel32
		? (LPTHREAD_START_ROUTINE)GetProcAddress(Kernel32, "LoadLibraryW")
		: NULL;

	if (!LoadLibraryAddress)
	{
		PrintLastError(L"GetProcAddress(LoadLibraryW)", GetLastError());
		VirtualFreeEx(Process, RemotePath, 0, MEM_RELEASE);
		return false;
	}

	HANDLE Thread = CreateRemoteThread(Process, NULL, 0, LoadLibraryAddress, RemotePath, 0, NULL);

	if (!Thread)
	{
		PrintLastError(L"CreateRemoteThread", GetLastError());
		VirtualFreeEx(Process, RemotePath, 0, MEM_RELEASE);
		return false;
	}

	WaitForSingleObject(Thread, INFINITE);

	DWORD ExitCode = 0;
	GetExitCodeThread(Thread, &ExitCode);
	CloseHandle(Thread);
	VirtualFreeEx(Process, RemotePath, 0, MEM_RELEASE);

	if (ExitCode == 0)
	{
		wprintf(L"[-] LoadLibraryW returned NULL in the game process. The DLL was not loaded.\n");
		return false;
	}

	return true;
}

static std::wstring QuoteArgument(const std::wstring& Argument)
{
	return L"\"" + Argument + L"\"";
}

static void PrintUsage()
{
	wprintf(L"Usage: launcher.exe [--game <StarRail.exe>] [--dll <Pipsi-HSR.dll>] [--dry-run] [game arguments]\n");
	wprintf(L"The launcher requests administrator rights automatically when starting the game.\n");
}

static bool IsRunningAsAdmin()
{
	BOOL IsMember = FALSE;
	SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;
	PSID AdministratorsGroup = NULL;

	if (!AllocateAndInitializeSid(&NtAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
		0, 0, 0, 0, 0, 0, &AdministratorsGroup))
	{
		return false;
	}

	if (!CheckTokenMembership(NULL, AdministratorsGroup, &IsMember))
	{
		IsMember = FALSE;
	}

	FreeSid(AdministratorsGroup);
	return IsMember != FALSE;
}

static bool RelaunchAsAdministrator(int ArgumentCount, wchar_t** Arguments)
{
	wchar_t ExePath[MAX_PATH * 4] = {};
	DWORD ExeLength = GetModuleFileNameW(NULL, ExePath, (DWORD)_countof(ExePath));

	if (ExeLength == 0 || ExeLength >= _countof(ExePath))
	{
		wprintf(L"[-] Could not determine the launcher path for elevation.\n");
		return false;
	}

	std::wstring Parameters;

	for (int i = 1; i < ArgumentCount; ++i)
	{
		if (!Parameters.empty())
		{
			Parameters += L" ";
		}

		Parameters += QuoteArgument(Arguments[i]);
	}

	SHELLEXECUTEINFOW ExecuteInfo = {};
	std::wstring WorkingDirectory = ExecutableDirectory();
	ExecuteInfo.cbSize = sizeof(ExecuteInfo);
	ExecuteInfo.fMask = SEE_MASK_NOCLOSEPROCESS;
	ExecuteInfo.lpVerb = L"runas";
	ExecuteInfo.lpFile = ExePath;
	ExecuteInfo.lpParameters = Parameters.empty() ? NULL : Parameters.c_str();
	ExecuteInfo.lpDirectory = WorkingDirectory.empty() ? NULL : WorkingDirectory.c_str();
	ExecuteInfo.nShow = SW_SHOWNORMAL;

	if (!ShellExecuteExW(&ExecuteInfo))
	{
		PrintLastError(L"ShellExecuteExW (runas)", GetLastError());
		wprintf(L"[-] Administrator rights are required. Approve the UAC prompt or run launcher.exe as administrator.\n");
		return false;
	}

	if (ExecuteInfo.hProcess)
	{
		CloseHandle(ExecuteInfo.hProcess);
	}

	return true;
}

int wmain(int ArgumentCount, wchar_t** Arguments)
{
	SetConsoleOutputCP(CP_UTF8);
	wprintf(L"Pipsi-HSR Launcher\n");

	std::wstring GamePath;
	std::wstring DllPath;
	std::vector<std::wstring> GameArguments;
	bool DryRun = false;

	for (int i = 1; i < ArgumentCount; ++i)
	{
		std::wstring Argument = Arguments[i];

		if (Argument == L"--help" || Argument == L"-h" || Argument == L"/?")
		{
			PrintUsage();
			return 0;
		}

		if (Argument == L"--game" && i + 1 < ArgumentCount)
		{
			GamePath = Arguments[++i];
			continue;
		}

		if (Argument == L"--dll" && i + 1 < ArgumentCount)
		{
			DllPath = Arguments[++i];
			continue;
		}

		if (Argument == L"--dry-run")
		{
			DryRun = true;
			continue;
		}

		GameArguments.push_back(Argument);
	}

	// Elevate before touching the game process. --dry-run stays non-elevated so
	// the launcher can be inspected without a UAC prompt; every real launch
	// requests administrator rights and then continues in the elevated child.
	if (!DryRun && !IsRunningAsAdmin())
	{
		wprintf(L"[*] Requesting administrator rights (UAC)...\n");

		if (!RelaunchAsAdministrator(ArgumentCount, Arguments))
		{
			return 1;
		}

		return 0;
	}

	if (!DryRun && IsStarRailRunning())
	{
		wprintf(L"[-] StarRail.exe is already running. Close it first; this launcher injects before the game starts.\n");
		return 1;
	}

	if (GamePath.empty())
	{
		if (!FindGameFromRegistry(GamePath))
		{
			std::wstring PortablePath = JoinPath(ExecutableDirectory(), L"StarRail.exe");

			if (FileExists(PortablePath))
			{
				GamePath = PortablePath;
			}
		}
	}

	if (GamePath.empty())
	{
		wprintf(L"[*] StarRail.exe was not found automatically. Select it in the file dialog.\n");

		if (!BrowseForFile(GamePath, L"Select StarRail.exe", L"StarRail.exe\0StarRail.exe\0Executable files\0*.exe\0\0"))
		{
			wprintf(L"[-] No game executable selected.\n");
			return 1;
		}
	}

	GamePath = FullPathOf(GamePath);

	if (!FileExists(GamePath))
	{
		wprintf(L"[-] Game executable not found: %ls\n", GamePath.c_str());
		return 1;
	}

	if (DllPath.empty())
	{
		DllPath = JoinPath(ExecutableDirectory(), L"Pipsi-HSR.dll");
	}

	DllPath = FullPathOf(DllPath);

	if (!FileExists(DllPath))
	{
		wprintf(L"[-] Pipsi-HSR.dll not found next to the launcher: %ls\n", DllPath.c_str());

		if (!BrowseForFile(DllPath, L"Select Pipsi-HSR.dll", L"Pipsi-HSR.dll\0Pipsi-HSR.dll\0DLL files\0*.dll\0\0"))
		{
			return 1;
		}

		DllPath = FullPathOf(DllPath);

		if (!FileExists(DllPath))
		{
			wprintf(L"[-] Invalid DLL path.\n");
			return 1;
		}
	}

	if (DryRun)
	{
		wprintf(L"[*] Game executable: %ls\n", GamePath.c_str());
		wprintf(L"[*] DLL path: %ls\n", DllPath.c_str());
		wprintf(L"[*] Dry run: not launching or injecting.\n");
		return 0;
	}

	std::wstring GameDirectory = DirectoryOf(GamePath);
	std::wstring CommandLine = QuoteArgument(GamePath);

	for (const std::wstring& Argument : GameArguments)
	{
		CommandLine += L" ";
		CommandLine += QuoteArgument(Argument);
	}

	STARTUPINFOW StartupInfo = {};
	StartupInfo.cb = sizeof(StartupInfo);
	PROCESS_INFORMATION ProcessInfo = {};

	wprintf(L"[*] Launching: %ls\n", GamePath.c_str());

	if (!CreateProcessW(GamePath.c_str(), &CommandLine[0], NULL, NULL, FALSE, CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT,
		NULL, GameDirectory.c_str(), &StartupInfo, &ProcessInfo))
	{
		PrintLastError(L"CreateProcessW", GetLastError());
		wprintf(L"    If the game requires elevation, run launcher.exe as administrator.\n");
		return 1;
	}

	wprintf(L"[*] Injecting: %ls\n", DllPath.c_str());

	if (!InjectLibrary(ProcessInfo.hProcess, DllPath))
	{
		TerminateProcess(ProcessInfo.hProcess, 1);
		CloseHandle(ProcessInfo.hThread);
		CloseHandle(ProcessInfo.hProcess);
		return 1;
	}

	if (ResumeThread(ProcessInfo.hThread) == (DWORD)-1)
	{
		PrintLastError(L"ResumeThread", GetLastError());
		TerminateProcess(ProcessInfo.hProcess, 1);
		CloseHandle(ProcessInfo.hThread);
		CloseHandle(ProcessInfo.hProcess);
		return 1;
	}

	CloseHandle(ProcessInfo.hThread);
	CloseHandle(ProcessInfo.hProcess);

	wprintf(L"[+] Injected successfully. Press INSERT in game to open the menu.\n");
	return 0;
}
