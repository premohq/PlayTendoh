// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC, on Windows: what pc/compat/windows/posix.h's calls do, and what the app tells Windows
// of itself. Paths are UTF-8 (the manifest's code page), widened here for the calls that need it.
#include "app.h"
#include "../../port/platform/platform.h"

#include <windows.h>
#include <shobjidl.h>

#include <sys/statvfs.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
	std::wstring Wide(const char* text)
	{
		const int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
		std::wstring out(length > 0 ? (size_t)length - 1 : 0, L'\0');
		if (length > 1)
			MultiByteToWideChar(CP_UTF8, 0, text, -1, out.data(), length);
		return out;
	}

	int Failed()
	{
		switch (GetLastError())
		{
		case ERROR_FILE_NOT_FOUND:
		case ERROR_PATH_NOT_FOUND: errno = ENOENT; break;
		case ERROR_ALREADY_EXISTS:
		case ERROR_FILE_EXISTS: errno = EEXIST; break;
		case ERROR_NOT_SAME_DEVICE: errno = EXDEV; break;
		case ERROR_DISK_FULL: errno = ENOSPC; break;
		case ERROR_DIR_NOT_EMPTY: errno = ENOTEMPTY; break;
		default: errno = EACCES; break;
		}
		return -1;
	}

	// before anything opens a file: every one is read and written as it is (no \r put in, no Ctrl+Z ending one),
	// and a window's program, started with no console, has somewhere for what is written to stdout and stderr
	__attribute__((constructor(101))) void Streams()
	{
		_set_fmode(_O_BINARY);
		for (FILE* stream : {stdin, stdout, stderr})
			if (_fileno(stream) < 0)
				(void)!std::freopen("NUL", stream == stdin ? "r" : "w", stream);
	}

	// at full speed with exact clocks, its window covered or not: Windows 11 slows a program nobody sees, and takes
	// no notice of the milliseconds its waits ask for, so that a game on the other screen would stutter
	__attribute__((constructor(102))) void FullSpeed()
	{
		PROCESS_POWER_THROTTLING_STATE state{};
		state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
		state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
		SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state));
	}
}

int statvfs(const char* path, struct statvfs* info)
{
	ULARGE_INTEGER available, total, unused;
	if (!GetDiskFreeSpaceExW(Wide(path).c_str(), &available, &total, &unused))
		return Failed();
	info->f_bsize = info->f_frsize = 4096;
	info->f_blocks = total.QuadPart / 4096;
	info->f_bfree = unused.QuadPart / 4096;
	info->f_bavail = available.QuadPart / 4096;
	return 0;
}

namespace pcapp
{
	void Introduce()
	{
		// the taskbar's own group, and the one a pinned shortcut joins
		SetCurrentProcessExplicitAppUserModelID(L"PlayTendeux.PlayTendeux");
	}

	bool StartAgain(const std::vector<std::string>& arguments)
	{
		wchar_t program[MAX_PATH * 4] = {};
		GetModuleFileNameW(nullptr, program, (DWORD)std::size(program) - 1);
		std::wstring command = L"\"" + std::wstring(program) + L"\" --after " + std::to_wstring(GetCurrentProcessId());
		for (const std::string& argument : arguments)
		{
			// quoted as CommandLineToArgvW and the C library read it: a \ counts only before a "
			command += L" \"";
			size_t slashes = 0;
			for (const wchar_t c : Wide(argument.c_str()))
			{
				if (c == L'"')
					command.append(slashes + 1, L'\\');
				slashes = c == L'\\' ? slashes + 1 : 0;
				command += c;
			}
			command.append(slashes, L'\\');
			command += L'"';
		}
		STARTUPINFOW start{};
		start.cb = sizeof(start);
		PROCESS_INFORMATION made{};
		if (!CreateProcessW(program, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &made))
			return false;
		AllowSetForegroundWindow(made.dwProcessId); // its window in front, as this one is
		CloseHandle(made.hThread);
		CloseHandle(made.hProcess);
		return true;
	}

	void WaitFor(const std::string& process)
	{
		const HANDLE other = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)std::strtoul(process.c_str(), nullptr, 10));
		if (!other)
			return; // gone already
		WaitForSingleObject(other, 10000);
		CloseHandle(other);
	}

	std::string VolumeLabel(const std::string& path)
	{
		if (path.size() != 3 || path[1] != ':')
			return {};
		const std::string letter = path.substr(0, 2);
		wchar_t label[MAX_PATH + 1] = {};
		if (!GetVolumeInformationW(Wide((letter + "\\").c_str()).c_str(), label, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0) || !label[0])
			return letter;
		char name[(MAX_PATH + 1) * 4] = {};
		WideCharToMultiByte(CP_UTF8, 0, label, -1, name, sizeof(name) - 1, nullptr, nullptr);
		return std::string(name) + " (" + letter + ")";
	}
}

namespace platform
{
	bool ReadFolder(const std::string& path, std::vector<FolderEntry>& entries)
	{
		using Kind = FolderEntry::Kind;
		WIN32_FIND_DATAW found{};
		const HANDLE search = FindFirstFileExW(Wide((path + "/*").c_str()).c_str(), FindExInfoBasic, &found, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
		if (search == INVALID_HANDLE_VALUE)
			return false;
		do
		{
			// what the system hides (its own folders at the top of a drive, a program's) is not the player's
			if (found.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))
				continue;
			char name[MAX_PATH * 4] = {};
			WideCharToMultiByte(CP_UTF8, 0, found.cFileName, -1, name, sizeof(name) - 1, nullptr, nullptr);
			if (std::strcmp(name, ".") && std::strcmp(name, ".."))
				entries.push_back({name, found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ? Kind::Unknown :
					found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? Kind::Folder : Kind::File});
		} while (FindNextFileW(search, &found));
		FindClose(search);
		return true;
	}
}
