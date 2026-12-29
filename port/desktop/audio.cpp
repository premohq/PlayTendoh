// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux on the desktop: AudioOut (sceAudioOut*), which the launcher's sound, the classics, the DS
// and Azahar's sink call, as an SDL3 audio stream a port. As on the console, Output takes one grain
// (the length Open was given) and returns once the one before has played, which paces the thread that
// feeds it; null waits for what is queued to play out. The volume is the PS5's: 0 to 32768 a channel.
#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
	struct Port
	{
		SDL_AudioStream* stream = nullptr;
		uint32_t grainBytes = 0;
		uint32_t frequency = 48000;
		int channels = 2;
	};
	std::mutex s_mutex;
	std::vector<Port> s_ports(8);

	// the PS5's formats: 16-bit samples, mono or stereo, or 32-bit floats
	bool Format(uint32_t format, SDL_AudioSpec& spec)
	{
		switch (format)
		{
		case 0: spec.format = SDL_AUDIO_S16, spec.channels = 1; return true;
		case 1: spec.format = SDL_AUDIO_S16, spec.channels = 2; return true;
		case 3: spec.format = SDL_AUDIO_F32, spec.channels = 1; return true;
		case 4: spec.format = SDL_AUDIO_F32, spec.channels = 2; return true;
		default: return false;
		}
	}

	Port* Get(int handle)
	{
		std::lock_guard lock(s_mutex);
		return handle >= 0 && handle < (int)s_ports.size() && s_ports[handle].stream ? &s_ports[handle] : nullptr;
	}
}

extern "C"
{
	int sceAudioOutInit(void) { return 0; }

	int sceAudioOutOpen(int, int, int, uint32_t length, uint32_t frequency, uint32_t format)
	{
		SDL_AudioSpec spec{};
		spec.freq = (int)frequency;
		if (!Format(format, spec) || length == 0)
			return -1;
		SDL_AudioStream* stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
		if (!stream)
			return -1;
		std::lock_guard lock(s_mutex);
		for (size_t i = 0; i < s_ports.size(); i++)
			if (!s_ports[i].stream)
			{
				s_ports[i] = {stream, length * (uint32_t)spec.channels * (uint32_t)SDL_AUDIO_BYTESIZE(spec.format), frequency, spec.channels};
				SDL_ResumeAudioStreamDevice(stream);
				return (int)i;
			}
		SDL_DestroyAudioStream(stream);
		return -1;
	}

	int sceAudioOutOutput(int handle, const void* samples)
	{
		Port* port = Get(handle);
		if (!port)
			return -1;
		// the grain before this one played out (two kept ahead: what the console's AudioOut holds)
		while (SDL_GetAudioStreamQueued(port->stream) > (int)port->grainBytes * (samples ? 2 : 0))
			std::this_thread::sleep_for(std::chrono::microseconds(500));
		if (samples && !SDL_PutAudioStreamData(port->stream, samples, (int)port->grainBytes))
			return -1;
		return 0;
	}

	int sceAudioOutSetVolume(int handle, int flags, const int* volumes)
	{
		Port* port = Get(handle);
		if (!port || !volumes)
			return -1;
		// the channels' own volumes: the louder of left and right, as SDL has one gain a stream
		int loudest = 0;
		for (int channel = 0; channel < 2; channel++)
			if (flags & (1 << channel))
				loudest = std::max(loudest, volumes[channel]);
		SDL_SetAudioStreamGain(port->stream, std::clamp(loudest, 0, 32768) / 32768.0f);
		return 0;
	}

	int sceAudioOutClose(int handle)
	{
		std::lock_guard lock(s_mutex);
		if (handle < 0 || handle >= (int)s_ports.size() || !s_ports[handle].stream)
			return -1;
		SDL_DestroyAudioStream(s_ports[handle].stream);
		s_ports[handle] = {};
		return 0;
	}
}
