// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC, on Windows, for Porpoise X: a folder's entries as POSIX lists them, each with what it is
// (d_type), which MinGW-w64's own header leaves out. Elsewhere the system's.
#pragma once
#ifndef _WIN32
#include_next <dirent.h>
#else
#include <io.h>
#include <stdlib.h>
#include <string.h>

enum { DT_UNKNOWN = 0, DT_DIR = 4, DT_REG = 8, DT_LNK = 10 };
struct dirent
{
	unsigned char d_type;
	char d_name[260 * 3]; // UTF-8 (the app's manifest)
};
typedef struct
{
	intptr_t search;
	int first;
	struct __finddata64_t found;
	struct dirent entry;
} DIR;

static inline DIR* opendir(const char* path)
{
	const size_t length = strlen(path);
	char* const pattern = (char*)malloc(length + 3);
	DIR* const folder = (DIR*)calloc(1, sizeof(DIR));
	if (pattern && folder)
	{
		memcpy(pattern, path, length);
		memcpy(pattern + length, "/*", 3);
		folder->search = _findfirst64(pattern, &folder->found);
		folder->first = 1;
	}
	free(pattern);
	if (folder && folder->search != -1)
		return folder;
	free(folder);
	return NULL;
}
static inline struct dirent* readdir(DIR* folder)
{
	if (!folder->first && _findnext64(folder->search, &folder->found) != 0)
		return NULL;
	folder->first = 0;
	strncpy(folder->entry.d_name, folder->found.name, sizeof folder->entry.d_name - 1);
	folder->entry.d_type = folder->found.attrib & _A_SUBDIR ? DT_DIR : folder->found.attrib & 0x400 ? DT_LNK : DT_REG;
	return &folder->entry;
}
static inline int closedir(DIR* folder)
{
	const int closed = _findclose(folder->search);
	free(folder);
	return closed;
}
#endif
