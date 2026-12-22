// SPDX-License-Identifier: GPL-3.0-or-later
// PS5Cemu: what takes RADV's place in a link check (tools/link.sh, PS5CEMU_LINK_CHECK=1): the
// driver's one entry point, answering no function at all, so the launcher and Cemu's renderer
// report that Vulkan did not start. A link check's ELF is never packaged.

#include <stddef.h>

typedef void (*PFN_vkVoidFunction)(void);

PFN_vkVoidFunction vk_icdGetInstanceProcAddr(void* instance, const char* name)
{
	(void)instance;
	(void)name;
	return NULL;
}

// The platform layer's start-up hook that PS5_Vulkan's CRT calls (IEEE floating point for RADV).
void ps5_fp_ieee(void)
{
}

// The platform layer's executable memory (ps5platform/exec.h), which the recompilers' memory and
// the privilege probe use: none here.
void* ps5_exec_allocate(size_t bytes, unsigned long anchor)
{
	(void)bytes;
	(void)anchor;
	return NULL;
}

int ps5_exec_release(void* base)
{
	(void)base;
	return -1;
}

// and its regions, which the loader of emulators as core files uses (port/ps5/core_loader.cpp)
int ps5_exec_alloc(const void* request, void* region)
{
	(void)request;
	(void)region;
	return -1;
}

int ps5_exec_protect(const void* region, size_t offset, size_t bytes, _Bool writable)
{
	(void)region;
	(void)offset;
	(void)bytes;
	(void)writable;
	return -1;
}

void ps5_exec_free(void* region)
{
	(void)region;
}

// its heap's figures, which a core's memory lines ask for (port/ps5/core_imports.txt)
void ps5_heap_stats(void* stats)
{
	(void)stats;
}

// and its directory calls, which the DolphinBar's USB nodes are looked for with (port/ps5/porpoise_usbhid.cpp)
void* ps5_opendir(const char* path)
{
	(void)path;
	return 0;
}

void* ps5_readdir(void* dir)
{
	(void)dir;
	return 0;
}

int ps5_closedir(void* dir)
{
	(void)dir;
	return -1;
}
