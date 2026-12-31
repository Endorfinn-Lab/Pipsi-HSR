#include "pch.h"

#include "global.h"

#include <cstdarg>
#include <cstdio>

OPTIONS Options = {};

static SRWLOCK LogLock = SRWLOCK_INIT;
static HANDLE LogFile = INVALID_HANDLE_VALUE;
static volatile LONG LoggingEnabled = 0;

static void OpenLogFile()
{
	WCHAR TempPath[MAX_PATH] = {};

	if (GetTempPathW(MAX_PATH, TempPath) == 0)
	{
		return;
	}

	WCHAR LogPath[MAX_PATH] = {};

	if (swprintf_s(LogPath, L"%lsPipsi-HSR.log", TempPath) < 0)
	{
		return;
	}

	LogFile = CreateFileW(LogPath, GENERIC_WRITE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

	if (LogFile == INVALID_HANDLE_VALUE)
	{
		return;
	}

	LARGE_INTEGER Size = {};

	if (GetFileSizeEx(LogFile, &Size) && Size.QuadPart > 4 * 1024 * 1024)
	{
		if (SetFilePointer(LogFile, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER)
		{
			SetEndOfFile(LogFile);
		}
	}
}

void PipsiEnableLogging()
{
	if (InterlockedCompareExchange(&LoggingEnabled, 1, 0) != 0)
	{
		return;
	}

	AcquireSRWLockExclusive(&LogLock);

	if (LogFile == INVALID_HANDLE_VALUE)
	{
		OpenLogFile();
	}

	ReleaseSRWLockExclusive(&LogLock);
}

void PipsiLog(const char* Format, ...)
{
	if (!LoggingEnabled || !Format)
	{
		return;
	}

	char Message[1024] = {};
	va_list Arguments;
	va_start(Arguments, Format);
	vsnprintf(Message, sizeof(Message), Format, Arguments);
	va_end(Arguments);

	SYSTEMTIME LocalTime = {};
	GetLocalTime(&LocalTime);

	char Line[1200] = {};
	int Length = snprintf(Line, sizeof(Line), "[%04u-%02u-%02u %02u:%02u:%02u.%03u][pid=%lu][tid=%lu] %s\n",
		LocalTime.wYear, LocalTime.wMonth, LocalTime.wDay,
		LocalTime.wHour, LocalTime.wMinute, LocalTime.wSecond, LocalTime.wMilliseconds,
		GetCurrentProcessId(), GetCurrentThreadId(), Message);

	if (Length <= 0)
	{
		return;
	}

	if (Length >= (int)sizeof(Line))
	{
		Length = (int)sizeof(Line) - 1;
		Line[Length - 1] = '\n';
	}

	AcquireSRWLockExclusive(&LogLock);

	if (LogFile == INVALID_HANDLE_VALUE)
	{
		OpenLogFile();
	}

	if (LogFile != INVALID_HANDLE_VALUE)
	{
		DWORD Written = 0;
		SetFilePointer(LogFile, 0, NULL, FILE_END);
		WriteFile(LogFile, Line, (DWORD)Length, &Written, NULL);
	}

	ReleaseSRWLockExclusive(&LogLock);
}
