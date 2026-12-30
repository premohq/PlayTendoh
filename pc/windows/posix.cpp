// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC, on Windows: the file calls of pc/compat/windows/posix.h, for the app and for its libraries that
// have the shared code in them (pc/eden).
#include "../compat/windows/posix.h"

#include <algorithm>
#include <string>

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
}

namespace pcposix
{
	int Rename(const char* from, const char* to)
	{
		const std::wstring source = Wide(from), target = Wide(to);
		// a virus scanner or the indexer can hold a file just written for a moment: asked again, briefly
		for (int tries = 0;; tries++)
		{
			if (MoveFileExW(source.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING))
				return 0;
			const DWORD error = GetLastError();
			if ((error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED) || tries == 10)
				return Failed();
			Sleep(10);
		}
	}

	int Sync(int file) { return _commit(file); }

	long long Read(int file, void* data, size_t size, long long at)
	{
		OVERLAPPED where{};
		where.Offset = (DWORD)at;
		where.OffsetHigh = (DWORD)(at >> 32);
		DWORD got = 0;
		if (!ReadFile((HANDLE)_get_osfhandle(file), data, (DWORD)std::min<size_t>(size, 1u << 30), &got, &where) && GetLastError() != ERROR_HANDLE_EOF)
			return Failed();
		return got;
	}
}
