// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC, on Windows: the few POSIX calls the shared code makes that MinGW-w64 lacks, or has
// with another meaning. Included before every file of the app's (pc/CMakeLists.txt), so the shared code
// stays as it is for the consoles and Linux. Paths are UTF-8 with '/' (pc/windows/playtendeux.manifest,
// pc/compat/windows/filesystem).
#pragma once

#ifdef __cplusplus
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

// Windows' own headers (the C++ library's threads bring them), first, so that the plain words they take as
// macros are given back
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#undef near
#undef s_host
#undef s_net
#undef s_imp
#undef s_impno
#undef s_lh
#undef far
#undef small
#undef interface
#undef ERROR
#undef DELETE
#undef Yield
#undef GetObject
#undef GetMessage
#undef CreateFile
#undef CopyFile
#undef MoveFile
#undef DeleteFile
#undef CreateDirectory
#undef DrawText
#undef PlaySound
#undef GetCurrentTime
#undef LoadImage

// every file is as it is: nothing turns \n into \r\n (pc/src/main.cpp sets the C library's default too)
#ifndef O_CLOEXEC
#define O_CLOEXEC _O_NOINHERIT
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef S_IFLNK
#define S_IFLNK 0120000
#endif
#ifndef S_ISLNK
#define S_ISLNK(mode) (((mode) & S_IFMT) == S_IFLNK)
#endif

namespace pcposix
{
	int Rename(const char* from, const char* to); // over a file that is there, as POSIX's
	int Sync(int file);						  // written out to the disk
	long long Read(int file, void* data, size_t size, long long at); // where the file is read next left alone
}

inline int mkdir(const char* path, int) { return ::_mkdir(path); }
inline int lstat(const char* path, struct ::stat* info) { return ::stat(path, info); }
inline int fsync(int file) { return pcposix::Sync(file); }
inline long long pread(int file, void* data, size_t size, long long at) { return pcposix::Read(file, data, size, at); }
inline void sync() {}
inline int setenv(const char* name, const char* value, int replace)
{
	return !replace && std::getenv(name) ? 0 : ::_putenv_s(name, value);
}
inline int unsetenv(const char* name) { return ::_putenv_s(name, ""); }

// rename(), which on Windows refuses to replace a file: the settings, saves and lists are written beside the
// one there and renamed over it. (A name of its own in std, as the shared code says std::rename and rename.)
namespace std
{
	inline int pc_rename(const char* from, const char* to) { return pcposix::Rename(from, to); }
}
inline int pc_rename(const char* from, const char* to) { return pcposix::Rename(from, to); }
#define rename pc_rename
#endif
