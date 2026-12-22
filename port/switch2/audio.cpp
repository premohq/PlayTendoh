// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2: AudioOut (sceAudioOut*), which the launcher's sound, the classics and the
// DS call, on the console's audio out (libounce's audout), as port/desktop/audio.cpp has it on SDL. The
// console has one output for the app, so the ports opened are mixed into it by a thread of their own,
// 1024 frames at a time at 48 kHz, as the PS5's AudioOut mixes them. As on the PS5, Output takes one grain
// (the length Open was given) and returns once the one before has played, which paces the thread that
// feeds it; null waits for what is queued to play out. The volume is the PS5's: 0 to 32768 a channel.
#include <switch.h>

#include <algorithm>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
	constexpr uint32_t kRate = 48000;
	constexpr uint32_t kFrames = 1024; // a buffer of the console's: 21 ms
	constexpr int kBuffers = 3;

	struct Port
	{
		bool open = false;
		uint32_t grain = 0; // frames
		uint32_t format = 1;
		std::deque<int16_t> queued; // stereo frames, as the console's out takes them
		float volume[2] = {1.0f, 1.0f};
	};
	std::mutex s_mutex;
	std::condition_variable s_played;
	std::vector<Port> s_ports(8);
	bool s_started = false;
	AudioOutBuffer s_buffers[kBuffers];

	// the PS5's formats: 16-bit samples, mono or stereo, or 32-bit floats
	int Channels(uint32_t format) { return format == 0 || format == 3 ? 1 : format == 1 || format == 4 ? 2 : 0; }

	int16_t Sample(const void* samples, uint32_t format, size_t index)
	{
		if (format == 0 || format == 1)
			return ((const int16_t*)samples)[index];
		return (int16_t)std::clamp(((const float*)samples)[index] * 32767.0f, -32768.0f, 32767.0f);
	}

	// each port's frames, added up into the console's buffer, as many as it has
	void Mix(int16_t* out)
	{
		std::vector<int32_t> sum(kFrames * 2, 0);
		{
			std::lock_guard lock(s_mutex);
			for (Port& port : s_ports)
			{
				if (!port.open)
					continue;
				const size_t take = std::min<size_t>(port.queued.size(), kFrames * 2);
				for (size_t i = 0; i < take; i++)
					sum[i] += (int32_t)(port.queued[i] * port.volume[i & 1]);
				port.queued.erase(port.queued.begin(), port.queued.begin() + (ptrdiff_t)take);
			}
		}
		s_played.notify_all();
		for (size_t i = 0; i < sum.size(); i++)
			out[i] = (int16_t)std::clamp(sum[i], -32768, 32767);
	}

	void Mixer()
	{
		int primed = 0;
		for (;;)
		{
			AudioOutBuffer* buffer = nullptr;
			if (primed < kBuffers)
				buffer = &s_buffers[primed++];
			else
			{
				u32 count = 0;
				if (R_FAILED(audoutWaitPlayFinish(&buffer, &count, UINT64_MAX)) || !count || !buffer)
					continue;
			}
			Mix((int16_t*)buffer->buffer);
			buffer->data_size = kFrames * 2 * sizeof(int16_t);
			audoutAppendAudioOutBuffer(buffer);
		}
	}

	bool Started()
	{
		if (s_started)
			return true;
		if (R_FAILED(audoutInitialize()) || R_FAILED(audoutStartAudioOut()))
			return false;
		const size_t size = (kFrames * 2 * sizeof(int16_t) + 0xfff) & ~(size_t)0xfff;
		for (AudioOutBuffer& buffer : s_buffers)
		{
			buffer = {};
			buffer.buffer = std::aligned_alloc(0x1000, size);
			std::memset(buffer.buffer, 0, size);
			buffer.buffer_size = size;
		}
		std::thread(Mixer).detach();
		s_started = true;
		return true;
	}
}

extern "C"
{
	int sceAudioOutInit(void) { return 0; }

	int sceAudioOutOpen(int, int, int, uint32_t length, uint32_t frequency, uint32_t format)
	{
		// the PS5's AudioOut takes 48 kHz only, as the console's out does
		if (frequency != kRate || !Channels(format) || length == 0)
			return -1;
		std::lock_guard lock(s_mutex);
		if (!Started())
			return -1;
		for (size_t i = 0; i < s_ports.size(); i++)
			if (!s_ports[i].open)
			{
				s_ports[i] = {};
				s_ports[i].open = true;
				s_ports[i].grain = length;
				s_ports[i].format = format;
				return (int)i;
			}
		return -1;
	}

	int sceAudioOutOutput(int handle, const void* samples)
	{
		std::unique_lock lock(s_mutex);
		if (handle < 0 || handle >= (int)s_ports.size() || !s_ports[handle].open)
			return -1;
		Port& port = s_ports[handle];
		// the grain before this one played out (two kept ahead: what the console's AudioOut holds)
		const size_t ahead = samples ? (size_t)port.grain * 2 * 2 : 0;
		s_played.wait(lock, [&] { return !port.open || port.queued.size() <= ahead; });
		if (!samples || !port.open)
			return 0;
		const int channels = Channels(port.format);
		for (uint32_t frame = 0; frame < port.grain; frame++)
		{
			const int16_t left = Sample(samples, port.format, (size_t)frame * channels);
			port.queued.push_back(left);
			port.queued.push_back(channels == 2 ? Sample(samples, port.format, (size_t)frame * 2 + 1) : left);
		}
		return 0;
	}

	int sceAudioOutSetVolume(int handle, int flags, const int* volumes)
	{
		std::lock_guard lock(s_mutex);
		if (handle < 0 || handle >= (int)s_ports.size() || !s_ports[handle].open || !volumes)
			return -1;
		for (int channel = 0; channel < 2; channel++)
			if (flags & (1 << channel))
				s_ports[handle].volume[channel] = std::clamp(volumes[channel], 0, 32768) / 32768.0f;
		return 0;
	}

	int sceAudioOutClose(int handle)
	{
		std::lock_guard lock(s_mutex);
		if (handle < 0 || handle >= (int)s_ports.size() || !s_ports[handle].open)
			return -1;
		s_ports[handle] = {};
		s_played.notify_all();
		return 0;
	}
}
