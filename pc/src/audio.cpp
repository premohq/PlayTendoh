// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: sound out (port/platform/platform.h's audio), an SDL3 stream a port on the output the
// player's system plays through, which it follows when that changes. Output takes one grain and returns once
// the one before has played, which paces the thread that makes it.
#include "../../port/platform/platform.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
	struct Port
	{
		SDL_AudioStream* stream = nullptr;
		int grainBytes = 0;
		int aheadBytes = 0; // what is kept ahead: two grains, and no less than the 20 ms a system's mixer takes at once
	};
	std::mutex s_mutex;
	std::vector<Port> s_ports(8);

	Port Get(int port)
	{
		std::lock_guard lock(s_mutex);
		return port >= 0 && port < (int)s_ports.size() ? s_ports[port] : Port{};
	}
}

namespace platform::audio
{
	static int OpenOn(SDL_AudioDeviceID device, int channels, uint32_t grain, uint32_t rate)
	{
		const SDL_AudioSpec spec{SDL_AUDIO_S16, channels, (int)rate};
		SDL_AudioStream* stream = SDL_OpenAudioDeviceStream(device, &spec, nullptr, nullptr);
		if (!stream)
			return -1;
		const int frame = channels * (int)sizeof(int16_t);
		std::lock_guard lock(s_mutex);
		for (size_t i = 0; i < s_ports.size(); i++)
			if (!s_ports[i].stream)
			{
				s_ports[i] = {stream, (int)grain * frame, (int)std::max(grain * 2, rate / 50) * frame};
				SDL_ResumeAudioStreamDevice(stream);
				return (int)i;
			}
		SDL_DestroyAudioStream(stream);
		return -1;
	}

	int Open(uint32_t grain, uint32_t rate) { return OpenOn(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, 2, grain, rate); }

	// A DualSense on its cable is an output of the system's: its first two channels are its speaker
	int OpenPadSpeaker(int, uint32_t grain, uint32_t rate)
	{
		int count = 0, port = -1;
		SDL_AudioDeviceID* devices = SDL_GetAudioPlaybackDevices(&count);
		for (int i = 0; devices && i < count && port < 0; i++)
			if (const char* name = SDL_GetAudioDeviceName(devices[i]); name && std::strstr(name, "DualSense"))
				port = OpenOn(devices[i], 1, grain, rate);
		SDL_free(devices);
		return port;
	}

	int Output(int port, const int16_t* samples)
	{
		const Port out = Get(port);
		if (!out.stream)
			return -1;
		// an output that stops taking them (unplugged) is not waited on for ever
		for (int waited = 0; SDL_GetAudioStreamQueued(out.stream) > (samples ? out.aheadBytes : 0) && waited < 400; waited++)
			std::this_thread::sleep_for(std::chrono::microseconds(500));
		return !samples || SDL_PutAudioStreamData(out.stream, samples, out.grainBytes) ? 0 : -1;
	}

	void SetVolume(int port, int percent)
	{
		if (const Port out = Get(port); out.stream)
			SDL_SetAudioStreamGain(out.stream, std::clamp(percent, 0, 100) / 100.0f);
	}

	void Close(int port)
	{
		std::lock_guard lock(s_mutex);
		if (port < 0 || port >= (int)s_ports.size() || !s_ports[port].stream)
			return;
		SDL_DestroyAudioStream(s_ports[port].stream);
		s_ports[port] = {};
	}
}
