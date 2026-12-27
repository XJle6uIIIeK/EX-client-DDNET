#pragma once

#include <engine/shared/ex_peers.h>
#include <SDL3/SDL.h>
#include <opus.h>
#include <engine/shared/config.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>

namespace ExPeers
{
// A 20 ms mono frame. SDL performs device conversion and mixes the speakers.
class CVoice
{
	static constexpr int RATE = 24000, SAMPLES = RATE / 50;
	static constexpr SDL_AudioSpec SPEC{SDL_AUDIO_S16, 1, RATE};
	using Stream = std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)>;
	struct CSpeaker
	{
		Stream m_Output{nullptr, SDL_DestroyAudioStream};
		std::unique_ptr<OpusDecoder, decltype(&opus_decoder_destroy)> m_Decoder{nullptr, opus_decoder_destroy};
	};
	std::map<Id, CSpeaker> m_Speakers;
	Stream m_Input{nullptr, SDL_DestroyAudioStream};
	std::unique_ptr<OpusEncoder, decltype(&opus_encoder_destroy)> m_Encoder{nullptr, opus_encoder_destroy};
	int64_t m_LastInput = 0;
	SDL_AudioDeviceID RecordingDevice() const
	{
		if(!aVoiceDevice[0])
			return SDL_AUDIO_DEVICE_DEFAULT_RECORDING;
		int Count = 0;
		auto *pDevices = SDL_GetAudioRecordingDevices(&Count);
		SDL_AudioDeviceID Id = 0;
		for(int i = 0; pDevices && i < Count; ++i)
		{
			const char *pName = SDL_GetAudioDeviceName(pDevices[i]);
			if(pName && std::strcmp(aVoiceDevice, pName) == 0)
			{
				Id = pDevices[i];
				break;
			}
		}
		SDL_free(pDevices);
		return Id;
	}

	void Retry()
	{
		Stop();
		MicRetry = time_get() + time_freq();
	}

public:
	void Stop()
	{
		m_Input.reset();
		m_Encoder.reset();
		MicRetry = 0;
		MicSignalUntil = 0;
	}
	void Clear()
	{
		Stop();
		m_Speakers.clear();
		SpeakingUntil.clear();
		VoiceReady = false;
		LastVoiceReceived = LastVoiceSent = VoiceOutputError = 0;
	}
	void Remove(Id User) { m_Speakers.erase(User); }

	template<typename F>
	void Capture(bool Active, F SendFrame)
	{
		if(!Active)
		{
			Stop();
			return;
		}
		if(!m_Input)
		{
			if(time_get() < MicRetry)
				return;
			MicRetry = 0;
			int Error;
			m_Encoder.reset(opus_encoder_create(RATE, 1, OPUS_APPLICATION_VOIP, &Error));
			if(!m_Encoder)
				return Retry();
			const auto Device = RecordingDevice();
			if(!Device)
				return Retry();
			m_LastInput = time_get();
			m_Input.reset(SDL_OpenAudioDeviceStream(Device, &SPEC, nullptr, nullptr));
			if(!m_Input || !SDL_ResumeAudioStreamDevice(m_Input.get()))
				return Retry();
		}
		if(SDL_GetAudioStreamAvailable(m_Input.get()) < 0 || time_get() - m_LastInput > 2 * time_freq())
			return Retry();
		opus_encoder_ctl(m_Encoder.get(), OPUS_SET_BITRATE(g_Config.m_ExVoiceBitrate * 1000));
		opus_int16 aSamples[SAMPLES];
		// A large device buffer can deliver more than 200 ms at once. Keep its tail.
		const int Frames = SDL_GetAudioStreamAvailable(m_Input.get()) / static_cast<int>(sizeof(aSamples));
		for(int i = 0; i < Frames; ++i)
		{
			if(SDL_GetAudioStreamData(m_Input.get(), aSamples, sizeof(aSamples)) != sizeof(aSamples))
				return Retry();
			m_LastInput = time_get();
			if(i < Frames - 5)
				continue;
			int Peak = 0;
			for(auto &Sample : aSamples)
			{
				Sample = static_cast<opus_int16>(std::clamp(Sample * g_Config.m_ExVoiceGain / 100, -32768, 32767));
				Peak = std::max(Peak, std::abs(static_cast<int>(Sample)));
			}
			if(Peak == 0 || Peak * 100 < g_Config.m_ExVoiceGate * 32767)
				continue;
			MicSignalUntil = time_get() + time_freq() / 4;
			uint8_t aBuffer[1000];
			const int Length = opus_encode(m_Encoder.get(), aSamples, SAMPLES, aBuffer, sizeof(aBuffer));
			if(Length > 1)
				SendFrame(aBuffer, Length);
		}
	}

	bool Play(Id User, const uint8_t *pBytes, int Size, float Gain)
	{
		if(Size < 2 || Size > 1000 || Gain <= 0.0f || opus_packet_get_nb_samples(pBytes, Size, RATE) != SAMPLES)
			return false;
		auto &Speaker = m_Speakers[User];
		if(!Speaker.m_Decoder)
		{
			int Error;
			Speaker.m_Decoder.reset(opus_decoder_create(RATE, 1, &Error));
			if(!Speaker.m_Decoder)
				return false;
		}
		opus_int16 aSamples[SAMPLES];
		if(opus_decode(Speaker.m_Decoder.get(), pBytes, Size, aSamples, SAMPLES, 0) != SAMPLES)
			return false;
		const bool Signal = std::any_of(std::begin(aSamples), std::end(aSamples), [](opus_int16 Sample) { return Sample != 0; });
		if(Signal)
			LastVoiceReceived = time_get();
		if(!Speaker.m_Output)
		{
			Speaker.m_Output.reset(SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &SPEC, nullptr, nullptr));
			if(!Speaker.m_Output || !SDL_ResumeAudioStreamDevice(Speaker.m_Output.get()))
			{
				Speaker.m_Output.reset();
				VoiceOutputError = time_get();
				return Signal;
			}
		}
		auto *pOutput = Speaker.m_Output.get();
		if(SDL_GetAudioStreamQueued(pOutput) > 8 * (int)sizeof(aSamples))
			SDL_ClearAudioStream(pOutput);
		SDL_SetAudioStreamGain(pOutput, Gain);
		if(!SDL_PutAudioStreamData(pOutput, aSamples, sizeof(aSamples)))
		{
			Speaker.m_Output.reset();
			VoiceOutputError = time_get();
			return Signal;
		}
		VoiceOutputError = 0;
		return Signal;
	}
};
inline CVoice Voice;
}
