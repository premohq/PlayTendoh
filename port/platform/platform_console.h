// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux: platform.h's answers on the consoles, the PS5's system calls (port/switch2 answers the same
// ones on the Switch 2). In a header, so that each emulator's own build that takes a shared file has them.
#pragma once

#include "../ps5/display.h"
#include "../ps5/kernel.h"

#include <cstddef>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

extern "C"
{
	int sceNetInit(void);
	int32_t sceSystemServiceParamGetInt(int32_t paramId, int32_t* value);
	int32_t sceUserServiceGetUserName(int32_t userId, char* name, size_t size);
	int sceAudioOutInit(void);
	int sceAudioOutOpen(int userId, int type, int index, uint32_t length, uint32_t frequency, uint32_t format);
	int sceAudioOutClose(int handle);
	int sceAudioOutOutput(int handle, const void* samples);
	int sceAudioOutSetVolume(int handle, int flags, const int* volumes);
	void* scePthreadSelf(void);
	int scePthreadGetprio(void* thread, int* priority);
	int scePthreadSetprio(void* thread, int priority);
}

namespace platform
{
	// one kind of controller, which the UI kit draws, and no settings beside the app's
	inline const std::string* ButtonPrompts() { return nullptr; }
	inline ControllerPicture HandPicture(int, const std::string&) { return {}; }
	inline ControllerPicture SystemPicture(const std::string&, const std::string&) { return {}; }
	inline void ChoosingButton(bool) {}
	inline bool HasRow(const std::string&) { return true; }
	inline std::vector<OwnPage> OwnPages() { return {}; }
	inline std::vector<OwnSetting> OwnSettings(const std::string&) { return {}; }
	inline void ChangeOwn(const std::string&, int) {}
	inline bool Turn() { return true; } // no window: the system ends the app itself
	inline void WindowSize(uint32_t& width, uint32_t& height)
	{
		width = ps5display::kWidth; // the TV's picture, whole
		height = ps5display::kHeight;
	}
	inline void TouchScreenAt(float, float, float, float, int = 0) {} // no mouse

	inline uint64_t Microseconds() { return sceKernelGetProcessTime(); }
	inline void Sleep(uint32_t microseconds) { sceKernelUsleep(microseconds); }
	inline bool Wait(uint32_t microseconds)
	{
		sceKernelUsleep(microseconds);
		return true;
	}

	inline int32_t SystemLanguage()
	{
		int32_t value = -1;
		return sceSystemServiceParamGetInt(1, &value) == 0 ? value : -1; // SCE_SYSTEM_SERVICE_PARAM_ID_LANG
	}

	inline std::string UserName(int user)
	{
		char name[32] = {};
		return sceUserServiceGetUserName(user, name, sizeof(name) - 1) == 0 ? name : "";
	}

	inline void NetworkStart() { sceNetInit(); } // an error when another part of the app has already
	inline void HideSplash() { sceSystemServiceHideSplashScreen(); }

	inline int RaiseThread(int priority, int* was = nullptr)
	{
		void* self = scePthreadSelf();
		int now = 0;
		scePthreadGetprio(self, &now);
		if (was)
			*was = now;
		return now > 0 && now <= priority ? 0 : scePthreadSetprio(self, priority);
	}

	inline bool ReadFolder(const std::string& path, std::vector<FolderEntry>& entries)
	{
		using Kind = FolderEntry::Kind;
		auto add = [&](const std::string& name, uint8_t type) {
			if (!name.empty() && name != "." && name != "..")
				entries.push_back({name, type == DT_DIR ? Kind::Folder : type == DT_REG ? Kind::File : type == DT_UNKNOWN || type == DT_LNK ? Kind::Unknown : Kind::Other});
		};
#ifdef PLAYTENDEUX_SWITCH2
		// the Switch 2's C library reads a folder with readdir, and has no sceKernelGetdents (switch2/system.cpp)
		DIR* dir = opendir(path.c_str());
		if (!dir)
			return false;
		while (const dirent* entry = readdir(dir))
			add(entry->d_name, entry->d_type);
		closedir(dir);
		return true;
#else
		const int fd = open(path.c_str(), O_RDONLY | O_DIRECTORY);
		if (fd < 0)
			return false;
		std::vector<char> buffer(65536);
		bool whole = false;
		for (;;)
		{
			const int count = sceKernelGetdents(fd, buffer.data(), (int)buffer.size());
			whole = count == 0;
			if (count <= 0 || count > (int)buffer.size())
				break;
			for (size_t offset = 0; offset + offsetof(dirent, d_name) < (size_t)count;)
			{
				uint16_t length;
				uint8_t type;
				std::memcpy(&length, buffer.data() + offset + offsetof(dirent, d_reclen), sizeof(length));
				std::memcpy(&type, buffer.data() + offset + offsetof(dirent, d_type), sizeof(type));
				if (length <= offsetof(dirent, d_name) || offset + length > (size_t)count)
					break;
				const char* name = buffer.data() + offset + offsetof(dirent, d_name);
				add(std::string(name, strnlen(name, length - offsetof(dirent, d_name))), type);
				offset += length;
			}
		}
		close(fd);
		return whole;
#endif
	}

	namespace audio
	{
		inline int Open(uint32_t grain, uint32_t rate)
		{
			sceAudioOutInit(); // an error when another part of the app has already: the port says
			constexpr int kUserSystem = 0xff, kPortMain = 0;
			constexpr uint32_t kFormatStereoS16 = 1;
			return sceAudioOutOpen(kUserSystem, kPortMain, 0, grain, rate, kFormatStereoS16);
		}
		inline int OpenPadSpeaker(int user, uint32_t grain, uint32_t rate)
		{
			sceAudioOutInit();
			constexpr int kPortPadSpeaker = 4;
			constexpr uint32_t kFormatMonoS16 = 0;
			return user >= 0 ? sceAudioOutOpen(user, kPortPadSpeaker, 0, grain, rate, kFormatMonoS16) : user;
		}
		inline int Output(int port, const int16_t* samples) { return sceAudioOutOutput(port, samples); }
		inline void SetVolume(int port, int percent)
		{
			constexpr int kVolume0dB = 32768, kVolumeFlagsLeftRight = 3;
			const int volume = kVolume0dB * (percent < 0 ? 0 : percent > 100 ? 100 : percent) / 100;
			const int volumes[8] = {volume, volume, volume, volume, volume, volume, volume, volume};
			sceAudioOutSetVolume(port, kVolumeFlagsLeftRight, volumes);
		}
		inline void Close(int port) { sceAudioOutClose(port); }
	}
}
